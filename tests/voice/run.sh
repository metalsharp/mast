#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/voice/run.sh: what VoiceOver, or any other client of macOS's accessibility, finds in a program's windows and can do there.
# Nothing here is such a client, which would need the user's permission: a script of MAST_INPUT_SCRIPT walks the views' own elements in
# the program's process, writes them into a file and performs their actions. The programs have the standard controls, an IAccessible of
# their own, and providers of UI Automation, for x64, x86 and, with an llvm-mingw that ARM_TOOLS names, ARM64. One hangs as it is asked,
# one is slow, one ends its window, one ends itself, and one has a window of another thread's.
# With NET=1, windows of Windows Forms and WPF on .NET 10 too, for which tests/dotnet10/run.sh says what has to be there.
# expected/ has what each finds, says and tells; KEEP=1 writes that anew. MAST names another mast, ONLY the cases to run.
set -uo pipefail
cd "$(dirname "$0")/../.."
root=$PWD out=$PWD/build/tests/voice
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
arm=${ARM_TOOLS:-$PWD/build/lab/arm/llvm/bin}
rm -rf "${out:?}/run" && mkdir -p "$out/run" "$out/apps"
export MAST_CONTAINERS="$out/containers" MAST_CACHES="$out/caches" MAST_TRANSLATIONS="$out/translations" MAST_AUDIO=null MAST_LOGS=none MAST_CHOICES=none \
  MAST_BUNDLES="$out/bundles" MAST_AGENTS="$out/agents" MAST_ALERT_LOG="$out/alerts" MAST_DOCK_LOG="$out/dock" MAST_PASTEBOARD="mast.test.voice$$"
failed=0 passed=0
wanted() { [ -z "${ONLY:-}" ] || case " $ONLY " in *" $1 "*) ;; *) return 1 ;; esac; }
bad() { echo "$1: FAILED${2:+, $2}"; failed=$((failed + 1)); }

widths="64 32"
build() { # name, source, libraries
    local gnu=g++ clang=clang++
    case $2 in *.c) gnu=gcc clang=clang ;; esac
    x86_64-w64-mingw32-$gnu -O1 -Wall -static "$2" -o "$out/apps/$1-64.exe" $3 && i686-w64-mingw32-$gnu -O1 -Wall -static "$2" -o "$out/apps/$1-32.exe" $3 || { bad "$1" "it doesn't compile"; return; }
    [ ! -x "$arm/aarch64-w64-mingw32-$clang" ] || "$arm/aarch64-w64-mingw32-$clang" -O1 -Wall -static "$2" -o "$out/apps/$1-arm64.exe" $3 || bad "$1" "it doesn't compile for ARM64"
}
case "${TARGET:-}" in x86_64*) arm=/none;; esac    # Rosetta is for x86-64 processes only
[ ! -x "$arm/aarch64-w64-mingw32-clang++" ] && echo "no compiler for ARM64 in $arm: x64 and x86 alone" || widths="64 32 arm64"
build controls tests/voice/controls.c "-lcomctl32 -lgdi32"
build accessible tests/voice/accessible.cpp "-lole32 -loleaut32 -luuid"
build uia tests/voice/uia.cpp "-lole32 -loleaut32 -luuid"

