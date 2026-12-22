// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Scheduling for a thread that makes sound, as Core Audio's own: it runs at once when it is woken, for a part of each
// 10 ms. The kernel treats one that takes more as the others.
#pragma once
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#include <pthread.h>

inline void realtime() {
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    mach_timebase_info_data_t t;
    mach_timebase_info(&t);
    const double ms = 1e6 * t.denom / t.numer;
    thread_time_constraint_policy_data_t p = { static_cast<uint32_t>(10 * ms), static_cast<uint32_t>(2.5 * ms), static_cast<uint32_t>(8 * ms), 1 };
    thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_TIME_CONSTRAINT_POLICY, reinterpret_cast<thread_policy_t>(&p), THREAD_TIME_CONSTRAINT_POLICY_COUNT);
}
