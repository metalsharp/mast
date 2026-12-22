#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/narrow/run.sh [DLL ...]: checks the tables for 32-bit programs, signatures/structures, narrow and messages,
# against mingw-w64's compilers for i686 and x86_64: sizes, offsets, message numbers and the arguments of functions.
# Nothing is run but the compilers. With names of DLLs, only their functions are checked.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=build/tests/narrow
mkdir -p "$out"
python3 -B tests/narrow/check.py "$out" "$@"
