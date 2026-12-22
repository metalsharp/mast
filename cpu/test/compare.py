#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

"""compare.py CASES MODEL MINE: compares the interpreter's answers with the model's, where the model has one."""

import collections
import os
import sys

NAMES = (["stop", "rip"] + "rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15 flags mxcsr".split()
         + [f"xmm{i}" for i in range(16)] + ["memory", "control", "status", "tags"] + [f"r{i}" for i in range(8)])


# Translated x87, which only 32-bit code has, doesn't say in C1 that it rounded up, and leaves what an empty register
# has as it was, see `src/float_stack.rt`.
ROUNDED = "NARROW" in os.environ and "TRANSLATE" in os.environ


def main():
    agree, differ, silent, shown = 0, collections.Counter(), collections.Counter(), collections.Counter()
    tried = collections.Counter()
    for case, model, mine in zip(*(open(it) for it in sys.argv[1:4])):
        op = case.split()[-1]
        tried[op] += 1
        answers = [it.split() for it in model.strip().split("|")]
        mine = mine.split()
        for it in answers:
            # A stack fault is a protection fault to a program on Windows.
            it[0] = it[0].replace("fault12", "fault13")
        if len(answers[0]) != len(NAMES) or not (answers[0][0] == "done" or answers[0][0].startswith("fault")):
            silent[op, model.split()[0]] += 1
            if shown[op, "silent"] < 1:
                shown[op, "silent"] += 1
                print(f"no answer: {op} {case.split()[0]}: {model[:60].strip()}")
            continue
        wrong = []
        for i, name in enumerate(NAMES):
            if name == "stop":
                if mine[i] != answers[0][i]:
                    wrong.append(f"{name} {mine[i]}, model {answers[0][i]}")
                continue
            values = [int(it[i], 16) for it in answers]
            undefined = values[0] ^ values[-1]
            if name == "flags":
                undefined |= 0x10000  # RF, which no program sees
            if name == "status" and op[4:] in ("d9_f0", "d9_f1", "d9_f2", "d9_f3", "d9_f9", "d9_fb", "d9_fe", "d9_ff"):
                undefined |= 0x200  # the processor picks the last bit, and C1 is about that
            if name == "status" and ROUNDED and op.startswith("X87") and int(mine[i], 16) & 0x200 == 0:
                undefined |= 0x200
            if name in NAMES[-8:] and ROUNDED and op.startswith("X87") and not int(mine[NAMES.index("tags")], 16) >> int(name[1:]) & 1:
                continue
            if (int(mine[i], 16) ^ values[0]) & ~undefined:
                wrong.append(f"{name} {mine[i]}, model {answers[0][i]}" + (f" but for {undefined:x}" if undefined else ""))
        if wrong:
            differ[op] += 1
            if shown[op] < 2:
                shown[op] += 1
                fields = case.split()
                print(f"{op} {fields[0]}\n    " + "\n    ".join(wrong[:4]))
                print("    from", " ".join(f"{n}={v}" for n, v in zip(NAMES[2:20], fields[1:19])))
                print("    ", " ".join(fields[19:22] if op[:3] != "X87" else fields[36:47]), fields[35])
        else:
            agree += 1
    print(f"{len(tried)} operations: {agree} cases agree, {sum(differ.values())} differ, {sum(silent.values())} have no answer")
    if differ:
        print("differ:", ", ".join(f"{op} {n} of {tried[op]}" for op, n in differ.most_common()))
    if silent:
        print("no answer:", ", ".join(f"{op} {why} {n}" for (op, why), n in silent.most_common()))
    sys.exit(bool(differ))


main()
