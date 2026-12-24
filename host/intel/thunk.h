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

// There are so many bytes from the fifth argument on, less than a page.
.macro stack_arguments size
    mov r13, [rbx + RSP]
    add r13, 0x28
    mov rax, r13
    readable _mast_bad_stack
    lea rax, [r13 + \size - 1]
    readable _mast_bad_stack
.endm
