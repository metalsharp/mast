// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What Rattle needs of the host and can't say itself: C functions with arguments of any number, which Apple's
// convention puts on the stack, and the places of tables.

.text
.p2align 2

// mast_open(path, flags, mode)
.globl _mast_open
_mast_open:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x2, [sp, #-16]!
    bl _open
    mov sp, x29
    ldp x29, x30, [sp], #32
    ret

// mast_openat(folder, path, flags, mode)
.globl _mast_openat
_mast_openat:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x3, [sp, #-16]!
    bl _openat
    mov sp, x29
    ldp x29, x30, [sp], #32
    ret

.macro three name, function
.globl \name
\name:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    str x2, [sp, #-16]!
    bl \function
    mov sp, x29
    ldp x29, x30, [sp], #32
    ret
.endm
    three _mast_fcntl, _fcntl
    three _mast_ioctl, _ioctl

// mast_format_double(to, room, letter, precision, number) -> size: snprintf with "%.*" and the letter, which has
// 0x100 added for `#`.
.globl _mast_format_double
_mast_format_double:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    mov w9, #'%'
    strb w9, [sp, #16]
    add x10, sp, #17
    tbz w2, #8, 1f
    mov w9, #'#'
    strb w9, [x10], #1
1:  mov w9, #'.'
    strb w9, [x10], #1
    mov w9, #'*'
    strb w9, [x10], #1
    strb w2, [x10], #1
    strb wzr, [x10]
    add x2, sp, #16
    str x3, [sp, #-16]!
    str d0, [sp, #8]
    bl _snprintf
    mov sp, x29
    ldp x29, x30, [sp], #32
    ret

// Gives back the low 4 GB, which the kernel keeps from every process as it starts.
.globl _mast_release_low
_mast_release_low:
    adrp x9, _mach_task_self_@GOTPAGE
    ldr x9, [x9, _mach_task_self_@GOTPAGEOFF]
    ldr w0, [x9]
    mov x1, #0
    mov x2, #0x100000000
    b _mach_vm_deallocate

.macro place name, symbol
.globl \name
\name:
    adrp x0, \symbol@PAGE
    add x0, x0, \symbol@PAGEOFF
    ret
.endm
    place _mast_opcodes, _x86_opcodes
    place _mast_forms, _x86_forms
    place _mast_table_pages, _mast_code_pages
    place _mast_table_upper, _mast_upper
    place _mast_table_lower, _mast_lower
    place _mast_table_kinds, _mast_kinds
    place _mast_export_table, _mast_exports

// The interpreter knows no thread when it reads the page of the clocks, and any thread's records lead there.
.globl _mast_set_first_thread
_mast_set_first_thread:
    adrp x9, _mast_first_thread@PAGE
    str x0, [x9, _mast_first_thread@PAGEOFF]
    ret
.globl _x86_host_clock_page
_x86_host_clock_page:
    mov x1, x0
    adrp x9, _mast_first_thread@PAGE
    ldr x0, [x9, _mast_first_thread@PAGEOFF]
    b _mast_clock_page
.zerofill __DATA,__bss,_mast_first_thread,8,3
