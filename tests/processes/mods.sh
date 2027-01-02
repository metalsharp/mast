#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/mods.sh: a mod's DLL with the name of one of Windows' beside a game is the one the game gets, with nothing set, and it
# reaches Mast's own. A copy of Windows' file beside the game isn't taken, nor is a DLL for the other kind of process. With each order that a
# person can choose for it, the mod's DLL still reaches Mast's own and not itself, and Mast's makes its objects.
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
  usual=$got
  if [ "$got" = "$want" ]; then echo "mods, $bits bits: a mod's DLLs beside the game are taken, and reach Mast's"; else echo "mods, $bits bits:"; diff <(echo "$want") <(echo "$got"); tail -3 "$out/errors"; bad=1; fi
  # An add-on of ReShade's needs a package that the game doesn't: it is got before the game starts, by who asked for that alone. No server answers here.
  a="$out/addon$bits"; mkdir -p "$a"; $machine-w64-mingw32-gcc -O2 -x c - -o "$a/game.exe" <<< 'int main(void) { return 7; }' || exit 1
  printf 'LIBRARY MSVCP140.dll\nEXPORTS\n_Xtime_get_ticks\n' > "$out/p.def"; $machine-w64-mingw32-dlltool -d "$out/p.def" -l "$out/p.a"
  $machine-w64-mingw32-gcc -shared -static -x c - -x none "$out/p.a" -o "$a/mod.addon$bits" <<< '__declspec(dllimport) int _Xtime_get_ticks(void); int one(void) { return _Xtime_get_ticks(); }' || exit 1
  cp "$a/mod.addon$bits" "$a/other.addon$([ $bits = 64 ] && echo 32 || echo 64)"
  for get in 1 0; do
    perl -e 'alarm 60; exec @ARGV' env MAST_GET_RUNTIMES=$get MAST_DOWNLOADS=http://127.0.0.1:1 "$mast" run "$a/game.exe" 2> "$out/errors"; code=$?
    asked=$(grep -c 'downloading Microsoft Visual C++ 2015-2022' "$out/errors")
    if [ $code = 7 ] && [ "$asked" = $get ]; then echo "mods, $bits bits: what an add-on needs is $([ $get = 1 ] && echo 'asked for' || echo 'left alone'), and the game starts"; else echo "mods, $bits bits: an add-on's package, $get: code $code, asked $asked times"; tail -3 "$out/errors"; bad=1; fi
  done
  # A mod whose setup would have renamed Windows' DLL asks for that by its new name, and gets Mast's, unless there is a file of that name.
  r="$out/real$bits"; mkdir -p "$r"; $machine-w64-mingw32-gcc -O2 -x c - -o "$r/game.exe" <<'C' || exit 1
#include <windows.h>
#include <stdio.h>
int main(void) {
    HMODULE m = LoadLibraryA("dinput8_real.dll"); char at[MAX_PATH] = "";
    if (m) GetModuleFileNameA(m, at, sizeof at);
    printf("%s %d %d %d\n", at, GetProcAddress(m, "DirectInput8Create") != 0, LoadLibraryA("XInput1_3_real.dll") == GetModuleHandleA("xinput1_3.dll"), LoadLibraryA("other_real.dll") != 0);
    return 0;
}
C
  got=$("$mast" run "$r/game.exe" 2> /dev/null | tr -d '\r'); cp "$g/plugin.asi" "$r/dinput8_real.dll"; got="$got
$("$mast" run "$r/game.exe" 2> /dev/null | tr -d '\r')"
  if [ "$(tr 'A-Z' 'a-z' <<< "$got")" = 'c:\windows\system32\dinput8.dll 1 1 0
d:\dinput8_real.dll 0 1 0' ]; then echo "mods, $bits bits: a mod that looks for a renamed DLL gets Mast's"; else echo "mods, $bits bits: a renamed DLL: $got"; bad=1; fi
  # The orders count for a program that another starts.
  $machine-w64-mingw32-gcc -O2 -static tests/processes/options.c -o "$out/start.exe" || exit 1; out=$(realpath "$out")
  for order in n n,b b b,n; do
    printf 'choices 1\nlibrary %s\n\ngame\noverride dxgi=%s\noverride version=%s\noverride d3d11=%s\n' "$out" $order $order $order > "$out/choices.conf"
    got=$(cd "$out" && MAST_CHOICES="$out/choices.conf" perl -e 'alarm 60; exec @ARGV' "$mast" run start.exe start 'D:\'$bits'\game.exe' 2> "$out/errors" | tr -d '\r')
    case $order in
      n*) want=$usual ;;
      *) want=$(printf '%s\n' "dxgi.dll Mast's" "version.dll Mast's" "winmm.dll Mast's" "xinput1_3.dll Mast's" "factory 00000000 made" "version of kernel32 read" "drive type 3, the mod was asked -1 times") ;;
    esac
    if [ "$got" = "$want" ]; then echo "mods, $bits bits, override $order: works"; else echo "mods, $bits bits, override $order:"; diff <(echo "$want") <(echo "$got") | head -20; tail -3 "$out/errors"; bad=1; fi
  done
done
exit $bad
