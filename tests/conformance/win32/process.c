// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The process: its environment, modules and storage, the system, time, and what waits.

#include "../test.h"

static wchar w[600];
static char a[600];
static u32 n;

static void environment(void) {
    FOR(SetEnvironmentVariableA); CASE("new"); LAST(SetEnvironmentVariableA("MAST_TEST", "value"), 1, ANY);
    FOR(GetEnvironmentVariableA); CASE("there"); LAST(GetEnvironmentVariableA("mast_test", a, 600), 5, ANY); TEXT("value", a, "value"); CASE("too small gives the size with the zero"); IS("result", GetEnvironmentVariableA("MAST_TEST", a, 3), 6); CASE("none"); LAST(GetEnvironmentVariableA("NO_SUCH", a, 600), 0, ERROR_ENVVAR_NOT_FOUND);
    FOR(ExpandEnvironmentStringsA); CASE("known and unknown"); IS("result", ExpandEnvironmentStringsA("[%MAST_TEST%] %NO_SUCH% %", a, 600), 20); TEXT("text", a, "[value] %NO_SUCH% %");
    FOR(SetEnvironmentVariableA); CASE("NULL deletes"); SetEnvironmentVariableA("MAST_TEST", 0); LAST(GetEnvironmentVariableA("MAST_TEST", a, 600), 0, ERROR_ENVVAR_NOT_FOUND); CASE("a name with ="); LAST(SetEnvironmentVariableA("A=B", "x"), 0, ERROR_INVALID_PARAMETER);
    FOR(GetEnvironmentStringsW); CASE("a block"); wchar *block = GetEnvironmentStringsW(); TRUE_("result", block); int found = 0; for (wchar *p = block; *p; p += lstrlenW(p) + 1) { wchar *e = p + 1; while (*e && *e != '=') e++; if (*e) found++; } TRUE_("each has a name and a value", found > 5); FOR(FreeEnvironmentStringsW); CASE("a block"); IS("result", FreeEnvironmentStringsW(block), 1);
    FOR(GetCommandLineW); CASE("has the program"); TRUE_("result", lstrlenW(GetCommandLineW()) > 4);
    STARTUPINFOA s; FOR(GetStartupInfoA); CASE("this process"); GetStartupInfoA(&s); IS("size", s.size, sizeof s);
    FOR(GetWindowsDirectoryA); CASE("the folder"); IS("result", GetWindowsDirectoryA(a, 600), 10); TEXT("path", a, "C:\\Windows"); FOR(GetSystemDirectoryA); CASE("too small"); IS("result", GetSystemDirectoryA(a, 2), 20); CASE("the folder"); GetSystemDirectoryA(a, 600); TRUE_("path", lstrcmpiA(a, "C:\\Windows\\system32") == 0);
}

