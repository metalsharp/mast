// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A thread that needs little, as a game's sound does, gets its turn beside threads that call without a pause; and what lets
// others run meanwhile, large writes and flushes, leaves a file that several threads write in as it should be.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char folder[MAX_PATH], big[MAX_PATH + 8];
static volatile LONG stop;
static double now(void) {
    LARGE_INTEGER a, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    return a.QuadPart * 1e3 / f.QuadPart;
}

static void opens(void) { CloseHandle(CreateFileA(big, GENERIC_READ, 7, 0, OPEN_EXISTING, 0, 0)); }
static void protects(void) {
    static __thread char *p;
    static __thread int n;
    DWORD old;
    if (!p) p = VirtualAlloc(0, 1 << 24, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    VirtualProtect(p, 1 << 24, n++ & 1 ? PAGE_READONLY : PAGE_READWRITE, &old);
}
static DWORD WINAPI busy(void *f) { while (!stop) ((void (*)(void))f)(); return 0; }

// In how many of ten rounds one turn took longer than a tenth of a second. Now and then the Mac itself is that late.
static int late(const char *name, void (*f)(void)) {
    HANDLE t[4], e = CreateEventA(0, 0, 0, 0);
    double worst = 0;
    int bad = 0;
    stop = 0;
    for (int i = 0; i < 4; i++) t[i] = CreateThread(0, 0, busy, f, 0, 0);
    for (int round = 0; round < 10; round++) {
        double most = 0;
        for (double end = now() + 200, a; (a = now()) < end;) {
            SetEvent(e);
            WaitForSingleObject(e, 10);
            double took = now() - a;
            if (took > most) most = took;
            for (volatile int i = 0; i < 2000; i++) {}
        }
        if (most > 100) bad++;
        if (most > worst) worst = most;
    }
    stop = 1;
    WaitForMultipleObjects(4, t, TRUE, INFINITE);
    for (int i = 0; i < 4; i++) CloseHandle(t[i]);
    if (bad > 2) printf("  FAILED: beside four threads that %s a turn took up to %.0f ms, in %d of 10 rounds over 100\n", name, worst, bad);
    return bad > 2;
}

enum { THREADS = 4, EACH = 16, PIECE = 1 << 20 };
static HANDLE shared;
static DWORD WINAPI writes(void *which) {
    unsigned char *b = malloc(PIECE);
    for (int i = 0; i < EACH; i++) {
        DWORD n = 0;
        memset(b, (int)(INT_PTR)which * EACH + i + 1, PIECE);
        if (!WriteFile(shared, b, PIECE, &n, 0) || n != PIECE) return 1;
        if (i % 4 == 3 && !FlushFileBuffers(shared)) return 2;
    }
    free(b);
    return 0;
}
// Every piece is in the file once and whole, whether the threads follow the handle's place or add to the end.
static int pieces(DWORD access, const char *name) {
    char path[MAX_PATH + 8];
    HANDLE t[THREADS];
    int seen[256] = { 0 }, bad = 0;
    unsigned char *b = malloc(PIECE);
    snprintf(path, sizeof path, "%s\\pieces", folder);
    shared = CreateFileA(path, access, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
    for (int i = 0; i < THREADS; i++) t[i] = CreateThread(0, 0, writes, (void *)(INT_PTR)i, 0, 0);
    WaitForMultipleObjects(THREADS, t, TRUE, INFINITE);
    for (int i = 0; i < THREADS; i++) { DWORD code = 9; GetExitCodeThread(t[i], &code); bad += code != 0; CloseHandle(t[i]); }
    if (access == GENERIC_WRITE) bad += SetFilePointer(shared, 0, 0, FILE_CURRENT) != THREADS * EACH * PIECE;
    CloseHandle(shared);
    HANDLE h = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    bad += GetFileSize(h, 0) != THREADS * EACH * PIECE;
    for (int i = 0; i < THREADS * EACH; i++) {
        DWORD n = 0;
        ReadFile(h, b, PIECE, &n, 0);
        bad += n != PIECE || memcmp(b, b + 1, PIECE - 1) != 0;
        seen[b[0]]++;
    }
    for (int i = 1; i <= THREADS * EACH; i++) bad += seen[i] != 1;
    CloseHandle(h);
    DeleteFileA(path);
    free(b);
    if (bad) printf("  FAILED: %s: %d wrong\n", name, bad);
    return bad != 0;
}

// A handle that another thread closes while a write or a flush runs.
static DWORD WINAPI closes(void *h) { Sleep(1); CloseHandle(h); return 0; }
static int closed(void) {
    char path[MAX_PATH + 8], *b = calloc(1, 1 << 25);
    int bad = 0;
    snprintf(path, sizeof path, "%s\\closed", folder);
    for (int i = 0; i < 10; i++) {
        DWORD n = 0;
        HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0), t = CreateThread(0, 0, closes, h, 0, 0);
        BOOL wrote = WriteFile(h, b, 1 << 25, &n, 0);
        FlushFileBuffers(h);
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        // Nothing is left of the handle, so it opens again, for nobody but itself.
        h = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
        if (h == INVALID_HANDLE_VALUE || (wrote && (n != 1 << 25 || GetFileSize(h, 0) != 1 << 25))) bad++;
        CloseHandle(h);
    }
    DeleteFileA(path);
    free(b);
    if (bad) printf("  FAILED: a handle closed during a write: %d wrong\n", bad);
    return bad != 0;
}

int main(void) {
    GetTempPathA(MAX_PATH - 8, folder);
    strcat(folder, "fair");
    CreateDirectoryA(folder, 0);
    snprintf(big, sizeof big, "%s\\big", folder);
    CloseHandle(CreateFileA(big, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0));
    int bad = late("open files", opens) + late("protect memory", protects);
    bad += pieces(GENERIC_WRITE, "large writes at the handle's place") + pieces(FILE_APPEND_DATA | SYNCHRONIZE, "large writes at the end") + closed();
    printf("  turns beside busy threads, and large writes: %d of 5 failed\n", bad);
    return bad != 0;
}
