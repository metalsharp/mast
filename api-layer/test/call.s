// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// uint64_t mast_test_call(void *function, const uint64_t arguments[8], uint64_t *broken)
//
// Calls a function from assembly, with values of its own in every register that C's convention preserves.
// `broken` gets a bit for each that the function did not give back: x19 to x28, d8 to d15, sp and x29.
.text
.build_version macos, 27, 0
.globl _mast_test_call
.p2align 2
_mast_test_call:
  pacibsp
  stp x29, x30, [sp, #-176]!
  mov x29, sp
  stp x19, x20, [sp, #16]
  stp x21, x22, [sp, #32]
  stp x23, x24, [sp, #48]
  stp x25, x26, [sp, #64]
  stp x27, x28, [sp, #80]
  stp d8, d9, [sp, #96]
  stp d10, d11, [sp, #112]
  stp d12, d13, [sp, #128]
  stp d14, d15, [sp, #144]
  str x2, [sp, #160]

  mov x16, x0
  mov x17, x1
  .irp n, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28
  mov x\n, #(0x5A00 + \n)
  movk x\n, #0xC3C3, lsl #48
  .endr
  .irp n, 8, 9, 10, 11, 12, 13, 14, 15
  mov x9, #(0xA500 + \n)
  movk x9, #0x3C3C, lsl #48
  fmov d\n, x9
  .endr
  ldp x0, x1, [x17]
  ldp x2, x3, [x17, #16]
  ldp x4, x5, [x17, #32]
  ldp x6, x7, [x17, #48]
  blr x16

  mov x10, #0  // the broken ones
  mov x11, #1
  .irp n, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28
  mov x9, #(0x5A00 + \n)
  movk x9, #0xC3C3, lsl #48
  cmp x9, x\n
  csel x12, xzr, x11, eq
  orr x10, x10, x12
  lsl x11, x11, #1
  .endr
  .irp n, 8, 9, 10, 11, 12, 13, 14, 15
  mov x9, #(0xA500 + \n)
  movk x9, #0x3C3C, lsl #48
  fmov x12, d\n
  cmp x9, x12
  csel x12, xzr, x11, eq
  orr x10, x10, x12
  lsl x11, x11, #1
  .endr
  mov x9, sp
  cmp x9, x29
  csel x12, xzr, x11, eq
  orr x10, x10, x12

  ldr x2, [x29, #160]
  str x10, [x2]
  ldp d8, d9, [x29, #96]
  ldp d10, d11, [x29, #112]
  ldp d12, d13, [x29, #128]
  ldp d14, d15, [x29, #144]
  ldp x19, x20, [x29, #16]
  ldp x21, x22, [x29, #32]
  ldp x23, x24, [x29, #48]
  ldp x25, x26, [x29, #64]
  ldp x27, x28, [x29, #80]
  mov sp, x29
  ldp x29, x30, [sp], #176
  retab

// uint64_t mast_test_call_on_stack(void *function, const uint64_t arguments[8], uint64_t *broken, void *top)
// The same on another stack, as Mast runs a guest's thread.
.globl _mast_test_call_on_stack
.p2align 2
_mast_test_call_on_stack:
  pacibsp
  stp x29, x30, [sp, #-16]!
  mov x29, sp
  mov sp, x3
  bl _mast_test_call
  mov sp, x29
  ldp x29, x30, [sp], #16
  retab
