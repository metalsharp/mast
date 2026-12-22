// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Mailslots, lists pushed onto a list, MD4 and MD5, trustees of objects, and Uniscribe's places in a run, in both widths.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <aclapi.h>
#include <usp10.h>
#include <wininet.h>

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

static void *of(const char *dll, const char *name) {
    void *p = (void *)GetProcAddress(LoadLibraryA(dll), name);
    if (!p) { say("%s hasn't %s\n", dll, name); ExitProcess(1); }
    return p;
}
static void put(HANDLE h, const char *t) { DWORD did = 0; BOOL r = WriteFile(h, t, lstrlenA(t), &did, 0); if (!r) say("not written, %lu\n", GetLastError()); }
static DWORD WINAPI later(void *name) {
    Sleep(200);
    HANDLE h = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    put(h, "from a thread");
    CloseHandle(h);
    return 0;
}
static void slots(void) {
    const char *name = "\\\\.\\mailslot\\mast\\test";
    char t[64] = "";
    DWORD n = 0, largest = 0, next = 0, count = 0, time = 0;
    HANDLE none = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    say("before it is there: %d %lu\n", none == INVALID_HANDLE_VALUE, GetLastError());
    HANDLE h = CreateMailslotA(name, 100, 0, 0);
    say("made: %d\n", h != INVALID_HANDLE_VALUE);
    HANDLE again = CreateMailslotA(name, 100, 0, 0);
    say("again: %d %lu\n", again == INVALID_HANDLE_VALUE, GetLastError());
    BOOL r = GetMailslotInfo(h, &largest, &next, &count, &time);
    say("empty: %d, %lu, %lx, %lu, %lu\n", r, largest, next, count, time);
    r = ReadFile(h, t, 64, &n, 0);
    say("nothing to read: %d %lu\n", r, GetLastError());
    HANDLE a = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    HANDLE b = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    say("two writers: %d %d\n", a != INVALID_HANDLE_VALUE, b != INVALID_HANDLE_VALUE);
    put(a, "one"); put(a, "three");
    GetMailslotInfo(h, 0, &next, &count, 0); say("two messages: %lu, %lu\n", next, count);
    put(b, "fifteen"); CloseHandle(b);
    GetMailslotInfo(h, 0, &next, &count, 0); say("three: %lu, %lu\n", next, count);
    r = ReadFile(h, t, 2, &n, 0); say("a small buffer: %d %lu\n", r, GetLastError());
    while (ReadFile(h, t, 63, &n, 0)) { t[n] = 0; say("read %lu: %s\n", n, t); }
    SetMailslotInfo(h, 100);
    DWORD start = GetTickCount();
    r = ReadFile(h, t, 64, &n, 0); say("in time: %d %lu, waited %d\n", r, GetLastError(), GetTickCount() - start >= 90);
    SetMailslotInfo(h, MAILSLOT_WAIT_FOREVER);
    CloseHandle(CreateThread(0, 0, later, (void *)name, 0, 0));
    r = ReadFile(h, t, 63, &n, 0); t[n] = 0; say("waited: %d %s\n", r, t);
    CloseHandle(a); CloseHandle(h);
    none = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    say("after it: %d %lu\n", none == INVALID_HANDLE_VALUE, GetLastError());
}
static char room[256];
static void *aligned(int n) { static int used; char *p = (char *)(((ULONG_PTR)room + 15) & ~(ULONG_PTR)15) + used; used += (n + 15) & ~15; return p; }
typedef struct { ULONG bits[2], state[4]; UCHAR in[64], digest[16]; } HASH;
static void hash(const char *which, const char *t, int times) {
    HASH c;
    char name[16];
    wsprintfA(name, "%sInit", which); ((void(WINAPI *)(HASH *))of("advapi32", name))(&c);
    wsprintfA(name, "%sUpdate", which); for (int i = 0; i < times; i++) ((void(WINAPI *)(HASH *, const void *, UINT))of("advapi32", name))(&c, t, lstrlenA(t));
    wsprintfA(name, "%sFinal", which); ((void(WINAPI *)(HASH *))of("advapi32", name))(&c);
    say("%s of %d \"%s\": ", which, times, t); for (int i = 0; i < 16; i++) say("%02x", c.digest[i]); say("\n");
}
static void numbers(const char *what, HRESULT r, const int *v, int n) { say("%s %lx:", what, r); for (int i = 0; i < n; i++) say(" %d", v[i]); say("\n"); }

