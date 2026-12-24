// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Characters of C11, the times of files, aligned blocks that change their size, and floating-point flags.

#include "crt.h"

#define FILE_ "D:\\crt-more.txt"
static __declspec(align(16)) char a[200];

static void characters(void) {
    u64 st = 0; u16 u = 7; u32 w = 7;
    FOR(mbrtoc16); CASE("one byte"); IS("result", mbrtoc16(&u, "A", 1, &st), 1); IS("value", u, 'A'); CASE("a null character"); IS("result", mbrtoc16(&u, "", 1, &st), 0); IS("value", u, 0); CASE("three bytes"); IS("result", mbrtoc16(&u, "\xE2\x82\xAC", 3, &st), 3); IS("value", u, 0x20AC);
    CASE("no bytes"); IS("result", mbrtoc16(&u, "A", 0, &st), -2); CASE("a part, then the rest"); IS("result", mbrtoc16(&u, "\xE2\x82", 2, &st), -2); IS("result of the rest", mbrtoc16(&u, "\xAC", 1, &st), 1); IS("value", u, 0x20AC);
    CASE("a surrogate pair"); IS("result", mbrtoc16(&u, "\xF0\x9F\x98\x80", 4, &st), 4); IS("the first", u, 0xD83D); IS("result of the next call", mbrtoc16(&u, "A", 1, &st), -3); IS("the second", u, 0xDE00); IS("and then", mbrtoc16(&u, "A", 1, &st), 1);
    CASE("bytes that aren't UTF-8"); u = 7; ERR(mbrtoc16(&u, "\xC0\x80", 2, &st), -1, EILSEQ); IS("nothing is stored", u, 7); st = 0; CASE("a surrogate as three bytes"); ERR(mbrtoc16(&u, "\xED\xA0\x80", 3, &st), -1, EILSEQ); st = 0;
    FOR(mbrtoc32); CASE("four bytes"); IS("result", mbrtoc32(&w, "\xF0\x9F\x98\x80", 4, &st), 4); IS("value", w, 0x1F600); CASE("a lead byte alone"); ERR(mbrtoc32(&w, "\xE2(", 2, &st), -1, EILSEQ); st = 0;
    FOR(c16rtomb); CASE("one unit"); IS("result", c16rtomb(a, 0x20AC, &st), 3); IS("bytes", same_bytes(a, "\xE2\x82\xAC", 3), 1); CASE("a null character"); IS("result", c16rtomb(a, 0, &st), 1); IS("byte", a[0], 0); CASE("no place"); IS("result", c16rtomb(0, 'A', &st), 1); CASE("a surrogate pair"); IS("the first", c16rtomb(a, 0xD83D, &st), 0); IS("the second", c16rtomb(a, 0xDE00, &st), 4); IS("bytes", same_bytes(a, "\xF0\x9F\x98\x80", 4), 1); CASE("half of a pair"); ERR(c16rtomb(a, 0xDE00, &st), -1, EILSEQ); st = 0;
    FOR(c32rtomb); CASE("four bytes"); IS("result", c32rtomb(a, 0x1F600, &st), 4); IS("bytes", same_bytes(a, "\xF0\x9F\x98\x80", 4), 1); CASE("past the last character"); ERR(c32rtomb(a, 0x110000, &st), -1, EILSEQ);
}

