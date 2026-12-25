#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# third_party/bundle.sh BUILT VERSION: puts what third_party's scripts built in BUILT (build/third_party) into a framework's
# version folder. host/build.sh signs it.
#   Libraries/Bundled                 the Mac's libraries that BUILT/bundle.txt lists, with GStreamer's plugins in gstreamer-1.0;
#                                     each finds the others beside itself
#   Resources/Fonts                   the fonts, see host/fonts.h
#   Resources/system/Windows          SDL2.dll and SDL3.dll for programs that come without, and Mono with .NET's libraries
set -euo pipefail
built=$1 version=$2
[ -f "$built/bundle.txt" ] || { echo "third_party/bundle.sh: $built/native isn't built; run third_party/build.sh" >&2; exit 1; }
bundled=$version/Libraries/Bundled system=$version/Resources/system/Windows
mkdir -p "$bundled/gstreamer-1.0" "$version/Resources/Fonts" "$system/System32" "$system/SysWOW64"
while IFS= read -r file; do
  case $file in lib/gstreamer-1.0/*) to=$bundled/gstreamer-1.0 ;; *) to=$bundled ;; esac
  # -c clones the file, which takes no room of its own where the disk can.
  cp -cL "$built/native/$file" "$to/$(basename "$file")"
done < "$built/bundle.txt"
cp -c "$built"/fonts/*.ttf "$version/Resources/Fonts/"
cp -c "$built"/windows/x86_64/SDL[23].dll "$system/System32/"
cp -c "$built"/windows/i686/SDL[23].dll "$system/SysWOW64/"
mono=$(ls -dt "$built"/mono/wine-mono-[0-9]*/ 2>/dev/null | head -1)
[ -n "$mono" ] || { echo "third_party/bundle.sh: no Mono in $built/mono; run third_party/wine-mono/build.sh" >&2; exit 1; }
# The licence texts are third_party/licences.sh's.
mkdir -p "$system/Mono" && cp -cR "$mono" "$system/Mono/"
