#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/launching/run.sh: a program opened where it lies gets an app of the Mac's, which goes when the program does and doesn't come back
# after a person took it away, until the program is a new one. Launchers' games get apps too, that start through the launcher.
# See host/bundles.m, host/launchers.m and host/app.m. Everything is in folders of the test's own, and launchd isn't told of any.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/launching}
rm -rf "${out:?}" && mkdir -p "$out/Downloads" "$out/Other"
out=$(realpath "$out")
export MAST_CONTAINERS="$out/containers" MAST_BUNDLES="$out/apps" MAST_AGENTS="$out/agents" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches"
export MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none MAST_APP_LOG="$out/app.log" MAST_NO_TRASH=1 MAST_TRASH="$out/Trash" MAST_BUNDLES_LOG="$out/bundles.log"
framework=${MAST_FRAMEWORK:-$(cd "$(dirname "${MAST:-$PWD/build/mast.framework/Helpers/mast}")/.." && pwd)}
mast=$framework/Helpers/mast app=${MAST_APP:-$(dirname "$framework")/Mast.app}/Contents/MacOS/Mast bad=0
fail() { echo "FAIL: $*"; bad=1; }
says() { [ -d "$MAST_BUNDLES/$2.app" ] || fail "$1: no app $2: $(ls "$MAST_BUNDLES" 2>/dev/null | tr '\n' '|')"; }
none() { [ ! -d "$MAST_BUNDLES/$2.app" ] || fail "$1: the app $2 is there"; }
opens() { rm -f "$MAST_APP_LOG"; MAST_APP_OPEN="$1" MAST_OPEN_ANSWER="${2:-open}" perl -e 'alarm 60; exec { $ARGV[0] } @ARGV' "$app" || fail "Mast.app ended with $?"; }
key() { plutil -extract "$2" raw "$MAST_BUNDLES/$1.app/Contents/Info.plist" 2> /dev/null; }

build() { # NAME PRODUCT
  printf '1 ICON "%s"\n1 VERSIONINFO\nBEGIN\nBLOCK "StringFileInfo"\nBEGIN\nBLOCK "040904b0"\nBEGIN\nVALUE "ProductName", "%s"\nEND\nEND\nEND\n' "$out/icon.ico" "$2" > "$out/$1.rc"
  x86_64-w64-mingw32-windres "$out/$1.rc" "$out/$1.o" && x86_64-w64-mingw32-gcc -O2 -Wall -static -mwindows tests/launching/game.c "$out/$1.o" -o "$out/$1.exe" -ldinput8 -ldxguid || exit 1
}
python3 - "$out/icon.ico" <<'PY'
import struct, sys, zlib
n = 256
rows = b''.join(b'\0' + bytes((x, y, 160, 255)[c] for x in range(n) for c in range(4)) for y in range(n))
part = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
png = b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + part(b'IDAT', zlib.compress(rows)) + part(b'IEND', b'')
open(sys.argv[1], 'wb').write(struct.pack('<HHH', 0, 1, 1) + struct.pack('<BBBBHHII', 0, 0, 0, 0, 1, 32, len(png), 22) + png)
PY
build game "Test Game"; build setup "Other Program"

# A downloaded program: asked about once, and its app has its name, its icon and what it is.
download() { rm -f "$2"; cp "$1" "$2"; xattr -w com.apple.quarantine '0081;65000000;Test Browser;11111111-2222-3333-4444-555555555555' "$2"; }
game=$out/Downloads/game.exe
download "$out/game.exe" "$game"
opens "$game" cancel
grep -q "^refused" "$MAST_APP_LOG" && ! grep -q "^started" "$MAST_APP_LOG" || fail "a program that was refused: $(cat "$MAST_APP_LOG")"
none refused "Test Game"
opens "$game"
grep -q "^unsigned" "$MAST_APP_LOG" && grep -q "^ended 0" "$MAST_APP_LOG" && grep -q "^app 0" "$MAST_APP_LOG" || fail "the first start: $(cat "$MAST_APP_LOG")"
says first "Test Game"
[ "$(key "Test Game" MastProgram)" = "$game" ] && [ "$(key "Test Game" MastGame)" = true ] && [ "$(key "Test Game" MastKind)" = own ] || fail "the app's facts"
[ "$(sips -g pixelWidth "$MAST_BUNDLES/Test Game.app/Contents/Resources/icon.icns" 2> /dev/null | awk '/pixelWidth/ {print $2}')" -ge 256 ] || fail "the app's icon"
codesign --verify --strict "$MAST_BUNDLES/Test Game.app" || fail "the app's signature"
opens "$game"
! grep -q "signed" "$MAST_APP_LOG" || fail "asked again"
grep -q "Downloads" "$MAST_AGENTS/framework.mast.apps.plist" || fail "the folder isn't watched"

