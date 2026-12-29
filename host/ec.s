// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// ARM64EC code: ARM64 code of x86-64 programs, which the Mac's processor runs as it is, beside code that is translated.
//
// Such code knows itself to be a part of an x86-64 program. Microsoft's "Overview of ARM64EC ABI conventions" says which register
// of x86-64's each of its registers is, so a thread's records are those of an x86-64 one whichever code it is in: all that
// looks at them, from exceptions to GetThreadContext, sees one CONTEXT. The eight registers without a partner of their own are
// in those of x87, as that page has it.
//
//     x0 rcx   x1 rdx   x2 r8    x3 r9    x4 r10   x5 r11   x8 rax   x19 r12  x20 r13  x21 r14  x22 r15
//     x25 rsi  x26 rdi  x27 rbx  x29 rbp  sp rsp   v0-v15 xmm0-xmm15   x18 the TEB
//     x30 mm0  x6 mm1   x7 mm2   x9 mm3   x10 mm4  x11 mm5  x12 mm6  x15 mm7
//     x16 and x17 the upper 16 bits of mm0 to mm3 and of mm4 to mm7
//
// mast_ec_run stands where x86_run does. mast_ec_next in ec.c runs translated code until that gets to ARM64EC code, by a call or a
// return, and then it is entered here. It leaves by the helpers below, whose addresses the loader writes into the
// image, or by a signal.

#include "host/state.h"
#include "host/arm.h"
#include "host/ec.h"

.text
.p2align 2

