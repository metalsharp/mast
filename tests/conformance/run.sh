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
run() { tests/runner/.lake/build/bin/conformance "$PWD" "$@"; }
case "${TARGET:-}" in
x86_64*)
  # Real numbers raise no exceptions under Rosetta, see docs/rosetta.md. Anything else that differs is wrong here too.
  out=$(run "$@") && code=0 || code=$?
  echo "$out"
  [ $code != 0 ] || exit 0
  others=$(grep -E "^[^ ]+:[0-9]+: " <<< "$out" | grep -vE "RtlRaiseException, an (x87|SSE) division by zero: code is 0x0, not 0xC000008E$" || true)
  [ -z "$others" ] && grep -q ", 2 differ, 0 deviate as listed, 0 other problems$" <<< "$out" && echo "conformance: passed but for division by zero, which Rosetta doesn't tell" || exit $code ;;
*) run "$@" ;;
esac
