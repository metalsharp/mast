#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# host/build.sh: puts build/mast.framework together from what the other parts built, and signs it.
#
# 4 KB pages and x86's memory ordering need the entitlement com.apple.developer.cross-architecture-support, which
# only a provisioning profile gives. MAST_IDENTITY names the certificate and MAST_PROFILE the profile's file.
# mast-host takes the identifier that the profile is for.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
: "${MAST_IDENTITY:?the signing certificate}" "${MAST_PROFILE:?the provisioning profile}"
framework=build/mast.framework
version=$framework/Versions/A
app=$version/Helpers/mast-host.app
# What third_party/build.sh made: GnuTLS, SDL, FFmpeg and the others, see third_party_licensing.md.
third=${MAST_THIRD_PARTY:-$root/build/third_party}
# MAST_VERSION is a release's number, for `mast version` and the framework's Info.plist.
compile() { clang -target arm64-apple-macos27.0 ${MAST_VERSION:+"-DMAST_VERSION_TEXT=\"$MAST_VERSION\""} "$@"; }

rm -rf build/host "$framework"
mkdir -p build/host "$app/Contents/MacOS" "$version"/{Libraries,Headers,Resources,Helpers}
for part in dispatch arm ec ec-quick ec-reads ec-heap ec-crt shims entry threads launch keychain native narrow; do compile -I . -x assembler-with-cpp -c "host/$part.s" -o "build/host/$part.o"; done
# A quick function for x86-64 code alone makes ARM64EC programs slower: they would cross over for what the runtime does sooner. Those left out call
# the program back or are about x86-64's own registers.
left=$(comm -23 <(sed -n 's/^    { "\([^"]*\)".*/\1/p' build/quick.h | grep -vxE 'KiUserExceptionDispatcher|RtlCaptureContext|(qsort|bsearch)(_s)?' | sort) <(nm build/host/ec-*.o | sed -n 's/.* _mast_ecq_//p' | sort))
[ -z "$left" ] || { echo "quick in signatures/guest.s but not in host/ec-*.s:" $left >&2; exit 1; }
compile -I . -x assembler-with-cpp -c build/thunks.s -o build/host/thunks.o
# The readers in Blood: a library with nothing to be seen from outside.
bash readers/build.sh
compile -c cpu/host.s -o build/host/cpu-host.o
compile -c build/tables.s -o build/host/tables.o
compile -c build/text.s -o build/host/text.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c host/ui.m -o build/host/ui.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -I . -c host/input.m -o build/host/input.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -c host/tray.m -o build/host/tray.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -c host/voice.m -o build/host/voice.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c host/web.m -o build/host/web.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -c host/dock.m -o build/host/dock.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -c host/panel.m -o build/host/panel.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c host/quit.m -o build/host/quit.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -I . -c host/bundles.m -o build/host/bundles.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -I . -c host/addons.m -o build/host/addons.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c host/launchers.m -o build/host/launchers.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -c host/locale.m -o build/host/locale.o
compile -Wall -Werror -O2 -I . -c host/draw.c -o build/host/draw.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -c host/print.m -o build/host/print.o
compile -Wall -Werror -O2 -c host/priority.c -o build/host/priority.o
compile -Wall -Werror -Wno-deprecated-declarations -O2 -c host/secure.c -o build/host/secure.o
compile -Wall -Werror -O2 -c host/signer.c -o build/host/signer.o
compile -Wall -Werror -O2 -c host/translations.c -o build/host/translations.o
compile -Wall -Werror -O2 -I "$third/native/include" -c host/tls.c -o build/host/tls.o
compile -Wall -Werror -O2 -c host/changes.c -o build/host/changes.o
compile -Wall -Werror -O2 -I . -c host/readers.c -o build/host/readers.o
compile -Wall -Werror -Wno-deprecated-declarations -O2 -c host/sockets.c -o build/host/sockets.o
compile -Wall -Werror -Wno-deprecated-declarations -O2 -c host/confine.c -o build/host/confine.o
compile -Wall -Werror -O2 -I . -c host/folders.c -o build/host/folders.o
compile -Wall -Werror -O2 -c host/share.c -o build/host/share.o
compile -Wall -Werror -O2 -I . -c host/lock.c -o build/host/lock.o
compile -Wall -Werror -Wno-deprecated-declarations -O2 -I . -c host/tape.c -o build/host/tape.o
compile -Wall -Werror -O2 -I . -c host/events.c -o build/host/events.o
compile -Wall -Werror -O2 -I . -c host/logs.c -o build/host/logs.o
compile -Wall -Werror -O2 -c host/leftovers.c -o build/host/leftovers.o
compile -Wall -Werror -O2 -c host/home.c -o build/host/home.o
compile -Wall -Werror -O2 -c host/linux.c -o build/host/linux.o
compile -Wall -Werror -O2 -c host/linux-half.c -o build/host/linux-half.o
compile -Wall -Werror -O2 -I . -c host/arm.c -o build/host/arm-signals.o
compile -Wall -Werror -O2 -I . -c host/ec.c -o build/host/ec-signals.o
compile -Wall -Werror -O2 -I . -c host/bridge.c -o build/host/bridge.o
compile -Wall -Werror -O2 -I . -c host/bridge-narrow.c -o build/host/bridge-narrow.o
compile -Wall -Werror -O2 -I . -c host/bridge-structures.c -o build/host/bridge-structures.o
compile -Wall -Werror -O2 -I . -c host/calls.c -o build/host/calls.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c host/bridge-ui.m -o build/host/bridge-ui.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c host/remote.m -o build/host/remote.o
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -Wno-deprecated-declarations -I . -c host/frame.m -o build/host/frame.o

