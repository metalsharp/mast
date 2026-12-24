#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/speed/budgets.sh: measures the specification's performance budgets that M3 fixes, on this Mac, and prints
# them for docs/speed.md. `host/build.sh` comes first; needs x86_64-w64-mingw32-gcc. Each figure is the best of three
# runs, as the machine may be busy.
set -uo pipefail
cd "$(dirname "$0")/../.."
root=$PWD out=$PWD/build/tests/speed
mast=$root/build/mast.framework/Helpers/mast
rm -rf "$out" && mkdir -p "$out"
cc="x86_64-w64-mingw32-gcc -O2"
$cc -o "$out/calls.exe" tests/speed/calls.c
$cc -o "$out/locks.exe" tests/speed/locks.c
printf '#include <stdio.h>\nint main(void) { puts("hello"); return 0; }\n' > "$out/hello.c"
$cc -o "$out/hello.exe" "$out/hello.c"
export MAST_TRANSLATIONS="$out/translations" MAST_CONTAINERS="$out/containers"
now() { python3 -c 'import time; print(time.time())'; }
ms() { python3 -c "import sys; print('%.0f' % ((float(sys.argv[2]) - float(sys.argv[1])) * 1000))" "$1" "$(now)"; }
best() { sort -n | head -1; }
cd "$out"

echo "Container creation and launch (hello.exe, wall time of mast run):"
first=$(for i in 1 2 3; do rm -rf "$out/containers" "$out/translations"; s=$(now); "$mast" run hello.exe > /dev/null; ms "$s"; done | best)
echo "  first launch, a new container and no translations: $first ms"
warm=$(for i in 1 2 3; do s=$(now); "$mast" run hello.exe > /dev/null; ms "$s"; done | best)
echo "  warm launch: $warm ms"

echo "API calls (calls.exe):"
for i in 1 2 3; do "$mast" run calls.exe; done | sort -t' ' -k3 -n | head -1 | sed 's/^/  /'

echo "The wait engine (locks.exe, MAST_JIT_STATS=1):"
base=$(MAST_JIT_STATS=1 "$mast" run hello.exe 2>&1 > /dev/null | sed -n 's/.*waits: \([0-9]*\) sleeps, \([0-9]*\) wakes.*/\1 \2/p' | tail -1)
MAST_JIT_STATS=1 "$mast" run locks.exe uncontended > locks-u.txt 2> locks-u.err
sed 's/^/  /' locks-u.txt
quiet=$(sed -n 's/.*waits: \([0-9]*\) sleeps, \([0-9]*\) wakes.*/\1 \2/p' locks-u.err | tail -1)
echo "  sleeps and wakes: $quiet for 3 million uncontended operations, $base for hello.exe alone"
MAST_JIT_STATS=1 "$mast" run locks.exe > locks.txt 2> locks.err
grep contended locks.txt | grep -v uncontended | sed 's/^/  /'
read sleeps wakes <<< "$(sed -n 's/.*waits: \([0-9]*\) sleeps, \([0-9]*\) wakes.*/\1 \2/p' locks.err | tail -1)"
python3 -c "import sys; s, w = int(sys.argv[1]), int(sys.argv[2]); print('  contended: %d sleeps and %d wakes for 40000 hand-overs, %.2f and %.2f each' % (s, w, s / 40000, w / 40000))" "$sleeps" "$wakes"

echo "Idle (locks.exe idle, waiting forever on an event):"
"$mast" run locks.exe idle > idle.txt &
launcher=$!
sleep 3
# The program runs in a mast-host that `mast run` started.
host=$(pgrep -P "$launcher" | head -1)
[ -n "$host" ] || host=$launcher
# top's IDLEW counts the process's wakeups from idle; the difference of two samples is those of the 10 seconds
# between them.
# Three windows, as the first may still see the program's start.
for i in 1 2 3; do
    idle=$(top -l 2 -s 10 -pid "$host" -stats pid,idlew | awk -v p="$host" '$1 == p { v[++k] = $2 + 0 } END { print v[2] - v[1] }')
    echo "  wakeups from idle in 10 s: ${idle:-unknown}"
done
kill "$host" 2> /dev/null
wait "$launcher" 2> /dev/null
exit 0