# As the Finder does it: the file comes as an event, ahead of the app's own start.
if ! plutil -extract CFBundleDocumentTypes raw "${app%/MacOS/*}/Info.plist" > /dev/null 2>&1; then
  echo "launching: this Mast.app leaves programs to another, as the one for tests of the build for Rosetta 2 does: not opened as the Finder does it"
elif launchctl print "gui/$(id -u)" > /dev/null 2>&1; then
  for f in "$game"; do
    rm -f "$MAST_APP_LOG"
    set --; for v in MAST_CONTAINERS MAST_BUNDLES MAST_AGENTS MAST_TRANSLATIONS MAST_CACHES MAST_AUDIO MAST_LOGS MAST_CHOICES MAST_APP_LOG MAST_NO_TRASH MAST_TRASH MAST_BUNDLES_LOG; do set -- "$@" --env "$v=${!v}"; done
    perl -e 'alarm 60; exec @ARGV' open -n -g -W "$@" --env MAST_OPEN_ANSWER=open -a "${app%/Contents/*}" "$f"
    grep -q "^started" "$MAST_APP_LOG" && grep -q "^ended 0" "$MAST_APP_LOG" || fail "opened as the Finder does it: $(cat "$MAST_APP_LOG" 2> /dev/null)"
  done
fi

# The app starts it.
rm -f "$game.log" "$MAST_APP_LOG"; perl -e 'alarm 60; exec { $ARGV[0] } @ARGV' "$MAST_BUNDLES/Test Game.app/Contents/MacOS/mast-stub"
[ "$(tr -d '\r' < "$game.log")" = "[]" ] || fail "the app didn't start the program: $(cat "$MAST_APP_LOG")"

# Moved, it keeps an app; deleted, it has none.
mv "$game" "$out/Other/game.exe"; "$mast" apps update
[ "$(key "Test Game" MastProgram)" = "$out/Other/game.exe" ] || fail "the app of a program that was moved: $(key "Test Game" MastProgram)"
rm "$out/Other/game.exe"; "$mast" apps update
none deleted "Test Game"
[ ! -e "$MAST_AGENTS/framework.mast.apps.plist" ] || fail "launchd still watches: $(cat "$MAST_AGENTS/framework.mast.apps.plist")"

# Taken away by a person, the app stays away, but for a new download.
download "$out/game.exe" "$game"; opens "$game"; says again "Test Game"
rm -r "$MAST_BUNDLES/Test Game.app"; opens "$game"; none "taken away" "Test Game"
"$mast" apps update; none "taken away, later" "Test Game"
sleep 1; download "$out/game.exe" "$game"; opens "$game"; says "a new download" "Test Game"

# An installer gets none, nor does a program that lies in a container.
download "$out/setup.exe" "$out/Downloads/other-setup.exe"; opens "$out/Downloads/other-setup.exe"; none installer "Other Program"

