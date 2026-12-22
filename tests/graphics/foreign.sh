#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/graphics/foreign.sh: Direct3D 11 in a window of another process, see foreign.c, as a 64-bit and a 32-bit program.
# The picture of the window has to be orange where the other process draws. MAST_FRAMEWORK names another package to test,
# and MAST_OUT another place for what this makes.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=${MAST_OUT:-$PWD/build/tests/foreign}
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_BUNDLES="$out/bundles"
failed=0
for kind in x86_64 i686; do
  program=$out/foreign-$kind.exe entry=start
  [ $kind = x86_64 ] || entry=_start
  $kind-w64-mingw32-gcc -O1 -Wall -Werror -fno-builtin -mno-stack-arg-probe -nostdlib -Wl,-e,$entry -Wl,--subsystem,console tests/graphics/foreign.c \
    -o "$program" -ld3d11 -ldxgi -luser32 -lgdi32 -lkernel32 -lgcc
  for how in direct child; do
    base=$out/$how-$kind code=0
    rm -f "$base.png" "$base.bmp"
    printf 'window Direct3D\nwait 2500\nscreen %s\nclick 150 100\nwait 300\ntype a\n' "$base.png" > "$base.script"
    MAST_INPUT_SCRIPT="$base.script" timeout 60 "$mast" run "$program" $how > "$base.txt" 2> "$base.log" || code=$?
    grep -Eq "^frames [1-9][0-9]*, bad 0" "$base.txt" && ! grep -q "can't be shown" "$base.log" || code=1
    # The mouse and the keyboard are the child's own process's.
    [ $how = direct ] || { grep -q "^button at 50 40" "$base.txt" && grep -q "^character a" "$base.txt"; } || code=3
    # A point in the frame, away from the square that moves: 200, 150 of the client area, under the title of 32.
    sips -s format bmp "$base.png" --out "$base.bmp" > /dev/null
    python3 - "$base.bmp" <<'P' || code=2
import sys
d = open(sys.argv[1], 'rb').read()
n = lambda at, size=4: int.from_bytes(d[at:at + size], 'little', signed=True)
start, width, height, depth = n(10), n(18), n(22), n(28, 2) // 8
scale = width / 500
x, y = int(200 * scale), int(182 * scale)
row = (width * depth + 3) // 4 * 4
at = start + (height - 1 - y if height > 0 else y) * row + x * depth
b, g, r = d[at:at + 3]
print(f"  at 200, 150: {r} {g} {b}")
sys.exit(not (r > 200 and 90 < g < 180 and b < 90))
P
    if [ $code = 0 ]; then echo "$how $kind: ok"; else echo "$how $kind: FAILED ($code)"; failed=$((failed + 1)); fi
  done
done
[ $failed = 0 ] && echo "foreign: passed" || { echo "foreign: $failed failed"; exit 1; }
