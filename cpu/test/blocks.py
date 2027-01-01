# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# blocks.py COUNT SEED [each]: random runs of instructions for blocks.c, one a line: the code in hexadecimal, then the
# sixteen registers and RFLAGS. rbx points at the data and rsp into it, and neither changes but as a stack. Short
# jumps skip ahead within a run, and some instructions are ones that the translator leaves to the interpreter. With
# `each`, every line has one instruction and its name, COUNT for each form that FORMS and WHOLE have, and now and then
# others after it that show what it did. `frames` instead of it, for 32-bit code, makes functions' prologues, accesses at
# small offsets from registers that move, and epilogues, near the ends of pages. `compared` makes compares with their jumps, `copies` calculations with many copies and shifts, `within` calls of small functions, `loads` runs of vector reads near the ends of pages, `halves` instructions of 256 bits between scalar ones, `kept` loads of what was just stored. With NARROW set in the environment the code is 32-bit code.
import os
import random
import sys

NARROW = "NARROW" in os.environ
CODE = 0x40001000 if NARROW else 0x800001000
DATA = CODE + 0x2000
FREE = [0, 1, 2, 5, 6, 7] if NARROW else [0, 1, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15]
# The prefix of 64 bits, which 32-bit code hasn't: there the same instruction has 32.
W = [] if NARROW else [0x48]


def not_bh(number, size):
    """In 32-bit code registers 4 to 7 are ah to bh for a byte, and bh is a part of ebx, which stays."""
    return 1 if NARROW and size == 0 and number & 7 == 7 else number


def rex(w, reg, rm, need=False):
    if NARROW:
        return []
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
    reg = not_bh(reg, size) if len(opcode) > 1 or opcode[0] < 0x80 or opcode[0] in (0x84, 0x88, 0x8A) else reg
    if r.random() < 0.35:
        disp = r.randrange(0, 0x78) & ~((1 << size) - 1 if r.random() < 0.8 else 0)
        code = size_prefix(size) + rex(w, reg, 0, size == 0 and 4 <= (reg & 15) <= 7) + opcode + at_data(reg, disp)
    else:
        rm = not_bh(r.choice(FREE), size) if write else r.randrange(16)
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
        rm = r.choice(FREE) if gpr_rm else r.randrange(16)
        tail = direct(reg, rm)
    x = 0x40 | (8 if w else 0) | (4 if reg & 8 else 0) | (1 if (not use_memory and rm & 8) else 0)
    return ([prefix] if prefix else []) + ([x] if x != 0x40 and not NARROW else []) + [0x0F] + opcode + tail + (imm or [])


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
        return sse(r, p, [0xC2], x, imm=[r.randrange(8) | (r.randrange(32) << 3 if r.random() < 0.2 else 0)])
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
        return sse(r, r.choice([None, 0x66]), [0xC2], x, imm=[r.randrange(8) | (r.randrange(32) << 3 if r.random() < 0.2 else 0)], aligned=True)
    return sse(r, r.choice([None, 0x66]), [r.choice([0x58, 0x59, 0x5C, 0x5D, 0x5E, 0x5F, 0x51])], x, aligned=True)


# The other packed forms, and the moves of parts of a register: a name, the prefix, the opcode, and letters: `a` for
# memory of 16 aligned bytes, `u` for memory that need not be aligned, neither for registers only and `m` for memory
# only; `i` for a constant and `p` for one below 8; `d` and `s` for a general register as ModRM's reg and as its rm; `w` for REX.W now and then.
FORMS = [line.split() for line in """
cvtdq2ps - 5B a;cvtps2dq 66 5B a;cvttps2dq F3 5B a;cvtdq2pd F3 E6 u;cvttpd2dq 66 E6 a;cvtpd2dq F2 E6 a
cvtps2pd - 5A u;cvtpd2ps 66 5A a;cvtss2sd F3 5A u;cvtsd2ss F2 5A u;cvtsd2si F2 2D uwd;cvttss2si F3 2C uwd;cvtsi2ss F3 2A uws
roundps 66 3A08 ai;roundpd 66 3A09 ai;roundss 66 3A0A ui;roundsd 66 3A0B ui
rcpps - 53 a;rsqrtps - 52 a;rcpss F3 53 u;rsqrtss F3 52 u
haddps F2 7C a;haddpd 66 7C a;hsubps F2 7D a;hsubpd 66 7D a;addsubps F2 D0 a;addsubpd 66 D0 a;dpps 66 3A40 ai;dppd 66 3A41 ai
addps - 58 a;mulps - 59 a;subps - 5C a;minps - 5D a;divps - 5E a;maxps - 5F a;sqrtps - 51 a;cmpps - C2 ap
addpd 66 58 a;mulpd 66 59 a;subpd 66 5C a;minpd 66 5D a;divpd 66 5E a;maxpd 66 5F a;sqrtpd 66 51 a;cmppd 66 C2 ap
addss F3 58 u;mulss F3 59 u;subss F3 5C u;minss F3 5D u;divss F3 5E u;maxss F3 5F u;sqrtss F3 51 u;cmpss F3 C2 up
addsd F2 58 u;mulsd F2 59 u;subsd F2 5C u;minsd F2 5D u;divsd F2 5E u;maxsd F2 5F u;sqrtsd F2 51 u;cmpsd F2 C2 up
pmaddwd 66 F5 a;psadbw 66 F6 a;pmaddubsw 66 3804 a;pmulhrsw 66 380B a;phminposuw 66 3841 a;mpsadbw 66 3A42 ai
phaddw 66 3801 a;phaddd 66 3802 a;phaddsw 66 3803 a;phsubw 66 3805 a;phsubd 66 3806 a;phsubsw 66 3807 a
blendps 66 3A0C ai;blendpd 66 3A0D ai;pblendw 66 3A0E ai;pblendvb 66 3810 a;blendvps 66 3814 a;blendvpd 66 3815 a;ptest 66 3817 a
pmovsxbw 66 3820 u;pmovsxbd 66 3821 u;pmovsxbq 66 3822 u;pmovsxwd 66 3823 u;pmovsxwq 66 3824 u;pmovsxdq 66 3825 u
pmovzxbw 66 3830 u;pmovzxbd 66 3831 u;pmovzxbq 66 3832 u;pmovzxwd 66 3833 u;pmovzxwq 66 3834 u;pmovzxdq 66 3835 u
insertps 66 3A21 ui;pextrb 66 3A14 uis;pextrw 66 3A15 uis;pextrd 66 3A16 uisw;extractps 66 3A17 uis;pextrw_reg 66 C5 id
pinsrb 66 3A20 uis;pinsrd 66 3A22 uisw;pinsrw 66 C4 uis
movhlps - 12 -;movlhps - 16 -;movlps_load - 12 m;movhps_load - 16 m;movlps_store - 13 m;movhps_store - 17 m
movlpd_load 66 12 m;movhpd_load 66 16 m;movlpd_store 66 13 m;movhpd_store 66 17 m
movddup F2 12 u;movsldup F3 12 a;movshdup F3 16 a;shufps - C6 ai;shufpd 66 C6 ai
""".strip().replace("\n", ";").split(";")]


def form(r, prefix, opcode, letters):
    imm = [r.choice([r.randrange(256), r.randrange(16), 0xFF, 0xF1, 0x71, 0x31])] if "i" in letters else [r.randrange(8)] if "p" in letters else None
    return sse(r, None if prefix == "-" else int(prefix, 16), list(bytes.fromhex(opcode)), r.choice(FREE) if "d" in letters else r.randrange(16),
               gpr_rm="s" in letters, w="w" in letters and r.random() < 0.5, imm=imm, memory_ok=any(c in letters for c in "aum"),
               register_ok="m" not in letters, aligned="a" in letters)


# The forms of whole numbers that have names: locked ones, xadd, cmpxchg and xchg, those of the flags and of the
# stack, double shifts, counts, checksums, branches on rcx, strings, and MXCSR. Each gives its code, and may change
# the registers that the line starts with.
def at_memory(reg, disp):
    return at_data(reg, disp) if disp < 0x80 else [0x80 | (reg & 7) << 3 | 3] + list(disp.to_bytes(4, "little"))


def place(r, size, regs):
    """A byte's number from rbx: mostly a multiple of the size, else anywhere, so also across 16 bytes. Now and then rbx
    is at the end of the page, past which there is none, or in one that can't be written."""
    k = r.random()
    if regs is not None and k < 0.06:
        regs[3] = r.choice([CODE + 0x100, DATA + 0xF90, 0x90000000 if NARROW else 0x900000000])
    return r.randrange(0, 0x70) & ~((1 << size) - 1 if r.random() < 0.6 else 0)


def modrm(r, size, reg, opcode, imm=(), memory=None, regs=None, prefix=()):
    """`operand` with a choice of memory (True), registers (False) or either, and prefixes ahead of REX."""
    memory = r.random() < 0.5 if memory is None else memory
    rm = 3 if memory else not_bh(r.choice(FREE), size)
    reg = not_bh(reg, size) if opcode[0] not in (0x80, 0xF6, 0xFE, 0xC0, 0xD0, 0xD2) else reg
    need = size == 0 and (4 <= reg <= 7 or (not memory and 4 <= rm <= 7))
    tail = at_memory(reg, place(r, size, regs)) if memory else direct(reg, rm)
    return list(prefix) + size_prefix(size) + rex(size == 3, reg, rm, need) + opcode + tail + list(imm)


