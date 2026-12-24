#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/narrow/cxx.sh [TEST...]: tests/cxx's programs as 32-bit ones, with x86's exceptions, whose handlers are linked at
# FS:0. Each is built by Clang for i686-pc-windows-msvc and linked to each Visual C++ runtime. `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/cxx out=build/tests/narrow/cxx
rm -rf "$out" && mkdir -p "$out/program" "$out/containers" "$out/lib"
mast=${MAST:-build/mast.framework/Helpers/mast}
clang=$(command -v /opt/homebrew/opt/llvm/bin/clang++ || command -v clang++)
nm=$(command -v /opt/homebrew/opt/llvm/bin/llvm-nm || command -v llvm-nm)
mingw_lib=$(dirname "$(i686-w64-mingw32-gcc -print-libgcc-file-name)")/../../../../i686-w64-mingw32/lib
library() { # name, then the functions
    local dll=$1; shift
    { echo "LIBRARY $dll"; echo EXPORTS; printf '%s\n' "$@"; } > "$out/lib/$dll.def"
    i686-w64-mingw32-dlltool -k -d "$out/lib/$dll.def" -l "$out/lib/lib$dll.a"
}
# C names have an underscore before them, which the import's name hasn't.
needs() { "$nm" -u "$1" | awk '{print $NF}' | sed -e 's/^__imp_//' -e 's/^_//' | sort -u | grep -v '^ExitProcess@\|^GetProcessHeap@\|^HeapAlloc@\|^HeapFree@\|@feat'; }
failed=0
tests=("$@"); [ $# -gt 0 ] || tests=(eh rtti seh classes)
for test in "${tests[@]}"; do
    for runtime in msvcrt msvcr80 msvcr90 msvcr100 msvcr110 msvcr120 vcruntime140; do
        [ $runtime = msvcrt ] && [ $test = rtti ] && continue
        # vcruntime140 has no classes: they are in the program.
        [ $test = classes ] && case $runtime in msvcrt|vcruntime140) continue ;; esac
        flags=(-DMAST)
        [ $runtime = vcruntime140 ] && flags=(-DLOCAL_NEW)
        [ $test = seh ] && flags+=(-fasync-exceptions)
        [ $test = classes ] && case $runtime in msvcr1*) flags+=(-DEXCEPTION_PTR) ;; esac
        "$clang" --target=i686-pc-windows-msvc -O2 -fexceptions -fcxx-exceptions -fms-extensions "${flags[@]}" \
            -c "$here/$test.cpp" -o "$out/$test-$runtime.o"
        # The list of handlers that Windows would check, which this linker doesn't make into the image's table.
        i686-w64-mingw32-objcopy -R .sxdata "$out/$test-$runtime.o"
        names=($(needs "$out/$test-$runtime.o"))
        if [ $runtime = vcruntime140 ]; then
            own=()
            for name in "${names[@]}"; do case $name in puts|qsort|exit) ;; *) own+=("$name") ;; esac; done
            library vcruntime140.dll "${own[@]}"
            library api-ms-win-crt-stdio-l1-1-0.dll puts
            library api-ms-win-crt-utility-l1-1-0.dll qsort
            library api-ms-win-crt-runtime-l1-1-0.dll exit
            libs=("$out"/lib/libvcruntime140.dll.a "$out"/lib/libapi-ms-win-crt-*.dll.a)
        else
            library $runtime.dll "${names[@]}"
            libs=("$out/lib/lib$runtime.dll.a")
        fi
        i686-w64-mingw32-ld -o "$out/program/$test-$runtime.exe" -e _entry --subsystem console "$out/$test-$runtime.o" \
            "${libs[@]}" -L"$mingw_lib" -lkernel32
        echo "== $test, $runtime"
        MAST_CONTAINERS="$PWD/$out/containers" MAST_LOGS=none "$mast" run "$out/program/$test-$runtime.exe" || failed=$((failed + 1))
    done
done
echo "$failed failed"
exit $failed
