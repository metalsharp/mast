#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/broker.sh: objects that processes share by inheritance and DuplicateHandle, and the memory of a suspended
# process, see broker.c, as a 64-bit and a 32-bit program. `host/build.sh` comes first. MAST_FRAMEWORK names another framework
# than build's, and MAST_OUT another place for what this makes.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/processes out=${MAST_OUT:-$PWD/build/tests/broker}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
failed=0
for kind in x86_64 i686; do
  $kind-w64-mingw32-gcc -s -O2 -Wall -Wno-missing-braces "$here/broker.c" -o "$out/$kind.exe"
  timeout 150 "$mast" run "$out/$kind.exe" > "$out/$kind.txt" || true
  cat "$out/$kind.txt"
  if grep -q "^broker: done, 0 failed" "$out/$kind.txt"; then echo "$kind: passed"; else echo "$kind: failed"; failed=$((failed + 1)); fi
done
[ $failed = 0 ] && echo "broker: passed" || { echo "broker: $failed failed"; exit 1; }
