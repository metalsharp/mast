#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/framework/run.sh: tests build/mast.framework's functions, containers and layers with ordinary programs of
# mingw-w64. `host/build.sh` comes first. MAST_FRAMEWORK names another package to test.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/framework out=build/tests/framework
framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} folder=$(dirname "${MAST_FRAMEWORK:-$PWD/build/mast.framework}")
rm -rf "$out" && mkdir -p "$out/programs" "$out/containers"
x86_64-w64-mingw32-windres "$here/named.rc" -o "$out/named.o"
x86_64-w64-mingw32-gcc -O1 -municode "$here/exits.c" -o "$out/programs/exits.exe"
x86_64-w64-mingw32-gcc -O1 "$here/layers.c" -o "$out/programs/layers.exe"
x86_64-w64-mingw32-gcc -O1 -municode "$here/exits.c" "$out/named.o" -o "$out/programs/named.exe"
sed 's/"Named Program"/"BootstrapPackagedGame"/' "$here/named.rc" > "$out/engine.rc"
x86_64-w64-mingw32-windres "$out/engine.rc" -o "$out/engine.o"
x86_64-w64-mingw32-gcc -O1 -municode "$here/exits.c" "$out/engine.o" -o "$out/programs/engine.exe"
x86_64-w64-mingw32-gcc -O1 -municode -DMISSING "$here/exits.c" -luser32 -o "$out/programs/missing.exe"
# One that needs middle.dll beside it, which needs a msvcp140.dll that is nowhere.
x86_64-w64-mingw32-dlltool -k -d "$here/check/msvcp140.def" -l "$out/msvcp140.a"
printf 'int other(void);\n__declspec(dllexport) int middle(void) { return other(); }\n' > "$out/middle.c"
printf '__declspec(dllimport) int middle(void);\nint main(void) { return middle(); }\n' > "$out/lacking.c"
x86_64-w64-mingw32-gcc -shared "$out/middle.c" "$out/msvcp140.a" -o "$out/programs/middle.dll" -Wl,--out-implib,"$out/middle.a"
x86_64-w64-mingw32-gcc "$out/lacking.c" "$out/middle.a" -o "$out/programs/lacking.exe"
# What the programs are for: tests/arm/suites.sh has them made for ARM64.
case $(x86_64-w64-mingw32-gcc -dumpmachine) in aarch64*) kind=arm64 ;; *) kind=x64 ;; esac
clang -fblocks -F "$folder" -framework mast -Wl,-rpath,"$folder" -DKIND="\"$kind\"" "$here/api.c" -o "$out/api"
MAST_CONTAINERS="$PWD/$out/containers" "$out/api" "$out/programs"

# mast check: a program that needs user32, which Mast hasn't yet, and a DLL beside it, whose imports count too.
mkdir -p "$out/check"
x86_64-w64-mingw32-gcc -shared "$here/check/helper.c" -o "$out/check/helper.dll"
x86_64-w64-mingw32-gcc "$here/check/blocked.c" -L"$out/check" -lhelper -luser32 -o "$out/check/blocked.exe"
mast=$framework/Helpers/mast
# Not with what is installed in the containers of whoever runs this.
export MAST_CONTAINERS="$PWD/$out/containers"
code=0; "$mast" check "$out/check/blocked.exe" > "$out/check/report.txt" || code=$?
grep -q "^absent      user32.dll UserHandleGrantAccess  in blocked.exe$" "$out/check/report.txt"
grep -q "kernel32.dll GetTickCount64  in helper.dll$" "$out/check/report.txt"
grep -q "^implemented helper.dll helper  in blocked.exe$" "$out/check/report.txt"
[ "$code" = 2 ] || { echo "mast check: exit $code, not 2"; exit 1; }
# Both names of a service without a signature resolve, but the service isn't implemented.
for kind in x86_64 i686; do
  "$kind-w64-mingw32-gcc" "$here/check/stubs.c" -lntdll -o "$out/check/stubs.exe"
  code=0; "$mast" check "$out/check/stubs.exe" > "$out/check/stubs.txt" || code=$?
  grep -q "^stub        ntdll.dll NtAlertThread  in stubs.exe$" "$out/check/stubs.txt"
  grep -q "^stub        ntdll.dll ZwAlertThread  in stubs.exe$" "$out/check/stubs.txt"
  if [ "$kind" = i686 ]; then status=stub; else status=partial; fi
  grep -q "^$status  *ntdll.dll NtCreateUserProcess  in stubs.exe$" "$out/check/stubs.txt"
  [ "$code" = 1 ] || { echo "mast check: $kind stubs.exe: exit $code, not 1"; exit 1; }
done
code=0; "$mast" check "$out/programs/exits.exe" > /dev/null || code=$?
[ "$code" -le 1 ] || { echo "mast check: exits.exe is blocked"; exit 1; }
# A 32-bit one: what only 32-bit programs have counts, and a Visual C++ runtime that isn't there is named for what it is.
i686-w64-mingw32-dlltool -k -d "$here/check/msvcp140.def" -l "$out/check/msvcp140.a"
i686-w64-mingw32-gcc "$here/check/narrow.c" "$out/check/msvcp140.a" -o "$out/check/narrow.exe"
code=0; "$mast" check "$out/check/narrow.exe" > "$out/check/narrow.txt" || code=$?
grep -q "^implemented kernel32.dll InterlockedIncrement  in narrow.exe$" "$out/check/narrow.txt"
grep -q "^absent      msvcp140.dll other  in narrow.exe$" "$out/check/narrow.txt"
[ "$(grep -c "^absent" "$out/check/narrow.txt")" = 1 ] && grep -q "Visual C++ Redistributable" "$out/check/narrow.txt"
[ "$code" = 2 ] || { echo "mast check: narrow.exe: exit $code, not 2"; exit 1; }
# What runs it in Terminal says which one it is and what has it, and asks nothing.
code=0; "$mast" run "$out/check/narrow.exe" 2> "$out/check/run.txt" < /dev/null || code=$?
[ "$code" = 53 ] && grep -q "msvcp140.dll is missing, which comes with Microsoft Visual C++ 2015-2022 (x86)" "$out/check/run.txt" || { echo "mast run: exit $code: $(cat "$out/check/run.txt")"; exit 1; }
# Installed for every program, or in its own container, it is there.
printf '__declspec(dllexport) int other(void) { return 0; }\n' > "$out/other.c"
i686-w64-mingw32-gcc -shared "$out/other.c" -o "$out/msvcp140.dll"
own=$("$mast" inspect "$out/check/narrow.exe" | awk '/^container/ {print $2}')
for place in shared "$own"; do
  mkdir -p "$MAST_CONTAINERS/$place/Windows/SysWOW64"
  cp "$out/msvcp140.dll" "$MAST_CONTAINERS/$place/Windows/SysWOW64/"
  code=0; "$mast" check "$out/check/narrow.exe" > "$out/check/installed.txt" || code=$?
  [ "$code" -le 1 ] && grep -q "^implemented msvcp140.dll other  in narrow.exe$" "$out/check/installed.txt" && grep -q "in msvcp140.dll$" "$out/check/installed.txt" || { echo "mast check: installed in $place: exit $code"; exit 1; }
  rm "$MAST_CONTAINERS/$place/Windows/SysWOW64/msvcp140.dll"
done
echo "mast check: a blocked program and a DLL beside it, as expected"

# Game folders with several programs.
"$PWD/$here/folders.sh"