def locked(name):
    """The locked form of an instruction: LOCK, and an operand in memory."""
    def alu(r, regs, op):
        size, reg = r.randrange(4), r.choice(FREE)
        wide = 0 if size == 0 else 1
        k = r.randrange(3)
        if k == 0:
            return modrm(r, size, reg, [op * 8 + wide], memory=True, regs=regs, prefix=[0xF0])
        if k == 1 and size:
            return modrm(r, size, op, [0x83], immediate(r, 1), True, regs, [0xF0])
        return modrm(r, size, op, [0x80 + wide], immediate(r, [1, 2, 4, 4][size]), True, regs, [0xF0])

    def one(r, regs, op):
        size = r.randrange(4)
        wide = 0 if size == 0 else 1
        return modrm(r, size, op & 3, [(0xFE if op < 2 else 0xF6) + wide], memory=True, regs=regs, prefix=[0xF0])

    def bit(r, regs, op):
        size, reg = r.choice([2, 3]), r.choice(FREE)
        if r.random() < 0.5:
            return modrm(r, size, 4 + op, [0x0F, 0xBA], immediate(r, 1), True, regs, [0xF0])
        if regs is not None:
            regs[reg] = r.choice([r.randrange(-64, 0x300), r.randrange(64)]) & (1 << 64) - 1
        return modrm(r, size, reg, [0x0F, 0xA3 + 8 * op], memory=True, regs=regs, prefix=[0xF0])
    if name in ("add", "or", "adc", "sbb", "and", "sub", "xor"):
        op = ["add", "or", "adc", "sbb", "and", "sub", "xor"].index(name)
        return lambda r, regs: alu(r, regs, op)
    if name in ("inc", "dec", "not", "neg"):
        op = {"inc": 0, "dec": 1, "not": 2, "neg": 3}[name]
        return lambda r, regs: one(r, regs, op)
    return lambda r, regs: bit(r, regs, ["bt", "bts", "btr", "btc"].index(name))


def exchange(name, memory, lock):
    """xadd, cmpxchg, xchg, and cmpxchg of a pair. A compare and exchange comes twice: the first mostly finds something
    else, and leaves in rax, or rdx:rax, what the second then finds."""
    prefix = [0xF0] if lock else []

    def make(r, regs):
        if name in ("cmpxchg8b", "cmpxchg16b"):
            wide = name == "cmpxchg16b"
            disp = place(r, 3, regs) & (~15 if wide and r.random() < 0.95 else ~0)
            return (prefix + rex(wide, 1, 3) + [0x0F, 0xC7] + at_data(1, disp)) * 2
        size, reg = r.randrange(4), r.choice(FREE)
        wide = 0 if size == 0 else 1
        opcode = {"xadd": [0x0F, 0xC0 + wide], "cmpxchg": [0x0F, 0xB0 + wide], "xchg": [0x86 + wide]}[name]
        return modrm(r, size, reg, opcode, memory=memory, regs=regs, prefix=prefix) * (2 if name == "cmpxchg" else 1)
    return make


def strings(opcode, repeated, sizes=(0, 1, 2, 3)):
    """movs, stos, lods, cmps and scas, `repeated` by any prefix or by the one it gives. rsi and rdi are in the two pages of data, now and then so near the end that a page stops
    them, and near each other, so that what was written is read again."""
    def make(r, regs):
        size = r.choice(sizes)
        code = size_prefix(size) + ([] if not repeated else [r.choice([0xF3, 0xF3, 0xF3, 0xF2])] if repeated is True else [repeated]) + (
            W if size == 3 else []) + [opcode + (1 if size else 0)]
        count = r.choice([0, 1, 2, 3, 7, r.randrange(40), r.randrange(300), r.randrange(0x1200) >> size])
        rsi = DATA - 0x1000 + r.randrange(0, 0x1F00)
        rdi = r.choice([DATA - 0x1000 + r.randrange(0, 0x1F00), rsi + r.randrange(-40, 70), DATA - 0x800 + r.randrange(16)])
        if r.random() < 0.5:
            rsi, rdi = rsi & ~7, rdi & ~7
        rdi = max(DATA - 0x1000, rdi)
        if regs is None:
            whole = lambda g, v: rex(True, 0, g) + [0xB8 + g] + list(v.to_bytes(4 if NARROW else 8, "little"))
            return whole(6, rsi) + whole(7, rdi) + [0xB9] + list(count.to_bytes(4, "little")) + code
        regs[1], regs[6], regs[7] = count, rsi, rdi
        if r.random() < 0.05:
            regs[7] = r.choice([CODE, 0x7FFFFFFFFFF0, 1 << 63])
        # Downward now and then, which is the interpreter's.
        return code
    return make


def branch(opcode):
    """jrcxz and loop, over an inc of r8d, and with something in rcx that decides."""
    def make(r, regs):
        if regs is not None:
            regs[1] = r.choice([0, 1, 2, 1 << 32, r.getrandbits(64)])
        return [opcode, 2, 0xFF, 0xC0] if NARROW else [opcode, 3, 0x41, 0xFF, 0xC0]
    return make


def double_shift(opcode, by_cl, sizes=(2, 3)):
    def make(r, regs):
        size, reg = r.choice(sizes), r.choice(FREE)
        return modrm(r, size, reg, [0x0F, opcode + by_cl], [] if by_cl else [r.choice([1, 31, r.randrange(1, 64 if size == 3 else 32)])], regs=regs)
    return make


def rotate(ops, how, sizes=(0, 1, 2, 3)):
    """Shifts and rotations, by one, by a constant and by cl."""
    def make(r, regs):
        size, op = r.choice(sizes), r.choice(ops)
        opcode = {"one": 0xD0, "constant": 0xC0, "cl": 0xD2}[how] + (1 if size else 0)
        if how == "cl" and regs is not None and r.random() < 0.5:
            regs[1] = r.choice([0, 1, 8, 9, 16, 17, 18, 27, 31, 32, 33, 63, 64, r.randrange(256)])
        return modrm(r, size, op, [opcode], [r.choice([0, 32, 1, 2, 9, 17, 18, 31, r.randrange(1, 256)])] if how == "constant" else [], regs=regs)
    return make


def high(kind):
    """Instructions with ah to dh as one operand or both, and bh as one that is only read: rbx stays as it is."""
    def make(r, regs):
        written, read, other = r.choice([4, 5, 6]), r.choice([4, 5, 6, 7]), r.choice([0, 1, 2, 4, 5, 6])
        memory = r.random() < 0.3
        disp = r.randrange(0, 0x78)
        one = lambda reg, rm: at_data(reg, disp) if memory else direct(reg, rm)
        if kind == "mov":
            return r.choice([[0x88] + one(read, other), [0x8A] + (at_data(written, disp) if memory else direct(written, r.randrange(8))),
                             [0xB0 + written] + immediate(r, 1), [0xC6] + direct(0, written) + immediate(r, 1)])
        if kind == "alu":
            op = r.randrange(8)
            return r.choice([[op * 8] + one(read, other), [op * 8 + 2] + (at_data(written, disp) if memory else direct(written, r.randrange(8))),
                             [0x80] + direct(op, written) + immediate(r, 1)])
        if kind == "test":
            return r.choice([[0x84] + one(read, other), [0xF6] + direct(0, read) + immediate(r, 1)])
        if kind == "one":
            return r.choice([[0xFE] + direct(r.randrange(2), written), [0xF6] + direct(2 + r.randrange(2), written)])
        if kind == "setcc":
            return [0x0F, 0x90 + r.randrange(16)] + direct(0, written)
        if kind == "shift":
            op = r.randrange(8)
            return r.choice([[0xD0] + direct(op, written), [0xC0] + direct(op, written) + [r.randrange(1, 8)]])
        if kind == "xadd":
            return [0x0F, 0xC0] + direct(written, other)
        if kind == "extend":
            return [0x0F, r.choice([0xB6, 0xBE])] + direct(r.choice([0, 1, 2, 5, 6, 7]), read)
        return [0x86] + direct(written, other)
    return make


def texts(opcode):
    """pcmpestrm, pcmpestri, pcmpistrm and pcmpistri, with any constant. The lengths that the first two take are near
    those that a register of 16 bytes has."""
    def make(r, regs):
        explicit = opcode < 0x62
        wide = explicit and r.random() < 0.5
        lengths = []
        for g in (0, 2):
            n = r.choice([r.randrange(-20, 21), r.randrange(0, 17), r.randrange(0, 9), 1 << 31, 1 << 63, 1 << 40])
            if explicit and regs is not None:
                regs[g] = n & (1 << 64) - 1
            elif explicit:
                lengths += W + [0xC7, 0xC0 + g] + list((n & 0xFF if n < 1 << 31 else 0x80000000).to_bytes(4, "little"))
        return lengths + sse(r, 0x66, [0x3A, opcode], r.randrange(16), w=wide, imm=[r.randrange(128) if r.random() < 0.9 else r.randrange(256)])
    return make


