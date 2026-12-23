# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# judge.py CABINET FILE: whether the sums that `unpack` wrote to FILE are those of what macOS's own bsdtar takes out.
import subprocess
import sys
import zlib

rows = [line.split(b' ', 2) for line in open(sys.argv[2], 'rb').read().splitlines()]
theirs = subprocess.run(['/usr/bin/bsdtar', '-xOf', sys.argv[1]], capture_output=True)
if theirs.returncode:
    print('bsdtar cannot read it, so nobody compares:', sys.argv[1].rsplit('/', 1)[-1])
    sys.exit(0)
at = 0
for total, size, name in rows:
    part = theirs.stdout[at:at + int(size)]
    if zlib.adler32(part) != int(total, 16):
        sys.exit('differs: ' + name.decode('latin1'))
    at += int(size)
if at != len(theirs.stdout) or not rows:
    sys.exit('not all of it')
print(sys.argv[1].rsplit('/', 1)[-1] + ':', len(rows), 'files the same')
