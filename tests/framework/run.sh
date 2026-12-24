#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/framework/run.sh: tests build/mast.framework's functions, containers and layers with ordinary programs of
# mingw-w64. `host/build.sh` comes first. MAST_FRAMEWORK names another package to test.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/framework out=build/tests/framework
framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} folder=$(dirname "${MAST_FRAMEWORK:-$PWD/build/mast.framework}")
rm -rf "$out" && mkdir -p "$out/programs" "$out/containers"
x86_64-w64-mingw32-windres "$here/named.rc" -o "$out/named.o"
x86_64-w64-mingw32-gcc -O1 -municode "$here/exits.c" -o "$out/programs/exits.exe"
x86_64-w64-mingw32-gcc -O1 "$here/layers.c" -o "$out/programs/layers.exe"
x86_64-w64-mingw32-gcc -O1 -municode "$here/exits.c" "$out/named.o" -o "$out/programs/named.exe"
x86_64-w64-mingw32-gcc -O1 -municode -DMISSING "$here/exits.c" -luser32 -o "$out/programs/missing.exe"
clang -fblocks -F "$folder" -framework mast -Wl,-rpath,"$folder" "$here/api.c" -o "$out/api"
MAST_CONTAINERS="$PWD/$out/containers" "$out/api" "$out/programs"

# mast check: a program that needs user32, which Mast hasn't yet, and a DLL beside it, whose imports count too.
mkdir -p "$out/check"
x86_64-w64-mingw32-gcc -shared "$here/check/helper.c" -o "$out/check/helper.dll"
x86_64-w64-mingw32-gcc "$here/check/blocked.c" -L"$out/check" -lhelper -luser32 -o "$out/check/blocked.exe"
mast=$framework/Helpers/mast
code=0; "$mast" check "$out/check/blocked.exe" > "$out/check/report.txt" || code=$?
grep -q "^absent      user32.dll UserHandleGrantAccess  in blocked.exe$" "$out/check/report.txt"
grep -q "kernel32.dll GetTickCount64  in helper.dll$" "$out/check/report.txt"
grep -q "^implemented helper.dll helper  in blocked.exe$" "$out/check/report.txt"
[ "$code" = 2 ] || { echo "mast check: exit $code, not 2"; exit 1; }
code=0; "$mast" check "$out/programs/exits.exe" > /dev/null || code=$?
[ "$code" -le 1 ] || { echo "mast check: exits.exe is blocked"; exit 1; }
# A 32-bit one: what only 32-bit programs have counts, and a Visual C++ runtime that isn't there is named for what it is.
i686-w64-mingw32-dlltool -k -d "$here/check/msvcp140.def" -l "$out/check/msvcp140.a"
i686-w64-mingw32-gcc "$here/check/narrow.c" "$out/check/msvcp140.a" -o "$out/check/narrow.exe"
code=0; "$mast" check "$out/check/narrow.exe" > "$out/check/narrow.txt" || code=$?
grep -q "^implemented kernel32.dll InterlockedIncrement  in narrow.exe$" "$out/check/narrow.txt"
grep -q "^absent      msvcp140.dll other  in narrow.exe$" "$out/check/narrow.txt"
[ "$(grep -c "^absent" "$out/check/narrow.txt")" = 1 ] && grep -q "Visual C++ Redistributable" "$out/check/narrow.txt"
[ "$code" = 2 ] || { echo "mast check: narrow.exe: exit $code, not 2"; exit 1; }
echo "mast check: a blocked program and a DLL beside it, as expected"
