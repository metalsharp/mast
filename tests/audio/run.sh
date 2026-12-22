#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/audio/run.sh: Windows' audio APIs on Mast's audio engine, without a sound: the engine's null device takes the
# place of the Mac's and writes what it was given to a file, which check.py measures. The Mac's own gets silence, for its
# clock and its latency. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/audio out=$PWD/build/tests/audio
rm -rf "$out" && mkdir -p "$out"
mast=$PWD/build/mast.framework/Helpers/mast
x86_64-w64-mingw32-g++ -O2 -Wall -Wno-missing-field-initializers -Wno-unknown-pragmas -static "$here/program.cpp" -o "$out/program.exe" -lole32 -ldsound -lwinmm -lxaudio2_9 -luuid
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
failed=0
cd "$out"
play() { # NAME HZ LEVEL SECONDS [PURITY]
  local name=$1; shift
  echo "$name"
  # A program that ends early says nothing of its test at the end.
  if MAST_AUDIO_FILE="$out/$name.wav" timeout 60 "$mast" run program.exe "$name" | tee "$out/$name.txt" && grep -q "^$name: done" "$out/$name.txt" && { [ $# = 0 ] || python3 "$OLDPWD/$here/check.py" "$out/$name.wav" "$@"; }; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
}
play wasapi 1000 0.25 1
play capture
play xaudio2 1000 0.25 1
play xaudio27 1000 0.25 1
play dsound 1000 0.25 1.045 35
play waveout 1000 0.25 1
play timers
play midi 440 0 0.82 -20 0.1      # what comes after is the instrument's own reverberation
play files
# The Mac's own output, given nothing but silence.
MAST_AUDIO= play device
[ "$failed" = 0 ] && echo "audio: passed" || { echo "audio: $failed failed"; exit 1; }
