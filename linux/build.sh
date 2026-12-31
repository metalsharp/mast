#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# linux/build.sh [FOLDER]: makes build/linux/mast-linux, which runs x86-64 Linux programs, from src/lkd, see tools/engines.sh,
# and the translator, whose cpu.o and tables.s are in build/ or in the folder that CPU names. With MAST_IDENTITY and MAST_PROFILE, see
# host/build.sh, it also makes the signed mast-linux.app in FOLDER or
# build/linux, without which programs lack x86's memory ordering.
set -euo pipefail
cd "$(dirname "$0")/.."
cpu=${CPU:-build} out=build/linux
RT=${RUNTIME_OBJ:-build/runtime.o}; TH=${THUNKS_OBJ:-build/host/thunks.o}
[ -f "$RT" ] && [ -f "$TH" ] || { RT=; TH=; }
# The runtime's mprotect and mincore are the process's, which is LKD's; LKD's own code calls the Mac's mprotect.
mkdir -p "$out"
if [ -n "$RT" ]; then
  objcopy=$(command -v llvm-objcopy || xcrun -f llvm-objcopy 2>/dev/null || true)
  if [ -z "$objcopy" ]; then for c in /opt/homebrew/opt/llvm*/bin/llvm-objcopy; do [ -x "$c" ] && objcopy=$c && break; done; fi
  [ -n "$objcopy" ] || { echo "llvm-objcopy is needed to link the runtime into mast-linux" >&2; exit 1; }
  cp "$RT" "$out/runtime-win.o"
  "$objcopy" --redefine-sym _mprotect=_mast_win_mprotect --redefine-sym _mincore=_mast_win_mincore --redefine-sym _os_unfair_lock_unlock=_mast_win_unlock "$out/runtime-win.o"
  RT=$out/runtime-win.o
fi
[ -d src/lkd ] || { echo "src/lkd isn't there: tools/engines.sh fetch lkd" >&2; exit 1; }
cmake -S src/lkd/lkd -B "$out/lkd" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=27.0 > "$out/lkd.log"
cmake --build "$out/lkd" --target lkd -- -j "${JOBS:-4}" >> "$out/lkd.log" || { tail -20 "$out/lkd.log" >&2; exit 1; }
clang -target arm64-apple-macos27.0 -I. -x assembler-with-cpp -c linux/windows/invoke.s -o "$out/win-invoke.o"
# The host functions of runtime/imports that linux/windows/host.c hasn't written yet: weak stubs that name themselves.
python3 linux/windows/stubs.py . "$out/host-unwritten.c"
# The tables of text pages (host/text.o): what mast_table_pages and the others of it give the runtime.
TX="$cpu/host/text.o"; [ -f "$TX" ] || TX=
clang -target arm64-apple-macos27.0 -std=gnu17 -O2 -g -Wall -Werror -Wno-unused-parameter -Isrc/lkd/lkd/include -Isrc/lkd/lkd/src/include -Isrc/lkd/lkd/src/mm \
  linux/*.c linux/windows/win.c linux/windows/host.c "$out/host-unwritten.c" cpu/host.s "$cpu/cpu.o" "$cpu/tables.s" "$out/win-invoke.o" $TX -Wl,-force_load,"$out/lkd/lib/liblkd.a" -Wl,-stack_size,0x2000000 \
  ${RT:+$RT $TH -Wl,-undefined,dynamic_lookup} -o "$out/mast-linux"
clang -target arm64-apple-macos27.0 -std=gnu17 -fobjc-arc -O2 -g -Wall -Werror -Wno-unused-parameter -fvisibility=hidden -dynamiclib linux/graphics/*.c linux/graphics/frames.m \
  -framework CoreVideo -framework Foundation -framework IOSurface -framework Metal -framework QuartzCore -framework CoreGraphics -install_name @rpath/libmast-graphics.dylib \
  -o "$out/libmast-graphics.dylib"
python3 linux/graphics/library.py "$out/lib"
python3 linux/wine/library.py "$out/lib"
# The Linux half of a Windows program on the Linux engine: a program of the Linux system's glibc, see linux/windows/starter.c.
if command -v zig > /dev/null 2>&1; then
  zig cc -target x86_64-linux-gnu.2.36 -O2 -g0 -w linux/windows/starter.c -o "$out/lib/mast-win-starter"
fi
# Controllers come from the same code as for Windows programs. SDL's headers are third_party's, see third_party/build.sh.
third=${MAST_THIRD_PARTY:-build/third_party}
for part in linux/desktop/pads.cpp bridges/input/sdl.cpp bridges/input/turn.cpp bridges/input/pads.mm; do
  name=${part##*/}
  clang++ -target arm64-apple-macos27.0 -std=c++20 -fobjc-arc -O2 -g -Wall -Werror -Wno-unused-parameter -fvisibility=hidden -isystem "$third/native/include" -c "$part" -o "$out/desktop-$name.o"