static int called;
static void count_call(void *value) { called += (int)(u64)value; }
static void modules(void) {
    HANDLE k = GetModuleHandleA("kernel32"), self = GetModuleHandleA(0), h;
    FOR(GetModuleHandleA); CASE("without .dll"); TRUE_("result", k); CASE("with it, in any case"); IS("the same", GetModuleHandleA("KERNEL32.DLL") == k, 1); CASE("none"); LAST(GetModuleHandleA("nothing"), 0, ERROR_MOD_NOT_FOUND); CASE("the program"); IS("starts as a PE image does", *(u16 *)self, 0x5A4D);
    FOR(GetProcAddress); CASE("a name"); IS("the function", GetProcAddress(k, "GetTickCount") != 0, 1); CASE("another case"); LAST(GetProcAddress(k, "gettickcount"), 0, ERROR_PROC_NOT_FOUND); CASE("none"); LAST(GetProcAddress(k, "NoSuchFunction"), 0, ERROR_PROC_NOT_FOUND); CASE("a forwarder"); u32 (*last)(void) = GetProcAddress(k, "GetLastError"); SetLastError(77); IS("what it gives", last(), 77);
    FOR(LoadLibraryA); CASE("a DLL that is loaded"); IS("the same", LoadLibraryA("kernel32.dll") == k, 1); CASE("none"); LAST(LoadLibraryA("nothing.dll"), 0, ERROR_MOD_NOT_FOUND); CASE("one that wasn't loaded"); h = LoadLibraryA("version.dll"); TRUE_("result", h); TRUE_("a function", GetProcAddress(h, "VerQueryValueA")); FOR(FreeLibrary); CASE("a DLL"); LAST(FreeLibrary(h), 1, ANY);
    FOR(GetModuleHandleExA); CASE("an address in it"); IS("result", GetModuleHandleExA(4 | 2, (void *)modules, &h), 1); IS("module", h == self, 1); FOR(GetModuleFileNameA); CASE("the program"); n = GetModuleFileNameA(0, a, 600); IS("length", n, text_length(a)); TRUE_("a whole path", a[1] == ':' && a[2] == '\\'); CASE("too small"); LAST(GetModuleFileNameA(0, a, 5), 5, ERROR_INSUFFICIENT_BUFFER); IS("ends with a zero", a[4], 0);

    FOR(TlsAlloc); CASE("a slot"); u32 slot = TlsAlloc(); TRUE_("result", slot < 1088); IS("starts as 0", TlsGetValue(slot), 0); FOR(TlsSetValue); CASE("a slot"); LAST(TlsSetValue(slot, (void *)5), 1, ANY); FOR(TlsGetValue); CASE("a slot"); SetLastError(7); IS("value", TlsGetValue(slot), 5); IS("last error is cleared", GetLastError(), 0); FOR(TlsFree); CASE("a slot"); LAST(TlsFree(slot), 1, ANY); CASE("no slot"); LAST(TlsSetValue(5000, 0), 0, ERROR_INVALID_PARAMETER);
    FOR(FlsAlloc); CASE("with a callback"); slot = FlsAlloc((void *)count_call); TRUE_("result", slot != INVALID_SIZE); FlsSetValue(slot, (void *)3); IS("value", FlsGetValue(slot), 3); FOR(FlsFree); CASE("calls the callback"); IS("result", FlsFree(slot), 1); IS("with the value", called, 3);

    FOR(GetExitCodeProcess); CASE("itself"); LAST(GetExitCodeProcess(GetCurrentProcess(), &n), 1, ANY); IS("STILL_ACTIVE", n, 259); FOR(GetCurrentProcess); CASE("a pseudo handle"); IS("result", GetCurrentProcess(), INVALID); FOR(GetCurrentThread); CASE("a pseudo handle"); IS("result", GetCurrentThread(), -2); FOR(GetProcessId); CASE("itself"); IS("result", GetProcessId(GetCurrentProcess()), GetCurrentProcessId());
    FOR(DuplicateHandle); CASE("the pseudo handle becomes a real one"); LAST(DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &h, 0, 0, 2), 1, ANY); IS("the same process", GetProcessId(h), GetCurrentProcessId()); CloseHandle(h);
    OSVERSIONINFOEXW v = {sizeof v}; FOR(RtlGetVersion); CASE("Windows 11 25H2"); IS("result", RtlGetVersion(&v), 0); IS("major", v.major, 10); IS("minor", v.minor, 0); IS("build", v.build, 26200); IS("platform", v.platform, 2); IS("a workstation", v.product, 1);
    u64 mask = VerSetConditionMask(VerSetConditionMask(0, 2, 3), 1, 3); FOR(VerifyVersionInfoW); CASE("at least 6.1"); v.major = 6; v.minor = 1; LAST(VerifyVersionInfoW(&v, 3, mask), 1, ANY); CASE("at least 11.0"); v.major = 11; LAST(VerifyVersionInfoW(&v, 3, mask), 0, ERROR_OLD_WIN_VERSION);
    FOR(RtlVerifyVersionInfo); CASE("at least 11.0"); IS("result", (u32)RtlVerifyVersionInfo(&v, 3, mask), 0xC0000059u); CASE("at least 6.1"); v.major = 6; IS("result", RtlVerifyVersionInfo(&v, 3, mask), 0); CASE("nothing to compare"); IS("result", (u32)RtlVerifyVersionInfo(&v, 0, mask), 0xC000000Du);
    FOR(IsProcessorFeaturePresent); CASE("SSE2, which only x64 has"); IS("result", IsProcessorFeaturePresent(10), ARCHITECTURE == 9); CASE("compare and exchange of 16 bytes"); TRUE_("result", IsProcessorFeaturePresent(14));
}

