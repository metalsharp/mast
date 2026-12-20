#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/fuzz/run.sh [COUNT [SEED]]: gives build/mast.framework damaged programs and registries. `host/build.sh` and
# `tests/framework/run.sh` come first, whose programs it damages.
set -euo pipefail
cd "$(dirname "$0")/../.."
count="${1:-2000}" seed="${2:-1}" out=build/tests/fuzz programs=build/tests/framework/programs
rm -rf "$out" && mkdir -p "$out/work" "$out/containers"
clang -O1 -fblocks -F build -framework mast -Wl,-rpath,@executable_path/../.. tests/fuzz/fuzz.c -o "$out/fuzz"
export MAST_CONTAINERS="$PWD/$out/containers"
bad=0
for name in exits named layers; do
  "$out/fuzz" inspect "$programs/$name.exe" $((count * 10)) "$seed" "$out/work" || bad=1
  "$out/fuzz" launch "$programs/$name.exe" "$count" "$seed" "$out/work" || bad=1
done
hive=$(find build/mast.framework/ -name system.hive | head -1)
"$out/fuzz" hive "$hive" "$count" "$seed" "$out/work" "$programs/exits.exe" || bad=1
exit $bad
