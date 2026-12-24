// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast-host's own part in the build for Rosetta 2: all else is in libmast.dylib.

.text
.globl _main
_main:
    jmp _mast_host_main

// All that a program may have below 8 GB, from 64 KB on. The kernel sets the segment aside before anything else gets memory, and this
// image is at 8 GB.
.globl _guest_space
.zerofill __GUEST,__space,_guest_space,0x1FFFE0000,12
.no_dead_strip _guest_space
