// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The guest's threads on the host: the runtime's lock, and how a thread begins and ends.
//
// A thread holds the runtime's lock while it runs the runtime's code and lets it go while it runs the guest's, see
// `dispatch.s`, or sleeps, see `runtime/src/mac.rt`. It is an os_unfair_lock, which costs no system call while no
// other thread wants it.

#include "host/state.h"

.text
.p2align 2

.globl _mast_runtime_lock
_mast_runtime_lock:
    adrp x0, Lruntime@PAGE
    add x0, x0, Lruntime@PAGEOFF
    b _os_unfair_lock_lock

.globl _mast_runtime_unlock
_mast_runtime_unlock:
    adrp x0, Lruntime@PAGE
    add x0, x0, Lruntime@PAGEOFF
    b _os_unfair_lock_unlock

// x86_host_clock_page(state, page): the interpreter, which runs without the lock, is about to read the page of
// the clocks.
.globl _x86_host_clock_page
_x86_host_clock_page:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    stp x0, x1, [sp, #16]
    bl _mast_runtime_lock
    ldp x0, x1, [sp, #16]
    bl _mast_clock_page
    bl _mast_runtime_unlock
    ldp x29, x30, [sp], #32
    ret

// mast_start_thread(records): a detached thread of the host that runs the guest's thread of those records. It
// gives 0, or the error of pthread_create.
.globl _mast_start_thread
_mast_start_thread:
    stp x29, x30, [sp, #-112]!
    mov x29, sp
    str x19, [sp, #16]
    str x0, [sp, #24]
    add x0, sp, #40
    bl _pthread_attr_init
    // The host's stack of a thread: the runtime's frames are large.
    add x0, sp, #40
    mov x1, #0x2000000
    bl _pthread_attr_setstacksize
    // PTHREAD_CREATE_DETACHED.
    add x0, sp, #40
    mov w1, #2
    bl _pthread_attr_setdetachstate
    add x0, sp, #32
    add x1, sp, #40
    adr x2, Lbegin
    ldr x3, [sp, #24]
    bl _pthread_create
    mov w19, w0
    add x0, sp, #40
    bl _pthread_attr_destroy
    mov w0, w19
    ldr x19, [sp, #16]
    ldp x29, x30, [sp], #112
    ret

// What the new thread runs: the memory ordering of x86 for every instruction of it, before any guest code, and
// then the runtime with its lock.
Lbegin:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x19, [sp, #16]
    mov x19, x0
    mov w0, #1
    bl _thread_set_x86_64_compat
    cbnz w0, Lunordered
    bl _mast_runtime_lock
    mov x0, x19
    bl _mast_thread_main
    brk #1

// One thread without x86's ordering makes all of the process unsound, so it ends.
Lunordered:
    adr x1, Lorder
    mov x2, #(Lorder_end - Lorder)
    mov x0, #2
    bl _write
    mov w0, #126
    bl __exit

// mast_start_watcher(record): a detached thread of the host that runs mast_watch(record), which waits for another
// process to end. It runs no guest code and takes the lock itself. It gives 0, or the error of pthread_create.
.globl _mast_start_watcher
_mast_start_watcher:
    stp x29, x30, [sp, #-112]!
    mov x29, sp
    str x19, [sp, #16]
    str x0, [sp, #24]
    add x0, sp, #40
    bl _pthread_attr_init
    add x0, sp, #40
    mov x1, #0x800000
    bl _pthread_attr_setstacksize
    add x0, sp, #40
    mov w1, #2
    bl _pthread_attr_setdetachstate
    add x0, sp, #32
    add x1, sp, #40
    adr x2, Lwatch
    ldr x3, [sp, #24]
    bl _pthread_create
    mov w19, w0
    add x0, sp, #40
    bl _pthread_attr_destroy
    mov w0, w19
    ldr x19, [sp, #16]
    ldp x29, x30, [sp], #112
    ret

Lwatch:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    bl _mast_watch
    mov x0, #0
    ldp x29, x30, [sp], #16
    ret

// mast_end_thread(): lets go of the lock and ends the thread of the host. Its stacks stay with the process.
.globl _mast_end_thread
_mast_end_thread:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    bl _mast_runtime_unlock
    mov x0, #0
    bl _pthread_exit
    brk #1

Lorder:
    .ascii "mast: a new thread can't have the memory ordering of x86, so the process ends.\n"
Lorder_end:

.data
.p2align 2
// OS_UNFAIR_LOCK_INIT.
Lruntime: .long 0
