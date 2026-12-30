// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/invoke.s: calls a Windows API function through Mast's own generated thunk (build/thunks.s), from a C
// loop on the Linux engine rather than host/dispatch.s's run loop. x19 is the thread record, x21 the runtime's function,
// as the thunks expect; _mast_returned comes back here, as this file sets x30 before it jumps to the thunk.

#include "host/state.h"
#include "host/thunk.h"
#include "host/arm.h"

.text
.p2align 2

// uint64_t win_invoke(thread, thunk, function): the API call's result, which the thunk put in the thread's RAX.
// x22 keeps the way back: a thunk calls the runtime's function with blr (which overwrites x30) and then branches here.
.globl _win_invoke
_win_invoke:
    stp x29, x30, [sp, #-48]!
    mov x29, sp
    stp x19, x21, [sp, #16]
    stp x22, x23, [sp, #32]
    mov x19, x0
    mov x21, x2
    mov x23, xzr
    adr x22, 1f
    br x1
1:  ldr x0, [x19, #RAX]
    ldp x19, x21, [sp, #16]
    ldp x22, x23, [sp, #32]
    ldp x29, x30, [sp], #48
    ret

// Every thunk ends here; x22 (kept by the runtime's functions, as arm64's ABI says) says where.
.globl _mast_returned
_mast_returned:
    ret x22

// The address in x9, which a call needs on the guest's stack, isn't there. (host/dispatch.s's, for this path.)
.globl _mast_bad_stack
_mast_bad_stack:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    stp x19, x21, [sp, #16]
    mov x0, x19
    mov x1, x9
    bl _mast_no_stack
    str x0, [x19, #RAX]
    ldp x19, x21, [sp, #16]
    ldp x29, x30, [sp], #32
    ret

// Calls the function of the Mac's library in x21, in the guest's rounding mode. (host/dispatch.s's.)
.globl _mast_call_host
_mast_call_host:
    ldr x9, [x19, #THREAD_ARM]
    tbnz w9, #0, 3f
    ldr w9, [x19, #CPU_MXCSR]
    ands w9, w9, #0x6000
    b.ne 1f
    br x21
    // x86 has down as 1 and up as 2, and arm64 the other way.
1:  lsr w9, w9, #13
    rbit w9, w9
    lsr w9, w9, #30
2:  mrs x24, fpcr
    bfi x24, x9, #22, #2
    msr fpcr, x24
    mov x24, x30
    blr x21
    mrs x9, fpcr
    and x9, x9, #~0xC00000
    msr fpcr, x9
    ret x24
    // An ARM64 program's is in its FPCR.
3:  ldr w9, [x19, #A_FPCR]
    ubfx w9, w9, #22, #2
    cbnz w9, 2b
    br x21

// Stores the real number that such a function gave. (host/dispatch.s's.)
.globl _mast_real_result_d
_mast_real_result_d:
    fmov x1, d0
    and x9, x1, #0x7FF0000000000000
    mov x10, #0x7FF0000000000000
    mov w3, #0
    b 1f
.globl _mast_real_result_f
_mast_real_result_f:
    fmov w1, s0
    and w9, w1, #0x7F800000
    mov x10, #0x7F800000
    mov w3, #1
1:  cmp x9, x10
    b.eq 2f
    str q0, [x19, #XMM0]
    b _mast_returned
2:  mov x0, x19
    bl _mast_math_error
    stp x0, xzr, [x19, #XMM0]
    b _mast_returned

// A function that the table has and Mast hasn't. (host/dispatch.s's.)
.globl _mast_thunk_missing
_mast_thunk_missing:
    mov x0, x19
    mov x1, x21
    ldr x2, [x23, #24]
    bl _mast_missing
    str x0, [x19, #RAX]
    b _mast_returned
