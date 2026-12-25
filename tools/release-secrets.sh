#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# release-secrets.sh [OWNER/REPOSITORY]: gives a GitHub repository, by default this one, what a workflow needs to sign and notarize a
# release. A person runs it: it asks for each thing, checks that they belong together, and hands them to `gh` alone. Nothing is
# written to disk, shown, or named on a command line. Whoever may write to the repository can use its secrets in a workflow.
#
#   MAST_CERTIFICATE_P12        the Developer ID Application certificate with its key, as Keychain Access exports it, in base64
#   MAST_CERTIFICATE_PASSWORD   the password of that file
#   MAST_PROFILE_BASE64         the provisioning profile, in base64
#   MAST_NOTARY_APPLE_ID        the Apple account that notarizes
#   MAST_NOTARY_PASSWORD        an app-specific password of that account
#   MAST_NOTARY_TEAM_ID         the team, which the profile names
set -euo pipefail
fail() { echo "release-secrets.sh: $*" >&2; exit 1; }
# A path as Terminal writes it when a file is dragged there, or as it is.
file() {
  local path
  read -r -p "$1: " path
  path="${path%"${path##*[! ]}"}"
  case $path in \'*\') path=${path#\'}; path=${path%\'} ;; *\\*) path=$(printf '%s' "$path" | sed 's/\\\(.\)/\1/g') ;; esac
  path=${path/#\~\//$HOME/}
  [ -f "$path" ] || fail "no such file: $path"
  REPLY=$path
}
secret() { read -r -s -p "$1: " REPLY; echo; [ -n "$REPLY" ] || fail "nothing was typed"; }

gh auth status > /dev/null 2>&1 || fail "sign in first: gh auth login"
repository=${1:-$(gh repo view --json nameWithOwner --jq .nameWithOwner)}
echo "The secrets go to $repository. Files can be dragged into this window."

file "Provisioning profile (.provisionprofile)"; profile=$REPLY
plist=$(security cms -D -i "$profile" 2> /dev/null) || fail "that isn't a provisioning profile"
value() { printf '%s' "$plist" | plutil -extract "$1" raw -o - - 2> /dev/null; }
team=$(value TeamIdentifier.0) || fail "the profile names no team"
[ "$(value 'Entitlements.com\.apple\.developer\.cross-architecture-support')" = true ] || fail "the profile lacks the cross-architecture permission"
[ "$(value ProvisionsAllDevices)" = true ] || fail "the profile isn't one for Developer ID"
echo "  for $(value 'Entitlements.com\.apple\.application-identifier' | cut -d. -f2-), until $(value ExpirationDate | cut -c1-10)"

file "Certificate with its key (.p12)"; certificate=$REPLY
secret "Password of the .p12"; export P12_PASSWORD=$REPLY
contents() { /usr/bin/openssl pkcs12 -in "$certificate" -passin env:P12_PASSWORD -nodes "$@" 2> /dev/null; }
contents -nokeys > /dev/null || fail "that password doesn't open the file"
contents -nocerts | grep -q 'PRIVATE KEY' || fail "the file has no private key: export the certificate together with its key"
print() { /usr/bin/openssl x509 "$@" -noout -fingerprint -sha1 2> /dev/null; }
mine=$(contents -clcerts -nokeys | print) || fail "the file has no certificate"
i=0; found=
while one=$(value "DeveloperCertificates.$i"); do
  [ "$(printf '%s' "$one" | base64 -d | print -inform der)" != "$mine" ] || found=1
  i=$((i + 1))
done
[ -n "$found" ] || fail "the profile was made for another certificate"
contents -clcerts -nokeys | /usr/bin/openssl x509 -noout -checkend 2592000 > /dev/null || echo "  The certificate ends within 30 days."
echo "  certificate, key and profile belong together"

read -r -p "Apple account for notarizing (its e-mail address): " account
[[ $account == *@*.* ]] || fail "that isn't an e-mail address"
secret "App-specific password"; notary=$REPLY
[[ $notary =~ ^[a-z]{4}-[a-z]{4}-[a-z]{4}-[a-z]{4}$ ]] || fail "an app-specific password looks like abcd-efgh-ijkl-mnop"

read -r -p "Set 6 secrets in $repository? [y/N] " yes
[ "$yes" = y ] || fail "nothing was set"
put() { gh secret set "$1" --repo "$repository" > /dev/null || fail "GitHub didn't take $1"; echo "  $1"; }
base64 < "$certificate" | tr -d '\n' | put MAST_CERTIFICATE_P12
printf '%s' "$P12_PASSWORD" | put MAST_CERTIFICATE_PASSWORD
base64 < "$profile" | tr -d '\n' | put MAST_PROFILE_BASE64
printf '%s' "$account" | put MAST_NOTARY_APPLE_ID
printf '%s' "$notary" | put MAST_NOTARY_PASSWORD
printf '%s' "$team" | put MAST_NOTARY_TEAM_ID
echo "Done. The .p12 isn't needed here any more: keep it somewhere safe, or delete it."
