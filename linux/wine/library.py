#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""library.py FOLDER: writes what tells a Linux program that Mast's Linux engine is Wine.

Programs ask in three ways: Wine's variables (WINEPREFIX, WINELOADER, WINESERVER and WINEARCH, which mast-linux gives them),
Wine's version functions (wine_get_version, wine_get_build_id and wine_get_host_version, found by their names in the running
program and in libwine.so.1, also named ntdll.so as Wine's library is), and a library with Wine in its name in
/proc/self/maps. This writes the library and the small folder that the variables name. As the libraries for graphics are,
it is an ELF file written here by the System V ABI for x86-64, so no compiler for Linux is needed."""
import os
import struct
import sys

PAGE = 0x1000
VERSION = "12.0"
BUILD = "wine-12.0"
SYSTEM = "Linux"
RELEASE = "6.12.0-lkd"      # what LKD's uname says (src/lkd/lkd/src/task/sys.c)
NAMES = ("wine_get_build_id", "wine_get_host_version", "wine_get_version")


def align(n, to):
    return (n + to - 1) & -to


def hashes(names):
    """The old hash table every loader reads: buckets, then chains."""
    buckets = [0] * max(1, len(names) // 2)
    chains = [0] * (len(names) + 1)
    for i, name in enumerate(names, start=1):
        h = 0
        for c in name.encode():
            h = (h << 4) + c
            g = h & 0xF0000000
            h = (h ^ (g >> 24)) & ~g & 0xFFFFFFFF
        chains[i], buckets[h % len(buckets)] = buckets[h % len(buckets)], i
    return struct.pack("<II", len(buckets), len(chains)) + struct.pack(f"<{len(buckets)}I", *buckets) + struct.pack(f"<{len(chains)}I", *chains)


def library():
    names = list(NAMES)                                    # already in str order
    soname = "libwine.so.1"
    # The dynamic strings: the library's name, and each function's.
    dynstr = bytearray(b"\0")
    offsets = {}
    for s in [soname] + names:
        offsets[s] = len(dynstr)
        dynstr += s.encode() + b"\0"
    # The functions are 16 bytes each but for the one with two arguments, which has 32.
    sizes = {"wine_get_build_id": 16, "wine_get_host_version": 32, "wine_get_version": 16}
    text_at = PAGE
    where = {}
    at = text_at
    for n in names:
        where[n] = at
        at += sizes[n]
    rodata_at = align(at, PAGE)
    rodata = bytearray()
    string_at = {}
    for s in (BUILD, SYSTEM, RELEASE, VERSION):
        string_at[s] = rodata_at + len(rodata)
        rodata += s.encode() + b"\0"
    # Text: lea rax, [rip + string]; ret, or for the host's version the two pointers it is given.
    text = b""
    for n in names:
        here = where[n]
        if n == "wine_get_host_version":
            code = b"\x48\x85\xFF"                                            # test rdi, rdi
            code += b"\x74\x0A"                                               # jz past the store, 10 bytes on
            lea = here + len(code)
            code += b"\x48\x8D\x05" + struct.pack("<i", string_at[SYSTEM] - (lea + 7))      # lea rax, [rip + "Linux"]
            code += b"\x48\x89\x07"                                           # mov [rdi], rax
            code += b"\x48\x85\xF6"                                           # test rsi, rsi
            code += b"\x74\x0A"                                               # jz past the store
            lea = here + len(code)
            code += b"\x48\x8D\x05" + struct.pack("<i", string_at[RELEASE] - (lea + 7))     # lea rax, [rip + release]
            code += b"\x48\x89\x06"                                           # mov [rsi], rax
            code += b"\xC3"                                                   # ret
        else:
            s = BUILD if n == "wine_get_build_id" else VERSION
            lea = here
            code = b"\x48\x8D\x05" + struct.pack("<i", string_at[s] - (lea + 7)) + b"\xC3"
        text += code.ljust(sizes[n], b"\xCC")
    assert len(text) == at - text_at
    # What is in the first segment, after the header and the program headers: the hash table, the symbols and their names.
    hash_at = 64 + 56 * 6
    hash_bytes = hashes(names)
    dynstr_at = align(hash_at + len(hash_bytes), 8)
    symtab_at = align(dynstr_at + len(dynstr), 8)
    symbols = bytes(24)
    for n in names:
        symbols += struct.pack("<IBBHQQ", offsets[n], 0x12, 0, 1, where[n], sizes[n])
    first_end = symtab_at + len(symbols)
    assert first_end <= text_at
    dynamic_at = align(rodata_at + len(rodata), PAGE)
    dynamic = [(4, hash_at), (5, dynstr_at), (6, symtab_at), (10, len(dynstr)), (11, 24), (14, offsets[soname]), (0, 0)]
    dynamic = b"".join(struct.pack("<QQ", *d) for d in dynamic)
    end = dynamic_at + len(dynamic)
    out = bytearray(end)
    out[0:64] = b"\x7FELF\x02\x01\x01" + bytes(9) + struct.pack("<HHIQQQIHHHHHH", 3, 62, 1, 0, 64, 0, 0, 64, 56, 6, 64, 0, 0)
    segments = [(1, 4, 0, first_end), (1, 5, text_at, len(text)), (1, 4, rodata_at, len(rodata)), (1, 6, dynamic_at, len(dynamic)),
                (2, 6, dynamic_at, len(dynamic)), (0x6474E551, 6, 0, 0)]
    for i, (kind, rights, at, size) in enumerate(segments):
        out[64 + 56 * i:120 + 56 * i] = struct.pack("<IIQQQQQQ", kind, rights, at, at, at, size, size, 0x1000 if kind == 1 else 8)
    for at, value in ((hash_at, hash_bytes), (dynstr_at, bytes(dynstr)), (symtab_at, symbols), (text_at, text),
                      (rodata_at, bytes(rodata)), (dynamic_at, dynamic)):
        out[at:at + len(value)] = value
    return bytes(out)


def program(message=None):
    """A small x86-64 program with one segment: it writes MESSAGE to what it prints on, or says nothing, and ends with 0."""
    code_at = 128
    out = bytearray(code_at)
    out[0:64] = b"\x7FELF\x02\x01\x01" + bytes(9) + struct.pack("<HHIQQQIHHHHHH", 2, 62, 1, 0x400000 + code_at, 64, 0, 0, 64, 56, 1, 64, 0, 0)
    code = bytearray()
    lea_at = len(code) + (10 if message else 0)      # after mov eax and mov edi
    if message:
        code += b"\xB8\x01\x00\x00\x00"                                       # mov eax, 1 (write)
        code += b"\xBF\x01\x00\x00\x00"                                       # mov edi, 1
        code += b"\x48\x8D\x35\x00\x00\x00\x00"                               # lea rsi, [rip + message], filled in below
        code += b"\xBA" + struct.pack("<I", len(message))                     # mov edx, length
        code += b"\x0F\x05"                                                   # syscall
    code += b"\xB8\x3C\x00\x00\x00"                                           # mov eax, 60 (exit)
    code += b"\x31\xFF"                                                       # xor edi, edi
    code += b"\x0F\x05"                                                       # syscall
    if message:
        message_at = 0x400000 + code_at + len(code)
        lea = 0x400000 + code_at + lea_at
        code[lea_at + 3:lea_at + 7] = struct.pack("<i", message_at - (lea + 7))
        code += message
    total = code_at + len(code)
    out += code
    out[64:120] = struct.pack("<IIQQQQQQ", 1, 5, 0, 0x400000, 0x400000, total, total, 0x1000)
    return bytes(out)


def write(path, data, mode):
    with open(path, "wb") as f:
        f.write(data)
    os.chmod(path, mode)


def replace_link(path, target):
    if os.path.lexists(path):
        os.remove(path)
    os.symlink(target, path)


def main():
    folder = sys.argv[1]
    os.makedirs(folder, exist_ok=True)
    write(os.path.join(folder, "libwine.so.1"), library(), 0o755)
    replace_link(os.path.join(folder, "ntdll.so"), "libwine.so.1")          # Wine's own name for it, for programs that ask by that
    wine = os.path.join(folder, "wine")
    for part in ("prefix/drive_c/windows/system32", "prefix/dosdevices", "bin"):
        os.makedirs(os.path.join(wine, part), exist_ok=True)
    for name in ("system.reg", "user.reg", "userdef.reg"):
        open(os.path.join(wine, "prefix", name), "w").close()
    replace_link(os.path.join(wine, "prefix/dosdevices/c:"), "../drive_c")
    write(os.path.join(wine, "bin/wine"), program((VERSION + "\n").encode()), 0o755)
    write(os.path.join(wine, "bin/wineserver"), program(), 0o755)


main()
