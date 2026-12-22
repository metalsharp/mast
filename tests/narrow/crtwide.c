// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/narrow/crtwide.c: a program that starts with wmain, and what fewer programs use of the C runtime. See crt.sh.
#include <conio.h>
#include <direct.h>
#include <errno.h>
#include <fcntl.h>
#include <float.h>
#include <io.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <mbstring.h>
#include <process.h>
#include <search.h>
#include <share.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/locking.h>
#include <sys/stat.h>
#include <time.h>
#include <wchar.h>
#include <wctype.h>
#include <windows.h>

static int part;
static void check(int good, const char *what, int line) { if (!good) printf("FAIL line %d: %s\n", line, what); }
#define CHECK(c) check((c) != 0, #c, __LINE__)
static void done(const char *name) { printf("%d %s\n", ++part, name); }

static void start(int argc, wchar_t **argv, wchar_t **environment) {
    CHECK(argc == 3 && !wcscmp(argv[1], L"\x3B1\x3B2") && !wcscmp(argv[2], L"a b") && !argv[3]);
    CHECK(__argc == 3 && __wargv[2] && !wcscmp(__wargv[2], L"a b"));
    int n = 0;
    while (environment[n]) n++;
    CHECK(n > 3);
    CHECK(_wputenv(L"MAST_WIDE=\x3B1") == 0 && !wcscmp(_wgetenv(L"MAST_WIDE"), L"\x3B1"));
    int found = 0;
    for (wchar_t **e = _wenviron; *e; e++) found += !wcscmp(*e, L"MAST_WIDE=\x3B1");
    CHECK(found == 1);
    CHECK(wcsstr(_wcmdln, L"\"a b\"") && strstr(_acmdln, "a b"));
    done("wide start");
}

static int count(const char *f, ...) { va_list v; va_start(v, f); int n = _vscprintf(f, v); va_end(v); return n; }
static int fill(wchar_t *to, size_t room, const wchar_t *f, ...) { va_list v; va_start(v, f); int n = _vsnwprintf(to, room, f, v); va_end(v); return n; }
static void text(void) {
    wchar_t w[100], *next;
    char b[300];
    CHECK(count("%d-%I64d-%s-%f", 1, 1234567890123ll, "abc", 1.5) == 28);
    CHECK(fill(w, 100, L"%d %s %S %I64x %g", 3, L"wide", "narrow", 0xABCDEF0123ll, 2.5) == 28 && !wcscmp(w, L"3 wide narrow abcdef0123 2.5"));
    int a; long long q; double g; wchar_t t[20];
    CHECK(swscanf(L"7 9876543210 2.5 word", L"%d %I64d %lf %19s", &a, &q, &g, t) == 4 && a == 7 && q == 9876543210ll && g == 2.5 && !wcscmp(t, L"word"));
    CHECK(wcstol(L"-77x", &next, 10) == -77 && *next == 'x' && wcstoul(L"0x10", &next, 0) == 16 && *next == 0);
    CHECK(_wtoi(L"42") == 42 && !wcscmp(_ultow(4000000000u, w, 16), L"ee6b2800") && !strcmp(_ultoa(4000000000u, b, 10), "4000000000"));
    CHECK(_mbslen((unsigned char *)"abc") == 3 && _mbschr((unsigned char *)"abc", 'b') && _mbsicmp((unsigned char *)"ABC", (unsigned char *)"abc") == 0);
    CHECK(!strcmp(_strset(strcpy(b, "abc"), 'x'), "xxx") && !strcmp(_strlwr(strcpy(b, "ABC")), "abc") && !wcscmp(_wcsupr(wcscpy(w, L"abc")), L"ABC"));
    CHECK(_memicmp("ABC", "abd", 2) == 0 && _memccpy(b, "key=value", '=', 9) == b + 4 && strcoll("a", "b") < 0 && strxfrm(b, "abc", 300) == 3);
    CHECK(!strcmp(_strnset(strcpy(b, "abcd"), 'z', 2), "zzcd") && _mbsnbcnt((unsigned char *)"abc", 2) == 2 && _mbsinc((unsigned char *)b) == (unsigned char *)b + 1);
    CHECK(_ismbcalpha('a') && !_ismbcdigit('a') && !_ismbblead('a') && _mbctoupper('a') == 'A' && _mbclen((unsigned char *)"a") == 1);
    CHECK(towctrans(L'a', wctrans("toupper")) == L'A' && iswctype(L'1', wctype("digit")));
    done("wide text");
}