def halves(kind):
    """The forms of 16 bits that compilers don't make and copy protections do, and double shifts by 0."""
    def make(r, regs):
        reg = r.choice(FREE)
        if kind == "bits":
            op = r.randrange(4)
            if r.random() < 0.5:
                return modrm(r, 1, 4 + op, [0x0F, 0xBA], immediate(r, 1), regs=regs)
            if regs is not None and r.random() < 0.5:
                regs[reg] = r.choice([r.randrange(-64, 0x300), r.randrange(64)]) & (1 << 64) - 1
                return modrm(r, 1, reg, [0x0F, 0xA3 + 8 * op], memory=True, regs=regs)
            return modrm(r, 1, reg, [0x0F, 0xA3 + 8 * op], memory=False)
        if kind == "scan":
            if regs is not None and r.random() < 0.3:
                regs[reg] = r.choice([0, 0x10000, 0xFFFF0000])
                return modrm(r, 1, reg, [0x0F, r.choice([0xBC, 0xBD])], memory=False)
            return modrm(r, 1, reg, [0x0F, r.choice([0xBC, 0xBD])], regs=regs)
        if kind == "bswap":
            return [0x66] + rex(False, 0, reg) + [0x0F, 0xC8 + (reg & 7)]
        if kind == "cwd":
            return [0x66, r.choice([0x98, 0x99])]
        if kind == "cmov":
            return modrm(r, 1, reg, [0x0F, 0x40 + r.randrange(16)], regs=regs)
        if kind == "imul":
            return r.choice([lambda: modrm(r, 1, reg, [0x0F, 0xAF], regs=regs), lambda: modrm(r, 1, reg, [0x6B], immediate(r, 1), regs=regs),
                             lambda: modrm(r, 1, reg, [0x69], immediate(r, 2), regs=regs)])()
        if kind == "lea":
            return modrm(r, 1, reg, [0x8D], memory=True)
        return modrm(r, r.choice([1, 2, 3]), reg, [0x0F, r.choice([0xA4, 0xAC])], [r.choice([0, 32, 64, 128])], regs=regs)
    return make


def small_exchange(r, regs):
    size, reg = r.randrange(2), r.choice(FREE)
    return modrm(r, size, reg, [0x86 + size], memory=False)


def leave(r, regs):
    if regs is None:
        return [0x55] + W + [0x89, 0xE5, 0xC9]
    regs[5] = DATA + r.choice([0xE00, 0xFF8, 0xFFC, 0xFFF, 0x1000]) - r.choice([0, 0, 8])
    return [0xC9]


def control(store):
    """ldmxcsr of one of the values that blocks.c puts at DATA + 0x100, then arithmetic under it, and stmxcsr."""
    def make(r, regs):
        load = [0x0F, 0xAE] + at_memory(2, 0x100 + 4 * r.randrange(16))
        some = [[0x0F, 0x58, 0xC1], [0xF2, 0x0F, 0x59, 0xD3], [0x0F, 0x5E, 0xE5], [0xF3, 0x0F, 0x51, 0xF7]]
        save = [0x0F, 0xAE] + at_memory(3, r.randrange(0, 0x70))
        return ([] if store else load) + ([] if store else r.choice(some)) + save + r.choice(some) + ([] if store else load)
    return make


WHOLE = {"lock_" + n: locked(n) for n in "add or adc sbb and sub xor inc dec not neg bts btr btc".split()}
for n in ("xadd", "cmpxchg", "cmpxchg8b", "cmpxchg16b"):
    WHOLE["lock_" + n] = exchange(n, True, True)
    WHOLE[n + "_mem"] = exchange(n, True, False)
WHOLE.update({
    "xchg_mem": exchange("xchg", True, False), "lock_xchg": exchange("xchg", True, True),
    "xadd_reg": exchange("xadd", False, False), "cmpxchg_reg": exchange("cmpxchg", False, False),
    "leave": leave, "ldmxcsr": control(False), "stmxcsr": control(True),
    "pushf": lambda r, regs: [0x9C], "popf": lambda r, regs: [0x9D], "mfence": lambda r, regs: [0x0F, 0xAE, 0xF0],
    "shld": double_shift(0xA4, 0), "shld_cl": double_shift(0xA4, 1), "shrd": double_shift(0xAC, 0), "shrd_cl": double_shift(0xAC, 1),
    "popcnt": lambda r, regs: (lambda c, p: p + c)(modrm(r, r.choice([2, 3]), r.choice(FREE), [0x0F, 0xB8], regs=regs), [0xF3]),
    "popcnt16": lambda r, regs: [0x66, 0xF3] + modrm(r, 2, r.choice(FREE), [0x0F, 0xB8], regs=regs),
    "tzcnt": lambda r, regs: [0xF3] + modrm(r, r.choice([2, 3]), r.choice(FREE), [0x0F, r.choice([0xBC, 0xBD])], regs=regs),
    "crc32b": lambda r, regs: [0xF2] + rex(False, 0, 0, True) + modrm(r, 2, r.randrange(3), [0x0F, 0x38, 0xF0], memory=True, regs=regs),
    "crc32": lambda r, regs: [0xF2] + modrm(r, r.choice([2, 3]), r.choice(FREE), [0x0F, 0x38, 0xF1], regs=regs),
    "crc32w": lambda r, regs: [0x66, 0xF2] + modrm(r, 2, r.choice(FREE), [0x0F, 0x38, 0xF1], regs=regs),
    "jrcxz": branch(0xE3), "loop": branch(0xE2), "loope": branch(0xE1), "loopne": branch(0xE0),
    "rep_movs": strings(0xA4, True), "rep_stos": strings(0xAA, True),
    "movs": strings(0xA4, False), "stos": strings(0xAA, False), "lods": strings(0xAC, False), "rep_lods": strings(0xAC, True),
    "cmps": strings(0xA6, False), "repe_cmps": strings(0xA6, 0xF3), "repne_cmps": strings(0xA6, 0xF2),
    "scas": strings(0xAE, False), "repe_scas": strings(0xAE, 0xF3), "repne_scas": strings(0xAE, 0xF2),
    "shld16": double_shift(0xA4, 0, (1,)), "shld16_cl": double_shift(0xA4, 1, (1,)),
    "shrd16": double_shift(0xAC, 0, (1,)), "shrd16_cl": double_shift(0xAC, 1, (1,)),
    "rcl": rotate([2], "constant"), "rcl_one": rotate([2], "one"), "rcl_cl": rotate([2], "cl"),
    "rcr": rotate([3], "constant"), "rcr_one": rotate([3], "one"), "rcr_cl": rotate([3], "cl"),
    "rol_small": rotate([0, 1], "constant", (0, 1)), "rol_small_one": rotate([0, 1], "one", (0, 1)),
    "shift_small_cl": rotate([0, 1, 4, 5, 7], "cl", (0, 1)),
    "shift_any": rotate(range(8), "constant"), "shift_any_small": rotate(range(8), "constant", (0, 1)),
    "xlat": lambda r, regs: [0xD7], "xchg_small": small_exchange,
    "pcmpestrm": texts(0x60), "pcmpestri": texts(0x61), "pcmpistrm": texts(0x62), "pcmpistri": texts(0x63),
})
WHOLE.update({"half_" + n: halves(n) for n in "bits scan bswap cwd cmov imul lea shld".split()})
for n in "mov alu test one setcc shift extend xchg xadd".split():
    WHOLE["high_" + n] = high(n)
for i, n in enumerate("clc stc cmc cld std lahf sahf".split()):
    WHOLE[n] = lambda r, regs, code=[0xF8, 0xF9, 0xF5, 0xFC, 0xFD, 0x9F, 0x9E][i]: [code]


def instruction(r):
    if r.random() < 0.12:
        # Those that stop, or that make every later one stop or go downward, are rare.
        name = r.choice([n for n in WHOLE if n[:3] != "mm_"])
        if name not in ("popf", "std") or r.random() < 0.02:
            return WHOLE[name](r, None)
    if r.random() < 0.15:
        return packed(r)
    if r.random() < 0.2:
        return form(r, *r.choice(FORMS)[1:])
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
        target = not_bh(r.choice(FREE), size)
        if size == 3 and r.random() < 0.5:
            return rex(True, 0, target) + [0xB8 + (target & 7)] + immediate(r, 4 if NARROW else 8)
        n = 1 if size == 0 else 2 if size == 1 else 4
        return size_prefix(size) + rex(False, 0, target, size == 0) + [(0xB0 if size == 0 else 0xB8) + (target & 7)] + immediate(r, n)
    if kind == 10:  # lea with base, index, scale and four bytes
        s = r.choice([2, 3])
        base, index = r.randrange(16), r.randrange(16)
        if index == 4:
            index = 5
        prefix = 0x40 | (8 if s == 3 else 0) | (4 if reg & 8 else 0) | (2 if index & 8 else 0) | (1 if base & 8 else 0)
        return ([] if NARROW else [prefix]) + [0x8D, 0x84 | (reg & 7) << 3, r.randrange(4) << 6 | (index & 7) << 3 | (base & 7)] + immediate(r, 4)
    if kind == 11:  # movzx, movsx
        dest = r.choice([2, 3])
        source = r.choice([0, 1])
        op = r.choice([0xB6, 0xBE]) + source
        code = operand(r, source, reg, [0x0F, op], write=False)
        # The size prefix belongs to the source here; use REX.W for a destination of 64 bits.
        code = code[1:] if code[0] == 0x66 else code
        if dest == 3 and not NARROW:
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
        op = r.choice([0, 1, 2, 3, 4, 5, 7])
        if s < 2:
            if r.random() < 0.3:
                return operand(r, s, op, [0xD0 if s == 0 else 0xD1])
            return operand(r, s, op, [0xC0 if s == 0 else 0xC1], [r.randrange(1, 8 << s)])
        if r.random() < 0.3:
            return operand(r, s, op, [0xD1])
        return operand(r, s, op, [0xC1], [r.randrange(64)])
    if kind == 17:  # cbw, cwd and wider
        s = r.choice([1, 2, 3])
        return size_prefix(s) + (W if s == 3 else []) + [r.choice([0x98, 0x99])]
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
        first = (W if s == 3 else []) + ([0x99] if signed else [0x31, 0xD2])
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
        prefix = [0x66] + ([0x40 | (4 if x & 8 else 0) | (1 if y & 8 else 0)] if (x | y) & 8 and not NARROW else [])
        if r.random() < 0.3:
            return [0x66] + ([0x44] if x & 8 and not NARROW else []) + [0x0F, op, 0x43 | (x & 7) << 3, r.randrange(0, 0x70) & ~(15 if r.random() < 0.85 else 0)]
        return prefix + [0x0F, op, 0xC0 | (x & 7) << 3 | (y & 7)]
    if c == 2:
        return operand(r, r.choice([2, 3]), r.choice([0, 1, 2, 3, 4, 5, 7]), [0xD3])
    if c == 3:
        return operand(r, r.choice([2, 3]), reg, [0x0F, r.choice([0xBC, 0xBD])], write=False)
    if c == 4:
        return operand(r, r.choice([2, 3]), reg, [0x0F, 0xC1])
    if c == 5:
        return operand(r, 0, reg, [0x10])
    return [0xF0] + rex(True, reg, 0) + [0x01] + at_data(reg, r.randrange(0, 0x78) & ~7)


