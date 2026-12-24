#!/bin/bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

# cards.sh: a window shows the frames of another process while small windows come and go, as Steam's library with its cards
# does. The bars in it have to stay straight. MAST_FRAMEWORK, MAST_OUT as for run.sh.
set -eu
cd "$(dirname "$0")/../.."
F="${MAST_FRAMEWORK:-$PWD/build/mast.framework}"; O="${MAST_OUT:-$PWD/build/tests/graphics-cards}"; mkdir -p "$O/pics"
find "$O/pics" -name '*.png' -delete
x86_64-w64-mingw32-gcc -DCOBJMACROS -DINITGUID -O1 -w tests/graphics/cards.c -o "$O/cards.exe" -ld3d11 -ldxgi -ldxguid -luser32
clang -w -fobjc-arc tests/graphics/bars.m -framework Foundation -framework ImageIO -framework CoreGraphics -o "$O/bars"
{ echo "program cards"; echo "window bars"; echo "wait 3000"; for i in $(seq 60); do echo "screen $O/pics/$i.png"; echo "wait 90"; done; } > "$O/script"
MAST_INPUT_SCRIPT="$O/script" MAST_PASTEBOARD="mast.test.$$" MAST_CONTAINERS="$O/c" MAST_TRANSLATIONS="$O/t" MAST_CACHES="$O/k" MAST_AUDIO=null MAST_BUNDLES="$O/b" \
  timeout 60 "$F/Helpers/mast" run "$O/cards.exe" > "$O/log.txt" 2>&1 || { tail -5 "$O/log.txt"; echo "cards: FAILED"; exit 1; }
said=$("$O/bars" "$O/pics"/*.png | tail -1); echo "cards: $said"
case "$said" in "0 pictures"*) echo "cards: FAILED"; exit 1;; *" 0 sheared, 0 without bars") echo "cards: passed";; *) echo "cards: FAILED"; exit 1;; esac

# Calls of an engine, which go without the runtime's lock, while threads are stopped and code is thrown away.
x86_64-w64-mingw32-gcc -DCOBJMACROS -DINITGUID -O2 -Wall -static tests/graphics/free.c -o "$O/free.exe" -ld3d11
for cache in "" 4; do
  MAST_CODE_CACHE=$cache MAST_PASTEBOARD="mast.test.$$" MAST_CONTAINERS="$O/c" MAST_TRANSLATIONS="$O/t" MAST_CACHES="$O/k" MAST_AUDIO=null MAST_BUNDLES="$O/b" \
    timeout 60 "$F/Helpers/mast" run "$O/free.exe" times || { echo "free: FAILED"; exit 1; }
done
