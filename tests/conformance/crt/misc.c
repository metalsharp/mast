// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Memory, sorting, time, jumps, signals, and what runs at the end.

#include "crt.h"

static char a[200];
static int up(const int *x, const int *y) { return *x < *y ? -1 : *x > *y; }
static int up_s(int *calls, const int *x, const int *y) { ++*calls; return up(x, y); }

static void memory(void) {
    FOR(malloc); CASE("0 bytes"); void *p = malloc(0); TRUE_("result", p); free(p); CASE("aligned"); p = malloc(100); IS("to 16", (u64)p & 15, 0); FOR(_msize); CASE("a block"); IS("result", _msize(p), 100); FOR(realloc); CASE("larger keeps the data"); *(u32 *)p = 0x1234; p = realloc(p, 100000); IS("data", *(u32 *)p, 0x1234); CASE("0 bytes frees it"); IS("result", realloc(p, 0), 0); CASE("too much"); ERR(malloc((u64)-1), 0, 12); FOR(calloc); CASE("zeros"); u32 *q = calloc(10, 4); u32 sum = 0; for (int i = 0; i < 10; i++) sum |= q[i]; IS("data", sum, 0); free(q); CASE("a product that is too large"); ERR(calloc(1ull << 40, 1ull << 40), 0, 12); FOR(_recalloc); CASE("new bytes are zeros"); p = malloc(4); *(u32 *)p = -1; q = _recalloc(p, 4, 4); IS("old", q[0], 0xFFFFFFFF); IS("new", q[3], 0); free(q); FOR(_aligned_malloc); CASE("to 256"); p = _aligned_malloc(10, 256); IS("the low bits", (u64)p & 255, 0); _aligned_free(p); CASE("no power of 2"); ERR(_aligned_malloc(10, 3), 0, EINVAL);
}

static void sorting(void) {
    int n[200]; u32 seed = 7; for (int i = 0; i < 200; i++) { seed = seed * 1103515245 + 12345; n[i] = seed >> 16 & 255; }
    FOR(qsort); CASE("200 numbers"); qsort(n, 200, 4, (void *)up); int bad = 0; for (int i = 1; i < 200; i++) bad += n[i - 1] > n[i]; IS("out of order", bad, 0); FOR(bsearch); CASE("there"); int *at = bsearch(&n[50], n, 200, 4, (void *)up); IS("value", at && *at == n[50], 1); CASE("none"); int none = 999; IS("result", bsearch(&none, n, 200, 4, (void *)up), 0); FOR(qsort_s); CASE("with a context"); int calls = 0; int three[3] = {3, 1, 2}; qsort_s(three, 3, 4, (void *)up_s, &calls); IS("sorted", three[0] * 100 + three[1] * 10 + three[2], 123); TRUE_("calls", calls); FOR(_lfind); CASE("there"); u32 count = 3; int want = 2; IS("place", (int *)_lfind(&want, three, &count, 4, (void *)up) - three, 1);
    FOR(rand); CASE("srand(1) is as at the start"); int r = rand(); srand(1); IS("the same", rand(), r); IS("from 0 to RAND_MAX", (u32)rand() <= 0x7FFF, 1); FOR(rand_s); CASE("a number"); u32 x; IS("result", rand_s(&x), 0); CASE("NULL"); IS("result", rand_s(0), EINVAL);
    FOR(div); CASE("toward zero"); union { u64 u; struct { int quot, rem; } r; } d = {div(-7, 2)}; IS("quotient", (i64)d.r.quot, -3); IS("remainder", (i64)d.r.rem, -1); FOR(abs); CASE("negative"); IS("result", abs(-5), 5); FOR(_rotl); CASE("by 4"); IS("result", _rotl(0x80000001, 4), 0x18); FOR(_rotr64); CASE("by 1"); IS("result", _rotr64(1, 1), 0x8000000000000000); FOR(_byteswap_ulong); CASE("four bytes"); IS("result", _byteswap_ulong(0x11223344), 0x44332211);
}

