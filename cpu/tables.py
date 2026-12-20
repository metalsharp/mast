#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

"""tables.py PROBE TABLES OPS: makes the interpreter's decode tables from the x86 model's answers.

PROBE is what `model/Probe.lean` prints. TABLES gets an assembly file with two tables. The first has a
number for each map, opcode, prefix, `reg` field, kind of operand and W. The second has the description with
that number, 64 bits that `describe` puts together. OPS gets the numbers of the operations, for Rattle.
An instruction of the model that nothing here names is an error.
"""

import re
import sys

REGISTERS = "rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15".split()
CONDITIONS = "overflow notOverflow below notBelow equal notEqual belowOrEqual above negative nonNegative".split()

OPS = """INVALID UNSUPPORTED ALU TEST UNARY MULDIV IMUL MOV EXTEND CWD BSWAP LEA CMOV SETCC XCHG XADD CMPXCHG
CMPXCHG_PAIR PUSH POP ENTER LEAVE PUSHF POPF SHIFT DOUBLE_SHIFT BIT SCAN POPCNT CRC32 JCC JRCXZ LOOP JMP CALL RET
FLAG STRING NOP CLFLUSH CPUID RDTSC SYSCALL INT3 INT INT1 PRIVILEGED XLAT SEG_STORE SEG_LOAD FXSAVE FXRSTOR
LDMXCSR STMXCSR X87 EMMS
PACKED PAIRWISE PMADDWD PMADDUBSW PSADBW PHMINPOSUW MPSADBW VSHIFT SHIFT_BYTES PACK UNPCK PSHUFB PALIGNR PSHUF
SHUFP BLEND BLENDV PTEST PCMPSTR WIDEN INSERTPS EXTRACT INSERT PMOVMSKB MOVMSK VMOV VSTORE SCALAR_LOAD SCALAR_STORE
SCALAR_MERGE MOVQ HALF_LOAD HALF_STORE HALF_MERGE DUPLICATE FROM_GPR TO_GPR MASKMOVDQU
FARITH FSQRT FCMP FCOMI FPAIRWISE FADDSUB FDOT FESTIMATE FROUND INT_TO_FLOAT INT_TO_FLOATS FLOAT_TO_GPR
FLOATS_TO_INTS FLOAT_TO_FLOAT
MOVQ2DQ MOVDQ2Q MOVNTQ MASKMOVQ FROM_MMX TO_MMX""".split()

# Where an operand is. REG is the ModRM byte's `reg`, RM its other one, and OPCODE the opcode's low bits.
NONE, REG, RM, OPCODE, ACC, IMM, CL, ONE, ABSOLUTE = range(9)
IMMEDIATES = {0: 0, 1: 1, 2: 2, 4: 3, 8: 4, 3: 5}

LOG = {"b8": 0, "b16": 1, "b32": 2, "b64": 3, "int16": 1, "int32": 2, "single": 2, "double": 3}
ALU = {"add": 0, "or": 1, "adc": 2, "sbb": 3, "and": 4, "sub": 5, "xor": 6, "cmp": 7}
PACKED = """padd psub padds.signed padds.unsigned psubs.signed psubs.unsigned pand pandn por pxor pavg pmax.signed
pmax.unsigned pmin.signed pmin.unsigned pmuldq.signed pmuldq.unsigned pmulh.signed pmulh.unsigned pmulhrs pmull psign
pcmpeq pcmpgt pabs""".split()


class Unknown(Exception):
    pass


def in_opcode(map, opcode):
    """Whether the opcode's low bits are a register, so that no ModRM byte follows."""
    return opcode & 0xF0 in (0x50, 0xB0) or opcode & 0xF8 == 0x90 if map == 0 else map == 1 and opcode & 0xF8 == 0xC8


