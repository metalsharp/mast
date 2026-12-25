#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/intel/icon.sh: what the Dock is given for a program: its own icon, or Mast's if it has none. Four small windows, four seconds
# each. It compares AppKit's icon of the running app, and the one that the Mac has for the app's bundle, which the Dock's tile
# begins with. It doesn't look at the Dock itself. MAST is the package's command, if it is another one than build/intel's.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/intel-icon}
rm -rf "${out:?}" && mkdir -p "$out"
mast=${MAST:-$PWD/build/intel/mast.framework/Helpers/mast} bad=0
version=$(cd "$(dirname "$mast")/.." && pwd -P)
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_AUDIO=null MAST_LOGS=none
fail() { echo "  FAILED: $*"; bad=1; }
for at in Resources Helpers/mast-host.app/Contents/Resources Helpers/mast-host-game.app/Contents/Resources; do
  [ -s "$version/$at/Mast.icns" ] || fail "no $at/Mast.icns"
done
for app in mast-host mast-host-game; do
  [ "$(plutil -extract CFBundleIconFile raw "$version/Helpers/$app.app/Contents/Info.plist")" = Mast ] || fail "$app.app names no icon"
  codesign --verify --strict "$version/Helpers/$app.app" || fail "$app.app's signature"
done
clang -fobjc-arc -Wall tests/intel/icon.m -o "$out/icon" -framework AppKit -framework UniformTypeIdentifiers
python3 tests/gui/icon.py "$out/own.ico"
printf '1 ICON "own.ico"\n' > "$out/own.rc"
reference=assets/Mast.icon
# The picture itself, not the package's copy of it.
clang -fobjc-arc -Wall tools/icon.m -o "$out/draw" -framework Foundation -framework CoreGraphics -framework ImageIO
"$out/draw" "$reference" "$out/mast.png"
for bits in 64 32; do
  [ $bits = 64 ] && kind=x86_64 || kind=i686
  $kind-w64-mingw32-gcc -O1 -mwindows tests/intel/icon.c -o "$out/bare$bits.exe"
  (cd "$out" && $kind-w64-mingw32-windres own.rc own$bits.o)
  $kind-w64-mingw32-gcc -O1 -mwindows tests/intel/icon.c "$out/own$bits.o" -o "$out/own$bits.exe"
  for which in bare own; do
    name=$which$bits log=$out/$which$bits.log
    [ $which = bare ] && wanted=$out/mast.png || wanted=$out/own.ico
    echo "$name"
    MAST_IDENTITY_LOG="$log" "$mast" run "$out/$name.exe" 2> "$out/$name.err" & started=$!
    # The Mac looks at a new package's app at its first start, which takes some seconds more.
    for try in 1 2 3 4 5; do
      sleep 3
      ok=1; said=$("$out/icon" running "$out/mast.png" $(pgrep -f "$out/$name.exe")) && break
      ok=
    done
    [ -n "$ok" ] || fail "the bundle's icon isn't Mast's"
    echo "  the bundle's: $said"
    wait $started || fail "it ended with $?"
    [ $which = bare ] && says=' mast$' || says='icon=32x32$'
    grep -Eq "$says" "$log" || fail "$(cat "$log" 2>&1)"
    said=$("$out/icon" same "$log.png" "$wanted") || fail "the app's icon isn't $(basename "$wanted")"
    echo "  the app's: $said"
  done
done
[ $bad = 0 ] && echo "icon: passed" || echo "icon: failed"
exit $bad
