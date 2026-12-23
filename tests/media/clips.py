#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""clips.py FOLDER: the clips that need no encoder: tone.wav, 2 s of 440 Hz and 1000 Hz; raw.avi, a second of 64 x 48 RGB,
red above and blue below, at 10 pictures a second; tone.mp3, 2 s whose sound is near 1000 Hz; and not.wmv, the beginning of
an ASF file."""
import math, os, struct, sys
out = sys.argv[1]
def save(name, data): open(os.path.join(out, name), 'wb').write(data)
def chunk(kind, data): return kind + struct.pack('<I', len(data)) + data + b'\0' * (len(data) & 1)

samples = b''.join(struct.pack('<hh', *(round(32767 * 0.25 * math.sin(2 * math.pi * hz * i / 44100)) for hz in (440, 1000))) for i in range(88200))
save('tone.wav', chunk(b'RIFF', b'WAVE' + chunk(b'fmt ', struct.pack('<HHIIHH', 1, 2, 44100, 176400, 4, 16)) + chunk(b'data', samples)))

w, h, count = 64, 48, 10
picture = b'\xff\0\0' * w * (h // 2) + b'\0\0\xff' * w * (h // 2)      # BGR, the last line first
header = struct.pack('<IiiHHIIiiII', 40, w, h, 1, 24, 0, len(picture), 0, 0, 0, 0)
main = struct.pack('<14I', 100000, 10 * len(picture), 0, 0x10, count, 0, 1, len(picture), w, h, 0, 0, 0, 0)
stream = b'vidsDIB ' + struct.pack('<IHHIIIIIIIIhhhh', 0, 0, 0, 0, 1, 10, 0, count, len(picture), 0, 0, 0, 0, w, h)
frames = b''.join(chunk(b'00db', picture) for _ in range(count))
index = b''.join(b'00db' + struct.pack('<III', 0x10, 4 + i * (8 + len(picture)), len(picture)) for i in range(count))
save('raw.avi', chunk(b'RIFF', b'AVI ' + chunk(b'LIST', b'hdrl' + chunk(b'avih', main) + chunk(b'LIST', b'strl' + chunk(b'strh', stream) + chunk(b'strf', header)))
     + chunk(b'LIST', b'movi' + frames) + chunk(b'idx1', index)))

# Layer III by hand, mono, 44100 Hz, 128 kbit/s: each granule has one coefficient that isn't 0, in the quads that the standard
# codes with 4 bits each, by its table B. Coefficient k is the band around (k + 0.5) * 22050 / 576 Hz.
K = 26
class Bits:
    def __init__(self): self.v, self.n = 0, 0
    def put(self, v, n): self.v, self.n = self.v << n | v, self.n + n
    def bytes(self, size): return (self.v << (8 * size - self.n)).to_bytes(size, 'big')
def frame(i):
    size = 144 * 128000 // 44100 + (1 if i * 144 * 128000 % 44100 >= 44100 - 144 * 128000 % 44100 else 0)
    head, side, main = 0xFFFB9000 | (size - 417) << 9 | 0xC0, Bits(), Bits()
    quads, length = K // 4 + 1, 0
    length = 4 * quads + 1
    side.put(0, 9); side.put(0, 5); side.put(0, 4)              # no data of earlier frames, private bits, scfsi
    for _ in range(2):
        side.put(length, 12); side.put(0, 9); side.put(188, 8); side.put(0, 4); side.put(0, 1)
        side.put(0, 15); side.put(0, 4); side.put(0, 3)         # tables and regions of what isn't there
        side.put(0, 1); side.put(0, 1); side.put(1, 1)          # table B
        for q in range(quads): main.put(15 - (8 >> K % 4 if q == K // 4 else 0), 4); main.put(0, 1) if q == K // 4 else None
    return struct.pack('>I', head) + side.bytes(17) + main.bytes(size - 21)
save('tone.mp3', b''.join(frame(i) for i in range(77)))
save('not.wmv', bytes.fromhex('3026B2758E66CF11A6D900AA0062CE6C') + struct.pack('<QIBB', 30, 0, 1, 2) + bytes(4096))
