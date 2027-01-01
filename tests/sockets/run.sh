#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/sockets/run.sh [CHECK]: Windows Sockets on loopback, translated and once with the interpreter alone.
# `host/build.sh` comes first.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/tests/sockets
rm -rf "$out" && mkdir -p "$out"
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/sockets/net.c -o "$out/net.exe" -lws2_32 -lmswsock -liphlpapi
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
failed=0
if [ "${1:-}" != news ] && [ "${1:-}" != adapters ]; then
  echo "translated:"
  (cd "$out" && "$mast" run net.exe ${1:+"$1"}) || failed=$((failed + 1))
  echo "interpreted:"
  (cd "$out" && MAST_INTERPRET=1 "$mast" run net.exe ${1:+"$1"}) || failed=$((failed + 1))
fi
if [ -z "${1:-}" ] || [ "$1" = news ]; then
  # Whole messages, as the routing socket gives them: an ifa_msghdr of RTM_NEWADDR for interface 1 with 10.1.2.3, and an rt_msghdr of RTM_DELETE with RTF_GATEWAY.
  mkfifo "$out/routes"
  (cd "$out" && MAST_ROUTES="$out/routes" timeout 40 "$mast" run net.exe news > news.txt) & news=$!
  exec 3<> "$out/routes"
  for _ in $(seq 200); do ! grep -q listening "$out/news.txt" 2> /dev/null || break; sleep 0.05; done
  { printf '\x24\0\x05\x0c\x20\0\0\0\0\0\0\0\x01\0\0\0\0\0\0\0\x10\x02\0\0\x0a\x01\x02\x03\0\0\0\0\0\0\0\0'
    printf '\x5c\0\x05\x02\x01\0\0\0\x02\0\0\0'; head -c 80 /dev/zero; } > "$out/messages"
  cat "$out/messages" >&3
  wait "$news" || failed=$((failed + 1))
  exec 3>&-
  cat "$out/news.txt"
fi
if [ -z "${1:-}" ] || [ "$1" = adapters ]; then
  # What the Mac itself says of its network, whatever it is on. And what 32-bit programs have another layout for.
  server=$(scutil --dns | awk '$1 ~ /^nameserver/ && $3 ~ /^[0-9.]+$/ { print $3; exit }') gateway=$(route -n get default 2> /dev/null | awk '$1 == "gateway:" && $2 ~ /^[0-9.]+$/ { print $2 }')
  i686-w64-mingw32-gcc -O2 -Wall -static tests/sockets/net.c -o "$out/net32.exe" -lws2_32 -lmswsock -liphlpapi
  for part in messages lookups names options woken again buffers afd; do (cd "$out" && "$mast" run net32.exe $part) || failed=$((failed + 1)); done
  for program in net net32; do (cd "$out" && "$mast" run $program.exe adapters "${server:-none}" "${gateway:-none}") || failed=$((failed + 1)); done
fi
[ "$failed" = 0 ] && echo "sockets: passed" || { echo "sockets: $failed runs failed"; exit 1; }
