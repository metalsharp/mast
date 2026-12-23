#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/services/run.sh [PART...]: the services that programs reach through COM. `host/build.sh` comes first; MAST is the
# package's command, if it is another one. BITS=32 builds the programs for 32-bit Windows, and BITS=both runs both. The parts
# are bits, tasks, wmi, speech and layout, which compares the bridge's interfaces with mingw-w64's. BITS' files come from a server on this Mac's loopback, and nothing is heard.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# != 0 ] || set -- bits tasks wmi speech layout
if [ "${BITS:-64}" = both ]; then
  BITS=64 bash "$0" "$@" & first=$!
  bad=0; BITS=32 bash "$0" "$@" || bad=1
  wait $first || bad=1
  exit $bad
fi
here=$PWD/tests/services out=${OUT:-$PWD/build/tests/services}/${BITS:-64}
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
[ "${BITS:-64}" = 32 ] && compiler=i686-w64-mingw32-g++ || compiler=x86_64-w64-mingw32-g++
mkdir -p "$out"
export MAST_BUNDLES="$out/bundles" MAST_PASTEBOARD="mast.test.services$$" MAST_CACHES="$out/caches" MAST_TRANSLATIONS="$out/translations" MAST_AUDIO=null MAST_FULL_SCREEN=window
server=
trap '[ -z "$server" ] || kill $server 2>/dev/null || true' EXIT
failed=0
build() { # PART
  $compiler -O1 -g0 -Wall -Wno-unused-function -Wno-unknown-pragmas -Wno-missing-field-initializers -static -municode -I"$out" "$here/$1.cpp" -o "$out/$1.exe" -lole32 -loleaut32 -luuid -ladvapi32 -lwinmm -liphlpapi -lmstask -ltaskschd -lwbemuuid
}
one() { # PART NAME ARGUMENTS... : the program of a part, whose last line must say that nothing failed
  local part=$1 name=$2; shift 2
  echo "$name (${BITS:-64} bits)"
  if (cd "$out" && timeout 100 "$mast" run "$out/$part.exe" "$@") > "$out/$name.txt" 2>&1 && grep -q "^$name: done, .* 0 failed" "$out/$name.txt"; then grep "^$name: done" "$out/$name.txt" | sed 's/^/  /'
  else grep -a 'not ok\|done' "$out/$name.txt" | head -40 || true; echo "  FAILED, see $out/$name.txt"; failed=$((failed + 1)); fi
}
for part in "$@"; do
  # mingw-w64's headers don't have those that are left out here.
  if [ "$part" = layout ]; then
    clang -o "$out/layout" "$here/layout.c"
    "$out/layout" "$(dirname "$mast")/../Bridges/services/libmast-services.dylib" > "$out/layout.all"
    without='ISpTTSEngineSite|ISpTTSEngine|ITaskSettings[23]|IExecAction2|IComHandlerAction|IMaintenanceSettings|IPrincipal2|IBackgroundCopyFile3'
    grep -vE "^(END|(BEGIN|METHOD)\\(($without),|METHOD\\([A-Za-z0-9]+, (QueryInterface|AddRef|Release),)" "$out/layout.all" > "$out/layout.inc"
  fi
  build "$part"
  rm -rf "$out/containers-$part"
  export MAST_CONTAINERS="$out/containers-$part"
  case $part in
    bits)
      rm -f "$out/port"
      python3 "$here/server.py" "$out/port" > "$out/server.txt" 2>&1 & server=$!
      for _ in $(seq 100); do [ -s "$out/port" ] && break; sleep 0.1; done
      port=$(cat "$out/port")
      one bits bits "$port"
      one bits leave "$port" leave
      one bits find "$port" find
      grep -q 'slow.bin bytes=[1-9]' "$out/server.txt" || { echo "  FAILED: no range was asked for"; failed=$((failed + 1)); }
      kill $server; wait $server 2>/dev/null || true; server= ;;
    wmi) one wmi wmi; one wmi wmi-after after ;;
    *) one "$part" "$part" ;;
  esac
done
[ "$failed" = 0 ] && echo "services (${BITS:-64} bits): passed" || { echo "services (${BITS:-64} bits): $failed failed"; exit 1; }
