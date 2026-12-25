#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# readers/build.sh: makes build/readers/libreaders.a and its header out of the readers in Blood. It takes a second. BLOOD
# names the compiler; without it tools/blood.sh gets the version that Mast is built with.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=$root/build/readers
mkdir -p "$out"
blood=${BLOOD:-$(bash "$root/tools/blood.sh")}
# Blood keeps what it made before in the package's folder and in HOME: neither is the user's.
export HOME=$root/build/blood/home
mkdir -p "$HOME"
cd "$root/readers"
"$blood" build readers --release --emit staticlib --emit-header "$out/readers.h" -o "$out/libreaders.a"
