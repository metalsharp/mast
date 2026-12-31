# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""narrow.py: what 32-bit programs need of the signature table, for signatures.py. docs/specification.md, section 8, has the design, and
signatures/README.md the formats of `structures`, `narrow` and `messages`.

`host/narrow.h` and `runtime/src/narrow.rt` have the same numbers as KINDS."""

import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLES = os.path.join(ROOT, 'signatures')

# A kind's number, its size and alignment in 32-bit and 64-bit programs, and how many slots of the stack it takes.
KINDS = {'void': (0, 0, 0, 0), 'u8': (1, 1, 1, 1), 'u16': (2, 2, 2, 1), 'u32': (3, 4, 4, 1), 'i32': (4, 4, 4, 1), 'u64': (5, 8, 8, 2),
         'f32': (6, 4, 4, 1), 'f64': (7, 8, 8, 2), 'ptr': (8, 4, 8, 1), 'handle': (9, 4, 8, 1), 'size': (10, 4, 8, 1), 'long': (11, 4, 8, 1),
         'i16': (12, 2, 2, 1), 'self': (13, 4, 4, 1), 'selfsize': (14, 4, 8, 1), 'two': (15, 8, 8, 2), 'i64': (5, 8, 8, 2),
         'wparam': (24, 4, 8, 1), 'lparam': (25, 4, 8, 1), 'lresult': (26, 4, 8, 1)}
KINDS.update({'bool': KINDS['u32'], 'status': KINDS['u32'], 'str': KINDS['ptr'], 'wstr': KINDS['ptr']})
IN, OUT, IO, BYTES, NESTED, POINTER, UNION, BY = 16, 17, 18, 19, 20, 21, 22, 23
SIZE_OF = 27
# A text that a function of the program's gets: one above 4 GB is copied for it, of bytes or of units of 16 bits.
TEXTS = {'str': (28, 0, 0), 'wstr': (29, 0, 0)}
CALLBACK = 0x40
# How a field that is one of several is chosen: its selector has a value, or bits, or no other fits. FIRST begins a choice.
EQUALS, BITS, ELSE, FIRST = 0, 1 << 16, 2 << 16, 1 << 24
# Flags of a function.
CDECL, OWN, SHARED, HOST, EAX, THIS = 1, 2, 4, 8, 16, 32
C_LIBRARIES = re.compile(r'^(msvcrt|msvcrt[24]0|msvcirt|crtdll|msvcr\d+|ucrtbase|vcruntime\d*(_1)?|msvcp.*|concrt.*|vccorlib.*)\.dll$')


class Structure:
    def __init__(self, name, number):
        self.name, self.number, self.fields = name, number, []
        self.sizes, self.places, self.unit = [0, 0], [[], []], [1, 1]
        self.pack = [16, 16]
        self.versioned, self.open = False, False


class Field:
    """`choice` is None, or the selector's name, a list of values or a mask, and whether the choice begins here."""
    def __init__(self, name, kind, count, other=None, by=None, function=None, choice=None):
        self.name, self.kind, self.count, self.other, self.by, self.function, self.choice = name, kind, count, other, by, function, choice


def lines(name):
    """The lines of a table, without comments, with those that end in a backslash joined."""
    path = os.path.join(TABLES, name)
    if not os.path.exists(path):
        return
    kept, first = '', 0
    for number, line in enumerate(open(path), 1):
        line = line.split('#')[0].rstrip() if not line.lstrip().startswith('#') else ''
        first = first if kept else number
        if line.endswith('\\'):
            kept += line[:-1] + ' '
            continue
        line, kept = kept + line, ''
        if line.split():
            yield first, line


