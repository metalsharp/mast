#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/setups/run.sh: what installers of redistributables need, see program.c and tools.bat: INF files, the .NET assembly
# cache and a program that uses it, rights, versions, media objects, a program based at 4 GB, and the small programs of
# Windows. Both widths run side by side. `host/build.sh` comes first. MAST_FRAMEWORK names another framework than
# build's, MAST_OUT another place for what this makes. WRITE=1 writes tools.txt from what the 64-bit one says.
set -uo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/setups base=${MAST_OUT:-$PWD/build/tests/setups}
mkdir -p "$base"; out=$(mktemp -d "$base/run.XXXXXX")
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
image=$(ls -dt "$PWD"/build/third_party/mono/wine-mono-[0-9]*/ | head -1); mono=$PWD/build/third_party/mono/host
export MAST_TRANSLATIONS="$base/translations" MAST_CACHES="$base/caches" MAST_AUDIO=null MAST_FULL_SCREEN=window MAST_PASTEBOARD=mast.test.setups
csc() { "$mono/bin/mono" "${image%/}/lib/mono/4.5/csc.exe" -nologo -noconfig -nostdlib -r:"${image%/}/lib/mono/4.5/mscorlib.dll" "$@" || exit 1; }
"$mono/bin/mono" "$mono/lib/mono/4.5/sn.exe" -q -k "$out/key.snk" || exit 1
csc -target:library -keyfile:"$out/key.snk" -out:"$out/MastShared.dll" "$here/shared.cs"
csc -target:library -out:"$out/MastPrivate.dll" "$here/shared.cs"
csc -r:"$out/MastShared.dll" -platform:x64 -out:"$out/uses-x86_64.exe" "$here/uses.cs"
csc -r:"$out/MastShared.dll" -platform:x86 -out:"$out/uses-i686.exe" "$here/uses.cs"
width() {
  local kind=$1 d=$out/$1 failed=0 part shell='C:\Windows\System32\cmd.exe'
  bad() { echo "$kind $1: FAILED"; failed=$((failed + 1)); }
  mkdir -p "$d"; cp "$out/MastPrivate.dll" "$here/tools.bat" "$here/add.reg" "$d/"; mkdir -p "$d/apart"; cp "$out/MastShared.dll" "$d/"; cp "$out/uses-$kind.exe" "$d/apart/uses.exe"
  $kind-w64-mingw32-gcc -O1 -Wall -static "$here/program.c" -o "$d/program.exe" -ladvapi32 -lcrypt32 -lsetupapi -lole32 -luuid || return 1
  printf '1 24 "admin.manifest"\n' > "$d/admin.rc"
  printf '<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0"><trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges><requestedExecutionLevel level="requireAdministrator" uiAccess="false"/></requestedPrivileges></security></trustInfo></assembly>' > "$d/admin.manifest"
  ( cd "$d" && $kind-w64-mingw32-windres admin.rc admin.o ) || return 1
  $kind-w64-mingw32-gcc -O1 -Wall -static "$here/program.c" "$d/admin.o" -o "$d/admin.exe" -ladvapi32 -lcrypt32 -lsetupapi -lole32 -luuid || return 1
  $kind-w64-mingw32-gcc -shared -O1 -Wall "$here/installed.c" -o "$d/installed.dll" || return 1
  export MAST_CONTAINERS="$d/c" MAST_BUNDLES="$d/bundles" MAST_ALERT_LOG="$d/alerts.log"
  cd "$d"
  one() { timeout 60 "$mast" run "$@" 2>> "$d/errors.txt" < /dev/null | tr -d '\r'; }
  for part in fusion rights versions delay media names over inf; do one program.exe $part > $part.txt; grep -q "^$part: done, 0 failed" $part.txt && echo "$kind $part: ok" || { bad $part; cat $part.txt; }; done
  for part in rights delay; do one admin.exe $part > admin-$part.txt; grep -q "^$part: done, 0 failed" admin-$part.txt && echo "$kind admin $part: ok" || { bad "admin $part"; cat admin-$part.txt; }; done
  one program.exe run 'apart\uses.exe' > uses.txt; grep -q "^from the cache, 1.2.3.4" uses.txt && echo "$kind uses: ok" || { bad uses; cat uses.txt; tail -3 errors.txt; }
  one program.exe unfusion > un.txt; grep -q "done, 0 failed" un.txt && echo "$kind unfusion: ok" || { bad unfusion; cat un.txt; }
  if [ $kind = x86_64 ]; then
    $kind-w64-mingw32-gcc -O1 -static -Wl,--image-base,0x100000000 -Wl,--disable-dynamicbase -Wl,--disable-reloc-section -s "$here/program.c" -o base.exe -ladvapi32 -lcrypt32 -lsetupapi -lole32 -luuid || return 1
    one base.exe base > base.txt; grep -q "done, 0 failed" base.txt && echo "$kind base: ok" || { bad base; cat base.txt; tail -2 errors.txt; }
  else shell='C:\Windows\SysWOW64\cmd.exe'; fi
  # Each line of tools.txt, without the names of this Mac and its times.
  one program.exe run "$shell" /c tools.bat | sed -E "s/time[<=][0-9]+ms/time<1ms/; s/SysWOW64/System32/g" > tools.txt
  [ -z "${WRITE-}" ] || [ $kind != x86_64 ] || cp tools.txt "$here/tools.txt"
  diff "$here/tools.txt" tools.txt && echo "$kind tools: ok" || bad tools
  return $failed
}
( width x86_64 ) > "$out/x86_64.log" 2>&1 & a=$!
( width i686 ) > "$out/i686.log" 2>&1 & b=$!
wait $a; x=$?; wait $b; y=$?
cat "$out/x86_64.log" "$out/i686.log"
[ $x = 0 ] && [ $y = 0 ] && echo "setups: passed" || { echo "setups: failed"; exit 1; }
