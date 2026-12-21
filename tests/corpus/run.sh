#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/corpus/run.sh: M2's exit test with the specification's corpus, a compiler and a compressor, run under Mast
# and checked against the Mac's own tools. The programs aren't in the repository: build/corpus holds them as they
# were downloaded (zstd 1.6.0's win64 build, 7-Zip 26.06's x64 7za.exe, llvm-mingw 20261215's x86_64 Clang). Each
# that is missing is said and skipped. Needs zstd, 7zz and x86_64-w64-mingw32-gcc on the Mac, and `build.sh` first.
#
# zstd and 7-Zip run single-threaded: threads are M3's.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD corpus=$PWD/build/corpus out=$PWD/build/tests/corpus
mast=$root/build/mast.framework/Helpers/mast
rm -rf "$out" && mkdir -p "$out/work"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations"
now() { python3 -c 'import time; print(time.time())'; }
took() { python3 -c "import sys; print('%.2f s' % (float(sys.argv[2]) - float(sys.argv[1])))" "$1" "$(now)"; }
failed=0
fail() { echo "  FAILED: $*"; failed=$((failed + 1)); }

# The input: Mast's own sources, about a megabyte of text, and a tree of files.
cat "$root"/runtime/src/*.rt "$root"/cpu/src/*.rt > "$out/all.txt"
head -c 1000000 "$out/all.txt" > "$out/work/input.txt"
mkdir -p "$out/work/tree/sub"
cp "$out/work/input.txt" "$out/work/tree/"
cp "$root/signatures/README.md" "$out/work/tree/sub/"
printf 'hello\n' > "$out/work/tree/sub/h.txt"
cd "$out/work"

zstd_exe=$corpus/zstd/x/zstd-v1.6.0-win64/zstd.exe
if [ -f "$zstd_exe" ]; then
  echo "zstd:"
  for level in 3 19; do
    start=$(now)
    "$mast" run --in . "$zstd_exe" -q -f --single-thread -$level input.txt -o mast.zst
    t=$(took "$start")
    zstd -q -f --single-thread -$level input.txt -o mac.zst
    cmp -s mast.zst mac.zst && echo "  -$level: the same bytes as the Mac's zstd ($(wc -c < mast.zst | tr -d ' ') bytes, $t)" || fail "-$level differs from the Mac's zstd"
    "$mast" run --in . "$zstd_exe" -q -f -d mac.zst -o back.txt 2> said.txt
    cmp -s back.txt input.txt && echo "  -$level: the Mac's file decompresses to the input" || fail "-$level: decompressing the Mac's file"
  done
else echo "zstd: not in build/corpus, skipped"; fi

seven=$corpus/7zip-x64/x/x64/7za.exe
if [ -f "$seven" ]; then
  echo "7-Zip:"
  start=$(now)
  "$mast" run --in . "$seven" a -bd -mmt=off mast.7z tree > said.txt || fail "7za a: $(tail -3 said.txt)"
  echo "  made a 7z archive of the tree ($(wc -c < mast.7z | tr -d ' ') bytes, $(took "$start"))"
  7zz t mast.7z > said.txt 2>&1 && echo "  the Mac's 7-Zip tests it: Everything is Ok" || fail "the Mac's 7-Zip refuses it"
  "$mast" run --in . "$seven" t -bd mast.7z > said.txt || fail "7za t"
  rm -rf x && "$mast" run --in . "$seven" x -bd -ox mast.7z > said.txt
  diff -r tree x/tree > /dev/null && echo "  extracted under Mast: the same tree" || fail "the extracted tree differs"
  7zz a -bd -mmt=off mac.7z tree > /dev/null && rm -rf y && "$mast" run --in . "$seven" x -bd -oy mac.7z > said.txt
  diff -r tree y/tree > /dev/null && echo "  the Mac's archive, extracted under Mast: the same tree" || fail "the Mac's archive extracts differently"
  for kind in zip tar; do
    "$mast" run --in . "$seven" a -bd -mmt=off -t$kind "mast.$kind" tree > said.txt
    rm -rf z && mkdir z && tar -xf "mast.$kind" -C z
    diff -r tree z/tree > /dev/null && echo "  a $kind archive, read by the Mac's libarchive: the same tree" || fail "the $kind archive"
  done
else echo "7-Zip: not in build/corpus, skipped"; fi

llvm=$corpus/clang/x/llvm-mingw-20261215-ucrt-x86_64
if [ -f "$llvm/bin/clang-23.exe" ]; then
  echo "Clang:"
  mkdir -p sys res
  cp -R "$llvm/include" sys/ && cp -R "$llvm/lib/clang/23/include" res/
  cp "$root/tests/translator/work.c" .
  "$mast" run --in . "$llvm/bin/clang-23.exe" --version > said.txt
  head -1 said.txt | sed 's/^/  /'
  for source in work.c; do
    start=$(now)
    "$mast" run --in . "$llvm/bin/clang-23.exe" --target=x86_64-w64-mingw32 --sysroot=E:/sys -resource-dir E:/res -O2 -Wall -c "$source" -o mast.o 2> said.txt || fail "clang -c $source: $(tail -3 said.txt)"
    echo "  compiled $source under Mast ($(took "$start"))"
    x86_64-w64-mingw32-gcc mast.o -o by-clang.exe && x86_64-w64-mingw32-gcc -O2 "$source" -o by-gcc.exe
    "$mast" run by-clang.exe 1 16 > clang.txt && "$mast" run by-gcc.exe 1 16 > gcc.txt
    cmp -s clang.txt gcc.txt && echo "  its program prints what gcc's build prints: $(tail -1 clang.txt)" || fail "the program Clang compiled prints otherwise"
  done
else echo "Clang: not in build/corpus, skipped"; fi

[ "$failed" = 0 ] && echo "corpus: passed" || { echo "corpus: $failed failed"; exit 1; }
