#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/framework/run.sh: tests build/mast.framework's functions, containers and layers with ordinary programs of
# mingw-w64. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/framework out=build/tests/framework
rm -rf "$out" && mkdir -p "$out/programs" "$out/containers"
x86_64-w64-mingw32-windres "$here/named.rc" -o "$out/named.o"
x86_64-w64-mingw32-gcc -O1 -municode "$here/exits.c" -o "$out/programs/exits.exe"
x86_64-w64-mingw32-gcc -O1 "$here/layers.c" -o "$out/programs/layers.exe"
x86_64-w64-mingw32-gcc -O1 -municode "$here/exits.c" "$out/named.o" -o "$out/programs/named.exe"
clang -fblocks -F build -framework mast -Wl,-rpath,@executable_path/../.. "$here/api.c" -o "$out/api"
MAST_CONTAINERS="$PWD/$out/containers" "$out/api" "$out/programs"
