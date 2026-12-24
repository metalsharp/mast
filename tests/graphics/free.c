// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Calls of a graphics engine go without the runtime's lock. Here many threads make them while others are stopped, looked
// into and let go on, while the code cache is thrown away (MAST_CODE_CACHE=4 has it so all the time), and while the process
// ends. `free.exe [times]`.
#include <windows.h>
#include <d3d11.h>
#include <stdio.h>
static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("  failed: %s, line %d, error %lu\n", #c, __LINE__, GetLastError()); } } while (0)
enum { THREADS = 8 };
static ID3D11Device *device;
static volatile LONG stop, wrong;
static volatile LONG64 calls[THREADS], made;
// Registers that a call must leave alone, integers and vectors, over many calls.
static DWORD WINAPI caller(void *me) {
    LONG64 a = 1 + (INT_PTR)me, b = a * 3, c = a * 5, d = a * 7; double x = 1.5 * a, y = 2.5 * a;
    while (!stop) {
        for (int i = 0; i < 64; i++) {
            if (device->lpVtbl->GetFeatureLevel(device) != D3D_FEATURE_LEVEL_11_0) InterlockedIncrement(&wrong);
            a += b; b ^= c; c += d; d = d * 5 + 1; x = x * 0.5 + 1; y += x;
        }
        LONG64 a2 = 1 + (INT_PTR)me, b2 = a2 * 3, c2 = a2 * 5, d2 = a2 * 7; double x2 = 1.5 * a2, y2 = 2.5 * a2;
        for (int i = 0; i < 64; i++) { a2 += b2; b2 ^= c2; c2 += d2; d2 = d2 * 5 + 1; x2 = x2 * 0.5 + 1; y2 += x2; }
        if (a != a2 || b != b2 || c != c2 || d != d2 || x != x2 || y != y2) InterlockedIncrement(&wrong);
        a = 1 + (INT_PTR)me; b = a * 3; c = a * 5; d = a * 7; x = 1.5 * a; y = 2.5 * a;
        calls[(INT_PTR)me] += 64;
    }
    return 0;
}
// Code that is new each time, so that the translator's cache fills.
static DWORD WINAPI maker(void *me) {
    (void)me;
    enum { ROOM = 0x100000 };
    BYTE *at = VirtualAlloc(NULL, ROOM, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    for (DWORD n = 1; !stop; n++) {
        BYTE *p = at;
        *p++ = 0x31; *p++ = 0xC0; // xor eax, eax
        while (p < at + ROOM - 16) { *p++ = 0x05; memcpy(p, &n, 4); p += 4; *p++ = 0xEB; *p++ = 0x00; } // add eax, n; jmp on
        DWORD count = (DWORD)(p - at - 2) / 7;
        *p++ = 0xC3;
        FlushInstructionCache(GetCurrentProcess(), at, ROOM);
        if (((DWORD (*)(void))at)() != count * n) InterlockedIncrement(&wrong);
        InterlockedIncrement64(&made);
    }
    VirtualFree(at, 0, MEM_RELEASE);
    return 0;
}
int main(int argc, char **argv) {
    (void)argv;
    ID3D11DeviceContext *context = NULL;
    D3D_FEATURE_LEVEL want = D3D_FEATURE_LEVEL_11_0;
    CHECK(SUCCEEDED(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &want, 1, D3D11_SDK_VERSION, &device, NULL, &context)));
    if (!device) return 1;
    if (argc > 1) {
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a);
        for (int i = 0; i < 1000000; i++) device->lpVtbl->GetFeatureLevel(device);
        QueryPerformanceCounter(&b);
        printf("  1 thread   %6.1f ns a call\n", (b.QuadPart - a.QuadPart) / 10000.0);
    }
    HANDLE t[THREADS];
    for (INT_PTR i = 0; i < THREADS; i++) t[i] = CreateThread(NULL, 0, caller, (void *)i, 0, NULL);
    if (argc > 1) {
        Sleep(200); LONG64 n = 0; for (int i = 0; i < THREADS; i++) n -= calls[i];
        Sleep(1000); for (int i = 0; i < THREADS; i++) n += calls[i];
        printf("  %d threads  %6.1f ns a call of each\n", THREADS, 1e9 * THREADS / (double)n);
    }
    CloseHandle(CreateThread(NULL, 0, maker, NULL, 0, NULL));
    ULONGLONG until = GetTickCount64() + 4000;
    int stopped = 0, moved = 0, strange = 0;
    while (GetTickCount64() < until) {
        HANDLE h = t[stopped % THREADS];
        CONTEXT c = { .ContextFlags = CONTEXT_FULL }, d = { .ContextFlags = CONTEXT_FULL };
        if (SuspendThread(h) != 0) strange++;
        if (!GetThreadContext(h, &c)) strange++;
        LONG64 n = calls[stopped % THREADS];
        for (int i = 0; i < 20; i++) SwitchToThread();
        // It stands still: no register changes and it makes no call.
        if (!GetThreadContext(h, &d)) strange++;
        if (c.Rip != d.Rip || c.Rsp != d.Rsp || c.Rbx != d.Rbx || c.Rsi != d.Rsi || c.Rdi != d.Rdi || n != calls[stopped % THREADS]) moved++;
        if (ResumeThread(h) != 1) strange++;
        stopped++;
    }
    CHECK(!strange);
    CHECK(!moved);
    CHECK(stopped > 50);
    for (int i = 0; i < THREADS; i++) CHECK(calls[i] > 1000);
    CHECK(made > 1);
    CHECK(!wrong);
    printf("free: %d checks, %d failed; %d stops, %lld pieces of code\n", checks, failures, stopped, (long long)made);
    fflush(stdout);
    // The process ends in the middle of it all.
    return failures != 0;
}