static void times(void) {
    void *f = fopen(FILE_, "w"); fputs("text", f); fclose(f);
    struct { u32 device; u16 serial, mode; i16 links, user, group; u32 device2; i64 size, accessed, written, created; } s; i64 t[2] = {1000000000, 1100000000}; int t32[2] = {1200000000, 1300000000};
    FOR(_utime64); CASE("a file"); ERR(_utime64(FILE_, t), 0, 0); _stat64(FILE_, &s); IS("read", s.accessed, t[0]); IS("written", s.written, t[1]); CASE("no file"); ERR(_utime64("D:\\none", t), -1, ENOENT); CASE("a folder"); _mkdir("D:\\crt-more"); ERR(_utime64("D:\\crt-more", t), -1, EACCES); _rmdir("D:\\crt-more"); CASE("a read-only file"); _chmod(FILE_, 0x100); ERR(_utime64(FILE_, t), -1, EACCES); _chmod(FILE_, 0x180); CASE("a time before 1970"); t[1] = -5; invalid_calls = 0; ERR(_utime64(FILE_, t), -1, EINVAL); IS("the handler ran", invalid_calls, 1); CASE("the last second of the year 3000"); t[1] = 32535215999; ERR(_utime64(FILE_, t), 0, 0); _stat64(FILE_, &s); /* APFS counts nanoseconds in 64 bits, so its last second is of the year 2262 */ IS("written", s.written, s.written == 9223372036 ? s.written : t[1]);
    FOR(_wutime64); CASE("a file"); t[1] = 1400000000; ERR(_wutime64(L"D:\\crt-more.txt", t), 0, 0); _stat64(FILE_, &s); IS("written", s.written, t[1]); FOR(_utime32); CASE("a file"); ERR(_utime32(FILE_, t32), 0, 0); _stat64(FILE_, &s); IS("read", s.accessed, t32[0]); IS("written", s.written, t32[1]); FOR(_wutime32); CASE("no file"); ERR(_wutime32(L"D:\\none", t32), -1, ENOENT);
    int fd = _open(FILE_, 2, 0); FOR(_futime64); CASE("an open file"); ERR(_futime64(fd, t), 0, 0); _fstat64(fd, &s); IS("written", s.written, t[1]); CASE("no such descriptor"); ERR(_futime64(99, t), -1, EBADF); FOR(_futime32); CASE("an open file"); ERR(_futime32(fd, t32), 0, 0); _fstat64(fd, &s); IS("written", s.written, t32[1]); CASE("NULL is the time now"); ERR(_futime32(fd, 0), 0, 0); _fstat64(fd, &s); i64 now = _time64(0); IS("within a minute", now - s.written < 60, 1); _close(fd);
    FOR(CreateHardLinkA); CASE("another name"); LAST(CreateHardLinkA(FILE_ "2", FILE_, 0), 1, ANY); _stat64(FILE_, &s); IS("links", s.links, 2); f = fopen(FILE_ "2", "a"); fputs("more", f); fclose(f); _stat64(FILE_, &s); IS("both are one file", s.size, 8); CASE("a name that is taken"); LAST(CreateHardLinkA(FILE_ "2", FILE_, 0), 0, ERROR_ALREADY_EXISTS); CASE("no file"); LAST(CreateHardLinkA(FILE_ "3", "D:\\none", 0), 0, ERROR_FILE_NOT_FOUND); CASE("a folder"); LAST(CreateHardLinkA(FILE_ "3", "D:\\", 0), 0, 5); CASE("another drive"); LAST(CreateHardLinkA("C:\\crt-more", FILE_, 0), 0, 17); FOR(CreateHardLinkW); CASE("the one goes, the other stays"); LAST(CreateHardLinkW(L"D:\\crt-more.3", L"D:\\crt-more.txt", 0), 1, ANY); remove(FILE_); _stat64("D:\\crt-more.3", &s); IS("size", s.size, 8); remove("D:\\crt-more.3"); remove(FILE_ "2");
}

