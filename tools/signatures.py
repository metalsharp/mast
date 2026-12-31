#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""signatures.py: makes everything that follows from the signature table.

  signatures.py build CLANG     stub images, thunks, wrappers, the API-set schema and the signature database
  signatures.py sources         the runtime's sources that are made from it, which are in the repository: api.rt, sets.rt, narrow_tables.rt, exports
  signatures.py links           the addresses of the pages that describe the functions, one a line
  signatures.py provenance      docs/provenance and its list in PROVENANCE.md, from the table and from the last report of the
                                conformance tests

`signatures/README.md` has the format of the tables."""

import array, copy, glob, json
import os
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import narrow

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLES = os.path.join(ROOT, 'signatures')
BUILD = os.path.join(ROOT, 'build')
STATUSES = ('conformant', 'implemented', 'partial', 'stub')
TYPES = {'u8': 'b', 'u16': 'h', 'u32': 'w', 'i32': 's', 'u64': 'x', 'i64': 'x', 'i16': 'h', 'ptr': 'x', 'handle': 'x', 'str': 'x', 'wstr': 'x',
         'bool': 'w', 'status': 'w', 'f32': 'f', 'f64': 'd', 'void': 'v'}
PAGES = dict(line.split() for line in open(os.path.join(TABLES, 'crt-pages')) if not line.startswith('#'))
# The names of the NT services, in the order of their numbers.
SERVICES = [line.strip() for line in open(os.path.join(TABLES, 'services')) if not line.startswith('#')]
NUMBERS = {name: i for i, name in enumerate(SERVICES)}
DRIVER = {'wdm', 'ntifs', 'ntddk', 'wudfwdm'}
HOLDER = '// Copyright 2026 MetalSharp\n// SPDX-License-Identifier: AGPL-3.0-only\n//\n// Made by tools/signatures.py.\n'


class Function:
    """One row: a function, however many DLLs export it."""

    def __init__(self, name, module, result, arguments):
        self.name, self.module, self.result, self.arguments = name, module, result, arguments
        self.status, self.doc, self.service, self.id = None, None, None, None
        self.guest = self.host = False
        # Whether only 32-bit programs have it, see tools/narrow.py.
        self.only32 = False
        self.fail = None

    @property
    def key(self):
        return self.module + '_' + self.name

    @property
    def kinds(self):
        return ('H' if self.host else '') + ''.join(TYPES[a] for a in self.arguments) + '_' + TYPES[self.result]


class Library:
    def __init__(self, name, base):
        self.name, self.base, self.exports, self.data = name, base, {}, {}
        self.lead = {}
        # The exports whose ordinal Windows fixes, which programs import by number.
        self.ordinals = {}
        # Whether only 32-bit programs have the DLL.
        self.only32 = False
        # What only a program with a Linux half sees, see `with_linux`.
        self.linux = {}


def page(header, name):
    if header is None or header == '-':
        return None
    if header.startswith('https:'):
        return header
    if header == 'crt':
        return 'https://learn.microsoft.com/en-us/cpp/c-runtime-library/' + PAGES[name] if name in PAGES else None
    start = 'https://learn.microsoft.com/en-us/windows%s/' % ('-hardware/drivers/ddi' if header in DRIVER else '/win32/api')
    # A program gets it from WSAIoctl only, so its page is that of the pointer.
    if name == 'WSARecvMsg': return start + 'mswsock/nc-mswsock-lpfn_wsarecvmsg'
    return '%s%s/nf-%s-%s' % (start, header, header, name.lower())


def read():
    """The libraries in the order of their files, and all functions."""
    libraries, functions = {}, []
    order = ['ntdll.sig', 'kernelbase.sig', 'kernel32.sig', 'ucrtbase.sig', 'msvcrt.sig', 'ole32.sig', 'dbghelp.sig', 'd3dcompiler_47.sig', 'wintypes.sig']
    names = sorted((f for f in os.listdir(TABLES) if f.endswith('.sig')), key=lambda f: (order.index(f) if f in order else 9, f))
    for file in names:
        library, module, header, rows = None, None, None, {}
        for number, line in enumerate(open(os.path.join(TABLES, file)), 1):
            line = '' if line.startswith('#') else line.rstrip()
            words = line.split()
            if not words:
                continue

            def wrong(why):
                sys.exit('%s:%d: %s' % (file, number, why))

            if words[0] == 'dll':
                library = libraries[words[1]] = Library(words[1], int(words[2], 16))
            elif words == ['only32']:
                library.only32 = True
            elif words[0] == 'module':
                module, header = words[1], words[2] if len(words) > 2 else None
            elif words[0] == 'alias':
                for name, row in list(library.exports.items()):
                    if name.startswith(words[2]) and isinstance(row, Function) and row.service is not None:
                        library.exports[words[1] + name[len(words[2]):]] = row
            elif words[0] == 'same':
                # The functions of another DLL, all or those named.
                source = libraries[words[1]]
                for name in words[2:] or source.exports:
                    if name not in source.exports:
                        wrong('%s has no %s' % (words[1], name))
                    library.exports.setdefault(name, source.exports[name])
            elif words[0] == 'ordinals':
                # Those of functions that came with `same`: NAME@N.
                for name, ordinal in (w.split('@') for w in words[1:]):
                    if name not in library.exports:
                        wrong('no function ' + name)
                    library.ordinals[name] = int(ordinal)
            elif words[0] == 'linux':
                # Those of its functions that only a program with a Linux half sees.
                for name in words[1:]:
                    library.linux[name] = library.exports.pop(name)
            elif words[0] == 'without':
                # What `same` brought that this one doesn't have.
                for name in words[1:]:
                    del library.exports[name]
            elif words[0] == 'data':
                # Its size, and room before it that its address doesn't show, as a vftable's locator has.
                library.data[words[1]] = int(words[2])
                if len(words) > 3:
                    library.lead[words[1]] = int(words[3])
            elif words[1] == '=':
                library.exports[words[0]] = words[2]
                if len(words) > 3 and words[3].startswith('@'):
                    library.ordinals[words[0]] = int(words[3][1:])
            else:
                if words[0] in library.exports:
                    wrong(words[0] + ' is there twice')
                if words[1] == 'guest':
                    f = Function(words[0], module, 'void', [])
                    f.guest = True
                    rest = words[2:]
                else:
                    m = re.match(r'(\w+)\(([\w,]*)\)$', words[1])
                    if not m:
                        wrong('no signature in ' + line)
                    arguments = [a for a in m.group(2).split(',') if a]
                    for t in [m.group(1)] + arguments:
                        if t not in TYPES:
                            wrong('no type ' + t)
                    f = Function(words[0], module, m.group(1), arguments)
                    rest = words[2:]
                    if rest and rest[0].startswith('@'):
                        library.ordinals[words[0]] = int(rest.pop(0)[1:])
                    if library.name == 'ntdll.dll':
                        f.service = NUMBERS.get(f.name)
                    if rest and rest[0].split(':')[0] == 'host':
                        # A function of the Mac's C library, by its own name or the one given.
                        f.host = rest.pop(0)[5:] or f.name
                if not rest or rest[0] not in STATUSES:
                    wrong('no status for ' + words[0])
                f.status = rest.pop(0)
                if f.status == 'stub':
                    # What it returns and the last error, or - for none.
                    f.fail = (int(rest[0], 0) & (1 << 64) - 1, None if rest[1] == '-' else int(rest[1], 0))
                    rest = rest[2:]
                f.doc = page(rest[0] if rest else header, f.name)
                library.exports[f.name] = f
                functions.append(f)
    for i, f in enumerate(functions):
        f.id = i + 1
    for library in libraries.values():
        for name, row in library.exports.items():
            if isinstance(row, str):
                where, other = row.rsplit('.', 1)
                source = libraries.get(where + '.dll')
                if source is None and where.lower() + '.dll' in bridged():
                    continue    # the loader finds it in the bridge
                if source is None or other not in source.exports:
                    sys.exit('%s: no %s for %s' % (library.name, row, name))
    return libraries, functions


def bridged():
    """The DLLs that Mast's own bridges have, whose exports are their own matter."""
    found = set()
    for conf in glob.glob(os.path.join(ROOT, 'bridges/*/bridge.conf')):
        for line in open(conf):
            words = line.split('#')[0].split()
            if words[:1] == ['dll']:
                found |= {w.lower() for w in words[1:]}
    # The graphics engines aren't made here; Direct3D 12 is in each that can be chosen for it.
    return set(found) | {'d3d12.dll'}


