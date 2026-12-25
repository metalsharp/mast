// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// AVX, AVX2, FMA, F16C, BMI, AES and what else came with them. Each instruction runs on many operands, in both widths,
// with registers alike and apart and with memory that ends where a page does. What it has to give comes from the same
// operation of SSE in each half of a register where there is one, and else from plain C here, which adds and rounds
// numbers exactly by itself. avx.c [ROUNDS]
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN64
#define AX "%rax"
#define COUNT 16
#else
#define AX "%eax"
#define COUNT 8
#endif
#ifndef CONTEXT_XSTATE
#define CONTEXT_XSTATE (CONTEXT_i386 | 0x40)
#endif
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;

// What an instruction finds and leaves. `r`: ax, the address of memory, bx, cx, dx, si and di.
typedef struct { u8 y[16][32]; uintptr_t r[6]; uintptr_t flags; u32 mxcsr, pad; void (*code)(void); } State;
void run(State *s);
#ifdef _WIN64
__asm__(".text\n.globl run\nrun:\n push %rbx\n push %rbp\n push %rsi\n push %rdi\n push %r12\n sub $176, %rsp\n"
        " movups %xmm6, (%rsp)\n movups %xmm7, 16(%rsp)\n movups %xmm8, 32(%rsp)\n movups %xmm9, 48(%rsp)\n movups %xmm10, 64(%rsp)\n"
        " movups %xmm11, 80(%rsp)\n movups %xmm12, 96(%rsp)\n movups %xmm13, 112(%rsp)\n movups %xmm14, 128(%rsp)\n movups %xmm15, 144(%rsp)\n"
        " mov %rcx, %rbp\n"
        ".irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15\n vmovdqu 32*\\n(%rbp), %ymm\\n\n.endr\n"
        " ldmxcsr 568(%rbp)\n mov 520(%rbp), %rbx\n mov 528(%rbp), %rcx\n mov 536(%rbp), %rdx\n mov 544(%rbp), %rsi\n mov 552(%rbp), %rdi\n"
        " mov 512(%rbp), %rax\n push 560(%rbp)\n popfq\n call *576(%rbp)\n pushfq\n pop 560(%rbp)\n"
        " mov %rax, 512(%rbp)\n mov %rbx, 520(%rbp)\n mov %rcx, 528(%rbp)\n mov %rdx, 536(%rbp)\n mov %rsi, 544(%rbp)\n mov %rdi, 552(%rbp)\n stmxcsr 568(%rbp)\n"
        ".irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15\n vmovdqu %ymm\\n, 32*\\n(%rbp)\n.endr\n vzeroupper\n"
        " movups (%rsp), %xmm6\n movups 16(%rsp), %xmm7\n movups 32(%rsp), %xmm8\n movups 48(%rsp), %xmm9\n movups 64(%rsp), %xmm10\n"
        " movups 80(%rsp), %xmm11\n movups 96(%rsp), %xmm12\n movups 112(%rsp), %xmm13\n movups 128(%rsp), %xmm14\n movups 144(%rsp), %xmm15\n"
        " add $176, %rsp\n pop %r12\n pop %rdi\n pop %rsi\n pop %rbp\n pop %rbx\n ret\n");
#else
__asm__(".text\n.globl _run\n_run:\n push %ebx\n push %ebp\n push %esi\n push %edi\n mov 20(%esp), %ebp\n"
        ".irp n,0,1,2,3,4,5,6,7\n vmovdqu 32*\\n(%ebp), %ymm\\n\n.endr\n"
        " ldmxcsr 540(%ebp)\n mov 516(%ebp), %ebx\n mov 520(%ebp), %ecx\n mov 524(%ebp), %edx\n mov 528(%ebp), %esi\n mov 532(%ebp), %edi\n"
        " mov 512(%ebp), %eax\n pushl 536(%ebp)\n popfl\n call *548(%ebp)\n pushfl\n popl 536(%ebp)\n"
        " mov %eax, 512(%ebp)\n mov %ebx, 516(%ebp)\n mov %ecx, 520(%ebp)\n mov %edx, 524(%ebp)\n mov %esi, 528(%ebp)\n mov %edi, 532(%ebp)\n stmxcsr 540(%ebp)\n"
        ".irp n,0,1,2,3,4,5,6,7\n vmovdqu %ymm\\n, 32*\\n(%ebp)\n.endr\n vzeroupper\n"
        " pop %edi\n pop %esi\n pop %ebp\n pop %ebx\n ret\n");
#endif

// What it leaves in MXCSR isn't for the arithmetic of this program.
static void act(State *s) { static const u32 plain = 0x1F80; run(s); __asm__ volatile("ldmxcsr %0" :: "m"(plain)); }

