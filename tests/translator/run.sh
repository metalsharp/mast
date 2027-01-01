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
mast=${MAST:-build/mast.framework/Helpers/mast}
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

# Instructions that read the kernel's registers, in both widths, translated and not.
for kind in x86_64 i686; do
  $kind-w64-mingw32-gcc -O1 -Wall "$here/system.c" -o "$out/system-$kind.exe"
  "$mast" run "$out/system-$kind.exe"
  MAST_INTERPRET=1 "$mast" run "$out/system-$kind.exe"
done

# AVX, AVX2, FMA, F16C, BMI, AES and what comes with them, the same way: each form against SSE's or against C, faults at the
# ends of pages, cpuid, and the upper halves of the registers in threads' and exceptions' contexts. Also as a processor
# without FEAT_AFP translates them.
for kind in x86_64 i686; do
  $kind-w64-mingw32-gcc -O1 -msse2 -static "$here/avx.c" -o "$out/avx-$kind.exe"
  "$mast" run "$out/avx-$kind.exe" 12
  MAST_NO_AFP=1 "$mast" run "$out/avx-$kind.exe" 6
  MAST_INTERPRET=1 "$mast" run "$out/avx-$kind.exe" 6
done

# Random sequences of AVX2 with faults, jumps and SSE between: all registers, and what a handler finds, as the interpreter has them.
x86_64-w64-mingw32-gcc -O1 -Wall -static "$here/uppers.c" -o "$out/uppers.exe"
"$mast" run "$out/uppers.exe" 30000 > "$out/uppers.txt"
MAST_INTERPRET=1 "$mast" run "$out/uppers.exe" 30000 > "$out/uppers-interpreted.txt"
cmp "$out/uppers.txt" "$out/uppers-interpreted.txt"
[ "$(wc -l < "$out/uppers.txt")" -eq 10 ] || { echo "uppers.exe: it didn't reach its end"; exit 1; }
echo "uppers.exe: $(tail -1 "$out/uppers.txt" | tr -d '\r')"

# A thread that waited while the table of addresses grew looks its jumps up as fast as a new one.
x86_64-w64-mingw32-gcc -O2 -Wall -static "$here/resized.c" -o "$out/resized.exe"
"$mast" run "$out/resized.exe"
# MXCSR's flags around calls of the C runtime's math, which run on the Mac's library: the same as the interpreter's.
x86_64-w64-mingw32-gcc -O1 -Wall -static "$here/raised.c" -o "$out/raised.exe"
"$mast" run "$out/raised.exe" > "$out/raised.txt"
MAST_INTERPRET=1 "$mast" run "$out/raised.exe" > "$out/raised-interpreted.txt"
cmp "$out/raised.txt" "$out/raised-interpreted.txt"
tr -d '\r' < "$out/raised.txt"

# Addresses that no program can have, also with the table of pages elsewhere than at the end of the process's addresses.
x86_64-w64-mingw32-gcc -O1 -Wall -Wno-format -static "$here/addresses.c" -o "$out/addresses.exe"
"$mast" run "$out/addresses.exe"
MAST_NO_TABLE_END=1 "$mast" run "$out/addresses.exe"
MAST_INTERPRET=1 "$mast" run "$out/addresses.exe"

