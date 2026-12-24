#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/sandbox/files.sh: `mast run --sandbox` in both widths, see files.c, and the same without it, which shows that the test's
# questions are right. A bridge of the test's asks macOS itself, see native.c. MAST names another `mast`.
set -euo pipefail
cd "$(dirname "$0")/../.."
here=tests/sandbox out=$PWD/build/tests/sandbox-files
rm -rf "$out" && mkdir -p "$out"/{bridges/native,program,granted,secret}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_CACHES="$out/caches" MAST_AUDIO=null MAST_CHOICES=none MAST_LOGS=none
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
codesign -d --extract-certificates="$out/certificate" build/mast.framework/Versions/A/Libraries/libmast.dylib 2>/dev/null || true
signer=$([ -s "$out/certificate0" ] && shasum "$out/certificate0" | cut -c1-40 || true)
clang -target arm64-apple-macos27.0 -dynamiclib -O2 -Wall -Werror -fvisibility=hidden -I include "$here/native.c" -o "$out/bridges/native/libnative.dylib"
codesign --force --timestamp=none --sign "${signer:--}" "$out/bridges/native/libnative.dylib"
printf 'library libnative.dylib\ndll native.dll\norder 20\nnarrow native.dll\n' > "$out/bridges/native/bridge.conf"
cp LICENSE "$out/bridges/native/"
printf 'LIBRARY native.dll\nEXPORTS\nNativeRead\nNativeWrite\nNativeList\nNativeStart\nNativeSignal\n' > "$out/native-x86_64.def"
printf 'LIBRARY native.dll\nEXPORTS\nNativeRead@4\nNativeWrite@4\nNativeList@4\nNativeStart@4\nNativeSignal@4\n' > "$out/native-i686.def"
echo secret > "$out/secret/secret.txt"
echo granted > "$out/granted/granted.txt"
export MAST_BRIDGE_FOLDER="$out/bridges"
# Another process of this user's, which it may not touch.
sleep 300 & other=$!
trap 'kill $other 2>/dev/null || true' EXIT
failed=0
for c in x86_64 i686; do
  $c-w64-mingw32-dlltool --kill-at -d "$out/native-$c.def" -l "$out/native-$c.a"
  $c-w64-mingw32-gcc -O2 -Wall -static "$here/files.c" "$out/native-$c.a" -o "$out/program/$c.exe" -lgdi32
  # The container has its name from the first launch on.
  (cd "$out/program" && "$mast" run "$c.exe" child > /dev/null 2>&1) || true
  for boxed in 0 1; do
    id=$("$mast" inspect "$out/program/$c.exe" | sed -n 's/^ *container *//p')
    [ -s "$out/containers/$id/.mast.grants" ] || printf 'F\t%s\n' "$out/granted" > "$out/containers/$id/.mast.grants"
    (cd "$out/program" && perl -e 'alarm 90; exec { $ARGV[0] } @ARGV' "$mast" run $([ $boxed = 0 ] || echo --sandbox) --env BOXED=$boxed --env SECRET="$out/secret/secret.txt" --env GRANTED="$out/granted/granted.txt" \
      --env USERS_HOME="$HOME" --env OTHER_PROCESS=$other "$c.exe") || failed=$((failed + 1))
  done
done
[ "$failed" = 0 ] && echo "sandbox: passed" || { echo "sandbox: $failed runs failed"; exit 1; }
