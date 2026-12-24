// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the thunks share. rbx is the thread, r12 the function, and r13 gets the place of the fifth argument.
#pragma once

// Goes to `bad` unless the guest can read the page of the address in rax. It changes rcx and rdx.
.macro readable bad
    mov rdx, rax
    shr rdx, 47
    jnz \bad
    mov rcx, rax
    shr rcx, 32
    mov rdx, [rbx + CPU_PAGES]
    mov rdx, [rdx + rcx * 8]
    test rdx, rdx
    jz \bad
    mov ecx, eax
    shr ecx, 12
    movzx ecx, byte ptr [rdx + rcx]
    // PAGE_READ and not PAGE_GUARD
    and ecx, 9
    cmp ecx, 1
    jne \bad
.endm

// The words of the TEB that programs read by gs itself: 08h to 17h (the stack), 20h to 2Fh (the fiber), 30h (its address), 40h to 4Fh
// (the numbers), 58h to 67h (the blocks of thread variables, and the PEB) and 68h (the last error). The rest of the TEB they find
// by its address. The words at 0 and 18h stay the Mac's: other threads look there, for pthread_kill.
//
// \block has the place of these records, and rcx the TEB. They change rax and xmm0.
.macro words_in block
    // Until all are there, a signal finds the Mac's in W_OWN and puts the TEB's in again.
    mov eax, WORDS_ON_THE_WAY
    xchg [\block + W_STATE], rax
.irp n, 0x08, 0x20, 0x40, 0x58
    movups xmm0, [rcx + \n]
    movups [\block + W_GIVEN + \n], xmm0
    movups gs:[\n], xmm0
.endr
    mov eax, [rcx + 0x68]
    mov [\block + W_GIVEN + 0x68], rax
    mov gs:[0x68], rax
    mov qword ptr [\block + W_STATE], WORDS_IN
.endm
.macro words_own block
.irp n, 0x08, 0x20, 0x40, 0x58
    movups xmm0, gs:[\n]
    movups [\block + W_OWN + \n], xmm0
.endr
    mov rax, gs:[0x68]
    mov [\block + W_OWN + 0x68], rax
.endm
// What the program wrote by gs goes to the TEB. What it wrote there by the TEB's address stays.
.macro words_out block
.irp n, 0x08, 0x10, 0x20, 0x28, 0x68
    mov rax, gs:[\n]
    cmp rax, [\block + W_GIVEN + \n]
    je 7f
    .if \n == 0x68
    mov [rcx + \n], eax
    .else
    mov [rcx + \n], rax
    .endif
7:
.endr
.endm
.macro words_back block
.irp n, 0x08, 0x20, 0x40, 0x58
    movups xmm0, [\block + W_OWN + \n]
    movups gs:[\n], xmm0
.endr
    mov rax, [\block + W_OWN + 0x68]
    mov gs:[0x68], rax
.endm

// There are so many bytes from the fifth argument on, less than a page.
.macro stack_arguments size
    mov r13, [rbx + RSP]
    add r13, 0x28
    mov rax, r13
    readable _mast_bad_stack
    lea rax, [r13 + \size - 1]
    readable _mast_bad_stack
.endm
