#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# check.sh: checks the translator's simulation theorem with Lean, then checks that the words the translator puts
# for each form the theorem covers decode, by the arm64 model, to the instructions the theorem is about.
# `cpu/build.sh` comes first.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../.." && pwd)
out="$root/build/cpu-proof"
mkdir -p "$out"
(cd "$here" && lake build Translation templates)
# Nothing in the theorem may rest on an unproved step.
if grep -rn "sorry\|admit" "$here/Translation" "$here/Translation.lean"; then echo "check.sh: an unproved step"; exit 1; fi
clang -arch arm64 -mmacosx-version-min=27.0 -O1 -Wall "$root/cpu/test/templates.c" "$root/build/cpu.o" "$root/build/tables.s" \
  "$root/cpu/host.s" -o "$out/templates"
"$out/templates" > "$out/templates.txt"
"$here/.lake/build/bin/templates" < "$out/templates.txt"