def narrow_only(r):
    """What only 32-bit code has: inc and dec of one byte, addresses in the code, FS (which is at DATA), calls and
    returns, pusha, decimal arithmetic, and pushes of segment registers."""
    g = r.choice(FREE)
    there = (r.randrange(0, 0xE00) & ~3).to_bytes(4, "little")
    here = (DATA + r.randrange(0, 0xE00)).to_bytes(4, "little")
    pushed = [0x68] + immediate(r, 4)
    return r.choice([
        lambda: [0x40 + g], lambda: [0x48 + g], lambda: [0x40 + g, 0x48 + r.choice(FREE)],
        lambda: r.choice([[], [0x66]]) + [r.choice([0xA0, 0xA1, 0xA2, 0xA3])] + list(here),
        lambda: [0x64, r.choice([0xA1, 0xA3])] + list(there), lambda: [0x64, r.choice([0x8B, 0x89, 0x03]), g << 3 | 5] + list(there),
        lambda: [r.choice([0x8B, 0x89, 0x03, 0x8D]), g << 3 | 5] + list(here), lambda: [0xC7, 5] + list(here) + immediate(r, 4),
        lambda: [0xFF, 0x35] + list(here) + [0x58 + g], lambda: pushed + [0x58 + g],
        # call past a jump to a ret, which comes back to the jump over it; the second takes its argument along.
        lambda: [0xE8, 2, 0, 0, 0, 0xEB, 1, 0xC3], lambda: pushed + [0xE8, 2, 0, 0, 0, 0xEB, 3, 0xC2, 4, 0],
        lambda: [0x60, 0x61], lambda: [r.choice([0x27, 0x2F, 0x37, 0x3F])], lambda: [0xD4, 10], lambda: [0xD5, 10], lambda: [0xD6],
        lambda: [r.choice([0x06, 0x0E, 0x16, 0x1E]), 0x58 + g], lambda: [0x9C, 0x58 + g], lambda: [0x55, 0x89, 0xE5, 0xC9],
    ])()


# x87 by name: the opcode, then ModRM's middle three bits for an operand in memory of so many bytes, or its whole byte, to
# which `i` adds the number of a register, and how many more registers are in use after it.
X87 = {name: (int(op, 16), kind, int(number, 16), int(size), int(change)) for name, op, kind, number, size, change in (line.split() for line in """
fld_m32 D9 m 0 4 1;fld_m64 DD m 0 8 1;fild_m16 DF m 0 2 1;fild_m32 DB m 0 4 1;fild_m64 DF m 5 8 1
fst_m32 D9 m 2 4 0;fstp_m32 D9 m 3 4 -1;fst_m64 DD m 2 8 0;fstp_m64 DD m 3 8 -1
fist_m16 DF m 2 2 0;fistp_m16 DF m 3 2 -1;fist_m32 DB m 2 4 0;fistp_m32 DB m 3 4 -1;fistp_m64 DF m 7 8 -1
fisttp_m16 DF m 1 2 -1;fisttp_m32 DB m 1 4 -1;fisttp_m64 DD m 1 8 -1
fnstcw D9 m 7 2 0;fnstsw_m16 DD m 7 2 0
fld D9 i C0 0 1;fxch D9 i C8 0 0;fst DD i D0 0 0;fstp DD i D8 0 -1
fchs D9 r E0 0 0;fabs D9 r E1 0 0;ftst D9 r E4 0 0;fld1 D9 r E8 0 1;fldz D9 r EE 0 1;fsqrt D9 r FA 0 0;frndint D9 r FC 0 0
fcom D8 i D0 0 0;fcomp D8 i D8 0 -1;fcompp DE r D9 0 -2;fucom DD i E0 0 0;fucomp DD i E8 0 -1;fucompp DA r E9 0 -2
fucomi DB i E8 0 0;fcomi DB i F0 0 0;fucomip DF i E8 0 -1;fcomip DF i F0 0 -1
fcmovb DA i C0 0 0;fcmove DA i C8 0 0;fcmovbe DA i D0 0 0;fcmovu DA i D8 0 0;fcmovnb DB i C0 0 0;fcmovne DB i C8 0 0;fcmovnbe DB i D0 0 0;fcmovnu DB i D8 0 0
fnstsw_ax DF r E0 0 0;fnclex DB r E2 0 0
""".strip().replace("\n", ";").split(";"))}
for digit, name in enumerate("fadd fmul fcom fcomp fsub fsubr fdiv fdivr".split()):
    for op, kind, size in ((0xD8, "m32", 4), (0xDC, "m64", 8), (0xDA, "i32", 4), (0xDE, "i16", 2)):
        X87[name + "_" + kind] = (op, "m", digit, size, -(digit == 3))
    if digit not in (2, 3):
        X87[name] = (0xD8, "i", 0xC0 + 8 * digit, 0, 0)
        X87[name + "_to"] = (0xDC, "i", 0xC0 + 8 * digit, 0, 0)
        X87[name + "p"] = (0xDE, "i", 0xC0 + 8 * digit, 0, -1)
# Those that have no template: with 80 bits, of angles, and some that only move the top.
X87_LEFT = {"fld_m80": (0xDB, "m", 5, 10, 1), "fstp_m80": (0xDB, "m", 7, 10, -1), "fldpi": (0xD9, "r", 0xEB, 0, 1), "fsin": (0xD9, "r", 0xFE, 0, 0),
            "fxam": (0xD9, "r", 0xE5, 0, 0), "ffree": (0xDD, "i", 0xC0, 0, 0), "fincstp": (0xD9, "r", 0xF7, 0, 0), "fninit": (0xDB, "r", 0xE3, 0, 0)}


# In 64-bit code: r9 and r12 as rbx, and r10 0, for addresses made of registers whose places x87's templates use.
OTHER_BASES = [0x49, 0x89, 0xD9, 0x49, 0x89, 0xDC, 0x41, 0xBA, 0, 0, 0, 0]


def x87(r, name, used=8, others=False):
    op, kind, number, size, _ = X87.get(name) or X87_LEFT[name]
    if kind == "m":
        disp = r.randrange(0, 0x70) & ~((size - 1 if size != 10 else 1) if r.random() < 0.9 else 0)
        # C1, bit 9 of the status word, isn't kept: and byte [ebx + disp + 1], FD.
        how = r.randrange(5) if others else 4
        first, tail = [([0x41], [1]), ([0x41], [4, 0x24]), ([0x42], [4, 0x13]), ([0x43], [4, 0x11]), ([], [3])][how]
        return first + [op, 0x40 | number << 3 | tail[0]] + tail[1:] + [disp] + ([0x80] + at_data(4, disp + 1) + [0xFD] if name == "fnstsw_m16" else [])
    if name == "fnstsw_ax":
        return [op, number, 0x80, 0xE4, 0xFD]
    return [op, number + (r.randrange(max(1, min(8, used))) if kind == "i" else 0)]


# MMX without a prefix: the opcode, and whether it has a constant.
MMX = {"mm_%s" % line.split()[0]: ([int(line.split()[1][i:i + 2], 16) for i in range(0, len(line.split()[1]), 2)], "i" in line.split()[2:]) for line in """
paddb FC;paddw FD;paddd FE;paddq D4;psubb F8;psubw F9;psubd FA;psubq FB;paddsb EC;paddsw ED;paddusb DC;paddusw DD;psubsb E8;psubsw E9
psubusb D8;psubusw D9;pand DB;pandn DF;por EB;pxor EF;pcmpeqb 74;pcmpeqw 75;pcmpeqd 76;pcmpgtb 64;pcmpgtw 65;pcmpgtd 66;pmullw D5;pmulhw E5
pmulhuw E4;pmuludq F4;pmaddwd F5;psadbw F6;pavgb E0;pavgw E3;pmaxsw EE;pmaxub DE;pminsw EA;pminub DA;packsswb 63;packssdw 6B;packuswb 67
punpcklbw 60;punpcklwd 61;punpckldq 62;punpckhbw 68;punpckhwd 69;punpckhdq 6A;psllw F1;pslld F2;psllq F3;psrlw D1;psrld D2;psrlq D3;psraw E1;psrad E2
pshufw 70 i;pshufb 3800;palignr 3A0F i;phaddw 3801;phaddd 3802;phaddsw 3803;phsubw 3805;phsubd 3806;phsubsw 3807;pmaddubsw 3804;pmulhrsw 380B
psignb 3808;psignw 3809;psignd 380A;pabsb 381C;pabsw 381D;pabsd 381E;movq 6F;movq_to 7F;movd 6E;movd_to 7E
""".strip().replace("\n", ";").split(";")}
MMX_SHIFTS = {"mm_%s_i" % n: (op, digit) for n, op, digit in [("psrlw", 0x71, 2), ("psraw", 0x71, 4), ("psllw", 0x71, 6), ("psrld", 0x72, 2), ("psrad", 0x72, 4),
              ("pslld", 0x72, 6), ("psrlq", 0x73, 2), ("psllq", 0x73, 6)]}
