// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the interpreter needs of the processor. `src/host.rt` has the Rattle side.

.text
.p2align 2

// x86_host_float(what, a, b, mode, state) -> result. State + 0xA8 gets what it raised, in MXCSR's order.
// FPCR.AH makes the processor find a tiny result after rounding, as x86 does. Where there is no such bit,
// writing it does nothing, and a result that rounds up to the smallest normal number raises no underflow.
.globl _x86_host_float
_x86_host_float:
    mrs x9, fpcr
    mrs x10, fpsr
    // x86 counts: nearest, down, up, zero. Arm: nearest, up, down, zero.
    rbit w11, w3
    lsr w11, w11, #30
    lsl x11, x11, #22
    orr x11, x11, #2
    msr fpcr, x11
    msr fpsr, xzr
    adr x12, 1f
    add x12, x12, x0, lsl #4
    br x12

1:  // add, subtract, multiply and divide: the operation itself follows below
    b 10f
    nop
    nop
    nop
    b 11f
    nop
    nop
    nop
    b 12f
    nop
    nop
    nop
    b 13f
    nop
    nop
    nop
    b 14f
    nop
    nop
    nop
    b 15f
    nop
    nop
    nop
    b 16f
    nop
    nop
    nop
    b 17f
    nop
    nop
    nop
    // the root
    fmov s0, w1
    fsqrt s0, s0
    fmov w0, s0
    b 2f
    fmov d0, x1
    fsqrt d0, d0
    fmov x0, d0
    b 2f
    // to the other size
    fmov s0, w1
    fcvt d0, s0
    fmov x0, d0
    b 2f
    fmov d0, x1
    fcvt s0, d0
    fmov w0, s0
    b 2f
    // from an integer
    scvtf s0, x1
    fmov w0, s0
    b 2f
    nop
    scvtf d0, x1
    fmov x0, d0
    b 2f
    nop
    // to a whole number
    fmov s0, w1
    frintx s0, s0
    fmov w0, s0
    b 2f
    fmov d0, x1
    frintx d0, d0
    fmov x0, d0
    b 2f
    // to 64 bits
    b 18f
    nop
    nop
    nop
    b 19f
    nop
    nop
    nop
    // to 32 bits
    b 20f
    nop
    nop
    nop
    b 21f

.macro calculate single, double, op
\single:
    fmov s0, w1
    fmov s1, w2
    \op s0, s0, s1
    fmov w0, s0
    b 2f
\double:
    fmov d0, x1
    fmov d1, x2
    \op d0, d0, d1
    fmov x0, d0
    b 2f
.endm
    calculate 10, 11, fadd
    calculate 12, 13, fsub
    calculate 14, 15, fmul
    calculate 16, 17, fdiv

.macro whole label, from, general, float, to
\label:
    fmov \float, \general
    frintx \float, \float
    fcvtzs \to, \float
    b 2f
.endm
    whole 18, 32, w1, s0, x0
    whole 19, 64, x1, d0, x0
    whole 20, 32, w1, s0, w0
    whole 21, 64, x1, d0, w0

2:  mrs x11, fpsr
    msr fpcr, x9
    msr fpsr, x10
    // Arm: invalid 0, divide by zero 1, overflow 2, underflow 3, inexact 4, denormal operand 7.
    and x12, x11, #1
    ubfx x13, x11, #1, #4
    orr x12, x12, x13, lsl #2
    str x12, [x4, #0xA8]
    ret

// x86_host_exchange_wide(at, old, old_high, new, new_high) -> whether they were the old ones
.globl _x86_host_exchange_wide
_x86_host_exchange_wide:
    mov x8, x0
    mov x6, x1
    mov x7, x2
    mov x12, x3
    mov x13, x4
    mov x10, x1
    mov x11, x2
    caspal x10, x11, x12, x13, [x8]
    cmp x10, x6
    ccmp x11, x7, #0, eq
    cset x0, eq
    ret

// The counter, at the rate of the processor's own: 1 GHz on Apple's since the M3.
.globl _x86_host_counter
_x86_host_counter:
    isb
    mrs x0, cntvct_el0
    ret
