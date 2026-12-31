# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""tables.py: reads the .sig files, signatures/structures, signatures/narrow and signatures/messages for check.py.

It stops at a line that it can't read. The layouts are worked out here from the lines alone."""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TABLES = os.path.join(ROOT, 'signatures')

SIZES = {'u8': (1, 1), 'i8': (1, 1), 'u16': (2, 2), 'i16': (2, 2), 'u32': (4, 4), 'i32': (4, 4), 'u64': (8, 8), 'i64': (8, 8),
         'f32': (4, 4), 'f64': (8, 8), 'bool': (4, 4), 'status': (4, 4),
         'ptr': (4, 8), 'handle': (4, 8), 'size': (4, 8), 'long': (4, 8), 'str': (4, 8), 'wstr': (4, 8),
         'wparam': (4, 8), 'lparam': (4, 8), 'lresult': (4, 8)}


class Wrong(Exception):
    pass


def lines(name):
    """The lines of a table without comments, with continued ones joined."""
    kept, first = '', 0
    path = os.path.join(TABLES, name)
    for number, line in enumerate(open(path) if os.path.exists(path) else [], 1):
        line = line.split('#')[0].rstrip()
        if not kept:
            first = number
        if line.endswith('\\'):
            kept += line[:-1] + ' '
            continue
        line, kept = (kept + line).strip(), ''
        if line:
            yield '%s:%d' % (name, first), line
    if kept:
        raise Wrong('%s: the last line is continued' % name)


# The .sig files, read here as signatures.py reads them: tools/signatures.py runs when it is imported.

class Row:
    def __init__(self, dll, name, result, arguments, guest=False, stub=False):
        self.dll, self.name, self.result, self.arguments, self.guest, self.stub = dll, name, result, arguments, guest, stub


def rows():
    """The rows by DLL and name, only where a function is defined; and each DLL's exports."""
    found, exports, same, alias, without = {}, {}, [], [], {}
    names = sorted(f for f in os.listdir(TABLES) if f.endswith('.sig'))
    for file in names:
        dll = None
        for where, line in lines(file):
            words = line.split()
            if words[0] == 'dll':
                dll = words[1]
                found[dll], exports[dll] = {}, set()
            elif words[0] == 'alias':
                alias.append((dll, words[1], words[2]))
            elif words[0] == 'same':
                same.append((dll, words[1], words[2:]))
            elif words[0] in ('without', 'linux'):
                without.setdefault(dll, set()).update(words[1:])
            elif words[0] in ('module', 'ordinals', 'only32'):
                pass
            elif words[0] == 'data':
                exports[dll].add(words[1])
            elif words[1] == '=':
                exports[dll].add(words[0])
            elif words[1] == 'guest':
                found[dll][words[0]] = Row(dll, words[0], 'void', [], True)
            else:
                m = re.match(r'(\w+)\(([\w,]*)\)$', words[1])
                if not m:
                    raise Wrong(where + ': no signature')
                found[dll][words[0]] = Row(dll, words[0], m.group(1), [a for a in m.group(2).split(',') if a], stub='stub' in words[2:4])
    for dll, new, old in alias:
        exports[dll].update(new + n[len(old):] for n in found[dll] if n.startswith(old))
    # A DLL may take the names of one that takes its own from a third.
    for _ in range(3):
        for dll, source, names in same:
            exports[dll].update(names or (exports[source] | set(found[source])) - without.get(dll, set()))
    return found, exports


# Kinds.

def split(text, mark=','):
    """The parts of a list, but not those inside brackets."""
    parts, depth, start = [], 0, 0
    for i, c in enumerate(text):
        depth += (c == '(') - (c == ')')
        if c == mark and depth == 0:
            parts.append(text[start:i])
            start = i + 1
    parts.append(text[start:])
    return [p for p in parts if p]


def signature(text, where):
    m = re.match(r'([^(]+)\((.*)\)$', text)
    if not m:
        raise Wrong('%s: no signature: %s' % (where, text))
    return m.group(1), split(m.group(2))


class Structure:
    def __init__(self, name, where):
        self.name, self.where, self.fields, self.pack = name, where, [], {32: 16, 64: 16}


