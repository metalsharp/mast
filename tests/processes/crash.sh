#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/crash.sh: the reports of programs that stop with an exception, and `mast trace`. MAST names another `mast`.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/crash
rm -rf "$out" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_CHOICES=none MAST_LOGS="$out/logs"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
failed=0
want() { grep -qE -- "$2" "$1" || { echo "FAIL: no \"$2\" in $(basename "$1")"; failed=$((failed + 1)); }; }
cd "$out"
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall -static ../../../tests/processes/crash.c -o "$c.exe"
  "$mast" run "$c.exe" 2> "$c.txt" && { echo "FAIL: $c.exe ends well"; failed=$((failed + 1)); }
  want "$c.txt" 'a report is in .*/logs/'
  report=$(ls logs/*-"$c.exe"-*.mast.crash)
  want "$report" '^Mast +[0-9]'
  want "$report" '^Exception +c0000005  access violation'
  want "$report" 'it wrote 0*44$'
  want "$report" "^At +[0-9a-f]+  $c.exe \+ "
  want "$report" '^Ran for +[0-9] s$'
  want "$report" "began at [0-9a-f]+  $c.exe"
  want "$report" 'kernel32.dll$'
  "$mast" run "$c.exe" raise 2> /dev/null || true
  want "$(ls logs/*-"$c.exe"-*.mast.crash | tail -1)" '^With +1 2 abc'
  # Far into a large module no digit of the place is lost, neither in the report nor in what is printed.
  $c-w64-mingw32-gcc -O1 -Wall -static -DFAR_AWAY ../../../tests/processes/crash.c -o "far-$c.exe"
  "$mast" run "far-$c.exe" 2> "far-$c.txt" || true
  want "far-$c.txt" "far-$c.exe \+ 0x015[0-9a-f]{5}\."
  want "$(ls logs/*-"far-$c.exe"-*.mast.crash)" "^At +[0-9a-f]+  far-$c.exe \+ 015[0-9a-f]{5}"
done
# A program's way there: third, second and main.
[ "$(sed -n '/^Calls/,/^$/p' "$(ls logs/*-x86_64.exe-*.mast.crash | head -1)" | grep -c 'x86_64.exe + ')" -ge 5 ] || { echo "FAIL: the calls"; failed=$((failed + 1)); }
# Nothing of the user's: neither the folder nor the name.
grep -lE "$HOME|/$(id -un)/" logs/* && { echo "FAIL: the user is in a report"; failed=$((failed + 1)); }
n=$(ls logs | wc -l); MAST_LOGS=none "$mast" run x86_64.exe 2> /dev/null || true
[ "$(ls logs | wc -l)" = "$n" ] || { echo "FAIL: a report although there should be none"; failed=$((failed + 1)); }
"$mast" trace --only 'Sleep,Create*' traces x86_64.exe 2> /dev/null || true
want "$(ls traces/x86_64.exe-*.txt)" 'mast: CreateThread .* from '
want "$(ls traces/x86_64.exe-*.txt)" 'Sleep gave'
[ "$failed" = 0 ] && echo "crash: passed" || { echo "crash: $failed failed"; exit 1; }
