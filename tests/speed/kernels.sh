#!/bin/sh
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
# tests/speed/kernels.sh [FRAMEWORK] [KERNEL]: what translated code costs beside arm64 code of the same C file, see kernels.c.
set -e
cd "$(dirname "$0")/../.."
m="${1:-$PWD/build/mast.framework}"; out=build/tests/kernels; mkdir -p "$out/tr"
clang -O2 -ffp-contract=off -o "$out/native" tests/speed/kernels.c
x86_64-w64-mingw32-gcc -O2 -o "$out/kernels.exe" tests/speed/kernels.c
"$out/native" ${2:+"$2"} > "$out/native.txt"
MAST_CHOICES=none MAST_LOGS=none MAST_AUDIO=null MAST_CONTAINERS="$PWD/$out/containers" MAST_BUNDLES="$PWD/$out/apps" MAST_AGENTS="$PWD/$out/agents" \
    MAST_TRANSLATIONS="$PWD/$out/tr" MAST_CACHES="$PWD/$out/caches" "$m/Versions/Current/Helpers/mast" run "$out/kernels.exe" ${2:+"$2"} > "$out/mast.txt" 2> "$out/errors.txt"
python3 - "$out/native.txt" "$out/mast.txt" <<'END'
import sys
a, b = ([x.split('\t') for x in open(f).read().split('\n') if x] for f in sys.argv[1:])
bad = len(a) != len(b)
for x, y in zip(a, b):
    same = x[2] == y[2]; bad |= not same
    print('%-12s %8.4f ns native %8.4f ns Mast %6.2fx%s' % (x[0], float(x[1]), float(y[1]), float(y[1]) / float(x[1]), '' if same else '  SUMS DIFFER'))
sys.exit(bad)
END
