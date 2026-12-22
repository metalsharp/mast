# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# check.py FILE.png KIND...: whether a picture of a window has what a test program draws, and Metal's HUD in its top
# right corner. KIND is `triangle` (its three corners' red, green and blue, on a plain background) or `picture`.
import struct, sys, zlib

def png(path):
    d = open(path, 'rb').read()
    at, data = 8, b''
    while at < len(d):
        n, kind = struct.unpack_from('>I4s', d, at)
        part = d[at + 8:at + 8 + n]
        if kind == b'IHDR': width, height, depth, color = struct.unpack_from('>IIBB', part)
        if kind == b'IDAT': data += part
        at += 12 + n
    if depth != 8 or color not in (2, 6): sys.exit('  a PNG of another kind: %d %d' % (depth, color))
    each, raw = 4 if color == 6 else 3, zlib.decompress(data)
    size, rows, before = width * each, [], bytearray(width * each)
    for y in range(height):
        how, row = raw[y * (size + 1)], bytearray(raw[y * (size + 1) + 1:(y + 1) * (size + 1)])
        for i in range(size):
            a, b = row[i - each] if i >= each else 0, before[i]
            c = before[i - each] if i >= each else 0
            if how == 1: row[i] = row[i] + a & 255
            elif how == 2: row[i] = row[i] + b & 255
            elif how == 3: row[i] = row[i] + (a + b) // 2 & 255
            elif how == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                row[i] = row[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c) & 255
        rows.append([tuple(row[x * each:x * each + 3]) for x in range(width)])
        before = row
    return width, height, rows

width, height, rows = png(sys.argv[1])
# Without the title bar, and in a grid that is fine enough.
top = height // 8
step = max(1, width // 200)
points = [(x, y, rows[y][x]) for y in range(top, height - 4, step) for x in range(4, width - 4, step)]
wrong = []
white = sum(1 for p in points if min(p[2]) > 245)
if white > len(points) * 0.6: wrong.append('the window is white')
colors = {}
for _, _, c in points: colors[tuple(v >> 5 for v in c)] = colors.get(tuple(v >> 5 for v in c), 0) + 1
most = max(colors.values()) / len(points)
for kind in sys.argv[2:]:
    if kind == 'triangle':
        for i, name in enumerate(('red', 'green', 'blue')):
            # A corner's color, well above the other two.
            n = sum(1 for _, _, c in points if c[i] > 110 and c[i] > 1.7 * max(c[i - 1], c[i - 2]))
            if n < 20: wrong.append('no ' + name + ' corner (%d points)' % n)
        if len(colors) < 12: wrong.append('only %d colors' % len(colors))
    if kind == 'picture' and (len(colors) < 20 or most > 0.7): wrong.append('no picture: %d colors, %.0f %% one' % (len(colors), 100 * most))
    if kind == 'hud':
        # The HUD's text is bright on a dark plate: many jumps along a row.
        jumps = 0
        for y in range(top, height // 2):
            r = [sum(c) for c in rows[y][width // 2:]]
            jumps += sum(1 for a, b in zip(r, r[1:]) if abs(a - b) > 250)
        if jumps < 400: wrong.append('no HUD (%d)' % jumps)
print('  %d x %d, %d colors, the most common %.0f %%' % (width, height, len(colors), 100 * most))
if wrong: sys.exit('  ' + ', '.join(wrong))
