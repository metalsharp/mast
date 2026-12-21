// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// late.exe: loads late.dll with LoadLibrary, which mast-translate then loads too, and prints what it computes.

#include <stdint.h>
#include <stdio.h>
#include <windows.h>

int main(void) {
    HMODULE m = LoadLibraryA("late.dll");
    if (!m) { printf("no late.dll: %lu\n", GetLastError()); return 1; }
    uint64_t (*work)(uint64_t, int) = (uint64_t (*)(uint64_t, int))GetProcAddress(m, "shift_work");
    if (!work) return 2;
    for (uint64_t seed = 1; seed < 4; seed++) printf("%llu: %016llx\n", (unsigned long long)seed, (unsigned long long)work(seed, 100000));
    return 0;
}
