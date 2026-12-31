#!/bin/sh
# Builds the Steam bridge, a Windows program that the app runs beside Steam and around a game for Linux, see
# docs/steam-bridge.md. It goes into the framework's Resources.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=$1
compiler=${MAST_MINGW:-x86_64-w64-mingw32-gcc}
if ! command -v "$compiler" > /dev/null; then
    echo "tools/steambridge/build.sh: $compiler is needed for steambridge.exe" >&2
    exit 1
fi
mkdir -p "$out"
"$compiler" -O2 -Wall -static -s "$here/steambridge.c" -o "$out/steambridge.exe" -lws2_32
