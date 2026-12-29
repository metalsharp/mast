#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/arm/quick.sh: that host/ec.s knows the functions of signatures/guest.s that it does itself for ARM64EC code, and does what they
# do. Whoever changes one of them there sees it here. It needs no build of Mast, and no compiler but the Mac's.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/arm-quick}
mkdir -p "$out"
# They stand before what needs the numbers of the build.
sed '/^\.include "numbers.inc"/,$d' signatures/guest.s > "$out/guest.s"
clang --target=x86_64-pc-windows-msvc -c "$out/guest.s" -o "$out/guest.obj"
python3 - "$out" <<'PYTHON'
import struct, sys
out = sys.argv[1]
data = open(out + '/guest.obj', 'rb').read()
count, symbols, number = struct.unpack_from('<H', data, 2)[0], *struct.unpack_from('<II', data, 8)
strings = symbols + 18 * number
sections = [struct.unpack_from('<IIIIII', data, 20 + 40 * i + 8) for i in range(count)]
at, i = {}, 0
while i < number:
    entry = data[symbols + 18 * i:symbols + 18 * i + 18]
    zero, offset = struct.unpack_from('<II', entry)
    name = data[strings + offset:data.index(b'\0', strings + offset)] if zero == 0 else entry[:8].rstrip(b'\0')
    value, section = struct.unpack_from('<Ih', entry, 8)
    if name.endswith(b'@quick'): at[name[:-6].decode()] = section, value
    i += 1 + entry[17]
# Each up to its first `ret`, whose place it knows from how the function begins.
sizes = {'RtlAcquireSRWLockExclusive': 21, 'RtlReleaseSRWLockExclusive': 15, 'GetCurrentThreadId': 9, 'GetLastError': 9, 'SetLastError': 9, 'QueryPerformanceCounter': 42,
    'memcpy': 66, 'memmove': 66, 'RtlMoveMemory': 66, 'RtlCopyMemory': 66, 'memset': 62, 'memcmp': 147}
bodies = b''
for name, size in sizes.items():
    section, value = at[name]
    start = sections[section - 1][3] + value
    body = data[start:start + size]
    if body[-1] != 0xC3: sys.exit(f'{name} has another length: change host/ec.s and this')
    bodies += body.ljust(160, b'\xCC')
open(out + '/functions', 'wb').write(bytes(sizes.values()) + bodies)
import re
open(out + '/ec.S', 'w').write(re.sub(r'\bx18\b', 'x28', open('host/ec.s').read()))
PYTHON
clang -I . -c "$out/ec.S" -o "$out/ec.o"
clang -O1 -Wall -Werror -I . tests/arm/quick.c "$out/ec.o" -o "$out/quick"
"$out/quick" "$out/functions"
clang -O1 -Wall -Werror -I . tests/arm/stops.c "$out/ec.o" -o "$out/stops"
"$out/stops" "$out/functions"
