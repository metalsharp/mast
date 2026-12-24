#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/cxx/run.sh: C++ of Microsoft's ABI with every Visual C++ runtime that Mast has, from Visual Studio 2005's
# msvcr80.dll to vcruntime140.dll: exceptions (eh.cpp), run-time type information with the runtime's classes
# (rtti.cpp), and Windows' exceptions as C++ ones (seh.cpp). Each is built by Clang for x86_64-pc-windows-msvc,
# then linked by mingw-w64's ld to import libraries of each runtime, which dlltool makes from the names the object
# needs.
# `host/build.sh` comes first. The exit code is the number of runtimes that failed.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/cxx out=build/tests/cxx
rm -rf "$out" && mkdir -p "$out/program" "$out/containers" "$out/lib"
clang=$(command -v /opt/homebrew/opt/llvm/bin/clang++ || command -v clang++)
mingw_lib=$(dirname "$(x86_64-w64-mingw32-gcc -print-libgcc-file-name)")/../../../../x86_64-w64-mingw32/lib
nm=$(command -v /opt/homebrew/opt/llvm/bin/llvm-nm || command -v llvm-nm)
library() { # name, then the functions
    local dll=$1; shift
    { echo "LIBRARY $dll"; echo EXPORTS; printf '%s\n' "$@"; } > "$out/lib/$dll.def"
    x86_64-w64-mingw32-dlltool -d "$out/lib/$dll.def" -l "$out/lib/lib$dll.a"
}
# What an object needs from outside it: what it imports, and the functions it calls by name. kernel32's are
# mingw-w64's; the C library's, under vcruntime140.dll, are those of the Universal runtime's API sets.
kernel=" ExitProcess GetProcessHeap HeapAlloc HeapFree "
needs() { "$nm" -u "$1" | awk '{print $NF}' | sed 's/^__imp_//' | sort -u | while read -r name; do
    case "$kernel" in *" $name "*) ;; *) echo "$name" ;; esac; done; }
failed=0
for test in eh rtti seh; do
    for runtime in msvcr80 msvcr90 msvcr100 msvcr110 msvcr120 vcruntime140; do
        flags=(-DMAST)
        [ $runtime = vcruntime140 ] && flags=(-DLOCAL_NEW)
        [ $test = seh ] && flags+=(-fasync-exceptions)
        "$clang" --target=x86_64-pc-windows-msvc -O2 -fexceptions -fcxx-exceptions -fms-extensions "${flags[@]}" \
            -c "$here/$test.cpp" -o "$out/$test-$runtime.o"
        names=($(needs "$out/$test-$runtime.o"))
        if [ $runtime = vcruntime140 ]; then
            own=()
            for name in "${names[@]}"; do case $name in puts|qsort|exit) ;; *) own+=("$name") ;; esac; done
            library vcruntime140.dll "${own[@]}"
            library api-ms-win-crt-stdio-l1-1-0.dll puts
            library api-ms-win-crt-utility-l1-1-0.dll qsort
            library api-ms-win-crt-runtime-l1-1-0.dll exit
            libs=("$out/lib/libvcruntime140.dll.a" "$out/lib/libapi-ms-win-crt-stdio-l1-1-0.dll.a"
                "$out/lib/libapi-ms-win-crt-utility-l1-1-0.dll.a" "$out/lib/libapi-ms-win-crt-runtime-l1-1-0.dll.a")
        else
            library $runtime.dll "${names[@]}"
            libs=("$out/lib/lib$runtime.dll.a")
        fi
        x86_64-w64-mingw32-ld -o "$out/program/$test-$runtime.exe" -e entry --subsystem console "$out/$test-$runtime.o" \
            "${libs[@]}" -L"$mingw_lib" -lkernel32
        echo "== $test, $runtime"
        MAST_CONTAINERS="$PWD/$out/containers" MAST_LOGS=none build/mast.framework/Helpers/mast run "$out/program/$test-$runtime.exe" \
            || failed=$((failed + 1))
    done
