#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/intel/run.sh: what only the build for Rosetta 2 has to show, see docs/rosetta.md: that it asks nothing of who builds it, and that its
# programs have an icon in the Dock. MAST is its command, if it is another one than build/intel's.
set -uo pipefail
cd "$(dirname "$0")/../.."
export MAST=${MAST:-$PWD/build/intel/mast.framework/Helpers/mast}
[ "$(lipo -archs "$MAST" 2> /dev/null)" = x86_64 ] || { echo "FAILED: $MAST isn't of the build for Rosetta 2: host/build-intel.sh, and --with build/intel/mast.framework"; exit 1; }
bad=0
for part in plain icon; do bash "tests/intel/$part.sh" || bad=1; done
[ $bad = 0 ] && echo "intel: passed" || echo "intel: failed"
exit $bad
