#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/audio/run.sh [PART...]: Windows' audio APIs on Mast's audio engine, without a sound: the engine's null device takes the
# place of the Mac's and writes what it was given to a file, which check.py measures. The Mac's own gets silence, for its
# clock and its latency. `host/build.sh` comes first; MAST is the package's command, if it is another one. BITS=32 builds
# the program for 32-bit Windows.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/audio out=${OUT:-$PWD/build/tests/audio${BITS:-}}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
[ "${BITS:-64}" = 32 ] && compiler=i686-w64-mingw32-g++ || compiler=x86_64-w64-mingw32-g++
$compiler -O2 -Wall -Wno-missing-field-initializers -Wno-unknown-pragmas -static "$here/program.cpp" -o "$out/program.exe" -lole32 -ldsound -lwinmm -lxaudio2_9 -luuid
$compiler -O2 -Wall -Wno-missing-field-initializers -Wno-unknown-pragmas -static "$here/older.cpp" -o "$out/older.exe" -lole32 -ldsound -lwinmm -luuid
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD="mast.test.audio$$" MAST_AUDIO=null
failed=0 only=$* program=program.exe
cd "$out"
play() { # NAME HZ LEVEL SECONDS [PURITY], or NAME effect
  local name=$1; shift
  [[ -z $only || " $only " = *" $name "* ]] || return 0
  echo "$name"
  # A program that ends early says nothing of its test at the end.
  local test=check.py
  [ "${1:-}" != effect ] || { test=effects.py; set -- "$name"; }
  if MAST_AUDIO_FILE="$out/$name.wav" timeout 60 "$mast" run "$program" "$name" | tee "$out/$name.txt" && grep -q "^$name: done" "$out/$name.txt" && { [ $# = 0 ] || python3 "$OLDPWD/$here/$test" "$out/$name.wav" "$@"; }; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
}
play wasapi 1000 0.25 1
play spatial 440 0.25 1
play late effect
play capture
play xaudio2 1000 0.25 1
play xaudio27 1000 0.25 1
play dsound 1000 0.25 1.045 35
play waveout 1000 0.25 1
play resets
play timers
play unconverted 1000 0.25 1
# A device of 96000 Hz, as a Mac's own can be set to, and one with six channels.
for device in null:96000 null:44100:6; do
  export MAST_AUDIO=$device
  play wasapi 1000 0.25 1
  play spatial 440 0.25 1
  play xaudio2 1000 0.25 1
  play xaudio27 1000 0.25 1
  play dsound 1000 0.25 1.045 35
  play unconverted 1000 0.25 1
done
export MAST_AUDIO=null
play midi 440 0 0.82 -20 0.1      # what comes after is the instrument's own reverberation
play files
play effects 1000 0.25 0.5
play more
program=older.exe
play xaudio20 1000 0.25 1
play xaudio23 1000 0.25 1
play xaudio26 1000 0.25 1
play setfx
for effect in gargle chorus flanger echo distortion compressor equalizer room waves; do play $effect effect; done
play stream
play recorder
play mci
# MIDI input hears a source that this makes for it, and no other.
if [[ -z $only || " $only " = *" midiin "* ]]; then
  clang -Wall "$OLDPWD/$here/source.c" -framework CoreMIDI -framework CoreFoundation -o source
  ./source "mast.test.midi$$" > source.txt &
  source=$!
  for ((i = 0; i < 100; i++)); do ! grep -q there source.txt || break; sleep 0.05; done
  MAST_MIDI="mast.test.midi$$" play midiin
  touch bye
  wait $source || true
fi
program=program.exe
# The Mac's own output, given nothing but silence.
MAST_AUDIO= play device
[ "$failed" = 0 ] && echo "audio: passed" || { echo "audio: $failed failed"; exit 1; }
