# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/gui/icon.py: writes a 32 by 32 icon of 32-bit pixels, an orange square with a clear corner, for gui.rc.
import struct, sys
w = h = 32
pixels = bytearray()
for y in range(h):          # bottom row first
    for x in range(w):
        clear = x < 8 and y >= h - 8
        pixels += bytes((0, 0, 0, 0)) if clear else bytes((0x20, 0x80, 0xF0, 0xFF))
mask = bytes(4 * h)          # 32 bits a row, all drawn: the alpha says what is clear
header = struct.pack('<IiiHHIIiiII', 40, w, 2 * h, 1, 32, 0, len(pixels) + len(mask), 0, 0, 0, 0)
image = header + bytes(pixels) + mask
icon = struct.pack('<HHH', 0, 1, 1) + struct.pack('<BBBBHHII', w, h, 0, 0, 1, 32, len(image), 22) + image
open(sys.argv[1], 'wb').write(icon)
