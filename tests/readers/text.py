#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# text.py PROGRAM [COUNT [SEED]]: gives text.c's program COUNT texts, good and broken, and compares what it makes of them with
# Python's own codecs.
import random, struct, subprocess, sys
program, count, seed = sys.argv[1], int((sys.argv + [0, 0, 20000])[2] if len(sys.argv) > 2 else 20000), int(sys.argv[3]) if len(sys.argv) > 3 else 1
r = random.Random(seed)
def upper(page):
    # What Python's page lacks is a character that no text here has.
    return [bytes([i]).decode(page, "ignore") or chr(0xE000 + i) for i in range(128, 256)]
pages = {p: upper(p) for p in ("cp1252", "cp1251", "cp437", "cp850", "cp1253", "iso8859_2")}
def letters(n):
    out, kind = [], 0
    while len(out) < n:
        kind = r.choice((0, 0, 0, 0, 1, 2, 3, 4))
        for _ in range(r.randint(1, 40 if kind == 0 else 4)):
            out.append(chr(r.randint(1, 127) if kind == 0 else r.randint(128, 0x7FF) if kind == 1 else r.randint(0x800, 0xD7FF) if kind == 2 else
                           r.randint(0x10000, 0x10FFFF) if kind == 3 else ord(r.choice(pages["cp1251"]))))
    return "".join(out[:n])
def spoil(b):
    b = bytearray(b)
    for _ in range(r.choice((0, 0, 1, 2, 9))):
        if not b: break
        k = r.randrange(len(b)); what = r.randrange(3)
        if what == 0: b[k] = r.choice((r.randrange(256), 0x80, 0xBF, 0xC0, 0xC1, 0xE0, 0xED, 0xF0, 0xF4, 0xF5, 0xFF, 0xD8, 0xDC))
        elif what == 1: del b[k]
        else: b.insert(k, r.choice((0xE0, 0xED, 0xF0, 0xF4, 0x9F, 0xA0, 0xD8, 0xDF)))
    return bytes(b)
cases, data = [], []
for i in range(count):
    n = r.choice((0, 1, 2, 7, 15, 16, 17, 31, 32, 33, r.randrange(200), r.randrange(200)))
    kind, page = r.randrange(2), r.choice([None, None, None, "ASCII"] + list(pages))
    table = b"" if page is None else b"\0" if page == "ASCII" else "".join(pages[page]).encode("utf-16-le")
    if kind == 0:
        text = bytes(r.randrange(256) if r.randrange(4) == 0 else r.randrange(1, 128) for _ in range(n)) if page or r.randrange(8) == 0 else spoil(letters(n).encode())
        if page is None:
            want = text.decode("utf-8", "replace")
            try: text.decode("utf-8"); bad = 0
            except UnicodeDecodeError: bad = 1
        else:
            bad = int(page == "ASCII" and any(c > 127 for c in text))
            want = "".join(chr(c) if c < 128 else "?" if page == "ASCII" else pages[page][c - 128] for c in text)
        want = want.encode("utf-16-le")
    else:
        text = spoil(letters(n).encode("utf-16-le")); text = text[:len(text) & ~1]
        units, out, bad, k = struct.unpack("<%dH" % (len(text) // 2), text), b"", 0, 0
        if page is None:
            want = text.decode("utf-16-le", "surrogatepass")
            bad = int(any(0xD800 <= ord(c) < 0xE000 for c in want))
            want = "".join("\uFFFD" if 0xD800 <= ord(c) < 0xE000 else c for c in want).encode()
        else:
            where = {} if page == "ASCII" else {ord(c): 128 + j for j, c in reversed(list(enumerate(pages[page])))}
            want = bytes(u if u < 128 else where.get(u, 63) for u in units)
            bad = int(any(u > 127 and u not in where for u in units))
    cases.append((kind, page, text, bad, want)); data.append(struct.pack("<3I", kind, len(table), len(text)) + table + text)
got = subprocess.run([program], input=b"".join(data), stdout=subprocess.PIPE)
at = wrong = 0
for kind, page, text, bad, want in cases:
    flag, size = struct.unpack_from("<2I", got.stdout, at) if at + 8 <= len(got.stdout) else (9, 0)
    mine = got.stdout[at + 8:at + 8 + size]; at += 8 + size
    if (flag, mine) != (bad, want):
        wrong += 1
        if wrong < 6: print("text:", ("widen", "narrow")[kind], page, text.hex(), "gives", flag, mine.hex(), "not", bad, want.hex())
print("text: %d texts, %d wrong" % (len(cases), wrong))
sys.exit(bool(wrong or got.returncode))
