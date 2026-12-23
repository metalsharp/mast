// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/narrow/crt.c: the C runtime as 32-bit and 64-bit programs see it: tables of pointers, structures, whole numbers of 64
// bits, times, real results and streams. tests/narrow/crt.sh builds it for each runtime, and it always prints crt.txt.
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <float.h>
#include <io.h>
#include <limits.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <process.h>
#include <search.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/timeb.h>
#include <sys/types.h>
#include <sys/utime.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>
#include <windows.h>

#if __MSVCRT_VERSION__ >= 0x800 || defined(_UCRT)
#define SECURE 1
#endif
static int part;
static void check(int good, const char *what, int line) { if (!good) printf("FAIL line %d: %s\n", line, what); }
#define CHECK(c) check((c) != 0, #c, __LINE__)
static void done(const char *name) { printf("%d %s\n", ++part, name); }

static int constructed;
__attribute__((constructor)) static void construct(void) { constructed = 41; }
static void first(void) { printf("end 2\n"); }
static int second(void) { printf("end 1\n"); return 0; }

static void start(int argc, char **argv) {
    CHECK(constructed == 41);
    CHECK(argc == 4 && argv[4] == 0);
    printf("[%s] [%s] [%s]\n", argv[1], argv[2], argv[3]);
    CHECK(__argc == argc && strcmp(__argv[2], argv[2]) == 0);
    CHECK(strstr(argv[0], "crt") != 0);
    CHECK(_putenv("MAST_ONE=first") == 0 && strcmp(getenv("MAST_ONE"), "first") == 0);
    CHECK(wcscmp(_wgetenv(L"MAST_ONE"), L"first") == 0);
    int found = 0, n = 0;
    for (char **e = _environ; *e; e++, n++) found += strcmp(*e, "MAST_ONE=first") == 0;
    CHECK(found == 1 && n > 3);
    CHECK(_putenv("MAST_ONE=") == 0 && getenv("MAST_ONE") == 0);
    CHECK(_putenv("MAST_ONE=again") == 0 && strcmp(getenv("MAST_ONE"), "again") == 0);
    atexit(first);
    _onexit(second);
    done("start");
}

static void memory(void) {
    for (int i = 1; i < 200; i += 13) { char *p = malloc(i); CHECK(p && ((uintptr_t)p & 7) == 0 && _msize(p) >= (size_t)i); memset(p, i, i); free(p); }
    volatile size_t most = (size_t)-32, half = (size_t)-1 / 2;
    CHECK(malloc(most) == 0 && errno == ENOMEM);
    CHECK(calloc(half, 4) == 0);
    char *p = calloc(100, 3);
    int zero = 1;
    for (int i = 0; i < 300; i++) zero &= p[i] == 0;
    CHECK(zero);
    strcpy(p, "kept");
    p = realloc(p, 100000);
    CHECK(strcmp(p, "kept") == 0);
    CHECK(realloc(p, most) == 0);
    free(p);
    char *a = _aligned_malloc(100, 64);
    CHECK(((uintptr_t)a & 63) == 0);
    strcpy(a, "aligned");
    a = _aligned_realloc(a, 5000, 256);
    CHECK(((uintptr_t)a & 255) == 0 && strcmp(a, "aligned") == 0);
    _aligned_free(a);
    done("memory");
}

