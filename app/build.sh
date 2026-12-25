#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# app/build.sh [test]: builds build/app/Mast.app, and with `test` runs the tests first. It needs Xcode's command-line tools
# and nothing else.
#   MAST_BUILD      arm64, for macOS 27 on Apple silicon, or x86_64, for Rosetta 2 on macOS 15 and later, which goes to
#                   build/intel/app/Mast.app. Without it, the kind that MAST_FRAMEWORK is, or else arm64.
#   MAST_FRAMEWORK  a built mast.framework to put into the app, with the small Mast.app beside it.
#   MAST_IDENTITY   a certificate to sign with. Without it the app is signed ad hoc, which is enough to run it here; such an app
#                   has no way to update itself.
#   MAST_VERSION    another version than Info.plist's.
#   CONFIG=debug    builds in seconds. JOBS=2 leaves room for others.
set -euo pipefail
cd "$(dirname "$0")"
root=$(cd .. && pwd)
jobs=${JOBS:-4}
config=${CONFIG:-release}

framework_kind=
if [ -n "${MAST_FRAMEWORK:-}" ]; then framework_kind=$(lipo -archs "$MAST_FRAMEWORK/Versions/A/Libraries/libmast.dylib" | tr -d ' '); fi
export MAST_BUILD=${MAST_BUILD:-${framework_kind:-arm64}}
case $MAST_BUILD in
  arm64) out=$root/build/app lowest=27.0 options=() ;;
  x86_64) out=$root/build/intel/app lowest=15.0 options=(--triple x86_64-apple-macosx15.0 --scratch-path .build/x86_64) ;;
  *) echo "MAST_BUILD is arm64 or x86_64, not $MAST_BUILD" >&2; exit 2 ;;
esac
if [ -n "$framework_kind" ] && [ "$framework_kind" != "$MAST_BUILD" ]; then
  echo "MAST_FRAMEWORK is for $framework_kind and the app for $MAST_BUILD" >&2; exit 2
fi
app=$out/Mast.app
mkdir -p "$out"

# The tests run on the Mac that builds, so they are always those of the main build.
if [ "${1:-}" = test ]; then MAST_BUILD=arm64 swift test -j "$jobs"; fi
swift build -c "$config" -j "$jobs" ${options[@]+"${options[@]}"} --product Mast
built=$(swift build -c "$config" ${options[@]+"${options[@]}"} --show-bin-path)/Mast

rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp "$built" "$app/Contents/MacOS/Mast"
strip -x "$app/Contents/MacOS/Mast"
cp Resources/Info.plist "$app/Contents/Info.plist"
# What an update has to be for, see Updater.swift.
plutil -replace MastBuild -string "$MAST_BUILD" "$app/Contents/Info.plist"
plutil -replace LSMinimumSystemVersion -string "$lowest" "$app/Contents/Info.plist"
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
[ "$(lipo -archs "$app/Contents/MacOS/Mast")" = "$MAST_BUILD" ]
echo "built $app ($MAST_BUILD, macOS $lowest and later)"
