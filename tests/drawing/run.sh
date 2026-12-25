#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/drawing/run.sh [NAME...]: DirectWrite, Direct2D and the Windows Imaging Component. `tables` compares each
# interface with what the compiler knows of it, `effects` the effects' CLSIDs, and the programs check their own numbers
# and pixels; pictures.py looks at the files they write and at their windows as the Mac shows them. `host/build.sh` comes
# first; MAST names another mast than build/mast.framework's. BITS=32 builds the programs for 32-bit Windows. d3d needs a
# bridge with Direct3D 11.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/drawing out=${OUT:-$PWD/build/tests/drawing${BITS:-}} source=$PWD/bridges/drawing
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
library=${mast%/Helpers/mast}/Versions/A/Bridges/drawing/libmast-drawing.dylib
[ "${BITS:-64}" = 32 ] && kind=i686-w64-mingw32 || kind=x86_64-w64-mingw32
# So that real numbers are compared as `float` and `double` in 32-bit programs too.
[ "${BITS:-64}" = 32 ] && real=(-msse2 -mfpmath=sse) || real=()
[ -e "$library" ] || { echo "drawing: the package has no bridge for it"; exit 1; }
rm -rf "$out" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD="mast.test.drawing$$" MAST_AUDIO=null
only=("$@") failed=0
cd "$out"
wanted() { [ ${#only[@]} -eq 0 ] || [[ " ${only[*]} " == *" $1 "* ]]; }
result() { if [ "$2" = 0 ]; then echo "  ok"; else echo "  FAILED ($1)"; failed=$((failed + 1)); fi; }
compile() { # NAME: a program of this folder
  [ -e "$1.exe" ] || $kind-g++ -std=c++20 -O1 -Wall -Wno-missing-field-initializers -Wno-unknown-pragmas ${real[@]+"${real[@]}"} -static "$here/$1.cpp" -o "$1.exe" -ld2d1 -ldwrite -lwindowscodecs -lgdi32 -lole32 -luuid -lshlwapi -loleaut32 -lpsapi
}
run() { # NAME PROGRAM ARGUMENTS... : it has to end well and to say how many checks failed: none
  local name=$1 code=0; shift
  timeout 300 "$mast" run "$@" > "$name.txt" 2>&1 || code=$?
  grep -E "^line |FAILED|references left|^the |checks,|compared" "$name.txt" | sed 's/^/  /' || true
  [ $code = 0 ] && grep -qE "[1-9][0-9]* checks, 0 failed|0 differ, 0 not found|compared, 0 wrong" "$name.txt"
}
looks() { python3 "$here/pictures.py" "$@"; }
if wanted tables; then
  echo tables
  # What the library's own table says, and the names of the interfaces that the compiler's headers have.
  c=1
  printf '#include <%s>\n' windows.h initguid.h wincodec.h dwrite_3.h d2d1_3.h d2d1svg.h d2d1effectauthor.h dxgi1_2.h > names.cpp
  if clang++ -std=c++20 -I"$here" "$here/tables.cpp" -o tables && ./tables "$library" > interfaces.txt \
    && $kind-g++ -std=c++20 -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A000006 -E -P names.cpp 2> /dev/null | grep -oE '\bstruct +(__declspec\([^)]*\) +)?I[A-Z][A-Za-z0-9]+' | awk '{print $NF}' | sort -u > names.txt \
    && python3 "$here/tables.py" interfaces.txt tables-made.cpp names.txt "${BITS:-64}" | sed 's/^/  /' && $kind-g++ -std=c++20 -O0 -w -static tables-made.cpp -o tables.exe -luuid; then run tables tables.exe && c=0; fi
  result tables $c
fi
if wanted effects; then echo effects; python3 "$here/effects.py" "$source/d2effects.cpp" "$out" $kind-g++ | sed 's/^/  /' && run effects effects.exe && c=0 || c=1; result effects $c; fi
for name in text images rest reach memory; do if wanted $name; then echo $name; compile $name; run $name $name.exe && c=0 || c=1; result $name $c; fi; done
if wanted draw; then
  echo draw; compile draw
  run draw draw.exe all 'C:\pictures' && c=0 || c=1
  for p in gradients text everything; do f=$(find "$MAST_CONTAINERS" -path "*/pictures/$p.png" | head -1); { [ -n "$f" ] && cp "$f" "$out/$p.png" && looks "$p.png" $p; } || { echo "  the picture $p"; c=1; }; done
  result draw $c
fi
shown() { # NAME TITLE: a program's window, in three pictures of which one has to be right, as another may be on top at first
  local name=$1 p c=1; echo "$name"; compile window
  printf 'window %s\nwait 1200\nscreen %s\nwait 700\nscreen %s\nwait 700\nscreen %s\n' "$2" "$out/$name.png" "$out/$name-2.png" "$out/$name-3.png" > "$name.script"
  if MAST_INPUT_SCRIPT="$out/$name.script" run "$name" window.exe "$name"; then
    for p in "$name-3.png" "$name-2.png" "$name.png"; do if [ -e "$p" ] && looks "$p" window; then c=0; break; fi; done
  elif grep -q "no Direct3D 11 here" "$name.txt"; then echo "  left out: no bridge with Direct3D 11"; return; fi
  result "$name" $c
}
if wanted hwnd; then shown hwnd "Direct2D window"; fi
if wanted dc; then echo dc; compile window; run dc window.exe dc && c=0 || c=1; result dc $c; fi
if wanted d3d; then shown d3d "Direct2D swap chain"; fi
[ "$failed" = 0 ] && echo "drawing: passed" || { echo "drawing: $failed failed"; exit 1; }