# All code of Mast's own is in this library. Only what include/mast.h has and the two programs need can be seen.
sed -nE 's/^[a-z].*[ *](mast_[a-z_]+)\(.*/_\1/p' include/mast.h | sort -u > build/host/visible
printf '_mast_host_main\n_mast_command\n' >> build/host/visible
# And what libmast-linux.dylib uses of the translator, see linux/windows/half.c.
printf '_x86_%s\n' collect forget forms host_forked host_lock host_unlock opcodes plain processors rights run wants_collect >> build/host/visible
compile -dynamiclib -o "$version/Libraries/libmast.dylib" build/host/*.o build/runtime.o build/cpu.o build/readers/libreaders.a \
  -install_name @rpath/libmast.dylib -Wl,-exported_symbols_list,build/host/visible -Wl,-dead_strip \
  -framework Security -framework CoreFoundation -framework CoreGraphics -framework AppKit -framework QuartzCore \
  -framework CoreText -framework ImageIO -framework UniformTypeIdentifiers -framework CoreServices -framework Metal \
  -framework IOKit -framework IOSurface -framework Carbon -framework SystemConfiguration -lcups -lcompression
compile -dynamiclib -x c /dev/null -o "$version/mast" -install_name @rpath/mast.framework/Versions/A/mast \
  -Wl,-reexport_library,"$version/Libraries/libmast.dylib" -Wl,-rpath,@loader_path/Libraries
# The kernel sets the __GUEST segment aside before anything else gets memory, so that programs find their usual
# place at 5 GB free, see docs/platform-facts.md. The part up to 0x110000000 is left to them too, for programs at 4 GB.
compile -o "$app/Contents/MacOS/mast-host" host/guest-space.s "$version/Libraries/libmast.dylib" \
  -Wl,-segaddr,__GUEST,0x12a000000 -Wl,-segprot,__GUEST,-,- -Wl,-rpath,@executable_path/../../../../Libraries
python3 tools/move_program.py "$app/Contents/MacOS/mast-host" 0x10000000
compile -o "$version/Helpers/mast" host/mast.s "$version/Libraries/libmast.dylib" -Wl,-rpath,@executable_path/../Libraries
# Each app in ~/Applications/Mast is a copy of this, see host/bundles.m. It loads the framework that its Info.plist names.
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -I include -DMAST_APP_STUB host/app.m -o "$version/Helpers/mast-stub" \
  -framework AppKit -framework UniformTypeIdentifiers

# Mast's own bridges. Those of others, such as Mullion, are built in their own repositories; MAST_MORE_BRIDGES names a
# folder that has a folder for each, as this one has.
bash bridges/build.sh "$version/Bridges"
[ -z "${MAST_MORE_BRIDGES:-}" ] || cp -R "$MAST_MORE_BRIDGES"/. "$version/Bridges/"

bash third_party/bundle.sh "$third" "$version"

cp include/mast.h include/mbi.h include/mbi.hpp "$version/Headers/"
cp resources/Info.plist resources/features resources/games.conf LICENSE "$version/Resources/"
# The Steam bridge, a Windows program that the app runs beside Steam and around a game for Linux, see docs/steam-bridge.md.
sh tools/steambridge/build.sh build/host
cp build/host/steambridge.exe "$version/Resources/"
[ -z "${MAST_VERSION:-}" ] || plutil -replace CFBundleShortVersionString -string "$MAST_VERSION" "$version/Resources/Info.plist"
bash third_party/licences.sh "$version/Resources/Licenses"
python3 tools/hive.py resources/registry.txt build/resources/system.hive
python3 tools/hive.py resources/zones.txt build/resources/zones.hive
cp -R build/resources/system build/resources/system.hive build/resources/zones.hive build/resources/signatures.db "$version/Resources/"
cp -R resources/files/. "$version/Resources/system/"
grep -v '^#' resources/folders | while IFS= read -r folder; do mkdir -p "$version/Resources/system/$folder"; done
# Mast's icon, drawn from assets/Mast.icon (an Icon Composer document) by tools/icon.m: Mast.app's, and the one a
# program without an icon of its own shows, see UI_IDENTITY in host/ui.m.
compile -fobjc-arc -Wall -Werror tools/icon.m -o build/host/icon -framework Foundation -framework CoreGraphics -framework ImageIO
build/host/icon assets/Mast.icon build/host/mast-icon.png
rm -rf build/host/Mast.iconset && mkdir build/host/Mast.iconset
for size in 16 32 128 256 512; do
  sips -z $size $size build/host/mast-icon.png --out "build/host/Mast.iconset/icon_${size}x${size}.png" > /dev/null
  sips -z $((size * 2)) $((size * 2)) build/host/mast-icon.png --out "build/host/Mast.iconset/icon_${size}x${size}@2x.png" > /dev/null
done
iconutil -c icns build/host/Mast.iconset -o "$version/Resources/Mast.icns"
# mast-host.app's own, which the Dock shows from the start, before a program's is known.
mkdir -p "$app/Contents/Resources" && cp "$version/Resources/Mast.icns" "$app/Contents/Resources/Mast.icns"
ln -s A "$framework/Versions/Current"
for name in mast Headers Libraries Helpers Resources Bridges; do ln -s "Versions/Current/$name" "$framework/$name"; done

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
security cms -D -i "$MAST_PROFILE" -o "$work/profile.plist" 2>/dev/null
plutil -extract Entitlements xml1 -o "$work/entitlements.plist" "$work/profile.plist"
plutil -remove keychain-access-groups "$work/entitlements.plist"
plutil -insert 'com\.apple\.security\.cs\.allow-jit' -bool true "$work/entitlements.plist"
# Programs that record: the Mac asks the person at the first use.
plutil -insert 'com\.apple\.security\.device\.audio-input' -bool true "$work/entitlements.plist"
identifier=$(plutil -extract 'com\.apple\.application-identifier' raw -o - "$work/entitlements.plist")
cp host/Info.plist "$app/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string "${identifier#*.}" "$app/Contents/Info.plist"
cp "$MAST_PROFILE" "$app/Contents/embedded.provisionprofile"
xattr -cr "$framework"
sign() { codesign --force --options runtime --timestamp=none --sign "$MAST_IDENTITY" "$@" 2>&1 | sed '/: replacing existing signature$/d' >&2; }
sign "$version/Libraries/libmast.dylib"
for library in "$version"/Libraries/Bundled/*.dylib "$version"/Libraries/Bundled/gstreamer-1.0/*.dylib; do sign "$library"; done
# Apple's Metal Shader Converter keeps Apple's signature: its licence allows no change.
for library in "$version"/Bridges/*/*.dylib; do case $library in */libmetalirconverter.dylib) ;; *) sign "$library" ;; esac; done
sign --entitlements "$work/entitlements.plist" "$app"
# The same again for games: Game Mode is for the process that owns the window, by what its own app says of itself.
game=$version/Helpers/mast-host-game.app
cp -R "$app" "$game"
plutil -replace LSApplicationCategoryType -string public.app-category.games "$game/Contents/Info.plist"
plutil -replace LSSupportsGameMode -bool true "$game/Contents/Info.plist"
sign --entitlements "$work/entitlements.plist" "$game"
# And both for ARM64 programs, whose code runs as it is: memory that the program itself makes code of has no signature. What
# runs x86 programs doesn't get this right, since the translator does without it.
plutil -insert 'com\.apple\.security\.cs\.allow-unsigned-executable-memory' -bool true "$work/entitlements.plist"
for one in mast-host mast-host-game; do
  cp -R "$version/Helpers/$one.app" "$version/Helpers/${one/mast-host/mast-host-arm}.app"
  sign --entitlements "$work/entitlements.plist" "$version/Helpers/${one/mast-host/mast-host-arm}.app"
