#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# build.sh: makes build/cpu.o, the interpreter, and build/tables.s, its decode tables. The tables come from
# Rattle's x86 model, which takes some minutes to build the first time.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
export ELAN_HOME="${ELAN_HOME:-$root/build/elan}" PATH="$root/build/elan/bin:$PATH"
(cd "$root/cpu/model" && lake build probe oracle && .lake/build/bin/probe > "$root/build/probe.txt" &&
  .lake/build/bin/probe 32 > "$root/build/probe32.txt")
python3 "$root/cpu/tables.py" "$root/build/probe.txt" "$root/build/probe32.txt" "$root/build/tables.s" "$root/cpu/src/ops.rt"
"$root/api-layer/build.sh" "$root/cpu"