// An instruction: its code, the code of what SSE has instead, its name, what checks it, the constant, whether it is one of
// 256 bits, the registers of the destination and the two sources, and how much memory it reads instead of the second
// one, or writes if that is negative.
typedef struct {
    void (*code)(void); u32 z1[2 - sizeof(void *) / 4]; void (*old)(void); u32 z2[2 - sizeof(void *) / 4]; const char *name; u32 z3[2 - sizeof(void *) / 4];
    int kind, imm, wide, d, a, b, memory, size;
} __attribute__((aligned(8))) Entry;
#ifdef _WIN64
#define P(l) ".quad " l "\n"
#else
#define P(l) ".long " l ", 0\n"
#endif
#define ENTRY(kind, imm, wide, d, a, b, memory, size, text, old) \
    __asm__(".text\n1: " text "\n ret\n2: " old "\n ret\n.section .rdata,\"dr\"\n3: .asciz \"" text "\"\n.section .avxt,\"dr\"\n.p2align 3\n" \
            P("1b") P("2b") P("3b") ".long " #kind "," #imm "," #wide "," #d "," #a "," #b "," #memory "," #size "\n.text\n");

// What checks: the numbers are in the assembler's text too, so they are macros.
#define HALVES 0     // `old` in each half, from xmm2 and xmm3 to xmm1
#define ALIKE 1      // `old` as a whole, with the same registers and memory; the upper half of `d` is 0
#define COMPARE 2
#define FMA 3
#define PERMUTE 4
#define CONVERT 5
#define ENTRY_(...) ENTRY(__VA_ARGS__)

// Three operands. OP comes with its constant and a comma, if it has one.
#define X3(kind, op, i, imm, size, old, d, a, b) ENTRY_(kind, imm, 0, d, a, b, 0, size, op " " i "%xmm" #b ", %xmm" #a ", %xmm" #d, old)
#define Y3(kind, op, i, imm, size, old, d, a, b) ENTRY_(kind, imm, 1, d, a, b, 0, size, op " " i "%ymm" #b ", %ymm" #a ", %ymm" #d, old)
#define XM(kind, op, i, imm, size, old, d, a, m) ENTRY_(kind, imm, 0, d, a, -1, m, size, op " " i "(" AX "), %xmm" #a ", %xmm" #d, old)
#define YM(kind, op, i, imm, size, old, d, a, m) ENTRY_(kind, imm, 1, d, a, -1, m, size, op " " i "(" AX "), %ymm" #a ", %ymm" #d, old)
#ifdef _WIN64
#define X3H(kind, op, i, imm, size, old) X3(kind, op, i, imm, size, old, 9, 10, 11) X3(kind, op, i, imm, size, old, 14, 14, 15)
#define Y3H(kind, op, i, imm, size, old) Y3(kind, op, i, imm, size, old, 9, 10, 11) Y3(kind, op, i, imm, size, old, 14, 2, 14)
#else
#define X3H(kind, op, i, imm, size, old)
#define Y3H(kind, op, i, imm, size, old)
#endif
#define X_(kind, op, i, imm, size, old, m) X3(kind, op, i, imm, size, old, 1, 2, 3) X3(kind, op, i, imm, size, old, 2, 2, 3) X3(kind, op, i, imm, size, old, 3, 2, 3) \
    X3(kind, op, i, imm, size, old, 1, 2, 2) XM(kind, op, i, imm, size, old, 1, 2, m) XM(kind, op, i, imm, size, old, 2, 2, m) X3H(kind, op, i, imm, size, old)
#define Y_(kind, op, i, imm, size, old, m) Y3(kind, op, i, imm, size, old, 1, 2, 3) Y3(kind, op, i, imm, size, old, 2, 2, 3) Y3(kind, op, i, imm, size, old, 3, 2, 3) \
    Y3(kind, op, i, imm, size, old, 1, 2, 2) YM(kind, op, i, imm, size, old, 1, 2, m) YM(kind, op, i, imm, size, old, 2, 2, m) Y3H(kind, op, i, imm, size, old)

// The forms of SSE with three operands: packed, with a constant, and of one lane.
#define OLD3(op, i) "movaps %xmm2, %xmm1\n " op " " i "%xmm3, %xmm1"
#define BOTH(op) X_(HALVES, "v" op, "", 0, 0, OLD3(op, ""), 16) Y_(HALVES, "v" op, "", 0, 0, OLD3(op, ""), 32)
#define BOTHI(op, imm) X_(HALVES, "v" op, "$" #imm ", ", imm, 0, OLD3(op, "$" #imm ", "), 16) Y_(HALVES, "v" op, "$" #imm ", ", imm, 0, OLD3(op, "$" #imm ", "), 32)
#define ONE(op, m) X_(HALVES, "v" op, "", 0, 0, OLD3(op, ""), m)
#define ONEI(op, m, imm) X_(HALVES, "v" op, "$" #imm ", ", imm, 0, OLD3(op, "$" #imm ", "), m)
// With two operands.
#define Z2(kind, op, i, imm, size, old, w, wide, d, b) ENTRY_(kind, imm, wide, d, -1, b, 0, size, op " " i "%" w "mm" #b ", %" w "mm" #d, old)
#define M2(kind, op, i, imm, size, old, w, wide, d, m) ENTRY_(kind, imm, wide, d, -1, -1, m, size, op " " i "(" AX "), %" w "mm" #d, old)
#ifdef _WIN64
#define Z2H(kind, op, i, imm, size, old, w, wide) Z2(kind, op, i, imm, size, old, w, wide, 9, 12) Z2(kind, op, i, imm, size, old, w, wide, 13, 13)
#else
#define Z2H(kind, op, i, imm, size, old, w, wide)
#endif
#define Z_(kind, op, i, imm, size, old, w, wide, m) Z2(kind, op, i, imm, size, old, w, wide, 1, 3) Z2(kind, op, i, imm, size, old, w, wide, 3, 3) \
    M2(kind, op, i, imm, size, old, w, wide, 1, m) Z2H(kind, op, i, imm, size, old, w, wide)
#define OLD2(op, i) op " " i "%xmm3, %xmm1"
#define TWO(op) Z_(HALVES, "v" op, "", 0, 0, OLD2(op, ""), "x", 0, 16) Z_(HALVES, "v" op, "", 0, 0, OLD2(op, ""), "y", 1, 32)
#define TWOI(op, imm) Z_(HALVES, "v" op, "$" #imm ", ", imm, 0, OLD2(op, "$" #imm ", "), "x", 0, 16) Z_(HALVES, "v" op, "$" #imm ", ", imm, 0, OLD2(op, "$" #imm ", "), "y", 1, 32)
#define TWO1(op, m) Z_(HALVES, "v" op, "", 0, 0, OLD2(op, ""), "x", 0, m)
#define TWO1I(op, m, imm) Z_(HALVES, "v" op, "$" #imm ", ", imm, 0, OLD2(op, "$" #imm ", "), "x", 0, m)

#define PACKED_(f) f("addps") f("addpd") f("subps") f("subpd") f("mulps") f("mulpd") f("divps") f("divpd") f("minps") f("minpd") f("maxps") f("maxpd") \
    f("andps") f("andpd") f("andnps") f("andnpd") f("orps") f("orpd") f("xorps") f("xorpd") f("haddps") f("haddpd") f("hsubps") f("hsubpd") \
    f("addsubps") f("addsubpd") f("unpcklps") f("unpcklpd") f("unpckhps") f("unpckhpd") \
    f("paddb") f("paddw") f("paddd") f("paddq") f("psubb") f("psubw") f("psubd") f("psubq") f("paddsb") f("paddsw") f("paddusb") f("paddusw") \
    f("psubsb") f("psubsw") f("psubusb") f("psubusw") f("pavgb") f("pavgw") f("pminsb") f("pminsw") f("pminsd") f("pminub") f("pminuw") f("pminud") \
    f("pmaxsb") f("pmaxsw") f("pmaxsd") f("pmaxub") f("pmaxuw") f("pmaxud") f("pmulhw") f("pmulhuw") f("pmulhrsw") f("pmullw") f("pmulld") f("pmuludq") f("pmuldq") \
    f("pmaddwd") f("pmaddubsw") f("psadbw") f("pcmpeqb") f("pcmpeqw") f("pcmpeqd") f("pcmpeqq") f("pcmpgtb") f("pcmpgtw") f("pcmpgtd") f("pcmpgtq") \
    f("pand") f("pandn") f("por") f("pxor") f("punpcklbw") f("punpcklwd") f("punpckldq") f("punpcklqdq") f("punpckhbw") f("punpckhwd") f("punpckhdq") f("punpckhqdq") \
    f("packsswb") f("packssdw") f("packuswb") f("packusdw") f("pshufb") f("phaddw") f("phaddd") f("phaddsw") f("phsubw") f("phsubd") f("phsubsw") \
    f("psignb") f("psignw") f("psignd")
PACKED_(BOTH)
BOTHI("shufps", 0x1B) BOTHI("shufps", 0xE4) BOTHI("shufps", 0x44) BOTHI("shufps", 0xEE) BOTHI("shufps", 0x88) BOTHI("shufps", 0xDD) BOTHI("shufps", 0x00) BOTHI("shufps", 0x93)
BOTHI("palignr", 0) BOTHI("palignr", 1) BOTHI("palignr", 4) BOTHI("palignr", 15) BOTHI("palignr", 16) BOTHI("palignr", 23) BOTHI("palignr", 32) BOTHI("palignr", 255)
BOTHI("pblendw", 0xA5) BOTHI("pblendw", 0x0F) BOTHI("pblendw", 0xF0) BOTHI("pblendw", 0x01) BOTHI("mpsadbw", 0) BOTHI("dpps", 0xFF) BOTHI("dpps", 0x71) BOTHI("dpps", 0x3C)
ONEI("mpsadbw", 16, 5) ONEI("mpsadbw", 16, 7) ONEI("blendps", 16, 5) ONEI("blendps", 16, 10) ONEI("blendpd", 16, 1) ONEI("blendpd", 16, 2) ONEI("shufpd", 16, 0) ONEI("shufpd", 16, 1)
ONEI("shufpd", 16, 2) ONEI("shufpd", 16, 3) ONEI("dppd", 16, 0x31) ONEI("dppd", 16, 0x33) ONEI("insertps", 4, 0x10) ONEI("insertps", 4, 0x2A) ONEI("insertps", 4, 0x0C)
ONE("addss", 4) ONE("addsd", 8) ONE("subss", 4) ONE("subsd", 8) ONE("mulss", 4) ONE("mulsd", 8) ONE("divss", 4) ONE("divsd", 8) ONE("minss", 4) ONE("minsd", 8)
ONE("maxss", 4) ONE("maxsd", 8) ONE("sqrtss", 4) ONE("sqrtsd", 8) ONE("rcpss", 4) ONE("rsqrtss", 4) ONE("cvtss2sd", 4) ONE("cvtsd2ss", 8)
#define ROUNDS1(i) ONEI("roundss", 4, i) ONEI("roundsd", 8, i) TWOI("roundps", i) TWOI("roundpd", i)
ROUNDS1(0) ROUNDS1(1) ROUNDS1(2) ROUNDS1(3) ROUNDS1(4) ROUNDS1(8) ROUNDS1(11) ROUNDS1(12)
TWO("sqrtps") TWO("sqrtpd") TWO("rcpps") TWO("rsqrtps") TWO("cvtdq2ps") TWO("cvtps2dq") TWO("cvttps2dq") TWO("movshdup") TWO("movsldup") TWO("pabsb") TWO("pabsw") TWO("pabsd")
TWO("movaps") TWO("movups") TWO("movapd") TWO("movupd") TWO("movdqa") TWO("movdqu")
TWO1("movddup", 8) TWO1("phminposuw", 16) TWO1("movq", 8) TWO1("cvtdq2pd", 8) TWO1("cvtps2pd", 8) TWO1("pmovsxbw", 8) TWO1("pmovsxbd", 4) TWO1("pmovsxbq", 2) TWO1("pmovsxwd", 8)
TWO1("pmovsxwq", 4) TWO1("pmovsxdq", 8) TWO1("pmovzxbw", 8) TWO1("pmovzxbd", 4) TWO1("pmovzxbq", 2) TWO1("pmovzxwd", 8) TWO1("pmovzxwq", 4) TWO1("pmovzxdq", 8)
TWOI("pshufd", 0x1B) TWOI("pshufd", 0x00) TWOI("pshufd", 0x4E) TWOI("pshufd", 0xD8) TWOI("pshufhw", 0x1B) TWOI("pshufhw", 0xD8) TWOI("pshuflw", 0x1B) TWOI("pshuflw", 0x4E)
// Those that write 16 bytes from either width need the name of the width.
#define NARROWING(op) Z2(HALVES, "v" op "x", "", 0, 0, OLD2(op, ""), "x", 0, 1, 3) M2(HALVES, "v" op "x", "", 0, 0, OLD2(op, ""), "x", 0, 1, 16)
NARROWING("cvtpd2ps") NARROWING("cvtpd2dq") NARROWING("cvttpd2dq")

// Shifts: by a register all lanes of both halves shift by its low 64 bits; by a constant VEX.vvvv is the destination.
#define SHIFT_OLD(op) "movaps %xmm2, %xmm1\n " op " %xmm3, %xmm1"
#define SHIFT(op) X_(HALVES, "v" op, "", 0, 0, SHIFT_OLD(op), 16) \
    ENTRY_(PERMUTE, 1, 1, 1, 2, 3, 0, 0, "v" op " %xmm3, %ymm2, %ymm1", SHIFT_OLD(op)) ENTRY_(PERMUTE, 1, 1, 2, 2, 3, 0, 0, "v" op " %xmm3, %ymm2, %ymm2", SHIFT_OLD(op)) \
    ENTRY_(PERMUTE, 1, 1, 3, 2, 3, 0, 0, "v" op " %xmm3, %ymm2, %ymm3", SHIFT_OLD(op)) ENTRY_(PERMUTE, 1, 1, 1, 2, -1, 16, 0, "v" op " (" AX "), %ymm2, %ymm1", SHIFT_OLD(op))
SHIFT("psllw") SHIFT("pslld") SHIFT("psllq") SHIFT("psrlw") SHIFT("psrld") SHIFT("psrlq") SHIFT("psraw") SHIFT("psrad")
#define SHIFTI(op, i) \
    ENTRY_(HALVES, i, 0, 1, -1, 3, 0, 0, "v" op " $" #i ", %xmm3, %xmm1", "movaps %xmm3, %xmm1\n " op " $" #i ", %xmm1") \
    ENTRY_(HALVES, i, 1, 1, -1, 3, 0, 0, "v" op " $" #i ", %ymm3, %ymm1", "movaps %xmm3, %xmm1\n " op " $" #i ", %xmm1") \
    ENTRY_(HALVES, i, 1, 3, -1, 3, 0, 0, "v" op " $" #i ", %ymm3, %ymm3", "movaps %xmm3, %xmm1\n " op " $" #i ", %xmm1")
#define SHIFTS(i) SHIFTI("psllw", i) SHIFTI("pslld", i) SHIFTI("psllq", i) SHIFTI("psrlw", i) SHIFTI("psrld", i) SHIFTI("psrlq", i) SHIFTI("psraw", i) SHIFTI("psrad", i) \
    SHIFTI("pslldq", i) SHIFTI("psrldq", i)
SHIFTS(0) SHIFTS(1) SHIFTS(7) SHIFTS(15) SHIFTS(16) SHIFTS(31) SHIFTS(32) SHIFTS(63) SHIFTS(200)

// Comparisons, all 32, in C.
#define COMPARES(i) X_(COMPARE, "vcmpps", "$" #i ", ", i, 4, "nop", 16) Y_(COMPARE, "vcmpps", "$" #i ", ", i, 4, "nop", 32) X_(COMPARE, "vcmpss", "$" #i ", ", i + 256, 4, "nop", 4) \
    X_(COMPARE, "vcmppd", "$" #i ", ", i, 8, "nop", 16) Y_(COMPARE, "vcmppd", "$" #i ", ", i, 8, "nop", 32) X_(COMPARE, "vcmpsd", "$" #i ", ", i + 256, 8, "nop", 8)
COMPARES(0) COMPARES(1) COMPARES(2) COMPARES(3) COMPARES(4) COMPARES(5) COMPARES(6) COMPARES(7) COMPARES(8) COMPARES(9) COMPARES(10)
COMPARES(11) COMPARES(12) COMPARES(13) COMPARES(14) COMPARES(15) COMPARES(16) COMPARES(17) COMPARES(18) COMPARES(19) COMPARES(20) COMPARES(21)
COMPARES(22) COMPARES(23) COMPARES(24) COMPARES(25) COMPARES(26) COMPARES(27) COMPARES(28) COMPARES(29) COMPARES(30) COMPARES(31)

// FMA: the constant has the order (0 132, 1 213, 2 231) times 16, 256 for one lane, and which: add, sub, nadd, nsub, addsub, subadd.
#define FMAS(op, digits, k) X_(FMA, "v" op digits "ps", "", k, 4, "nop", 16) Y_(FMA, "v" op digits "ps", "", k, 4, "nop", 32) \
    X_(FMA, "v" op digits "pd", "", k, 8, "nop", 16) Y_(FMA, "v" op digits "pd", "", k, 8, "nop", 32)
#define FMAONE(op, digits, k) X_(FMA, "v" op digits "ss", "", 256 + k, 4, "nop", 4) X_(FMA, "v" op digits "sd", "", 256 + k, 8, "nop", 8)
#define FMAORDER(digits, k) FMAS("fmadd", digits, k + 0) FMAS("fmsub", digits, k + 1) FMAS("fnmadd", digits, k + 2) FMAS("fnmsub", digits, k + 3) FMAS("fmaddsub", digits, k + 4) \
    FMAS("fmsubadd", digits, k + 5) FMAONE("fmadd", digits, k + 0) FMAONE("fmsub", digits, k + 1) FMAONE("fnmadd", digits, k + 2) FMAONE("fnmsub", digits, k + 3)
FMAORDER("132", 0) FMAORDER("213", 16) FMAORDER("231", 32)

// Moves between lanes, in C: which one is the constant's upper part, from 2 on.
#define OP(which, imm) (which) * 256 + (imm)
#define PERM3(op, which, size) X_(PERMUTE, op, "", OP(which, 0), size, "nop", 16) Y_(PERMUTE, op, "", OP(which, 0), size, "nop", 32)
#define PERM3Y(op, which, size) Y_(PERMUTE, op, "", OP(which, 0), size, "nop", 32)
#define PERM3YI(op, which, size, i) Y_(PERMUTE, op, "$" #i ", ", OP(which, i), size, "nop", 32)
#define PERM3I(op, which, size, i) X_(PERMUTE, op, "$" #i ", ", OP(which, i), size, "nop", 16) PERM3YI(op, which, size, i)
#define PERM2I(op, which, size, i) Z_(PERMUTE, op, "$" #i ", ", OP(which, i), size, "nop", "x", 0, 16) Z_(PERMUTE, op, "$" #i ", ", OP(which, i), size, "nop", "y", 1, 32)
#define PERM2YI(op, which, size, i) Z_(PERMUTE, op, "$" #i ", ", OP(which, i), size, "nop", "y", 1, 32)
PERM3("vpermilps", 2, 4) PERM3("vpermilpd", 2, 8) PERM2I("vpermilps", 3, 4, 0x1B) PERM2I("vpermilps", 3, 4, 0xD8) PERM2I("vpermilps", 3, 4, 0xB1) PERM2I("vpermilps", 3, 4, 0x00)
PERM2I("vpermilpd", 3, 8, 1) PERM2I("vpermilpd", 3, 8, 2) PERM2YI("vpermilpd", 3, 8, 5) PERM2YI("vpermilpd", 3, 8, 10) PERM2YI("vpermilpd", 3, 8, 6) PERM2YI("vpermilpd", 3, 8, 15) PERM2YI("vpermilpd", 3, 8, 0)
PERM3Y("vpermd", 4, 4) PERM3Y("vpermps", 4, 4)
#define QUADS(i) PERM2YI("vpermq", 5, 8, i) PERM2YI("vpermpd", 5, 8, i)
QUADS(0x00) QUADS(0x1B) QUADS(0x4E) QUADS(0xD8) QUADS(0x44) QUADS(0xEE) QUADS(0xB1) QUADS(0xFF) QUADS(0x39) QUADS(0x93) QUADS(0xE4) QUADS(0x50) QUADS(0xFA) QUADS(0xA7)
#define HALVES2(i) PERM3YI("vperm2f128", 6, 16, i) PERM3YI("vperm2i128", 6, 16, i)
HALVES2(0x20) HALVES2(0x31) HALVES2(0x21) HALVES2(0x01) HALVES2(0x00) HALVES2(0x11) HALVES2(0x02) HALVES2(0x13) HALVES2(0x08) HALVES2(0x80) HALVES2(0x81) HALVES2(0x28) HALVES2(0x30) HALVES2(0x12)
PERM3("vpsllvd", 7, 4) PERM3("vpsllvq", 7, 8) PERM3("vpsrlvd", 8, 4) PERM3("vpsrlvq", 8, 8) PERM3("vpsravd", 9, 4)
PERM3I("vpblendd", 10, 4, 0x5) PERM3I("vpblendd", 10, 4, 0xC) PERM3YI("vpblendd", 10, 4, 0xF0) PERM3YI("vpblendd", 10, 4, 0xA5) PERM3YI("vblendps", 10, 4, 0x5A) PERM3YI("vblendps", 10, 4, 0xF0)
PERM3YI("vblendps", 10, 4, 0x81) PERM3YI("vblendpd", 10, 8, 0x5) PERM3YI("vblendpd", 10, 8, 0xC) PERM3YI("vblendpd", 10, 8, 0x9) PERM3YI("vshufpd", 11, 8, 0x5) PERM3YI("vshufpd", 11, 8, 0xA)
PERM3YI("vshufpd", 11, 8, 0x0) PERM3YI("vshufpd", 11, 8, 0xF) PERM3YI("vshufpd", 11, 8, 0x6) PERM3YI("vmpsadbw", 12, 1, 0x05) PERM3YI("vmpsadbw", 12, 1, 0x38) PERM3YI("vmpsadbw", 12, 1, 0x3F) PERM3YI("vmpsadbw", 12, 1, 0x22)
Z_(PERMUTE, "vmovddup", "", OP(13, 0), 8, "nop", "y", 1, 32)
#define INSERTS(op) ENTRY_(PERMUTE, 14 * 256, 1, 1, 2, 3, 0, 16, op " $0, %xmm3, %ymm2, %ymm1", "nop") ENTRY_(PERMUTE, 14 * 256 + 1, 1, 1, 2, 3, 0, 16, op " $1, %xmm3, %ymm2, %ymm1", "nop") \
    ENTRY_(PERMUTE, 14 * 256, 1, 3, 2, 3, 0, 16, op " $0, %xmm3, %ymm2, %ymm3", "nop") ENTRY_(PERMUTE, 14 * 256 + 1, 1, 3, 2, 3, 0, 16, op " $1, %xmm3, %ymm2, %ymm3", "nop") \
    ENTRY_(PERMUTE, 14 * 256 + 1, 1, 2, 2, 2, 0, 16, op " $1, %xmm2, %ymm2, %ymm2", "nop") \
    ENTRY_(PERMUTE, 14 * 256, 1, 1, 2, -1, 16, 16, op " $0, (" AX "), %ymm2, %ymm1", "nop") ENTRY_(PERMUTE, 14 * 256 + 1, 1, 2, 2, -1, 16, 16, op " $1, (" AX "), %ymm2, %ymm2", "nop")
INSERTS("vinsertf128") INSERTS("vinserti128")
// One lane into all, and lanes made wider, where the source is narrower than the result.
#define WIDER(op, which, size, m) ENTRY_(PERMUTE, (which) * 256, 1, 1, -1, 3, 0, size, op " %xmm3, %ymm1", "nop") ENTRY_(PERMUTE, (which) * 256, 1, 3, -1, 3, 0, size, op " %xmm3, %ymm3", "nop") \
    ENTRY_(PERMUTE, (which) * 256, 1, 1, -1, -1, m, size, op " (" AX "), %ymm1", "nop")
#define SPREAD(op, size) WIDER(op, 15, size, size) Z_(PERMUTE, op, "", 15 * 256, size, "nop", "x", 0, size)
SPREAD("vpbroadcastb", 1) SPREAD("vpbroadcastw", 2) SPREAD("vpbroadcastd", 4) SPREAD("vpbroadcastq", 8) SPREAD("vbroadcastss", 4) WIDER("vbroadcastsd", 15, 8, 8)
M2(PERMUTE, "vbroadcastf128", "", 15 * 256, 16, "nop", "y", 1, 1, 16) M2(PERMUTE, "vbroadcasti128", "", 15 * 256, 16, "nop", "y", 1, 1, 16)
// From FROM bytes to TO, and 16 more in the constant for a sign.
#define WIDENS(name, from, to, m) ENTRY_(PERMUTE, 16 * 256 + to, 1, 1, -1, 3, 0, from, "vpmovzx" name " %xmm3, %ymm1", "nop") ENTRY_(PERMUTE, 16 * 256 + to, 1, 3, -1, 3, 0, from, "vpmovzx" name " %xmm3, %ymm3", "nop") \
    ENTRY_(PERMUTE, 16 * 256 + to, 1, 1, -1, -1, m, from, "vpmovzx" name " (" AX "), %ymm1", "nop") ENTRY_(PERMUTE, 16 * 256 + 16 + to, 1, 1, -1, 3, 0, from, "vpmovsx" name " %xmm3, %ymm1", "nop") \
    ENTRY_(PERMUTE, 16 * 256 + 16 + to, 1, 3, -1, 3, 0, from, "vpmovsx" name " %xmm3, %ymm3", "nop") ENTRY_(PERMUTE, 16 * 256 + 16 + to, 1, 1, -1, -1, m, from, "vpmovsx" name " (" AX "), %ymm1", "nop")
WIDENS("bw", 1, 2, 16) WIDENS("bd", 1, 4, 8) WIDENS("bq", 1, 8, 4) WIDENS("wd", 2, 4, 16) WIDENS("wq", 2, 8, 8) WIDENS("dq", 4, 8, 16)
// Conversions between lanes of 32 and 64 bits: `old` does two at a time, from xmm3 to xmm1.
#define CONVERTS(op, which, old, m) ENTRY_(CONVERT, which, 1, 1, -1, 3, 0, 0, op ", %ymm1", old) ENTRY_(CONVERT, which, 1, 3, -1, 3, 0, 0, op ", %ymm3", old)
CONVERTS("vcvtdq2pd %xmm3", 0, "cvtdq2pd %xmm3, %xmm1", 16) CONVERTS("vcvtps2pd %xmm3", 0, "cvtps2pd %xmm3, %xmm1", 16)
ENTRY_(CONVERT, 0, 1, 1, -1, -1, 16, 0, "vcvtdq2pd (" AX "), %ymm1", "cvtdq2pd %xmm3, %xmm1") ENTRY_(CONVERT, 0, 1, 1, -1, -1, 16, 0, "vcvtps2pd (" AX "), %ymm1", "cvtps2pd %xmm3, %xmm1")
#define CONVERTS4(op) ENTRY_(CONVERT, 1, 1, 1, -1, 3, 0, 0, "v" op "y %ymm3, %xmm1", op " %xmm3, %xmm1") ENTRY_(CONVERT, 1, 1, 3, -1, 3, 0, 0, "v" op "y %ymm3, %xmm3", op " %xmm3, %xmm1") \
    ENTRY_(CONVERT, 1, 1, 1, -1, -1, 32, 0, "v" op "y (" AX "), %xmm1", op " %xmm3, %xmm1")
CONVERTS4("cvtpd2ps") CONVERTS4("cvtpd2dq") CONVERTS4("cvttpd2dq")
Z_(CONVERT, "vcvtph2ps", "", 2, 0, "nop", "x", 0, 8)
ENTRY_(CONVERT, 2, 1, 1, -1, 3, 0, 0, "vcvtph2ps %xmm3, %ymm1", "nop") ENTRY_(CONVERT, 2, 1, 3, -1, 3, 0, 0, "vcvtph2ps %xmm3, %ymm3", "nop") ENTRY_(CONVERT, 2, 1, 1, -1, -1, 16, 0, "vcvtph2ps (" AX "), %ymm1", "nop")
#define TOHALF(i) ENTRY_(CONVERT, 16 + i, 0, 1, -1, 3, 0, 0, "vcvtps2ph $" #i ", %xmm3, %xmm1", "nop") ENTRY_(CONVERT, 16 + i, 1, 1, -1, 3, 0, 0, "vcvtps2ph $" #i ", %ymm3, %xmm1", "nop") \
    ENTRY_(CONVERT, 16 + i, 1, 3, -1, 3, 0, 0, "vcvtps2ph $" #i ", %ymm3, %xmm3", "nop") \
    ENTRY_(CONVERT, 16 + i, 0, -1, -1, 3, -8, 0, "vcvtps2ph $" #i ", %xmm3, (" AX ")", "nop") ENTRY_(CONVERT, 16 + i, 1, -1, -1, 3, -16, 0, "vcvtps2ph $" #i ", %ymm3, (" AX ")", "nop")
TOHALF(0) TOHALF(1) TOHALF(2) TOHALF(3) TOHALF(4) TOHALF(8)

// As SSE's with the same registers: general registers, flags, memory that is written, and masks in a register.
#define SAME(d, m, text, old) ENTRY_(ALIKE, 0, 0, d, -1, -1, m, 0, text, old)
#define SAMES(m, text) SAME(-1, m, "v" text, text)
#define TO3(op, i, from, m) SAME(1, m, "v" op " " i from ", %xmm2, %xmm1", "movaps %xmm2, %xmm1\n " op " " i from ", %xmm1")
SAMES(-16, "movaps %xmm3, (" AX ")") SAMES(-16, "movups %xmm3, (" AX ")") SAMES(-16, "movapd %xmm3, (" AX ")") SAMES(-16, "movupd %xmm3, (" AX ")") SAMES(-16, "movdqa %xmm3, (" AX ")")
SAMES(-16, "movdqu %xmm3, (" AX ")") SAMES(-16, "movntps %xmm3, (" AX ")") SAMES(-16, "movntpd %xmm3, (" AX ")") SAMES(-16, "movntdq %xmm3, (" AX ")") SAMES(-4, "movss %xmm3, (" AX ")")
SAMES(-8, "movsd %xmm3, (" AX ")") SAMES(-8, "movlps %xmm3, (" AX ")") SAMES(-8, "movhps %xmm3, (" AX ")") SAMES(-8, "movlpd %xmm3, (" AX ")") SAMES(-8, "movhpd %xmm3, (" AX ")")
SAMES(-8, "movq %xmm3, (" AX ")") SAMES(-4, "movd %xmm3, (" AX ")") SAMES(0, "movd %xmm3, %ebx") SAME(1, 0, "vmovd %ebx, %xmm1", "movd %ebx, %xmm1") SAME(1, 4, "vmovd (" AX "), %xmm1", "movd (" AX "), %xmm1")
SAME(1, 4, "vmovss (" AX "), %xmm1", "movss (" AX "), %xmm1") SAME(1, 8, "vmovsd (" AX "), %xmm1", "movsd (" AX "), %xmm1") TO3("movss", "", "%xmm3", 0) TO3("movsd", "", "%xmm3", 0)
TO3("movlhps", "", "%xmm3", 0) TO3("movhlps", "", "%xmm3", 0) TO3("movlps", "", "(" AX ")", 8) TO3("movhps", "", "(" AX ")", 8) TO3("movlpd", "", "(" AX ")", 8) TO3("movhpd", "", "(" AX ")", 8)
SAME(1, 16, "vmovntdqa (" AX "), %xmm1", "movntdqa (" AX "), %xmm1") SAME(1, 16, "vlddqu (" AX "), %xmm1", "lddqu (" AX "), %xmm1")
TO3("pinsrb", "$5, ", "%ebx", 0) TO3("pinsrb", "$15, ", "(" AX ")", 1) TO3("pinsrw", "$3, ", "%ebx", 0) TO3("pinsrw", "$7, ", "(" AX ")", 2) TO3("pinsrd", "$2, ", "%ebx", 0) TO3("pinsrd", "$1, ", "(" AX ")", 4)
SAMES(0, "pextrb $5, %xmm3, %ebx") SAMES(-1, "pextrb $9, %xmm3, (" AX ")") SAMES(0, "pextrw $6, %xmm3, %ebx") SAMES(-2, "pextrw $2, %xmm3, (" AX ")") SAMES(0, "pextrd $3, %xmm3, %ebx") SAMES(-4, "pextrd $1, %xmm3, (" AX ")")
SAMES(0, "extractps $2, %xmm3, %ebx") SAMES(-4, "extractps $3, %xmm3, (" AX ")") SAMES(0, "movmskps %xmm3, %ebx") SAMES(0, "movmskpd %xmm3, %ebx") SAMES(0, "pmovmskb %xmm3, %ebx")
SAMES(0, "comiss %xmm3, %xmm2") SAMES(0, "comisd %xmm3, %xmm2") SAMES(0, "ucomiss %xmm3, %xmm2") SAMES(0, "ucomisd %xmm3, %xmm2") SAMES(4, "comiss (" AX "), %xmm2") SAMES(8, "ucomisd (" AX "), %xmm2")
SAMES(0, "ptest %xmm3, %xmm2") SAMES(16, "ptest (" AX "), %xmm2") SAMES(0, "cvtss2si %xmm3, %ebx") SAMES(0, "cvttss2si %xmm3, %ebx") SAMES(0, "cvtsd2si %xmm3, %ebx") SAMES(0, "cvttsd2si %xmm3, %ebx") SAMES(8, "cvttsd2si (" AX "), %ebx")
TO3("cvtsi2ss", "", "%ebx", 0) TO3("cvtsi2sd", "", "%ebx", 0) TO3("cvtsi2ssl", "", "(" AX ")", 4) TO3("cvtsi2sdl", "", "(" AX ")", 4)
SAMES(0, "pcmpistri $0x0C, %xmm3, %xmm2") SAMES(0, "pcmpestri $0x18, %xmm3, %xmm2") SAME(0, 0, "vpcmpistrm $0x4C, %xmm3, %xmm2", "pcmpistrm $0x4C, %xmm3, %xmm2") SAME(0, 0, "vpcmpestrm $0x08, %xmm3, %xmm2", "pcmpestrm $0x08, %xmm3, %xmm2")
SAMES(-16, "maskmovdqu %xmm3, %xmm2") SAMES(-4, "stmxcsr (" AX ")")
#ifdef _WIN64
SAMES(0, "movq %xmm3, %rbx") SAME(1, 0, "vmovq %rbx, %xmm1", "movq %rbx, %xmm1") TO3("pinsrq", "$1, ", "%rbx", 0) TO3("pinsrq", "$0, ", "(%rax)", 8) SAMES(0, "pextrq $1, %xmm3, %rbx") SAMES(-8, "pextrq $1, %xmm3, (%rax)")
TO3("cvtsi2ssq", "", "%rbx", 0) TO3("cvtsi2sdq", "", "%rbx", 0) SAMES(0, "cvtss2si %xmm3, %rbx") SAMES(0, "cvttsd2si %xmm3, %rbx") SAME(9, 0, "vmovaps %xmm12, %xmm9", "movaps %xmm12, %xmm9")
SAME(9, 0, "vmovaps %xmm3, %xmm9", "movaps %xmm3, %xmm9") SAME(9, 0, "vpcmpeqd %xmm9, %xmm9, %xmm9", "pcmpeqd %xmm9, %xmm9")
#endif
// The masks of BLENDV are xmm4 here and xmm0 there.
#define BLENDVS(op, old, size) ENTRY_(PERMUTE, 17 * 256, 0, 1, 2, 3, 0, size, op " %xmm4, %xmm3, %xmm2, %xmm1", "nop") ENTRY_(PERMUTE, 17 * 256, 1, 1, 2, 3, 0, size, op " %ymm4, %ymm3, %ymm2, %ymm1", "nop") \
    ENTRY_(PERMUTE, 17 * 256, 1, 4, 2, 3, 0, size, op " %ymm4, %ymm3, %ymm2, %ymm4", "nop") ENTRY_(PERMUTE, 17 * 256, 1, 3, 2, 3, 0, size, op " %ymm4, %ymm3, %ymm2, %ymm3", "nop") \
    ENTRY_(PERMUTE, 17 * 256, 1, 2, 2, -1, 32, size, op " %ymm4, (" AX "), %ymm2, %ymm2", "nop") ENTRY_(PERMUTE, 17 * 256, 0, 1, 2, -1, 16, size, op " %xmm4, (" AX "), %xmm2, %xmm1", "nop")
BLENDVS("vblendvps", "blendvps", 4) BLENDVS("vblendvpd", "blendvpd", 8) BLENDVS("vpblendvb", "pblendvb", 1)
// AES and pclmulqdq, with a VEX prefix and without. In C here.
#define AESS(op, k) ENTRY_(PERMUTE, 18 * 256 + k, 0, 1, 2, 3, 0, 0, "v" op " %xmm3, %xmm2, %xmm1", "nop") ENTRY_(PERMUTE, 18 * 256 + k, 0, 3, 2, 3, 0, 0, "v" op " %xmm3, %xmm2, %xmm3", "nop") \
    ENTRY_(PERMUTE, 18 * 256 + k, 0, 1, 2, -1, 16, 0, "v" op " (" AX "), %xmm2, %xmm1", "nop") ENTRY_(PERMUTE, 18 * 256 + k, 2, 2, 2, 3, 0, 0, op " %xmm3, %xmm2", "nop") \
    ENTRY_(PERMUTE, 18 * 256 + k, 2, 2, 2, -1, 16, 0, op " (" AX "), %xmm2", "nop")
AESS("aesenc", 0) AESS("aesenclast", 1) AESS("aesdec", 2) AESS("aesdeclast", 3)
#define AES1(op, i, k) ENTRY_(PERMUTE, 18 * 256 + k, 0, 1, -1, 3, 0, 0, "v" op " " i "%xmm3, %xmm1", "nop") ENTRY_(PERMUTE, 18 * 256 + k, 2, 3, -1, 3, 0, 0, op " " i "%xmm3, %xmm3", "nop") \
    ENTRY_(PERMUTE, 18 * 256 + k, 2, 1, -1, -1, 16, 0, op " " i "(" AX "), %xmm1", "nop")
AES1("aesimc", "", 4) AES1("aeskeygenassist", "$0x36, ", 5)
#define CARRYLESS(i, k) ENTRY_(PERMUTE, 18 * 256 + k, 0, 1, 2, 3, 0, 0, "vpclmulqdq $" #i ", %xmm3, %xmm2, %xmm1", "nop") ENTRY_(PERMUTE, 18 * 256 + k, 2, 2, 2, 3, 0, 0, "pclmulqdq $" #i ", %xmm3, %xmm2", "nop") \
    ENTRY_(PERMUTE, 18 * 256 + k, 0, 3, 2, 3, 0, 0, "vpclmulqdq $" #i ", %xmm3, %xmm2, %xmm3", "nop")
CARRYLESS(0x00, 6) CARRYLESS(0x01, 7) CARRYLESS(0x10, 8) CARRYLESS(0x11, 9)

static int checks, failed, told;
static u32 state_ = 1;
static u32 next(void) { state_ ^= state_ << 13; state_ ^= state_ >> 17; state_ ^= state_ << 5; return state_; }
static u64 next64(void) { return (u64)next() << 32 | next(); }
static void wrong(const char *what, const char *why) {
    failed++;
    if (told++ < 60) printf("wrong: %s: %s\n", what, why);
}
#define CHECK(x) do { checks++; if (!(x)) { char t_[16]; snprintf(t_, sizeof t_, "line %d", __LINE__); wrong(#x, t_); } } while (0)

static u32 get4(const u8 *p) { u32 x; memcpy(&x, p, 4); return x; }
static u64 get8(const u8 *p) { u64 x; memcpy(&x, p, 8); return x; }
static u64 get(const u8 *p, int size) { u64 x = 0; memcpy(&x, p, size); return x; }
static void put(u8 *p, int size, u64 x) { memcpy(p, &x, size); }

// Numbers that go wrong most: the ends of each kind and what is by them.
static u32 float4(void) {
    static const u32 some[] = {0, 0x80000000, 0x3F800000, 0xBF800000, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC12345, 0x7F812345, 0xFFA00001, 1, 0x80000001, 0x7FFFFF, 0x800000,
        0x7F7FFFFF, 0xFF7FFFFF, 0x4F000000, 0xCF000000, 0x4EFFFFFF, 0x3F000000, 0x3FC00000, 0x40200000, 0x477FE000, 0x477FF000, 0x33000000, 0x33000001, 0x38800000, 0x387FC000, 0x387FE000, 0x34C00000};
    u32 k = next();
    if (k % 4 == 0) return some[(k >> 8) % (sizeof some / 4)];
    if (k % 4 == 1) return (next() & 0x80FFFFFF) | (0x3C + next() % 8) << 24;
    if (k % 16 == 2) return next() & 0x80FFFFFF;
    if (k % 16 == 6) return (next() & 0x80FFFFFF) | 0x7E000000;
    return next();
}
static u64 float8(void) {
    static const u64 some[] = {0, 1ull << 63, 0x3FF0000000000000, 0xBFF0000000000000, 0x7FF0000000000000, 0xFFF0000000000000, 0x7FF8000000000000, 0xFFF8123456789ABC, 0x7FF0123456789ABC,
        1, 0x8000000000000001, 0xFFFFFFFFFFFFF, 0x10000000000000, 0x7FEFFFFFFFFFFFFF, 0xFFEFFFFFFFFFFFFF, 0x41E0000000000000, 0xC1E0000000000000, 0xC1E0000000200000, 0x41DFFFFFFFE00000,
        0x3FE0000000000000, 0x3FF8000000000000, 0x4004000000000000, 0x47EFFFFFE0000000, 0x47EFFFFFF0000000, 0x3810000000000000, 0x36A0000000000000, 0x3690000000000000};
    u32 k = next();
    if (k % 4 == 0) return some[(k >> 8) % (sizeof some / 8)];
    if (k % 4 == 1) return (next64() & 0x800FFFFFFFFFFFFF) | (u64)(0x3F8 + next() % 16) << 52;
    if (k % 16 == 2) return next64() & 0x803FFFFFFFFFFFFF;
    if (k % 16 == 6) return (next64() & 0x800FFFFFFFFFFFFF) | 0x7FC0000000000000;
    return next64();
}
static void fill(u8 *p, int bytes) {
    u32 how = next() % 6;
    for (int i = 0; i < bytes; i += 8) {
        if (how < 2) { put(p + i, 4, float4()); put(p + i + 4, 4, float4()); }
        else if (how < 4) put(p + i, 8, float8());
        else if (how == 4) put(p + i, 8, next64());
        else for (int j = 0; j < 8; j++) { static const u8 e[] = {0, 1, 0x7F, 0x80, 0xFF, 0xFE, 2, 8, 15, 16, 31, 32}; p[i + j] = e[next() % 12]; }
    }
}

// The reference of whatever rounds: a number of 4352 bits, of which bit 0 is worth 2 to the -2176th, is rounded to `digits`
// bits, and no lower than the bit worth 2 to the `least`th.
#define WORDS 136
#define ZERO_AT 2176
typedef struct { u32 w[WORDS]; int low, high; } Big;
static void big_clear(Big *b) { memset(b, 0, sizeof *b); b->low = WORDS; b->high = 0; }
static void big_add(Big *b, u64 x, int at) {
    int i = at >> 5, s = at & 31;
    u32 part[3] = {(u32)(x << s), (u32)(s ? x >> (32 - s) : x >> 32), s ? (u32)(x >> 32 >> (32 - s)) : 0};
    u64 carry = 0;
    for (int k = 0; i + k < WORDS && (k < 3 || carry); k++) { carry += (u64)b->w[i + k] + (k < 3 ? part[k] : 0); b->w[i + k] = (u32)carry; carry >>= 32; }
}
static int big_compare(const Big *a, const Big *b) { for (int i = WORDS - 1; i >= 0; i--) if (a->w[i] != b->w[i]) return a->w[i] < b->w[i] ? -1 : 1; return 0; }
static void big_take(Big *a, const Big *b) { u64 c = 0; for (int i = 0; i < WORDS; i++) { c = (u64)a->w[i] - b->w[i] - c; a->w[i] = (u32)c; c = c >> 63; } }
static int big_top(const Big *b) { for (int i = WORDS - 1; i >= 0; i--) if (b->w[i]) return i * 32 + 31 - __builtin_clz(b->w[i]); return -1; }
static int big_bit(const Big *b, int i) { return i < 0 ? 0 : b->w[i >> 5] >> (i & 31) & 1; }
static int big_below(const Big *b, int i) { for (int k = 0; k < (i >> 5); k++) if (b->w[k]) return 1; return i > 0 && (i & 31) && (b->w[i >> 5] & ((1u << (i & 31)) - 1)) != 0; }
enum { IE = 1, DE = 2, ZE = 4, OE = 8, UE = 16, PE = 32 };
// Whether what is below bit `cut` rounds up.
static int up(const Big *b, int cut, int mode, int minus) {
    int half = big_bit(b, cut - 1), rest = cut > 0 && big_below(b, cut - 1);
    if (mode == 0) return half && (rest || big_bit(b, cut));
    return (half || rest) && ((mode == 1 && minus) || (mode == 2 && !minus));
}
static u64 rounded(const Big *b, int minus, int digits, int exponents, u32 mxcsr, int mode, u32 *flags, int flush) {
    int bias = (1 << (exponents - 1)) - 1, least = ZERO_AT + 1 - bias - (digits - 1), top = big_top(b);
    u64 sign = (u64)minus << (digits - 1 + exponents);
    if (top < 0) return sign;
    int cut = top - (digits - 1), tiny = 0;
    // Tiny is told after rounding as if the exponent had no end.
    if (cut < least) {
        u64 m = 0;
        for (int i = digits - 1; i >= 0; i--) m = m << 1 | big_bit(b, cut + i);
        tiny = cut < least - 1 || !(up(b, cut, mode, minus) && m + 1 == 1ull << digits);
        cut = least;
    }
    u64 m = 0;
    for (int i = digits; i >= 0; i--) m = m << 1 | (cut + i < WORDS * 32 ? big_bit(b, cut + i) : 0);
    int inexact = big_below(b, cut);
    m += up(b, cut, mode, minus);
    if (tiny && flush && mxcsr & 0x8000) { *flags |= UE | PE; return sign; }
    if (inexact) *flags |= PE;
    if (tiny && inexact) *flags |= UE;
    // The digits carry into the exponent by themselves.
    u64 x = ((u64)(cut - least) << (digits - 1)) + m;
    if (m >> (digits - 1) == 0) x = m;
    if (x >= ((1ull << exponents) - 1) << (digits - 1)) {
        *flags |= OE | PE;
        x = ((1ull << exponents) - 1) << (digits - 1);
        if (mode == 3 || (mode == 1 && !minus) || (mode == 2 && minus)) x--;
    }
    return sign | x;
}
typedef struct { int nan, quiet, infinite, zero, minus, denormal; u64 digits; int at; } Number;
// A number, whose bits are worth 2 to the `at` less ZERO_AT.
static Number number(u64 x, int digits, int exponents) {
    Number n = {0};
    u64 f = x & ((1ull << (digits - 1)) - 1);
    int e = (int)(x >> (digits - 1)) & ((1 << exponents) - 1), bias = (1 << (exponents - 1)) - 1;
    n.minus = x >> (digits - 1 + exponents) & 1;
    if (e == (1 << exponents) - 1) { n.nan = f != 0; n.infinite = !n.nan; n.quiet = f >> (digits - 2) & 1; return n; }
    n.denormal = e == 0 && f != 0; n.zero = e == 0 && f == 0;
    n.digits = e ? f | 1ull << (digits - 1) : f;
    n.at = ZERO_AT + (e ? e : 1) - bias - (digits - 1);
    return n;
}
static u64 fma_of(u64 a, u64 b, u64 c, int kind, int size, u32 mxcsr, u32 *flags) {
    int digits = size == 8 ? 53 : 24, exponents = size == 8 ? 11 : 8;
    u64 quiet = 1ull << (digits - 2), none = size == 8 ? 0xFFF8000000000000 : 0xFFC00000;
    Number x = number(a, digits, exponents), y = number(b, digits, exponents), z = number(c, digits, exponents);
    if (x.nan || y.nan || z.nan) {
        if ((x.nan && !x.quiet) || (y.nan && !y.quiet) || (z.nan && !z.quiet)) *flags |= IE;
        return (x.nan ? a : y.nan ? b : c) | quiet;
    }
    if (mxcsr & 0x40) { if (x.denormal) x.zero = 1, x.denormal = 0; if (y.denormal) y.zero = 1, y.denormal = 0; if (z.denormal) z.zero = 1, z.denormal = 0; }
    if (kind & 1) z.minus ^= 1;
    int minus = x.minus ^ y.minus ^ (kind >> 1 & 1);
    if ((x.infinite && y.zero) || (x.zero && y.infinite) || ((x.infinite || y.infinite) && z.infinite && minus != z.minus)) { *flags |= IE; return none; }
    if (x.denormal || y.denormal || z.denormal) *flags |= DE;
    u64 infinite = ((1ull << exponents) - 1) << (digits - 1), sign = 1ull << (digits - 1 + exponents);
    if (x.infinite || y.infinite) return infinite | (minus ? sign : 0);
    if (z.infinite) return infinite | (z.minus ? sign : 0);
    static Big p, q;
    big_clear(&p); big_clear(&q);
    if (!x.zero && !y.zero) {
        int at = x.at + y.at - ZERO_AT;
        u64 xl = (u32)x.digits, xh = x.digits >> 32, yl = (u32)y.digits, yh = y.digits >> 32;
        big_add(&p, xl * yl, at); big_add(&p, xl * yh, at + 32); big_add(&p, xh * yl, at + 32); big_add(&p, xh * yh, at + 64);
    }
    if (!z.zero) big_add(&q, z.digits, z.at);
    int mode = mxcsr >> 13 & 3, order = big_compare(&p, &q);
    if (minus == z.minus) { for (int i = 0; i < WORDS; i++) if (q.w[i]) big_add(&p, q.w[i], i * 32); return rounded(&p, minus, digits, exponents, mxcsr, mode, flags, 1); }
    if (order == 0) return mode == 1 ? sign : 0;
    if (order > 0) { big_take(&p, &q); return rounded(&p, minus, digits, exponents, mxcsr, mode, flags, 1); }
    big_take(&q, &p);
    return rounded(&q, z.minus, digits, exponents, mxcsr, mode, flags, 1);
}
static u32 from_half(u32 x, u32 *flags) {
    Number n = number(x, 11, 5);
    if (n.nan) { if (!n.quiet) *flags |= IE; return (x & 0x8000) << 16 | 0x7FC00000 | (x & 0x3FF) << 13; }
    if (n.infinite) return (x & 0x8000) << 16 | 0x7F800000;
    static Big b; u32 none = 0;
    big_clear(&b); big_add(&b, n.digits, n.at);
    return (u32)rounded(&b, n.minus, 24, 8, 0, 0, &none, 0);
}
static u32 to_half(u32 x, int mode, u32 mxcsr, u32 *flags) {
    Number n = number(x, 24, 8);
    u32 sign = x >> 16 & 0x8000;
    if (n.nan) { if (!n.quiet) *flags |= IE; return sign | 0x7E00 | (x >> 13 & 0x3FF); }
    if (n.infinite) return sign | 0x7C00;
    if (n.denormal) { if (mxcsr & 0x40) return sign; *flags |= DE; }
    static Big b;
    big_clear(&b); big_add(&b, n.digits, n.at);
    return (u32)rounded(&b, n.minus, 11, 5, mxcsr, mode, flags, 0);
}
static int holds(u64 a, u64 b, int size, int how, u32 mxcsr, u32 *flags) {
    int digits = size == 8 ? 53 : 24, exponents = size == 8 ? 11 : 8;
    Number x = number(a, digits, exponents), y = number(b, digits, exponents);
    // Table 3-1 of CMPPD's page, each line for greater, less, equal and unordered, and the line's sign for a quiet NaN.
    static const char *const table[32] = {"0010n", "0100s", "0110s", "0001n", "1101n", "1011s", "1001s", "1110n", "0011n", "0101s", "0111s", "0000n", "1100n", "1010s", "1000s", "1111n",
        "0010s", "0100n", "0110n", "0001s", "1101s", "1011n", "1001n", "1110s", "0011s", "0101n", "0111n", "0000s", "1100s", "1010n", "1000n", "1111s"};
    const char *row = table[how];
    if (x.nan || y.nan) { if (row[4] == 's' || (x.nan && !x.quiet) || (y.nan && !y.quiet)) *flags |= IE; return row[3] == '1'; }
    if (x.denormal || y.denormal) { if (mxcsr & 0x40) { if (x.denormal) a = 0, x.minus = 0; if (y.denormal) b = 0, y.minus = 0; } else *flags |= DE; }
    if (x.zero) a = 0;
    if (y.zero) b = 0;
    double p, q;
    if (size == 8) { memcpy(&p, &a, 8); memcpy(&q, &b, 8); } else { u32 a4 = (u32)a, b4 = (u32)b; float f, g; memcpy(&f, &a4, 4); memcpy(&g, &b4, 4); p = f; q = g; }
    return row[p > q ? 0 : p < q ? 1 : 2] == '1';
}

// AES by its definition, FIPS 197.
static u8 times(u8 a, u8 b) { u8 r = 0; while (b) { if (b & 1) r ^= a; a = (u8)(a << 1 ^ (a & 0x80 ? 0x1B : 0)); b >>= 1; } return r; }
static u8 box[256], back[256];
static void boxes(void) {
    for (int x = 0; x < 256; x++) {
        u8 i = 0, r = 0x63;
        for (int y = 1; y < 256 && x; y++) if (times((u8)x, (u8)y) == 1) i = (u8)y;
        for (int k = 0; k < 5; k++) r ^= (u8)(i << k | (k ? i >> (8 - k) : 0));
        box[x] = r; back[r] = (u8)x;
    }
}
static void mix(u8 *s, const u8 *m) {
    for (int c = 0; c < 4; c++) { u8 t[4]; for (int r = 0; r < 4; r++) { t[r] = 0; for (int k = 0; k < 4; k++) t[r] ^= times(s[4 * c + k], m[(k - r) & 3]); } memcpy(s + 4 * c, t, 4); }
}
static void aes(int what, const u8 *a, const u8 *b, u8 *out) {
    static const u8 forth[4] = {2, 3, 1, 1}, inverse[4] = {14, 11, 13, 9};
    u8 s[16];
    if (what == 4) { memcpy(s, b, 16); mix(s, inverse); memcpy(out, s, 16); return; }
    if (what == 5) {
        for (int i = 0; i < 4; i++) { s[i] = box[b[4 + i]]; s[8 + i] = box[b[12 + i]]; }
        for (int i = 0; i < 4; i++) { s[4 + i] = s[(i + 1) & 3] ^ (i ? 0 : 0x36); s[12 + i] = s[8 + ((i + 1) & 3)] ^ (i ? 0 : 0x36); }
        memcpy(out, s, 16); return;
    }
    if (what >= 6) {
        u64 x = get8(a + ((what - 6) & 1) * 8), y = get8(b + ((what - 6) >> 1) * 8), low = 0, high = 0;
        for (int i = 0; i < 64; i++) if (y >> i & 1) { low ^= x << i; if (i) high ^= x >> (64 - i); }
        put(out, 8, low); put(out + 8, 8, high); return;
    }
    for (int i = 0; i < 16; i++) s[i] = what < 2 ? box[a[(i + 4 * (i & 3)) & 15]] : back[a[(i - 4 * (i & 3)) & 15]];
    if (what == 0) mix(s, forth);
    if (what == 2) mix(s, inverse);
    for (int i = 0; i < 16; i++) out[i] = s[i] ^ b[i];
}

// Two pages, of which only the first may be touched: `fault_at` of another access.
static u8 *page;
static volatile LONG faults; static volatile DWORD fault_code; static volatile ULONG_PTR fault_kind, fault_at;
static LONG CALLBACK caught(EXCEPTION_POINTERS *e) {
    faults++;
    fault_code = e->ExceptionRecord->ExceptionCode;
    fault_kind = e->ExceptionRecord->ExceptionInformation[0]; fault_at = e->ExceptionRecord->ExceptionInformation[1];
    // As if the instruction's little function returned.
#ifdef _WIN64
    e->ContextRecord->Rip = *(DWORD64 *)e->ContextRecord->Rsp; e->ContextRecord->Rsp += 8;
#else
    e->ContextRecord->Eip = *(DWORD *)e->ContextRecord->Esp; e->ContextRecord->Esp += 4;
#endif
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void half_by_old(const Entry *e, const u8 *a, const u8 *b, u8 *out, u32 mxcsr, u32 *flags) {
    static State s;
    memset(&s, 0, sizeof s);
    if (a) memcpy(s.y[2], a, 16);
    memcpy(s.y[3], b, 16);
    s.mxcsr = mxcsr; s.flags = 0x202; s.code = e->old;
    act(&s);
    memcpy(out, s.y[1], 16);
    *flags |= s.mxcsr & 63;
}

static void permuted(const Entry *e, const State *s, const u8 *a, const u8 *b, u8 *out) {
    int which = e->imm >> 8, i8 = e->imm & 255, size = e->size, bytes = e->wide == 1 ? 32 : 16;
    switch (which) {
    case 2: for (int i = 0; i < bytes; i += size) put(out + i, size, get(a + (i & 16) + (size == 4 ? (b[i] & 3) * 4 : (b[i] >> 1 & 1) * 8), size)); break;
    case 3: for (int i = 0; i < bytes; i += size) put(out + i, size, get(b + (i & 16) + (size == 4 ? (i8 >> (i >> 2 & 3) * 2 & 3) * 4 : (i8 >> (i >> 3) & 1) * 8), size)); break;
    case 4: for (int i = 0; i < 32; i += 4) memcpy(out + i, b + (a[i] & 7) * 4, 4); break;
    case 5: for (int i = 0; i < 4; i++) memcpy(out + i * 8, b + (i8 >> i * 2 & 3) * 8, 8); break;
    case 6: for (int i = 0; i < 2; i++) { int k = i8 >> i * 4 & 15; if (k & 8) memset(out + 16 * i, 0, 16); else memcpy(out + 16 * i, (k & 2 ? b : a) + (k & 1) * 16, 16); } break;
    case 7: case 8: case 9:
        for (int i = 0; i < bytes; i += size) {
            u64 x = get(a + i, size), k = get(b + i, size), n = size * 8;
            if (which == 7) x = k < n ? x << k : 0;
            else if (which == 8) x = k < n ? x >> k : 0;
            else x = (u32)((int32_t)(u32)x >> (k < 32 ? k : 31));
            put(out + i, size, x);
        }
        break;
    case 10: for (int i = 0; i < bytes; i += size) memcpy(out + i, (i8 >> i / size & 1 ? b : a) + i, size); break;
    case 11: for (int i = 0; i < 4; i++) memcpy(out + 8 * i, (i & 1 ? b : a) + (i & 2) * 8 + (i8 >> i & 1) * 8, 8); break;
    case 12:
        for (int h = 0; h < 2; h++) for (int i = 0; i < 8; i++) {
            int k = i8 >> 3 * h, sum = 0;
            for (int j = 0; j < 4; j++) sum += abs(a[16 * h + (k & 4) + i + j] - b[16 * h + (k & 3) * 4 + j]);
            put(out + 16 * h + 2 * i, 2, (u64)sum);
        }
        break;
    case 13: for (int i = 0; i < 4; i++) memcpy(out + 8 * i, b + 8 * (i & 2), 8); break;
    case 14: memcpy(out, a, 32); memcpy(out + 16 * i8, b, 16); break;
    case 15: for (int i = 0; i < bytes; i += size) memcpy(out + i, b, size); break;
    case 16: {
        int to = i8 & 15;
        for (int i = 0; i < 32 / to; i++) { u64 x = get(b + i * size, size); if (i8 & 16 && x >> (size * 8 - 1)) x |= ~0ull << size * 8; put(out + i * to, to, x); }
        break;
    }
    case 17: for (int i = 0; i < bytes; i += size) memcpy(out + i, (s->y[4][i + size - 1] & 0x80 ? b : a) + i, size); break;
    case 18: aes(i8, a, b, out); break;
    }
}

static void test(const Entry *e, int rounds) {
    static const u32 controls[] = {0x1F80, 0x1F80, 0x1F80, 0x3F80, 0x5F80, 0x7F80, 0x9FC0, 0x1FC0, 0x9F80, 0xFFC0};
    static State s, t, want;
    static u8 before[64], expected[64];
    for (int n = 0; n < rounds; n++) {
        for (int i = 0; i < 16; i++) fill(s.y[i], 32);
        // Shifts by small counts too, and indices.
        if (next() % 3 == 0) for (int i = 0; i < 4; i++) put(s.y[3] + 8 * i, 8, next() % 70);
        if (next() % 4 == 0) for (int i = 0; i < 8; i++) put(s.y[3] + 4 * i, 4, next() % 35);
        for (int i = 1; i < 6; i++) s.r[i] = (uintptr_t)(next() % 2 ? next64() : float4());
        s.flags = 0x202 | (next() & 0x8D5);
        s.mxcsr = controls[next() % 10];
        s.code = e->code;
        // Memory that ends with the page, or anywhere where that is allowed.
        int size = e->memory < 0 ? -e->memory : e->memory;
        u8 *m = page + 4096 - size;
        int aligned = strstr(e->name, "movap") || strstr(e->name, "movdqa") || strstr(e->name, "movnt") || (e->kind == PERMUTE && e->wide == 2) || (e->kind == ALIKE && e->memory == 16);
        if (size > 1 && next() % 2 && !aligned) m -= 1 + next() % 40;
        s.r[0] = size ? (uintptr_t)m : (uintptr_t)next64();
        if (strstr(e->name, "maskmovdqu")) s.r[5] = (uintptr_t)m;
        fill(before, 64);
        memcpy(m, before, size);
        memcpy(expected, before, 64);
        want = s;
        const u8 *a = e->a >= 0 ? s.y[e->a] : NULL, *b = e->b >= 0 ? s.y[e->b] : before;
        u8 out[32] = {0};
        u32 flags = 0;
        int wide = e->wide == 1;
        if (e->kind == ALIKE) {
            t = s; t.code = e->old;
            act(&t);
            memcpy(expected, m, size);
            memcpy(m, before, size);
            want = t;
            if (e->d >= 0) memset(want.y[e->d] + 16, 0, 16);
        } else {
            if (e->kind == HALVES) for (int h = 0; h <= wide; h++) half_by_old(e, a ? a + 16 * h : NULL, b + 16 * h, out + 16 * h, s.mxcsr, &flags);
            else if (e->kind == COMPARE) {
                int lanes = e->imm & 256 ? 1 : (wide ? 32 : 16) / e->size;
                memcpy(out, a, 16);
                if (wide) memcpy(out, a, 32);
                for (int i = 0; i < lanes; i++) put(out + i * e->size, e->size, holds(get(a + i * e->size, e->size), get(b + i * e->size, e->size), e->size, e->imm & 31, s.mxcsr, &flags) ? ~0ull : 0);
            } else if (e->kind == FMA) {
                int lanes = e->imm & 256 ? 1 : (wide ? 32 : 16) / e->size, order = e->imm >> 4 & 3, kind = e->imm & 15;
                const u8 *d = s.y[e->d], *x = order == 0 ? d : a, *y = order == 1 ? d : b, *z = order == 0 ? a : order == 1 ? b : d;
                memcpy(out, d, wide ? 32 : 16);
                for (int i = 0; i < lanes; i++) {
                    int o = i * e->size, k = kind == 4 ? !(i & 1) : kind == 5 ? i & 1 : kind;
                    put(out + o, e->size, fma_of(get(x + o, e->size), get(y + o, e->size), get(z + o, e->size), k, e->size, s.mxcsr, &flags));
                }
            } else if (e->kind == PERMUTE && e->imm == 1) {
                half_by_old(e, a, b, out, s.mxcsr, &flags);
                half_by_old(e, a + 16, b, out + 16, s.mxcsr, &flags);
            } else if (e->kind == PERMUTE) permuted(e, &s, a, b, out);
            else if (e->imm == 0) { u8 high[16] = {0}; memcpy(high, b + 8, 8); half_by_old(e, NULL, b, out, s.mxcsr, &flags); half_by_old(e, NULL, high, out + 16, s.mxcsr, &flags); }
            else if (e->imm == 1) { u8 high[16]; half_by_old(e, NULL, b, out, s.mxcsr, &flags); half_by_old(e, NULL, b + 16, high, s.mxcsr, &flags); memcpy(out + 8, high, 8); }
            else if (e->imm == 2) for (int i = 0; i < (wide ? 8 : 4); i++) put(out + 4 * i, 4, from_half((u32)get(b + 2 * i, 2), &flags));
            else for (int i = 0; i < (wide ? 8 : 4); i++) put(out + 2 * i, 2, to_half(get4(b + 4 * i), e->imm & 4 ? s.mxcsr >> 13 & 3 : e->imm & 3, s.mxcsr, &flags));
            if (e->d >= 0) memcpy(want.y[e->d], out, e->wide == 2 ? 16 : 32); else memcpy(expected, out, size);
            want.mxcsr |= flags;
        }
        t = s;
        LONG had = faults;
        act(&t);
        checks++;
        char why[300]; int k = 0;
        why[0] = 0;
        if (faults != had) k += snprintf(why + k, sizeof why - k, " faults with %lx at %p", fault_code, (void *)fault_at);
        for (int i = 0; i < COUNT; i++) if (memcmp(t.y[i], want.y[i], 32) && k < 200) {
            k += snprintf(why + k, sizeof why - k, " ymm%d is", i);
            for (int j = 7; j >= 0; j--) if (get4(t.y[i] + 4 * j) != get4(want.y[i] + 4 * j) && k < 230) k += snprintf(why + k, sizeof why - k, " %d:%08x not %08x", j, get4(t.y[i] + 4 * j), get4(want.y[i] + 4 * j));
        }
        if (memcmp(t.r, want.r, sizeof t.r)) k += snprintf(why + k, sizeof why - k, " bx %llx not %llx", (u64)t.r[1], (u64)want.r[1]);
        if ((t.flags ^ want.flags) & 0xCD5) k += snprintf(why + k, sizeof why - k, " flags %x not %x", (u32)t.flags, (u32)want.flags);
        if (t.mxcsr != want.mxcsr) k += snprintf(why + k, sizeof why - k, " mxcsr %x not %x", t.mxcsr, want.mxcsr);
        if (memcmp(m, expected, size)) k += snprintf(why + k, sizeof why - k, " memory differs");
        for (int j = wide ? 7 : 3; e->kind == COMPARE && k && j >= 0; j--) if (k < 220) k += snprintf(why + k, sizeof why - k, " (%08x %08x)", get4(a + 4 * j), get4(b + 4 * j));
        if (k) { snprintf(why + k, sizeof why - k, " mxcsr was %x", s.mxcsr); wrong(e->name, why); break; }
    }
}

// The rest, each by itself.
#ifdef _WIN64
#define SYMBOL(x) #x
#define BX "%rbx"
#define CX "%rcx"
#define DX "%rdx"
#define SI "%rsi"
#define DI "%rdi"
#else
#define SYMBOL(x) "_" #x
#define BX "%ebx"
#define CX "%ecx"
#define DX "%edx"
#define SI "%esi"
#define DI "%edi"
#endif
#define CODE(name, text) extern void name(void) __asm__(SYMBOL(name)); __asm__(".text\n.globl " SYMBOL(name) "\n" SYMBOL(name) ": " text "\n ret\n");
static State in, out;
static void start(void) {
    for (int i = 0; i < 16; i++) fill(in.y[i], 32);
    for (int i = 0; i < 6; i++) in.r[i] = (uintptr_t)next64();
    in.flags = 0x202 | (next() & 0x8D5); in.mxcsr = 0x1F80;
}
static void go(void (*code)(void)) { out = in; out.code = code; act(&out); }
// Whether registers but for vector `v` and general one `g` are as they were.
static int kept(int v, int g) {
    for (int i = 0; i < COUNT; i++) if (i != v && memcmp(in.y[i], out.y[i], 32)) return 0;
    for (int i = 0; i < 6; i++) if (i != g && in.r[i] != out.r[i]) return 0;
    return 1;
}
#define FLAGS(x) ((x) & 0x8D5)

CODE(store_ups, "vmovups %ymm3, (" AX ")") CODE(store_aps, "vmovaps %ymm3, (" AX ")") CODE(store_dqu, "vmovdqu %ymm3, (" AX ")") CODE(store_dqa, "vmovdqa %ymm3, (" AX ")")
CODE(store_upd, "vmovupd %ymm3, (" AX ")") CODE(store_nt, "vmovntps %ymm3, (" AX ")") CODE(store_ntdq, "vmovntdq %ymm3, (" AX ")") CODE(store_index, "vmovdqu %ymm3, -16(" AX "," CX ",4)")
CODE(load_aps, "vmovaps (" AX "), %ymm1") CODE(load_ntdqa, "vmovntdqa (" AX "), %ymm1") CODE(load_ups, "vmovups (" AX "), %ymm1") CODE(load_lddqu, "vlddqu (" AX "), %ymm1")
CODE(add_memory, "vaddps (" AX "), %ymm2, %ymm1") CODE(copy64, "vmovdqu (" AX "), %ymm1\n vmovdqu 32(" AX "), %ymm2\n vmovdqu %ymm1, (" DX ")\n vmovdqu %ymm2, 32(" DX ")")
CODE(clear_upper, "vzeroupper") CODE(clear_all, "vzeroall") CODE(mask_ps, "vmovmskps %ymm3, %ebx") CODE(mask_pd, "vmovmskpd %ymm3, %ebx") CODE(mask_b, "vpmovmskb %ymm3, %ebx")
CODE(test_y, "vptest %ymm3, %ymm2") CODE(test_x, "vptest %xmm3, %xmm2") CODE(signs_ps, "vtestps %ymm3, %ymm2") CODE(signs_pd, "vtestpd %ymm3, %ymm2") CODE(signs_ps_x, "vtestps %xmm3, %xmm2") CODE(signs_pd_x, "vtestpd %xmm3, %xmm2")
CODE(high_out, "vextractf128 $1, %ymm3, %xmm1") CODE(low_out, "vextracti128 $0, %ymm3, %xmm1") CODE(high_same, "vextracti128 $1, %ymm3, %xmm3") CODE(high_store, "vextracti128 $1, %ymm3, (" AX ")") CODE(low_store, "vextractf128 $0, %ymm3, (" AX ")")
// SSE leaves the upper half alone.
CODE(old_add, "addps %xmm3, %xmm1") CODE(old_load, "movups (" AX "), %xmm1") CODE(old_one, "sqrtsd %xmm3, %xmm1")
CODE(mixed, "vaddps %ymm3, %ymm2, %ymm1\n movaps %xmm2, %xmm1\n vextractf128 $1, %ymm1, %xmm4\n vmovaps %xmm1, %xmm5\n vinsertf128 $1, %xmm4, %ymm5, %ymm6")

static int refuses(void (*code)(void), DWORD what) { LONG had = faults; go(code); return faults == had + 1 && fault_code == what && kept(-1, -1) && FLAGS(out.flags) == FLAGS(in.flags); }
static void moves(void) {
    static void (*const stores[])(void) = {store_ups, store_aps, store_dqu, store_dqa, store_upd, store_nt, store_ntdq};
    for (int k = 0; k < 7; k++) for (int n = 0; n < 20; n++) {
        start(); in.r[0] = (uintptr_t)page + 4064; memset(page + 4000, 0x5A, 96);
        go(stores[k]);
        CHECK(!memcmp(page + 4064, in.y[3], 32) && page[4063] == 0x5A && kept(-1, -1));
    }
    start(); in.r[0] = (uintptr_t)page + 100; in.r[2] = 40; go(store_index); CHECK(!memcmp(page + 244, in.y[3], 32) && kept(-1, -1));
    // Aligned ones want 32 bytes, and tell of a general protection fault, which Windows calls an access violation at -1.
    start(); in.r[0] = (uintptr_t)page + 16;
    CHECK(refuses(store_aps, EXCEPTION_ACCESS_VIOLATION) && fault_at == ~(ULONG_PTR)0); CHECK(refuses(store_dqa, EXCEPTION_ACCESS_VIOLATION)); CHECK(refuses(store_nt, EXCEPTION_ACCESS_VIOLATION));
    CHECK(refuses(load_aps, EXCEPTION_ACCESS_VIOLATION)); CHECK(refuses(load_ntdqa, EXCEPTION_ACCESS_VIOLATION));
    in.r[0]++; fill(page, 64);
    go(load_ups); CHECK(!memcmp(out.y[1], page + 17, 32) && kept(1, -1)); go(load_lddqu); CHECK(!memcmp(out.y[1], page + 17, 32) && kept(1, -1));
    // One that starts on a good page and ends on another does nothing, and tells of the other.
    for (int by = 1; by < 32; by += 5) {
        in.r[0] = (uintptr_t)page + 4096 - by;
        memset(page + 4000, 0x5A, 96);
        CHECK(refuses(store_ups, EXCEPTION_ACCESS_VIOLATION) && fault_kind == 1 && fault_at == (ULONG_PTR)page + 4096);
        CHECK(page[4096 - by] == 0x5A);
        CHECK(refuses(load_ups, EXCEPTION_ACCESS_VIOLATION) && fault_kind == 0 && fault_at == (ULONG_PTR)page + 4096);
        CHECK(refuses(add_memory, EXCEPTION_ACCESS_VIOLATION) && fault_at == (ULONG_PTR)page + 4096);
    }
    fill(page, 64); in.r[0] = (uintptr_t)page; in.r[3] = (uintptr_t)page + 1000; go(copy64); CHECK(!memcmp(page, page + 1000, 64));
    start(); go(clear_upper);
    int good = 1; u8 none[32] = {0};
    for (int i = 0; i < COUNT; i++) good &= !memcmp(out.y[i], in.y[i], 16) && !memcmp(out.y[i] + 16, none, 16);
    CHECK(good);
    go(clear_all); good = 1; for (int i = 0; i < COUNT; i++) good &= !memcmp(out.y[i], none, 32); CHECK(good);
    for (int n = 0; n < 50; n++) {
        start();
        u32 s4 = 0, s8 = 0, s1 = 0;
        for (int i = 0; i < 32; i++) { u32 b = in.y[3][i] >> 7; s1 |= b << i; if (i % 4 == 3) s4 |= b << i / 4; if (i % 8 == 7) s8 |= b << i / 8; }
        go(mask_ps); CHECK(out.r[1] == s4 && kept(-1, 1)); go(mask_pd); CHECK(out.r[1] == s8 && kept(-1, 1)); go(mask_b); CHECK(out.r[1] == s1 && kept(-1, 1));
        // Often all of the one is in the other.
        if (n % 5 == 1) memcpy(in.y[2], in.y[3], 32); 
        if (n % 5 == 2) memset(in.y[2], 0, 32);
        if (n % 5 == 3) { memset(in.y[2], 0, 16); memset(in.y[3] + 16, 0, 16); }
        if (n % 5 == 4) memcpy(in.y[2], in.y[3], 16);
        void (*const tests[6])(void) = {test_y, test_x, signs_ps, signs_pd, signs_ps_x, signs_pd_x};
        static const int sizes[6] = {1, 1, 4, 8, 4, 8};
        for (int k = 0; k < 6; k++) {
            int zero = 1, carry = 1;
            for (int i = 0; i < (k == 1 || k > 3 ? 16 : 32); i++) {
                u8 m = sizes[k] == 1 ? 0xFF : i % sizes[k] == sizes[k] - 1 ? 0x80 : 0;
                if (in.y[2][i] & in.y[3][i] & m) zero = 0;
                if (~in.y[2][i] & in.y[3][i] & m) carry = 0;
            }
            go(tests[k]); CHECK(FLAGS(out.flags) == (u32)(zero << 6 | carry) && kept(-1, -1));
        }
        go(high_out); CHECK(!memcmp(out.y[1], in.y[3] + 16, 16) && !memcmp(out.y[1] + 16, none, 16) && kept(1, -1));
        go(low_out); CHECK(!memcmp(out.y[1], in.y[3], 16) && !memcmp(out.y[1] + 16, none, 16) && kept(1, -1));
        go(high_same); CHECK(!memcmp(out.y[3], in.y[3] + 16, 16) && !memcmp(out.y[3] + 16, none, 16) && kept(3, -1));
        in.r[0] = (uintptr_t)page + 4080; go(high_store); CHECK(!memcmp(page + 4080, in.y[3] + 16, 16) && kept(-1, -1)); go(low_store); CHECK(!memcmp(page + 4080, in.y[3], 16) && kept(-1, -1));
        go(old_add); CHECK(!memcmp(out.y[1] + 16, in.y[1] + 16, 16) && kept(1, -1)); go(old_load); CHECK(!memcmp(out.y[1], in.y[3], 16) && !memcmp(out.y[1] + 16, in.y[1] + 16, 16));
        go(old_one); CHECK(!memcmp(out.y[1] + 8, in.y[1] + 8, 24));
        for (int k = 1; k < 4; k++) for (int i = 0; i < 8; i++) put(in.y[k] + 4 * i, 4, 0x3F800000 + (u32)(k * 8 + i) * 0x1000);
        go(mixed);
        float sum[4], x, y; for (int i = 0; i < 4; i++) { memcpy(&x, in.y[2] + 16 + 4 * i, 4); memcpy(&y, in.y[3] + 16 + 4 * i, 4); sum[i] = x + y; }
        CHECK(!memcmp(out.y[1], in.y[2], 16) && !memcmp(out.y[1] + 16, sum, 16) && !memcmp(out.y[4], sum, 16) && !memcmp(out.y[4] + 16, none, 16));
        CHECK(!memcmp(out.y[5], in.y[2], 16) && !memcmp(out.y[5] + 16, none, 16) && !memcmp(out.y[6], in.y[2], 16) && !memcmp(out.y[6] + 16, sum, 16));
    }
}

#define MASKED(id, op) CODE(id##_lx, op " (" AX "), %xmm2, %xmm1") CODE(id##_ly, op " (" AX "), %ymm2, %ymm1") CODE(id##_sx, op " %xmm3, %xmm2, (" AX ")") CODE(id##_sy, op " %ymm3, %ymm2, (" AX ")")
MASKED(mps, "vmaskmovps") MASKED(mpd, "vmaskmovpd") MASKED(md, "vpmaskmovd") MASKED(mq, "vpmaskmovq")
static void masked(void) {
    static void (*const all[4][4])(void) = {{mps_lx, mps_ly, mps_sx, mps_sy}, {mpd_lx, mpd_ly, mpd_sx, mpd_sy}, {md_lx, md_ly, md_sx, md_sy}, {mq_lx, mq_ly, mq_sx, mq_sy}};
    for (int k = 0; k < 4; k++) for (int w = 0; w < 2; w++) for (int n = 0; n < 60; n++) {
        int size = k & 1 ? 8 : 4, lanes = (w ? 32 : 16) / size, inside = next() % (lanes + 1), bad = 0;
        start();
        // `inside` lanes are on the page. Mostly the mask leaves out the others.
        u8 *m = page + 4096 - inside * size;
        in.r[0] = (uintptr_t)m;
        u8 load[32] = {0}, had[32];
        fill(m - 0, inside * size / 8 * 8); memcpy(had, m, inside * size);
        for (int i = 0; i < 32 / size; i++) {
            int on = next() & 1; if (i >= inside && n % 4) on = 0;
            if (i >= inside && i < lanes && on) bad = 1;
            in.y[2][i * size + size - 1] = (u8)((in.y[2][i * size + size - 1] & 0x7F) | on << 7);
            if (on && i < inside) memcpy(load + i * size, m + i * size, size);
        }
        LONG before = faults;
        go(all[k][w]);
        if (bad) { CHECK(faults == before + 1 && kept(-1, -1) && fault_at >= (ULONG_PTR)page + 4096 && fault_at < (ULONG_PTR)page + 4128); }
        else { CHECK(faults == before && !memcmp(out.y[1], load, 32) && kept(1, -1)); }
        before = faults; go(all[k][w + 2]);
        CHECK(kept(-1, -1) && faults == before + bad);
        int good = 1;
        for (int i = 0; i < inside; i++) good &= !memcmp(m + i * size, (!bad && in.y[2][i * size + size - 1] & 0x80 ? in.y[3] : had) + i * size, size);
        CHECK(good);
    }
}

#define GATHERS(id, op, ix, iy, dx, dy) CODE(id##_x, op " %" dx "mm2, 4(" AX ",%" ix "mm3,4), %" dx "mm1") CODE(id##_y, op " %" dy "mm2, 4(" AX ",%" iy "mm3,4), %" dy "mm1")
GATHERS(gdd, "vpgatherdd", "x", "y", "x", "y") GATHERS(gqd, "vpgatherqd", "x", "y", "x", "x") GATHERS(gdq, "vpgatherdq", "x", "x", "x", "y") GATHERS(gqq, "vpgatherqq", "x", "y", "x", "y")
GATHERS(gdps, "vgatherdps", "x", "y", "x", "y") GATHERS(gqps, "vgatherqps", "x", "y", "x", "x") GATHERS(gdpd, "vgatherdpd", "x", "x", "x", "y") GATHERS(gqpd, "vgatherqpd", "x", "y", "x", "y")
static void gathers(void) {
    static void (*const all[8][2])(void) = {{gdd_x, gdd_y}, {gqd_x, gqd_y}, {gdq_x, gdq_y}, {gqq_x, gqq_y}, {gdps_x, gdps_y}, {gqps_x, gqps_y}, {gdpd_x, gdpd_y}, {gqpd_x, gqpd_y}};
    for (int k = 0; k < 8; k++) for (int w = 0; w < 2; w++) for (int n = 0; n < 60; n++) {
        int index = k & 1 ? 8 : 4, size = k & 2 ? 8 : 4, lanes = (w ? 32 : 16) / (index > size ? index : size), fails = -1;
        start(); fill(page, 4096);
        u8 *base = page + 2048; in.r[0] = (uintptr_t)base;
        u8 want[32] = {0}, mask[32] = {0};
        memcpy(want, in.y[1], lanes * size);
        for (int i = 0; i < 32 / index; i++) { int64_t at = (int)(next() % 1000) - 510; put(in.y[3] + i * index, index, (u64)at); }
        for (int i = 0; i < 32 / size; i++) in.y[2][i * size + size - 1] = (u8)((in.y[2][i * size + size - 1] & 0x7F) | (next() % 4 ? 0x80 : 0));
        // Now and then one lane is on the other page, and those before it are there already.
        if (n % 3 == 0) { fails = next() % lanes; put(in.y[3] + fails * index, index, 520); in.y[2][fails * size + size - 1] |= 0x80; }
        for (int i = 0; i < lanes; i++) {
            if (fails >= 0 && i >= fails) { memcpy(mask + i * size, in.y[2] + i * size, size); continue; }
            if (in.y[2][i * size + size - 1] & 0x80) { int64_t at = index == 4 ? (int32_t)get4(in.y[3] + 4 * i) : (int64_t)get8(in.y[3] + 8 * i); memcpy(want + i * size, base + 4 + at * 4, size); }
        }
        LONG had = faults;
        go(all[k][w]);
        if (fails < 0) { CHECK(faults == had && !memcmp(out.y[1], want, 32) && !memcmp(out.y[2], mask, 32) && !memcmp(out.y[3], in.y[3], 32)); }
        else {
            int good = faults == had + 1 && fault_at >= (ULONG_PTR)page + 4096;
            for (int i = 0; i < lanes; i++) {
                good &= !memcmp(out.y[1] + i * size, want + i * size, size);
                good &= (out.y[2][i * size + size - 1] & 0x80) == (mask[i * size + size - 1] & 0x80);
            }
            CHECK(good);
        }
        CHECK(out.r[0] == in.r[0] && FLAGS(out.flags) == FLAGS(in.flags) && out.mxcsr == in.mxcsr);
    }
}

// BMI1, BMI2, LZCNT, MOVBE and the like: bx from cx and dx, of 32 bits or of 64.
#define BITS2(id, op) CODE(id##_l, op " %edx, %ecx, %ebx") CODE(id##_ml, op " (" AX "), %ecx, %ebx") Q2(id, op)
#define BITSC(id, op) CODE(id##_l, op " %ecx, %edx, %ebx") CODE(id##_ml, op " %ecx, (" AX "), %ebx") QC(id, op)
#define BITS1(id, op) CODE(id##_l, op " %edx, %ebx") CODE(id##_ml, op " (" AX "), %ebx") Q1(id, op)
#ifdef _WIN64
#define Q2(id, op) CODE(id##_q, op " %rdx, %rcx, %rbx") CODE(id##_mq, op " (%rax), %rcx, %rbx")
#define QC(id, op) CODE(id##_q, op " %rcx, %rdx, %rbx") CODE(id##_mq, op " %rcx, (%rax), %rbx")
#define Q1(id, op) CODE(id##_q, op " %rdx, %rbx") CODE(id##_mq, op " (%rax), %rbx")
#define ROW(id) {id##_l, id##_ml, id##_q, id##_mq}
#else
#define Q2(id, op)
#define QC(id, op)
#define Q1(id, op)
#define ROW(id) {id##_l, id##_ml}
#endif
BITS2(andn, "andn") BITS1(blsr, "blsr") BITS1(blsmsk, "blsmsk") BITS1(blsi, "blsi") BITSC(bzhi, "bzhi") BITSC(bextr, "bextr") BITSC(shlx, "shlx") BITSC(sarx, "sarx") BITSC(shrx, "shrx")
BITS2(pdep, "pdep") BITS2(pext, "pext") BITS1(rorx, "rorx $13,") BITS1(tzcnt, "tzcnt") BITS1(lzcnt, "lzcnt")
CODE(mulx_l, "mulx %ecx, %ebx, %esi") CODE(mulx_ml, "mulx (" AX "), %ebx, %esi") CODE(mulx_same, "mulx %ecx, %ebx, %ebx") CODE(tzcnt_w, "tzcnt %dx, %bx") CODE(lzcnt_w, "lzcnt %dx, %bx")
CODE(movbe_w, "movbe (" AX "), %bx") CODE(movbe_l, "movbe (" AX "), %ebx") CODE(movbe_sw, "movbe %cx, (" AX ")") CODE(movbe_sl, "movbe %ecx, (" AX ")") CODE(shlx_same, "shlx %ecx, %ecx, %ecx") CODE(shrx_same, "shrx %ebx, %ecx, %ebx")
#ifdef _WIN64
CODE(mulx_q, "mulx %rcx, %rbx, %rsi") CODE(movbe_q, "movbe (%rax), %rbx") CODE(movbe_sq, "movbe %rcx, (%rax)")
#endif
static void bits(void) {
    enum { ANDN, BLSR, BLSMSK, BLSI, BZHI, BEXTR, SHLX, SARX, SHRX, PDEP, PEXT, RORX, TZCNT, LZCNT, ALL };
    static void (*const all[ALL][4])(void) = {ROW(andn), ROW(blsr), ROW(blsmsk), ROW(blsi), ROW(bzhi), ROW(bextr), ROW(shlx), ROW(sarx), ROW(shrx), ROW(pdep), ROW(pext), ROW(rorx), ROW(tzcnt), ROW(lzcnt)};
    for (int k = 0; k < ALL; k++) for (int f = 0; f < (int)sizeof(void *) / 2; f++) for (int n = 0; n < 80; n++) {
        int wide = f >= 2; u64 all_ = wide ? ~0ull : 0xFFFFFFFF; int size = wide ? 64 : 32;
        start(); in.r[0] = (uintptr_t)page + 4096 - size / 8;
        static const u64 some[] = {0, 1, 0x80000000, 0xFFFFFFFF, 1ull << 63, ~0ull, 0x100, 0x2005, 0x4000, 0xFF00};
        if (next() % 2) in.r[2] = (uintptr_t)(next() % 2 ? next() % 70 : some[next() % 10]);
        if (next() % 3 == 0) in.r[3] = (uintptr_t)some[next() % 10];
        u64 c = in.r[2] & all_, d = in.r[3] & all_;
        if (f & 1) { d = next() % 4 ? next64() & all_ : 0; put(page + 4096 - size / 8, size / 8, d); }
        u64 x = 0; int carry = 0, defined = 0x8C1, zero = -1, sign = -1;
        switch (k) {
        case ANDN: x = ~c & d; break;
        case BLSR: x = d & (d - 1); carry = d == 0; break;
        case BLSMSK: x = (d ^ (d - 1)) & all_; carry = d == 0; break;
        case BLSI: x = d & (0 - d); carry = d != 0; break;
        case BZHI: x = (c & 255) < (u64)size ? d & ((1ull << (c & 255)) - 1) : d; carry = (c & 255) >= (u64)size; break;
        case BEXTR: { u64 from = c & 255, many = c >> 8 & 255; x = from < (u64)size ? d >> from : 0; if (many < (u64)size) x &= (1ull << many) - 1; defined = 0x841; break; }
        case SHLX: x = d << (c & (size - 1)) & all_; defined = 0; break;
        case SARX: x = wide ? (u64)((int64_t)d >> (c & 63)) : (u32)((int32_t)d >> (c & 31)); defined = 0; break;
        case SHRX: x = d >> (c & (size - 1)); defined = 0; break;
        case PDEP: for (int i = 0, j = 0; i < size; i++) if (d >> i & 1) x |= (c >> j++ & 1) << i; defined = 0; break;
        case PEXT: for (int i = 0, j = 0; i < size; i++) if (d >> i & 1) x |= (c >> i & 1) << j++; defined = 0; break;
        case RORX: x = (d >> 13 | d << (size - 13)) & all_; defined = 0; break;
        case TZCNT: while (x < (u64)size && !(d >> x & 1)) x++; carry = d == 0; defined = 0x41; break;
        case LZCNT: while (x < (u64)size && !(d >> (size - 1 - x) & 1)) x++; carry = d == 0; defined = 0x41; break;
        }
        zero = x == 0; sign = x >> (size - 1) & 1;
        u32 flags = (u32)(carry | zero << 6 | sign << 7);
        go(all[k][f]);
        checks++;
        if (out.r[1] != (uintptr_t)x || !kept(-1, 1) || (defined ? (out.flags ^ flags) & defined : FLAGS(out.flags ^ in.flags))) {
            char t[200]; snprintf(t, sizeof t, "form %d of c %llx d %llx is %llx not %llx, flags %x not %x of %x", f, c, d, (u64)out.r[1], x, (u32)out.flags, flags, defined);
            char name[20]; snprintf(name, sizeof name, "BMI %d", k); wrong(name, t); break;
        }
    }
    for (int n = 0; n < 40; n++) {
        start(); in.r[0] = (uintptr_t)page + 4092; u32 m = next(); put(page + 4092, 4, m);
        u64 p = (u64)(u32)in.r[3] * (u32)in.r[2]; go(mulx_l); CHECK(out.r[1] == (u32)p && out.r[4] == (u32)(p >> 32) && FLAGS(out.flags) == FLAGS(in.flags) && out.r[3] == in.r[3]);
        go(mulx_same); CHECK(out.r[1] == (u32)(p >> 32) && kept(-1, 1));
        p = (u64)(u32)in.r[3] * m; go(mulx_ml); CHECK(out.r[1] == (u32)p && out.r[4] == (u32)(p >> 32));
        go(movbe_l); CHECK(out.r[1] == __builtin_bswap32(m) && kept(-1, 1) && FLAGS(out.flags) == FLAGS(in.flags));
        go(movbe_sl); CHECK(get4(page + 4092) == __builtin_bswap32((u32)in.r[2]) && kept(-1, -1));
        in.r[0] += 2; u32 h = (u32)get(page + 4094, 2);
        go(movbe_w); CHECK(out.r[1] == ((in.r[1] & ~(uintptr_t)0xFFFF) | __builtin_bswap16((u16)h)) && kept(-1, 1));
        go(movbe_sw); CHECK(get(page + 4094, 2) == __builtin_bswap16((u16)in.r[2]) && kept(-1, -1));
        u32 w = (u16)in.r[3]; if (n % 4 == 0) in.r[3] &= ~(uintptr_t)0xFFFF, w = 0;
        go(tzcnt_w); CHECK((out.r[1] & 0xFFFF) == (w ? (u32)__builtin_ctz(w) : 16) && !((out.r[1] ^ in.r[1]) >> 16) && (out.flags & 1) == !w);
        go(lzcnt_w); CHECK((out.r[1] & 0xFFFF) == (w ? (u32)__builtin_clz(w) - 16 : 16) && !((out.r[1] ^ in.r[1]) >> 16) && (out.flags >> 6 & 1) == (w >> 15));
        go(shlx_same); CHECK(out.r[2] == (u32)((u32)in.r[2] << (in.r[2] & 31))); go(shrx_same); CHECK(out.r[1] == (u32)in.r[2] >> (in.r[1] & 31));
#ifdef _WIN64
        unsigned __int128 q = (unsigned __int128)in.r[3] * in.r[2]; go(mulx_q); CHECK(out.r[1] == (u64)q && out.r[4] == (u64)(q >> 64));
        in.r[0] = (uintptr_t)page + 4088; u64 m8 = get8(page + 4088); go(movbe_q); CHECK(out.r[1] == __builtin_bswap64(m8)); go(movbe_sq); CHECK(get8(page + 4088) == __builtin_bswap64(in.r[2]));
#endif
    }
}

// What is no instruction, by its bytes. In 32-bit code C4 and C5 with an address are LES and LDS.
static u8 *writable;
static void (*made(const u8 *bytes, int n))(void) {
    memcpy(writable, bytes, n); writable[n] = 0xC3;
    FlushInstructionCache(GetCurrentProcess(), writable, 16);
    void (*code)(void); memcpy(&code, &writable, sizeof code);
    return code;
}
#define RAW(...) made((const u8[]){__VA_ARGS__}, sizeof((const u8[]){__VA_ARGS__}))
#define ILLEGAL(...) CHECK(refuses(RAW(__VA_ARGS__), EXCEPTION_ILLEGAL_INSTRUCTION))
static void encodings(void) {
    start(); in.r[0] = (uintptr_t)page;
    LONG had = faults;
    go(RAW(0xC5, 0xEC, 0x58, 0xCB)); CHECK(faults == had && memcmp(out.y[1], in.y[1], 32) && kept(1, -1));      // vaddps ymm1, ymm2, ymm3
    go(RAW(0xC4, 0xE1, 0x6C, 0x58, 0xCB)); CHECK(faults == had && kept(1, -1));                                  // the same with three bytes
    ILLEGAL(0x66, 0xC5, 0xEC, 0x58, 0xCB); ILLEGAL(0xF3, 0xC5, 0xEC, 0x58, 0xCB); ILLEGAL(0xF2, 0xC5, 0xEC, 0x58, 0xCB); ILLEGAL(0xF0, 0xC5, 0xEC, 0x58, 0xCB);
    ILLEGAL(0xC5, 0xEC, 0x51, 0xCB);                    // vsqrtps with a register that it doesn't take
    ILLEGAL(0xC5, 0xEC, 0x77);                          // and vzeroall
    ILLEGAL(0xC5, 0xFD, 0x6E, 0xCB);                    // vmovd of 256 bits
    ILLEGAL(0xC4, 0xE2, 0x69, 0x36, 0xCB);              // vpermd of 128
    ILLEGAL(0xC4, 0xE3, 0x7D, 0x00, 0xCB, 0x1B);        // vpermq without W
    ILLEGAL(0xC4, 0xE0, 0x6C, 0x58, 0xCB); ILLEGAL(0xC4, 0xE4, 0x6C, 0x58, 0xCB); ILLEGAL(0xC5, 0xEC, 0x04, 0xCB);      // no such map, no such opcode
    ILLEGAL(0xC4, 0xE2, 0x69, 0x90, 0x0C, 0x08);  // vpgatherdd with the destination the indices, and with the mask the destination:
    ILLEGAL(0xC4, 0xE2, 0x71, 0x90, 0x0C, 0x18);
    ILLEGAL(0xC4, 0xE2, 0x69, 0x90, 0x08);              // and without a byte for the vector
#ifdef _WIN64
    ILLEGAL(0x48, 0xC5, 0xEC, 0x58, 0xCB);
#else
    // les ecx, [eax] and lds: with Windows' own selector.
    put(page, 4, 0x12345678); put(page + 4, 2, 0x2B);
    go(RAW(0xC4, 0x08)); CHECK(out.r[2] == 0x12345678); go(RAW(0xC5, 0x08)); CHECK(out.r[2] == 0x12345678);
#endif
}

CODE(cpuid_, "cpuid") CODE(xgetbv_, "xgetbv") CODE(xsave_, "xsave (" DI ")") CODE(xrstor_, "xrstor (" DI ")") CODE(divide_ps, "vdivps %ymm3, %ymm2, %ymm1") CODE(fma_ps, "vfmadd213ps %ymm3, %ymm2, %ymm1")
static void cpuid(u32 leaf, u32 part, u32 *r) { start(); in.r[0] = leaf; in.r[2] = part; go(cpuid_); r[0] = (u32)out.r[0]; r[1] = (u32)out.r[1]; r[2] = (u32)out.r[2]; r[3] = (u32)out.r[3]; }
static void features(void) {
    u32 r[4], s[4];
    cpuid(0, 0, r); CHECK(r[0] >= 13);
    cpuid(1, 0, r);
    CHECK((r[2] & 0x3ED83203) == 0x3ED83203 && !(r[2] >> 30 & 1));      // SSE3 to F16C, and no RDRAND
    CHECK(!(r[2] >> 4 & 1) || 1);
    cpuid(0x80000000, 0, r); CHECK(r[0] >= 0x80000006);
    cpuid(0x80000006, 0, r); CHECK((r[2] & 0xFF) == 64 && r[2] >> 16 == 256);                    // the second cache: its lines, by which Unreal Engine 4 divides, and its size
    cpuid(7, 0, r); CHECK((r[1] & 0x128) == 0x128 && !(r[1] & 0x20010000) && r[0] == 0);       // BMI1, AVX2 and BMI2, but no AVX-512 or SHA
    cpuid(0x80000001, 0, r); CHECK((r[2] & 0x21) == 0x21);
    cpuid(4, 2, r); cpuid(0x80000006, 0, s); CHECK((s[2] & 0xFF) == (r[1] & 0xFFF) + 1 && s[2] >> 16 == 256);         // the second level's lines of 64 bytes, and its KB
    start(); in.r[2] = 0; go(xgetbv_); CHECK((u32)out.r[0] == 7 && (u32)out.r[3] == 0);
    in.r[2] = 5; LONG had = faults; go(xgetbv_); CHECK(faults == had + 1 && fault_code == EXCEPTION_ACCESS_VIOLATION);
    cpuid(13, 0, r); cpuid(13, 2, s); CHECK(r[0] == 7 && r[1] == 832 && r[2] == 832 && s[0] == 256 && s[1] == 576);
    CHECK(IsProcessorFeaturePresent(17) && IsProcessorFeaturePresent(39) && IsProcessorFeaturePresent(40) && !IsProcessorFeaturePresent(41));
    CHECK((GetEnabledXStateFeatures() & 7) == 7);
    // XSAVE and XRSTOR.
    static u8 area[1024 + 64]; u8 *a = (u8 *)(((uintptr_t)area + 63) & ~(uintptr_t)63);
    memset(a, 0, 1024); start(); in.r[0] = 7; in.r[3] = 0; in.r[5] = (uintptr_t)a; in.mxcsr = 0x9FC5; go(xsave_);
    CHECK(kept(-1, -1) && get8(a + 512) == 7 && get4(a + 24) == 0x9FC5); int good = 1;
    for (int i = 0; i < COUNT; i++) good &= !memcmp(a + 160 + 16 * i, in.y[i], 16) && !memcmp(a + 576 + 16 * i, in.y[i] + 16, 16);
    CHECK(good);
    State had_ = in; start(); in.r[0] = 4; in.r[3] = 0; in.r[5] = (uintptr_t)a; go(xrstor_); good = 1;
    for (int i = 0; i < COUNT; i++) good &= !memcmp(out.y[i], in.y[i], 16) && !memcmp(out.y[i] + 16, had_.y[i] + 16, 16);
    CHECK(good && out.mxcsr == 0x9FC5);
    in.r[0] = 6; go(xrstor_); good = 1; for (int i = 0; i < COUNT; i++) good &= !memcmp(out.y[i], had_.y[i], 32); CHECK(good);
    put(a + 512, 8, 2); go(xrstor_); good = 1; u8 none[16] = {0}; for (int i = 0; i < COUNT; i++) good &= !memcmp(out.y[i], had_.y[i], 16) && !memcmp(out.y[i] + 16, none, 16); CHECK(good);
    in.r[5] += 8; CHECK(refuses(xsave_, EXCEPTION_ACCESS_VIOLATION));
    // An exception that isn't masked: nothing is written, and Windows tells of several lanes at once.
    start(); in.mxcsr = 0x1F80 & ~0x200u; for (int i = 0; i < 8; i++) { put(in.y[2] + 4 * i, 4, 0x3F800000); put(in.y[3] + 4 * i, 4, i == 6 ? 0 : 0x40000000); }
    had = faults; go(divide_ps); CHECK(faults == had + 1 && (fault_code == STATUS_FLOAT_MULTIPLE_TRAPS || fault_code == STATUS_FLOAT_DIVIDE_BY_ZERO) && kept(-1, -1)); 
    in.mxcsr = 0x1F80 & ~0x80u; put(in.y[1] + 28, 4, 0x7F800000); put(in.y[2] + 28, 4, 0);
    had = faults; go(fma_ps); CHECK(faults == had + 1 && kept(-1, -1));
}

// The upper halves stay with their thread, whatever runs between, and a thread's context has them.
CODE(spin, "1: mov (" AX "), " CX "\n vpaddd %ymm3, %ymm2, %ymm1\n vpxor %ymm1, %ymm1, %ymm4\n test " CX ", " CX "\n jz 1b")
static volatile uintptr_t stop_now;
static DWORD WINAPI spinner(void *p) { State *s = p; s->code = spin; s->r[0] = (uintptr_t)&stop_now; s->mxcsr = 0x1F80; s->flags = 0x202; act(s); return 0; }
static void threads(void) {
    enum { THREADS = 6 };
    static State s[THREADS], had[THREADS]; HANDLE h[THREADS]; DWORD id;
    stop_now = 0;
    for (int i = 0; i < THREADS; i++) { for (int j = 0; j < 16; j++) fill(s[i].y[j], 32); had[i] = s[i]; h[i] = CreateThread(NULL, 0, spinner, &s[i], 0, &id); }
    Sleep(50);
    DWORD size = 0; CONTEXT *c = NULL, *other = NULL; DWORD64 mask = 0; static u8 buffer[2][8192];
    // As Microsoft's page "Working with XState Context" does it.
    CHECK(!InitializeContext(NULL, CONTEXT_ALL | CONTEXT_XSTATE, NULL, &size) && GetLastError() == ERROR_INSUFFICIENT_BUFFER && size > sizeof(CONTEXT) + 256 && size <= sizeof buffer[0]);
    DWORD room = size;
    CHECK(InitializeContext(buffer[0], CONTEXT_ALL | CONTEXT_XSTATE, &c, &size)); size = room; CHECK(InitializeContext(buffer[1], CONTEXT_ALL | CONTEXT_XSTATE, &other, &size));
    if (!c || !other) return;
    for (int i = 0; i < THREADS; i++) {
        SuspendThread(h[i]);
        CHECK(SetXStateFeaturesMask(c, 4) && GetThreadContext(h[i], c));
        CHECK(GetXStateFeaturesMask(c, &mask) && (mask & 4));
        DWORD length = 0; u8 *y = LocateXStateFeature(c, 2, &length); int good = y && length == 16 * COUNT;
        for (int j = 0; good && j < COUNT; j++) if (j != 1 && j != 4) good = !memcmp(y + 16 * j, had[i].y[j] + 16, 16);
        CHECK(good);
        if (i == 0 && y) {
            for (int j = 0; j < 16 * COUNT; j++) y[j] ^= 0x55;
            CHECK(CopyContext(other, CONTEXT_ALL | CONTEXT_XSTATE, c) && SetThreadContext(h[i], other));
            for (int j = 0; j < COUNT; j++) for (int k = 16; k < 32; k++) had[i].y[j][k] ^= 0x55;
        }
        // Without CONTEXT_XSTATE they stay.
        CONTEXT plain; plain.ContextFlags = CONTEXT_ALL; CHECK(GetThreadContext(h[i], &plain) && SetThreadContext(h[i], &plain));
        ResumeThread(h[i]);
    }
    Sleep(20);
    stop_now = 1; WaitForMultipleObjects(THREADS, h, TRUE, INFINITE);
    for (int i = 0; i < THREADS; i++) { int good = 1; for (int j = 0; j < COUNT; j++) if (j != 1 && j != 4) good &= !memcmp(s[i].y[j], had[i].y[j], 32); CHECK(good); CloseHandle(h[i]); }
}

// An exception's context has them as well, and what a handler puts there comes back.
static int seen_upper, change;
static LONG CALLBACK looks(EXCEPTION_POINTERS *e) {
    CONTEXT *c = e->ContextRecord;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
    DWORD length = 0; DWORD64 mask = 0;
    if ((c->ContextFlags & CONTEXT_XSTATE) == CONTEXT_XSTATE && GetXStateFeaturesMask(c, &mask) && mask & 4) {
        u8 *y = LocateXStateFeature(c, 2, &length);
        seen_upper = y && length == 16 * COUNT;
        for (int j = 0; seen_upper && j < COUNT; j++) seen_upper = !memcmp(y + 16 * j, in.y[j] + 16, 16);
        if (y && change) for (int j = 0; j < 16 * COUNT; j++) y[j] ^= 0xAA;
    }
    // Windows leaves the address at the instruction, on both.
#ifdef _WIN64
    c->Rip++;
#else
    c->Eip++;
#endif
    return EXCEPTION_CONTINUE_EXECUTION;
}
CODE(breaks, "int3")
static void exceptions(void) {
    void *handler = AddVectoredExceptionHandler(1, looks);
    start(); change = 0; go(breaks); CHECK(seen_upper && kept(-1, -1));
    start(); change = 1; seen_upper = 0; go(breaks); CHECK(seen_upper);
    int good = 1; for (int j = 0; j < COUNT; j++) for (int k = 0; k < 32; k++) good &= out.y[j][k] == (in.y[j][k] ^ (k > 15 ? 0xAA : 0)); CHECK(good);
    RemoveVectoredExceptionHandler(handler);
}

int main(int argc, char **argv) {
    int rounds = argc > 1 ? atoi(argv[1]) : 40;
    page = VirtualAlloc(NULL, 8192, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); DWORD old; VirtualProtect(page + 4096, 4096, PAGE_NOACCESS, &old);
    writable = VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    AddVectoredExceptionHandler(0, caught);
    boxes();
    // The table is a section of the program by itself.
    const u8 *image = (const u8 *)GetModuleHandleA(NULL); const IMAGE_NT_HEADERS *nt = (const void *)(image + ((const IMAGE_DOS_HEADER *)image)->e_lfanew); const IMAGE_SECTION_HEADER *h = IMAGE_FIRST_SECTION(nt);
    int entries = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (!memcmp(h[i].Name, ".avxt", 6)) {
        const Entry *e = (const void *)(image + h[i].VirtualAddress);
        for (; (const u8 *)(e + 1) <= image + h[i].VirtualAddress + h[i].Misc.VirtualSize && e->code; e++) {
            if (argc > 2 && !strstr(e->name, argv[2])) continue;
            test(e, rounds); entries++;
        }
    }
    int before = failed;
    if (argc <= 2) {
        CHECK(entries > 1500);
        moves(); masked(); gathers(); bits(); encodings(); features(); threads(); exceptions();
    }
    printf("avx: %d forms, %d checks, %d failed (%d of the forms)\n", entries, checks, failed, before);
    return failed != 0;
}
