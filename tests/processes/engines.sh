#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/engines.sh: DLLs of a person's own as an engine, see app/CORE.md, for 64-bit and 32-bit programs.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/engines}
rm -rf "${out:?}" && mkdir -p "$out/game" "$out/app/Engines"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES="$out/app/choices.conf"
unset MAST_BRIDGES MTL_HUD_ENABLED
bad=0
engine() { # ID OVERRIDE LINES...
  local at="$out/app/Engines/$1"; mkdir -p "$at/Programs/x64" "$at/Programs/x86"
  { printf 'engine 1\nname Test of %s\nfolder %s\noverride %s\n' "$1" "$at/Programs" "$2"; shift 2; printf '%s\n' "$@"; } > "$at/engine.conf"
}
choose() { printf 'choices 1\ngame %s\nbridges %s\n' "$(realpath "$out/game")" "$1" > "$MAST_CHOICES"; }
says() { # WHAT TEXT PROGRAM ARGUMENTS...
  local what=$1 text=$2 got; shift 2
  got=$(cd "$out/game" && perl -e 'alarm 60; exec @ARGV' "$mast" run "$@" 2> "$out/errors" | tr -d '\r' | tr '\n' ';')
  [ "$got" = "$text" ] || { echo "$what: '$got', not '$text' ($(tail -1 "$out/errors"))"; bad=1; }
}
last() { grep -qxF "$2" "$out/app/last-game.conf" || { echo "$1: last-game.conf has no '$2': $(tr '\n' '|' < "$out/app/last-game.conf")"; bad=1; }; }
engine one no "program d3d11.dll" "program dxgi.dll" "narrow d3d11.dll"
engine two yes "program d3d11.dll" "program kernel32.dll" "program d3d9.dll" "program d3d10.dll" "narrow d3d11.dll"
for c in x86_64:x64:64 i686:x86:32; do
  IFS=: read -r machine folder bits <<< "$c"
  cc="$machine-w64-mingw32-gcc -O2 -Wall -static"
  $cc tests/processes/engine.c -o "$out/game/run$bits.exe"
  $cc -shared -DDLL='"one"' tests/processes/engine.c -o "$out/app/Engines/one/Programs/$folder/d3d11.dll"
  $cc -shared -DDLL='"one dxgi"' tests/processes/engine.c -o "$out/app/Engines/one/Programs/$folder/dxgi.dll"
  $cc -shared -DDLL='"two"' tests/processes/engine.c -o "$out/app/Engines/two/Programs/$folder/d3d11.dll"
  $cc -shared -DDLL='"game"' tests/processes/engine.c -o "$out/$bits.dll"
done
cp "$out/app/Engines/two/Programs/x64/d3d11.dll" "$out/app/Engines/two/Programs/x64/kernel32.dll"
cp "$out/app/Engines/two/Programs/x86/d3d11.dll" "$out/app/Engines/two/Programs/x64/d3d9.dll"
for bits in 64 32; do
  rm -f "$out/game/d3d11.dll"; run=run$bits.exe
  choose Mullion;           says "$bits no own engine" "d3d11.dll: Mast's;" $run d3d11.dll
  choose user/one;          says "$bits one" "d3d11.dll: one, over another;" $run d3d11.dll; last "$bits one" "got user/one"
  choose user/two,user/one; says "$bits two over one" "d3d11.dll: two, over another;" $run d3d11.dll
  choose user/gone;         says "$bits an engine that isn't there" "d3d11.dll: Mast's;" $run d3d11.dll; last "$bits gone" "problem user/gone: it isn't there"
  cp "$out/$bits.dll" "$out/game/d3d11.dll"
  choose user/one; says "$bits the game's own first" "d3d11.dll: game, itself;" $run d3d11.dll
  choose user/two; says "$bits override" "d3d11.dll: two, over another;D:\\d3d11.dll: two, over another;" $run d3d11.dll 'D:\d3d11.dll'
done
rm -f "$out/game/d3d11.dll"
choose user/one; says "a DLL's other DLLs" "dxgi.dll: one dxgi, over another;" run64.exe dxgi.dll
choose user/two; says "DLLs that can't be used" "d3d9.dll: Mast's;d3d11.dll: two, over another;kernel32.dll: Mast's;" run64.exe d3d9.dll d3d11.dll kernel32.dll
last "wrong" "problem kernel32.dll: it is one of Mast's own, which no engine takes the place of"; last "wrong" "problem d3d9.dll: it isn't for this kind of program"; last "wrong" "problem d3d10.dll: it isn't there"
[ $bad = 0 ] && echo "engines: passed" || { echo "engines: failed"; exit 1; }
