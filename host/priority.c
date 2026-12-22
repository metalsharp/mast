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
#include <string.h>

// Whether this is mast-host-game: a game's threads are work that someone looks at, where a console program's are not.
static int game;
static void look(void) {
    char path[2048];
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
    if (pthread_set_qos_class_self_np(class, 0)) {
        thread_precedence_policy_data_t p = { level > 0 ? 16 : level < 0 ? -16 : 0 };
        thread_policy_set(self, THREAD_PRECEDENCE_POLICY, (thread_policy_t)&p, THREAD_PRECEDENCE_POLICY_COUNT);
    }
}
