#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/display/run.sh [NAME...]: display modes and configuration, a window that covers the screen and gets its frame
# back, layered windows, and cancelled requests on pipes. What windows look like is photographed as the Mac shows it.
# With MAST_REAL_SCREEN=1 the full screen is the Mac's own, in a space of its own; else an ordinary window stands for it,
# so that the tests don't take the screen from whoever is at it. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/display out=$PWD/build/tests/display
rm -rf "$out" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
x86_64-w64-mingw32-g++ -O2 -Wall -static "$here/program.cpp" -o "$out/program.exe" -lgdi32 -luser32
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none
[ -n "${MAST_REAL_SCREEN:-}" ] || export MAST_FULL_SCREEN=window
printf 'window Covers\nwait 1500\nscreen %s\nwindow Framed again\nwait 1000\nscreen %s\n' "$out/covers.png" "$out/framed.png" > "$out/full.script"
printf 'window Frame outside\nwait 1500\nscreen %s\n' "$out/outside.png" > "$out/outside.script"
printf 'window Solid\nwait 1500\nscreen %s\n' "$out/solid.png" > "$out/solid.script"
printf 'window Layered\nwait 1200\nscene %s\n' "$out/layered.png" > "$out/layered.script"
printf 'window In front\nwait 800\nscreen %s\naway\nwait 1200\nscreen %s\nback\nwait 2200\nscreen %s\n' "$out/front.png" "$out/behind.png" "$out/again.png" > "$out/switched.script"
printf 'wait 1\n' > "$out/modes.script"
cp "$out/modes.script" "$out/pipes.script"
cp "$out/modes.script" "$out/adapter.script"
failed=0 only=("$@")
one() { # NAME [PICTURE X,Y=COLOR...]...
  local name=$1 code=0; shift
  if [ ${#only[@]} -gt 0 ] && [[ " ${only[*]} " != *" $name "* ]]; then return; fi
  echo "$name"
  MAST_INPUT_SCRIPT="$out/$name.script" timeout 90 "$mast" run "$out/program.exe" "$name" > "$out/$name.txt" 2>&1 || code=$?
  sed 's/^/  /' "$out/$name.txt"
  if [ $code != 0 ] || ! grep -q "done, 0 failed" "$out/$name.txt"; then echo "  FAILED ($code)"; failed=$((failed + 1)); fi
  local picture
  for picture in "$@"; do
    # shellcheck disable=SC2086
    python3 "$here/pixels.py" "$out/"${picture} || { echo "  FAILED: ${picture%% *}"; failed=$((failed + 1)); }
  done
}
one modes
# The white square in the far corner is where it is only if the whole window is there, at its right size.
one full "covers.png .5,.5=ff0000 .02,.12=ff0000 .02,.07=000000 .985,.93=ffffff" "framed.png .5,.5=ff0000 .96,.95=ffffff"
one outside "outside.png .5,.5=ff0000 .02,.12=ff0000 .02,.07=000000 .985,.93=ffffff"
one solid "solid.png .5,.5=ff0000 .02,.12=ff0000 .02,.07=000000 .985,.93=ffffff"
# While another program is in front it stays where it was, with its picture, and it is the same afterwards.
one switched "front.png .5,.5=ff0000 .02,.07=000000 .985,.93=ffffff" "behind.png .5,.5=ff0000 .02,.07=000000 .985,.93=ffffff" "again.png .5,.5=ff0000 .02,.07=000000 .985,.93=ffffff"
# Green shows half through the red, whole beside it, and through the hole of the window at the far corner.
# Half red over green: the Mac mixes in the display's own space, and in sRGB that is this.
one layered "layered.png .05,.05=00ff00 .2,.3=b59619 .5,.3=00ff00 .7,.67=00ff00 .85,.88=ffffff"
one adapter
one pipes
[ "$failed" = 0 ] && echo "display: passed" || { echo "display: $failed failed"; exit 1; }
