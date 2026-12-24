#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# build.sh [IMAGE]: compiles the .NET samples in this folder with the image's own C# compiler, which Mono for this Mac
# runs, into build/tests/dotnet/. IMAGE is a folder that third_party/wine-mono/build.sh made; without it, the newest.
# NAME.exe is for any processor, NAME-x86.exe and NAME-x64.exe are for one.
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
here=$root/tests/dotnet
out=$root/build/tests/dotnet
image=${1:-$(ls -dt "$root"/build/third_party/mono/wine-mono-[0-9]*/ | head -1)}
image=${image%/}
host=${HOST_MONO:-$root/build/third_party/mono/host/bin/mono}
api=$image/lib/mono/4.8-api
[ -x "$host" ] || { echo "no Mono for this Mac at $host" >&2; exit 1; }
[ -d "$api" ] || api=$image/lib/mono/4.5
mkdir -p "$out"

# gac NAME: the path of an assembly in the image's global cache, the newest version of it.
gac() { ls "$image/lib/mono/gac/$1"/*/"$1.dll" | sort | tail -1; }

# compile NAME PLATFORMS ASSEMBLY...
compile() {
  local name=$1 platforms=$2 platform file references=() assembly
  shift 2
  for assembly in "$@"; do references+=("-r:$(gac "$assembly")"); done
  for platform in $platforms; do
    file=$out/$name-$platform.exe
    [ "$platform" = anycpu ] && file=$out/$name.exe
    # Core is mscorlib and what the compiler finds by name; the wide references come from the global cache.
    "$host" "$image/lib/mono/4.5/csc.exe" -nologo -noconfig -nostdlib -optimize -nowarn:1701,1702 -langversion:latest \
      -platform:"$platform" -r:"$image/lib/mono/4.5/mscorlib.dll" -r:"$(gac System)" -r:"$(gac System.Core)" \
      ${references[@]+"${references[@]}"} -out:"$file" "$here/check.cs" "$here/$name.cs"
    [ ! -f "$here/$name.config" ] || cp "$here/$name.config" "$file.config"
    echo "$file"
  done
}

compile console 'anycpu x86 x64' System.Xml System.Xml.Linq
compile proxies 'x86 x64'
compile forms 'anycpu x86 x64' System.Drawing System.Windows.Forms
compile wpf 'anycpu x86 x64' WindowsBase PresentationCore PresentationFramework System.Xaml
compile speech 'anycpu x86 x64' System.Speech
compile fna 'anycpu x86 x64' WineMono.FNA Microsoft.Xna.Framework Microsoft.Xna.Framework.Game Microsoft.Xna.Framework.Graphics
compile fnamf 'x86 x64'
compile monodx 'x86 x64' System.Drawing System.Windows.Forms Microsoft.DirectX Microsoft.DirectX.Direct3D \
  Microsoft.DirectX.DirectInput Microsoft.DirectX.DirectSound Microsoft.VisualC