# Machine code of the guest.

def stub(f):
    number = f.service if f.service is not None else 0x80000000 | f.id
    if f.service is not None:
        # mov r10, rcx; mov eax, N; test byte ptr [7FFE0308h], 1; jne +3; syscall; ret; int 2Eh; ret
        return b'\x4c\x8b\xd1\xb8' + struct.pack('<I', number) + bytes.fromhex('f604250803fe7f01 7503 0f05 c3 cd2e c3')
    # mov r10, rcx; nop word ptr [rax + rax]; mov eax, N; syscall; ret
    return b'\x4c\x8b\xd1' + bytes.fromhex('660f1f440000') + b'\xb8' + struct.pack('<I', number) + b'\x0f\x05\xc3'


def stub_arm(number):
    """An export in an ARM64 program. The runtime's entry is in the TEB, see host/arm.s, and gets the stub's own address in x17:
    ldr x16, [x18, #0x1F00]; adr x17, .-4; br x16; .word N"""
    return struct.pack('<IIII', 0xF94F8250, 0x10FFFFF1, 0xD61F0200, number)


def shape_arm(f):
    """Which arguments are real numbers, for host/arm.c: Windows for ARM64 counts registers of the two kinds apart, and the
    runtime wants them by their places. A bit for each, and how many arguments there are from bit 56 on; 0 if none is."""
    kinds = f.kinds.lstrip('H').split('_')[0]
    bits = sum(1 << i for i, k in enumerate(kinds) if k in 'fd')
    return bits | len(kinds) << 56 if bits else 0


def guest_code(clang, name='guest', target='x86_64'):
    """The functions of guest.s, of guest32.s, or of guest-arm.s, each as its bytes."""
    at = os.path.join(BUILD, name + '.o')
    subprocess.run([clang, '-target', target + '-pc-windows-gnu', '-I', TABLES, '-c', os.path.join(TABLES, name + '.s'), '-o', at], check=True)
    b = open(at, 'rb').read()
    sections, symbols, count, optional = *struct.unpack_from('<2xH4xII', b), struct.unpack_from('<H', b, 16)[0]
    for i in range(sections):
        s = 20 + optional + 40 * i
        if b[s:s + 8].rstrip(b'\0') == b'.text':
            size, start = struct.unpack_from('<II', b, s + 16)
            if struct.unpack_from('<H', b, s + 32)[0]:
                sys.exit(name + '.s has relocations')
            text, section = b[start:start + size], i + 1
    strings = symbols + 18 * count
    found, i = [], 0
    while i < count:
        name, value, where, kind, storage, more = struct.unpack_from('<8sIhHBB', b, symbols + 18 * i)
        if where == section and storage == 2:
            if name[:4] == b'\0\0\0\0':
                start = strings + struct.unpack_from('<I', name, 4)[0]
                name = b[start:b.index(b'\0', start)]
            found.append((value, name.rstrip(b'\0').decode()))
        i += 1 + more
    found.sort()
    return {name: trimmed(text[at:(found[i + 1][0] if i + 1 < len(found) else len(text))], target) for i, (at, name) in enumerate(found)}


def setters(clang):
    """What stands before the stubs of a Direct3D 11 context's setters and draws, of calls.s and calls32.s, for host/calls.c."""
    lines = []
    for name, target in (('calls', 'x86_64'), ('calls32', 'i686')):
        rows = guest_code(clang, name, target)
        for method, code in rows.items():
            lines.append('static const uint8_t %s_%s[] = { %s };\n' % (name, method, ', '.join(map(str, code))))
        lines.append('static const Setter %s[] = {\n%s};\n' % (name, ''.join('    { "%s", %s_%s, sizeof %s_%s },\n' % (m, name, m, name, m) for m in rows)))
    return '// Made by tools/signatures.py of signatures/calls.s and calls32.s.\n' + ''.join(lines)


def beginnings(code):
    """What each quick function of guest.s begins with, for mast_ec_library in host/ec.c, which knows by that whether an export is as Mast made it.
    The others begin like any stub."""
    none = Function('', 'none', 'void', [])
    none.id = 0
    # The number is behind these 8 bytes.
    plain = stub(none)[:8]
    first = {name[:-6]: (body + plain)[:8] for name, body in code.items() if name.endswith('@quick')}
    rows = ['    { "%s", 0x%016Xull },\n' % (name, struct.unpack('<Q', first[name])[0]) for name in sorted(first, key=str.encode)]
    return ('// Made by tools/signatures.py of signatures/guest.s.\n#define QUICK_NONE 0x%016Xull\n' % struct.unpack('<Q', plain)[0]
            + 'typedef struct { const char *name; unsigned long long first; } Begins;\nstatic const Begins quick_begin[] = {\n%s};\n' % ''.join(rows))


def trimmed(code, target):
    """Without the `nop`s that stand before the next function."""
    if target != 'aarch64':
        return code.rstrip(b'\x90')
    while code.endswith(b'\x1f\x20\x03\xd5'):
        code = code[:-4]
    return code


