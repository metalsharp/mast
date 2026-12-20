#!/bin/sh
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# run.sh: M0's tests of the API layer. Run `../build.sh m0` and `../build.sh numbers` first.
set -eu
cd "$(dirname "$0")"
out=../../build
clang -arch arm64 -mmacosx-version-min=27.0 -dynamiclib "$out/m0.o" -o "$out/libmast-m0.dylib" \
  -install_name @rpath/libmast-m0.dylib
echo "The object's undefined symbols, of which there are none if Rattle needs no runtime:"
nm -u "$out/m0.o" | sed 's/^/  /'
clang -arch arm64 -mmacosx-version-min=27.0 -O1 -Wall m0.c call.s -o "$out/test-m0"
clang -arch arm64 -mmacosx-version-min=27.0 -O1 -Wall numbers.c "$out/numbers.o" -o "$out/test-numbers"
"$out/test-m0" "$out/libmast-m0.dylib"
"$out/test-numbers"
