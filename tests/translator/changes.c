// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Code that changes itself, as a program that makes its own code does: a function is written, run, changed in
// place and run again, then its page is made read-only and executable, changed through VirtualProtect again, and run.

#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef int (*function)(int);

int main(void) {
    unsigned char *code = VirtualAlloc(0, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!code) return 2;
    // lea eax, [rcx + imm32]; ret
    unsigned char add[] = {0x8D, 0x81, 0, 0, 0, 0, 0xC3};
    int total = 0;
    for (int i = 0; i < 200; i++) {
        memcpy(add + 2, &i, 4);
        memcpy(code, add, sizeof add);
        int got = ((function)code)(1000);
        if (got != 1000 + i) { printf("run %d gave %d\n", i, got); return 1; }
        total += got;
    }
    DWORD old;
    if (!VirtualProtect(code, 4096, PAGE_EXECUTE_READ, &old)) return 3;
    int before = ((function)code)(1);
    if (!VirtualProtect(code, 4096, PAGE_READWRITE, &old)) return 4;
    int seven = 7;
    memcpy(code + 2, &seven, 4);
    if (!VirtualProtect(code, 4096, PAGE_EXECUTE_READ, &old)) return 5;
    int after = ((function)code)(1);
    printf("total %d, then %d and %d\n", total, before, after);
    return after == 8 && before == 200 ? 0 : 1;
}
