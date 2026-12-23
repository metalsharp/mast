// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// moved.exe: prints what shift.dll computes. Built twice: importing shift.dll alone, which then has its preferred
// base, and importing blocker.dll, which takes that base first. Where shift.dll is goes to the errors.

#include <stdint.h>
#include <stdio.h>
#include <windows.h>

__declspec(dllimport) uint64_t shift_work(uint64_t seed, int rounds);
__declspec(dllimport) const void *shift_place(void);
#ifdef BLOCKED
__declspec(dllimport) uint64_t blocker_work(uint64_t seed, int rounds);
#endif

#ifndef BASE
#define BASE 0x1E000000000ull
#endif

int main(void) {
    for (uint64_t seed = 1; seed < 6; seed++) printf("%llu: %016llx\n", (unsigned long long)seed, (unsigned long long)shift_work(seed, 200000));
#ifdef BLOCKED
    printf("blocked: %016llx\n", (unsigned long long)(blocker_work(9, 1000) ^ 1));
#else
    printf("blocked: %016llx\n", (unsigned long long)shift_work(9, 1000));
#endif
    HMODULE m = GetModuleHandleA("shift.dll");
    fprintf(stderr, "shift.dll at %s base, %p\n", (uintptr_t)m == BASE ? "its preferred" : "another", (void *)m);
    return 0;
}
