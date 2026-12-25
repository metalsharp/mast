#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/ending.sh: a DLL that fails when the process ends doesn't change how it ends, see ending.c, in 64 and 32 bits.
# MAST_FRAMEWORK names another package to test.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/ending framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} failed=0
rm -rf "${out:?}" && mkdir -p "$out"/{containers,translations,caches,apps,logs}
export MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_BUNDLES=$out/apps MAST_CHOICES=none \
  MAST_LOGS=$out/logs MAST_AUDIO=null MAST_ALERT_ANSWER=no MAST_ALERT_LOG=$out/alerts
try() { # NAME WANTED WANTED-CODE words...
  local name=$1 want=$2 code=$3 got ended; shift 3
  got=$(cd "$out/$machine" && perl -e 'alarm 60; exec @ARGV' "$framework/Helpers/mast" run ending.exe "$@" 2> "$out/errors"); ended=$?
  got=$(tr -d '\r' <<< "$got" | tr '\n' ' ')
  if [ "$got" = "$want" ] && [ $ended = "$code" ]; then echo "ok: $name, $machine"
  else echo "failed: $name, $machine: '$got' and $ended instead of '$want' and $code"; head -3 "$out/errors"; failed=1; fi
}
for machine in x86_64 i686; do
  mkdir -p "$out/$machine"
  $machine-w64-mingw32-gcc -O1 -Wall -shared -DLIBRARY tests/processes/ending.c -o "$out/$machine/ending.dll" &&
    $machine-w64-mingw32-gcc -O1 -Wall tests/processes/ending.c -o "$out/$machine/ending.exe" || exit 1
  try plain 'ends ' 7
  try stack 'ends ' 7 stack
  try memory '42 0 87 ' 0 memory
  try own '0 5 0 5 0 1 0 1 0 1 1 ' 0 own
  [ -f "$out/$machine/ending.exe" ] && [ -f "$out/$machine/ending.dll" ] || { echo "failed: a file of the program is gone"; failed=1; }
done
[ -z "$(ls "$out/logs" | grep crash)" ] || { echo "failed: it left a crash report"; failed=1; }
exit $failed