static void folders(void) {
    char b[300];
    wchar_t w[300];
    CHECK(_getcwd(b, 300) == b && b[1] == ':' && _wgetcwd(w, 300) == w && w[1] == ':');
    char *own = _getcwd(0, 0);
    CHECK(own && !strcmp(own, b));
    free(own);
    CHECK(_mkdir("folder.tmp") == 0 && _mkdir("folder.tmp") == -1 && errno == EEXIST && _chdir("folder.tmp") == 0);
    CHECK(strstr(_getcwd(b, 300), "folder.tmp") && _chdir("..") == 0 && _rmdir("folder.tmp") == 0);
    CHECK(_getdrive() == (_getcwd(b, 300)[0] & 31) && _getdcwd(0, b, 300) == b);
    CHECK(_fullpath(b, "x\\..\\y.txt", 300) == b && strstr(b, "\\y.txt") && !strstr(b, ".."));
    own = _fullpath(0, "z", 0);
    CHECK(own && strstr(own, "\\z"));
    free(own);
    _searchenv("cmd.none", "PATH", b);
    CHECK(b[0] == 0);
    struct _diskfree_t disk;
    CHECK(_getdiskfree(0, &disk) == 0 && disk.bytes_per_sector >= 512 && disk.total_clusters >= disk.avail_clusters);
    _searchenv("kernel32.dll", "PATH", b);
    CHECK(strstr(b, "kernel32.dll") && b[1] == ':');
    CHECK(_getdrives() & 4);
    strcpy(b, "nameXXXXXX");
    CHECK(_mktemp(b) == b && !strncmp(b, "name", 4) && strcmp(b, "nameXXXXXX"));
    done("folders");
}

static void files(void) {
    FILE *f = _wfopen(L"wide.tmp", L"wb");
    CHECK(f && fwrite("0123456789", 1, 10, f) == 10 && fclose(f) == 0);
    int fd = _sopen("wide.tmp", _O_RDWR | _O_BINARY, _SH_DENYNO, 0);
    CHECK(fd > 2 && _locking(fd, _LK_NBLCK, 4) == 0 && _locking(fd, _LK_UNLCK, 4) == 0 && !_eof(fd) && !_isatty(fd));
    CHECK(_lseek(fd, 0, SEEK_END) == 10 && _tell(fd) == 10 && _eof(fd) && _write(fd, "ab", 2) == 2 && _commit(fd) == 0);
    int two = _dup(fd);
    CHECK(two > fd && _close(fd) == 0 && _lseek(two, -2, SEEK_CUR) == 10 && _close(two) == 0);
#if __MSVCRT_VERSION__ >= 0x800 || defined(_UCRT)
    // msvcrt.dll has no way to set the handler, without which Mast stops the program.
    CHECK(_close(two) == -1 && errno == EBADF);
#endif
    struct _stat64 s;
    CHECK(_wstat64(L"wide.tmp", &s) == 0 && s.st_size == 12 && s.st_nlink == 1 && _time64(0) - s.st_ctime < 1000);
    CHECK(rename("wide.tmp", "wide2.tmp") == 0 && _wremove(L"wide2.tmp") == 0 && _unlink("wide2.tmp") == -1);
#if defined _WIN64 && !defined _UCRT
    // mingw-w64's tmpfile for older runtimes puts a folder before tmpnam's name, and Mast's has one already in 64-bit programs.
    f = fopen("temporary.tmp", "w+bTD");
#else
    f = tmpfile();
#endif
    CHECK(f && fprintf(f, "%d %s", 5, "x") == 3 && fseek(f, 0, SEEK_SET) == 0);
    char b[20], *name = _tempnam(0, "mst");
    CHECK(fgets(b, 20, f) && !strcmp(b, "5 x") && fclose(f) == 0 && name);
    free(name);
    f = fopen("text.tmp", "w, ccs=UTF-8");
    CHECK(f && fputws(L"\x3B1\n", f) >= 0 && fclose(f) == 0);
    f = fopen("text.tmp", "rb");
    CHECK(f && fread(b, 1, 20, f) == 7 && !memcmp(b, "\xEF\xBB\xBF\xCE\xB1\r\n", 7) && fclose(f) == 0 && remove("text.tmp") == 0);
    int pipe[2];
    CHECK(_pipe(pipe, 4096, _O_BINARY) == 0 && _write(pipe[1], "pipe", 4) == 4 && _read(pipe[0], b, 20) == 4 && !memcmp(b, "pipe", 4));
    _close(pipe[0]);
    _close(pipe[1]);
    static char room[1024];
    f = fopen("buffer.tmp", "w+");
    CHECK(f && setvbuf(f, room, _IOFBF, sizeof room) == 0 && fputs("abc", f) >= 0 && fflush(f) == 0 && _flushall() >= 3);
    CHECK(_fseeki64(f, 1, SEEK_SET) == 0 && _ftelli64(f) == 1 && fgetc(f) == 'b' && fclose(f) == 0 && remove("buffer.tmp") == 0);
    done("other files");
}

