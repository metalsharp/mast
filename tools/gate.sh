#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# gate.sh ARGS...: antt, once 45 % of the memory is free or none other runs. For ANTT, see api-layer/build.sh: a batch that
# takes many GB is waited for, so more can run at once without taking the Mac down.
root=$(cd "$(dirname "$0")/.." && pwd)
export ANTT_CACHE_DIR="${ANTT_CACHE_DIR:-$root/build/antt-cache}"
antt=$root/build/cargo/release/antt
while [ "$(sysctl -n kern.memorystatus_level)" -lt 45 ] && pgrep -qf "^$antt nf"; do sleep 0.5; done
exec "$antt" "$@"
