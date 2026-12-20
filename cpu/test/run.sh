#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# run.sh [COUNT [SEED]]: compares the interpreter with Rattle's x86 model, on COUNT random cases for each opcode
# and prefix. `../build.sh` comes first. It splits the work among the processors.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../.." && pwd)
out="$root/build/cpu-test" count=${1:-20} seed=${2:-1}
rm -rf "$out" && mkdir -p "$out"
clang -arch arm64 -mmacosx-version-min=27.0 -O1 -Wall "$here/cases.c" "$root/build/cpu.o" "$root/build/tables.s" "$here/../host.s" -o "$out/cases"
python3 "$here/cases.py" "$root/build/probe.txt" "$count" "$seed" > "$out/all"
awk -v out="$out/part." '{ print > (out "0" NR % 8) }' "$out/all"
for part in "$out"/part.??; do
  ("$here/../model/.lake/build/bin/oracle" < "$part" > "$part.model") &
  "$out/cases" < "$part" > "$part.mine"
done
wait
cat "$out"/part.?? > "$out/cases.txt"
cat "$out"/part.??.model > "$out/model.txt"
cat "$out"/part.??.mine > "$out/mine.txt"
python3 "$here/compare.py" "$out/cases.txt" "$out/model.txt" "$out/mine.txt"
