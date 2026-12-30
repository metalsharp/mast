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
[ -d src/lkd ] || { echo "src/lkd isn't there: tools/engines.sh fetch lkd" >&2; exit 1; }
mkdir -p "$out"
cmake -S src/lkd/lkd -B "$out/lkd" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=27.0 > "$out/lkd.log"
cmake --build "$out/lkd" --target lkd -- -j "${JOBS:-4}" >> "$out/lkd.log" || { tail -20 "$out/lkd.log" >&2; exit 1; }
clang -target arm64-apple-macos27.0 -std=gnu17 -O2 -g -Wall -Werror -Wno-unused-parameter -Isrc/lkd/lkd/include -Isrc/lkd/lkd/src/include -Isrc/lkd/lkd/src/mm \
  linux/*.c cpu/host.s "$cpu/cpu.o" "$cpu/tables.s" -Wl,-force_load,"$out/lkd/lib/liblkd.a" -o "$out/mast-linux"
[ -n "${MAST_IDENTITY:-}" ] || { echo "$out/mast-linux"; exit 0; }

# As host/build.sh signs mast-host: x86's order of memory accesses, pages of 4 KB and the lowest 4 GB come with the profile, whose
# identifier the app has to have.
app=${1:-$out}/mast-linux.app
rm -rf "$app" && mkdir -p "$app/Contents/MacOS"
cp "$out/mast-linux" "$app/Contents/MacOS/mast-linux"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
security cms -D -i "${MAST_PROFILE:?the provisioning profile}" -o "$work/profile.plist" 2>/dev/null
plutil -extract Entitlements xml1 -o "$work/entitlements.plist" "$work/profile.plist"
plutil -remove keychain-access-groups "$work/entitlements.plist"
plutil -insert 'com\.apple\.security\.cs\.allow-jit' -bool true "$work/entitlements.plist"
identifier=$(plutil -extract 'com\.apple\.application-identifier' raw -o - "$work/entitlements.plist")
cp linux/Info.plist "$app/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string "${identifier#*.}" "$app/Contents/Info.plist"
cp "$MAST_PROFILE" "$app/Contents/embedded.provisionprofile"
xattr -cr "$app"
codesign --force --options runtime --timestamp=none --entitlements "$work/entitlements.plist" --sign "$MAST_IDENTITY" "$app"
echo "$app"
