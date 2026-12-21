#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/sockets/run.sh [CHECK]: Windows Sockets on loopback, translated and once with the interpreter alone.
# `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/sockets
rm -rf "$out" && mkdir -p "$out"
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/sockets/net.c -o "$out/net.exe" -lws2_32 -lmswsock
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations"
mast=$PWD/build/mast.framework/Helpers/mast
failed=0
echo "translated:"
(cd "$out" && "$mast" run net.exe ${1:+"$1"}) || failed=$((failed + 1))
echo "interpreted:"
(cd "$out" && MAST_INTERPRET=1 "$mast" run net.exe ${1:+"$1"}) || failed=$((failed + 1))
[ "$failed" = 0 ] && echo "sockets: passed" || { echo "sockets: $failed runs failed"; exit 1; }
