// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/events.c: mast_options' on_event. mast-host writes a line for each crash and missing export to a pipe that
// only the process Mast.framework started has; a thread of the caller's process reads them, calls on_event for
// each, and when the pipe ends waits for the exit code, gives MAST_EVENT_EXIT and lets go of the process.

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include "include/mast.h"

// From runtime/src/launch.rt: the record that mast_events_start gets.
struct events { mast_process *process; int64_t fd; mast_event_cb callback; void *ctx; };

// The exit code that mast_wait gives for a process that a signal ended, see start::CANNOT_START.
#define ENDED_BY_SIGNAL ((int32_t)0xE0000002)

static void give(struct events *e, uint32_t kind, int32_t code, const char *detail) {
    mast_event event = { sizeof(mast_event), kind, code, 0, detail };
    e->callback(e->process, &event, e->ctx);
}

static void line(struct events *e, char *text) {
    if (!strncmp(text, "crash ", 6)) give(e, MAST_EVENT_CRASH, 0, text + 6);
    else if (!strncmp(text, "missing ", 8)) give(e, MAST_EVENT_MISSING_EXPORT, 0, text + 8);
}

static void *reader(void *record) {
    struct events *e = record;
    size_t size = 0, room = 1024;
    char *b = malloc(room);
    for (;;) {
        if (size == room) { room *= 2; char *more = realloc(b, room); if (!more) break; b = more; }
        ssize_t n = read((int)e->fd, b + size, room - size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        size += (size_t)n;
        char *end;
        while ((end = memchr(b, '\n', size))) {
            *end = 0;
            line(e, b);
            size -= (size_t)(end + 1 - b);
            memmove(b, end + 1, size);
        }
    }
    free(b);
    close((int)e->fd);
    int code = 0;
    mast_wait(e->process, &code);
    if (code == ENDED_BY_SIGNAL) give(e, MAST_EVENT_CRASH, 0, "mast-host ended by a signal");
    give(e, MAST_EVENT_EXIT, code, NULL);
    mast_release(e->process);
    free(e);
    return NULL;
}

// Runs the reader in a thread of its own; it frees the record. 0, or an error number.
int64_t mast_events_start(void *record) {
    pthread_t thread;
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    int r = pthread_create(&thread, &attributes, reader, record);
    pthread_attr_destroy(&attributes);
    return r;
}
