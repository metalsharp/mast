#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""tools/winmd.py FOLDER [--ids] NAME...: what Microsoft's metadata of the Windows Runtime says of types: an interface's identifier and its
methods in order, a class's interfaces, an enumeration's values and a structure's fields. FOLDER has the .winmd files of the NuGet
package microsoft.windows.sdk.contracts, see CLEANROOM.md; they stay outside of the repository. A name may end in `*`.
With --ids it prints each interface's identifier as the runtime writes one, also of a generic one with its arguments, for example
`Windows.Foundation.IReference<i32>`, whose identifier follows from its parts as Microsoft's "Windows Runtime type system" says.

The files are read as ECMA-335 (Common Language Infrastructure), partition II, describes them."""
import fnmatch, glob, hashlib, re, struct, sys, uuid

TABLES = {  # number: the columns; 2 and 4 are constants, S G B heaps, a number a table's index, a tuple a coded index
    0: [2, 'S', 'G', 'G', 'G'], 1: [('ResolutionScope',), 'S', 'S'], 2: [4, 'S', 'S', ('TypeDefOrRef',), [4], [6]], 3: [[4]], 4: [2, 'S', 'B'], 5: [[6]],
    6: [4, 2, 2, 'S', 'B', [8]], 7: [[8]], 8: [2, 2, 'S'], 9: [[2], ('TypeDefOrRef',)], 10: [('MemberRefParent',), 'S', 'B'], 11: [2, ('HasConstant',), 'B'],
    12: [('HasCustomAttribute',), ('CustomAttributeType',), 'B'], 13: [('HasFieldMarshal',), 'B'], 14: [2, ('HasDeclSecurity',), 'B'], 15: [2, 4, [2]], 16: [4, [4]],
    17: ['B'], 18: [[2], [20]], 19: [[20]], 20: [2, 'S', ('TypeDefOrRef',)], 21: [[2], [23]], 22: [[23]], 23: [2, 'S', 'B'], 24: [2, [6], ('HasSemantics',)],
    25: [[2], ('MethodDefOrRef',), ('MethodDefOrRef',)], 26: ['S'], 27: ['B'], 28: [2, ('MemberForwarded',), 'S', [26]], 29: [4, [4]],
    32: [4, 2, 2, 2, 2, 4, 'B', 'S', 'S'], 35: [2, 2, 2, 2, 4, 'B', 'S', 'S', 'B'], 38: [4, 'S', 'B'], 39: [4, 4, 'S', 'S', ('Implementation',)],
    40: [4, 4, 'S', ('Implementation',)], 41: [[2], [2]], 42: [2, 2, ('TypeOrMethodDef',), 'S'], 43: [('MethodDefOrRef',), 'B'], 44: [[42], ('TypeDefOrRef',)]}
CODED = {'TypeDefOrRef': [2, 1, 27], 'HasConstant': [4, 8, 23], 'HasCustomAttribute': [6, 4, 1, 2, 8, 9, 10, 0, 14, 23, 20, 17, 26, 27, 32, 35, 38, 39, 40, 42, 44, 43],
         'HasFieldMarshal': [4, 8], 'HasDeclSecurity': [2, 6, 32], 'MemberRefParent': [2, 1, 26, 6, 27], 'HasSemantics': [20, 23], 'MethodDefOrRef': [6, 10],
         'MemberForwarded': [4, 6], 'Implementation': [38, 35, 39], 'CustomAttributeType': [-1, -1, 6, 10, -1], 'ResolutionScope': [0, 26, 35, 1], 'TypeOrMethodDef': [2, 6]}
SIMPLE = {1: 'void', 2: 'bool', 3: 'char', 4: 'i8', 5: 'u8', 6: 'i16', 7: 'u16', 8: 'i32', 9: 'u32', 10: 'i64', 11: 'u64', 12: 'f32', 13: 'f64', 14: 'string', 24: 'iptr', 25: 'uptr', 28: 'object'}


class File:
    def __init__(self, path):
        d = self.d = open(path, 'rb').read()
        pe = struct.unpack_from('<I', d, 60)[0]
        count, optional = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
        o = pe + 24
        directories = o + (112 if struct.unpack_from('<H', d, o)[0] == 0x20B else 96)
        self.sections = [struct.unpack_from('<IIII', d, o + optional + 40 * i + 8) for i in range(count)]
        cli = self.at(struct.unpack_from('<I', d, directories + 14 * 8)[0])
        m = self.at(struct.unpack_from('<I', d, cli + 8)[0])
        p = m + 16 + struct.unpack_from('<I', d, m + 12)[0]
        heaps = {}
        n = struct.unpack_from('<H', d, p + 2)[0]
        p += 4
        for _ in range(n):
            start, size = struct.unpack_from('<II', d, p)
            end = d.index(b'\0', p + 8)
            heaps[d[p + 8:end].decode()] = (m + start, size)
            p = (end + 4 - (p + 8) & ~3) + p + 8
        self.S, self.B, self.G = heaps['#Strings'][0], heaps['#Blob'][0], heaps.get('#GUID', (0, 0))[0]
        t = heaps['#~'][0]
        wide, valid = d[t + 6], struct.unpack_from('<Q', d, t + 8)[0]
        p, self.rows = t + 24, {}
        for i in range(64):
            if valid >> i & 1: self.rows[i] = struct.unpack_from('<I', d, p)[0]; p += 4
        big = lambda k: self.rows.get(k, 0) > 0xFFFF
        def size(c):
            if isinstance(c, int): return c
            if isinstance(c, str): return 4 if wide >> 'SGB'.index(c) & 1 else 2
            if isinstance(c, list): return 4 if big(c[0]) else 2
            kinds = CODED[c[0]]; bits = (len(kinds) - 1).bit_length()
            return 4 if max(self.rows.get(k, 0) for k in kinds) >= 1 << 16 - bits else 2
        self.table = {}
        for i in sorted(self.rows):
            sizes = [size(c) for c in TABLES[i]]; width = sum(sizes); rows = []
            for r in range(self.rows[i]):
                q, row = p + r * width, []
                for s in sizes: row.append(int.from_bytes(d[q:q + s], 'little')); q += s
                rows.append(row)
            self.table[i] = rows; p += width * self.rows[i]
        self.types = {}
        for i, r in enumerate(self.table.get(2, [])): self.types[self.name(2, i + 1)] = i + 1

    def at(self, rva):
        for size, start, raw, where in self.sections:
            if start <= rva < start + max(size, raw): return rva - start + where
        raise ValueError(rva)
    def text(self, i): return self.d[self.S + i:self.d.index(b'\0', self.S + i)].decode()
    def blob(self, i): n, p = self.number(self.B + i); return self.d[p:p + n]
    def number(self, p, d=None):
        d = d or self.d; b = d[p]
        if b < 0x80: return b, p + 1
        if b < 0xC0: return (b & 0x3F) << 8 | d[p + 1], p + 2
        return (b & 0x1F) << 24 | d[p + 1] << 16 | d[p + 2] << 8 | d[p + 3], p + 4
    def coded(self, kind, v):
        kinds = CODED[kind]; bits = (len(kinds) - 1).bit_length()
        return kinds[v & (1 << bits) - 1], v >> bits
    def name(self, table, i):
        if table == 27: return self.type(self.blob(self.table[27][i - 1][0]), 0)[0]
        r = self.table[table][i - 1]
        space, name = self.text(r[2]), self.text(r[1])
        return space + '.' + name if space else name
    def reference(self, v): return self.name(*self.coded('TypeDefOrRef', v))
    def type(self, b, p):
        k = b[p]; p += 1
        if k in SIMPLE: return SIMPLE[k], p
        if k in (17, 18): v, p = self.number(p, b); n = self.reference(v); return ('struct ' if k == 17 else '') + n, p
        if k == 16: t, p = self.type(b, p); return 'out ' + t, p
        if k == 15: t, p = self.type(b, p); return 'pointer ' + t, p
        if k == 29: t, p = self.type(b, p); return t + '[]', p
        if k in (31, 32): _, p = self.number(p, b); return self.type(b, p)
        if k == 19 or k == 30: v, p = self.number(p, b); return 'T%d' % v, p
        if k == 21:
            t, p = self.type(b, p); n, p = self.number(p, b); a = []
            for _ in range(n): x, p = self.type(b, p); a.append(x)
            return t + '<' + ', '.join(a) + '>', p
        return '?%d' % k, p
    def signature(self, i):
        b = self.blob(i); n, p = self.number(1, b); back, p = self.type(b, p); a = []
        for _ in range(n): t, p = self.type(b, p); a.append(t)
        return back, a
    def run(self, table, row, column, of):
        first = self.table[table][row - 1][column]
        last = self.table[table][row][column] if row < len(self.table[table]) else self.rows.get(of, 0) + 1
        return range(first, last)
    def attributes(self, table, i):
        for owner, kind, value in self.table.get(12, []):
            if self.coded('HasCustomAttribute', owner) != (table, i): continue
            k, r = self.coded('CustomAttributeType', kind)
            if k == 10:
                pk, pr = self.coded('MemberRefParent', self.table[10][r - 1][0]); yield self.name(pk, pr).split('.')[-1], self.blob(value)
            elif k == 6:
                pr = max(j + 1 for j, t in enumerate(self.table[2]) if t[5] <= r); yield self.name(2, pr).split('.')[-1], self.blob(value)
    def flags(self, name):
        return any(a == 'FlagsAttribute' for a, _ in self.attributes(2, self.types[name]))
    def default(self, name):
        """The interface that stands for a class."""
        for k, (c, t) in enumerate(self.table.get(9, [])):
            if c == self.types[name] and any(a == 'DefaultAttribute' for a, _ in self.attributes(9, k + 1)): return self.reference(t)
        raise SystemExit(name + ' has no default interface')
    def show(self, name):
        i = self.types[name]; flags, _, _, base, _, _ = self.table[2][i - 1]
        base = self.reference(base) if base else ''; kind = 'interface' if flags & 0x20 else 'enum' if base == 'System.Enum' else 'struct' if base == 'System.ValueType' else 'delegate' if base == 'System.MulticastDelegate' else 'class'
        out = ['%s %s' % (kind, name)]
        for a, v in self.attributes(2, i):
            if a == 'GuidAttribute':
                x = struct.unpack_from('<IHH8B', v, 2); out[0] += ' {%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}' % x
            elif a in ('ActivatableAttribute', 'StaticAttribute', 'ComposableAttribute'):
                n, p = (0, 2) if v[2] == 0 and a == 'ActivatableAttribute' else self.number(2, v)
                word = v[p:p + n].decode(errors='replace'); out.append('  %s %s' % (a[:-9].lower(), word if '.' in word else '(no factory)'))
        for c, t in self.table.get(9, []):
            if c == i: out.append('  has ' + self.reference(t))
        if kind in ('enum', 'struct'):
            values = {self.coded('HasConstant', o): self.blob(b) for _, o, b in self.table.get(11, [])}
            for f in self.run(2, i, 4, 4):
                _, n, s = self.table[4][f - 1]
                if self.text(n) == 'value__': continue
                v = values.get((4, f)); out.append('  %s %s' % (self.text(n), int.from_bytes(v, 'little', signed=True) if v is not None else self.type(self.blob(s), 1)[0]))
        elif kind != 'class':
            for k, m in enumerate(self.run(2, i, 5, 6)):
                _, _, _, n, s, _ = self.table[6][m - 1]
                names = {self.table[8][p - 1][1]: self.text(self.table[8][p - 1][2]) for p in self.run(6, m, 5, 8)}
                back, a = self.signature(s)
                out.append('  %s %s(%s) -> %s' % (6 + k if kind == 'interface' else '-', self.text(n), ', '.join('%s %s' % (t, names.get(j + 1, '')) for j, t in enumerate(a)), back))
        return '\n'.join(out)


BASIC = {'bool': 'b1', 'char': 'c2', 'i16': 'i2', 'u16': 'u2', 'i8': 'i1', 'u8': 'u1', 'i32': 'i4', 'u32': 'u4', 'i64': 'i8', 'u64': 'u8', 'f32': 'f4', 'f64': 'f8',
         'string': 'string', 'object': 'cinterface(IInspectable)', 'System.Guid': 'g16'}


def split(text):
    """The parts of `A, B<C, D>`."""
    parts, depth, start = [], 0, 0
    for i, c in enumerate(text):
        depth += (c == '<') - (c == '>')
        if c == ',' and not depth: parts.append(text[start:i].strip()); start = i + 1
    return parts + [text[start:].strip()]


def signature(files, name):
    """A type's signature, of which its identifier is made."""
    name = name.removeprefix('struct ').strip()
    if name in BASIC: return BASIC[name]
    if '<' in name:
        base, a = name[:name.index('<')], split(name[name.index('<') + 1:name.rindex('>')])
        base = base if '`' in base else '%s`%d' % (base, len(a))
        return 'pinterface(%s;%s)' % (signature(files, base).removeprefix('delegate(').rstrip(')'), ';'.join(signature(files, x) for x in a))
    f = next((f for f in files if name in f.types), None)
    if not f: raise SystemExit('no ' + name)
    lines = f.show(name).split('\n'); kind = lines[0].split()[0]; found = re.search(r'\{.*\}', lines[0])
    if kind == 'interface': return found[0].lower()
    if kind == 'delegate': return 'delegate(%s)' % found[0].lower()
    if kind == 'enum': return 'enum(%s;%s)' % (name, 'u4' if f.flags(name) else 'i4')
    if kind == 'struct': return 'struct(%s;%s)' % (name, ';'.join(signature(files, line.split(None, 1)[1]) for line in lines[1:]))
    return 'rc(%s;%s)' % (name, signature(files, f.default(name)))


def identifier(files, name):
    s = signature(files, name)
    if s.startswith('delegate('): s = s[9:-1]
    if s.startswith('{'): return uuid.UUID(s)
    return uuid.UUID(bytes=hashlib.sha1(uuid.UUID('11f47ad5-7b73-42c0-abae-878b1e16adee').bytes + s.encode()).digest()[:16], version=5)


def main():
    files = [File(p) for p in sorted(glob.glob(sys.argv[1] + '/*.[wW]in[mM][dD]'))]
    if sys.argv[2] == '--ids':
        for want in sys.argv[3:]:
            g = identifier(files, want).bytes_le
            print('%s: (0x%016X, 0x%016X)' % ((want,) + struct.unpack('<QQ', g)))
        return
    for want in sys.argv[2:]:
        seen = set()
        for f in files:
            for n in f.types:
                if n not in seen and fnmatch.fnmatchcase(n, want): seen.add(n); print(f.show(n))
        if not seen: print('no ' + want)


main()
