// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// libmast-graphics.dylib: OpenGL and Vulkan for a Linux program, by the bridges that Windows programs have too, see include/mbi.h. It is
// loaded into a program's process when that loads one of the libraries that library.py makes, see README.md in linux/.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../../include/mbi.h"
#include "../calls.h"

// A function that the program can call.
struct entry {
    void *function;             // NULL: `find` looks for it at the first call
    uint8_t gives;              // 'v', 'f' and 'd', or the bytes of an integer, with 0x80 for one with a sign
    uint8_t count;
    bool simple;                // eight integers of 32 or 64 bits at most, and so gives it
    uint8_t takes[30];          // for each argument the same
    const char *name;
};

// calls.c
extern const struct linux_calls *linux_calls;
struct library { const char *name; uint32_t first, count; const uint32_t *names; const uint64_t *imports; uint64_t stubs; };
uint64_t call_guest(uint64_t function, const uint64_t *integers, int count);    // what the program's function gives in RAX
bool entry_set(struct entry *e, void *function, const char *types);
struct entry *entry_at(uint64_t address);                                       // of a stub, or NULL
uint64_t stub_of(const char *name);                                             // the program's address of a library's own function, or 0
uint64_t import_of(int which);                                                  // one of the functions in library.py's IMPORTS, or 0
enum { IMPORT_MALLOC, IMPORT_FREE, IMPORT_SYNC, IMPORT_VISUALS };
const mbi_module *module_of(const char *name);                                  // of a bridge, which is loaded for it
void *export_of(const char *module, const char *name);
void say(const char *format, ...) __attribute__((format(printf, 1, 2)));

// host.c: what the bridges get
extern mbi_host bridge_host;
void host_begin(void);

// frames.m: the program's windows, as the bridges draw in them
void frames_begin(mbi_host *host);
bool frames_known(uint32_t window);

// gl.c and vulkan.c: functions of Linux' own. NULL for a name that isn't theirs.
void *gl_find(const char *name, const char **types);
void *vulkan_find(const char *name, const char **types);
bool gl_resolve(struct entry *e);
// host.c asks these for what Windows' own DLLs would do.
uint64_t gl_program_function(uint32_t number, const uint64_t *arguments);