static void times(void) {
    SYSTEMTIME t = {2000, 2, 0, 29, 1, 2, 3, 4}, u; FILETIME f, g; u64 x, y;
    FOR(SystemTimeToFileTime); CASE("29 February 2000"); LAST(SystemTimeToFileTime(&t, &f), 1, ANY); x = (u64)f.high << 32 | f.low; IS("units of 100 ns", x, 125962597230040000); CASE("29 February 2001"); t.year = 2001; LAST(SystemTimeToFileTime(&t, &g), 0, ERROR_INVALID_PARAMETER);
    FOR(FileTimeToSystemTime); CASE("and back"); LAST(FileTimeToSystemTime(&f, &u), 1, ANY); IS("year", u.year, 2000); IS("month", u.month, 2); IS("day", u.day, 29); IS("hour", u.hour, 1); IS("milliseconds", u.ms, 4); IS("Tuesday", u.weekday, 2); CASE("0 is 1601"); f.low = f.high = 0; FileTimeToSystemTime(&f, &u); IS("year", u.year, 1601); IS("Monday", u.weekday, 1); CASE("from 2^63 on"); f.high = 0x80000000; LAST(FileTimeToSystemTime(&f, &u), 0, ERROR_INVALID_PARAMETER);
    FOR(CompareFileTime); CASE("earlier"); f.high = 1; g.high = 2; g.low = 0; IS("result", CompareFileTime(&f, &g), -1); CASE("the same"); IS("result", CompareFileTime(&f, &f), 0);
    FOR(QueryPerformanceFrequency); CASE("never 0"); IS("result", QueryPerformanceFrequency(&x), 1); TRUE_("frequency", x); FOR(QueryPerformanceCounter); CASE("goes on"); QueryPerformanceCounter(&x); FOR(Sleep); CASE("20 ms"); u64 tick = GetTickCount64(); Sleep(20); QueryPerformanceCounter(&y); u64 hz; QueryPerformanceFrequency(&hz); TRUE_("took as long", (y - x) * 1000 / hz >= 19); TRUE_("ticks too", GetTickCount64() - tick >= 10);
    FOR(GetSystemTimeAsFileTime); CASE("as GetSystemTime"); GetSystemTimeAsFileTime(&f); GetSystemTime(&u); SystemTimeToFileTime(&u, &g); x = (u64)f.high << 32 | f.low; y = (u64)g.high << 32 | g.low; TRUE_("within a second", x - y + 10000000 < 20000000); FOR(LocalFileTimeToFileTime); CASE("undoes FileTimeToLocalFileTime"); FileTimeToLocalFileTime(&f, &g); LocalFileTimeToFileTime(&g, &g); IS("low", g.low, f.low); IS("high", g.high, f.high);
    FOR(SetLocalTime); CASE("a process without SeSystemtimePrivilege enabled"); GetLocalTime(&u); LAST(SetLocalTime(&u), 0, 1314);
    FOR(SetSystemTime); CASE("a process without SeSystemtimePrivilege enabled"); GetSystemTime(&u); LAST(SetSystemTime(&u), 0, 1314);
    { u32 node = 7; FOR(GetNumaHighestNodeNumber); CASE("one node"); LAST(GetNumaHighestNodeNumber(&node), 1, ANY); IS("the highest", node, 0); }
    { unsigned char n[4] = {9, 9, 9, 9}; FOR(GetCurrentProcessorNumberEx); CASE("group 0"); GetCurrentProcessorNumberEx(n); IS("Group", n[0] | n[1] << 8, 0); IS("Reserved", n[3], 0); }
    { u32 length = 0; FOR(GetCurrentPackageId); CASE("a desktop program"); IS("result", GetCurrentPackageId(&length, 0), 15700); }
    { FOR(GetActiveProcessorGroupCount); CASE("one group"); IS("result", GetActiveProcessorGroupCount(), 1);
      FOR(GetMaximumProcessorCount); CASE("group 0"); IS("result", GetMaximumProcessorCount(0), GetActiveProcessorCount(0)); CASE("group 1"); LAST(GetMaximumProcessorCount(1), 0, ERROR_INVALID_PARAMETER);
      u64 mask = 0; FOR(GetNumaNodeProcessorMask); CASE("node 0"); LAST(GetNumaNodeProcessorMask(0, &mask), 1, ANY); IS("every processor", mask, (u64)((1ull << GetActiveProcessorCount(0)) - 1)); CASE("node 1"); LAST(GetNumaNodeProcessorMask(1, &mask), 0, ERROR_INVALID_PARAMETER);
      unsigned char node = 7; FOR(GetNumaProcessorNode); CASE("processor 0"); LAST(GetNumaProcessorNode(0, &node), 1, ANY); IS("node", node, 0); CASE("processor 200"); LAST(GetNumaProcessorNode(200, &node), 0, ERROR_INVALID_PARAMETER); IS("node", node, 0xFF);
      void *list = 0; FOR(CreateUmsCompletionList); CASE("Windows 11 hasn't user-mode scheduling"); LAST(CreateUmsCompletionList(&list), 0, 50);
      FOR(RoInitialize); CASE("RO_INIT_MULTITHREADED"); IS("result", RoInitialize(1), 0); RoUninitialize();
      { u64 header[6] = {48}; FOR(TraceEvent); CASE("no session enabled"); IS("result", TraceEvent(0, header), 6);
        FOR(GetTraceEnableLevel); CASE("no session enabled"); LAST(GetTraceEnableLevel(0), 0, 6); }
      { u32 high = 7; FOR(GetCompressedFileSizeW); CASE("a file that isn't there"); LAST(GetCompressedFileSizeW(L"no such file.txt", &high), INVALID_SIZE, ERROR_FILE_NOT_FOUND);
        FOR(FindFirstChangeNotificationW); CASE("the current folder"); HANDLE c = FindFirstChangeNotificationW(L".", 0, 1); TRUE_("a handle", c != INVALID && c != 0);
        CASE("no filter"); LAST(FindFirstChangeNotificationW(L".", 0, 0), INVALID, ERROR_INVALID_PARAMETER);
        FOR(FindCloseChangeNotification); CASE("its handle"); LAST(FindCloseChangeNotification(c), 1, ANY);
        FOR(LsaNtStatusToWinError); CASE("STATUS_ACCESS_DENIED"); IS("result", LsaNtStatusToWinError(0xC0000022), 5); IS("small", LsaNtStatusToWinError(0xC0000023), 122); IS("name", LsaNtStatusToWinError(0xC0000034), 2); IS("more", LsaNtStatusToWinError(0x80000005), 234); }
      FOR(GetCurrentUmsThread); CASE("no UMS thread"); LAST(GetCurrentUmsThread(), 0, ANY);
      unsigned char ideal[4] = {9, 9, 9, 9}; FOR(GetThreadIdealProcessorEx); CASE("this thread"); LAST(GetThreadIdealProcessorEx(GetCurrentThread(), (void *)ideal), 1, ANY); IS("Group", ideal[0] | ideal[1] << 8, 0); }
}

