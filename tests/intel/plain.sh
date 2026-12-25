#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/intel/plain.sh: that the build for Rosetta 2 asks nothing of who builds it: every binary of it has an ad-hoc signature and no
# entitlement, there is no provisioning profile, and none has a function of the Keychain's items. It runs none of them. MAST is the package's
# command, if it is another one than build/intel's.
set -uo pipefail
cd "$(dirname "$0")/../.."
mast=${MAST:-$PWD/build/intel/mast.framework/Helpers/mast} bad=0 count=0
framework=$(cd "$(dirname "$mast")/.." && pwd -P)
framework=${framework%/Versions/A}
fail() { echo "  FAILED: $*"; bad=1; }
while IFS= read -r -d '' at; do
  file -b "$at" | grep -q Mach-O || continue
  name=${at#"$(dirname "$framework")"/}
  count=$((count + 1))
  said=$(codesign -dv --entitlements - "$at" 2>&1) || fail "$name has no signature"
  # Apple's Metal Shader Converter is as Apple signed it: its licence allows no change.
  case $at in */libmetalirconverter.dylib) grep -qx 'Authority=Software Signing' <<< "$(codesign -dv --verbose=2 "$at" 2>&1)" || fail "$name isn't Apple's"; continue ;; esac
  grep -q '^Signature=adhoc$' <<< "$said" || fail "$name has a certificate's signature"
  ! grep -q '\[Key\]\|<key>' <<< "$said" || fail "$name has entitlements"
  asks=$(nm -u "$at" 2>/dev/null | grep -E '_SecItem(Add|Copy|Update|Delete)|_SecKeychain' | tr '\n' ' ')
  [ -z "$asks" ] || fail "$name can ask the Keychain: $asks"
done < <(find "$framework" "$(dirname "$framework")/Mast.app" -type f -print0 2>/dev/null)
[ -z "$(find "$framework" -name '*.provisionprofile')" ] || fail "there is a provisioning profile"
[ $count -gt 10 ] || fail "only $count binaries"
[ $bad = 0 ] && echo "plain: passed, $count binaries" || echo "plain: failed"
exit $bad
