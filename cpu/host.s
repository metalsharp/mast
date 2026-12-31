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

.globl _x86_host_rate
_x86_host_rate:
    mrs x0, cntfrq_el0
    ret

// With a tape, see host/tape.c: the function at x86_tape gets 0 for the counter, and 1 with the address of the thread's word that stops
// its code for `pause`.
.globl _x86_host_stamp
_x86_host_stamp:
    adrp x9, _x86_tape@PAGE
    ldr x9, [x9, _x86_tape@PAGEOFF]
    cbz x9, _x86_host_counter
    mov x0, #0
    br x9
.globl _x86_host_pause
_x86_host_pause:
    adrp x9, _x86_tape@PAGE
    ldr x9, [x9, _x86_tape@PAGEOFF]
    cbz x9, 1f
    mov x1, x0
    mov x0, #1
    br x9
1:  ret
.globl _x86_host_taped
_x86_host_taped:
    adrp x9, _x86_tape@PAGE
    ldr x0, [x9, _x86_tape@PAGEOFF]
    ret

// Where the host has the guest's memory. On the Mac all of it is where the guest sees it, and addresses have 47 bits. A host
// for which that isn't so, as iOS's, writes these before the first instruction runs.
.globl _x86_host_low_memory
_x86_host_low_memory:
    adrp x9, _x86_low_memory@PAGE
    ldr x0, [x9, _x86_low_memory@PAGEOFF]
    ret
.globl _x86_host_processors
_x86_host_processors:
    adrp x9, _x86_processors@PAGE
    ldr x0, [x9, _x86_processors@PAGEOFF]
    ret
