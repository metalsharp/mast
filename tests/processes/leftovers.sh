#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/leftovers.sh: what host/leftovers.c takes away. A program that was force quit leaves its shared memory in the
# temporary folder; the next cleanup deletes that, and nothing of a program that still runs. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/leftovers mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
rm -rf "$out" && mkdir -p "$out"
x86_64-w64-mingw32-gcc -O1 -Wall -static tests/processes/leftovers.c -o "$out/leftovers.exe"
# A temporary folder of its own, as short as Mast wants it.
place=$(mktemp -d /tmp/mastXXXXXX)
export TMPDIR=$place/ MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_CHOICES=none MAST_LOGS=none MAST_LEFTOVERS=none
failed=0 started=()
trap 'pkill -9 -f "$out/leftovers.exe" || true; rm -rf "$place"' EXIT
in_container() { MAST_CONTAINERS="$out/$1" "$mast" run "$out/leftovers.exe" "${@:2}"; }
hold() { # CONTAINER NAME
  in_container "$1" hold "$2" > "$out/$1-$2.txt" &
  started+=($!)
  for i in $(seq 1 100); do grep -q ready "$out/$1-$2.txt" && return; sleep 0.1; done
  echo "  $1 $2 didn't start"; exit 1
}
large() { find "$place" -type f -size +4095k | wc -l | tr -d ' '; }
is() { if [ "$2" = "$3" ]; then echo "  $1: ok"; else echo "  $1: FAILED: $2, not $3"; failed=$((failed + 1)); fi; }
hold one gone; hold one kept; hold two gone
is "shared memory of three programs" "$(large)" 3
# Force quit, with all that they started.
for i in 0 2; do kill -9 "${started[$i]}"; done
sleep 0.5
for p in $(lsof -t +D "$place" 2> /dev/null | sort -u); do ps -ww -o command= -p "$p" | grep -q "hold gone" && kill -9 "$p" || true; done
sleep 0.5
is "it stays when they are force quit" "$(large)" 3
MAST_LEFTOVERS=now in_container three wait
is "the cleanup leaves the one that runs" "$(large)" 1
is "whose memory is as it was" "$(in_container one look kept | tr -d '\r')" "7 1048582"
is "and the other's is gone" "$(in_container one look gone | tr -d '\r')" none
hold one gone
is "a new program can have the name again" "$(in_container one look gone | tr -d '\r')" "7 1048582"
[ $failed = 0 ] && echo "leftovers: passed" || { echo "leftovers: $failed failed"; exit 1; }
