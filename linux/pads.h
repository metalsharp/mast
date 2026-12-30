// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Controllers, between pads.c in the program's processes and desktop/pads.cpp, which gets them from the Mac.
//
// The session's folder pads/ has: `socket`; `state`, a struct pads_state that both map; `input`, whose files stand for the devices in /dev/input, so
// that programs hear of new ones by inotify too; and what /sys/class/input, /sys/devices/virtual/input and /run/udev have.
#pragma once
#include <stdint.h>
enum { PADS = 4 };

struct pad {
    uint32_t there, number;         // the number is another one for each controller that comes
    uint32_t rumbles;
    char name[84];
    uint32_t keys;                  // bit n: pad_keys[n] is pressed
    int32_t axes[8];                // as pad_axes
};
struct pads_state { struct pad all[PADS]; };

// The controls that Linux's own driver for the Xbox 360 controller has, by the numbers of input-event-codes.h. What a pad says it is that
// controller too, as for Windows programs: every program knows it, and its controls are where a program expects them.
enum { PAD_KEYS = 11, PAD_AXES = 8, PAD_BUS = 3, PAD_VENDOR_ID = 0x045E, PAD_PRODUCT_ID = 0x028E, PAD_VERSION_ID = 0x0114 };
static const uint16_t pad_keys[PAD_KEYS] = {0x130, 0x131, 0x133, 0x134, 0x136, 0x137, 0x13A, 0x13B, 0x13C, 0x13D, 0x13E};    // A B X Y, shoulders, back, start, guide, sticks
static const uint16_t pad_axes[PAD_AXES] = {0, 1, 2, 3, 4, 5, 16, 17};                                                      // stick, trigger, stick, trigger, hat
static inline int32_t pad_low(int axis) { return axis > 5 ? -1 : axis == 2 || axis == 5 ? 0 : -32768; }
static inline int32_t pad_high(int axis) { return axis > 5 ? 1 : axis == 2 || axis == 5 ? 255 : 32767; }

// What a client asks. The answer is a byte, 1 for yes, and then an opened device's events follow.
enum { PADS_LOOK, PADS_EVENTS, PADS_JOYSTICK, PADS_NEWS, PADS_PLAY, PADS_GRAB };
struct pads_ask {
    uint32_t what, a;               // LOOK: controllers are wanted now. EVENTS, JOYSTICK: open pad `a`. NEWS: a socket for udev's messages comes along, of groups `a`
    uint32_t strong, weak, length, delay;   // PLAY: effect `a` with these strengths and times in milliseconds, 0 for no end. GRAB: a is whether
};
struct pads_event { uint64_t time; uint16_t type, code; int32_t value; };      // the time is CLOCK_MONOTONIC_RAW's