static i32 once(void *o, void *parameter, void **context) { called++; *context = parameter; return 1; }
static void waiting(void) {
    HANDLE auto_reset = CreateEventW(0, 0, 0, 0), manual = CreateEventW(0, 1, 1, 0), both[2]; i32 before;
    FOR(WaitForSingleObject); CASE("an event that isn't set, 0 ms"); IS("result", WaitForSingleObject(auto_reset, 0), WAIT_TIMEOUT); CASE("10 ms"); u64 t = GetTickCount64(); IS("result", WaitForSingleObject(auto_reset, 30), WAIT_TIMEOUT); TRUE_("took as long", GetTickCount64() - t >= 15); CASE("no object"); LAST(WaitForSingleObject((HANDLE)0x1230, 0), WAIT_FAILED, ERROR_INVALID_HANDLE);
    FOR(SetEvent); CASE("one that resets itself"); LAST(SetEvent(auto_reset), 1, ANY); IS("the first wait", WaitForSingleObject(auto_reset, 0), 0); IS("the second", WaitForSingleObject(auto_reset, 0), WAIT_TIMEOUT); FOR(ResetEvent); CASE("one that doesn't"); IS("before", WaitForSingleObject(manual, 0), 0); IS("still", WaitForSingleObject(manual, 0), 0); LAST(ResetEvent(manual), 1, ANY); IS("after", WaitForSingleObject(manual, 0), WAIT_TIMEOUT);
    FOR(WaitForMultipleObjects); both[0] = auto_reset; both[1] = manual; CASE("any"); SetEvent(manual); IS("the index", WaitForMultipleObjects(2, both, 0, 0), 1); CASE("all, one is missing"); IS("result", WaitForMultipleObjects(2, both, 1, 0), WAIT_TIMEOUT); CASE("all"); SetEvent(auto_reset); IS("result", WaitForMultipleObjects(2, both, 1, 0), 0); IS("takes the one that resets", WaitForSingleObject(auto_reset, 0), WAIT_TIMEOUT); CASE("no objects"); LAST(WaitForMultipleObjects(0, both, 0, 0), WAIT_FAILED, ERROR_INVALID_PARAMETER); CASE("65 objects"); LAST(WaitForMultipleObjects(65, both, 0, 0), WAIT_FAILED, ERROR_INVALID_PARAMETER);
    HANDLE m = CreateMutexW(0, 1, 0); FOR(CreateMutexW); CASE("owned from the start"); TRUE_("result", m); IS("its owner waits for it again", WaitForSingleObject(m, 0), 0); FOR(ReleaseMutex); CASE("twice, as it was taken"); IS("first", ReleaseMutex(m), 1); IS("second", ReleaseMutex(m), 1); CASE("not the owner"); LAST(ReleaseMutex(m), 0, ERROR_NOT_OWNER); CloseHandle(m);
    HANDLE s = CreateSemaphoreW(0, 1, 3, 0); FOR(ReleaseSemaphore); CASE("by 2"); LAST(ReleaseSemaphore(s, 2, &before), 1, ANY); IS("count before", before, 1); CASE("past the largest"); LAST(ReleaseSemaphore(s, 1, 0), 0, ERROR_TOO_MANY_POSTS); CASE("three waits"); for (int i = 0; i < 3; i++) IS("wait", WaitForSingleObject(s, 0), 0); IS("the fourth", WaitForSingleObject(s, 0), WAIT_TIMEOUT); CloseHandle(s); FOR(CreateSemaphoreW); CASE("a count above the largest"); LAST(CreateSemaphoreW(0, 2, 1, 0), 0, ERROR_INVALID_PARAMETER);
    FOR(CreateEventW); CASE("a name that is there"); HANDLE e = CreateEventW(0, 1, 0, L"Local\\mast"), again; SetLastError(0); again = CreateEventW(0, 1, 0, L"Local\\mast"); IS("last error", GetLastError(), ERROR_ALREADY_EXISTS); SetEvent(again); IS("the same object", WaitForSingleObject(e, 0), 0); FOR(OpenEventW); CASE("none"); LAST(OpenEventW(0x100000, 0, L"Local\\none"), 0, ERROR_FILE_NOT_FOUND); FOR(CreateMutexW); CASE("the name of another kind"); LAST(CreateMutexW(0, 0, L"Local\\mast"), 0, ERROR_INVALID_HANDLE); CloseHandle(e); CloseHandle(again);
    CRITICAL_SECTION_ c; FOR(InitializeCriticalSectionAndSpinCount); CASE("new"); IS("result", InitializeCriticalSectionAndSpinCount(&c, 100), 1); FOR(TryEnterCriticalSection); CASE("free"); IS("result", TryEnterCriticalSection(&c) != 0, 1); CASE("again by its owner"); IS("result", TryEnterCriticalSection(&c) != 0, 1); IS("recursion", c.recursion, 2); LeaveCriticalSection(&c); LeaveCriticalSection(&c); DeleteCriticalSection(&c);
    void *lock = 0; FOR(TryAcquireSRWLockExclusive); CASE("free"); IS("result", (u8)TryAcquireSRWLockExclusive(&lock), 1); CASE("taken"); IS("result", (u8)TryAcquireSRWLockExclusive(&lock), 0); IS("shared", (u8)TryAcquireSRWLockShared(&lock), 0); ReleaseSRWLockExclusive(&lock); CASE("shared twice"); AcquireSRWLockShared(&lock); IS("result", (u8)TryAcquireSRWLockShared(&lock), 1); IS("alone", (u8)TryAcquireSRWLockExclusive(&lock), 0); ReleaseSRWLockShared(&lock); ReleaseSRWLockShared(&lock); IS("free again", lock, 0);
    void *o = 0, *context = 0; called = 0; FOR(InitOnceExecuteOnce); CASE("twice"); IS("first", InitOnceExecuteOnce(&o, (void *)once, (void *)0x40, &context), 1); IS("context", context, 0x40); context = 0; IS("second", InitOnceExecuteOnce(&o, (void *)once, (void *)0x80, &context), 1); IS("context", context, 0x40); IS("calls", called, 1);
    __declspec(align(16)) u64 head[2], one[2], two[2]; InitializeSListHead(head); FOR(InterlockedPushEntrySList); CASE("two entries"); IS("first", InterlockedPushEntrySList(head, one), 0); IS("second", InterlockedPushEntrySList(head, two), one); FOR(QueryDepthSList); CASE("two entries"); IS("result", (u16)QueryDepthSList(head), 2); FOR(InterlockedPopEntrySList); CASE("the last one in"); IS("result", InterlockedPopEntrySList(head), two); FOR(InterlockedFlushSList); CASE("what is left"); IS("result", InterlockedFlushSList(head), one); IS("then", InterlockedPopEntrySList(head), 0);
    FOR(EncodePointer); CASE("and back"); void *p = (void *)0x123456; IS("DecodePointer", DecodePointer(EncodePointer(p)), p);
}

void test(void) { environment(); modules(); times(); waiting(); }
