#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/arm/run.sh: ARM64 programs. program.c is about what only they meet; the C++ of tests/cxx is built once more for
# them, with every Visual C++ runtime that Mast has, and gcc.cpp has exceptions as Clang makes them for MinGW.
# ec/ is about ARM64EC, ARM64 code of x86-64 programs: a program and a DLL, each built as such code and as x86-64 code, in all four
# pairs. Those C++ programs are built as such code too.
# ARM_TOOLS names the bin folder of an llvm-mingw, whose clang makes ARM64 programs. Without it only the refusal of damaged ARM64EC files is tested.
# With Mast's build for Rosetta 2, which runs none of all this, it is tested that it says so.
# MAST names the command to test, OUT the folder to work in, ONLY the tests to run. The exit code is the number that failed.
set -uo pipefail
cd "$(dirname "$0")/../.."
tools=${ARM_TOOLS:-$PWD/build/lab/arm/llvm/bin}
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
out=${OUT:-$PWD/build/tests/arm}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches"
export MAST_AUDIO=null MAST_CHOICES=none MAST_LOGS=none MAST_ALERT_LOG="$out/alerts" MAST_ALERT_ANSWER=no
failed=0
# Files that say they have ARM64 code of their own, ARM64EC, and don't describe it as such files do. No compiler for them is needed.
mixed() {
    local at=$out/mixed; rm -rf "$at"; mkdir -p "$at"
    x86_64-w64-mingw32-gcc -O1 -Wall tests/arm/mixed.c -o "$at/built.exe" && x86_64-w64-mingw32-gcc -O1 -Wall -shared tests/arm/mixed.c -o "$at/built.dll" || return 1
    for kind in exe dll; do python3 tests/arm/mixed.py "$at/built.$kind" "$at/plain.$kind" 0 && python3 tests/arm/mixed.py "$at/built.$kind" "$at/mixed.$kind" 0x140001000 || return 1; done
    local said code=0
    [[ $(timeout 60 "$mast" run "$at/plain.exe" 2>&1) == *"it ran 77"* ]] || { echo "a program with a load configuration doesn't run"; return 1; }
    said=$(timeout 60 "$mast" run "$at/mixed.exe" 2>&1) || code=$?
    [[ $code != 0 && $said == *"ARM64EC"* && $said != *"it ran"* ]] || { echo "an ARM64EC program: $code, $said"; return 1; }
    [[ $(timeout 60 "$mast" run "$at/plain.exe" plain.dll 2>&1) == *"loaded 1"* ]] || { echo "a DLL with a load configuration doesn't load"; return 1; }
    said=$(timeout 60 "$mast" run "$at/plain.exe" mixed.dll 2>&1)
    [[ $said == *"ARM64EC"* && $said == *"loaded 0, error 193"* ]] || { echo "an ARM64EC DLL: $said"; return 1; }
    echo "damaged ARM64EC files are refused by name"
}
wanted() { [ -z "${ONLY:-}" ] || case " $ONLY " in *" $1 "*) ;; *) return 1 ;; esac; }
if wanted mixed; then mixed || { echo "FAILED: mixed"; failed=$((failed + 1)); }; fi
[ -x "$tools/aarch64-w64-mingw32-clang" ] || { echo "skipped: no compiler for ARM64 in $tools"; exit $failed; }
rm -rf "${out:?}/program" "${out:?}/lib" "${out:?}/ec" && mkdir -p "$out/program" "$out/lib" "$out/ec"
if [ "$(lipo -archs "$mast")" = x86_64 ]; then
    "$tools/arm64ec-w64-mingw32-clang" -O1 tests/arm/ec/hello.c -o "$out/ec/hello.exe" || exit 1
    said=$(timeout 60 "$mast" run "$out/ec/hello.exe" 2>&1) && failed=$((failed + 1))
    [[ $said == *"ARM64EC"*"arm64 build runs"* ]] && echo "ARM64EC programs are refused by name" || { echo "FAILED: an ARM64EC program with Rosetta 2: $said"; failed=$((failed + 1)); }
    "$tools/aarch64-w64-mingw32-clang" -O1 tests/arm/ec/hello.c -o "$out/ec/arm64.exe" || exit 1
    said=$(timeout 60 "$mast" run "$out/ec/arm64.exe" 2>&1) && failed=$((failed + 1))
    [[ $said == *"doesn't run this kind of Windows program"* ]] && echo "ARM64 programs are refused" || { echo "FAILED: an ARM64 program with Rosetta 2: $said"; failed=$((failed + 1)); }
    exit $failed
