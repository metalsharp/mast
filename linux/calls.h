// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Between mast-linux and libmast-graphics.dylib. System calls from FIRST_CALL on are functions of the graphics libraries.
#pragma once
#include <stdint.h>
#define FIRST_CALL 0x4D000000u
#define CALL_BEGIN FIRST_CALL           // RDI has the library's description
#define CALL_RETURN (FIRST_CALL + 1)    // a function of the program's that native code called is done, with RDI what it gave

struct linux_calls {
    // Runs the program's code on this thread, whose registers are set, until it asks for CALL_RETURN.
    void (*go)(void);
    // This thread's registers, or NULL if it is none of the program's.
    uint64_t *(*registers)(void);
    // Whether the program may use this memory of the Mac's, or may from now on.
    int (*allow)(uint64_t at, int write);
    // The path of the program, as it sees it.
    const char *(*program)(void);
};
// What the library has.
struct linux_graphics {
    void (*call)(uint64_t *registers, uint32_t number);
    void (*enter)(void);                // where a thread goes that called an address of the program's, with that in x16
    void (*end)(void);
};
typedef const struct linux_graphics *(*linux_graphics_begin)(const struct linux_calls *calls);
