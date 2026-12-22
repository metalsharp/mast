# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# blocks.py COUNT SEED [each]: random runs of instructions for blocks.c, one a line: the code in hexadecimal, then the
# sixteen registers and RFLAGS. rbx points at the data and rsp into it, and neither changes but as a stack. Short
# jumps skip ahead within a run, and some instructions are ones that the translator leaves to the interpreter. With
# `each`, every line has one instruction and its name, COUNT for each form that FORMS and WHOLE have, and now and then
# others after it that show what it did.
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
        rm = r.choice(FREE) if gpr_rm else r.randrange(16)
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
        regs[3] = r.choice([CODE + 0x100, DATA + 0xF90, 0x900000000])
    return r.randrange(0, 0x70) & ~((1 << size) - 1 if r.random() < 0.6 else 0)


def modrm(r, size, reg, opcode, imm=(), memory=None, regs=None, prefix=()):
    """`operand` with a choice of memory (True), registers (False) or either, and prefixes ahead of REX."""
    memory = r.random() < 0.5 if memory is None else memory
    rm = 3 if memory else r.choice(FREE)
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
            [0x48] if size == 3 else []) + [opcode + (1 if size else 0)]
        count = r.choice([0, 1, 2, 3, 7, r.randrange(40), r.randrange(300), r.randrange(0x1200) >> size])
        rsi = DATA - 0x1000 + r.randrange(0, 0x1F00)
        rdi = r.choice([DATA - 0x1000 + r.randrange(0, 0x1F00), rsi + r.randrange(-40, 70), DATA - 0x800 + r.randrange(16)])
        if r.random() < 0.5:
            rsi, rdi = rsi & ~7, rdi & ~7
        rdi = max(DATA - 0x1000, rdi)
        if regs is None:
            whole = lambda g, v: rex(True, 0, g) + [0xB8 + g] + list(v.to_bytes(8, "little"))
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
        return [opcode, 3, 0x41, 0xFF, 0xC0]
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
        return modrm(r, size, op, [opcode], [r.choice([1, 2, 9, 17, 18, 31, r.randrange(1, 64)])] if how == "constant" else [], regs=regs)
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
                lengths += [0x48, 0xC7, 0xC0 + g] + list((n & 0xFF if n < 1 << 31 else 0x80000000).to_bytes(4, "little"))
        return lengths + sse(r, 0x66, [0x3A, opcode], r.randrange(16), w=wide, imm=[r.randrange(128) if r.random() < 0.9 else r.randrange(256)])
    return make


def small_exchange(r, regs):
    size, reg = r.randrange(2), r.choice(FREE)
    return modrm(r, size, reg, [0x86 + size], memory=False)


def leave(r, regs):
    if regs is None:
        return [0x55, 0x48, 0x89, 0xE5, 0xC9]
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
    "xlat": lambda r, regs: [0xD7], "xchg_small": small_exchange,
    "pcmpestrm": texts(0x60), "pcmpestri": texts(0x61), "pcmpistrm": texts(0x62), "pcmpistri": texts(0x63),
})
for n in "mov alu test one setcc shift extend xchg".split():
    WHOLE["high_" + n] = high(n)
for i, n in enumerate("clc stc cmc cld std lahf sahf".split()):
    WHOLE[n] = lambda r, regs, code=[0xF8, 0xF9, 0xF5, 0xFC, 0xFD, 0x9F, 0x9E][i]: [code]


def instruction(r):
    if r.random() < 0.12:
        # Those that stop, or that make every later one stop or go downward, are rare.
        name = r.choice(list(WHOLE))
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
        return operand(r, r.choice([2, 3]), r.choice([0, 1, 2, 3, 4, 5, 7]), [0xD3])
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
    each = [None] * count if len(sys.argv) < 4 else [f for f in FORMS + [[n] for n in WHOLE] for _ in range(count)]
    for name in each:
        regs = [r.choice([r.getrandbits(64), r.getrandbits(8), r.getrandbits(32), 0, 1, (1 << 63), (1 << 64) - 1]) for _ in range(16)]
        regs[3] = DATA
        regs[4] = DATA + 0xF00
        if name is None:
            code, sites = run(r)
        else:
            code, sites = (WHOLE[name[0]](r, regs) if name[0] in WHOLE else form(r, *name[1:])) + [0xCC], []
        flags = 0x202 | (r.getrandbits(12) & 0x8D5) | (0x400 if r.random() < 0.02 else 0)
        # The places of addresses of 64 bits, which a loader would move with the image.
        moves = " r" + ",".join("%x" % s for s in sites) if sites else "" if name is None else " =" + name[0]
        print("".join("%02x" % b for b in code), " ".join("%x" % v for v in regs), "%x" % flags + moves)


main()
