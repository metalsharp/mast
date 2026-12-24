// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast-host's own part: all else is in libmast.dylib.

.text
.p2align 2
.globl _main
_main:
    b _mast_host_main

// The place of programs that don't move, from 5 GB on, and some room before it: 512 MB, as games of over 400 MB have come up.
.globl _guest_space
.zerofill __GUEST,__space,_guest_space,0x26000000,14
.no_dead_strip _guest_space
