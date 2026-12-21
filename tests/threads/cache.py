# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/threads/cache.py OUT.c: writes a program with thousands of different functions, which four threads call in
# turn, round after round. Its translated code is far bigger than a small code cache, so a run with
# MAST_CODE_CACHE=4 drops generations while threads run, and must print what the interpreter prints.
import random, sys

FUNCTIONS = 6000
random.seed(7)
ops = ['+', '-', '^', '*', '|', '&']
out = ['#include <windows.h>', '#include <stdio.h>', '#include <stdint.h>', '']
for i in range(FUNCTIONS):
    lines = ['static uint64_t f%d(uint64_t x) {' % i, '    uint64_t y = x ^ %dULL;' % random.randrange(1 << 30)]
    for _ in range(random.randrange(12, 28)):
        op = random.choice(ops)
        k = random.randrange(1, 1 << 20)
        if op == '*':
            lines.append('    y = y * %dULL + (x >> %d);' % (k | 1, random.randrange(1, 40)))
        else:
            lines.append('    y = (y %s %dULL) + (y << %d);' % (op, k, random.randrange(1, 20)))
        if random.random() < 0.2:
            lines.append('    if (y & %d) y ^= x; else y += %d;' % (1 << random.randrange(0, 16), k))
    lines.append('    return y;')
    lines.append('}')
    out += lines
out.append('typedef uint64_t (*F)(uint64_t);')
out.append('static const F all[%d] = {%s};' % (FUNCTIONS, ', '.join('f%d' % i for i in range(FUNCTIONS))))
out.append('''
static volatile uint64_t sums[4];
static DWORD WINAPI work(void *p) {
    uint64_t n = (uint64_t)p, s = n;
    for (int round = 0; round < 6; round++)
        for (int i = 0; i < %d; i++) s = all[(i * 7 + n * 1013 + round * 31) %% %d](s + i);
    sums[n] = s;
    return 0;
}
int main(void) {
    HANDLE t[4];
    for (uint64_t i = 0; i < 4; i++) t[i] = CreateThread(0, 0, work, (void *)i, 0, 0);
    WaitForMultipleObjects(4, t, TRUE, INFINITE);
    for (int i = 0; i < 4; i++) printf("%%d %%016llx\\n", i, (unsigned long long)sums[i]);
    return 0;
}''' % (FUNCTIONS, FUNCTIONS))
open(sys.argv[1], 'w').write('\n'.join(out) + '\n')
