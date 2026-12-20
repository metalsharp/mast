// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

#include "test.h"

const char *test_export = "", *test_page = "", *test_case = "";
static char buffer[4096];
static u32 used;

static void flush(void) { u32 n; WriteFile(GetStdHandle(-11), buffer, used, &n, 0); used = 0; }
static void put(char c) { if (used == sizeof buffer) flush(); buffer[used++] = c; }
static void text(const char *s) { while (*s) put(*s++); }
static void number(u64 v) { char d[17]; int i = 16; d[16] = 0; do d[--i] = "0123456789ABCDEF"[v & 15]; while (v >>= 4); text("0x"); text(d + i); }
static void decimal(int v) { if (v >= 10) decimal(v / 10); put('0' + v % 10); }
static void quoted(const void *s, int unit) {
    if (!s) { text("NULL"); return; }
    put('"');
    for (u64 i = 0;; i++) {
        u32 c = unit == 1 ? ((const u8 *)s)[i] : ((const u16 *)s)[i];
        if (!c) break;
        if (c >= 32 && c < 127 && c != '"' && c != '\\') put(c); else { put('\\'); number(c); put(';'); }
    }
    put('"');
}
static void head(int line, const char *field) {
    text(test_export); put('\t'); text(test_page); put('\t'); text(test_case); put('\t'); decimal(line); put('\t'); text(field); put('\t');
}
void report_number(int line, const char *field, u64 got, u64 wanted) {
    u32 e = GetLastError();
    head(line, field); number(got); put('\t'); number(wanted); put('\n');
    SetLastError(e);
}
void report_text(int line, const char *field, const void *got, const void *wanted, int unit) {
    u32 e = GetLastError();
    head(line, field); quoted(got, unit); put('\t'); quoted(wanted, unit); put('\n');
    SetLastError(e);
}
int same_bytes(const void *a, const void *b, u64 n) { const u8 *x = a, *y = b; while (n--) if (*x++ != *y++) return 0; return 1; }
u64 text_length(const char *s) { u64 n = 0; while (s[n]) n++; return n; }

// The program's entry point. A test that ends early lacks the last line, which the runner sees.
void start(void) {
    test();
    text("end\n");
    flush();
    ExitProcess(0);
}
