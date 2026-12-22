# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# pixels.py FILE.png X,Y=RRGGBB...: whether a picture has these colors at these places, which are parts of its size. The
# picture is taken into sRGB first, as it comes in the display's own colors, so a color may be a little off.
import os, subprocess, sys, tempfile
given = sys.argv

from pathlib import Path

source = (Path(__file__).parent.parent / 'graphics' / 'check.py').read_text().split('\nwidth, height, rows = png(')[0]
place = {}
exec(compile(source, 'check.py', 'exec'), place)
if not os.path.exists(given[1]): sys.exit('  there is no ' + os.path.basename(given[1]))
with tempfile.TemporaryDirectory() as folder:
    to = os.path.join(folder, 'srgb.png')
    subprocess.run(['sips', '-m', '/System/Library/ColorSync/Profiles/sRGB Profile.icc', given[1], '--out', to], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    width, height, rows = place['png'](to)
wrong = []
for want in given[2:]:
    at, color = want.split('=')
    x, y = (float(v) for v in at.split(','))
    is_ = rows[min(height - 1, int(y * height))][min(width - 1, int(x * width))]
    if max(abs(a - b) for a, b in zip(is_, bytes.fromhex(color))) > 24: wrong.append('%s is %02x%02x%02x, not %s' % ((at,) + is_ + (color,)))
print('  %s: %d x %d' % (os.path.basename(given[1]), width, height))
if wrong: sys.exit('  ' + ', '.join(wrong))
