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
    const struct shape *shape;  // of Direct3D's: what else there is to do, or NULL, see d3d.c
};
enum { OPENGL, VULKAN, MULLION, D3DMETAL, BRIDGES };

// calls.c
extern const struct linux_calls *linux_calls;
struct library { const char *name; uint32_t first, count; const uint32_t *names; const uint64_t *imports; uint64_t stubs; };
uint64_t call_guest(uint64_t function, const uint64_t *integers, int count);    // what the program's function gives in RAX
bool entry_set(struct entry *e, void *function, const char *types);
struct entry *entry_at(uint64_t address);                                       // of a stub, or NULL
uint64_t stub_of(const char *name);                                             // the program's address of a library's own function, or 0
uint64_t import_of(int which);                                                  // one of the functions in library.py's IMPORTS, or 0
enum { IMPORT_MALLOC, IMPORT_FREE, IMPORT_SYNC, IMPORT_VISUALS, IMPORT_DLOPEN, IMPORT_DLSYM };
const mbi_module *module_of(const char *name);                                  // of a bridge, which is loaded for it
int bridge_of(const char *module);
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

// d3d.c
void d3d_begin(mbi_host *host);
void d3d_bridge(int which, const mbi_bridge *bridge);
bool d3d_resolve(struct entry *e);
uint64_t d3d_missing(const char *name);                         // what a function gives that no engine has
const struct entry *method_at(uint64_t at);
bool d3d_before(const struct shape *s, uint64_t *arguments, uint64_t kept[2]);
uint64_t d3d_after(const struct shape *s, const uint64_t *arguments, const uint64_t kept[2], uint64_t result);
uint64_t handle_out(uint64_t handle);
uint64_t window_of(uint64_t given);                             // X11's number of what the program says is a window, or 0
// host.c asks these for what Windows' own DLLs would do.
uint64_t gl_program_function(uint32_t number, const uint64_t *arguments);
