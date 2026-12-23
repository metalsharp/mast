#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/models/run.sh: the models of where threads meet, every state of each, and with a rule left out at a time, which has to
# be noticed. A model stands beside the runtime: who changes the code that it names changes the model too. It takes seconds.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
blood=${BLOOD:-$(bash "$root/tools/blood.sh")}
export HOME=$root/build/blood/home
mkdir -p "$HOME"
cd "$root/tests/models"
[ -d "$HOME/.cache/blood/pkgs" ] || "$blood" pkg fetch
"$blood" test --release --timeout=100 && echo "models: passed" || { echo "models: FAILED"; exit 1; }
