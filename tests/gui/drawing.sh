#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/gui/drawing.sh: drawing with GDI, fonts that programs add and windows with a region, in 64 and 32 bits: drawing.c
# reads its pixels back, fontlists.cpp asks DirectWrite and GDI+ for an added font, the window of a program that is busy is
# looked at, and so are shaped ones, which are asked for clicks too. MAST names another mast than build/mast.framework's.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/gui out=$PWD/build/tests/gui-drawing mast=${MAST:-$PWD/build/mast.framework/Helpers/mast} failed=0
rm -rf "$out" && mkdir -p "$out"
python3 "$here/font.py" "$out"
export MAST_CONTAINERS="$out/containers" MAST_FULL_SCREEN=window MAST_AUDIO=null
for c in 64:x86_64 32:i686; do
  bits=${c%:*}
  "${c#*:}-w64-mingw32-gcc" -O1 -Wall "$here/drawing.c" -lgdi32 -o "$out/drawing$bits.exe"
  "${c#*:}-w64-mingw32-g++" -O1 -Wall -static "$here/fontlists.cpp" -lgdiplus -ldwrite -lgdi32 -o "$out/fontlists$bits.exe"
  timeout 90 "$mast" run "$out/drawing$bits.exe" || failed=$((failed + 1))
  timeout 90 "$mast" run "$out/fontlists$bits.exe" || failed=$((failed + 1))
  printf '%s\n' "window Shape front" "wait 1200" "scene $out/shapes$bits.png" "hit 20 20" "hit 280 280" "window Shape framed" "hit 2 2" "hit 150 100" > "$out/shapes.script"
  MAST_INPUT_SCRIPT="$out/shapes.script" timeout 60 "$mast" run "$out/drawing$bits.exe" show > "$out/shapes$bits.txt" 2> "$out/shapes$bits.log" || failed=$((failed + 1))
  want="hit 20 20 Shape front|hit 280 280 Shape behind|hit 2 2 none|hit 150 100 Shape framed|"
  [ "$(grep '^hit' "$out/shapes$bits.txt" | tr -d '\r' | tr '\n' '|')" = "$want" ] || { echo "FAIL: clicks on shaped windows: $(cat "$out/shapes$bits.txt")"; failed=$((failed + 1)); }
  # What a program drew before it got busy is seen.
  printf '%s\n' "window Busy" "wait 1500" "snap $out/busy$bits.png" > "$out/busy.script"
  MAST_INPUT_SCRIPT="$out/busy.script" timeout 60 "$mast" run "$out/drawing$bits.exe" busy > "$out/busy$bits.log" 2>&1 || failed=$((failed + 1))
  python3 tests/display/pixels.py "$out/busy$bits.png" .5,.2=0000ff .5,.8=ff0000 || failed=$((failed + 1))
  # The red window's half of its square, the green one behind in the other half, and the blue one.
  python3 tests/display/pixels.py "$out/shapes$bits.png" .03,.5=00ff00 .1,.2=ff0000 .4,.2=ff0000 .4,.75=00ff00 .8,.4=0000ff || failed=$((failed + 1))
done
[ "$failed" = 0 ] && echo "drawing: passed" || { echo "drawing: $failed failed"; exit 1; }
