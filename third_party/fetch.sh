#!/bin/bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# third_party/fetch.sh [NAME...]: fetches the packages of third_party/sources.txt, or only those named, into src/NAME.
# Every file must have the SHA-256 that the list has, and every checkout its commit; nothing is unpacked before that.
# A package that src/ has in that version already is left alone. The archives stay in build/downloads/third_party.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
list=third_party/sources.txt
store=build/downloads/third_party
hash_of() { shasum -a 256 "$1" | cut -d' ' -f1; }
trim() { local s=$1; s=${s#"${s%%[![:space:]]*}"}; printf %s "${s%"${s##*[![:space:]]}"}"; }
wanted() { # NAME: whether the command line asks for it
  [ ${#names[@]} -gt 0 ] || return 0
  local n; for n in "${names[@]}"; do [ "$n" != "$1" ] || return 0; done
  return 1
}
get() { # URL HASH FILE
  if [ ! -f "$3" ] || [ "$(hash_of "$3")" != "$2" ]; then
    mkdir -p "$(dirname "$3")"
    curl -fsSL --proto '=https' --retry 3 -o "$3.part" "$1"
    local h; h=$(hash_of "$3.part")
    if [ "$h" != "$2" ]; then echo "$1: SHA-256 $h, not $2" >&2; mv "$3.part" "$3.wrong"; exit 1; fi
    mv "$3.part" "$3"
  fi
}
names=("$@")
while IFS='|' read -r name version kind url hash licence; do
  name=$(trim "$name")
  case $name in ''|'#'*) continue;; esac
  wanted "$name" || continue
  version=$(trim "$version") kind=$(trim "$kind") url=$(trim "$url") hash=$(trim "$hash")
  dir="src/$name"
  mark="$store/$name/.have-$(printf %s "$url" | shasum -a 256 | cut -c1-16)"
  file="$store/$name/$(basename "$url")"
  if [ -f "$mark" ] && [ "$(cat "$mark")" = "$hash" ] && [ -d "$dir" ] && { [ $kind != file ] || [ -f "$dir/$(basename "$file")" ]; }; then continue; fi
  echo "$name $version"
  mkdir -p "$store/$name"
  case $kind in
    file) get "$url" "$hash" "$file"; mkdir -p "$dir"; cp "$file" "$dir/";;
    archive|flat)
      get "$url" "$hash" "$file"
      new="$root/$dir.new"
      if [ -e "$new" ]; then rm -r "${root:?}/src/${name:?}.new"; fi
      mkdir -p "$new"
      case $file in
        *.zip) unzip -q "$file" -d "$new";;
        *) if [ $kind = flat ]; then tar -xf "$file" -C "$new"; else tar -xf "$file" -C "$new" --strip-components 1; fi;;
      esac
      if [ -e "$dir" ]; then rm -r "${root:?}/src/${name:?}"; fi
      mv "$new" "$dir";;
    git)
      mkdir -p "$dir"
      [ -d "$dir/.git" ] || git -C "$dir" init -q
      git -C "$dir" fetch -q --depth 1 "$url" "$hash"
      git -C "$dir" checkout -q --detach "$hash"
      [ "$(git -C "$dir" rev-parse HEAD)" = "$hash" ];;
    *) echo "$name: kind $kind?" >&2; exit 1;;
  esac
  printf %s "$hash" > "$mark"
done < "$list"
