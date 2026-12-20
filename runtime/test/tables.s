// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The tables of text that `host/shims.s` gives the runtime, from build/text.s.

.macro place name, symbol
.globl \name
.p2align 2
\name:
    adrp x0, \symbol@PAGE
    add x0, x0, \symbol@PAGEOFF
    ret
.endm
    place _mast_table_pages, _mast_code_pages
    place _mast_table_upper, _mast_upper
    place _mast_table_lower, _mast_lower
