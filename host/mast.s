// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The command mast: `runtime/src/command.rt` in libmast.dylib is all of it.

.text
.p2align 2
.globl _main
_main:
    b _mast_command
