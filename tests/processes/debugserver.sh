#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/debugserver.sh: `mast debug`, for programs of both widths, with a client of its own and with the Mac's lldb if it is
# there. MAST names another `mast`.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/debugserver
rm -rf "${out:?}" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
bad=0
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -g -O1 -Wall -static tests/processes/debugserver.c -o "$out/$c.exe" || exit 1
  python3 tests/processes/debugserver.py "$mast" "$out/$c.exe" || bad=1
  command -v lldb > /dev/null || continue
  "$mast" debug --port 4713 "$out/$c.exe" > "$out/$c.txt" 2>&1 & program=$!
  for i in $(seq 100); do grep -q gdb-remote "$out/$c.txt" && break; sleep 0.1; done
  perl -e 'alarm 60; exec @ARGV' lldb --no-lldbinit --batch -o 'gdb-remote 4713' -o 'b times' -o c -o bt -o kill "$out/$c.exe" > "$out/$c.lldb" 2>&1
  wait "$program"
  grep -q 'frame #1.*main' "$out/$c.lldb" && echo "lldb, $c: stops in the program's function, called by main" || { echo "FAIL: lldb, $c"; tail -20 "$out/$c.lldb"; bad=1; }
done
[ $bad = 0 ] && echo "debugserver: passed" || { echo "debugserver: failed"; exit 1; }
