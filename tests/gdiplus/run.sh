#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/gdiplus/run.sh [NAME...]: GDI+ on Mast's own gdiplus.dll. The programs check numbers and pixels themselves, and
# check.py the pictures that they leave, one of them of a window as the Mac shows it. `host/build.sh` comes first;
# MAST_FRAMEWORK names another mast.framework than the one it makes.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/gdiplus out=$PWD/build/tests/gdiplus
framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework}
out=${MAST_TEST_OUT:-$out}
rm -rf "$out" && mkdir -p "$out"
mast=$framework/Helpers/mast
[ -d "$framework/Versions/A/Bridges/gdiplus" ] || { echo "gdiplus: the bridge isn't in $framework"; exit 1; }
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
cd "$out"
# The names of the exports, from mingw's import library, and what programs open.
library=$(x86_64-w64-mingw32-g++ -print-file-name=libgdiplus.a)
x86_64-w64-mingw32-nm "$library" 2>/dev/null | awk '$2 == "T" { print $3 }' | grep -E '^Gdi(p|plus)[A-Z]' | sort -u | sed 's/.*/"&",/' > names.h
python3 -c 'import struct,sys; sys.stdout.buffer.write(b"BM" + struct.pack("<IHHI", 70, 0, 0, 54) + struct.pack("<IiiHHIIiiII", 40, 2, 2, 1, 24, 0, 16, 0, 0, 0, 0) + bytes([0, 0, 255, 0, 0, 255, 0, 0]) * 2)' > picture.bmp
cp /System/Library/Fonts/Supplemental/Georgia.ttf private.ttf
x86_64-w64-mingw32-windres -I. "$here/gdi.rc" gdi.o
printf 'window Mast GDI+\nwait 1500\nscreen %s\n' "$out/window.png" > window.script
failed=0
all=(state shapes paint images text gdi metafiles classes window everything)
[ $# = 0 ] || all=("$@")
for name in "${all[@]}"; do
  echo "$name"
  more=() script=
  [ "$name" != gdi ] || more=(gdi.o)
  [ "$name" != window ] || script=$out/window.script
  if x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wno-missing-field-initializers -static -I. "$here/$name.cpp" ${more[@]+"${more[@]}"} -o "$name.exe" -lgdiplus -lole32 -lgdi32 -luser32 -luuid \
    && MAST_INPUT_SCRIPT=$script timeout 120 "$mast" run "$name.exe" 2> "$name.log" | tee "$name.txt" && grep -q "^$name: done" "$name.txt" \
    && case $name in paint | images | text | metafiles | classes | window) python3 "$here/check.py" "$name" "$name.png" ;; esac
  then echo "  ok"; else tail -3 "$name.log" 2>/dev/null | sed 's/^/  /'; echo "  FAILED"; failed=$((failed + 1)); fi
done
[ "$failed" = 0 ] && echo "gdiplus: passed" || { echo "gdiplus: $failed failed"; exit 1; }