MMX_OTHERS = ["mm_emms", "mm_pmovmskb", "mm_movntq", "mm_movq2dq", "mm_movdq2q", "mm_pextrw", "mm_pinsrw"]
# Between floats in xmm registers and whole numbers in these: the prefix and the opcode.
MMX_FLOATS = {"mm_cvtpi2ps": ([], 0x2A), "mm_cvttps2pi": ([], 0x2C), "mm_cvtps2pi": ([], 0x2D), "mm_cvtpi2pd": ([0x66], 0x2A), "mm_cvttpd2pi": ([0x66], 0x2C), "mm_cvtpd2pi": ([0x66], 0x2D)}
MMX_OTHERS += list(MMX_FLOATS)


def mmx(r, name):
    count = [r.choice([0, 1, 4, 7, 8, 15, 16, 31, 32, 63, 64, 200, r.randrange(256)])]
    if name == "mm_emms":
        return [0x0F, 0x77]
    if name == "mm_pmovmskb":
        return [0x0F, 0xD7] + direct(r.choice([0, 1, 2, 5, 6, 7]), r.randrange(8))
    if name in ("mm_movq2dq", "mm_movdq2q"):
        return [0xF3 if name == "mm_movq2dq" else 0xF2, 0x0F, 0xD6] + direct(r.randrange(8), r.randrange(8))
    if name == "mm_pextrw":
        return [0x0F, 0xC5] + direct(r.choice([0, 1, 2, 5, 6, 7]), r.randrange(8)) + count
    if name == "mm_pinsrw":
        return [0x0F, 0xC4] + (at_data(r.randrange(8), r.randrange(0x70)) if r.random() < 0.4 else direct(r.randrange(8), r.choice([0, 1, 2, 5, 6, 7]))) + count
    if name == "mm_movntq":
        return [0x0F, 0xE7] + at_data(r.randrange(8), r.randrange(0x70))
    if name in MMX_FLOATS:
        prefix, opcode = MMX_FLOATS[name]
        place = r.randrange(0x70) & (~15 if r.random() < 0.9 else -1)
        return prefix + [0x0F, opcode] + (at_data(r.randrange(8), place) if r.random() < 0.4 else direct(r.randrange(8), r.randrange(8)))
    if name in MMX_SHIFTS:
        return [0x0F, MMX_SHIFTS[name][0]] + direct(MMX_SHIFTS[name][1], r.randrange(8)) + count
    opcode, constant = MMX[name]
    general = name.startswith("mm_movd")
    memory = r.random() < 0.35
    # Now and then all 64 bits of a register, or of memory.
    wide = [0x48] if general and not NARROW and r.random() < 0.4 else []
    tail = at_data(r.randrange(8), r.randrange(0x70)) if memory else direct(r.randrange(8), r.choice([0, 1, 2, 5, 6, 7]) if general else r.randrange(8))
    return wide + [0x0F] + opcode + tail + (count if constant else [])


def mmx_run(r):
    """MMX makes registers that x87 had emptied visible, and what those have isn't kept: so all are written first."""
    fill = [b for i in range(8) for b in [0x0F, 0x6E] + direct(i, r.choice([0, 1, 2, 3, 5, 6, 7]))]
    code = list(fill)
    for _ in range(r.randrange(2, 14)):
        k = r.random()
        code += mmx(r, "mm_emms") + fill if k < 0.05 else x87(r, r.choice(list(X87)), 8) + fill if k < 0.1 else mmx(r, r.choice(list(MMX) + list(MMX_SHIFTS) + MMX_OTHERS[1:]))
    return code + (mmx(r, "mm_emms") if r.random() < 0.6 else [])


def vex_forms():
    """The rows of `../tables.py` for instructions with a VEX prefix: map, prefix, flags, W, the other operand, opcode and
    `reg`, and whether a constant follows. Without gathers, whose addresses are random here, and what sets MXCSR."""
    text = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tables.py")).read()
    rows = lambda name: text.split(name + ' = """\n')[1].split('"""')[0].splitlines()
    forms = []
    for row in rows("SAME"):
        m, p, flags, *opcodes = row.split()
        for o in opcodes:
            o = int(o, 16)
            if (m, p, o) in (("1", "0", 0xAE), ("1", "1", 0xF7)):
                continue
            constant = m == "3" or m == "1" and o in (0x70, 0x71, 0x72, 0x73, 0xC2, 0xC4, 0xC5, 0xC6)
            forms.append((int(m), int(p), flags, "W" if "w" in flags and m != "2" else "0", "-", o, None, constant))
    for row in rows("NEW"):
        m, p, flags, w, kind, o, name, *fields = row.split()
        if name != "GATHER":
            o, _, digit = o.partition("/")
            forms.append((int(m), int(p), flags, w, kind, int(o, 16), int(digit) if digit else None, "imm=1" in fields))
    # FMA, which `../tables.py` counts out: packed ones, and from 0x99 on every second one of a single number.
    for o in range(0x96, 0xC0):
        if o & 15 >= 6:
            forms.append((2, 1, "iN" if o & 15 >= 9 and o & 1 else "xN", "W", "-", o, None, False))
    return forms


VEX = vex_forms()


def vex(r, it):
    m, p, flags, w, kind, opcode, digit, constant = it
    # Neither rbx nor rsp may change, so their numbers are left out everywhere.
    reg, rm, v = r.choice(FREE), r.choice(FREE), r.choice(FREE)
    if opcode in (0x71, 0x72, 0x73) and m == 1:
        digit = r.choice([2, 4, 6] if opcode != 0x73 else [2, 3, 6, 7])
    if digit is not None:
        reg = digit
    long = r.randrange(2) if flags[0] in "xi" else int(flags[0])
    wide = {"W": r.randrange(2) if not NARROW else 0, "-": r.randrange(2)}.get(w, 1 if w == "1" else 0)
    registers_only = "R" in flags or kind == "r" or "D" in flags and "w" not in flags or m == 1 and opcode in (0x50, 0xD7, 0xC5)
    # The forms with only memory, which look like others with registers.
    memory_only = kind == "m" or m == 1 and (opcode in (0x13, 0x17, 0x2B, 0xE7) or opcode in (0x12, 0x16) and p == 1 or opcode == 0xF0) or m == 2 and opcode == 0x2A
    memory = opcode != 0x77 and not registers_only and (memory_only or r.random() < 0.35)
    if opcode == 0x77:
        tail = []
    elif memory:
        disp = r.randrange(0, 0x78)
        tail = [0x40 | (reg & 7) << 3 | 3, disp & ~31 if r.random() < 0.7 else disp]
        rm = 0
    else:
        tail = direct(reg, rm)
    if "N" not in flags and "D" not in flags and not "R" in flags:
        v = 0
    low = (~v & 15) << 3 | long << 2 | p
    top = (0 if reg & 8 else 0x80) | 0x40 | (0 if rm & 8 else 0x20)
    head = [0xC5, top & 0x80 | low] if m == 1 and not wide and not rm & 8 and r.random() < 0.8 else [0xC4, top | m, wide << 7 | low]
    return head + [opcode] + tail + ([r.choice([0, 1, 0x1B, 0x4E, 0xE4, 0xFF, r.randrange(256), r.randrange(256)])] if constant else [])


# The instructions that came with AVX but have no VEX prefix: a prefix, an opcode, the kinds of operands and a constant.
BESIDE = [(p, [o], "r", False) for p in (0xF3, 0x66F3) for o in (0xBC, 0xBD)] + [(p, [0x38, o], "m", False) for p in (None, 0x66) for o in (0xF0, 0xF1)] \
    + [(0x66, [0x38, o], "x", False) for o in range(0xDB, 0xE0)] + [(0x66, [0x3A, o], "x", True) for o in (0x44, 0xDF)]


def beside(r, it):
    prefix, opcode, kind, constant = it
    first = [0x66] if prefix == 0x66F3 else []
    return first + sse(r, 0xF3 if first else prefix, opcode, r.choice(FREE), gpr_rm=kind == "r", w=kind != "x" and r.random() < 0.5, register_ok=kind != "m",
                       memory_ok=True, aligned=kind == "x", imm=[r.choice([0, 1, 0x10, 0x11, r.randrange(256)])] if constant else None)


