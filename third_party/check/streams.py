# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# streams.py FOLDER: writes the smallest Bink and Smacker files with a picture in them, as no free program makes any.
import struct, sys


class Bits:
    """Bits from the lowest of each byte on, as both formats have them."""

    def __init__(self):
        self.value, self.count = 0, 0

    def put(self, value, count):
        self.value |= value << self.count
        self.count += count

    def bytes(self, unit=1):
        size = (self.count + 8 * unit - 1) // (8 * unit) * unit
        return self.value.to_bytes(size, "little")


def bink(frames=5, width=32, height=16, rate=44100):
    """BIKk: every plane is one colour, and the sound is a constant."""
    out = []
    for n in range(frames):
        sound = Bits()
        for power, part, sign in (14, 1 << 22, 0), (0, 0, 0):  # the first two coefficients
            sound.put(power, 5), sound.put(part, 23), sound.put(sign, 1)
        sound.put(0, 25 * 8)  # the bands' quantizers
        sound.put(0, 256 * 5)  # runs of eight coefficients that are zero
        sound = struct.pack("<I", 1920 * 2) + sound.bytes(4)
        picture = struct.pack("<I", 0)
        for colour in 40 + 40 * n, 90, 200:
            plane = Bits()
            plane.put(1, 1), plane.put(colour, 8)
            picture += plane.bytes(4)
        out.append(struct.pack("<I", len(sound)) + sound + picture)
    head = struct.pack("<IIIIIIII", width, height, 25, 1, 0, 1, 0, 1920 * 2)
    head = struct.pack("<II", max(map(len, out)), frames) + head
    head += struct.pack("<HHI", rate, 0, 0)
    at = 4 + 4 + 4 + len(head) + 4 * frames + 4
    index = b""
    for frame in out:
        index += struct.pack("<I", at | 1)
        at += len(frame)
    index += struct.pack("<I", at)
    return b"BIKk" + struct.pack("<II", at - 8, frames) + head + index + b"".join(out)


def smacker(frames=5, width=32, height=16):
    """SMK2: every block has colour 0, and each frame changes what colour 0 is."""
    trees = Bits()
    for value, count in (0, 3), (1, 1), (0, 2), (0xFFFF, 16), (0xFFFE, 16), (0xFFFD, 16), (0, 2):
        trees.put(value, count)
    trees = trees.bytes(4)
    out = []
    for n in range(frames):
        palette = bytes([2, 10 * n + 10, 20, 63 - 10 * n, 0x80 | 127, 0x80 | 126, 0, 0])
        out.append(palette + bytes(8))
    head = struct.pack("<IIIii", width, height, frames, 40, 0) + bytes(28)
    head += struct.pack("<IIIII", len(trees), 0, 0, 0, 64) + bytes(28) + bytes(4)
    return b"SMK2" + head + b"".join(struct.pack("<I", len(f)) for f in out) + b"\x01" * frames + trees + b"".join(out)


with open(sys.argv[1] + "/bink.bik", "wb") as f:
    f.write(bink())
with open(sys.argv[1] + "/smacker.smk", "wb") as f:
    f.write(smacker())
