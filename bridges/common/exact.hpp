// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Waits that end on time. macOS lets the timed waits of a process with a low priority, as one that a tool in the background starts,
// end up to 150 ms late, to wake the processor less often: std::condition_variable's, sleep's and dispatch's. That of an address
// ends within 2 ms there too, and the runtime's Sleep waits with it as well, see `mast_sleep_on` in host/share.c.
#pragma once
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <os/os_sync_wait_on_address.h>

// What std::condition_variable is, as far as the bridges need it. As there, a wait may end without a reason.
class Change {
    std::atomic<uint32_t> turn{ 0 };
public:
    using Clock = std::chrono::steady_clock;
    Change() = default;
    Change(const Change &) = delete;
    Change &operator=(const Change &) = delete;
    void notify_all() { turn.fetch_add(1); os_sync_wake_by_address_all(&turn, sizeof turn, OS_SYNC_WAKE_BY_ADDRESS_NONE); }
    void notify_one() { turn.fetch_add(1); os_sync_wake_by_address_any(&turn, sizeof turn, OS_SYNC_WAKE_BY_ADDRESS_NONE); }
    // Whoever changes something has the lock for it, and says so afterwards: so the turn is read before the lock is given back.
    template <class Lock> void wait(Lock &hold) {
        uint32_t now = turn.load();
        hold.unlock();
        os_sync_wait_on_address(&turn, now, sizeof turn, OS_SYNC_WAIT_ON_ADDRESS_NONE);
        hold.lock();
    }
    template <class Lock, class Is> void wait(Lock &hold, Is is) { while (!is()) wait(hold); }
    template <class Lock> void wait_until(Lock &hold, Clock::time_point end) {
        uint32_t now = turn.load();
        auto left = std::chrono::duration_cast<std::chrono::nanoseconds>(end - Clock::now()).count();
        if (left <= 0) return;
        hold.unlock();
        os_sync_wait_on_address_with_timeout(&turn, now, sizeof turn, OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, static_cast<uint64_t>(left));
        hold.lock();
    }
    template <class Lock, class Is> bool wait_until(Lock &hold, Clock::time_point end, Is is) {
        while (!is()) { if (Clock::now() >= end) return false; wait_until(hold, end); }
        return true;
    }
    template <class Lock, class R, class P> void wait_for(Lock &hold, std::chrono::duration<R, P> d) { wait_until(hold, after(d)); }
    template <class Lock, class R, class P, class Is> bool wait_for(Lock &hold, std::chrono::duration<R, P> d, Is is) { return wait_until(hold, after(d), is); }
    template <class R, class P> static Clock::time_point after(std::chrono::duration<R, P> d) { return Clock::now() + std::chrono::duration_cast<Clock::duration>(d); }
};

// std::this_thread::sleep_for, on time.
template <class R, class P> void nap(std::chrono::duration<R, P> d) {
    uint32_t nothing = 0;
    for (auto end = Change::after(d);;) {
        auto left = std::chrono::duration_cast<std::chrono::nanoseconds>(end - Change::Clock::now()).count();
        if (left <= 0) return;
        os_sync_wait_on_address_with_timeout(&nothing, 0, sizeof nothing, OS_SYNC_WAIT_ON_ADDRESS_NONE, OS_CLOCK_MACH_ABSOLUTE_TIME, static_cast<uint64_t>(left));
    }
}
