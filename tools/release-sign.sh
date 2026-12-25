#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# release-sign.sh APP: signs a built Mast.app for release: the same signatures again, from the inside out, with Apple's secure
# timestamp, which notarization asks for. Identifiers and entitlements stay what `host/build.sh` and `app/build.sh` gave. What
# somebody else has signed stays as it is. MAST_IDENTITY names the certificate; with MAST_PROFILE, the app has to have been built with it.
set -euo pipefail
: "${MAST_IDENTITY:?the signing certificate}"
app=$(cd "${1:?which Mast.app}" && pwd)
version=$app/Contents/Frameworks/mast.framework/Versions/A
fail() { echo "release-sign.sh: $*" >&2; exit 1; }
[ -d "$version" ] || fail "no mast.framework in $app"
team=$(codesign -dv "$app" 2>&1 | sed -n 's/^TeamIdentifier=//p' || true)
case $team in ''|'not set') fail "the app isn't signed yet" ;; esac
if [ -n "${MAST_PROFILE:-}" ]; then
  for host in "$version"/Helpers/mast-host*.app; do
    # The build for Rosetta 2 has no profile, as it needs no right that asks for one.
    [ "$(lipo -archs "$version/Libraries/libmast.dylib")" != x86_64 ] || { [ ! -e "$host/Contents/embedded.provisionprofile" ] || fail "a profile in the x86_64 build"; continue; }
    cmp -s "$MAST_PROFILE" "$host/Contents/embedded.provisionprofile" || fail "$(basename "$host") was built with another profile"
  done
fi
sign() {
  codesign --force --options runtime --timestamp --preserve-metadata=identifier,entitlements --sign "$MAST_IDENTITY" "$1" 2>&1 \
    | sed '/: replacing existing signature$/d' >&2
}
# Every Mach-O that isn't the main part of a bundle, then the bundles, the inner ones first.
count=0 kept=0
while IFS= read -r -d '' file; do
  case $(head -c 4 "$file" | xxd -p) in cffaedfe|cafebabe) ;; *) continue ;; esac
  case $file in */Contents/MacOS/*|"$version/mast") continue ;; esac
  signed=$(codesign -dv "$file" 2>&1 | sed -n 's/^TeamIdentifier=//p' || true)
  if [ "$signed" != "$team" ]; then
    # Only what is known to be another's; anything else is a mistake of the build.
    [ "$(basename "$file")" = libmetalirconverter.dylib ] && codesign --verify --strict "$file" || fail "not signed by the team: ${file#"$app"/}"
    kept=$((kept + 1)); continue
  fi
  sign "$file"; count=$((count + 1))
done < <(find "$app" -type f -print0)
for bundle in "$version"/Helpers/*.app "$app/Contents/Frameworks/mast.framework" "$app"/Contents/Frameworks/*.app "$app"; do
  sign "$bundle"; count=$((count + 1))
done
codesign --verify --strict --deep "$app"
while IFS= read -r -d '' file; do
  case $(head -c 4 "$file" | xxd -p) in cffaedfe|cafebabe) ;; *) continue ;; esac
  [ "$(basename "$file")" != libmetalirconverter.dylib ] || continue
  said=$(codesign -dvv --entitlements - "$file" 2>&1)
  case $said in *Timestamp=*) ;; *) fail "no timestamp: ${file#"$app"/}" ;; esac
  case $said in *'(runtime)'*) ;; *) fail "no hardened runtime: ${file#"$app"/}" ;; esac
  case $said in *get-task-allow*) fail "signed for debugging: ${file#"$app"/}" ;; esac
done < <(find "$app" -type f -print0)
echo "signed $count parts, left $kept as they were"
