#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/graphics/run.sh [NAME...]: a basic program for each graphics API, each through the bridge that serves it, with
# Metal's HUD. The window is photographed as the Mac shows it, and check.py looks at the picture: what a program reads
# back from its own memory says nothing about what a person sees. `host/build.sh` with MAST_MORE_BRIDGES comes first, and
# the programs are built by mast-tests/build.sh of each engine in src/, for x86-64 and, with -32 after their names, for x86.
# An engine that isn't in the package is left out. MAST_FRAMEWORK names another package to test.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/graphics out=$PWD/build/tests/graphics src=$PWD/src
mkdir -p "$out"
framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework}
mast=$framework/Helpers/mast
python3 - "$out/white.png" <<'P'
import struct, sys, zlib
part = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', 640, 512, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress((b'\0' + b'\xff' * 1920) * 512)) + part(b'IEND', b''))
P
python3 "$here/check.py" "$out/white.png" triangle > /dev/null 2>&1 && { echo "check.py takes a white window for a triangle"; exit 1; }
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MTL_HUD_ENABLED=1
failed=0 done=0
one() { # NAME BRIDGE PROGRAM TITLE CHECKS [ARGUMENTS...]
  local name=$1 bridge=$2 program=$3 title=$4 checks=$5; shift 5
  if [ ${#only[@]} -gt 0 ] && [[ " ${only[*]} " != *" $name "* ]]; then return; fi
  [ -d "$framework/Bridges/$bridge" ] || { echo "$name: $bridge isn't in the package"; return; }
  [ -e "$program" ] || { echo "$name: ${program#"$src/"} isn't built"; failed=$((failed + 1)); return; }
  rm -f "$out/$name".png "$out/$name"-[23].png
  # Three pictures, as the HUD hides a part of what turns: one of them has to be right.
  printf 'window %s\nwait 1200\nscreen %s\nwait 400\nscreen %s\nwait 400\nscreen %s\n' "$title" "$out/$name.png" "$out/$name-2.png" "$out/$name-3.png" > "$out/$name.script"
  echo "$name"
  local code=0
  MAST_INPUT_SCRIPT="$out/$name.script" timeout 120 "$mast" run ${MAST_RUN_OPTIONS:-} "$program" "$@" > "$out/$name.txt" 2>&1 & local run=$!
  # What draws with these is a game, whose windows belong to the helper that Game Mode knows. Others may still translate for
  # programs that ran before.
  local helper=none i
  for i in 1 2 3 4 5 6 7 8; do sleep 0.5; helper=$(for p in $(pgrep -x mast-host); do ps -o args= -p "$p" | grep -qF "$program" || continue; lsof -a -p "$p" -d txt -Fn 2>/dev/null; done | grep -F "$framework/" | grep -o "mast-host[a-z-]*\.app" | head -1 || true); [ -z "$helper" ] || break; done
  wait $run || code=$?
  # The Direct3D 8 program loads its DLL while it runs, so nothing says beforehand that it is one.
  if [ "$checks" != picture ] && [[ $name != dxvk-d3d8* ]] && [ "$helper" != mast-host-game.app ]; then echo "  it ran in '$helper', not in mast-host-game.app"; code=${code/#0/1}; fi
  tail -1 "$out/$name.txt" | sed 's/^/  /'
  # shellcheck disable=SC2086
  if [ $code = 0 ] && grep -q "ok: " "$out/$name.txt" && [ -e "$out/$name.png" ] && right "$out/$name" $checks; then done=$((done + 1)); else echo "  FAILED ($code)"; failed=$((failed + 1)); fi
}
right() { # PICTURES CHECKS...
  local p base=$1; shift
  for p in "$base-3.png" "$base-2.png" "$base.png"; do [ ! -e "$p" ] || ! python3 "$here/check.py" "$p" "$@" || return 0; done
  return 1
}
only=("$@")
for b in "" -32; do
  for v in 9 10 11 12; do one d3d$v$b Mullion "$src/mullion/mast-tests/build/d3d$v$b.exe" Direct3D "triangle hud" 500; done
  one vulkan$b MetalVulkan "$src/metalvulkan/mast-tests/build/vulkan$b.exe" Vulkan "triangle hud" 500
  # With a loader of Vulkan's beside it, as DOOM Eternal's launcher has one, which would find no driver: any DLL will do.
  if [ -e "$src/metalvulkan/mast-tests/build/vulkan$b.exe" ]; then
    mkdir -p "$out/beside$b"; cp "$src/metalvulkan/mast-tests/build/vulkan$b.exe" "$out/beside$b/"
    printf 'int vkNothing(void) { return 0; }' > "$out/beside$b/none.c"
    "$([ -z "$b" ] && echo x86_64 || echo i686)-w64-mingw32-gcc" -shared "$out/beside$b/none.c" -o "$out/beside$b/vulkan-1.dll"
  fi
  one vulkan-beside$b MetalVulkan "$out/beside$b/vulkan$b.exe" Vulkan "triangle hud" 500
  one opencl$b MetalCL "$src/metalcl/mast-tests/build/opencl$b.exe" OpenCL picture 600 window
  one gl$b WineMetalGL "$src/winemetalgl/mast-tests/build/gl$b.exe" OpenGL "triangle hud" 500
  one gl1$b WineMetalGL "$src/winemetalgl/mast-tests/build/gl1$b.exe" OpenGL "triangle hud" 500
  one glu$b WineMetalGL "$src/winemetalgl/mast-tests/build/glu$b.exe" "" "picture hud" 500
  # DXVK has Direct3D 8 for itself; for the others Mullion would come first, so it is chosen. Direct3D 8 doesn't
  # wait for the screen in a window, so it draws more to be there for the pictures.
  one dxvk-d3d8$b DXVK "$src/metalvulkan/mast-tests/build/d3d8$b.exe" Direct3D "triangle hud" 5000
  export MAST_BRIDGES=DXVK,MetalVulkan
  for v in 9 10 11 12; do one dxvk-d3d$v$b DXVK "$src/mullion/mast-tests/build/d3d$v$b.exe" Direct3D "triangle hud" 500; done
  # Direct3D 7, 6, 5 and 3 are of ddraw.dll, on Mast's own DirectDraw in the folder ddraw.
  if grep -qx 'dll ddraw.dll' "$framework/Bridges/DXVK/bridge.conf" 2>/dev/null; then
    for v in 7 6 5 3; do
      "$([ -z "$b" ] && echo x86_64 || echo i686)-w64-mingw32-g++" -O2 -Wall -static -fno-exceptions -fno-rtti "$here/d3d$v.cpp" -o "$out/d3d$v$b.exe" -lddraw -ldxguid -lgdi32
      one dxvk-d3d$v$b DXVK "$out/d3d$v$b.exe" Direct3D "triangle hud" 900
    done
  fi
  unset MAST_BRIDGES
done
# D3DMetal is Apple's, and only a person's own copy of the Game Porting Toolkit has it: MAST_D3DMETAL names the
# D3DMetal.framework to test with. Mullion would come first, so the bridges are chosen.
if [ -n "${MAST_D3DMETAL:-}" ]; then
  export MAST_BRIDGES=D3DMetal
  for v in 11 12; do one toolkit-d3d$v D3DMetal "$src/d3dmetal-native/mast-tests/out/d3d$v.exe" Direct3D "triangle hud" 500; done
else echo "toolkit: MAST_D3DMETAL isn't set, so D3DMetal isn't tested"; fi
[ "$failed" = 0 ] && [ "$done" -gt 0 ] && echo "graphics: passed ($done)" || { echo "graphics: $failed failed"; exit 1; }
