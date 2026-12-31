// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// linux/windows/preloader.S: the entry of linux/windows/preloader.c, which keeps the stack pointer the kernel gave it
// (the dynamic linker reads the arguments and the auxv from it), and the jump that gives that pointer back.
    .text
    .globl preloader_entry
    .type preloader_entry, @function
preloader_entry:
    movq %rsp, saved_stack(%rip)
    jmp _start                       // the C library's own entry, with the stack as the kernel left it

    .globl jump_with_stack
    .type jump_with_stack, @function
jump_with_stack:                     // (void *entry, void *stack)
    movq %rsi, %rsp
    jmpq *%rdi

    .data
    .globl saved_stack
    .type saved_stack, @object
    .size saved_stack, 8
saved_stack:
    .quad 0
