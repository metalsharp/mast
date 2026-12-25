#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# bridges/build.sh OUT: builds Mast's own bridges, each into a folder of OUT, unsigned. host/build.sh signs them. TARGET is what they
# run on, if it isn't what the main build does.
set -euo pipefail
cd "$(dirname "$0")/.."
out=${1:?where the bridges go}
work=build/bridges
target=${TARGET:-arm64-apple-macos27.0}
mkdir -p "$out" "$work"
# The headers of what third_party/build.sh made. The bridges open the libraries themselves, from Libraries/Bundled.
third=${MAST_THIRD_PARTY:-$PWD/build/third_party}
# Those whose types say which way each pointer goes, as 32-bit programs need it, see include/mbi.hpp.
strict="input audio net gdiplus drawing services media ddraw"
build() { # NAME LIBRARY FRAMEWORKS... : the C++ of bridges/NAME and of bridges/common
  local name=$1 library=$2; shift 2
  local objects=() f o frameworks=()
  for f in "$@"; do frameworks+=(-framework "$f"); done
  for f in bridges/common/*.cpp "bridges/$name"/*.cpp "bridges/$name"/*.mm; do
    [ -e "$f" ] || continue
    o="$work/$name-$(basename "$f").o"
    if [ ! -e "$o" ] || [ -n "$(find include bridges/common "bridges/$name" $([[ $name != media ]] || echo bridges/audio) -newer "$o" \( -name '*.h*' -o -path "$f" -o -name format.cpp \) | head -1)" ]; then
      clang++ -target "$target" -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Werror -fvisibility=hidden -isystem "$third/native/include" $([[ " $strict " != *" $name "* ]] || echo -DMBI_STRICT) $([[ $f != *.mm ]] || echo -fobjc-arc) -c "$f" -o "$o"
    fi
    objects+=("$o")
  done
  mkdir -p "$out/$name"
  clang++ -target "$target" -dynamiclib -Wl,-no_deduplicate "${objects[@]}" "${frameworks[@]}" -o "$out/$name/$library"
  cp "bridges/$name/bridge.conf" LICENSE "$out/$name/"
}
build audio libmast-audio.dylib CoreAudio AudioToolbox CoreFoundation CoreMIDI
build input libmast-input.dylib Foundation GameController CoreHaptics IOKit Metal CoreFoundation
build net libmast-net.dylib Foundation Network Security CFNetwork
build gdiplus libmast-gdiplus.dylib CoreFoundation CoreGraphics CoreText ImageIO
build drawing libmast-drawing.dylib CoreFoundation CoreGraphics CoreText ImageIO Metal QuartzCore Foundation
build services libmast-services.dylib Foundation CoreFoundation AudioToolbox CoreAudio
build media libmast-media.dylib CoreFoundation
build ddraw libmast-ddraw.dylib Metal QuartzCore Foundation
