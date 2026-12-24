#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# build.sh CRATE_FOLDER: compiles the Rattle crate in this folder to an arm64 object file in build/.
# Nothing of it is proved. The first run takes about five minutes, nearly all for `core`. Its results stay
# in build/stage0-core, so later runs and other crates take about a minute. Delete that folder when
# Rattle's `core` or its reference front end changes.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
crate=$(cd "$1" && pwd) name=$(basename "$1")
for tool in coreutils findutils gawk gnu-sed grep; do
  PATH="$(brew --prefix)/opt/$tool/libexec/gnubin:$PATH"
done
export PATH="$(brew --prefix)/bin:$PATH" TARGET=arm64-macos EXPORTS="$crate/exports"
[ ! -f "$crate/imports" ] || export IMPORTS="$crate/imports"
# What antt has proved already, under build/ like all that is generated, not in the home folder.
export ANTT_CACHE_DIR="${ANTT_CACHE_DIR:-$root/build/antt-cache}"
export ANTT="${ANTT:-$root/build/cargo/release/antt}" JOBS="${JOBS:-4}" WORK="$root/build/$name"
# The guest's code calls the runtime, which calls the guest's window procedures, which call the runtime again: each
# entry from C may use 4 MB of a guest thread's stack (32 or 64 MB), not Rattle's default 128 KB.
export RATTLE_STACK_PAGES="${RATTLE_STACK_PAGES:-1024}"
# Each run of antt that writes arm64 code loads the whole program first, about 1.6 s and 1 GB, and then takes about
# 4 ms an item: 120 items a run make that step about five times faster than 24, at about 1.3 GB a run.
export RATTLE_ARM64_BATCH="${RATTLE_ARM64_BATCH:-120}"
# Each process that translates a batch of the runtime loads all of its names, at up to 7.5 GB, and antt's own limit of
# its memory works on Linux only. So as many run at once as the Mac's memory holds beside everything else: with 8 on
# a Mac of 16 GB, its window server stopped answering and macOS restarted it.
# Most take 1 to 2 GB, though. ANTT may name a command that waits for free memory before it starts antt, and then
# MIR_JOBS=4 is right for 16 GB, and three times as fast.
export MIR_JOBS="${MIR_JOBS:-$((($(sysctl -n hw.memsize) >> 30) / 12))}"
[ "$MIR_JOBS" -gt 0 ] || MIR_JOBS=1
# A build in which an item of the crate's own was skipped stops before its code is made.
export RATTLE_STOP_ON_SKIP="${RATTLE_STOP_ON_SKIP-$name::}"
core="$root/build/stage0-core"

# The kept folder has nothing of a crate's own. If a stopped build left one that has, it would answer with that old build.
if [ -d "$core" ] && [ -n "$(find "$core" -maxdepth 1 \( -name 'Crate_*' ! -name 'Crate_core*' -o -name arm64.s \) -print -quit)" ]; then
  echo "note: $core has another build's results and is made anew" >&2
  rm -rf "$core"
fi
# KEEP=1 goes on with a build that was stopped: what it has made is taken as it is.
if [ -z "${KEEP:-}" ] || [ ! -d "$WORK" ]; then
  rm -rf "$WORK"
  if [ -d "$core" ]; then cp -R "$core" "$WORK"; else mkdir -p "$WORK"; fi
fi
status=0
bash "$root/src/mast-rattle/rattle/reference/stage0/stage0.sh" --unproved "$crate/crates" "$root/build/$name.o" \
  2> "$WORK/messages" || status=$?
grep -v '^skipped [0-9]* core::' "$WORK/messages" >&2 || true
# An item of the crate's own that the front end skips is compiled as a trap: a failure, not a warning.
if grep -q "^skipped [0-9]* $name::\|^not compiled:" "$WORK/messages"; then
  echo "error: items of $name were skipped" >&2
  [ "$status" -ne 0 ] || status=1
fi

# Keeps what rests on `core` alone: all but the batches of items from its end on.
if [ ! -d "$core" ] && [ -f "$WORK/skipped" ]; then
  end=$(sed -nE '1s/^record \{failures = \[\]; count = ([0-9]+).*/\1/p' "$WORK/Crate_$name")
  [ -n "$end" ] || { echo "error: no end of core in Crate_$name" >&2; exit 1; }
  rm -rf "$core.new"
  cp -R "$WORK" "$core.new"
  cd "$core.new"
  rm -f made messages arm64.s errors calls again skipped* statics src/Step* src/Arm64Items* \
    Every src/Every.antt src/Whole.antt src/BuiltIn.antt src/Definers.antt src/Seen_*.antt \
    Ends* BuiltIn* Definers* Main* Functions* ./*_"$name"* src/*_"$name".antt pieces/"$name".*
  for mir in Mir* src/Mir*; do
    number=${mir##*Mir} number=${number%%.*}
    ((number < end)) || rm -f "$mir"
  done
  for module in src/*.antt; do
    module=$(basename "$module" .antt)
    [ "$module" = Lib ] || echo "pub mod $module"
  done > src/Lib.antt.new
  mv src/Lib.antt.new src/Lib.antt
  mv "$core.new" "$core"
fi
exit "$status"