class Structures:
    def __init__(self):
        self.all = {}
        for where, line in lines('structures'):
            words = line.split()
            s = Structure(words[0], where)
            if s.name in self.all:
                raise Wrong('%s: %s is there twice' % (where, s.name))
            for word in words[1:]:
                m = re.match(r'pack(32|64)=(\d+)$', word)
                if m:
                    s.pack[int(m.group(1))] = int(m.group(2))
                    continue
                m = re.match(r'([\w.]+):(.+)$', word)
                if not m:
                    raise Wrong('%s: no field: %s' % (where, word))
                s.fields.append((m.group(1), m.group(2)))
            self.all[s.name] = s
        self.memo = {}
        for s in self.all.values():
            known = set()
            for field, kind in s.fields:
                self.kind(kind, s.where, known)
                known.add(field)
            for bits in (32, 64):
                self.layout(s.name, bits)

    def kind(self, kind, where, fields):
        """Stops if a field's kind names something that isn't there."""
        if kind.startswith('union:'):
            for one in split(kind[6:], '|'):
                base, _, selector = one.partition('@')
                if selector:
                    m = re.match(r'([\w.]+)(=-?\w+(,-?\w+)*|&\w+)$', selector)
                    if not m or m.group(1) not in fields:
                        raise Wrong('%s: no selector: %s' % (where, one))
                self.kind(base, where, fields)
            return
        if kind.startswith('cb:'):
            result, arguments = signature(kind[3:], where)
            for a in [result] + arguments:
                self.argument(a, where, None)
            return
        if kind.startswith('ptr>'):
            name, _, count = kind[4:].partition('*')
            if name not in self.all and name not in SIZES:
                raise Wrong('%s: no structure %s' % (where, name))
            if count and not count.isdigit() and count not in [f for f, _ in self.now(where)]:
                raise Wrong('%s: no field %s' % (where, count))
            return
        base, _, count = kind.partition('*')
        if count and not count.isdigit() and count not in fields:
            raise Wrong('%s: no field %s' % (where, count))
        if base not in SIZES and base not in ('bytes', 'self', 'self:size') and base not in self.all:
            raise Wrong('%s: no kind %s' % (where, base))

    def now(self, where):
        return next(s.fields for s in self.all.values() if s.where == where)

    def argument(self, kind, where, count):
        """Stops if an argument's kind isn't one."""
        m = re.match(r'(in|out|io):(\w+)(?:\*(@?\d+|=\d+))?$', kind)
        if m:
            if m.group(2) not in self.all and m.group(2) not in SIZES:
                raise Wrong('%s: no structure %s' % (where, m.group(2)))
            n = (m.group(3) or '').lstrip('@')
            if n.isdigit() and count is not None and int(n) >= count:
                raise Wrong('%s: no argument %s' % (where, n))
        elif kind.startswith(('by:', 'sizeof:')):
            if kind.split(':')[1] not in self.all:
                raise Wrong('%s: no structure %s' % (where, kind))
        elif kind.startswith('cb:'):
            result, arguments = signature(kind[3:], where)
            for a in [result] + arguments:
                self.argument(a, where, len(arguments))
        elif kind not in SIZES and kind not in ('two', 'void'):
            raise Wrong('%s: no kind %s' % (where, kind))

    def measure(self, kind, bits):
        """The size and alignment of a field."""
        if kind.startswith('union:'):
            each = [self.measure(one.partition('@')[0], bits) for one in split(kind[6:], '|')]
            align = max(a for _, a in each)
            return -(-max(s for s, _ in each) // align) * align, align
        if kind.startswith(('cb:', 'ptr>')):
            return bits // 8, bits // 8
        base, _, count = kind.partition('*')
        count = int(count) if count.isdigit() else 1
        if base == 'bytes':
            return count, 1
        if base == 'self':
            return 4, 4
        if base == 'self:size':
            return bits // 8, bits // 8
        if base in SIZES:
            size = SIZES[base][bits == 64]
            return size * count, size
        size, align, _ = self.layout(base, bits)
        return size * count, align

    def layout(self, name, bits):
        """Its size, its alignment, and each field's offset and size."""
        if name in SIZES:
            size = SIZES[name][bits == 64]
            return size, size, []
        if (name, bits) not in self.memo:
            s, at, most, places = self.all[name], 0, 1, []
            for field, kind in s.fields:
                size, align = self.measure(kind, bits)
                align = min(align, s.pack[bits])
                at = -(-at // align) * align
                places.append((field, at, size))
                at, most = at + size, max(most, align)
            self.memo[name, bits] = -(-at // most) * most, most, places
        return self.memo[name, bits]


class Narrow:
    """signatures/narrow: what it says of each function, by the DLL of its row."""

    def __init__(self, structures, found, exports):
        self.said, self.cdecl, self.wide, self.own, self.shared = {}, set(), set(), set(), set()
        self.only64, self.export32, self.whole, self.special = set(), {}, set(), set()
        self.problems = []
        dll = None
        for where, line in [l for file in ('narrow', 'narrow-com', 'narrow-crt', 'narrow-old') for l in lines(file)]:
            # The parts of a signature may stand apart.
            words = re.sub(r'\s+(?=[^()]*\))|\s+(?=\()', '', line).split() if '(' in line else line.split()
            if words[0] == 'method':
                result, arguments = signature(words[2], where)
                for a in [result] + arguments:
                    structures.argument(a, where, len(arguments))
                continue
            if words[0] == 'dll':
                dll = words[1]
                if dll not in found:
                    raise Wrong('%s: no DLL %s' % (where, dll))
                if words[2:] == ['cdecl']:
                    self.whole.add(dll)
                elif words[2:]:
                    raise Wrong(where + ': what is that?')
                continue
            if dll is None:
                raise Wrong(where + ': no dll line before it')

            def row(name):
                if name not in found[dll] and name not in exports[dll]:
                    self.problems.append('%s: %s has no row for %s' % (where, dll, name))
                return dll, name

            if words[0] in ('stdcall', 'eax'):
                self.special.update((dll, n) for n in words[1:])
            elif words[0] in ('same32', 'pass32'):
                pass
            elif words[0] == 'ordinal32':
                if len(words) != 3 or not words[2].isdigit():
                    raise Wrong(where + ': what is that?')
                row(words[1])
            elif words[0] in ('size', 'only64', 'cdecl') and '(' not in line:
                into = {'size': self.wide, 'only64': self.only64, 'cdecl': self.cdecl}[words[0]]
                for name in words[1:]:
                    if (dll, name) in into:
                        self.problems.append('%s: %s is there twice' % (where, name))
                    into.add((row(name)) if words[0] != 'only64' or name not in exports[dll] else (dll, name))
            elif words[0] == 'export32':
                self.export32[dll, words[1]] = words[3:]
                if words[2] != '=' or len(words) not in (4, 5, 6) or len(words) == 6 and words[5] != 'cdecl':
                    raise Wrong(where + ': what is that?')
                if words[3] == 'own':
                    if len(words) > 4 and words[4] != 'cdecl':
                        result, arguments = signature(words[4], where)
                        for a in [result] + arguments:
                            structures.argument(a, where, len(arguments))
                elif words[3] not in found[dll] and words[3] not in exports[dll] and (dll, words[3]) not in self.export32 and words[3] not in ('guest', 'x87', 'sse2'):
                    self.problems.append('%s: %s has no %s' % (where, dll, words[3]))
            elif len(words) == 2 and words[1] == 'cdecl':
                self.cdecl.add(row(words[0]))
            elif len(words) == 3 and words[1] == '=' and words[2] in ('own', 'shared'):
                (self.own if words[2] == 'own' else self.shared).add(row(words[0]))
            elif len(words) == 2:
                key = row(words[0])
                if key in self.said:
                    self.problems.append('%s: %s is there twice' % (where, words[0]))
                result, arguments = signature(words[1], where)
                for a in [result] + arguments:
                    structures.argument(a, where, len(arguments))
                self.said[key] = result, arguments, where
                r = found[dll].get(words[0])
                if r and len(arguments) != len(r.arguments):
                    self.problems.append('%s: %s has %d arguments, its row %d' % (where, words[0], len(arguments), len(r.arguments)))
            else:
                raise Wrong('%s: what is that? %s' % (where, line))


class Messages:
    def __init__(self, structures):
        self.messages, self.notifications = [], []
        for where, line in lines('messages'):
            words = line.split()
            if words[0] == 'notify':
                group = words[1] if len(words) == 5 else ''
                name, code, structure = words[-3:]
                if structure not in structures.all:
                    raise Wrong('%s: no structure %s' % (where, structure))
                self.notifications.append((where, name, int(code, 0), structure, group))
                continue
            kinds = [w for w in words if re.match(r'(wp|lp|result):', w)]
            head = words[:len(words) - len(kinds)]
            if len(head) not in (2, 3) or not kinds or [k.split(':')[0] for k in kinds] != [w for w in ('wp', 'lp', 'result') if w in [k.split(':')[0] for k in kinds]]:
                raise Wrong('%s: what is that? %s' % (where, line))
            for k in kinds:
                kind = k.split(':', 1)[1]
                if '*wp' in kind:       # an array whose count wParam holds
                    kind = kind.replace('*wp', '')
                structures.argument(kind, where, None)
            self.messages.append((where, head[0] if len(head) == 3 else '', head[-2], int(head[-1], 0), kinds))


def main():
    try:
        found, exports = rows()
        s = Structures()
        return found, exports, s, Narrow(s, found, exports), Messages(s)
    except Wrong as e:
        sys.exit('FAIL: %s' % e)
