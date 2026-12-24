#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# run.sh [SAMPLE...]: runs the .NET samples that build.sh compiled, each in x86_64 and x86, on a clone of
# build/mast.framework whose C:\Windows\Mono is the newest image that third_party/wine-mono/build.sh made. Every run's
# output is in build/tests/dotnet/logs/. IMAGE names another image, CLONE the clone's place, FRAMEWORK or MAST_FRAMEWORK the
# framework that is cloned, LIMIT the seconds that a sample may take (60).
# MONO=1 starts the image's own mono.exe with the sample instead of the sample itself.
# MAST_TRACE='Name*' traces functions as ever.
set -uo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
out=$root/build/tests/dotnet
image=${IMAGE:-$(ls -dt "$root"/build/third_party/mono/wine-mono-[0-9]*/ | head -1)}
image=${image%/}
[ $# -gt 0 ] || set -- console proxies forms wpf speech fna fnamf monodx
mkdir -p "$out/logs"
# A clone of its own: another build may replace the framework while the samples run. One of another build is made again.
clone=${CLONE:-$out/mast.framework}
from=${FRAMEWORK:-${MAST_FRAMEWORK:-$root/build/mast.framework}}
if [ -d "$clone" ] && ! diff -rq "$from/Versions/A/Helpers" "$clone/Versions/A/Helpers" > /dev/null || ! cmp -s "$from/Versions/A/_CodeSignature/CodeResources" "$clone/Versions/A/_CodeSignature/CodeResources"; then rm -rf "${clone:?}"; fi
[ -d "$clone" ] || cp -cR "$from" "$clone"
mkdir -p "$clone/Versions/A/Resources/system/Windows/Mono"
rsync -a --delete "$image/" "$clone/Versions/A/Resources/system/Windows/Mono/"
export MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_BUNDLES=$out/bundles
export MAST_PASTEBOARD=mast.test.mono MAST_AUDIO=null MAST_FULL_SCREEN=window
mkdir -p "$MAST_CONTAINERS" "$MAST_TRANSLATIONS" "$MAST_BUNDLES"

failed=0
for sample in "$@"; do
  for width in x64 x86; do
    log=$out/logs/$sample-$width.log
    if [ -n "${MONO:-}" ]; then
      mono=$image/mono-x86_64.exe
      [ $width = x86 ] && mono=$image/mono-x86.exe
      program=(--in "$out" "$mono" "E:\\$sample-$width.exe")
    else
      program=("$out/$sample-$width.exe")
    fi
    "$clone/Helpers/mast" run "${program[@]}" > "$log" 2>&1 < /dev/null &
    pid=$!
    ( sleep "${LIMIT:-60}"; kill -TERM $pid 2>/dev/null; sleep 2; kill -KILL $pid 2>/dev/null ) 2>/dev/null &
    dog=$!
    wait $pid; code=$?
    pkill -P $dog 2>/dev/null; kill $dog 2>/dev/null; wait $dog 2>/dev/null
    if [ $code = 0 ]; then echo "ok $sample $width"; else echo "FAIL $sample $width: exit $code, $log"; failed=$((failed + 1)); fi
    grep -a '^not ok' "$log" | head -20 | cut -c1-300
  done
done
exit $((failed > 0))
