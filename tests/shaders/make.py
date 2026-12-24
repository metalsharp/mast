#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""make.py FOLDER: shaders for the test, made here token by token: no compiler's output is among them.
Containers (DXBC) of models 4 to 5.1 and of level 9, and Direct3D 9 bytecode."""
import math, os, struct, sys

M = 0xFFFFFFFF
def words(*a): return struct.pack('<%dI' % len(a), *[x & M for x in a])
def f(x): return struct.unpack('<I', struct.pack('<f', x))[0]
def even(b, fill=0xAB): return b + bytes([fill]) * (-len(b) % 4)

# The container and its checksum: MD5's rounds, with the length in bits first and 2n+1 last in the final block.
K = [int(abs(math.sin(i + 1)) * 2**32) & M for i in range(64)]
R = [7, 12, 17, 22] * 4 + [5, 9, 14, 20] * 4 + [4, 11, 16, 23] * 4 + [6, 10, 15, 21] * 4
def rounds(h, block):
    a, b, c, d = h; m = struct.unpack('<16I', block)
    for i in range(64):
        if i < 16: x, g = b & c | ~b & d, i
        elif i < 32: x, g = d & b | ~d & c, (5 * i + 1) % 16
        elif i < 48: x, g = b ^ c ^ d, (3 * i + 5) % 16
        else: x, g = c ^ (b | ~d & M), 7 * i % 16
        x = (x + a + K[i] + m[g]) & M
        a, d, c, b = d, c, b, (b + (x << R[i] | x >> 32 - R[i])) & M
    return tuple((x + y) & M for x, y in zip(h, (a, b, c, d)))
def checksum(d):
    d = d[20:]; n = len(d); h = (0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476)
    for i in range(0, n // 64 * 64, 64): h = rounds(h, d[i:i + 64])
    rest, bits, last = d[n // 64 * 64:], words(n * 8), words(n * 2 | 1)
    if len(rest) >= 56: h = rounds(rounds(h, (rest + b'\x80').ljust(64, b'\0')), bits + bytes(56) + last)
    else: h = rounds(h, bits + (rest + b'\x80').ljust(56, b'\0') + last)
    return words(*h)
def container(*parts):
    at, places, body = 32 + 4 * len(parts), b'', b''
    for tag, b in parts: places += words(at + len(body)); body += tag + words(len(b)) + b
    d = b'DXBC' + bytes(16) + words(1, at + len(body), len(parts)) + places + body
    return d[:4] + checksum(d) + d[20:]

def signature(tag, *elements):
    """(name, index, system value, type, register, mask, other mask[, stream[, precision]])"""
    each = {b'OSG5': 28, b'ISG1': 32, b'OSG1': 32}.get(tag, 24); b, names = words(len(elements), 8), b''
    for e in elements:
        e = e + (0, 0)[len(e) - 7:]
        if each != 24: b += words(e[7])
        b += words(8 + each * len(elements) + len(names), e[1], e[2], e[3], e[4]) + bytes([e[5], e[6], 0, 0])
        if each == 32: b += words(e[8])
        names += e[0].encode() + b'\0'
    return tag, even(b + names)

KIND = {0: 0xFFFF, 1: 0xFFFE, 2: 0x4753, 3: 0x4853, 4: 0x4453, 5: 0x4353}
def definitions(version, resources=(), buffers=(), flags=0x100):
    """RDEF. A resource: (name, type, returns, dimension, samples, register, count, flags[, space, id]). A buffer: (name, variables, size, flags,
    type), a variable (name, offset, size, flags, type[, default]), a type (class, type, rows, columns, elements, name[, members (name, type, offset)])."""
    five, last = version & 0xF0 == 0x50, version & 0xFF == 0x51; b = bytearray(28); names = {}
    if five: b += words(0x25441313 if last else 0x31314452, 0x3C, 24, 40 if last else 32, 40, 36, 12, 0)
    def name(x):
        if x not in names: names[x] = len(b); b.extend(x.encode() + b'\0')
        return names[x]
    def align(): b.extend(b'\xAB' * (-len(b) % 4)); return len(b)
    def kind(t):
        members = [(name(m[0]), kind(m[1]), m[2]) for m in (t[6] if len(t) > 6 else ())]; n = name(t[5]) if five else 0
        first = align() if members else 0
        for m in members: b.extend(words(*m))
        at = align(); b.extend(struct.pack('<6HI', *t[:5], len(members), first) + (words(0, 0, 0, 0, n) if five else b''))
        return at
    found = len(b); b += bytes(len(resources) * (40 if last else 32))
    for i, r in enumerate(resources):
        w = words(name(r[0]), *r[1:8]) + (words(*(r[8:10] or (0, 0))) if last else b''); b[found + len(w) * i:found + len(w) * (i + 1)] = w
    called = [name(c[0]) for c in buffers]; place = align(); b += bytes(24 * len(buffers))
    for i, c in enumerate(buffers):
        variables = b''
        for v in c[1]:
            n, t, d = name(v[0]), kind(v[4]), 0
            if len(v) > 5: d = align(); b.extend(v[5])
            variables += words(n, v[1], v[2], v[3], t, d) + (words(-1, 0, -1, 0) if five else b'')
        at = align(); b.extend(variables); struct.pack_into('<6I', b, place + 24 * i, called[i], len(c[1]), at, *c[2:5])
    who = len(b); b.extend(b"the test's own hand\0"); align()
    struct.pack_into('<4IHHII', b, 0, len(buffers), place, len(resources), found, version >> 4 << 8 & 0xF00 | version & 15, KIND[version >> 16], flags, who)
    return b'RDEF', bytes(b)
def counts(n, **given):
    w = [0] * n
    for k, v in given.items(): w[int(k[1:])] = v
    return b'STAT', words(*w)
def code(version, *instructions):
    body = [w for i in instructions for w in i]
    return (b'SHEX' if version & 0xF0 == 0x50 else b'SHDR'), words(version, 2 + len(body), *body)

# Instructions and operands of models 4 and 5.
def do(op, *operands, more=0, extra=()):
    w = [w for o in operands for w in o]; first = [op | more | (0x80000000 if extra else 0)] + [e | (0x80000000 if i + 1 < len(extra) else 0) for i, e in enumerate(extra)]
    first[0] |= len(first) + len(w) << 24
    return first + w
TEMP, IN, OUT, ARRAY, SAMPLER, RESOURCE, BUFFER, UAV, GROUP, THREAD = 0, 1, 2, 3, 6, 7, 8, 30, 31, 32
def operand(low, t, at): return [low | t << 12 | len(at) << 20] + list(at)
def to(t, *at, mask=15): return operand(2 | mask << 4, t, at)
def swizzle(s): return sum('xyzw'.index((s + s[-1] * 4)[i]) << 4 + 2 * i for i in range(4))
def of(t, *at, s='xyzw'): return operand(6 | swizzle(s), t, at)
def one(t, *at, s='x'): return operand(10 | 'xyzw'.index(s) << 4, t, at)
def bare(t, *at): return operand(0, t, at)
def changed(o, how): return [o[0] | 0x80000000, 1 | how << 6] + o[1:]  # 1 negated, 2 its magnitude, 3 both
def lit(*v): return [0x4001 if len(v) == 1 else 0x4002] + [f(x) if isinstance(x, float) else x & M for x in v]
def through(low, t, first, offset, reg): return [low | t << 12 | 2 << 20 | 3 << 25, first, offset] + reg
RET = do(62)

FLOAT, FLOAT3, FLOAT4 = (0, 3, 1, 1, 0, 'float'), (1, 3, 1, 3, 0, 'float3'), (1, 3, 1, 4, 0, 'float4')
MATRIX, INT, YES = (3, 3, 4, 4, 0, 'float4x4'), (0, 2, 1, 1, 0, 'int'), (0, 1, 1, 1, 0, 'bool')
LAMP = (5, 0, 1, 8, 2, 'Lamp', [('at', FLOAT3, 0), ('power', FLOAT, 12), ('color', FLOAT4, 16)])
SCENE = ('Scene', [('world', 0, 64, 2, MATRIX), ('light', 64, 12, 2, FLOAT3, words(f(1.0), f(-0.5), f(1e-7))), ('count', 76, 4, 0, INT, words(-3)),
    ('lamps', 80, 64, 2, LAMP), ('steps', 144, 36, 0, (0, 3, 1, 1, 3, 'float')), ('lit', 180, 4, 2, YES)], 192, 0, 0)

def vertex(version):
    return container(definitions(version, [('Scene', 0, 0, 0, 0, 0, 1, 1)], [SCENE]),
        signature(b'ISGN', ('POSITION', 0, 0, 3, 0, 15, 7), ('SV_VertexID', 0, 6, 1, 1, 1, 1), ('BONES', 2, 0, 2, 2, 3, 0)),
        signature(b'OSGN', ('SV_Position', 0, 1, 3, 0, 15, 0), ('TEXCOORD', 1, 0, 3, 1, 3, 12), ('SV_ClipDistance', 0, 2, 3, 2, 1, 14)),
        code(version | 0x10000, *([do(106, more=0x800)] if version == 0x50 else []), do(89, of(BUFFER, 0, 12), more=0x800), do(95, to(IN, 0, mask=7)),
            do(96, to(IN, 1, mask=1), [6]), do(103, to(OUT, 0), [1]), do(101, to(OUT, 1, mask=3)), do(103, to(OUT, 2, mask=1), [2]), do(104, [2]), do(105, [0, 4, 4]),
            do(54, to(TEMP, 0, mask=7), of(IN, 0, s='xyzx')), do(54, to(TEMP, 0, mask=8), lit(1.0)), do(17, to(OUT, 0, mask=1), of(TEMP, 0), of(BUFFER, 0, 0)),
            do(54, to(ARRAY, 0, 2), lit(0.1, 1e10, -2.5, 3.0)), do(30, to(TEMP, 1, mask=1), one(IN, 1), lit(-7)),
            do(50, to(OUT, 1, mask=3), changed(of(TEMP, 0, s='xyxx'), 1), through(0x46, BUFFER, 0, 5, one(TEMP, 1)), changed(of(TEMP, 0, s='zwzz'), 3), more=0x2000),
            do(48), do(33, to(TEMP, 1, mask=2), one(TEMP, 1), one(BUFFER, 0, 4, s='w')), do(3, one(TEMP, 1, s='y'), more=0x40000), do(22),
            do(31, one(TEMP, 1), more=0x40000), do(54, to(OUT, 2, mask=1), lit(0.0)), do(18), do(54, to(OUT, 2, mask=1), one(TEMP, 0, s='w')), do(21), RET),
        counts(37 if version == 0x50 else 29, w0=17, w1=2, w3=6, w4=5, w5=3))
def pixel():
    use = [2 | 3 << 6, 3 | 0x5555 << 6]
    return container(definitions(0x50, [('smp', 3, 0, 0, 0, 0, 1, 1), ('cmp', 3, 0, 0, 0, 1, 1, 3), ('color', 2, 5, 4, M, 0, 1, 13), ('cube', 2, 1, 9, M, 1, 1, 12),
            ('things', 5, 6, 1, 32, 2, 1, 0), ('bytes', 8, 6, 1, 0, 1, 1, 0), ('Scene', 0, 0, 0, 0, 0, 1, 1)], [SCENE, ('things', [('$Element', 0, 32, 2, LAMP[:4] + (0, 'Lamp', LAMP[6]))], 32, 0, 3)]),
        signature(b'ISG1', ('SV_Position', 0, 1, 3, 0, 15, 3), ('TEXCOORD', 0, 0, 3, 1, 7, 7, 0, 1), ('SV_IsFrontFace', 0, 9, 1, 2, 1, 1)),
        signature(b'OSG1', ('SV_Target', 0, 0, 3, 0, 15, 0, 0, 2), ('SV_Target', 1, 0, 1, 1, 3, 12), ('SV_Depth', 0, 0, 3, M, 1, 14)),
        code(0x50, do(106, more=0x2800), do(89, of(BUFFER, 0, 12)), do(90, bare(SAMPLER, 0)), do(90, bare(SAMPLER, 1), more=0x800), do(88, bare(RESOURCE, 0), [0x5555], more=3 << 11),
            do(88, bare(RESOURCE, 1), [0x1111], more=6 << 11), do(162, bare(RESOURCE, 2), [32]), do(157, bare(UAV, 1)), do(100, to(IN, 0, mask=3), [1], more=4 << 11), do(98, to(IN, 1, mask=7), more=2 << 11),
            do(99, to(IN, 2, mask=1), [9], more=1 << 11), do(101, to(OUT, 0)), do(101, to(OUT, 1, mask=3)), do(101, [0xC001]), do(104, [3]),
            do(69, to(TEMP, 0), of(IN, 1, s='xyxx'), of(RESOURCE, 0), bare(SAMPLER, 0), extra=use), do(69, to(TEMP, 0), of(IN, 1, s='xyxx'), of(RESOURCE, 0, s='wzyx'), bare(SAMPLER, 0), extra=[1 | 15 << 9 | 1 << 13] + use),
            do(71, to(TEMP, 1, mask=1), of(IN, 1, s='xyzx'), one(RESOURCE, 1), bare(SAMPLER, 1), one(IN, 1, s='z'), extra=[2 | 6 << 6, 3 | 0x1111 << 6]),
            do(49, to(TEMP, 1, mask=2), one(TEMP, 0, s='w'), lit(0.333333)), do(13, one(TEMP, 1, s='y'), more=0x40000), do(27, to(TEMP, 1, mask=4), one(IN, 0)),
            do(167, to(TEMP, 2), one(TEMP, 1, s='z'), lit(16), of(RESOURCE, 2), extra=[2 | 12 << 6 | 32 << 11, 3 | 0x6666 << 6]), do(166, to(UAV, 1, mask=1), lit(4), one(TEMP, 1, s='z')),
            do(202, to(TEMP, 0, mask=3), one(TEMP, 0)), do(194, to(TEMP, 0, mask=3), of(TEMP, 0, s='xyxy'), [0x5002, 0, 0x3FF80000, 0, 0]), do(201, to(TEMP, 0, mask=1), of(TEMP, 0, s='xyxy')),
            do(55, to(OUT, 0), of(IN, 2, s='x'), of(TEMP, 0), of(TEMP, 2)), do(28, to(OUT, 1, mask=3), of(TEMP, 0, s='xyxx')), do(54, [0xC001], one(TEMP, 1)), RET),
        (b'SFI0', words(1 | 0x10, 0)), counts(37, w0=15, w1=3, w4=3), (b'PRIV', b'of this program'))
def compute():
    group = [('cb', 0, 0, 0, 0, 3, 2, 1, 7, 0), ('table', 2, 5, 4, M, 0, 0, 12, 1, 0), ('all', 6, 6, 1, 16, 5, 1, 0, 0, 0), ('grid', 4, 3, 8, M, 6, 1, 4, 0, 1)]
    r = lambda kind, n, a, b, m=0: [m | kind << 12 | 3 << 20, n, a, b]
    return container(definitions(0x50051, group, [('cb', [('cb', 0, 16, 2, FLOAT4)], 16, 0, 0), ('all', [('$Element', 0, 16, 2, FLOAT4)], 16, 0, 3)]), signature(b'ISGN'), signature(b'OSGN'),
        code(0x50051, do(106, more=0x800), do(89, r(BUFFER, 0, 3, 4, 0xE46), [1, 7]), do(88, r(RESOURCE, 0, 0, M, 0xE46), [0x5555, 1], more=3 << 11), do(158, r(UAV, 0, 5, 5, 0xE46), [16, 0]),
            do(156, r(UAV, 1, 6, 6, 0xE46), [0x3333, 0], more=5 << 11), do(95, [0x20072]), do(104, [2]), do(160, bare(GROUP, 0), [4, 64]), do(155, [8, 4, 1]),
            do(54, to(TEMP, 0, mask=3), operand(0x46, THREAD, [])), do(178 - 5, bare(GROUP, 0), lit(3, 0, 0, 0), one(TEMP, 0)), do(190, more=0x1800),
            do(45, to(TEMP, 1), lit(1, 2, 0, 0), of(RESOURCE, 0, 9)), do(168, to(UAV, 0, 5), one(TEMP, 0), lit(0), of(TEMP, 1)), do(0, to(TEMP, 1), of(TEMP, 1), of(BUFFER, 0, 4, 0)),
            do(164, to(UAV, 1, 6), of(TEMP, 0, s='xyyy'), of(TEMP, 1)), RET),
        counts(37, w0=8, w1=2))
def hull():
    constant = ('PCSG', ('SV_TessFactor', 0, 13, 3, 0, 1, 14), ('SV_TessFactor', 1, 13, 3, 1, 1, 14), ('SV_TessFactor', 2, 13, 3, 2, 1, 14), ('SV_InsideTessFactor', 0, 14, 3, 3, 1, 14))
    return container(definitions(0x30050), signature(b'ISGN', ('POSITION', 0, 0, 3, 0, 7, 7)), signature(b'OSGN', ('POSITION', 0, 0, 3, 0, 7, 8)), signature(b'PCSG', *constant[1:]),
        code(0x30050, do(113), do(147, more=3 << 11), do(148, more=3 << 11), do(149, more=2 << 11), do(150, more=3 << 11), do(151, more=3 << 11), do(152, [f(16.0)]), do(106, more=0x800),
            do(114), do(95, to(IN, 3, 0, mask=7)), do(101, to(OUT, 0, mask=7)), do(54, to(OUT, 0, mask=7), of(IN, 1, 0, s='xyzx')), RET,
            do(115), do(103, to(OUT, 0, mask=1), [17]), do(54, to(OUT, 0, mask=1), lit(4.0)), RET, do(116), do(103, to(OUT, 3, mask=1), [20]), do(54, to(OUT, 3, mask=1), lit(2.0)), RET),
        counts(37, w0=6, w29=3, w30=3, w31=3, w32=3, w33=2))
def geometry():
    return container(definitions(0x20050), signature(b'ISGN', ('SV_Position', 0, 1, 3, 0, 15, 15)), signature(b'OSG5', ('SV_Position', 0, 1, 3, 0, 15, 0, 0), ('AGE', 0, 0, 3, 0, 1, 14, 1)),
        code(0x20050, do(106, more=0x800), do(97, to(IN, 3, 0), [1]), do(104, [1]), do(93, more=3 << 11), do(143, bare(17, 0)), do(92, more=1 << 11), do(103, to(OUT, 0), [1]),
            do(143, bare(17, 1)), do(92, more=1 << 11), do(101, to(OUT, 0, mask=1)), do(94, [6]), do(54, to(OUT, 0), of(IN, 2, 0)), do(117, bare(17, 0)), do(54, to(OUT, 0, mask=1), lit(0.5)), do(117, bare(17, 1)), do(118, bare(17, 0)), RET),
        counts(37, w0=6, w16=1, w17=2, w18=3, w19=1, w20=6))

# Direct3D 9's.
def reg(t, n, rest): return 0x80000000 | n | (t & 7) << 28 | (t >> 3 & 3) << 11 | rest
def d9(t, n, mask=15, how=0): return reg(t, n, mask << 16 | how << 20)
def s9(t, n, s=0xE4, how=0): return reg(t, n, s << 16 | how << 24)
def i9(op, *a, control=0, old=False): return [op | control << 16 | (0 if old else len(a) << 24)] + list(a)
def constants(target, *cs):
    """CTAB: (name, set, register, count, class, type, rows, columns, elements[, default])"""
    b = bytearray(28 + 20 * len(cs)); names = []
    for i, c in enumerate(cs):
        n = len(b); b += even(c[0].encode() + b'\0'); t = len(b); b += struct.pack('<6HI', *c[4:9], 0, 0); v = 0
        if len(c) > 9: v = len(b); b += c[9]
        struct.pack_into('<IHHHHII', b, 28 + 20 * i, n, c[1], c[2], c[3], 0, t, v)
    who = len(b); b += b"the test's own hand\0"; what = len(b); b += even(target.encode() + b'\0')
    struct.pack_into('<7I', b, 0, 28, who, 0xFFFE0300, len(cs), 28, 0, what)
    return [0xFFFE | len(b) // 4 + 1 << 16] + list(struct.unpack('<%dI' % (len(b) // 4 + 1), b'CTAB' + b))
def old(version, *i): return words(version, *[w for x in i for w in x], 0xFFFF)
def vertex9():
    return old(0xFFFE0300, constants('vs_3_0', ('view', 2, 0, 4, 3, 3, 4, 4, 1), ('tint', 2, 4, 2, 1, 3, 1, 4, 2, words(*map(f, (1 / 3, 1e10, -8.0, 0.0, 0.1, 2.0, 3.0, 4.0)))), ('times', 1, 0, 1, 0, 2, 1, 1, 1, words(3, 0, 1, 0)), ('on', 0, 1, 1, 0, 1, 1, 1, 1, words(1))),
        i9(81, d9(2, 9), f(0.25), f(1.0), 0, f(-1.0)), i9(31, 0x80000000, d9(1, 0)), i9(31, 0x80010005, d9(1, 1, 3)), i9(31, 0x80000000, d9(6, 0)), i9(31, 0x80000005, d9(6, 1, 3)),
        i9(20, d9(0, 0), s9(1, 0), s9(2, 0)), i9(38, s9(7, 0)), i9(2, d9(0, 0, 3), s9(0, 0), s9(2, 9, 0x55, 1)), i9(39), i9(40, s9(14, 1)), i9(4, d9(6, 0, 15, 1), s9(0, 0), s9(2, 4), s9(2, 9, 0)), i9(42), i9(1, d9(6, 0), s9(0, 0)), i9(43),
        i9(41, s9(0, 0, 0), s9(2, 9, 0x55), control=1), i9(36, d9(0, 1, 7), s9(0, 0)), i9(43), i9(1, d9(6, 1, 3), s9(1, 1)))
def pixel9():
    return old(0xFFFF0200, constants('ps_2_0', ('diffuse', 3, 0, 1, 4, 12, 1, 1, 1)), i9(31, 0x80000000, d9(3, 0, 3)), i9(31, 0x90000000, d9(10, 0)), i9(66, d9(0, 0), s9(3, 0), s9(10, 0)), i9(5, d9(0, 0, 7), s9(0, 0), s9(0, 0, 0xFF)), [i9(1, d9(0, 0, 8), s9(2, 0, 0))[0] | 0x40000000] + i9(1, d9(0, 0, 8), s9(2, 0, 0))[1:], i9(1, d9(8, 0), s9(0, 0)))
def pixel14():
    a = lambda op, *w: i9(op, *w, old=True)
    return old(0xFFFF0104, a(66, d9(0, 0, 7), s9(3, 0)), a(64, d9(0, 1, 7), s9(3, 1)), [0xFFFD], a(66, d9(0, 2), s9(0, 0)), a(4, d9(0, 0, 7), s9(0, 2), s9(1, 0), s9(2, 0, 0xE4, 2)), a(1 | 0x40000000, d9(0, 0, 8), s9(0, 2, 0xFF)))
def level9():
    body = old(0xFFFE0200, i9(31, 0x80000005, d9(1, 0)), i9(9, d9(4, 0, 1), s9(1, 0), s9(2, 1)), i9(1, d9(6, 0), s9(1, 0)))
    maps = struct.pack('<4HI', 0, 2, 4, 1, 0x00010203) + struct.pack('<2H', 0, 0)
    nine = struct.pack('<4I10H', 36 + len(maps) + len(body), 0xFFFE0200, len(body), 36 + len(maps), 1, 36, 0, 36, 0, 36, 0, 36, 1, 48) + maps + body
    v = 0x10040
    return container((b'Aon9', nine), code(v, do(95, to(IN, 0)), do(103, to(OUT, 0), [1]), do(54, to(OUT, 0), of(IN, 0)), RET), counts(29, w0=2), definitions(v), signature(b'ISGN', ('POSITION', 0, 0, 3, 0, 15, 15)), signature(b'OSGN', ('SV_Position', 0, 1, 3, 0, 15, 0)))

if __name__ == '__main__':
    for name, d in [('vs50', vertex(0x50)), ('vs40', vertex(0x40)), ('ps50', pixel()), ('cs51', compute()), ('hs50', hull()), ('gs50', geometry()), ('vs30', vertex9()), ('ps20', pixel9()), ('ps14', pixel14()), ('level9', level9())]:
        with open(os.path.join(sys.argv[1], name + '.bin'), 'wb') as o: o.write(d)
