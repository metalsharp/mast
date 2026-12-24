// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What host/native.s and host/narrow.s are, for the build for Rosetta 2: calls of functions with any arguments.

.intel_syntax noprefix
.text

// mast_native_invoke(function, registers, stack, size): registers[0..8] are the arguments of up to eight whole numbers, and
// registers[8..16] those of up to eight real ones, as the Mac's convention for arm64 has them, which host/bridge.c knows. The seventh
// and the eighth are on the stack here. Partial: a bridge needs more, see docs/rosetta.md.
.globl _mast_native_invoke
.p2align 4
_mast_native_invoke:
    push rbp
    mov rbp, rsp
    push rbx
    push r12
    mov rbx, rsi
    mov r11, rdi
    sub rsp, rcx
1:  sub rcx, 8
    js 2f
    mov rax, [rdx + rcx]
    mov [rsp + rcx], rax
    jmp 1b
2:  push qword ptr [rbx + 56]
    push qword ptr [rbx + 48]
.irp n, 0, 1, 2, 3, 4, 5, 6, 7
    movsd xmm\n, qword ptr [rbx + 64 + 8 * \n]
.endr
    mov rdi, [rbx]
    mov rsi, [rbx + 8]
    mov rdx, [rbx + 16]
    mov rcx, [rbx + 24]
    mov r8, [rbx + 32]
    mov r9, [rbx + 40]
    mov eax, 8
    call r11
    mov [rbx], rax
    mov [rbx + 8], rdx
    movsd qword ptr [rbx + 64], xmm0
    movsd qword ptr [rbx + 72], xmm1
    lea rsp, [rbp - 16]
    pop r12
    pop rbx
    pop rbp
    ret

// Native code that calls a function of the program's has no way in yet, see docs/rosetta.md.
.globl _mast_guest_entry
_mast_guest_entry:
    ud2

// mast_on_stack(top, function, argument): calls function(argument) on another stack.
.globl _mast_on_stack
.p2align 4
_mast_on_stack:
    push rbp
    mov rbp, rsp
    mov rsp, rdi
    and rsp, -16
    mov rdi, rdx
    call rsi
    mov rsp, rbp
    pop rbp
    ret

// mast_call_many(function, list, count): calls a door of the API with `count` numbers of 8 bytes, the thread first.
.globl _mast_call_many
.p2align 4
_mast_call_many:
    push rbp
    mov rbp, rsp
    mov rax, rdi
    mov r10, rsi
    sub rdx, 6
    jbe 2f
    // Those past the sixth, on the stack.
    lea r11, [rdx + 1]
    and r11, -2
    shl r11, 3
    sub rsp, r11
1:  mov r11, [r10 + rdx * 8 + 40]
    mov [rsp + rdx * 8 - 8], r11
    sub rdx, 1
    jnz 1b
    // The list always has room for eight.
2:  mov rdi, [r10]
    mov rsi, [r10 + 8]
    mov rdx, [r10 + 16]
    mov rcx, [r10 + 24]
    mov r8, [r10 + 32]
    mov r9, [r10 + 40]
    call rax
    mov rsp, rbp
    pop rbp
    ret

.macro place name, symbol
.globl \name
\name:
    lea rax, [rip + \symbol]
    ret
.endm
    place _mast_narrow_export_table, _mast_narrow_exports
    place _mast_narrow_callback_table, _mast_narrow_callbacks
    place _mast_narrow_structure_table, _mast_narrow_structures
    place _mast_missing_thunk, _mast_thunk_missing
    place _mast_table_pages, _mast_code_pages
    place _mast_table_upper, _mast_upper
    place _mast_table_lower, _mast_lower
    place _mast_table_kinds, _mast_kinds
    place _mast_export_table, _mast_exports

// The methods of an object of a 32-bit program's, as native code sees it, see host/bridge-narrow.c.
#define FACES 1024
.p2align 4
Lfaces:
.set number, 0
.rept FACES
    .p2align 4
    mov eax, offset number
    jmp Lface
    .set number, number + 1
.endr
Lface:
    push rbp
    mov rbp, rsp
    sub rsp, 144
    mov [rsp], rdi
    mov [rsp + 8], rsi
    mov [rsp + 16], rdx
    mov [rsp + 24], rcx
    mov [rsp + 32], r8
    mov [rsp + 40], r9
    mov rcx, [rbp + 16]
    mov [rsp + 48], rcx
    mov rcx, [rbp + 24]
    mov [rsp + 56], rcx
.irp n, 0, 1, 2, 3, 4, 5, 6, 7
    movsd qword ptr [rsp + 64 + 8 * \n], xmm\n
.endr
    lea rcx, [rbp + 32]
    mov [rsp + 128], rcx
    mov edi, eax
    mov rsi, rsp
    call _mast_from_face
    mov rax, [rsp]
    movsd xmm0, qword ptr [rsp + 64]
    mov rsp, rbp
    pop rbp
    ret

// Only ARM64 programs have doors, see host/native.s. bridge.c asks whether an address is one of them.
.globl _mast_first_door
.zerofill __DATA,__bss,_mast_first_door,0x40000,4

.section __DATA,__const
.p2align 3
.globl _mast_faces
_mast_faces:
.set number, 0
.rept FACES
    .quad Lfaces + number * 16
    .set number, number + 1
.endr
