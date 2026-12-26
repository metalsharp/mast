// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The rarer functions of gdi32, netapi32, wtsapi32, userenv, dbghelp, pdh, powrprof and secur32, in both widths.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <lm.h>
#include <wtsapi32.h>
#include <userenv.h>
#include <pdh.h>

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

static const char *last(const char *t, char c) { const char *r = t; for (; *t; t++) if (*t == c) r = t; return r; }
static void *of(const char *dll, const char *name) {
    void *p = (void *)GetProcAddress(LoadLibraryA(dll), name);
    if (!p) { say("%s hasn't %s\n", dll, name); ExitProcess(1); }
    return p;
}
static int points;
static void CALLBACK dot(int x, int y, LPARAM data) { if (points++ < 12) say("%s%d,%d", points > 1 ? " " : (char *)data, x, y); }
static int CALLBACK object(void *p, LPARAM data) { *(int *)data += ((LOGPEN *)p)->lopnWidth.x; return 1; }
static BOOL CALLBACK file(LPCSTR path, void *data) { say("file %s\n", last(path, '\\') + 1); ++*(int *)data; return FALSE; }
static BOOL CALLBACK module64(PCSTR name, DWORD64 base, void *data) { if (base == (DWORD64)(ULONG_PTR)GetModuleHandleA(0)) ++*(int *)data; return TRUE; }
static void CALLBACK mode(int m, void *data) { *(int *)data = m; }

