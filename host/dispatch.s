// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The dispatcher: runs the guest, and takes each call of the API to its function.

#include "host/state.h"
#include "host/thunk.h"

.text
.p2align 2

// A run's record, on the host's stack above the registers that it keeps: the record of the run outside it, the
// guest's stack pointer where it began, and the thread's scratch mark.
#define RECORD_OUTER 0
#define RECORD_RSP 8
#define RECORD_SCRATCH 16

// mast_run_guest(thread): runs the guest from its registers on until the function that they enter returns, which
// is a call of number 0. The stub with that call is the return address.
.globl _mast_run_guest
_mast_run_guest:
    stp x29, x30, [sp, #-96]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    stp x21, x22, [sp, #32]
    stp x23, x24, [sp, #48]
    mov x19, x0
    ldr x9, [x19, #THREAD_FRAME]
    ldr x10, [x19, #RSP]
    ldr x11, [x19, #THREAD_SCRATCH]
    stp x9, x10, [sp, #64]
    str x11, [sp, #80]
    add x9, sp, #64
    str x9, [x19, #THREAD_FRAME]

Lrun:
    mov x0, x19
    mov x1, #0
    bl _x86_run
    cmp x0, #STOP_SYSCALL
    b.ne Lstopped
    // The number: an export of Mast's if its top bit is set, else a service of NT.
    ldr w22, [x19, #RAX]
    str x22, [x19, #THREAD_EXPORT]
    ldr x9, [x19, #THREAD_PROCESS]
    ldr x9, [x9, #PROCESS_TRACE]
    cbnz x9, Ltrace
Lcall:
    tbz w22, #31, Lservice
    and w22, w22, #0x7FFFFFFF
    cbz w22, Ldone
Lexport:
    adrp x9, _mast_export_limit@PAGE
    ldr x9, [x9, _mast_export_limit@PAGEOFF]
    cmp x22, x9
    b.hs Lunknown
    adrp x9, _mast_exports@PAGE
    add x9, x9, _mast_exports@PAGEOFF
    add x23, x9, x22, lsl #5
    // Where the caller goes on, which is on the top of the guest's stack.
    ldr x9, [x19, #RSP]
    readable _mast_bad_stack
    ldr x9, [x9]
    str x9, [x19, #THREAD_RETURN]
    ldp x9, x21, [x23]
    cbz x9, Lunknown
    br x9

// Every thunk ends here.
.globl _mast_returned
_mast_returned:
    ldr x9, [x19, #THREAD_SAFEPOINT]
    cbz x9, Lrun
    str xzr, [x19, #THREAD_SAFEPOINT]
    b Lrun

Lservice:
    adrp x9, _mast_service_limit@PAGE
    ldr x9, [x9, _mast_service_limit@PAGEOFF]
    cmp x22, x9
    b.hs Lunknown
    adrp x9, _mast_services@PAGE
    add x9, x9, _mast_services@PAGEOFF
    ldrh w22, [x9, x22, lsl #1]
    cbnz w22, Lexport
Lunknown:
    mov x0, x19
    bl _mast_unknown
    str x0, [x19, #RAX]
    b Lrun

Ltrace:
    and w9, w22, #0x7FFFFFFF
    cbz w9, Lcall
    mov x0, x19
    bl _mast_trace
    b Lcall

Lstopped:
    mov x1, x0
    mov x0, x19
    bl _mast_stopped
    b Lrun

Ldone:
    ldr x9, [x19, #R10]
    str x9, [x19, #RAX]
    ldp x9, x10, [sp, #64]
    str x9, [x19, #THREAD_FRAME]
    ldp x19, x20, [sp, #16]
    ldp x21, x22, [sp, #32]
    ldp x23, x24, [sp, #48]
    ldp x29, x30, [sp], #96
    ret

// The address in x9, which a call needs on the guest's stack, isn't there.
.globl _mast_bad_stack
_mast_bad_stack:
    mov x0, x19
    mov x1, x9
    bl _mast_no_stack
    str x0, [x19, #RAX]
    b Lrun

.globl _mast_thunk_missing
_mast_thunk_missing:
    mov x0, x19
    mov x1, x21
    ldr x2, [x23, #24]
    bl _mast_missing
    str x0, [x19, #RAX]
    b _mast_returned

// mast_resume_guest(thread): goes on in the guest from its registers and never returns. Runs whose guest function
// was left, because the stack pointer is above where they began, are over.
.globl _mast_resume_guest
_mast_resume_guest:
    mov x19, x0
    ldr x9, [x19, #THREAD_FRAME]
    ldr x12, [x19, #RSP]
1:  ldp x10, x11, [x9, #RECORD_OUTER]
    cbz x10, 2f
    cmp x12, x11
    b.ls 2f
    mov x9, x10
    b 1b
2:  str x9, [x19, #THREAD_FRAME]
    ldr x10, [x9, #RECORD_SCRATCH]
    str x10, [x19, #THREAD_SCRATCH]
    sub x29, x9, #64
    mov sp, x29
    b Lrun
