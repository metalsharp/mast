#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/conformance/build.sh: builds each test as a Windows program, in build/tests/conformance.
#
# Nothing of a Windows SDK or of mingw-w64 goes in: LLVM's clang compiles, the types are in windows.h here, and the
# prototypes and import libraries come from the signature table. Only the linker is binutils' of mingw-w64.
# With KIND=aarch64 they are ARM64 programs, in the folder OUT names, linked by the lld of ARM_TOOLS.
set -euo pipefail
cd "$(dirname "$0")/../.."
llvm=$(brew --prefix)/opt/llvm/bin out=${OUT:-build/tests/conformance} kind=${KIND:-x86_64}
machine=i386:x86-64; [ $kind = x86_64 ] || { machine=arm64; llvm=$ARM_TOOLS; }
rm -rf "${out:?}" && mkdir -p "$out/lib"
for name in ntdll kernel32 advapi32 version ucrtbase vcruntime140 crypt32 dbghelp user32 ws2_32 combase; do
  "$llvm/llvm-dlltool" -m $machine -d "build/imports/$name.def" -l "$out/lib/lib$name.a"
done
compile() {
  "$llvm/clang" -target $kind-w64-windows-gnu -ffreestanding -nostdinc -fms-extensions -funwind-tables -Xclang -fasync-exceptions -fno-stack-protector -O1 -Wall \
    -Wno-microsoft -Wno-incompatible-pointer-types-discards-qualifiers -Wno-language-extension-token -Wno-builtin-requires-header -Wno-unused -Wno-invalid-noreturn -Wno-missing-braces -I build -c "$1" -o "$2"
}
compile tests/conformance/test.c "$out/test.o"
for source in tests/conformance/*/*.c; do
  name=$(basename "$(dirname "$source")")-$(basename "$source" .c)
  compile "$source" "$out/$name.o"
  link=x86_64-w64-mingw32-ld; [ $kind = x86_64 ] || link=$llvm/aarch64-w64-mingw32-ld
  "$link" -e start --subsystem console -o "$out/$name.exe" "$out/$name.o" "$out/test.o" \
    -L "$out/lib" -lkernel32 -ladvapi32 -lversion -lucrtbase -lvcruntime140 -lntdll -lcrypt32 -ldbghelp -luser32 -lws2_32 -lcombase
done