# All that a run found, said and told, in one text. How often a window's layout changes depends on the moment, and so does the order of
# what is told: changes that follow each other quickly come with one description of the window, in the order of its elements.
gather() { # the run's files
    for i in 0 1 2 3 4; do [ ! -f "$1.$i.txt" ] || { echo "== tree $i"; cat "$1.$i.txt"; }; done
    echo "== said"; tr -d '\r' < "$1.said"
    echo "== told"; { cat "$1.log" 2>/dev/null; true; } | grep -v AXLayoutChanged | LC_ALL=C sort
    echo "== script"; grep -v "^done" "$1.input" 2>/dev/null
    return 0
}
compare() { # case, width, status, wanted status
    local at="$out/run/$1-$2"
    gather "$at" > "$at.all"
    [ -z "${KEEP:-}" ] || [ "$2" != "${KEEP_WIDTH:-64}" ] || cp "$at.all" "tests/voice/expected/$1.txt"
    if [ "$3" != "$4" ]; then bad "$1, $2" "status $3"; tail -5 "$at.err"; return; fi
    if diff "tests/voice/expected/$1.txt" "$at.all" > "$at.diff"; then echo "$1, $2: passed"; passed=$((passed + 1)); else bad "$1, $2"; head -30 "$at.diff"; fi
}
try() { # case, program, script, argument, wanted status
    local width at status
    wanted "$1" || return 0
    for width in $widths; do
        at="$out/run/$1-$width"
        sed "s#OUT#$at#" "tests/voice/$3.script" > "$at.script"
        MAST_VOICE_LOG="$at.log" MAST_INPUT_LOG="$at.input" MAST_INPUT_SCRIPT="$at.script" timeout 60 "$mast" run "$out/apps/$2-$width.exe" $4 > "$at.said" 2> "$at.err"
        status=$?
        compare "$1" "$width" $status "$5"
    done
}
try controls controls controls "" 0
try menu controls menu "" 0
try accessible accessible accessible "" 0
try uia uia uia "" 0
try hang accessible hang hang 0
try slow accessible hang slow 0
try gone accessible gone gone 0
try dies accessible gone dies 7
try thread accessible thread thread 0
try stuck accessible stuck stuck 0

if [ -n "${NET:-}" ]; then
    net=$out/net from=$root/build/downloads/dotnet10 mono=$root/build/third_party/mono/host/bin/mono
    compiler=$(ls -d "$root"/build/third_party/mono/wine-mono-[0-9]*/lib/mono/4.5/csc.exe 2>/dev/null | tail -1)
    for width in x64 x86; do
        ls "$net/$width"/*/Program\ Files*/dotnet/dotnet.exe > /dev/null 2>&1 && continue
        mkdir -p "$net"
        MAST_CONTAINERS="$net/$width" timeout 180 "$mast" run "$(ls "$from"/windowsdesktop-runtime-10*-win-$width.exe | tail -1)" /install /quiet /norestart > "$net/install-$width.txt" 2>&1 || bad "the installer of .NET 10, $width"
    done
    shared=$(ls -d "$net"/x64/*/"Program Files/dotnet/shared") use=()
    for f in "$shared"/Microsoft.NETCore.App/*/{System*,netstandard,Microsoft.Win32*}.dll; do case $f in *Native*) ;; *) use+=("-r:$f") ;; esac; done
    for f in "$shared"/Microsoft.WindowsDesktop.App/*/*.dll; do if file "$f" | grep "Mono/.Net" > /dev/null; then use+=("-r:$f"); fi; done
    mkdir -p "$net/apps"
    "$mono" "$compiler" -nologo -noconfig -nostdlib -optimize -langversion:latest -nowarn:1701,1702,8632 -t:exe "${use[@]}" -out:"$net/apps/net.dll" tests/voice/net.cs || bad "net" "it doesn't compile"
    echo '{"runtimeOptions":{"tfm":"net10.0","framework":{"name":"Microsoft.WindowsDesktop.App","version":"10.0.0"}}}' > "$net/apps/net.runtimeconfig.json"
    for name in forms wpf; do
        wanted $name || continue
        for width in x64 x86; do
            at="$out/run/$name-$width"
            container=$(ls -d "$net/$width"/*/); program="$container/Program Files/dotnet/dotnet.exe"
            [ -f "$program" ] || program="$container/Program Files (x86)/dotnet/dotnet.exe"
            sed "s#OUT#$at#" "tests/voice/$name.script" > "$at.script"
            MAST_CONTAINERS="$net/$width" MAST_INPUT_LOG="$at.input" MAST_INPUT_SCRIPT="$at.script" timeout 90 "$mast" run --in "$net/apps" --container "$(basename "$container")" "$program" 'E:\net.dll' $name > "$at.said" 2> "$at.err"
            KEEP_WIDTH=x64 compare $name $width $? 0
        done
    done
fi
[ $failed = 0 ] && echo "voice: $passed passed" || { echo "voice: $failed FAILED, $passed passed"; exit 1; }
