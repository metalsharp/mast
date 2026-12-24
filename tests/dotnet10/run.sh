#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/dotnet10/run.sh: Microsoft's .NET 10 Desktop runtime for x64 and x86, installed in Mast by its own installers without a
# window, and programs on it: what the core library asks of Windows, a window of Windows Forms and one of WPF, in both widths.
# The installers aren't in the repository: windowsdesktop-runtime-10*-win-x64.exe and -x86.exe from https://dotnet.microsoft.com go
# into build/downloads/dotnet10. Mono's compiler, which src/wine-mono's build leaves, makes the programs. MAST names another mast.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD out=$PWD/build/tests/dotnet10 from=$PWD/build/downloads/dotnet10
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
mono=build/third_party/mono/host/bin/mono
compiler=$(ls -d build/third_party/mono/wine-mono-[0-9]*/lib/mono/4.5/csc.exe 2>/dev/null | tail -1)
[ -x "$mono" ] && [ -n "$compiler" ] || { echo "dotnet10: Mono's compiler isn't built"; exit 1; }
rm -rf "$out" && mkdir -p "$out/apps"
export MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none MAST_BUNDLES="$out/bundles" MAST_AGENTS="$out/agents" \
  MAST_ALERT_LOG="$out/alerts" MAST_FULL_SCREEN=window MAST_PASTEBOARD="mast.test.dotnet10$$" MAST_DOCK_LOG="$out/dock" TZ=Europe/Berlin
failed=0
limited() { perl -e 'alarm shift; exec @ARGV' "$@"; }

install() { # x64|x86
  local setup
  setup=$(ls "$from"/windowsdesktop-runtime-10*-win-"$1".exe 2>/dev/null | tail -1)
  [ -n "$setup" ] || { echo "dotnet10: no installer for $1 in build/downloads/dotnet10"; return 1; }
  MAST_CONTAINERS="$out/$1" MAST_TRANSLATIONS="$out/translations-$1" limited 180 "$mast" run "$setup" /install /quiet /norestart > "$out/install-$1.txt" 2>&1
}
install x64 & first=$!
install x86 & second=$!
wait $first || { echo "x64: the installer FAILED, see $out/install-x64.txt"; exit 1; }
wait $second || { echo "x86: the installer FAILED, see $out/install-x86.txt"; exit 1; }
echo "both installers: passed"

shared=$(ls -d "$out"/x64/*/"Program Files/dotnet/shared")
core=() desktop=()
for f in "$shared"/Microsoft.NETCore.App/*/{System*,netstandard,Microsoft.Win32*}.dll; do case $f in *Native*) ;; *) core+=("-r:$f") ;; esac; done
for f in "$shared"/Microsoft.WindowsDesktop.App/*/*.dll; do if file "$f" | grep "Mono/.Net" > /dev/null; then desktop+=("-r:$f"); fi; done
for n in core forms wpf; do
  use=("${core[@]}") framework=Microsoft.NETCore.App
  [ $n = core ] || { use+=("${desktop[@]}"); framework=Microsoft.WindowsDesktop.App; }
  "$mono" "$compiler" -nologo -unsafe -noconfig -nostdlib -optimize -langversion:latest -nowarn:1701,1702,8632 -t:exe "${use[@]}" -out:"$out/apps/$n.dll" "tests/dotnet10/$n.cs"
  echo "{\"runtimeOptions\":{\"tfm\":\"net10.0\",\"framework\":{\"name\":\"$framework\",\"version\":\"10.0.0\"}}}" > "$out/apps/$n.runtimeconfig.json"
done

for width in x64 x86; do
  container=$(ls -d "$out/$width"/*/)
  program="$container/Program Files/dotnet/dotnet.exe"
  [ -f "$program" ] || program="$container/Program Files (x86)/dotnet/dotnet.exe"
  for n in core forms wpf; do
    code=0
    MAST_CONTAINERS="$out/$width" MAST_TRANSLATIONS="$out/translations-$width" limited 90 "$mast" run --in "$out/apps" --container "$(basename "$container")" "$program" "E:\\$n.dll" > "$out/$n-$width.txt" 2>&1 || code=$?
    if [ $code = 0 ]; then echo "$n, $width: passed"; else echo "$n, $width: FAILED with $code"; grep -v ApplePersistence "$out/$n-$width.txt" | tail -12; failed=$((failed + 1)); fi
    [ $n = core ] || { [ -s "$out/apps/$n.png" ] && mv "$out/apps/$n.png" "$out/$n-$width.png"; } || { echo "$n, $width: made no picture"; failed=$((failed + 1)); }
  done
done
[ $failed = 0 ] && echo "dotnet10: passed" || { echo "dotnet10: $failed FAILED"; exit 1; }