# x87's registers across exceptions, system calls and other threads' contexts.
x86_64-w64-mingw32-gcc -O1 -Wall -static "$here/x87.c" -o "$out/x87.exe"
"$mast" run "$out/x87.exe"
MAST_INTERPRET=1 "$mast" run "$out/x87.exe"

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
# Once with a base above 4 GB, and once with one below, as the DLLs of Visual C++ 2010 have.
for base in 0x1e000000000 0x79730000; do
mkdir -p "$out/moved"
x86_64-w64-mingw32-gcc -O2 -mcmodel=large -DBASE="${base}ull" -shared "$here/shift.c" -o "$out/moved/shift.dll" -Wl,--image-base,$base -Wl,--out-implib,"$out/moved/libshift.a"
x86_64-w64-mingw32-gcc -O2 -shared "$here/blocker.c" -o "$out/moved/blocker.dll" -Wl,--image-base,$base -L"$out/moved" -lshift -Wl,--out-implib,"$out/moved/libblocker.a"
x86_64-w64-mingw32-gcc -O2 -DBASE="${base}ull" "$here/moved.c" -o "$out/moved/moved_a.exe" -L"$out/moved" -lshift
x86_64-w64-mingw32-gcc -O2 -DBLOCKED -DBASE="${base}ull" "$here/moved.c" -o "$out/moved/moved_b.exe" -L"$out/moved" -lblocker -lshift
rm -rf "$MAST_TRANSLATIONS"
MAST_INTERPRET=1 "$mast" run "$out/moved/moved_a.exe" > "$out/interpreted.txt" 2> "$out/where.txt"
grep -q "its preferred base" "$out/where.txt" || { echo "moved_a.exe: shift.dll isn't at its preferred base"; exit 1; }
MAST_TRANSLATE_WAIT=1 "$mast" run "$out/moved/moved_a.exe" > /dev/null 2>&1
MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/moved/moved_b.exe" > "$out/cached.txt" 2> "$out/said.txt"
grep -q "another base" "$out/said.txt" || { echo "moved_b.exe: shift.dll wasn't moved"; cat "$out/said.txt"; exit 1; }
grep -q "blocks from the translation cache for shift.dll, moved" "$out/said.txt" || { echo "moved_b.exe: shift.dll's translation wasn't taken"; cat "$out/said.txt"; exit 1; }
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "moved_b.exe: the output differs"; diff "$out/cached.txt" "$out/interpreted.txt"; exit 1; }
echo "translation cache: preferring $base, $(grep -o '[0-9]* blocks from the translation cache for shift.dll, moved' "$out/said.txt"), the same output"
done

# A DLL that LoadLibrary brings: looked up when it loads, and translated by a mast-translate that loads it too.
x86_64-w64-mingw32-gcc -O2 -DSALT=7 -shared "$here/shift.c" -o "$out/moved/late.dll"
x86_64-w64-mingw32-gcc -O2 "$here/late.c" -o "$out/moved/late.exe"
MAST_INTERPRET=1 "$mast" run "$out/moved/late.exe" > "$out/interpreted.txt"
MAST_TRANSLATE_WAIT=1 "$mast" run "$out/moved/late.exe" > /dev/null
MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/moved/late.exe" > "$out/cached.txt" 2> "$out/said.txt"
grep -q "blocks from the translation cache for late.dll" "$out/said.txt" || { echo "late.exe: late.dll's translation wasn't taken"; cat "$out/said.txt"; exit 1; }
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "late.exe: the output differs"; exit 1; }
echo "translation cache: $(grep -o '[0-9]* blocks from the translation cache for late.dll[a-z, ]*' "$out/said.txt"), loaded by LoadLibrary, the same output"
# One that is loaded and freed over and over before its translation is there: one process is started for it, not one each time.
x86_64-w64-mingw32-gcc -O2 -DSALT=8 -shared "$here/shift.c" -o "$out/moved/again.dll"
x86_64-w64-mingw32-gcc -O2 -Wall "$here/again.c" -o "$out/moved/again.exe"
MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/moved/again.exe" > "$out/again.txt" 2> "$out/said.txt" || { echo "again.exe failed"; cat "$out/again.txt"; exit 1; }
asks=$(grep -c "a process to translate for again.dll" "$out/said.txt" || true)
[ "$asks" = 1 ] || { echo "again.exe: $asks processes to translate one DLL"; exit 1; }
echo "translation cache: again.dll loaded 40 times, and one process to translate it"
# The same file with other code, of the same size and from the same time: what was kept for the old one isn't for it.
x86_64-w64-mingw32-gcc -O2 -DSALT=9 -shared "$here/shift.c" -o "$out/moved/other.dll"
[ "$(stat -f %z "$out/moved/other.dll")" = "$(stat -f %z "$out/moved/late.dll")" ] || { echo "the changed late.dll has another size, so it shows less"; exit 1; }
cp "$out/moved/late.dll" "$out/moved/first.dll"
touch -r "$out/moved/late.dll" "$out/moved/other.dll" "$out/moved/first.dll"
cp -p "$out/moved/other.dll" "$out/moved/late.dll"
MAST_INTERPRET=1 "$mast" run "$out/moved/late.exe" > "$out/changed.txt"
cmp -s "$out/changed.txt" "$out/interpreted.txt" && { echo "late.exe: the changed late.dll gives the same"; exit 1; }
MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/moved/late.exe" > "$out/cached.txt" 2> "$out/said.txt"
cmp -s "$out/cached.txt" "$out/changed.txt" || { echo "late.exe: the changed late.dll ran as it was before"; exit 1; }
grep -q "blocks from the translation cache for late.dll" "$out/said.txt" && { echo "late.exe: the changed late.dll took the old one's translation"; exit 1; }
cp -p "$out/moved/first.dll" "$out/moved/late.dll"
echo "translation cache: a DLL that changed doesn't take what was kept"

