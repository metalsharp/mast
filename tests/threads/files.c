// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// One file read by many threads at once: at places of their own, one after the other through one handle, and while the handle
// closes. Reads of 4 KB and more go without the lock of the runtime, see file::read.
#include <windows.h>
#include <stdio.h>
#include <string.h>
static HANDLE f; static volatile LONG wrong, total;
#define SIZE (64 << 20)
#define PART 65536
static DWORD WINAPI places(void *x) {
    unsigned *b = VirtualAlloc(0, PART, MEM_COMMIT, PAGE_READWRITE); unsigned r = (unsigned)(size_t)x * 77 + 1;
    for (int i = 0; i < 3000; i++) { r = r * 1103515245 + 12345; unsigned at = (r >> 8) % (SIZE / PART) * PART; OVERLAPPED o = { .Offset = at }; DWORD n;
        if (!ReadFile(f, b, PART, &n, &o) || n != PART || b[0] != at / 4 || b[PART / 4 - 1] != at / 4 + PART / 4 - 1) InterlockedIncrement(&wrong); } return 0; }
static DWORD WINAPI along(void *x) { unsigned *b = VirtualAlloc(0, PART, MEM_COMMIT, PAGE_READWRITE); DWORD n;
    while (ReadFile((HANDLE)x, b, PART, &n, 0) && n) { if (b[0] % (PART / 4) || b[n / 4 - 1] != b[0] + n / 4 - 1) InterlockedIncrement(&wrong); InterlockedAdd(&total, n >> 10); } return 0; }
static DWORD WINAPI closes(void *x) { char *b = malloc(1 << 20); DWORD n; for (int i = 0; i < 400; i++) ReadFile(*(HANDLE *)x, b, 1 << 20, &n, 0); return 0; }
#include <stdlib.h>
static double ms(void) { LARGE_INTEGER a, q; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&q); return a.QuadPart * 1e3 / q.QuadPart; }
int main(void) {
    unsigned *all = VirtualAlloc(0, SIZE, MEM_COMMIT, PAGE_READWRITE); DWORD n; for (unsigned i = 0; i < SIZE / 4; i++) all[i] = i;
    f = CreateFileW(L"big.bin", GENERIC_READ | GENERIC_WRITE, 3, 0, CREATE_ALWAYS, 0, 0); WriteFile(f, all, SIZE, &n, 0);
    HANDLE t[8]; double a = ms(); for (int i = 0; i < 8; i++) t[i] = CreateThread(0, 0, places, (void *)(size_t)i, 0, 0);
    WaitForMultipleObjects(8, t, 1, INFINITE); double places_ms = ms() - a;
    LONG w1 = wrong; HANDLE g = CreateFileW(L"big.bin", GENERIC_READ, 3, 0, OPEN_EXISTING, 0, 0);
    for (int i = 0; i < 8; i++) t[i] = CreateThread(0, 0, along, g, 0, 0); WaitForMultipleObjects(8, t, 1, INFINITE);
    LONG w2 = wrong - w1; int place = SetFilePointer(g, 0, 0, FILE_CURRENT) == SIZE;
    static HANDLE h; for (int k = 0; k < 40; k++) { h = CreateFileW(L"big.bin", GENERIC_READ, 3, 0, OPEN_EXISTING, 0, 0); for (int i = 0; i < 4; i++) t[i] = CreateThread(0, 0, closes, &h, 0, 0); Sleep(k % 5); HANDLE o = h; CloseHandle(o); WaitForMultipleObjects(4, t, 1, INFINITE); }
    printf("8 threads, 24000 reads of 64 KB in %.0f ms: %ld wrong; in turn: %ld wrong, %ld KB of %d, place %s; closed while read: fine\n", places_ms, w1, w2, total, SIZE >> 10, place ? "right" : "WRONG");
    CloseHandle(f); CloseHandle(g); DeleteFileW(L"big.bin"); return wrong || total != SIZE >> 10 || !place;
}
