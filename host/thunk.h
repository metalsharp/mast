// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the thunks share. x19 is the thread.
#pragma once

// Goes to `bad` unless the guest can read the page of the address in x9. It changes x10 and x11.
.macro readable bad
    lsr x10, x9, #47
    cbnz x10, Lrefused\@
    ldr x10, [x19, #CPU_PAGES]
    lsr x11, x9, #32
    ldr x10, [x10, x11, lsl #3]
    cbz x10, Lrefused\@
    ubfx x11, x9, #12, #20
    ldrb w10, [x10, x11]
    // PAGE_READ and not PAGE_GUARD
    tbz w10, #0, Lrefused\@
    tbz w10, #3, Lfine\@
Lrefused\@:
    b \bad
Lfine\@:
.endm

// Leaves the place of the fifth argument in x20. There are so many bytes from there on, less than a page.
.macro stack_arguments size
    ldr x20, [x19, #RSP]
    add x20, x20, #0x28
    mov x9, x20
    readable _mast_bad_stack
    add x9, x20, #(\size - 1)
    readable _mast_bad_stack
.endm