// The one that the thread runs on, by the Mac's number, as GetCurrentProcessorNumber says it, see runtime/src/k_base.rt.
.globl _x86_host_processor
_x86_host_processor:
    adrp x9, _x86_tape@PAGE
    ldr x9, [x9, _x86_tape@PAGEOFF]
    mov x0, #0
    cbnz x9, 1f
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str xzr, [sp, #16]
    add x0, sp, #16
    bl _pthread_cpu_number_np
    ldr x0, [sp, #16]
    ldp x29, x30, [sp], #32
    adrp x9, _x86_processors@PAGE
    ldr x9, [x9, _x86_processors@PAGEOFF]
    cbz x9, 1f
    udiv x10, x0, x9
    msub x0, x10, x9, x0
1:  ret
.globl _x86_host_address_bits
_x86_host_address_bits:
    adrp x9, _x86_address_bits@PAGE
    ldr x0, [x9, _x86_address_bits@PAGEOFF]
    ret

// The guest's registers from the state into the host's, and back. FILL uses x9, x10 and x12 on the way; SPILL
// takes RIP from x9 and uses x14 to x16.
.macro FILL
    // What the host's arithmetic raises from here is folded into MXCSR as the code leaves. Writing FPSR is slow,
    // and it is mostly clear already.
    mrs x9, fpsr
    cbz x9, 1f
    msr fpsr, xzr
1:  FILL_REST
.endm
.macro FILL_REST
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
    // Translated code has the table of the pages that need no further look here, see `check_bytes` in `src/translate.rt`. It has
    // no frame, and what it calls keeps x29.
    ldr x29, [x28, #0xE8]
    // Whoever knows that FPSR has no marks but what MXCSR has too says so for this once, with that MXCSR and bit 32: ARM64EC code, which
    // calls x86-64 code all the time. They can stay then, since they are folded into the same MXCSR again.
    ldr x9, [x28, #0x1178]
    cbnz x9, 2f
1:  FILL
    br x16
2:  str xzr, [x28, #0x1178]
    ldr x10, [x28, #0xA0]
    orr x10, x10, #(1 << 32)
    cmp x9, x10
    b.ne 1b
    FILL_REST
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

// x86_host_table(size): zeros at the very end of what a process of macOS may have, up to MACH_VM_MAX_ADDRESS. What lies past
// them can't be memory, so a load from there faults, and x86_fault goes on as if it had given 0: that is what translated code
// finds for an address that is none of a program's, see `check_bytes`. If something is there already, or with
// MAST_NO_TABLE_END, which tests set, it is memory anywhere.
.globl _x86_host_table
_x86_host_table:
    stp x29, x30, [sp, #-48]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    mov x19, x0
    adrp x0, Lno_end@PAGE
    add x0, x0, Lno_end@PAGEOFF
    bl _getenv
    cbnz x0, 1f
    movz x20, #0x7FFF, lsl #32
    movk x20, #0xFE00, lsl #16
    sub x20, x20, x19
    mov x0, x20
    mov x1, x19
    mov x2, #3
    mov x3, #0x1042
    mov x4, #-1
    mov x5, #0
    bl _mmap
    cmp x0, x20
    b.eq 2f
    cmn x0, #1
    b.eq 1f
    mov x1, x19
    bl _munmap
1:  mov x0, x19
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #48
    b _x86_host_memory
    // SIGBUS and SIGSEGV, with who had them before.
2:  mov w0, #10
    adrp x1, _x86_answers@PAGE
    add x1, x1, _x86_answers@PAGEOFF
    adrp x2, _x86_before@PAGE
    add x2, x2, _x86_before@PAGEOFF
    bl _sigaction
    mov w0, #11
    adrp x1, _x86_answers@PAGE
    add x1, x1, _x86_answers@PAGEOFF
    adrp x2, _x86_before@PAGE
    add x2, x2, _x86_before@PAGEOFF
    add x2, x2, #16
    bl _sigaction
    mov x0, x20
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #48
    ret

// x86_host_ends(): whether the table is there.
.globl _x86_host_ends
_x86_host_ends:
    adrp x9, _x86_plains@PAGE
    ldr x9, [x9, _x86_plains@PAGEOFF]
    movz x10, #0x7FF7, lsl #32
    movk x10, #0xFE00, lsl #16
    cmp x9, x10
    cset x0, eq
    ret

// x86_fault(ucontext): 1 if the thread was looking past the table's end, and goes on now. Who sets a handler for SIGSEGV or
// SIGBUS after x86_host_table asks this first. The one instruction that looks is ldrb w12, [x29, x12, lsl #0]. x29 is the table only in
// translated code; there the instruction itself can be read.
.globl _x86_fault
_x86_fault:
    ldr x9, [x0, #48]
    mov x0, #0
    adrp x10, _x86_plains@PAGE
    ldr x10, [x10, _x86_plains@PAGEOFF]
    cbz x10, 1f
    ldr x11, [x9, #248]
    cmp x10, x11
    b.ne 1f
    ldr x10, [x9, #272]
    ldr w11, [x10]
    movz w12, #0x7BAC
    movk w12, #0x386C, lsl #16
    cmp w11, w12
    b.ne 1f
    str xzr, [x9, #112]
    add x10, x10, #4
    str x10, [x9, #272]
    mov x0, #1
1:  ret

_x86_answer:
    stp x29, x30, [sp, #-48]!
    mov x29, sp
    stp x0, x1, [sp, #16]
    str x2, [sp, #32]
    mov x0, x2
    bl _x86_fault
    mov x9, x0
    ldp x0, x1, [sp, #16]
    ldr x2, [sp, #32]
    ldp x29, x30, [sp], #48
    cbnz x9, 1f
    adrp x9, _x86_before@PAGE
    add x9, x9, _x86_before@PAGEOFF
    cmp w0, #11
    add x10, x9, #16
    csel x9, x10, x9, eq
    ldr x9, [x9]
    cmp x9, #1
    b.ls 2f
    br x9
    // Nobody had it: the instruction faults again, and that ends the process.
2:  mov x1, #0
    b _signal
1:  ret

.globl _x86_host_release
_x86_host_release:
    b _munmap

// x86_host_renew(at, size, code): new memory in the place of some. In a process with pages of 4 KB madvise gives nothing back, whatever it
// says. No mapping of MAP_JIT goes over another, so there the old one goes first, and another thread's memory may come between.
.globl _x86_host_renew
_x86_host_renew:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    mov x19, x0
    mov x20, x1
    cbnz x2, 1f
    mov x2, #3
    mov x3, #0x1012
    b 2f
1:  bl _munmap
    mov x0, x19
    mov x1, x20
    mov x2, #7
    mov x3, #0x1802
2:  mov x4, #-1
    mov x5, #0
    bl _mmap
    cmp x0, x19
    cset x19, eq
    b.eq 3f
    cmn x0, #1
    b.eq 3f
    mov x1, x20
    bl _munmap
3:  mov x0, x19
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #32
    ret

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

// x86_host_forked(): in the copy that fork made of a process, whose other threads are gone: nobody has the locks, and
// nobody waits for them.
.globl _x86_host_forked
_x86_host_forked:
    adrp x9, _x86_translator_lock@PAGE
    add x9, x9, _x86_translator_lock@PAGEOFF
    movz w10, #0xABA7
    movk w10, #0x32AA, lsl #16
    mov w11, #2
1:  stp x10, xzr, [x9], #16
    stp xzr, xzr, [x9], #16
    stp xzr, xzr, [x9], #16
    stp xzr, xzr, [x9], #16
    subs w11, w11, #1
    b.ne 1b
    ret

.globl _x86_host_plain
_x86_host_plain:
    adrp x0, _x86_plains@PAGE
    add x0, x0, _x86_plains@PAGEOFF
    ret

.globl _x86_host_global
_x86_host_global:
    adrp x0, _x86_translator@PAGE
    add x0, x0, _x86_translator@PAGEOFF
    ret

// x86_host_unpack(to, size, from, packed): what `x86_unpacker` points to, or 0 without one. The processor's own code needs no
// library; who keeps translations in packed files sets this before the first is loaded.
.globl _x86_host_unpack
_x86_host_unpack:
    adrp x9, _x86_unpacker@PAGE
    ldr x9, [x9, _x86_unpacker@PAGEOFF]
    cbz x9, 1f
    br x9
1:  mov x0, #0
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
Lno_end: .asciz "MAST_NO_TABLE_END"

.data
.p2align 3
_x86_translator: .quad 0
_x86_plains: .quad 0
// struct sigaction: the handler, no other signals held back, and SA_SIGINFO with SA_ONSTACK.
_x86_answers: .quad _x86_answer
    .long 0, 0x41
_x86_before: .quad 0, 0, 0, 0
// PTHREAD_MUTEX_INITIALIZER
_x86_translator_lock: .quad 0x32AAABA7
    .space 56
_x86_split_lock: .quad 0x32AAABA7
    .space 56
_x86_alternate: .quad -1
.globl _x86_unpacker
_x86_unpacker: .quad 0
.globl _x86_tape
_x86_tape: .quad 0
.globl _x86_low_memory
_x86_low_memory: .quad 0
.globl _x86_address_bits
_x86_address_bits: .quad 47
// How many processors the program sees, which the runtime says before the first instruction runs.
.globl _x86_processors
_x86_processors: .quad 1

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

// The numbers of 80 bits of x87 in translated code, for where they aren't doubles: see "Wide" in
// `src/float_stack.rt`. `x86_wide` is copied behind the exits of each part of the code store, so it has only branches
// within itself, and `x86_wide_table` says where each routine starts.
//
// A register is 16 bytes: a significand and the sign with the exponent, or a double and FORM, bit 63 of the second word.
// Operands are finite normal numbers or zeros with exponents up to 0x7000, the rounding is to the nearest, and the
// result is like them. For all else a routine gives a value that isn't 0 in x12, has changed nothing, and the interpreter runs
// the instruction. x2 is the status word and x10 the control word. x6, x7, x11 to x17, x30 and v16 to v23 are free; the
// flags are the guest's and stay.
//
// x6 has the address of the first operand's register, x7 that of the second, unless x14 and x15 have it, and x11 that
// of the result's. x16 has the signs to turn: bit 15 of the second's, and bit 31 of the first's.
// `sig` and `se` become a significand with its top bit set, or 0, and 16 bits with the sign and the exponent.
.macro UNPACK sig, se, t
    tbz \se, #63, 1f
    lsl \t, \sig, #1
    cbz \t, 2f
    ubfx \t, \sig, #52, #11
    add \t, \t, #3, lsl #12
    add \t, \t, #0xC00
    lsr \se, \sig, #63
    orr \se, \t, \se, lsl #15
    lsl \sig, \sig, #11
    orr \sig, \sig, #0x8000000000000000
    b 3f
2:  lsr \se, \sig, #63
    lsl \se, \se, #15
    mov \sig, #0
    b 3f
1:  // Bit 63 is set but for a zero, whose exponent is 0. An exponent of 0x7FFF has no number.
    tbz \sig, #63, 4f
    ubfx \t, \se, #0, #15
    sub \t, \t, #1
    cmp \t, #7, lsl #12
    b.hs Lwide_no
    b 3f
4:  ubfx \t, \se, #0, #15
    orr \t, \t, \sig
    cbnz \t, Lwide_no
3:
.endm

.p2align 4
.globl _x86_wide
_x86_wide:
Lwide_no:
    fmov x17, d16
    msr nzcv, x17
    mov x12, #1
    ret

Lwide_add:
    ldp x14, x15, [x7]
Lwide_add_q:
    mrs x17, nzcv
    ldp x12, x13, [x6]
    fmov d16, x17
    UNPACK x12, x13, x17
    UNPACK x14, x15, x17
    and x17, x16, #0x8000
    eor x15, x15, x17
    eor x13, x13, x16, lsr #16
    cbz x12, Ladd_zero
    cbz x14, Lwide_round_whole
    // The greater one in x12 and x13.
    and x6, x13, #0x7FFF
    and x7, x15, #0x7FFF
    cmp x12, x14
    sbcs xzr, x6, x7
    csel x16, x12, x14, hs
    csel x14, x14, x12, hs
    csel x17, x13, x15, hs
    csel x15, x15, x13, hs
    mov x12, x16
    mov x13, x17
    sub x6, x13, x15
    eor x7, x13, x15
    and x6, x6, #0x7FFF
    cmp x6, #63
    b.hi Ladd_far
    // The other one so many places to the right, in x14 and x15.
    eor x16, x6, #63
    lsl x15, x14, #1
    lsl x15, x15, x16
    lsr x14, x14, x6
Ladd_go:
    tbnz x7, #15, Ladd_less
    adds x12, x12, x14
    b.cc Lwide_round
    and x16, x15, #1
    extr x15, x12, x15, #1
    orr x15, x15, x16
    lsr x12, x12, #1
    orr x12, x12, #0x8000000000000000
    add x13, x13, #1
    b Lwide_round
Ladd_less:
    negs x15, x15
    sbc x12, x12, x14
    cbz x12, Ladd_deep
Ladd_up:
    clz x16, x12
    cbz x16, Lwide_round
    and x6, x13, #0x7FFF
    cmp x6, x16
    b.ls Lwide_no
    lsl x12, x12, x16
    lsr x6, x15, #1
    eor x7, x16, #63
    lsr x6, x6, x7
    orr x12, x12, x6
    lsl x15, x15, x16
    sub x13, x13, x16
    b Lwide_round
Ladd_deep:
    cbz x15, Lwide_nothing
    and x6, x13, #0x7FFF
    cmp x6, #64
    b.ls Lwide_no
    mov x12, x15
    mov x15, #0
    sub x13, x13, #64
    b Ladd_up
Ladd_far:
    // Behind the greater one's bits: the last of them says that there were more.
    cmp x6, #127
    b.hi 1f
    eor x16, x6, #63
    lsl x15, x14, #1
    lsl x15, x15, x16
    cmp x15, #0
    lsr x15, x14, x6
    cset x16, ne
    orr x15, x15, x16
    mov x14, #0
    b Ladd_go
1:  mov x15, #1
    mov x14, #0
    b Ladd_go
Ladd_zero:
    cbz x14, 1f
    mov x12, x14
    mov x13, x15
    b Lwide_round_whole
1:  // Two zeros: their sign if it is the same.
    and x13, x13, x15
    b Lwide_zero
Lwide_nothing:
    mov x13, #0
    // A zero with the sign of x13.
Lwide_zero:
    ubfx x13, x13, #15, #1
    lsl x12, x13, #63
    mov x13, #0x8000000000000000
    mov x14, #0
    b Lwide_put

Lwide_multiply:
    ldp x14, x15, [x7]
Lwide_multiply_q:
    mrs x17, nzcv
    ldp x12, x13, [x6]
    fmov d16, x17
    UNPACK x12, x13, x17
    UNPACK x14, x15, x17
    eor x16, x13, x15
    and x16, x16, #0x8000
    cbz x12, Lmultiply_zero
    cbz x14, Lmultiply_zero
    and x13, x13, #0x7FFF
    and x15, x15, #0x7FFF
    add x13, x13, x15
    umulh x6, x12, x14
    mul x15, x12, x14
    mov x7, #16382
    sub x13, x13, x7
    tbnz x6, #63, 1f
    adds x15, x15, x15
    adc x6, x6, x6
    sub x13, x13, #1
1:  mov x12, x6
Lwide_signed:
    // The exponent may be anything.
    sub x7, x13, #1
    cmp x7, #7, lsl #12
    b.hs Lwide_no
    orr x13, x13, x16
    b Lwide_round
Lmultiply_zero:
    mov x13, x16
    b Lwide_zero

    // The sum or the product with nothing behind its 64 bits.
Lwide_round_whole:
    mov x15, #0
    // x12, whose top bit is set, and x15 behind it, with the sign and the exponent in x13, in the form that the control
    // word's precision says.
Lwide_round:
    ubfx x7, x10, #8, #2
    cmp x7, #3
    b.ne Lround_short
    mov x14, #0
    cbz x15, Lwide_pack
    and x16, x12, #1
    mov x6, #0x8000000000000000
    sub x6, x6, x16
    mov x14, #0x20
    cmp x15, x6
    cinc x12, x12, hi
    cbnz x12, Lwide_pack
Lround_over:
    mov x12, #0x8000000000000000
    add x13, x13, #1
    b Lwide_pack
Lround_short:
    // 53 bits or 24. 1 is no precision.
    cmp x7, #1
    b.eq Lwide_no
    cmp x15, #0
    cset x16, ne
    orr x12, x12, x16
    cmp x7, #0
    mov x6, #0x7FF
    mov x16, #0xFFFFFFFFFF
    csel x6, x16, x6, eq
    mov x14, #0
    tst x12, x6
    b.eq Lwide_pack
    mov x14, #0x20
    add x16, x6, #1
    lsr x7, x6, #1
    tst x12, x16
    cinc x7, x7, ne
    adds x12, x12, x7
    bic x12, x12, x6
    b.cs Lround_over
    // To x11: as a double if it is one with an exponent that the templates take. x14 is what it raises.
Lwide_pack:
    and x16, x13, #0x7FFF
    sub x7, x16, #1
    cmp x7, #7, lsl #12
    b.hs Lwide_no
    tst x12, #0x7FF
    b.ne Lwide_put
    sub x7, x16, #3, lsl #12
    sub x7, x7, #0xE00
    cmp x7, #1024
    b.hs Lwide_put
    sub x16, x16, #3, lsl #12
    sub x16, x16, #0xC00
    ubfx x12, x12, #11, #52
    bfi x12, x16, #52, #11
    ubfx x7, x13, #15, #1
    bfi x12, x7, #63, #1
    mov x13, #0x8000000000000000
Lwide_put:
    stp x12, x13, [x11]
    orr x2, x2, x14
    fmov x17, d16
    msr nzcv, x17
    mov x12, #0
    ret

    // The operand in memory by the register's.
Lwide_divide_from:
    mrs x17, nzcv
    mov x12, x14
    mov x13, x15
    ldp x14, x15, [x6]
    b 1f
Lwide_divide:
    ldp x14, x15, [x7]
Lwide_divide_q:
    mrs x17, nzcv
    ldp x12, x13, [x6]
1:  fmov d16, x17
    UNPACK x12, x13, x17
    UNPACK x14, x15, x17
    eor x16, x13, x15
    and x16, x16, #0x8000
    cbz x14, Lwide_no
    cbz x12, Lmultiply_zero
    and x13, x13, #0x7FFF
    and x15, x15, #0x7FFF
    sub x13, x13, x15
    mov x7, #16382
    add x13, x13, x7
    fmov d17, x16
    // The first 64 bits of the quotient from x12 and x15, half of it by x14, 32 at a time.
    mov x15, #0
    cmp x12, x14
    b.lo 2f
    add x13, x13, #1
    lsl x15, x12, #63
    lsr x12, x12, #1
2:  fmov d18, x13
    lsr x7, x14, #32
    udiv x6, x12, x7
    msub x12, x6, x7, x12
    mov w17, w14
    mul x16, x6, x17
    extr x12, x12, x15, #32
    cmp x12, x16
    b.hs 3f
    sub x6, x6, #1
    adds x12, x12, x14
    b.cs 3f
    cmp x12, x16
    b.hs 3f
    sub x6, x6, #1
    add x12, x12, x14
3:  sub x12, x12, x16
    udiv x13, x12, x7
    msub x12, x13, x7, x12
    mul x16, x13, x17
    lsl x12, x12, #32
    cmp x12, x16
    b.hs 4f
    sub x13, x13, #1
    adds x12, x12, x14
    b.cs 4f
    cmp x12, x16
    b.hs 4f
    sub x13, x13, #1
    add x12, x12, x14
4:  sub x7, x12, x16
    add x12, x13, x6, lsl #32
    // What is left is less than half of the divisor, half of it or more: 0, 1, or the top bit with and without a 1.
    mov x15, #0
    cbz x7, 5f
    sub x6, x14, x7
    cmp x7, x6
    cset x15, ne
    mov x6, #0x8000000000000000
    csel x6, x6, xzr, hs
    orr x15, x15, x6
5:  fmov x13, d18
    fmov x16, d17
    b Lwide_signed

    // The root. What the host's arithmetic raises has to be x87's already, see `claim`.
Lwide_root:
    mrs x17, nzcv
    ldp x12, x13, [x6]
    fmov d16, x17
    UNPACK x12, x13, x17
    cbz x12, Lwide_zero
    tbnz x13, #15, Lwide_no
    // The square is x12 and x15: from 2^126 to 2^128, with an even exponent.
    mov x15, #0
    tbz x13, #0, 1f
    lsl x15, x12, #63
    lsr x12, x12, #1
1:  add x13, x13, #3, lsl #12
    add x13, x13, #0xFFF
    lsr x13, x13, #1
    // 53 bits of the root, and what they leave by twice the root for the rest. That may be one too few or too many.
    ucvtf d17, x12
    fsqrt d17, d17
    fcvtzu x14, d17, #32
    mul x6, x14, x14
    umulh x7, x14, x14
    subs x6, x15, x6
    sbc x7, x12, x7
    ucvtf d18, x6
    scvtf d19, x7
    mov x16, #0x43F0000000000000
    fmov d20, x16
    fmadd d18, d19, d20, d18
    ucvtf d17, x14
    fadd d17, d17, d17
    fdiv d18, d18, d17
    fcvtms x16, d18
    adds x6, x14, x16
    asr x7, x16, #63
    adcs x7, x7, xzr
    csinv x14, x6, xzr, eq
2:  mul x6, x14, x14
    umulh x7, x14, x14
    subs x6, x15, x6
    sbcs x7, x12, x7
    b.pl 3f
    sub x14, x14, #1
    b 2b
3:  // The rest is at most twice the root.
    lsl x16, x14, #1
    lsr x17, x14, #63
    cmp x16, x6
    sbcs xzr, x17, x7
    b.hs 4f
    add x14, x14, #1
    b 2b
4:  mov x12, x14
    orr x15, x6, x7
    cbz x15, Lwide_round
    // It is behind the half if the rest is more than the root.
    cmp x14, x6
    sbcs xzr, xzr, x7
    cset x15, lo
    lsl x15, x15, #63
    orr x15, x15, #1
    b Lwide_round

    // Bits 0 of x13 and x14: whether the first is less, and whether they are equal.
Lwide_compare:
    ldp x14, x15, [x7]
Lwide_compare_q:
    mrs x17, nzcv
    ldp x12, x13, [x6]
    fmov d16, x17
    UNPACK x12, x13, x17
    UNPACK x14, x15, x17
    orr x16, x12, x14
    cbz x16, 3f
    cbnz x12, 1f
    // A zero has the exponent 0, and the other's sign.
    and x13, x15, #0x8000
1:  cbnz x14, 2f
    and x15, x13, #0x8000
2:  eor x16, x13, x15
    tbnz x16, #15, 4f
    // Without their sign, which is the same: whether the first is smaller, and whether they are equal.
    eor x6, x12, x14
    orr x6, x6, x16
    cmp x12, x14
    sbcs xzr, x13, x15
    cset x16, lo
    ubfx x7, x13, #15, #1
    cmp x6, #0
    cset x14, eq
    eor x13, x16, x7
    bic x13, x13, x14
    b 5f
3:  mov x13, #0
    mov x14, #1
    b 5f
4:  ubfx x13, x13, #15, #1
    mov x14, #0
5:  fmov x17, d16
    msr nzcv, x17
    mov x12, #0
    ret

    // x14 is the first operand as a float, or as a double. It raises what it raises.
Lwide_float:
    mrs x17, nzcv
    ldp x12, x13, [x6]
    fmov d16, x17
    UNPACK x12, x13, x17
    ubfx x15, x13, #15, #1
    lsl x14, x15, #31
    cbz x12, Lfloat_done
    and x13, x13, #0x7FFF
    mov x16, #0
    mov x6, #0xFFFFFFFFFF
    tst x12, x6
    b.eq 1f
    mov x16, #0x20
    lsr x7, x6, #1
    ubfx x14, x12, #40, #1
    add x7, x7, x14
    adds x12, x12, x7
    b.cc 1f
    mov x12, #0
    add x13, x13, #1
1:  mov x7, #16256
    sub x13, x13, x7
    sub x7, x13, #1
    cmp x7, #254
    b.hs Lwide_no
    ubfx x14, x12, #40, #23
    bfi x14, x13, #23, #8
    bfi x14, x15, #31, #1
    b Lfloat_raise
Lwide_double:
    mrs x17, nzcv
    ldp x12, x13, [x6]
    fmov d16, x17
    mov x14, x12
    tbnz x13, #63, Lfloat_done
    UNPACK x12, x13, x17
    ubfx x15, x13, #15, #1
    lsl x14, x15, #63
    cbz x12, Lfloat_done
    and x13, x13, #0x7FFF
    mov x16, #0
    tst x12, #0x7FF
    b.eq 1f
    mov x16, #0x20
    ubfx x14, x12, #11, #1
    add x14, x14, #0x3FF
    adds x12, x12, x14
    b.cc 1f
    mov x12, #0
    add x13, x13, #1
1:  sub x13, x13, #3, lsl #12
    sub x13, x13, #0xC00
    sub x7, x13, #1
    cmp x7, #2046
    b.hs Lwide_no
    ubfx x14, x12, #11, #52
    bfi x14, x13, #52, #11
    bfi x14, x15, #63, #1
Lfloat_raise:
    orr x2, x2, x16
Lfloat_done:
    fmov x17, d16
    msr nzcv, x17
    mov x12, #0
    ret

    // x14 is the first operand as a whole number below 2^62: the nearest, or the next to 0 if x16 isn't 0. x15 is what it
    // raises, for the caller to put in x2.
Lwide_whole:
    mrs x17, nzcv
    ldp x12, x13, [x6]
    fmov d16, x17
    UNPACK x12, x13, x17
    mov x14, #0
    mov x15, #0
    cbz x12, Lfloat_done
    and x6, x13, #0x7FFF
    // How many bits are behind the point: from 2 to 63, or all of them.
    mov x7, #16446
    subs x6, x7, x6
    b.mi Lwide_no
    cmp x6, #2
    b.lo Lwide_no
    cmp x6, #64
    b.hi 2f
    b.eq 3f
    lsr x14, x12, x6
    neg x7, x6
    lsl x15, x12, x7
    b 4f
2:  // Less than half.
    mov x15, #1
    b 4f
3:  mov x15, x12
4:  // x14, and x15 behind the point.
    cbz x15, 5f
    cbnz x16, 6f
    and x7, x14, #1
    mov x6, #0x8000000000000000
    sub x6, x6, x7
    cmp x15, x6
    cinc x14, x14, hi
6:  mov x15, #0x20
5:  tbz x13, #15, Lfloat_done
    neg x14, x14
    b Lfloat_done

    // x12 and x13, any 80 bits, to x11.
Lwide_take:
    mrs x17, nzcv
    fmov d16, x17
    mov x14, #0
    and x16, x13, #0x7FFF
    orr x7, x12, x16
    cbz x7, Lwide_zero
    tbz x12, #63, Lwide_put
    sub x7, x16, #1
    cmp x7, #7, lsl #12
    b.hs Lwide_put
    b Lwide_pack
    // The first operand in 80 bits in x12 and x13.
Lwide_give:
    ldp x12, x13, [x6]
    tbz x13, #63, 1f
    lsl x14, x12, #1
    lsr x13, x12, #63
    lsl x13, x13, #15
    cbnz x14, 2f
    mov x12, #0
1:  ret
2:  ubfx x14, x12, #52, #11
    add x14, x14, #3, lsl #12
    add x14, x14, #0xC00
    orr x13, x13, x14
    lsl x12, x12, #11
    orr x12, x12, #0x8000000000000000
    ret

    // Goes to \many if the mask in x7 has 8 runs of ones or more, with the operands in d24 and d25.
.macro RUNS many
    bic x14, x7, x7, lsl #1
    fmov d26, x14
    cnt v26.8b, v26.8b
    addv b26, v26.8b
    fmov w14, s26
    fmov d24, x6
    fmov d25, x7
    lsr x14, x14, #3
    cbnz x14, \many
.endm
    // The bits of the mask in d26 that have an odd number of zeros below them, of those that d27 marks, in d31: they move by
    // 1, 2, 4 and so on to 32 places, one turn for each. d27 has the zeros that count for the next turn then, and d26 the mask
    // moved. d30 is all ones, times which without carries each bit is the parity of all up to it.
.macro MOVERS places
    pmull v28.1q, v27.1d, v30.1d
    and v31.8b, v28.8b, v26.8b
    bic v27.8b, v27.8b, v28.8b
    eor v26.8b, v26.8b, v31.8b
    ushr d28, d31, #\places
    orr v26.8b, v26.8b, v28.8b
.endm
.macro CLOSE places
    MOVERS \places
    and v31.8b, v31.8b, v24.8b
    eor v24.8b, v24.8b, v31.8b
    ushr d31, d31, #\places
    orr v24.8b, v24.8b, v31.8b
.endm
.macro OPEN places, movers
    fmov d31, \movers
    shl d28, d24, #\places
    bit v24.8b, v28.8b, v31.8b
.endm
Lgather_many:
    and v24.8b, v24.8b, v25.8b
    fmov d26, d25
    mvn v27.8b, v25.8b
    shl d27, d27, #1
    movi d30, #0xFFFFFFFFFFFFFFFF
    CLOSE 1
    CLOSE 2
    CLOSE 4
    CLOSE 8
    CLOSE 16
    CLOSE 32
    fmov x12, d24
    ret
Ldeposit_many:
    fmov d26, d25
    mvn v27.8b, v25.8b
    shl d27, d27, #1
    movi d30, #0xFFFFFFFFFFFFFFFF
    MOVERS 1
    fmov x6, d31
    MOVERS 2
    fmov x7, d31
    MOVERS 4
    fmov x12, d31
    MOVERS 8
    fmov x13, d31
    MOVERS 16
    fmov x14, d31
    MOVERS 32
    fmov x15, d31
    OPEN 32, x15
    OPEN 16, x14
    OPEN 8, x13
    OPEN 4, x12
    OPEN 2, x7
    OPEN 1, x6
    and v24.8b, v24.8b, v25.8b
    fmov x12, d24
    ret

    // pext: the bits of x6 that the mask in x7 has, side by side in x12. One turn for each run of ones in the mask, which goes
    // to its bottom first. These two change nothing but x6, x7, x12 to x15 and v24 to v31 without v29, and not the flags.
Lwide_gather:
    RUNS Lgather_many
    mov x12, #0
    mov x13, #0
    cbz x7, 2f
1:  rbit x14, x7
    clz x14, x14
    lsr x7, x7, x14
    lsr x6, x6, x14
    add x15, x7, #1
    bic x14, x7, x15
    and x14, x6, x14
    lsl x14, x14, x13
    orr x12, x12, x14
    and x7, x7, x15
    rbit x15, x15
    clz x15, x15
    add x13, x13, x15
    cbnz x7, 1b
2:  ret
    // pdep: the lowest bits of x6 where the mask in x7 has ones, in x12.
Lwide_deposit:
    RUNS Ldeposit_many
    mov x12, #0
    cbz x7, 2f
1:  rbit x13, x7
    clz x13, x13
    lsl x14, x6, x13
    neg x15, x7
    and x15, x15, x7
    // Past the run, whose ones the sum hasn't.
    add x15, x15, x7
    and x14, x14, x7
    bic x14, x14, x15
    orr x12, x12, x14
    and x7, x7, x15
    rbit x15, x15
    clz x15, x15
    sub x15, x15, x13
    lsr x6, x6, x15
    cbnz x7, 1b
2:  ret
    // SSE's arithmetic on the numbers that the templates don't take themselves, on a processor without FEAT_AFP: a denormal
    // operand, a NaN or an infinity, and those near the least normal number, see `odd` in `src/translate.rt`. The operands are in
    // v24 and v25, all lanes of them, and the result comes in v24. As above x12 to x15 and x30 are free, and v26 to v28, v30 and v31;
    // the flags stay. FPCR is 0, and MXCSR masks all and rounds to the nearest. Where x12 isn't 0 then, nothing is raised, and the
    // interpreter runs the instruction: a result that rounds up to the least normal number, of which only x86 says that it was tiny.

    // Ones in the lanes of `d` where `n` is a denormal. v31 changes.
.macro TINY d, n, T, E
    shl \d\().\T, \n\().\T, #1
    ushr v31.\T, \d\().\T, #\E
    cmeq v31.\T, v31.\T, #0
    cmtst \d\().\T, \d\().\T, \d\().\T
    and \d\().16b, \d\().16b, v31.16b
.endm
    // All but the sign of `n` made 0 in the lanes of `m`, which changes.
.macro DROP n, m, T
    ushr \m\().\T, \m\().\T, #1
    bic \n\().16b, \n\().16b, \m\().16b
.endm
    // Not 0 if any bit of `v` is set.
.macro ANY x, v
    umaxp v31.4s, \v\().4s, \v\().4s
    fmov \x, d31
.endm
    // Only bit `at` of each lane, which has `last` as its last.
.macro ONE_BIT d, T, last, at
    movi \d\().16b, #0xFF
    shl \d\().\T, \d\().\T, #\last
    ushr \d\().\T, \d\().\T, #(\last - \at)
.endm
    // x86's NaN in the lanes of v24 that aren't numbers, which v27 has zeros for: the first operand in v30 if it is one, or the
    // second in v25, made quiet, or else the one that stands for no result. v28 and v31 change.
.macro NANS T, last, quiet
    movi v31.16b, #0xFF
    shl v31.\T, v31.\T, #\quiet
    fcmeq v28.\T, v25.\T, v25.\T
    bif v31.16b, v25.16b, v28.16b
    fcmeq v28.\T, v30.\T, v30.\T
    bif v31.16b, v30.16b, v28.16b
    bif v24.16b, v31.16b, v27.16b
    ONE_BIT v31, \T, \last, \quiet
    bic v31.16b, v31.16b, v27.16b
    orr v24.16b, v24.16b, v31.16b
.endm
    // The end of a routine with a result in v24 of lanes like `T`, whose MXCSR is in x13: tiny results, where `near` says that one
    // can round up to the least normal number. x15 is FPSR from before, and `again` the operation once more, to v31.
.macro SMALL T, E, last, near, again:vararg
    TINY v26, v24, \T, \E
.if \near
    ONE_BIT v27, \T, \last, \E
    shl v28.\T, v24.\T, #1
    cmeq v27.\T, v27.\T, v28.\T
    ANY x14, v27
    cbnz x14, 5f
.endif
4:  ANY x14, v26
    cbz x14, 6f
    tbz x13, #15, 6f
    DROP v24, v26, \T
    orr x13, x13, #0x30
    str x13, [x28, #0xA0]
6:  mov x12, #0
    ret
.if \near
    // An exact one is as it is.
5:  msr fpsr, xzr
    \again
    mrs x14, fpsr
    tbnz x14, #4, 7f
    orr x15, x15, x14
    msr fpsr, x15
    b 4b
7:  msr fpsr, x15
    mov x12, #1
    ret
.endif
.endm

.macro ODD name, op, T, E, last, quiet, near, divides, root
\name:
    ldr x13, [x28, #0xA0]
    TINY v26, v24, \T, \E
    TINY v27, v25, \T, \E
    tbz x13, #6, 1f
    DROP v24, v26, \T
    DROP v25, v27, \T
    movi v26.2d, #0
    movi v27.2d, #0
1:  orr v26.16b, v26.16b, v27.16b
    mrs x15, fpsr
    mov v30.16b, v24.16b
.if \root
    \op v24.\T, v25.\T
.else
    \op v24.\T, v30.\T, v25.\T
.endif
    // A denormal is told of unless there is no result, or that of a division by 0.
    fcmeq v27.\T, v24.\T, v24.\T
    and v26.16b, v26.16b, v27.16b
.if \divides
    fcmeq v28.\T, v25.\T, #0.0
    bic v26.16b, v26.16b, v28.16b
.endif
    ANY x14, v26
    cbz x14, 2f
    orr x13, x13, #2
    str x13, [x28, #0xA0]
2:  mvn v28.16b, v27.16b
    ANY x14, v28
    cbz x14, 3f
    NANS \T, \last, \quiet
3:  SMALL \T, \E, \last, \near, \op v31.\T, v30.\T, v25.\T
.endm
    ODD Lodd_add_s, fadd, 4s, 24, 31, 22, 0, 0, 0
    ODD Lodd_add_d, fadd, 2d, 53, 63, 51, 0, 0, 0
    ODD Lodd_subtract_s, fsub, 4s, 24, 31, 22, 0, 0, 0
    ODD Lodd_subtract_d, fsub, 2d, 53, 63, 51, 0, 0, 0
    ODD Lodd_multiply_s, fmul, 4s, 24, 31, 22, 1, 0, 0
    ODD Lodd_multiply_d, fmul, 2d, 53, 63, 51, 1, 0, 0
    ODD Lodd_divide_s, fdiv, 4s, 24, 31, 22, 1, 1, 0
    ODD Lodd_divide_d, fdiv, 2d, 53, 63, 51, 1, 1, 0
    ODD Lodd_root_s, fsqrt, 4s, 24, 31, 22, 0, 0, 1
    ODD Lodd_root_d, fsqrt, 2d, 53, 63, 51, 0, 0, 1

    // The operands alone, as what only reads them has them: denormals as 0, or told of where neither is a NaN.
.macro ODD_READ name, T, E, tells
\name:
    ldr x13, [x28, #0xA0]
    TINY v26, v24, \T, \E
    TINY v27, v25, \T, \E
    tbz x13, #6, 1f
    DROP v24, v26, \T
    DROP v25, v27, \T
    ret
1:
.if \tells
    orr v26.16b, v26.16b, v27.16b
    fcmeq v27.\T, v24.\T, v24.\T
    fcmeq v28.\T, v25.\T, v25.\T
    and v26.16b, v26.16b, v27.16b
    and v26.16b, v26.16b, v28.16b
    ANY x14, v26
    cbz x14, 2f
    orr x13, x13, #2
    str x13, [x28, #0xA0]
2:
.endif
    ret
.endm
    ODD_READ Lodd_read_s, 4s, 24, 1
    ODD_READ Lodd_read_d, 2d, 53, 1
    ODD_READ Lodd_zero_s, 4s, 24, 0
    ODD_READ Lodd_zero_d, 2d, 53, 0

    // The two doubles in v25 as floats, with zeros above them.
Lodd_narrow:
    ldr x13, [x28, #0xA0]
    TINY v26, v25, 2d, 53
    tbz x13, #6, 1f
    DROP v25, v26, 2d
    movi v26.2d, #0
1:  mrs x15, fpsr
    fcvtn v24.2s, v25.2d
    ANY x14, v26
    cbz x14, 3f
    orr x13, x13, #2
    str x13, [x28, #0xA0]
3:  SMALL 4s, 24, 31, 1, fcvtn v31.2s, v25.2d

    // rcpps and rsqrtps of v25. They raise nothing, and take and give 0 for denormals whatever MXCSR says.
.macro ODD_ESTIMATE name, root
\name:
    mrs x15, fpsr
    mov x14, #0x1000000
    msr fpcr, x14
    fmov v26.4s, #1.0
.if \root
    fsqrt v24.4s, v25.4s
    fdiv v24.4s, v26.4s, v24.4s
.else
    fdiv v24.4s, v26.4s, v25.4s
.endif
    msr fpcr, xzr
    mov v30.16b, v25.16b
    fcmeq v27.4s, v24.4s, v24.4s
    NANS 4s, 31, 22
    msr fpsr, x15
    // 12 bits of what is a number.
    shl v26.4s, v24.4s, #1
    movi v28.4s, #0xFF, lsl #24
    cmhs v28.4s, v26.4s, v28.4s
    srshr v26.4s, v24.4s, #11
    shl v26.4s, v26.4s, #11
    bif v24.16b, v26.16b, v28.16b
    ret
.endm
    ODD_ESTIMATE Lodd_reciprocal, 0
    ODD_ESTIMATE Lodd_reciprocal_root, 1

    // v24 × v25 + v28, whose signs are turned already. NaNs are the interpreter's, which knows them as they were.
.macro ODD_FUSED name, T, E, last
\name:
    ldr x13, [x28, #0xA0]
    TINY v26, v24, \T, \E
    TINY v27, v25, \T, \E
    TINY v30, v28, \T, \E
    tbz x13, #6, 1f
    DROP v24, v26, \T
    DROP v25, v27, \T
    DROP v28, v30, \T
    movi v26.2d, #0
    b 2f
1:  orr v26.16b, v26.16b, v27.16b
    orr v26.16b, v26.16b, v30.16b
2:  mrs x15, fpsr
    mov v30.16b, v28.16b
    fmla v30.\T, v24.\T, v25.\T
    fcmeq v27.\T, v30.\T, v30.\T
    mvn v27.16b, v27.16b
    ONE_BIT v31, \T, \last, \E
    shl v28.\T, v30.\T, #1
    cmeq v28.\T, v28.\T, v31.\T
    orr v27.16b, v27.16b, v28.16b
    ANY x14, v27
    cbnz x14, 7f
    mov v24.16b, v30.16b
    ANY x14, v26
    cbz x14, 3f
    orr x13, x13, #2
    str x13, [x28, #0xA0]
3:  SMALL \T, \E, \last, 0
7:  msr fpsr, x15
    mov x12, #1
    ret
.endm
    ODD_FUSED Lodd_fused_s, 4s, 24, 31
    ODD_FUSED Lodd_fused_d, 2d, 53, 63
Lwide_end:

.p2align 3
.globl _x86_wide_table
_x86_wide_table:
    .long Lwide_add - _x86_wide, Lwide_add_q - _x86_wide, Lwide_multiply - _x86_wide, Lwide_multiply_q - _x86_wide
    .long Lwide_divide - _x86_wide, Lwide_divide_q - _x86_wide, Lwide_divide_from - _x86_wide
    .long Lwide_compare - _x86_wide, Lwide_compare_q - _x86_wide
    .long Lwide_float - _x86_wide, Lwide_double - _x86_wide, Lwide_whole - _x86_wide
    .long Lwide_take - _x86_wide, Lwide_give - _x86_wide, Lwide_root - _x86_wide
    .long Lwide_gather - _x86_wide, Lwide_deposit - _x86_wide
    .long Lodd_add_s - _x86_wide, Lodd_add_d - _x86_wide, Lodd_subtract_s - _x86_wide, Lodd_subtract_d - _x86_wide
    .long Lodd_multiply_s - _x86_wide, Lodd_multiply_d - _x86_wide, Lodd_divide_s - _x86_wide, Lodd_divide_d - _x86_wide
    .long Lodd_root_s - _x86_wide, Lodd_root_d - _x86_wide, Lodd_read_s - _x86_wide, Lodd_read_d - _x86_wide
    .long Lodd_zero_s - _x86_wide, Lodd_zero_d - _x86_wide, Lodd_narrow - _x86_wide, Lodd_reciprocal - _x86_wide
    .long Lodd_reciprocal_root - _x86_wide, Lodd_fused_s - _x86_wide, Lodd_fused_d - _x86_wide
    .long Lwide_end - _x86_wide
.p2align 2

// x86_host_wide(): the routines, and x86_host_wide_at(i): where the one of number `i` starts, or their end.
.globl _x86_host_wide
_x86_host_wide:
    adrp x0, _x86_wide@PAGE
    add x0, x0, _x86_wide@PAGEOFF
    ret
.globl _x86_host_wide_at
_x86_host_wide_at:
    adrp x1, _x86_wide_table@PAGE
    add x1, x1, _x86_wide_table@PAGEOFF
    ldr w0, [x1, x0, lsl #2]
    ret
