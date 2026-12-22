#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/bridge/run.sh: the bridge interface, include/mbi.h, with a bridge of the tests' own: arguments of every type,
# objects both ways, callbacks on the program's threads and the Mac's, memory, events, and which bridge or DLL is
# chosen. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/bridge out=$PWD/build/tests/bridge
rm -rf "$out" && mkdir -p "$out"/{bridges/echo,bridges/broken,program,own}
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}

# The bridges, signed as Mast is: the hardened runtime loads no others.
# By the certificate's hash, as two may have the same name.
codesign -d --extract-certificates="$out/certificate" build/mast.framework/Versions/A/Libraries/libmast.dylib 2>/dev/null || true
signer=$([ -s "$out/certificate0" ] && shasum "$out/certificate0" | cut -c1-40 || true)
clang -target arm64-apple-macos27.0 -dynamiclib -O2 -Wall -Werror -fvisibility=hidden -Wl,-no_deduplicate "$here/echo.m" \
  -framework Foundation -framework Metal -o "$out/bridges/echo/libecho.dylib"
clang -target arm64-apple-macos27.0 -dynamiclib -O2 -Wall -Werror -fvisibility=hidden "$here/broken.c" -o "$out/bridges/broken/libbroken.dylib"
mkdir -p "$out/second"
clang -target arm64-apple-macos27.0 -dynamiclib -O2 -Wall -Werror -fvisibility=hidden "$here/second.c" -o "$out/second/libsecond.dylib"
codesign --force --timestamp=none --sign "${signer:--}" "$out"/bridges/*/*.dylib "$out"/second/*.dylib
for name in echo broken; do cp "$here/$name/bridge.conf" LICENSE "$out/bridges/$name/"; done

# Import libraries from the names that the bridge's table has.
{ echo "LIBRARY mbiecho.dll"; echo EXPORTS; sed -n 's/^#define.*//; /static const mbi_export exports/,/^};/p' "$here/echo.m" | grep -o '{ "[A-Za-z]*", [a-z_]*, "' | sed 's/{ "\([A-Za-z]*\)".*/\1/'; } > "$out/mbiecho.def"
printf 'LIBRARY mbiother.dll\nEXPORTS\nAdded\n' > "$out/mbiother.def"
for name in mbiecho mbiother; do x86_64-w64-mingw32-dlltool -d "$out/$name.def" -l "$out/lib$name.a"; done
x86_64-w64-mingw32-gcc -O2 -Wall -static "$here/program.c" -L"$out" -lmbiecho -o "$out/program/program.exe"
x86_64-w64-mingw32-gcc -O2 -Wall "$here/shipped.c" -L"$out" -lmbiother -o "$out/program/shipped.exe"
cp "$out/program/shipped.exe" "$out/own/"
# What differs between the two kinds of programs, for both.
x86_64-w64-mingw32-gcc -O2 -Wall -Wno-format -static "$here/narrow.c" -o "$out/program/narrow64.exe"
i686-w64-mingw32-gcc -O2 -Wall -Wno-format -static "$here/narrow.c" -o "$out/program/narrow32.exe"
printf '__declspec(dllexport) long long Added(long long a, long long b) { return a - b; }\n' > "$out/own.c"
x86_64-w64-mingw32-gcc -O2 -shared "$out/own.c" -o "$out/own/mbiother.dll"

export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BRIDGE_FOLDER="$out/bridges"
failed=0
check() { local what=$1; shift; if "$@"; then echo "  ok: $what"; else echo "  FAILED ($?): $what"; failed=$((failed + 1)); fi; }
in_folder() { (cd "$1" && shift && "$@"); }
check "translated" in_folder "$out/program" "$mast" run program.exe
check "interpreted" in_folder "$out/program" env MAST_INTERPRET=1 "$mast" run program.exe
check "structures, arrays and memory, 64 bits" in_folder "$out/program" "$mast" run narrow64.exe
check "32 bits, translated" in_folder "$out/program" "$mast" run narrow32.exe
check "32 bits, interpreted" in_folder "$out/program" env MAST_INTERPRET=1 "$mast" run narrow32.exe
sed -i '' '/^narrow/d' "$out/bridges/echo/bridge.conf"
not_narrow() { in_folder "$out/program" "$mast" run narrow32.exe > /dev/null 2>&1; [ $? = 2 ]; }
check "no 32-bit program without the bridge's word" not_narrow
echo 'narrow mbiecho.dll' >> "$out/bridges/echo/bridge.conf"
check "with it for one DLL" in_folder "$out/program" "$mast" run narrow32.exe
check "the bridge's DLL" in_folder "$out/program" "$mast" run shipped.exe 7
check "the program's own DLL first" in_folder "$out/own" "$mast" run shipped.exe 3
sed -i '' '/^shipped/d' "$out/bridges/echo/bridge.conf"
check "the bridge's before the program's" in_folder "$out/own" "$mast" run shipped.exe 7
# Another bridge comes first for mbiother.dll, but only together with mbiecho.dll.
mkdir "$out/bridges/second" && cp "$out/second/libsecond.dylib" LICENSE "$out/bridges/second/"
printf 'library libsecond.dylib\ndll mbiother.dll\norder 5\n' > "$out/bridges/second/bridge.conf"
check "the first bridge's" in_folder "$out/program" "$mast" run shipped.exe 107
echo 'with mbiecho.dll mbiother.dll' >> "$out/bridges/second/bridge.conf"
check "not without the DLL that it goes with" in_folder "$out/program" "$mast" run shipped.exe 7
echo 'dll mbiecho.dll' >> "$out/bridges/second/bridge.conf"
check "together with it" in_folder "$out/program" "$mast" run shipped.exe 107
rm -r "$out/bridges/second"
no_bridge() { ! MAST_BRIDGES=none in_folder "$out/program" "$mast" run shipped.exe 7 2> /dev/null; }
check "no bridge, no DLL" no_bridge
[ "$failed" = 0 ] && echo "bridge: passed" || { echo "bridge: $failed failed"; exit 1; }
