// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Small loops that say what translated code costs beside the same C code built for arm64: one kind of work each, the median of five
// runs. The same file is built for the Mac and for Windows, see kernels.sh, and the sums must be the same.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static double now(void) { LARGE_INTEGER a, b; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&b); return (double)a.QuadPart / b.QuadPart * 1e9; }
#else
#include <pthread.h>
#include <time.h>
static double now(void) { return (double)clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
#endif
#define KEEP __attribute__((noinline))
#define HIDE(x) __asm__ volatile("" : "+r"(x))

KEEP static uint64_t dependent(uint64_t n) { uint64_t x = 0x9E3779B97F4A7C15u; for (uint64_t i = 0; i < n; i++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; HIDE(x); } return x; }
KEEP static uint64_t independent(uint64_t n) {
    uint64_t a = 1, b = 2, c = 3, d = 4, e = 5, f = 6;
    for (uint64_t i = 0; i < n; i++) { a += i; b ^= i; c += 3; d -= i; e ^= 5; f += i; HIDE(a); HIDE(b); HIDE(c); HIDE(d); HIDE(e); HIDE(f); }
    return a ^ b ^ c ^ d ^ e ^ f;
}
KEEP static uint64_t real(uint64_t n) { double x = 1.0, y = 0.5; for (uint64_t i = 0; i < n; i++) { x = x * 0.999999 + y; y = y * 0.5 + 0.25; } uint64_t r; double z = x + y; memcpy(&r, &z, 8); return r; }
KEEP static uint64_t branches(uint64_t n) { uint64_t x = 88172645463325252u, s = 0; for (uint64_t i = 0; i < n; i++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; if ((i & 7) == 3) s += x; else if (i & 1) s ^= i; else s += 3; HIDE(s); } return s; }
static uint64_t room[8192];
KEEP static uint64_t reads(uint64_t n) { uint64_t s = 0; for (uint64_t k = 0; k < n; k++) for (int i = 0; i < 8192; i += 8) { s += room[i] + room[i + 1] + room[i + 2] + room[i + 3] + room[i + 4] + room[i + 5] + room[i + 6] + room[i + 7]; HIDE(s); } return s; }
KEEP static uint64_t writes(uint64_t n) { for (uint64_t k = 0; k < n; k++) { uint64_t *p = room; for (int i = 0; i < 8192; i += 4, p += 4) { p[0] = k; p[1] = i; p[2] = k; p[3] = i; HIDE(p); } } uint64_t s = 0; for (int i = 0; i < 8192; i++) s += room[i]; return s; }
KEEP static uint64_t wide_reads(uint64_t n) { uint64_t s = 0; for (uint64_t k = 0; k < n; k++) { for (int i = 0; i < 8192; i++) s += room[i]; HIDE(s); } return s; }
KEEP static uint64_t wide_writes(uint64_t n) { for (uint64_t k = 0; k < n; k++) { uint64_t *p = room; HIDE(p); for (int i = 0; i < 8192; i++) p[i] = k; } return room[77]; }
static void *ring[4096];
KEEP static uint64_t chase(uint64_t n) { void **p = (void **)ring[0]; for (uint64_t i = 0; i < n; i++) p = (void **)*p; return (void **)p - (void **)ring; }
KEEP static uint64_t leaf(uint64_t a, uint64_t b) { HIDE(a); return a + b; }
KEEP static uint64_t calls(uint64_t n) { uint64_t s = 0; for (uint64_t i = 0; i < n; i++) s = leaf(s, i); return s; }
static uint64_t (*volatile through)(uint64_t, uint64_t) = leaf;
KEEP static uint64_t pointers(uint64_t n) { uint64_t s = 0; for (uint64_t i = 0; i < n; i++) s = through(s, i); return s; }
KEEP static uint64_t atomics(uint64_t n) { static uint64_t v; v = 0; for (uint64_t i = 0; i < n; i++) __atomic_fetch_add(&v, i, __ATOMIC_SEQ_CST); return v; }
typedef struct { float x, y, z, w; } four;
static four many[1024];
KEEP static uint64_t vectors(uint64_t n) {
    for (int i = 0; i < 1024; i++) many[i] = (four){ i, 1, 2, 3 };
    for (uint64_t k = 0; k < n; k++) for (int i = 0; i < 1024; i++) { four *p = many + i; float x = p->x * 0.6f - p->y * 0.8f, y = p->x * 0.8f + p->y * 0.6f; p->x = x; p->y = y; p->z += 0.5f; }
    uint32_t r = 0, t; for (int i = 0; i < 1024; i++) { memcpy(&t, &many[i].x, 4); r = r * 31 + t; } return r;
}

static const struct { const char *name; uint64_t (*run)(uint64_t); uint64_t n; double each; } all[] = {
    { "dependent", dependent, 20000000, 1 }, { "independent", independent, 20000000, 6 }, { "real", real, 20000000, 1 }, { "branches", branches, 20000000, 1 },
    { "reads", reads, 2000, 65536 }, { "writes", writes, 2000, 65536 }, { "wide reads", wide_reads, 4000, 65536 }, { "wide writes", wide_writes, 4000, 65536 }, { "chase", chase, 20000000, 1 }, { "calls", calls, 20000000, 1 }, { "pointers", pointers, 20000000, 1 },
    { "atomics", atomics, 10000000, 1 }, { "vectors", vectors, 10000, 1024 } };

int main(int count, char **given) {
    for (int i = 0; i < 4096; i++) ring[i] = &ring[(i * 1664525u + 1013904223u) % 4096];
    for (unsigned k = 0; k < sizeof all / sizeof *all; k++) {
        if (count > 1 && strcmp(given[1], all[k].name)) continue;
        double t[5]; uint64_t sum = 0;
        all[k].run(all[k].n / 20);
        for (int i = 0; i < 5; i++) { double a = now(); sum = all[k].run(all[k].n); t[i] = now() - a; for (int j = i; j && t[j] < t[j - 1]; j--) { double x = t[j]; t[j] = t[j - 1]; t[j - 1] = x; } }
        printf("%s\t%.4f\t%016llx\n", all[k].name, t[2] / (all[k].n * all[k].each), (unsigned long long)sum);
        fflush(stdout);
    }
    return 0;
}
