#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/options.sh: what a person can set for a game beside its engine, see app/CORE.md: variables, DLL overrides, arguments,
# the program to start, the version of Windows, the processors, and how it is shown. The games are started as Steam starts them.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/options}
rm -rf "${out:?}" && mkdir -p "$out/lib/One/bin" "$out/lib/Two" "$out/app" "$out/home"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES="$out/app/choices.conf"
export MAST_FULL_SCREEN=window OPTIONS_TEST=1
unset MAST_BRIDGES MTL_HUD_ENABLED
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
lib=$(realpath "$out/lib") log="$HOME/Library/Logs/Mast/game.exe-display.log" bad=0 got=
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/processes/options.c -o "$out/start.exe" || exit 1
play() { got=$(cd "$out" && perl -e 'alarm 60; exec @ARGV' "$mast" run start.exe start "$@" 2> "$out/errors" | tr -d '\r'); }
says() { grep -qxF -- "$2" <<< "$got" || { echo "$bits $1: no '$2', but '$(grep -F -- "${2%% *}" <<< "$got" | head -2 | tr '\n' '|')' $(tail -1 "$out/errors")"; bad=1; }; }
all=$(sysctl -n hw.logicalcpu)
for c in x86_64:64 i686:32; do
  IFS=: read -r machine bits <<< "$c"
  $machine-w64-mingw32-gcc -O2 -Wall -static tests/processes/options.c -o "$out/lib/One/bin/game.exe" || exit 1
  cp "$out/lib/One/bin/game.exe" "$out/lib/One/bin/other one.exe"; cp "$out/lib/One/bin/game.exe" "$out/lib/Two/two.exe"
  $machine-w64-mingw32-gcc -O2 -shared -static -DDLL tests/processes/options.c -o "$out/lib/One/bin/own.dll" || exit 1
  for d in version winhttp kernel32; do cp "$out/lib/One/bin/own.dll" "$out/lib/One/bin/$d.dll"; done
  one='D:\lib\One\bin\game.exe' two='D:\lib\Two\two.exe'

  printf 'choices 1\nlibrary %s\n' "$lib" > "$MAST_CHOICES"
  play "$one" "a b"
  says usual "arguments [a b]"; says usual "OPTION_A="; says usual "windows 10.0.26200 0 , 10.0.26200 , 6658000a, eight 1"; says usual "cores $all $(printf %x $(((1 << all) - 1)))"
  says usual "winhttp.dll the game's"; says usual "own.dll the game's"; says usual "winhttp.dll with its folder the game's"

  printf 'choices 1\nlibrary %s\n\ngame\nvariable OPTION_A=for all\nvariable OPTION_B=2\nwindows 7\ncores 4\narguments -all\n\ngame %s/One\nvariable OPTION_A=one = "1"\nwithout OPTION_B\narguments -path "C:\\My Games" -x\nset DXVK_TEST=1\noverride winhttp=n,b\noverride version.dll=n\noverride own=d\noverride winmm=n,b\noverride kernel32=n\nscreen 1600x900\n' "$lib" "$lib" > "$MAST_CHOICES"
  play "$one" given
  says set 'arguments [given] [-path] [C:\My Games] [-x]'; says set 'OPTION_A=one = "1"'; says set "OPTION_B="; says set "DXVK_TEST="
  says set "windows 6.1.7601 1 Service Pack 1, 6.1.7601 Service Pack 1, 1db10106, eight 0"; says set "cores 4 f"; says set "NUMBER_OF_PROCESSORS=4"
  says set "screen 1600 x 900, 1600 x 900, listed 1"
  says set "winhttp.dll the game's"; says set "version.dll the game's"; says set "own.dll none"; says set "winmm.dll Mast's"; says set "kernel32.dll Mast's"
  play "$two"
  says "all games" "arguments [-all]"; says "all games" "OPTION_A=for all"; says "all games" "OPTION_B=2"; says "all games" "windows 6.1.7601 1 Service Pack 1, 6.1.7601 Service Pack 1, 1db10106, eight 0"
  # What a game starts gets the arguments from the game, and no more of them.
  play "$one" start "$two"
  got=$(cd "$out" && printf 'choices 1\nlibrary %s\n\ngame\narguments again\n' "$lib" > "$MAST_CHOICES"; perl -e 'alarm 60; exec @ARGV' "$mast" run start.exe start "$one" start "$two" 2> "$out/errors" | tr -d '\r')
  says "a game's own child" "arguments [again]"

  printf 'choices 1\nlibrary %s\n\ngame\nwindows 7\ncores 2\n\ngame %s/One\nstart bin/other one.exe\nwindows default\ncores default\noverride winhttp=b\noverride own=b,n\n' "$lib" "$lib" > "$MAST_CHOICES"
  play "$one" given
  says "another program" "program other one.exe"; says "another program" "arguments [given]"; says "another program" "windows 10.0.26200 0 , 10.0.26200 , 6658000a, eight 1"
  says "another program" "winhttp.dll with its folder Mast's"; says "another program" "own.dll the game's"
  printf 'choices 1\nlibrary %s\n\ngame %s/One\nstart ../Two/two.exe\n' "$lib" "$lib" > "$MAST_CHOICES"
  play "$one"; says "outside of the game" "program game.exe"

  # Each block: d or z, whether new ones have anything in them; a or n, whether a freed one is given out again; l or k, whether it lost
  # its contents; and h, whether they are high.
  for m in "zeroed z..." "kept .nk." "high ...h"; do
    printf 'choices 1\nlibrary %s\n\ngame %s/One\nmemory %s\n' "$lib" "$lib" "${m% *}" > "$MAST_CHOICES"
    play "$one"
    grep -qE "^memory( ${m#* }){8}, 0 wrong, 1$" <<< "$got" || { echo "$bits memory ${m% *}: $(grep ^memory <<< "$got")"; bad=1; }
  done
  printf 'choices 1\n' > "$MAST_CHOICES"; play "$one"
  grep -qE "^memory( da..){3} .{4}( da..){3} .{4}, 0 wrong, 1$" <<< "$got" || { echo "$bits memory: $(grep ^memory <<< "$got")"; bad=1; }

  rm -f "$log"
  printf 'choices 1\nlibrary %s\n\ngame\nscreen 1600x900\ndisplay full\npriority low\nlog yes\n' "$lib" > "$MAST_CHOICES"
  play "$one" window
  says "full screen" "window 0: 1600 x 900"
  grep -q "fills the screen, 1600 x 900" "$log" 2> /dev/null || { echo "$bits log: $(tail -3 "$log" 2>&1 | tr '\n' '|')"; bad=1; }
  for l in "screen 1600x900" "display full" "priority low"; do grep -qxF "$l" "$out/app/last-game.conf" || { echo "$bits: last-game.conf has no '$l'"; bad=1; }; done
  rm -f "$log"
done
[ $bad = 0 ] && echo "options: passed" || { echo "options: failed"; exit 1; }
