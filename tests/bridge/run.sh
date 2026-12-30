#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/bridge/run.sh: the bridge interface, include/mbi.h, with a bridge of the tests' own: arguments of every type,
# objects both ways, callbacks on the program's threads and the Mac's, memory, events, which bridge or DLL is chosen, and
# DLLs that a bridge has as files. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/bridge out=${OUT:-$PWD/build/tests/bridge}
rm -rf "$out" && mkdir -p "$out"/{bridges/echo,bridges/broken,program,own}
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}

# The bridges, signed as Mast is: the hardened runtime loads no others.
# By the certificate's hash, as two may have the same name.
codesign -d --extract-certificates="$out/certificate" "${mast%/Helpers/mast}/Libraries/libmast.dylib" 2>/dev/null || true
signer=$([ -s "$out/certificate0" ] && shasum "$out/certificate0" | cut -c1-40 || true)
clang -target "${TARGET:-arm64-apple-macos27.0}" -dynamiclib -O2 -Wall -Werror -fvisibility=hidden -Wl,-no_deduplicate "$here/echo.m" \
  -framework Foundation -framework Metal -o "$out/bridges/echo/libecho.dylib"
clang -target "${TARGET:-arm64-apple-macos27.0}" -dynamiclib -O2 -Wall -Werror -fvisibility=hidden "$here/broken.c" -o "$out/bridges/broken/libbroken.dylib"
mkdir -p "$out/second"
clang -target "${TARGET:-arm64-apple-macos27.0}" -dynamiclib -O2 -Wall -Werror -fvisibility=hidden "$here/second.c" -o "$out/second/libsecond.dylib"
codesign --force --timestamp=none --sign "${signer:--}" "$out"/bridges/*/*.dylib "$out"/second/*.dylib
for name in echo broken; do cp "$here/$name/bridge.conf" LICENSE "$out/bridges/$name/"; done

# Import libraries from the names that the bridge's table has.
{ echo "LIBRARY mbiecho.dll"; echo EXPORTS; sed -n 's/^#define.*//; /static const mbi_export exports/,/^};/p' "$here/echo.m" | grep -o '{ "[A-Za-z]*", [a-z_]*, "' | sed 's/{ "\([A-Za-z]*\)".*/\1/'; } > "$out/mbiecho.def"
printf 'LIBRARY mbiother.dll\nEXPORTS\nAdded\n' > "$out/mbiother.def"
for name in mbiecho mbiother; do x86_64-w64-mingw32-dlltool -d "$out/$name.def" -l "$out/lib$name.a"; done
x86_64-w64-mingw32-gcc -O2 -Wall -static "$here/program.c" -L"$out" -lmbiecho -o "$out/program/program.exe"
x86_64-w64-mingw32-gcc -shared -x c - -o "$out/program/brokendep.dll" <<< 'int __stdcall DllMain(void *m, unsigned long why, void *r) { return why != 1; }'
x86_64-w64-mingw32-gcc -O2 -Wall "$here/shipped.c" -L"$out" -lmbiother -o "$out/program/shipped.exe"
cp "$out/program/shipped.exe" "$out/own/"
x86_64-w64-mingw32-gcc -municode -O2 -Wall "$here/file.c" -o "$out/program/file.exe" -lwintrust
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
# Which calls of a Direct3D 11 context reach the engine, with a bridge that counts them.
mkdir "$out/bridges/context" && cp LICENSE "$out/bridges/context/"
clang -target "${TARGET:-arm64-apple-macos27.0}" -dynamiclib -O2 -Wall -Werror -fvisibility=hidden -Wl,-no_deduplicate "$here/context.c" -o "$out/bridges/context/libcontext.dylib"
codesign --force --timestamp=none --sign "${signer:--}" "$out/bridges/context/libcontext.dylib"
printf 'library libcontext.dylib\ndll mbicontext.dll\norder 30\nnarrow yes\n' > "$out/bridges/context/bridge.conf"
printf 'LIBRARY mbicontext.dll\nEXPORTS\n' > "$out/context.def"
{ cat "$out/context.def"; printf 'TheContext\nTheThing\nTheLock\nRefuse\nBetween\nNothing\nArrived\nDrawn\nCounter\nTheSound\nTheList\nTheQueue\nPassing\nDispatched\nLate\n'; } > "$out/context64.def"
{ cat "$out/context.def"; printf 'TheContext@4\nTheThing@4\nTheLock@0\nRefuse@4\nBetween@4\nNothing@0\nArrived@0\nDrawn@0\nCounter@0\nTheSound@0\nTheList@0\nTheQueue@0\nPassing@0\nDispatched@4\nLate@0\n'; } > "$out/context32.def"
x86_64-w64-mingw32-dlltool -d "$out/context64.def" -l "$out/libcontext64.a"
i686-w64-mingw32-dlltool -k -d "$out/context32.def" -l "$out/libcontext32.a"
x86_64-w64-mingw32-gcc -O2 -Wall -static "$here/calls.c" -L"$out" -lcontext64 -o "$out/program/calls64.exe"
i686-w64-mingw32-gcc -O2 -Wall -static "$here/calls.c" -L"$out" -lcontext32 -o "$out/program/calls32.exe"
for bits in 64 32; do
  check "calls that change nothing, $bits bits" in_folder "$out/program" "$mast" run calls$bits.exe
  check "all calls, $bits bits" in_folder "$out/program" env MAST_CALLS=all "$mast" run calls$bits.exe all
  check "each draw by itself, $bits bits" in_folder "$out/program" env MAST_CALLS=draws "$mast" run calls$bits.exe draws
done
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
# MAST_BRIDGES: what it names comes first, and the others are there for the DLLs that this doesn't have.
sed -i '' '/^with/d; s/^order 5$/order 90/' "$out/bridges/second/bridge.conf"
chosen() { MAST_BRIDGES=$1 in_folder "$out/program" "$mast" run shipped.exe "$2"; }
check "the usual one without a choice" in_folder "$out/program" "$mast" run shipped.exe 7
check "the chosen one" chosen second 107
sed -i '' '/^dll/d' "$out/bridges/second/bridge.conf"
echo 'dll another.dll' >> "$out/bridges/second/bridge.conf"
check "those that aren't chosen for the rest" chosen second 7
rm -r "$out/bridges/second"
# A DLL that the bridge has as a file of Windows' kind: 64-bit programs run that one, and see it in System32.
mkdir "$out/bridges/echo/Programs" && cp "$out/own/mbiother.dll" "$out/bridges/echo/Programs/"
echo 'program mbiother.dll' >> "$out/bridges/echo/bridge.conf"
check "a file of Windows' kind" in_folder "$out/program" "$mast" run shipped.exe 3
check "the file in System32" in_folder "$out/program" "$mast" run file.exe "$(stat -f %z "$out/own/mbiother.dll")"
rm "$out/bridges/echo/Programs/mbiother.dll"
check "the bridge's own without the file" in_folder "$out/program" "$mast" run shipped.exe 7
# The core of NGX that MetalVulkan signed, one that somebody changed, and one that somebody else signed.
core=$(dirname "$mast")/../Bridges/DXVK/Programs/nvngx.dll
if [ -f "$core" ]; then
  cp "$core" "$out/program/core.dll"
  python3 -c 'import sys; b = bytearray(open(sys.argv[1], "rb").read()); b[0x3000] ^= 1; open(sys.argv[2], "wb").write(b)' "$core" "$out/program/changed.dll"
  openssl req -x509 -newkey rsa:2048 -nodes -keyout "$out/key.pem" -out "$out/other.pem" -subj "/CN=Mullion NGX" -days 30 \
    -addext extendedKeyUsage=codeSigning 2> /dev/null
  osslsigncode sign -certs "$out/other.pem" -key "$out/key.pem" -h sha256 -in "$out/own/mbiother.dll" -out "$out/program/other.dll" > /dev/null
  trust() { in_folder "$out/program" "$mast" run file.exe trust "$1" "$2"; }
  check "the signed core of NGX is trusted" trust core.dll 0
  check "a changed one isn't" trust changed.dll 80096010
  check "nor one of the same name that another key signed" trust other.dll 800b0109
fi
no_bridge() { ! MAST_BRIDGES=none in_folder "$out/program" "$mast" run shipped.exe 7 2> /dev/null; }
check "no bridge, no DLL" no_bridge
# A graphics runtime that a person added in the app: `bridge yes` in its engine.conf, chosen as user/ID. Nobody signed this one, and the
# choices say which program gets it. The hosts for it are the only ones that load it.
unset MAST_BRIDGE_FOLDER
support=$out/support && mkdir -p "$support/Engines/theirs/Runtime" "$support/Engines/dlls"
cp "$out/bridges/echo/libecho.dylib" LICENSE "$support/Engines/theirs/Runtime/"
codesign --force --sign - "$support/Engines/theirs/Runtime/libecho.dylib"
printf 'library libecho.dylib\ndll mbiecho.dll mbiother.dll kernel32.dll\norder 50\nnarrow yes\n' > "$support/Engines/theirs/Runtime/bridge.conf"
printf 'engine 1\nname Theirs\nfolder %s\noverride yes\nbridge yes\n' "$support/Engines/theirs/Runtime" > "$support/Engines/theirs/engine.conf"
choose() { printf 'choices 1\nlibrary %s\ngame\nbridges %s\n' "$out" "$1" > "$support/choices.conf"; }
theirs() { MAST_CHOICES="$support/choices.conf" in_folder "$out/$1" "$mast" run shipped.exe "$2"; }
choose user/theirs
check "a runtime that a person added" theirs program 7
check "it comes before the program's own DLL" theirs own 7
# macOS lets such a program at no key of the other hosts', and a file with another key's tag is removed: so its translated code lies apart.
# The build for Rosetta 2 has none.
[ "$(lipo -archs "$mast")" = x86_64 ] || check "a folder of its own for translated code" test -d "${MAST_TRANSLATIONS:-/none}/Own"
sed -i '' 's/^override yes/override no/' "$support/Engines/theirs/engine.conf"
check "without the word override the program's comes first" theirs own 3
none() { ! MAST_CHOICES="$support/choices.conf" in_folder "$out/program" "$mast" run shipped.exe 7 > /dev/null 2>&1; }
choose Mullion
check "none of it for who chose another" none

# The next game alone is watched: it and what it starts write into one folder, and the one after it doesn't.
watch() { printf 'choices 1\nlibrary %s\ngame\nnext %s\nlogs %s\n%s' "$out" "$1" "$out/logs/run $1" "$2" > "$support/choices.conf"; }
watch 41 ''
in_folder "$out/own" env MAST_CHOICES="$support/choices.conf" "$mast" run shipped.exe 3 || true
one=$(ls "$out/logs/run 41/"shipped.exe-*.txt 2> /dev/null | head -1)
check "a watched game has its file" test -s "${one:-/none}"
check "with how it ended" grep -q 'the process ends with 0x' "${one:-/none}"
rm -rf "$out/logs/run 41"
in_folder "$out/own" env MAST_CHOICES="$support/choices.conf" "$mast" run shipped.exe 3 || true
check "the one after it isn't watched" test ! -e "$out/logs/run 41"
watch 42 $'trace *\ndetail yes\n'
in_folder "$out/own" env MAST_CHOICES="$support/choices.conf" "$mast" run shipped.exe 3 || true
check "with the calls that were asked for" grep -rq ' from 0' "$out/logs/run 42"
[ "$failed" = 0 ] && echo "bridge: passed" || { echo "bridge: $failed failed"; exit 1; }
