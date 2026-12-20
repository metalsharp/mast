#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/translator/run.sh [ROUNDS [SIZE]]: runs programs of mingw-w64 with the translator and with the interpreter
# alone, and checks that they print the same. It says how long each took. SIZE is the log2 of work.exe's text, 20 if
# not given; at 20 the interpreter takes about five minutes. Then it checks the translation cache: a program's second
# run takes its blocks from the cache and prints the same, and a file that was changed is refused and removed.
# `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/translator out=build/tests/translator rounds=${1:-1} size=${2:-20}
rm -rf "$out" && mkdir -p "$out/containers"
x86_64-w64-mingw32-gcc -O2 "$here/work.c" -o "$out/work.exe"
x86_64-w64-mingw32-gcc -O1 "$here/changes.c" -o "$out/changes.exe"
mast=build/mast.framework/Helpers/mast
export MAST_CONTAINERS="$PWD/$out/containers" MAST_TRANSLATIONS="$PWD/$out/translations"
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

# The cache: the first run translates ahead and waits for it, the second takes what it wrote.
rm -rf "$MAST_TRANSLATIONS"
for program in work.exe changes.exe; do
  args=$([ "$program" = work.exe ] && echo "$rounds 16" || true)
  MAST_INTERPRET=1 "$mast" run "$out/$program" $args > "$out/interpreted.txt"
  MAST_TRANSLATE_WAIT=1 "$mast" run "$out/$program" $args > /dev/null
  MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/$program" $args > "$out/cached.txt" 2> "$out/said.txt"
  cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "$program: the output from the cache differs"; exit 1; }
  grep -q "blocks from the translation cache" "$out/said.txt" || { echo "$program: nothing came from the cache"; cat "$out/said.txt"; exit 1; }
  echo "$program: $(sed 's/^mast: //' "$out/said.txt"), the same output"
done
# One bit of each file's code changed.
for file in "$MAST_TRANSLATIONS"/*-v*; do
  python3 -I -c 'import sys; p = sys.argv[1]; b = bytearray(open(p, "rb").read()); b[-64] ^= 1; open(p, "wb").write(b)' "$file"
done
MAST_TRANSLATE_WAIT=1 MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/changes.exe" > "$out/cached.txt" 2> "$out/said.txt"
grep -q "failed its check" "$out/said.txt" || { echo "a changed translation was not refused"; cat "$out/said.txt"; exit 1; }
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "changes.exe: the output after a refused file differs"; exit 1; }
echo "translation cache: a changed file is refused, and the program runs the same"
