// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Runs Windows programs on Macs with Apple silicon.
//
//     mast_process *p;
//     int code;
//     if (mast_launch("/path/to/program.exe", NULL, NULL, &p) == MAST_OK && mast_wait(p, &code) == MAST_OK) …
//     mast_release(p);
//
// Every function may be called from any thread. Paths are UTF-8. A structure that the caller fills or reads starts
// with its size, so that later versions can add fields at its end.

#ifndef MAST_H
#define MAST_H

#include <dispatch/dispatch.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum mast_status {
    MAST_OK = 0,
    MAST_INVALID_ARGUMENT = 1,
    MAST_NOT_FOUND = 2,
    MAST_ACCESS_DENIED = 3,
    MAST_NOT_A_PROGRAM = 4,      /* not a Windows program, or damaged */
    MAST_IS_A_LIBRARY = 5,
    MAST_UNSUPPORTED = 6,        /* a Windows program of a kind that this version doesn't run */
    MAST_BROKEN_INSTALLATION = 7,
    MAST_CONTAINER_IN_USE = 8,
    MAST_SYSTEM_ERROR = 9,
} mast_status;

/* A stable English sentence for a status. */
const char *mast_strerror(mast_status status);
const char *mast_version(void);

typedef struct mast_process mast_process;
typedef struct mast_container mast_container;

typedef enum mast_stdio {
    MAST_STDIO_INHERIT = 0,
    MAST_STDIO_PIPES = 1,        /* see mast_process_stdio */
    MAST_STDIO_NULL = 2,
} mast_stdio;

enum {
    MAST_FLAG_TRACE = 1,         /* the program's calls to Windows go to standard error */
};

typedef struct mast_options {
    uint32_t struct_size;        /* sizeof(mast_options) */
    const char *working_dir;     /* a folder that the program sees as E: and starts in; NULL: the program's own, D: */
    const char *const *env;      /* NAME=value, up to a NULL: additions to the guest's environment */
    mast_container *container;   /* NULL: the one that belongs to the program */
    uint32_t stdio;              /* a mast_stdio */
    uint32_t flags;
} mast_options;

/* Starts a program. `argv` has its arguments without its name, up to a NULL, and may be NULL, as may `options`. */
mast_status mast_launch(const char *exe_path, const char *const argv[], const mast_options *options, mast_process **out);
/* Waits for the program to end. The exit code is the program's own, with all 32 bits. */
mast_status mast_wait(mast_process *process, int *exit_code);
#ifdef __BLOCKS__
mast_status mast_wait_async(mast_process *process, dispatch_queue_t queue, void (^done)(int exit_code));
#endif
/* Ends the program at once. Its exit code is then 1. */
void mast_terminate(mast_process *process);
/* The caller's end of a pipe to the program's input (0), output (1) or errors (2), or -1. The caller closes it. */
int mast_process_stdio(mast_process *process, int which);
/* Lets go of the process, which goes on running if it hasn't ended. */
void mast_release(mast_process *process);

typedef struct mast_image_info {
    uint32_t struct_size;        /* sizeof(mast_image_info), from the caller */
    uint32_t machine;            /* as in the file: 0x8664 for x86-64 */
    uint32_t subsystem;          /* 2: windows, 3: console */
    uint32_t is_library;
    uint32_t is_managed;         /* a .NET program */
    uint32_t is_signed;          /* it names a signer; whether the signature is right isn't looked at */
    char company[256];
    char product[256];
    char container_id[64];       /* empty if the program's folder would get one at the first launch */
} mast_image_info;

/* Reads what a file is, without running or changing anything. */
mast_status mast_inspect(const char *exe_path, mast_image_info *out);

/* What mast_check says of each function that a program imports. */
typedef enum mast_export_status {
    MAST_CONFORMANT = 0,         /* tests cover all that its documentation says */
    MAST_IMPLEMENTED = 1,
    MAST_PARTIAL = 2,
    MAST_STUB = 3,               /* it fails as its documentation says a failure looks */
    MAST_ABSENT = 4,             /* neither Mast nor a DLL beside the program has it */
} mast_export_status;

typedef enum mast_verdict {
    MAST_EXPECTED_TO_RUN = 0,
    MAST_RUNS_WITH_GAPS = 1,     /* something it imports is partial, a stub, or absent and loaded late */
    MAST_BLOCKED = 2,            /* something it needs at load is absent, so it can't start */
} mast_verdict;

typedef struct mast_import {
    const char *image;           /* the program, or a DLL beside it that it loads */
    const char *dll;             /* in small letters, with an API set as the DLL that has it */
    const char *name;            /* or #ordinal */
    uint32_t status;             /* a mast_export_status */
    uint32_t delayed;            /* a delay load, which fails only when it is called */
} mast_import;

typedef struct mast_report {
    uint32_t struct_size;        /* sizeof(mast_report) */
    uint32_t verdict;            /* a mast_verdict */
    size_t count;
    const mast_import *imports;
    size_t bridge_count;
    const char *const *bridges;  /* what the program needs of bridges: Direct3D, OpenGL, Vulkan, OpenCL, audio, input */
} mast_report;

/* Compares what a program imports, and what the DLLs beside it import, with what Mast has. It runs nothing.
   Functions found only at run time, through GetProcAddress, aren't seen. */
mast_status mast_check(const char *exe_path, mast_report **out);
void mast_report_free(mast_report *report);

/* A container is the C: drive and the registry of one program and of all that it starts. mast_container_for gives
   the one that belongs to a program, and makes it if there is none. */
mast_status mast_container_for(const char *exe_path, mast_container **out);
mast_status mast_container_open(const char *id, mast_container **out);
mast_status mast_container_list(mast_container ***out, size_t *count);
const char *mast_container_id(const mast_container *container);
const char *mast_container_name(const mast_container *container);
const char *mast_container_path(const mast_container *container);
/* Deletes the container's files and registry, unless a program uses it. The object still has to be freed. */
mast_status mast_container_delete(mast_container *container);
void mast_container_free(mast_container *container);
void mast_container_list_free(mast_container **list, size_t count);

typedef struct mast_caps {
    uint32_t struct_size;        /* sizeof(mast_caps), from the caller */
    uint32_t pages_4k;           /* programs get pages of 4 KB */
    uint32_t x86_ordering;       /* the processor keeps x86's memory ordering for them */
    uint32_t address_space;      /* the addresses that programs expect are free */
} mast_caps;

/* Starts mast-host for a moment, to see what it gets from macOS. */
mast_status mast_capabilities(mast_caps *out);

#ifdef __cplusplus
}
#endif
#endif