def canonical(text, map, opcode, digit, register):
    """The model's text, with each operand as the field that it came from."""
    text = re.sub(r"X86\.(Insn\.)?", "", text)
    if in_opcode(map, opcode):
        digit, register = opcode & 7, False
    rm, reg = REGISTERS[11 if digit == 2 else 10], REGISTERS[8 + digit]
    text = re.sub(r"\{ seg := Seg\.ds, origin := AddrOrigin\.regs \(some \(Gpr\.%s\)\) none, disp := 0x0+#64, "
                  r"addressSize := Size16Up\.b64 \}" % rm, "MEM", text)
    # An MMX register is a number of 3 bits: that of `reg`, or that of the register that the probe put in `rm`.
    mmx_rm = (11 if digit == 2 else 10) & 7
    def mmx(m):
        n = int(m[1] or "0", 16)
        return "MRM" if register and n == mmx_rm else "MREG" if n == digit & 7 else m[0]
    text = re.sub(r"\{ number := 0x0*([0-7]?)#3 \}", mmx, text)
    text = re.sub(r"0x0*([0-9a-f]*)#(\d+)", lambda m: f"#{m[1] or '0'}:{m[2]}", text)
    if register:
        text = text.replace("Gpr." + rm, "RM")
        text = text.replace(f"#{11 if digit == 2 else 10:x}:5", "XRM")
    text = text.replace("Gpr." + reg, "REG").replace(f"#{8 + digit:x}:5", "XREG")
    return text.replace("Gpr.rax", "ACC").replace("Size16Up.", "").replace("Size32Up.", "").replace("Size32Down.", "")


def sizes(text):
    return [LOG[it] for it in re.findall(r"\b(?:Size\w*|Lane|\w*Precision|ShortFormat)\.(\w+)|\((b\d+)\)", text)
            for it in it if it]


def operands(text):
    """The kinds of the operands, in order."""
    kinds = []
    for found in re.findall(r"MEM|\bRM\b|\bREG\b|\bACC\b|#[0-9a-f]+:\d+|ShiftCount\.\w+", text):
        if found in ("MEM", "RM"):
            kinds.append(RM)
        elif found in ("REG", "ACC"):
            kinds.append({"REG": REG, "ACC": ACC}[found])
        elif found[0] == "#":
            kinds.append(IMM)
        elif found == "ShiftCount.cl":
            kinds.append(CL)
        elif found == "ShiftCount.one":
            kinds.append(ONE)
    return kinds


def first(pattern, text):
    found = re.search(pattern, text)
    if not found:
        raise Unknown
    return found[1]


def meaning(text, map, opcode):
    """The operation, with its fields. An MMX form has the operation of its SSE form, and `mmx`."""
    fields = operation(text, map, opcode)
    # The model's `OrMmx.vec` is an SSE operand.
    if re.search(r"\.mmx\b|MmxMove|MmxMem|fromMmx|toMmx", text):
        fields["mmx"] = 1
    return fields


