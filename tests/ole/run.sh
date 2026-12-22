#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/ole/run.sh [PROGRAM...]: COM, OLE, automation, property values, RPC, accessibility and media: the programs beside it, or those
# named. `host/build.sh` comes first; MAST is the package's command, if it is another one. BITS=32 builds the programs
# for 32-bit Windows, where types.cpp has nothing to test: no type library is made there.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/ole out=$PWD/build/tests/ole${BITS:-}
[ "${BITS:-64}" = 32 ] && compiler=i686-w64-mingw32-g++ || compiler=x86_64-w64-mingw32-g++
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
rm -rf "$out" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
cd "$out"        # the programs write files where they are started
failed=0
[ $# != 0 ] || set -- $(cd "$here" && ls *.cpp | sed 's/\.cpp$//' | { [ "${BITS:-64}" = 32 ] && grep -v '^types$' || cat; })
for name in "$@"; do
  $compiler -O2 -Wall -Wno-missing-field-initializers -static "$here/$name.cpp" -o "$out/$name.exe" -lpropsys -loleaut32 -lole32 -lrpcrt4 -lruntimeobject -luuid -loleacc -luiautomationcore -lmfplat -lmf -lmfreadwrite -lmfuuid -ldxva2 -lesent -lfontsub -lwinusb -lgdi32 -lshlwapi -liphlpapi
  echo "$name"
  timeout 120 "$mast" run "$out/$name.exe" > "$out/$name.txt" 2>&1 || true
  cat "$out/$name.txt"
  want=$(sed -n 's/^static const Test tests\[\] = //p' "$here/$name.cpp" | grep -o '{ "' | wc -l | tr -d ' ')
  if [ "$(grep -c ': done, 0 failed' "$out/$name.txt")" = "$want" ]; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
done
[ "$failed" = 0 ] && echo "ole: passed" || { echo "ole: $failed failed"; exit 1; }