# Steam's games, in its own library and in one on another letter. steam.exe is the test's program here.
id=$("$mast" run "$out/setup.exe"; "$mast" containers | awk '{print $1}' | while read -r i; do [ -d "$MAST_CONTAINERS/$i" ] && echo "$i"; done | tail -1)
place=$MAST_CONTAINERS/$id steam="$MAST_CONTAINERS/$id/Program Files (x86)/Steam" library=$out/Library
mkdir -p "$steam/steamapps/common/First" "$library/steamapps/common/Second Game/bin" "$library/steamapps/common/Steamworks Shared"
cp "$out/setup.exe" "$steam/steam.exe"; cp "$out/game.exe" "$library/steamapps/common/Second Game/bin/secondgame.exe"
printf 'H\t\t%s\n' "$library" >> "$place/.mast.grants"
printf '"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"C:\\\\Program Files (x86)\\\\Steam"\n\t}\n\t"1"\n\t{\n\t\t"path"\t\t"H:\\\\Library"\n\t\t"apps" { "20" "1" }\n\t}\n}\n' > "$steam/steamapps/libraryfolders.vdf"
manifest() { printf '"AppState"\n{\n\t"appid"\t\t"%s"\n\t"name"\t\t"%s"\n\t"StateFlags"\t\t"%s"\n\t"installdir"\t\t"%s"\n}\n' "$2" "$3" "$4" "$5" > "$1/steamapps/appmanifest_$2.acf"; }
manifest "$steam" 10 "First: The \\\"Game\\\"" 4 First
manifest "$library" 20 "Second Game" 1026 "Second Game"
manifest "$library" 228980 "Steamworks Common Redistributables" 4 "Steamworks Shared"
"$mast" apps update
says steam 'First- The "Game"'; none "not all there" "Second Game"; none tools "Steamworks Common Redistributables"
manifest "$library" 20 "Second Game" 4 "Second Game"; "$mast" apps update; says "all there" "Second Game"
[ -s "$MAST_BUNDLES/Second Game.app/Contents/Resources/icon.icns" ] || fail "a game's icon"
grep -q "$library/steamapps" "$MAST_AGENTS/framework.mast.apps.plist" || fail "the library isn't watched"
rm -f "$MAST_APP_LOG"; perl -e 'alarm 60; exec { $ARGV[0] } @ARGV' "$MAST_BUNDLES/Second Game.app/Contents/MacOS/mast-stub"
[ "$(tr -d '\r' < "$steam/steam.exe.log")" = "[-silent -applaunch 20]" ] || fail "Steam got: $(cat "$steam/steam.exe.log" "$MAST_APP_LOG")"
manifest "$library" 20 "Second Game" 1026 "Second Game"; "$mast" apps update; says "during an update" "Second Game"
rm -r "$MAST_BUNDLES/Second Game.app"; manifest "$library" 20 "Second Game" 4 "Second Game"; "$mast" apps update; none "a game's app taken away" "Second Game"
"$mast" apps add steam:20 || fail "apps add steam:20"; says "asked for" "Second Game"
! "$mast" apps add steam:99 2> /dev/null || fail "an app of a game that isn't there"
# Not by themselves, but when asked for; and by themselves again later.
printf 'choices 1\napps off\ngame\n' > "$out/off.conf"
rm -r "$MAST_BUNDLES/Second Game.app"; MAST_CHOICES="$out/off.conf" "$mast" apps update; none "turned off" "Second Game"; says "turned off, those there stay" 'First- The "Game"'
MAST_CHOICES="$out/off.conf" "$mast" apps add steam:20; says "turned off, asked for" "Second Game"
rm -r "$MAST_BUNDLES/Second Game.app"; MAST_CHOICES="$out/off.conf" "$mast" apps update; "$mast" apps update; says "turned on again" "Second Game"
rm -r "$MAST_BUNDLES/Second Game.app"; "$mast" apps update; none "taken away again" "Second Game"
rm -r "$library/steamapps/common/Second Game"; rm "$library/steamapps/appmanifest_20.acf"; "$mast" apps update
sleep 1; mkdir -p "$library/steamapps/common/Second Game"; manifest "$library" 20 "Second Game" 4 "Second Game"; "$mast" apps update; says "installed again" "Second Game"
rm -r "$library/steamapps/common/Second Game"; rm "$library/steamapps/appmanifest_20.acf"; "$mast" apps update; none uninstalled "Second Game"
says "the other game" 'First- The "Game"'

# A launcher whose shortcuts are links with a scheme of its own: its program gets the link.
mkdir -p "$place/Program Files/Fourth"; cp "$out/setup.exe" "$place/Program Files/Fourth/launcher.exe"
"$mast" run "$place/Program Files/Fourth/launcher.exe" /link || fail "the scheme"
says link "Fourth Game"; rm -f "$place/Program Files/Fourth/launcher.exe.log"
perl -e 'alarm 60; exec { $ARGV[0] } @ARGV' "$MAST_BUNDLES/Fourth Game.app/Contents/MacOS/mast-stub"
[ "$(tr -d '\r' < "$place/Program Files/Fourth/launcher.exe.log")" = "[open testplay://launch/635/0]" ] || fail "the launcher got: $(cat "$place/Program Files/Fourth/launcher.exe.log")"
rm "$place/Users/User/Desktop/Fourth Game.url"; "$mast" run "$place/Program Files/Fourth/launcher.exe"; none "its shortcut deleted" "Fourth Game"

# Epic's games.
epic="$place/ProgramData/Epic/EpicGamesLauncher/Data/Manifests" portal="$place/Program Files (x86)/Epic Games/Launcher/Portal/Binaries/Win64"
mkdir -p "$epic" "$portal" "$place/Program Files/Epic Games/Third"; cp "$out/setup.exe" "$portal/EpicGamesLauncher.exe"
printf '{"DisplayName":"Third Game","AppName":"Fern","CatalogNamespace":"space","CatalogItemId":"item","InstallLocation":"C:\\\\Program Files\\\\Epic Games\\\\Third","LaunchExecutable":"third.exe","bIsIncompleteInstall":false}' > "$epic/a.item"
"$mast" apps update; says epic "Third Game"
perl -e 'alarm 60; exec { $ARGV[0] } @ARGV' "$MAST_BUNDLES/Third Game.app/Contents/MacOS/mast-stub"
[ "$(tr -d '\r' < "$portal/EpicGamesLauncher.exe.log")" = "[com.epicgames.launcher://apps/space%3Aitem%3AFern?action=launch&silent=true]" ] || fail "Epic's launcher got: $(cat "$portal/EpicGamesLauncher.exe.log")"
"$mast" apps | grep -q "^game.*Third Game.app.*epic:Fern$" || fail "mast apps: $("$mast" apps)"
[ $bad = 0 ] && echo "launching: passed"
exit $bad
