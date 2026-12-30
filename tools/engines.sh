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
#   tools/engines.sh save [ENGINE]     Mast's commits of each engine as src/engines/NAME.bundle, and src/engines.lock
#   tools/engines.sh fetch [ENGINE]    makes src/ from these two and the engines' public repositories
#
# METALSHARP_WINE names a checkout of MetalSharp-Wine, which is only read. Nothing is ever pushed: the engines'
# repositories are public.
set -euo pipefail
cd "$(dirname "$0")/.."
wine=${METALSHARP_WINE:-$(dirname "$PWD")/MetalSharp-Wine}
# The folder in src/, the branch of its repository, and the names of its bridges. LKD has none: see linux/README.md.
engines="mullion:metalsharp-2.1-main:Mullion metalvulkan:main:MetalVulkan,DXVK metalcl:main:MetalCL winemetalgl:source/winemetalgl:WineMetalGL d3dmetal-native:source/d3dmetal-native:D3DMetal lkd:source/lkd:"

# The engine's newest commit, fetched: MetalSharp-Wine's if there is a checkout with this engine.
newest() { # NAME BRANCH
  if git -C "$wine/src/$1" rev-parse -q --verify HEAD > /dev/null 2>&1; then
    git -C "src/$1" fetch -q "$wine/src/$1" HEAD
  else git -C "src/$1" fetch -q origin "$2"; fi
  git -C "src/$1" rev-parse FETCH_HEAD
}
what=${1:-status} only=${2:-}
if [ "$what" = fetch ]; then
  while IFS='|' read -r name address branch base commit; do
    [[ $name != \#* ]] && [ -n "$name" ] || continue
    [ -z "$only" ] || [ "$only" = "$name" ] || continue
    [ ! -e "src/$name" ] || { echo "$name: src/$name is there already"; continue; }
    git clone -q --no-checkout --single-branch --branch "$branch" "$address" "src/$name"
    for at in ${base//,/ }; do
      git -C "src/$name" cat-file -e "$at" 2> /dev/null || git -C "src/$name" fetch -q origin "$at"
    done
    git -C "src/$name" fetch -q "$PWD/src/engines/$name.bundle" mast
    [ "$(git -C "src/$name" rev-parse FETCH_HEAD)" = "$commit" ] || { echo "$name: the bundle isn't of $commit" >&2; exit 1; }
    git -C "src/$name" checkout -q -B mast "$commit"
    # LKD's only submodule is FEX, which Mast doesn't use.
    [ "$name" = lkd ] || git -C "src/$name" submodule -q update --init --recursive
    echo "$name: $commit"
  done < src/engines.lock
  exit
fi
if [ "$what" = save ]; then
  mkdir -p src/engines
  saved=$(grep -v '^#' src/engines.lock 2> /dev/null || true)
  echo "# The engines in src/, by tools/engines.sh save: folder|repository|its branch|the commits of it that Mast's stand on|Mast's commit" > src/engines.lock
fi
for engine in $engines; do
  IFS=: read -r name branch bridges <<< "$engine"
  # What isn't saved now stays as it was.
  if [ "$what" = save ] && [ -n "$only" ] && [ "$only" != "$name" ]; then grep "^$name|" <<< "$saved" >> src/engines.lock || true; continue; fi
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
  save)
    [ -z "$(git -C "src/$name" status --porcelain --untracked-files=no)" ] || { echo "$name has changes that aren't committed"; exit 1; }
    commit=$(git -C "src/$name" rev-parse mast)
    base=$(git -C "src/$name" merge-base mast "$(newest "$name" "$branch")")
    # An engine that is a fork: what it took from the project it comes from stays there, and only its commit is named.
    range=("$base..mast")
    if from=$(git -C "src/$name" merge-base mast refs/remotes/upstream/main 2> /dev/null) && ! git -C "src/$name" merge-base --is-ancestor "$from" "$base"; then
      range+=("^$from"); base=$base,$from
    fi
    git -C "src/$name" bundle create -q "$PWD/src/engines/$name.bundle" "${range[@]}"
    echo "$name|$(git -C "src/$name" remote get-url origin)|$branch|$base|$commit" >> src/engines.lock
    echo "$name: $(git -C "src/$name" rev-list --count "${range[@]}") commits, $(($(stat -f %z "src/engines/$name.bundle") / 1024)) KB" ;;
  *) sed -n '9,13s/^#   //p' "$0"; exit 1 ;;
  esac
done
