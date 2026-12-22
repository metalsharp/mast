#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/input/run.sh: controllers, the keyboard, the mouse and HID devices, without any: see program.cpp.
# `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/input out=$PWD/build/tests/input
rm -rf "$out" && mkdir -p "$out"
mast=$PWD/build/mast.framework/Helpers/mast
x86_64-w64-mingw32-g++ -O2 -Wall -Wno-missing-field-initializers -static "$here/program.cpp" -o "$out/program.exe" -ldinput8 -ldxguid -lxinput -lhid -lsetupapi -lcfgmgr32 -luuid
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
cat > "$out/script" <<'S'
window Input ready
wait 100
by 30 -12
click 200 200
key w
wait 300
S
cd "$out"        # the program sees the folder that it was started in
failed=0
one() { # NAME ENVIRONMENT...
  local name=$1; shift
  echo "$name"
  if env "$@" timeout 60 "$mast" run "$out/program.exe" "$name" . | tee "$out/$name.txt" && grep -q "^$name: done, 0 failed" "$out/$name.txt"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
}
: > "$out/pads"
one xinput MAST_PADS="$out/pads"
one dinput MAST_PADS="$out/pads" MAST_INPUT_SCRIPT="$out/script"
one rawinput MAST_PADS="$out/pads" MAST_INPUT_SCRIPT="$out/script"
one hid MAST_HID="$out/hid" MAST_PADS="$out/pads"
[ "$failed" = 0 ] && echo "input: passed" || { echo "input: $failed failed"; exit 1; }
