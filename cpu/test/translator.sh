#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# translator.sh [COUNT [SEED]]: tests the translator apart from the model. COUNT random runs of instructions go both
# through the interpreter alone and through the translator, and must end the same; so must each form that `blocks.py`
# names, alone and with many numbers, compares with the jumps after them, and calculations with many copies, and loops that call small functions, also as a processor without FEAT_AFP runs them; then code that writes code must
# see what it wrote, what is translated ahead must be all that jumps and calls reach, and locked instructions must be
# exact and in order between threads, and a store with little room must run the right code. The same runs of 32-bit code follow, with those of functions' frames near the ends
# of pages, and a program in C that llvm-mingw makes, if it is there. `../build.sh` comes first.
# `run.sh` with TRANSLATE set compares the translator with the model. CPU is another folder with cpu.o and tables.s.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) root=$(cd "$(dirname "$0")/../.." && pwd)
cpu="${CPU:-$root/build}" out="$root/build/cpu-translator" count=${1:-10000} seed=${2:-1}
rm -rf "$out" && mkdir -p "$out"
for test in blocks changes atomics ahead store; do
  # Who packs files of translations is the host.
  pack=(); [ $test != ahead ] || pack=("$root/host/translations.c" -lcompression)
  clang -arch arm64 -mmacosx-version-min=27.0 -O1 -Wall "$here/$test.c" "$cpu/cpu.o" "$cpu/tables.s" "$here/../host.s" ${pack[@]+"${pack[@]}"} -o "$out/$test"
