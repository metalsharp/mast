#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# build.sh [STAGE...]: builds Wine Mono from src/wine-mono, for x86 and x86_64, with FNA, FAudio, FNAMF, FNA3D,
# MojoShader, SDL3, Windows Forms, WPF, monoDX and System.Speech, into
# build/third_party/mono/wine-mono-VERSION/. Every tool that runs is an arm64 program of this Mac.
#
# Stages, in order; without arguments all that aren't done yet: tools source host image install.
# JOBS=N sets the parallel jobs (4). MIN_FREE=N is the free memory, in percent, under which a stage doesn't start (35).
#
# Mono's build can't work in a path with a space, so all of it happens on a disk image,
# build/third_party/wine-mono-work.sparseimage, mounted at /private/tmp/wine-mono-build. Its fixed path also keeps the
# folders of the person who builds out of the files that come out. To build from nothing, detach it and give another
# file as DISK=, with another folder for the results as OUT= if the present ones shall stay.
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
here=$root/third_party/wine-mono
source=$root/src/wine-mono
downloads=$root/build/downloads/wine-mono
disk=${DISK:-$root/build/third_party/wine-mono-work.sparseimage}
out=${OUT:-$root/build/third_party/mono}
logs=$root/build/logs/wine-mono
work=/private/tmp/wine-mono-build
tools=$work/tools
src=$work/src
jobs=${JOBS:-4}

brew=${HOMEBREW_PREFIX:-/opt/homebrew}
llvm_version=20261215
llvm_name=llvm-mingw-$llvm_version-ucrt-macos-universal

say() { printf '%s %s\n' "$(date +%H:%M:%S)" "$*"; }
die() { say "error: $*" >&2; exit 1; }

# fetch FOLDER FILE URL SHA256: downloads an archive once and checks it.
fetch() {
  local file=$downloads/$1/$2
  mkdir -p "$downloads/$1"
  [ -f "$file" ] || { curl -fsSL -o "$file.part" "$3" && mv "$file.part" "$file"; }
  [ "$(shasum -a 256 "$file" | cut -d' ' -f1)" = "$4" ] || die "$file has another SHA-256 than $4"
}

room() {
  local free
  free=$(sysctl -n kern.memorystatus_level)
  while [ "$free" -lt "${MIN_FREE:-35}" ]; do
    say "waiting: $free% of the memory is free"; sleep 30; free=$(sysctl -n kern.memorystatus_level)
  done
}

mount_disk() {
  mkdir -p "$(dirname "$disk")" "$logs"
  [ -f "$disk" ] || hdiutil create -quiet -size 60g -type SPARSE -fs 'Case-sensitive APFS' -volname wine-mono-build "$disk"
  mount | grep -q " on $work " || hdiutil attach -quiet -nobrowse -mountpoint "$work" "$disk"
  mount | grep -q " on $work " || die "$work isn't mounted"
}

# The tools come before those of the system: GNU make (the system's 3.81 is too old), GNU sed and coreutils.
environment() {
  export PATH=$tools/bin:$brew/opt/gnu-sed/libexec/gnubin:$brew/opt/coreutils/libexec/gnubin:$brew/bin:/usr/bin:/bin:/usr/sbin:/sbin
  export LC_ALL=C LANG=C TZ=UTC
  export CMAKE_POLICY_VERSION_MINIMUM=3.5   # CMake 4 refuses the older minimum of some components without it
  unset CFLAGS CXXFLAGS LDFLAGS CPPFLAGS MAKEFLAGS MONO_PATH || true
}

stage_tools() {
  local tool
  for tool in "$brew/opt/gnu-sed/libexec/gnubin/sed" "$brew/opt/coreutils/libexec/gnubin/cp" "$brew/bin/cmake" \
      "$brew/bin/autoconf" "$brew/bin/automake" "$brew/bin/glibtoolize" "$brew/bin/pkg-config" "$brew/bin/msgfmt"; do
    [ -x "$tool" ] || die "missing: $tool"
    file -L "$tool" | grep -q 'x86_64' && ! file -L "$tool" | grep -q arm64 && die "$tool isn't an arm64 program"
  done
  fetch make make-4.4.1.tar.gz https://ftp.gnu.org/gnu/make/make-4.4.1.tar.gz \
    dd16fb1d67bfab79a72f5e8390735c49e3e8e70b4945a15ab1f81ddb78658fb3
  fetch llvm-mingw $llvm_name.tar.xz \
    https://github.com/mstorsjo/llvm-mingw/releases/download/$llvm_version/$llvm_name.tar.xz \
    b4351e7d29b9b0a706802a29e9006b0c617e06608d8d781d521d463c783bf46c
  fetch libgdiplus libgdiplus-6.2.tar.gz https://dl.winehq.org/mono/sources/libgdiplus/libgdiplus-6.2.tar.gz \
    683adb7d99d03f6ee7985173a206a2243f76632682334ced4cae2fcd20c83bc9
  mkdir -p "$tools/src" "$tools/bin"
  if [ ! -x "$tools/bin/make" ]; then
    tar xf "$downloads/make/make-4.4.1.tar.gz" -C "$tools/src"
    (cd "$tools/src/make-4.4.1" && ./configure --prefix="$tools" --disable-nls && make -j"$jobs" && make install)
  fi
  if [ ! -d "$tools/$llvm_name" ]; then
    tar xf "$downloads/llvm-mingw/$llvm_name.tar.xz" -C "$tools"
  fi
  # WPF calls the interface compiler without a target's name; the headers that it makes are the same for each.
  printf '#!/bin/sh\nexec %s "$@"\n' "$tools/$llvm_name/bin/x86_64-w64-mingw32-widl" > "$tools/bin/widl"
  chmod +x "$tools/bin/widl"
  # Mono's resource compiler reads pictures with libgdiplus.
  if [ ! -f "$tools/lib/libgdiplus.dylib" ]; then
    tar xf "$downloads/libgdiplus/libgdiplus-6.2.tar.gz" -C "$tools/src"
    (cd "$tools/src/libgdiplus-6.2" && ./configure --prefix="$tools" --without-x11 --disable-static \
      CPPFLAGS="-I$brew/include" LDFLAGS="-L$brew/lib" CFLAGS="-O2 -Wno-error" &&
      make -C src -j"$jobs" && make -C src install)
  fi
  file "$tools/lib/libgdiplus.dylib" | grep -q arm64 || die "libgdiplus isn't for arm64"
}

