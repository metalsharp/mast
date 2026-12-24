#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/choices.sh: the engines and switches that a person chose in the app reach the games they are for, and nothing else:
# app/CORE.md has the rules. It needs the engines Mullion and DXVK in the package.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/choices}
rm -rf "${out:?}" && mkdir -p "$out/lib/common/Game/bin" "$out/lib/common/Game 2" "$out/lib/common/Steamworks Shared/x" "$out/app"
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/processes/choices.c -o "$out/start.exe" || exit 1
for f in "Game/bin/game" "Game 2/two" "Steamworks Shared/x/setup"; do cp "$out/start.exe" "$out/lib/common/$f.exe"; done
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES="$out/app/choices.conf"
unset MAST_BRIDGES MTL_HUD_ENABLED
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
common=$(realpath "$out/lib/common")
last="$out/app/last-game.conf" used="$out/app/next-used.conf"
bad=0
# Starts a program from the launcher, which is no game, and compares its exit code: 0 with Direct3D 11, 3 without.
expect() { # WHAT CODE PATH...
  local what=$1 code=$2; shift 2
  rm -f "$last"
  (cd "$out" && perl -e 'alarm 60; exec @ARGV' "$mast" run start.exe start "$@" > "$out/log" 2>&1); local got=$?
  [ $got = "$code" ] || { echo "$what: exit $got, not $code: $(tail -1 "$out/log")"; bad=1; }
}
has() { grep -qxF "$2" "$1" 2>/dev/null || { echo "$3: no line '$2' in $(basename "$1"): $(tr '\n' '|' < "$1" 2>/dev/null)"; bad=1; }; }
lacks() { ! grep -q "$2" "$1" 2>/dev/null || { echo "$3: a line with '$2'"; bad=1; }; }
game='D:\lib\common\Game\bin\game.exe' two='D:\lib\common\Game 2\two.exe' setup='D:\lib\common\Steamworks Shared\x\setup.exe'

rm -f "$MAST_CHOICES"
expect "no file" 0 "$game"
[ ! -e "$last" ] || { echo "no file: a program was taken for a game"; bad=1; }

printf 'choices 1\n# a remark\nlibrary %s\n\ngame\nbridges none\nset MULLION_A=all games\nset DXVK_B=1\nset MAST_BRIDGES=Mullion\nset DYLD_X=1\n\ngame %s/Game\nbridges DXVK,MetalVulkan\r\nset MULLION_A=this one # too\nunset DXVK_B\nset mullion_c=1\n' "$common" "$common" > "$MAST_CHOICES"
expect "a game's own" 0 "$game"
has "$last" "program $common/Game/bin/game.exe" "a game's own"; has "$last" "asked DXVK,MetalVulkan" "a game's own"; has "$last" "got DXVK" "a game's own"
has "$last" "set MULLION_A=this one # too" "a game's own"; lacks "$last" "DXVK_B\|DYLD\|mullion_c\|all games" "a game's own"
expect "all games'" 3 "$two"
expect "a setup of a runtime" 0 "$setup"
expect "the launcher itself" 0 "D:\\start.exe"
expect "a game that a game starts" 3 "$game" start "$two"
MAST_BRIDGES=Mullion expect "a person at a terminal" 0 "$two"
MAST_CHOICES=none expect "no choices" 0 "$two"

sed -i '' 's/^choices 1/choices 2/' "$MAST_CHOICES"
expect "another version" 0 "$two"

printf 'choices 1\nlibrary %s\n\ngame\nbridges Mullion\n\nnext 41\nbridges none\n' "$common" > "$MAST_CHOICES"
expect "the next game, and what it starts" 3 "$game" start "$two"
has "$used" "number 41" "next"; has "$used" "program $common/Game/bin/game.exe" "next"
expect "the one after it" 0 "$two"
has "$last" "got Mullion" "the one after it"
sed -i '' 's/^next 41/next 42/' "$MAST_CHOICES"
expect "a program that is no game" 0 "$setup"
has "$used" "number 41" "no game"
# Of two that start together one gets it.
for i in 1 2; do (cd "$out" && perl -e 'alarm 60; exec @ARGV' "$mast" run start.exe start "$two" > "$out/log$i" 2>&1; echo $? > "$out/code$i") & done
wait
[ "$(cat "$out/code1" "$out/code2" | sort | tr '\n' ' ')" = "0 3 " ] || { echo "two together: exits $(cat "$out/code1" "$out/code2" | tr '\n' ' ')"; bad=1; }
has "$used" "number 42" "two together"
[ $bad = 0 ] && echo "choices: passed" || { echo "choices: failed"; exit 1; }