def operation(text, map, opcode):
    family, name = first(r"^Instr\.(\w+)", text), (re.findall(r"^Instr\.\w+ \((\w+\.\w+)", text) or [""])[0].split(".")[-1]
    size = (sizes(text) or [0])[0]
    kinds = operands(text)
    two = dict(a=kinds[0] if kinds else 0, b=kinds[1] if len(kinds) > 1 else 0)
    # `reg` of the model is both the ModRM field and, in 50 to 5F, 90 to 97, B0 to BF and 0F C8 to CF, the
    # opcode's own register, which the caller finds by the length.
    if "number :=" in text:
        return dict(op="UNSUPPORTED", sub=1)
    if family == "mmxMove":
        if name == "movFromInt":
            return dict(op="FROM_GPR", size=size, a=RM)
        if name == "movToInt":
            return dict(op="TO_GPR", size=size, a=RM)
        if name == "movq":
            # MOVQ mm/m64, mm stores.
            return dict(op="MOVQ", x=text.index("MREG") > min(text.find(it) for it in ("MRM", "MEM") if it in text))
        if name in ("movq2dq", "movdq2q", "movntq", "maskmovq"):
            return dict(op=name.upper())
        if name == "pinsrw":
            return dict(op="INSERT", size=1, b=RM)
        if name == "pextrw":
            return dict(op="EXTRACT", size=1, a=REG)
        if name == "pmovmskb":
            return dict(op="PMOVMSKB")
    if family == "simdConvert" and name == "fromMmx":
        return dict(op="FROM_MMX", size=size)
    if family == "simdConvert" and name == "toMmx":
        return dict(op="TO_MMX", sub="truncated" in text, size=size)
    if family == "arithmetic":
        if name in ("alu", "withCarry", "cmp"):
            sub = 7 if name == "cmp" else ALU[first(r"(?:AluOp|CarryOp)\.(\w+)", text)]
            return dict(op="ALU", sub=sub, size=size, **two)
        if name == "test":
            return dict(op="TEST", size=size, **two)
        if name in ("unary", "not"):
            sub = 3 if name == "not" else ["inc", "dec", "neg"].index(first(r"UnaryOp\.(\w+)", text))
            return dict(op="UNARY", sub=sub, size=size, a=kinds[0])
        if name in ("mul", "div"):
            sub = 2 * (name == "div") + ("Sign.signed" in text)
            return dict(op="MULDIV", sub=sub, size=size, a=kinds[0])
        if name in ("imul", "imulImm"):
            return dict(op="IMUL", sub=name == "imulImm", size=size, **two)
    if family == "move":
        if name == "mov":
            if opcode in range(0xA0, 0xA4) and map == 0:
                side = [ACC, ABSOLUTE] if opcode < 0xA2 else [ABSOLUTE, ACC]
                return dict(op="MOV", size=size, a=side[0], b=side[1])
            return dict(op="MOV", size=size, **two)
        if name == "movnti":
            return dict(op="MOV", size=size, **two)
        if name == "extend":
            return dict(op="EXTEND", sub="Sign.signed" in text, size=size, x=sizes(text)[1], **two)
        if name == "cwd":
            return dict(op="CWD", size=size)
        if name == "bswap":
            return dict(op="BSWAP", size=size, a=kinds[0])
        if name == "lea":
            return dict(op="LEA", size=size, **two)
        if name == "cmovcc":
            return dict(op="CMOV", sub=opcode & 15, size=size, **two)
        if name == "nop":
            return dict(op="NOP")
        if name == "ud2":
            return dict(op="INVALID")
        if name == "xlat":
            return dict(op="XLAT")
    if family == "exchange":
        if name == "xchg":
            return dict(op="XCHG", size=size, **two)
        if name in ("xadd", "cmpxchg"):
            return dict(op=name.upper(), size=size, **two)
        if name == "cmpxchg8b16b":
            return dict(op="CMPXCHG_PAIR", size=size, a=RM)
    if family == "stack":
        if name in ("push", "pop"):
            return dict(op=name.upper(), size=size, a=kinds[0])
        if name == "enter":
            return dict(op="ENTER", size=size)
        if name == "leave":
            return dict(op="LEAVE", size=size)
    if family == "shift":
        if name == "doubleShift":
            return dict(op="DOUBLE_SHIFT", sub="Direction.right" in text, size=size, a=kinds[0], b=kinds[2])
        if name in ("shift", "carryRotate"):
            sub = (2 + ("Direction.right" in text) if name == "carryRotate"
                   else {"rol": 0, "ror": 1, "shl": 4, "shr": 5, "sar": 7}[first(r"ShiftOp\.(\w+)", text)])
            return dict(op="SHIFT", sub=sub, size=size, **two)
    if family == "bitOps":
        if name in ("bt", "bitModify"):
            sub = 0 if name == "bt" else ["", "bts", "btr", "btc"].index(first(r"BtOp\.(\w+)", text))
            return dict(op="BIT", sub=sub, size=size, **two)
        if name == "scan":
            return dict(op="SCAN", sub="Half.high" in text, size=size, **two)
        if name == "popcnt":
            return dict(op="POPCNT", size=size, **two)
        if name == "setcc":
            return dict(op="SETCC", sub=opcode & 15, a=kinds[0])
        if name == "crc32":
            return dict(op="CRC32", size=size, **two)
    if family == "branch":
        if name == "jcc":
            return dict(op="JCC", sub=opcode & 15)
        if name == "loop":
            return dict(op="LOOP", sub=["loopne", "loope", "loop"].index(first(r"LoopOp\.(\w+)", text)))
        if name == "jrcxz":
            return dict(op="JRCXZ")
        if name in ("jmp", "call"):
            return dict(op=name.upper(), a=IMM)
        if name in ("jmpIndirect", "callIndirect"):
            return dict(op=name[:-8].upper(), a=RM, size=3)
        if name == "ret":
            return dict(op="RET")
    if family == "far":
        if name in ("int", "int1", "int3", "syscall"):
            return dict(op=name.upper())
        return dict(op="UNSUPPORTED", sub=2)
    if family == "string":
        sub = ["movs", "stos", "lods", "cmps", "scas"].index(first(r"StringOp\.(\w+)", text))
        times = 1 if "Times.counted" in text or "Rep.rep)" in text else 2 if "Rep.repne" in text else 0
        return dict(op="STRING", sub=sub, size=LOG[first(r"size := Size\.(\w+)", text)], x=times)
    if family == "flag":
        if name in ("pushf", "popf"):
            return dict(op=name.upper(), size=size)
        if name in ("cli", "sti"):
            return dict(op="PRIVILEGED")
        return dict(op="FLAG", sub=["clc", "stc", "cmc", "cld", "std", "lahf", "sahf"].index(name))
    if family in ("port", "privileged") or name in ("rdpmc", "rsm"):
        return dict(op="INVALID") if name in ("rsm", "sysret") and name == "rsm" else dict(op="PRIVILEGED")
    if family == "segment":
        if name == "movFromSeg":
            return dict(op="SEG_STORE", size=size, a=RM)
        if name == "movToSeg":
            return dict(op="SEG_LOAD", a=RM)
        return dict(op="UNSUPPORTED", sub=2)
    if family == "cache":
        return dict(op="CLFLUSH") if name == "clflush" else dict(op="NOP")
    if family == "cet":
        return dict(op="NOP")
    if family == "system":
        return dict(op=name.upper()) if name in ("cpuid", "rdtsc") else dict(op="UNSUPPORTED", sub=2)
    if family == "state":
        return dict(op=name.upper(), size=size)
    if family == "x87":
        return dict(op="X87")
    if family == "simdInt":
        if name == "binary":
            op = first(r"PackedOp\.(\w+)", text)
            signs = re.findall(r"PackedOp\.\w+ \(Sign\.(\w+)", text)
            return dict(op="PACKED", sub=PACKED.index(".".join([op] + signs)), size=size)
        if name == "floatLogic":
            return dict(op="PACKED", sub=PACKED.index("p" + first(r"LogicOp\.(\w+)", text)), size=3)
        if name == "unary":
            return dict(op="PACKED", sub=PACKED.index("pabs"), size=size)
        if name == "horizontal":
            kind = first(r"PairwiseOp\.ph(\w+)", text)
            return dict(op="PAIRWISE", sub=["add", "sub", "adds", "subs"].index(kind[:-1]), size=2 if kind[-1] == "d" else 1)
        if name == "pmadd":
            return dict(op=first(r"PmaddOp\.(\w+)", text).upper())
        if name in ("psadbw", "phminposuw"):
            return dict(op=name.upper())
        if name == "slidingSum":
            return dict(op="MPSADBW")
        if name in ("shift", "shiftImm"):
            sub = ["shl", "shr", "sar"].index(first(r"(?:PlainShift|ShiftOp)\.(\w+)", text))
            return dict(op="VSHIFT", sub=sub, size=size, x=name == "shiftImm")
    if family == "simdCompare":
        if name in ("pcmpeq", "pcmpgt"):
            return dict(op="PACKED", sub=PACKED.index(name), size=size)
        if name == "ptest":
            return dict(op="PTEST")
        if name == "pcmpstr":
            explicit = re.findall(r"StrLength\.explicit \((b\d+)\)", text)
            return dict(op="PCMPSTR", sub="firstIndex" in text, x=bool(explicit), size=LOG[explicit[0]] if explicit else 0)
    if family == "simdShuffle":
        if name == "blend":
            return dict(op="BLEND", size=size)
        if name == "blendv":
            return dict(op="BLENDV", size=size)
        if name == "pack":
            return dict(op="PACK", sub="Sign.signed" in text, size=2 if "PackSize.dw" in text else 1)
        if name in ("palignr", "pshufb"):
            return dict(op=name.upper())
        if name == "shiftBytes":
            return dict(op="SHIFT_BYTES", sub="Direction.right" in text)
        if name == "shuffle":
            return dict(op="PSHUF", sub=["pshufd", "pshuflw", "pshufhw"].index(first(r"ShuffleOp\.(\w+)", text)))
        if name == "shufp":
            return dict(op="SHUFP", size=size)
        if name == "unpck":
            return dict(op="UNPCK", sub="Half.high" in text, size=size)
    if family == "simdMove":
        if name in ("mov", "lddqu", "movntdqa"):
            return dict(op="VMOV", sub="Alignment.aligned" in text or name == "movntdqa", x="XRM" in text and text.index("XRM") < text.index("XREG"))
        if name in ("movStore", "movntdq", "movntp"):
            return dict(op="VSTORE", sub=name != "movStore" or "Alignment.aligned" in text)
        if name == "movScalarLoad":
            return dict(op="SCALAR_LOAD", size=size)
        if name == "movScalarStore":
            return dict(op="SCALAR_STORE", size=size)
        if name == "movScalar":
            return dict(op="SCALAR_MERGE", size=size, x="XREG XRM" not in text)
        if name == "movLowest":
            return dict(op="MOVQ", x="XREG XRM" not in text)
        if name == "movHalf":
            # From a register these are MOVHLPS and MOVLHPS.
            return dict(op="HALF_MERGE" if "XRM" in text else "HALF_LOAD", sub="Half.high" in text)
        if name == "movHalfStore":
            return dict(op="HALF_STORE", sub="Half.high" in text)
        if name == "duplicateHalf":
            return dict(op="DUPLICATE", sub="Half.high" in text, size=2)
        if name == "movddup":
            return dict(op="DUPLICATE", size=3)
        if name == "movFromInt":
            return dict(op="FROM_GPR", size=size, a=RM)
        if name == "movToInt":
            return dict(op="TO_GPR", size=size, a=RM)
        if name == "maskmovdqu":
            return dict(op="MASKMOVDQU")
        if name == "extractps":
            return dict(op="EXTRACT", size=2, a=RM)
        if name == "pextr":
            return dict(op="EXTRACT", size=size, a=kinds[0])
        if name == "pinsr":
            return dict(op="INSERT", size=size, b=RM)
        if name == "insertps":
            return dict(op="INSERTPS")
        if name == "pmovmskb":
            return dict(op="PMOVMSKB")
        if name == "movmsk":
            return dict(op="MOVMSK", size=size)
        if name == "widen":
            start, end = ("bwdq".index(it) for it in first(r"Widths\.(\w+)", text))
            return dict(op="WIDEN", sub="Sign.signed" in text, size=end, x=start)
    packed = ".scalar" not in text and "Scalar." not in text
    if family == "simdFloat":
        if name in ("packed", "scalar"):
            sub = ["add", "mul", "sub", "min", "div", "max"].index(first(r"FloatOp\.(\w+)", text))
            return dict(op="FARITH", sub=sub, size=size, x=packed)
        if name in ("sqrtPacked", "sqrtScalar"):
            return dict(op="FSQRT", size=size, x=packed)
        if name in ("cmpPacked", "cmpScalar"):
            return dict(op="FCMP", size=size, x=packed)
        if name == "comis":
            return dict(op="FCOMI", sub="signaling" in text, size=size)
        if name == "horizontal":
            return dict(op="FPAIRWISE", sub="hsub" in text, size=size)
        if name == "addsub":
            return dict(op="FADDSUB", size=size)
        if name == "dpp":
            return dict(op="FDOT", size=size)
    if family == "simdMath":
        if name in ("estimatePacked", "estimateScalar"):
            return dict(op="FESTIMATE", sub="rsqrt" in text, size=2, x=name == "estimatePacked")
        if name in ("unaryPacked", "unaryScalar"):
            return dict(op="FROUND", size=[LOG[it] for it in re.findall(r"Precision\.(\w+)", text)][0], x=name == "unaryPacked")
    if family == "simdConvert":
        if name == "fromGpr":
            return dict(op="INT_TO_FLOAT", size=sizes(text)[1], x=size, a=RM)
        if name == "toGpr":
            return dict(op="FLOAT_TO_GPR", sub="truncated" in text, size=size, x=sizes(text)[1])
        if name == "scalar":
            return dict(op="FLOAT_TO_FLOAT", size=size)
        if name == "packed":
            if "Conversion.float" in text:
                return dict(op="FLOAT_TO_FLOAT", size=size, x=1)
            if "Conversion.fromInt" in text:
                return dict(op="INT_TO_FLOATS", size=sizes(text)[1])
            return dict(op="FLOATS_TO_INTS", sub="truncated" in text, size=size)
    raise Unknown