stage_source() {
  local patch
  rm -rf "$src"
  mkdir -p "$src"
  tar cf - -C "$source" --exclude .git . | tar xf - -C "$src"
  git -C "$source" rev-parse HEAD > "$src/.commit"
  for patch in "$here"/patches/*.patch; do
    [ -f "$patch" ] || continue
    say "patch $(basename "$patch")"
    (cd "$src" && patch -p1 --no-backup-if-mismatch < "$patch")
  done
  cp "$here/d3dx9.c" "$src/wpf/src/Microsoft.DotNet.Wpf/src/WpfGfx/d3dx9.c"
  cat > "$src/user-config.make" <<END
AUTO_LLVM_MINGW=0
LLVM_MINGW_PATH=$tools/$llvm_name/bin
MINGW_PATH=$tools/$llvm_name/bin
ENABLE_SUPPORT_MSI=0
WINE=false
END
}

run_make() { room; (cd "$src" && make -j"$jobs" "$@"); }

# Mono for this Mac, which compiles every managed part.
stage_host() {
  run_make build/mono-unix/.installed
  # Some components look for Mono's build tools under the name that they have on Linux.
  ln -sfn build-macos "$src/mono/mcs/class/lib/build-linux"
  # Mono finds libgdiplus beside its own libraries.
  ln -sf "$tools/lib/libgdiplus.dylib" "$src/build/mono-unix-install/lib/libgdiplus.dylib"
  file "$src/build/mono-unix-install/bin/mono" | grep -q arm64 || die "Mono for this Mac isn't for arm64"
}

stage_image() {
  # Libraries of this Mac, such as ffmpeg, are nothing to link into Windows programs.
  export PKG_CONFIG_LIBDIR=$work/none
  run_make image-x86_64
}

stage_install() {
  local version dest arch triple folder host=$out/host
  version=$(sed -n 's/^MSI_VERSION=//p' "$src/GNUmakefile")
  dest=$out/wine-mono-$version
  [ -x "$(command -v lipo)" ] || die "lipo is missing"
  mkdir -p "$out"
  rm -rf "$dest.new"
  mkdir "$dest.new"
  tar cf - -C "$src/image" --exclude '*.pdb' --exclude '*.dbg' . | tar xf - -C "$dest.new"
  # The image has the runtimes as DLLs, for a loader inside the system. Two small programs of ours for each width run an
  # assembly without such a loader, from its top folder: mono-ARCH.exe in a console, monow-ARCH.exe without one.
  for arch in x86 x86_64; do
    [ $arch = x86 ] && triple=i686-w64-mingw32 || triple=x86_64-w64-mingw32
    "$tools/$llvm_name/bin/$triple-gcc" -O2 -s -municode -mconsole "$here/mono.c" -o "$dest.new/mono-$arch.exe"
    "$tools/$llvm_name/bin/$triple-gcc" -O2 -s -municode -mwindows "$here/mono.c" -o "$dest.new/monow-$arch.exe"
    # The D3DX functions that monoDX imports from d3dx9_43.dll, under a name that can't hide a program's own d3dx9_43.dll.
    "$tools/$llvm_name/bin/$triple-gcc" -O2 -s -shared -Wl,--kill-at -Wl,--export-all-symbols "$here/d3dx9.c" \
      -o "$dest.new/lib/$arch/monodx_d3dx9.dll"
  done
  for folder in "$dest.new"/lib/mono/gac/Microsoft.DirectX/*/; do
    cp "$here/Microsoft.DirectX.dll.config" "$folder"
  done
  cp "$src/.commit" "$dest.new/COMMIT"
  rm -rf "$dest"
  mv "$dest.new" "$dest"
  # Mono for this Mac, which finds its files beside itself: it runs the C# compiler for tests/dotnet.
  rm -rf "$host"
  mkdir -p "$host/bin" "$host/lib"
  cp "$src/build/mono-unix-install/bin/mono" "$host/bin/"
  cp -R "$src/build/mono-unix-install/etc" "$host/"
  cp -R "$src"/build/mono-unix-install/lib/lib{mono-native,MonoPosixHelper}*.dylib "$host/lib/"
  tar cf - -C "$src/build/mono-unix-install/lib" --exclude '*.pdb' mono | tar xf - -C "$host/lib"
  say "$dest: $(du -sh "$dest" | cut -f1)"
}

mount_disk
environment
[ $# -gt 0 ] && force=1 || { force=; set -- tools source host image install; }
for stage in "$@"; do
  if [ -z "$force" ] && [ "$stage" != install ] && [ -f "$work/.done-$stage" ]; then say "$stage: done before"; continue; fi
  say "$stage: started, log $logs/$stage.log"
  start=$(date +%s)
  # Not "stage || die", in which bash would ignore -e.
  set +e; (set -e; "stage_$stage") > "$logs/$stage.log" 2>&1; code=$?; set -e
  [ $code = 0 ] || die "$stage failed, see $logs/$stage.log"
  touch "$work/.done-$stage"
  say "$stage: done in $(( $(date +%s) - start )) s"
done