# How the guest functions with a frame undo it: version 1, no prologue, two codes of offset 0. The first gives back
# 128 bytes, and the second takes rip and rsp from an interrupt's frame.
UNWIND = {'MastCallbackReturn': struct.pack('<BBBBBBBB', 1, 0, 2, 0, 0, 2 | 15 << 4, 0, 10)}


def consolidation_unwind():
    """MastConsolidateReturn's: a CONTEXT is 0xC0 bytes above the stack pointer, and an interrupt's frame 0x80 above
    it. The nonvolatile registers and xmm6 to xmm15 come from the CONTEXT, then rip and rsp from that frame."""
    codes = b''
    for n in (3, 5, 6, 7, 12, 13, 14, 15):
        codes += struct.pack('<BBH', 0, 4 | n << 4, (0xC0 + 0x78 + 8 * n) // 8)
    for n in range(6, 16):
        codes += struct.pack('<BBH', 0, 8 | n << 4, (0xC0 + 0x1A0 + 16 * n) // 16)
    codes += struct.pack('<BBBB', 0, 2 | 15 << 4, 0, 10)
    return struct.pack('<BBBB', 1, 0, len(codes) // 2, 0) + codes


UNWIND['MastConsolidateReturn'] = consolidation_unwind()

# FRAME of guest.s: eight registers pushed and 0x38 bytes. Its instructions, and what undoes them.
FRAME = bytes.fromhex('53 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 38')


def frame_unwind(quick):
    """The unwind data of a quick function with that frame, whose prologue doesn't stand at its beginning, or None."""
    at = quick.find(FRAME)
    if at < 0:
        return None
    codes = [(16, 2 | (0x38 // 8 - 1) << 4)]
    for end, register in ((12, 15), (10, 14), (8, 13), (6, 12), (4, 7), (3, 6), (2, 5), (1, 3)):
        codes.append((end, register << 4))
    return struct.pack('<BBBB', 1, at + 16, len(codes), 0) + b''.join(struct.pack('<BB', at + end, code) for end, code in codes)


def aligned(n, unit):
    return (n + unit - 1) // unit * unit


def version_resource(library):
    """A .rsrc section with the version that Windows 11 25H2's DLLs give."""
    def block(key, value, children=b'', text=False):
        head = key.encode('utf-16-le') + b'\0\0'
        body = head + b'\0' * (-(6 + len(head)) % 4) + value
        if children:
            body += b'\0' * (-(6 + len(body)) % 4) + children
        return struct.pack('<HHH', 6 + len(body), len(value) // 2 if text else len(value), int(text)) + body

    def padded(parts):
        out = b''
        for p in parts:
            out += b'\0' * (-len(out) % 4) + p
        return out

    # The installer has a version of its own, which setups look for.
    version = (5 if library.name in ('msi.dll', 'msiexec.exe') else 10, 0, 26100, 1)
    # So do the older shader compilers, a little less than Microsoft's: its setup puts those in the place of an older file only.
    older = re.match(r'd3dcompiler_(3\d|4[0-3])\.dll$', library.name)
    if older:
        version = (9, {33: 18, 34: 19, 35: 19, 36: 19, 37: 22, 38: 23, 39: 24, 40: 24, 41: 26, 42: 27, 43: 29}[int(older.group(1))], 0, 1)
    said = '%d.%d.%d.%d' % version if older else '10.0.26100.1'
    words = struct.pack('<HHHH', version[1], version[0], version[3], version[2])
    fixed = struct.pack('<II', 0xFEEF04BD, 0x10000) + words + words + struct.pack('<IIIIIII', 0x3F, 0, 0x40004, 2, 0, 0, 0)
    texts = [('CompanyName', 'MetalSharp'), ('FileDescription', 'Mast API'), ('FileVersion', said),
             ('InternalName', library.name), ('OriginalFilename', library.name), ('ProductName', 'Mast'),
             ('ProductVersion', said)]
    strings = padded([block(k, (v + '\0').encode('utf-16-le'), text=True) for k, v in texts])
    info = block('VS_VERSION_INFO', fixed, padded([
        block('StringFileInfo', b'', block('040904B0', b'', strings, True), True),
        block('VarFileInfo', b'', block('Translation', struct.pack('<HH', 0x409, 1200)), True)]))
    messages = message_table(library)
    data = ([(11, messages)] if messages else []) + [(16, info)]
    # The folder of the types, and for each a folder for its name, 1, and one for its language, 0x409; then where each one's data is.
    tree = struct.pack('<IIHHHH', 0, 0, 0, 0, 0, len(data))
    folders = len(tree) + 8 * len(data)
    entries = folders + 48 * len(data)
    for i, (number, _) in enumerate(data):
        tree += struct.pack('<II', number, 0x80000000 | folders + 48 * i)
    for i in range(len(data)):
        tree += struct.pack('<IIHHHHII', 0, 0, 0, 0, 0, 1, 1, 0x80000000 | folders + 48 * i + 24)
        tree += struct.pack('<IIHHHHII', 0, 0, 0, 0, 0, 1, 0x409, entries + 16 * i)
    places, body, at = [], b'', entries + 16 * len(data)
    for _, content in data:
        places.append((at + len(body), len(content)))
        body += content + b'\0' * (-len(content) % 8)
    return lambda rva: tree + b''.join(struct.pack('<IIII', rva + place, size, 0, 0) for place, size in places) + body


def message_table(library):
    """An RT_MESSAGETABLE of signatures/NAME.messages, if the DLL has one: each line a number, its name and the text."""
    path = os.path.join(ROOT, 'signatures', library.name.replace('.dll', '.messages'))
    if not os.path.exists(path):
        return b''
    texts = {}
    for line in open(path):
        if not line.startswith('#'):
            number, _, text = line.rstrip('\n').split(' ', 2)
            texts[int(number, 16)] = text
    # Blocks of numbers that follow each other.
    blocks = []
    for number in sorted(texts):
        if not blocks or blocks[-1][-1] + 1 != number:
            blocks.append([])
        blocks[-1].append(number)
    head, body = struct.pack('<I', len(blocks)), b''
    for block in blocks:
        head += struct.pack('<III', block[0], block[-1], 4 + 12 * len(blocks) + len(body))
        for number in block:
            text = (texts[number] + '\r\n\0').encode('utf-16-le')
            text += b'\0' * (-len(text) % 4)
            body += struct.pack('<HH', 4 + len(text), 1) + text
    return head + body


def with_linux(library):
    """The library as a program with a Linux half sees it, see docs/windows-on-linux.md."""
    to = copy.copy(library)
    to.exports, to.linux = {**library.exports, **library.linux}, {}
    return to


def rooted(library, libraries, seen):
    """The library with a stub of its own in the place of each forwarder. Windows has these functions in ntdll.dll and msvcrt.dll
    themselves, and some programs read the table of exports on their own and call what stands there. `seen` gives a library as
    the programs that this is for see it."""
    to = copy.copy(library)
    to.exports = dict(library.exports)
    for name, row in library.exports.items():
        while isinstance(row, str):
            where, other = row.rsplit('.', 1)
            row = seen(libraries[where + '.dll']).exports.get(other)
        if row is None:
            del to.exports[name]    # x86 has no such function
        else:
            to.exports[name] = row
    to.ordinals = {n: o for n, o in library.ordinals.items() if n in to.exports}
    return to


def image(library, code, place=None, tables32=None, arm=False, libraries=None):
    """The stub image: a PE32+ DLL with the exports, and nothing that runs when it is loaded, or a program. With `place`
    it is the one of 32-bit programs, PE32, whose number that is, and with `arm` the one of ARM64 programs."""
    if place is not None:
        library = narrowed(library, code)
    if library.name in ('ntdll.dll', 'msvcrt.dll', 'msvcirt.dll'):
        library = rooted(library, libraries, (lambda other: other) if place is None else (lambda other: narrowed(other, code)))
    text, data, places = bytearray(), bytearray(), {}
    rows = list(library.exports.values())
    if library.name == 'ntdll.dll':
        # Windows' stubs of services stand in the order of their numbers, and programs learn the numbers from the places
        # of the Nt and Zw names. So all are here under both names, at the same place. One that Mast lacks says that it
        # isn't implemented.
        first, extra, code = [], {}, dict(code)
        for number, name in enumerate(SERVICES):
            row = library.exports.get(name)
            if row is None:
                row = Function(name, 'service', 'void', [])
                row.guest, row.service = True, number
                extra[name] = extra['Zw' + name[2:]] = row
                code[name] = stub_arm(number) if arm else stub(row) if place is None else bytes.fromhex('b8 02 00 00 c0 c3')
            first.append(row)
        rows = first + rows
        library = copy.copy(library)
        library.exports = {**library.exports, **extra}
    for row in rows:
        if isinstance(row, Function) and row.key not in places:
            places[row.key] = 0x1000 + len(text)
            # What the program does by itself of a function, which goes on into the stub when it has to ask the runtime.
            quick = b'' if row.guest else code.get(row.name + '@quick', b'')
            if arm:
                body = code[row.name] if row.guest else stub_arm(row.service if row.service is not None else 0x80000000 | row.id)
                text += body + b'\0' * (aligned(len(body), 16) - len(body))
                continue
            body = quick + (code[row.name] if row.guest else stub(row) if place is None else
                    narrow.stub(0x80000000 | row.id, 0 if row.narrow is None else tables32.slots(row.narrow[1][1 if row.narrow_flags & narrow.THIS else 0:]), row.narrow_flags & narrow.CDECL, row.narrow_flags & narrow.EAX))
            text += body + b'\xcc' * (aligned(len(body), 32) - len(body))
    for name, size in library.data.items():
        data += b'\0' * (-len(data) % 16)
        data += b'\0' * library.lead.get(name, 0)
        places['data ' + name] = len(data)
        data += b'\0' * size
    names = sorted(list(library.exports) + list(library.data), key=lambda n: n.encode())
    exports_at = 0x1000 + aligned(len(text), 4096)
    count = len(names)
    # The ordinal of each name: the fixed ones, and free numbers from 3000 for the rest. Windows has none up there, so a
    # program that asks for a number whose function isn't known here finds nothing, rather than another function.
    ordinal, used, free = dict(library.ordinals), set(library.ordinals.values()), 3000
    for name in names:
        if name not in ordinal:
            while free in used:
                free += 1
            ordinal[name], free = free, free + 1
    slots = max(ordinal.values()) if ordinal else 0
    tables = 40 + 4 * slots + 4 * count + 2 * count
    strings = bytearray(library.name.encode() + b'\0')
    name_at, target = [], []
    for name in names:
        name_at.append(exports_at + tables + len(strings))
        strings += name.encode() + b'\0'
    forwards = {}
    for name in names:
        row = library.exports.get(name)
        if isinstance(row, str):
            forwards[name] = exports_at + tables + len(strings)
            strings += row.encode() + b'\0'
    exports_size = tables + len(strings)
    data_at = exports_at + aligned(exports_size, 4096)
    target = [0] * slots
    for name in names:
        row = library.exports.get(name)
        target[ordinal[name] - 1] = (data_at + places['data ' + name] if name in library.data else forwards[name] if name in forwards
                                     else places[row.key])
    if 'MastExceptionHook' in library.data and place is None and not arm:
        # The distance from the end of KiUserExceptionDispatcher's second instruction, which is at its byte 8.
        at = places[library.exports['KiUserExceptionDispatcher'].key]
        assert text[at - 0x1000:at - 0xFF8] == bytes.fromhex('fc488b0500000000')
        struct.pack_into('<i', text, at - 0x1000 + 4, data_at + places['data MastExceptionHook'] - at - 8)
    exports = struct.pack('<IIHHIIIIIII', 0, 0, 0, 0, exports_at + tables, 1, slots, count, exports_at + 40, exports_at + 40 + 4 * slots,
                          exports_at + 40 + 4 * slots + 4 * count)
    exports += (struct.pack('<%dI' % slots, *target) + struct.pack('<%dI' % count, *name_at)
                + struct.pack('<%dH' % count, *[ordinal[n] - 1 for n in names]) + strings)
    sections = [(b'.text', 0x1000, bytes(text), 0x60000020), (b'.rdata', exports_at, exports, 0x40000040)]
    end = data_at
    if data:
        sections.append((b'.data', data_at, bytes(data), 0xC0000040))
        end = data_at + aligned(len(data), 4096)
    unwound, infos = [], []
    for row in dict((row.key, row) for row in library.exports.values() if isinstance(row, Function)).values() if place is None and not arm else ():
        body = code.get(row.name if row.guest else row.name + '@quick', b'')
        info = UNWIND.get(row.name) if row.guest else frame_unwind(body)
        if info:
            unwound.append((places[row.key], len(body), info))
    if unwound:
        # Those who look a function up go by its address.
        unwound.sort()
        infos = [info for _, _, info in unwound]
        unwound = [(at, size) for at, size, _ in unwound]
        info, offsets = b'', []
        for one in infos:
            offsets.append(len(info))
            info += one + b'\0' * (-len(one) % 4)
        table = b''.join(struct.pack('<III', at, at + n, end + 12 * len(unwound) + offsets[i]) for i, (at, n) in enumerate(unwound))
        sections.append((b'.pdata', end, table + info, 0x40000040))
        pdata, end = (end, len(table)), end + 4096
    elif arm and places:
        # Each function of an ARM64 DLL has an entry, which programs' own unwinders look for: packed, and of one that keeps nothing
        # and needs no stack.
        starts = sorted(at for key, at in places.items() if not str(key).startswith('data ')) + [0x1000 + len(text)]
        table = b''.join(struct.pack('<II', at, 1 | (after - at) // 4 << 2) for at, after in zip(starts, starts[1:]) if after > at)
        sections.append((b'.pdata', end, table, 0x40000040))
        pdata, end = (end, len(table)), end + aligned(len(table), 4096)
    else:
        pdata = (0, 0)
    resources = version_resource(library)(end)
    sections.append((b'.rsrc', end, resources, 0x40000040))
    size = end + aligned(len(resources), 4096)
    directories = [(exports_at, exports_size), (0, 0), (end, len(resources)), pdata] + [(0, 0)] * 12
    head = b'MZ' + b'\0' * 58 + struct.pack('<I', 64) + b'PE\0\0'
    # A program of the system, such as cmd.exe, starts at its one function; a DLL runs nothing when it is loaded.
    program = library.name.endswith('.exe')
    entry = places[next(iter(library.exports.values())).key] if program else 0
    if place is not None:
        return finished(narrow.headers(library, place, aligned(len(text), 512), sections, directories, size, entry, program), sections)
    head += struct.pack('<HHIIIHH', 0xAA64 if arm else 0x8664, len(sections), 0, 0, 0, 240, 0x0022 if program else 0x2022)
    head += struct.pack('<HBBIIIII', 0x20B, 14, 0, aligned(len(text), 512), 0, 0, entry, 0x1000)
    # Windows' own DLLs say that they move: DYNAMIC_BASE, NX_COMPAT and HIGH_ENTROPY_VA.
    head += struct.pack('<QIIHHHHHHIIIIHHQQQQII', library.base, 4096, 512, 10, 0, 10, 0, 10, 0, 0, size, 1024, 0, subsystem(library.name), 0x160,
                        0x40000, 0x1000, 0x100000, 0x1000, 0, 16)
    head += b''.join(struct.pack('<II', *d) for d in directories)
    return finished(head, sections)


def subsystem(name):
    """What a program of the system is: one with windows 2, or one for the console 3."""
    return 2 if name in ('regsvr32.exe', 'rundll32.exe', 'regedit.exe', 'dxdiag.exe', 'explorer.exe') else 3


def narrowed(library, code):
    """The library as 32-bit programs see it: without what only x86-64 has, and with the names of theirs."""
    to = Library(library.name, library.base)
    to.data, to.lead = library.data, library.lead
    for name, row in list(library.exports.items()) + [(new, old if isinstance(old, Function) else library.exports[old]) for new, old in library.narrow_names.items()]:
        if name in library.narrow_without or (isinstance(row, Function) and row.guest and row.name not in code):
            continue
        to.exports[narrow.decorated(name)[0]] = row
    to.exports.update(library.narrow_passes)
    if library.name == 'ntdll.dll':
        # The runtime's own, and what x86 code alone needs.
        for name in code:
            if name not in to.exports and name not in library.linux and not name.endswith('@quick'):
                to.exports[name] = Function(name, 'narrow', 'void', [])
                to.exports[name].guest, to.exports[name].id = True, 0
    to.ordinals = {n: o for n, o in {**library.ordinals, **library.narrow_ordinals}.items() if n in to.exports}
    return to


def finished(head, sections):
    """An image from its headers, without the table of sections, and its sections."""
    raw, body = 1024, b''
    for name, rva, content, flags in sections:
        padded = content + b'\0' * (-len(content) % 512)
        head += struct.pack('<8sIIIIIIHHI', name, len(content), rva, len(padded), raw, 0, 0, 0, 0, flags)
        raw += len(padded)
        body += padded
    whole = head + b'\0' * (1024 - len(head)) + body
    # CheckSum, at 64 in the optional header, as CheckSumMappedFile works it out: programs know a DLL by it.
    total = sum(array.array('H', whole))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return whole[:152] + struct.pack('<I', total + len(whole)) + whole[156:]


# Code of the host.

GENERAL = [0x50, 0x10, 0x40, 0x48]  # r10, rdx, r8, r9
LOADS = {'b': 'ldrb w', 'h': 'ldrh w', 'w': 'ldr w', 's': 'ldrsw x', 'x': 'ldr x', 'f': 'ldr w', 'd': 'ldr x'}


def thunk(kinds):
    """The assembly that all functions of one signature share. x19 is the thread and x21 the function."""
    host = kinds.startswith('H')
    arguments, result = kinds[host:].split('_')
    lines = ['_mast_thunk_%s:' % kinds]
    many = len(arguments) - 4
    if many > 0:
        lines.append('    stack_arguments %d' % (8 * many))
    if host:
        # The C library's own convention: real numbers in the vector registers.
        general = real = 0
        for i, kind in enumerate(arguments):
            if kind in 'fd':
                lines.append('    ldr %s%d, [x19, #%d]' % ('s' if kind == 'f' else 'd', real, 0x100 + 16 * i))
                real += 1
            else:
                lines.append('    %s%d, [x19, #%d]' % (LOADS[kind], general, GENERAL[i]))
                general += 1
    else:
        beyond = len(arguments) - 7
        if beyond > 0:
            lines.append('    sub sp, sp, #%d' % aligned(8 * beyond, 16))
        for i, kind in reversed(list(enumerate(arguments))):
            place = ('x19', 0x100 + 16 * i if kind in 'fd' else GENERAL[i]) if i < 4 else ('x20', 8 * (i - 4))
            lines.append('    %s%d, [%s, #%d]' % (LOADS[kind], i + 1 if i < 7 else 9, *place))
            if i >= 7:
                lines.append('    str x9, [sp, #%d]' % (8 * (i - 7)))
        lines.append('    mov x0, x19')
    lines.append('    bl _mast_call_host' if host else '    blr x21')
    if not host and beyond > 0:
        lines.append('    add sp, sp, #%d' % aligned(8 * beyond, 16))
    if result in 'fd':
        if host:
            # It says in `errno` what went wrong, which the Mac's library doesn't.
            lines += ['    mov w2, #%d' % sum(k in 'fd' for k in arguments), '    b _mast_real_result_' + result]
            return '\n'.join(lines) + '\n'
        else:
            lines += ['    stp x0, xzr, [x19, #256]']
        # What rax holds after such a function has no meaning, but a fault needs it as it was.
    elif result in 'ws':
        lines += ['    mov w0, w0', '    str x0, [x19]']
    elif result in 'bh':
        lines += ['    and x0, x0, #0x%x' % (0xFF if result == 'b' else 0xFFFF), '    str x0, [x19]']
    else:
        lines.append('    str x0, [x19]')
    lines.append('    b _mast_returned')
    return '\n'.join(lines) + '\n'


def real(f):
    return not f.guest


# What Q_ALLOCATE and the numbers after it in runtime/src/heap.rt are.
HEAP = {'rtl_RtlAllocateHeap': 4, 'rtl_RtlFreeHeap': 5, 'rtl_RtlReAllocateHeap': 6, 'rtl_RtlSizeHeap': 7,
        'crt_malloc': 8, 'crt_free': 9, 'crt_calloc': 10, 'crt_realloc': 11,
        # And in runtime/src/k_base.rt.
        'k_base_VirtualAlloc': 12, 'k_base_VirtualFree': 13, 'k_base_VirtualProtect': 14, 'k_base_VirtualQuery': 15,
        # And of `heap` in runtime/src/dispatch.rt, which need no lock at all.
        'k_base_Sleep': 20, 'k_base_GetCurrentProcessorNumber': 21}


def assembly(functions):
    out = [HOLDER + '\n#include "host/state.h"\n#include "host/thunk.h"\n\n.text\n.p2align 2\n']
    used = sorted({f.kinds for f in functions if real(f) and f.status != 'stub' and not f.only32})
    out += [thunk(k) for k in used]
    # For each export its thunk, its function, its name, and what a missing one returns.
    out.append('\n.section __DATA,__const\n.p2align 3\n.globl _mast_exports\n_mast_exports:\n    .quad 0, 0, 0, 0\n')
    for f in functions:
        if f.guest or f.only32:
            out.append('    .quad 0, 0, Ln%d, 0\n' % f.id)
        elif f.status == 'stub':
            result, error = f.fail
            out.append('    .quad _mast_thunk_missing, 0x%X, Ln%d, 0x%X\n' % (result, f.id, 1 << 63 if error is None else error))
        else:
            # Which of those go without the runtime's lock, see `Lfree` in host/dispatch.s: the Mac's functions of one or two
            # real numbers, double or single, SwitchToThread, and those of the heaps and of memory, see HEAP. No error of a missing
            # function looks like it.
            free = 1 if f.kinds in ('Hd_d', 'Hdd_d') else 2 if f.kinds in ('Hf_f', 'Hff_f') else 3 if f.name == 'SwitchToThread' else HEAP.get(f.key, 0)
            out.append('    .quad _mast_thunk_%s, _%s, Ln%d, 0x%X\n' % (f.kinds, f.host or 'mast_' + f.key, f.id, free and 1 << 62 | free))
    # Of an ARM64 program, see shape_arm.
    out.append('.globl _mast_arm_shapes\n_mast_arm_shapes:\n    .quad 0\n')
    out += ['    .quad 0x%X\n' % (0 if f.guest or f.only32 else shape_arm(f)) for f in functions]
    out.append('.globl _mast_export_limit\n_mast_export_limit:\n    .quad %d\n' % (len(functions) + 1))
    services = {f.service: f for f in functions if f.service is not None}
    limit = max(services) + 1
    out.append('.globl _mast_services\n_mast_services:\n')
    out += ['    .short %d\n' % (services[i].id if i in services else 0) for i in range(limit)]
    out.append('.globl _mast_service_limit\n.p2align 3\n_mast_service_limit:\n    .quad %d\n' % limit)
    out.append('.cstring\n' + ''.join('Ln%d: .asciz "%s"\n' % (f.id, f.name) for f in functions))
    return ''.join(out)


def wrappers(functions, owned):
    """A function for each export that gives back its scratch space and turns a fault into an exception."""
    out = [HOLDER + '\n//! The doors of the API: a thunk of `host/` calls each of these with the thread and the arguments.\n\n'
           'use crate::dispatch::finish;\nuse crate::effects::Place;\nuse crate::mac::Mac;\nuse crate::own::SCRATCH;\n\n']
    exports = []
    for f in functions:
        if f.guest or f.host or f.status == 'stub' or f.only32:
            continue
        names = ['a%d' % i for i in range(len(f.arguments))]
        out.append('pub fn %s(t: u64%s) -> u64 { let s = Mac { thread: t }; let m = s.t(SCRATCH); let r = crate::%s::%s(&s%s); finish(&s, m, r) }\n' % (
            f.key, ''.join(', %s: u64' % n for n in names), f.module, f.name, ''.join(', ' + n for n in names)))
        exports.append('mast_%s runtime::api::%s %s>i\n' % (f.key, f.key, 'i' * (1 + len(names))))
    for name in owned:
        out.append('pub fn own_%s(t: u64, at: u64) -> u64 { let s = Mac { thread: t }; let m = s.t(SCRATCH); let r = crate::%s::%s(&s, at); finish(&s, m, r) }\n' % (name, owned[name], name))
        exports.append('mast_own_%s runtime::api::own_%s ii>i\n' % (name, name))
    return ''.join(out), ''.join(exports)


def sets():
    rows = []
    for line in open(os.path.join(TABLES, 'sets')):
        words = line.split('#')[0].split()
        if words:
            rows.append((words[0], words[1]))
    rows.sort(key=lambda r: (-len(r[0]), r[0]))
    body = ''.join('    (b"%s", b"%s"),\n' % r for r in rows)
    return HOLDER + '\n//! Which DLL has the functions of an API set. The longest name that fits counts.\n\npub static SETS: [(&[u8], &[u8]); %d] = [\n%s];\n' % (len(rows), body)


C_TYPES = {'u8': 'unsigned char', 'u16': 'unsigned short', 'u32': 'unsigned int', 'i32': 'int', 'u64': 'unsigned long long', 'i64': 'long long', 'i16': 'short',
           'ptr': 'void *', 'handle': 'HANDLE', 'str': 'const char *', 'wstr': 'const unsigned short *', 'bool': 'int',
           'status': 'int', 'f32': 'float', 'f64': 'double', 'void': 'void'}


def header(libraries):
    """Prototypes for the conformance tests, from the same table as the thunks."""
    out, done = [HOLDER + '#pragma once\n'], set()
    for library in libraries.values():
        for name, row in library.exports.items():
            f = row
            while isinstance(f, str):
                where, other = f.rsplit('.', 1)
                f = libraries[where + '.dll'].exports[other] if where + '.dll' in libraries else None
            if f is None:
                continue        # a bridge's
            # C++'s decorated names, such as `?terminate@@YAXXZ`, can't be declared in C.
            # Clang has _lrotl and _lrotr built in, with `unsigned long`, which the table has no type for.
            if name in done or f.guest or name in ('_lrotl', '_lrotr') or not re.match(r'^[A-Za-z_]\w*$', name):
                continue
            done.add(name)
            # A function with a list of arguments of any length isn't in the table, so all are plain.
            out.append('__declspec(dllimport) %s %s(%s);\n' % (C_TYPES[f.result], name, ', '.join(C_TYPES[a] for a in f.arguments) or 'void'))
    return ''.join(out)


# What a program with a Linux half has in the place of others, see `linux_view` in runtime/src/path.rt. No program can say a name that begins so.
LINUX = 'resources/system/.mast.linux'


def write(path, content):
    """Leaves a file alone that has this already, so that what depends on it isn't made again."""
    content = content if isinstance(content, bytes) else content.encode()
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if not os.path.exists(path) or open(path, 'rb').read() != content:
        open(path, 'wb').write(content)


def agree(functions):
    """Stops if a row and its function in Rattle don't have the same arguments."""
    for module in sorted({f.module for f in functions if not (f.guest or f.host or f.status == 'stub' or f.only32)}):
        text = open(os.path.join(ROOT, 'runtime/src', module + '.rt')).read()
        there = {m.group(1): m.group(2).count(': u64') for m in re.finditer(r'^pub fn (\w+)<S: Sys>\(_?s: &S([^{;]*?)\)\s*-> Answer', text, re.M)}
        for f in functions:
            if f.module == module and not (f.guest or f.host or f.status == 'stub' or f.only32) and there.get(f.name) != len(f.arguments):
                sys.exit('%s::%s has %s arguments, and its row has %d' % (module, f.name, there.get(f.name), len(f.arguments)))


def owned_functions():
    # The functions that 32-bit programs have of their own, and the module of each.
    owned = {}
    for module in ('narrow_own', 'narrow_cxx'):
        path = os.path.join(ROOT, 'runtime/src', module + '.rt')
        owned.update((name, module) for name in re.findall(r'^pub fn (\w+)<S: Sys>\(s: &S, _?at: u64\) -> Answer', open(path).read(), re.M))
    return dict(sorted(owned.items()))


def sources(functions, owned, messages):
    """The runtime's sources that are made from the table. They are in the repository, so a build changes nothing there."""
    api, exports = wrappers(functions, owned)
    made = {'runtime/src/api.rt': api, 'runtime/src/sets.rt': sets(), 'runtime/exports': open(os.path.join(ROOT, 'runtime/doors')).read() + exports,
            'runtime/src/narrow_tables.rt': HOLDER + '\n//! What messages carry, for 32-bit programs, from signatures/messages.\n\n' + messages}
    old = [n for n, text in made.items() if open(os.path.join(ROOT, n)).read() != text]
    for name in old:
        write(os.path.join(ROOT, name), made[name])
    return old


def generated():
    libraries, functions = read()
    agree(functions)
    owned = owned_functions()
    thin = narrow.Narrow()
    thin.read()
    thin.functions(libraries, functions, owned, Function)
    old = sources(functions, owned, thin.messages())
    print('made again, and to be committed: ' + ', '.join(old) if old else 'as the table says')


def build(clang):
    libraries, functions = read()
    agree(functions)
    code = guest_code(clang)
    owned = owned_functions()
    thin = narrow.Narrow()
    thin.read()
    thin.functions(libraries, functions, owned, Function)
    messages = thin.messages()
    code32 = guest_code(clang, 'guest32', 'i686')
    code32.update(thin.code)
    for library in libraries.values():
        for name, row in library.narrow_passes.items():
            where, other = row.split('.', 1)
            there = narrowed(libraries[where + '.dll'], code32)
            if other not in there.exports and other not in there.data:
                sys.exit('%s: no %s for %s' % (library.name, row, name))
    for place, library in enumerate(libraries.values()):
        write(os.path.join(BUILD, 'resources/system/Windows/SysWOW64', library.name), image(library, code32, place, thin, libraries=libraries))
        if library.linux:
            write(os.path.join(BUILD, LINUX, 'SysWOW64', library.name), image(with_linux(library), code32, place, thin, libraries=libraries))
    # An ARM64 program's System32 has these in the place of the others, see runtime/src/path.rt.
    code_arm = guest_code(clang, 'guest-arm', 'aarch64')
    for library in libraries.values():
        if not library.name.endswith('.exe') and not library.only32:
            write(os.path.join(BUILD, 'resources/system/Windows/SysArm64', library.name), image(library, code_arm, arm=True, libraries=libraries))
    # Its files are the Mac's fonts, see runtime/src/file.rt.
    os.makedirs(os.path.join(BUILD, 'resources/system/Windows/Fonts'), exist_ok=True)
    for library in libraries.values():
        if library.only32:
            continue
        # explorer.exe is the one that is beside System32.
        folder = 'resources/system/Windows' if library.name == 'explorer.exe' else 'resources/system/Windows/System32'
        write(os.path.join(BUILD, folder, library.name), image(library, code, libraries=libraries))
        if library.linux:
            write(os.path.join(BUILD, LINUX, 'System32', library.name), image(with_linux(library), code, libraries=libraries))
        names = ''.join('%s%s\n' % (n, ' DATA' if n in library.data else '') for n in list(library.exports) + list(library.data))
        write(os.path.join(BUILD, 'imports', library.name.rsplit('.', 1)[0] + '.def'), 'LIBRARY "%s"\nEXPORTS\n%s' % (library.name, names))
    write(os.path.join(BUILD, 'thunks.s'), assembly(functions) + thin.assembly(functions, owned))
    sources(functions, owned, messages)
    write(os.path.join(BUILD, 'prototypes.h'), header(libraries))
    write(os.path.join(BUILD, 'calls.h'), setters(clang))
    write(os.path.join(BUILD, 'quick.h'), beginnings(code))
    rows = []
    for library in libraries.values():
        for name, row in sorted(library.exports.items()):
            if isinstance(row, str):
                rows.append({'dll': library.name, 'name': name, 'forward': row})
            else:
                rows.append({'dll': library.name, 'name': name, 'id': row.id, 'status': row.status, 'page': row.doc,
                             'signature': None if row.guest else '%s(%s)' % (row.result, ','.join(row.arguments))})
        rows += [{'dll': library.name, 'name': name, 'data': size} for name, size in library.data.items()]
    # What `mast check` reads: each export with the status of the function that it leads to.
    def status(library, name, depth=0):
        row = library.exports.get(name)
        if isinstance(row, str) and depth < 8:
            dll, target = row.split('.', 1)
            other = libraries.get(dll.lower() + '.dll')
            return status(other, target, depth + 1) if other else 'implemented' if dll.lower() + '.dll' in bridged() else None
        return row.status if isinstance(row, Function) else None
    def by_name(library):
        names = {name: status(library, name) for name in library.exports}
        # As in image: a service without a signature for this processor has a stub under both names.
        if library.name == 'ntdll.dll':
            for name in SERVICES:
                if name not in library.exports:
                    names[name] = names['Zw' + name[2:]] = 'stub'
        return names
    lines = []
    for library in libraries.values():
        if library.only32:
            # Under the name that says so alone. What it passes on has the status of what is there.
            to = narrowed(library, code32)
            for name, row in to.exports.items():
                where, other = row.split('.', 1) if isinstance(row, str) else (None, None)
                there = narrowed(libraries[where + '.dll'], code32).exports.get(other) if where else row
                found = there.status if isinstance(there, Function) else status(libraries[where + '.dll'], other) if there else None
                lines.append('x86/%s\t%s\t%s\n' % (library.name.lower(), name, found or 'implemented'))
            lines += ['x86/%s\t%s\timplemented\n' % (library.name.lower(), name) for name in library.data]
            continue
        exports = by_name(library)
        for name, found in exports.items():
            if found:
                lines.append('%s\t%s\t%s\n' % (library.name.lower(), name, found))
        lines += ['%s\t%s\timplemented\n' % (library.name.lower(), name) for name in library.data]
        lines += ['%s\t#%d\t%s\n' % (library.name.lower(), number, status(library, name)) for name, number in library.ordinals.items()]
        # What differs for 32-bit programs, under `x86/`. A dash is an export that they lack.
        thinner, name = by_name(narrowed(library, code32)), 'x86/' + library.name.lower()
        for export, found in thinner.items():
            if export not in exports or (library.name == 'ntdll.dll' and found != exports[export]):
                lines.append('%s\t%s\t%s\n' % (name, export, found or 'implemented'))
        lines += ['%s\t%s\t-\n' % (name, export) for export in exports if export not in thinner]
    write(os.path.join(BUILD, 'resources/signatures.db'), ''.join(sorted(lines, key=lambda l: l.encode())))
    write(os.path.join(BUILD, 'signatures.json'), '[\n' + ',\n'.join(json.dumps(r) for r in rows) + '\n]\n')
    print('%d functions, %s' % (len(functions), ', '.join('%s %d' % (l.name, len(l.exports)) for l in libraries.values())))


def provenance():
    """A row for each function: where its behaviour is from, what tests it, and the review and scan that wait."""
    _, functions = read()
    dlls = {}
    for library in read()[0].values():
        for name, row in with_linux(library).exports.items():
            if not isinstance(row, str):
                dlls.setdefault(row.id, []).append(library.name)
    fields = {}
    report = os.path.join(BUILD, 'tests/conformance/report.txt')
    if os.path.exists(report):
        for line in open(report).read().splitlines()[1:]:
            parts = line.split('\t')
            if len(parts) >= 3 and parts[2].isdigit():
                fields[parts[0]] = int(parts[2])
    else:
        # A new checkout has no report. What the pages say of the tests stays.
        for page in glob.glob(os.path.join(ROOT, 'docs/provenance/*.md')):
            for name, count in re.findall(r'^\| `([^`]+)` \|.* \| (\d+) fields \| [^|]* \| [^|]* \|$', open(page).read(), re.M):
                fields[name] = int(count)
    # A page for each first letter, as GitHub shows no file of all of them.
    pages = {}
    for f in sorted(functions, key=lambda f: f.name.lower()):
        source = '[Microsoft Learn](%s)' % f.doc if f.doc else ('guest code, see `signatures/guest.s`' if f.guest else 'no page of its own')
        tested = '%d fields' % fields[f.name] if fields.get(f.name) else '–'
        where = 'the Mac\'s C library' if f.host else ('x86 code' if f.guest else '`runtime/src/%s.rt`' % f.module)
        row = '| `%s` | %s | %s | %s | %s | %s | Waits | Waits |' % (f.name, ', '.join(dlls.get(f.id, [])), f.status, where, source, tested)
        pages.setdefault(f.name[0].upper() if f.name[0].isalpha() else 'Other', []).append((f, row))
    if 'Other' in pages:
        pages['Other'] = pages.pop('Other')
    folder = os.path.join(ROOT, 'docs/provenance')
    os.makedirs(folder, exist_ok=True)
    for old in glob.glob(os.path.join(folder, '*.md')):
        os.remove(old)
    names = list(pages)
    links = ' · '.join('[%s](%s.md)' % (n, n.lower()) for n in names)
    listed = []
    for name, rows in pages.items():
        counts = [sum(1 for f, _ in rows if f.status == status) for status in STATUSES]
        listed.append('| [**%s**](docs/provenance/%s.md) | %s |' % (name, name.lower(), ' | '.join('{:,}'.format(n) for n in [
            len(rows)] + counts + [sum(1 for f, _ in rows if fields.get(f.name))])))
        write(os.path.join(folder, name.lower() + '.md'),
              '<sub>[Mast](../../README.md) / [Docs](../../README.md#docs) / [Provenance](../../PROVENANCE.md) / %s</sub>\n\n# Provenance: %s\n\n'
              '%s\n\nMade by `tools/signatures.py provenance`. [PROVENANCE.md](../../PROVENANCE.md) says what the columns mean.\n\n'
              '| Function | DLLs | Status | Code | Written from | Conformance tests | Review | Scan |\n'
              '| --- | --- | --- | --- | --- | --- | --- | --- |\n%s\n' % (name, name, links, '\n'.join(row for _, row in rows)))
    total = [len(functions)] + [sum(1 for f in functions if f.status == status) for status in STATUSES] + [sum(1 for f in functions if fields.get(f.name))]
    path = os.path.join(ROOT, 'PROVENANCE.md')
    head, rest = open(path).read().split('<!-- rows -->')
    write(path, head + '<!-- rows -->\n\n| Functions | All | Conformant | Implemented | Partial | Stub | With conformance tests |\n'
          '| --- | --: | --: | --: | --: | --: | --: |\n' + '\n'.join(listed) + '\n| **All** | %s |\n\n<!-- rows end -->' % ' | '.join('**{:,}**'.format(n) for n in total)
          + rest.split('<!-- rows end -->')[1])
    print('%d rows, %d with tests' % (total[0], total[-1]))


def main():
    if len(sys.argv) == 3 and sys.argv[1] == 'build':
        build(sys.argv[2])
    elif sys.argv[1:] == ['sources']:
        generated()
    elif sys.argv[1:] == ['provenance']:
        provenance()
    elif sys.argv[1:] == ['links']:
        print('\n'.join(sorted({f.doc for f in read()[1] if f.doc})))
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
