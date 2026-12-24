#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/readers/run.sh [CABINET...]: the readers in Blood alone, without Mast: cabinets with MSZIP and LZX whose files have to be
# what macOS's own bsdtar takes out of them, and then the same with spoiled bytes. It uses the cabinets that it is given, and
# those that tests/msi/make.py writes. The conversions of text have to give what Python's codecs do,
# and the rows of pixels what one pixel at a time does.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
out=${MAST_OUT:-$root/build/tests/readers}
mkdir -p "$out"
bash "$root/readers/build.sh" > /dev/null
clang -O2 -Wall -Werror -I "$root/build/readers" "$here/unpack.c" "$root/build/readers/libreaders.a" -o "$out/unpack"
mkdir -p "$out/made"
: > "$out/none"
python3 "$root/tests/msi/make.py" "$out/made" "$out/none" "$out/none" > /dev/null
failed=0
for cab in "$out"/made/*.cab "$@"; do
  "$out/unpack" "$cab" > "$out/ours" && python3 -I "$here/judge.py" "$cab" "$out/ours" || { echo "$(basename "$cab"): FAILED"; failed=1; }
  "$out/unpack" -b 20000 "$cab" || failed=1
done
clang -O2 -Wall -Werror -fsanitize=address -I "$root/build/readers" "$here/text.c" "$root/build/readers/libreaders.a" -o "$out/text"
python3 "$here/text.py" "$out/text" 40000 || failed=1
clang -O1 -Wall -Werror -fsanitize=address -I "$root/build/readers" "$here/alike.c" "$root/build/readers/libreaders.a" -o "$out/alike"
"$out/alike" 1000000 || failed=1
clang -O2 -Wall -Werror -fsanitize=address -I "$root/build/readers" "$here/rows.c" "$root/build/readers/libreaders.a" -o "$out/rows"
"$out/rows" 200000 || failed=1
[ $failed = 0 ] && echo "readers: passed"
exit $failed
