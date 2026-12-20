#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/exit/run.sh: M1's exit test, on build/mast.framework. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=build/tests/exit
rm -rf "$out" && mkdir -p "$out/program" "$out/containers"
x86_64-w64-mingw32-gcc -O1 tests/exit/hello.c -o "$out/program/hello.exe"
clang -O1 -F build -framework mast -Wl,-rpath,@executable_path/../.. tests/exit/exit.c -o "$out/exit"
file "$out/program/hello.exe"
MAST_CONTAINERS="$PWD/$out/containers" "$out/exit" "$out/program/hello.exe"
