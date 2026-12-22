#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tools/engines.sh: the graphics engines, which Mast shares with MetalSharp-Wine. Each in src/ is a checkout of the
# engine's own repository, the one that MetalSharp-Wine's src/ has as a submodule, on a branch `mast` that adds Mast's
# bridge. So a change of the engine is made once, in its repository, and both take it.
#
#   tools/engines.sh status            each engine's commit, and how far MetalSharp-Wine's or the repository's is
#   tools/engines.sh update [ENGINE]   merges the commit that MetalSharp-Wine has, else the repository's branch
#   tools/engines.sh collect FOLDER    the built bridges, for MAST_MORE_BRIDGES, see host/build.sh
#
# METALSHARP_WINE names a checkout of MetalSharp-Wine, which is only read. Nothing is ever pushed: the engines'
# repositories are public.
set -euo pipefail
cd "$(dirname "$0")/.."
wine=${METALSHARP_WINE:-/Volumes/AverySSD/MetalSharp-Wine}
# The folder in src/, the branch of its repository, and the names of its bridges.
engines="mullion:metalsharp-2.1-main:Mullion metalvulkan:main:MetalVulkan,DXVK metalcl:main:MetalCL winemetalgl:source/winemetalgl:WineMetalGL d3dmetal-native:source/d3dmetal-native:D3DMetal"

# The engine's newest commit, fetched: MetalSharp-Wine's if there is a checkout with this engine.
newest() { # NAME BRANCH
  if git -C "$wine/src/$1" rev-parse -q --verify HEAD > /dev/null 2>&1; then
    git -C "src/$1" fetch -q "$wine/src/$1" HEAD
  else git -C "src/$1" fetch -q origin "$2"; fi
  git -C "src/$1" rev-parse FETCH_HEAD
}
what=${1:-status} only=${2:-}
for engine in $engines; do
  IFS=: read -r name branch bridges <<< "$engine"
  [ -d "src/$name/.git" ] || { [ "$what" != status ] || echo "$name: not here"; continue; }
  case $what in
  status)
    new=$(newest "$name" "$branch")
    echo "$name: $(git -C "src/$name" rev-parse --short HEAD), $(git -C "src/$name" rev-list --count "$new..HEAD") commits of Mast's, $(git -C "src/$name" rev-list --count "HEAD..$new") to take" ;;
  update)
    [ -z "$only" ] || [ "$only" = "$name" ] || continue
    [ -z "$(git -C "src/$name" status --porcelain --untracked-files=no)" ] || { echo "$name has changes that aren't committed"; exit 1; }
    git -C "src/$name" merge --no-edit "$(newest "$name" "$branch")"
    echo "$name: now build it with its tools/build-mast-bridge.sh" ;;
  collect)
    for bridge in ${bridges//,/ }; do
      folder=src/$name/bridge-out/$bridge
      [ -d "$folder" ] || { echo "$bridge: not built"; continue; }
      rm -rf "${only:?}/$bridge" && mkdir -p "$only" && cp -R "$folder" "$only/"
    done ;;
  *) sed -n '9,11s/^#   //p' "$0"; exit 1 ;;
  esac
done
