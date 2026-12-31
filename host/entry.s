// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast-host's main. The guest runs on a thread of its own, with a stack of known size and the memory ordering of
// x86, and the first thread waits for it.

.text
.p2align 2

// mast_host_main(count, arguments, environment)
.globl _mast_host_main
_mast_host_main:
    sub sp, sp, #144
    stp x29, x30, [sp, #128]
    add x29, sp, #128
    stp x0, x1, [sp]
    str x2, [sp, #16]
    bl _getpagesize
    cmp w0, #4096
    adr x0, Lpages
    b.ne Lsay
    bl _mast_ui_prepare
    add x0, sp, #32
    bl _pthread_attr_init
    add x0, sp, #32
    mov x1, #0x4000000
    bl _pthread_attr_setstacksize
    add x0, sp, #24
    add x1, sp, #32
    adr x2, Lguest
    mov x3, sp
    bl _pthread_create
    cbnz w0, Lnothread
    // The main thread is AppKit's, once the program shows a window; until then it waits. The last of the guest's
    // threads ends the process.
    bl _mast_ui_main
Lnothread:
    adr x0, Lthread
Lsay:
    mov x19, x0
    bl _strlen
    mov x2, x0
    mov x1, x19
    mov x0, #2
    bl _write
    mov w0, #126
    bl __exit

Lguest:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x19, [sp, #16]
    mov x19, x0
    // Loads and stores keep the order that x86 gives them, for every instruction of this thread.
    mov w0, #1
    bl _thread_set_x86_64_compat
    cmp w0, #0
    adr x0, Lorder
    b.ne Lsay
    // It may give the program other arguments, those of a tape.
    mov x0, x19
    bl _mast_tape_start
    // `mast run -linux`: a Linux process beside the program, before its memory is taken, see host/linux-half.c.
    bl _mast_linux_half_start
    bl _mast_runtime_lock
    ldp x0, x1, [x19]
    ldr x2, [x19, #16]
    bl _mast_start
    mov w0, #126
    bl __exit

Lpages:
    .asciz "mast: mast-host has no 4 KB pages. Only mast and Mast.framework can start it, and its signature needs the entitlement for them.\n"
Lthread:
    .asciz "mast: the program's thread can't be made\n"
Lorder:
    .asciz "mast: this thread can't have the memory ordering of x86. The signature of mast-host needs the entitlement for it.\n"
.p2align 2
