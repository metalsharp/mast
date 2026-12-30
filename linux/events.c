// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The program's eventfds, which Direct3D's engines signal from threads of their own, see graphics/d3d.c.
#include <poll.h>
#include <time.h>
#include <lkd/syscall_nr.h>
#include "linux.h"
#include "fd.h"

void *event_of(int file) {
    lkd_fdobj *o = threads_file(file);
    if (o && o->kind != LKD_FD_EVENTFD) { lkd_fdobj_put(o); return NULL; }
    return o;
}
int event_make(uint32_t count, int semaphore, void **event) {
    lkd_task *t = lkd_current();
    int64_t file = -1;
    lkd_sysreq make = {LKD_NR_eventfd2, {count, semaphore ? 1 : 0}};
    if (!t || lkd_syscall(t, &make, &file) != LKD_RETURN || file < 0) return -1;
    *event = lkd_fd_get(t, (int)file, NULL);
    return (int)file;
}
int event_add(void *event, uint32_t count) {
    lkd_fdobj *o = event;
    uint64_t v = count;
    return o->ops->write(lkd_current(), o, (uint64_t)&v, 8, NULL) == 8 ? 0 : -1;
}
int event_wait(void *event, uint32_t milliseconds) {
    lkd_fdobj *o = event;
    uint64_t end = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) + milliseconds * 1000000ull, v;
    for (;;) {
        if (o->ops->poll(o, LX_POLLIN) & LX_POLLIN) return lkd_current() && o->ops->read(lkd_current(), o, (uint64_t)&v, 8, NULL) == 8 ? 0 : -1;
        uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        if (milliseconds != ~0u && now >= end) return 1;
        struct pollfd p = {o->notify_fd, POLLIN, 0};
        poll(&p, 1, milliseconds == ~0u ? 1000 : (int)((end - now) / 1000000 + 1));
    }
}
void event_drop(void *event) { lkd_fdobj_put(event); }
