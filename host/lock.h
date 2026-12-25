// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The runtime's lock, see host/lock.c. host/threads.s has it, and knows these places.

#pragma once
#include <os/lock.h>
#include <stdint.h>

struct mast_lock {
    os_unfair_lock lock;
    char apart[124];    // the lock's line of the cache is its own
    uint32_t turn;      // one more each time that those who wait outside may come in
    uint64_t sleepers;  // 0 in its low 12 bits if nobody sleeps
};
void mast_lock_wait(struct mast_lock *lock);
void mast_lock_missed(struct mast_lock *lock);
