// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The runtime's lock when a thread finds it taken, or finds others waiting for it.
//
// An os_unfair_lock goes to whoever asks first once it is free, and that is the thread that just let it go: the Mac takes
// longer to wake a sleeper than most calls take. That is fast, and lets a thread that calls without a pause keep the others out:
// a game's sound thread waited for seconds beside one that changed the protection of memory. So those who sleep are counted, with
// the time the first of them began. Once that is LATE ago, who comes new waits until all of them had the lock.

#include <errno.h>
#include <mach/mach_time.h>
#include <os/lock.h>
#include <os/os_sync_wait_on_address.h>
#include <stdint.h>
#include "host/lock.h"

// How often a thread looks again before it sleeps: most calls hold the lock for less time than sleeping and waking takes.
enum { LOOKS = 128 };
// Times are in 1024 ticks of the clock, about 43 microseconds on Apple silicon.
static uint32_t late, given_up;

// `sleepers`: how many in the low 12 bits, which round of them in the next 20, and since when in the high 32.
static uint32_t count_of(uint64_t s) { return s & 0xFFF; }
static uint32_t round_of(uint64_t s) { return s >> 12 & 0xFFFFF; }
static uint64_t made(uint32_t since, uint32_t round, uint32_t count) { return (uint64_t)since << 32 | (uint64_t)(round & 0xFFFFF) << 12 | count; }
static uint32_t now(void) { return (uint32_t)(mach_absolute_time() >> 10); }

__attribute__((constructor)) static void units(void) {
    mach_timebase_info_data_t t;
    mach_timebase_info(&t);
    uint64_t ticks = 1000000ull * t.denom / t.numer; // a millisecond
    late = (uint32_t)(ticks >> 10) + 1;
    given_up = (uint32_t)(ticks * 20 >> 10) + 1;
}

static void open_again(struct mast_lock *l) {
    __atomic_add_fetch(&l->turn, 1, __ATOMIC_SEQ_CST);
    os_sync_wake_by_address_all(&l->turn, 4, OS_SYNC_WAKE_BY_ADDRESS_NONE);
}

// Waits until those who sleep too long already had the lock. A sleeper may never get it, as its thread can be stopped or ended
// there, so nobody waits longer than for `given_up`: then another round begins without it.
static void let_them_first(struct mast_lock *l) {
    int before = errno;
    for (;;) {
        uint32_t turn = __atomic_load_n(&l->turn, __ATOMIC_SEQ_CST);
        uint64_t s = __atomic_load_n(&l->sleepers, __ATOMIC_SEQ_CST);
        if (!count_of(s)) break;
        uint32_t age = now() - (uint32_t)(s >> 32);
        if (age < late) break;
        if (age >= given_up) {
            if (__atomic_compare_exchange_n(&l->sleepers, &s, made(0, round_of(s) + 1, 0), 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) open_again(l);
            continue;
        }
        os_sync_wait_on_address_with_timeout(&l->turn, turn, 4, OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, (uint64_t)(given_up - age) << 10);
    }
    errno = before;
}

static void sleep_for(struct mast_lock *l, uint32_t how);
void mast_lock_wait(struct mast_lock *l) {
    let_them_first(l);
    if (!*(volatile uint32_t *)&l->lock) {
        if (!os_unfair_lock_trylock(&l->lock)) mast_lock_missed(l);
        return;
    }
    for (int i = 0; i < LOOKS; i++) {
        if (!*(volatile uint32_t *)&l->lock && os_unfair_lock_trylock(&l->lock)) return;
#if defined(__x86_64__)
        __builtin_ia32_pause();
#else
        __asm__ volatile("isb");
#endif
    }
    sleep_for(l, OS_UNFAIR_LOCK_FLAG_ADAPTIVE_SPIN);
}
// For who saw the lock free and came too late by a moment: another thread has only just taken it. One that sleeps now leaves the
// lock's line to the others, which with many short calls is worth a quarter of what they do.
void mast_lock_missed(struct mast_lock *l) { sleep_for(l, 0); }

static void sleep_for(struct mast_lock *l, uint32_t how) {
    uint64_t s = __atomic_load_n(&l->sleepers, __ATOMIC_RELAXED), mine;
    do mine = count_of(s) ? s + 1 : made(now(), round_of(s), 1);
    while (!__atomic_compare_exchange_n(&l->sleepers, &s, mine, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
    os_unfair_lock_lock_with_flags(&l->lock, how);
    s = __atomic_load_n(&l->sleepers, __ATOMIC_RELAXED);
    do if (round_of(s) != round_of(mine) || !count_of(s)) return;
    while (!__atomic_compare_exchange_n(&l->sleepers, &s, count_of(s) == 1 ? made(0, round_of(s) + 1, 0) : s - 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
    // The last of a round: who waits outside comes in. If nobody came to wait, this costs no system call that matters.
    if (count_of(s) == 1 && now() - (uint32_t)(s >> 32) >= late) open_again(l);
}
