#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

"""cases.py PROBE COUNT SEED [ONLY]: random tests of each instruction form that the tables have, as lines for the
model's `oracle` and for `cases.c`. COUNT is how many per form and prefix. ONLY leaves only the operations whose
names start with it. With NARROW set in the environment PROBE has the forms of 32-bit code, and so are the tests."""

import os
import random
import sys

sys.path.insert(0, __file__.rsplit("/", 2)[0])
import tables

NARROW = "NARROW" in os.environ
GIVEN = 0x40003800 if NARROW else 0x800003800
TOP = 2**32 if NARROW else 2**64
# What FS and GS add.
BASES = {None: 0, 0x64: GIVEN - 0x800 if NARROW else 0x40, 0x65: 0x20}
# What only the dispatcher can finish, or what the interpreter lacks. FXSAVE needs more memory.
ELSEWHERE = {"UNSUPPORTED", "SYSCALL", "INT", "INT1", "INT3", "CPUID", "RDTSC", "SEG_LOAD", "SEG_STORE",
             "FXSAVE", "FXRSTOR", "SYSTEM_STORE"} - ({"SEG_LOAD", "SEG_STORE"} if NARROW else set())
# IRET asks the model for more than its `finish` has.
SKIPPED = {"NARROW_IRET"}


def selector(r, op, segment):
    """One that a 32-bit program may load, or that it may not. The interpreter refuses to give FS the segment of the
    others, and them that of FS, and to go to 64-bit code, which the model does."""
    if op.endswith("_FAR") and op != "NARROW_LOAD_FAR":
        return r.choice([0x23] * 9 + [0, 0x2B, 0x53, 0x20B])
    if segment == "fs":
        return r.choice([0x53, 0x53, 0x53, 0, 0x63])
    return r.choice([0x2B, 0x2B, 0x2B, 0x23, 0, 0x63])


FLOATS = [0, 1, 2, 0x007FFFFF, 0x00800000, 0x00800001, 0x3F800000, 0x7F7FFFFF, 0x7F800000, 0x7F800001, 0x7FC00000,
          0x7FFFFFFF, 0x4B000000, 0x4F000000, 0x5F000000, 0x3F000000, 0x3EFFFFFF, 0x33800000, 0x40490FDB]
DOUBLES = [0, 1, 2, 0x000FFFFFFFFFFFFF, 0x0010000000000000, 0x0010000000000001, 0x3FF0000000000000, 0x7FEFFFFFFFFFFFFF,
           0x7FF0000000000000, 0x7FF0000000000001, 0x7FF8000000000000, 0x7FFFFFFFFFFFFFFF, 0x41E0000000000000,
           0x43E0000000000000, 0x3FE0000000000000, 0x36A0000000000000, 0x3690000000000000, 0x47EFFFFFE0000000,
           0x380FFFFFE0000000, 0x400921FB54442D18]


def general(r):
    kind = r.randrange(8)
    if kind < 3:
        return r.getrandbits(64)
    if kind == 3:
        return r.choice([0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 2**63 - 1, 2**63, 2**64 - 1])
    if kind == 4:
        return r.randrange(0, 70)
    if kind == 5:
        return (1 << 64) - r.randrange(1, 70)
    return r.getrandbits(r.randrange(1, 65))


