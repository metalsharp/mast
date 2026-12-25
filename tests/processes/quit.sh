#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/quit.sh: what Command-Option-Q ends, see host/quit.m: the games, one that hangs too, and neither a launcher nor another
# program. The keys themselves can't be pressed here; the word that they send is. MAST_FRAMEWORK names another package to test.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/processes/quit framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} failed=0
mkdir -p "$out"/{containers,translations,caches,apps,app,lib/steamapps/common/One,"lib/Steam",other}
x86_64-w64-mingw32-gcc -O2 -Wall tests/processes/quit.c -o "$out/quit.exe" || exit 1
cp "$out/quit.exe" "$out/lib/steamapps/common/One/game.exe"
cp "$out/quit.exe" "$out/lib/Steam/steam.exe"
cp "$out/quit.exe" "$out/other/other.exe"
printf 'choices 1\nlibrary %s\n' "$out/lib" > "$out/app/choices.conf"
export MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_BUNDLES=$out/apps MAST_CHOICES=$out/app/choices.conf \
  MAST_LOGS=none MAST_AUDIO=null MAST_QUIT_WORD=framework.mast.test.quit.$$
start() { "$framework/Helpers/mast" run "$2" 9 ${3:-} > "$out/$1.txt" 2>&1 & }
start game "$out/lib/steamapps/common/One/game.exe"; game=$!
start hung "$out/lib/steamapps/common/One/game.exe" hang; hung=$!
start launcher "$out/lib/Steam/steam.exe"; launcher=$!
start other "$out/other/other.exe"; other=$!
for try in $(seq 80); do [ "$(cat "$out"/{game,hung,launcher,other}.txt | grep -c '^window')" = 4 ] && break; sleep 0.1; done
sleep 1
notifyutil -p "$MAST_QUIT_WORD" > /dev/null
wait $game $hung $launcher $other
expect() { # NAME yes|no
  local there=no
  grep -q '^window' "$out/$1.txt" || { echo "failed: $1 had no window"; failed=1; return; }
  grep -q '^still there' "$out/$1.txt" && there=yes
  if [ $there = "$2" ]; then echo "ok: $1"; else echo "failed: $1, still there: $there"; failed=1; fi
}
expect game no; expect hung no; expect launcher yes; expect other yes
exit $failed
