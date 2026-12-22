# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# check.py NAME FILE.png: whether a picture that a test program left has at some places what belongs there. A place is
# x, y and the colour, with how far off each part of it may be; an area is its corners, and how much of it is ink.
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

SIZES = {'paint': (640, 480), 'text': (640, 420), 'images': (560, 170), 'metafiles': (440, 330), 'classes': (360, 240)}
PLACES = {
    # hatches, caps, joins, gradients and the texture
    'paint': [(80, 125, (0, 128, 0), 2), (30, 165, (0, 128, 0), 2), (445, 180, (0, 128, 0), 12), (449, 180, (255, 255, 255), 12), (500, 180, (255, 255, 255), 0), (20, 305, (240, 0, 15), 20), (125, 375, (10, 0, 245), 20), (230, 385, (255, 255, 255), 25), (400, 380, (255, 255, 0), 2), (335, 380, (70, 8, 0), 40), (480, 180, (255, 255, 255), 0)],
    'text': [(5, 240, (255, 255, 255), 0)],
    # the photo as it was, and inverted; the four pixels enlarged without smoothing
    'images': [(37, 37, (255, 255, 255), 0), (175, 106, (0, 0, 0), 0), (225, 85, (255, 255, 255), 0), (260, 85, (255, 255, 0), 0), (260, 120, (0, 64, 128), 0)],
    # the same picture drawn, played as EMF, EMF+ and both, and from the files; then GDI's own EMF and WMF
    'metafiles': [(dx + x, dy + y, c, 40) for dx, dy in ((0, 0), (110, 0), (220, 0), (330, 0), (110, 110), (220, 110), (330, 110)) for x, y, c in ((15, 18, (255, 0, 0)), (60, 60, (127, 127, 255)), (85, 45, (255, 0, 0)), (90, 90, (0, 255, 255)), (57, 95, (255, 255, 255)))]
        + [(20, 240, (255, 0, 0), 0), (70, 285, (0, 128, 0), 0), (130, 240, (255, 0, 0), 0), (140, 290, (0, 0, 255), 0)],
    'classes': [(62, 205, (255, 99, 71), 60), (206, 150, (60, 179, 113), 60), (80, 60, (60, 160, 165), 25), (325, 55, (243, 247, 255), 90)],
}
# How much of an area isn't as light as its paper.
INK = {'text': [(5, 5, 340, 22, 0.08, 0.4), (5, 30, 320, 46, 0.05, 0.4), (5, 78, 340, 98, 0.08, 0.5), (10, 165, 200, 228, 0.05, 0.35), (600, 5, 616, 55, 0.05, 0.4), (330, 343, 470, 362, 0.1, 0.5), (20, 340, 270, 415, 0.05, 0.4)], 'classes': [(115, 4, 245, 28, 0.1, 0.5)], 'metafiles': [(0, 0, 60, 9, 0.15, 0.7), (110, 0, 170, 9, 0.15, 0.7), (220, 0, 280, 9, 0.15, 0.7)]}

name = sys.argv[1]
width, height, rows = png(sys.argv[2])
wrong = []
def place(x, y, want, by):
    got = rows[y][x]
    if max(abs(a - b) for a, b in zip(got, want)) > by: wrong.append('at %d, %d is %s, not %s' % (x, y, got, want))
if name == 'window':
    # As the Mac shows it, with its title bar, perhaps at twice the size, and in the display's colours.
    k = width / 400
    top = height - round(300 * k)
    for x, y, want in ((40, 40, (0, 0, 255)), (100, 100, (127, 0, 128)), (150, 150, (255, 127, 127)), (250, 70, (0, 160, 0)), (350, 25, (255, 249, 9)), (350, 165, (255, 9, 246)), (10, 10, (255, 255, 255))): place(int(x * k), top + int(y * k), want, 60)
    area = [min(rows[top + int(y * k)][int(x * k)]) < 128 for y in range(195, 220) for x in range(25, 265)]
    if not 0.15 < sum(area) / len(area) < 0.6: wrong.append('the text has %.2f ink' % (sum(area) / len(area)))
else:
    if (width, height) != SIZES[name]: wrong.append('it is %d by %d' % (width, height))
    for p in PLACES[name]: place(*p)
    for l, t, r, b, least, most in INK.get(name, []):
        n = sum(1 for y in range(t, b) for x in range(l, r) if min(rows[y][x]) < 160) / ((r - l) * (b - t))
        if not least < n < most: wrong.append('from %d, %d to %d, %d is %.2f ink' % (l, t, r, b, n))
for w in wrong: print('  ' + w)
sys.exit(1 if wrong else 0)
