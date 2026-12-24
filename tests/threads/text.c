// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The C library's functions for text, memory and numbers that Mast has as code of the program's own, signatures/guest.s,
// against plain loops: each length, place in 16 bytes and overlap, up to a page that isn't there, and how long each takes.
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

static int checks, failures;
static void check(int good, const char *what, int a, int b, int c) { checks++; if (!good && failures++ < 20) printf("text.c: %s with %d, %d, %d\n", what, a, b, c); }
typedef size_t (__cdecl *Length)(const void *);
typedef int (__cdecl *Compare)(const void *, const void *);
typedef int (__cdecl *CompareN)(const void *, const void *, size_t);
typedef void *(__cdecl *Copy)(void *, const void *, size_t);
typedef void *(__cdecl *Set)(void *, int, size_t);
typedef void *(__cdecl *Find)(const void *, int);
typedef int (__cdecl *Of)(double);
static int sign(int x) { return (x > 0) - (x < 0); }
static uint32_t seed = 7;
static unsigned any(void) { seed = seed * 1103515245 + 12345; return seed >> 16 & 0x7FFF; }

static DWORD WINAPI other_thread(void *x) {
    DWORD *slots = x; int bad = 0;
    for (int i = 0; i < 200; i++) bad += TlsGetValue(slots[i]) != NULL;
    for (int i = 199; i >= 0; i--) TlsSetValue(slots[i], (void *)(INT_PTR)(1000 + i));
    for (int i = 0; i < 200; i++) bad += TlsGetValue(slots[i]) != (void *)(INT_PTR)(1000 + i);
    return bad;
}