fi
try() { # name, program
    echo "== $1"
    timeout 120 "$mast" run "$2" || { echo "FAILED: $1, status $?"; failed=$((failed + 1)); }
}

if wanted program; then
    "$tools/aarch64-w64-mingw32-clang" -O1 -Wall -Wno-unused-variable tests/arm/program.c -o "$out/program/program.exe" && try program "$out/program/program.exe" || failed=$((failed + 1))
fi
if wanted program; then
    # `mast debug` has x86's registers alone, and says so.
    said=$(timeout 30 "$mast" debug --port 0 "$out/program/program.exe" 2>&1 < /dev/null) || true
    [[ $said == *"for ARM64"* ]] && echo "mast debug refuses ARM64" || { echo "FAILED: mast debug with a program for ARM64"; failed=$((failed + 1)); }
fi
if wanted gcc; then
    "$tools/aarch64-w64-mingw32-clang++" -O1 -static tests/arm/gcc.cpp -o "$out/program/gcc.exe" && try gcc "$out/program/gcc.exe" || failed=$((failed + 1))
fi

# The conformance tests, whose fields each say what they got and what Microsoft's page says.
if wanted conformance; then
    KIND=aarch64 ARM_TOOLS="$tools" OUT="$out/conformance" bash tests/conformance/build.sh || failed=$((failed + 1))
    for program in "$out"/conformance/*.exe; do
        name=$(basename "$program" .exe)
        mkdir -p "$out/in/$name" "$out/results"
        timeout 120 "$mast" run --in "$out/in/$name" "$program" > "$out/results/$name.txt" 2> "$out/results/$name.err" < /dev/null
        awk -F '\t' -v name="$name" 'NF == 7 { if ($6 == $7) good++; else { bad++; print name ": " $1 ", " $3 ", " $5 ": " $6 " and not " $7 } } $0 == "end" { ended = 1 }
            END { print name ": " good + 0 " right, " bad + 0 " wrong" (ended ? "" : ", and it stopped early"); exit bad || !ended }' "$out/results/$name.txt" || failed=$((failed + 1))
    done
fi

if wanted ec; then
    "$tools/arm64ec-w64-mingw32-clang" -O1 -Wall tests/arm/ec/hello.c -o "$out/ec/hello.exe" && try "ARM64EC hello" "$out/ec/hello.exe" || failed=$((failed + 1))
    "$tools/arm64ec-w64-mingw32-clang++" -O1 -static tests/arm/gcc.cpp -o "$out/ec/gcc.exe" && try "ARM64EC gcc" "$out/ec/gcc.exe" || failed=$((failed + 1))
    "$tools/arm64ec-w64-mingw32-clang" -O1 -Wall tests/arm/ec/code.c -o "$out/ec/code.exe" && try "ARM64EC: code that is made and changed" "$out/ec/code.exe" || failed=$((failed + 1))
    OUT="$out/quick" bash tests/arm/quick.sh || { echo "FAILED: the functions that ARM64EC code doesn't leave for"; failed=$((failed + 1)); }
    "$tools/arm64ec-w64-mingw32-clang" -O1 -Wall tests/arm/ec/quick.c -o "$out/ec/quick.exe" && try "ARM64EC: functions without x86-64 code" "$out/ec/quick.exe" || failed=$((failed + 1))
    "$mast" run "$out/ec/quick.exe" speed
    flags=(-O1 -Wall -fms-extensions)
    for kind in arm64ec x86_64; do
        mkdir -p "$out/ec/$kind"
        "$tools/$kind-w64-mingw32-clang" "${flags[@]}" -shared tests/arm/ec/library.c -o "$out/ec/$kind/library.dll" -Wl,--out-implib,"$out/ec/$kind.a" || failed=$((failed + 1))
        "$tools/$kind-w64-mingw32-clang++" -O1 -static -shared -DDLL tests/arm/ec/objects.cpp -o "$out/ec/$kind/objects.dll" -Wl,--out-implib,"$out/ec/objects-$kind.a" || failed=$((failed + 1))
    done
    for program in arm64ec x86_64; do for library in arm64ec x86_64; do
        at="$out/ec/$program-with-$library"; mkdir -p "$at"; cp "$out/ec/$library/"*.dll "$at/"
        "$tools/$program-w64-mingw32-clang" "${flags[@]}" tests/arm/ec/program.c "$out/ec/$program.a" -luser32 -o "$at/program.exe" && try "ARM64EC: a program of $program, a library of $library" "$at/program.exe" || failed=$((failed + 1))
        "$tools/$program-w64-mingw32-clang++" -O1 -static tests/arm/ec/objects.cpp "$out/ec/objects-$program.a" -o "$at/objects.exe" && try "ARM64EC: objects, a program of $program, a library of $library" "$at/objects.exe" || failed=$((failed + 1))
    done; done
    "$mast" run "$out/ec/arm64ec-with-x86_64/program.exe" speed
    # What goes between such a program and a bridge: functions and objects of either, also on the Mac's threads.
    KIND=arm64ec SUITES=bridge ARM_TOOLS="$tools" OUT="$out/bridge" bash tests/arm/suites.sh || failed=$((failed + 1))
    mkdir -p "$out/ec/late" && "$tools/arm64ec-w64-mingw32-clang" -O1 -Wall -shared -DDLL tests/arm/ec/late.c -o "$out/ec/late/late.dll" \
        && "$tools/llvm-dlltool" -m i386:x86-64 -d "$out/bridge/mbiecho.def" -l "$out/ec/late/bridge.a" \
        && "$tools/x86_64-w64-mingw32-clang" -O1 -Wall tests/arm/ec/late.c "$out/ec/late/bridge.a" -o "$out/ec/late/late.exe" \
        && MAST_BRIDGE_FOLDER="$out/bridge/bridges" try "ARM64EC: a DLL that comes late" "$out/ec/late/late.exe" || failed=$((failed + 1))
fi

library() { # name, then the functions
    local dll=$1; shift
    { echo "LIBRARY $dll"; echo EXPORTS; printf '%s\n' "$@"; } > "$out/lib/$dll.def"
    "$tools/llvm-dlltool" -m $machine -d "$out/lib/$dll.def" -l "$out/lib/$dll.lib"
}
kernel="ExitProcess GetProcessHeap HeapAlloc HeapFree"
# ARM64EC code has a name with # for each function, and some names are the linker's.
needs() { "$tools/llvm-nm" --defined-only "$1" | awk '{print $NF}' | sed 's/^#//' > "$out/lib/has"
    "$tools/llvm-nm" -u "$1" | awk '{print $NF}' | sed 's/^__imp_aux_//; s/^__imp_//; s/^#//' | grep -v '^__os_arm64x' | grep -vxFf "$out/lib/has" | sort -u | while read -r name; do
    case " $kernel " in *" $name "*) ;; *) echo "$name" ;; esac; done; }
for machine in arm64 arm64ec; do
target=aarch64; more=()
# Such a program describes itself with what llvm-mingw's library has for that.
[ $machine = arm64ec ] && { target=arm64ec; more=(-machine:arm64ec -include:_load_config_used "$tools/../aarch64-w64-mingw32/lib/libmingwex.a"); }
library kernel32.dll $kernel
for test in eh rtti seh; do
    for runtime in msvcr80 msvcr90 msvcr100 msvcr110 msvcr120 vcruntime140; do
        wanted $test || continue
        flags=(-DMAST)
        [ $runtime = vcruntime140 ] && flags=(-DLOCAL_NEW)
        [ $test = seh ] && flags+=(-fasync-exceptions)
        name="$test-$runtime"; [ $machine = arm64 ] || name="$test-$machine-$runtime"
        object="$out/$name.obj"
        "$tools/clang++" --target=$target-pc-windows-msvc -O2 -fexceptions -fcxx-exceptions -fms-extensions "${flags[@]}" \
            -c "tests/cxx/$test.cpp" -o "$object" || { failed=$((failed + 1)); continue; }
        names=($(needs "$object"))
        if [ $runtime = vcruntime140 ]; then
            own=()
            for name in "${names[@]}"; do case $name in puts|qsort|exit) ;; *) own+=("$name") ;; esac; done
            library vcruntime140.dll "${own[@]}"
            library api-ms-win-crt-stdio-l1-1-0.dll puts
            library api-ms-win-crt-utility-l1-1-0.dll qsort
            library api-ms-win-crt-runtime-l1-1-0.dll exit
            libs=("$out"/lib/{vcruntime140,api-ms-win-crt-stdio-l1-1-0,api-ms-win-crt-utility-l1-1-0,api-ms-win-crt-runtime-l1-1-0}.dll.lib)
        else
            library $runtime.dll "${names[@]}"
            libs=("$out/lib/$runtime.dll.lib")
        fi
        "$tools/lld-link" -nologo -out:"$out/program/$name.exe" -entry:entry -subsystem:console -nodefaultlib "$object" "${libs[@]}" \
            "$out/lib/kernel32.dll.lib" ${more[@]+"${more[@]}"} || { failed=$((failed + 1)); continue; }
        try "$test, $runtime, $machine" "$out/program/$name.exe"
    done
done
done
exit $failed
