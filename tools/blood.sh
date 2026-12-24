#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tools/blood.sh: gets the release of the Blood compiler that Mast is built with, if it isn't there, and prints its path.
# Blood is early: another version may refuse this code or mean something else by it, so the version is part of Mast's.
set -euo pipefail
version=0.0.19
sum=7cbb55dae59d7224e2d1fb1c6a204a4d360105c258f7a8a0e463637ced922128
root=$(cd "$(dirname "$0")/.." && pwd)
place=$root/build/blood/$version
if [ ! -x "$place/blood" ]; then
  name=blood-$version-macos-arm64.tar.gz
  got=$root/build/blood/download/$name
  mkdir -p "$(dirname "$got")"
  [ -f "$got" ] || curl -fsSL -o "$got" "https://github.com/anomalyco/blood/releases/download/v$version/$name"
  echo "$sum  $got" | shasum -a 256 -c - > /dev/null || { echo "$name isn't the file that Mast was built with" >&2; exit 1; }
  new=$(mktemp -d "$root/build/blood/new.XXXXXX")
  tar -xzf "$got" -C "$new"
  # The archive has one folder, or the files themselves.
  from=$new
  [ -x "$new/blood" ] || from=$(dirname "$(find "$new" -name blood -type f -maxdepth 3 | head -1)")
  mv "$from" "$place"
  [ "$from" = "$new" ] || rmdir "$new" 2>/dev/null || true
fi
echo "$place/blood"
