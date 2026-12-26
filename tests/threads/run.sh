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
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
failed=0
for round in $(seq "${1:-3}"); do
  echo "round $round, translated:"
  (cd "$out" && "$mast" run stress.exe) || failed=$((failed + 1))
done
echo "interpreted:"
(cd "$out" && MAST_INTERPRET=1 "$mast" run stress.exe) || failed=$((failed + 1))

# A 64-bit program that changes to 32-bit code and back. Rosetta leaves only some of it, see docs/rosetta.md.
x86_64-w64-mingw32-gcc -O1 -Wall -static tests/threads/compat.c -o "$out/compat.exe"
case "${TARGET:-}" in x86_64*) way=rosetta ;; *) way= ;; esac
"$mast" run "$out/compat.exe" $way || failed=$((failed + 1))

# Threads that ended give their memory back, which a 32-bit program would run out of first.
for compiler in x86_64 i686; do
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/many.c -o "$out/many-$compiler.exe"
  echo "many threads, $compiler:"
  (cd "$out" && "$mast" run "many-$compiler.exe") || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/left.c -o "$out/left-$compiler.exe"
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/jumped.c -o "$out/jumped-$compiler.exe"
  "$mast" run "$out/jumped-$compiler.exe" || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/order.c -o "$out/order-$compiler.exe"
  "$mast" run "$out/order-$compiler.exe" || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/top.c -o "$out/top-$compiler.exe"
  echo "a stack written from outside, $compiler:"
  "$mast" run "$out/top-$compiler.exe" || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/before.c -o "$out/before-$compiler.exe"
  "$mast" run "$out/before-$compiler.exe" || failed=$((failed + 1))
  # Rosetta has no breakpoints for data and gives its own clock's speed, see docs/rosetta.md.
  case "${TARGET:-}" in x86_64*) ;; *)
    $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/breaks.c -o "$out/breaks-$compiler.exe"
    echo "breakpoints of the debug registers and the processor's speed, $compiler:"
    "$mast" run "$out/breaks-$compiler.exe" || failed=$((failed + 1));;
  esac
  echo "functions left without a return, $compiler:"
  (cd "$out" && MAST_DOCK_LOG="$out/dock" MAST_BUNDLES="$out/bundles" "$mast" run "left-$compiler.exe") || failed=$((failed + 1))
  bits=$([ $compiler = i686 ] && echo 32 || echo 64)
  $compiler-w64-mingw32-gcc -O1 -Wall -static -shared -DLATE_DLL tests/threads/late.c -o "$out/late-$bits.dll"
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/quick.c -o "$out/quick-$compiler.exe" -lsynchronization -lmincore -lsetupapi
  echo "quick, $compiler"
  (cd "$out" && "$mast" run "quick-$compiler.exe" 20000 times) || failed=$((failed + 1))
  (cd "$out" && MAST_INTERPRET=1 "$mast" run "quick-$compiler.exe" 500) || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/text.c -o "$out/text-$compiler.exe"
  echo "text and memory, $compiler"
  (cd "$out" && "$mast" run "text-$compiler.exe") || failed=$((failed + 1))
  (cd "$out" && MAST_INTERPRET=1 "$mast" run "text-$compiler.exe") || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/files.c -o "$out/files-$compiler.exe"
  echo "one file read by many threads, $compiler"
  (cd "$out" && "$mast" run "files-$compiler.exe") || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/fair.c -o "$out/fair-$compiler.exe"
  echo "a turn for everyone, $compiler"
  (cd "$out" && "$mast" run "fair-$compiler.exe") || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/heap.c -o "$out/heap-$compiler.exe"
  echo "heap, $compiler"
  (cd "$out" && "$mast" run "heap-$compiler.exe" 20000 times) || failed=$((failed + 1))
  (cd "$out" && MAST_INTERPRET=1 "$mast" run "heap-$compiler.exe" 500) || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/traps.c -o "$out/traps-$compiler.exe"
  "$mast" run "$out/traps-$compiler.exe" $way || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/meet.c -o "$out/meet-$compiler.exe"
  "$mast" run "$out/meet-$compiler.exe" || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O1 -Wall -shared -static -DDLL tests/threads/moved.c -o "$out/moved-$compiler.dll"
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/moved.c -o "$out/moved-$compiler.exe"
  (cd "$out" && "$mast" run "moved-$compiler.exe" "moved-$compiler.dll") || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/idle.c -o "$out/idle-$compiler.exe" -lws2_32
  echo "idle, $compiler"
  (cd "$out" && "$mast" run "idle-$compiler.exe") || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O2 -Wall -static tests/threads/space.c -o "$out/space-$compiler.exe"
  echo "many regions of memory, $compiler"
  (cd "$out" && "$mast" run "space-$compiler.exe") || failed=$((failed + 1))
  $compiler-w64-mingw32-gcc -O1 -Wall -static tests/threads/late.c -o "$out/late-$compiler.exe"
  echo "storage of DLLs that come late, $compiler:"
  (cd "$out" && "$mast" run "late-$compiler.exe") || failed=$((failed + 1))
done

# ARM64 programs, see tests/arm/suites.sh, aren't translated, and in the build for Rosetta 2 none is.
if [ "$(x86_64-w64-mingw32-gcc -dumpmachine | cut -c1-7)" != aarch64 ] && [ "$(lipo -archs "$mast")" != x86_64 ]; then
# The code cache under pressure: a budget of 4 MB, which the program's code fills many times over while four
# threads run it. Generations are dropped and the answers are the interpreter's.
python3 tests/threads/cache.py "$out/cache.c"
x86_64-w64-mingw32-gcc -O1 -static "$out/cache.c" -o "$out/cache.exe"
echo "code cache:"
(cd "$out" && MAST_INTERPRET=1 "$mast" run cache.exe > cache-interpreted.txt)
(cd "$out" && MAST_CODE_CACHE=4 MAST_JIT_STATS=1 "$mast" run cache.exe > cache-translated.txt 2> cache-stats.txt) || failed=$((failed + 1))
# Each process that ran guest code says its line; the program's is the one that collected.
line=$(grep -o 'code cache.*' "$out/cache-stats.txt" | awk -F'[ ,]+' '{ print $(NF-4), $0 }' | sort -n | tail -1 | cut -d' ' -f2-)
collections=$(echo "$line" | sed -n 's/.* \([0-9]*\) collections.*/\1/p')
if cmp -s "$out/cache-interpreted.txt" "$out/cache-translated.txt" && [ "${collections:-0}" -gt 0 ]; then
  echo "  4 MB budget: $line; the interpreter's answers"
else
  echo "  FAILED: $line"; diff "$out/cache-interpreted.txt" "$out/cache-translated.txt" | head -5; failed=$((failed + 1))
fi
fi
[ "$failed" = 0 ] && echo "threads: passed" || { echo "threads: $failed runs failed"; exit 1; }
