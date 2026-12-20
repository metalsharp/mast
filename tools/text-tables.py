#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

"""text-tables.py OUTPUT: writes the code pages and what each UTF-16 unit is, as assembly.

Python's copies of the Unicode Consortium's data files are the source: its mapping tables for code pages and
UnicodeData.txt. Nothing comes from Windows."""

import sys
import unicodedata

PAGES = {437: "cp437", 737: "cp737", 775: "cp775", 850: "cp850", 852: "cp852", 855: "cp855", 857: "cp857", 858: "cp858",
         860: "cp860", 861: "cp861", 862: "cp862", 863: "cp863", 865: "cp865", 866: "cp866", 869: "cp869", 874: "cp874",
         1250: "cp1250", 1251: "cp1251", 1252: "cp1252", 1253: "cp1253", 1254: "cp1254", 1255: "cp1255", 1256: "cp1256",
         1257: "cp1257", 1258: "cp1258", 20866: "koi8_r", 21866: "koi8_u", 28591: "iso8859_1", 28592: "iso8859_2",
         28595: "iso8859_5", 28597: "iso8859_7", 28599: "iso8859_9", 28605: "iso8859_15"}
# The bits that the page of GetStringTypeW gives for CT_CTYPE1.
UPPER, LOWER, DIGIT, SPACE, PUNCT, CNTRL, BLANK, XDIGIT, ALPHA, DEFINED = (1 << i for i in range(10))


def kind(c):
    category = unicodedata.category(c)
    if category in ("Cn", "Cs", "Co"):
        return 0
    bits = DEFINED
    if category[0] == "L":
        bits |= ALPHA
    if category in ("Lu", "Lt"):
        bits |= UPPER
    if category == "Ll":
        bits |= LOWER
    if category == "Nd":
        bits |= DIGIT
    if c in "\t\n\v\f\r \x85\xa0" or category == "Zs":
        bits |= SPACE
    if c in "\t \xa0" or category == "Zs":
        bits |= BLANK
    if category[0] in "PS":
        bits |= PUNCT
    if category == "Cc":
        bits |= CNTRL
    if c in "0123456789abcdefABCDEF":
        bits |= XDIGIT
    return bits


def single(text, c):
    return ord(text) if len(text) == 1 and ord(text) < 0x10000 else ord(c)


def shorts(out, name, values):
    out.write(f".globl {name}\n.p2align 3\n{name}:\n")
    for i in range(0, len(values), 24):
        out.write(".short " + ",".join(str(it) for it in values[i:i + 24]) + "\n")


def main():
    units = [chr(i) for i in range(0x10000)]
    with open(sys.argv[1], "w") as out:
        out.write(f"// Made by tools/text-tables.py from Unicode {unicodedata.unidata_version}.\n.section __TEXT,__const\n")
        pages = []
        for number, codec in PAGES.items():
            pages.append(number)
            for i in range(128, 256):
                # A byte with no meaning stays as it is for the pages below 1250 to 1258, as Windows's pages say.
                try:
                    pages.append(ord(bytes([i]).decode(codec)))
                except UnicodeDecodeError:
                    pages.append(i)
        shorts(out, "_mast_code_pages", pages + [0])
        shorts(out, "_mast_upper", [single(c.upper(), c) if not 0xD800 <= ord(c) < 0xE000 else ord(c) for c in units])
        shorts(out, "_mast_lower", [single(c.lower(), c) if not 0xD800 <= ord(c) < 0xE000 else ord(c) for c in units])
        shorts(out, "_mast_kinds", [kind(c) for c in units])


main()