# A process that another one writes to before it runs.
x86_64-w64-mingw32-gcc -O1 -Wall "$here/written.c" -o "$out/written.exe"
MAST_TRANSLATE_WAIT=1 "$mast" run "$out/written.exe" x || [ $? = 1 ]
for try in 1 2; do
  MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/written.exe" 2> "$out/said.txt" | tr -d '\r' > "$out/cached.txt"
  [ "$(cat "$out/cached.txt")" = "as its file has it: 1
written: 42" ] || { echo "written.exe: a process ran other code than was written to it"; cat "$out/cached.txt" "$out/said.txt"; exit 1; }
done
grep -q "blocks from the translation cache for written.exe" "$out/said.txt" || { echo "written.exe: nothing came from the cache"; cat "$out/said.txt"; exit 1; }
echo "translation cache: code that another process wrote runs as it was written"

# The limit: with 24 MB allowed, a new translation makes room by dropping other versions' files and then what was used
# longest ago. What was used since the translator started stays, as that is what the program itself needs, and if that alone
# fills the cache nothing more is written. Notes have a version of their own, 0, and go by their age alone.
rm -rf "$MAST_TRANSLATIONS" && mkdir -p "$MAST_TRANSLATIONS"
MAST_TRANSLATE_WAIT=1 "$mast" run "$out/moved/late.exe" > /dev/null
version=$(ls "$MAST_TRANSLATIONS" | sed -nE 's/^[0-9a-f]{64}-v([0-9]+)$/\1/p' | head -1)
rm -rf "$MAST_TRANSLATIONS" && mkdir -p "$MAST_TRANSLATIONS"
plant() { # letter, version, MB, minutes from now
  local name; name=$(printf "$1%.0s" $(seq 64))-v$2
  dd if=/dev/zero of="$MAST_TRANSLATIONS/$name" bs=1048576 count="$3" 2> /dev/null
  echo 0 > "$MAST_TRANSLATIONS/$name-used"
  touch -t "$(date -v"$4"M +%Y%m%d%H%M.%S)" "$MAST_TRANSLATIONS/$name" "$MAST_TRANSLATIONS/$name-used"
}
there() { ls "$MAST_TRANSLATIONS" | grep -c "^$1$1$1.*" || true; }
plant a 1 8 -5; plant b "$version" 8 -300; plant c "$version" 8 -200; plant d "$version" 8 -10
echo half > "$MAST_TRANSLATIONS/$(printf 'e%.0s' $(seq 64))-v$version.1234"
echo mine > "$MAST_TRANSLATIONS/another file"
MAST_TRANSLATIONS_LIMIT=24 MAST_TRANSLATE_WAIT=1 "$mast" run "$out/moved/late.exe" > "$out/cached.txt"
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "late.exe: the output with a limit differs"; exit 1; }
kept="$(there a) $(there b) $(there c) $(there d) $(there e)"
[ "$kept" = "0 0 2 2 0" ] || { echo "the limit kept '$kept' of the files, not '0 0 2 2 0'"; ls -la "$MAST_TRANSLATIONS"; exit 1; }
[ -f "$MAST_TRANSLATIONS/another file" ] || { echo "the limit removed a file that isn't the cache's"; exit 1; }
size=$(du -sk "$MAST_TRANSLATIONS" | cut -f1)
[ "$size" -le 24576 ] || { echo "the cache has $size KB, more than its limit"; exit 1; }
rm -rf "$MAST_TRANSLATIONS" && mkdir -p "$MAST_TRANSLATIONS"
plant d "$version" 23 +10
MAST_TRANSLATIONS_LIMIT=24 MAST_TRANSLATE_WAIT=1 "$mast" run "$out/moved/late.exe" > "$out/cached.txt"
cmp -s "$out/cached.txt" "$out/interpreted.txt" || { echo "late.exe: the output with a full cache differs"; exit 1; }
[ "$(there d)" = 2 ] && [ -z "$(ls "$MAST_TRANSLATIONS" | grep -E -- '-v[0-9]+$' | grep -v '^ddd')" ] || { echo "a full cache was written to, or lost what was just used"; ls -la "$MAST_TRANSLATIONS"; exit 1; }
echo "translation cache: stays within its limit, and drops what was used longest ago"

