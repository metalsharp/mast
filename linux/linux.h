// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A Linux program's process: Mast's translator runs its x86-64 code, and LKD, in src/lkd, answers what it asks of the
// kernel. This is what lies between the two, see README.md here.
#pragma once
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <lkd/lkd.h>
#include "../cpu/state.h"

// The word that stops a thread's translated code at the next branch, see `SAFEPOINT` in cpu/src/translate.rt.
#define CPU_SAFEPOINT 0x320
#define CPU_WORDS 0x400

// What the program may have of the Mac's 47 bits: Linux puts programs that can move at 0x555555554000, and the Mac has
// nothing of its own there. The stack is at the end of it.
#define WINDOW_LOW 0x200000000000ull
#define WINDOW_SIZE 0x400000000000ull
#define STACK_TOP (WINDOW_LOW + WINDOW_SIZE - 0x20000)

struct thread {
    _Alignas(16) uint64_t cpu[CPU_WORDS];
    lkd_task *task;
    pthread_t host;
    // The number of the system call that the thread is in, for debuggers and frames of signals, or -1.
    uint64_t call;
    // The address that the thread was refused last though its page allows the access now, and how often.
    uint64_t tried, tries;
    // Of the last fault, for the frame of its signal.
    uint64_t trap, error, at;
    // Whether it runs translated code, or is about to: whoever drops translations waits until no thread does.
    _Atomic int running;
    // In a Windows program's process: a thread of the Windows half has the task while this one waits, see `half_call` in main.c.
    _Atomic int lent;
    void *back;
    struct thread *next;
};
#define WORD(t, offset) ((t)->cpu[(offset) / 8])
enum { RAX, RCX, RDX, RBX, RSP, RBP, RSI, RDI };

struct thread *linux_self(void);
struct lkd_fdobj *threads_file(int file);      // of the program's, for any thread of the process. The caller puts it back
_Noreturn void linux_end(int status, const char *format, ...) __attribute__((format(printf, 2, 3)));

// pages.c: the translator's table of the program's pages, which LKD keeps right.
void pages_begin(void);
void pages_changed(uint64_t at, uint64_t size, uint32_t rights);
void pages_written(uint64_t at, uint64_t size);
void pages_forget(uint64_t at, uint64_t size);
void pages_forget_then(const uint64_t *at, int count, uint64_t size, void (*then)(void *), void *of);
int pages_arm(uint64_t at);
void pages_forked(void);
// A state for calls of the translator that are about pages and not about a thread.
uint64_t *pages_state(void);
// Whether the program may use this memory of the Mac's own, which the graphics' libraries gave it. `pages_native_begin`: LKD asks too.
int pages_native(uint64_t at, int write);
void pages_native_begin(void);
// The same of the Windows half's memory, in such a program's process.
void pages_windows_begin(void);
void pages_cpuid(uint32_t leaf, uint32_t part, uint32_t out[4]);

// events.c: eventfds, see calls.h.
void *event_of(int file);
int event_make(uint32_t count, int semaphore, void **event);
int event_add(void *event, uint32_t count);
int event_wait(void *event, uint32_t milliseconds);
void event_drop(void *event);

// pads.c: controllers, as devices of the kernel's.
void pads_begin(void);

// registers.c: a thread's registers as the kernel shows them, and the frames of signals.
int registers_get(lkd_task *task, lkd_regs *out);
int registers_set(lkd_task *task, const lkd_regs *in);
int registers_get_float(lkd_task *task, int kind, void *to, size_t *size);
int registers_set_float(lkd_task *task, int kind, const void *from, size_t size);
void registers_reset(struct thread *t);
int frame_build(lkd_task *task, const lkd_delivery *d);
int frame_restore(lkd_task *task, uint64_t *mask, struct lx_stack_t *stack);

// load.c: puts a program into memory as Linux does, and the thread at its start. 0, or -errno.
int load_program(struct thread *t, const char *path, const char *as, char **arguments, char **environment);

// session.c: the program's windows and sound.
int session_begin(int (*share)(const char *place, const char *folder));
int session_libraries(int (*share)(const char *place, const char *folder));    // OpenGL's and Vulkan's, see graphics/library.py