static void numbers(void) {
    char b[100], *end;
    wchar_t w[100], *wend;
    CHECK(_strtoi64("-1234567890123456789x", &end, 10) == -1234567890123456789ll && *end == 'x');
    CHECK(_strtoui64("0xfedcba9876543210", &end, 0) == 0xfedcba9876543210ull && *end == 0);
    CHECK(_wcstoi64(L"7fffffffffffffff ", &wend, 16) == INT64_MAX && *wend == ' ');
    CHECK(_strtoi64("99999999999999999999", 0, 10) == INT64_MAX && errno == ERANGE);
    CHECK(strtol("  -42abc", &end, 10) == -42 && strcmp(end, "abc") == 0);
    CHECK(strtol("99999999999", 0, 10) == LONG_MAX && strtoul("4294967295", 0, 10) == 0xFFFFFFFF);
    CHECK(strtod("  3.25e2z", &end) == 325.0 && *end == 'z');
    CHECK(wcstod(L"-0.5,", &wend) == -0.5 && *wend == ',');
    CHECK(_atoi64("-5000000000") == -5000000000ll && _wtoi64(L"5000000000") == 5000000000ll && atof("2.5") == 2.5);
    CHECK(strcmp(_i64toa(-9000000000ll, b, 10), "-9000000000") == 0 && strcmp(_ui64toa(0xABCDEF0123456789ull, b, 16), "abcdef0123456789") == 0);
    CHECK(wcscmp(_i64tow(123456789012ll, w, 10), L"123456789012") == 0 && strcmp(_itoa(-7, b, 2), "11111111111111111111111111111001") == 0);
    volatile int seven = -7, two = 2;
    div_t d = div(seven, two);
    ldiv_t l = ldiv(100, seven);
    CHECK(d.quot == -3 && d.rem == -1 && l.quot == -14 && l.rem == 2);
    CHECK(abs(-3) == 3 && labs(-4) == 4);
    done("numbers");
}

