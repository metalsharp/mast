#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/ddraw/run.sh [NAME...]: DirectDraw without Direct3D, in 64-bit and 32-bit programs: its objects, copies between
# all formats, a window with a clipper, and the whole screen with a palette and flips. What the last two show is
# photographed as the Mac shows it. MAST=PATH takes another mast, OUT=FOLDER another place for what it makes.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/ddraw out=${OUT:-$PWD/build/tests/ddraw}
case $out in */build/*) ;; *) echo "OUT must be in a build folder"; exit 1;; esac
rm -rf "${out:?}" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
for bits in 64 32; do
  kind=$([ $bits = 64 ] && echo x86_64 || echo i686)
  $kind-w64-mingw32-gcc -O2 -Wall -static "$here/program.c" -o "$out/program$bits.exe" -DCOBJMACROS -DINITGUID -lddraw -ldxguid -lole32 -lgdi32 -luser32
done
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_FULL_SCREEN=window
failed=0 only=("$@")
one() { # NAME WINDOW [PICTURE X,Y=COLOR...]...
  local name=$1 title=$2 bits code picture; shift 2
  if [ ${#only[@]} -gt 0 ] && [[ " ${only[*]} " != *" $name "* ]]; then return; fi
  for bits in 64 32; do
    echo "$name, $bits bits"
    code=0
    if [ -n "$title" ]; then printf 'window %s\nwait 800\nscreen %s\n' "$title" "$out/$name-$bits.png" > "$out/$name.script"; else printf 'wait 1\n' > "$out/$name.script"; fi
    MAST_INPUT_SCRIPT="$out/$name.script" timeout 90 "$mast" run "$out/program$bits.exe" "$name" > "$out/$name-$bits.txt" 2>&1 || code=$?
    sed 's/^/  /' "$out/$name-$bits.txt" | head -40
    if [ $code != 0 ] || ! grep -q "done, 0 failed" "$out/$name-$bits.txt"; then echo "  FAILED ($code)"; failed=$((failed + 1)); fi
    for picture in "$@"; do
      # shellcheck disable=SC2086
      python3 tests/display/pixels.py "$out/$name-$bits.png" $picture || { echo "  FAILED: the picture"; failed=$((failed + 1)); }
    done
  done
}
one objects ""
one copies ""
# The title is the upper tenth of the picture.
one windowed "DirectDraw in a window" ".3,.4=ff0000 .75,.3=00ff00 .1,.7=0000ff .5,.9=ffffff .1,.2=000000"
one palette "The palette has changed" ".1,.2=800080 .4,.2=00ff00 .6,.2=0000ff .7,.5=0000ff .9,.2=ffff00"
[ "$failed" = 0 ] && echo "ddraw: passed" || { echo "ddraw: $failed failed"; exit 1; }