# What a program had to translate is kept when it ends, with no one waiting: the second start takes it. The program runs
# 400 of the 2,000 functions of a DLL.
rm -rf "$MAST_TRANSLATIONS" "$out/ends" && mkdir -p "$out/ends"
python3 - "$out/ends" <<'EOF'
import sys
n = 2000
with open(sys.argv[1] + "/many.c", "w") as f:
    for i in range(n): f.write("__attribute__((noinline)) unsigned f%d(unsigned x) { for (int i = 0; i < 3; i++) x = x * %du + (x >> %d); return x ^ %du; }\n" % (i, 2 * i + 3, i % 13 + 1, i))
    f.write("unsigned (*const all[])(unsigned) = {%s};\n" % ", ".join("f%d" % i for i in range(n)))
    f.write("__declspec(dllexport) unsigned some(unsigned x) { for (int i = 0; i < %d; i += 5) x = all[i](x); return x; }\n" % n)
with open(sys.argv[1] + "/main.c", "w") as f:
    f.write("#include <stdio.h>\n__declspec(dllimport) unsigned some(unsigned x);\nint main(void) { printf(\"%u\\n\", some(7)); return 0; }\n")
EOF
x86_64-w64-mingw32-gcc -O1 -shared "$out/ends/many.c" -o "$out/ends/many.dll" -Wl,--out-implib,"$out/ends/libmany.a"
x86_64-w64-mingw32-gcc -O1 "$out/ends/main.c" -o "$out/ends/ends.exe" -L"$out/ends" -lmany
first=$("$mast" run "$out/ends/ends.exe")
for i in $(seq 100); do ls "$MAST_TRANSLATIONS" 2> /dev/null | grep -qE -- '-v[0-9]+$' && break; sleep 0.1; done
sleep 0.5
second=$(MAST_TRANSLATIONS_SAY=1 "$mast" run "$out/ends/ends.exe" 2> "$out/said.txt")
[ "$first" = "$second" ] || { echo "ends.exe: the output from the cache differs"; exit 1; }
grep -q "blocks from the translation cache for many.dll" "$out/said.txt" || { echo "what ends.exe ran wasn't kept when it ended"; cat "$out/said.txt"; ls -la "$MAST_TRANSLATIONS"; exit 1; }
echo "translation cache: $(grep -o '[0-9]* blocks from the translation cache for many.dll' "$out/said.txt"), kept when the program ended"
