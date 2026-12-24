#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/intel/run.sh: what only the build for Rosetta 2 has to show, see docs/rosetta.md: that it asks nothing of who builds it, and that its
# programs have an icon in the Dock. MAST is its command, if it is another one than build/intel's. MACOS_15_SDK names an SDK of macOS 15, for
# system.py: whether what the package needs of the Mac was there.
set -uo pipefail
cd "$(dirname "$0")/../.."
export MAST=${MAST:-$PWD/build/intel/mast.framework/Helpers/mast}
[ "$(lipo -archs "$MAST" 2> /dev/null)" = x86_64 ] || { echo "FAILED: $MAST isn't of the build for Rosetta 2: host/build-intel.sh, and --with build/intel/mast.framework"; exit 1; }
bad=0
for part in plain icon; do bash "tests/intel/$part.sh" || bad=1; done
if [ -n "${MACOS_15_SDK:-}" ]; then python3 -I tests/intel/system.py "$MACOS_15_SDK" "${MAST%/Helpers/mast}" || bad=1
else echo "system: skipped, MACOS_15_SDK names no SDK of macOS 15"; fi
[ $bad = 0 ] && echo "intel: passed" || echo "intel: failed"
exit $bad
