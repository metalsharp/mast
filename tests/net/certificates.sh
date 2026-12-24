#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/net/certificates.sh FOLDER: an authority that nobody trusts and the certificates of tests/net/server.py: "good"
# for 127.0.0.1, "other" for another name, "expired" for 127.0.0.1 in the past. For clients, as .pfx files with the password
# "test": "client", "curve" of a second authority below the first, whose certificate is with it, and "stranger".
set -euo pipefail
cd "$1"
openssl=/usr/bin/openssl
$openssl req -x509 -newkey rsa:2048 -nodes -keyout ca.key -out ca.pem -days 30 -subj "/CN=Mast Test CA" 2>/dev/null
cat > ca.conf <<'C'
[ca]
default_ca = here
[here]
database = index
new_certs_dir = .
serial = serial
certificate = ca.pem
private_key = ca.key
default_md = sha256
policy = any
[any]
commonName = supplied
C
: > index; echo 1000 > serial
sign() { $openssl ca -batch -notext -config ca.conf -in "$1.csr" -out "$1.pem" -extfile "$1.ext" -startdate "$from" -enddate "$until" 2>/dev/null; }
leaf() { # NAME SUBJECT-ALTERNATIVE-NAMES FROM UNTIL
  $openssl req -new -newkey rsa:2048 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  printf 'subjectAltName=%s\nextendedKeyUsage=serverAuth\nbasicConstraints=CA:FALSE\n' "$2" > "$1.ext"
  $openssl ca -batch -notext -config ca.conf -in "$1.csr" -out "$1.pem" -extfile "$1.ext" -startdate "$3" -enddate "$4" 2>/dev/null
}
from=$(date -u -v-2d +%y%m%d%H%M%SZ) until=$(date -u -v+30d +%y%m%d%H%M%SZ)
leaf good DNS:localhost,IP:127.0.0.1 "$from" "$until"
leaf other DNS:example.test "$from" "$until"
leaf expired DNS:localhost,IP:127.0.0.1 "$(date -u -v-20d +%y%m%d%H%M%SZ)" "$from"

for_clients='extendedKeyUsage=clientAuth\nbasicConstraints=CA:FALSE\n'
$openssl req -new -newkey rsa:2048 -nodes -keyout client.key -out client.csr -subj "/CN=client" 2>/dev/null
printf "$for_clients" > client.ext
sign client
$openssl req -new -newkey rsa:2048 -nodes -keyout middle.key -out middle.csr -subj "/CN=Mast Test Middle" 2>/dev/null
printf 'basicConstraints=critical,CA:TRUE\n' > middle.ext
sign middle
$openssl ecparam -name prime256v1 -genkey -noout -out curve.key
$openssl req -new -key curve.key -out curve.csr -subj "/CN=curve" 2>/dev/null
printf "$for_clients" > curve.ext
$openssl x509 -req -in curve.csr -CA middle.pem -CAkey middle.key -set_serial 77 -days 20 -sha256 -extfile curve.ext -out curve.pem 2>/dev/null
$openssl req -x509 -newkey rsa:2048 -nodes -keyout stranger.key -out stranger.pem -days 30 -subj "/CN=stranger" 2>/dev/null
$openssl pkcs12 -export -inkey client.key -in client.pem -passout pass:test -out client.pfx
$openssl pkcs12 -export -inkey curve.key -in curve.pem -certfile middle.pem -passout pass:test -out curve.pfx
$openssl pkcs12 -export -inkey stranger.key -in stranger.pem -passout pass:test -out stranger.pfx