def describe(op, sub=0, x=0, size=0, a=0, b=0, imm=0, modrm=0, lock=0, mmx=0):
    return (OPS.index(op) | int(sub) << 8 | int(x) << 16 | size << 24 | a << 28 | b << 32
            | imm << 36 | modrm << 39 | lock << 40 | mmx << 41)


class Entry:
    """One answer of the model: the key, the fields for `describe`, and how many bytes the constant has."""

    def __init__(self, line):
        map, opcode, pfx, digit, register, w, lock, length, text = line.rstrip("\n").split(" ", 8)
        self.map, self.opcode, self.pfx, self.digit, self.register, self.w = (
            int(it) for it in (map, opcode, pfx, digit, register, w))
        self.valid, self.line = length != "-", line
        if self.map == 0 and (0xD8 <= self.opcode <= 0xDF or self.opcode == 0x9B):
            # x87 tells its instructions apart by all of the ModRM byte, and so `x87.rt` does that. The size is
            # that of an environment's fields.
            self.valid, self.lock, self.text = True, False, f"x87 {self.opcode:x}"
            self.modrm, self.constant = self.opcode != 0x9B, 0
            self.fields = dict(op="X87", size=1 if self.pfx in (1, 4, 5) and not self.w else 2)
            return
        if not self.valid:
            return
        self.lock, self.text = lock == "L", canonical(text, self.map, self.opcode, self.digit, self.register)
        rest = int(length) - [0, 1, 1, 1, 2, 2][self.pfx] - 1 - [0, 1, 2, 2][self.map] - 1
        self.modrm = self.has_modrm(rest)
        self.constant = rest - self.modrm
        self.fields = meaning(self.text, self.map, self.opcode)
        if self.constant == 0 and self.fields.get("b") == IMM:
            self.fields["b"] = ONE
        if not self.modrm:
            for it in "ab":
                if self.fields.get(it) == REG:
                    self.fields[it] = OPCODE

    def has_modrm(self, rest):
        if in_opcode(self.map, self.opcode):
            return False
        if "MEM" in self.text or re.search(r"\b[XM]?RM\b", self.text):
            return True
        if rest <= 0 or "enter" in self.text:
            return False
        constants = re.findall(r"#([0-9a-f]+):", self.text)
        if not constants and not re.search(r"some|Branch\.ret", self.text):
            return True
        # With no ModRM byte, the one that the probe put there is the constant's first.
        byte = (0xC0 if self.register else 0) | self.digit * 8 | (3 if self.digit == 2 else 2)
        return not constants or int(constants[-1], 16) & 0xFF != byte