static int list(char *to, size_t room, const char *f, ...) { va_list v; va_start(v, f); int n = _vsnprintf(to, room, f, v); va_end(v); return n; }
// Each kind of function with a va_list, which leads to 4 bytes for an int, 8 for a double and what a size has. SAME is what they make.
#define FORMAT "%d|%I64d|%s|%Iu|%.2f|%c|%d"
#define SAME "1|5000000000|text|4000000000|2.50|z|-9"
#define WIDER(x) L"" x
static int lists(int which, void *to, size_t room, ...) {
    int n = -2;
    va_list v;
    va_start(v, room);
    switch (which) {
    case 0: n = vsprintf(to, FORMAT, v); break;
    case 1: n = _vsnprintf(to, room, FORMAT, v); break;
    case 2: n = _vsnwprintf(to, room, WIDER(FORMAT), v); break;
    case 3: n = _vscprintf(FORMAT, v); break;
    case 4: n = _vscwprintf(WIDER(FORMAT), v); break;
    case 5: n = vfprintf(to, FORMAT, v); break;
    case 6: n = vfwprintf(to, WIDER(FORMAT), v); break;
#ifdef SECURE
    case 7: n = vsprintf_s(to, room, FORMAT, v); break;
    case 8: n = vswprintf_s(to, room, WIDER(FORMAT), v); break;
    case 9: n = _vsnprintf_s(to, room, _TRUNCATE, FORMAT, v); break;
    case 10: n = vfprintf_s(to, FORMAT, v); break;
    case 11: n = vfwprintf_s(to, WIDER(FORMAT), v); break;
#endif
    }
    va_end(v);
    return n;
}
#define LISTS(which, to, room) lists(which, to, room, 1, 5000000000ll, "text", (size_t)4000000000u, 2.5, 'z', -9)
#define WLISTS(which, to, room) lists(which, to, room, 1, 5000000000ll, L"text", (size_t)4000000000u, 2.5, 'z', -9)
static void variadic(void) {
    char b[100];
    wchar_t w[100];
    int size = sizeof SAME - 1;
    CHECK(LISTS(0, b, 100) == size && !strcmp(b, SAME));
    memset(b, 0, 100);
    CHECK(LISTS(1, b, 100) == size && !strcmp(b, SAME));
    CHECK(WLISTS(2, w, 100) == size && !wcscmp(w, WIDER(SAME)));
    CHECK(LISTS(3, 0, 0) == size && WLISTS(4, 0, 0) == size);
    // Whatever isn't _O_BINARY is text, 0 too.
    _fmode = 0;
    FILE *f = fopen("lists.tmp", "w");
    CHECK(fputs("a\n", f) >= 0 && fclose(f) == 0 && (f = fopen("lists.tmp", "rb")) && fread(b, 1, 9, f) == 3 && !memcmp(b, "a\r\n", 3) && fclose(f) == 0);
    f = fopen("lists.tmp", "w+");
    CHECK(LISTS(5, f, 0) == size && WLISTS(6, f, 0) == size);
    rewind(f);
    CHECK(fread(b, 1, size, f) == (size_t)size && !memcmp(b, SAME, size) && fread(b, 1, size, f) == (size_t)size && !memcmp(b, SAME, size));
    CHECK(fclose(f) == 0 && remove("lists.tmp") == 0);
    // Wide text in a binary stream stays 16-bit units, and no line's end is changed.
    f = fopen("lists.tmp", "w+b");
    CHECK(fputws(L"a\n\x20ac", f) >= 0 && ftell(f) == 6);
    rewind(f);
    CHECK(fgetwc(f) == L'a' && fgetwc(f) == L'\n' && fgetwc(f) == 0x20ac && fgetwc(f) == WEOF);
    CHECK(fclose(f) == 0 && remove("lists.tmp") == 0);
#ifdef SECURE
    CHECK(LISTS(7, b, 100) == size && !strcmp(b, SAME) && WLISTS(8, w, 100) == size && !wcscmp(w, WIDER(SAME)));
    CHECK(LISTS(9, b, 9) == -1 && !memcmp(b, SAME, 8) && !b[8]);
    f = fopen("lists.tmp", "w+");
    CHECK(LISTS(10, f, 0) == size && WLISTS(11, f, 0) == size && ftell(f) == 2 * size);
    CHECK(fclose(f) == 0 && remove("lists.tmp") == 0);
#endif
}
static void printing(void) {
    char b[200], c[40];
    variadic();
    CHECK(sprintf(b, "%p", (void *)0x1234) == 2 * (int)sizeof(void *));
    printf("%d %u %5d|%-5d|%05d %x %X %#o %c %% %s %.2s %ls\n", -1, 4000000000u, 42, 42, 42, 48879, 48879, 8, 'c', "text", "cut", L"wide");
    printf("%I64d %I64u %I64x %I32d %ld %hd\n", -1234567890123ll, 18446744073709551615ull, 0x123456789abcdefll, 32, 64l, -2);
    printf("%.3f %10.2f|%-10.1f|%+g %g %.0f %*d %.*f\n", 3.14159, -2.5, 1.5, 0.5, 100000.0, 7.0, 6, 11, 2, 9.876);
    printf("%d %f %d %I64d %d %s\n", 1, 2.0, 3, 4ll, 5, "mixed");
    CHECK(list(b, 200, "%s-%d-%I64d-%g", "a", 1, 5000000000ll, 0.25) == 19 && strcmp(b, "a-1-5000000000-0.25") == 0);
    CHECK(list(b, 4, "%s", "too long") == -1 && memcmp(b, "too ", 4) == 0);
    int i, n = 0; short h; long long q; float f; double g; unsigned x;
    CHECK(sscanf("12 -3 9876543210 1.5 2.25 ff word [abc]", "%d %hd %I64d %f %lf %x %39s [%[a-c]]%n", &i, &h, &q, &f, &g, &x, b, c, &n) == 8);
    CHECK(i == 12 && h == -3 && q == 9876543210ll && f == 1.5f && g == 2.25 && x == 255 && strcmp(b, "word") == 0 && strcmp(c, "abc") == 0 && n == 39);
    void *p = 0;
    CHECK(sscanf("0000BEEF", "%p", &p) == 1 && p == (void *)0xBEEF);
    done("printing");
}

