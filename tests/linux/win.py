#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""win.py FILE: writes hello.exe, a Windows console program for tests/linux. It calls two numbers of the first milestone's
prototype API (see linux/windows/win.c): 1 prints a line and 2 prints the task's /proc/self/maps, as LKD sees it. Then it
ends by Linux's own exit system call, which LKD answers."""
import struct
import sys

CODE = bytes([
    0xB8, 0x01, 0x00, 0x30, 0x4D, 0x0F, 0x05,      # mov eax, 0x4D300001; syscall (the milestone's test number)
    0xB8, 0x02, 0x00, 0x30, 0x4D, 0x0F, 0x05,      # mov eax, 0x4D300002; syscall
    # MulDiv(7, 9, 2) through Mast's own runtime API wrapper, number 0x80000000 | 985. As Mast's stubs do, the first
    # argument is in R10: the syscall instruction overwrites RCX.
    0x49, 0xC7, 0xC2, 0x07, 0x00, 0x00, 0x00,      # mov r10, 7
    0x48, 0xC7, 0xC2, 0x09, 0x00, 0x00, 0x00,      # mov rdx, 9
    0x49, 0xC7, 0xC0, 0x02, 0x00, 0x00, 0x00,      # mov r8, 2
    0xB8, 0xD9, 0x03, 0x00, 0x80, 0x0F, 0x05,      # mov eax, 0x800003D9; syscall
    0x83, 0xE8, 0x20,                              # sub eax, 32 (32 is MulDiv's answer)
    0x89, 0xC7,                                    # mov edi, eax
    0xB8, 0x3C, 0x00, 0x00, 0x00,                  # mov eax, 60 (Linux's exit)
    0x0F, 0x05,                                    # syscall
])
BASE = 0x300000000000
HEADERS = 0x400
RAW = 0x200


def build():
    image = bytearray(HEADERS)
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, 0x80)
    pe = 0x80
    image[pe:pe + 4] = b"PE\0\0"
    coff = pe + 4
    struct.pack_into("<HHIIIHH", image, coff, 0x8664, 1, 0, 0, 0, 0xF0, 0x0022)
    opt = pe + 24
    struct.pack_into("<HBBIIIIIQIIHHHHHHIIIIHHQQQQII", image, opt,
                     0x20B, 14, 0, RAW, 0, 0, 0x1000, 0x1000, BASE, 0x1000, RAW, 6, 0, 0, 0, 6, 0, 0, 0x2000, HEADERS, 0,
                     3, 0x8160, 0x100000, 0x1000, 0x100000, 0x1000, 0, 16)
    section = opt + 0xF0
    image[section:section + 8] = b".text\0\0\0"
    struct.pack_into("<IIIIIIHHI", image, section + 8, len(CODE), 0x1000, RAW, HEADERS, 0, 0, 0, 0, 0x60000020)
    image += CODE.ljust(RAW, b"\0")
    return bytes(image)


with open(sys.argv[1], "wb") as f:
    f.write(build())
