# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# blocks.py COUNT SEED: random runs of instructions for blocks.c, one a line: the code in hexadecimal, then the
# sixteen registers and RFLAGS. rbx points at the data and rsp into it, and neither changes but as a stack. Short
# jumps skip ahead within a run, and some instructions are ones that the translator leaves to the interpreter.
import random
import sys

DATA = 0x800003000
FREE = [0, 1, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15]


def rex(w, reg, rm, need=False):
    r = 0x40 | (8 if w else 0) | (4 if reg & 8 else 0) | (1 if rm & 8 else 0)
    return [r] if r != 0x40 or need else []


def direct(reg, rm):
    return [0xC0 | (reg & 7) << 3 | (rm & 7)]


def at_data(reg, disp):
    return [0x40 | (reg & 7) << 3 | 3, disp]


def size_prefix(size):
    return [0x66] if size == 1 else []


def pick_size(r):
    return r.choice([0, 1, 2, 3, 3, 3])


def operand(r, size, reg, opcode, imm=None, write=True):
    """An instruction with ModRM: register `reg` and either a register or memory at rbx plus a byte."""
    w = size == 3
    if r.random() < 0.35:
        disp = r.randrange(0, 0x78) & ~((1 << size) - 1 if r.random() < 0.8 else 0)
        code = size_prefix(size) + rex(w, reg, 0, size == 0 and 4 <= (reg & 15) <= 7) + opcode + at_data(reg, disp)
    else:
        rm = r.choice(FREE) if write else r.randrange(16)
        need = size == 0 and (4 <= (reg & 15) <= 7 or 4 <= rm <= 7) and r.random() < 0.7
        code = size_prefix(size) + rex(w, reg, rm, need) + opcode + direct(reg, rm)
    return code + (imm or [])


def immediate(r, n):
    return [r.randrange(256) for _ in range(n)]


def sse(r, prefix, opcode, reg, gpr_rm=False, w=False, imm=None, memory_ok=True, register_ok=True, aligned=False):
    """An SSE instruction: a mandatory prefix, then REX, 0F and the opcode, with register `reg` and either a register,
    of the SIMD unit's or a general one, or memory at rbx plus a byte."""
    use_memory = memory_ok and (not register_ok or r.random() < 0.35)
    if use_memory:
        rm = 3
        disp = r.randrange(0, 0x78)
        tail = [0x40 | (reg & 7) << 3 | 3, disp & ~15 if aligned and r.random() < 0.9 else disp]
    else:
        rm = r.randrange(16)
        tail = direct(reg, rm)
    x = 0x40 | (8 if w else 0) | (4 if reg & 8 else 0) | (1 if (not use_memory and rm & 8) else 0)
    return ([prefix] if prefix else []) + ([x] if x != 0x40 else []) + [0x0F] + opcode + tail + (imm or [])


def scalar_float(r):
    """movss and movsd, movq, and the scalar arithmetic, comparisons and conversions of SSE."""
    double = r.random() < 0.6
    p = 0xF2 if double else 0xF3
    x, y = r.randrange(16), r.randrange(16)
    k = r.randrange(12)
    if k == 0:
        return sse(r, p, [0x10], x)
    if k == 1:
        return sse(r, p, [0x11], x)
    if k == 2:
        return sse(r, 0xF3, [0x7E], x, memory_ok=False) if r.random() < 0.5 else sse(r, 0x66, [0xD6], x, memory_ok=False)
    if k < 6:
        return sse(r, p, [r.choice([0x58, 0x59, 0x5C, 0x5D, 0x5E, 0x5F, 0x51])], x)
    if k == 6:
        return sse(r, 0x66 if double else None, [r.choice([0x2E, 0x2F])], x)
    if k == 7:
        return sse(r, p, [0xC2], x, imm=[r.randrange(8)])
    if k == 8:
        return sse(r, p, [0x2A], x, gpr_rm=True, w=r.random() < 0.5)
    if k == 9:
        return sse(r, p, [r.choice([0x2C, 0x2D])], r.choice(FREE), w=r.random() < 0.5)
    if k == 10:
        if r.random() < 0.5:
            return sse(r, 0x66, [0x3A, 0x0B if double else 0x0A], x, imm=[r.randrange(16)])
        return sse(r, p, [0x5A], x)
    return sse(r, 0x66, [0x54 + r.randrange(4) if r.random() < 0.5 else 0xEF], x)


