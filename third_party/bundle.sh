#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# third_party/bundle.sh BUILT VERSION: puts what third_party's scripts built in BUILT (build/third_party) into a framework's
# version folder. The Mac's libraries go to Libraries/Bundled, each once, by the name that the others know it by; every one of
# them finds the others beside itself. host/build.sh signs them.
set -euo pipefail
built=$1 version=$2
[ -d "$built/native/lib" ] || { echo "third_party/bundle.sh: $built/native isn't built; run third_party/build.sh" >&2; exit 1; }
mkdir -p "$version/Libraries/Bundled"
for library in "$built"/native/lib/*.dylib; do
  name=$(basename "$(otool -D "$library" | tail -1)")
  [ -e "$version/Libraries/Bundled/$name" ] || cp -L "$library" "$version/Libraries/Bundled/$name"
done
