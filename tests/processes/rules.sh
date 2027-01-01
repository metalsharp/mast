#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/rules.sh: Mast's own rules for games reach the game that Steam starts, by its number, and one that another launcher
# starts, by its program; a person's choices come before them, and can turn them off. docs/games.md has the rules' words.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/rules}
rm -rf "${out:?}" && mkdir -p "$out/app" "$out/lib/steamapps/common/Ring/Game" "$out/lib/steamapps/common/Other" "$out/Program Files/Shop"
out=$(realpath "$out")
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/processes/rules.c -o "$out/start.exe" || exit 1
common=$out/lib/steamapps/common
for f in "Ring/Game/protected.exe" "Ring/Game/ring.exe" "Ring/Game/other.exe" "Other/alone.exe" "Other/plain.exe"; do cp "$out/start.exe" "$common/$f"; done
cp "$out/start.exe" "$out/Program Files/Shop/shop.exe"
# Two programs with one name, an old one for 32 bits and a new one.
mkdir -p "$common/Old" "$common/New"
i686-w64-mingw32-gcc -O2 -Wall -static tests/processes/rules.c -o "$common/Old/Twice.exe" && cp "$out/start.exe" "$common/New/Twice.exe" || exit 1
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES="$out/app/choices.conf" MAST_RULES="$out/games.conf"
unset MAST_BRIDGES MULLION_CONFIG
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast} last="$out/app/last-game.conf" bad=0
# Starts a program as Steam does, and compares what it says: its name, its arguments and a variable.
expect() { # WHAT NUMBER PATH WANTED
  rm -f "$last"; find "$MAST_CONTAINERS" -name ran.txt -delete 2>/dev/null
  (cd "$out" && perl -e 'alarm 60; exec @ARGV' "$mast" run start.exe start "$2" "$3" > "$out/log" 2>&1) || { echo "$1: exit $?: $(tail -1 "$out/log")"; bad=1; }
  local got; got=$(cat "$MAST_CONTAINERS"/*/ran.txt 2>/dev/null)
  [ "$got" = "$4" ] || { echo "$1: '$got', not '$4'"; bad=1; }
}
has() { grep -qxF "$2" "$last" 2>/dev/null || { echo "$1: no line '$2': $(tr '\n' '|' < "$last" 2>/dev/null)"; bad=1; }; }
lacks() { ! grep -q "$2" "$last" 2>/dev/null || { echo "$1: a line with '$2'"; bad=1; }; }
file() { [ "$(cat "$common/Ring/settings.ini" 2>/dev/null | tr -d '\r' | tr '\n' '|')" = "$2" ] || { echo "$1: the game's file has $(cat "$common/Ring/settings.ini")"; bad=1; }; }
start='D:\lib\steamapps\common'

printf 'games 1\n# a remark\n\ngame The Ring\nsteam 77\ninstead protected.exe Game/ring.exe\ninstead other.exe Game/missing.exe\narguments -rule 1\nvariable SteamDeck=1\nset MULLION_CONFIG=a.b=1\nedit settings.ini\tLog=Off\tLog=Default\t[Settings]|Log=Default|\nedit ../out.ini\tA\tB\tC\n\ngame Alone\nprogram ALONE.exe\nvariable SteamDeck=2\n\ngame Twice\nprogram32 twice.exe\nvariable SteamDeck=3\n' > "$MAST_RULES"
expect "by Steam's number" 77 "$start\\Ring\\Game\\protected.exe" "ring.exe|-own -rule 1|1"
has "by Steam's number" "rule The Ring"; has "by Steam's number" "set MULLION_CONFIG=a.b=1"
file "a file that wasn't there" "[Settings]|Log=Default|"
[ ! -e "$common/out.ini" ] || { echo "a rule wrote outside of the game's folder"; bad=1; }
printf '[Settings]\nA=1\nLog=Off ; Off or Default\nB=2' > "$common/Ring/settings.ini"
expect "what a rule names isn't there" 77 "$start\\Ring\\Game\\other.exe" "other.exe|-own -rule 1|1"
file "one line changed" "[Settings]|A=1|Log=Default ; Off or Default|B=2"
expect "another number" 78 "$start\\Ring\\Game\\protected.exe" "protected.exe|-own|none"
expect "by its program" 0 "$start\\Other\\alone.exe" "alone.exe|-own|2"
expect "by its program, one of 32 bits" 0 "$start\\Old\\Twice.exe" "Twice.exe|-own|3"
expect "its newer version, which has the same name" 0 "$start\\New\\Twice.exe" "Twice.exe|-own|none"
expect "a shop that a game started" 77 'D:\Program Files\Shop\shop.exe' "shop.exe|-own|none"

printf 'choices 1\nlibrary %s\n\ngame\nset MULLION_CONFIG=c.d=2\narguments -all\n\ngame %s/Ring\narguments -mine\nvariable SteamDeck=9\n' "$common" "$common" > "$MAST_CHOICES"
expect "a person's own come first" 77 "$start\\Ring\\Game\\protected.exe" "ring.exe|-own -rule 1 -mine|9"
has "a person's own" "set MULLION_CONFIG=a.b=1;c.d=2"
# The same with a '/' after the game's folder, as a person may write it by hand (issue 181).
printf 'choices 1\nlibrary %s\n\ngame %s/Ring/\narguments -mine\nvariable SteamDeck=9\n' "$common" "$common" > "$MAST_CHOICES"
expect "a folder with a '/' at its end" 77 "$start\\Ring\\Game\\protected.exe" "ring.exe|-own -rule 1 -mine|9"
# A game of another launcher's by its folder alone, without a library, as Battle.net's are (issue 181).
printf 'choices 1\n\ngame %s/Program Files/Shop/\nvariable SteamDeck=8\nset MTL_HUD_ENABLED=1\n' "$out" > "$MAST_CHOICES"
expect "a game by its folder alone, without a library" 0 'D:\Program Files\Shop\shop.exe' "shop.exe|-own|8"
has "a game by its folder alone" "set MTL_HUD_ENABLED=1"
printf 'choices 1\nlibrary %s\n\ngame\nset MULLION_CONFIG=c.d=2\narguments -all\n\ngame %s/Ring\narguments -mine\nvariable SteamDeck=9\n' "$common" "$common" > "$MAST_CHOICES"
printf 'start Game/other.exe\n' >> "$MAST_CHOICES"
expect "a person's program" 77 "$start\\Ring\\Game\\protected.exe" "other.exe|-own -rule 1 -mine|9"
printf 'choices 1\nlibrary %s\n\ngame\n\ngame %s/Ring\nrules off\n' "$common" "$common" > "$MAST_CHOICES"
expect "turned off for a game" 77 "$start\\Ring\\Game\\protected.exe" "protected.exe|-own|none"; lacks "turned off" "^rule"
expect "another game's stay" 0 "$start\\Other\\alone.exe" "alone.exe|-own|2"
printf 'choices 1\n\ngame\nrules off\n' > "$MAST_CHOICES"
expect "turned off for all" 0 "$start\\Other\\alone.exe" "alone.exe|-own|none"
MAST_CHOICES=none expect "no choices, as in tests" 77 "$start\\Ring\\Game\\protected.exe" "protected.exe|-own|none"

# The rules that ship: each has a name and a way to find its game, and only words that the core knows.
awk 'function end() { if (name != "" && !how) { print "no steam or program: " name; bad = 1 } }
  NR == 1 { if ($0 != "games 1") bad = 1; next } /^#/ || $0 == "" { next }
  $1 == "game" { end(); name = $0; how = 0; if (seen[$0]++) { print "twice: " $0; bad = 1 } next }
  $1 == "steam" { how = 1; if ($2 !~ /^[0-9]+$/ || number[$2]++) { print "number: " $0; bad = 1 } next }
  $1 == "program" || $1 == "program32" { how = 1; next }
  $1 !~ /^(bridges|set|variable|without|override|arguments|windows|cores|priority|screen|display|retina|memory|instead|edit|offline|anticheat)$/ { print "word: " $0; bad = 1 }
  END { end(); exit bad }' resources/games.conf || bad=1
[ $bad = 0 ] && echo "rules: passed" || { echo "rules: failed"; exit 1; }
