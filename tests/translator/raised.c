// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// raised.exe: what MXCSR says was raised around calls of the C runtime's math, which run on the Mac's own library. The call keeps
// what was set before it, and after it MXCSR gets what the program's own arithmetic raises and nothing else, whether its flags
// were clear or already set. It prints a checksum of all it saw, which must be the interpreter's.
#include <windows.h>
#include <immintrin.h>
#include <stdio.h>
static volatile double one = 1.0, three = 3.0, tiny = 1e-300;
int main(void) {
    double (*cosine)(double) = (double (*)(double))(void *)GetProcAddress(LoadLibraryA("ucrtbase.dll"), "cos");
    if (!cosine) return 2;
    int wrong = 0;
    unsigned long long sum = 0;
    for (int round = 0; round < 2000; round++) {
        int start = round & 3;
        // 0: clear; 1: inexact already; 2: underflow and inexact already; 3: divide by zero already.
        unsigned flags[4] = { 0, 0x20, 0x30, 0x04 };
        _mm_setcsr(0x1F80 | flags[start]);
        volatile double c = cosine(one + round * 1e-3);
        (void)c;
        unsigned after_call = _mm_getcsr() & 0x3F;
        volatile double exact = one + one;
        (void)exact;
        unsigned after_exact = _mm_getcsr() & 0x3F;
        volatile double third = one / three;
        (void)third;
        unsigned after_inexact = _mm_getcsr() & 0x3F;
        volatile double small = tiny * tiny;
        (void)small;
        unsigned after_underflow = _mm_getcsr() & 0x3F;
        sum = sum * 31 + (after_call << 18 | after_exact << 12 | after_inexact << 6 | after_underflow);
        if ((after_call & flags[start]) != flags[start] || after_exact != after_call || after_inexact != (after_call | 0x20)
            || after_underflow != (after_call | 0x30)) {
            if (wrong++ < 5) printf("round %d: %02x, %02x, %02x, %02x from %02x\n", round, after_call, after_exact, after_inexact, after_underflow, flags[start]);
        }
    }
    if (wrong) printf("raised: %d rounds wrong\n", wrong);
    else printf("raised: MXCSR has what the program raised, around 2000 calls of cos (%016llx)\n", sum);
    return wrong != 0;
}
