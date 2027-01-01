#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/msi/run.sh: Windows Installer, with small packages that make.py writes: databases, sessions, installing, adding,
# repairing, upgrading, removing and rolling back, cabinets read and made, by a 64-bit and a 32-bit program, by msiexec.exe, and with dialogs.
# `host/build.sh` comes first. MAST_FRAMEWORK names another framework than build's, MAST_OUT another place for what this makes.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/msi out=${MAST_OUT:-$PWD/build/tests/msi}
rm -rf "${out:?}" && mkdir -p "$out"
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
export MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_FULL_SCREEN=window MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD=mast.test.msi MAST_ALERT_LOG="$out/alerts.log"
failed=0
bad() { echo "$1: FAILED${2:+, $2}"; failed=$((failed + 1)); }
for kind in x86_64 i686; do
  entry=DllMainCRTStartup
  [ $kind = x86_64 ] || entry=_DllMainCRTStartup@12
  $kind-w64-mingw32-gcc -shared -O1 -Wall -fno-builtin -nostdlib -Wl,-e,$entry -Wl,--kill-at "$here/actions.c" -o "$out/actions-$kind.dll" -lmsi -luser32 -ladvapi32 -lkernel32
  $kind-w64-mingw32-gcc -O1 -Wall "$here/check.c" -o "$out/check-$kind.exe" -lmsi
  $kind-w64-mingw32-gcc -O1 -Wall "$here/products.c" -o "$out/products-$kind.exe" -lmsi
  $kind-w64-mingw32-gcc -O1 -Wall -Wno-unknown-pragmas "$here/cabinets.c" -o "$out/cabinets-$kind.exe" -lcabinet -lrstrtmgr
  mkdir "$out/made-$kind"
  $kind-w64-mingw32-gcc -O1 -Wall "$here/making.c" -o "$out/made-$kind/making.exe" -lcabinet
done
python3 "$here/make.py" "$out" "$out/actions-x86_64.dll" "$out/actions-i686.dll"
for kind in x86_64 i686; do
  export MAST_CONTAINERS="$out/$kind"
  code=0
  timeout 120 "$mast" run "$out/check-$kind.exe" > "$out/$kind.out" 2> "$out/$kind.err" || code=$?
  tr -d '\r' < "$out/$kind.out" > "$out/$kind.txt"
  if [ $code = 0 ] && diff "$here/check.txt" "$out/$kind.txt"; then echo "functions $kind: ok"; else bad "functions $kind" "exit code $code"; tail -3 "$out/$kind.err"; fi
  # In a container of its own, so that nothing of the first is in the way.
  code=0
  MAST_CONTAINERS="$out/products-$kind" timeout 240 "$mast" run "$out/products-$kind.exe" > "$out/products-$kind.out" 2> "$out/products-$kind.err" || code=$?
  tr -d '\r' < "$out/products-$kind.out" > "$out/products-$kind.txt"
  if [ $code = 0 ] && diff "$here/products.txt" "$out/products-$kind.txt"; then echo "products $kind: ok"; else bad "products $kind" "exit code $code"; tail -3 "$out/products-$kind.err"; fi
  code=0
  timeout 60 "$mast" run "$out/cabinets-$kind.exe" > "$out/cabinets-$kind.out" 2> "$out/cabinets-$kind.err" || code=$?
  tr -d '\r' < "$out/cabinets-$kind.out" > "$out/cabinets-$kind.txt"
  if [ $code = 0 ] && diff "$here/cabinets.txt" "$out/cabinets-$kind.txt"; then echo "cabinets $kind: ok"; else bad "cabinets $kind" "exit code $code"; tail -3 "$out/cabinets-$kind.err"; fi
  # What it makes is beside it, where the Mac's own reader looks at it too.
  code=0
  timeout 120 "$mast" run "$out/made-$kind/making.exe" > "$out/making-$kind.out" 2> "$out/making-$kind.err" || code=$?
  tr -d '\r' < "$out/making-$kind.out" > "$out/making-$kind.txt"
  for one in all stored free lzx each; do
    mkdir "$out/made-$kind/$one"
    bsdtar -xf "$out/made-$kind/$one.cab" -C "$out/made-$kind/$one" || code=bsdtar
    for name in empty.txt word.txt noise.bin block.bin mixed.bin end.txt; do cmp "$out/made-$kind/$one/$name" "$out/made-$kind/$name" || code="$one.cab's $name"; done
  done
  if [ "$code" = 0 ] && diff "$here/making.txt" "$out/making-$kind.txt"; then echo "making cabinets $kind: ok"; else bad "making cabinets $kind" "exit code $code"; tail -3 "$out/making-$kind.err"; fi
done
# msiexec.exe, by a package that is opened.
export MAST_CONTAINERS="$out/opened"
code=0
timeout 60 "$mast" run "$out/one.msi" /qn GREETING=opened '/l*v' 'C:\log.txt' > "$out/opened.out" 2>&1 || code=$?
box=$(echo "$out"/opened/*/)
if [ $code = 0 ] && cmp -s <(printf 'Hello from a package.\r\n') "$box/Program Files/Small Product/hello.txt" && [ "$(cat "$box/Program Files/Small Product/later32.txt")" = "32 1 1 {00010001-1111-4222-8333-444455556666}" ] \
  && iconv -f utf-16 -t utf-8 "$box/log.txt" | grep -q "An action says Small Product by MetalSharp, 32 bits"; then echo "msiexec /qn: ok"; else bad "msiexec /qn" "exit code $code"; fi
code=0
timeout 60 "$mast" run "$out/one.msi" /x '{00010001-1111-4222-8333-444455556666}' /qn > "$out/removed.out" 2>&1 || code=$?
if [ $code = 0 ] && [ ! -e "$box/Program Files/Small Product" ]; then echo "msiexec /x: ok"; else bad "msiexec /x" "exit code $code"; fi
# The dialogs, by keys and clicks. The first one's Edit has the focus.
export MAST_CONTAINERS="$out/windows"
cat > "$out/keys.txt" <<END
window Small Product first
key ctrl+a
type Typed text
key tab
key space
wait 300
windows $out/first
key enter
window Small Product second
wait 300
windows $out/second
key enter
window Small Product last
wait 300
windows $out/last
key enter
END
code=0
MAST_INPUT_SCRIPT="$out/keys.txt" timeout 60 "$mast" run "$out/windows.msi" '/l*v' 'C:\log.txt' > "$out/windows.out" 2>&1 || code=$?
box=$(echo "$out"/windows/*/)
if [ $code = 0 ] && [ -e "$box/Program Files/Small Product/extra.txt" ] && LC_ALL=C tr -d '\0' < "$box/.mast.registry" | LC_ALL=C grep -a "Typed text" > /dev/null; then echo "dialogs: ok"; else bad dialogs "exit code $code"; fi
# The modeless dialog before First went when First came.
if grep -q '"Small Product prepare"' "$out/windows.out"; then bad "a modeless dialog" "it stayed under the next one"; else echo "modeless dialogs: ok"; fi
[ "$failed" = 0 ] && echo "msi: passed" || { echo "msi: $failed failed"; exit 1; }