static void locales(void) {
#if __MSVCRT_VERSION__ >= 0x800 || defined(_UCRT)
    char *end;
    _locale_t l = _create_locale(LC_ALL, "C");
    CHECK(l && _strtod_l("1.5x", &end, l) == 1.5 && *end == 'x' && _stricmp_l("A", "a", l) == 0 && _isalpha_l('a', l));
    _free_locale(l);
    CHECK(_get_current_locale() != 0);
    char b[80];
    size_t n = 0;
    long bias = 5;
    CHECK(_get_tzname(&n, b, 80, 0) == 0 && n == strlen(b) + 1 && _get_dstbias(&bias) == 0 && (bias == 0 || bias == -3600));
    struct tm t;
    __time64_t at = 86400;
    CHECK(_gmtime64_s(&t, &at) == 0 && t.tm_mday == 2 && asctime_s(b, 80, &t) == 0 && !strncmp(b, "Fri Jan", 7));
    CHECK(_strset_s(b, 80, 'q') == 0 && b[0] == 'q');
    CHECK(_strtime_s(b, 80) == 0 && strlen(b) == 8 && _strdate_s(b, 80) == 0 && strlen(b) == 8);
#endif
    done("locales");
}

static void heap(void) {
    void *kept = malloc(1234);
    CHECK(_heapchk() == _HEAPOK && _heapmin() == 0 && _expand(kept, 1230) == kept && _msize(kept) >= 1230);
    _HEAPINFO at = {0};
    int seen = 0, result;
    while ((result = _heapwalk(&at)) == _HEAPOK) seen += at._pentry == kept && at._size >= 1230 && at._useflag == _USEDENTRY;
    CHECK(result == _HEAPEND && seen == 1);
    free(kept);
    done("heap");
}

