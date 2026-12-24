// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Threads that ended leave none of the program's memory behind: thousands of them, one after another and several at
// once, plain, with storage of their own, and ending in a fiber.
#include <windows.h>
#include <stdio.h>

static __thread int own[4096] = {7};
static volatile LONG wrong, ran;
static DWORD slot;

static DWORD WINAPI plain(void *p) { InterlockedIncrement(&ran); return (DWORD)(ULONG_PTR)p; }
static DWORD WINAPI storage(void *p) {
    if (own[0] != 7 || own[4095] != 0) InterlockedIncrement(&wrong);
    own[0] = 1; own[4095] = 2;
    TlsSetValue(slot, p);
    Sleep(0);
    if (own[0] != 1 || TlsGetValue(slot) != p) InterlockedIncrement(&wrong);
    InterlockedIncrement(&ran);
    return (DWORD)(ULONG_PTR)p;
}
static void WINAPI last(void *p) { InterlockedIncrement(&ran); ExitThread((DWORD)(ULONG_PTR)p); }
static DWORD WINAPI fiber(void *p) {
    ConvertThreadToFiber(NULL);
    SwitchToFiber(CreateFiber(0, last, p));
    return 0;
}
static LONGLONG room(void) { MEMORYSTATUSEX m = {sizeof m}; GlobalMemoryStatusEx(&m); return (LONGLONG)m.ullAvailVirtual; }

static int go(const char *name, LPTHREAD_START_ROUTINE f, int rounds, LONGLONG most) {
    HANDLE h[8];
    ran = wrong = 0;
    LONGLONG before = room();
    for (int i = 0; i < rounds; i++) {
        for (int j = 0; j < 8; j++) {
            h[j] = CreateThread(NULL, 0, f, (void *)(ULONG_PTR)(i * 8 + j), 0, NULL);
            if (!h[j]) { printf("  FAILED: %s: thread %d: error %lu\n", name, i * 8 + j, GetLastError()); return 1; }
        }
        WaitForMultipleObjects(8, h, TRUE, INFINITE);
        for (int j = 0; j < 8; j++) {
            DWORD code = 0;
            if (!GetExitCodeThread(h[j], &code) || code != (DWORD)(i * 8 + j)) wrong++;
            CloseHandle(h[j]);
        }
    }
    LONGLONG gone = before - room();
    if (wrong || ran != rounds * 8 || gone > most) {
        printf("  FAILED: %s: %ld ran, %ld wrong, %lld KB gone\n", name, ran, wrong, gone / 1024);
        return 1;
    }
    printf("  %s: %ld threads\n", name, ran);
    return 0;
}

int main(void) {
    slot = TlsAlloc();
    go("warming up", storage, 4, 1 << 30);
    int failed = go("plain", plain, 500, 4 << 20) + go("with storage", storage, 500, 4 << 20);
    // Each leaves the fiber's own stack, which the program would delete, so only that they end is checked.
    failed += go("ending in a fiber", fiber, 10, 1 << 30);
    return failed;
}
