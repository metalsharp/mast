// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the framework's functions need of C: a thread that waits for a program, a block that it calls, and texts
// that stay. `runtime/src/launch.rt` has the rest.

.text
.p2align 2

// mast_start_waiter(record) -> an error number: runs mast_waiter(record) in a thread of its own.
.globl _mast_start_waiter
_mast_start_waiter:
    sub sp, sp, #112
    stp x29, x30, [sp, #96]
    add x29, sp, #96
    stp x19, x20, [sp, #80]
    mov x19, x0
    mov x0, sp
    bl _pthread_attr_init
    mov x0, sp
    mov w1, #2 // PTHREAD_CREATE_DETACHED
    bl _pthread_attr_setdetachstate
    add x0, sp, #64
    mov x1, sp
    adrp x2, _mast_waiter@PAGE
    add x2, x2, _mast_waiter@PAGEOFF
    mov x3, x19
    bl _pthread_create
    mov w19, w0
    mov x0, sp
    bl _pthread_attr_destroy
    mov w0, w19
    ldp x19, x20, [sp, #80]
    ldp x29, x30, [sp, #96]
    add sp, sp, #112
    ret

// mast_deliver(record): calls the block at 16 on the queue at 8 with the exit code at 24, and frees them all.
.globl _mast_deliver
_mast_deliver:
    mov x1, x0
    ldr x0, [x0, #8]
    adr x2, Ldeliver
    b _dispatch_async_f
Ldeliver:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x19, [sp, #16]
    mov x19, x0
    ldr x0, [x19, #16]
    ldr w1, [x19, #24]
    ldr x8, [x0, #16]
    blr x8
    ldr x0, [x19, #16]
    bl __Block_release
    ldr x0, [x19, #8]
    bl _dispatch_release
    mov x0, x19
    ldr x19, [sp, #16]
    ldp x29, x30, [sp], #32
    b _free

// mast_version() and mast_strerror(status)
.globl _mast_version
_mast_version:
    adrp x0, Lversion@PAGE
    add x0, x0, Lversion@PAGEOFF
    ret
.globl _mast_strerror
_mast_strerror:
    cmp w0, #10
    mov w9, #10
    csel w9, w0, w9, lo
    adrp x8, Lmessages@PAGE
    add x8, x8, Lmessages@PAGEOFF
    ldr x0, [x8, w9, uxtw #3]
    ret

.cstring
#ifndef MAST_VERSION_TEXT      // host/build.sh says it for a release
#define MAST_VERSION_TEXT "0.1"
#endif
Lversion: .asciz MAST_VERSION_TEXT
L0: .asciz "There is no error."
L1: .asciz "An argument isn't valid."
L2: .asciz "There is no such file or folder."
L3: .asciz "macOS doesn't allow access to a file or folder."
L4: .asciz "The file isn't a Windows program, or it is damaged."
L5: .asciz "The file is a DLL, and not a program."
L6: .asciz "This version of Mast doesn't run this kind of Windows program. It runs native x86-64 programs."
L7: .asciz "Mast's own files are missing or damaged."
L8: .asciz "A running program uses the container."
L9: .asciz "macOS reported an error."
L10: .asciz "There is no status with this number."
.section __DATA,__const
.p2align 3
Lmessages:
    .quad L0, L1, L2, L3, L4, L5, L6, L7, L8, L9, L10
