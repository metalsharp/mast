// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The address space with as many regions as a game's level has: each allocation gets the lowest place that is large enough, and
// finds it at once however many regions are below it.
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

#define UNIT 0x10000u
#ifdef _WIN64
#define MANY 90000
#else
#define MANY 12000
#endif
static char *at[MANY];
static SIZE_T size[MANY];
static unsigned seed = 7;
static unsigned any(unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 8) % n; }
static double now(void) { LARGE_INTEGER c, f; QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f); return c.QuadPart * 1000.0 / f.QuadPart; }

// The lowest free place at or above `from`, as VirtualQuery has it.
static char *lowest(char *from, SIZE_T want) {
    MEMORY_BASIC_INFORMATION m;
    for (char *p = from; VirtualQuery(p, &m, sizeof m) == sizeof m; p = (char *)m.BaseAddress + m.RegionSize) {
        if (m.State != MEM_FREE) continue;
        char *start = (char *)(((ULONG_PTR)p + UNIT - 1) & ~(ULONG_PTR)(UNIT - 1)), *end = (char *)m.BaseAddress + m.RegionSize;
        if (end > start && (SIZE_T)(end - start) >= want) return start;
    }
    return NULL;
}
static int check(char *got, char *expected, SIZE_T want, const char *when) {
    if (got == expected) return 0;
    printf("%s: %p for %zu KB, and %p was free\n", when, got, (size_t)(want >> 10), expected);
    return 1;
}

int main(void) {
    int bad = 0;
    double start = now();
    for (int i = 0; i < MANY; i++) {
        size[i] = UNIT;
        if (!(at[i] = VirtualAlloc(NULL, UNIT, MEM_RESERVE, PAGE_READWRITE))) { printf("no memory for region %d\n", i); return 1; }
    }
    double filled = now();
    // Holes of one unit all over, which larger sizes don't fit in.
    for (int i = 0; i < MANY; i += 3) { VirtualFree(at[i], 0, MEM_RELEASE); at[i] = NULL; }
    double holes = now();
    for (int i = 0; i < MANY; i += 6) { size[i] = 3 * UNIT - 0x2000; if (!(at[i] = VirtualAlloc(NULL, size[i], MEM_RESERVE, PAGE_READWRITE))) return 2; }
    double larger = now();
    // Whatever goes and comes, the place is the lowest that is large enough.
    for (int n = 0; n < 60 && bad < 5; n++) {
        for (int k = 0; k < 40; k++) {
            int i = any(MANY);
            if (at[i]) { VirtualFree(at[i], 0, MEM_RELEASE); at[i] = NULL; }
            else { size[i] = 0x1000 * (1 + any(n % 2 ? 300 : 40)); if (!(at[i] = VirtualAlloc(NULL, size[i], MEM_RESERVE, PAGE_READWRITE))) return 3; }
        }
        SIZE_T want = 0x1000 * (1 + any(200));
        // The first allocation says which part of the memory it takes; the search starts with the lowest region there.
        char *low = NULL;
        for (int i = 0; i < MANY; i++) if (at[i] && (!low || at[i] < low)) low = at[i];
        char *expected = lowest(low, want), *got = VirtualAlloc(NULL, want, MEM_RESERVE, PAGE_READWRITE);
        if (got > low) bad += check(got, expected, want, "after others came and went");
        VirtualFree(got, 0, MEM_RELEASE);
        char *again = VirtualAlloc(NULL, want, MEM_RESERVE, PAGE_READWRITE);
        bad += check(again, got, want, "again");
        VirtualFree(again, 0, MEM_RELEASE);
    }
    double end = now();
    for (int i = 0; i < MANY; i++) if (at[i] && !VirtualFree(at[i], 0, MEM_RELEASE)) bad++;
    printf("%d regions in %.0f ms, %d larger ones over holes in %.0f ms, checks %.0f ms\n", MANY, filled - start, (MANY + 5) / 6, larger - holes, end - larger);
    // From the bottom each time, this took minutes.
    if (filled - start > 3000 || larger - holes > 3000) { printf("too slow\n"); bad++; }
    return bad != 0;
}
