// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Small blocks of heaps, which each thread has a stock of: that no block is had twice, whoever frees it, that what is
// in it stays, and that the heap's own functions see the stocks for what they are. `heap.exe TURNS [times]`.
#include <windows.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LONG checks, failures;
#define CHECK(c) do { InterlockedIncrement(&checks); if (!(c)) { InterlockedIncrement(&failures); printf("  failed: %s, line %d, error %lu\n", #c, __LINE__, GetLastError()); } } while (0)

enum { THREADS = 8, SLOTS = 512 };
static int turns;
static HANDLE heap, go;
static void *volatile slots[SLOTS];

typedef struct { DWORD size; DWORD seed; } Head;
static unsigned next(unsigned *s) { *s = *s * 1664525 + 1013904223; return *s >> 8; }
static void paint(void *p, DWORD size, DWORD seed) { Head *h = p; h->size = size; h->seed = seed; memset(h + 1, (BYTE)seed, size - sizeof *h); }
static int painted(HANDLE from, void *p) {
    Head *h = p;
    if (HeapSize(from, 0, p) != h->size) return 0;
    for (DWORD i = sizeof *h; i < h->size; i++) if (((BYTE *)p)[i] != (BYTE)h->seed) return 0;
    return 1;
}
// Every thread puts blocks where any other takes them.
static DWORD WINAPI exchange(void *me) {
    unsigned s = (unsigned)(UINT_PTR)me * 7919 + 1;
    int bad = 0, dirty = 0;
    WaitForSingleObject(go, INFINITE);
    for (int i = 0; i < turns; i++) {
        DWORD size = 8 + next(&s) % (next(&s) % 16 ? 300 : 3000), zero = next(&s) & 1 ? HEAP_ZERO_MEMORY : 0;
        BYTE *p = HeapAlloc(heap, zero, size);
        if (!p || (UINT_PTR)p % MEMORY_ALLOCATION_ALIGNMENT) { bad++; continue; }
        if (zero) for (DWORD k = 0; k < size; k++) if (p[k]) { dirty++; break; }
        paint(p, size, next(&s));
        if (next(&s) % 32 == 0) { DWORD more = size + next(&s) % 200; BYTE *q = HeapReAlloc(heap, 0, p, more); if (!q) { bad++; continue; } p = q; paint(p, more, next(&s)); }
        p = InterlockedExchangePointer(&slots[next(&s) % SLOTS], p);
        if (p) { if (!painted(heap, p)) bad++; if (!HeapFree(heap, 0, p)) bad++; }
    }
    CHECK(!bad);
    CHECK(!dirty);
    return 0;
}
static void together(LPTHREAD_START_ROUTINE f) {
    HANDLE t[THREADS];
    go = CreateEventW(NULL, TRUE, FALSE, NULL);
    for (INT_PTR i = 0; i < THREADS; i++) t[i] = CreateThread(NULL, 0, f, (void *)i, 0, NULL);
    SetEvent(go);
    CHECK(WaitForMultipleObjects(THREADS, t, TRUE, 120000) == WAIT_OBJECT_0);
    for (int i = 0; i < THREADS; i++) CloseHandle(t[i]);
    CloseHandle(go);
}
static void counted(HANDLE h, int *used, int *vacant) {
    PROCESS_HEAP_ENTRY e = { 0 };
    *used = *vacant = 0;
    while (HeapWalk(h, &e)) if (e.wFlags & PROCESS_HEAP_ENTRY_BUSY) ++*used; else ++*vacant;
    CHECK(GetLastError() == ERROR_NO_MORE_ITEMS);
}
static DWORD WINAPI some(void *h) { for (int i = 0; i < 200; i++) HeapFree(h, 0, HeapAlloc(h, 0, 48)); return 0; }
static DWORD WINAPI churn(void *me) {
    void *p[16]; (void)me;
    WaitForSingleObject(go, INFINITE);
    for (int i = 0; i < 1000000 / 16; i++) { for (int k = 0; k < 16; k++) p[k] = HeapAlloc(heap, 0, 16 + 16 * k); for (int k = 0; k < 16; k++) HeapFree(heap, 0, p[k]); }
    return 0;
}
// What a child does with a block: the code that the process ends with.
static int misuse(const char *how) {
    BYTE *p = HeapAlloc(GetProcessHeap(), 0, 40), *q = HeapAlloc(GetProcessHeap(), 0, 40);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    (void)q;
    if (!strcmp(how, "twice")) { HeapFree(GetProcessHeap(), 0, p); HeapFree(GetProcessHeap(), 0, p); }
    if (!strcmp(how, "over")) { p[-8] ^= 0x5A; HeapFree(GetProcessHeap(), 0, p); }
    if (!strcmp(how, "after")) {
        // Its header is written over while it is free: the block is lost, and no other is given in its place.
        HeapFree(GetProcessHeap(), 0, p);
        memset(p - 16, 0xEE, 16);
        for (int i = 0; i < 100; i++) { BYTE *r = HeapAlloc(GetProcessHeap(), 0, 40); if (!r || r == p) return 3; memset(r, 1, 40); }
        return 7;
    }
    return 0;
}
static DWORD child(const char *self, const char *how) {
    char line[600]; STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi; DWORD code = 0;
    snprintf(line, sizeof line, "\"%s\" misuse %s", self, how);
    CHECK(CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    WaitForSingleObject(pi.hProcess, 30000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code;
}

// C's realloc: NULL, nothing, the same class and another, and what stays of the bytes.
static void *(__cdecl *volatile resize_c)(void *, size_t) = realloc;
static void *volatile resized[SLOTS];
static size_t volatile resized_sizes[SLOTS];

static void fill_c(BYTE *p, size_t size, BYTE seed) { for (size_t i = 0; i < size; i++) p[i] = (BYTE)(seed + i * 7); }
static int filled_c(BYTE *p, size_t size, BYTE seed) {
    for (size_t i = 0; i < size; i++) if (p[i] != (BYTE)(seed + i * 7)) return 0;
    return 1;
}
static int change_c(BYTE **p, size_t *size, size_t to, BYTE seed) {
    BYTE *q = resize_c(*p, to);
    if (!q) return 0;
    int good = _msize(q) == to && filled_c(q, *size < to ? *size : to, seed);
    *p = q; *size = to;
    return good;
}
static void reallocs(void) {
    static const size_t small[] = { 1, 8, 15, 16, 17, 31, 64, 255, 512, 1009, 1024 };
    static const size_t pairs[][2] = {
        { 1, 17 }, { 15, 33 }, { 31, 64 }, { 33, 129 }, { 127, 513 }, { 511, 1024 },
        { 1024, 511 }, { 513, 127 }, { 129, 33 }, { 64, 31 }, { 33, 15 }, { 17, 1 },
        { 1024, 1025 }, { 1025, 1024 }, { 100, 4096 }, { 4096, 100 }, { 2048, 8192 }, { 8192, 2048 }
    };
    BYTE *z = resize_c(NULL, 0);
    CHECK(z != NULL);
    if (z) { CHECK(_msize(z) == 0); BYTE *q = resize_c(z, 24); CHECK(q != NULL); if (q) { CHECK(_msize(q) == 24); z = q; } free(z); }

    for (int cached = 0; cached < 2; cached++) for (size_t i = 0; i < sizeof small / sizeof *small; i++) {
        size_t size = small[i];
        if (cached) { void *warm = malloc(size); CHECK(warm != NULL); free(warm); }
        BYTE *a = resize_c(NULL, size), *b = resize_c(NULL, size);
        CHECK(a && b && a != b);
        if (a) { fill_c(a, size, 11); CHECK(_msize(a) == size); }
        if (b) { fill_c(b, size, 97); CHECK(_msize(b) == size); }
        if (a) CHECK(filled_c(a, size, 11));
        free(a); free(b);
    }

    static const size_t ends[] = { 1, 16, 64, 1024, 1025, 4096 };
    for (size_t i = 0; i < sizeof ends / sizeof *ends; i++) {
        BYTE *a = malloc(ends[i]), *b = malloc(ends[i]);
        CHECK(a && b);
        if (b) fill_c(b, ends[i], 53);
        if (a) CHECK(resize_c(a, 0) == NULL);
        BYTE *c = resize_c(NULL, ends[i]);
        CHECK(c != NULL);
        if (c) memset(c, 0xCC, ends[i]);
        if (b) CHECK(_msize(b) == ends[i] && filled_c(b, ends[i], 53));
        free(b); free(c);
    }

    // The same class keeps the block, and _msize says the size that was asked for.
    for (size_t base = 0; base < 1024; base += 16) {
        size_t size = base + 16;
        BYTE *a = malloc(size), *was = a;
        CHECK(a != NULL);
        if (!a) continue;
        fill_c(a, size, (BYTE)base);
        size_t changes[] = { base + 1, base + 8, base + 15, base + 16, base + 16 };
        int good = 1;
        for (size_t k = 0; k < sizeof changes / sizeof *changes; k++) {
            good &= change_c(&a, &size, changes[k], (BYTE)base) && a == was;
            fill_c(a, size, (BYTE)base);
        }
        CHECK(good);
        free(a);
    }

    for (int cached = 0; cached < 2; cached++) for (size_t i = 0; i < sizeof pairs / sizeof *pairs; i++) {
        size_t size = pairs[i][0], to = pairs[i][1];
        BYTE *a = malloc(size);
        CHECK(a != NULL);
        if (!a) continue;
        fill_c(a, size, (BYTE)(i + 1));
        if (cached) { void *warm = malloc(to); CHECK(warm != NULL); free(warm); }
        int good = change_c(&a, &size, to, (BYTE)(i + 1));
        if (good) {
            fill_c(a, size, (BYTE)(i + 2));
            good = change_c(&a, &size, pairs[i][0], (BYTE)(i + 2));
            fill_c(a, size, (BYTE)(i + 2));
        }
        CHECK(good);
        // Too much fails and leaves the block as it was.
        CHECK(resize_c(a, (size_t)-1) == NULL);
        CHECK(_msize(a) == size && filled_c(a, size, (BYTE)(i + (good ? 2 : 1))));
        free(a);
    }
}
static DWORD WINAPI realloc_churn(void *me) {
    static const size_t sizes[] = { 1, 7, 16, 17, 32, 63, 64, 127, 128, 255, 511, 512, 1023, 1024, 1025, 2048, 4096 };
    unsigned s = (unsigned)(UINT_PTR)me * 7919 + 3;
    BYTE *p[8] = { 0 };
    size_t size[8] = { 0 };
    BYTE seed[8] = { 0 };
    int bad = 0;
    WaitForSingleObject(go, INFINITE);
    for (int i = 0; i < turns; i++) {
        int k = next(&s) % 8;
        if (!p[k]) {
            size[k] = sizes[next(&s) % 16]; seed[k] = (BYTE)next(&s);
            p[k] = resize_c(NULL, size[k]);
            if (!p[k]) { bad++; continue; }
            fill_c(p[k], size[k], seed[k]);
        }
        unsigned what = next(&s) % 16;
        if (what < 2) {
            if (!filled_c(p[k], size[k], seed[k]) || resize_c(p[k], 0) != NULL) bad++;
            p[k] = NULL;
        } else if (what < 4) {
            // Another thread may take it and resize it further. The slot is taken with its size and seed in the block.
            int slot = next(&s) % SLOTS;
            if (InterlockedCompareExchangePointer(&resized[slot], (void *)1, NULL) == NULL) {
                resized_sizes[slot] = size[k] << 8 | seed[k];
                InterlockedExchangePointer(&resized[slot], p[k]);
                p[k] = NULL;
            }
        } else if (what < 6) {
            int slot = next(&s) % SLOTS;
            void *q = resized[slot];
            if (q && q != (void *)1 && InterlockedCompareExchangePointer(&resized[slot], (void *)1, q) == q) {
                size_t n = resized_sizes[slot] >> 8;
                BYTE v = (BYTE)resized_sizes[slot];
                BYTE *r = q;
                if (_msize(r) != n || !change_c(&r, &n, sizes[next(&s) % 17], v)) bad++;
                free(r);
                InterlockedExchangePointer(&resized[slot], NULL);
            }
        } else {
            size_t to = sizes[next(&s) % 17];
            if (!change_c(&p[k], &size[k], to, seed[k])) bad++;
            else { seed[k] = (BYTE)next(&s); fill_c(p[k], size[k], seed[k]); }
        }
    }
    for (int k = 0; k < 8; k++) if (p[k]) {
        if (_msize(p[k]) != size[k] || !filled_c(p[k], size[k], seed[k])) bad++;
        free(p[k]);
    }
    CHECK(!bad);
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 2 && !strcmp(argv[1], "misuse")) return misuse(argv[2]);
    turns = argc > 1 ? atoi(argv[1]) : 20000;
    heap = GetProcessHeap();
    together(exchange);
    for (int i = 0; i < SLOTS; i++) if (slots[i]) { CHECK(painted(heap, slots[i]) && HeapFree(heap, 0, slots[i])); slots[i] = NULL; }
    CHECK(HeapValidate(heap, 0, NULL));

    // A heap of its own: what is in it, as the walk tells.
    int used, vacant;
    HANDLE own = HeapCreate(0, 0, 0);
    void *p[100];
    for (int i = 0; i < 100; i++) p[i] = HeapAlloc(own, 0, 100);
    counted(own, &used, &vacant);
    CHECK(used == 100);
    for (int i = 0; i < 100; i += 2) CHECK(HeapFree(own, 0, p[i]));
    counted(own, &used, &vacant);
    CHECK(used == 50 && vacant >= 50);
    for (int i = 0; i < 100; i++) CHECK(HeapValidate(own, 0, p[i]) == (i & 1));
    // Threads that end leave nothing behind: the heap doesn't grow by their stocks.
    for (int i = 0; i < 20; i++) { HANDLE t = CreateThread(NULL, 0, some, own, 0, NULL); WaitForSingleObject(t, INFINITE); CloseHandle(t); }
    counted(own, &used, &vacant);
    int before = vacant;
    for (int i = 0; i < 200; i++) { HANDLE t = CreateThread(NULL, 0, some, own, 0, NULL); WaitForSingleObject(t, INFINITE); CloseHandle(t); }
    counted(own, &used, &vacant);
    CHECK(used == 50 && vacant <= before + 32);
    CHECK(HeapDestroy(own));
    // Heaps that come and go, more at a time than there are stocks, and one that may have only so much.
    for (int round = 0; round < 50; round++) {
        HANDLE h[6];
        for (int i = 0; i < 6; i++) { h[i] = HeapCreate(i == 5 ? HEAP_NO_SERIALIZE : 0, 0, i == 4 ? 0x100000 : 0); CHECK(h[i] != NULL); }
        for (int i = 0; i < 6; i++) {
            BYTE *a = HeapAlloc(h[i], HEAP_ZERO_MEMORY, 64), *b = HeapAlloc(h[i], HEAP_ZERO_MEMORY, 64);
            CHECK(a && b && a != b && !a[0] && !a[63] && !b[0] && !b[63]);
            memset(a, 0xCC, 64); memset(b, 0xCC, 64);
            CHECK(HeapFree(h[i], 0, a) && HeapFree(h[i], 0, b));
        }
        for (int i = 0; i < 6; i++) CHECK(HeapDestroy(h[i]));
    }
    // The edges of the classes, and blocks of nothing.
    for (DWORD size = 0; size <= 1100; size++) {
        BYTE *a = HeapAlloc(heap, HEAP_ZERO_MEMORY, size), *b = HeapAlloc(heap, 0, size);
        int clean = 1;
        for (DWORD i = 0; i < size; i++) clean &= !a[i];
        memset(a, 0xAA, size); memset(b, 0xBB, size);
        for (DWORD i = 0; i < size; i++) clean &= a[i] == 0xAA;
        CHECK(clean && a != b && HeapSize(heap, 0, a) == size && HeapSize(heap, 0, b) == size && HeapFree(heap, 0, a) && HeapFree(heap, 0, b));
    }
    CHECK(HeapFree(heap, 0, NULL));
    // C's functions have the same blocks.
    for (int i = 0; i < 1000; i++) { char *a = malloc(i), *b = calloc(1, i + 1); CHECK(a && b && !b[i]); a = realloc(a, i + 50); CHECK(a != NULL); free(b); free(a); }

    reallocs();
    together(realloc_churn);
    for (int i = 0; i < SLOTS; i++) if (resized[i]) {
        BYTE *a = resized[i];
        size_t n = resized_sizes[i] >> 8;
        CHECK(_msize(a) == n && filled_c(a, n, (BYTE)resized_sizes[i]));
        free(a); resized[i] = NULL;
    }
    CHECK(HeapValidate(heap, 0, NULL));

    CHECK(child(argv[0], "twice") == 0xC0000374);
    CHECK(child(argv[0], "over") == 0xC0000374);
    CHECK(child(argv[0], "after") == 7);
    if (argc > 2) {
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a); go = CreateEventW(NULL, TRUE, TRUE, NULL); churn(NULL); QueryPerformanceCounter(&b);
        printf("  1 thread   %6.1f ns a pair\n", (double)(b.QuadPart - a.QuadPart) / 10000);
        CloseHandle(go);
        QueryPerformanceCounter(&a); together(churn); QueryPerformanceCounter(&b);
        printf("  %d threads  %6.1f ns a pair of each\n", THREADS, (double)(b.QuadPart - a.QuadPart) / 10000);
    }
    printf("heap: %ld checks, %ld failed\n", checks, failures);
    return failures != 0;
}
