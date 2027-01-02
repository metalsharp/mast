#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/input/run.sh [PART...]: controllers, the keyboard, the mouse, HID devices and the lists of devices, without any of
# them: see program.cpp. `host/build.sh` comes first; MAST is the package's command, if it is another one. BITS=32 builds the
# program for 32-bit Windows. The parts are xinput, controllers, turns (two programs that want one controller), dinput, rawinput, hid, devices, olddinput, forces, wheels, logitech, left (a program that ends while a wheel pushes), actions,
# pointer (the mouse as a pointer), quit, finish and stuck (the Mac's Quit, which `stuck` takes 25 s to end), of which dinput,
# rawinput and the last four show a window.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/input out=${OUT:-$PWD/build/tests/input${BITS:-}}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
[ "${BITS:-64}" = 32 ] && compiler=i686-w64-mingw32-g++ || compiler=x86_64-w64-mingw32-g++
$compiler -O2 -Wall -Wno-missing-field-initializers -static "$here/program.cpp" -o "$out/program.exe" -ldinput8 -ldxguid -lxinput -lhid -lsetupapi -lcfgmgr32 -luuid
export MAST_CONTAINERS="$out/containers" MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD="mast.test.input$$" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
cat > "$out/script" <<'S'
window Input ready
wait 100
by 30 -12
click 200 200
key w
wait 300
S
printf '%s\n' 'window Input ready' 'wait 100' 'click 200 200' 'window Input again' 'wait 100' 'click 210 210' 'wait 300' > "$out/clicks"
printf '%s\n' 'window Input ready' 'wait 100' 'quit' > "$out/quits"
cd "$out"        # the program sees the folder that it was started in
failed=0
one() { # NAME ENVIRONMENT...
  local name=$1; shift
  echo "$name"
  if env "$@" timeout 60 "$mast" run "$out/program.exe" "$name" . | tee "$out/$name.txt" && grep -q "^$name: done, 0 failed" "$out/$name.txt"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
}
: > "$out/pads"
[ $# != 0 ] || set -- xinput controllers turns dinput rawinput hid devices olddinput forces wheels logitech left actions pointer quit finish stuck
for part in "$@"; do
  case $part in
    dinput|rawinput) one $part MAST_PADS="$out/pads" MAST_INPUT_SCRIPT="$out/script" ;;
    pointer) one pointer MAST_INPUT_SCRIPT="$out/clicks" ;;
    quit|finish) one "$part" MAST_INPUT_SCRIPT="$out/quits" ;;
    stuck)
      echo stuck; began=$SECONDS
      env MAST_INPUT_SCRIPT="$out/quits" timeout 60 "$mast" run "$out/program.exe" stuck . > "$out/stuck.txt" 2>&1 || true
      took=$((SECONDS - began))
      if grep -q '^quit: closed' "$out/stuck.txt" && ! grep -q '^quit: asked' "$out/stuck.txt" && [ $took -ge 18 ] && [ $took -le 32 ]; then echo "  ok, ended after $took s"; else echo "  FAILED after $took s"; failed=$((failed + 1)); fi ;;
    hid|wheels|logitech) rm -f "$out/hid" "$out/hid.out"; one $part MAST_HID="$out/hid" MAST_PADS="$out/pads" ;;
    left)
      rm -f "$out/hid" "$out/hid.out"; one left MAST_HID="$out/hid" MAST_PADS="$out/pads"
      # The program is gone: the wheel stands still, and its own spring is on.
      if [ "$(tail -2 "$out/hid.out" | tr '\n' ,)" = "1 00 f3 00 00 00 00 00 00,1 00 f4 00 00 00 00 00 00," ]; then echo "  the wheel was let go of"; else echo "  FAILED: the wheel goes on pushing"; failed=$((failed + 1)); fi ;;
    controllers)
      # A Steam Controller, an Xbox 360 controller and an 8BitDo SN30 Pro.
      printf '%s\n' "28de 1102 2041 32767 -32768 -5000 5000 32767 0" "045e 028e 302 0 0 0 0 0 16384" "2dc8 6001 41c 0 0 0 0 0 0" > "$out/pads-sdl"
      rm -f "$out/pads-sdl.motors"; one $part MAST_SDL_PADS="$out/pads-sdl" ;;
    turns)
      # The game's end gives the launcher what the game had.
      printf '%s\n' "28de 1102 1 0 0 0 0 0 0" "045e 02dd 2 0 0 0 0 0 0" | tee "$out/pads-one" > "$out/pads-two"
      rm -f "$out"/pads-{one.front,two.front,end,keeper}
      MAST_SDL_PADS="$out/pads-one" timeout 60 "$mast" run "$out/program.exe" keeper . > "$out/keeper.txt" 2>&1 & keeper=$!
      one turns MAST_SDL_PADS="$out/pads-two"
      sleep 1
      if [ "$(cat "$out/pads-keeper")" = 3 ]; then echo "  the launcher has them again"; else echo "  FAILED: the launcher hasn't got them again"; failed=$((failed + 1)); fi
      touch "$out/pads-end"; wait $keeper || true ;;
    *) rm -f "$out/pads.motors"; one $part MAST_PADS="$out/pads" ;;
  esac
done
[ "$failed" = 0 ] && echo "input: passed" || { echo "input: $failed failed"; exit 1; }
