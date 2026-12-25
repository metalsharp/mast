#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/together.sh: Quit, chosen in the window of a program whose window is a helper's, ends the program and not the helper
# alone, which its first process would start anew. See runtime/src/quit.rt. It shows a small window five times, and takes a minute.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/processes/together framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} failed=0
mkdir -p "$out"/{containers,translations,caches,apps,program/bin}
x86_64-w64-mingw32-gcc -O2 -Wall tests/processes/together.c -o "$out/program/client.exe" -mconsole || exit 1
cp "$out/program/client.exe" "$out/program/bin/helper.exe"
printf '%s\n' 'window Together' 'wait 300' 'quit' > "$out/script"
export MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_BUNDLES=$out/apps MAST_CHOICES=none \
  MAST_LOGS=none MAST_AUDIO=null MAST_QUIT_WORD=framework.mast.test.together.$$ MAST_INPUT_SCRIPT=$out/script
# In a container's C:, where Steam is, and in a folder of the Mac's, which is a drive then.
installed=$out/containers/together/Program/client.exe
mkdir -p "${installed%/*}"
cp -R "$out/program/" "${installed%/*}/"
one() { # KIND, at least and at most how many seconds, and what to run
  local began=$SECONDS took starts
  timeout 80 "$framework/Helpers/mast" run "${@:4}" "$1" > "$out/$1.txt" 2>&1
  took=$((SECONDS - began)) starts=$(grep -c '^helper starts' "$out/$1.txt")
  if [ "$starts" = 1 ] && [ $took -ge "$2" ] && [ $took -le "$3" ] && ! grep -q 'left' "$out/$1.txt"; then echo "ok: $1, ended after $took s"
  else echo "failed: $1 after $took s, the helper started $starts times"; cat "$out/$1.txt"; failed=1; fi
}
own=(--container together "$installed")
one obeys 0 10 "${own[@]}"; one ignores 18 30 "${own[@]}"; one deaf 3 14 "${own[@]}"
one obeys 0 10 "$out/program/client.exe"; one deaf 3 14 "$out/program/client.exe"
exit $failed