void start(void) {
    XFORM a = {2, 0, 0, 3, 5, 7}, b = {0, 1, -1, 0, 10, 20}, c;
    BOOL r = CombineTransform(&c, &a, &b);
    say("CombineTransform %d: %d %d %d %d %d %d\n", r, (int)c.eM11, (int)c.eM12, (int)c.eM21, (int)c.eM22, (int)c.eDx, (int)c.eDy);
    LineDDA(0, 0, 6, 3, dot, (LPARAM) "line: "); say("; %d points\n", points);
    points = 0; LineDDA(3, 3, 3, -1, dot, (LPARAM) "up: "); say("; %d points\n", points);

    HDC dc = CreateCompatibleDC(0);
    HBITMAP bm = CreateCompatibleBitmap(GetDC(0), 40, 40);
    SelectObject(dc, bm);
    PatBlt(dc, 0, 0, 40, 40, WHITENESS);
    POINT p[4] = {{5, 5}, {20, 5}, {20, 20}, {5, 20}};
    BYTE k[4] = {PT_MOVETO, PT_LINETO, PT_LINETO, PT_LINETO | PT_CLOSEFIGURE};
    r = PolyDraw(dc, p, k, 4);
    say("PolyDraw %d: %lx %lx %lx %lx\n", r, GetPixel(dc, 10, 5), GetPixel(dc, 20, 10), GetPixel(dc, 5, 12), GetPixel(dc, 10, 10));
    WORD g[3], h[3];
    DWORD n = GetGlyphIndicesA(dc, "abc", 3, g, 0);
    GetGlyphIndicesW(dc, L"abc", 3, h, 0);
    say("GetGlyphIndicesA %lu, same %d\n", n, !memcmp(g, h, 6));
    ABCFLOAT f; ABC i;
    BOOL (WINAPI *widths)(HDC, UINT, UINT, WORD *, ABCFLOAT *) = of("gdi32", "GetCharABCWidthsFloatI");
    r = widths(dc, 0, 1, g, &f); GetCharABCWidthsI(dc, 0, 1, g, &i);
    say("GetCharABCWidthsFloatI %d, same %d\n", r, f.abcfB == i.abcB && f.abcfA == i.abcA);
    POLYTEXTA pt = {3, 25, 2, "ab", 0, {0, 0, 0, 0}, 0};
    say("PolyTextOutA %d\n", PolyTextOutA(dc, &pt, 1));
    int pens = 0;
    say("EnumObjects %d", EnumObjects(dc, OBJ_PEN, (GOBJENUMPROC)object, (LPARAM)&pens)); say(", %d pens\n", pens);
    COLORADJUSTMENT ca; r = GetColorAdjustment(dc, &ca);
    say("GetColorAdjustment %d: %d %d\n", r, ca.caSize, ca.caRedGamma);
    say("SetICMMode %d %d\n", SetICMMode(dc, ICM_OFF), SetICMMode(dc, ICM_QUERY));

    WKSTA_INFO_102 *wi = 0;
    NET_API_STATUS (WINAPI *wksta)(LPWSTR, DWORD, void *) = of("netapi32", "NetWkstaGetInfo");
    NET_API_STATUS (WINAPI *server)(LPWSTR, DWORD, void *) = of("netapi32", "NetServerGetInfo");
    NET_API_STATUS (WINAPI *me)(LPWSTR, DWORD, void *) = of("netapi32", "NetWkstaUserGetInfo");
    NET_API_STATUS (WINAPI *size)(void *, DWORD *) = of("netapi32", "NetApiBufferSize");
    NET_API_STATUS (WINAPI *drop)(void *) = of("netapi32", "NetApiBufferFree");
    NET_API_STATUS (WINAPI *more)(void *, DWORD, void **) = of("netapi32", "NetApiBufferReallocate");
    NET_API_STATUS (WINAPI *get)(DWORD, void **) = of("netapi32", "NetApiBufferAllocate");
    WCHAR name[64]; DWORD nn = 64; GetComputerNameW(name, &nn);
    say("NetWkstaGetInfo %lu", wksta(0, 102, &wi));
    say(": %lu, same name %d, %ls, %lu.%lu, [%ls], %lu\n", wi->wki102_platform_id, !lstrcmpiW(name, wi->wki102_computername), wi->wki102_langroup, wi->wki102_ver_major, wi->wki102_ver_minor, wi->wki102_lanroot, wi->wki102_logged_on_users);
    drop(wi);
    SERVER_INFO_101 *si = 0;
    say("NetServerGetInfo %lu", server(0, 101, &si));
    say(": %lu, same name %d, %lu.%lu, %lx, [%ls]\n", si->sv101_platform_id, !lstrcmpiW(name, si->sv101_name), si->sv101_version_major, si->sv101_version_minor, si->sv101_type, si->sv101_comment);
    drop(si);
    WKSTA_USER_INFO_1 *ui = 0;
    WCHAR user[64]; nn = 64; GetUserNameW(user, &nn);
    say("NetWkstaUserGetInfo %lu", me(0, 1, &ui));
    say(": same user %d, same domain %d\n", !lstrcmpiW(user, ui->wkui1_username), !lstrcmpiW(name, ui->wkui1_logon_domain));
    drop(ui);
    char *q = 0; DWORD z = 0;
    say("buffers %lu", get(10, (void **)&q)); lstrcpyA(q, "abcdefghi");
    say(" %lu", more(q, 100, (void **)&q)); say(" %lu", size(q, &z)); say(" %d %s\n", z >= 100, q); drop(q);
    say("no level: %lu\n", wksta(0, 9, &wi));

    WTS_PROCESS_INFOA *pi = 0; DWORD count = 0; int mine = 0;
    r = WTSEnumerateProcessesA(0, 0, 1, &pi, &count);
    for (DWORD j = 0; j < count; j++) if (pi[j].ProcessId == GetCurrentProcessId()) { char me_[MAX_PATH]; GetModuleFileNameA(0, me_, MAX_PATH); mine += !lstrcmpiA(last(me_, '\\') + 1, pi[j].pProcessName); }
    say("WTSEnumerateProcessesA %d, mine %d\n", r, mine); WTSFreeMemory(pi);
    WTS_SESSION_INFO_1W *s = 0; DWORD level = 1;
    BOOL (WINAPI *sessions)(HANDLE, DWORD *, DWORD, WTS_SESSION_INFO_1W **, DWORD *) = of("wtsapi32", "WTSEnumerateSessionsExW");
    BOOL (WINAPI *freed)(int, void *, ULONG) = of("wtsapi32", "WTSFreeMemoryExW");
    r = sessions(0, &level, 0, &s, &count);
    say("WTSEnumerateSessionsExW %d %lu: %lu %d %ls, same user %d\n", r, count, s->SessionId, s->State, s->pSessionName, !lstrcmpiW(user, s->pUserName));
    say("freed %d\n", freed(2, s, count));

    HANDLE token; OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token);
    PROFILEINFOW pf = {sizeof pf}; pf.lpUserName = user;
    r = LoadUserProfileW(token, &pf);
    HKEY key; LONG e = RegCreateKeyW((HKEY)pf.hProfile, L"Software", &key);
    say("LoadUserProfileW %d, a key %ld", r, e); RegCloseKey(key);
    say(", unloaded %d\n", UnloadUserProfile(token, pf.hProfile));
    char d[MAX_PATH]; nn = 3;
    BOOL (WINAPI *profiles)(char *, DWORD *) = of("userenv", "GetProfilesDirectoryA");
    r = profiles(d, &nn); e = GetLastError(); say("GetProfilesDirectoryA %d %ld %lu", r, e, nn);
    r = profiles(d, &nn); say(", %d %s\n", r, d);

    // Folders: a file two deep is found.
    BOOL (WINAPI *make)(PCSTR) = of("dbghelp", "MakeSureDirectoryPathExists");
    BOOL (WINAPI *search)(PCSTR, PCSTR, PSTR) = of("dbghelp", "SearchTreeForFile");
    BOOL (WINAPI *each)(HANDLE, PCSTR, PCSTR, PSTR, void *, void *) = of("dbghelp", "EnumDirTree");
    BOOL (WINAPI *modules)(HANDLE, void *, void *) = of("dbghelp", "SymEnumerateModules64");
    char root[MAX_PATH], path[MAX_PATH], got[MAX_PATH] = "";
    GetTempPathA(MAX_PATH, root); lstrcatA(root, "mast-tree\\");
    wsprintfA(path, "%sone\\two\\name.txt", root);
    r = make(path);
    HANDLE hf = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); CloseHandle(hf);
    say("MakeSureDirectoryPathExists %d, a file in it %d\n", r, hf != INVALID_HANDLE_VALUE);
    r = search(root, "name.txt", got); say("SearchTreeForFile %d, the same %d\n", r, !lstrcmpiA(path, got));
    r = search(root, "other.txt", got); e = GetLastError(); say("another %d %ld\n", r, e);
    int files = 0;
    r = each(GetCurrentProcess(), root, "*.txt", 0, file, &files); say("EnumDirTree %d, %d\n", r, files);
    DeleteFileA(path); wsprintfA(path, "%sone\\two", root); RemoveDirectoryA(path); wsprintfA(path, "%sone", root); RemoveDirectoryA(path); RemoveDirectoryA(root);
    int found = 0;
    r = modules(GetCurrentProcess(), module64, &found); say("SymEnumerateModules64 %d, the program %d\n", r, found);

    PDH_STATUS (WINAPI *by_index)(LPCWSTR, DWORD, LPWSTR, DWORD *) = of("pdh", "PdhLookupPerfNameByIndexW");
    PDH_STATUS (WINAPI *by_name)(LPCWSTR, LPCWSTR, DWORD *) = of("pdh", "PdhLookupPerfIndexByNameW");
    PDH_STATUS (WINAPI *make_path)(PDH_COUNTER_PATH_ELEMENTS_A *, LPSTR, DWORD *, DWORD) = of("pdh", "PdhMakeCounterPathA");
    WCHAR t[80]; nn = 80;
    e = by_index(0, 238, t, &nn); say("pdh 238: %lx %ls", e, t);
    e = by_name(0, L"% Processor Time", &nn); say(", %lx %lu\n", e, nn);
    PDH_COUNTER_PATH_ELEMENTS_A pe = {0, "Process", "game", "launcher", 2, "% Processor Time"};
    nn = MAX_PATH; e = make_path(&pe, d, &nn, 0); say("path: %lx %s\n", e, d);

    HRESULT (WINAPI *power)(ULONG, void *, void *, void **) = of("powrprof", "PowerRegisterForEffectivePowerModeNotifications");
    int m = -1; void *reg = 0;
    e = power(1, mode, &m, &reg); say("power mode: %lx, %d\n", e, m);
    LONG (NTAPI *logons)(ULONG *, LUID **) = of("secur32", "LsaEnumerateLogonSessions");
    LUID *ids = 0; ULONG k2 = 0; e = logons(&k2, &ids);
    TOKEN_STATISTICS st; DWORD un; GetTokenInformation(token, TokenStatistics, &st, sizeof st, &un);
    say("logon sessions: %lx %lu, the token's %d\n", e, k2, !memcmp(ids, &st.AuthenticationId, 8));

    // GetDIBits needs the header's first six members alone: whatever is in the others means nothing. At the end of a page, as on a stack.
    char *page = VirtualAlloc(0, 0x2000, MEM_RESERVE, PAGE_NOACCESS);
    VirtualAlloc(page, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    HBITMAP bits1 = CreateBitmap(4, 4, 1, 1, 0);
    for (int depth = 24; depth <= 32; depth += 8) {
        BITMAPINFOHEADER *bi = (void *)(page + 0x1000 - sizeof *bi);
        memset(bi, 0xAB, sizeof *bi);
        bi->biSize = sizeof *bi; bi->biWidth = 4; bi->biHeight = 4; bi->biPlanes = 1; bi->biBitCount = depth; bi->biCompression = BI_RGB;
        DWORD pixels[16];
        say("rows %d\n", GetDIBits(dc, bits1, 0, 4, pixels, (BITMAPINFO *)bi, DIB_RGB_COLORS));
    }
    ExitProcess(0);
}