done
# And both for a graphics runtime that a person added in the app: code for the Mac that somebody else signed, or nobody. Only these two
# load it, for the programs that it was chosen for, see OWN_CODE in runtime/src/launch.rt. macOS knows them as a program of its own:
# they have another identifier and none of Mast's groups. They may ask for the microphone, as the others: a game doesn't lose its voice
# chat for its graphics.
plutil -insert 'com\.apple\.security\.cs\.disable-library-validation' -bool true "$work/entitlements.plist"
for right in com.apple.application-identifier com.apple.developer.team-identifier; do plutil -remove "${right//./\\.}" "$work/entitlements.plist"; done
for one in mast-host mast-host-game; do
  own=$version/Helpers/${one/mast-host/mast-host-own}.app
  cp -R "$version/Helpers/$one.app" "$own"
  plutil -replace CFBundleIdentifier -string "${identifier#*.}.own" "$own/Contents/Info.plist"
  sign --entitlements "$work/entitlements.plist" "$own"
done
# What runs Linux programs, from src/lkd.
if [ -d src/lkd/lkd ]; then
  CPU=build HALF="$version/Libraries/libmast.dylib" bash linux/build.sh "$version/Helpers" > /dev/null
  cp build/linux/libmast-linux.dylib "$version/Libraries/libmast-linux.dylib"
  sign "$version/Libraries/libmast-linux.dylib"