# The packed forms of SSE that the translator has in NEON, and some it leaves to the interpreter: 66 0F, then
# 66 0F 38 and 66 0F 3A, with what they take.
PACKED_66 = [0xFC, 0xFD, 0xFE, 0xD4, 0xF8, 0xF9, 0xFA, 0xFB, 0xEC, 0xED, 0xDC, 0xDD, 0xE8, 0xE9, 0xD8, 0xD9, 0xE0, 0xE3,
             0xEE, 0xDE, 0xEA, 0xDA, 0xF4, 0xE5, 0xE4, 0xD5, 0x74, 0x75, 0x76, 0x64, 0x65, 0x66, 0xDB, 0xDF, 0xEB, 0xEF,
             0x60, 0x61, 0x62, 0x6C, 0x68, 0x69, 0x6A, 0x6D, 0x63, 0x67, 0x6B, 0xD1, 0xD2, 0xD3, 0xE1, 0xE2, 0xF1, 0xF2,
             0xF3, 0xF5, 0xF6]
PACKED_38 = [0x00, 0x1C, 0x1D, 0x1E, 0x28, 0x29, 0x2B, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x08,
             0x09, 0x0A, 0x0B, 0x04]


def packed(r):
    """Whole numbers, logic, shifts, shuffles, packing, masks of signs, and arithmetic and comparisons of floats."""
    x = r.randrange(16)
    k = r.randrange(14)
    if k < 5:
        return sse(r, 0x66, [r.choice(PACKED_66)], x, aligned=True)
    if k < 7:
        return sse(r, 0x66, [0x38, r.choice(PACKED_38)], x, aligned=True)
    if k == 7:
        opcode, n = r.choice([(0x71, 2), (0x71, 4), (0x71, 6), (0x72, 2), (0x72, 4), (0x72, 6), (0x73, 2), (0x73, 6),
                              (0x73, 3), (0x73, 7)])
        return sse(r, 0x66, [opcode], n, memory_ok=False, imm=[r.choice([0, 1, 3, 7, 8, 15, 16, 31, 32, 63, 64, 200, r.randrange(256)])])
    if k == 8:
        which = r.randrange(5)
        if which < 3:
            return sse(r, [0x66, 0xF2, 0xF3][which], [0x70], x, imm=[r.randrange(256)], aligned=True)
        return sse(r, 0x66 if which == 4 else None, [0xC6], x, imm=[r.randrange(256)], aligned=True)
    if k == 9:
        return sse(r, 0x66, [0x3A, 0x0F], x, imm=[r.choice([0, 1, 5, 15, 16, 17, 24, 31, 32, r.randrange(256)])], aligned=True)
    if k == 10:
        g = r.choice(FREE)
        return r.choice([sse(r, 0x66, [0xD7], g, memory_ok=False), sse(r, None, [0x50], g, memory_ok=False),
                         sse(r, 0x66, [0x50], g, memory_ok=False)])
    if k == 11:
        return sse(r, r.choice([None, 0x66]), [0xC2], x, imm=[r.randrange(8)], aligned=True)
    return sse(r, r.choice([None, 0x66]), [r.choice([0x58, 0x59, 0x5C, 0x5D, 0x5E, 0x5F, 0x51])], x, aligned=True)


