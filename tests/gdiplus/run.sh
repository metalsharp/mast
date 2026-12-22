#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/gdiplus/run.sh [NAME...]: GDI+ on Mast's own gdiplus.dll. The programs check numbers and pixels themselves, and
# check.py the pictures that they leave, one of them of a window as the Mac shows it. `host/build.sh` comes first;
# MAST names another mast than build/mast.framework's. BITS=32 builds the programs for 32-bit Windows.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/gdiplus out=${OUT:-$PWD/build/tests/gdiplus${BITS:-}}
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
framework=${mast%/Helpers/mast}
[ "${BITS:-64}" = 32 ] && kind=i686-w64-mingw32 under=_ || kind=x86_64-w64-mingw32 under=
rm -rf "$out" && mkdir -p "$out"
[ -d "$framework/Versions/A/Bridges/gdiplus" ] || { echo "gdiplus: the bridge isn't in $framework"; exit 1; }
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD="mast.test.gdiplus$$" MAST_AUDIO=null
cd "$out"
# The names of the exports, from mingw's import library, with how many bytes of arguments 32-bit ones take, and what programs open.
libraries=("$($kind-g++ -print-file-name=libgdiplus.a)")
if [ -n "$under" ]; then
  # mingw's 32-bit library has none of GDI+ 1.1's own functions.
  { echo "LIBRARY gdiplus.dll"; echo EXPORTS; printf '%s\n' GdipBitmapApplyEffect@24 GdipBitmapConvertFormat@24 GdipBitmapCreateApplyEffect@36 GdipBitmapGetHistogram@28 GdipBitmapGetHistogramSize@8 \
    GdipConvertToEmfPlus@24 GdipConvertToEmfPlusToFile@28 GdipConvertToEmfPlusToStream@28 GdipCreateEffect@20 GdipDeleteEffect@4 GdipDrawImageFX@28 GdipGetEffectParameterSize@8 GdipGetEffectParameters@12 \
    GdipGraphicsSetAbort@8 GdipImageSetAbort@8 GdipInitializePalette@20 GdipSetEffectParameters@12; } > more.def
  $kind-dlltool -k -d more.def -l libmore.a
  libraries+=(libmore.a)
fi
$kind-nm "${libraries[@]}" 2>/dev/null | awk '$2 == "T" { print $3 }' | grep -E "^${under}Gdi(p|plus)[A-Z]" | sort -u | sed -E "s/^$under([A-Za-z0-9]+)(@([0-9]+))?\$/{\"\1\", \3+0},/" > names.h
python3 -c 'import struct,sys; sys.stdout.buffer.write(b"BM" + struct.pack("<IHHI", 70, 0, 0, 54) + struct.pack("<IiiHHIIiiII", 40, 2, 2, 1, 24, 0, 16, 0, 0, 0, 0) + bytes([0, 0, 255, 0, 0, 255, 0, 0]) * 2)' > picture.bmp
cp /System/Library/Fonts/Supplemental/Georgia.ttf private.ttf
$kind-windres -I. "$here/gdi.rc" gdi.o
printf 'window Mast GDI+\nwait 1500\nscreen %s\n' "$out/window.png" > window.script
failed=0
all=(state shapes paint images text gdi metafiles classes window everything)
[ $# = 0 ] || all=("$@")
for name in "${all[@]}"; do
  echo "$name"
  more=() script=
  [ "$name" != gdi ] || more=(gdi.o)
  [ "$name" != window ] || script=$out/window.script
  if $kind-g++ -std=c++20 -O2 -Wall -Wno-missing-field-initializers -static -I. "$here/$name.cpp" ${more[@]+"${more[@]}"} -o "$name.exe" -L. -lgdiplus ${under:+-lmore} -lole32 -lgdi32 -luser32 -luuid \
    && MAST_INPUT_SCRIPT=$script timeout 120 "$mast" run "$name.exe" 2> "$name.log" | tee "$name.txt" && grep -q "^$name: done" "$name.txt" \
    && case $name in paint | images | text | metafiles | classes | window) python3 "$here/check.py" "$name" "$name.png" ;; esac
  then echo "  ok"; else [ ! -e "$name.log" ] || tail -3 "$name.log" | sed 's/^/  /'; echo "  FAILED"; failed=$((failed + 1)); fi
done
[ "$failed" = 0 ] && echo "gdiplus: passed" || { echo "gdiplus: $failed failed"; exit 1; }