def x87_run(r):
    """A few of them, with as many registers in use as each needs, but for one now and then."""
    others = not NARROW and r.random() < 0.5
    code, used = list(OTHER_BASES) if others else [], 2
    for _ in range(r.randrange(1, 14)):
        if r.random() < 0.04:
            # fldcw of one of the words that blocks.c has there, and fwait.
            code += [0xD9] + at_memory(5, 0x140 + 2 * r.randrange(16)) + [0x9B][:r.randrange(2)]
            continue
        name = r.choice(list(X87)) if r.random() < 0.98 else r.choice(list(X87_LEFT))
        change = (X87.get(name) or X87_LEFT[name])[4]
        if (not 0 <= used + change <= 7 or used < 1 and change < 1) and r.random() < 0.95:
            continue
        code += x87(r, name, used, others)
        if not NARROW and r.random() < 0.15:
            # r8 to r12 between them, which are to be there again: add r8, r9; mov r11, r12; lea r12, [r12]; xor r8, r11.
            code += r.choice([[0x4D, 0x01, 0xC8], [0x4D, 0x89, 0xE3], [0x4D, 0x8D, 0x24, 0x24], [0x4D, 0x31, 0xD8]])
        used += change
    return code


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


def frames(r, regs):
    """32-bit code that uses memory as compilers do, around registers that are near the end of a page: what the translator
    remembers of its checks has to be right for each access, for reads and for writes."""
    edges = [DATA - 0x1000, DATA, DATA + 0x1000]
    base = lambda: (r.choice(edges) + r.randrange(-0x60, 0x60)) & ~(3 if r.random() < 0.8 else 0)
    for b in (3, 4, 5, 6, 7):
        regs[b] = base() if r.random() < 0.9 else r.choice([CODE + 0x200, 0, 0xFFFFFFFC, DATA - 0x100000000 & 0xFFFFFFFF])
    near = lambda: r.choice([0, 4, 8, 12, -4, -8, -12, r.randrange(-128, 128)])

    def memory(reg, b, disp):
        k = r.random()
        if k < 0.08:
            return [reg << 3 | 5] + list(base().to_bytes(4, "little"))
        sib = [0x24] if b == 4 else []
        if k < 0.16:
            # With an index, of which nothing is remembered.
            return [0x44 | reg << 3, r.randrange(4) << 6 | r.choice([0, 1, 2]) << 3 | (b if b != 4 else 3), disp & 0xFF]
        if k < 0.3:
            return [0x80 | reg << 3 | b] + sib + list((disp & 0xFFFFFFFF).to_bytes(4, "little"))
        return [0x40 | reg << 3 | b] + sib + [disp & 0xFF]

    code = []
    for _ in range(r.randrange(3, 40)):
        b, d, disp = r.choice([3, 4, 4, 5, 5, 5, 6, 7]), r.randrange(3), near()
        code += r.choice([
            lambda: [0x8B] + memory(d, b, disp), lambda: [0x8B] + memory(d, b, disp), lambda: [0x89] + memory(d, b, disp),
            lambda: [0x89] + memory(d, b, disp), lambda: [0x01] + memory(d, b, disp), lambda: [0x3B] + memory(d, b, disp),
            lambda: [0x0F, r.choice([0xB6, 0xB7, 0xBE, 0xBF])] + memory(d, b, disp), lambda: [0x88] + memory(d, b, disp),
            lambda: [0x66, 0x89] + memory(d, b, disp), lambda: [0xC7] + memory(0, b, disp) + [1, 2, 3, 4],
            lambda: [0xDD] + memory(0, b, disp) + [0xDD] + memory(3, b, near()),
            lambda: [0xF3, 0x0F, 0x7F] + memory(d, b, disp), lambda: [0xF3, 0x0F, 0x6F] + memory(d, b, disp),
            # What moves a register: all ways that a template may, and others.
            lambda: [0x83, r.choice([0xC0, 0xE8]) | b, r.choice([4, 8, 0xFC, 1, 0x40])], lambda: [r.choice([0x40, 0x48]) | b],
            lambda: [0x8D] + memory(r.choice([3, 5, 6, 7]), b, disp), lambda: [0x8B, 0xC0 | r.choice([3, 5, 6, 7]) << 3 | b], lambda: [0x8B, 0xEC],
            lambda: [0x81, r.choice([0xC0, 0xE8]) | b] + list(r.choice([0x10, 0x1000, 0xFFFFFFF0]).to_bytes(4, "little")),
            lambda: [0x87, 0xC0 | b << 3 | d], lambda: [0x8B] + memory(b, b, disp), lambda: [0x0F, 0x44, 0xC0 | b << 3 | 5], lambda: [0xC1, 0xE0 | b, 1],
            lambda: [0x66, 0x83, 0xC0 | b, 4], lambda: [0xA5], lambda: [0xAB], lambda: [0x0F, 0xC1, 0xC0 | d << 3 | b], lambda: [0xF7, 0xD0 | b],
            # Runs of pushes and pops, enter's code and leave.
            lambda: [0x50 | r.randrange(8) for _ in range(r.randrange(1, 10))], lambda: [0x58 | r.choice([0, 1, 2, 3, 6, 7]) for _ in range(r.randrange(1, 10))],
            lambda: [0xFF] + memory(6, b, disp), lambda: [0x6A, 5, 0x68, 1, 2, 3, 4], lambda: [0x55, 0x8B, 0xEC, 0x83, 0xEC, r.randrange(0, 0x40, 4)],
            lambda: [0xC9], lambda: [0xE8, 0, 0, 0, 0], lambda: [0x9C, 0x9D], lambda: [0x90],
        ])()
    return code, []


def loads(r, regs=None):
    """Runs of vector reads from one register near the ends of the data's pages, as a DSP loop has them: vbroadcastss and vbroadcastsd,
    vbroadcastf128, vfmadd231ps and pd from memory, and movups between them, with adds to the register. The translator checks the pages
    of a run once, so the one that faults has to be the one that the interpreter finds."""
    if regs is not None:
        regs[6] = r.choice([DATA - 0x1000, DATA, DATA + 0x1000]) + r.randrange(-0x50, 0x20) & ~(3 if r.random() < 0.8 else 0)
    def vex3(long, opcode, reg, v, disp, wide=0, map_=2, prefix=1):
        return [0xC4, 0xE0 | map_, wide << 7 | (~v & 15) << 3 | long << 2 | prefix, opcode, 0x46 | (reg & 7) << 3, disp & 0xFF]
    near = lambda: r.choice([0, 4, 8, 12, 16, 20, 24, 28, 32, 48, -4, -8, -16, -32, r.randrange(-64, 64)])
    code = []
    for _ in range(r.randrange(2, 24)):
        d, v = r.randrange(8), r.randrange(8)
        code += r.choice([
            lambda: vex3(0, 0x18, d, 0, near()), lambda: vex3(0, 0x18, d, 0, near()), lambda: vex3(1, 0x18, d, 0, near()),
            lambda: vex3(1, 0x19, d, 0, near()), lambda: vex3(1, 0x1A, d, 0, near()),
            lambda: vex3(0, 0xB8, d, v, near()), lambda: vex3(0, 0xB8, d, v, near()), lambda: vex3(1, 0xB8, d, v, near()),
            lambda: vex3(0, 0xB8, d, v, near(), wide=1), lambda: vex3(0, 0xA8, d, v, near()), lambda: vex3(0, 0xB9, d, v, near()),
            lambda: [0x0F, 0x10, 0x46 | d << 3, near() & 0xFF],
            lambda: rex(True, 0, 6) + [0x83, 0xC6, r.choice([4, 8, 16, 32, 0xF0])],
        ])()
    return code


def halves(r, regs=None):
    """Instructions of 256 bits, from registers and from memory near the ends of the data's pages, between the scalar ones that
    count a loop's turns and SSE's that leave upper halves as they are. The translator keeps new upper halves in registers
    across all of them, so the one that faults, and the block's end, have to find them stored."""
    if regs is not None:
        regs[6] = r.choice([DATA - 0x1000, DATA, DATA + 0x1000]) + r.randrange(-0x60, 0x20) & ~(3 if r.random() < 0.8 else 0)
    near = lambda: r.choice([0, 32, -32, 64, -64, 16, r.randrange(-100, 100)]) & 0xFF

    def vex(opcode, d, v, memory, s=0, map_=1, prefix=0, long=1, wide=0):
        modrm = [0x46 | (d & 7) << 3, near()] if memory else [0xC0 | (d & 7) << 3 | (s & 7)]
        return [0xC4, 0xE0 | map_, wide << 7 | (~v & 15) << 3 | long << 2 | prefix, opcode] + modrm
    code = []
    for _ in range(r.randrange(3, 28)):
        d, v, s, m = r.randrange(8), r.randrange(8), r.randrange(8), r.random() < 0.45
        code += r.choice([
            lambda: vex(0x10, d, 0, m, s), lambda: vex(0x10, d, 0, True), lambda: vex(0x11, d, 0, True),
            lambda: vex(0x58, d, v, m, s), lambda: vex(0x59, d, v, m, s), lambda: vex(0x57, d, v, m, s), lambda: vex(0x5C, d, v, m, s, prefix=1),
            lambda: vex(0xB8, d, v, m, s, map_=2, prefix=1), lambda: vex(0xB8, d, v, m, s, map_=2, prefix=1, wide=1),
            lambda: vex(0xFE, d, v, m, s, prefix=1), lambda: vex(0xEF, d, v, m, s, prefix=1), lambda: vex(0x18, d, 0, True, map_=2, prefix=1),
            lambda: vex(0x58, d, v, m, s, long=0), lambda: vex(0x28, d, 0, False, s),
            lambda: [0x0F, 0x58, 0xC0 | d << 3 | s], lambda: [0x0F, 0x10, 0x46 | d << 3, near()],
            lambda: rex(True, 0, 6) + [0x83, 0xC6, r.choice([32, 0xE0, 16])], lambda: [0x83, 0xC0 | r.choice([0, 1, 2]), 1],
            lambda: rex(True, 0, 0) + [0x39, 0xC8], lambda: rex(True, 0, 0) + [0x8D, 0x40 | 1 << 3, 8],
            lambda: [0xC5, 0xF8, 0x77] if r.random() < 0.2 else [0x90],
        ])()
    return code


