#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/mods.sh: a mod's DLL with the name of one of Windows' beside a game is the one the game gets, with nothing set, and it
# reaches Mast's own. A copy of Windows' file beside the game isn't taken, nor is a DLL for the other kind of process.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/mods}
rm -rf "${out:?}" && mkdir -p "$out"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none
unset MAST_BRIDGES
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast} bad=0
printf '1 VERSIONINFO\nBEGIN\nBLOCK "StringFileInfo"\nBEGIN\nBLOCK "040904b0"\nBEGIN\nVALUE "CompanyName", "Microsoft Corporation"\nEND\nEND\nBLOCK "VarFileInfo"\nBEGIN\nVALUE "Translation", 0x409, 1200\nEND\nEND\n' > "$out/microsoft.rc"
for c in x86_64:64 i686:32; do
  IFS=: read -r machine bits <<< "$c"; other=i686; [ $bits = 64 ] || other=x86_64
  g="$out/$bits"; mkdir -p "$g"; at=; [ $bits = 64 ] || at=@
  printf 'EXPORTS\nCreateDXGIFactory1=CreateDXGIFactory1_%s\nGetFileVersionInfoSizeA=GetFileVersionInfoSizeA_%s\nmod_asked=mod_asked%s\n' ${at:+@8} ${at:+@8} ${at:+@0} > "$out/$bits.def"
  $machine-w64-mingw32-gcc -O2 -Wall -static tests/processes/mods.c -o "$g/game.exe" || exit 1
  $machine-w64-mingw32-gcc -O2 -shared -static -DDLL tests/processes/mods.c "$out/$bits.def" -o "$g/dxgi.dll" || exit 1
  cp "$g/dxgi.dll" "$g/version.dll"
  $machine-w64-mingw32-windres "$out/microsoft.rc" "$out/$bits.o" && $machine-w64-mingw32-gcc -shared -static "$out/$bits.o" -x c - -o "$g/winmm.dll" <<< 'int one(void) { return 1; }' || exit 1
  $other-w64-mingw32-gcc -shared -static -x c - -o "$g/xinput1_3.dll" <<< 'int one(void) { return 1; }' || exit 1
  $machine-w64-mingw32-gcc -shared -static -x c - -o "$g/plugin.asi" <<< 'int one(void) { return 1; }' || exit 1
  got=$(cd "$g" && perl -e 'alarm 60; exec @ARGV' "$mast" run game.exe 2> "$out/errors" | tr -d '\r')
  want="mod dxgi.dll: the real one is Windows'
mod: plugin loaded
dxgi.dll beside the game
mod version.dll: the real one is Windows'
mod: plugin loaded
version.dll beside the game
winmm.dll Mast's
xinput1_3.dll Mast's
mod: CreateDXGIFactory1
factory 00000000 made
version of kernel32 read
drive type 3, the mod was asked 1 times"
  if [ "$got" = "$want" ]; then echo "mods, $bits bits: a mod's DLLs beside the game are taken, and reach Mast's"; else echo "mods, $bits bits:"; diff <(echo "$want") <(echo "$got"); tail -3 "$out/errors"; bad=1; fi
done
exit $bad
