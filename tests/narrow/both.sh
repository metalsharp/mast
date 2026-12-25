#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/narrow/both.sh [NAME...]: programs that print the same as 32-bit and as 64-bit ones, NAME.c, and what it is, NAME.txt.
# `host/build.sh` comes first. MAST_FRAMEWORK names another framework than build's, MAST_OUT another place for what this makes,
# and KINDS one kind alone: i686 or x86_64.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/narrow out=${MAST_OUT:-$PWD/build/tests/narrow-both}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none
names=("$@")
[ $# != 0 ] || names=(shared threads changes version secret encode certs certs2 dump loader firewall desktops sections lookup fonts tables displays memory helpers own controls sheets windows rows gate fibers patched rich rest urls admin desk items addresses small odds)
failed=0
# Both kinds first: some start the program of the other.
for name in "${names[@]}"; do
  for kind in x86_64 i686; do
    program=$out/$name-$kind.exe entry=start
    [ $kind = x86_64 ] || entry=_start        # a C name has an underscore there
    $kind-w64-mingw32-gcc -O1 -Wall -Wno-missing-braces -fno-builtin -mno-stack-arg-probe -nostdlib -Wl,-e,$entry -Wl,--subsystem,console -Wl,--disable-dynamicbase \
      "$here/$name.c" -o "$program" -lcomctl32 -lshlwapi -lshell32 -lpsapi -lgdi32 -lws2_32 -liphlpapi -lcomdlg32 -luser32 -ladvapi32 -lversion -lcrypt32 -lncrypt -lbcrypt -ldbghelp -lole32 -loleaut32 -lrpcrt4 -luuid -luserenv -lwtsapi32 -lusp10 -lkernel32 -lgcc
  done
done
for name in "${names[@]}"; do
  for kind in ${KINDS:-x86_64 i686}; do
    # Rosetta lets no 32-bit code switch to 64-bit code by itself, see docs/rosetta.md.
    case "$name $kind ${TARGET:-}" in "gate i686 x86_64"*) echo "gate i686: not under Rosetta"; continue ;; esac
    program=$out/$name-$kind.exe code=0
    timeout 120 "$mast" run "$program" > "$out/$name-$kind.out" 2> "$out/$name-$kind.err" || code=$?
    tr -d '\r' < "$out/$name-$kind.out" > "$out/$name-$kind.txt"
    if [ $code = 0 ] && diff "$here/$name.txt" "$out/$name-$kind.txt"; then echo "$name $kind: ok"
    else echo "$name $kind: FAILED, exit code $code"; tail -3 "$out/$name-$kind.err"; failed=$((failed + 1)); fi
  done
done
[ "$failed" = 0 ] && echo "both: passed" || { echo "both: $failed failed"; exit 1; }
