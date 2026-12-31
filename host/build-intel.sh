#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# host/build-intel.sh [OUT]: the second build of Mast, for macOS 15 and later: x86-64 throughout, under Rosetta 2 on a Mac with Apple
# silicon, with the program's code run as it is. docs/rosetta.md says what it has and what it hasn't. OUT is where the package
# goes, build/intel/mast.framework if it isn't said.
#
# rustc compiles the runtime here, as tools/quick.py does for tests: Rattle has no compiler for this processor on a Mac yet.
# INPUTS is a build/ folder with third_party and blood, which this reads and leaves as they are. No certificate is needed, see `sign`.
# The libraries of others are those that third_party/build.sh made for this target in build/intel/third_party; with the main build's,
# which do as well for a first try, the package has no Libraries/Bundled. The engines are those of tools/engines-intel.sh.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
inputs=${INPUTS:-$root/build}
work=$root/build/intel
framework=${1:-$work/mast.framework}
version=$framework/Versions/A
app=$version/Helpers/mast-host.app
third=$work/third_party; [ -f "$third/bundle.txt" ] || third=$inputs/third_party
third=${MAST_THIRD_PARTY:-$third}
target=x86_64-apple-macos15.0
compile() { clang -target $target -Wunguarded-availability ${MAST_VERSION:+"-DMAST_VERSION_TEXT=\"$MAST_VERSION\""} "$@"; }