// mast_ec_run(thread, unused): runs the program until something stops it, and gives what, one of STOP_.
.globl _mast_ec_run
_mast_ec_run:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    mov x19, x0
    ldr x9, [x19, #E_READY]
    cbnz x9, 1f
    bl _mast_ec_ready
1:
Lnext:
    mov x0, x19
    bl _mast_ec_next
    cbnz x0, Lout
    // Each time: translated code may have called the API since, and that a function of the program's, whose run set its own.
    mov x9, sp
    str x9, [x19, #E_HOST]
    mov w0, #1
    bl _os_set_custom_x18_abi_enabled
    ldr x18, [x19, #0x308]
    mov x9, #1
    str x9, [x19, #E_RUNS]
// From here until the program's code runs, a signal that wants the thread to stop sends it to Lagain, and nothing of its records
// has changed.
.globl _mast_ec_enters
_mast_ec_enters:
    ldr x9, [x19, #THREAD_SAFEPOINT]
    cbnz x9, _mast_ec_again
    ldr x9, [x19, #THREAD_ARM_HOW]
    cmp x9, #EC_WHOLE
    b.eq Lwhole
    add x9, x19, #(E_FPCR & ~0xFFF)
    ldp x10, x11, [x9, #(E_FPCR & 0xFFF)]
    msr fpcr, x10
    msr fpsr, x11
    ldp q0, q1, [x19, #(XMM0 + 32 * 0)]
    ldp q2, q3, [x19, #(XMM0 + 32 * 1)]
    ldp q4, q5, [x19, #(XMM0 + 32 * 2)]
    ldp q6, q7, [x19, #(XMM0 + 32 * 3)]
    ldp q8, q9, [x19, #(XMM0 + 32 * 4)]
    ldp q10, q11, [x19, #(XMM0 + 32 * 5)]
    ldp q12, q13, [x19, #(XMM0 + 32 * 6)]
    ldp q14, q15, [x19, #(XMM0 + 32 * 7)]
    ldp x0, x1, [x19, #RCX]
    ldp x2, x3, [x19, #0x40]
    ldp x4, x5, [x19, #R10]
    ldr x8, [x19, #RAX]
    ldr x30, [x19, #X87_AT(0)]
    ldr x6, [x19, #X87_AT(1)]
    ldr x7, [x19, #X87_AT(2)]
    ldr x9, [x19, #X87_AT(3)]
    ldr x10, [x19, #X87_AT(4)]
    ldr x11, [x19, #X87_AT(5)]
    ldr x12, [x19, #X87_AT(6)]
    ldr x15, [x19, #X87_AT(7)]
    ldr x27, [x19, #0x18]
    ldp x17, x29, [x19, #RSP]
    mov sp, x17
    ldp x25, x26, [x19, #0x30]
    ldr x16, [x19, #RIP]
    ldp x21, x22, [x19, #0x70]
    ldp x19, x20, [x19, #0x60]
    br x16

    // All registers at once, which only the return from a signal can do: the handler fills them in.
Lwhole:
.globl _mast_ec_filled
_mast_ec_filled:
    udf #0x4D45
.globl _mast_ec_entered
_mast_ec_entered:

// The helpers. The program's code may be stopped in them as anywhere else, up to mast_ec_again.
.globl _mast_ec_helpers
_mast_ec_helpers:

// __os_arm64x_check_icall and __os_arm64x_check_icall_cfg: x11 is a function's address, and x10 a thunk that calls an x86-64
// one of its kind. An ARM64EC function stays in x11. Else x9 gets the address, and x11 the thunk. No register that an argument may
// be in changes. __os_arm64x_check_call has an ARM64EC function in x9 and what stands for it in x86-64 code in x11: as long as
// nobody has changed the latter, it leads to the former.
.globl _mast_ec_check
_mast_ec_check:
    adrp x16, _mast_ec_map@PAGE
    ldr x16, [x16, _mast_ec_map@PAGEOFF]
    lsr x9, x11, #47
    cbnz x9, Lplain
    lsr x17, x11, #15
    ldrb w17, [x16, x17]
    ubfx x9, x11, #12, #3
    lsr w17, w17, w9
    tbz w17, #0, 1f
    ret
    // The x86-64 stand-in that a linker makes for an ARM64EC function that others find by its name:
    // mov rax, rsp; mov [rax+20h], rbx; push rbp; pop rbp; jmp. Nobody may have changed it. A page that isn't there is no such.
.globl _mast_ec_looks
_mast_ec_looks:
1:  ldr x17, [x11]
    movz x9, #0x8B48
    movk x9, #0x48C4, lsl #16
    movk x9, #0x5889, lsl #32
    movk x9, #0x5520, lsl #48
    cmp x17, x9
    b.ne Lplain
    ldr x17, [x11, #6]
.globl _mast_ec_looked
_mast_ec_looked:
    // 20h 55h 5Dh E9h, and then where to, from the end.
    movz w9, #0x5520
    movk w9, #0xE95D, lsl #16
    cmp w17, w9
    b.ne Lplain
    asr x17, x17, #32
    add x17, x17, x11
    add x17, x17, #14
    lsr x9, x17, #47
    cbnz x9, Lplain
    lsr x9, x17, #15
    ldrb w9, [x16, x9]
    ubfx x16, x17, #12, #3
    lsr w9, w9, w16
    tbz w9, #0, Lplain
    mov x11, x17
    ret
.globl _mast_ec_plain
_mast_ec_plain:
Lplain:
    mov x9, x11
    mov x11, x10
    // A compiler that calls memcpy and the like on its own account has no thunk for them, as Windows has ARM64EC code there. They get one
    // that does for any function whose arguments are all in registers of one sort, or on the stack.
    lsr x17, x11, #47
    cbnz x17, 1f
    adrp x16, _mast_ec_map@PAGE
    ldr x16, [x16, _mast_ec_map@PAGEOFF]
    lsr x17, x11, #15
    ldrb w17, [x16, x17]
    ubfx x16, x11, #12, #3
    lsr w17, w17, w16
    tbz w17, #0, 1f
    ret
1:  adrp x11, _mast_ec_thunk@PAGE
    ldr x11, [x11, _mast_ec_thunk@PAGEOFF]
    ret

// That thunk, of which the program's memory has a copy. The runtime knows its frame, see `ec::step`.
.globl _mast_ec_thunk_begins
_mast_ec_thunk_begins:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    sub sp, sp, #(32 + 64)
    ldp x16, x17, [x29, #16]
    stp x16, x17, [sp, #32]
    ldp x16, x17, [x29, #32]
    stp x16, x17, [sp, #48]
    ldp x16, x17, [x29, #48]
    stp x16, x17, [sp, #64]
    ldp x16, x17, [x29, #64]
    stp x16, x17, [sp, #80]
    ldr x16, 1f
    blr x16
.globl _mast_ec_thunk_returns
_mast_ec_thunk_returns:
    mov x0, x8
    mov sp, x29
    ldp x29, x30, [sp], #16
    ret
1:  .quad 0
.globl _mast_ec_thunk_ends
_mast_ec_thunk_ends:

// __os_arm64x_get_x64_information and __os_arm64x_set_x64_information: nobody says which kinds there are.
// STATUS_NOT_SUPPORTED.
.globl _mast_ec_information
_mast_ec_information:
    movz w0, #0x00BB
    movk w0, #0xC000, lsl #16
    ret

// __os_arm64x_dispatch_call_no_redirect: a thunk calls the x86-64 function at x9, with its arguments in place. The function returns
// behind the thunk's `blr x16`. __os_arm64x_x64_jump goes to a function at x9 of either kind, whose arguments are
// where x86-64 has them, and which returns to where x30 says. Both are one: who is called finds the return address on the stack.
.globl _mast_ec_call
_mast_ec_call:
    ldr x16, [x18, #EC_TEB_THREAD]
    // The smallest functions of Windows' are a few instructions in signatures/guest.s, and going there and back takes much longer than
    // they do. So those that programs call all the time are here once more, for ARM64EC code. What is at x9 has to be what is there, up to
    // its first `ret`: a program or an overlay may have put something else in its place, and then that runs. So does the function
    // itself where the usual case isn't what there is, or when memory can't be read or written: until it is done, each changes nothing that
    // counts, and only x10 to x12, x15 and x17, which no x86-64 function gets or keeps. tests/arm/quick.sh compares the two.
    // Each function begins at 32 bytes, and x30 has to be behind a thunk's `blr x16`.
    // A thread with breakpoints in its debug registers may have one there, which only translated code stops at.
    ldrh w10, [x16, #THREAD_DR7]
    and w11, w9, #31
    and w10, w10, #0xFF
    orr w10, w10, w11
    cbnz w10, Lslow
.globl _mast_ec_quick
_mast_ec_quick:
    ldr w10, [x30, #-4]
    ldp x11, x12, [x9]
    movz w17, #0x0200
    movk w17, #0xD63F, lsl #16
    cmp w10, w17
    b.ne Lslow
    ldr x15, Lcopies
    cmp x11, x15
    b.eq Lcopy
    ldr x15, Lfills
    cmp x11, x15
    b.eq Lfill
    ldr x15, Lcompares
    cmp x11, x15
    b.eq Lcompare
    and w17, w12, #0xFF
    // mov eax, gs:[48h]; ret
    ldr x15, =0x0000004825048B65
    cmp x11, x15
    b.ne 1f
    cmp w17, #0xC3
    b.ne Lslow
    ldr w8, [x18, #0x48]
    ret
    // mov eax, gs:[68h]; ret
1:  ldr x15, =0x0000006825048B65
    cmp x11, x15
    b.ne 1f
    cmp w17, #0xC3
    b.ne Lslow
    ldr w8, [x18, #0x68]
    ret
    // mov gs:[68h], ecx; ret
1:  ldr x15, =0x00000068250C8965
    cmp x11, x15
    b.ne 1f
    cmp w17, #0xC3
    b.ne Lslow
    str w0, [x18, #0x68]
    ret
    // A lock may be taken or given back already when the thread is stopped, so these two alone can't begin again.
.globl _mast_ec_locks
_mast_ec_locks:
    // RtlAcquireSRWLockExclusive: mov r9d, 200; xor eax, eax; mov edx, 1; lock cmpxchg [rcx], rdx; jne +1; ret
1:  ldr x15, =0xC031000000C8B941
    cmp x11, x15
    b.ne 1f
    ldr x15, =0x0F48F000000001BA
    ldur x11, [x9, #13]
    ldr x17, =0xC3017511B10F48F0
    cmp x12, x15
    ccmp x11, x17, #0, eq
    b.ne Lslow
    mov x10, #0
    mov w11, #1
    casal x10, x11, [x0]
    cbnz x10, Lslow
    mov x8, #0
    ret
    // RtlReleaseSRWLockExclusive: mov eax, 1; xor edx, edx; lock cmpxchg [rcx], rdx; jne +1; ret
1:  ldr x15, =0xF0D23100000001B8
    cmp x11, x15
    b.ne 1f
    ldr x15, =0xC3017511B10F48
    ubfx x12, x12, #0, #56
    cmp x12, x15
    b.ne Lslow
    mov w10, #1
    casal x10, xzr, [x0]
    cmp x10, #1
    b.ne Lslow
    mov w8, #1
    ret
.globl _mast_ec_locked
_mast_ec_locked:
    // QueryPerformanceCounter: mov r8, gs:[60h]; mov r8, [r8+F00h]; test r8, r8; je; rdtsc; shl rdx, 32; or rax, rdx; mul r8;
    // mov [rcx], rdx; mov eax, 1; ret. What rdtsc is here: `integer::stamp`, each more than the thread's last.
1:  ldr x15, =0x00006025048B4C65
    ldr x17, =0x00000F00808B4D00
    cmp x11, x15
    ccmp x12, x17, #0, eq
    b.ne Lslow
    ldp x10, x11, [x9, #16]
    ldr x12, [x9, #34]
    ldr x15, =0x48310F1574C0854D
    ldr x17, =0xF749D0094820E2C1
    cmp x10, x15
    ldr x15, =0xC300000001B81189
    ccmp x11, x17, #0, eq
    ldrh w10, [x9, #32]
    movz w17, #0x48E0
    ccmp x12, x15, #0, eq
    ccmp w10, w17, #0, eq
    b.ne Lslow
    ldr x10, [x18, #0x60]
    ldr x10, [x10, #0xF00]
    cbz x10, Lslow
    adrp x11, _mast_ec_ahead@PAGE
    ldr x11, [x11, _mast_ec_ahead@PAGEOFF]
    isb
    mrs x12, cntvct_el0
    lsl x12, x12, x11
    ldr x11, [x16, #CPU_STAMP]
    add x11, x11, #STAMP_STEP
    subs x15, x12, x11
    csel x12, x11, x12, mi
    str x12, [x16, #CPU_STAMP]
    umulh x12, x12, x10
    str x12, [x0]
    mov w8, #1
    ret

    // The three for memory. They change x0 to x3 no more than the others do, so that the function can begin again: what they have
    // written by then it writes once more. With places that overlap that would not do, and those are the function's from the start.
    // x8 is all that they give.
.macro same table, size
    adr x17, \table
    .set at, 0
    .rept (\size - 1) / 16
    ldp x10, x11, [x9, #at]
    ldp x12, x15, [x17, #at]
    cmp x10, x12
    ccmp x11, x15, #0, eq
    b.ne Lslow
    .set at, at + 16
    .endr
    ldur x10, [x9, #(\size - 16)]
    ldur x11, [x9, #(\size - 8)]
    ldur x12, [x17, #(\size - 16)]
    ldur x15, [x17, #(\size - 8)]
    cmp x10, x12
    ccmp x11, x15, #0, eq
    b.ne Lslow
.endm
    // Where the x2 bytes from x0 on, which aren't none, go beyond the addresses that programs have, or where one of their pages has x86-64
    // code that was translated, the function writes them: its stores are what drops that code.
.macro no_code
    sub x12, x2, #1
    adds x12, x0, x12
    b.cs Lslow
    lsr x10, x12, #47
    cbnz x10, Lslow
    lsr x12, x12, #12
    lsr x10, x0, #12
    ldr x17, [x16, #CPU_PAGES]
9:  lsr x11, x10, #20
    ldr x11, [x17, x11, lsl #3]
    cbz x11, Lslow
    and x15, x10, #0xFFFFF
    ldrb w15, [x11, x15]
    tbnz w15, #7, Lslow
    add x10, x10, #1
    cmp x10, x12
    b.ls 9b
.endm
    // memcpy, memmove, RtlMoveMemory and RtlCopyMemory: x2 bytes from x1 to x0.
Lcopy:
    same Lcopies, 66
    sub x10, x0, x1
    cmp x10, x2
    b.lo Lslow
    neg x10, x10
    cmp x10, x2
    b.lo Lslow
    cbz x2, 2f
    no_code
    add x10, x1, x2
    add x11, x0, x2
    cmp x2, #32
    b.hi 3f
    cmp x2, #16
    b.lo 1f
    ldr q0, [x1]
    ldur q1, [x10, #-16]
    str q0, [x0]
    stur q1, [x11, #-16]
    mov x8, x0
    ret
1:  tbz x2, #3, 1f
    ldr x12, [x1]
    ldur x15, [x10, #-8]
    str x12, [x0]
    stur x15, [x11, #-8]
    mov x8, x0
    ret
1:  tbz x2, #2, 1f
    ldr w12, [x1]
    ldur w15, [x10, #-4]
    str w12, [x0]
    stur w15, [x11, #-4]
    mov x8, x0
    ret
1:  lsr x17, x2, #1
    ldrb w12, [x1]
    ldrb w15, [x1, x17]
    ldurb w10, [x10, #-1]
    strb w12, [x0]
    strb w15, [x0, x17]
    sturb w10, [x11, #-1]
2:  mov x8, x0
    ret
    // The last 32 are for the end, and what is before them goes 64 and then 32 at a time, which may be some of them too.
3:  ldp q4, q5, [x10, #-32]
    mov x10, x1
    mov x12, x0
    sub x17, x2, #32
    cmp x17, #64
    b.lo 5f
4:  ldp q0, q1, [x10]
    ldp q2, q3, [x10, #32]
    add x10, x10, #64
    stp q0, q1, [x12]
    stp q2, q3, [x12, #32]
    add x12, x12, #64
    sub x17, x17, #64
    cmp x17, #64
    b.hs 4b
    cbz x17, 6f
5:  ldp q0, q1, [x10], #32
    stp q0, q1, [x12], #32
    subs x17, x17, #32
    b.hi 5b
6:  stp q4, q5, [x11, #-32]
    mov x8, x0
    ret

    // memset: x2 bytes of w1's value from x0 on.
Lfill:
    same Lfills, 62
    cbz x2, 7f
    no_code
    dup v0.16b, w1
    add x11, x0, x2
    cmp x2, #16
    b.lo 1f
    mov x12, x0
    sub x17, x2, #16
    cmp x17, #64
    b.lo 3f
2:  stp q0, q0, [x12]
    stp q0, q0, [x12, #32]
    add x12, x12, #64
    sub x17, x17, #64
    cmp x17, #64
    b.hs 2b
3:  cbz x17, 5f
4:  str q0, [x12], #16
    subs x17, x17, #16
    b.hi 4b
5:  stur q0, [x11, #-16]
    mov x8, x0
    ret
1:  tbz x2, #3, 1f
    str d0, [x0]
    stur d0, [x11, #-8]
    mov x8, x0
    ret
1:  tbz x2, #2, 1f
    str s0, [x0]
    stur s0, [x11, #-4]
    mov x8, x0
    ret
1:  lsr x17, x2, #1
    strb w1, [x0]
    strb w1, [x0, x17]
    sturb w1, [x11, #-1]
7:  mov x8, x0
    ret

    // memcmp: x2 bytes at x0 and x1. eax is 0, or 1 or -1 by the first that differ.
Lcompare:
    same Lcompares, 147
    mov x12, #0
    mov x17, x2
    cmp x17, #32
    b.lo 2f
1:  add x10, x0, x12
    add x11, x1, x12
    ldp q0, q1, [x10]
    ldp q2, q3, [x11]
    cmeq v0.16b, v0.16b, v2.16b
    cmeq v1.16b, v1.16b, v3.16b
    and v0.16b, v0.16b, v1.16b
    uminv b0, v0.16b
    fmov w10, s0
    cbz w10, 2f
    add x12, x12, #32
    sub x17, x17, #32
    cmp x17, #32
    b.hs 1b
2:  cmp x17, #8
    b.lo 3f
    ldr x10, [x0, x12]
    ldr x11, [x1, x12]
    cmp x10, x11
    b.ne 5f
    add x12, x12, #8
    sub x17, x17, #8
    b 2b
3:  cbz x17, 4f
    ldrb w10, [x0, x12]
    ldrb w11, [x1, x12]
    subs w10, w10, w11
    b.ne 6f
    add x12, x12, #1
    sub x17, x17, #1
    b 3b
4:  mov x8, #0
    ret
5:  rev x10, x10
    rev x11, x11
    cmp x10, x11
6:  mov w8, #1
    cneg w8, w8, lo
    ret
.globl _mast_ec_quicked
_mast_ec_quicked:
.ltorg
// What those three are up to their first `ret`: 66, 62 and 147 bytes.
.p2align 3
Lcopies:
    .quad 0x7720F88349C88948, 0x49557310F8834972, 0xF883493E7308F883, 0x2174C0854D277304
    .quad 0x0F44EBD149C3894D, 0xFF0254B60F460AB6, 0x0988441A14B60F42, 0x0154884619148842
    .quad 0x000000000000C3FF
Lfills:
    .quad 0x010101B949C2B60F, 0xAF0F4C0101010101, 0x10F88349C88948C8, 0x277308F883493673
    .quad 0x854D187304F88349, 0xD149C3894D1274C0, 0x190C8846098844EB, 0x0000C3FF014C8846
Lcompares:
    .quad 0x0FF35F7240F88349, 0xF310496F0FF3016F, 0x105A6F0FF3126F0F, 0xCB740F66C2740F66
    .quad 0x496F0FF3C1DB0F66, 0x0FF330516F0FF320, 0x30626F0FF3205A6F, 0xD4740F66CB740F66
    .quad 0xC2DB0F66C1DB0F66, 0x00FFFF3DC0D70F66, 0x4840C18348127500, 0x4940E8834940C283
    .quad 0xF88349A17340F883, 0x8B4C018B48287208, 0x83480E75C8394C0A, 0x834908C2834808C1
    .quad 0x49C80F48E1EB08E8, 0x83C019C8394CC90F, 0x0000000000C301C8
.p2align 2

// From here on the thread is on its way out, which a signal doesn't keep it from.
.globl _mast_ec_again
_mast_ec_again:
    ldr x19, [x18, #EC_TEB_THREAD]
    mov x0, #STOP_SAFEPOINT
    b _mast_ec_left

// The registers that both conventions know, to the records in x16. It changes x17.
.macro spill
    stp x0, x1, [x16, #RCX]
    stp x2, x3, [x16, #0x40]
    stp x4, x5, [x16, #R10]
    str x8, [x16, #RAX]
    str x27, [x16, #0x18]
    mov x17, sp
    stp x17, x29, [x16, #RSP]
    stp x25, x26, [x16, #0x30]
    stp x19, x20, [x16, #0x60]
    stp x21, x22, [x16, #0x70]
    stp q0, q1, [x16, #(XMM0 + 32 * 0)]
    stp q2, q3, [x16, #(XMM0 + 32 * 1)]
    stp q4, q5, [x16, #(XMM0 + 32 * 2)]
    stp q6, q7, [x16, #(XMM0 + 32 * 3)]
    stp q8, q9, [x16, #(XMM0 + 32 * 4)]
    stp q10, q11, [x16, #(XMM0 + 32 * 5)]
    stp q12, q13, [x16, #(XMM0 + 32 * 6)]
    stp q14, q15, [x16, #(XMM0 + 32 * 7)]
    mrs x17, fpcr
    str x17, [x16, #E_FPCR]
    mrs x17, fpsr
    str x17, [x16, #E_FPSR]
.endm

// mast_ec_call for all other functions.
.globl _mast_ec_slow
_mast_ec_slow:
Lslow:
    ldr x16, [x18, #EC_TEB_THREAD]
    spill
    str x30, [x16, #E_RETURN]
    str x9, [x16, #RIP]
    mov x9, #EC_CALLS
    str x9, [x16, #THREAD_ARM_HOW]
    mov x19, x16
    mov x0, #0
    b _mast_ec_left

// __os_arm64x_dispatch_ret: a thunk is done with a call from x86-64 code, which goes on at x30.
.globl _mast_ec_return
_mast_ec_return:
    ldr x16, [x18, #EC_TEB_THREAD]
    spill
    str x30, [x16, #RIP]
    str xzr, [x16, #THREAD_ARM_HOW]
    mov x19, x16
    mov x0, #0

// Out of the program's code, with the stop in x0, or 0 if it goes on in other code, and the thread in x19.
.globl _mast_ec_left
_mast_ec_left:
    str xzr, [x19, #E_RUNS]
    ldr x9, [x19, #E_HOST]
    mov sp, x9
    mov x29, sp
    msr fpcr, xzr
    mov x20, x0
    mov w0, #0
    bl _os_set_custom_x18_abi_enabled
    mov x0, x19
    bl _mast_ec_took
    cbz x20, Lnext
    mov x0, x20
Lout:
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #32
    ret
.globl _mast_ec_end
_mast_ec_end:

// Native code called such a function by its own address, so it runs as native code does, without a TEB. What it calls comes here from
// the handler of the fault that mast_ec_call made, with everything as at that call: the arguments past the fourth are where x86-64
// has them, and go to where native code has them.
.globl _mast_ec_from_native
_mast_ec_from_native:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    sub sp, sp, #64
    add x10, x29, #(16 + 32)
    ldp x4, x5, [x10]
    ldp x6, x7, [x10, #16]
    ldp q16, q17, [x10, #32]
    ldp q18, q19, [x10, #64]
    stp q16, q17, [sp]
    stp q18, q19, [sp, #32]
    mov x16, x9
    bl _mast_guest_entry
    // Its thunk has the result of x86-64 code in x8.
    mov x8, x0
    mov sp, x29
    ldp x29, x30, [sp], #16
    ret

// Where the Mac's code goes on that wanted to run what a translator of its own made, at x16, see mast_ec_side. Its registers stay.
.globl _mast_ec_free
_mast_ec_free:
    stp x29, x30, [sp, #-288]!
    mov x29, sp
    stp x0, x1, [sp, #16]
    stp x2, x3, [sp, #32]
    stp x4, x5, [sp, #48]
    stp x6, x7, [sp, #64]
    stp x8, x9, [sp, #80]
    stp x10, x11, [sp, #96]
    stp x12, x13, [sp, #112]
    stp x14, x15, [sp, #128]
    str x16, [sp, #144]
    stp q0, q1, [sp, #160]
    stp q2, q3, [sp, #192]
    stp q4, q5, [sp, #224]
    stp q6, q7, [sp, #256]
    mov w0, #EC_OUTSIDE_FREE
    bl _mast_ec_side
    ldp q6, q7, [sp, #256]
    ldp q4, q5, [sp, #224]
    ldp q2, q3, [sp, #192]
    ldp q0, q1, [sp, #160]
    ldr x16, [sp, #144]
    ldp x14, x15, [sp, #128]
    ldp x12, x13, [sp, #112]
    ldp x10, x11, [sp, #96]
    ldp x8, x9, [sp, #80]
    ldp x6, x7, [sp, #64]
    ldp x4, x5, [sp, #48]
    ldp x2, x3, [sp, #32]
    ldp x0, x1, [sp, #16]
    ldp x29, x30, [sp], #288
    br x16
