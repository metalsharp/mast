#!/bin/sh
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# build-antt.sh: builds AnTT, Rattle's proof checker, for this Mac, into build/cargo. It takes 6 minutes.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root/src/mast-rattle/antt"
export RUSTUP_TOOLCHAIN="${RUSTUP_TOOLCHAIN:-1.99.1-aarch64-apple-darwin}" PATH="$HOME/.cargo/bin:$PATH"
export CARGO_TARGET_DIR="$root/build/cargo"
exec cargo build --release -p antt
