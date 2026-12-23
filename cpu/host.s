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

// x86_host_fused(double, a, b, c, mode, state) -> a * b + c, as x86_host_float.
.globl _x86_host_fused
_x86_host_fused:
    mrs x9, fpcr
    mrs x10, fpsr
    rbit w11, w4
    lsr w11, w11, #30
    lsl x11, x11, #22
    orr x11, x11, #2
    msr fpcr, x11
    msr fpsr, xzr
    cbnz x0, 1f
    fmov s0, w1
    fmov s1, w2
    fmov s2, w3
    fmadd s0, s0, s1, s2
    fmov w0, s0
    b 3f
1:  fmov d0, x1
    fmov d1, x2
    fmov d2, x3
    fmadd d0, d0, d1, d2
    fmov x0, d0
3:  mov x4, x5
    b 2b

// x86_host_block(what, at, how): the operations of AES and pclmulqdq on the 32 bytes at `at`, the result in the first
// 16. Arm's aese adds the key before what x86's aesenc does and not after it, so its key is 0 here.
.globl _x86_host_block
_x86_host_block:
    ldp q0, q1, [x1]
    movi v2.2d, #0
    adr x9, 1f
    add x9, x9, x0, lsl #4
    br x9
1:  aese v0.16b, v2.16b
    aesmc v0.16b, v0.16b
    b 2f
    nop
    aese v0.16b, v2.16b
    b 2f
    nop
    nop
    aesd v0.16b, v2.16b
    aesimc v0.16b, v0.16b
    b 2f
    nop
    aesd v0.16b, v2.16b
    b 2f
    nop
    nop
    aesimc v0.16b, v1.16b
    b 3f
    nop
    nop
    // With all four columns alike the rows' shift changes nothing, and what is left is the table's bytes.
    dup v3.4s, v1.s[1]
    dup v4.4s, v1.s[3]
    b 4f
    nop
    pmull v0.1q, v0.1d, v1.1d
    b 3f
4:  aese v3.16b, v2.16b
    aese v4.16b, v2.16b
    mov v0.s[0], v3.s[0]
    mov v0.s[2], v4.s[0]
    fmov w9, s3
    ror w9, w9, #8
    eor w9, w9, w2
    mov v0.s[1], w9
    fmov w9, s4
    ror w9, w9, #8
    eor w9, w9, w2
    mov v0.s[3], w9
    b 3f
2:  eor v0.16b, v0.16b, v1.16b
3:  str q0, [x1]
    mov x0, #0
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

// The guest's registers from the state into the host's, and back. FILL uses x9, x10 and x12 on the way; SPILL
// takes RIP from x9 and uses x14 to x16.
.macro FILL
    // What the host's arithmetic raises from here is folded into MXCSR as the code leaves. Writing FPSR is slow,
    // and it is mostly clear already.
    mrs x9, fpsr
    cbz x9, 1f
    msr fpsr, xzr
