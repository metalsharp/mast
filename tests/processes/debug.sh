#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/debug.sh [-PART]: programs that debug others, in both widths, see debug.c. MAST names another `mast`.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/debug
rm -rf "$out" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
failed=0
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O2 -Wall -static tests/processes/debug.c -o "$out/debug-$c.exe"
  mkdir -p "$out/$c" && mv "$out/debug-$c.exe" "$out/$c/debug.exe"
  $c-w64-mingw32-gcc -O2 -Wall -DDLL -shared -static tests/processes/debug.c -o "$out/$c/debug-dll.dll"
  echo "$c:"
  (cd "$out/$c" && "$mast" run debug.exe ${1:+"$1"}) || failed=$((failed + 1))
done
echo "a 32-bit program under a 64-bit one:"
cp "$out/i686/debug.exe" "$out/x86_64/debug32.exe"
(cd "$out/x86_64" && "$mast" run debug.exe -small 'D:\debug32.exe') || failed=$((failed + 1))
echo "interpreted:"
(cd "$out/x86_64" && MAST_INTERPRET=1 "$mast" run debug.exe) || failed=$((failed + 1))
[ "$failed" = 0 ] && echo "debug: passed" || { echo "debug: $failed runs failed"; exit 1; }