void start(void) {
    slots();
    // The test suites of RFC 1320 and RFC 1321.
    hash("MD4", "", 1); hash("MD4", "abc", 1); hash("MD4", "message digest", 1); hash("MD4", "1234567890", 8);
    hash("MD5", "", 1); hash("MD5", "abc", 1); hash("MD5", "message digest", 1); hash("MD5", "1234567890", 8);

    SLIST_HEADER *head = aligned(sizeof *head);
    SLIST_ENTRY *e = aligned(4 * 16);
#define E(i) ((SLIST_ENTRY *)((char *)e + 16 * (i)))
    InitializeSListHead(head);
    InterlockedPushEntrySList(head, E(3));
    E(0)->Next = E(1); E(1)->Next = E(2);
    SLIST_ENTRY *before = ((SLIST_ENTRY *(WINAPI *)(SLIST_HEADER *, SLIST_ENTRY *, SLIST_ENTRY *, ULONG))of("kernel32", "InterlockedPushListSListEx"))(head, E(0), E(2), 3);
    say("a list: %d deep, before %d, order", QueryDepthSList(head), before == E(3));
    for (int i = 0; i < 4; i++) say(" %d", (int)(((char *)InterlockedPopEntrySList(head) - (char *)e) / 16));
    say("\n");

    TRUSTEEW t, o;
    OBJECTS_AND_SID os;
    GUID g = {1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}};
    BuildTrusteeWithObjectsAndSidW(&t, &os, &g, 0, (SID *)&g);
    say("a trustee: %d %d, objects %lx, the GUID %d, the SID %d\n", t.TrusteeForm, (void *)t.ptstrName == &os, os.ObjectsPresent, !memcmp(&os.ObjectTypeGuid, &g, 16), os.pSid == (SID *)&g);
    BuildImpersonateTrusteeW(&t, &o);
    say("for another: %d %d\n", GetMultipleTrusteeW(&t) == &o, GetMultipleTrusteeOperationW(&t));

    // Three clusters: one glyph for a, one for b and c, two for d.
    WORD clusters[4] = {0, 1, 1, 2};
    SCRIPT_VISATTR looks[4] = {{0}};
    int widths[4] = {10, 20, 5, 7}, x[5], back2[6], v[4];
    SCRIPT_ANALYSIS a = {0};
    HRESULT r = 0;
    for (int i = 0; i < 4; i++) r |= ScriptCPtoX(i, FALSE, 4, 4, clusters, looks, widths, &a, &x[i]);
    r |= ScriptCPtoX(3, TRUE, 4, 4, clusters, looks, widths, &a, &x[4]);
    numbers("ScriptCPtoX", r, x, 5);
    r = ScriptGetLogicalWidths(&a, 4, 4, widths, clusters, looks, v); numbers("ScriptGetLogicalWidths", r, v, 4);
    int places[5] = {-1, 3, 7, 25, 42};
    for (int i = 0; i < 5; i++) { int c, after; r = ScriptXtoCP(places[i], 4, 4, clusters, looks, widths, &a, &c, &after); say("ScriptXtoCP %d: %lx %d %d\n", places[i], r, c, after); }
    // The same from right to left, with the glyphs as they are seen.
    WORD turned[4] = {3, 2, 2, 1};
    int seen[4] = {7, 5, 20, 10};
    a.fRTL = 1; a.fLayoutRTL = 1; r = 0;
    for (int i = 0; i < 4; i++) r |= ScriptCPtoX(i, FALSE, 4, 4, turned, looks, seen, &a, &x[i]);
    r |= ScriptCPtoX(3, TRUE, 4, 4, turned, looks, seen, &a, &x[4]);
    numbers("right to left", r, x, 5);
    for (int i = 0; i < 5; i++) { int c, after; r = ScriptXtoCP(places[i], 4, 4, turned, looks, seen, &a, &c, &after); say("ScriptXtoCP %d: %lx %d %d\n", places[i], r, c, after); }
    BYTE levels[6] = {0, 1, 2, 1, 0, 0};
    int order[6];
    r = ScriptLayout(6, levels, order, back2); numbers("ScriptLayout", r, order, 6); numbers("and back", r, back2, 6);
    SCRIPT_LOGATTR l[8];
    a.fRTL = 0; a.fLayoutRTL = 0;
    r = ScriptBreak(L"to be it", 8, &a, l);
    say("ScriptBreak %lx:", r); for (int i = 0; i < 8; i++) say(" %x", *(BYTE *)&l[i]); say("\n");
    SCRIPT_VISATTR j[4] = {{0}}; int spread[4];
    j[1].uJustification = SCRIPT_JUSTIFY_BLANK; j[3].uJustification = SCRIPT_JUSTIFY_BLANK;
    r = ScriptJustify(j, widths, 4, 9, 2, spread); numbers("ScriptJustify", r, spread, 4);
    const SCRIPT_PROPERTIES **sp; int scripts;
    r = ScriptGetProperties(&sp, &scripts); say("ScriptGetProperties %lx: %d, complex %d %d\n", r, scripts, sp[1]->fComplex, sp[2]->fComplex);

    HDC dc = CreateCompatibleDC(0);
    SCRIPT_CACHE cache = 0;
    WORD glyphs[3], same[3];
    r = ScriptGetCMap(dc, &cache, L"abc", 3, 0, glyphs); GetGlyphIndicesW(dc, L"abc", 3, same, 0);
    say("ScriptGetCMap %lx, same %d\n", r, !memcmp(glyphs, same, 6));
    long height; TEXTMETRICW tm; GetTextMetricsW(dc, &tm);
    r = ScriptCacheGetHeight(dc, &cache, &height); say("ScriptCacheGetHeight %lx, same %d\n", r, height == tm.tmHeight);
    SCRIPT_FONTPROPERTIES fp = {sizeof fp}; r = ScriptGetFontProperties(dc, &cache, &fp); GetGlyphIndicesW(dc, L" ", 1, same, 0);
    say("ScriptGetFontProperties %lx, the blank %d\n", r, fp.wgBlank == same[0]);
    SCRIPT_STRING_ANALYSIS line;
    r = ScriptStringAnalyse(dc, L"ab cd", 5, 16, -1, SSA_GLYPHS, 0, 0, 0, 0, 0, 0, &line);
    SIZE to2, whole; GetTextExtentPoint32W(dc, L"ab", 2, &to2); GetTextExtentPoint32W(dc, L"ab cd", 5, &whole);
    int at, c, after; ScriptStringCPtoX(line, 2, FALSE, &at); say("a line %lx: the third at %d", r, at == to2.cx);
    ScriptStringXtoCP(line, at, &c, &after); say(", back %d %d", c, after);
    ScriptStringCPtoX(line, 4, TRUE, &at); say(", the end %d", at == whole.cx);
    const SCRIPT_LOGATTR *la = ScriptString_pLogAttr(line); say(", the blank %d, a break %d\n", la[2].fWhiteSpace, la[3].fSoftBreak);
    ScriptStringFree(&line);
    SCRIPT_ITEM items[4]; int made; ULONG tags[4];
    HRESULT(WINAPI *itemize)(const WCHAR *, int, int, const void *, const void *, SCRIPT_ITEM *, ULONG *, int *) = of("usp10", "ScriptItemizeOpenType");
    r = itemize(L"abc", 3, 4, 0, 0, items, tags, &made); say("ScriptItemizeOpenType %lx: %d %.4s\n", r, made, (char *)tags);
    HRESULT(WINAPI *shape)(HDC, SCRIPT_CACHE *, SCRIPT_ANALYSIS *, ULONG, ULONG, int *, void **, int, const WCHAR *, int, int, WORD *, WORD *, WORD *, DWORD *, int *) = of("usp10", "ScriptShapeOpenType");
    HRESULT(WINAPI *place)(HDC, SCRIPT_CACHE *, SCRIPT_ANALYSIS *, ULONG, ULONG, int *, void **, int, const WCHAR *, const WORD *, const WORD *, int, const WORD *, const DWORD *, int, int *, GOFFSET *, ABC *) = of("usp10", "ScriptPlaceOpenType");
    WORD og[8], oc[8], op[8]; DWORD ol[8]; int om = 0, ow[8]; GOFFSET oo[8]; ABC abc = {0};
    r = shape(dc, &cache, &items[0].a, tags[0], 0, 0, 0, 0, L"abc", 3, 8, oc, op, og, ol, &om); GetGlyphIndicesW(dc, L"abc", 3, same, 0);
    say("ScriptShapeOpenType %lx: %d, same %d, clusters %d %d %d\n", r, om, !memcmp(og, same, 6), oc[0], oc[1], oc[2]);
    r = place(dc, &cache, &items[0].a, tags[0], 0, 0, 0, 0, L"abc", oc, op, 3, og, ol, om, ow, oo, &abc);
    say("ScriptPlaceOpenType %lx: the whole %d\n", r, (int)abc.abcB == ow[0] + ow[1] + ow[2]);

    say("lz32: %d\n", GetProcAddress(LoadLibraryA("lz32"), "LZCopy") != 0);
    BOOL(WINAPI *gone)(const char *) = of("wininet", "DeleteUrlCacheEntryA");
    c = gone("http://example.com/x"); say("DeleteUrlCacheEntryA %d %lu\n", c, GetLastError());
    say("InternetOpenA beside it: %d\n", GetProcAddress(GetModuleHandleA("wininet"), "InternetOpenA") != 0);
    ExitProcess(0);
}
