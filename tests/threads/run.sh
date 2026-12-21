#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/threads/run.sh [ROUNDS]: the threaded stress corpus, ROUNDS times with the translator and once with the
# interpreter alone. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/threads
rm -rf "$out" && mkdir -p "$out"
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/threads/stress.c -o "$out/stress.exe" -lsynchronization
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations"
mast=$PWD/build/mast.framework/Helpers/mast
failed=0
for round in $(seq "${1:-3}"); do
  echo "round $round, translated:"
  (cd "$out" && "$mast" run stress.exe) || failed=$((failed + 1))
done
echo "interpreted:"
(cd "$out" && MAST_INTERPRET=1 "$mast" run stress.exe) || failed=$((failed + 1))
[ "$failed" = 0 ] && echo "threads: passed" || { echo "threads: $failed runs failed"; exit 1; }
