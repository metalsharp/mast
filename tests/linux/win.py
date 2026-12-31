#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""win.py FILE: writes hello.exe, a Windows console program for tests/linux. It imports three functions of Mast's stub
KERNEL32.dll and calls them as Windows does: GetStdHandle and WriteFile for the line it prints, ExitProcess to end. Then
it checks numbers of Mast's API and of the first milestone's own (see linux/windows/win.c): MulDiv, lstrlenW,
GetCurrentProcessId, the host's memory, GetTickCount64, and prints the task's Linux maps. Exit code 0 means all of it
held."""
import struct
import sys

MESSAGE = b"hello from a Windows program under Mast's Linux engine\n"
UTF16 = "Hello".encode("utf-16-le") + b"\0\0"
IMPORTS = ("GetStdHandle", "WriteFile", "ExitProcess")
BASE = 0x300000000000
HEADERS, RAW, RVA = 0x400, 0x200, 0x1000


def code(patches):
    b = bytearray()

    def lea(prefix, name):
        at = len(b)
        b.extend(prefix)
        b.extend(b"\0\0\0\0")
        patches.append((at + 3, at, 7, name))         # displacement, instruction, its length, what

    def call_iat(name):
        at = len(b)
        b.extend(b"\xFF\x15\0\0\0\0")
        patches.append((at + 2, at, 6, name))

    # WriteFile(GetStdHandle(-11), MESSAGE, its length, &written, NULL), as Windows x64 passes arguments.
    b += b"\x48\x83\xEC\x28"                           # sub rsp, 0x28 (shadow space and alignment)
    b += b"\xB9" + struct.pack("<i", -11)              # mov ecx, -11 (STD_OUTPUT_HANDLE)
    call_iat("iat GetStdHandle")
    b += b"\x48\x89\xC1"                               # mov rcx, rax
    lea(b"\x48\x8D\x15", "MESSAGE")                    # lea rdx, [rip + MESSAGE]
    b += b"\x41\xB8" + struct.pack("<I", len(MESSAGE)) # mov r8d, length
    lea(b"\x4C\x8D\x0D", "written")                    # lea r9, [rip + written]
    b += b"\x48\xC7\x44\x24\x20\x00\x00\x00\x00"       # mov qword ptr [rsp + 0x20], 0
    call_iat("iat WriteFile")
    b += b"\x48\x83\xC4\x28"                           # add rsp, 0x28
    # The milestone's own number 0x4D300002: the task's Linux maps, as LKD sees them.
    b += b"\xB8" + struct.pack("<I", 0x4D300002) + b"\x0F\x05"
    # MulDiv(7, 9, 2), API number 0x80000000 | 985. As Mast's stubs do, the first argument is in R10 (syscall overwrites RCX).
    b += b"\x49\xC7\xC2" + struct.pack("<I", 7)        # mov r10, 7
    b += b"\x48\xC7\xC2" + struct.pack("<I", 9)        # mov rdx, 9
    b += b"\x49\xC7\xC0" + struct.pack("<I", 2)        # mov r8, 2
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 985) + b"\x0F\x05"
    b += b"\x83\xE8\x20"                               # sub eax, 32
    b += b"\x89\xC7"                                   # mov edi, eax  (the exit code's start)
    # lstrlenW(UTF16), API number 0x80000000 | 667: reads the guest's memory through the runtime's span and page table.
    lea(b"\x4C\x8D\x15", "UTF16")                      # lea r10, [rip + UTF16]
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 667) + b"\x0F\x05"
    b += b"\x83\xE8\x05"                               # sub eax, 5
    b += b"\x01\xC7"                                   # add edi, eax
    # GetCurrentProcessId(), API number 0x80000000 | 373: asks the host (tape_getpid), which answers with the Linux task's number.
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 373) + b"\x0F\x05"
    b += b"\x48\x85\xC0"                               # test rax, rax
    b += b"\x0F\x94\xC0"                               # sete al
    b += b"\x0F\xB6\xC0"                               # movzx eax, al
    b += b"\x01\xC7"                                   # add edi, eax
    # The host's memory: the milestone's number 0x4D300003 maps a page at its place, writes and reads it, protects and
    # gives it back (linux/windows/win.c's memory_test); 0 means all held.
    b += b"\xB8" + struct.pack("<I", 0x4D300003) + b"\x0F\x05"
    b += b"\x48\x85\xC0"                               # test rax, rax
    b += b"\x0F\x95\xC0"                               # setne al
    b += b"\x0F\xB6\xC0"                               # movzx eax, al
    b += b"\x01\xC7"                                   # add edi, eax
    # GetTickCount64(), API number 0x80000000 | 692: asks the host (tape_clock), which answers with the Mac's clock.
    b += b"\xB8" + struct.pack("<I", 0x80000000 | 692) + b"\x0F\x05"
    b += b"\x48\x85\xC0"                               # test rax, rax
    b += b"\x0F\x94\xC0"                               # sete al
    b += b"\x0F\xB6\xC0"                               # movzx eax, al
    b += b"\x01\xC7"                                   # add edi, eax
    # ExitProcess(edi), through its import: the runtime winds the process down.
    b += b"\x89\xF9"                                   # mov ecx, edi
    call_iat("iat ExitProcess")
    b += b"\xCC"                                       # int3, if it ever came back
    return bytes(b)


def build():
    patches = []
    body = bytearray(code(patches))

    def align(n):
        while len(body) % n:
            body.append(0)

    where = {}
    where["MESSAGE"] = len(body)
    body += MESSAGE
    where["UTF16"] = len(body)
    body += UTF16
    align(8)
    where["written"] = len(body)
    body += b"\0" * 8
    align(8)
    # The import table: a lookup table and the addresses that the loader fills for the calls, then the names.
    ilt_at = len(body)
    body += b"\0" * (8 * (len(IMPORTS) + 1))
    iat_at = len(body)
    body += b"\0" * (8 * (len(IMPORTS) + 1))
    for name in IMPORTS:
        align(2)
        where["hint " + name] = len(body)
        body += b"\0\0" + name.encode() + b"\0"
    align(2)
    dll_at = len(body)
    body += b"KERNEL32.dll\0"
    align(4)
    desc_at = len(body)
    body += struct.pack("<IIIII", RVA + ilt_at, 0, 0, RVA + dll_at, RVA + iat_at)
    body += b"\0" * 20
    for i, name in enumerate(IMPORTS):
        ptr = RVA + where["hint " + name]
        struct.pack_into("<Q", body, ilt_at + 8 * i, ptr)
        struct.pack_into("<Q", body, iat_at + 8 * i, ptr)
        where["iat " + name] = iat_at + 8 * i
    for disp_at, start, length, name in patches:
        struct.pack_into("<i", body, disp_at, (RVA + where[name]) - (RVA + start + length))

    image = bytearray(HEADERS)
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, 0x80)
    pe = 0x80
    image[pe:pe + 4] = b"PE\0\0"
    coff = pe + 4
    struct.pack_into("<HHIIIHH", image, coff, 0x8664, 1, 0, 0, 0, 0xF0, 0x0022)
    opt = pe + 24
    size = len(body)
    struct.pack_into("<HBBIIIIIQIIHHHHHHIIIIHHQQQQII", image, opt,
                     0x20B, 14, 0, size, size, 0, 0x1000, 0x1000, BASE, 0x1000, RAW, 6, 0, 0, 0, 6, 0, 0,
                     (RVA + size + 0xFFF) & ~0xFFF, HEADERS, 0, 3, 0x8160, 0x100000, 0x1000, 0x100000, 0x1000, 0, 16)
    struct.pack_into("<II", image, opt + 0x70 + 8, 0x1000 + desc_at, 40)     # the import directory
    section = opt + 0xF0
    image[section:section + 8] = b".text\0\0\0"
    struct.pack_into("<IIIIIIHHI", image, section + 8, size, 0x1000, RAW, HEADERS, 0, 0, 0, 0, 0xE0000060)
    image += body.ljust((size + RAW - 1) // RAW * RAW, b"\0")
    return bytes(image)


with open(sys.argv[1], "wb") as f:
    f.write(build())