// The families of printf and scanf that the runtimes before Visual C++ 2015 export, by their names. The Universal runtime has
// them inline.
static void old(void) {
#ifndef _UCRT
    HMODULE m = GetModuleHandleA(RUNTIME);
    CHECK(m);
#define GET(result, name, ...) result (__cdecl *name)(__VA_ARGS__) = (void *)GetProcAddress(m, #name); CHECK(name)
    GET(int, _vsnprintf_s, char *, size_t, size_t, const char *, va_list);
    GET(int, _snprintf_c, char *, size_t, const char *, ...);
    GET(int, _snprintf_l, char *, size_t, const char *, void *, ...);
    GET(int, _snprintf_s_l, char *, size_t, size_t, const char *, void *, ...);
    GET(int, _sprintf_p, char *, size_t, const char *, ...);
    GET(int, _sprintf_s_l, char *, size_t, const char *, void *, ...);
    GET(int, _scprintf_l, const char *, void *, ...);
    GET(int, _swprintf_c, wchar_t *, size_t, const wchar_t *, ...);
    GET(int, _swprintf_s_l, wchar_t *, size_t, const wchar_t *, void *, ...);
    GET(int, _snwprintf_s, wchar_t *, size_t, size_t, const wchar_t *, ...);
    GET(int, swprintf, wchar_t *, const wchar_t *, ...);
    GET(int, printf_s, const char *, ...);
    GET(int, fprintf_s, FILE *, const char *, ...);
    GET(int, wprintf_s, const wchar_t *, ...);
    GET(int, _printf_l, const char *, void *, ...);
    GET(int, _snscanf, const char *, size_t, const char *, ...);
    GET(int, _snscanf_s, const char *, size_t, const char *, ...);
    GET(int, _sscanf_l, const char *, const char *, void *, ...);
    GET(int, _swscanf_s_l, const wchar_t *, const wchar_t *, void *, ...);
    GET(wchar_t *, wcstok, wchar_t *, const wchar_t *);
    GET(int, _scprintf, const char *, ...);
    char b[60];
    wchar_t w[60];
    int i, j;
    long long q;
    CHECK(_snprintf_c(b, 4, "%d", 12345) == -1 && !strcmp(b, "123") && _snprintf_l(b, 60, "%d %s", 0, 1, "l") == 3 && !strcmp(b, "1 l"));
    CHECK(_snprintf_s_l(b, 4, (size_t)-1, "%s", 0, "abcdef") == -1 && !strcmp(b, "abc") && _sprintf_p(b, 60, "%I64d", 5000000000ll) == 10);
    CHECK(_sprintf_s_l(b, 60, "%s%d", 0, "s", 2) == 2 && _scprintf_l("%d", 0, 1234) == 4);
    CHECK(_swprintf_c(w, 60, L"%s", L"wide") == 4 && _swprintf_s_l(w, 60, L"%s%d", 0, L"w", 9) == 2 && !wcscmp(w, L"w9"));
    CHECK(_snwprintf_s(w, 4, (size_t)-1, L"%d", 12345) == -1 && !wcscmp(w, L"123") && swprintf(w, L"%s-%I64d", L"x", 7ll) == 3 && !wcscmp(w, L"x-7"));
    printf_s("%s ", "printed"); fprintf_s(stdout, "%d ", 2); wprintf_s(L"%s ", L"wide"); _printf_l("%s\n", 0, "last");
    CHECK(_snscanf("12345", 3, "%d", &i) == 1 && i == 123 && _snscanf_s("abcdef", 5, "%s", b, (unsigned)sizeof b) == 1 && !strcmp(b, "abcde"));
    CHECK(_sscanf_l("4 5000000000", "%d %I64d", 0, &j, &q) == 2 && j == 4 && q == 5000000000ll && _swscanf_s_l(L"ab 6", L"%s %d", 0, w, 60, &i) == 2 && i == 6);
    wchar_t t[] = L"p,q;r";
    CHECK(!wcscmp(wcstok(t, L",;"), L"p") && !wcscmp(wcstok(0, L",;"), L"q") && !wcscmp(wcstok(0, L",;"), L"r") && !wcstok(0, L",;"));
#ifndef _WIN64
    // Their numbers have exponents of three digits, and words of their own for what isn't one. Mast has that for 32-bit programs alone.
    volatile double none = 0.0;
    char *e[] = {"1.500000e+010", "2.5e-007", "1e+100", "1.#INF00", "-1.#J", "1.#INF", "-1.#IND"};
    sprintf(b, "%e", 1.5e10); CHECK(!strcmp(b, e[0]) && _scprintf("%e", 1.5e10) == 13);
    sprintf(b, "%g", 2.5e-7); CHECK(!strcmp(b, e[1]));
    sprintf(b, "%g", 1e100); CHECK(!strcmp(b, e[2]));
    sprintf(b, "%f", 1 / none); CHECK(!strcmp(b, e[3]));
    sprintf(b, "%.2f", -1 / none); CHECK(!strcmp(b, e[4]));
    sprintf(b, "%g", 1 / none); CHECK(!strcmp(b, e[5]));
    sprintf(b, "%g", none / none); CHECK(!strcmp(b, e[6]));
#endif
#else
    printf("printed 2 wide last\n");
#endif
    done("old families");
}

static int by(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void rest(void) {
    int list[4], key = 5;
    unsigned n = 0;
    CHECK(_lsearch(&key, list, &n, 4, by) == list && n == 1 && _lsearch(&key, list, &n, 4, by) == list && n == 1);
    srand(1);
    int a = rand(), b = rand();
    srand(1);
    CHECK(a != b && rand() == a && rand() == b);
    CHECK(_rotl(0x80000001, 4) == 0x18 && _lrotr(1, 1) == 0x80000000 && _nextafter(1.0, 2.0) > 1.0 && _scalb(1.5, 3) == 12.0 && _fpclass(-0.0) == _FPCLASS_NZ);
    FILE *f = _popen("exit 5", "r");
    CHECK(f && _pclose(f) == 5);
    f = _popen("echo piped", "r");
    char t[40] = "";
    CHECK(f && fgets(t, 40, f) && !strncmp(t, "piped", 5) && _pclose(f) == 0);
    CHECK(system("exit 3") == 3 && system(0) != 0);
    intptr_t p = _wspawnlp(_P_NOWAIT, L"cmd.exe", L"cmd.exe", L"/c", L"exit 9", (wchar_t *)0);
    int code = 0;
    CHECK(p != -1 && _cwait(&code, p, 0) == p && code == 9);
    done("rest");
}

int wmain(int argc, wchar_t **argv, wchar_t **environment) {
    setvbuf(stdout, 0, _IONBF, 0);
    start(argc, argv, environment);
    text();
    folders();
    files();
    locales();
    heap();
    old();
    rest();
    return 7;
}
