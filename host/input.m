// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/input.m: the keyboard and the mouse as they are, from the events that host/ui.m gets: keys by their place, the
// mouse's own counts, and no acceleration. The bridges hear of them (DirectInput), and the runtime when a program has
// registered for raw input, see runtime/src/rawinput.rt. All of it is on the main thread.
//
// Built without ARC.

#import <AppKit/AppKit.h>
#include <pthread.h>
#include <time.h>
#include "host/input.h"
#include "include/mbi.h"

typedef struct Hearer { mbi_input_callback callback; void *context; struct Hearer *next; } Hearer;
static Hearer *hearers;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static _Atomic int raw;             // the runtime wants them
static double left_x, left_y;       // what is less than a count
// host/ui.m: tells the runtime of EV_RAW.
extern void mast_ui_raw(uint64_t kind, uint64_t code, uint64_t down, int64_t x, int64_t y);

mbi_status mast_input_events(mbi_input_callback callback, void *context) {
    Hearer *h = malloc(sizeof *h);
    pthread_mutex_lock(&lock);
    *h = (Hearer){ callback, context, hearers };
    hearers = h;
    pthread_mutex_unlock(&lock);
    return MBI_OK;
}
void mast_input_events_end(mbi_input_callback callback, void *context) {
    pthread_mutex_lock(&lock);
    for (Hearer **at = &hearers; *at; at = &(*at)->next) if ((*at)->callback == callback && (*at)->context == context) { Hearer *h = *at; *at = h->next; free(h); break; }
    pthread_mutex_unlock(&lock);
}
void mast_input_raw(int on) { raw = on; }
static _Atomic uint32_t exclusive;
void mast_input_exclusive(uint32_t devices) { exclusive = devices; }
int mast_input_kept(int keyboard) { return (exclusive & (keyboard ? 2 : 1)) != 0; }
int mast_input_own(void) { return raw || (exclusive & 2); }

static void hear(mbi_input_kind kind, uint32_t code, uint32_t down, int32_t x, int32_t y) {
    pthread_mutex_lock(&lock);
    mbi_input i = { sizeof i, kind, code, down, x, y, clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100 };
    for (Hearer *h = hearers; h; h = h->next) h->callback(h->context, &i);
    pthread_mutex_unlock(&lock);
}
static void give(mbi_input_kind kind, uint32_t code, uint32_t down, int32_t x, int32_t y) {
    if (raw) mast_ui_raw(kind, code, down, x, y);
    hear(kind, code, down, x, y);
}
void mast_input_key(uint32_t vk, uint32_t scan, int down, int repeat) {
    if (!scan) return;
    // The runtime gets the virtual key with it, in `x`.
    if (raw) mast_ui_raw(MBI_INPUT_KEY, scan, down != 0, vk, 0);
    if (!repeat) hear(MBI_INPUT_KEY, scan, down != 0, 0, 0);
}
void mast_input_button(uint32_t number, int down) { give(MBI_INPUT_BUTTON, number, down != 0, 0, 0); }
void mast_input_wheel(int32_t right, int32_t away) { if (right || away) give(MBI_INPUT_WHEEL, 0, 0, right, away); }
void mast_input_by(double x, double y) {
    left_x += x;
    left_y += y;
    int32_t dx = (int32_t)left_x, dy = (int32_t)left_y;
    left_x -= dx;
    left_y -= dy;
    if (dx || dy) give(MBI_INPUT_MOVE, 0, 0, dx, dy);
}
void mast_input_moved(NSEvent *e) {
    CGEventRef c = [e CGEvent];
    double x = 0, y = 0;
    if (c) { x = CGEventGetDoubleValueField(c, kCGEventUnacceleratedPointerMovementX); y = CGEventGetDoubleValueField(c, kCGEventUnacceleratedPointerMovementY); }
    if (x == 0 && y == 0) { x = [e deltaX]; y = [e deltaY]; }     // an event that a program made has no others
    mast_input_by(x, y);
}
