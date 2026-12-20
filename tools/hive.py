#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

"""hive.py TEXT HIVE: makes a hive of a text. `runtime/src/registry.rt` says how a hive is laid out.

A line `[path]` starts a key. After it come values: `name = sz "text"`, `name = dword 0x10`, `name = expand "text"`,
`name = multi "a" "b"` or `name = binary 01 02`. `@` is the value without a name. `#` starts a comment."""

import re
import struct
import sys
import zlib

KINDS = {"sz": 1, "expand": 2, "binary": 3, "dword": 4, "multi": 7, "qword": 11}


def record(kind, path, name="", value_kind=0, data=b""):
    path, name = path.encode("utf-16le"), name.encode("utf-16le")
    body = struct.pack("<IIIIIIQ", kind, len(path) // 2, len(name) // 2, value_kind, len(data), 0, 0) + path + name + data
    body += b"\0" * (-len(body) % 8)
    return struct.pack("<II", len(body) + 8, zlib.crc32(body)) + body


def data_of(kind, text):
    strings = re.findall(r'"((?:[^"\\]|\\.)*)"', text)
    strings = [it.replace("\\\\", "\\").replace('\\"', '"') for it in strings]
    if kind in ("sz", "expand"):
        return (strings[0] + "\0").encode("utf-16le")
    if kind == "multi":
        return ("".join(it + "\0" for it in strings) + "\0").encode("utf-16le")
    if kind == "binary":
        return bytes.fromhex(text)
    return struct.pack("<I" if kind == "dword" else "<Q", int(text, 0))


def main():
    out, key = [b"MASTHIVE" + struct.pack("<II", 1, 0)], None
    for number, line in enumerate(open(sys.argv[1], encoding="utf-8"), 1):
        line = line.strip()
        if not line or line[0] == "#":
            continue
        if line[0] == "[":
            key = line[1:-1]
            out.append(record(1, key))
            continue
        match = re.fullmatch(r'(@|"[^"]*"|\S+) = (\w+) (.*)', line)
        if not match or match[2] not in KINDS:
            sys.exit(f"{sys.argv[1]}:{number}: this is no value: {line}")
        name = "" if match[1] == "@" else match[1].strip('"')
        out.append(record(2, key, name, KINDS[match[2]], data_of(match[2], match[3])))
    open(sys.argv[2], "wb").write(b"".join(out))


main()
