#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/atonce.sh: programs that start at the same moment in a container that isn't there yet, forty times three: each runs,
# none waits for the others for ever, and there is one container. They have no window. MAST_FRAMEWORK names another package to test.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/atonce framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} failed=0
rm -rf "${out:?}" && mkdir -p "$out"/{translations,caches,apps}
export MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_BUNDLES=$out/apps MAST_CHOICES=none MAST_LOGS=none MAST_AUDIO=null \
  MAST_ALERT_ANSWER=no MAST_ALERT_LOG=$out/alerts
printf '#include <stdio.h>\nint main(void) { printf("fine\\n"); return 0; }\n' > "$out/one.c"
x86_64-w64-mingw32-gcc -O1 "$out/one.c" -o "$out/one.exe" || exit 1
for i in $(seq "${1:-40}"); do
  mkdir -p "$out/$i/game"; cp "$out/one.exe" "$out/$i/game/"
  for k in 1 2 3; do MAST_CONTAINERS=$out/$i/containers perl -e 'alarm 30; exec @ARGV' "$framework/Helpers/mast" run "$out/$i/game/one.exe" > "$out/$i/$k.txt" 2>&1 & done
  wait
  n=$(ls "$out/$i/containers" | wc -l | tr -d ' ')
  [ "$n" = 1 ] || { echo "failed: $n containers for one program, round $i"; failed=1; }
  for k in 1 2 3; do [ "$(tr -d '\r' < "$out/$i/$k.txt")" = fine ] || { echo "failed: round $i: $(head -1 "$out/$i/$k.txt")"; failed=1; }; done
done
# What still runs is mast-translate, which waits for a quiet moment.
left=$(pgrep -f "^mast-host $out/"); [ -z "$left" ] || kill $left
[ $failed = 0 ] && echo "atonce: passed"
exit $failed