int main(void) {
    HMODULE m = LoadLibraryW(L"msvcrt.dll");
#define GET(type, name) type p_##name = (type)(void *)GetProcAddress(m, #name); if (!p_##name) { printf("no " #name "\n"); return 1; }
    GET(Length, strlen) GET(Length, wcslen) GET(Compare, strcmp) GET(Compare, wcscmp) GET(CompareN, wcsncmp) GET(CompareN, strncmp) GET(CompareN, memcmp)
    GET(Copy, memcpy) GET(Copy, memmove) GET(Set, memset) GET(Find, strchr) GET(Find, wcschr) GET(Of, _finite) GET(Of, _isnan)
    // Two pages of each, and after them one that can't be read.
    uint8_t *a = VirtualAlloc(NULL, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE), *b = VirtualAlloc(NULL, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    DWORD old;
    VirtualProtect(a + 0x3000, 0x1000, PAGE_NOACCESS, &old); VirtualProtect(b + 0x3000, 0x1000, PAGE_NOACCESS, &old);
    uint8_t *ea = a + 0x3000, *eb = b + 0x3000;
    static uint8_t want[0x3000];
    for (int n = 0; n < 200; n++) {
        // To the last byte before the end of the page, and at each place in 16 bytes.
        for (int o = 0; o < 17; o++) {
            uint8_t *p = ea - n - 1 - o, *q = eb - n - 1 - o;
            memset(p, 'x', n); p[n] = 0;
            check(p_strlen(p) == (size_t)n, "strlen", n, o, 0);
            for (int i = 0; i < n; i++) p[i] = q[i] = (uint8_t)(1 + any() % 255);
            q[n] = 0;
            check(p_strcmp(p, q) == 0, "strcmp of the same", n, o, 0);
            check(p_memcmp(p, q, n + 1) == 0 && p_strncmp(p, q, n + 5) == 0, "memcmp of the same", n, o, 0);
            if (n) {
                int i = any() % n, x = p[i], y;
                do y = 1 + any() % 255; while (y == x);
                q[i] = (uint8_t)y;
                int s = x < y ? -1 : 1;
                check(sign(p_strcmp(p, q)) == s, "strcmp", n, o, i);
                check(sign(p_memcmp(p, q, n)) == s, "memcmp", n, o, i);
                check(sign(p_strncmp(p, q, i + 1)) == s && p_strncmp(p, q, i) == 0, "strncmp", n, o, i);
                uint8_t *f = p; while (*f != x) f++;
                check(p_strchr(p, x) == f, "strchr", n, o, i);
            }
            int c = 1 + any() % 255; uint8_t *f = p; while (*f && *f != c) f++;
            check(p_strchr(p, c) == (*f ? f : NULL) && p_strchr(p, 0) == p + n, "strchr of any", n, o, c);
            wchar_t *w = (wchar_t *)(ea - 2 * n - 2 - 2 * o), *v = (wchar_t *)(eb - 2 * n - 2 - 2 * o);
            for (int i = 0; i < n; i++) w[i] = v[i] = (wchar_t)(0x100 * (1 + any() % 200));
            w[n] = v[n] = 0;
            check(p_wcslen(w) == (size_t)n, "wcslen", n, o, 0);
            check(p_wcscmp(w, v) == 0, "wcscmp of the same", n, o, 0);
            if (n) { int i = any() % n; v[i] ^= 1; check(sign(p_wcscmp(w, v)) == -1 && sign(p_wcscmp(v, w)) == 1, "wcscmp", n, o, i);
                check(sign(p_wcsncmp(w, v, n)) == -1 && p_wcsncmp(w, v, i) == 0, "wcsncmp", n, o, i); }
            check(p_wcsncmp(w, w, n + 9) == 0, "wcsncmp of the same", n, o, 0);
            check(p_wcschr(w, 0) == w + n && p_wcschr(w, 7) == NULL, "wcschr", n, o, 0);
        }
        wchar_t *odd = (wchar_t *)(ea - 2 * n - 3);
        for (int i = 0; i < n; i++) odd[i] = 'x';
        odd[n] = 0;
        check(p_wcslen(odd) == (size_t)n, "wcslen at an odd place", n, 0, 0);
    }
    static const int sizes[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 24, 31, 32, 33, 47, 48, 63, 64, 65, 100, 127, 128, 129, 1000, 4095, 4096, 4097, 5000 };
    for (int k = 0; k < (int)(sizeof sizes / sizeof *sizes); k++) {
        int n = sizes[k];
        for (int o = 0; o < 17; o++) {
            uint8_t *p = ea - n - o, *q = eb - n - (o * 5 % 17);
            for (int i = 0; i < n; i++) p[i] = (uint8_t)any();
            q[-1] = 0x5A;
            check(p_memcpy(q, p, n) == q, "memcpy's result", n, o, 0);
            int same = 1; for (int i = 0; i < n; i++) same &= p[i] == q[i];
            check(same && q[-1] == 0x5A, "memcpy", n, o, 0);
            // Within the same place, to both sides.
            for (int by = -40; by <= 40; by++) {
                uint8_t *s = a + 0x800 + o;
                for (int i = -64; i < n + 64; i++) s[i] = (uint8_t)any();
                for (int i = -64; i < n + 64; i++) want[i + 64] = s[i];
                for (int i = 0; i < n; i++) want[by + i + 64] = s[i];
                check(p_memmove(s + by, s, n) == s + by, "memmove's result", n, o, by);
                same = 1; for (int i = -64; i < n + 64; i++) same &= want[i + 64] == s[i];
                check(same, "memmove", n, o, by);
            }
            int c = any();
            q[-1] = (uint8_t)~c;
            check(p_memset(q, c, n) == q, "memset's result", n, o, c);
            same = 1; for (int i = 0; i < n; i++) same &= q[i] == (uint8_t)c;
            check(same && q[-1] == (uint8_t)~c, "memset", n, o, c);
        }
    }
    static const uint64_t numbers[] = { 0, 1, 0x3FF0000000000000, 0x7FEFFFFFFFFFFFFF, 0x7FF0000000000000, 0x7FF0000000000001, 0x7FF8000000000000, 0x7FF00000FFFFFFFF, 0x7FFFFFFFFFFFFFFF, 0x7FF7FFFFFFFFFFFF };
    for (int i = 0; i < 20; i++) {
        uint64_t x = numbers[i / 2] | (uint64_t)(i & 1) << 63, size = x << 1 >> 1; double d; memcpy(&d, &x, 8);
#ifndef _WIN64
        // The processor's old stack of numbers makes a signalling NaN a quiet one on the way.
        if (size > 0x7FF0000000000000 && !(size & 0x8000000000000)) continue;
#endif
        check(!!p__finite(d) == (size < 0x7FF0000000000000) && !!p__isnan(d) == (size > 0x7FF0000000000000), "_finite and _isnan", i, 0, 0);
    }
    // Slots of a thread's own beyond the first 64, before and after one has a value, in two threads.
    static DWORD slots[200]; int have = 0;
    while (have < 200 && (slots[have] = TlsAlloc()) != TLS_OUT_OF_INDEXES) have++;
    for (int i = 0; i < have; i++) { SetLastError(5); check(TlsGetValue(slots[i]) == NULL && GetLastError() == 0, "a new slot", i, slots[i], 0); }
    for (int i = 0; i < have; i++) check(TlsSetValue(slots[i], (void *)(INT_PTR)(i + 1)), "TlsSetValue", i, slots[i], 0);
    HANDLE t = CreateThread(NULL, 0, other_thread, slots, 0, NULL); DWORD code = 1; WaitForSingleObject(t, INFINITE); GetExitCodeThread(t, &code);
    check(code == 0, "another thread's slots", code, 0, 0);
    for (int i = 0; i < have; i++) check(TlsGetValue(slots[i]) == (void *)(INT_PTR)(i + 1), "TlsGetValue", i, slots[i], 0);
    check(have == 200 && !TlsSetValue(5000, NULL) && GetLastError() == ERROR_INVALID_PARAMETER, "a slot that can't be", have, 0, 0);
    // The Mac's mathematics without the runtime's lock: results, and errors, which take it.
    typedef double (__cdecl *Real)(double); typedef double (__cdecl *Real2)(double, double);
    Real p_sin = (Real)(void *)GetProcAddress(m, "sin"), p_log = (Real)(void *)GetProcAddress(m, "log"), p_sqrt = (Real)(void *)GetProcAddress(m, "sqrt"); Real2 p_atan2 = (Real2)(void *)GetProcAddress(m, "atan2"), p_pow = (Real2)(void *)GetProcAddress(m, "pow");
    int *(__cdecl *p_errno)(void) = (void *)GetProcAddress(m, "_errno");
    check(p_sin(0.5) == 0.479425538604203 && p_atan2(1, 1) == 0.7853981633974483 && p_pow(2, 10) == 1024 && p_sqrt(2) == 1.4142135623730951, "mathematics", 0, 0, 0);
    *p_errno() = 0; double none = p_log(0); check(none < -1e308 && *p_errno() == 34, "log(0)", *p_errno(), 0, 0);
    *p_errno() = 0; none = p_sqrt(-1); check(none != none && *p_errno() == 33, "sqrt(-1)", *p_errno(), 0, 0);
    LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f);
    static char text[64] = "a name of some forty letters, as they are"; static char other[64] = "a name of some forty letters, as they are", big[4096], place[4096];
    volatile size_t sink = 0;
#define TIME(what, n, x) QueryPerformanceCounter(&t0); for (int i = 0; i < n; i++) sink += (size_t)(x); QueryPerformanceCounter(&t1); printf("%s %.1f ns  ", what, (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f.QuadPart / n)
    TIME("strlen", 1000000, p_strlen(text)); TIME("strcmp", 1000000, p_strcmp(text, other)); TIME("memcmp", 1000000, p_memcmp(text, other, 41)); TIME("memcpy of 41", 1000000, p_memcpy(place, text, 41));
    TIME("of 4096", 200000, p_memcpy(place, big, 4096)); TIME("memset of 4096", 200000, p_memset(place, 1, 4096)); TIME("_finite", 1000000, p__finite(1.5)); TIME("sin", 1000000, p_sin(0.5)); TIME("atan2", 1000000, p_atan2(1, i)); TIME("a high slot", 1000000, (size_t)TlsGetValue(slots[150])); TIME("SwitchToThread", 200000, SwitchToThread());
    (void)sink;
    printf("\ntext: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
