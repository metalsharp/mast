#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/conformance/run.sh [NAME …]: builds and runs the conformance tests, or those named, such as win32-files.
# `host/build.sh` comes first, or MAST names the `mast` of another package.
set -euo pipefail
cd "$(dirname "$0")/../.."
export ELAN_HOME="${ELAN_HOME:-$PWD/build/elan}" PATH="$PWD/build/elan/bin:$PATH"
bash tests/conformance/build.sh
(cd tests/runner && lake build -q conformance)
tests/runner/.lake/build/bin/conformance "$PWD" "$@"
