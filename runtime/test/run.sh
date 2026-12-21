#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# runtime/test/run.sh: the file and registry layers under fake effects, see runtime/src/trials.rt. After
# `tools/signatures.py build` and `host/build.sh`; it compiles the crate, which takes about two minutes.
set -euo pipefail
cd "$(dirname "$0")/../.."
cp runtime/imports runtime/test/imports   # the same functions of the host as the runtime
JOBS="${JOBS:-10}" api-layer/build.sh runtime/test > build/test.log 2>&1 || { tail -20 build/test.log; exit 1; }
clang -arch arm64 -mmacosx-version-min=27.0 -O1 runtime/test/main.c host/draw.c runtime/test/tables.s build/test.o build/text.s \
  -o build/test-effects -framework Security -framework CoreFoundation -framework CoreGraphics -framework CoreText -framework ImageIO
build/test-effects "$(find build/mast.framework/ -name system.hive | head -1)"
