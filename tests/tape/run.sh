#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/tape/run.sh: records programs and replays them, without their files, containers and other processes: the replay has to say the
# same to the last byte. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/tape-suite
rm -rf "$out" && mkdir -p "$out/p"
: > "$out/failed"
export MAST_CONTAINERS="$out/containers" MAST_BUNDLES="$out/bundles" MAST_DOCK_LOG="$out/dock" MAST_ALERT_LOG="$out/alerts"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
fail() { echo "FAIL: $*"; echo >> "$out/failed"; }
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -std=gnu17 -O2 -Wall -msse2 -static tests/tape/tape.c -o "$out/p/tape-$c.exe" -lws2_32 -ladvapi32
  $c-w64-mingw32-gcc -std=gnu17 -O2 -static tests/gui/hooks.c -o "$out/p/hooks-$c.exe" -lgdi32 -luser32
  $c-w64-mingw32-gcc -std=gnu17 -O1 -static tests/threads/files.c -o "$out/p/files-$c.exe"
done
printf 'what the Mac has' > "$out/p/given.txt"

# same NAME CODE PROGRAM [ARGUMENTS]: records it, and replays it where its files are gone.
same() {
  local n=$1 want=$2 p=$3 code=0 again=0
  shift 3
  mkdir -p "$out/$n"; cp "$out/p/$p.exe" "$out/p/given.txt" "$out/$n/"
  (cd "$out/$n" && MAST_CONTAINERS="$out/$n/c" timeout 100 "$mast" record --to "$out/$n.tape" "$p.exe" "$@") > "$out/$n.first" 2> "$out/$n.first.err" || code=$?
  mv "$out/$n" "$out/$n-gone"
  timeout 100 "$mast" replay "$out/$n.tape" > "$out/$n.again" 2> "$out/$n.again.err" || again=$?
  [ "$want" = any ] || [ $code = "$want" ] || fail "$n: exit code $code, not $want: $(tail -3 "$out/$n.first.err")"
  [ $code = $again ] || fail "$n: exit code $code, in the replay $again: $(tail -1 "$out/$n.again.err")"
  cmp -s "$out/$n.first" "$out/$n.again" || fail "$n: the replay says something else: $(diff "$out/$n.first" "$out/$n.again" | head -4)"
}
for c in x86_64 i686; do
  same "all-$c" 42 "tape-$c" & same "crash-$c" any "tape-$c" crash & wait
  same "hooks-$c" 0 "hooks-$c" & same "files-$c" 0 "files-$c" & wait
done
[ "$(wc -l < "$out/all-x86_64.first")" -ge 7 ] || fail "the program said too little: $(cat "$out/all-x86_64.first")"
# Two runs differ, or the test shows nothing.
cmp -s "$out/all-x86_64.first" "$out/crash-x86_64.first" && fail "two runs are the same"

# The other process has a tape of its own beside the first.
code=0
kid=$(ls "$out"/all-x86_64-*.tape | head -1)
"$mast" replay "$kid" > "$out/kid.again" 2>&1 || code=$?
[ $code = 9 ] || fail "the other process's tape ends with $code"
grep -qF "$(tr -d '\r' < "$out/kid.again" | grep '^the child')" "$out/all-x86_64.first" || fail "the other process's tape: $(cat "$out/kid.again")"

# A trace from a tape, of a program that ran without one.
"$mast" replay --trace "$out/all-x86_64.tape" > "$out/traced" 2> "$out/trace" || true
[ "$(grep -c '^mast: ' "$out/trace")" -gt 500 ] && grep -q "CreateProcessA" "$out/trace" || fail "the trace has $(wc -l < "$out/trace") lines"
cmp -s "$out/traced" "$out/all-x86_64.first" || fail "with a trace the replay says something else"

# One that was killed: its tape goes up to there.
code=0
"$mast" record --to "$out/killed.tape" "$out/p/tape-x86_64.exe" on > "$out/killed.first" 2> /dev/null &
for i in $(seq 100); do [ "$(wc -l < "$out/killed.first")" -ge 20 ] && break; sleep 0.2; done
pkill -9 -f "mast-host .*$out/p/tape-x86_64.exe" || true
wait || true
timeout 60 "$mast" replay "$out/killed.tape" > "$out/killed.again" 2> "$out/killed.err" || true
[ "$(wc -l < "$out/killed.again")" -ge 20 ] && cmp -s "$out/killed.first" "$out/killed.again" || fail "killed: $(wc -l < "$out/killed.first") lines, then $(wc -l < "$out/killed.again")"
grep -q "ended from outside" "$out/killed.err" || fail "killed: $(cat "$out/killed.err")"

# Engines: the tape ends, the program doesn't.
code=0
"$mast" record --to "$out/engine.tape" "$out/p/tape-x86_64.exe" engine > "$out/engine.first" 2> "$out/engine.err" || code=$?
[ $code = 3 ] && grep -q "^engine: 0" "$out/engine.first" || fail "engine: $code, $(cat "$out/engine.first")"
grep -q "the tape ends here: the program calls GdiplusStartup" "$out/engine.err" || fail "engine: $(cat "$out/engine.err")"
"$mast" replay "$out/engine.tape" > "$out/engine.again" 2> "$out/engine.err" || true
[ "$(head -1 "$out/engine.first")" = "$(cat "$out/engine.again")" ] && grep -q "the tape ends here" "$out/engine.err" || fail "engine, replay: $(cat "$out/engine.again" "$out/engine.err")"

# What is no tape.
code=0
"$mast" replay "$out/p/given.txt" 2> "$out/none.err" || code=$?
[ $code != 0 ] && grep -q "no tape of mast record" "$out/none.err" || fail "no tape: $code, $(cat "$out/none.err")"

if pgrep -f "mast-host .*$out/p/" > /dev/null; then sleep 5; fi
failed=$(wc -l < "$out/failed" | tr -d ' ')
echo "tape: 13 checks, $failed failed"
[ $failed = 0 ] && rm -f "$out"/files-*.tape
[ $failed = 0 ]
