// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/share.c: how the processes of a session wake each other: sleeping on a word of memory that they share, and
// hearing of a process that ends. The rest of what they share is in runtime/src/foreign.rt. And how the threads of one
// process do.

#include <dispatch/dispatch.h>
#include <errno.h>
#include <os/clock.h>
#include <os/os_sync_wait_on_address.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>

// 1: sleeps until the 32 bits at a aren't b any more, or c milliseconds; 0 for no limit.
// 2: wakes who sleeps at a.
// 3: when the process a ends, sets the 32 bits at b to 1, adds one to those at c and wakes who sleeps there.
// 5: only for a tape, see tape_share_word.
uint64_t mast_share_word(uint64_t what, uint64_t a, uint64_t b, uint64_t c) {
    switch (what) {
    case 1:
        if (c) os_sync_wait_on_address_with_timeout((void *)a, (uint32_t)b, 4, OS_SYNC_WAIT_ON_ADDRESS_SHARED, OS_CLOCK_MACH_ABSOLUTE_TIME, c * 1000000);
        else os_sync_wait_on_address((void *)a, (uint32_t)b, 4, OS_SYNC_WAIT_ON_ADDRESS_SHARED);
        return 1;
    case 2:
        os_sync_wake_by_address_all((void *)a, 4, OS_SYNC_WAKE_BY_ADDRESS_SHARED);
        return 1;
    case 3: {
        dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, (uintptr_t)a, DISPATCH_PROC_EXIT, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0));
        if (!source) return 0;
        void (^gone)(void) = ^{
            __atomic_store_n((uint32_t *)b, 1, __ATOMIC_SEQ_CST);
            __atomic_add_fetch((uint32_t *)c, 1, __ATOMIC_SEQ_CST);
            os_sync_wake_by_address_all((void *)c, 4, OS_SYNC_WAKE_BY_ADDRESS_SHARED);
            dispatch_source_cancel(source);
        };
        dispatch_source_set_event_handler(source, gone);
        dispatch_activate(source);
        // One that ended before the source looked.
        if (kill((pid_t)a, 0) && errno == ESRCH) dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), gone);
        return 1;
    }
    case 4:
        // Adds one to the 32 bits at a, for a sleeper that looks at them.
        __atomic_add_fetch((uint32_t *)a, 1, __ATOMIC_SEQ_CST);
        os_sync_wake_by_address_all((void *)a, 4, OS_SYNC_WAKE_BY_ADDRESS_SHARED);
        return 1;
    }
    return 0;
}

// mast_wake(at): wakes the thread that sleeps on the 32 bits at `at`, once this thread lets the runtime's lock go, which it
// holds. The bits are set already, so a thread that is only about to sleep doesn't.
extern void mast_plain_unlock(void);
enum { MOST = 32 };
#if defined(__x86_64__)
uint32_t mast_waking;
#else
extern uint32_t mast_waking; // In threads.s, beside the lock.
#endif
static uint64_t woken[MOST];
static void wake(uint64_t at) { os_sync_wake_by_address_any((void *)at, 4, OS_SYNC_WAKE_BY_ADDRESS_NONE); }
uint64_t mast_wake(uint64_t at) {
    if (mast_waking < MOST) woken[mast_waking++] = at; else wake(at);
    return 0;
}
// Whom the holder of the lock woke, to `to`, and how many.
uint32_t mast_woken(uint64_t *to) {
    uint32_t n = mast_waking;
    for (uint32_t i = 0; i < n; i++) to[i] = woken[i];
    mast_waking = 0;
    return n;
}
// A thread that ended meanwhile has given its memory back, and nobody is woken there.
void mast_wake_these(const uint64_t *these, uint32_t n) {
    int before = errno;
    for (uint32_t i = 0; i < n; i++) wake(these[i]);
    errno = before;
}
void mast_unlock_waking(void) {
    uint64_t mine[MOST];
    uint32_t n = mast_woken(mine);
    mast_plain_unlock();
    mast_wake_these(mine, n);
}

// mast_sleep_on(at, end): sleeps until the 32 bits at `at` aren't 0 or the clock is at `end`, in units of 100 ns; all ones for
// no end. Without the runtime's lock.
uint64_t mast_sleep_on(uint64_t at, uint64_t end) {
    volatile uint32_t *word = (volatile uint32_t *)at;
    while (!*word) {
        if (end == ~0ull) { os_sync_wait_on_address((void *)at, 0, 4, OS_SYNC_WAIT_ON_ADDRESS_NONE); continue; }
        uint64_t now = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100;
        if (now >= end) break;
        uint64_t left = end - now;
        // What is left when the thread woke just before its time is shorter than another sleep.
        if (left < 200) continue;
        // macOS lets a sleep last an eighth longer, up to a millisecond, to do several threads' at once. Games pace their
        // frames by these: the sleep is asked for so much shorter, and once more if it did end early.
        uint64_t slack = left < 90000 ? left / 9 : 10000;
        os_sync_wait_on_address_with_timeout((void *)at, 0, 4, OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, (left - slack) * 100);
    }
    return 0;
}
