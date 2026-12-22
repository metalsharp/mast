#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# runtime/test/run.sh: the file and registry layers under fake effects, see runtime/src/trials.rt. After
# `api-layer/build.sh runtime`, whose folder build/runtime (or MAST_RUNTIME_WORK) has the crate ready, so that only
# the machine code of these tests is made here, which takes some seconds.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD work="${MAST_RUNTIME_WORK:-$root/build/runtime}"
(cd "$work" && ANTT="$root/build/cargo/release/antt" JOBS="${JOBS:-4}" RATTLE_STACK_PAGES=1024 RATTLE_ARM64_BATCH=120 \
  python3 -I "$root/src/mast-rattle/rattle/bootstrap/arm64/assemble.py" "$root/runtime/test/exports" "$root/runtime/imports" "$root/build/test.o") > build/test.log 2>&1 ||
  { tail -20 build/test.log; exit 1; }
clang -arch arm64 -mmacosx-version-min=27.0 -O1 runtime/test/main.c host/draw.c runtime/test/tables.s build/test.o build/text.s \
  -o build/test-effects -framework Security -framework CoreFoundation -framework CoreGraphics -framework CoreText -framework ImageIO
build/test-effects "$(find build/mast.framework/ -name system.hive | head -1)"
