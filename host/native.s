// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The crossings between a bridge's native code and the guest, see host/bridge.c.

.text
.p2align 2

// mast_native_invoke(function, registers, stack, size): calls a function of the Mac's convention with x0 to x7 from
// registers[0..8], d0 to d7 from registers[8..16] and `size` bytes, a multiple of 16, of arguments on the stack. What
// it gave in x0, x1 and d0 to d3 goes to registers[0..2] and registers[8..12].
.globl _mast_native_invoke
_mast_native_invoke:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x19, [sp, #16]
    mov x19, x1
    mov x9, x0
    cbz x3, 2f
    sub sp, sp, x3
    mov x10, sp
1:  ldp x11, x12, [x2], #16
    stp x11, x12, [x10], #16
    subs x3, x3, #16
    b.hi 1b
2:  ldp d0, d1, [x19, #64]
    ldp d2, d3, [x19, #80]
    ldp d4, d5, [x19, #96]
    ldp d6, d7, [x19, #112]
    ldp x2, x3, [x19, #16]
    ldp x4, x5, [x19, #32]
    ldp x6, x7, [x19, #48]
    ldp x0, x1, [x19]
    blr x9
    stp x0, x1, [x19]
    stp d0, d1, [x19, #64]
    stp d2, d3, [x19, #80]
    mov sp, x29
    ldr x19, [sp, #16]
    ldp x29, x30, [sp], #32
    ret

// Where a call of native code's to a guest address goes on, from the handler of the fault that it made: x16 is the
// address, and everything else is as at the call. mast_from_native(function, registers) makes the call.
.globl _mast_guest_entry
_mast_guest_entry:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    sub sp, sp, #144
    stp x0, x1, [sp]
    stp x2, x3, [sp, #16]
    stp x4, x5, [sp, #32]
    stp x6, x7, [sp, #48]
    stp d0, d1, [sp, #64]
    stp d2, d3, [sp, #80]
    stp d4, d5, [sp, #96]
    stp d6, d7, [sp, #112]
    add x9, x29, #16
    str x9, [sp, #128]
    mov x0, x16
    mov x1, sp
    bl _mast_from_native
    ldr x0, [sp]
    ldr d0, [sp, #64]
    mov sp, x29
    ldp x29, x30, [sp], #16
    ret

// mast_on_stack(top, function, argument): calls function(argument) on another stack, for threads whose own is too
// small for the runtime.
.globl _mast_on_stack
_mast_on_stack:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    mov sp, x0
    mov x0, x2
    blr x1
    mov sp, x29
    ldp x29, x30, [sp], #16
    ret

// The methods of an object of a 32-bit program's, as native code sees it, see host/bridge-narrow.c: one vtable for all,
// with a thunk for each number that a method can have.
#define FACES 1024
    .p2align 2
Lfaces:
.set number, 0
.rept FACES
    mov w17, #number
    b Lface
    .set number, number + 1
.endr
Lface:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    sub sp, sp, #144
    stp x0, x1, [sp]
    stp x2, x3, [sp, #16]
    stp x4, x5, [sp, #32]
    stp x6, x7, [sp, #48]
    stp d0, d1, [sp, #64]
    stp d2, d3, [sp, #80]
    stp d4, d5, [sp, #96]
    stp d6, d7, [sp, #112]
    add x9, x29, #16
    str x9, [sp, #128]
    mov x0, x17
    mov x1, sp
    bl _mast_from_face
    ldr x0, [sp]
    ldr d0, [sp, #64]
    mov sp, x29
    ldp x29, x30, [sp], #16
    ret

// The doors between native code and an ARM64 program. Both are code of the Mac's processor, so either could jump to a
// function of the other's and nothing would tell. What stands in the vtables of the objects that both know is a door for
// that reason: it sees by the return address who calls. mast_doors has two addresses for each: where native code goes on,
// with the second in x16, and the second, where the program goes on. Only x16, x17 and the flags change, which no call keeps.
#define DOORS 32768
    .p2align 2
.globl _mast_first_door
_mast_first_door:
.set number, 0
.rept DOORS
    mov w17, #number
    b Ldoor
    .set number, number + 1
.endr
Ldoor:
    // The program has what is below 0x110000000, from 0x140000000 to 0x160000000, and from 0x10000000000 on, see guests() in
    // bridge.c. Libraries of the Mac's are between those.
    lsr x16, x30, #28
    sub x16, x16, #0x11
    cmp x16, #(0x1000 - 0x11)
    b.hs 1f
    sub x16, x16, #3
    cmp x16, #2
    b.lo 1f
    adrp x16, _mast_doors@PAGE
    add x16, x16, _mast_doors@PAGEOFF
    add x16, x16, x17, lsl #4
    ldp x17, x16, [x16]
    br x17
1:  adrp x16, _mast_doors@PAGE
    add x16, x16, _mast_doors@PAGEOFF
    add x16, x16, x17, lsl #4
    ldr x17, [x16, #8]
    br x17

.section __DATA_CONST,__const
.p2align 3
.globl _mast_faces
_mast_faces:
.set number, 0
.rept FACES
    .quad Lfaces + number * 8
    .set number, number + 1
.endr