1:
    str xzr, [x28, #0x2D8]
    // NZCV from RFLAGS: N is SF, Z is ZF, C is CF and V is OF.
    ldr x9, [x28, #0x88]
    ubfx x10, x9, #0, #1
    lsl x12, x10, #29
    ubfx x10, x9, #6, #1
    orr x12, x12, x10, lsl #30
    ubfx x10, x9, #7, #1
    orr x12, x12, x10, lsl #31
    ubfx x10, x9, #11, #1
    orr x12, x12, x10, lsl #28
    msr nzcv, x12
    // PF is set when the low byte of x4 has an even number of ones, and AF is bit 4 of x5.
    ubfx x4, x9, #2, #1
    eor x4, x4, #1
    mov x5, x9
    ldr x8, [x28, #0x00]
    ldr x0, [x28, #0x08]
    ldr x1, [x28, #0x10]
    ldr x19, [x28, #0x18]
    ldr x27, [x28, #0x20]
    ldr x20, [x28, #0x28]
    ldr x21, [x28, #0x30]
    ldr x22, [x28, #0x38]
    ldp x2, x3, [x28, #0x40]
    ldp x10, x11, [x28, #0x50]
    ldp x23, x24, [x28, #0x60]
    ldp x25, x26, [x28, #0x70]
    // 32-bit code has no r13 to r15. There the translator keeps the bits that a page must have or lack to be written
    // and to be read, and the table of the pages below 4 GB, see `check` in `src/translate.rt`.
    ldr x9, [x28, #0xE0]
    cbz x9, 2f
    ldr x26, [x28, #0xC0]
    ldr x26, [x26]
    mov x24, #0x9B
    mov x25, #0x19
2:
    ldp q0, q1, [x28, #0x100]
    ldp q2, q3, [x28, #0x120]
    ldp q4, q5, [x28, #0x140]
    ldp q6, q7, [x28, #0x160]
    ldp q8, q9, [x28, #0x180]
    ldp q10, q11, [x28, #0x1A0]
    ldp q12, q13, [x28, #0x1C0]
    ldp q14, q15, [x28, #0x1E0]
.endm

.macro SPILL
    str x8, [x28, #0x00]
    str x0, [x28, #0x08]
    str x1, [x28, #0x10]
    str x19, [x28, #0x18]
    str x27, [x28, #0x20]
    str x20, [x28, #0x28]
    str x21, [x28, #0x30]
    str x22, [x28, #0x38]
    stp x2, x3, [x28, #0x40]
    stp x10, x11, [x28, #0x50]
    stp x23, x24, [x28, #0x60]
    stp x25, x26, [x28, #0x70]
    str x9, [x28, #0x80]
    stp q0, q1, [x28, #0x100]
    stp q2, q3, [x28, #0x120]
    stp q4, q5, [x28, #0x140]
    stp q6, q7, [x28, #0x160]
    stp q8, q9, [x28, #0x180]
    stp q10, q11, [x28, #0x1A0]
    stp q12, q13, [x28, #0x1C0]
    stp q14, q15, [x28, #0x1E0]
    mrs x14, nzcv
    ldr x15, [x28, #0x88]
    mov x16, #0x8D5
    bic x15, x15, x16
    ubfx x16, x14, #29, #1
    orr x15, x15, x16
    ubfx x16, x14, #30, #1
    orr x15, x15, x16, lsl #6
    ubfx x16, x14, #31, #1
    orr x15, x15, x16, lsl #7
    ubfx x16, x14, #28, #1
    orr x15, x15, x16, lsl #11
    and x16, x5, #0x10
    orr x15, x15, x16
    eor x16, x4, x4, lsr #4
    eor x16, x16, x16, lsr #2
    eor x16, x16, x16, lsr #1
    mvn x16, x16
    and x16, x16, #1
    orr x15, x15, x16, lsl #2
    str x15, [x28, #0x88]
    // MXCSR gets what the translated SSE arithmetic raised, whose templates allow only what x86 raises as well.
    // Arm: invalid 0, divide by zero 1, overflow 2, underflow 3, inexact 4, denormal operand 7.
    // What x87's templates raised is nobody's, see `src/float_stack.rt`: then 2D8 isn't 0.
    mrs x14, fpsr
    ldr x15, [x28, #0x2D8]
    cmp x15, #0
    csel x14, x14, xzr, eq
    and x15, x14, #1
    ubfx x16, x14, #1, #4
    orr x15, x15, x16, lsl #2
    ubfx x16, x14, #7, #1
    orr x15, x15, x16, lsl #1
    ldr x16, [x28, #0xA0]
    orr x16, x16, x15
    str x16, [x28, #0xA0]
    // The host's own arithmetic from here on. The templates turn FPCR to MXCSR's when they first need it, see
    // `plain_mxcsr`, so what only computes whole numbers doesn't pay for the change, which is slow.
    mrs x14, fpcr
    cbz x14, 1f
    msr fpcr, xzr
1:
.endm

// The translator's side. Translated code keeps the guest's registers in the host's, see `src/translate.rt`, with
// the state in x28. These move them between the state and the registers.

// x86_host_enter(state, code) -> kind of exit: runs translated code until it leaves through x86_host_leave.
.globl _x86_host_enter
_x86_host_enter:
    stp x29, x30, [sp, #-160]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    stp x21, x22, [sp, #32]
    stp x23, x24, [sp, #48]
    stp x25, x26, [sp, #64]
    stp x27, x28, [sp, #80]
    // xmm0 to xmm15 are v0 to v15, whose low halves from v8 up belong to the caller.
    stp d8, d9, [sp, #96]
    stp d10, d11, [sp, #112]
    stp d12, d13, [sp, #128]
    stp d14, d15, [sp, #144]
    mov x28, x0
    mov x16, x1
    FILL
    br x16

// Where translated code leaves: x9 has the guest's RIP, x12 the kind of exit and x13 the jump it came from.
.globl _x86_host_left
_x86_host_left:
    SPILL
    str x13, [x28, #0xD8]
    mov x0, x12
    ldp x19, x20, [sp, #16]
    ldp x21, x22, [sp, #32]
    ldp x23, x24, [sp, #48]
    ldp x25, x26, [sp, #64]
    ldp x27, x28, [sp, #80]
    ldp d8, d9, [sp, #96]
    ldp d10, d11, [sp, #112]
    ldp d12, d13, [sp, #128]
    ldp d14, d15, [sp, #144]
    ldp x29, x30, [sp], #160
    ret

.globl _x86_host_leave
_x86_host_leave:
    adrp x0, _x86_host_left@PAGE
    add x0, x0, _x86_host_left@PAGEOFF
    ret

// x86_host_jit_memory(size): mmap with MAP_JIT. x86_host_memory(size): ordinary memory, zeros.
.globl _x86_host_jit_memory
_x86_host_jit_memory:
    mov x1, x0
    mov x0, #0
    mov x2, #7
    mov x3, #0x1802
    b 1f
.globl _x86_host_memory
_x86_host_memory:
    mov x1, x0
    mov x0, #0
    mov x2, #3
    mov x3, #0x1002
1:  mov x4, #-1
    mov x5, #0
    b _mmap

.globl _x86_host_release
_x86_host_release:
    b _munmap

.globl _x86_host_writable
_x86_host_writable:
    cmp x0, #0
    cset w0, eq
    b _pthread_jit_write_protect_np

// x86_host_copy(to, from, size)
.globl _x86_host_copy
_x86_host_copy:
    b _memcpy

// x86_host_entry_code(at, key): one load of 16 bytes, which nothing can come between.
.globl _x86_host_entry_code
_x86_host_entry_code:
    ldp x2, x3, [x0]
    cmp x2, x1
    csel x0, x3, xzr, eq
    ret

.globl _x86_host_digest
_x86_host_digest:
    b _CC_SHA256

.globl _x86_host_flush
_x86_host_flush:
    b _sys_icache_invalidate

.globl _x86_host_lock
_x86_host_lock:
    adrp x0, _x86_translator_lock@PAGE
    add x0, x0, _x86_translator_lock@PAGEOFF
    b _pthread_mutex_lock

.globl _x86_host_unlock
_x86_host_unlock:
    adrp x0, _x86_translator_lock@PAGE
    add x0, x0, _x86_translator_lock@PAGEOFF
    b _pthread_mutex_unlock

.globl _x86_host_global
_x86_host_global:
    adrp x0, _x86_translator@PAGE
    add x0, x0, _x86_translator@PAGEOFF
    ret

// x86_host_split(on): takes or lets go the lock of operands that a locked instruction has across 16 bytes.
.globl _x86_host_split
_x86_host_split:
    mov x9, x0
    adrp x0, _x86_split_lock@PAGE
    add x0, x0, _x86_split_lock@PAGEOFF
    cbz x9, 1f
    b _pthread_mutex_lock
1:  b _pthread_mutex_unlock

// x86_host_alternate(): whether FPCR keeps NEP, AH and FIZ, which make the host's arithmetic x86's: a scalar result
// keeps the lanes above it, NaNs, zeros and tiny results are x86's, and denormal operands can be made 0 alone.
// MAST_NO_AFP says that it doesn't, to test what a processor without them runs. Found out once.
.globl _x86_host_alternate
_x86_host_alternate:
    adrp x9, _x86_alternate@PAGE
    ldr x0, [x9, _x86_alternate@PAGEOFF]
    tbnz x0, #63, 1f
    ret
1:  stp x29, x30, [sp, #-32]!
    adrp x0, Lplain@PAGE
    add x0, x0, Lplain@PAGEOFF
    bl _getenv
    mov x11, #0
    cbnz x0, 2f
    mrs x9, fpcr
    mov x10, #7
    msr fpcr, x10
    mrs x10, fpcr
    msr fpcr, x9
    and x10, x10, #7
    cmp x10, #7
    cset x11, eq
2:  adrp x9, _x86_alternate@PAGE
    str x11, [x9, _x86_alternate@PAGEOFF]
    mov x0, x11
    ldp x29, x30, [sp], #32
    ret

.globl _x86_host_fence
_x86_host_fence:
    dmb ish
    ret

.globl _x86_host_disabled
_x86_host_disabled:
    stp x29, x30, [sp, #-16]!
    adrp x0, Linterpret@PAGE
    add x0, x0, Linterpret@PAGEOFF
    bl _getenv
    cmp x0, #0
    cset x0, ne
    ldp x29, x30, [sp], #16
    ret

// Whether MAST_JIT_STATS asks for a count of the instructions that the interpreter runs while the translator is on.
.globl _x86_host_counting
_x86_host_counting:
    stp x29, x30, [sp, #-16]!
    adrp x0, Lcounting@PAGE
    add x0, x0, Lcounting@PAGEOFF
    bl _getenv
    cmp x0, #0
    cset x0, ne
    ldp x29, x30, [sp], #16
    ret

.globl _x86_host_budget
_x86_host_budget:
    stp x29, x30, [sp, #-16]!
    adrp x0, Lbudget@PAGE
    add x0, x0, Lbudget@PAGEOFF
    bl _getenv
    cbz x0, 1f
    bl _atol
1:  ldp x29, x30, [sp], #16
    ret

.cstring
Linterpret: .asciz "MAST_INTERPRET"
Lbudget: .asciz "MAST_CODE_CACHE"
Lcounting: .asciz "MAST_JIT_STATS"
Lplain: .asciz "MAST_NO_AFP"

.data
.p2align 3
_x86_translator: .quad 0
// PTHREAD_MUTEX_INITIALIZER
_x86_translator_lock: .quad 0x32AAABA7
    .space 56
_x86_split_lock: .quad 0x32AAABA7
    .space 56
_x86_alternate: .quad -1

.text
.p2align 2

// x86_host_spill and x86_host_fill: SPILL and FILL for the runtime, which calls the API straight from translated
// code, see `host/dispatch.s`'s mast_direct. x28 is the state.
.globl _x86_host_spill
_x86_host_spill:
    SPILL
    ret

.globl _x86_host_fill
_x86_host_fill:
    FILL
    ret

// x86_code_epoch(): how many times the code cache was collected, COLLECTIONS in the translator's record (see
// `src/jit.rt`). Translated code that called the runtime is still there when this is what it was before the call.
.globl _x86_code_epoch
_x86_code_epoch:
    adrp x0, _x86_translator@PAGE
    ldr x0, [x0, _x86_translator@PAGEOFF]
    cbz x0, 1f
    ldr x0, [x0, #176]
1:  ret
