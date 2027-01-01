#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/graphics/calls.sh: calls.cpp with each engine that has Direct3D 11, as 64-bit and as 32-bit program, as it is and with every call
# going to the engine. Both have to say the same. The engines themselves differ from Windows in a few places, which are counted here: a
# view that stays with the shaders while it is drawn to, and values of states that aren't there.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/graphics/calls}
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
framework=$(cd "$(dirname "$mast")/.." && pwd)
rm -rf "${out:?}" && mkdir -p "$out"/{containers,translations,caches}
for cpu in x86_64 i686; do $cpu-w64-mingw32-g++ -O2 -Wall -static -fno-exceptions tests/graphics/calls.cpp -o "$out/$cpu.exe" -ld3d11 -ldxguid -ld3dcompiler_47 || exit 1; done
export MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_CHOICES=none MAST_LOGS=none MAST_AUDIO=null MAST_FULL_SCREEN=window
bad=0
for engine in Mullion:9 DXVK,MetalVulkan:66 D3DMetal:111; do
  known=${engine##*:} engine=${engine%:*}
  for cpu in x86_64 i686; do
    # D3DMetal has no 32-bit programs.
    [ "$engine$cpu" = D3DMetali686 ] && continue
    if [ "$engine" = D3DMetal ]; then [ -d "$framework/Bridges/D3DMetal" ] && [ -d "$HOME/Library/Application Support/Mast/D3DMetal" ] || { echo "calls, D3DMetal: not here"; continue; }
    else [ -d "$framework/Bridges/${engine%%,*}" ] || { echo "calls, ${engine%%,*}: not in the package"; continue; }; fi
    for how in usual all; do
      MAST_CALLS=$([ $how = all ] && echo all) MAST_BRIDGES=$engine perl -e 'alarm shift; exec @ARGV' 180 "$mast" run "$out/$cpu.exe" 2> "$out/$engine-$cpu-$how.err" | tr -d '\r' > "$out/$engine-$cpu-$how.txt"
    done
    wrong=$(sed -n 's/^calls: \([0-9]*\) wrong of .*/\1/p' "$out/$engine-$cpu-usual.txt")
    if [ -z "$wrong" ] || [ "$wrong" -gt "$known" ]; then echo "calls, ${engine%%,*} $cpu: ${wrong:-it ended early}, $known wrong are known"; tail -3 "$out/$engine-$cpu-usual".{txt,err}; bad=1
    elif ! diff <(grep -v 'the address of another' "$out/$engine-$cpu-usual.txt") <(grep -v 'the address of another' "$out/$engine-$cpu-all.txt"); then echo "calls, ${engine%%,*} $cpu: not the same if every call goes to the engine"; bad=1
    else echo "calls, ${engine%%,*} $cpu: as wanted"; fi
  done
done
# Swap chains of no size for windows with no client area, see empty.c.
x86_64-w64-mingw32-gcc -O1 -Wall tests/graphics/empty.c -o "$out/empty.exe" -ld3d11 -ldxgi -ldxguid || exit 1
for engine in Mullion DXVK,MetalVulkan; do
  [ -d "$framework/Bridges/${engine%%,*}" ] || continue
  said=$(MAST_BRIDGES=$engine perl -e 'alarm shift; exec @ARGV' 120 "$mast" run "$out/empty.exe" 2>/dev/null | tr -d '\r')
  if [[ $said == *"empty: "*" checks, 0 failed"* ]]; then echo "empty, ${engine%%,*}: as wanted"; else printf 'empty, %s: FAILED\n%s\n' "${engine%%,*}" "$said"; bad=1; fi
done
[ $bad = 0 ] && echo "calls: passed" || { echo "calls: failed"; exit 1; }
