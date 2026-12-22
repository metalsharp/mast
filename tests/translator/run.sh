#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/translator/run.sh [ROUNDS [SIZE]]: runs programs of mingw-w64 with the translator and with the interpreter
# alone, and checks that they print the same. It says how long each took. SIZE is the log2 of work.exe's text, 20 if
# not given; at 20 the interpreter takes about five minutes. Then it checks the translation cache: a program's second
# run takes its blocks from the cache and prints the same, and a file that was changed is refused and removed.
# Last, an image translated at its preferred base is loaded from the cache at another one.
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
# One bit of each file changed: of a block, which is then translated instead, and of the table, which the tag covers.
change() { # what of it
  for file in "$MAST_TRANSLATIONS"/*; do
    case "$file" in *-used|*-busy) continue ;; esac
    python3 -I - "$file" "$1" <<'EOF'
import struct, sys
p, what = sys.argv[1:]
b = bytearray(open(p, "rb").read())
table = 208 + 64
if what == "table": b[table + 16] ^= 1
else:
    blocks = 208 + struct.unpack_from("<Q", b, 208 + 32)[0]
    for i in range(blocks, len(b), 16): b[i] ^= 1
open(p, "wb").write(b)
EOF
  done
}
change blocks
MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/changes.exe" > "$out/cached.txt" 2> "$out/said.txt"
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "changes.exe: the output with changed blocks differs"; exit 1; }
change table
MAST_TRANSLATE_WAIT=1 MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/changes.exe" > "$out/cached.txt" 2> "$out/said.txt"
grep -q "failed its check" "$out/said.txt" || { echo "a changed translation was not refused"; cat "$out/said.txt"; exit 1; }
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "changes.exe: the output after a refused file differs"; exit 1; }
echo "translation cache: a changed block or file is refused, and the program runs the same"

# An image moved from the base it was translated at: shift.dll, translated where it prefers to be when moved_a.exe
# loads it, and taken from the cache by moved_b.exe, where blocker.dll has that base first.
mkdir -p "$out/moved"
x86_64-w64-mingw32-gcc -O2 -mcmodel=large -shared "$here/shift.c" -o "$out/moved/shift.dll" -Wl,--image-base,0x1e000000000 -Wl,--out-implib,"$out/moved/libshift.a"
x86_64-w64-mingw32-gcc -O2 -shared "$here/blocker.c" -o "$out/moved/blocker.dll" -Wl,--image-base,0x1e000000000 -L"$out/moved" -lshift -Wl,--out-implib,"$out/moved/libblocker.a"
x86_64-w64-mingw32-gcc -O2 "$here/moved.c" -o "$out/moved/moved_a.exe" -L"$out/moved" -lshift
x86_64-w64-mingw32-gcc -O2 -DBLOCKED "$here/moved.c" -o "$out/moved/moved_b.exe" -L"$out/moved" -lblocker -lshift
rm -rf "$MAST_TRANSLATIONS"
MAST_INTERPRET=1 "$mast" run "$out/moved/moved_a.exe" > "$out/interpreted.txt" 2> "$out/where.txt"
grep -q "its preferred base" "$out/where.txt" || { echo "moved_a.exe: shift.dll isn't at its preferred base"; exit 1; }
MAST_TRANSLATE_WAIT=1 "$mast" run "$out/moved/moved_a.exe" > /dev/null 2>&1
MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/moved/moved_b.exe" > "$out/cached.txt" 2> "$out/said.txt"
grep -q "another base" "$out/said.txt" || { echo "moved_b.exe: shift.dll wasn't moved"; cat "$out/said.txt"; exit 1; }
grep -q "blocks from the translation cache for shift.dll, moved" "$out/said.txt" || { echo "moved_b.exe: shift.dll's translation wasn't taken"; cat "$out/said.txt"; exit 1; }
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "moved_b.exe: the output differs"; diff "$out/cached.txt" "$out/interpreted.txt"; exit 1; }
echo "translation cache: $(grep -o '[0-9]* blocks from the translation cache for shift.dll, moved' "$out/said.txt"), the same output"

# A DLL that LoadLibrary brings: looked up when it loads, and translated by a mast-translate that loads it too.
x86_64-w64-mingw32-gcc -O2 -DSALT=7 -shared "$here/shift.c" -o "$out/moved/late.dll"
x86_64-w64-mingw32-gcc -O2 "$here/late.c" -o "$out/moved/late.exe"
MAST_INTERPRET=1 "$mast" run "$out/moved/late.exe" > "$out/interpreted.txt"
MAST_TRANSLATE_WAIT=1 "$mast" run "$out/moved/late.exe" > /dev/null
MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/moved/late.exe" > "$out/cached.txt" 2> "$out/said.txt"
grep -q "blocks from the translation cache for late.dll" "$out/said.txt" || { echo "late.exe: late.dll's translation wasn't taken"; cat "$out/said.txt"; exit 1; }
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "late.exe: the output differs"; exit 1; }
echo "translation cache: $(grep -o '[0-9]* blocks from the translation cache for late.dll[a-z, ]*' "$out/said.txt"), loaded by LoadLibrary, the same output"
