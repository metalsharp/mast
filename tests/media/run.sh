#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/media/run.sh [PART...]: Media Foundation and DirectShow on clips that this makes itself, without a sound: the parts of
# program.cpp, whose pictures and sounds are compared with what the clips were made of. layout.py's program compares the bridge's
# interfaces and GUIDs with the compiler's, and tests/audio/check.py measures what the sound device was given. `host/build.sh`
# comes first; MAST is the package's command, if it is another one. BITS=32 builds the programs for 32-bit Windows.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD here=$PWD/tests/media out=${OUT:-$PWD/build/tests/media${BITS:-}}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
[ "${BITS:-64}" = 32 ] && compiler=i686-w64-mingw32 || compiler=x86_64-w64-mingw32
swiftc -O -suppress-warnings "$here/clips.swift" -o "$out/clips"
"$out/clips" "$out/clip.mp4" h264
"$out/clips" "$out/hevc.mp4" hevc
python3 "$here/clips.py" "$out"
afconvert -f adts -d aac "$out/tone.wav" "$out/tone.aac"
$compiler-g++ -O1 -Wall -Wno-missing-field-initializers -Wno-unknown-pragmas -Wno-misleading-indentation -static "$here"/*.cpp -o "$out/program.exe" \
  -ld3d11 -lmfplat -lmf -lmfreadwrite -lwmcodecdspuuid -lstrmiids -lmfuuid -lole32 -loleaut32 -luuid -lgdi32 -luser32
python3 "$here/layout.py" "$out/layout.c" bridges/media/*.hpp
$compiler-gcc -O1 "$out/layout.c" -o "$out/layout.exe" -luuid -lwmcodecdspuuid -lstrmiids -Wl,--allow-multiple-definition
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD="mast.test.media$$" MAST_AUDIO=null MAST_FULL_SCREEN=window
failed=0 only=$*
cd "$out"
play() { # NAME [HZ LEVEL SECONDS]
  local name=$1 program=program.exe; shift
  [[ -z $only || " $only " = *" $name "* ]] || return 0
  echo "$name"
  [ "$name" != layout ] || program=layout.exe
  if MAST_AUDIO_FILE="$out/$name.wav" timeout 90 "$mast" run "$program" "$name" 2>&1 | tee "$out/$name.txt" && grep -q "^$name: done, 0 failed" "$out/$name.txt" && { [ $# = 0 ] || python3 "$root/tests/audio/check.py" "$out/$name.wav" "$@"; }; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
}
play layout
for part in reader hevc sound files async streams platform sources decoders converters registered; do play $part; done
for part in session grab sink engine texture play; do play $part; done
for part in graph windowless grabber custom devices; do play $part; done
play show-sound 440 0.25 2
play play-sound 440 0.25 3 30
[ "$failed" = 0 ] && echo "media: passed" || { echo "media: $failed failed"; exit 1; }