class Narrow:
    def __init__(self):
        self.structures, self.order, self.callbacks = {}, [], []
        self.problems = []
        self.methods = {}
        self.special = {}
        # Code of exports that is made here, by name, as guest32.s has it for others.
        self.code = {}

    def stop(self, file, number, why):
        sys.exit('signatures/%s:%d: %s' % (file, number, why))

    # Structures.

    def add(self, name):
        s = Structure(name, len(self.order) + 1)
        self.structures[name] = s
        self.order.append(s)
        return s

    def simple(self, kind):
        """The structure that has one field of a kind, for a pointer to a handle and the like."""
        name = '=' + kind
        if name not in self.structures:
            self.add(name).fields.append(Field('value', kind, 1))
            self.layout(self.structures[name], [])
        return name

    def read(self):
        waiting = []
        for number, line in lines('structures'):
            name, rest = (line.split(None, 1) + [''])[:2]
            if name in self.structures:
                self.stop('structures', number, name + ' is there twice')
            waiting.append((number, self.add(name), rest))
        for number, s, rest in waiting:
            for word in split(rest):
                m = re.match(r'pack(32|64)?=(\d+)$', word)
                if m:
                    for i, w in enumerate(('32', '64')):
                        if m.group(1) in (None, w):
                            s.pack[i] = int(m.group(2))
                    continue
                if ':' not in word:
                    self.stop('structures', number, 'no kind in ' + word)
                field, kind = word.split(':', 1)
                if kind.startswith('union:') and ('@' in kind or '|' in kind):
                    for i, part in enumerate(kind[6:].split('|')):
                        part, _, test = part.partition('@')
                        f = self.field('structures', number, s, field, part)
                        m = re.match(r'(.+?)(=|&)([-\w,]+)$', test)
                        if test and not m:
                            self.stop('structures', number, 'no choice in ' + test)
                        values = [int(v, 0) for v in m.group(3).split(',')] if m else []
                        f.choice = (m.group(1) if m else None, 'else' if not m else 'equals' if m.group(2) == '=' else 'bits', values, i == 0)
                        s.fields.append(f)
                    continue
                s.fields.append(self.field('structures', number, s, field, kind))
        for s in self.order:
            self.layout(s, [])

    def field(self, file, number, s, name, kind):
        choice = None
        m = re.match(r'(.*)@(\w+)=(-?\w+)$', kind)
        if m:
            kind = m.group(1)
            before = s.fields[-1].choice if s.fields else None
            choice = (m.group(2), 'equals', [int(m.group(3), 0)], not before or before[0] != m.group(2))
        if kind.startswith('cb:'):
            return Field(name, 'ptr', 1, function=self.callback(file, number, kind[3:]), choice=choice)
        if kind == 'self' or kind == 'self:size':
            s.versioned = True
            return Field(name, 'self' if kind == 'self' else 'selfsize', 1, choice=choice)
        if kind.startswith('ptr>'):
            other, _, by = kind[4:].partition('*')
            if other in KINDS:
                other = self.simple(other)
            if other not in self.structures:
                self.stop(file, number, 'no structure ' + other)
            return Field(name, 'pointer', 1, other=other, by=by or None, choice=choice)
        if kind.startswith('union:'):
            names = kind[6:].split('|')
            for n in names:
                if n not in self.structures:
                    self.stop(file, number, 'no structure ' + n)
            return Field(name, 'union', 1, other=names, choice=choice)
        kind, _, count = kind.partition('*')
        by = None
        if count and not count[0].isdigit():
            by, count, s.open = count, '1', True
        count = int(count, 0) if count else 1
        if kind == 'bytes' or kind in KINDS:
            return Field(name, kind, count, by=by, choice=choice)
        if kind not in self.structures:
            self.stop(file, number, 'no kind ' + kind)
        return Field(name, 'nested', count, other=kind, by=by, choice=choice)

    def layout(self, s, inside):
        if s.sizes[1] or not s.fields:
            return
        if s.name in inside:
            sys.exit('structure %s holds itself' % s.name)
        for w in (0, 1):
            at, unit, choosing = 0, 1, None
            for f in s.fields:
                if f.kind in ('nested', 'union'):
                    others = [self.structures[n] for n in ([f.other] if f.kind == 'nested' else f.other)]
                    for o in others:
                        self.layout(o, inside + [s.name])
                    size, align = max(o.sizes[w] for o in others), max(o.unit[w] for o in others)
                    if f.kind == 'union':
                        size = -(-size // align) * align
                elif f.kind == 'pointer':
                    size = align = 8 if w else 4
                elif f.kind == 'bytes':
                    size = align = 1
                else:
                    size = align = KINDS[f.kind][1 + w]
                align = min(align, s.pack[w])
                # Fields that one selector chooses between share their place.
                if f.choice and not f.choice[3]:
                    at = choosing[0]
                elif f.choice:
                    # A choice lies where the strictest of its kinds may.
                    widest = align
                    for g in s.fields[s.fields.index(f) + 1:]:
                        if not g.choice or g.choice[3]:
                            break
                        widest = max(widest, min(self.unit(g, w), s.pack[w]))
                    at = -(-at // widest) * widest
                    choosing = [at, at]
                at = -(-at // align) * align
                s.places[w].append(at)
                at += size * f.count
                unit = max(unit, align)
                if f.choice:
                    choosing[1] = max(choosing[1], at)
                    at = choosing[1]
                else:
                    choosing = None
            s.sizes[w], s.unit[w] = -(-at // unit) * unit, unit

    def unit(self, f, w):
        if f.kind in ('nested', 'union'):
            others = [self.structures[n] for n in ([f.other] if f.kind == 'nested' else f.other)]
            for o in others:
                self.layout(o, [])
            return max(o.unit[w] for o in others)
        return {'pointer': 4 + 4 * w, 'bytes': 1}.get(f.kind) or KINDS[f.kind][1 + w]

    # Functions.

    def argument(self, file, number, kind):
        """A kind of an argument: its number, how its count is found, and its structure."""
        m = re.match(r'(in|out|io|by):([\w=]+)(?:\*(.+))?$', kind)
        if not m:
            if kind.startswith('sizeof:'):
                if kind[7:] not in self.structures:
                    self.stop(file, number, 'no structure ' + kind[7:])
                return (SIZE_OF, 0, self.structures[kind[7:]].number)
            if kind.startswith('cb:'):
                return (KINDS['ptr'][0] | CALLBACK, 0, self.callback(file, number, kind[3:]))
            if kind not in KINDS:
                self.stop(file, number, 'no kind ' + kind)
            return (KINDS[kind][0], 0, 0)
        way, name, count = m.groups()
        if name in KINDS:
            name = self.simple(name)
        if name not in self.structures:
            self.stop(file, number, 'no structure ' + name)
        # Its count: 0 for one, N + 1 for argument N, 0x40 + N for what argument N points to, 0x80 + N for N itself.
        how = 0
        if count:
            how = 1 if count == 'wp' else 0x80 | int(count[1:]) if count[0] == '=' else 0x40 | int(count[1:]) if count[0] == '@' else 1 + int(count)
        s = self.structures[name]
        number = {'in': IN, 'out': IO if s.versioned else OUT, 'io': IO, 'by': BY}[way]
        return (number, how, s.number)

    def signature(self, file, number, text):
        m = re.match(r'([\w:=*]+)\((.*)\)$', text.replace(' ', ''))
        if not m:
            self.stop(file, number, 'no signature in ' + text)
        return m.group(1), [a for a in split(m.group(2), ',') if a]

    def callback(self, file, number, text):
        result, arguments = self.signature(file, number, text)
        entry = (self.argument(file, number, result), tuple(TEXTS.get(a) or self.argument(file, number, a) for a in arguments))
        if entry not in self.callbacks:
            self.callbacks.append(entry)
        return self.callbacks.index(entry) + 1

    def slots(self, kinds):
        total = 0
        for kind, _, other in kinds:
            if kind == BY:
                total += -(-self.order[other - 1].sizes[0] // 4)
            else:
                total += {5: 2, 7: 2, 15: 2}.get(kind, 1)
        return total

    def functions(self, libraries, functions, owned, made):
        """Reads `narrow`, and gives each function its description."""
        for f in functions:
            f.narrow, f.narrow_flags, f.narrow_out = None, 0, False
        for library in libraries.values():
            library.narrow_names, library.narrow_without, library.narrow_ordinals, library.narrow_passes = {}, set(), {}, {}
        library, alike = None, []
        for number, line in list(lines('narrow')) + list(lines('narrow-com')) + list(lines('narrow-crt')) + list(lines('narrow-old')):
            words = line.split(None, 2)
            if words[0] == 'method':
                # What the runtime calls in the program, for `call_as`, by a name that narrow_tables.rt has as CALL_NAME.
                if words[1] in self.methods:
                    self.stop('narrow', number, words[1] + ' is there twice')
                self.methods[words[1]] = self.callback('narrow', number, line.split(None, 2)[2])
                continue
            if words[0] == 'dll':
                if words[1] not in libraries:
                    self.stop('narrow', number, 'no DLL ' + words[1])
                library = libraries[words[1]]
                if words[2:] == ['cdecl']:
                    for row in library.exports.values():
                        if not isinstance(row, str):
                            row.narrow_flags |= CDECL
                continue
            if words[0] == 'size':
                # Functions whose whole-word integers were looked at and are of the pointer's size.
                for name in line.split()[1:]:
                    if name not in library.exports:
                        self.stop('narrow', number, 'no function ' + name)
                continue
            if words[0] in ('stdcall', 'eax'):
                # Of a C runtime, those that take their arguments away themselves, and those that get something in EAX.
                for name in line.split()[1:]:
                    self.special[name] = words[0]
                continue
            if words[0] == 'cdecl':
                for name in line.split()[1:]:
                    row = library.exports.get(name) or library.linux.get(name)
                    if row is None or isinstance(row, str):
                        self.stop('narrow', number, 'no function ' + name)
                    row.narrow_flags |= CDECL
                continue
            if words[0] == 'only64':
                library.narrow_without.update(line.split()[1:])
                continue
            if words[0] == 'ordinal32':
                library.narrow_ordinals[words[1]] = int(words[2])
                continue
            if words[0] == 'pass32':
                # Forwards to 32-bit exports of another DLL, functions and data, by the same name or NAME=OTHER.
                if words[1] not in libraries:
                    self.stop('narrow', number, 'no DLL ' + words[1])
                for name in line.split()[2:]:
                    name, _, other = name.partition('=')
                    library.narrow_passes[name] = words[1][:-4] + '.' + (other or name)
                continue
            if words[0] == 'same32':
                # The 32-bit names of another DLL: all, those named, or all `without` those named.
                if words[1] not in libraries:
                    self.stop('narrow', number, 'no DLL ' + words[1])
                alike.append((number, library, libraries[words[1]], line.split()[2:]))
                continue
            if words[0] == 'export32':
                m = re.match(r'export32\s+(\S+)\s*=\s*(\S+)\s*(.*)$', line)
                if not m or m.group(2) not in library.exports and m.group(2) not in library.narrow_names and m.group(2) not in ('own', 'guest', 'x87', 'sse2'):
                    self.stop('narrow', number, 'no function for ' + line)
                if m.group(2) in ('guest', 'x87', 'sse2') and m.group(2) not in library.exports:
                    # Code of guest32.s, or code that calls a function with numbers from registers.
                    f = made(m.group(1), 'narrow', 'void', [])
                    f.guest, f.only32, f.id = True, True, 0
                    if m.group(2) != 'guest':
                        real = library.exports.get(m.group(3))
                        if real is None or isinstance(real, str) or set(real.arguments + [real.result]) != {'f64'}:
                            self.stop('narrow', number, 'no function of real numbers for ' + line)
                        self.code[f.name] = in_registers(0x80000000 | real.id, len(real.arguments), m.group(2) == 'sse2')
                    library.narrow_names[f.name] = f
                    continue
                if m.group(2) == 'own':
                    # One that 64-bit programs haven't.
                    f = made(m.group(1), 'narrow_own', 'u32', [])
                    f.status, f.only32, f.narrow, f.narrow_flags, f.narrow_out = 'partial', True, None, OWN, False
                    if m.group(3).endswith('cdecl'):
                        f.narrow_flags |= CDECL
                    if '(' in m.group(3):
                        result, arguments = self.signature('narrow', number, re.sub(r'\s*cdecl$', '', m.group(3)))
                        f.narrow = (self.argument('narrow', number, result), [self.argument('narrow', number, a) for a in arguments])
                    f.id = len(functions) + 1
                    functions.append(f)
                    library.narrow_names[f.name] = f
                else:
                    # Another name of a function, which may itself be one that 64-bit programs haven't.
                    library.narrow_names[m.group(1)] = m.group(2) if m.group(2) in library.exports else library.narrow_names[m.group(2)]
                continue
            row = library.exports.get(words[0])
            depth = 0
            while isinstance(row, str) and depth < 8:
                where, other = row.rsplit('.', 1)
                row, depth = libraries[where + '.dll'].exports[other], depth + 1
            if row is None or isinstance(row, str):
                self.stop('narrow', number, 'no function ' + words[0])
            rest = line.split(None, 1)[1].strip()
            if rest == 'cdecl':
                row.narrow_flags |= CDECL
            elif rest.startswith('='):
                what = rest[1:].split()
                row.narrow_flags |= {'own': OWN, 'shared': SHARED}[what[0]] | (CDECL if 'cdecl' in what else 0)
            else:
                if rest.endswith(' cdecl'):
                    row.narrow_flags |= CDECL
                    rest = rest[:-6]
                result, arguments = self.signature('narrow', number, rest)
                if len(arguments) != len(row.arguments):
                    self.stop('narrow', number, '%s has %d arguments' % (words[0], len(row.arguments)))
                row.narrow = (self.argument('narrow', number, result), [self.argument('narrow', number, a) for a in arguments])
        for number, library, source, names in alike:
            without = names[:1] == ['without']
            for name in names[1:] if without else names:
                if name not in source.narrow_names:
                    self.stop('narrow', number, '%s has no %s for 32-bit programs' % (source.name, name))
            for name, row in source.narrow_names.items():
                if not names or (name in names) != without:
                    library.narrow_names.setdefault(name, row)
        for library in libraries.values():
            if C_LIBRARIES.match(library.name):
                for row in library.exports.values():
                    if not isinstance(row, str):
                        row.narrow_flags |= CDECL
        for library in libraries.values():
            if not C_LIBRARIES.match(library.name):
                continue
            for name, row in library.exports.items():
                if not decorated(name)[1]:
                    continue
                depth = 0
                while isinstance(row, str) and depth < 8:
                    where, other = row.rsplit('.', 1)
                    row, depth = libraries[where + '.dll'].exports[other], depth + 1
                if not isinstance(row, str):
                    row.narrow_flags = row.narrow_flags & ~CDECL | THIS
        for f in functions:
            if self.special.get(f.name) == 'stdcall':
                f.narrow_flags &= ~CDECL
            elif self.special.get(f.name) == 'eax':
                f.narrow_flags |= EAX
            if f.narrow is None:
                plain = lambda t: (KINDS['size' if t == 'u64' else 'long' if t == 'i64' else t][0], 0, 0)
                f.narrow = (plain(f.result), [plain(a) for a in f.arguments])
                # A message, whose number says what the two after it are.
                given = list(f.arguments)
                for i in range(1, len(given) - 2):
                    if given[i:i + 3] == ['u32', 'u64', 'i64'] and given[i - 1] in ('handle', 'i32', 'u32') and 'handle' in given[:i]:
                        f.narrow[1][i + 1], f.narrow[1][i + 2] = (KINDS['wparam'][0], 0, 0), (KINDS['lparam'][0], 0, 0)
                        if f.result == 'i64':
                            f.narrow = ((KINDS['lresult'][0], 0, 0), f.narrow[1])
                        break
            if f.host and not f.narrow_flags & OWN:
                f.narrow_flags |= HOST
            if f.name in owned:
                f.narrow_flags |= OWN
            if f.narrow_flags & OWN and f.name not in owned:
                f.narrow_out = True

    def assembly(self, functions, owned):
        """Tables for runtime/src/narrow.rt: for each export its description and a function of its own; the structures; the
        callbacks."""
        out = ['\n.section __DATA,__const\n.p2align 3\n.globl _mast_narrow_exports\n_mast_narrow_exports:\n    .quad 0, 0\n']
        texts = {}

        def described(flags, result, arguments):
            words = [flags | len(arguments) << 8 | self.slots(arguments) << 16] + [k | how << 8 | other << 16 for k, how, other in [result] + list(arguments)]
            return texts.setdefault(tuple(words), len(texts))
        for f in functions:
            if [k for k, _, _ in f.narrow[1] if k == KINDS['wparam'][0]] and [k for k, _, _ in f.narrow[1] if k & 0x3F in (IN, OUT, IO, BY)]:
                sys.exit('signatures/narrow: %s has a message, and for one no structures are copied' % f.name)
            own = '_mast_own_' + f.name if f.narrow_flags & OWN and f.name in owned else '0'
            if f.guest or (f.status == 'stub' and not f.narrow_flags & OWN and False):
                out.append('    .quad 0, 0\n')
            else:
                out.append('    .quad Lk%d, %s\n' % (described(f.narrow_flags, *f.narrow), own))
        out.append('.globl _mast_narrow_callbacks\n_mast_narrow_callbacks:\n    .quad 0\n')
        out += ['    .quad Lk%d\n' % described(0, *c) for c in self.callbacks]
        out.append('.globl _mast_narrow_structures\n_mast_narrow_structures:\n    .quad 0\n')
        out += ['    .quad Ls%d\n' % s.number for s in self.order]
        out.append('.section __TEXT,__const\n.p2align 2\n')
        for words, n in texts.items():
            out.append('Lk%d: .long %s\n' % (n, ', '.join(map(str, words))))
        for s in self.order:
            rows = []
            for i, f in enumerate(s.fields):
                kind = {'bytes': BYTES, 'nested': NESTED, 'pointer': POINTER, 'union': UNION}.get(f.kind) or KINDS[f.kind][0]
                other, extra = 0, 0
                if f.function:
                    kind, other = kind | CALLBACK, f.function
                if f.kind in ('nested', 'pointer'):
                    other = self.structures[f.other].number
                if f.kind == 'union':
                    other = self.structures[f.other[0]].number
                if f.by:
                    extra = 1 + self.index(s, f.by)
                place = (s.places[0][i], s.places[1][i], kind, f.count, other, extra)
                if not f.choice:
                    rows.append(place + (0, 0))
                    continue
                by, test, values, first = f.choice
                chosen = {'equals': EQUALS, 'bits': BITS, 'else': ELSE}[test] | (1 + self.index(s, by) if by else 0)
                for j, value in enumerate(values or [0]):
                    rows.append(place + (chosen | (FIRST if first and j == 0 else 0), value & 0xFFFFFFFF))
            out.append('Ls%d: .long %d, %d, %d, %d\n' % (s.number, s.sizes[0], s.sizes[1], len(rows), (1 if s.versioned else 0) | (2 if s.open else 0)))
            out += ['    .long %s\n' % ', '.join(map(str, r)) for r in rows]
        return ''.join(out)

    def index(self, s, name):
        row = 0
        for f in s.fields:
            if f.name == name:
                return row
            row += max(1, len(f.choice[2])) if f.choice else 1
        sys.exit('structure %s has no field %s' % (s.name, name))

    def messages(self):
        """`messages` as a table of Rattle's, sorted by class and number."""
        rows, notices, special = [], [], []
        for number, line in lines('messages'):
            words = line.split()
            notice = words[0] == 'notify'
            words = words[1:] if notice else words
            group = '' if re.match(r'^-?(0[xX][0-9A-Fa-f]+|\d+)$', words[1]) else words.pop(0)
            group = '#32770' if group == 'dialog' else group
            if notice:
                if words[2] not in self.structures:
                    self.stop('messages', number, 'no structure ' + words[2])
                (special if group else notices).append((int(words[1], 0) & 0xFFFFFFFF, group.lower(), self.structures[words[2]].number, words[0]))
                continue
            kinds = {}
            for w in words[2:]:
                which, kind = w.split(':', 1)
                k, how, other = self.argument('messages', number, kind)
                kinds[which] = k | how << 8 | other << 16
            rows.append((group.lower(), int(words[1], 0), kinds.get('wp', 0), kinds.get('lp', 0), kinds.get('result', 0), words[0]))
        rows.sort()
        notices.sort()
        special.sort()
        rows.sort(key=lambda r: (r[1], r[0]))
        classes = sorted({r[0] for r in rows if r[0]} | {r[1] for r in special})
        out = ['/// The window classes that have messages of their own.\npub static CLASSES: [&[u8]; %d] = [%s];\n\n' % (len(classes), ', '.join('b"%s"' % c for c in classes)),
               '/// Window messages with a structure or a handle, by number: the number, the class from 1 or 0 for any, and the kinds of wParam, lParam and the result.\n',
               'pub static MESSAGES: [(u64, u64, u64, u64, u64); %d] = [\n' % len(rows)]
        out += ['    (0x%X, %d, 0x%X, 0x%X, 0x%X), // %s\n' % (r[1], 1 + classes.index(r[0]) if r[0] else 0, *r[2:]) for r in rows]
        out += ['];\n\n/// WM_NOTIFY\'s codes whose structure is more than NMHDR.\npub static NOTICES: [(u64, u64); %d] = [\n' % len(notices)]
        out += ['    (0x%X, %d), // %s\n' % (n[0], n[2], n[3]) for n in notices]
        out += ['];\n\n/// Those of single classes of controls, which come before the others: the code, the class and the structure.\npub static CLASS_NOTICES: [(u64, u64, u64); %d] = [\n' % len(special)]
        out += ['    (0x%X, %d, %d), // %s\n' % (n[0], 1 + classes.index(n[1]), n[2], n[3]) for n in special]
        out += ['];\n\n/// The numbers of structures that the runtime itself converts.\n']
        out += ['pub const %s: u64 = %d;\n' % (s.name.upper(), s.number) for s in self.order if re.match(r'^[A-Za-z]\w*$', s.name)]
        out += ['pub const CALL_%s: u64 = %d;\n' % m for m in self.methods.items()]
        return ''.join(out)


def decorated(name):
    """A C++ name of x64 as x86 has it, and whether it is a member function's, which gets `this` in ECX: pointers have no E for
    64 bits, size_t is another type, and members are __thiscall."""
    if not name.startswith('?'):
        return name, False
    # The name ends at @@ before the letters for access and calling convention, not at one inside a template's arguments. A
    # global operator, such as ??2, has one @.
    m = re.match(r'(\?\?_?[0-9A-Z]@)(?=Y)|(.*?@@)(?=[A-Z]{2})', name)
    if not m:
        return name, False
    head, rest = m.group(0), name[m.end():]
    member = re.match(r'([A-RU-V])E([A-D])A', rest)
    if member:
        rest = member.group(1) + member.group(2) + 'E' + rest[4:]
    start = 3 if member else 0
    # The names of classes stay as they are.
    rest = rest[:start] + re.sub(r'([UVT](?:[A-Za-z_]\w*@)+)|([PQRSAB])E([A-D])|_K', lambda m: m.group(1) or (m.group(2) + m.group(3) if m.group(2) else 'I'), rest[start:])
    return head + rest, bool(member)


def split(text, at=None):
    """Words of a text, or its parts at a comma, but not inside parentheses."""
    parts, depth, kept = [], 0, ''
    for c in text:
        depth += (c == '(') - (c == ')')
        if depth == 0 and (c.isspace() if at is None else c == at):
            if kept:
                parts.append(kept)
            kept = ''
        elif not (c.isspace() and depth):
            kept += c
    return parts + ([kept] if kept else [])


# The images.

def stub(number, slots, cdecl, eax=False):
    # mov edi, edi, or mov ecx, eax for a function that gets something in EAX; push ebp; mov ebp, esp; pop ebp; mov eax, number; syscall, which is Mast's own here; ret n
    head = bytes.fromhex('8bc8' if eax else '8bff') + bytes.fromhex('55 8bec 5d b8') + struct.pack('<I', number) + b'\x0f\x05'
    return head + (b'\xc3' if cdecl or not slots else b'\xc2' + struct.pack('<H', 4 * slots))


def in_registers(number, count, sse):
    """A function that takes its real numbers in st(0), the last, and st(1), or in xmm0 and xmm1, and calls the cdecl one with
    this number, which has them on the stack and gives its result in st(0)."""
    size = 8 * count
    code = b'\x83\xec' + bytes([size])                                                  # sub esp, size
    for i in range(count):
        if sse:
            code += b'\xf2\x0f\x11' + bytes([0x44 | i << 3, 0x24, 8 * i])                 # movsd [esp + 8 * i], xmm i
        else:
            code += b'\xdd\x5c\x24' + bytes([8 * (count - 1 - i)])                        # fstp qword ptr [esp + 8 * i]
    after = (b'\xdd\x1c\x24\xf2\x0f\x10\x04\x24' if sse else b'') + b'\x83\xc4' + bytes([size]) + b'\xc3'  # fstp [esp]; movsd xmm0, [esp]; add esp, size; ret
    return code + b'\xe8' + struct.pack('<i', len(after)) + after + stub(number, 0, True)


def guest_code(clang, build):
    """The functions of guest32.s, each as its bytes."""
    at = os.path.join(build, 'guest32.o')
    subprocess.run([clang, '-target', 'i686-pc-windows-gnu', '-I', TABLES, '-c', os.path.join(TABLES, 'guest32.s'), '-o', at], check=True)
    return at


def base(number):
    """Where the image of the library of this number wants to be: 2 MB for each."""
    return 0x60000000 + 0x200000 * number


def headers(library, number, code_size, sections, directories, end, entry, program):
    """An image's headers in the 32-bit form, PE32."""
    head = b'MZ' + b'\0' * 58 + struct.pack('<I', 64) + b'PE\0\0'
    head += struct.pack('<HHIIIHH', 0x14C, len(sections), 0, 0, 0, 224, 0x0102 if program else 0x2102)
    head += struct.pack('<HBBIIIIII', 0x10B, 14, 0, code_size, 0, 0, entry, 0x1000, 0)
    head += struct.pack('<IIIHHHHHHIIIIHHIIIIII', base(number), 4096, 512, 10, 0, 10, 0, 10, 0, 0, end, 1024, 0, 2 if library.name in ("regsvr32.exe", "rundll32.exe", "regedit.exe", "explorer.exe") else 3, 0x140,
                        0x40000, 0x1000, 0x100000, 0x1000, 0, 16)
    return head + b''.join(struct.pack('<II', *d) for d in directories)
