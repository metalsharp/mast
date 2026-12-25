#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/locale/run.sh: the user's locale and language, and the keyboard's layout, in 64-bit and 32-bit programs. Each run
# is told its own by MAST_LOCALE, MAST_LANGUAGE and MAST_KEYBOARD, so that the Mac's are neither asked nor changed.
# MAST names another mast than the one in build/.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/locale out=$PWD/build/tests/locale
rm -rf "$out" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_FULL_SCREEN=window
printf 'wait 1\n' > "$out/none.script"
printf 'window Keys\nwait 500\nkey q\nkey [\nkey e\nkey [\nkey x\nkey ctrl+q\nkey %s+5\nkey alt+f\nkey escape\n' altgr > "$out/fr.script"
sed 's/altgr/alt/' "$out/fr.script" > "$out/us.script"
printf 'window Keys\nwait 500\nkey y\nkey [\nlayout\nwait 200\nkey y\nkey e\nkey escape\n' > "$out/next.script"
failed=0
one() { # LOCALE LANGUAGE KEYBOARD SCRIPT ARGUMENT...
  local locale=$1 language=$2 keyboard=$3 script=$4 code=0 log; shift 4
  log=$out/$kind-$(echo "$*" | tr ' ' '-').txt
  MAST_LOCALE=$locale MAST_LANGUAGE=$language MAST_KEYBOARD=$keyboard MAST_INPUT_SCRIPT="$out/$script.script" \
    perl -e 'alarm 90; exec @ARGV' "$mast" run "$out/$kind.exe" "$@" > "$log" 2>&1 || code=$?
  echo "$kind $*: $(tail -1 "$log")"
  if [ $code != 0 ] || ! grep -q ", 0 failed" "$log"; then sed 's/^/  /' "$log"; echo "  FAILED ($code)"; failed=$((failed + 1)); fi
}
mac=com.apple.keylayout
for kind in x86_64 i686; do
  $kind-w64-mingw32-windres "$here/program.rc" -o "$out/$kind.res.o"
  $kind-w64-mingw32-gcc -O2 -Wall -static "$here/program.c" "$out/$kind.res.o" -o "$out/$kind.exe" -ladvapi32 -lcomctl32 -lgdi32 -luser32 -lole32
  one en-US en $mac.US none every
  one de-DE de $mac.US none german
  one en-US en $mac.US none american
  one de-CH fr,de $mac.US none mixed
  one en-US en $mac.US none keys us
  one en-US en $mac.German none keys de
  one en-US en $mac.French none keys fr
  one en-US en $mac.Spanish-ISO none keys es
  one en-US en $mac.SwissGerman none keys ch
  one en-US en $mac.British-PC none keys gb
  one en-US en $mac.Russian none keys ru
  one en-US en $mac.French,$mac.German none keys two
  one en-US en $mac.US us window us
  one en-US en $mac.French fr window fr
  one en-US en $mac.French,$mac.German next window next
done
[ "$failed" = 0 ] && echo "locale: passed" || { echo "locale: $failed failed"; exit 1; }