static int by_value(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int by_text(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static void text(void) {
    int v[50];
    for (int i = 0; i < 50; i++) v[i] = i * 37 % 50 - 20;
    qsort(v, 50, sizeof *v, by_value);
    int good = 1;
    for (int i = 0; i < 50; i++) good &= v[i] == i - 20;
    CHECK(good);
    int key = 11;
    CHECK(bsearch(&key, v, 50, sizeof *v, by_value) == v + 31);
    unsigned count = 50;
    CHECK(_lfind(&key, v, &count, sizeof *v, by_value) == v + 31);
    const char *s[] = {"pear", "apple", "fig", "cherry"};
    qsort(s, 4, sizeof *s, by_text);
    CHECK(!strcmp(s[0], "apple") && !strcmp(s[3], "pear"));
    char b[64] = "one,two;;three";
    CHECK(!strcmp(strtok(b, ",;"), "one") && !strcmp(strtok(0, ",;"), "two") && !strcmp(strtok(0, ",;"), "three") && !strtok(0, ",;"));
    CHECK(_stricmp("HeLLo", "hEllO") == 0 && _strnicmp("ABCd", "abcE", 3) == 0 && _wcsicmp(L"Ab", L"aB") == 0);
    char *copy = _strdup("copied");
    CHECK(!strcmp(_strupr(copy), "COPIED") && !strcmp(_strrev(copy), "DEIPOC"));
    free(copy);
    wchar_t w[20];
    CHECK(mbstowcs(w, "wide", 20) == 4 && !wcscmp(w, L"wide") && wcstombs(b, L"narrow", 64) == 6 && !strcmp(b, "narrow"));
    CHECK(isalpha('q') && !isalpha('1') && isspace('\t') && toupper('x') == 'X' && iswdigit(L'7') && isxdigit('F'));
    CHECK(strspn("aabbc", "ab") == 4 && strcspn("hello", "l") == 2 && strpbrk("hello", "xl")[2] == 'o');
    char drive[_MAX_DRIVE], folder[_MAX_DIR], name[_MAX_FNAME], ext[_MAX_EXT], path[_MAX_PATH];
    _splitpath("C:\\a\\b\\name.ext", drive, folder, name, ext);
    CHECK(!strcmp(drive, "C:") && !strcmp(folder, "\\a\\b\\") && !strcmp(name, "name") && !strcmp(ext, ".ext"));
    _makepath(path, "D", "x", "y", "z");
    CHECK(!strcmp(path, "D:x\\y.z"));
    CHECK(!strcmp(strerror(ENOENT), "No such file or directory") && !strcmp(_sys_errlist[ENOENT], strerror(ENOENT)) && _sys_nerr >= 43);
    done("text");
}

#ifdef SECURE
static int by_context(void *context, const void *a, const void *b) { return *(int *)context * by_value(a, b); }
static int complaints;
static void complain(const wchar_t *a, const wchar_t *b, const wchar_t *c, unsigned d, uintptr_t e) { (void)a; (void)b; (void)c; (void)d; (void)e; complaints++; }
#endif
static void secure(void) {
#ifdef SECURE
    char b[8], c[40], *context = 0;
    wchar_t w[8], *next = 0;
    size_t n = 99;
    _set_invalid_parameter_handler(complain);
    CHECK(strcpy_s(b, 8, "seven77") == 0 && strcpy_s(b, 8, "eight888") == ERANGE && b[0] == 0 && complaints == 1);
    CHECK(strncpy_s(b, 8, "much too long", _TRUNCATE) == STRUNCATE && !strcmp(b, "much to"));
    CHECK(strncat_s(b, 8, "xyz", _TRUNCATE) == STRUNCATE);
    CHECK(wcsncpy_s(w, 8, L"much too long", _TRUNCATE) == STRUNCATE && !wcscmp(w, L"much to"));
    CHECK(_snprintf_s(b, 8, _TRUNCATE, "%d-%s", 12345, "abcdef") == -1 && !strcmp(b, "12345-a"));
    CHECK(sprintf_s(c, 40, "%d %s", 7, "x") == 3);
    CHECK(mbstowcs_s(&n, w, 8, "abcdefghij", _TRUNCATE) == STRUNCATE && n == 8 && !wcscmp(w, L"abcdefg"));
    CHECK(wcstombs_s(&n, c, 40, L"back", _TRUNCATE) == 0 && n == 5 && !strcmp(c, "back"));
    strcpy(c, "a b c");
    CHECK(!strcmp(strtok_s(c, " ", &context), "a") && !strcmp(strtok_s(0, " ", &context), "b") && !strcmp(context, "c"));
    wchar_t t[] = L"p/q";
    CHECK(!wcscmp(wcstok_s(t, L"/", &next), L"p") && !wcscmp(next, L"q"));
    CHECK(_i64toa_s(-9000000000ll, c, 40, 10) == 0 && !strcmp(c, "-9000000000"));
    CHECK(_putenv_s("MAST_TWO", "2nd") == 0 && getenv_s(&n, c, 40, "MAST_TWO") == 0 && n == 4 && !strcmp(c, "2nd"));
    char *copy = 0;
    CHECK(_dupenv_s(&copy, &n, "MAST_TWO") == 0 && n == 4 && !strcmp(copy, "2nd"));
    free(copy);
    FILE *f = 0;
    CHECK(fopen_s(&f, "secure.txt", "w") == 0 && f && fclose(f) == 0 && remove("secure.txt") == 0);
    CHECK(fopen_s(&f, "none.txt", "r") == ENOENT && f == 0);
    // Streams: places for a FILE * and nothing after them, and sizes whose product no size_t has.
    FILE *two[2] = {0, (FILE *)1}, *old;
    CHECK(fopen_s(&two[0], "secure.txt", "w+b") == 0 && two[0] && two[1] == (FILE *)1 && setvbuf(two[0], 0, _IOFBF, 512) == 0);
    CHECK(fwrite("0123456789", 2, 5, two[0]) == 5 && fseek(two[0], 2, SEEK_SET) == 0);
    CHECK(fread_s(b, 8, 3, 2, two[0]) == 2 && !memcmp(b, "234567", 6));
    volatile size_t half = (size_t)-1 / 2 + 1;
    complaints = 0;
    CHECK(fread(b, half, 2, two[0]) == 0 && complaints == 1 && errno == EINVAL && !feof(two[0]));
    CHECK(fwrite(b, half, 2, two[0]) == 0 && complaints == 2 && getc(two[0]) == '8');
    old = two[0];
    two[0] = 0;
    CHECK(freopen_s(&two[0], "secure.txt", "rb", old) == 0 && two[0] == old && two[1] == (FILE *)1 && getc(old) == '0' && fclose(old) == 0);
    CHECK(remove("secure.txt") == 0);
    int v[] = {3, 1, 2}, less = -1;
    qsort_s(v, 3, sizeof *v, by_context, &less);
    CHECK(v[0] == 3 && v[1] == 2 && v[2] == 1);
    unsigned word = 0;
    CHECK(_controlfp_s(&word, 0, 0) == 0 && (word & _MCW_RC) == _RC_NEAR);
    _set_invalid_parameter_handler(0);
#endif
    done("secure");
}

static jmp_buf back;
static int signals;
static volatile int depth;
static __attribute__((noinline)) void deep(void) { if (--depth == 0) longjmp(back, 77); deep(); depth++; }
static void on_signal(int n) { signals = n; }
static void jumps(void) {
    volatile int kept = 5;
    int r = setjmp(back);
    if (r == 0) { kept = 6; depth = 20; deep(); }
    CHECK(r == 77 && kept == 6);
#ifdef __i386__
    // What Visual C++ 2015's compiler may call for setjmp.
    int (*set)(jmp_buf) __attribute__((returns_twice)) = (void *)GetProcAddress(LoadLibraryA("vcruntime140.dll"), "__intrinsic_setjmp");
    CHECK(set != 0);
    if (set) {
        kept = 7;
        r = set(back);
        if (r == 0) { kept = 8; depth = 20; deep(); }
        CHECK(r == 77 && kept == 8);
    }
#endif
    CHECK(signal(SIGTERM, on_signal) == SIG_DFL && raise(SIGTERM) == 0 && signals == SIGTERM);
    done("jumps");
}

static void files(void) {
    FILE *f = fopen("crt.tmp", "w+b");
    CHECK(f != 0);
    for (int i = 0; i < 1000; i++) putc(i & 0xFF, f);
    CHECK(ftell(f) == 1000 && fseek(f, 10, SEEK_SET) == 0 && getc(f) == 10 && ungetc('u', f) == 'u' && getc(f) == 'u' && getc(f) == 11);
    fpos_t place;
    CHECK(fgetpos(f, &place) == 0);
    unsigned char b[2000];
    CHECK(fread(b, 1, 2000, f) == 988 && feof(f) && !ferror(f) && getc(f) == EOF && b[0] == 12);
    clearerr(f);
    CHECK(!feof(f) && fsetpos(f, &place) == 0 && getc(f) == 12);
    CHECK(_filelengthi64(_fileno(f)) == 1000);
    CHECK(fclose(f) == 0);
    int fd = _open("crt.tmp", _O_RDWR | _O_BINARY);
    CHECK(fd >= 3 && _lseeki64(fd, -4, SEEK_END) == 996 && _telli64(fd) == 996 && _read(fd, b, 10) == 4 && b[3] == (999 & 0xFF));
    CHECK(_lseeki64(fd, 5000000000ll, SEEK_SET) == 5000000000ll && _telli64(fd) == 5000000000ll);
    CHECK(_chsize(fd, 500) == 0 && _filelength(fd) == 500);
    struct _stat s;
    struct _stati64 big;
    CHECK(_fstat(fd, &s) == 0 && s.st_size == 500 && (s.st_mode & _S_IFREG));
    CHECK(_get_osfhandle(fd) != -1 && GetFileType((HANDLE)_get_osfhandle(fd)) == FILE_TYPE_DISK);
    FILE *g = _fdopen(fd, "rb");
    CHECK(g && getc(g) == EOF && feof(g) && fclose(g) == 0);
    CHECK(_stat("crt.tmp", &s) == 0 && s.st_size == 500 && s.st_mtime > 1600000000);
    CHECK(_stati64("crt.tmp", &big) == 0 && big.st_size == 500 && big.st_mtime == s.st_mtime);
    CHECK(_stat("none.tmp", &s) == -1 && errno == ENOENT);
    struct _utimbuf when = {1000000000, 1000000000};
    CHECK(_utime("crt.tmp", &when) == 0 && _stat("crt.tmp", &s) == 0 && s.st_mtime == 1000000000);
    struct _finddata_t one;
    intptr_t h = _findfirst("crt.t*", &one);
    CHECK(h != -1 && !strcmp(one.name, "crt.tmp") && one.size == 500 && one.time_write == 1000000000);
    CHECK(_findnext(h, &one) == -1 && _findclose(h) == 0);
    struct _wfinddata_t wide;
    h = _wfindfirst(L"crt.t*", &wide);
    CHECK(h != -1 && !wcscmp(wide.name, L"crt.tmp") && wide.size == 500 && _findclose(h) == 0);
    f = fopen("crt.tmp", "w");
    fprintf(f, "line %d\nnext %s\n", 1, "two");
    fputs("last", f);
    fclose(f);
    char line[50];
    f = fopen("crt.tmp", "rt");
    CHECK(fgets(line, 50, f) && !strcmp(line, "line 1\n") && fscanf(f, "%s %s", line, line + 20) == 2 && !strcmp(line + 20, "two"));
    CHECK(getc(f) == '\n' && fgets(line, 50, f) && !strcmp(line, "last") && feof(f) && !fgets(line, 50, f));
    fclose(f);
    _fmode = _O_BINARY;
    f = fopen("crt.tmp", "w");
    putc('\n', f);
    fclose(f);
    CHECK(_stat("crt.tmp", &s) == 0 && s.st_size == 1);
    _fmode = _O_TEXT;
    CHECK(remove("crt.tmp") == 0 && _access("crt.tmp", 0) == -1);
    CHECK(_fileno(stdin) == 0 && _fileno(stderr) == 2);
    done("files");
}

// Before Visual C++ 2015 getc, putc, feof and their like were macros that read the FILE themselves. Mast fills it for
// 32-bit programs alone.
static void macros(void) {
#if !defined _UCRT && !defined _WIN64
    __declspec(dllimport) int __cdecl _filbuf(FILE *);
    __declspec(dllimport) int __cdecl _flsbuf(int, FILE *);
#define GETC(f) (--(f)->_cnt >= 0 ? 0xFF & *(f)->_ptr++ : _filbuf(f))
#define PUTC(c, f) (--(f)->_cnt >= 0 ? 0xFF & (*(f)->_ptr++ = (char)(c)) : _flsbuf((c), (f)))
    FILE *f = fopen("macro.tmp", "wb");
    CHECK(f->_file == _fileno(f) && f->_file > 2 && !(f->_flag & 0x30));
    for (int i = 0; i < 10000; i++) PUTC(i * 7, f);
    fputs("mixed", f);
    PUTC('!', f);
    CHECK(fclose(f) == 0);
    f = fopen("macro.tmp", "rb");
    int good = 1, n = 0, c;
    for (int i = 0; i < 10000; i++) good &= GETC(f) == ((i * 7) & 0xFF);
    char b[10] = "";
    CHECK(good && fread(b, 1, 3, f) == 3 && !strcmp(b, "mix") && GETC(f) == 'e' && getc(f) == 'd' && GETC(f) == '!');
    CHECK(!(f->_flag & 0x10) && GETC(f) == EOF && (f->_flag & 0x10) && !(f->_flag & 0x20) && feof(f));
    rewind(f);
    CHECK(!(f->_flag & 0x10));
    while ((c = GETC(f)) != EOF) n++;
    CHECK(n == 10006 && fclose(f) == 0 && remove("macro.tmp") == 0);
    CHECK(stdout == __iob_func() + 1 && stdin->_file == 0 && stdout->_file == 1 && stderr->_file == 2);
    PUTC('m', stdout); PUTC('a', stdout); printf("cr"); PUTC('o', stdout); PUTC('\n', stdout);
#else
    printf("macro\n");
#endif
    done("macros");
}

static void times(void) {
    time_t now = time(0), other;
    CHECK(now > 1700000000 && time(&other) - now < 5 && other >= now);
    time_t fixed = 1000000000;
    struct tm *t = gmtime(&fixed);
    CHECK(t->tm_year == 101 && t->tm_mon == 8 && t->tm_mday == 9 && t->tm_hour == 1 && t->tm_min == 46 && t->tm_sec == 40 && t->tm_wday == 0 && t->tm_yday == 251);
    char b[80];
    CHECK(strftime(b, 80, "%Y-%m-%d %H:%M:%S %a %b", t) == 27 && !strcmp(b, "2001-09-09 01:46:40 Sun Sep"));
    wchar_t w[80];
    CHECK(wcsftime(w, 80, L"%j", t) == 3 && !wcscmp(w, L"252"));
    CHECK(!strcmp(asctime(t), "Sun Sep 09 01:46:40 2001\n") || !strcmp(asctime(t), "Sun Sep  9 01:46:40 2001\n"));
    t = localtime(&fixed);
    struct tm local = *t;
    CHECK(mktime(&local) == fixed);
    CHECK(strlen(ctime(&fixed)) == 25);
    CHECK(difftime(fixed + 10, fixed) == 10.0);
    CHECK(_time64(0) - now < 5);
    __time64_t later = 5000000000ll;
    t = _gmtime64(&later);
    CHECK(t->tm_year == 228 && t->tm_mon == 5 && t->tm_mday == 11 && _mktime64(_localtime64(&later)) == later);
    struct _timeb tb;
    memset(&tb, 0xFF, sizeof tb);
    _ftime(&tb);
    CHECK(tb.time - now < 5 && tb.millitm < 1000 && (tb.dstflag == 0 || tb.dstflag == 1));
    _tzset();
    CHECK(_timezone > -50000 && _timezone < 50000 && _tzname[0][0] && _tzname[1][0]);
    CHECK(clock() >= 0);
    done("times");
}

static void places(void) {
    CHECK(!strcmp(setlocale(LC_ALL, 0), "C"));
    struct lconv *l = localeconv();
    CHECK(!strcmp(l->decimal_point, ".") && !*l->thousands_sep && !*l->currency_symbol && !*l->negative_sign && l->frac_digits == CHAR_MAX && l->n_sign_posn == CHAR_MAX);
    CHECK(setlocale(LC_ALL, "English_United States.1252") != 0);
    l = localeconv();
    CHECK(!strcmp(l->thousands_sep, ",") && !strcmp(l->int_curr_symbol, "USD") && !strcmp(l->currency_symbol, "$") && !strcmp(l->negative_sign, "-") && l->frac_digits == 2);
    CHECK(isalpha(0xE9) && setlocale(LC_ALL, "C") && !isalpha(0xE9));
    done("places");
}

static void real(void) {
    volatile double x = 0.5, y = 2.0;
    volatile float s = 6.25f;
    double whole;
    int e;
    CHECK(fabs(sin(x) - 0.479425538604203) < 1e-14 && fabs(cos(x) - 0.877582561890373) < 1e-14 && fabs(tan(x) - 0.546302489843790) < 1e-14);
    CHECK(sqrt(y * 8) == 4.0 && pow(y, 10.0) == 1024.0 && fabs(exp(log(y)) - 2.0) < 1e-14 && fabs(log10(1000.0 * y / 2) - 3.0) < 1e-14);
    CHECK(floor(-x) == -1.0 && ceil(x) == 1.0 && fmod(7.5, y) == 1.5 && fabs(atan2(1.0, y - 1) - 0.785398163397448) < 1e-14);
    CHECK(ldexp(x, 4) == 8.0 && frexp(y * 4, &e) == 0.5 && e == 4 && modf(-3.75, &whole) == -0.75 && whole == -3.0);
    CHECK(_hypot(3.0, y * 2) == 5.0 && _copysign(1.0, -y) == -1.0 && _isnan(y - y) == 0 && _finite(y) && _logb(8.0 * y) == 4.0);
    CHECK((float)sqrt(s) == 2.5f && _HUGE > 1e308);
    unsigned old = _controlfp(0, 0);
    CHECK((old & _MCW_EM) == _MCW_EM && (old & _MCW_RC) == _RC_NEAR);
    CHECK((_controlfp(_RC_UP, _MCW_RC) & _MCW_RC) == _RC_UP);
    volatile double one = 1.0, three = 3.0, none = 0.0;
    volatile double up = one / three;
    _controlfp(_RC_DOWN, _MCW_RC);
    volatile double down = one / three;
    _controlfp(old, _MCW_RC);
    CHECK(up > down);
    _clearfp();
    up = one / none;
    CHECK((_statusfp() & _SW_ZERODIVIDE) && (_clearfp() & _SW_ZERODIVIDE) && !(_statusfp() & _SW_ZERODIVIDE));
    int point, sign;
    CHECK(!strcmp(_ecvt(-12.375, 4, &point, &sign), "1238") && point == 2 && sign);
    CHECK(!strcmp(_fcvt(0.03126, 4, &point, &sign), "313") && point == -1 && !sign);
    char b[40];
    CHECK(!strcmp(_gcvt(-1234.5, 8, b), "-1234.5") && !strcmp(_gcvt(3.0, 5, b), "3."));
    done("real");
}

static unsigned __stdcall thread(void *p) { errno = 5; *(int *)p += 1; Sleep(1); _endthreadex(errno == 5 ? 123 : 1); return 0; }
static HANDLE event;
static void __cdecl simple(void *p) { *(int *)p += 1; SetEvent(event); }
static void threads(void) {
    int n = 0;
    unsigned id = 0;
    errno = 9;
    HANDLE h = (HANDLE)_beginthreadex(0, 0, thread, &n, 0, &id);
    CHECK(h && id && WaitForSingleObject(h, 10000) == 0);
    DWORD code = 0;
    CHECK(GetExitCodeThread(h, &code) && code == 123 && n == 1 && errno == 9);
    CloseHandle(h);
    event = CreateEventW(0, 0, 0, 0);
    CHECK(_beginthread(simple, 0, &n) != (uintptr_t)-1 && WaitForSingleObject(event, 10000) == 0 && n == 2);
    CHECK(_getpid() == (int)GetCurrentProcessId());
    done("threads");
}

int main(int argc, char **argv) {
    if (argc == 2) return atoi(argv[1]);
    start(argc, argv);
    memory();
    numbers();
    printing();
    text();
    secure();
    jumps();
    files();
    macros();
    times();
    places();
    real();
    threads();
    // The same program again, by the runtime's functions with a list of arguments.
    CHECK(_spawnl(_P_WAIT, argv[0], "crt", "42", (char *)0) == 42);
    const char *again[] = {"crt", "43", 0};
    CHECK(_spawnv(_P_WAIT, argv[0], again) == 43);
    done("processes");
    return 7;
}
