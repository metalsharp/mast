// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/half.h: what host/linux-half.c has of libmast-linux.dylib. A `cpu` is the state of a processor, see cpu/state.h, which
// a thread's records of the runtime begin with.
#pragma once
#include <stdint.h>

struct linux_half {
    // The first level of the table of pages, which is both halves'.
    uint64_t *pages;
    // The calling thread, which is the Windows half's, gets a thread of the Linux half's for its own: its task, and what the C library
    // finds by FS. NULL if there is none. `leave` gives that back, from any thread.
    void *(*join)(uint64_t *cpu);
    void (*leave)(void *joined);
    // A system call of Linux's by the calling thread's registers. 0 if the thread has nothing of the Linux half.
    int (*call)(uint64_t *cpu);
    // An access that the table refused: 1 if the instruction is to run again. `kind` as CPU_FAULT_KIND.
    int (*reached)(uint64_t at, uint64_t kind);
    // From 1 to 0 no thread of the Linux half's own runs translated code.
    void (*pause)(int on);
    // The Linux half has this folder of the Mac's at its own path from now on. Of the whole disk it has only the part where `file` is.
    void (*share)(const char *folder, const char *file);
    // A line of the Linux half's /proc/<pid>/maps for an image of the Windows half's (mm.c of LKD).
    void (*show)(uint64_t start, uint64_t end, const char *path);
    // The Windows half's lock of the runtime, for fork: it stands while the Mac copies the process, and in the child it is as new.
    void (*runtime_lock)(void);
    void (*runtime_unlock)(void);
    void (*runtime_for_forked)(void);
    // The Linux half's process ran the Wine-style preloader: the Windows half starts again as the program it was given. `cpu` is
    // the calling thread's records, `program` its Windows path and `arguments` its own, as C texts. When it works it doesn't come back.
    void (*renew)(uint64_t *cpu, const char *program, char **arguments, int count);
    // The Windows half has its program and the DLLs it needs, in /proc/<pid>/maps as well, and none of them has run: as Wine's process
    // is when another process may look at it.
    void (*ready)(void);
    // A function of the Linux half's, for the Windows ABI: (path, base) maps the image there from its Linux path, as Wine's process
    // maps each, by the thread that loads it. 0 until the half's program is up.
    uint64_t (*mapper)(void);
};
// `collect` drops translations, with all threads of both halves standing.
typedef const struct linux_half *(*linux_half_begin)(const char *root, void (*collect)(void));
