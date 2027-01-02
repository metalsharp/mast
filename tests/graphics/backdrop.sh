#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/graphics/backdrop.sh: the black window that a game lays behind its own isn't on the Mac's screen while the game fills it, and is after
# that, see backdrop.c. As tests/display/run.sh, an ordinary window stands for the Mac's full screen.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/backdrop}
rm -rf "${out:?}" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_LOGS=none MAST_CHOICES=none MAST_FULL_SCREEN=window
x86_64-w64-mingw32-gcc -O2 -Wall tests/graphics/backdrop.c -o "$out/backdrop.exe" -luser32 -lgdi32 || exit 1
printf 'window Game\nwait 1500\nwindows %s\nwait 3500\nwindows %s\n' "$out/during" "$out/after" > "$out/script"
MAST_INPUT_SCRIPT="$out/script" perl -e 'alarm 60; exec @ARGV' "$mast" run "$out/backdrop.exe" > "$out/log.txt" 2>&1 || { echo "backdrop: failed: $(tail -1 "$out/log.txt")"; exit 1; }
seen=$(grep -a "^mast: window " "$out/log.txt" | sed 's/.*"\(.*\)".*/\1/' | tr '\n' ' ')
[ "$seen" = "Game Behind " ] && echo "backdrop: passed" || { echo "backdrop: failed: the Mac showed: $seen"; exit 1; }
