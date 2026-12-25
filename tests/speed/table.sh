#!/bin/bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
# tests/speed/table.sh [FRAMEWORK] [ROUNDS]: table.c in Mast beside arm64 code of the same file. OTHER=PROGRAM names another runtime
# that starts a Windows program given to it, and gets the same one. The rounds alternate, so that a warm or busy Mac is so for all.
set -e
cd "$(dirname "$0")/../.."
m="${1:-$PWD/build/mast.framework}"; rounds="${2:-3}"; out="$PWD/build/tests/table"; mkdir -p "$out/tr" "$out/apps"
h=$(echo '#include <windows.h>' | x86_64-w64-mingw32-gcc -E -v - 2>&1 | grep -E '^ /' | grep mingw32/include | tail -1 | tr -d ' ')
clang -O2 -ffp-contract=off -o "$out/native" tests/speed/table.c
clang -target x86_64-w64-windows-gnu -O2 -ffp-contract=off -isystem "$h" -c tests/speed/table.c -o "$out/table.o"
x86_64-w64-mingw32-gcc -static -o "$out/table.exe" "$out/table.o"
rm -f "$out/native.txt" "$out/other.txt" "$out/mast.txt"
for ((i = 0; i < rounds; i++)); do
    "$out/native" >> "$out/native.txt"
    [ -z "$OTHER" ] || (cd "$out" && "$OTHER" table.exe >> other.txt 2> other-errors.txt)
    MAST_CHOICES=none MAST_LOGS=none MAST_AUDIO=null MAST_CONTAINERS="$out/containers" MAST_BUNDLES="$out/apps" MAST_AGENTS="$out/agents" \
        MAST_TRANSLATIONS="$out/tr" MAST_CACHES="$out/caches" "$m/Versions/Current/Helpers/mast" run "$out/table.exe" > "$out/round.txt" 2> "$out/errors.txt"
    cat "$out/round.txt" >> "$out/mast.txt"
done
python3 - "$out/native.txt" "$out/mast.txt" ${OTHER:+"$out/other.txt"} <<'END'
import sys
def read(f):
    d = {}
    for line in open(f).read().replace('\r', '').split('\n'):
        p = line.split('\t')
        if len(p) == 3: d.setdefault(p[0], []).append((float(p[1]), p[2]))
    return d
native, *others = map(read, sys.argv[1:])
median = lambda v: sorted(t for t, _ in v)[len(v) // 2]
bad = False
print('%-24s %9s %8s %-15s%s' % ('', 'native', 'Mast', '(all rounds)', '    other (all rounds)' if others[1:] else ''))
for k in native:
    line = '%-24s %6.3f ns' % (k, median(native[k]))
    for d in others:
        v = d.get(k, [])
        if not v: line += '  missing'; bad = True; continue
        n = median(native[k]); line += ' %7.2fx (%s)' % (median(v) / n, ' '.join('%.2f' % (t / n) for t, _ in v))
        if {s for _, s in v} != {s for _, s in native[k]}: line += ' SUMS DIFFER'; bad = True
    print(line)
sys.exit(bad)
END
