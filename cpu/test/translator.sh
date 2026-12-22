#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# translator.sh [COUNT [SEED]]: tests the translator apart from the model. COUNT random runs of instructions go both
# through the interpreter alone and through the translator, and must end the same; so must each form that `blocks.py`
# names, alone and with many numbers, also as a processor without FEAT_AFP runs them; then code that writes code must
# see what it wrote, what is translated ahead must be all that jumps and calls reach, and locked instructions must be
# exact and in order between threads. `../build.sh` comes first.
# `run.sh` with TRANSLATE set compares the translator with the model.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../.." && pwd)
out="$root/build/cpu-translator" count=${1:-10000} seed=${2:-1}
rm -rf "$out" && mkdir -p "$out"
for test in blocks changes atomics ahead; do
  clang -arch arm64 -mmacosx-version-min=27.0 -O1 -Wall "$here/$test.c" "$root/build/cpu.o" "$root/build/tables.s" "$here/../host.s" -o "$out/$test"
done
python3 "$here/blocks.py" "$count" "$seed" > "$out/blocks.txt"
"$out/blocks" < "$out/blocks.txt"
AHEAD=1 "$out/blocks" < "$out/blocks.txt"
AHEAD=1 MOVED=1 "$out/blocks" < "$out/blocks.txt"
MAST_NO_AFP=1 "$out/blocks" < "$out/blocks.txt"
python3 "$here/blocks.py" 20 "$seed" each > "$out/each.txt"
EACH=50 "$out/blocks" < "$out/each.txt"
MAST_NO_AFP=1 EACH=50 "$out/blocks" < "$out/each.txt"
"$out/changes" 5000
"$out/ahead"
"$out/atomics" 10000
