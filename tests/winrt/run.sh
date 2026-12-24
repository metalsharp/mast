#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/winrt/run.sh [PROGRAM...]: the Windows Runtime's classes that Mast has: the programs beside it, or those named.
# `host/build.sh` comes first; MAST is the package's command, if it is another one. The controllers are a file, and nothing of the
# user's is read or changed. tests/arm/suites.sh runs it with programs for ARM64.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/winrt out=$PWD/build/tests/winrt
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
rm -rf "$out" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_PADS="$out/pads"
cd "$out"        # the programs write the controllers' file where they are started
failed=0
[ $# != 0 ] || set -- $(cd "$here" && ls *.cpp | sed 's/\.cpp$//')
for name in "$@"; do
  compiler=x86_64-w64-mingw32-g++; [ $name != narrow ] || compiler=i686-w64-mingw32-g++
  $compiler -std=gnu++20 -O2 -Wall -Wno-missing-field-initializers -static "$here/$name.cpp" -o "$out/$name.exe" -lruntimeobject -liphlpapi -lole32 -luuid
  echo "$name"
  rm -f "$out/pads" "$out/pads.motors"
  timeout 120 "$mast" run "$out/$name.exe" > "$out/$name.txt" 2>&1 || true
  cat "$out/$name.txt"
  want=$(sed -n 's/^static const Test tests\[\] = //p' "$here/$name.cpp" | grep -o '{ "' | wc -l | tr -d ' ')
  if [ "$(grep -c ': done, 0 failed' "$out/$name.txt")" = "$want" ]; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
done
[ "$failed" = 0 ] && echo "winrt: passed" || { echo "winrt: $failed failed"; exit 1; }
