#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/found.sh: found.c as a 64-bit and a 32-bit program. MAST names another mast than build/mast.framework's.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/processes out=$PWD/build/tests/found
rm -rf "$out" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none
failed=0
for bits in 64 32; do
  [ $bits = 64 ] && compiler=x86_64-w64-mingw32-gcc || compiler=i686-w64-mingw32-gcc
  $compiler -O2 -Wall -Wno-format -Wno-cast-function-type "$here/found.c" -o "$out/found$bits.exe" -lgdi32 -lsetupapi
  echo "$bits-bit"
  (cd "$out" && timeout 90 "$mast" run "$out/found$bits.exe") > "$out/$bits.txt" 2>&1 || failed=$((failed + 1))
  sed 's/^/  /' "$out/$bits.txt"
  grep -q "^done, [0-9]* checks, 0 failed" "$out/$bits.txt" || failed=$((failed + 1))
done
[ $failed = 0 ] && echo "found: passed" || { echo "found: FAILED"; exit 1; }
