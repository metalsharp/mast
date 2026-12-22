// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the boundary of a 32-bit program needs of assembly, see runtime/src/narrow.rt.

.text
.p2align 2

// mast_call_many(function, list, count): calls a door of the API with `count` numbers of 8 bytes, the thread first.
.globl _mast_call_many
_mast_call_many:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    mov x16, x0
    mov x9, x1
    subs x10, x2, #8
    b.ls 2f
    // Those past the eighth, on the stack.
    add x11, x10, #1
    and x11, x11, #~1
    sub sp, sp, x11, lsl #3
    add x12, x9, #64
    mov x13, sp
1:  ldr x14, [x12], #8
    str x14, [x13], #8
    subs x10, x10, #1
    b.ne 1b
    // The list always has room for eight.
2:  ldp x0, x1, [x9]
    ldp x2, x3, [x9, #16]
    ldp x4, x5, [x9, #32]
    ldp x6, x7, [x9, #48]
    blr x16
    mov sp, x29
    ldp x29, x30, [sp], #16
    ret

.macro place name, symbol
.globl \name
\name:
    adrp x0, \symbol@PAGE
    add x0, x0, \symbol@PAGEOFF
    ret
.endm
    place _mast_narrow_export_table, _mast_narrow_exports
    place _mast_narrow_callback_table, _mast_narrow_callbacks
    place _mast_narrow_structure_table, _mast_narrow_structures
    place _mast_missing_thunk, _mast_thunk_missing

// A processor that has no 32-bit mode, until cpu/ has its own of this name.
.globl _x86_mode
.weak_definition _x86_mode
_x86_mode:
    mov x0, #0
    ret
