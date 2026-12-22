// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// kernel32's functions that few programs import, but that stop one that does if they are missing: formats that are
// enumerated, calendars, transacted files and the old file functions, backup streams, private namespaces, continue
// handlers, delay-loaded functions, heaps of a snapshot, packages' names, and the console's rarer functions.
#include <windows.h>
#include <tlhelp32.h>

void *memset(void *p, int c, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = (char)c; return p; }
void *memcpy(void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = ((const char *)q)[i]; return p; }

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
    void *p = (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), name);
    if (!p) say("no %s\n", name);
    return p;
}
#define GET(result, name, ...) result (WINAPI *name##_)(__VA_ARGS__) = function(#name)

static int count;
static BOOL CALLBACK text_a(LPSTR t) { if (count++ < 3) say("  %s\n", t); return TRUE; }
static BOOL CALLBACK text_w(LPWSTR t) { if (count++ < 3) say("  %ls\n", t); return TRUE; }
static BOOL CALLBACK date_a(LPSTR t, CALID c) { if (count++ < 3) say("  %lu %s\n", c, t); return TRUE; }
static BOOL CALLBACK one(LPWSTR t) { (void)t; count++; return FALSE; }
static BOOL CALLBACK language(LPSTR t, LONG_PTR p) { if (p == 5 && lstrcmpiA(t, "0409") == 0) count++; return TRUE; }
static BOOL CALLBACK page(LPSTR t) { if (!lstrcmpA(t, "1252") || !lstrcmpA(t, "65001")) count++; return TRUE; }
static BOOL CALLBACK place(GEOID g) { if (g == 244) count++; return TRUE; }
static void formats(void) {
    char t[200];
    WCHAR w[200];
    DWORD n;
    say("times: %d\n", EnumTimeFormatsA(text_a, 0x409, 0));
    count = 0;
    say("dates: %d\n", EnumDateFormatsW(text_w, 0x409, DATE_LONGDATE));
    count = 0;
    say("with calendars: %d\n", EnumDateFormatsExA(date_a, 0x409, DATE_SHORTDATE));
    count = 0;
    EnumTimeFormatsW(one, 0x409, 0);
    say("stopped after %d\n", count);
    count = 0;
    say("months: %d\n", EnumCalendarInfoA(text_a, 0x409, CAL_GREGORIAN, CAL_SMONTHNAME2));
    count = 0;
    EnumUILanguagesA(language, 0, 5);
    say("languages: %d\n", count);
    count = 0;
    EnumSystemCodePagesA(page, CP_INSTALLED);
    say("pages: %d\n", count);
    count = 0;
    EnumSystemGeoID(GEOCLASS_NATION, 0, place);
    say("places: %d\n", count);
    say("calendar: %d", GetCalendarInfoA(0x409, CAL_GREGORIAN, CAL_SDAYNAME1, t, sizeof t, NULL));
    say(" %s", t);
    say(" %d", GetCalendarInfoW(0x409, CAL_GREGORIAN, CAL_ICALINTVALUE | CAL_RETURN_NUMBER, NULL, 0, &n));
    say(" %lu\n", n);
    say("number: %d", GetNumberFormatA(0x409, 0, "-1234567.891", NULL, t, sizeof t));
    say(" %s", t);
    NUMBERFMTA f = { 3, 1, 3, ",", ".", 1 };
    say(" %d", GetNumberFormatA(0x409, 0, "-1234567.891", &f, t, sizeof t));
    say(" %s", t);
    say(" %d", GetCurrencyFormatA(0x409, 0, "1234.5", NULL, t, sizeof t));
    say(" %s\n", t);
    say("duration: %d", GetDurationFormat(0x409, 0, NULL, 36610000000ULL, L"hh:mm:ss", w, 200));
    say(" %ls\n", w);
    int found = 0;
    say("found: %d", FindNLSString(0x409, FIND_FROMSTART | NORM_IGNORECASE, L"One TWO three", -1, L"two", -1, &found));
    say(" %d", found);
    say(" %d\n", FindStringOrdinal(FIND_FROMEND, L"abcabc", -1, L"BC", -1, TRUE));
    say("folded: %d", FoldStringA(MAP_FOLDDIGITS, "12", -1, t, sizeof t));
    say(" %s, default %lx, group %d\n", t, ConvertDefaultLocale(LOCALE_NEUTRAL) != 0 ? 1UL : 0UL, IsValidLanguageGroup(1, LGRPID_INSTALLED));
}
static BOOL CALLBACK resource_type(HMODULE m, LPSTR t, LONG_PTR p) { (void)m; (void)p; if (IS_INTRESOURCE(t) || t[0]) count++; return TRUE; }
static BOOL CALLBACK resource_name(HMODULE m, LPCSTR t, LPSTR n, LONG_PTR p) { (void)t; if (FindResourceExA(m, RT_VERSION, n, 0)) *(int *)p += 1; return TRUE; }
static void resources(void) {
    GET(BOOL, EnumResourceTypesExA, HMODULE, ENUMRESTYPEPROCA, LONG_PTR, DWORD, LANGID);
    HMODULE m = GetModuleHandleA("kernel32.dll");
    count = 0;
    BOOL r = EnumResourceTypesExA_(m, resource_type, 0, 0, 0);
    int found = 0;
    EnumResourceNamesA(m, RT_VERSION, resource_name, (LONG_PTR)&found);
    say("resources: %d %d %d", r, count > 0, found);
    SetLastError(0);
    HRSRC none = FindResourceExA(m, "nothing", "#1", 0);
    say(" %d %lu\n", none != NULL, GetLastError());
}
static void files(void) {
    char t[300], name[300];
    WCHAR w[300];
    GetTempPathA(200, t);
    wsprintfA(name, "%srest-%lu.txt", t, GetCurrentProcessId());
    HFILE f = _lcreat(name, 0);
    say("old files: %d", (int)_lwrite(f, "0123456789", 10));
    say(" %d", (int)_llseek(f, 4, 0));
    _lclose(f);
    f = _lopen(name, OF_READ);
    say(" %d", (int)_llseek(f, 4, 0));
    memset(t, 0, sizeof t);
    say(" %d %s", (int)_lread(f, t, 100), t);
    say(" %d", (int)_lclose(f));
    say(" %d\n", (int)_lopen("C:\\nothing\\nowhere", OF_READ));
    // A backup stream has a head for the data, 20 bytes, and the data.
    HANDLE h = CreateFileA(name, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    void *context = NULL;
    DWORD got = 0;
    BYTE b[100];
    memset(b, 0, sizeof b);
    BOOL r = BackupRead(h, b, 20, &got, FALSE, FALSE, &context);
    say("backup: %d %lu, stream %lu of %lu", r, got, *(DWORD *)b, *(DWORD *)(b + 8));
    r = BackupRead(h, b, 100, &got, FALSE, FALSE, &context);
    say(", %d %lu", r, got);
    BackupRead(h, NULL, 0, &got, TRUE, FALSE, &context);
    CloseHandle(h);
    GET(HANDLE, CreateFileTransactedA, LPCSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE, HANDLE, PUSHORT, PVOID);
    HANDLE bad = CreateFileTransactedA_(name, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL, INVALID_HANDLE_VALUE, NULL, NULL);
    say(", no transaction %d\n", bad == INVALID_HANDLE_VALUE);
    GET(DWORD, GetTempPath2A, DWORD, LPSTR);
    say("folder: %d", GetTempPath2A_(300, t) == (DWORD)lstrlenA(t));
    BOOL legal = 5, blanks = 5;
    char dos[20];
    CheckNameLegalDOS8Dot3A("read me.txt", dos, 20, &blanks, &legal);
    say(", %d %d %s", legal, blanks, dos);
    CheckNameLegalDOS8Dot3W(L"longer than that.text", NULL, 0, NULL, &legal);
    say(", %d", legal);
    DWORD n = 300;
    DnsHostnameToComputerNameW(L"a-long-host-name-here.example.com", w, &n);
    say(", %ls %lu", w, n);
    say(", %d\n", DeleteFileA(name));
    WritePrivateProfileStructA("part", "key", "abc", 3, name);
    memset(t, 0, sizeof t);
    say("profile: %d", GetPrivateProfileStructA("part", "key", t, 3, name));
    say(" %s %d\n", t, DeleteFileA(name));
    GET(DWORD, GetProcessVersion, DWORD);
    say("version: %d\n", GetProcessVersion_(0) == GetProcessVersion_(GetCurrentProcessId()));
}
static void spaces(void) {
    GET(HANDLE, CreateBoundaryDescriptorA, LPCSTR, ULONG);
    GET(BOOL, AddSIDToBoundaryDescriptor, HANDLE *, PSID);
    GET(HANDLE, CreatePrivateNamespaceA, void *, void *, LPCSTR);
    GET(HANDLE, OpenPrivateNamespaceA, void *, LPCSTR);
    GET(BOOLEAN, ClosePrivateNamespace, HANDLE, ULONG);
    GET(void, DeleteBoundaryDescriptor, HANDLE);
    char name[50];
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD size = sizeof sid;
    CreateWellKnownSid(WinWorldSid, NULL, sid, &size);
    wsprintfA(name, "rest%lu", GetCurrentProcessId());
    HANDLE b = CreateBoundaryDescriptorA_(name, 0), other = CreateBoundaryDescriptorA_(name, 0);
    say("spaces: %d", AddSIDToBoundaryDescriptor_(&b, sid));
    HANDLE h = CreatePrivateNamespaceA_(NULL, b, "mine");
    say(" %d", h != NULL);
    HANDLE again = CreatePrivateNamespaceA_(NULL, b, "mine");
    say(" %d %lu", again != NULL, GetLastError());
    again = OpenPrivateNamespaceA_(b, "mine");
    say(" %d", again != NULL);
    say(" %d", ClosePrivateNamespace_(again, 0));
    again = OpenPrivateNamespaceA_(other, "mine");
    say(" %d %lu", again != NULL, GetLastError());
    HANDLE e = CreateEventA(NULL, TRUE, FALSE, "mine\\event");
    say(" %d", e != NULL);
    CloseHandle(e);
    say(" %d\n", ClosePrivateNamespace_(h, 1));
    DeleteBoundaryDescriptor_(b);
    DeleteBoundaryDescriptor_(other);
}
static int order[4], turns;
static LONG CALLBACK handles(PEXCEPTION_POINTERS p) { (void)p; order[turns++ & 3] = 1; return EXCEPTION_CONTINUE_EXECUTION; }
static LONG CALLBACK continues(PEXCEPTION_POINTERS p) { order[turns++ & 3] = p->ExceptionRecord->ExceptionCode == 0xE1234567 ? 2 : 9; return EXCEPTION_CONTINUE_SEARCH; }
static LONG CALLBACK last(PEXCEPTION_POINTERS p) { (void)p; order[turns++ & 3] = 3; return EXCEPTION_CONTINUE_EXECUTION; }
static void handlers(void) {
    void *v = AddVectoredExceptionHandler(1, handles);
    void *b = AddVectoredContinueHandler(0, last), *a = AddVectoredContinueHandler(1, continues);
    RaiseException(0xE1234567, 0, 0, NULL);
    say("handlers: %d, %d %d %d,", turns, order[0], order[1], order[2]);
    say(" %lu %lu", RemoveVectoredContinueHandler(a), RemoveVectoredContinueHandler(b));
    turns = 0;
    RaiseException(0xE1234567, 0, 0, NULL);
    say(" %d", turns);
    say(" %lu %lu\n", RemoveVectoredExceptionHandler(v), RemoveVectoredContinueHandler(a));
}
static void heaps(void) {
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPHEAPLIST, 0);
    HEAPLIST32 l = { sizeof l };
    int n = 0, mine = 0, fixed = 0;
    HANDLE own = HeapCreate(0, 0, 0);
    char *p = HeapAlloc(own, 0, 1234);
    for (BOOL r = Heap32ListFirst(h, &l); r; r = Heap32ListNext(h, &l)) {
        n++;
        if (l.dwFlags & HF32_DEFAULT) mine += (HANDLE)l.th32HeapID == GetProcessHeap();
        if ((HANDLE)l.th32HeapID != own) continue;
        HEAPENTRY32 e = { sizeof e };
        for (r = Heap32First(&e, GetCurrentProcessId(), l.th32HeapID); r; r = Heap32Next(&e)) if (e.dwAddress == (ULONG_PTR)p) fixed += e.dwFlags == LF32_FIXED && e.dwBlockSize >= 1234;
    }
    say("heaps: %d %d %d", n > 1, mine, fixed);
    say(" %lu", GetLastError());
    l.dwSize = 1;
    say(" %d", Heap32ListFirst(h, &l));
    say(" %lu", GetLastError());
    char c[4] = "abc", d[4];
    SIZE_T got = 0;
    say(" %d", Toolhelp32ReadProcessMemory(0, c, d, 4, &got));
    say(" %d %s\n", (int)got, d);
    HeapDestroy(own);
    CloseHandle(h);
}
// What a linker makes for a DLL that is loaded late, by hand.
static struct { DWORD attributes, name, module, table, names, bound, unload, time; } late;
static HMODULE late_module;
static ULONG_PTR late_table[3], late_names[3];
static const char late_dll[] = "version.dll";
static struct { WORD hint; char name[30]; } late_one = { 0, "GetFileVersionInfoSizeA" }, late_two = { 0, "NoSuchFunction" };
static int hooked;
static void *WINAPI hook(ULONG reason, ULONG_PTR *info) {
    // Its members are a pointer's size, with the number of them for the first.
    hooked = reason == 4 && ((DWORD *)info)[0] >= 36 && !lstrcmpA((char *)info[3], "version.dll") && !lstrcmpA((char *)info[5], "NoSuchFunction");
    return (void *)&hooked;
}
static void delayed(void) {
    GET(void *, ResolveDelayLoadedAPI, void *, void *, void *, void *, void *, ULONG);
    ULONG_PTR base = (ULONG_PTR)GetModuleHandleA(NULL);
    late.attributes = 1;
    late.name = (DWORD)((ULONG_PTR)late_dll - base);
    late.module = (DWORD)((ULONG_PTR)&late_module - base);
    late.table = (DWORD)((ULONG_PTR)late_table - base);
    late.names = (DWORD)((ULONG_PTR)late_names - base);
    late_names[0] = (ULONG_PTR)&late_one - base;
    late_names[1] = (ULONG_PTR)&late_two - base;
    void *p = ResolveDelayLoadedAPI_((void *)base, &late, NULL, NULL, &late_table[0], 0);
    say("late: %d %d", p == (void *)GetProcAddress(GetModuleHandleA("version.dll"), "GetFileVersionInfoSizeA"), late_table[0] == (ULONG_PTR)p);
    say(" %d", late_module == GetModuleHandleA("version.dll"));
    p = ResolveDelayLoadedAPI_((void *)base, &late, hook, NULL, &late_table[1], 0);
    say(" %d %d\n", hooked, p == (void *)&hooked);
}
static void packages(void) {
    GET(LONG, PackageFamilyNameFromFullName, PCWSTR, UINT32 *, PWSTR);
    GET(LONG, ParseApplicationUserModelId, PCWSTR, UINT32 *, PWSTR, UINT32 *, PWSTR);
    GET(LONG, AppPolicyGetWindowingModel, HANDLE, int *);
    WCHAR a[100], b[100];
    UINT32 n = 100, m = 100;
    int model = 0;
    say("packages: %ld", PackageFamilyNameFromFullName_(L"Some.App_1.2.3.4_x64__0123456789abc", &n, a));
    say(" %ls %lu", a, (DWORD)n);
    n = 3;
    say(" %ld", PackageFamilyNameFromFullName_(L"Some.App_1.2.3.4_x64__0123456789abc", &n, a));
    say(" %lu", (DWORD)n);
    n = 100;
    say(" %ld", ParseApplicationUserModelId_(L"Some.App_0123456789abc!Main", &n, a, &m, b));
    say(" %ls %ls", a, b);
    AppPolicyGetWindowingModel_((HANDLE)(LONG_PTR)-6, &model);
    say(" %d\n", model);
}
static LONG called;
static VOID CALLBACK finished(DWORD code, DWORD size, LPOVERLAPPED o) { (void)o; if (!code && size == 5) InterlockedIncrement(&called); }
static void others(void) {
    char name[60], c[10] = { 0 };
    DWORD n;
    wsprintfA(name, "\\\\.\\pipe\\rest%lu", GetCurrentProcessId());
    HANDLE server = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 0, 1, 100, 100, 0, NULL);
    HANDLE client = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    OVERLAPPED o = { 0 };
    say("others: %d", BindIoCompletionCallback(server, finished, 0));
    ReadFile(server, c, 5, NULL, &o);
    WriteFile(client, "hello", 5, &n, NULL);
    for (int i = 0; i < 200 && !called; i++) Sleep(10);
    say(" %ld %s", called, c);
    CloseHandle(client);
    CloseHandle(server);
    DWORD slot = TlsAlloc();
    TlsSetValue(slot, (void *)77);
    GET(PVOID, TlsGetValue2, DWORD);
    SetLastError(5);
    say(" %d %lu", (int)(ULONG_PTR)TlsGetValue2_(slot), GetLastError());
    GET(BOOL, SetEnvironmentStringsW, LPWCH);
    SetEnvironmentVariableA("OLD", "1");
    LPWCH all = GetEnvironmentStringsW();
    say(" %d", SetEnvironmentStringsW_(L"ONE=1\0TWO=22\0"));
    say(" %lu", GetEnvironmentVariableA("OLD", c, 10));
    say(" %lu", GetEnvironmentVariableA("TWO", c, 10));
    say(" %s", c);
    SetEnvironmentStringsW_(all);
    say(" %lu\n", GetEnvironmentVariableA("OLD", c, 10));
    CONSOLE_SELECTION_INFO selection;
    char title[300], original[300];
    SetConsoleTitleA("a title");
    say("console: %d", GetConsoleSelectionInfo(&selection));
    n = GetConsoleTitleA(title, 300);
    say(" %lu %s", n, title);
    say(" %d", GetConsoleOriginalTitleA(original, 300) > 0);
    say(" %d", SetConsoleActiveScreenBuffer(NULL));
    say(" %lu\n", GetLastError());
    GET(HRESULT, CreatePseudoConsole, COORD, HANDLE, HANDLE, DWORD, void **);
    GET(DWORD, PssCaptureSnapshot, HANDLE, DWORD, DWORD, void **);
    COORD size = { 80, 25 };
    void *none = NULL;
    say("refused: %lx", CreatePseudoConsole_(size, NULL, NULL, 0, &none));
    say(" %lu", PssCaptureSnapshot_(GetCurrentProcess(), 0, 0, &none));
    say(" %d", SetComputerNameA("other"));
    say(" %lu", GetLastError());
    say(" %lu\n", GetTapeStatus(NULL));
}
// Every one of these is there, as a program that imports it by name asks.
static const char *const names[] = {
    "EnumDateFormatsExEx", "EnumCalendarInfoExEx", "GetGeoInfoEx", "NotifyUILanguageChange", "IsValidNLSVersion", "GetStringScripts",
    "FindFirstStreamTransactedW", "CreateDirectoryTransactedA", "LZOpenFileA", "LZCopy", "GetExpandedNameW", "BackupSeek", "SetVolumeMountPointA",
    "GetCommConfig", "CreateTapePartition", "ReadConsoleOutputA", "ScrollConsoleScreenBufferW", "AddConsoleAliasA", "ClosePseudoConsole",
    "FlsGetValue2", "ResolveDelayLoadsFromDll", "OpenPackageInfoByFullName", "CreateFileMappingNumaA", "MapViewOfFileExNuma", "IsBadHugeReadPtr",
    "SetTimerQueueTimer", "CreateFile3", "ReadDirectoryChangesExW", "GetFirmwareEnvironmentVariableExA", "GetNumaProximityNodeEx",
    "QueryIoRingCapabilities", "K32EnumDeviceDrivers", "EnumerateLocalComputerNamesW", "GetDiskSpaceInformationA", "CopyExtendedContext",
    "RegisterApplicationRecoveryCallback", "AllocateUserPhysicalPages", "PssWalkSnapshot", "CreateEnclave", "WerRegisterExcludedMemoryBlock", "WriteProfileSectionA",
    "GetNamedPipeClientComputerNameW", "SetSystemFileCacheSize", "HeapSummary", "ReadThreadProfilingData", "SetCalendarInfoA", "SetTimeZoneInformation" };
void start(void) {
    int there = 0;
    formats();
    resources();
    files();
    spaces();
    handlers();
    heaps();
    delayed();
    packages();
    others();
    for (int i = 0; i < (int)(sizeof names / sizeof *names); i++) there += function(names[i]) != NULL;
    say("names: %d of %d\n", there, (int)(sizeof names / sizeof *names));
    ExitProcess(0);
}
