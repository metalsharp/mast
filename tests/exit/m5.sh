#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/exit/m5.sh FOLDER: M5's exit test, "A Direct3D 11 title renders, plays audio and takes controller input", with a
# person's own copy of Nidhogg 2, a GameMaker title for Direct3D 11. Nothing of the game is in this repository. A
# controller that a file describes goes from the title through the menus into a match and fights there; the sound goes to a file and
# not to the speakers; the window is photographed as the Mac shows it, with Metal's HUD. A person with a real
# controller and ears has the last word.
set -euo pipefail
game=${1:?the folder of the game}
cd "$(dirname "$0")/../.."
here=$PWD/tests out=$PWD/build/tests/exit/m5 mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
game=$(cd "$game" && pwd)
mkdir -p "$out" && rm -f "$out"/*.png "$out"/*.wav "$out"/pads*
pad() { echo "0 $1 0 0 $2 0 0 0" > "$out/pads.new"; mv "$out/pads.new" "$out/pads"; }
press() { pad "$1" 0; sleep 0.15; pad 0 0; }
pad 0 0
at() { local i; for i in $(seq 1 "$2"); do grep -q "entered room $1" "$out/log.txt" && return 0; sleep 0.25; done; echo "  $1 never came"; return 1; }
printf 'window Nidhogg\n' > "$out/script"
for i in $(seq 1 60); do printf 'wait 2000\nscreen %s\n' "$out/shot-$i.png"; done >> "$out/script"
( cd "$game" && MAST_CONTAINERS="$out/containers" MAST_AUDIO=null MAST_AUDIO_FILE="$out/sound.wav" MAST_PADS="$out/pads" MAST_FULL_SCREEN=window \
  MAST_ALERT_LOG="$out/alerts" MAST_OPEN_LOG="$out/opened" MTL_HUD_ENABLED=1 MAST_INPUT_SCRIPT="$out/script" timeout 130 "$mast" run Nidhogg_2.exe > "$out/log.txt" 2>&1 ) & run=$!
failed=0
fail() { echo "  FAILED: $1"; failed=$((failed + 1)); }
began=$(date +%s)
if at r_Title_Screen 320; then
  echo "  the title after $(($(date +%s) - began)) s"
  sleep 3; press 1000; at r_Main_Menu 40 || fail "A at the title"
  sleep 3; press 1000; at r_Character_Selection 40 || fail "A in the menu"
  for i in 1 2 3 4 5 6 7 8; do grep -q "entered room r_Match" "$out/log.txt" && break; sleep 3; press 1000; done
  if at r_Match 80; then
    sleep 5; ls "$out"/shot-*.png | sort -V | tail -1 > "$out/before"
    pad 0 32767; sleep 1.2; pad 0 0
    for i in 1 2 3 4; do press 4000; sleep 0.6; done
    sleep 3; ls "$out"/shot-*.png | sort -V | tail -1 > "$out/after"
  else fail "no match"; fi
else fail "no title"; fi
pkill -TERM -P $run 2> /dev/null || true
wait $run 2> /dev/null || true
if grep -q "^url steam://run" "$out/opened" 2> /dev/null; then echo "m5: not run: the game wants to be started by Steam, and asked for that"; exit 2; fi
[ ! -s "$out/alerts" ] || fail "an alert: $(head -1 "$out/alerts")"
grep -q "DirectX11: Using hardware device" "$out/log.txt" || fail "no Direct3D 11 device"
grep -q "Gamepad 0 connected" "$out/log.txt" || fail "no controller"
[ "$(grep -c "played sfx at! snd_sword" "$out/log.txt")" -ge 2 ] || fail "no swords"
for p in before after; do [ -s "$out/$p" ] && python3 "$here/graphics/check.py" "$(cat "$out/$p")" picture hud || fail "the picture $p"; done
python3 "$here/exit/sound.py" "$out/sound.wav" || fail "the sound"
[ $failed = 0 ] && echo "m5: passed" || { echo "m5: $failed failed"; exit 1; }