CONSTANTS = [0, 1, 2, 4, 5, 7, 8, 0x10, 0x18, 0x7F, 0x80, 0xFF, 0x100, 0xFFF, 0x1000, 0x1001, 0x7000, 0xFFFF, 0x10000, 0xFFF000, 0x1000000, 0x55555555, 0x0F0F0F0F, 0x3C3C3C3C,
             0x00FF00FF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFF0, 0xFFFFFFE8, 0xFFFFF000, 0xFFFFE000, 0xFFFFEFFF, 0xFF000000, 0x80000001, 0xFFFF0001]


def with_constant(r, op, size, reg, memory=False):
    """add to cmp, or test with 8 for `op`, of a register or memory and a constant, mostly one that arm64 has or nearly has."""
    reg = 3 if memory else not_bh(reg, size)
    value = r.choice(CONSTANTS) if r.random() < 0.8 else r.getrandbits(32)
    tail = at_data(op & 7 if op < 8 else 0, r.randrange(0, 0x70)) if memory else direct(op & 7 if op < 8 else 0, reg)
    start = size_prefix(size) + rex(size == 3, 0, reg, size == 0 and not memory and 4 <= reg <= 7 and r.random() < 0.7)
    if op < 8 and size and (value < 0x80 or value >= 0xFFFFFF80) and r.random() < 0.8:
        return start + [0x83] + tail + [value & 0xFF]
    return start + ([0xF6 if size == 0 else 0xF7] if op == 8 else [0x80 if size == 0 else 0x81]) + tail + list(value.to_bytes(4, "little"))[:[1, 2, 4, 4][size]]


def compared(r, regs=None):
    """An instruction that sets the flags, a conditional jump on them, mostly at once, and on both of its ways moves and one that sets
    them again, mostly: then nothing but the jump sees them."""
    def sets():
        size, k, d = pick_size(r) if r.random() < 0.8 else 0, r.random(), r.choice(FREE)
        if k < 0.35:
            return with_constant(r, r.choice([0, 1, 4, 5, 6, 7, 7, 7, 8]), size, d, r.random() < 0.2)
        if k < 0.5:
            s = d if r.random() < 0.6 else r.choice(FREE)
            s, d = not_bh(s, size), not_bh(d, size)
            return size_prefix(size) + rex(size == 3, s, d, size == 0 and r.random() < 0.7) + [0x84 if size == 0 else 0x85] + direct(s, d)
        if k < 0.6:
            size = max(size, 2)
            return rex(size == 3, 0, d) + ([0xFF] + direct(r.randrange(2), d) if r.random() < 0.8 else [0xF7] + direct(3, d))
        if k < 0.65:
            return size_prefix(size) + rex(size == 3, 0, 3) + [0xFE if size == 0 else 0xFF] + at_data(r.randrange(2), r.randrange(0, 0x70))
        return operand(r, size, r.choice(FREE), [r.choice([0, 1, 4, 5, 6, 7, 7, 7]) * 8 + (0 if size == 0 else 1) + (2 if r.random() < 0.3 else 0)])

    def moves(most, memory):
        code = []
        for _ in range(r.randrange(most)):
            a, b = r.choice(FREE), r.choice(FREE)
            k = r.randrange(7 if memory else 4)
            code += rex(True, a, b) + [0x89] + direct(a, b) if k == 0 else rex(False, a, b) + [0x8B] + direct(a, b) if k == 1 \
                else rex(False, a, b, True) + [0x0F, 0xB6] + direct(a, b if not NARROW else b & 3) if k == 2 else rex(True, a, b) + [0x8D] + ([0x40 | (a & 7) << 3 | (b & 7), 9] if b & 7 != 4 else [0x44 | (a & 7) << 3, 0x24, 9]) if k == 3 \
                else rex(True, a, 3) + [0x8B] + at_data(a, r.randrange(0, 0x70)) if k == 4 else rex(True, a, 3) + [0x89] + at_data(a, r.randrange(0, 0x70)) if k == 5 else [0x50 | a & 7, 0x58 | b & 3 & ~1]
        return code

    def way():
        # Or one that sees them.
        return moves(4, True) + (scalar_float(r) if r.random() < 0.2 else []) + (sets() if r.random() < 0.85 else rex(False, 0, 0) + [0x0F, 0x90 + r.randrange(16)] + direct(0, r.randrange(3)) if r.random() < 0.7 else [0x9C, 0x58])
    if regs is not None and r.random() < 0.5:
        for i in FREE:
            regs[i] = r.choice([0, 1, 2, 0xFF, 0x80, 0x7FFFFFFF, 0x80000000, (1 << 63) - 1, 1 << 63, (1 << 64) - 1, r.getrandbits(8)])
    one, two = way(), way()
    return sets() + (moves(3, False) if r.random() < 0.3 else []) + [0x70 + r.randrange(16), len(one)] + one + two


def copies(r, regs=None):
    """Runs of what only calculates, among few registers: copies, shifts and rotations of them, what uses both, and now and then
    something that may leave the block or fault. The translator lets copies and shifts wait for what uses them."""
    some = r.sample(FREE, r.randrange(2, 5))
    code = []
    for _ in range(r.randrange(4, 30)):
        a, b, wide, k = r.choice(some), r.choice(some), r.random() < 0.7, r.random()
        if k < 0.3:
            code += rex(wide, a, b) + [0x89] + direct(a, b)
        elif k < 0.55:
            by = r.choice([1, 2, 3, 4, 5, 7, 8, 13, 31, 32, 33, 40, 63])
            how = r.choice([0, 1, 4, 5, 7, 4, 5, 7])
            code += rex(wide, 0, b) + ([0xD1] + direct(how, b) if by == 1 else [0xC1] + direct(how, b) + [by])
        elif k < 0.8:
            code += rex(wide, a, b) + [r.choice([0, 1, 4, 5, 6]) * 8 + r.choice([1, 3])] + direct(a, b)
        elif k < 0.85:
            code += rex(wide, a, b) + [0x0F, 0xAF] + direct(a, b)
        elif k < 0.89:
            code += rex(wide, 0, b) + [0x83] + direct(r.choice([0, 1, 4, 5, 6]), b) + [r.randrange(256)]
        elif k < 0.95:
            # lea with a base alone, with a displacement or an index.
            code += rex(wide, a, b) + [0x8D] + ([0x44 | (a & 7) << 3, 0x24, r.choice([0, 9])] if b & 7 == 4 else [0x40 | (a & 7) << 3 | b & 7, r.choice([0, 0, 9])])
        elif k < 0.98:
            code += rex(wide, a, b, True) + [0x0F, r.choice([0xB6, 0xB7, 0xBE, 0xBF])] + direct(a, b if not NARROW else b & 3)
        elif k < 0.99:
            code += [0x90]
        else:
            code += rex(True, a, 3) + [r.choice([0x89, 0x8B])] + at_data(a, r.randrange(0, 0x70))
        if r.random() < 0.05:
            code += compared(r)
    return code


def kept(r, regs=None):
    """Loads of what the code stored just before, of all sizes and by registers that point near each other, with what may be between:
    stores over all or part of it, other values in the register that was stored or that has the address, and jumps."""
    bases = [3, 3, 3, 5, 6]
    if regs is not None:
        for b in (5, 6):
            regs[b] = DATA + r.randrange(0, 0x40, 4) if r.random() < 0.9 else r.choice([DATA + 0xFD0, CODE + 0x100])
    offsets = [r.randrange(0, 0x30)] + [r.randrange(0, 0x30, 8)] * 2
    data = lambda: r.choice([0, 1, 2, 7, 6] if NARROW else [0, 1, 2, 7, 8, 9, 12])

    def at(reg, b, imm=()):
        disp = r.choice(offsets) + r.choice([0] * 12 + [1, 2, 4, 8, -8])
        return ([0x40 | (reg & 7) << 3 | b, disp & 0xFF] if r.random() < 0.8 else [0x80 | (reg & 7) << 3 | b] + list((disp & 0xFFFFFFFF).to_bytes(4, "little"))) + list(imm)

    def move(opcode, size, b):
        d = not_bh(data(), size)
        return size_prefix(size) + rex(size == 3, d, b, size == 0 and 4 <= d <= 7) + [opcode - (size == 0)] + at(d, b)

    code = []
    for _ in range(r.randrange(4, 30)):
        b, size, k = r.choice(bases), r.choice([0, 1, 2, 2, 3, 3, 3]), r.random()
        if k < 0.27:
            code += move(0x89, size, b)
        elif k < 0.54:
            code += move(0x8B, size, b)
        elif k < 0.6:
            code += move(r.choice([0x01, 0x03, 0x29, 0x31, 0x33, 0x39, 0x3B]), size, b)
        elif k < 0.65:
            d = data()
            code += rex(size == 3, d, b) + [0x0F, r.choice([0xB6, 0xB7, 0xBE, 0xBF])] + at(d, b)
        elif k < 0.69:
            code += size_prefix(size) + rex(size == 3, 0, b) + [0xFE + (size != 0)] + at(r.randrange(2), b)
        elif k < 0.73:
            code += size_prefix(size) + rex(size == 3, 0, b) + [0xC6 + (size != 0)] + at(0, b, [r.getrandbits(8) for _ in range([1, 2, 4, 4][size])])
        elif k < 0.79:
            # movups, movdqu, movss and movsd, either way.
            code += r.choice([[0x0F, 0x10], [0x0F, 0x11], [0xF3, 0x0F, 0x7F], [0xF3, 0x0F, 0x11], [0xF2, 0x0F, 0x11], [0xF3, 0x0F, 0x10]]) + at(r.randrange(4), b)
        elif k < 0.87:
            code += with_constant(r, r.choice([0, 1, 4, 5, 6]), r.choice([size, 3 - NARROW]), r.choice([data(), data(), b]))
        elif k < 0.91:
            a, c = r.choice([data(), b]), data()
            code += rex(True, a, c) + [r.choice([0x89, 0x8B, 0x87])] + direct(a, c)
        elif k < 0.94:
            code += r.choice([[0x50 | r.choice([0, 1, 2, b])], [0x58 | r.choice([0, 1, 2])], rex(True, 0, 4) + [0x89, 0x44, 0x24, 8], rex(True, 1, 4) + [0x8B, 0x4C, 0x24, 8]])
        elif k < 0.96:
            code += r.choice([[0x0F, 0xAE, 0xF0], [0xF0] + rex(size == 3, 0, b) + [0x01] + at(0, b), rex(size == 3, 1, b) + [0x87] + at(1, b)])
        elif k < 0.98:
            jump = move(r.choice([0x89, 0x8B]), size, b)
            code += [0x70 + r.randrange(16), len(jump)] + jump
        else:
            code += instruction(r)
    return code


