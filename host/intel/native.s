// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What host/native.s and host/narrow.s are, for the build for Rosetta 2: calls of functions with any arguments.

.intel_syntax noprefix
.text

// mast_native_invoke(function, registers, stack, size): registers[0..6] are the arguments of up to six whole numbers, registers[8..16]
// those in the vector registers, and `size` bytes, a multiple of 16, go on the stack. What it gave in rax, rdx, xmm0 and xmm1 goes to
// registers[0..2] and registers[8..10].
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
2:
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

// The same for a function with x64 Windows' convention, whose stack has 32 bytes for it below the arguments: registers[0..4] and
// registers[8..12].
.globl _mast_windows_invoke
.p2align 4
_mast_windows_invoke:
    push rbp
    mov rbp, rsp
    push rbx
    push r12
    mov rbx, rsi
    mov rax, rdi
    sub rsp, rcx
1:  sub rcx, 8
    js 2f
    mov r11, [rdx + rcx]
    mov [rsp + rcx], r11
    jmp 1b
2:
.irp n, 0, 1, 2, 3
    movsd xmm\n, qword ptr [rbx + 64 + 8 * \n]
.endr
    mov rcx, [rbx]
    mov rdx, [rbx + 8]
    mov r8, [rbx + 16]
    mov r9, [rbx + 24]
    call rax
    mov [rbx], rax
    movsd qword ptr [rbx + 64], xmm0
    lea rsp, [rbp - 16]
    pop r12
    pop rbx
    pop rbp
    ret

// The arguments as they are at a call of the Mac's convention, for mast_from_native and mast_from_face: registers[0..6] and [8..16] as
// above, and in registers[16] where those on the stack are.
.macro taken
    push rbp
    mov rbp, rsp
    sub rsp, 144
    mov [rsp], rdi
    mov [rsp + 8], rsi
    mov [rsp + 16], rdx
    mov [rsp + 24], rcx
    mov [rsp + 32], r8
    mov [rsp + 40], r9
.irp n, 0, 1, 2, 3, 4, 5, 6, 7
    movsd qword ptr [rsp + 64 + 8 * \n], xmm\n
.endr
    lea rcx, [rbp + 16]
    mov [rsp + 128], rcx
    mov rsi, rsp
.endm
.macro given
    mov rax, [rsp]
    movsd xmm0, qword ptr [rsp + 64]
    mov rsp, rbp
    pop rbp
    ret
.endm

// Native code calls a function of the program's by its door: r10 is the function, and everything else is as at the call.
.globl _mast_guest_entry
.p2align 4
_mast_guest_entry:
    taken
    // The caller may have x64 Windows' convention, see `%` in mbi.h, which only the function's types tell. It keeps more registers.
    sub rsp, 176
.irp n, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    movaps [rsp + 16 * (\n - 6)], xmm\n
.endr
    mov [rsp + 160], rdi
    mov rax, [rbp - 136]
    mov [rsp + 168], rax
    mov rdi, r10
    call _mast_from_native
.irp n, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    movaps xmm\n, [rsp + 16 * (\n - 6)]
.endr
    mov rdi, [rsp + 160]
    mov rsi, [rsp + 168]
    add rsp, 176
    given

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
    taken
    mov edi, eax
    call _mast_from_face
    given

// The doors between native code and a 64-bit program, see host/native.s: either could jump to a function of the other's, which has another
// convention, and nothing would tell. So what stands in the vtables of the objects that both know is a door. It sees by the return
// address who calls: the program has what is below 8 GB and two places more, see places in host.c. mast_doors has two addresses for
// each: where native code goes on, with the second in r10, and the second, where the program goes on. Only r10, r11 and the flags
// change, which no call keeps in either convention.
#define DOORS 32768
.p2align 4
.globl _mast_first_door
_mast_first_door:
.rept DOORS
    call Ldoor
    .byte 0xCC, 0xCC, 0xCC
.endr
Ldoor:
    pop r11
    lea r10, [rip + _mast_first_door + 5]
    sub r11, r10
    // 8 bytes for each door, and 16 in the table.
    lea r10, [rip + _mast_doors]
    lea r11, [r10 + r11 * 2]
    mov r10, [rsp]
    shr r10, 28
    cmp r10, 0x20
    jb 1f
    sub r10, 0x1000
    cmp r10, 0x1000
    jb 1f
    sub r10, 0x7FF60 - 0x1000
    cmp r10, 0x10
    jb 1f
    mov r10, [r11 + 8]
    jmp [r11]
1:  jmp [r11 + 8]

.section __DATA,__const
.p2align 3
.globl _mast_faces
_mast_faces:
.set number, 0
.rept FACES
    .quad Lfaces + number * 16
    .set number, number + 1
.endr
