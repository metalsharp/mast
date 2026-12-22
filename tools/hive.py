#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

"""hive.py TEXT HIVE: makes a hive of a text. `runtime/src/registry.rt` says how a hive is laid out.

A line `[path]` starts a key. After it come values: `name = sz "text"`, `name = dword 0x10`, `name = expand "text"`,
`name = multi "a" "b"` or `name = binary 01 02`. `@` is the value without a name. `#` starts a comment."""

import os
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


def keys_of(name):
    """The keys that a table of runtime/src/registry.rt has: SHARED_KEYS, or OWN_CLASSES, those of Classes that aren't shared."""
    source = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../runtime/src/registry.rt"), encoding="utf-8").read()
    table = source[source.index("static " + name):]
    table = table[table.index("= ["):]
    return [k.replace("\\\\", "\\").lower() + "\\" for k in re.findall(r'b"([^"]*)"', table[:table.index("];")])]


def main():
    out, key = [b"MASTHIVE" + struct.pack("<II", 1, 0)], None
    shared, software, given, second = keys_of("SHARED_KEYS"), "Registry\\Machine\\Software\\", set(), []
    for number, line in enumerate(open(sys.argv[1], encoding="utf-8"), 1):
        line = line.strip()
        if not line or line[0] == "#":
            continue
        if line[0] == "[":
            key = line[1:-1]
            out.append(record(1, key))
            # 32-bit programs have most keys of the machine's software for themselves, with the same in them here.
            own = key.startswith(software) and not key.startswith(software + "Wow6432Node") and not any(
                (key[len(software):] + "\\").lower().startswith(s) for s in shared)
            thin = software + "Wow6432Node\\" + key[len(software):] if own else None
            classes = software + "Classes\\"
            if key.startswith(classes) and any((key[len(classes):] + "\\").lower().startswith(s) for s in keys_of("OWN_CLASSES")):
                thin = classes + "Wow6432Node\\" + key[len(classes):]
            if thin:
                second.append((thin, None, record(1, thin)))
            continue
        match = re.fullmatch(r'(@|"[^"]*"|\S+) = (\w+) (.*)', line)
        if not match or match[2] not in KINDS:
            sys.exit(f"{sys.argv[1]}:{number}: this is no value: {line}")
        name = "" if match[1] == "@" else match[1].strip('"')
        out.append(record(2, key, name, KINDS[match[2]], data_of(match[2], match[3])))
        given.add((key, name))
        if thin:
            second.append((thin, name, record(2, thin, name, KINDS[match[2]], data_of(match[2], match[3]))))
    out += [data for path, name, data in second if (path, name) not in given]
    open(sys.argv[2], "wb").write(b"".join(out))


main()
