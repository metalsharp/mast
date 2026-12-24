// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// calls.exe: how long a call of the API takes, and a call and return of the guest's own, and a loop of arithmetic,
// in nanoseconds each. For the budgets of docs/speed.md.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static __declspec(noinline) int leaf(int x) { return x * 3 + 1; }

int main(int argc, char **argv) {
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    // An argument multiplies the count, for a profiler to look on.
    const int n = 2000000 * (argc > 1 ? atoi(argv[1]) : 1);
    volatile DWORD sink = 0;
    DWORD key = TlsAlloc();
    TlsSetValue(key, (void *)7);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < n; i++) sink += (DWORD)(ULONG_PTR)TlsGetValue(key);
    QueryPerformanceCounter(&b);
    double api = (double)(b.QuadPart - a.QuadPart) * 1e9 / (double)f.QuadPart / n;
    QueryPerformanceCounter(&a);
    for (int i = 0; i < n; i++) sink += GetCurrentThreadId();
    QueryPerformanceCounter(&b);
    double id = (double)(b.QuadPart - a.QuadPart) * 1e9 / (double)f.QuadPart / n;
    // An export that does next to nothing: the boundary itself.
    QueryPerformanceCounter(&a);
    for (int i = 0; i < n; i++) SetLastError(i);
    QueryPerformanceCounter(&b);
    double bare = (double)(b.QuadPart - a.QuadPart) * 1e9 / (double)f.QuadPart / n;
    QueryPerformanceCounter(&a);
    int x = 0;
    for (int i = 0; i < 50 * n; i++) x = leaf(x);
    QueryPerformanceCounter(&b);
    double call = (double)(b.QuadPart - a.QuadPart) * 1e9 / (double)f.QuadPart / (50.0 * n);
    printf("api TlsGetValue %.1f ns, GetCurrentThreadId %.1f ns, SetLastError %.1f ns; guest call and return %.2f ns (%d)\n",
           api, id, bare, call, x & 1);
    return (int)(sink & 0);
}