done
# Microsoft's own C++ library shipped beside the program, when the redistributables are in build/downloads, which
# are never in the repository: msvcp140 and vcruntime140_1 on Mast's vcruntime140; the same with Microsoft's
# vcruntime140 too, which then takes Mast's place; and msvcp120, on Mast's msvcr120 and on Microsoft's.
redist=build/downloads/vcredist
if [ -f "$redist/2015-2022/files/msvcp140.dll_amd64" ] && [ -f "$redist/2013/files/F_CENTRAL_msvcp120_x64" ]; then
    for setup in 140 140-all 120 120-all; do
        dir="$out/program/msvcp-$setup"
        mkdir -p "$dir"
        case $setup in
            140*) flags=(-DV140); runtime=vcruntime140; cpp=msvcp140.dll ;;
            *) flags=(-DV120); runtime=msvcr120; cpp=msvcp120.dll ;;
        esac
        "$clang" --target=x86_64-pc-windows-msvc -O2 -fexceptions -fcxx-exceptions -fms-extensions "${flags[@]}" \
            -c "$here/msvcp.cpp" -o "$out/msvcp-$setup.o"
        names=($(needs "$out/msvcp-$setup.o"))
        mine=() theirs=()
        for name in "${names[@]}"; do
            # exception_ptr's functions are msvcp140's from Visual Studio 2015 on, and the C runtime's before.
            case $name in
                '?_X'*|'?uncaught'*|'?_Random'*|_Xtime*|_Query*|_Thrd*) mine+=("$name") ;;
                '?__ExceptionPtr'*) case $setup in 120*) theirs+=("$name") ;; *) mine+=("$name") ;; esac ;;
                *) theirs+=("$name") ;;
            esac
        done
        library $cpp "${mine[@]}"
        libs=("$out/lib/lib$cpp.a")
        if [ $runtime = vcruntime140 ]; then
            own=()
            for name in "${theirs[@]}"; do case $name in puts|exit) ;; *) own+=("$name") ;; esac; done
            library vcruntime140.dll "${own[@]}"
            library api-ms-win-crt-stdio-l1-1-0.dll puts
            library api-ms-win-crt-runtime-l1-1-0.dll exit
            libs+=("$out/lib/libvcruntime140.dll.a" "$out/lib/libapi-ms-win-crt-stdio-l1-1-0.dll.a" "$out/lib/libapi-ms-win-crt-runtime-l1-1-0.dll.a")
        else
            library msvcr120.dll "${theirs[@]}"
            libs+=("$out/lib/libmsvcr120.dll.a")
        fi
        x86_64-w64-mingw32-ld -o "$dir/msvcp.exe" -e entry --subsystem console "$out/msvcp-$setup.o" "${libs[@]}" -L"$mingw_lib" -lkernel32
        case $setup in
            140) cp "$redist/2015-2022/files/msvcp140.dll_amd64" "$dir/msvcp140.dll"
                 cp "$redist/2015-2022/files/vcruntime140_1.dll_amd64" "$dir/vcruntime140_1.dll" ;;
            140-all) cp "$redist/2015-2022/files/msvcp140.dll_amd64" "$dir/msvcp140.dll"
                 cp "$redist/2015-2022/files/vcruntime140_1.dll_amd64" "$dir/vcruntime140_1.dll"
                 cp "$redist/2015-2022/files/vcruntime140.dll_amd64" "$dir/vcruntime140.dll" ;;
            120) cp "$redist/2013/files/F_CENTRAL_msvcp120_x64" "$dir/msvcp120.dll" ;;
            120-all) cp "$redist/2013/files/F_CENTRAL_msvcp120_x64" "$dir/msvcp120.dll"
                 cp "$redist/2013/files/F_CENTRAL_msvcr120_x64" "$dir/msvcr120.dll" ;;
        esac
        echo "== msvcp, $setup"
        MAST_CONTAINERS="$PWD/$out/containers" MAST_LOGS=none build/mast.framework/Helpers/mast run "$dir/msvcp.exe" || failed=$((failed + 1))
    done
else
    echo "msvcp: skipped, without Microsoft's redistributables in $redist"
fi
exit $failed