# What has to be there, all of it asked for before anything is built.
missing=0
need() { echo "host/build-intel.sh needs $*" >&2; missing=1; }
blood=${BLOOD:-$(ls -d "$inputs"/blood/*/blood 2>/dev/null | tail -1 || true)}
xcrun -f clang > /dev/null 2>&1 || need "Xcode's command-line tools: xcode-select --install"
arch -x86_64 /usr/bin/true 2> /dev/null || need "Rosetta 2, to run what it builds: softwareupdate --install-rosetta"
command -v python3 > /dev/null || need "python3, which comes with the command-line tools"
rustc --print target-libdir --target x86_64-apple-darwin 2> /dev/null | { read -r at && [ -d "$at" ]; } || need "Rust with this processor's library: rustup target add x86_64-apple-darwin"
[ -x "$blood" ] || need "Blood, for readers/: tools/blood.sh"
[ -f "$third/bundle.txt" ] || need "the libraries of others, in $third: TARGET=$target third_party/build.sh"
[ -d "$third/mono" ] || [ ! -d "$inputs/third_party/mono" ] || ln -s "$inputs/third_party/mono" "$third/mono" # which is for Windows
[ -d "$third/mono" ] || need "Mono, in $third/mono: third_party/wine-mono/build.sh"
[ $missing = 0 ] || exit 1

# A copy of the sources, with the changes of tools/intel.py.
tree=$work/tree
mkdir -p "$tree/build/host"
for part in api-layer app assets bridges cpu docs host include readers resources runtime signatures third_party tools; do
  [ ! -e "$root/$part" ] || rsync -a --delete --exclude .blood "$root/$part" "$tree/"
done
cp LICENSE *.md "$tree/"
python3 -B "$tree/tools/intel.py" sources "$tree"
python3 -B "$tree/tools/text-tables.py" "$tree/build/text.s"
python3 -B "$tree/tools/intel.py" signatures "$tree" "$(xcrun -f clang)" > /dev/null

# The runtime, unless nothing of it changed.
now=$(cat "$tree"/runtime/src/*.rt "$tree/runtime/imports" "$tree/runtime/exports" tools/quick.py | shasum -a 256)
if [ ! -e "$work/runtime.o" ] || [ "$now" != "$(cat "$work/runtime.made" 2>/dev/null)" ]; then
  rm -f "$work/runtime.made"
  QUICK_TARGET=$target python3 tools/quick.py runtime "$tree" "$work" "$work/runtime.o"
  echo "$now" > "$work/runtime.made"
fi

# The readers in Blood: a library of their own, as Blood makes archives for arm64 only.
readers=$tree/build/readers
mkdir -p "$readers"
if [ ! -e "$readers/libreaders.dylib" ] || [ -n "$(find readers -newer "$readers/libreaders.dylib" -name '*.blood' | head -1)" ]; then
  mkdir -p "$work/home"
  (cd "$tree/readers" && HOME=$work/home "$blood" build readers --release --lto full --emit cdylib --target $target --emit-header "$readers/readers.h" -o "$readers/libreaders.dylib")
fi

cd "$tree"
objects=build/host
rm -rf "$objects" "$framework"
mkdir -p "$objects" "$app/Contents/MacOS" "$version"/{Libraries,Headers,Resources,Helpers,Bridges}
for part in dispatch native; do compile -I . -x assembler-with-cpp -c "host/intel/$part.s" -o "$objects/$part.o"; done
compile -I . -x assembler-with-cpp -c build/thunks.s -o "$objects/thunks.o"
compile -c build/text.s -o "$objects/text.o"
for part in host signals; do compile -Wall -Werror -O2 -I . -c "host/intel/$part.c" -o "$objects/intel-$part.o"; done
for part in ui input tray voice web dock panel quit bundles addons launchers locale print bridge-ui remote frame; do
  compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c "host/$part.m" -o "$objects/$part.o"
done
for part in draw priority secure signer translations tls changes readers sockets confine folders share lock home linux linux-half tape events logs bridge bridge-narrow bridge-structures calls leftovers; do
  compile -Wall -Werror -Wno-deprecated-declarations -O2 -I . -I "$third/native/include" -c "host/$part.c" -o "$objects/$part.o"
done

sed -nE 's/^[a-z].*[ *](mast_[a-z_]+)\(.*/_\1/p' include/mast.h | sort -u > "$objects/visible"
printf '_mast_host_main\n_mast_command\n' >> "$objects/visible"
cp "$readers/libreaders.dylib" "$version/Libraries/"
compile -dynamiclib -o "$version/Libraries/libmast.dylib" "$objects"/*.o "$work/runtime.o" "$version/Libraries/libreaders.dylib" \
  -install_name @rpath/libmast.dylib -Wl,-exported_symbols_list,"$objects/visible" -Wl,-dead_strip -Wl,-rpath,@loader_path \
  -framework Security -framework CoreFoundation -framework CoreGraphics -framework AppKit -framework QuartzCore \
  -framework CoreText -framework ImageIO -framework UniformTypeIdentifiers -framework CoreServices -framework Metal \
  -framework IOKit -framework IOSurface -framework Carbon -framework SystemConfiguration -lcups -lcompression
compile -dynamiclib -x c /dev/null -o "$version/mast" -install_name @rpath/mast.framework/Versions/A/mast \
  -Wl,-reexport_library,"$version/Libraries/libmast.dylib" -Wl,-rpath,@loader_path/Libraries
# The segment __GUEST has all that programs may have below 8 GB, and the program itself is at 8 GB: only one that doesn't move can say so.
compile -o "$app/Contents/MacOS/mast-host" host/intel/main.s "$version/Libraries/libmast.dylib" \
  -Wl,-no_pie -Wl,-pagezero_size,0x1000 -Wl,-image_base,0x200000000 -Wl,-segaddr,__GUEST,0x10000 -Wl,-segprot,__GUEST,-,- \
  -Wl,-rpath,@executable_path/../../../../Libraries 2> >(grep -v 'no_pie is deprecated' >&2)
printf '.text\n.globl _main\n_main: jmp _mast_command\n' > "$objects/mast.s"
compile -o "$version/Helpers/mast" "$objects/mast.s" "$version/Libraries/libmast.dylib" -Wl,-rpath,@executable_path/../Libraries
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -I include -DMAST_APP_STUB host/app.m -o "$version/Helpers/mast-stub" \
  -framework AppKit -framework UniformTypeIdentifiers

# Mast's own bridges, and the engines.
TARGET=$target MAST_THIRD_PARTY=$third bash bridges/build.sh "$version/Bridges"
[ ! -d "$work/bridges" ] || cp -R "$work/bridges/." "$version/Bridges/"

# The fonts, SDL for Windows, Mono and the Mac's libraries.
bash third_party/bundle.sh "$third" "$version"
if [ "$(lipo -archs "$version/Libraries/Bundled/libSDL3.0.dylib")" != x86_64 ]; then
  echo "host/build-intel.sh: without SDL, GnuTLS, FFmpeg and GStreamer, which $third has for arm64 only: TARGET=$target third_party/build.sh"
  rm -rf "$version/Libraries/Bundled"
fi

# The licences of others, which whoever gets the package has to get too.
if [ -d "$root/build/licences" ] || { [ -e "$root/src/mast-rattle/LICENSE" ] && [ -d "$root/src/wine-mono" ]; }; then bash "$root/third_party/licences.sh" "$version/Resources/Licenses"
else echo "host/build-intel.sh: without Resources/Licenses, as src/mast-rattle or src/wine-mono isn't there: for tests only, not to be given to others"; fi

cp include/mast.h include/mbi.h include/mbi.hpp "$version/Headers/"
cp resources/Info.plist resources/features resources/games.conf LICENSE "$version/Resources/"
[ -z "${MAST_VERSION:-}" ] || plutil -replace CFBundleShortVersionString -string "$MAST_VERSION" "$version/Resources/Info.plist"
plutil -replace LSMinimumSystemVersion -string 15.0 "$version/Resources/Info.plist"
python3 -B tools/hive.py resources/registry.txt build/resources/system.hive
python3 -B tools/hive.py resources/zones.txt build/resources/zones.hive
cp -R build/resources/system build/resources/system.hive build/resources/zones.hive build/resources/signatures.db "$version/Resources/"
rm -rf "$version/Resources/system/Windows/SysArm64"
cp -R resources/files/. "$version/Resources/system/"
grep -v '^#' resources/folders | while IFS= read -r folder; do mkdir -p "$version/Resources/system/$folder"; done
# Mast's icon, as host/build.sh makes it.
if [ ! -e "$work/Mast.icns" ] || [ assets/Mast.icon -nt "$work/Mast.icns" ]; then
  compile -fobjc-arc -Wall -Werror tools/icon.m -o "$work/icon" -framework Foundation -framework CoreGraphics -framework ImageIO
  "$work/icon" assets/Mast.icon "$work/mast-icon.png"
  rm -rf "$work/Mast.iconset" && mkdir "$work/Mast.iconset"
  for size in 16 32 128 256 512; do
    sips -z $size $size "$work/mast-icon.png" --out "$work/Mast.iconset/icon_${size}x${size}.png" > /dev/null
    sips -z $((size * 2)) $((size * 2)) "$work/mast-icon.png" --out "$work/Mast.iconset/icon_${size}x${size}@2x.png" > /dev/null
  done
  iconutil -c icns "$work/Mast.iconset" -o "$work/Mast.icns"
fi
cp "$work/Mast.icns" "$version/Resources/Mast.icns"
mkdir -p "$app/Contents/Resources" && cp "$work/Mast.icns" "$app/Contents/Resources/Mast.icns"
ln -s A "$framework/Versions/Current"
for name in mast Headers Libraries Helpers Resources Bridges; do ln -s "Versions/Current/$name" "$framework/$name"; done

# Everything gets an ad-hoc signature, which needs no certificate, no entitlement and nothing of the Keychain: under Rosetta memory that
# is made into code needs no right of its own. MAST_SIGN_RELEASE names a certificate for a release, and MAST_VERSION its number.
# Apple notarizes only what has the hardened runtime, and that asks for the rights in host/intel/release.entitlements. They need no profile.
# One of them is that libraries aren't validated: without it macOS doesn't run code from pages of a file without a signature, and a
# Windows program's image is such pages, as the processes of a session share it (runtime/src/pe.rt, `sharable`).
cp host/Info.plist "$app/Contents/Info.plist"
plutil -replace LSMinimumSystemVersion -string 15.0 "$app/Contents/Info.plist"
xattr -cr "$framework"
hardened=() rights=()
[ -z "${MAST_SIGN_RELEASE:-}" ] || { hardened=(--options runtime) rights=(--entitlements "$tree/host/intel/release.entitlements"); }
sign() { codesign --force ${hardened[@]+"${hardened[@]}"} --timestamp=none --sign "${MAST_SIGN_RELEASE:--}" "$@" 2>&1 | sed '/: replacing existing signature$/d' >&2; }
# Apple's Metal Shader Converter keeps Apple's signature: its licence allows no change.
find "$version/Libraries" "$version/Bridges" -name '*.dylib' ! -name libmetalirconverter.dylib -type f | while IFS= read -r library; do sign "$library"; done
sign ${rights[@]+"${rights[@]}"} "$app"
game=$version/Helpers/mast-host-game.app
cp -R "$app" "$game"
plutil -replace LSApplicationCategoryType -string public.app-category.games "$game/Contents/Info.plist"
plutil -replace LSSupportsGameMode -bool true "$game/Contents/Info.plist"
sign ${rights[@]+"${rights[@]}"} "$game"
# The two for a graphics runtime that a person added, as host/build.sh has them.
[ -z "${MAST_SIGN_RELEASE:-}" ] || rights=(--entitlements "$tree/host/intel/release-own.entitlements")
for one in mast-host mast-host-game; do
  own=$version/Helpers/${one/mast-host/mast-host-own}.app
  cp -R "$version/Helpers/$one.app" "$own"
  plutil -replace CFBundleIdentifier -string "$(plutil -extract CFBundleIdentifier raw "$own/Contents/Info.plist").own" "$own/Contents/Info.plist"
  sign ${rights[@]+"${rights[@]}"} "$own"
done
sign --identifier framework.mast.command "$version/Helpers/mast"
sign --identifier framework.mast.stub "$version/Helpers/mast-stub"
sign "$framework"

# Mast.app, beside the framework. A release's opens Windows programs from Finder, as the main build's does. One for tests doesn't tell the
# Mac so, which is the main build's to say on a Mac that has both.
mastapp=$(dirname "$framework")/Mast.app
rm -rf "$mastapp"
mkdir -p "$mastapp/Contents/MacOS" "$mastapp/Contents/Resources"
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -I include host/app.m -o "$mastapp/Contents/MacOS/Mast" -framework AppKit -framework UniformTypeIdentifiers
cp "$work/Mast.icns" "$mastapp/Contents/Resources/Mast.icns"
cp host/MastApp.plist "$mastapp/Contents/Info.plist"
[ -z "${MAST_VERSION:-}" ] || plutil -replace CFBundleShortVersionString -string "$MAST_VERSION" "$mastapp/Contents/Info.plist"
plutil -replace LSMinimumSystemVersion -string 15.0 "$mastapp/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string framework.mast.intel.app "$mastapp/Contents/Info.plist"
[ -n "${MAST_SIGN_RELEASE:-}" ] || for key in CFBundleDocumentTypes UTImportedTypeDeclarations; do plutil -remove $key "$mastapp/Contents/Info.plist"; done
xattr -cr "$mastapp"
sign "$mastapp"
echo "$framework"
