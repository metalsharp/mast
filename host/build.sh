#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# host/build.sh: links mast-host.app into build/ and signs it.
#
# 4 KB pages and x86's memory ordering need the entitlement com.apple.developer.cross-architecture-support, which
# only a provisioning profile gives. MAST_IDENTITY names the certificate and MAST_PROFILE the profile's file. The
# bundle takes the identifier that the profile is for.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
: "${MAST_IDENTITY:?the signing certificate}" "${MAST_PROFILE:?the provisioning profile}"
app=build/mast-host.app
target=(-target arm64-apple-macos27.0)
mkdir -p build/host
for part in dispatch shims entry; do
  clang "${target[@]}" -I . -x assembler-with-cpp -c "host/$part.s" -o "build/host/$part.o"
done
clang "${target[@]}" -I . -x assembler-with-cpp -c build/thunks.s -o build/host/thunks.o
clang "${target[@]}" -c cpu/host.s -o build/host/cpu-host.o
clang "${target[@]}" -c build/tables.s -o build/host/tables.o
clang "${target[@]}" -c build/text.s -o build/host/text.o
clang "${target[@]}" -c host/main.s -o build/host/main.o
rm -rf "$app"
mkdir -p "$app/Contents/MacOS"
# The kernel sets the __GUEST segment aside before anything else gets memory, so that programs find their usual
# place at 5 GB free, see docs/platform-facts.md.
clang "${target[@]}" -o "$app/Contents/MacOS/mast-host" build/host/*.o build/runtime.o build/cpu.o \
  -Wl,-segaddr,__GUEST,0x13a000000 -Wl,-segprot,__GUEST,-,- -Wl,-dead_strip
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
security cms -D -i "$MAST_PROFILE" -o "$work/profile.plist" 2>/dev/null
plutil -extract Entitlements xml1 -o "$work/entitlements.plist" "$work/profile.plist"
plutil -remove keychain-access-groups "$work/entitlements.plist"
plutil -insert 'com\.apple\.security\.cs\.allow-jit' -bool true "$work/entitlements.plist"
identifier=$(plutil -extract 'com\.apple\.application-identifier' raw -o - "$work/entitlements.plist")
cp host/Info.plist "$app/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string "${identifier#*.}" "$app/Contents/Info.plist"
cp "$MAST_PROFILE" "$app/Contents/embedded.provisionprofile"
xattr -cr "$app"
codesign --force --options runtime --timestamp=none --entitlements "$work/entitlements.plist" --sign "$MAST_IDENTITY" "$app" 2>&1 |
  grep -v 'replacing existing signature' || true
codesign --verify --strict "$app"
