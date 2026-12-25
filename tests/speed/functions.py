#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""tests/speed/functions.py [FRAMEWORK]: what a call through a pointer costs when a program has many functions, natively and in Mast.

`kernels.sh` calls one function, which shows what the call's instructions cost. A game calls thousands, and then the caches of the
processor count: those for code, and for the translator's table from the program's addresses to its own code."""
import os, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'build/tests/functions')
MOST, SIZES = 16384, (1, 16, 128, 512, 2048, 8192, 16384)
HEAD = r'''
#include <stdint.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
static double now(void) { LARGE_INTEGER a, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); return a.QuadPart * 1e9 / f.QuadPart; }
#else
#include <time.h>
static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
#endif
typedef uint64_t (*function)(uint64_t, uint64_t);
'''
MAIN = r'''
// In a short order the processor learns where the calls go, in a long one it doesn't.
enum { LONG_ORDER = 65536, SHORT_ORDER = 4096 };
static function order[LONG_ORDER];
static double calls(int n, uint64_t *s) {
    double best = 1e99;
    for (int t = 0; t < 12; t++) {
        double a = now();
        for (int w = 0; w < 4 * LONG_ORDER / n; w++) for (int i = 0; i < n; i++) *s = order[i](*s, i);
        double took = (now() - a) / (4 * LONG_ORDER);
        if (took < best) best = took;
    }
    return best;
}
int main(void) {
    static const int sizes[] = { SIZES };
    uint64_t s = 1;
    for (unsigned k = 0; k < sizeof sizes / sizeof *sizes; k++) {
        uint32_t r = 12345;
        for (int i = 0; i < LONG_ORDER; i++) { r = r * 1664525u + 1013904223u; order[i] = all[(r >> 8) % sizes[k]]; }
        calls(LONG_ORDER, &s);
        printf("%d %.3f %.3f\n", sizes[k], calls(SHORT_ORDER, &s), calls(LONG_ORDER, &s));
    }
    return s == 42;
}
'''


def main():
    framework = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(ROOT, 'build/mast.framework')
    os.makedirs(OUT, exist_ok=True)
    source = os.path.join(OUT, 'functions.c')
    with open(source, 'w') as f:
        f.write(HEAD)
        for i in range(MOST):
            f.write('__attribute__((noinline)) static uint64_t f%d(uint64_t a, uint64_t b) { a ^= b * %du; a += a >> %d; b ^= a << %d; a -= b; a ^= a >> 7; return a + %d; }\n'
                    % (i, 2 * i + 3, i % 13 + 3, i % 11 + 2, i))
        f.write('static const function all[] = { %s };\n' % ', '.join('f%d' % i for i in range(MOST)))
        f.write(MAIN.replace('SIZES', ', '.join(map(str, SIZES))))
    subprocess.run(['clang', '-O2', source, '-o', OUT + '/native'], check=True)
    subprocess.run(['x86_64-w64-mingw32-gcc', '-O2', '-static', source, '-o', OUT + '/functions.exe'], check=True)
    env = dict(os.environ, MAST_CONTAINERS=OUT + '/containers', MAST_TRANSLATIONS=OUT + '/translations', MAST_CACHES=OUT + '/caches', MAST_CHOICES='none', MAST_LOGS='none')
    read = lambda command, e=None: [l.split() for l in subprocess.run(command, env=e, check=True, capture_output=True, text=True).stdout.split('\n') if l.strip()]
    native, mast = read([OUT + '/native']), read([framework + '/Helpers/mast', 'run', OUT + '/functions.exe'], env)
    print('functions   short order: native    Mast            long order: native    Mast')
    for n, m in zip(native, mast):
        print('%9s   %16s ns  %6s ns  %.2fx  %16s ns  %6s ns  %.2fx' % (n[0], n[1][:-1], m[1][:-1], float(m[1]) / float(n[1]), n[2][:-1], m[2][:-1], float(m[2]) / float(n[2])))


main()
