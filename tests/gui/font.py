# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""font.py FOLDER: fonts for tests/gui/drawing.c, that nobody else has: "Mast Boxes", whose A is a square of a whole em on the
baseline and whose B is its lower half, and in the bold face A is the left half; each as a file, and both in a collection."""
import struct
import sys

EM = 1000


def glyph(l, b, r, t):
    head = struct.pack(">hhhhh", 1, l, b, r, t) + struct.pack(">HH", 3, 0) + bytes([1] * 4)
    xs, ys = (l, l, r, r), (b, t, t, b)
    out, x, y = head, 0, 0
    for v in xs: out += struct.pack(">h", v - x); x = v
    for v in ys: out += struct.pack(">h", v - y); y = v
    return out + bytes(-len(out) % 4)


def tables(bold, family="Mast Boxes"):
    style = "Bold" if bold else "Regular"
    shapes = [b"", glyph(0, 0, EM // 2 if bold else EM, EM), glyph(0, 0, EM, EM // 2)]  # space and .notdef have none
    order = [b"", b"", shapes[1], shapes[2]]
    glyf, loca = b"", [0]
    for g in order: glyf += g; loca.append(len(glyf))
    names = {1: family, 2: style, 3: f"{family} {style} of the test", 4: family + (" Bold" if bold else ""), 6: family.replace(" ", "") + "-" + style}
    records, texts = b"", b""
    for i, t in names.items():
        e = t.encode("utf-16-be")
        records += struct.pack(">HHHHHH", 3, 1, 0x409, i, len(e), len(texts)); texts += e
    segments = [(32, 32, 1), (65, 66, 2), (0xFFFF, 0xFFFF, 0)]
    n = len(segments)
    cmap4 = struct.pack(">HHHH", 2 * n, 4, 1, 2) + b"".join(struct.pack(">H", s[1]) for s in segments) + b"\0\0"
    cmap4 += b"".join(struct.pack(">H", s[0]) for s in segments) + b"".join(struct.pack(">H", (s[2] - s[0]) & 0xFFFF) for s in segments) + bytes(2 * n)
    cmap4 = struct.pack(">HHH", 4, len(cmap4) + 6, 0) + cmap4
    selection = 0x20 if bold else 0x40
    os2 = struct.pack(">HhHHH", 4, EM, 700 if bold else 400, 5, 0) + struct.pack(">11h", 650, 600, 0, 75, 650, 600, 0, 350, 50, 250, 0) + bytes([2, 11, 8 if bold else 6, 4, 2, 2, 2, 2, 2, 4])
    os2 += struct.pack(">IIII", 1, 0, 0, 0) + b"MAST" + struct.pack(">HHHhhhHH", selection, 32, 66, EM, -200, 0, EM, 200) + struct.pack(">II", 1, 0) + struct.pack(">hhHHH", 500, EM, 0, 32, 1)
    return {
        b"OS/2": os2, b"cmap": struct.pack(">HHHHI", 0, 1, 3, 1, 12) + cmap4, b"glyf": glyf,
        b"head": struct.pack(">IIIIHHQQhhhhHHhhh", 0x10000, 0x10000, 0, 0x5F0F3CF5, 3, EM, 0, 0, 0, 0, EM, EM, 1 if bold else 0, 8, 2, 1, 0),
        b"hhea": struct.pack(">IhhhHhhhhhh8xhH", 0x10000, EM, -200, 0, EM, 0, 0, EM, 1, 0, 0, 0, 4),
        b"hmtx": struct.pack(">HhHhHhHh", EM, 0, 500, 0, EM, 0, EM, 0), b"loca": struct.pack(">5I", *loca),
        b"maxp": struct.pack(">IHHHHHHHHHHHHHH", 0x10000, 4, 4, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0),
        b"name": struct.pack(">HHH", 0, len(names), 6 + len(records)) + records + texts, b"post": struct.pack(">IIhhIIIII", 0x30000, 0, -100, 50, 0, 0, 0, 0, 0),
    }


def checksum(b): b += bytes(-len(b) % 4); return sum(struct.unpack(f">{len(b) // 4}I", b)) & 0xFFFFFFFF


def font(all_tables, at=0):
    n = len(all_tables)
    head = struct.pack(">IHHHH", 0x10000, n, 128, 3, n * 16 - 128)
    place, directory, body = at + 12 + 16 * n, b"", b""
    for tag in sorted(all_tables):
        b = all_tables[tag]
        directory += tag + struct.pack(">III", checksum(b), place + len(body), len(b))
        body += b + bytes(-len(b) % 4)
    return head + directory + body


to = sys.argv[1]
regular = font(tables(False))
open(f"{to}/boxes.ttf", "wb").write(regular)
open(f"{to}/boxes-bold.ttf", "wb").write(font(tables(True)))
open(f"{to}/broken.ttf", "wb").write(regular[:200])
head = 12 + 8
one = font(tables(False, "Mast Pair"), head)
two = font(tables(True, "Mast Pair"), head + len(one))
open(f"{to}/pair.ttc", "wb").write(b"ttcf" + struct.pack(">IIII", 0x10000, 2, head, head + len(one)) + one + two)
