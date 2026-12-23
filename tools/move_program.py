#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""move_program.py FILE DISTANCE: moves a linked program for the Mac up by DISTANCE bytes, before it is signed.

Apple's linker puts a program at 4 GB, where some Windows programs have to be, and has no option for another place. All that
the program has of its own addresses is relative, so moving every segment by the same distance, and making the empty one
before them longer by it, changes nothing else."""
import struct, sys

path, distance = sys.argv[1], int(sys.argv[2], 0)
data = bytearray(open(path, 'rb').read())
magic, _, _, kind, count = struct.unpack_from('<5I', data)
if magic != 0xFEEDFACF or kind != 2: sys.exit(f'{path} is no program of 64 bits')
at, moved = 32, 0
for _ in range(count):
    command, size = struct.unpack_from('<2I', data, at)
    if command == 0x19:  # LC_SEGMENT_64
        name = bytes(data[at + 8:at + 24]).rstrip(b'\0')
        field = at + 32 if name == b'__PAGEZERO' else at + 24
        struct.pack_into('<Q', data, field, struct.unpack_from('<Q', data, field)[0] + distance)
        for i in range(struct.unpack_from('<I', data, at + 64)[0]):
            section = at + 72 + 80 * i
            struct.pack_into('<Q', data, section + 32, struct.unpack_from('<Q', data, section + 32)[0] + distance)
        moved += 1
    at += size
if moved < 3: sys.exit(f'{path} has too few segments')
open(path, 'wb').write(data)
