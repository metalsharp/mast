// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// One kernel for each kind of work of a processor, to compare runtimes with each other and with arm64 code of the same C file:
// table.sh builds it for the Mac and for Windows and runs the same Windows program everywhere. The best of five runs, in
// nanoseconds for one operation, and a sum that must be the same everywhere.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static double now(void) { LARGE_INTEGER a, b; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&b); return (double)a.QuadPart / b.QuadPart * 1e9; }
typedef HANDLE thread;
static DWORD WINAPI enter(void *p) { ((void (*)(void))p)(); return 0; }
static thread start(void (*f)(void)) { return CreateThread(NULL, 0, enter, (void *)f, 0, NULL); }
static void join(thread t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); }
#else
#include <pthread.h>
#include <time.h>
static double now(void) { return (double)clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
typedef pthread_t thread;
static void *enter(void *p) { ((void (*)(void))p)(); return 0; }
static thread start(void (*f)(void)) { pthread_t t; pthread_create(&t, 0, enter, (void *)f); return t; }
static void join(thread t) { pthread_join(t, 0); }
#endif
#ifdef __x86_64__
#define WIDE __attribute__((noinline, target("avx2")))
#else
#define WIDE __attribute__((noinline))
#endif
#define KEEP __attribute__((noinline))
#define HIDE(x) __asm__ volatile("" : "+r"(x))
#ifdef __x86_64__
#define HIDE_REAL(x) __asm__ volatile("" : "+x"(x))
#else
#define HIDE_REAL(x) __asm__ volatile("" : "+w"(x))
#endif
#define TURN(x, k) ((x) << (k) | (x) >> (64 - (k)))
typedef uint64_t u;

KEEP static u dependent(u n) { u x = 1; for (u i = 0; i < n; i++) { x = (x * 6364136223846793005u + 1442695040888963407u) ^ (x >> 29); HIDE(x); } return x; }
KEEP static u independent(u n) {
    u a = 1, b = 2, c = 3, d = 4, e = 5, f = 6, g = 7, h = 8;
    for (u i = 0; i < n; i++) { a = a * 3 + i; b = TURN(b, 9) + i; c ^= c << 7; d = d * 9 + i; e = TURN(e, 21) ^ i; f += f >> 5; g = g * 17 + i; h ^= a + i; HIDE(a); HIDE(b); HIDE(c); HIDE(d); HIDE(e); HIDE(f); HIDE(g); HIDE(h); }
    return a ^ b ^ c ^ d ^ e ^ f ^ g ^ h;
}
KEEP static u doubles(u n) {
    double a = 1, b = 2, c = 3, d = 4;
    for (u i = 0; i < n; i++) { a = a * 0.999999 + 0.5; b = b * 0.999998 + 0.25; c = c * 0.999997 - 0.125; d = (d + 1.5) * 0.75; HIDE_REAL(a); HIDE_REAL(b); HIDE_REAL(c); HIDE_REAL(d); }
    double z = a + b + c + d; u r; memcpy(&r, &z, 8); return r;
}
KEEP static u floats(u n) {
    float a = 1, b = 2, c = 3, d = 4;
    for (u i = 0; i < n; i++) { a = a * 0.999f + 0.5f; b = b * 0.998f + 0.25f; c = c * 0.997f - 0.125f; d = (d + 1.5f) * 0.75f; HIDE_REAL(a); HIDE_REAL(b); HIDE_REAL(c); HIDE_REAL(d); }
    float z = a + b + c + d; uint32_t r; memcpy(&r, &z, 4); return r;
}
// Four floats in one register with two shuffles before each step, as compilers make of code that treats the four differently.
typedef float quad __attribute__((vector_size(16)));
KEEP static u shuffles(u n) {
    quad a = { 1, 2, 3, 4 }, b = { 4, 3, 2, 1 }, k = { 0.999f, 0.998f, 0.997f, 0.75f }, m = { 0.5f, 0.25f, 0.125f, 0.0625f };
    for (u i = 0; i < n; i++) { quad x = a * k + m; a = __builtin_shufflevector(x, b, 3, 0, 6, 4); b = __builtin_shufflevector(b, x, 0, 1, 7, 6) * k; HIDE_REAL(a); HIDE_REAL(b); }
    quad z = a + b; float s = z[0] + z[1] + z[2] + z[3]; uint32_t r; memcpy(&r, &s, 4); return r;
}
typedef uint32_t eight __attribute__((vector_size(32)));
static _Alignas(64) uint32_t lanes[8192];
WIDE static u wide(u n) {
    eight a = { 1, 2, 3, 4, 5, 6, 7, 8 }, three = { 3, 3, 3, 3, 3, 3, 3, 3 };
    for (u k = 0; k < n; k++) for (int i = 0; i < 8192; i += 8) { eight *p = (eight *)(lanes + i); eight x = *p + a; a = (a ^ (x << 3)) + three; *p = x * three; }
    uint32_t s = 0; for (int i = 0; i < 8; i++) s += a[i]; return s;
}
static uint8_t coin[4096];
KEEP static u branches(u n) { u s = 0; for (u i = 0; i < n; i++) { if (coin[i & 4095]) s += i; else s ^= i * 3; HIDE(s); } return s; }
static _Alignas(128) u room[8192];
KEEP static u reads(u n) { u s = 0; for (u k = 0; k < n; k++) for (int i = 0; i < 8192; i += 4) { s += room[i]; HIDE(s); s += room[i + 1]; HIDE(s); s += room[i + 2]; HIDE(s); s += room[i + 3]; HIDE(s); } return s; }
KEEP static u writes(u n) { for (u k = 0; k < n; k++) { volatile u *p = room; for (int i = 0; i < 8192; i += 4) { p[i] = k; p[i + 1] = k + 1; p[i + 2] = k; p[i + 3] = k + 1; } } return room[77]; }
static uint32_t *next;
KEEP static u chase(u n) { uint32_t p = 0; for (u i = 0; i < n; i++) p = next[p]; return p; }
KEEP static u leaf(u a, u b) { HIDE(a); return a * 3 + b; }
KEEP static u calls(u n) { u s = 0; for (u i = 0; i < n; i++) s = leaf(s, i); return s; }
KEEP static u leaf1(u a, u b) { HIDE(a); return a ^ b; }
KEEP static u leaf2(u a, u b) { HIDE(a); return a + b; }
KEEP static u leaf3(u a, u b) { HIDE(a); return a - b; }
static u (*volatile through[4])(u, u) = { leaf, leaf1, leaf2, leaf3 };
KEEP static u indirect(u n) { u s = 0; for (u i = 0; i < n; i++) s = through[i & 3](s, i); return s; }
static _Alignas(128) u counter;
KEEP static u atomics(u n) { counter = 0; for (u i = 0; i < n; i++) __atomic_fetch_add(&counter, i, __ATOMIC_SEQ_CST); return counter; }
static __thread volatile u own;
KEEP static u locals(u n) { own = 0; for (u i = 0; i < n; i++) own += i; return own; }

static u each;
static void bump(void) { for (u i = 0; i < each; i++) __atomic_fetch_add(&counter, 1, __ATOMIC_SEQ_CST); }
static volatile u sink;
static void work(void) { u s = independent(each); sink = s; }
static u together(void (*f)(void), int n, u total) { thread t[10]; each = total; for (int i = 0; i < n; i++) t[i] = start(f); for (int i = 0; i < n; i++) join(t[i]); return 0; }
KEEP static u contended(u n) { counter = 0; together(bump, 4, n / 4); return counter; }
KEEP static u four(u n) { return together(work, 4, n); }
KEEP static u ten(u n) { return together(work, 10, n); }

static const struct { const char *name; u (*run)(u); u n; double each; } all[] = {
    { "Integer, dependent", dependent, 100000000, 1 }, { "Integer, side by side", independent, 50000000, 8 }, { "FP64", doubles, 50000000, 4 }, { "FP32", floats, 50000000, 4 }, { "FP32, shuffled", shuffles, 50000000, 4 },
    { "AVX2 i32x8", wide, 60000, 1024 }, { "Branches", branches, 100000000, 1 }, { "Memory read", reads, 8000, 8192 }, { "Memory write", writes, 8000, 8192 },
    { "Pointer chase", chase, 20000000, 1 }, { "Call", calls, 100000000, 1 }, { "Indirect call", indirect, 100000000, 1 }, { "Atomic, one thread", atomics, 50000000, 1 },
    { "Atomic, contended", contended, 8000000, 1 }, { "Thread-local", locals, 100000000, 1 }, { "4 threads", four, 50000000, 8 }, { "10 threads", ten, 50000000, 8 } };

int main(int count, char **given) {
    enum { MANY = 1 << 21 };
    uint32_t x = 1;
    next = malloc(MANY * sizeof *next);
    for (uint32_t i = 0; i < MANY; i++) next[i] = i;
    // One ring through all of them (Sattolo's shuffle).
    for (uint32_t i = MANY - 1; i; i--) { x = x * 1664525u + 1013904223u; uint32_t j = (uint32_t)((u)x * i >> 32), t = next[i]; next[i] = next[j]; next[j] = t; }
    for (int i = 0; i < 4096; i++) { x = x * 1664525u + 1013904223u; coin[i] = x >> 31; }
    for (unsigned k = 0; k < sizeof all / sizeof *all; k++) {
        if (count > 1 && strcmp(given[1], all[k].name)) continue;
        double best = 1e18; u sum = 0;
        all[k].run(all[k].n / 20);
        memset(lanes, 0, sizeof lanes);
        for (int i = 0; i < 5; i++) { memset(lanes, 0, sizeof lanes); double a = now(); sum = all[k].run(all[k].n); a = now() - a; if (a < best) best = a; }
        printf("%s\t%.5f\t%llx\n", all[k].name, best / (all[k].n * all[k].each), (unsigned long long)sum);
        fflush(stdout);
    }
    return 0;
}
