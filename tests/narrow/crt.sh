#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/narrow/crt.sh [RUNTIME...]: crt.c and crtwide.c for each C runtime, as 32-bit and as 64-bit programs, which print
# crt.txt and crtwide.txt. `host/build.sh` comes first. MAST_FRAMEWORK names another framework than build's, MAST_OUT another place for what
# this makes, and KINDS one kind alone: i686 or x86_64. msvcrt-os is mingw-w64's name for Windows' own msvcrt.dll.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/narrow out=${MAST_OUT:-$PWD/build/tests/narrow-crt}
rm -rf "$out" && mkdir -p "$out/work"
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none
runtimes=("$@")
[ $# != 0 ] || runtimes=(msvcrt-os msvcr80 msvcr90 msvcr100 msvcr110 msvcr120 ucrt)
failed=0
cd "$out/work"
for runtime in "${runtimes[@]}"; do
  for kind in ${KINDS:-x86_64 i686}; do
    for test in crt crtwide; do
      name=$test-$runtime-$kind flags=() arguments=(one "two words" 'quo"te')
      [ $test = crt ] || { flags=(-municode) arguments=('αβ' 'a b'); }
      $kind-w64-mingw32-gcc -mcrtdll=$runtime -O1 -Wall -Wno-infinite-recursion -Wno-format -Wno-deprecated-declarations -fno-builtin -D__USE_MINGW_ANSI_STDIO=0 \
        ${flags[@]+"${flags[@]}"} "-DRUNTIME=\"${runtime%-os}.dll\"" "$here/$test.c" -o "$out/$name.exe"
      code=0
      timeout 120 "$mast" run "$out/$name.exe" "${arguments[@]}" > "$out/$name.out" 2> "$out/$name.err" || code=$?
      tr -d '\r' < "$out/$name.out" > "$out/$name.txt"
      if [ $code = 7 ] && diff "$here/$test.txt" "$out/$name.txt"; then echo "$name: ok"
      else echo "$name: FAILED, exit code $code"; tail -3 "$out/$name.err"; failed=$((failed + 1)); fi
    done
  done
done
[ "$failed" = 0 ] && echo "crt: passed" || { echo "crt: $failed failed"; exit 1; }