def within(r, regs=None):
    """A loop that calls small functions, which the translator has within the block of the call: flags are set in one and seen after
    its return or the other way round, some write memory, and a few the address that they return to."""
    def small():
        k, d, size = r.random(), r.choice(FREE), pick_size(r)
        if k < 0.3:
            return with_constant(r, r.choice([0, 1, 2, 3, 4, 5, 6, 7, 8]), size, d, r.random() < 0.2)
        if k < 0.45:
            return operand(r, size, d, [r.randrange(8) * 8 + (0 if size == 0 else 1) + (2 if r.random() < 0.5 else 0)])
        if k < 0.55:
            return rex(True, d, 3) + [r.choice([0x89, 0x8B, 0x8B])] + at_data(d, r.randrange(0, 0x68))
        if k < 0.6:
            # mov reg, [rsp + 4 or 8], as functions of 32-bit code get what they are given.
            return rex(True, d, 4) + [0x8B, 0x44 | (d & 7) << 3, 0x24, r.choice([0, 4, 8])]
        if k < 0.68:
            return rex(False, 0, 0) + [0x0F, 0x90 + r.randrange(16)] + direct(0, r.randrange(3))
        if k < 0.74:
            return rex(True, d, r.choice(FREE)) + [0x0F, 0x40 + r.randrange(16)] + direct(d, r.choice([0, 1, 2]))
        if k < 0.76:
            # add byte [rsp], 1: it returns past the nop after its call.
            return [0x80, 0x04, 0x24, 1]
        return instruction(r)

    def function():
        code = []
        for _ in range(r.randrange(1, 6)):
            one = small()
            if len(one) <= 10:
                code += one
        return code + (r.choice([[0xC3], [0xC3], [0xC2, 8, 0]]))
    functions = [function(), function()]
    if functions[0][-1] == 0 or functions[1][-1] == 0:
        functions = [f if f[-1] == 0 else f[:-1] + [0xC2, 8, 0] for f in functions]
    clean = functions[0][-1] == 0
    # mov dword [rbx + 0x78], turns. What the code before it does with the stack is made good by the push.
    code = [0xC7, 0x43, 0x78, r.randrange(1, 9), 0, 0, 0]
    start, calls = len(code), []
    for _ in range(r.randrange(1, 4)):
        if r.random() < 0.6:
            code += compared(r)
        elif r.random() < 0.5:
            code += copies(r)[:0] + instruction(r)
        if clean:
            code += [0x50] * (2 if NARROW else 1)
        if r.random() < 0.4:
            code += with_constant(r, r.choice([0, 5, 7, 8]), pick_size(r), r.choice(FREE))
        calls.append((len(code), r.randrange(2) if r.random() < 0.3 else 0))
        code += [0xE8, 0, 0, 0, 0, 0x90]
        if r.random() < 0.5:
            code += [0x70 + r.randrange(16), 2, 0x89, 0xC8] if r.random() < 0.5 else rex(False, 0, 0) + [0x0F, 0x90 + r.randrange(16)] + direct(0, r.randrange(3))
    # sub dword [rbx + 0x78], 1; jnz to the start of the loop
    code += [0x83, 0x6B, 0x78, 1]
    code += [0x0F, 0x85] + list((start - len(code) - 6 & 0xFFFFFFFF).to_bytes(4, "little")) + [0xCC]
    places = [len(code), len(code) + len(functions[0])]
    code += functions[0] + functions[1]
    for at, which in calls:
        code[at + 1:at + 5] = list((places[which] - at - 5 & 0xFFFFFFFF).to_bytes(4, "little"))
    return code


def shuffles():
    """Every constant of shufps, shufpd, pshufd, pshuflw and pshufhw and of their forms with three registers, with the registers alike and not."""
    for d, a, b in ((0, 0, 1), (0, 0, 0), (2, 3, 4), (2, 3, 2), (2, 2, 3), (2, 3, 3)):
        for how in range(256):
            code = [] if d != a else rex(False, d, b) + [0x0F, 0xC6] + direct(d, b) + [how]
            code += [0xC5, 0x80 | (~a & 15) << 3, 0xC6] + direct(d, b) + [how] + [0xC5, 0x80 | (~a & 15) << 3 | 4, 0xC6] + direct(d, b) + [how]
            if a == 0 or d != a:
                code += [0xC5, 0x80 | (~a & 15) << 3 | 1, 0xC6] + direct(d, b) + [how & 3]
                for prefix in (0x66, 0xF2, 0xF3):
                    code += [prefix, 0x0F, 0x70] + direct(d, b) + [how] + [prefix, 0x0F, 0x70] + direct(5, d) + [how ^ 0x1B]
            yield code


def run(r):
    parts = [compared(r) if r.random() < 0.12 else x87_run(r) if r.random() < (0.2 if NARROW else 0.1) else mmx_run(r) if r.random() < (0.1 if NARROW else 0.05) else (narrow_only(r) if NARROW else addressing(r)) if r.random() < (0.3 if NARROW else 0.1) else vex(r, r.choice(VEX)) if r.random() < 0.2 else beside(r, r.choice(BESIDE)) if r.random() < 0.03 else instruction(r) for _ in range(r.randrange(4, 40))]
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
    WHOLE.update({n: lambda r, regs, n=n: x87(r, n) for n in X87})
    WHOLE.update({n: lambda r, regs, n=n: mmx(r, n) for n in list(MMX) + list(MMX_SHIFTS) + MMX_OTHERS})
    WHOLE.update({"vex%d.%d.%02x%s.%s" % (it[0], it[1], it[5], "" if it[6] is None else "/%d" % it[6], it[2]): lambda r, regs, it=it: vex(r, it) for it in VEX})
    WHOLE.update({"beside%x.%s" % (it[0] or 0, bytes(it[1]).hex()): lambda r, regs, it=it: beside(r, it) for it in BESIDE})
    WHOLE.update({"compared": lambda r, regs: compared(r, regs) + compared(r) + compared(r), "copies": copies, "within": within, "kept": kept, "loads": lambda r, regs: loads(r, regs), "halves": lambda r, regs: halves(r, regs)})
    count, seed = int(sys.argv[1]), int(sys.argv[2])
    r = random.Random(seed)
    each = [None] * count if len(sys.argv) < 4 else [[sys.argv[3]]] * count if sys.argv[3] in ("frames", "compared", "copies", "within", "kept", "loads", "halves") else [f for f in FORMS + [[n] for n in WHOLE] for _ in range(count)]
    if sys.argv[3:] == ["shuffles"]:
        for code in shuffles():
            print("".join("%02x" % b for b in code + [0xCC]), " ".join("%x" % v for v in [0, 0, 0, DATA, DATA + 0xF00] + [0] * 11), "202")
        return
    for name in each:
        regs = [r.choice([r.getrandbits(64), r.getrandbits(8), r.getrandbits(32), 0, 1, (1 << 63), (1 << 64) - 1]) for _ in range(16)]
        regs[3] = DATA
        regs[4] = DATA + 0xF00
        if name is None:
            code, sites = run(r)
        elif name[0] == "frames":
            code, sites = frames(r, regs)
            code, name = code + [0xCC], None
        elif name[0] in ("compared", "copies", "within", "kept", "loads", "halves") and sys.argv[3] == name[0]:
            code, sites, name = WHOLE[name[0]](r, regs) + [0xCC], [], None
        else:
            code, sites = (WHOLE[name[0]](r, regs) if name[0] in WHOLE else form(r, *name[1:])) + [0xCC], []
        flags = 0x202 | (r.getrandbits(12) & 0x8D5) | (0x400 if r.random() < 0.02 else 0)
        if NARROW:
            regs = [v & 0xFFFFFFFF if i < 8 else 0 for i, v in enumerate(regs)]
        # The places of addresses of 64 bits, which a loader would move with the image.
        moves = " r" + ",".join("%x" % s for s in sites) if sites else "" if name is None else " =" + name[0]
        print("".join("%02x" % b for b in code), " ".join("%x" % v for v in regs), "%x" % flags + moves)


main()
