#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# app/build.sh [test]: builds build/app/Mast.app, and with `test` runs the tests first. It needs Xcode's command-line tools
# and nothing else. MAST_IDENTITY names a certificate to sign with; without it the app is signed ad hoc, which is enough to run it
# here, and such an app can't update itself. MAST_FRAMEWORK is a built mast.framework to put into it. MAST_VERSION gives it another version than Info.plist's.
set -euo pipefail
cd "$(dirname "$0")"
root=$(cd .. && pwd)
out=$root/build/app
app=$out/Mast.app
jobs=${JOBS:-4}

if [ "${1:-}" = test ]; then swift test -j "$jobs"; fi
config=${CONFIG:-release}   # debug builds in seconds
swift build -c "$config" -j "$jobs" --product Mast
built=$(swift build -c "$config" --show-bin-path)/Mast

rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp "$built" "$app/Contents/MacOS/Mast"
strip -x "$app/Contents/MacOS/Mast"
cp Resources/Info.plist "$app/Contents/Info.plist"
[ -z "${MAST_VERSION:-}" ] || plutil -replace CFBundleShortVersionString -string "$MAST_VERSION" "$app/Contents/Info.plist"
languages=()
for folder in Resources/*.lproj; do
  mkdir -p "$app/Contents/Resources/$(basename "$folder")"
  # Binary, as they load quicker and with less memory.
  for file in "$folder"/*.strings; do plutil -convert binary1 -o "$app/Contents/Resources/$(basename "$folder")/$(basename "$file")" "$file"; done
  languages+=("\"$(basename "$folder" .lproj)\"")
done
plutil -replace CFBundleLocalizations -json "[$(IFS=,; echo "${languages[*]}")]" "$app/Contents/Info.plist"
cp "$root/LICENSE" "$app/Contents/Resources/LICENSE"

# The icon, drawn from assets/Mast.icon as host/build.sh does it.
if [ ! -f "$out/Mast.icns" ] || [ "$root/assets/Mast.icon/icon.json" -nt "$out/Mast.icns" ]; then
  clang -target arm64-apple-macos27.0 -fobjc-arc -Wall -Werror "$root/tools/icon.m" -o "$out/icon" -framework Foundation -framework CoreGraphics -framework ImageIO
  "$out/icon" "$root/assets/Mast.icon" "$out/icon.png"
  rm -rf "$out/Mast.iconset" && mkdir "$out/Mast.iconset"
  for size in 16 32 128 256 512; do
    sips -z $size $size "$out/icon.png" --out "$out/Mast.iconset/icon_${size}x${size}.png" > /dev/null
    sips -z $((size * 2)) $((size * 2)) "$out/icon.png" --out "$out/Mast.iconset/icon_${size}x${size}@2x.png" > /dev/null
  done
  iconutil -c icns "$out/Mast.iconset" -o "$out/Mast.icns"
  rm -rf "$out/Mast.iconset" "$out/icon" "$out/icon.png"
fi
cp "$out/Mast.icns" "$app/Contents/Resources/Mast.icns"

# With a framework, the app has all that Mast is: the framework, as it was signed, and beside it the small app that Finder opens .exe
# files with.
if [ -n "${MAST_FRAMEWORK:-}" ]; then
  mkdir "$app/Contents/Frameworks"
  cp -Rc "$MAST_FRAMEWORK" "$app/Contents/Frameworks/mast.framework"
  cp -Rc "$(dirname "$MAST_FRAMEWORK")/Mast.app" "$app/Contents/Frameworks/Mast.app"
fi

xattr -cr "$app"
codesign --force --options runtime --timestamp=none --sign "${MAST_IDENTITY:--}" "$app" 2>&1 | grep -v 'replacing existing signature' || true
codesign --verify --strict ${MAST_FRAMEWORK:+--deep} "$app"
echo "built $app"