else echo "host/build.sh: src/lkd isn't there, so this package runs no Linux programs: tools/engines.sh fetch lkd" >&2; fi
sign --identifier framework.mast.command "$version/Helpers/mast"
sign --identifier framework.mast.stub "$version/Helpers/mast-stub"
sign "$framework"
codesign --verify --strict --deep "$framework"

# Mast.app, beside the framework: what Finder opens .exe files with. It holds no runtime code; it calls mast_launch.
mastapp=build/Mast.app
rm -rf "$mastapp"
mkdir -p "$mastapp/Contents/MacOS" "$mastapp/Contents/Resources"
compile -fno-objc-arc -fobjc-exceptions -Wall -Werror -I include host/app.m -o "$mastapp/Contents/MacOS/Mast" \
  -framework AppKit -framework UniformTypeIdentifiers
cp "$version/Resources/Mast.icns" "$mastapp/Contents/Resources/Mast.icns"
cp host/MastApp.plist "$mastapp/Contents/Info.plist"
[ -z "${MAST_VERSION:-}" ] || plutil -replace CFBundleShortVersionString -string "$MAST_VERSION" "$mastapp/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string "${identifier#*.}.app" "$mastapp/Contents/Info.plist"
xattr -cr "$mastapp"
sign "$mastapp"
codesign --verify --strict "$mastapp"