def instruction(r):
    if r.random() < 0.15:
        return packed(r)
    if r.random() < 0.25:
        return scalar_float(r)
    kind = r.randrange(26)
    size = pick_size(r)
    wide_op = 0 if size == 0 else 1
    reg = r.choice(FREE)
    if kind < 4:  # ALU r/m, r and r, r/m
        op = r.randrange(8)
        direction = r.choice([0, 2])
        return operand(r, size, reg, [op * 8 + direction + wide_op], write=direction == 0 and op != 7)
    if kind < 6:  # ALU with a constant
        op = r.randrange(8)
        if size == 0:
            return operand(r, 0, op, [0x80], immediate(r, 1))
        if r.random() < 0.5:
            return operand(r, size, op, [0x83], immediate(r, 1))
        return operand(r, size, op, [0x81], immediate(r, 2 if size == 1 else 4))
    if kind == 6:  # test
        return operand(r, size, reg, [0x84 + wide_op], write=False)
    if kind == 7:  # inc, dec, neg, not
        if r.random() < 0.5:
            return operand(r, size, r.randrange(2), [0xFE + wide_op])
        return operand(r, size, 2 + r.randrange(2), [0xF6 + wide_op])
    if kind < 10:  # mov
        choice = r.randrange(4)
        if choice == 0:
            return operand(r, size, reg, [0x88 + wide_op])
        if choice == 1:
            return operand(r, size, reg, [0x8A + wide_op], write=False)
        if choice == 2:
            n = 1 if size == 0 else 2 if size == 1 else 4
            return operand(r, size, 0, [0xC6 + wide_op], immediate(r, n))
        target = r.choice(FREE)
        if size == 3 and r.random() < 0.5:
            return rex(True, 0, target) + [0xB8 + (target & 7)] + immediate(r, 8)
        n = 1 if size == 0 else 2 if size == 1 else 4
        return size_prefix(size) + rex(False, 0, target, size == 0) + [(0xB0 if size == 0 else 0xB8) + (target & 7)] + immediate(r, n)
    if kind == 10:  # lea with base, index, scale and four bytes
        s = r.choice([2, 3])
        base, index = r.randrange(16), r.randrange(16)
        if index == 4:
            index = 5
        prefix = 0x40 | (8 if s == 3 else 0) | (4 if reg & 8 else 0) | (2 if index & 8 else 0) | (1 if base & 8 else 0)
        return [prefix, 0x8D, 0x84 | (reg & 7) << 3, r.randrange(4) << 6 | (index & 7) << 3 | (base & 7)] + immediate(r, 4)
    if kind == 11:  # movzx, movsx
        dest = r.choice([2, 3])
        source = r.choice([0, 1])
        op = r.choice([0xB6, 0xBE]) + source
        code = operand(r, source, reg, [0x0F, op], write=False)
        # The size prefix belongs to the source here; use REX.W for a destination of 64 bits.
        code = code[1:] if code[0] == 0x66 else code
        if dest == 3:
            code = ([code[0] | 8] + code[1:]) if code[0] & 0xF0 == 0x40 else [0x48] + code
        return code
    if kind == 12:  # movsxd
        return operand(r, 3, reg, [0x63], write=False)
    if kind == 13:  # cmov
        s = r.choice([2, 3])
        return operand(r, s, reg, [0x0F, 0x40 + r.randrange(16)], write=False)
    if kind == 14:  # setcc
        return operand(r, 0, 0, [0x0F, 0x90 + r.randrange(16)])
    if kind == 15:  # imul
        s = r.choice([2, 3])
        c = r.randrange(3)
        if c == 0:
            return operand(r, s, reg, [0x0F, 0xAF], write=False)
        if c == 1:
            return operand(r, s, reg, [0x6B], immediate(r, 1), write=False)
        return operand(r, s, reg, [0x69], immediate(r, 4), write=False)
    if kind == 16:  # shifts and rotations
        s = r.choice([0, 1, 2, 2, 3, 3])
        op = r.choice([0, 1, 4, 5, 7])
        if s < 2:
            if r.random() < 0.3:
                return operand(r, s, op, [0xD0 if s == 0 else 0xD1])
            return operand(r, s, op, [0xC0 if s == 0 else 0xC1], [r.randrange(1, 8 << s)])
        if r.random() < 0.3:
            return operand(r, s, op, [0xD1])
        return operand(r, s, op, [0xC1], [r.randrange(64)])
    if kind == 17:  # cbw, cwd and wider
        s = r.choice([1, 2, 3])
        return size_prefix(s) + ([0x48] if s == 3 else []) + [r.choice([0x98, 0x99])]
    if kind == 18:  # bswap, xchg
        if r.random() < 0.5:
            target = r.choice(FREE)
            s = r.choice([2, 3])
            return rex(s == 3, 0, target) + [0x0F, 0xC8 + (target & 7)]
        s = r.choice([2, 3])
        rm = r.choice(FREE)
        return rex(s == 3, reg, rm) + [0x87] + direct(reg, rm)
    if kind == 19:  # push and pop
        a, b = r.choice(FREE), r.choice(FREE)
        return rex(False, 0, a) + [0x50 + (a & 7)] + rex(False, 0, b) + [0x58 + (b & 7)]
    if kind == 20:  # push of a constant or memory, then pop
        b = r.choice(FREE)
        first = [0x6A] + immediate(r, 1) if r.random() < 0.5 else [0xFF, 0x73, r.randrange(0, 0x78) & ~7]
        return first + rex(False, 0, b) + [0x58 + (b & 7)]
    # Shifts by cl, bsf and bsr, mul and div, bt and the rest, xadd, adc and sbb of a byte or two, lock add, and
    # pand and the rest.
    c = r.randrange(10)
    if c == 0:
        return operand(r, r.choice([2, 3]), r.choice([4, 5]), [0xF7], write=False)
    if c == 7:
        # A divide, after rdx is made to fit; now and then it faults all the same.
        s = r.choice([2, 3])
        signed = r.random() < 0.5
        first = ([0x48] if s == 3 else []) + ([0x99] if signed else [0x31, 0xD2])
        if r.random() < 0.15:
            first = []
        return first + operand(r, s, 7 if signed else 6, [0xF7], write=False)
    if c == 1:
        if r.random() < 0.5:
            return operand(r, r.choice([2, 3]), reg, [0x0F, r.choice([0xA3, 0xAB, 0xB3, 0xBB])])
        return operand(r, r.choice([2, 3]), r.randrange(4, 8), [0x0F, 0xBA], [r.randrange(256)])
    if c == 8:
        s = r.choice([0, 1])
        op = r.choice([0x10, 0x12, 0x18, 0x1A])
        return operand(r, s, reg, [op + s], write=op in (0x10, 0x18))
    if c == 9:
        x, y = r.randrange(16), r.randrange(16)
        op = r.choice([0xDB, 0xDF, 0xEB, 0xEF])
        prefix = [0x66] + ([0x40 | (4 if x & 8 else 0) | (1 if y & 8 else 0)] if (x | y) & 8 else [])
        if r.random() < 0.3:
            return [0x66] + ([0x44] if x & 8 else []) + [0x0F, op, 0x43 | (x & 7) << 3, r.randrange(0, 0x70) & ~(15 if r.random() < 0.85 else 0)]
        return prefix + [0x0F, op, 0xC0 | (x & 7) << 3 | (y & 7)]
    if c == 2:
        return operand(r, r.choice([2, 3]), r.choice([0, 1, 4, 5, 7]), [0xD3])
    if c == 3:
        return operand(r, r.choice([2, 3]), reg, [0x0F, r.choice([0xBC, 0xBD])], write=False)
    if c == 4:
        return operand(r, r.choice([2, 3]), reg, [0x0F, 0xC1])
    if c == 5:
        return operand(r, 0, reg, [0x10])
    return [0xF0] + rex(True, reg, 0) + [0x01] + at_data(reg, r.randrange(0, 0x78) & ~7)


