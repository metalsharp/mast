#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# Writes a weak C stub for every host function of runtime/imports that linux/windows/host.c hasn't written yet. Each says
# its name on standard error and answers 0; a real one (a strong definition) takes its place with no change here. C for
# the Linux engine's host, see docs/windows-on-linux.md.
import sys

root = sys.argv[1] if len(sys.argv) > 1 else "."
out = sys.argv[2] if len(sys.argv) > 2 else "build/linux/host-unwritten.c"
names = []
for line in open(root + "/runtime/imports"):
    parts = line.split()
    if not parts:
        continue
    name = parts[0]
    if name.startswith(("tape_", "mast_", "x86_")) and name.isidentifier() and name not in names:
        names.append(name)
with open(out, "w") as f:
    f.write("// Copyright 2026 MetalSharp\n// SPDX-License-Identifier: AGPL-3.0-only\n")
    f.write("// Written by linux/windows/stubs.py: the host functions of runtime/imports that aren't written yet.\n")
    f.write("#include <stdint.h>\n#include <stdio.h>\n#include <unistd.h>\n")
    for name in names:
        f.write("__attribute__((weak)) uint64_t %s(void) { char b[128]; int n = snprintf(b, sizeof b, \"host stub: %s\\n\"); write(2, b, (size_t)n); return 0; }\n" % (name, name))