def main():
    table, descriptions, unknown, instructions = [0] * (4 * 256 * 8 * 8 * 4), {0: 0}, set(), set()
    for line in open(sys.argv[1]):
        try:
            it = Entry(line)
        except (Unknown, ValueError, KeyError, IndexError):
            unknown.add(line.split(" ", 8)[8].strip())
            continue
        if not it.valid:
            continue
        if it.constant not in IMMEDIATES:
            sys.exit(f"error: {it.constant} bytes of a constant in {line}")
        number = describe(**it.fields, imm=IMMEDIATES[it.constant], modrm=int(it.modrm), lock=int(it.lock))
        instructions.add(it.text)
        index = ((((it.map * 256 + it.opcode) * 8 + it.pfx) * 8 + it.digit) * 2 + it.register) * 2 + it.w
        table[index] = descriptions.setdefault(number, len(descriptions))
    if unknown:
        sys.exit("error: nothing says what these are:\n" + "\n".join(sorted(unknown)[:40]))
    with open(sys.argv[2], "w") as out:
        out.write("// Made by cpu/tables.py from the decode tables of Rattle's x86 model, which are modified from the data\n"
                  "// files of Intel XED, Copyright (c) 2016-2024 Intel Corporation, under the Apache License, Version 2.0.\n"
                  ".section __TEXT,__const\n.globl _x86_opcodes\n.p2align 3\n_x86_opcodes:\n")
        for i in range(0, len(table), 16):
            out.write(".short " + ",".join(str(it) for it in table[i:i + 16]) + "\n")
        out.write(".globl _x86_forms\n.p2align 3\n_x86_forms:\n")
        out.write("".join(f".quad {it:#x}\n" for it in descriptions))
    with open(sys.argv[3], "w") as out:
        out.write("// Made by cpu/tables.py.\n\n")
        out.write("".join(f"pub const {name}: u64 = {i};\n" for i, name in enumerate(OPS)))
        out.write("\n// The operations on lanes.\n")
        out.write("".join(f"pub const {name.upper().replace('.', '_')}: u64 = {i};\n" for i, name in enumerate(PACKED)))
    print(f"{len(instructions)} forms of instructions in {len(descriptions)} descriptions")


if __name__ == "__main__":
    main()
