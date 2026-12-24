#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/sockets/offline.sh: `mast run --no-network` in both widths, see offline.c. MAST names another `mast`.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/offline
rm -rf "$out" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_CHOICES=none MAST_LOGS=none
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
failed=0
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O2 -Wall -static tests/sockets/offline.c -o "$out/$c.exe" -lws2_32 -liphlpapi -lwininet -lsensapi
  (cd "$out" && "$mast" run --no-network "$c.exe") || failed=$((failed + 1))
done
[ "$failed" = 0 ] && echo "offline: passed" || { echo "offline: $failed runs failed"; exit 1; }