done
clang -target arm64-apple-macos27.0 -std=gnu17 -fobjc-arc -O2 -g -Wall -Werror linux/desktop/*.c linux/desktop/ui.m "$out"/desktop-*.o -lc++ -framework CoreHaptics \
  -framework GameController -framework IOKit -framework Metal -framework AppKit -framework AudioToolbox -framework Carbon \
  -framework CoreText -framework IOSurface -framework QuartzCore -o "$out/mast-desktop"
[ -n "${MAST_IDENTITY:-}" ] || { echo "$out/mast-linux"; exit 0; }

# As host/build.sh signs mast-host: x86's order of memory accesses, pages of 4 KB and the lowest 4 GB come with the profile, whose
# identifier the app has to have.
app=${1:-$out}/mast-linux.app
rm -rf "$app" && mkdir -p "$app/Contents/MacOS" "$app/Contents/Frameworks" "$app/Contents/Resources"
cp "$out/mast-linux" "$app/Contents/MacOS/mast-linux"
cp "$out/libmast-graphics.dylib" "$app/Contents/Frameworks/libmast-graphics.dylib"
cp -R "$out/lib" "$app/Contents/Resources/lib"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
security cms -D -i "${MAST_PROFILE:?the provisioning profile}" -o "$work/profile.plist" 2>/dev/null
plutil -extract Entitlements xml1 -o "$work/entitlements.plist" "$work/profile.plist"
plutil -remove keychain-access-groups "$work/entitlements.plist"
plutil -insert 'com\.apple\.security\.cs\.allow-jit' -bool true "$work/entitlements.plist"
# The person's own copy of Apple's D3DMetal is signed by Apple.
plutil -insert 'com\.apple\.security\.cs\.disable-library-validation' -bool true "$work/entitlements.plist"
identifier=$(plutil -extract 'com\.apple\.application-identifier' raw -o - "$work/entitlements.plist")
cp linux/Info.plist "$app/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string "${identifier#*.}" "$app/Contents/Info.plist"
cp "$MAST_PROFILE" "$app/Contents/embedded.provisionprofile"
xattr -cr "$app"
codesign --force --options runtime --timestamp=none --sign "$MAST_IDENTITY" "$app/Contents/Frameworks/libmast-graphics.dylib"
codesign --force --options runtime --timestamp=none --entitlements "$work/entitlements.plist" --sign "$MAST_IDENTITY" "$app"
# The program's windows and sound are another app's, which needs none of these rights.
desktop=${1:-$out}/mast-desktop.app
rm -rf "$desktop" && mkdir -p "$desktop/Contents/MacOS" "$desktop/Contents/Resources"
cp "$out/mast-desktop" "$desktop/Contents/MacOS/mast-desktop"
cp linux/desktop/Info.plist "$desktop/Contents/Info.plist"
[ ! -f "${1:-}/../Resources/Mast.icns" ] || cp "$1/../Resources/Mast.icns" "$desktop/Contents/Resources/Mast.icns"
xattr -cr "$desktop"
codesign --force --options runtime --timestamp=none --sign "$MAST_IDENTITY" "$desktop"
echo "$app"
