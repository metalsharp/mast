#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/net/certificates.sh FOLDER: an authority that nobody trusts and the certificates of tests/net/server.py: "good"
# for 127.0.0.1, "other" for another name, "expired" for 127.0.0.1 in the past.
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
leaf() { # NAME SUBJECT-ALTERNATIVE-NAMES FROM UNTIL
  $openssl req -new -newkey rsa:2048 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  printf 'subjectAltName=%s\nextendedKeyUsage=serverAuth\nbasicConstraints=CA:FALSE\n' "$2" > "$1.ext"
  $openssl ca -batch -notext -config ca.conf -in "$1.csr" -out "$1.pem" -extfile "$1.ext" -startdate "$3" -enddate "$4" 2>/dev/null
}
from=$(date -u -v-2d +%y%m%d%H%M%SZ) until=$(date -u -v+30d +%y%m%d%H%M%SZ)
leaf good DNS:localhost,IP:127.0.0.1 "$from" "$until"
leaf other DNS:example.test "$from" "$until"
leaf expired DNS:localhost,IP:127.0.0.1 "$(date -u -v-20d +%y%m%d%H%M%SZ)" "$from"
