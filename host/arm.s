// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// ARM64 programs, whose code the Mac's processor runs as it is. dispatch.s calls mast_arm_run where it calls the
// translator for others.
//
// The functions of the API know one convention, that of x64. So a call of an ARM64 program is brought into its form: the
// first four arguments into RCX, RDX, R8 and R9 or XMM0 to XMM3, and a frame below the guest's stack pointer, where RSP
// is then:
//
//     RSP + 0     where the call returns to, x30
//     RSP + 8     the stack pointer after it: x64 has the first argument's home there, which nothing here uses
//     RSP + 40    the fifth to the eighth argument, x4 to x7
//     RSP + 72    the guest's stack pointer, where its convention has the ninth, as that of x64 has
//
// An ARM64 program passes arguments of any number in the same places, and a va_list walks over 8 bytes at a time, as for x64.
// Only real numbers are counted apart: mast_arm_arrange puts those right.
//
// Windows' programs have the TEB in x18, which the Mac lets a thread keep once it says so. No function of the Mac's runs
// while it does, and the signal handler in arm.c calls none.

#include "host/state.h"
#include "host/arm.h"

.text
.p2align 2

// Pairs reach no further than 504 bytes: from here on, all of them are near enough.
#define A 0x800

.macro general_from base
    add x10, \base, #A
    ldp x19, x20, [x10, #(A_X - A + 8 * 19)]
    ldp x21, x22, [x10, #(A_X - A + 8 * 21)]
    ldp x23, x24, [x10, #(A_X - A + 8 * 23)]
    ldp x25, x26, [x10, #(A_X - A + 8 * 25)]
    ldp x27, x28, [x10, #(A_X - A + 8 * 27)]
    ldr x29, [x10, #(A_X - A + 8 * 29)]
    ldr d8, [x10, #(A_V - A + 16 * 8)]
    ldr d9, [x10, #(A_V - A + 16 * 9)]
    ldr d10, [x10, #(A_V - A + 16 * 10)]
    ldr d11, [x10, #(A_V - A + 16 * 11)]
    ldr d12, [x10, #(A_V - A + 16 * 12)]
    ldr d13, [x10, #(A_V - A + 16 * 13)]
    ldr d14, [x10, #(A_V - A + 16 * 14)]
    ldr d15, [x10, #(A_V - A + 16 * 15)]
    ldp x10, x11, [x10, #(A_FPCR - A)]
    msr fpcr, x10
    msr fpsr, x11
.endm

// mast_arm_run(thread, unused): runs the guest until something stops it, and gives what, one of STOP_.
.globl _mast_arm_run
_mast_arm_run:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    mov x19, x0
    ldr x9, [x19, #A_READY]
    cbz x9, Lready
1:  mov x9, sp
    str x9, [x19, #A_HOST]
    ldr x9, [x19, #THREAD_ARM_HOW]
    cmp x9, #ARM_SERVED
    b.eq Lserved
2:  mov w0, #1
    bl _os_set_custom_x18_abi_enabled
    ldr x18, [x19, #0x308]
    mov x9, #1
    str x9, [x19, #A_RUNS]
// From here until the guest runs, a signal that wants the thread to stop sends it to Lagain, and it stops: nothing of its
// records has changed.
.globl _mast_arm_enters
_mast_arm_enters:
    ldr x9, [x19, #THREAD_SAFEPOINT]
    cbnz x9, _mast_arm_again
    ldr x9, [x19, #THREAD_ARM_HOW]
    cmp x9, #ARM_BEGINS
    b.eq Lbegins
    b.hi Lwhole

    // The return of a call.
    mov x9, x19
    ldr x16, [x9, #RSP]
    ldp x30, x17, [x16]
    general_from x9
    ldr x0, [x9, #RAX]
    ldr q0, [x9, #XMM0]
    mov sp, x17
    ret

    // A function of the guest's that Mast calls.
Lbegins:
    mov x9, x19
    ldr x16, [x9, #RSP]
    ldr x30, [x16]
    ldp x4, x5, [x16, #40]
    ldp x6, x7, [x16, #56]
    ldr x17, [x9, #RIP]
    general_from x9
    ldp x0, x1, [x9, #RCX]
    ldp x2, x3, [x9, #0x40]
    ldp q0, q1, [x9, #XMM0]
    ldp q2, q3, [x9, #(XMM0 + 32)]
    add x9, x9, #A
    ldp q4, q5, [x9, #(A_V - A + 16 * 4)]
    ldp q6, q7, [x9, #(A_V - A + 16 * 6)]
    add x16, x16, #FRAME_BELOW
    mov sp, x16
    br x17

    // All registers at once, which only the return from a signal can do: the handler fills them in.
Lwhole:
.globl _mast_arm_filled
_mast_arm_filled:
    udf #0x4D41
.globl _mast_arm_entered
_mast_arm_entered:

.globl _mast_arm_again
_mast_arm_again:
    ldr x19, [x18, #TEB_THREAD]
    mov x0, #STOP_SAFEPOINT
    b _mast_arm_left

Lready:
    mov x0, x19
    bl _mast_arm_ready
    b 1b
Lserved:
    // What the service gave is in x0, and the program goes on after its instruction, where A_PC is already.
    ldr x9, [x19, #RAX]
    str x9, [x19, #A_X]
    mov x9, #ARM_WHOLE
    str x9, [x19, #THREAD_ARM_HOW]
    b 2b

// Out of the guest, with the stop in x0 and the thread in x19.
.globl _mast_arm_left
_mast_arm_left:
    str xzr, [x19, #A_RUNS]
    ldr x9, [x19, #A_HOST]
    mov sp, x9
    mov x29, sp
    msr fpcr, xzr
    mov x20, x0
    mov w0, #0
    bl _os_set_custom_x18_abi_enabled
    mov x0, x20
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #32
    ret

// Every stub of an ARM64 program's DLLs jumps here, with its own address in x17 and its number three words after that.
.globl _mast_arm_entry
_mast_arm_entry:
    ldr x16, [x18, #TEB_THREAD]
    ldr x9, [x16, #A_RUNS]
    cbz x9, Lnatives
    add x9, x16, #A
    stp x0, x1, [x9, #(A_X - A + 8 * 0)]
    stp x2, x3, [x9, #(A_X - A + 8 * 2)]
    stp x4, x5, [x9, #(A_X - A + 8 * 4)]
    stp x6, x7, [x9, #(A_X - A + 8 * 6)]
    str x8, [x9, #(A_X - A + 64)]
    stp x19, x20, [x9, #(A_X - A + 8 * 19)]
    stp x21, x22, [x9, #(A_X - A + 8 * 21)]
    stp x23, x24, [x9, #(A_X - A + 8 * 23)]
    stp x25, x26, [x9, #(A_X - A + 8 * 25)]
    stp x27, x28, [x9, #(A_X - A + 8 * 27)]
    stp x29, x30, [x9, #(A_X - A + 8 * 29)]
    mov x19, x16
    stp q0, q1, [x9, #(A_V - A + 16 * 0)]
    stp q2, q3, [x9, #(A_V - A + 16 * 2)]
    stp q4, q5, [x9, #(A_V - A + 16 * 4)]
    stp q6, q7, [x9, #(A_V - A + 16 * 6)]
    str d8, [x9, #(A_V - A + 16 * 8)]
    str d9, [x9, #(A_V - A + 16 * 9)]
    str d10, [x9, #(A_V - A + 16 * 10)]
    str d11, [x9, #(A_V - A + 16 * 11)]
    str d12, [x9, #(A_V - A + 16 * 12)]
    str d13, [x9, #(A_V - A + 16 * 13)]
    str d14, [x9, #(A_V - A + 16 * 14)]
    str d15, [x9, #(A_V - A + 16 * 15)]
    mrs x10, fpcr
    mrs x11, fpsr
    stp x10, x11, [x9, #(A_FPCR - A)]
    mov x10, sp
    stp x10, x17, [x9, #(A_SP - A)]
    mov x9, x10
    str x17, [x19, #RIP]
    ldr w11, [x17, #12]
    str x11, [x19, #RAX]
    stp x0, x1, [x19, #RCX]
    stp x2, x3, [x19, #0x40]
    str x0, [x19, #R10]
    stp q0, q1, [x19, #XMM0]
    stp q2, q3, [x19, #(XMM0 + 32)]
    // The end of a run: the stack is as after an x64 function's return.
    mov w10, #0x80000000
    cmp w11, w10
    b.eq 3f
    // The frame below the stack pointer. Memory of the thread's stack that it used before needs no look.
    sub x12, x9, #FRAME_BELOW
    ldr x10, [x18, #0x10]
    cmp x12, x10
    b.lo 4f
    ldr x10, [x18, #8]
    cmp x9, x10
    b.hi 4f
2:  str x12, [x19, #RSP]
    stp x30, x9, [x12]
    stp x4, x5, [x12, #40]
    stp x6, x7, [x12, #56]
    str xzr, [x19, #THREAD_ARM_HOW]
    // Real numbers among the arguments, of one of Mast's own functions.
    tbz w11, #31, 5f
    and w10, w11, #0x7FFFFFFF
    adrp x12, _mast_arm_shapes@PAGE
    add x12, x12, _mast_arm_shapes@PAGEOFF
    ldr x12, [x12, x10, lsl #3]
    cbnz x12, 6f
5:  mov x0, #STOP_SYSCALL
    b _mast_arm_left
3:  sub x12, x9, #(FRAME_BELOW - 8)
    str x12, [x19, #RSP]
    str xzr, [x19, #THREAD_ARM_HOW]
    b 5b
    // Another stack, or the next page of this one, which isn't there yet: the page table says which.
4:  str x12, [x19, #A_WHAT]
    b 7f
6:  str x12, [x19, #A_WHAT]
    mov x0, #STOP_SYSCALL
    adr x9, Larrange
    b 8f
7:  adr x9, Lother
8:  str x9, [x19, #A_LATER]
    // C code sees to it, after the guest is left.
    str xzr, [x19, #A_RUNS]
    ldr x9, [x19, #A_HOST]
    mov sp, x9
    mov x29, sp
    msr fpcr, xzr
    mov w0, #0
    bl _os_set_custom_x18_abi_enabled
    mov x0, x19
    ldr x1, [x19, #A_WHAT]
    ldr x9, [x19, #A_LATER]
    blr x9
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #32
    ret
    // Native code called a function of the program's by its own address, which nothing had told Mast of, see on_fault in
    // bridge.c. What that function calls is brought here as if native code called it.
Lnatives:
    mov x16, x17
    b _mast_guest_entry
Lother: b _mast_arm_other_stack
Larrange: b _mast_arm_arrange
.globl _mast_arm_end
_mast_arm_end:
