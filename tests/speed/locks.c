// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// locks.exe: the wait engine's budgets. Uncontended critical sections, SRW locks and events set with nobody
// waiting, in nanoseconds each, which must make no system call; then two threads that hand a turn back and forth
// through two events, where each hand-over is one sleep and one wake. `locks.exe idle` instead waits forever on an
// event, for the idle budget, and `locks.exe uncontended` does the first part alone. Run with MAST_JIT_STATS=1,
// which counts the sleeps and wakes.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HANDLE ping, pong;
static const int turns = 20000;

static DWORD WINAPI other(void *p) {
    for (int i = 0; i < turns; i++) {
        WaitForSingleObject(ping, INFINITE);
        SetEvent(pong);
    }
    return 0;
}

static double ns(LARGE_INTEGER a, LARGE_INTEGER b, LARGE_INTEGER f, int n) {
    return (double)(b.QuadPart - a.QuadPart) * 1e9 / (double)f.QuadPart / n;
}

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "idle") == 0) {
        HANDLE never = CreateEventW(0, TRUE, FALSE, 0);
        printf("idle\n");
        fflush(stdout);
        WaitForSingleObject(never, INFINITE);
        return 0;
    }
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    const int n = 1000000;
    CRITICAL_SECTION cs;
    InitializeCriticalSection(&cs);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < n; i++) { EnterCriticalSection(&cs); LeaveCriticalSection(&cs); }
    QueryPerformanceCounter(&b);
    double section = ns(a, b, f, n);
    SRWLOCK srw = SRWLOCK_INIT;
    QueryPerformanceCounter(&a);
    for (int i = 0; i < n; i++) { AcquireSRWLockExclusive(&srw); ReleaseSRWLockExclusive(&srw); }
    QueryPerformanceCounter(&b);
    double lock = ns(a, b, f, n);
    HANDLE e = CreateEventW(0, FALSE, FALSE, 0);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < n; i++) SetEvent(e);
    QueryPerformanceCounter(&b);
    double set = ns(a, b, f, n);
    printf("uncontended: critical section %.1f ns, SRW lock %.1f ns, SetEvent %.1f ns\n", section, lock, set);
    fflush(stdout);
    // `locks.exe uncontended` stops here, so that the counts are the first part's alone.
    if (argc > 1 && strcmp(argv[1], "uncontended") == 0) return 0;
    ping = CreateEventW(0, FALSE, FALSE, 0);
    pong = CreateEventW(0, FALSE, FALSE, 0);
    HANDLE t = CreateThread(0, 0, other, 0, 0, 0);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < turns; i++) {
        SetEvent(ping);
        WaitForSingleObject(pong, INFINITE);
    }
    QueryPerformanceCounter(&b);
    WaitForSingleObject(t, INFINITE);
    printf("contended: %d round trips, %.1f us each\n", turns, ns(a, b, f, turns) / 1000.0);
    return 0;
}
