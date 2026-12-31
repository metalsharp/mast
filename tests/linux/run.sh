#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/linux/run.sh: `mast run -linux`, see docs/linux.md. The programs are made here with zig (brew install zig): those of this folder,
# and LKD's own cases from src/lkd/tests. MAST_LINUX_SYSTEM names a folder with the files of a Linux system; with it programs of that system run
# too. MAST_LINUX_SDL names SDL 3's library for Linux, where that system has none. LONG=1 gives LKD's two longest cases more time.
set -uo pipefail
cd "$(dirname "$0")/../.."
here=tests/linux out=$PWD/build/tests/linux mast=${MAST:-build/mast.framework/Helpers/mast}
case $mast in /*) ;; *) mast=$PWD/$mast ;; esac
[ -d "$(dirname "$mast")/mast-linux.app" ] || { echo "linux: this package runs no Linux programs, as src/lkd wasn't there: tools/engines.sh fetch lkd"; exit 1; }
command -v zig > /dev/null || { echo "linux: needs zig: brew install zig"; exit 1; }
limit=$PWD/src/lkd/lkd/tools/runtest.sh cases=$PWD/src/lkd/tests
rm -rf "$out" && mkdir -p "$out/said"
apart=$(mktemp -d /private/tmp/mast-linux.XXXXXX)
trap 'rm -rf "$apart"' EXIT
export mast out limit here cases
# For the Windows programs: containers of the test's own, and the starter of the Linux half shows what is in its process.
export MAST_CONTAINERS="$out/containers" MAST_LINUX_HALF_TELLS=1
# Windows, sound and graphics work as ever, but nobody sees or hears them.
export MAST_LINUX_HIDDEN=1

musl="zig cc -target x86_64-linux-musl -O1 -g0"
make() { "$@" 2> "$out/make.$$.$RANDOM" || { echo "linux: can't make: $*"; exit 1; }; }
make $musl -static -fno-PIE -no-pie -Wl,--image-base=0x400000 "$here/fixed.c" -o "$out/fixed" &
make $musl -static-pie -fPIE "$here/rdpid.c" -o "$out/rdpid" &
make $musl -static-pie -fPIE "$here/work.c" -o "$out/work" &
make $musl -static-pie -fPIE "$here/screen.c" -o "$out/screen" &
for name in gpu tone d3d pad wine; do make zig cc -target x86_64-linux-gnu.2.36 -O1 -g0 -w "$here/$name.c" -o "$out/$name" -ldl -lpthread -lm & done
wait
export musl
compile() { # LKD's: NAME, without a C library or with glibc
  local name=${1##*/}; name=${name%.c}
  case $1 in
  */elf-*) zig cc -target x86_64-linux-musl -static -nostdlib -ffreestanding -fno-stack-protector -fno-builtin -fno-PIE -no-pie -O1 -g0 \
    -Wl,-z,norelro -Wl,--image-base=0x400000 -Wl,--build-id=none $(cat "${1%.c}.flags" 2> /dev/null) "$1" -o "$out/$name" 2> "$out/said/$name.made" ;;
  *) zig cc -target x86_64-linux-gnu.2.36 -O1 -g0 "$1" -o "$out/$name" -lpthread 2> "$out/said/$name.made" ;;
  esac || echo "FAILED to make $name"
}
export -f compile
cp "$here/shell.sh" "$here/desktop.sh" "$out/"
# One in a library, as a game that a running Steam starts, whose switch is in the choices, see app/CORE.md.
mkdir -p "$out/library/Game" "$out/library/Other"
make x86_64-w64-mingw32-gcc -O1 -Wall -static "$here/windows.c" -o "$out/windows.exe"
make x86_64-w64-mingw32-gcc -O1 -Wall -static "$here/across.c" -o "$out/across.exe"
make i686-w64-mingw32-gcc -O1 -Wall -static "$here/windows.c" -o "$out/windows32.exe"
cp "$out/windows.exe" "$out/library/Game/game.exe" && cp "$out/windows.exe" "$out/library/Other/other.exe"
[ -z "${MAST_LINUX_SDL:-}" ] || cp "$MAST_LINUX_SDL" "$out/libSDL3.so.0"
# w39 goes to 32-bit code, which Mast has only in Windows programs. w25 are about LKD's own runner.
all=$(ls "$cases"/elf-x86_64/src/w*.c | grep -v w39_)
[ -z "${MAST_LINUX_SYSTEM:-}" ] || all="$all
$(ls "$cases"/glibc-x86_64/src/w*.c | grep -v w25_)"
echo "$all" | xargs -P 4 -I{} bash -c 'compile "$1"' - {}