static void times(void) {
    i64 t = 951782400 + 3723, u; tm m; FOR(_gmtime64); CASE("29 February 2000, 01:02:03"); tm *g = _gmtime64(&t); IS("year", g->year, 100); IS("month", g->mon, 1); IS("day", g->mday, 29); IS("hour", g->hour, 1); IS("minute", g->min, 2); IS("second", g->sec, 3); IS("Tuesday", g->wday, 2); IS("day of the year", g->yday, 59); m = *g; FOR(_gmtime64_s); CASE("negative"); t = -1; IS("result", _gmtime64_s(&m, &t), EINVAL); m = (tm){3, 2, 1, 29, 1, 100}; FOR(_mkgmtime64); CASE("and back"); IS("result", _mkgmtime64(&m), 951786123); CASE("values out of range"); m = (tm){0, 0, 0, 32, 12, 99}; IS("result", _mkgmtime64(&m), 949363200); IS("made right: month", m.mon, 1); IS("day", m.mday, 1); FOR(_mktime64); CASE("undoes _localtime64"); t = 1000000000; m = *(tm *)_localtime64(&t); u = _mktime64(&m); IS("result", u, t);
    m = (tm){3, 2, 1, 29, 1, 100, 2, 59}; FOR(asctime); CASE("a time"); TEXT("text", asctime(&m), "Tue Feb 29 01:02:03 2000\n"); FOR(asctime_s); CASE("too small"); IS("result", asctime_s(a, 25, &m), EINVAL); FOR(strftime); static const struct { const char *format, *text; } rows[] = {{"%Y-%m-%d %H:%M:%S", "2000-02-29 01:02:03"}, {"%a %A %b %B", "Tue Tuesday Feb February"}, {"%I %p %y %j", "01 AM 00 060"}, {"%U %W %w %%", "09 09 2 %"}, {"%c", "Tue Feb 29 01:02:03 2000"}, {"%x %X", "02/29/00 01:02:03"}, {"%#d %#H %#j", "29 1 60"}, {"%D %F %T %R", "02/29/00 2000-02-29 01:02:03 01:02"}, {"%e %C %h %u", "29 20 Feb 2"}, {"%G %g %V", "2000 00 09"}}; for (u64 i = 0; i < COUNT(rows); i++) { test_case = rows[i].format; IS("result", strftime(a, 200, rows[i].format, &m), text_length(rows[i].text)); TEXT("text", a, rows[i].text); } CASE("too small"); errno = 0; IS("result", strftime(a, 3, "%Y", &m), 0); IS("errno", errno, ERANGE); FOR(_difftime64); CASE("two times"); IS("result", (i64)_difftime64(10, 4), 6); FOR(_time64); CASE("in both ways"); t = _time64(&u); IS("the same", t, u); TRUE_("after 2024", t > 1704067200); FOR(clock); CASE("goes on"); TRUE_("not negative", (int)clock() >= 0);
}

static __declspec(align(16)) u8 place[256];
static int count;
static int good(void) { count++; return 0; }
static int bad(void) { count++; return 24; }
static __declspec(noinline) void jump(void) { __try { longjmp(place, 7); } __finally { count++; } }
static void on_signal(int n) { count = 10 * n; }
static void flow(void) {
    FOR(longjmp); SEE("cpp/c-runtime-library/reference/longjmp"); CASE("over a finally block"); count = 0; volatile int round = 0; int v = __intrinsic_setjmpex(place, __builtin_frame_address(0)); if (round++ == 0) jump(); IS("value", v, 7); IS("the block ran", count, 1); CASE("0 becomes 1"); round = 0; v = __intrinsic_setjmp(place, 0); if (round++ == 0) longjmp(place, 0); IS("value", v, 1);
    FOR(signal); CASE("the handler before"); IS("SIG_DFL", signal(15, (void *)on_signal), 0); FOR(raise); CASE("a handler"); IS("result", raise(15), 0); IS("it ran", count, 150); IS("and is taken away", signal(15, (void *)0), 0); FOR(signal); CASE("no such signal"); ERR(signal(99, 0), -1, EINVAL); FOR(raise); CASE("SIG_IGN"); signal(15, (void *)1); IS("result", raise(15), 0); signal(15, 0);
    FOR(getenv); CASE("after _putenv"); _putenv("MAST_X=12"); TEXT("text", getenv("mast_x"), "12"); FOR(_putenv_s); CASE("an empty value takes it away"); _putenv_s("MAST_X", ""); IS("getenv", getenv("MAST_X"), 0); FOR(getenv_s); CASE("too small"); u64 n = 0; _putenv("MAST_X=12345"); IS("result", getenv_s(&n, a, 3, "MAST_X"), ERANGE); IS("size", n, 6); FOR(_dupenv_s); CASE("a copy"); char *copy; IS("result", _dupenv_s(&copy, &n, "MAST_X"), 0); TEXT("text", copy, "12345"); IS("size", n, 6); free(copy);
    FOR(_set_new_mode); CASE("gives the mode before"); IS("result", _set_new_mode(1), 0); IS("result", _set_new_mode(0), 1); FOR(_controlfp_s); CASE("the state at the start"); u32 word; IS("result", _controlfp_s(&word, 0, 0), 0); IS("word", word & 0x8031F, 0x8001F); FOR(_initterm_e); CASE("stops at an error"); static int (*const list[])(void) = {0, good, bad, good}; count = 0; IS("result", _initterm_e((void *)list, (void *)(list + 4)), 24); IS("calls", count, 2);
}

void test(void) { _set_invalid_parameter_handler((void *)on_invalid); memory(); sorting(); times(); flow(); }
