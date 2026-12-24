#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/net/run.sh [TEST]: wininet.dll and winhttp.dll against server.py, which it starts on 127.0.0.1 for itself.
# Nothing else is asked for anything. `host/build.sh` comes first; MAST names another mast than build/mast.framework's.
# BITS=32 builds the programs for 32-bit Windows.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=$PWD/tests/net out=${OUT:-$PWD/build/tests/net${BITS:-}} test=${1:-all}
rm -rf "$out" && mkdir -p "$out/server"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
[ "${BITS:-64}" = 32 ] && compiler=i686-w64-mingw32-g++ || compiler=x86_64-w64-mingw32-g++
for p in wininet winhttp; do
  $compiler -O2 -Wall -Wno-missing-field-initializers -static "$here/$p.cpp" -o "$out/$p.exe" -l$p -lcrypt32
done
xcrun clang++ -std=c++20 -O1 -Wall "$here/vectors.cpp" "$PWD/bridges/net/ntlm.cpp" "$PWD/bridges/net/hpack.cpp" -o "$out/vectors"
echo vectors
"$out/vectors" || { echo "net: the specifications' examples come out otherwise"; exit 1; }
"$here/certificates.sh" "$out/server"
python3 "$here/server.py" "$out/server" > "$out/server.log" 2>&1 &
server=$!
# Python's TLS may not know of 1.3; openssl's server does, and demands a certificate.
newest=$((20000 + RANDOM % 20000))
(cd "$out/server" && exec /usr/bin/openssl s_server -accept $newest -key good.key -cert good.pem -CAfile ca.pem -Verify 3 -verify_return_error -www) > "$out/openssl.log" 2>&1 &
openssl=$!
trap 'kill $server $openssl 2>/dev/null || true' EXIT
for _ in $(seq 100); do [ ! -s "$out/server/ports" ] || break; sleep 0.1; done
[ -s "$out/server/ports" ] || { echo "net: the server doesn't start, see $out/server.log"; exit 1; }
echo "newest $newest" >> "$out/server/ports"
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD="mast.test.net$$" MAST_AUDIO=null
cd "$out"        # the program sees the folder that it was started in
failed=0
one() { # NAME PROGRAM TEST COMMAND...
  local name=$1 program=$2 test=$3; shift 3
  echo "$name"
  if timeout 180 "$@" "$mast" run "$out/$program.exe" "$test" server/ports | tee "$out/$name.txt" && grep -q "^done, [0-9]* checks, 0 failed" "$out/$name.txt"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi
}
one wininet wininet "$test"
one winhttp winhttp "$test"
if [ "$test" = all ]; then
  one wininet-denied wininet denied /usr/bin/sandbox-exec -p '(version 1)(allow default)(deny network*)'
  one winhttp-denied winhttp denied /usr/bin/sandbox-exec -p '(version 1)(allow default)(deny network*)'
fi
[ "$failed" = 0 ] && echo "net: passed" || { echo "net: $failed failed"; exit 1; }
