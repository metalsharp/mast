#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/urls/run.sh: urlmon's downloads from a server on this Mac, in both widths. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/urls
rm -rf "$out" && mkdir -p "$out"
export MAST_TRANSLATIONS="$out/translations"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
python3 -B tests/urls/server.py "$out/port" & server=$!
trap 'kill $server 2>/dev/null' EXIT
for i in $(seq 50); do [ -s "$out/port" ] && break; sleep 0.1; done
failed=0
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O2 -Wall -Wno-parentheses -Wno-unused tests/urls/program.c -o "$out/$c.exe" -lurlmon -lole32 -luuid -lwldap32 -ladvapi32
  (MAST_CONTAINERS="$out/$c" "$mast" run "$out/$c.exe" "$(cat "$out/port")" > "$out/$c.txt" 2>&1) & 
done
for j in $(jobs -p); do [ "$j" = "$server" ] || wait "$j" || failed=$((failed + 1)); done
cat "$out"/*.txt
[ "$failed" = 0 ] && echo "urls: passed" || { echo "urls: $failed runs failed"; exit 1; }
