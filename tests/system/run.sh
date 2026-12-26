#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/system/run.sh [PART...]: the functions of the system's DLLs that few programs call, see program.cpp.
# `host/build.sh` comes first. MAST_FRAMEWORK names another framework than build's, MAST_OUT another place for what this makes,
# and KIND=i686 makes the program a 32-bit one.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/system out=${MAST_OUT:-$PWD/build/tests/system}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
${KIND:-x86_64}-w64-mingw32-g++ -s -O2 -Wall -Wno-missing-field-initializers -Wno-multichar -static "$here/program.cpp" -o "$out/program.exe" \
  -lws2_32 -liphlpapi -lpowrprof -lpsapi -lcredui -ldbghelp -lshlwapi -lshell32 -lole32 -luuid -lavrt -lnormaliz -lgdi32 -ladvapi32
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
${KIND:-x86_64}-w64-mingw32-gcc -s -O2 -Wall "$here/sdl.c" -o "$out/sdl.exe"
cd "$out"        # the program sees the folder that it was started in
parts=("$@")
[ $# != 0 ] || parts=(power atoms contexts resources volumes memory process texts paths pool crypto trustees services credentials registry images shell network windows drawing glyphs old_metafiles dde barriers shown small)
failed=0
for name in "${parts[@]}"; do
  [ "$name" != sdl ] && [ "$name" != zones ] && [ "$name" != remap ] && [ "$name" != exports ] || continue
  echo "$name"
  if timeout 60 "$mast" run "$out/program.exe" "$name" . | tee "$out/$name.txt" && grep -q "^$name: done, 0 failed" "$out/$name.txt"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
done
if [ $# = 0 ] || [[ " $* " = *" sdl "* ]]; then
  echo sdl
  if timeout 60 "$mast" run "$out/sdl.exe" | tee "$out/sdl.txt" && grep -q "^sdl: done, 0 failed" "$out/sdl.txt"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
fi
if [ $# = 0 ] || [[ " $* " = *" zones "* ]]; then
  echo zones
  ${KIND:-x86_64}-w64-mingw32-gcc -s -O2 -Wall -municode "$here/zones.c" -o "$out/zones.exe" -ladvapi32
  if TZ=Europe/Berlin timeout 60 "$mast" run "$out/zones.exe" "W. Europe Standard Time" && TZ=Asia/Kolkata timeout 60 "$mast" run "$out/zones.exe" "India Standard Time"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
fi
if [ $# = 0 ] || [[ " $* " = *" remap "* ]]; then
  echo remap
  ${KIND:-x86_64}-w64-mingw32-gcc -s -O1 -Wall -shared -static -DREMAP_DLL "$here/remap.c" -o "$out/remap.dll"
  ${KIND:-x86_64}-w64-mingw32-gcc -s -O1 -Wall -static "$here/remap.c" -o "$out/remap.exe"
  if timeout 60 "$mast" run "$out/remap.exe" | tee "$out/remap.txt" && grep -q "by a section: ok" "$out/remap.txt"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
fi
if [ $# = 0 ] || [[ " $* " = *" exports "* ]]; then
  echo exports
  ${KIND:-x86_64}-w64-mingw32-gcc -s -O1 -Wall -static "$here/exports.c" -o "$out/exports.exe"
  if timeout 60 "$mast" run "$out/exports.exe"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
fi
[ "$failed" = 0 ] && echo "system: passed" || { echo "system: $failed failed"; exit 1; }
