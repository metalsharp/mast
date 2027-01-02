#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/shaders/run.sh: what d3dcompiler_47.dll says of the shaders that make.py makes, see program.cpp: reflection,
# disassembly, parts, and what it refuses; and of its compiler, see draw.cpp: what Direct3D 9 and 11 draw with what it
# makes; what Direct3D 9 draws with every instruction of its shader models, see tokens.cpp; and what D3DCompiler_33.dll
# to D3DCompiler_43.dll answer, see older.cpp. Both widths run side by side, and both must say what shaders.txt says.
# `host/build.sh` comes first. MAST_FRAMEWORK names another framework than build's, MAST_OUT another place for what this
# makes. WRITE=1 writes shaders.txt from what the 64-bit one says.
set -uo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/shaders base=${MAST_OUT:-$PWD/build/tests/shaders}
mkdir -p "$base"; out=$(mktemp -d "$base/run.XXXXXX")
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
export MAST_TRANSLATIONS="$base/translations" MAST_CACHES="$base/caches" MAST_AUDIO=null MAST_FULL_SCREEN=window MAST_PASTEBOARD=mast.test.shaders
# Mullion draws, also where the Mac has Apple's D3DMetal.
export MAST_BRIDGES=Mullion
width() {
  local kind=$1 d=$out/$1 bad=0
  mkdir -p "$d"; python3 "$here/make.py" "$d" || return 1
  $kind-w64-mingw32-g++ -std=c++17 -O1 -w -static "$here/program.cpp" -o "$d/program.exe" -ldxguid || return 1
  $kind-w64-mingw32-g++ -std=c++17 -O1 -w -static "$here/older.cpp" -o "$d/older.exe" || return 1
  $kind-w64-mingw32-g++ -std=c++17 -O1 -w -static "$here/draw.cpp" -o "$d/draw.exe" -ld3d11 -ld3d9 -ld3dcompiler_47 -ldxguid || return 1
  $kind-w64-mingw32-g++ -std=c++17 -O1 -w -static "$here/tokens.cpp" -o "$d/tokens.exe" -ld3d9 || return 1
  export MAST_CONTAINERS="$d/c" MAST_BUNDLES="$d/bundles" MAST_ALERT_LOG="$d/alerts.log"
  cd "$d"
  one() { timeout 60 "$mast" run program.exe "$@" 2>> errors.txt < /dev/null | tr -d '\r'; }
  { one look *.bin; one functions vs50.bin; one arguments; } > shaders.txt
  [ -z "${WRITE-}" ] || [ $kind != x86_64 ] || cp shaders.txt "$here/shaders.txt"
  [ "$(grep -c ': done$' shaders.txt)" = 3 ] && diff "$here/shaders.txt" shaders.txt && echo "$kind shaders: ok" || { echo "$kind shaders: FAILED"; tail -3 errors.txt; return 1; }
  timeout 60 "$mast" run older.exe 2>> errors.txt < /dev/null | tr -d '\r' > older.txt
  diff "$here/older.txt" older.txt > older.diff && echo "$kind older: ok" || { echo "$kind older: FAILED"; head -20 older.diff; tail -3 errors.txt; bad=1; }
  # The bridge that draws may be missing from a package, and then only what is said counts.
  local what each=(words); [ ! -d "${mast%/Helpers/mast}/Bridges/Mullion" ] || each=(words 9 11)
  for what in "${each[@]}"; do timeout 110 "$mast" run draw.exe $what > "draw-$what.txt" 2> "draw-$what.err" < /dev/null & done; wait
  for what in "${each[@]}"; do tr -d '\r' < "draw-$what.txt" | tail -4 | sed "s/^/$kind $what: /"; grep -q ' 0 wrong: done' "draw-$what.txt" || { bad=1; tail -3 "draw-$what.err"; }; done
  [ ${#each[@]} = 1 ] || { timeout 110 "$mast" run tokens.exe 2> tokens.err < /dev/null | tr -d '\r' > tokens.txt
    tail -8 tokens.txt | sed "s/^/$kind /"; grep -q ' 0 wrong: done' tokens.txt || { bad=1; tail -3 tokens.err; }; }
  return $bad
}
( width x86_64 ) > "$out/x86_64.log" 2>&1 & a=$!
[ -z "${WRITE-}" ] || wait $a
( width i686 ) > "$out/i686.log" 2>&1 & b=$!
wait $a; x=$?; wait $b; y=$?
cat "$out/x86_64.log" "$out/i686.log"
[ $x = 0 ] && [ $y = 0 ] && echo "shaders: passed$([ -d "${mast%/Helpers/mast}/Bridges/Mullion" ] || echo ", but nothing was drawn: the package has no Mullion")" || { echo "shaders: failed"; exit 1; }
