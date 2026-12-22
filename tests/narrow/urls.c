// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// shlwapi: URLs and their parts, texts, paths, the registry's helpers with a user's keys over the machine's, streams, and
// threads' references. What Microsoft's pages give as examples is among it.
#define COBJMACROS
#include <windows.h>
#include <shlwapi.h>
#include <shlobj.h>

void *memset(void *p, int c, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = (char)c; return p; }
void *memcpy(void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = ((const char *)q)[i]; return p; }
int memcmp(const void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) if (((const char *)p)[i] != ((const char *)q)[i]) return 1; return 0; }

static void say(const char *format, ...) {
    char text[1100];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
static void *function(const char *name) {
    void *p = (void *)GetProcAddress(LoadLibraryA("shlwapi.dll"), name);
    if (!p) say("no %s\n", name);
    return p;
}
#define GET(result, name, ...) result (WINAPI *name##_)(__VA_ARGS__) = function(#name)

static char t[1000];
static WCHAR w[1000];
static void combine(const char *a, const char *b) { DWORD n = sizeof t; HRESULT r = UrlCombineA(a, b, t, &n, 0); say("  %s + %s = %lx %s\n", a, b, r, r ? "" : t); }
static void canonical(const char *a, DWORD flags) { DWORD n = sizeof t; HRESULT r = UrlCanonicalizeA(a, t, &n, flags); say("  %s = %lx %lu %s\n", a, r, n, r ? "" : t); }
static void part(DWORD which, DWORD flags) {
    DWORD n = 1000;
    HRESULT r = UrlGetPartW(L"http://me:secret@Example.com:8080/a/b?c=d#e", w, &n, which, flags);
    say(" %lx %ls", r, w);
}
static void urls(void) {
    combine("http://a/b/c/d;p?q", "g");
    combine("http://a/b/c/d;p?q", "../g");
    combine("http://a/b/c/d;p?q", "/g");
    combine("http://a/b/c/d;p?q", "//g");
    combine("http://a/b/c/d;p?q", "?y");
    combine("http://a/b/c/d;p?q", "#s");
    combine("http://a/b/c/d;p?q", "../../../g");
    combine("http://a/b/c/d;p?q", "./g/.");
    combine("http://a", "g");
    combine("http://a/b/", "HTTPS://Other.com/X");
    combine("file:///C:/a/b", "c d");
    canonical("HTTP://Www.Example.com/a/./b/../c d", 0);
    canonical("http://example.com/a b?c d", URL_ESCAPE_UNSAFE);
    canonical("http://example.com/a%20b", URL_UNESCAPE);
    canonical("http://example.com/a/../b", URL_DONT_SIMPLIFY);
    canonical("C:\\a b\\c.txt", 0);
    canonical("mailto:x@Y", 0);
    DWORD n = 5;
    say("small: %lx", UrlCanonicalizeA("http://example.com/", t, &n, 0));
    say(" %lu\n", n);
    say("parts:");
    part(URL_PART_SCHEME, 0);
    part(URL_PART_HOSTNAME, 0);
    part(URL_PART_USERNAME, 0);
    part(URL_PART_PASSWORD, 0);
    part(URL_PART_PORT, 0);
    part(URL_PART_QUERY, 0);
    part(URL_PART_HOSTNAME, URL_PARTFLAG_KEEPSCHEME);
    say("\nis: %d %d", UrlIsA("http://a/b", URLIS_URL), UrlIsA("a/b", URLIS_URL));
    say(" %d %d", UrlIsA("mailto:a", URLIS_OPAQUE), UrlIsA("http://a/b/", URLIS_DIRECTORY));
    say(" %d %d", UrlIsW(L"file:///C:/x", URLIS_FILEURL), UrlIsW(L"http://a/?b", URLIS_HASQUERY));
    say(" %d %d", UrlCompareA("http://A/b/", "http://a/b", TRUE), UrlCompareA("http://a/b", "http://a/c", FALSE));
    say(" %s\n", UrlGetLocationA("http://a/b#here"));
    n = 1000;
    say("files: %lx", UrlCreateFromPathA("C:\\a b\\c#.txt", t, &n, 0));
    say(" %s %lu", t, n);
    n = 1000;
    say(" %lx", PathCreateFromUrlA("file:///C:/a%20b/c%23.txt", t, &n, 0));
    say(" %s %lu", t, n);
    n = 1000;
    say(" %lx", PathCreateFromUrlW(L"file://server/share/x", w, &n, 0));
    say(" %ls %lu", w, n);
    n = 1000;
    say(" %lx", PathCreateFromUrlA("http://a/b", t, &n, 0));
    n = 1000;
    say(" %lx", UrlApplySchemeA("www.example.com", t, &n, URL_APPLY_GUESSSCHEME));
    say(" %s\n", t);
    PARSEDURLA p = { sizeof p };
    say("parsed: %lx", ParseURLA("https://a/b", &p));
    say(" %u %s %u %u\n", p.cchProtocol, p.pszSuffix, p.cchSuffix, p.nScheme);
}
static void texts(void) {
    say("spans: %d %d %d", StrSpnA("aabbc", "ab"), StrCSpnA("aabbc", "cb"), StrCSpnIA("aaBBc", "b"));
    say(" %s %s", StrPBrkA("hello", "lo"), StrRStrIA("abcABCd", NULL, "bc"));
    say(" %ls %ls\n", StrChrNW(L"abcdef", 'd', 4), StrStrNIW(L"xxABxx", L"ab", 6));
    say("compared: %d %d", StrCmpCA("a", "B") > 0, StrCmpICA("abc", "ABD") < 0);
    say(" %d %d", StrCmpNCW(L"abcd", L"abce", 3), StrIsIntlEqualA(FALSE, "ABc", "abC", 3));
    say(" %d %d\n", ChrCmpIA('a', 'A'), ChrCmpIW('a', 'b'));
    static const int digits[] = { 3, 2, 1 };
    say("times:");
    for (int i = 0; i < 3; i++) { StrFromTimeIntervalA(t, 100, 74000, digits[i]); say("%s,", t); }
    StrFromTimeIntervalA(t, 100, 34000, 3);
    say("%s,", t);
    StrFromTimeIntervalA(t, 100, 3660000, 3);
    say("%s\n", t);
    STRRET r = { STRRET_CSTR };
    lstrcpyA(r.cStr, "in place");
    say("returned: %lx", StrRetToBufA(&r, NULL, t, 100));
    say(" %s", t);
    char *q = NULL;
    r.uType = STRRET_WSTR;
    SHStrDupW(L"apart", &r.pOleStr);
    say(" %lx", StrRetToStrA(&r, NULL, &q));
    say(" %s", q);
    CoTaskMemFree(q);
    say(" %d %ls", SHAnsiToUnicode("wide", w, 100), w);
    say(" %d", SHUnicodeToAnsi(L"cut off", t, 4));
    say(" %s\n", t);
}
static void relative(const char *a, DWORD x, const char *b, DWORD y) { BOOL r = PathRelativePathToA(t, a, x, b, y); say(" %d %s", r, r ? t : ""); }
static void paths(void) {
    say("relative:");
    relative("c:\\a\\b\\path", FILE_ATTRIBUTE_DIRECTORY, "c:\\a\\x\\y\\file", FILE_ATTRIBUTE_NORMAL);
    relative("C:\\a\\file.txt", 0, "C:\\a\\other.txt", 0);
    relative("C:\\a", FILE_ATTRIBUTE_DIRECTORY, "D:\\b", 0);
    say("\ncommon: %d", PathCommonPrefixA("C:\\win\\desktop\\temp.txt", "c:\\win\\tray\\sample.txt", t));
    say(" %s", t);
    say(" %d", PathCommonPrefixA("C:\\a", "C:\\b", t));
    say(" %s", t);
    say(" %d %d", PathIsPrefixA("C:\\", "C:\\a\\b"), PathIsPrefixA("C:\\a", "C:\\ab"));
    say(" %d %d\n", PathIsSameRootA("C:\\path1\\one", "C:\\path2\\two"), PathIsSameRootA("C:\\path1", "D:\\path2"));
    say("servers: %d %d", PathIsUNCServerA("\\\\server"), PathIsUNCServerA("\\\\server\\share"));
    say(" %d %d", PathIsUNCServerShareA("\\\\server\\share"), PathIsUNCServerShareA("\\\\server\\share\\a"));
    say(" %d %d\n", PathIsLFNFileSpecA("a long name.txt"), PathIsLFNFileSpecA("short.txt"));
    lstrcpyA(t, "\"C:\\a,b\\x.dll\",-12");
    int n = PathParseIconLocationA(t);
    say("icon: %d %s", n, t);
    lstrcpyA(t, "C:\\PATH\\NAME.TXT");
    n = PathMakePrettyA(t);
    say(" %d %s", n, t);
    lstrcpyA(t, "C:\\Path\\File[12].txt");
    PathUndecorateA(t);
    say(" %s", t);
    say(" %s", PathBuildRootA(t, 3));
    lstrcpyA(t, "kernel32.dll");
    n = PathFindOnPathA(t, NULL);
    say(" %d %d", n, PathIsRelativeA(t));
    say(" %lx %lx", PathMatchSpecExA("a.txt", "*.doc;*.txt", PMSF_MULTIPLE), PathMatchSpecExA("a.txt", "*.doc", PMSF_NORMAL));
    say(" %d", PathUnExpandEnvStringsA("C:\\Windows\\x", t, 100));
    say(" %s", t);
    HDC dc = CreateCompatibleDC(NULL);
    lstrcpyA(t, "C:\\a long folder\\another long folder\\the last long folder\\name.txt");
    n = lstrlenA(t);
    say(" %d", PathCompactPathA(dc, t, 150));
    say(" %d %d\n", lstrlenA(t) < n, StrStrA(t, "...\\") != NULL);
    DeleteDC(dc);
}
static void keys(void) {
    HUSKEY h = NULL;
    DWORD n = 100, kind = 0, one = 7;
    HKEY k = NULL;
    say("keys: %ld", SHSetValueA(HKEY_CURRENT_USER, "Software\\MastTest\\In", "Value", REG_SZ, "abc", 4));
    say(" %ld", SHRegGetUSValueA("Software\\MastTest\\In", "Value", &kind, t, &n, FALSE, NULL, 0));
    say(" %s %lu %lu", t, n, kind);
    n = 100;
    say(" %ld", SHRegGetUSValueA("Software\\MastTest\\In", "Nothing", &kind, t, &n, FALSE, "other", 6));
    say(" %s", t);
    say(" %ld", SHRegSetUSValueA("Software\\MastTest\\In", "Flag", REG_DWORD, &one, 4, SHREGSET_FORCE_HKCU));
    say(" %d %d", SHRegGetBoolUSValueA("Software\\MastTest\\In", "Flag", FALSE, FALSE), SHRegGetBoolUSValueA("Software\\MastTest\\In", "None", FALSE, 5));
    say(" %ld", SHRegOpenUSKeyA("Software\\MastTest\\In", KEY_READ, NULL, &h, FALSE));
    DWORD keys_in = 9, longest = 9, values = 9, name = 9;
    say(" %ld", SHRegQueryInfoUSKeyA(h, &keys_in, &longest, &values, &name, SHREGENUM_DEFAULT));
    say(" %lu %lu %lu", keys_in, values, name);
    say(" %ld\n", SHRegCloseUSKey(h));
    RegCreateKeyA(HKEY_CURRENT_USER, "Software\\MastTest\\Copy", &k);
    say("copied: %ld", SHCopyKeyA(HKEY_CURRENT_USER, "Software\\MastTest\\In", k, 0));
    n = 100;
    say(" %ld", SHQueryValueExA(k, "Value", NULL, NULL, t, &n));
    say(" %s", t);
    say(" %d", SHRegGetIntW(k, L"Flag", 3));
    say(" %ld", SHDeleteEmptyKeyA(HKEY_CURRENT_USER, "Software\\MastTest"));
    RegCloseKey(k);
    say(" %ld", SHDeleteValueA(HKEY_CURRENT_USER, "Software\\MastTest\\In", "Value"));
    say(" %ld\n", SHDeleteKeyA(HKEY_CURRENT_USER, "Software\\MastTest"));
}
static LONG references;
static IUnknown *reference, *there;
static DWORD WINAPI thread(void *p) { return *(int *)p == 5; }
static void objects(void) {
    GET(HRESULT, IStream_Size, IStream *, ULARGE_INTEGER *);
    GET(HRESULT, IStream_Reset, IStream *);
    GET(HRESULT, IStream_Read, IStream *, void *, ULONG);
    GET(HRESULT, IStream_WriteStr, IStream *, PCWSTR);
    GET(HRESULT, IStream_ReadStr, IStream *, PWSTR *);
    GET(void, IUnknown_AtomicRelease, void **);
    IStream *m = SHCreateMemStream((const BYTE *)"stream", 6);
    ULARGE_INTEGER size;
    say("stream: %lx", IStream_Size_(m, &size));
    say(" %lu", size.LowPart);
    memset(t, 0, 10);
    say(" %lx", IStream_Read_(m, t, 6));
    say(" %s", t);
    say(" %lx", IStream_Read_(m, t, 1));
    say(" %lx", IStream_WriteStr_(m, L"text"));
    IStream_Reset_(m);
    IStream_Read_(m, t, 6);
    WCHAR *q = NULL;
    say(" %lx", IStream_ReadStr_(m, &q));
    say(" %ls", q);
    CoTaskMemFree(q);
    IUnknown_AtomicRelease_((void **)&m);
    say(" %d\n", m == NULL);
    int five = 5;
    HANDLE h = NULL;
    GET(BOOL, SHCreateThreadWithHandle, LPTHREAD_START_ROUTINE, void *, DWORD, LPTHREAD_START_ROUTINE, HANDLE *);
    say("threads: %d", SHCreateThreadWithHandle_(thread, &five, 0, NULL, &h));
    DWORD code = 0;
    WaitForSingleObject(h, INFINITE);
    GetExitCodeThread(h, &code);
    CloseHandle(h);
    say(" %lu", code);
    say(" %lx", SHGetThreadRef(&there));
    m = SHCreateMemStream(NULL, 0);
    reference = (IUnknown *)m;
    SHSetThreadRef(reference);
    say(" %lx", SHGetThreadRef(&there));
    say(" %d", there == reference);
    IUnknown_Release(there);
    SHSetThreadRef(NULL);
    say(" %lu", IUnknown_Release(reference));
    (void)references;
    say(" %lx", SHLoadIndirectString(L"plain text", w, 100, NULL));
    say(" %ls\n", w);
}
void start(void) {
    CoInitialize(NULL);
    urls();
    texts();
    paths();
    keys();
    objects();
    ExitProcess(0);
}
