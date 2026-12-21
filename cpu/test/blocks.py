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


def instruction(r):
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
        code = [b for b in code if b != 0x66]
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


def run(r):
    parts = [instruction(r) for _ in range(r.randrange(4, 40))]
    code = []
    for i, part in enumerate(parts):
        code += part
        # Now and then a jump over the next part.
        if i + 1 < len(parts) and r.random() < 0.15 and len(parts[i + 1]) < 120:
            code += [0x70 + r.randrange(16), len(parts[i + 1])]
    return code + [0xCC]


def main():
    count, seed = int(sys.argv[1]), int(sys.argv[2])
    r = random.Random(seed)
    for _ in range(count):
        code = run(r)
        regs = [r.choice([r.getrandbits(64), r.getrandbits(8), r.getrandbits(32), 0, 1, (1 << 63), (1 << 64) - 1]) for _ in range(16)]
        regs[3] = DATA
        regs[4] = DATA + 0xF00
        flags = 0x202 | (r.getrandbits(12) & 0x8D5)
        print("".join("%02x" % b for b in code), " ".join("%x" % v for v in regs), "%x" % flags)


main()
