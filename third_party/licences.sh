#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# third_party/licences.sh FOLDER: puts into FOLDER the licence texts and notices of everything that Mast.framework contains and
# others wrote, beside third_party_licensing.md, which lists it. The engines' are in their folders in Bridges. A checkout without the sources
# of Mono or Rattle takes the folder that a release's archive for developers has: build/licences, or what MAST_LICENCES names.
set -euo pipefail
cd "$(dirname "$0")/.."
to=$1 given=${MAST_LICENCES:-$PWD/build/licences}
if [ -d src/lkd ]; then
  (cd src/lkd && find LICENSE NOTICE lkd -name NOTICE -o -name LICENSE) | while IFS= read -r file; do
    mkdir -p "$to/lkd/$(dirname "$file")" && cp "src/lkd/$file" "$to/lkd/$file"
  done
fi
if [ ! -d src/wine-mono ] || [ ! -e src/mast-rattle/LICENSE ]; then
  [ -d "$given" ] || { echo "third_party/licences.sh: error: neither src/wine-mono and src/mast-rattle are there nor $given" >&2; exit 1; }
  mkdir -p "$to" && cp -R "$given/." "$to/"
  exit 0
fi
mkdir -p "$to/native" "$to/wine-mono" "$to/rattle" "$to/blood"
cp LICENSE "$to/"
# The page without what only leads to other files of the repository: its picture and the lines to other pages.
awk '/^<picture>/ { skip = 1 } !skip && !/^<sub>/ && !/^← / { print } /^<\/picture>/ { skip = 0 }' third_party_licensing.md | cat -s > "$to/third_party_licensing.md"
cp -R third_party/licenses/. "$to/native/"
cp third_party/LICENSES-native.md "$to/native/README.md"
cp third_party/wine-mono/LICENSES.md "$to/wine-mono/README.md"
cp readers/licences/* "$to/blood/"
# FROM TO ARGUMENTS-OF-FIND...: the files, in the folders where they were.
texts() {
  local from=$1 under=$2; shift 2
  [ -d "$from" ] || { echo "third_party/licences.sh: $from isn't there" >&2; exit 1; }
  (cd "$from" && find . "$@" -type f \( -iname "LICEN[SC]E*" -o -iname "*.LICENSE" -o -iname "COPYING*" -o -iname "NOTICE*" \
    -o -iname "THIRD-PARTY*" -o -iname "PATENTS*" \) -print0) | while IFS= read -r -d '' file; do
    mkdir -p "$under/$(dirname "$file")" && cp "$from/$file" "$under/$file"
  done
}
texts src/wine-mono "$to/wine-mono" -maxdepth 6 -not -path "*/test*/*"
texts src/mast-rattle/rattle/library "$to/rattle/rattle/library" -maxdepth 6
texts src/mast-rattle/x86-model "$to/rattle/x86-model" -maxdepth 4
for file in LICENSE NOTICE rattle/LICENSE rattle/NOTICE antt/LICENSE antt/NOTICE.md; do mkdir -p "$to/rattle/$(dirname $file)"; cp "src/mast-rattle/$file" "$to/rattle/$file"; done
