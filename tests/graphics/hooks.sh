#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/graphics/hooks.sh: hooks.c with each engine that has Direct3D 12. MAST_FRAMEWORK names another package to test.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/graphics/hooks framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} failed=0
mkdir -p "$out"/{containers,translations,caches,apps}
x86_64-w64-mingw32-gcc -O2 -Wall tests/graphics/hooks.c -o "$out/hooks.exe" -ld3d12 -ldxgi -ldxguid -luuid
export MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_BUNDLES=$out/apps MAST_CHOICES=none MAST_LOGS=none MAST_AUDIO=null MAST_FULL_SCREEN=window
for engine in Mullion DXVK,MetalVulkan; do
  [ -d "$framework/Bridges/${engine%%,*}" ] || { echo "hooks, ${engine%%,*}: not in the package"; continue; }
  echo "hooks, ${engine%%,*}"
  MAST_BRIDGES=$engine perl -e 'alarm shift; exec @ARGV' 60 "$framework/Helpers/mast" run "$out/hooks.exe" > "$out/$engine.txt" 2>&1 || true
  if grep -a "^ok: hooks" "$out/$engine.txt"; then :; else grep -aE "^(wrong|failed|no )" "$out/$engine.txt" || tail -3 "$out/$engine.txt"; failed=1; fi
done
exit $failed
