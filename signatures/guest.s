// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The few exports that are x86-64 code: those that a stub can't be, because they change registers or stay in the
// guest. Each is a leaf, so it needs no unwind data.

.intel_syntax noprefix
.text

// Touches each page of the rax bytes below the caller's frame, from the top, so that the guard page is never
// jumped over. Microsoft's page on prologues lets it change r10, r11 and the flags and nothing else.
.globl __chkstk
.p2align 4
__chkstk:
    lea r10, [rsp + 8]
    mov r11, rax
1:  cmp r11, 4096
    jbe 2f
    sub r10, 4096
    test [r10], r10
    sub r11, 4096
    jmp 1b
2:  sub r10, r11
    test [r10], r10
    ret

.globl DbgBreakPoint
.p2align 4
DbgBreakPoint:
    int3
    ret

// Where a function of the guest's returns to that Mast called. Number 0 ends the run, and r10 has the result.
// Its unwind data say that an interrupt's frame is above its room for arguments, see `Mac::call`.
.globl MastCallbackReturn
.p2align 4
MastCallbackReturn:
    mov r10, rax
    mov eax, 0x80000000
    syscall
    int3

// Where a C++ catch block's consolidation returns to, as MastCallbackReturn. Its unwind data give back the
// whole context of the frame that the catch goes on in, which is above it: see `exception::call_consolidated`.
.globl MastConsolidateReturn
.p2align 4
MastConsolidateReturn:
    mov r10, rax
    mov eax, 0x80000000
    syscall
    int3

// msvcrt.dll's type_info::~type_info(this). The name it keeps is the process's until it exits.
.globl "??1type_info@@UEAA@XZ"
.p2align 4
"??1type_info@@UEAA@XZ":
    ret