done
python3 "$here/blocks.py" "$count" "$seed" > "$out/blocks.txt"
"$out/blocks" < "$out/blocks.txt"
AHEAD=1 "$out/blocks" < "$out/blocks.txt"
AHEAD=1 MOVED=1 "$out/blocks" < "$out/blocks.txt"
MAST_NO_AFP=1 "$out/blocks" < "$out/blocks.txt"
python3 "$here/blocks.py" 20 "$seed" each > "$out/each.txt"
EACH=50 "$out/blocks" < "$out/each.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" compared > "$out/compared.txt"
"$out/blocks" < "$out/compared.txt"
AHEAD=1 "$out/blocks" < "$out/compared.txt"
SHORT=1 "$out/blocks" < "$out/compared.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" copies > "$out/copies.txt"
"$out/blocks" < "$out/copies.txt"
AHEAD=1 "$out/blocks" < "$out/copies.txt"
SHORT=1 "$out/blocks" < "$out/copies.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" loads > "$out/loads.txt"
"$out/blocks" < "$out/loads.txt"
SHORT=1 "$out/blocks" < "$out/loads.txt"
MAST_NO_AFP=1 "$out/blocks" < "$out/loads.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" halves > "$out/halves.txt"
"$out/blocks" < "$out/halves.txt"
SHORT=1 "$out/blocks" < "$out/halves.txt"
MAST_NO_AFP=1 "$out/blocks" < "$out/halves.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" within > "$out/within.txt"
"$out/blocks" < "$out/within.txt"
AHEAD=1 "$out/blocks" < "$out/within.txt"
AHEAD=1 MOVED=1 "$out/blocks" < "$out/within.txt"
SHORT=1 "$out/blocks" < "$out/within.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" kept > "$out/kept.txt"
"$out/blocks" < "$out/kept.txt"
AHEAD=1 "$out/blocks" < "$out/kept.txt"
SHORT=1 "$out/blocks" < "$out/kept.txt"
python3 "$here/blocks.py" 1 1 shuffles > "$out/shuffles.txt"
"$out/blocks" < "$out/shuffles.txt"
MAST_NO_AFP=1 EACH=50 "$out/blocks" < "$out/each.txt"
# Numbers from the ends of what its templates take, which have a way of their own there.
MAST_NO_AFP=1 EDGES=60 EACH=50 "$out/blocks" < "$out/each.txt"
# Those ways use registers of the block's, so what it keeps in registers, such as where a function goes back to, has to be right after them.
MAST_NO_AFP=1 EDGES=60 "$out/blocks" < "$out/within.txt"
MAST_NO_AFP=1 EDGES=60 "$out/blocks" < "$out/kept.txt"
# x87 in the form for numbers that aren't doubles, which otherwise only comes after a while.
WIDE=1 "$out/blocks" < "$out/blocks.txt"
WIDE=1 AHEAD=1 MOVED=1 "$out/blocks" < "$out/blocks.txt"
grep -E '=(f|x87|mm_)' "$out/each.txt" > "$out/x87.txt"
EACH=60 "$out/blocks" < "$out/x87.txt"
WIDE=1 EACH=60 "$out/blocks" < "$out/x87.txt"
MAST_NO_AFP=1 EACH=40 "$out/blocks" < "$out/x87.txt"
MAST_CODE_CACHE=4 "$out/changes" 5000
"$out/changes" 0 1500
"$out/ahead"
"$out/atomics" 10000
"$out/store" 2000000
"$out/store" 1000000 9
# As on a host whose addresses have fewer bits.
BITS=39 "$out/blocks" < "$out/blocks.txt"
BITS=39 AHEAD=1 "$out/blocks" < "$out/blocks.txt"
export NARROW=1
python3 "$here/blocks.py" "$count" "$seed" > "$out/narrow.txt"
"$out/blocks" < "$out/narrow.txt"
AHEAD=1 "$out/blocks" < "$out/narrow.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" compared > "$out/compared.txt"
"$out/blocks" < "$out/compared.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" within > "$out/within.txt"
"$out/blocks" < "$out/within.txt"
AHEAD=1 "$out/blocks" < "$out/within.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" kept > "$out/kept.txt"
"$out/blocks" < "$out/kept.txt"
python3 "$here/blocks.py" 10 "$seed" each > "$out/narrow-each.txt"
EACH=10 "$out/blocks" < "$out/narrow-each.txt"
MAST_NO_AFP=1 EDGES=60 EACH=10 "$out/blocks" < "$out/narrow-each.txt"
WIDE=1 "$out/blocks" < "$out/narrow.txt"
WIDE=1 AHEAD=1 "$out/blocks" < "$out/narrow.txt"
grep -E '=(f|x87)' "$out/narrow-each.txt" > "$out/narrow-x87.txt"
EACH=400 "$out/blocks" < "$out/narrow-x87.txt"
WIDE=1 EACH=400 "$out/blocks" < "$out/narrow-x87.txt"
MAST_NO_AFP=1 EACH=40 "$out/blocks" < "$out/narrow-x87.txt"
python3 "$here/blocks.py" $((count * 4)) "$seed" frames > "$out/frames.txt"
"$out/blocks" < "$out/frames.txt"
# As on a host that has the memory of 32-bit programs above 4 GB, see `x86_low_memory` in host.s.
for lines in narrow compared within kept frames; do APART=1 "$out/blocks" < "$out/$lines.txt"; done
APART=1 AHEAD=1 "$out/blocks" < "$out/narrow.txt"
APART=1 WIDE=1 "$out/blocks" < "$out/narrow.txt"
APART=1 EACH=10 "$out/blocks" < "$out/narrow-each.txt"
if command -v i686-w64-mingw32-gcc > /dev/null; then
  flat=(-fexcess-precision=fast -ffp-contract=off -fno-asynchronous-unwind-tables -ffreestanding -nostdlib -mno-stack-arg-probe -fno-stack-protector
    -Wl,--image-base,0x40000000,--entry,_entry)
  i686-w64-mingw32-gcc -O2 -mfpmath=387 -march=i686 "${flat[@]}" "$here/flat.c" -o "$out/flat1.exe" -lgcc
  i686-w64-mingw32-gcc -O2 -mfpmath=sse -msse2 "${flat[@]}" "$here/flat.c" -o "$out/flat2.exe" -lgcc
  i686-w64-mingw32-gcc -O0 -mfpmath=387 -march=i686 "${flat[@]}" "$here/flat.c" -o "$out/flat3.exe" -lgcc
  clang -arch arm64 -mmacosx-version-min=27.0 -O1 -ffp-contract=off -Wall -I "$here/.." "$here/narrow.c" "$here/flat.c" "$cpu/cpu.o" "$cpu/tables.s" "$here/../host.s" -o "$out/narrow"
  "$out/narrow" "$out/flat1.exe" "$out/flat2.exe" "$out/flat3.exe"
  # Published answers of X25519, P-256, SHA-512 and a power of 2048 bits, with MMX, SSE2 and mul. It takes two minutes.
  i686-w64-mingw32-gcc -O2 -msse2 -fno-builtin "${flat[@]}" "$here/bignum.c" -o "$out/bignum.exe" -lgcc
  clang -arch arm64 -mmacosx-version-min=27.0 -O1 -Wall -I "$here/.." "$here/narrow.c" "$here/bignum.c" "$cpu/cpu.o" "$cpu/tables.s" "$here/../host.s" -o "$out/bignum"
  TRANSLATE=1 "$out/bignum" "$out/bignum.exe"
fi
