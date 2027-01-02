#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/graphics/compose.sh: DirectComposition, in 64-bit and 32-bit programs, by pictures of the window as the Mac shows it, see compose.cpp: the
# tree after the first Commit, the same while changes aren't committed, after the next Commit, and once the target is gone. With DXVK, which has no
# layers for it, a program is told that there is no DirectComposition.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/compose}
rm -rf "${out:?}" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_LOGS=none MAST_CHOICES=none
bad=0
# Places of the window of 400 by 300, with what is there.
at() { local x=${1%,*} y=${1#*,}; echo "$(echo "scale=4; ($x + .5) / 400" | bc),$(echo "scale=4; ($y + .5) / 300" | bc)=$2"; }
rest=("$(at 185,70 00ff00)" "$(at 155,70 ffffff)" "$(at 215,70 ffffff)" "$(at 315,50 00ffff)" "$(at 345,50 ff8000)" "$(at 45,210 0000ff)" "$(at 90,210 ffffff)" "$(at 210,210 808080)" "$(at 390,290 ffffff)")
first=("$(at 100,100 ff0000)" "$(at 45,45 ffff00)" "$(at 130,130 ff00ff)" "$(at 330,210 bfbfbf)" "${rest[@]}")
after=("$(at 70,100 ffffff)" "$(at 45,45 ffff00)" "$(at 130,130 ffffff)" "$(at 270,150 ff0000)" "$(at 330,110 ff0000)" "$(at 330,230 bfbfbf)" "${rest[@]}")
gone=("$(at 100,100 ffffff)" "$(at 185,70 ffffff)" "$(at 330,50 ffffff)" "$(at 45,210 ffffff)")
for bits in 64 32; do
  o=$out/$bits; mkdir "$o"
  cxx=x86_64-w64-mingw32-g++; [ $bits = 32 ] && cxx=i686-w64-mingw32-g++
  $cxx -O2 -Wall -Wno-non-virtual-dtor tests/graphics/compose.cpp -o "$o/compose.exe" -static -ld3d11 -ld3d12 -ldxgi -ldxguid -luuid -luser32 -lgdi32 || exit 1
  printf 'window Compose\nwait 2500\nscreen %s\nwait 3500\nscreen %s\nwait 3500\nscreen %s\nwait 3500\nscreen %s\n' "$o/first.png" "$o/waiting.png" "$o/after.png" "$o/gone.png" > "$o/script"
  why=
  MAST_BRIDGES=Mullion MAST_INPUT_SCRIPT="$o/script" perl -e 'alarm 90; exec @ARGV' "$mast" run "$o/compose.exe" > "$o/log.txt" 2>&1 || why="$(grep -a FAILED "$o/log.txt" || echo "it didn't end well")"
  look() { local p=$1; shift; python3 tests/display/pixels.py "$o/$p.png" "$@" > "$o/$p.txt" 2>&1 || why="$why$(tr '\n' ' ' < "$o/$p.txt")"; }
  look first "${first[@]}"; look waiting "${first[@]}"; look after "${after[@]}"; look gone "${gone[@]}"
  if [ -z "$why" ]; then echo "$bits-bit: ok"; else echo "$bits-bit: FAILED: $why"; bad=1; fi
done
MAST_BRIDGES=DXVK perl -e 'alarm 60; exec @ARGV' "$mast" run "$out/64/compose.exe" refused > "$out/refused.txt" 2>&1 && echo "DXVK: refused, ok" || { echo "DXVK: FAILED: $(tail -1 "$out/refused.txt")"; bad=1; }
[ $bad = 0 ] && echo "compose: passed" || { echo "compose: failed"; exit 1; }
