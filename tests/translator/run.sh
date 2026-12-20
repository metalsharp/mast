#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/translator/run.sh [ROUNDS [SIZE]]: runs programs of mingw-w64 with the translator and with the interpreter
# alone, and checks that they print the same. It says how long each took. SIZE is the log2 of work.exe's text, 20 if
# not given; at 20 the interpreter takes about five minutes. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/translator out=build/tests/translator rounds=${1:-1} size=${2:-20}
rm -rf "$out" && mkdir -p "$out/containers"
x86_64-w64-mingw32-gcc -O2 "$here/work.c" -o "$out/work.exe"
x86_64-w64-mingw32-gcc -O1 "$here/changes.c" -o "$out/changes.exe"
mast=build/mast.framework/Helpers/mast
export MAST_CONTAINERS="$PWD/$out/containers"
now() { python3 -c 'import time; print(time.time())'; }
for program in "work.exe $rounds $size" "changes.exe"; do
  set -- $program
  program=$1 && shift
  start=$(now)
  "$mast" run "$out/$program" "$@" > "$out/translated.txt"
  middle=$(now)
  MAST_INTERPRET=1 "$mast" run "$out/$program" "$@" > "$out/interpreted.txt"
  end=$(now)
  cmp -s "$out/translated.txt" "$out/interpreted.txt" || { echo "$program: the output differs"; diff "$out/translated.txt" "$out/interpreted.txt"; exit 1; }
  python3 -c "import sys; a, b, c = map(float, sys.argv[1:4]); print('%s: the same output; %.2f s translated, %.2f s interpreted, %.1f times as fast' % (sys.argv[4], b - a, c - b, (c - b) / (b - a)))" "$start" "$middle" "$end" "$program"
  sed 's/^/  /' "$out/translated.txt"
done