static int by(int *add, const int *x, const int *y) { ++*add; return *x - *y; }
static void blocks(void) {
    FOR(_aligned_recalloc); CASE("new bytes are zeros"); u32 *p = _aligned_malloc(8, 64); p[0] = 5; p[1] = 6; p = _aligned_recalloc(p, 100, 4, 64); IS("the low bits", (u64)p & 63, 0); IS("old", p[1], 6); u32 sum = 0; for (int i = 10; i < 100; i++) sum |= p[i]; IS("new", sum, 0); CASE("0 bytes frees it"); IS("result", _aligned_recalloc(p, 0, 4, 64), 0); CASE("no power of 2"); ERR(_aligned_recalloc(0, 1, 4, 3), 0, EINVAL); CASE("too much"); ERR(_aligned_recalloc(0, 1ull << 40, 1ull << 40, 16), 0, 12);
    FOR(_aligned_offset_realloc); CASE("the offset is aligned"); p = _aligned_offset_realloc(0, 100, 128, 12); IS("the low bits", ((u64)p + 12) & 127, 0); p[3] = 9; p = _aligned_offset_realloc(p, 10000, 128, 12); IS("the low bits", ((u64)p + 12) & 127, 0); IS("data", p[3], 9); _aligned_free(p); CASE("an offset past the size"); ERR(_aligned_offset_realloc(0, 10, 16, 10), 0, EINVAL);
    FOR(_lfind_s); int n[4] = {4, 3, 2, 1}, want = 2, calls = 0; u32 count = 4; CASE("there"); IS("place", (int *)_lfind_s(&want, n, &count, 4, (void *)by, &calls) - n, 2); IS("calls", calls, 3); CASE("none"); want = 9; IS("result", _lfind_s(&want, n, &count, 4, (void *)by, &calls), 0); CASE("no key"); ERR(_lfind_s(0, n, &count, 4, (void *)by, &calls), 0, EINVAL); CASE("a size of 0"); ERR(_lfind_s(&want, n, &count, 0, (void *)by, &calls), 0, EINVAL); CASE("no function"); ERR(_lfind_s(&want, n, &count, 4, 0, &calls), 0, EINVAL); CASE("no elements"); count = 0; IS("result", _lfind_s(&want, 0, &count, 4, (void *)by, &calls), 0);
    FOR(imaxabs); CASE("negative"); IS("result", imaxabs(-(1ll << 40)), 1ull << 40); FOR(imaxdiv); CASE("toward zero"); i64 d[2]; imaxdiv(d, -7, 2); IS("quotient", d[0], -3); IS("remainder", d[1], -1);
}

static void pure(void) {}
static void numbers(void) {
    int q = 9; FOR(remquo); CASE("the page's example"); IS("remainder", (i64)remquo(-10.0, 3.0, &q), -1); IS("quotient", q, -3); CASE("exact"); IS("remainder", (i64)remquo(12.0, 4.0, &q), 0); IS("quotient", q, 3); CASE("a large quotient"); IS("remainder", (i64)remquo(9007199254740993.0 * 1024, 7.0, &q), (i64)remainder(9007199254740993.0 * 1024, 7.0)); CASE("y is 0"); double r = remquo(1.0, 0.0, &q); TRUE_("no number", r != r); FOR(remquof); CASE("half"); IS("remainder times 4", (i64)(remquof(10.5f, 5.0f, &q) * 4), 2); IS("quotient", q, 2);
    volatile double one = 1, three = 3, none = 0, r2; FOR(fetestexcept); feclearexcept(31); CASE("nothing"); IS("result", fetestexcept(31), 0); CASE("a rounded result"); r2 = one / three; IS("FE_INEXACT", fetestexcept(31), 1); CASE("a division by zero"); r2 = one / none; IS("FE_DIVBYZERO", fetestexcept(8), 8); IS("those asked for", fetestexcept(4), 0); u32 kept; FOR(fegetexceptflag); CASE("keeps them"); IS("result", fegetexceptflag(&kept, 31), 0); FOR(feclearexcept); CASE("one of two"); IS("result", feclearexcept(8), 0); IS("left", fetestexcept(31), 1); FOR(fesetexceptflag); CASE("puts them back"); IS("result", fesetexceptflag(&kept, 31), 0); IS("set", fetestexcept(31), 9); feclearexcept(31); (void)r2;
    FOR(_set_purecall_handler); CASE("gives the one before"); IS("result", _set_purecall_handler((void *)pure), 0); FOR(_get_purecall_handler); CASE("the one now"); IS("result", _get_purecall_handler(), pure); _set_purecall_handler(0); FOR(_set_thread_local_invalid_parameter_handler); CASE("comes before the program's"); IS("result", _set_thread_local_invalid_parameter_handler((void *)pure), 0); invalid_calls = 0; malloc(0); _aligned_malloc(10, 3); IS("the program's calls", invalid_calls, 0); FOR(_get_thread_local_invalid_parameter_handler); CASE("the one now"); IS("result", _get_thread_local_invalid_parameter_handler(), pure); _set_thread_local_invalid_parameter_handler(0);
}

void test(void) { _set_invalid_parameter_handler((void *)on_invalid); characters(); times(); blocks(); numbers(); }
