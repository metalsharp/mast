#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/system/security.sh [SIGNED FILE]: keys, TLS with a server and a client of the Mac's openssl on this Mac, and signatures of files,
# see security.cpp. With a signed DLL or program, a copy of it is checked too, which asks the network for certificates.
# `host/build.sh` comes first. MAST_FRAMEWORK names another framework than build's, MAST_OUT another place for what this makes,
# and KIND=i686 makes the program a 32-bit one.
set -euo pipefail
signed=${1:+$(cd "$(dirname "$1")" && pwd)/$(basename "$1")}
cd "$(dirname "$0")/../.."
here=$PWD/tests/system out=${MAST_OUT:-$PWD/build/tests/security}
rm -rf "$out" && mkdir -p "$out"
mast=${MAST_FRAMEWORK:-$PWD/build/mast.framework}/Helpers/mast
${KIND:-x86_64}-w64-mingw32-g++ -s -O2 -Wall -Wno-missing-field-initializers -static "$here/security.cpp" -o "$out/security.exe" \
  -lws2_32 -lbcrypt -lncrypt -lcrypt32 -lsecur32 -lwintrust
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null
cd "$out"
printf '[req]\ndistinguished_name=n\nx509_extensions=x\nprompt=no\n[n]\nCN=localhost\n[x]\nsubjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\nbasicConstraints=critical,CA:TRUE\nkeyUsage=critical,digitalSignature,keyCertSign\n' > c.conf
/usr/bin/openssl req -x509 -newkey rsa:2048 -nodes -sha256 -days 30 -config c.conf -keyout k.pem -out c.pem 2>/dev/null
/usr/bin/openssl pkcs12 -export -inkey k.pem -in c.pem -passout pass:test -out c.pfx
/usr/bin/openssl ecparam -name secp384r1 -genkey -noout -out d.pem
/usr/bin/openssl req -x509 -new -key d.pem -sha256 -days 30 -subj /CN=someone -out d.crt 2>/dev/null
/usr/bin/openssl pkcs12 -export -inkey d.pem -in d.crt -passout pass:test -out d.pfx
port=$((20000 + RANDOM % 20000))
/usr/bin/openssl s_server -accept $port -key k.pem -cert c.pem -www >/dev/null 2>&1 &
server=$!
trap 'kill $server 2>/dev/null' EXIT
sleep 1
failed=0
run() { echo "$1"; if timeout 100 "$mast" run "$out/security.exe" "$@" | tee "$out/$1.txt" && grep -q "^$1: done, 0 failed" "$out/$1.txt"; then echo "  ok"; else echo "  FAILED"; failed=$((failed + 1)); fi; }
run keys
run tls $port
run both
# The other way about: a server in the program, and openssl's client with a certificate.
port=$((port + 1))
run serve $port &
serving=$!
sleep 4
for version in tls1_2 tls1_3; do
  said=$( (echo hello; sleep 1) | timeout 20 /usr/bin/openssl s_client -connect 127.0.0.1:$port -$version -cert d.crt -key d.pem -quiet 2>/dev/null) || true
  [ "$said" = "someone said hello by $([ $version = tls1_2 ] && echo 400 || echo 1000)" ] || { echo "  $version: \"$said\""; failed=$((failed + 1)); }
done
wait $serving
grep -q "^serve: done, 0 failed" "$out/serve.txt" || failed=$((failed + 1))
if [ -n "$signed" ]; then cp "$signed" "$out/signed.dll"; run signatures signed.dll; else run signatures; fi
[ "$failed" = 0 ] && echo "security: passed" || { echo "security: $failed failed"; exit 1; }