def lanes(r, floating):
    """16 bytes, as numbers that are interesting in some way."""
    kind = r.randrange(6) if floating else r.randrange(3)
    if kind == 0:
        return r.getrandbits(128)
    if kind == 1:
        return sum(r.choice([0, 1, 0x7F, 0x80, 0xFF, r.getrandbits(8)]) << (8 * i) for i in range(16))
    if kind == 2:
        return sum(general(r) << (64 * i) for i in range(2))
    if kind in (3, 4):
        bits, special, fraction, bias = (32, FLOATS, 23, 127) if kind == 3 else (64, DOUBLES, 52, 1023)
        value = 0
        for i in range(128 // bits):
            if r.random() < 0.4:
                x = r.choice(special)
            elif r.random() < 0.3:
                x = r.randrange(1, 4 << fraction)
            else:
                x = (bias + r.randrange(-30, 70)) << fraction | r.getrandbits(fraction) & (-1 << r.randrange(fraction))
            value |= (x | r.getrandbits(1) << (bits - 1)) << (bits * i)
        return value
    # Two lanes that nearly cancel, or nearly tie.
    x = (1023 + r.randrange(-3, 3)) << 52 | r.getrandbits(52)
    return x | (x ^ r.choice([0, 1, 1 << 63, 1 << 52])) << 64


def extended(r):
    """80 bits, as a number that is interesting in some way."""
    kind = r.randrange(16)
    sign = r.getrandbits(1) << 79
    if kind < 2:
        return sign | r.choice([0, 1, 1 << 62, (1 << 63) - 1, 1 << 63, 1 << 64 | 1 << 63, 0x3FFF << 64 | 1 << 63, 0x7FFF << 64 | 1 << 63,
                                0x7FFF << 64 | 3 << 62, 0x7FFF << 64 | 5 << 61, 0x7FFE << 64 | (1 << 64) - 1, 0x3FFF << 64, 0x7FFF << 64,
                                0x3FFE << 64 | 1 << 63, 0x403E << 64 | 1 << 63, 0x403D << 64 | (1 << 64) - 1])
    if kind == 2:
        return r.getrandbits(80)
    if kind == 3:
        return sign | r.getrandbits(r.randrange(1, 64))
    mant = 1 << 63 | r.getrandbits(63) & (-1 << r.randrange(63))
    if kind == 4:
        e = r.choice([r.randrange(1, 80), 0x7FFE - r.randrange(80)])
    elif kind < 8:
        e = 0x3FFF + r.randrange(-3, 3)
    elif kind == 8:
        e = 0x3FFF + r.randrange(-1100, 1100)
    else:
        e = 0x3FFF + r.randrange(-70, 70)
    return sign | e << 64 | mant


def stack(r):
    """The state of x87: the control and status words, which registers are in use, and all eight."""
    usual = r.random() < 0.6
    control = 0x37F if usual else 0x40 | r.getrandbits(4) << 8 | r.choice([0x3F, 0x3F, r.getrandbits(6)])
    if control >> 8 & 3 == 1:
        control |= 0x200
    raised = r.getrandbits(6) if r.random() < 0.3 else 0
    if r.random() < 0.9:
        raised &= control
    status = r.getrandbits(3) << 11 | r.getrandbits(3) << 8 | r.getrandbits(1) << 14 | raised
    return [control, status, 0xFF if r.random() < 0.85 else r.getrandbits(8)] + [extended(r) for _ in range(8)]


def address(r, digit, target, regs, short):
    """The ModRM byte and what follows it for memory at `target`, in any form that 32-bit code has. It changes `regs`."""
    mode = r.randrange(3)
    if short:
        rm = r.randrange(8)
        used = [(3, 6), (3, 7), (5, 6), (5, 7), (6,), (7,), (5,), (3,)][rm] if (mode, rm) != (0, 6) else ()
        count = 2 if (mode, rm) == (0, 6) else mode
        offset = r.getrandbits(8 * count) if count else 0
        if count == 1 and offset > 127:
            offset -= 256
        if not used:
            offset = target
        else:
            regs[used[0]] = regs[used[0]] & 0xFFFF0000 | (target - offset - sum(regs[it] for it in used[1:])) % 2**16
        return [mode << 6 | digit << 3 | rm] + list((offset % 2**(8 * count)).to_bytes(count, "little"))
    rm = r.randrange(8)
    tail, used, scale = [mode << 6 | digit << 3 | rm], (rm,), 0
    if rm == 4:
        base, index, scale = r.randrange(8), r.randrange(8), r.randrange(4)
        tail.append(scale << 6 | index << 3 | base)
        used = (base, index)
    count = [0, 1, 4][mode]
    if mode == 0 and used[0] == 5:
        count, used = 4, (None,) + used[1:]
    offset = (r.getrandbits(8 * count) if count else 0)
    if count == 1 and offset > 127:
        offset -= 256
    moved = regs[used[1]] << scale if len(used) > 1 and used[1] != 4 else 0
    if used[0] is None:
        offset = target - moved
    elif len(used) > 1 and used[1] == used[0] != 4:
        # The same register twice: only its scale of 1 reaches any address.
        tail[-1], moved = 4 << 3 | used[0], 0
        regs[used[0]] = (target - offset) % 2**32
    else:
        regs[used[0]] = (target - moved - offset) % 2**32
    return tail + list((offset % 2**(8 * count)).to_bytes(count, "little"))


def forms(path):
    table = {}
    for it in tables.entries(path, NARROW):
        if it.valid:
            table.setdefault((it.map, it.opcode, it.pfx), []).append(it)
    return table


def main():
    r = random.Random(int(sys.argv[3]))
    out = []
    for (map, opcode, pfx), rows in sorted(forms(sys.argv[1]).items()):
        for _ in range(int(sys.argv[2])):
            form = r.choice(rows)
            digit, register, w, fields = form.digit, form.register, form.w, form.fields
            op = fields["op"]
            if fields.get("mmx"):
                op = "MMX_" + op
            if op == "NARROW":
                op += "_" + tables.NARROW[fields["sub"]]
            if op in ELSEWHERE or op in SKIPPED or len(sys.argv) > 4 and not op.startswith(sys.argv[4]):
                continue
            # The model's processor has no LZCNT and TZCNT, and takes them for BSR and BSF. tests/translator/avx.c has them.
            if op == "SCAN" and pfx in (2, 4):
                continue
            floating = op.startswith("F") or op.startswith("INT_TO")
            regs = [general(r) % TOP if i < 8 or not NARROW else 0 for i in range(16)]
            regs[4] = GIVEN + r.choice([16, 24, 32, 40, 48])
            rex = w << 3 | r.getrandbits(3)
            if r.random() < 0.3 and not w or NARROW:
                rex = None
            extra = rex or 0
            target = GIVEN + (r.randrange(0, 4) * 16 if r.random() < 0.85 else r.randrange(0, 50))
            if r.random() < 0.02:
                target += 0x100000
            segment = r.choice([None] * 9 + [0x64, 0x65])
            # Addresses of 16 bits reach the memory with FS alone.
            short = NARROW and r.random() < 0.1
            if short:
                segment = 0x64
            bias = BASES[segment]
            tail = []
            if op == "LEA" and NARROW and form.modrm:
                tail = address(r, digit, r.getrandbits(32), regs, short)
            elif op == "LEA":
                # Every form of address, with any registers.
                mode, rm = r.randrange(3), r.randrange(8)
                tail = [mode << 6 | digit << 3 | rm]
                if rm == 4:
                    tail.append(r.getrandbits(8))
                count = {0: 4 if rm == 5 or rm == 4 and tail[-1] & 7 == 5 else 0, 1: 1, 2: 4}[mode]
                tail += [r.getrandbits(8) for _ in range(count)]
            elif register or not form.modrm:
                tail = [0xC0 | digit << 3 | r.randrange(8)] if form.modrm else []
            elif NARROW:
                if op == "BIT" and fields["b"] == tables.REG:
                    regs[digit] = r.randrange(-60, 60) % TOP
                kept = regs[digit]
                tail = address(r, digit, (target - bias) % TOP, regs, short)
                if op == "BIT" and fields["b"] == tables.REG and regs[digit] != kept:
                    continue
            else:
                rm = r.choice([0, 1, 2, 3, 5, 6, 7])
                number = rm | (extra & 1) << 3
                wide = r.random() < 0.3
                offset = r.randrange(-2**31, 2**31) if wide else r.randrange(-128, 128)
                if op == "BIT" and fields["b"] == tables.REG:
                    # The register moves the address by a part of the word's bits.
                    regs[digit | (extra & 4) << 1] = r.randrange(-60, 60) % 2**64
                if not ((digit | (extra & 4) << 1) == number and op == "BIT"):
                    regs[number] = (target - bias - offset) % 2**64
                tail = [(0x80 if wide else 0x40) | digit << 3 | rm] + list((offset % 2**32).to_bytes(4, "little")[:4 if wide else 1])
            if op in ("STRING", "MASKMOVDQU", "MMX_MASKMOVQ"):
                regs[6] = GIVEN + r.randrange(0, 48) - bias
                regs[7] = GIVEN + r.randrange(0, 48) - (bias if op in ("MASKMOVDQU", "MMX_MASKMOVQ") else 0)
                if fields.get("x"):
                    regs[1] = r.choice([0, 1, 2, 3, 5, 8])
                if r.random() < 0.3:
                    regs[0] = 0
            if op == "XLAT":
                regs[3] = GIVEN + r.randrange(32) - bias - (regs[0] & 0xFF)
            if op in ("STRING", "XLAT") and short:
                # ES has no base, so what goes there isn't found.
                regs[1] |= general(r) % 2**16 << 16
            regs = [it % TOP for it in regs]
            if op == "LEAVE":
                regs[5] = GIVEN + 8 * r.randrange(6)
            if op == "ENTER":
                regs[5] = GIVEN + 48
            if op in ("CRC32", "PCMPSTR") and (register or not NARROW):
                regs[0], regs[2] = r.randrange(-18, 18) % 2**64, r.randrange(-18, 18) % 2**64
            if op == "CMPXCHG" and r.random() < 0.5 and (register or not NARROW):
                regs[0] = 0
            if op == "MOV" and tables.ABSOLUTE in (fields["a"], fields["b"]):
                last = list(((target - bias) % 2**64).to_bytes(8, "little"))[:2 if short else form.constant]
            elif op == "ENTER":
                last = [r.randrange(64), 0, r.choice([0, 0, 1, 2, 3])]
            else:
                last = [r.getrandbits(8) for _ in range(form.constant)]
                if form.constant == 1 and r.random() < 0.5:
                    last = [r.randrange(0, 70)]
            if op in ("NARROW_CALL_FAR", "NARROW_JMP_FAR") and not form.modrm:
                last[-2:] = selector(r, op, None).to_bytes(2, "little")
            lock = form.lock and r.random() < 0.3
            prefixes = ([0x67] if short else []) + ([0xF0] if lock else []) + ([segment] if segment else []) + [[], [0x66], [0xF3], [0xF2], [0x66, 0xF3], [0x66, 0xF2]][pfx]
            if segment and op == "LEA":
                prefixes = [it for it in prefixes if it != segment]
            code = prefixes + ([0x40 | rex] if rex is not None else []) + [[], [0x0F], [0x0F, 0x38], [0x0F, 0x3A]][map] + [opcode] + tail + last
            flags = 0x202 | r.getrandbits(12) & 0x8D5 | (r.random() < 0.25) << 10
            control = 0x1F80 if r.random() < 0.5 else r.getrandbits(16) & (0xFFFF if r.random() < 0.3 else 0xE07F) | (0 if r.random() < 0.3 else 0x1F80)
            x87 = [0x37F, 0, 0] + [0] * 8
            if op.startswith("MMX") or op == "EMMS":
                x87 = stack(r)
                if NARROW and op.startswith("MMX") and r.random() < 0.8:
                    # As MMX has it, where its templates go ahead.
                    x87[1:] = [x87[1] & ~0x3800, 0xFF] + [it | 0xFFFF << 64 for it in x87[3:]]
            if op == "X87":
                x87 = stack(r)
                if tail:
                    op += f"_{opcode:x}_{tail[0]:x}" if opcode == 0xD9 and tail[0] >= 0xD0 else f"_{opcode:x}_{'r' if register else 'm'}{digit}"
            vectors = [lanes(r, floating) for _ in range(16)]
            memory = b"".join(lanes(r, floating).to_bytes(16, "little") for _ in range(4))
            if op.startswith("X87") and r.random() < 0.7:
                memory = b"".join(extended(r).to_bytes(10, "little") for _ in range(7))[:64] if opcode == 0xDB else \
                    b"".join(lanes(r, True).to_bytes(16, "little") for _ in range(4))
            if NARROW:
                segment = tables.SEGMENTS[fields.get("x", 0) if op != "SEG_LOAD" else digit % 6]
                chosen = selector(r, op, segment)
                if op == "NARROW_INTO":
                    flags &= ~0x800  # the model has no interrupts
                width = 1 << fields.get("size", 0)
                at = {"NARROW_POP_SEG": regs[4], "NARROW_RET_FAR": regs[4] + width,
                      "SEG_LOAD": target}.get(op, target + width if op.endswith("_FAR") else 0) - GIVEN
                if 0 <= at < 62:
                    memory = memory[:at] + chosen.to_bytes(2, "little") + memory[at + 2:]
                if op == "SEG_LOAD" and register:
                    regs[tail[0] & 7] = regs[tail[0] & 7] & 0xFFFF0000 | chosen
            out.append(" ".join([bytes(code).hex()] + [f"{it:x}" for it in regs] + [f"{flags:x}", f"{control:x}"]
                                + [f"{it:x}" for it in vectors] + [memory.hex()] + [f"{it:x}" for it in x87]) + " " + op)
    sys.stdout.write("\n".join(out) + "\n")


main()
