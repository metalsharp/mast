// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the priority of a Windows thread is on the Mac.

#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

// Whether this is mast-host-game: a game's threads are work that someone looks at, where a console program's are not.
static int game;
// Whether a person wants the Mac's other work to come before this program's, see runtime/src/options.rt.
static int low;
static void look(void) {
    char path[2048];
    const char *wanted = getenv("MAST_GAME_PRIORITY");
    low = wanted && !strcmp(wanted, "low");
    uint32_t size = sizeof path;
    game = !_NSGetExecutablePath(path, &size) && strstr(path, "/mast-host-game.app/") != NULL;
}

// This thread's level: THREAD_PRIORITY_IDLE (-15) to THREAD_PRIORITY_TIME_CRITICAL (15), or 0x100 for a thread that
// makes sound. That one is scheduled as Core Audio's own threads are: it runs at once when it is woken, for a part of each
// 10 ms. One that takes more than its part is treated as the others by the kernel, so none can hold the Mac up.
void mast_thread_level(uint64_t given) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    static _Thread_local int real;
    pthread_once(&once, look);
    int32_t level = (int32_t)given;
    thread_port_t self = pthread_mach_thread_np(pthread_self());
    if (level == 0x100) {
        mach_timebase_info_data_t t;
        mach_timebase_info(&t);
        double ms = 1e6 * t.denom / t.numer;
        thread_time_constraint_policy_data_t p = { (uint32_t)(10 * ms), (uint32_t)(2.5 * ms), (uint32_t)(8 * ms), 1 };
        real = !thread_policy_set(self, THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&p, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
        return;
    }
    if (real) {
        // The kernel gives such a thread no class any more, only a place among the process's others.
        thread_standard_policy_data_t p = { 0 };
        thread_policy_set(self, THREAD_STANDARD_POLICY, (thread_policy_t)&p, THREAD_STANDARD_POLICY_COUNT);
        real = 0;
    }
    qos_class_t class = level <= -15 ? QOS_CLASS_BACKGROUND : level < 0 ? QOS_CLASS_UTILITY : level >= 15 || (game && level > 0) ? QOS_CLASS_USER_INTERACTIVE
        : level > 0 || game ? QOS_CLASS_USER_INITIATED : QOS_CLASS_DEFAULT;
    if (low && level > -15) class = level > 0 ? QOS_CLASS_DEFAULT : QOS_CLASS_UTILITY;
    if (pthread_set_qos_class_self_np(class, 0)) {
        thread_precedence_policy_data_t p = { level > 0 ? 16 : level < 0 ? -16 : 0 };
        thread_policy_set(self, THREAD_PRECEDENCE_POLICY, (thread_policy_t)&p, THREAD_PRECEDENCE_POLICY_COUNT);
    }
}

#if !defined(__x86_64__)    // host/intel/host.c has these for x86
// Puts `new` in the bits `part` of the aligned word at `at` if they are `old`, and leaves its others alone.
static int exchange_part(uint64_t *at, uint64_t part, uint64_t old, uint64_t new) {
    for (uint64_t word = __atomic_load_n(at, __ATOMIC_SEQ_CST); (word & part) == old;)
        if (__atomic_compare_exchange_n(at, &word, (word & ~part) | new, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return 1;
    return 0;
}

// Words that the program's own code changes too, without the runtime's lock: see `signatures/guest.s`. Whether the word of 4 or
// 8 bytes was `old` and is `new` now. What this thread reads afterwards is read after that. The word is anywhere, as a program may
// have its critical section in a packed structure. The Mac's atomic instructions take only what lies in 16 aligned bytes: what
// crosses them is changed as `exchange` of cpu/src/memory.rt does it, under the same lock.
extern void x86_host_split(uint64_t on);
uint64_t mast_exchange(uint64_t at, uint64_t size, uint64_t old, uint64_t new) {
    int done;
    if ((at & 15) + size > 16) {
        uint64_t *low = (uint64_t *)(at & ~7ull), all = size == 4 ? 0xFFFFFFFF : ~0ull;
        int by = (int)(at & 7) * 8;
        old &= all, new &= all;
        x86_host_split(1);
        done = exchange_part(low, all << by, old << by, new << by);
        if (done && !exchange_part(low + 1, all >> (64 - by), old >> (64 - by), new >> (64 - by))) {
            exchange_part(low, all << by, new << by, old << by);
            done = 0;
        }
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        x86_host_split(0);
        return (uint64_t)done;
    }
    uint32_t narrow = (uint32_t)old;
    done = size == 4 ? __atomic_compare_exchange_n((uint32_t *)at, &narrow, (uint32_t)new, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)
                     : __atomic_compare_exchange_n((uint64_t *)at, &old, new, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return (uint64_t)done;
}

// The Mac lets a program that the Finder starts have 256 descriptors, and one of a shell as many as the shell says. A Windows program
// may have thousands of files open, and `spawn` in runtime/src/mac.rt needs numbers from 256 on.
uint64_t mast_many_files(void) {
    struct rlimit r;
    if (getrlimit(RLIMIT_NOFILE, &r)) return 0;
    static const rlim_t wanted[] = {65536, 10240, 4096, 1024};
    for (unsigned i = 0; i < sizeof wanted / sizeof *wanted; i++) {
        rlim_t w = wanted[i] < r.rlim_max ? wanted[i] : r.rlim_max;
        if (w <= r.rlim_cur) return r.rlim_cur;
        struct rlimit more = {w, r.rlim_max};
        if (!setrlimit(RLIMIT_NOFILE, &more)) return w;
    }
    return r.rlim_cur;
}

// How many units of 100 ns a turn of the processor's counter is, as a fraction of 2^64, rounded up. With it the program's
// own code makes of rdtsc what clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100 is. 0 where the two aren't the same clock.
// The program's rdtsc is some bits ahead of the Mac's counter, see `stamp_shift` in cpu/src/integer.rt.
static int ahead(uint64_t rate) { int shift = 0; while (shift < 8 && rate << shift <= 2000000000) shift++; return shift; }
uint64_t mast_counter_rate(void) { uint64_t rate; __asm__("mrs %0, cntfrq_el0" : "=r"(rate)); return rate << ahead(rate); }
uint64_t mast_counter_scale(void) {
    uint64_t rate, count;
    __asm__("mrs %0, cntfrq_el0" : "=r"(rate));
    int shift = ahead(rate);
    rate <<= shift;
    if (rate <= 10000000) return 0;
    uint64_t scale = (uint64_t)((((unsigned __int128)10000000 << 64) + rate - 1) / rate);
    for (int i = 0; i < 8; i++) {
        uint64_t before = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100;
        __asm__ volatile("isb\n mrs %0, cntvct_el0\n isb" : "=r"(count));
        count <<= shift;
        uint64_t after = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100, made = (uint64_t)((unsigned __int128)count * scale >> 64);
        if (made >= before && made <= after) return scale;
    }
    return 0;
}
#endif
