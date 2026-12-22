# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# pictures.py FILE.png KIND: whether a picture has what a program of tests/drawing drew. KIND is `window` (window.cpp's
# scene under a title bar), `gradients`, `text` or `everything` (draw.cpp's files).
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
            a, b, c = row[i - each] if i >= each else 0, before[i], before[i - each] if i >= each else 0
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
kind, wrong = sys.argv[2], []
def like(what, x, y, color, by):
    c = rows[int(y)][int(x)]
    if max(abs(a - b) for a, b in zip(c, color)) > by: wrong.append('%s at %d, %d is %s, not %s' % (what, x, y, c, color))
def ink(what, box, least, most, test):
    n = sum(1 for y in range(box[1], box[3]) for x in range(box[0], box[2]) if test(*rows[y][x]))
    if not least <= n <= most: wrong.append('%s: %d pixels, not %d to %d' % (what, n, least, most))
dark = lambda r, g, b: r + g + b < 200
if kind == 'window':
    # The screen's own colors aren't sRGB, so not to the number. The title bar is 32 points.
    top, h = 32, height - 32
    for name, x, y, c in (('red', .1, .1, (255, 0, 0)), ('green', .9, .1, (0, 255, 0)), ('blue', .1, .9, (0, 0, 255)), ('yellow', .9, .9, (255, 255, 0)), ('white', .5, .3, (255, 255, 255))): like(name, width * x, top + h * y, c, 90)
    ink('the text', (width // 2 - h // 5, top + h // 2 - h // 14, width // 2 + h // 5, top + h // 2 + h // 14), h * h // 400, h * h // 30, dark)
elif kind == 'gradients':
    like('the left end', 5, 25, (255, 0, 0), 2); like('the middle', 100, 25, (127, 0, 128), 4); like('the right end', 195, 25, (0, 0, 255), 2)
    for x in range(51, 149):
        if rows[25][x][0] > rows[25][x - 1][0] or rows[25][x][2] < rows[25][x - 1][2]: wrong.append('the gradient turns back at %d' % x); break
elif kind == 'text':
    ink('the first line', (0, 0, width, 60), 400, 4000, dark)
    ink('the red word', (30, 60, 100, height), 150, 2000, lambda r, g, b: r > 200 and g < 100 and b < 100)
    ink('red elsewhere', (110, 60, width, height), 0, 0, lambda r, g, b: r > 200 and g < 100 and b < 100)
elif kind == 'everything':
    like('the ball\'s light', 62, 62, (255, 220, 76), 40); like('the ball\'s edge', 137, 90, (102, 0, 128), 40); like('beside the ball', 22, 22, (255, 255, 255), 0)
    ink('the frame', (168, 15, 385, 30), 500, 2000, lambda r, g, b: b > r + 40)
    ink('the title', (185, 55, 365, 105), 900, 5000, lambda r, g, b: b > r + 40)
    ink('the shadow', (80, 262, 160, 272), 100, 800, lambda r, g, b: r == g == b and r < 240)
    ink('the smile', (330, 160, 375, 205), 300, 1500, lambda r, g, b: r > 200 and g > 130 and b < 120)
else: sys.exit('no such kind: ' + kind)
for w in wrong: print('  ' + w)
sys.exit(1 if wrong else 0)
