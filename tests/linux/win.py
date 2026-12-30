#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""win.py FILE: writes hello.exe, a Windows console program for tests/linux. It calls two numbers of the first milestone's
prototype API (see linux/windows/win.c): 1 prints a line and 2 prints the task's /proc/self/maps, as LKD sees it. Then it
ends by Linux's own exit system call, which LKD answers."""
import struct
import sys

def code():
    b = bytearray()
    leas = []                                       # where a lea r10, [rip + text] is, for the text after the code
    # The milestone's own numbers: print a line, then the task's Linux maps.
    b += b"\xB8" + struct.pack("<I", 0x4D300001) + b"\x0F\x05"
    b += b"\xB8" + struct.pack("<I", 0x4D300002) + b"\x0F\x05"
    # MulDiv(7, 9, 2), API number 0x80000000 | 985. As Mast's stubs do, the first argument is in R10 (syscall overwrites RCX).
    b += b"\x49\xC7\xC2" + struct.pack("<I", 7)      # mov r10, 7
    b += b"\x48\xC7\xC2" + struct.pack("<I", 9)      # mov rdx, 9
    b += b"\x49\xC7\xC0" + struct.pack("<I", 2)      # mov r8, 2
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 985) + b"\x0F\x05"
    b += b"\x83\xE8\x20"                             # sub eax, 32
    b += b"\x89\xC7"                                 # mov edi, eax  (exit code's start)
    # lstrlenW(text), API number 0x80000000 | 667: reads the guest's memory through the runtime's span and page table.
    leas.append(len(b))
    b += b"\x4C\x8D\x15\x00\x00\x00\x00"             # lea r10, [rip + text]
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 667) + b"\x0F\x05"
    b += b"\x83\xE8\x05"                             # sub eax, 5
    b += b"\x01\xC7"                                 # add edi, eax
    # GetCurrentProcessId(), API number 0x80000000 | 373: asks the host (tape_getpid), which answers with the Linux task's number.
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 373) + b"\x0F\x05"
    b += b"\x48\x85\xC0"                             # test rax, rax
    b += b"\x0F\x94\xC0"                             # sete al
    b += b"\x0F\xB6\xC0"                             # movzx eax, al
    b += b"\x01\xC7"                                 # add edi, eax
    # The host's memory: the milestone's number 0x4D300003 maps a page at its place, writes and reads it, protects and
    # gives it back (linux/windows/win.c's memory_test); 0 means all held.
    b += b"\xB8" + struct.pack("<I", 0x4D300003) + b"\x0F\x05"
    b += b"\x48\x85\xC0"                             # test rax, rax
    b += b"\x0F\x95\xC0"                             # setne al
    b += b"\x0F\xB6\xC0"                             # movzx eax, al
    b += b"\x01\xC7"                                 # add edi, eax
    # GetTickCount64(), API number 0x80000000 | 692: asks the host (tape_clock), which answers with the Mac's clock.
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 692) + b"\x0F\x05"
    b += b"\x48\x85\xC0"                             # test rax, rax
    b += b"\x0F\x94\xC0"                             # sete al
    b += b"\x0F\xB6\xC0"                             # movzx eax, al
    b += b"\x01\xC7"                                 # add edi, eax
    b += b"\xB8" + struct.pack("<I", 60) + b"\x0F\x05"   # Linux's exit(edi)
    text = "Hello".encode("utf-16-le") + b"\0\0"
    for at in leas:
        struct.pack_into("<i", b, at + 3, len(b) - (at + 7))
    return bytes(b) + text


CODE = code()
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