# NAME SECONDS WANTED ARGUMENTS...: it ends with 0, or says the text that is wanted.
one() {
  local name=$1 seconds=$2 wanted=$3 said=$out/said/$1; shift 3
  case $name in pads | udev | sdl) export MAST_PADS=$out/$name.txt; echo "0 0 0 0 0 0 0 0" > "$MAST_PADS" ;; esac      # controllers that are only this file
  (cd "$out" && "$limit" "$seconds" "$mast" run -linux ${MAST_LINUX_SYSTEM:+--root "$MAST_LINUX_SYSTEM"} "$@") > "$said" 2>&1
  local code=$?
  if [ -n "$wanted" ] && grep -qF -- "$wanted" "$said"; then echo "passed: $name"
  elif [ -z "$wanted" ] && [ $code = 0 ]; then echo "passed: $name"
  else echo "FAILED: $name, exit $code: $(grep -m2 FAIL "$said" || tail -1 "$said")"; fi
}
export -f one
long() { if [ -n "${LONG:-}" ]; then echo "$1"; else echo "$2"; fi; }
{
  for name in fixed rdpid work; do echo "$name|30||./$name"; done
  while IFS= read -r source; do
    name=$(basename "$source" .c)
    case $name in
    # A null selector in DS reads as 0x2B: see docs/linux.md. The other's last two are 32-bit code.
    w16_*) echo "$name|40|FAILED 8/9|./$name" ;;
    w38_*) echo "$name|40|FAILED 11/13|./$name" ;;
    w30_*) ;;
    w33_*) echo "$name|60||./$name $(long '100 20000 8' '40 2000 4')" ;;
    w34_*) echo "$name|100||./$name $(long '' 5)" ;;
    *) echo "$name|60||./$name" ;;
    esac
  done <<< "$all"
  if [ -n "${MAST_LINUX_SYSTEM:-}" ]; then
    echo "pads|40||./pad pads.txt"
    echo "udev|40||./pad udev.txt udev"
    echo "uname|20|x86_64 GNU/Linux|uname -a"
    # A Windows program with a Linux process beside it, see docs/windows-on-linux.md.
    echo "win half|40|libc.so.6|./windows.exe on"
    echo "win|40||./windows.exe on"
    echo "win32|40||./windows32.exe on"
    echo "across|60|all of it|./across.exe"
    echo 'win child|40||./windows.exe start on D:\\windows.exe'
    echo "wine|40||./wine"
    echo "shell|40|100000 100000|sh ./shell.sh"
    for name in click gl vulkan cube gears sound d3d9 d3d11 d3d12 sdl; do echo "$name|40||sh ./desktop.sh $name"; done
  fi
} | xargs -P 4 -I{} bash -c 'IFS="|" read -r name seconds wanted line <<< "$1"; read -r -a words <<< "$line"; one "$name" "$seconds" "$wanted" "${words[@]}"' - {} | tee "$out/result"

# This one wants a folder that only the program sees, with another folder of the Mac in it, which `mast run` has no words for.
if [ -n "${MAST_LINUX_SYSTEM:-}" ]; then
  mkdir -p "$apart/case" && cp "$out/w30_scmdev" "$apart/case/"
  "$limit" 40 "$(dirname "$mast")/mast-linux.app/Contents/MacOS/mast-linux" --root "$MAST_LINUX_SYSTEM" --share /mast/case="$apart/case" /mast/case/w30_scmdev /mast case \
    > "$out/said/w30_scmdev" 2>&1 && echo "passed: w30_scmdev" || echo "FAILED: w30_scmdev: $(grep -m2 FAIL "$out/said/w30_scmdev")"
fi | tee -a "$out/result"

# Windows programs without the switch, and the switch of one game: what a launcher starts has it, and the launcher and other games don't.
windows() { # NAME ARGUMENTS...
  local name=$1; shift
  if (cd "$out" && "$limit" 40 "$mast" run "$@") > "$out/said/$name" 2>&1; then echo "passed: $name"; else echo "FAILED: $name: $(grep -m2 FAIL "$out/said/$name" || tail -1 "$out/said/$name")"; fi | tee -a "$out/result"
}
windows "win off" ./windows.exe off
windows "win32 off" ./windows32.exe off
if [ -n "${MAST_LINUX_SYSTEM:-}" ]; then
  printf 'choices 1\nlibrary %s\n\ngame %s/Game\nlinux %s\n' "$(realpath "$out/library")" "$(realpath "$out/library")" "$MAST_LINUX_SYSTEM" > "$out/choices.conf"
  export MAST_CHOICES="$out/choices.conf"
  windows "switch, the game" ./windows.exe start on 'D:\library\Game\game.exe'
  windows "switch, another game" ./windows.exe start off 'D:\library\Other\other.exe'
  windows "switch, the launcher" ./windows.exe off
  (cd "$out" && MAST_TRACE='*' "$limit" 40 "$mast" run -linux --root "$MAST_LINUX_SYSTEM" ./windows.exe call) > "$out/said/win trace" 2>&1
  { grep -q 'service 0x002.*"/proc/self/maps"' "$out/said/win trace" && echo "passed: win trace" || echo "FAILED: win trace"; } | tee -a "$out/result"
  unset MAST_CHOICES
fi

# What the command says itself.
says() { # TEXT CODE ARGUMENTS...
  local text=$1 code=$2 got; shift 2
  got=$(cd "$out" && "$limit" 20 "$mast" run "$@" 2>&1); local r=$?
  if [ $r = "$code" ] && [[ $got == *"$text"* ]]; then echo "passed: mast run $*"; else echo "FAILED: mast run $*: exit $r: $got"; fi | tee -a "$out/result"
}
says "mast run -linux starts it" 126 ./work
says "is for Linux programs" 64 --root / ./work
says "there is no such program" 127 -linux ./nothing
says "no program for Linux" 126 -linux "$PWD/$here/run.sh"
says "can't have --sandbox" 126 -linux --sandbox ./work
says "ok   the program" 0 --linux ./fixed
if grep -q FAILED "$out/result"; then echo "linux: FAILED"; exit 1; fi
echo "linux: all $(grep -c passed "$out/result") passed"
