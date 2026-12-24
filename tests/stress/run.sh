#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/stress/run.sh [rounds]: M3's exit test, the threaded stress corpus. Node.js with worker_threads, LuaJIT's
# trace compiler and PyPy's threads and JIT each run their script under Mast `rounds` times (3 by default), with
# the code cache on disk cleared before the first round, so the first is a cold start and the rest are warm. Each
# answer is checked against the one worked out on the Mac. The times go to docs/specification.md, section 18.
#
# The programs aren't in the repository: build/downloads has them as they were downloaded (Node.js 26.15.1 and
# PyPy 3.12 v8.1.1, both win-x64), and build/luajit-build has LuaJIT 2.1 built for Windows x64 with mingw-w64:
#   make -C build/luajit-build/src HOST_CC=clang CROSS=x86_64-w64-mingw32- TARGET_SYS=Windows BUILDMODE=static
# Each that is missing is said and skipped.
set -uo pipefail
cd "$(dirname "$0")/../.."
root=$PWD here=$PWD/tests/stress out=$PWD/build/tests/stress
rounds=${1:-3}
mast=$root/build/mast.framework/Helpers/mast
rm -rf "$out" && mkdir -p "$out/work"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations"
now() { python3 -c 'import time; print(time.time())'; }
took() { python3 -c "import sys; print('%.2f' % (float(sys.argv[2]) - float(sys.argv[1])))" "$1" "$(now)"; }
failed=0
fail() { echo "  FAILED: $*"; failed=$((failed + 1)); }

# check NAME GOT WANTED: every line of WANTED is in GOT.
check() {
  local name=$1 got=$2 wanted=$3 line
  # Windows' programs end their lines with \r\n.
  tr -d '\r' < "$got" > "$got.lines" && mv "$got.lines" "$got"
  while IFS= read -r line; do
    grep -qxF -- "$line" "$got" || { fail "$name: no line \"$line\""; return 1; }
  done < "$wanted"
  return 0
}

cp "$here"/workers.js "$here"/bench.lua "$here"/stress.py "$out/work/"
cd "$out/work"

node_exe=$root/build/downloads/node/x/node-v26.15.1-win-x64/node.exe
if [ -f "$node_exe" ]; then
  echo "Node.js, four worker threads:"
  printf 'primes 33860\nhash 26168846b0135a2a\nshared 4\n' > node.wanted
  for i in $(seq "$rounds"); do
    start=$(now)
    "$mast" run --in . "$node_exe" workers.js > node.txt 2> node.err
    status=$? t=$(took "$start")
    [ $status -eq 0 ] || { fail "node exited with $status: $(head -c 400 node.err)"; continue; }
    check node node.txt node.wanted && echo "  round $i: the answers, ${t} s ($(grep '^time' node.txt))"
  done
  if command -v node > /dev/null; then
    start=$(now); node workers.js > /dev/null; echo "  the Mac's own node (arm64): $(took "$start") s"
  fi
else
  echo "Node.js: not downloaded, skipped"
fi

luajit_exe=$root/build/luajit-build/src/luajit.exe
if [ -f "$luajit_exe" ]; then
  echo "LuaJIT:"
  printf 'loop\t360000003\nsort\t0\t50000\t100002\nstring\t108893\t19999\nfib\t832040\ncoroutine\t5000050000\nffi\ttrue\n' > lua.wanted
  for i in $(seq "$rounds"); do
    start=$(now)
    "$mast" run --in . "$luajit_exe" bench.lua > lua.txt 2> lua.err
    status=$? t=$(took "$start")
    [ $status -eq 0 ] || { fail "luajit exited with $status: $(head -c 400 lua.err)"; continue; }
    check luajit lua.txt lua.wanted && echo "  round $i: the answers, ${t} s ($(grep '^time' lua.txt | tr '\t' ' '))"
  done
  native=$root/build/luajit-native/src/luajit
  if [ -x "$native" ]; then
    start=$(now); "$native" bench.lua > lua-native.txt
    echo "  LuaJIT built for arm64: $(took "$start") s ($(grep '^time' lua-native.txt | tr '\t' ' '))"
  fi
else
  echo "LuaJIT: not built, skipped"
fi

pypy_exe=$root/build/downloads/pypy/x/pypy3.12-v8.1.1-win64/pypy3.exe
if [ -f "$pypy_exe" ]; then
  echo "PyPy, eight threads:"
  # Text files on Windows end lines with \r\n, so the file is a byte a line bigger.
  python3 -I stress.py | grep -v '^cwd \|^time ' | sed 's/^file 3000$/file 4000/' > pypy.wanted
  for i in $(seq "$rounds"); do
    start=$(now)
    "$mast" run --in . "$pypy_exe" stress.py > pypy.txt 2> pypy.err
    status=$? t=$(took "$start")
    [ $status -eq 0 ] || { fail "pypy exited with $status: $(head -c 400 pypy.err)"; continue; }
    tr -d '\r' < pypy.txt > pypy.lines && mv pypy.lines pypy.txt
    grep -q '^cwd [A-Z]:\\ platform win32$' pypy.txt || fail "pypy: platform line is $(grep '^cwd' pypy.txt)"
    check pypy pypy.txt pypy.wanted && echo "  round $i: the answers, ${t} s ($(grep '^time' pypy.txt))"
  done
else
  echo "PyPy: not downloaded, skipped"
fi

if [ $failed -ne 0 ]; then echo "stress: $failed failed"; exit 1; fi
echo "stress: all passed"
