#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/system/hive.sh: the registry that processes of a container share, see hive.c: one run changes it together with a child
# and writes the hive anew at its end, and two more find what both wrote. `host/build.sh` comes first. MAST_FRAMEWORK names
# another framework than build's, MAST_OUT another place for what this makes, and KIND=i686 makes the program a 32-bit one.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/system out=${MAST_OUT:-$PWD/build/tests/hive}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
${KIND:-x86_64}-w64-mingw32-gcc -s -O2 -Wall "$here/hive.c" -o "$out/hive.exe" -ladvapi32
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
failed=0
for name in first second third; do
  timeout 100 "$mast" run "$out/hive.exe" $name | tee "$out/$name.txt" || true
  grep -q "^$name: done, 0 failed" "$out/$name.txt" || failed=$((failed + 1))
done
size=$(stat -f %z "$out"/containers/*/.mast.registry)
echo "the hive has $size bytes"
[ "$size" -lt 4000 ] || { echo "it wasn't written anew"; failed=$((failed + 1)); }
[ $failed = 0 ] && echo "hive: passed" || { echo "hive: $failed failed"; exit 1; }
