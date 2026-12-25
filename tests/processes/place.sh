#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/place.sh: the folder that a program sees as D:. A game in Binaries or Binaries/Win64 finds its data beside that, and
# a program never sees the user's home for it, see `root_of` in host/confine.c. MAST_FRAMEWORK names another package to test.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/place framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} failed=0
rm -rf "${out:?}" && mkdir -p "$out"/{containers,translations,caches,apps}
export MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_BUNDLES=$out/apps MAST_CHOICES=none MAST_LOGS=none \
  MAST_AUDIO=null MAST_ALERT_ANSWER=no MAST_ALERT_LOG=$out/alerts
x86_64-w64-mingw32-gcc -O1 -Wall tests/processes/place.c -o "$out/place.exe" || exit 1
try() { # FOLDER DATA-FILE WANTED words...
  local folder=$1 data=$2 want=$3 got; shift 3
  mkdir -p "$out/$folder" "$(dirname "$out/$data")"; touch "$out/$data"; cp "$out/place.exe" "$out/$folder/place.exe"
  got=$(perl -e 'alarm 60; exec @ARGV' "$framework/Helpers/mast" run "$out/$folder/place.exe" "$@" 2> "$out/errors" | tr -d '\r')
  if [ "$got" = "$want" ]; then echo "ok: $folder"; else echo "failed: $folder: '$got' instead of '$want'"; head -3 "$out/errors"; failed=1; fi
}
try plain/Game plain/Game/data 'D:\place.exe D:\ there' data
try three/Game/Binaries three/Game/TransGame/data 'D:\Binaries\place.exe D:\Binaries there | D:\Binaries\place.exe D:\Binaries there' '..\TransGame\data' child
try three2/Game/Binaries/Win32 three2/Game/UTGame/data 'D:\Binaries\Win32\place.exe D:\Binaries\Win32 there' '..\..\UTGame\data'
try four/Shooter/Binaries/Win64 four/Engine/data 'D:\Shooter\Binaries\Win64\place.exe D:\Shooter\Binaries\Win64 there' '..\..\..\Engine\data'
try alone/Shooter/Binaries/Win64 alone/Shooter/Content/data 'D:\Binaries\Win64\place.exe D:\Binaries\Win64 there' '..\..\Content\data'
MAST_SANDBOX=on try boxed/Game/bin boxed/Game/share/data 'D:\bin\place.exe D:\bin there' '..\share\data'
# The home folder's rule by the function itself: no program runs with another HOME, as macOS asks about its Keychain then.
cat > "$out/root.c" <<'C'
#include "../../../host/confine.c"
int main(int count, char **words) {
    setenv("HOME", "/Users/one", 1);
    for (int i = 1; i < count; i++) printf("%.*s\n", (int)root_of(words[i]), words[i]);
    return 0;
}
C
clang -w "$out/root.c" -framework Security -framework CoreFoundation -lsandbox -o "$out/root" 2> "$out/errors" || { cat "$out/errors"; exit 1; }
got=$("$out/root" /Users/one/Games/x64/a.exe /Users/one/bin/a.exe /Users/one/Games/One/x64/a.exe /Volumes/Disk/Binaries/a.exe /Volumes/Disk/One/Binaries/a.exe /bin/a.exe | tr '\n' ' ')
want='/Users/one/Games/x64/ /Users/one/bin/ /Users/one/Games/One/ /Volumes/Disk/Binaries/ /Volumes/Disk/One/ /bin/ '
if [ "$got" = "$want" ]; then echo "ok: never the home or a disk"; else echo "failed: '$got' instead of '$want'"; failed=1; fi
exit $failed
