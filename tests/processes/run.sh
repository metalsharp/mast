#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/run.sh [CHECK]: processes that start others, translated and once with the interpreter alone.
# `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/processes
rm -rf "$out" && mkdir -p "$out"
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/processes/procs.c -o "$out/procs.exe" -lntdll
mkdir -p "$out/32" && i686-w64-mingw32-gcc -O2 -Wall -static tests/processes/procs.c -o "$out/32/procs.exe" -lntdll
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
failed=0
echo "translated:"
(cd "$out" && "$mast" run procs.exe ${1:+"$1"}) || failed=$((failed + 1))
# As the Finder starts them: with 256 descriptors at most.
echo "from the Finder:"
(ulimit -S -n 256; cd "$out" && "$mast" run procs.exe ${1:+"$1"}) || failed=$((failed + 1))
echo "interpreted:"
(cd "$out" && MAST_INTERPRET=1 "$mast" run procs.exe ${1:+"$1"}) || failed=$((failed + 1))
if [ $# = 0 ]; then
  for part in peers folders suspended shell_names; do echo "32 bits, $part:"; (cd "$out/32" && "$mast" run procs.exe $part) || failed=$((failed + 1)); done
  for c in x86_64 i686; do
    $c-w64-mingw32-gcc -O2 -Wall -static tests/processes/pseudo.c -o "$out/pseudo-$c.exe"
    (cd "$out" && "$mast" run "pseudo-$c.exe") || failed=$((failed + 1))
    # The end of a process whose thread owned a critical section.
    $c-w64-mingw32-gcc -O2 -Wall -static tests/processes/orphan.c -o "$out/orphan-$c.exe"
    code=0; said=$(cd "$out" && perl -e 'alarm 30; exec @ARGV' "$mast" run "orphan-$c.exe" | tr -d '\r' | tr '\n' ' ') || code=$?
    [ "$code $said" = "23 ends held " ] && echo "orphan, $c: passed" || { echo "orphan, $c: FAILED: $code $said"; failed=$((failed + 1)); }
    # A search for one name.
    $c-w64-mingw32-gcc -O1 -Wall -static tests/processes/names.c -o "$out/names-$c.exe"
    (cd "$out" && "$mast" run "names-$c.exe") || failed=$((failed + 1))
    # The processor's time that a process used, itself and another.
    $c-w64-mingw32-gcc -O1 -Wall -static tests/processes/spent.c -o "$out/spent-$c.exe"
    (cd "$out" && "$mast" run "spent-$c.exe") || failed=$((failed + 1))
    # Databases, of which there are none.
    $c-w64-mingw32-gcc -O1 -Wall -static tests/processes/odbc.c -o "$out/odbc-$c.exe" -lodbc32
    (cd "$out" && "$mast" run "odbc-$c.exe") || failed=$((failed + 1))
    # What pipes without a name say of themselves.
    $c-w64-mingw32-gcc -O2 -Wall -static tests/processes/streams.c -o "$out/streams-$c.exe"
    said=$(cd "$out" && printf in | "$mast" run "streams-$c.exe" | cat) || true
    case $said in *"streams: 0 wrong"*) echo "pipes without a name, $c: passed";; *) echo "pipes without a name, $c: FAILED: $said"; failed=$((failed + 1));; esac
    $c-w64-mingw32-gcc -O2 -Wall -static tests/processes/native.c -o "$out/native-$c.exe"
    (cd "$out" && "$mast" run "native-$c.exe") || failed=$((failed + 1))
    # Output into a file: from its start with `>`, and at its end with `>>`, also of two at once.
    $c-w64-mingw32-gcc -O2 -Wall -static tests/processes/adds.c -o "$out/adds-$c.exe"
    said=$(cd "$out" && adds() { "$mast" run "adds-$c.exe" "$@" || echo failed; }; adds one place > adds.txt; adds two place >> adds.txt; cat adds.txt
        adds longer back it > adds.txt; cat adds.txt; echo first > adds.txt; adds a b c >> adds.txt & adds d e f >> adds.txt; wait; sort adds.txt) || true
    said=$(printf %s "$said" | tr '\n' ' ')
    case $said in "one 4 two 10 it ger a b c d e f first"*) echo "output into a file, $c: passed";; *) echo "output into a file, $c: FAILED: $said"; failed=$((failed + 1));; esac
    # What an installer puts into the registry's environment, two starts.
    $c-w64-mingw32-gcc -O2 -Wall -static tests/processes/variables.c -o "$out/variables-$c.exe" -lgdi32
    for how in set ""; do (cd "$out" && MAST_CONTAINERS="$out/variables-$c" "$mast" run "variables-$c.exe" $how) || failed=$((failed + 1)); done
  done
fi
[ "$failed" = 0 ] && echo "processes: passed" || { echo "processes: $failed runs failed"; exit 1; }
