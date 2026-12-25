#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# release-image.sh APP IMAGE.dmg: a disk image with Mast.app and a link to Applications beside it. MAST_IDENTITY names the certificate that
# signs the image; without it the image isn't signed, for a look at it.
set -euo pipefail
app=${1:?which Mast.app} image=${2:?which image to make}
number=$(plutil -extract CFBundleShortVersionString raw -o - "$app/Contents/Info.plist")
stage=$(mktemp -d "$(dirname "$image")/image.XXXXXX")
trap 'rm -rf "${stage:?}"' EXIT
ditto "$app" "$stage/Mast.app"
ln -s /Applications "$stage/Applications"
rm -f "$image"
# LZMA, which takes the least room. macOS 10.15 and later open it.
hdiutil create -quiet -volname "Mast $number" -srcfolder "$stage" -fs HFS+ -format ULMO "$image"
[ -z "${MAST_IDENTITY:-}" ] || codesign --force --timestamp --sign "$MAST_IDENTITY" "$image"
hdiutil verify -quiet "$image"
echo "$image"