CODE = 0x800001000


def addressing(r):
    """An instruction whose bytes depend on where it is: RIP-relative memory and lea, a 64-bit address, or a call
    to the next instruction, which pushes its address. A function of its place, of a length that doesn't change."""
    reg = r.choice(FREE)
    target = DATA + (r.randrange(0, 0xE00) & ~7)
    kind = r.randrange(5)

    def at(pos, sites=None):
        if kind == 3 and sites is not None:
            sites.append(pos + len(rex(True, 0, reg)) + 1)
        if kind == 4:
            return [0xE8, 0, 0, 0, 0]
        if kind == 3:
            return rex(True, 0, reg) + [0xB8 + (reg & 7)] + list(target.to_bytes(8, "little"))
        opcode = [0x8B, 0x89, 0x8D][kind]
        head = rex(True, reg, 0) + [opcode, (reg & 7) << 3 | 5]
        disp = target - (CODE + pos + len(head) + 4)
        return head + list((disp & 0xFFFFFFFF).to_bytes(4, "little"))
    return at


def run(r):
    parts = [addressing(r) if r.random() < 0.1 else instruction(r) for _ in range(r.randrange(4, 40))]
    size = lambda part: len(part(0)) if callable(part) else len(part)
    code = []
    sites = []
    for i, part in enumerate(parts):
        code += part(len(code), sites) if callable(part) else part
        # Now and then a jump over the next part.
        if i + 1 < len(parts) and r.random() < 0.15 and size(parts[i + 1]) < 120:
            code += [0x70 + r.randrange(16), size(parts[i + 1])]
    return code + [0xCC], sites


def main():
    count, seed = int(sys.argv[1]), int(sys.argv[2])
    r = random.Random(seed)
    for _ in range(count):
        code, sites = run(r)
        regs = [r.choice([r.getrandbits(64), r.getrandbits(8), r.getrandbits(32), 0, 1, (1 << 63), (1 << 64) - 1]) for _ in range(16)]
        regs[3] = DATA
        regs[4] = DATA + 0xF00
        flags = 0x202 | (r.getrandbits(12) & 0x8D5)
        # The places of addresses of 64 bits, which a loader would move with the image.
        moves = " r" + ",".join("%x" % s for s in sites) if sites else ""
        print("".join("%02x" % b for b in code), " ".join("%x" % v for v in regs), "%x" % flags + moves)


main()
