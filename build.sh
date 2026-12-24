#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# build.sh [test]: builds build/mast.framework from nothing but this repository and the tools that docs/technical.md
# names, and with `test` runs every test after it. MAST_IDENTITY and MAST_PROFILE name the signing certificate and
# the provisioning profile, see host/build.sh. The first build takes about half an hour, most of it for Rattle.
set -euo pipefail
cd "$(dirname "$0")"
export ELAN_HOME="${ELAN_HOME:-$PWD/build/elan}" PATH="$PWD/build/elan/bin:$PATH"
step() { printf '\n== %s\n' "$*"; }

[ -x build/cargo/release/antt ] || { step "Rattle's proof checker"; tools/build-antt.sh; }
step "text tables and the system registry"
python3 tools/text-tables.py build/text.s
python3 tools/hive.py resources/registry.txt build/resources/system.hive
step "the signature table: stub images, thunks and the API's wrappers"
python3 tools/signatures.py build "$(xcrun -f clang)"
step "the interpreter and its decode tables"
cpu/build.sh
step "the runtime"
api-layer/build.sh runtime
step "the framework"
host/build.sh

[ "${1:-}" = test ] || exit 0
step "which modules reach the Mac"
runtime/check.sh
step "the API layer of M0"
api-layer/build.sh api-layer/m0 && api-layer/build.sh api-layer/numbers && api-layer/test/run.sh
step "the interpreter against Rattle's x86 model"
cpu/test/run.sh 20 1
step "the translator against the model, and against the interpreter"
TRANSLATE=1 cpu/test/run.sh 20 1
cpu/test/translator.sh 10000 1
step "the translator's simulation theorem, and the words it covers"
cpu/proof/check.sh
step "conformance"
tests/conformance/run.sh
step "files and the registry under fake effects"
runtime/test/run.sh
step "the framework, its containers and layers"
tests/framework/run.sh
step "damaged programs and registries"
tests/fuzz/run.sh 2000 1
step "M1's exit test"
tests/exit/run.sh
step "programs, translated and interpreted"
tests/translator/run.sh 1 16
