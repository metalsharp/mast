#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/gui/run.sh: M4's test of windows, controls, menus, dialogs, keyboard input, the clipboard and GDI, and of
# comctl32's controls, property sheets and task dialogs, with ordinary programs of mingw-w64 on build/mast.framework. `host/build.sh` comes first. The pictures it keeps are in
# build/tests/gui/program as PNGs.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/gui out=build/tests/gui
rm -rf "$out" && mkdir -p "$out/program" "$out/containers"
x86_64-w64-mingw32-windres "$here/gui.rc" -o "$out/gui.o"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/gui.c" "$out/gui.o" -o "$out/program/gui.exe"
x86_64-w64-mingw32-gcc -O1 -municode -mwindows "$here/comctl.c" -lcomctl32 -o "$out/program/comctl.exe"
# A pasteboard of its own, so the test doesn't touch the user's.
code=0
MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers" build/mast.framework/Helpers/mast run --env MAST_PASTEBOARD=mast.test.$$ "$out/program/gui.exe" || code=$?
# comctl32's controls, property sheets and task dialogs.
MAST_PASTEBOARD=mast.test.$$ MAST_CONTAINERS="$PWD/$out/containers" build/mast.framework/Helpers/mast run --env MAST_PASTEBOARD=mast.test.$$ "$out/program/comctl.exe" || code=$((code + $?))
for b in "$out"/program/*.bmp; do [ -e "$b" ] && sips -s format png "$b" --out "${b%.bmp}.png" > /dev/null; done
exit $code
