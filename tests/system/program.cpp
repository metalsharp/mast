// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/system/program.cpp: the functions of kernel32, advapi32, user32, gdi32 and their neighbours that few programs
// call, against what their pages say. Each part is a run of its own, see run.sh.
#define _WIN32_WINNT 0x0A00
#define SECURITY_WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <sddl.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <powrprof.h>
#include <psapi.h>
#include <aclapi.h>
#include <wincred.h>
#include <wincrypt.h>
#include <dbghelp.h>
#include <wtsapi32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <avrt.h>
#include <ddeml.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static int failures;
static std::string self;
static void fail(const char *what, int line, long r) { printf("  line %d: %s: %lx\n", line, what, r); failures++; }
#define CHECK(x) do { SetLastError(0); if (!(x)) fail(#x, __LINE__, GetLastError()); } while (0)
#define IS(x, v) do { long long r_ = (long long)(x), v_ = (long long)(v); if (r_ != v_) { printf("  line %d: %s is %llx, not %llx (%lu)\n", __LINE__, #x, r_, v_, GetLastError()); failures++; } } while (0)
#define FAILS(x, e) do { SetLastError(0); long long r_ = (long long)(x); if (r_ || GetLastError() != (DWORD)(e)) { printf("  line %d: %s is %llx with error %lu, not %lu\n", __LINE__, #x, r_, GetLastError(), (DWORD)(e)); failures++; } } while (0)
template <class T> static T from(const char *dll, const char *name, T) {
    HMODULE m = LoadLibraryA(dll);
    T f = m ? (T)(void *)GetProcAddress(m, name) : NULL;
    if (!f) { printf("  %s has no %s\n", dll, name); failures++; }
    return f;
}
#define FROM(dll, result, name, args) typedef result (WINAPI *name##_t) args; name##_t p##name = from(dll, #name, (name##_t)NULL); if (p##name)

// What a window and callbacks hear when the Mac sleeps and wakes, which run.sh makes up.
#ifndef DEVICE_NOTIFY_CALLBACK
#define DEVICE_NOTIFY_CALLBACK 2
#endif
static WPARAM heard[8]; static LONG heard_count;
static ULONG CALLBACK power_callback(void *context, ULONG type, void *setting) {
    auto *b = (POWERBROADCAST_SETTING *)setting;
    LONG *of = (LONG *)context;
    if (of[0] < 7) of[1 + of[0]] = type == PBT_POWERSETTINGCHANGE ? b->DataLength == 4 ? (LONG)(0x100 + b->Data[0]) : -1 : setting ? -2 : (LONG)type;
    InterlockedIncrement(&of[0]);
    return 0;
}
static LRESULT CALLBACK power_window(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_POWERBROADCAST && w != PBT_POWERSETTINGCHANGE && heard_count < 8) heard[heard_count++] = w;
    return DefWindowProcA(h, m, w, l);
}
static void sleeps() {
    static LONG slept[8], source[8], gone[8];
    // DEVICE_NOTIFY_SUBSCRIBE_PARAMETERS
    struct { ULONG (CALLBACK *call)(void *, ULONG, void *); void *context; } one = { power_callback, slept }, two = { power_callback, source }, three = { power_callback, gone };
    HPOWERNOTIFY a = NULL, b = NULL, c = NULL;
    FROM("powrprof.dll", DWORD, PowerRegisterSuspendResumeNotification, (DWORD, HANDLE, HPOWERNOTIFY *));
    FROM("powrprof.dll", DWORD, PowerUnregisterSuspendResumeNotification, (HPOWERNOTIFY));
    FROM("powrprof.dll", DWORD, PowerSettingRegisterNotification, (LPCGUID, DWORD, HANDLE, HPOWERNOTIFY *));
    IS(pPowerRegisterSuspendResumeNotification(0, &one, &a), ERROR_INVALID_PARAMETER);
    IS(pPowerRegisterSuspendResumeNotification(DEVICE_NOTIFY_CALLBACK, &one, &a), 0);
    IS(pPowerRegisterSuspendResumeNotification(DEVICE_NOTIFY_CALLBACK, &three, &c), 0);
    CHECK(a && c && a != c);
    IS(pPowerUnregisterSuspendResumeNotification(c), 0);
    IS(pPowerUnregisterSuspendResumeNotification(c), ERROR_INVALID_HANDLE);
    SYSTEM_POWER_STATUS st; GetSystemPowerStatus(&st);
    static const GUID mains = { 0x5D3E9A59, 0xE9D5, 0x4B00, { 0xA6, 0xBD, 0xFF, 0x34, 0xFF, 0x51, 0x65, 0x48 } };
    IS(pPowerSettingRegisterNotification(&mains, DEVICE_NOTIFY_CALLBACK, &two, &b), 0);
    // A window that never shows hears it, too.
    WNDCLASSA wc = {}; wc.lpfnWndProc = power_window; wc.lpszClassName = "Sleeps"; wc.hInstance = GetModuleHandleA(NULL);
    RegisterClassA(&wc);
    HWND h = CreateWindowA("Sleeps", "", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
    for (DWORD end = GetTickCount() + 10000; heard_count < 4 && GetTickCount() < end;) {
        MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        Sleep(20);
    }
    CHECK(heard_count == 4 && heard[0] == PBT_APMSUSPEND && heard[1] == PBT_APMRESUMEAUTOMATIC && heard[2] == PBT_APMRESUMESUSPEND && heard[3] == PBT_APMPOWERSTATUSCHANGE);
    CHECK(slept[0] == 3 && slept[1] == PBT_APMSUSPEND && slept[2] == PBT_APMRESUMEAUTOMATIC && slept[3] == PBT_APMRESUMESUSPEND);
    // The setting comes at once, and not again while it is the same.
    CHECK(source[0] >= 1); IS(source[1], 0x100 + (st.ACLineStatus == 1 ? 0 : 1));
    IS(gone[0], 0);
    IS(pPowerUnregisterSuspendResumeNotification(a), 0);
    DestroyWindow(h);
}
static void power() {
    SYSTEM_POWER_STATUS st;
    memset(&st, 0xAA, sizeof st);
    CHECK(GetSystemPowerStatus(&st));
    CHECK(st.ACLineStatus <= 1 || st.ACLineStatus == 255);
    CHECK(st.BatteryLifePercent <= 100 || st.BatteryLifePercent == 255);
    IS(SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED), ES_CONTINUOUS);
    IS(SetThreadExecutionState(ES_CONTINUOUS), ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
    FILETIME i, k, u;
    CHECK(GetSystemTimes(&i, &k, &u));
    CHECK(((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) >= ((ULONGLONG)i.dwHighDateTime << 32 | i.dwLowDateTime));
    REASON_CONTEXT why = {};
    why.Version = POWER_REQUEST_CONTEXT_VERSION;
    why.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
    why.Reason.SimpleReasonString = (LPWSTR)L"a test";
    HANDLE h = PowerCreateRequest(&why);
    CHECK(h != INVALID_HANDLE_VALUE);
    CHECK(PowerSetRequest(h, PowerRequestSystemRequired));
    CHECK(PowerClearRequest(h, PowerRequestSystemRequired));
    CHECK(CloseHandle(h));
    GUID *scheme = NULL;
    IS(PowerGetActiveScheme(NULL, &scheme), 0);
    CHECK(scheme != NULL);
    {   // When the screen goes off, which the Mac says for its mains at least, in whole minutes.
        const GUID video = { 0x7516b95f, 0xf776, 0x4464, { 0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99 } }, off = { 0x3c0bc021, 0xc8a8, 0x4e07, { 0xa9, 0x73, 0x6b, 0x14, 0xcb, 0xcb, 0x2b, 0x7e } };
        FROM("powrprof.dll", DWORD, PowerReadACValue, (HKEY, const GUID *, const GUID *, const GUID *, DWORD *, BYTE *, DWORD *)) {
        FROM("powrprof.dll", DWORD, PowerReadACValueIndex, (HKEY, const GUID *, const GUID *, const GUID *, DWORD *)) {
            DWORD kind = 0, size = 0, v = 1, index = 2;
            IS(pPowerReadACValue(NULL, scheme, &video, &off, &kind, NULL, &size), 0u); IS(size, 4u); IS(kind, (DWORD)REG_DWORD);
            size = 2; IS(pPowerReadACValue(NULL, scheme, &video, &off, NULL, (BYTE *)&v, &size), (DWORD)ERROR_MORE_DATA); IS(size, 4u);
            IS(pPowerReadACValue(NULL, scheme, &video, &off, NULL, (BYTE *)&v, &size), 0u); IS(v % 60, 0u);
            IS(pPowerReadACValueIndex(NULL, scheme, &video, &off, &index), 0u); IS(index, v);
            IS(pPowerReadACValueIndex(NULL, scheme, &off, &video, &index), (DWORD)ERROR_FILE_NOT_FOUND);
        }}
    }
    LocalFree(scheme);
    DWORD task = 0;
    h = AvSetMmThreadCharacteristicsA("Pro Audio", &task);
    CHECK(h != NULL && task != 0);
    CHECK(AvSetMmThreadPriority(h, AVRT_PRIORITY_HIGH));
    CHECK(AvRevertMmThreadCharacteristics(h));
    FAILS(AvSetMmThreadCharacteristicsA("No Such Task", &task), ERROR_INVALID_TASK_NAME);
}

static void atoms() {
    ATOM a = AddAtomA("Mast one");
    CHECK(a >= 0xC000);
    IS(FindAtomA("MAST ONE"), a);
    IS(AddAtomW(L"Mast One"), a);
    char t[64];
    IS(GetAtomNameA(a, t, sizeof t), 8);
    CHECK(!strcmp(t, "Mast one"));
    IS(DeleteAtom(a), 0);
    IS(FindAtomA("Mast one"), a);
    IS(DeleteAtom(a), 0);
    FAILS(FindAtomA("Mast one"), ERROR_FILE_NOT_FOUND);
    IS(AddAtomA("#1234"), 1234);
    IS(GetAtomNameA(1234, t, sizeof t), 5);
    CHECK(!strcmp(t, "#1234"));
    a = GlobalAddAtomW(L"Mast global");
    CHECK(a >= 0xC000);
    IS(GlobalFindAtomA("mast global"), a);
    IS(GlobalDeleteAtom(a), 0);
    IS(GlobalFindAtomA("mast global"), 0);
}

static void put(const char *name, const char *text) {
    HANDLE h = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n;
    CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, text, strlen(text), &n, NULL));
    CloseHandle(h);
}
static void contexts() {
    put("test.manifest", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n"
        "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\r\n"
        "<assemblyIdentity type=\"win32\" name=\"Mast.Test\" version=\"1.2.3.4\" processorArchitecture=\"amd64\"/>\r\n"
        "<file name=\"mastprivate.dll\"/>\r\n"
        "</assembly>\r\n");
    ACTCTXA c = { sizeof c };
    c.lpSource = "test.manifest";
    HANDLE h = CreateActCtxA(&c);
    CHECK(h != INVALID_HANDLE_VALUE);
    ULONG_PTR cookie = 0;
    CHECK(ActivateActCtx(h, &cookie));
    HANDLE now = NULL;
    CHECK(GetCurrentActCtx(&now));
    CHECK(now == h);
    ReleaseActCtx(now);
    ACTCTX_SECTION_KEYED_DATA d = { sizeof d };
    CHECK(FindActCtxSectionStringA(0, NULL, ACTIVATION_CONTEXT_SECTION_DLL_REDIRECTION, "mastprivate.dll", &d));
    FAILS(FindActCtxSectionStringA(0, NULL, ACTIVATION_CONTEXT_SECTION_DLL_REDIRECTION, "other.dll", &d), ERROR_SXS_KEY_NOT_FOUND);
    BYTE b[4096];
    SIZE_T n = 0;
    CHECK(QueryActCtxW(0, h, NULL, ActivationContextDetailedInformation, b, sizeof b, &n));
    // The thread's own, and a module's by an address in it, which is what MFC activates before it shows a window.
    struct { HANDLE context; DWORD flags; } basic = { INVALID_HANDLE_VALUE, 1 };
    static int inside;
    CHECK(QueryActCtxW(QUERY_ACTCTX_FLAG_USE_ACTIVE_ACTCTX | QUERY_ACTCTX_FLAG_NO_ADDREF, NULL, NULL, ActivationContextBasicInformation, &basic, sizeof basic, &n) && basic.context == h && n == sizeof basic);
    for (int by_address = 0; by_address < 2; by_address++) {
        ULONG_PTR second = 0;
        basic.context = INVALID_HANDLE_VALUE;
        CHECK(QueryActCtxW((by_address ? QUERY_ACTCTX_FLAG_ACTCTX_IS_ADDRESS : QUERY_ACTCTX_FLAG_ACTCTX_IS_HMODULE) | QUERY_ACTCTX_FLAG_NO_ADDREF,
            by_address ? (HANDLE)&inside : (HANDLE)GetModuleHandleW(NULL), NULL, ActivationContextBasicInformation, &basic, sizeof basic, NULL));
        CHECK(ActivateActCtx(basic.context, &second) && DeactivateActCtx(0, second));
    }
    CHECK(DeactivateActCtx(0, cookie));
    CHECK(GetCurrentActCtx(&now));
    CHECK(now == NULL);
    ReleaseActCtx(h);
    c.lpSource = "absent.manifest";
    CHECK(CreateActCtxA(&c) == INVALID_HANDLE_VALUE);
}

static BOOL CALLBACK count_types(HMODULE, LPSTR, LONG_PTR p) { ++*(int *)p; return TRUE; }
static BOOL CALLBACK count_names(HMODULE, LPCSTR, LPSTR name, LONG_PTR p) { if (IS_INTRESOURCE(name) && (ULONG_PTR)name == 7) ++*(int *)p; return TRUE; }
static void resources() {
    std::string copy = "copy.exe";
    CHECK(CopyFileA(self.c_str(), copy.c_str(), FALSE));
    HANDLE u = BeginUpdateResourceA(copy.c_str(), FALSE);
    CHECK(u != NULL);
    char data[] = "mast's own data";
    CHECK(UpdateResourceA(u, RT_RCDATA, MAKEINTRESOURCEA(7), 0x409, data, sizeof data));
    CHECK(UpdateResourceA(u, "MASTTYPE", "NAMED", 0, data, 4));
    CHECK(EndUpdateResourceA(u, FALSE));
    HMODULE m = LoadLibraryExA(copy.c_str(), NULL, LOAD_LIBRARY_AS_DATAFILE);
    CHECK(m != NULL);
    HRSRC r = FindResourceA(m, MAKEINTRESOURCEA(7), RT_RCDATA);
    CHECK(r != NULL);
    IS(SizeofResource(m, r), sizeof data);
    const void *p = LockResource(LoadResource(m, r));
    CHECK(p && !memcmp(p, data, sizeof data));
    r = FindResourceA(m, "NAMED", "MASTTYPE");
    CHECK(r != NULL);
    IS(SizeofResource(m, r), 4);
    int n = 0;
    CHECK(EnumResourceTypesA(m, count_types, (LONG_PTR)&n));
    CHECK(n >= 2);
    n = 0;
    CHECK(EnumResourceNamesA(m, RT_RCDATA, count_names, (LONG_PTR)&n));
    IS(n, 1);
    FreeLibrary(m);
}

// The disk and the volumes as devices, which any program may ask what they are.
static void disks() {
    HANDLE d = CreateFileA("\\\\.\\PhysicalDrive0", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); CHECK(d != INVALID_HANDLE_VALUE); if (d == INVALID_HANDLE_VALUE) return;
    FAILS(CreateFileA("\\\\.\\PhysicalDrive1", 0, 3, NULL, OPEN_EXISTING, 0, NULL) != INVALID_HANDLE_VALUE, ERROR_FILE_NOT_FOUND);
    FAILS(CreateFileA("\\\\.\\PhysicalDrive0", GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL) != INVALID_HANDLE_VALUE, ERROR_ACCESS_DENIED);
    IS(GetFileType(d), FILE_TYPE_DISK);
    struct { DWORD property, query; BYTE more[4]; } q = { 0, 0, {} }; DWORD n = 0, head[2] = {}; static BYTE all[512]; memset(all, 0xEE, sizeof all);
    CHECK(DeviceIoControl(d, 0x2D1400, &q, sizeof q, head, sizeof head, &n, NULL)); IS(n, 8); IS(head[0], 40); CHECK(head[1] > 40 && head[1] < sizeof all);
    CHECK(DeviceIoControl(d, 0x2D1400, &q, sizeof q, all, sizeof all, &n, NULL)); IS(n, head[1]); IS(all[n], 0xEE); DWORD *w = (DWORD *)all; IS(w[1], head[1]); IS(w[7], 17);
    const char *product = (char *)all + w[4], *serial = (char *)all + w[6]; CHECK(w[3] == 0); CHECK(strlen(product) > 0); IS(strlen(serial), 16); IS(w[6] + 17, n);
    q.property = 7; CHECK(DeviceIoControl(d, 0x2D1400, &q, sizeof q, all + 256, 12, &n, NULL)); IS(n, 12); IS(all[256 + 8], 0);
    q.property = 0; q.query = 1; CHECK(DeviceIoControl(d, 0x2D1400, &q, sizeof q, NULL, 0, &n, NULL)); IS(n, 0); q.query = 0; q.property = 999; CHECK(!DeviceIoControl(d, 0x2D1400, &q, sizeof q, all + 256, 64, &n, NULL));
    BYTE geometry[24]; CHECK(DeviceIoControl(d, 0x70000, NULL, 0, geometry, sizeof geometry, &n, NULL)); IS(n, 24); IS(*(DWORD *)(geometry + 20), 512); IS(*(DWORD *)(geometry + 8), 12);
    ULONGLONG longer[5] = {}; CHECK(DeviceIoControl(d, 0x700A0, NULL, 0, longer, sizeof longer, &n, NULL)); IS(n, 40); CHECK(longer[3] == *(ULONGLONG *)geometry * 255 * 63 * 512 && longer[3] > 1 << 30);
    FAILS(DeviceIoControl(d, 0x70000, NULL, 0, geometry, 8, &n, NULL), ERROR_INSUFFICIENT_BUFFER); FAILS(DeviceIoControl(d, 0x7405C, NULL, 0, longer, 8, &n, NULL), ERROR_ACCESS_DENIED);
    FAILS(DeviceIoControl(d, 0x560000, NULL, 0, longer, sizeof longer, &n, NULL), ERROR_INVALID_FUNCTION);
    DWORD number[3]; CHECK(DeviceIoControl(d, 0x2D1080, NULL, 0, number, sizeof number, &n, NULL)); IS(number[0], 7); IS(number[1], 0); IS(number[2], 0); CloseHandle(d);
    HANDLE c = CreateFileA("\\\\.\\C:", 0, 3, NULL, OPEN_EXISTING, 0, NULL); CHECK(c != INVALID_HANDLE_VALUE);
    CHECK(DeviceIoControl(c, 0x2D1080, NULL, 0, number, sizeof number, &n, NULL)); IS(number[2], 3); ULONGLONG part[4] = {}; CHECK(DeviceIoControl(c, 0x560000, NULL, 0, part, sizeof part, &n, NULL)); IS(n, 32); IS((DWORD)part[0], 1); IS((DWORD)part[1], 0); CHECK(part[3] > 0);
    WCHAR name[40] = {}; CHECK(DeviceIoControl(c, 0x4D0008, NULL, 0, name, sizeof name, &n, NULL)); CHECK(!wcscmp(name + 1, L"\\Device\\HarddiskVolume3")); IS(name[0], 2 * wcslen(name + 1)); CloseHandle(c);
    // With a separator it is the root folder.
    HANDLE r = CreateFileA("\\\\.\\C:\\", 0, 3, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL); BY_HANDLE_FILE_INFORMATION info; CHECK(r != INVALID_HANDLE_VALUE && GetFileInformationByHandle(r, &info) && info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY); CloseHandle(r);
    // The same volume by NT's names for it, and what follows GLOBALROOT is no folder of a drive.
    for (const char *there : { "\\\\?\\GLOBALROOT\\Device\\HarddiskVolume3\\Windows\\System32\\kernel32.dll", "\\\\.\\GLOBALROOT\\Device\\HarddiskVolume3\\Windows\\System32\\kernel32.dll", "\\\\?\\HarddiskVolume3\\Windows\\System32\\kernel32.dll", "\\\\?\\GLOBALROOT\\??\\C:\\Windows\\System32\\kernel32.dll" }) {
        HANDLE f = CreateFileA(there, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL); CHECK(f != INVALID_HANDLE_VALUE);
        WCHAR full[300] = {}; CHECK(GetFinalPathNameByHandleW(f, full, 300, 0) != 0); CHECK(!_wcsnicmp(full, L"\\\\?\\C:\\Windows\\", 15)); CloseHandle(f);
    }
    HANDLE z = CreateFileA("\\\\?\\GLOBALROOT\\Device\\Null", GENERIC_WRITE, 3, NULL, OPEN_ALWAYS, 0, NULL); CHECK(z != INVALID_HANDLE_VALUE); CHECK(WriteFile(z, "x", 1, &n, NULL) && n == 1); CloseHandle(z);
    CHECK(GetFileAttributesA("C:\\Null") == INVALID_FILE_ATTRIBUTES);
    CHECK(CreateFileA("\\\\?\\GLOBALROOT\\Nothing.txt", GENERIC_WRITE, 3, NULL, CREATE_ALWAYS, 0, NULL) == INVALID_HANDLE_VALUE); CHECK(GetFileAttributesA("C:\\Nothing.txt") == INVALID_FILE_ATTRIBUTES);
    CHECK(CreateFileA("\\\\?\\GLOBALROOT\\Device\\HarddiskVolume26\\x", GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE);
}
// DLLs that others bring with them, which programs look for without loading them.
// The PEB leads to the loader's lock, whose RTL_CRITICAL_SECTION tells the thread that has it.
static void loader_lock() {
#ifdef _WIN64
    char *peb = ((char **)NtCurrentTeb())[12]; CRITICAL_SECTION *lock = *(CRITICAL_SECTION **)(peb + 0x110);
#else
    char *peb = (char *)__readfsdword(0x30); CRITICAL_SECTION *lock = *(CRITICAL_SECTION **)(peb + 0xA0);
#endif
    CHECK(lock != NULL); if (!lock) return;
    HMODULE nt = GetModuleHandleA("ntdll.dll"); auto take = (LONG (NTAPI *)(ULONG, ULONG *, ULONG_PTR *))(void *)GetProcAddress(nt, "LdrLockLoaderLock");
    auto give = (LONG (NTAPI *)(ULONG, ULONG_PTR))(void *)GetProcAddress(nt, "LdrUnlockLoaderLock");
    CHECK(lock->OwningThread == NULL); ULONG state = 0; ULONG_PTR cookie = 0; IS(take(0, &state, &cookie), 0); IS(state, 1);
    IS((DWORD)(ULONG_PTR)lock->OwningThread, GetCurrentThreadId()); IS(give(0, cookie), 0); CHECK(lock->OwningThread == NULL);
}
static void companions() {
    CHECK(!GetModuleHandleA("setupapi.dll"));
    HMODULE d = LoadLibraryA("dinput8.dll"); CHECK(d);
    HMODULE s = GetModuleHandleA("setupapi.dll"); CHECK(s && GetModuleHandleA("cfgmgr32.dll") && GetModuleHandleA("hid.dll"));
    CHECK(s && GetProcAddress(s, "SetupDiGetClassDevsA")); CHECK(FreeLibrary(d));
    d = LoadLibraryA("dinput8.dll"); CHECK(d && GetProcAddress(d, "DirectInput8Create") && GetModuleHandleA("setupapi.dll"));
}
static void volumes() {
    disks();
    char t[MAX_PATH], v[64];
    CHECK(GetVolumeNameForVolumeMountPointA("C:\\", v, sizeof v));
    CHECK(!strncmp(v, "\\\\?\\Volume{", 11) && v[strlen(v) - 1] == '\\');
    DWORD n = 0;
    CHECK(GetVolumePathNamesForVolumeNameA(v, t, sizeof t, &n));
    CHECK(!strcmp(t, "C:\\"));
    HANDLE h = FindFirstVolumeA(t, sizeof t);
    CHECK(h != INVALID_HANDLE_VALUE);
    bool found = false;
    do found |= !strcmp(t, v); while (FindNextVolumeA(h, t, sizeof t));
    IS(GetLastError(), ERROR_NO_MORE_FILES);
    CHECK(found);
    CHECK(FindVolumeClose(h));
    CHECK(QueryDosDeviceA("C:", t, sizeof t) != 0);
    CHECK(!strncmp(t, "\\Device\\", 8));
    CHECK(DefineDosDeviceA(DDD_RAW_TARGET_PATH, "M:", "\\Device\\Mast"));
    CHECK(QueryDosDeviceA("M:", t, sizeof t) != 0);
    CHECK(!strcmp(t, "\\Device\\Mast"));
    CHECK(DefineDosDeviceA(DDD_REMOVE_DEFINITION, "M:", NULL));
    FAILS(QueryDosDeviceA("M:", t, sizeof t), ERROR_FILE_NOT_FOUND);
}

// VirtualAlloc2, MapViewOfFile3 and UnmapViewOfFile2, which mingw-w64's libraries lack.
static void placeholders() {
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
    struct Limits { void *low, *high; SIZE_T align; };
    struct Extra { ULONG64 type; union { ULONG64 number; void *pointer; }; };
    auto alloc = (void *(WINAPI *)(HANDLE, void *, SIZE_T, ULONG, ULONG, void *, ULONG))GetProcAddress(kb, "VirtualAlloc2");
    auto map = (void *(WINAPI *)(HANDLE, HANDLE, void *, ULONG64, SIZE_T, ULONG, ULONG, void *, ULONG))GetProcAddress(kb, "MapViewOfFile3");
    auto unmap = (BOOL (WINAPI *)(HANDLE, void *, ULONG))GetProcAddress(kb, "UnmapViewOfFile2");
    CHECK(alloc && map && unmap);
    if (!alloc || !map || !unmap) return;
    HANDLE me = GetCurrentProcess();
    const SIZE_T part = 0x10000;
    const ULONG placeholder = 0x40000, replace = 0x4000, preserve = 2, coalesce = 1;
    // An alignment, and two bounds.
    Limits l = { (void *)0x20000000, (void *)0x5FFFFFFF, 0x400000 };
    Extra e = { 1, { 0 } };
    e.pointer = &l;
    char *p = (char *)alloc(NULL, NULL, part, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &e, 1);
    CHECK(p && !((ULONG_PTR)p & 0x3FFFFF) && (ULONG_PTR)p >= 0x20000000 && (ULONG_PTR)p + part <= 0x60000000);
    char *top = (char *)alloc(me, NULL, part, MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE, &e, 1);
    CHECK(top > p && !((ULONG_PTR)top & 0x3FFFFF));
    if (p) { p[part - 1] = 1; CHECK(VirtualFree(p, 0, MEM_RELEASE)); }
    if (top) CHECK(VirtualFree(top, 0, MEM_RELEASE));
    CHECK(!alloc(NULL, (void *)0x30000000, part, MEM_RESERVE, PAGE_READWRITE, &e, 1)); IS(GetLastError(), ERROR_INVALID_PARAMETER);
    l.align = 0x30000;
    CHECK(!alloc(NULL, NULL, part, MEM_RESERVE, PAGE_READWRITE, &e, 1)); IS(GetLastError(), ERROR_INVALID_PARAMETER);
    // A ring: two views of the same memory, one after the other.
    HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, (DWORD)part, NULL);
    // The compiler takes the two views for different memory, hence volatile.
    char *ring = (char *)alloc(NULL, NULL, 3 * part, MEM_RESERVE | placeholder, PAGE_NOACCESS, NULL, 0);
    CHECK(ring);
    MEMORY_BASIC_INFORMATION m = {};
    VirtualQuery(ring, &m, sizeof m);
    CHECK(m.State == MEM_RESERVE && m.Type == MEM_PRIVATE && m.RegionSize == 3 * part);
    CHECK(!VirtualAlloc(ring, part, MEM_COMMIT, PAGE_READWRITE));
    CHECK(!map(section, NULL, ring, 0, part, replace, PAGE_READWRITE, NULL, 0));       // it isn't the whole placeholder
    CHECK(VirtualFree(ring, part, MEM_RELEASE | preserve));
    CHECK(VirtualFree(ring + part, part, MEM_RELEASE | preserve));
    CHECK(map(section, NULL, ring, 0, part, replace, PAGE_READWRITE, NULL, 0) == ring);
    CHECK(map(section, me, ring + part, 0, part, replace, PAGE_READWRITE, NULL, 0) == ring + part);
    volatile char *r = ring;
    r[7] = 'a';
    IS(r[part + 7], 'a');
    r[part - 1] = 'x'; r[part] = 'y';
    IS(r[0], 'y'); IS(r[2 * part - 1], 'x');
    // Memory in the third.
    CHECK(alloc(NULL, ring + 2 * part, part, MEM_RESERVE | MEM_COMMIT | replace, PAGE_READWRITE, NULL, 0) == ring + 2 * part);
    r[2 * part] = 'z';
    IS(r[0], 'y');
    // Back to placeholders, joined, and away.
    CHECK(unmap(me, ring, preserve));
    CHECK(unmap(NULL, ring + part, preserve));
    CHECK(VirtualFree(ring + 2 * part, part, MEM_RELEASE | preserve));
    VirtualQuery(ring, &m, sizeof m);
    CHECK(m.State == MEM_RESERVE && m.RegionSize == part);
    CHECK(!VirtualFree(ring, 2 * part + 0x1000, MEM_RELEASE | coalesce));
    CHECK(VirtualFree(ring, 3 * part, MEM_RELEASE | coalesce));
    VirtualQuery(ring, &m, sizeof m);
    CHECK(m.State == MEM_RESERVE && m.RegionSize == 3 * part);
    CHECK(alloc(NULL, ring, 3 * part, MEM_RESERVE | MEM_COMMIT | replace, PAGE_READWRITE, NULL, 0) == ring);
    IS(r[0], 0);
    CHECK(VirtualFree(ring, 0, MEM_RELEASE));
    VirtualQuery(ring, &m, sizeof m);
    IS(m.State, MEM_FREE);
    // An ordinary view leaves none.
    char *v = (char *)map(section, NULL, NULL, 0, 0, 0, PAGE_READONLY, NULL, 0);
    CHECK(v && v[0] == 'y');
    CHECK(!unmap(me, v, preserve));
    CHECK(unmap(me, v, 0));
    CHECK(!unmap(me, v, 0));
    CloseHandle(section);
}

// Performance counters that a program gives, as WebView2 does for Task Manager: one by value, one by reference and one of 64 bits.
static void counters() {
    HMODULE m = LoadLibraryA("advapi32.dll");
#define GIVES(name, result, ...) auto name = (result (WINAPI *)(__VA_ARGS__))GetProcAddress(m, #name); CHECK(name); if (!name) return
    GIVES(PerfStartProviderEx, ULONG, const GUID *, void *, HANDLE *); GIVES(PerfStopProvider, ULONG, HANDLE);
    GIVES(PerfSetCounterSetInfo, ULONG, HANDLE, void *, ULONG); GIVES(PerfCreateInstance, BYTE *, HANDLE, const GUID *, const WCHAR *, ULONG);
    GIVES(PerfDeleteInstance, ULONG, HANDLE, void *); GIVES(PerfSetCounterRefValue, ULONG, HANDLE, void *, ULONG, void *);
    GIVES(PerfSetULongCounterValue, ULONG, HANDLE, void *, ULONG, ULONG); GIVES(PerfIncrementULongCounterValue, ULONG, HANDLE, void *, ULONG, ULONG);
    GIVES(PerfSetULongLongCounterValue, ULONG, HANDLE, void *, ULONG, ULONGLONG); GIVES(PerfDecrementULongLongCounterValue, ULONG, HANDLE, void *, ULONG, ULONGLONG);
#undef GIVES
    struct Counter { ULONG id, type; ULONGLONG attributes; ULONG size, detail; LONG scale; ULONG offset; };
    struct { GUID set, provider; ULONG count, kind; Counter c[3]; } t = { { 1, 2, 3, { 4 } }, { 5, 6, 7, { 8 } }, 3, 2,
        { { 1, 0x10000, 0, sizeof(Counter), 100, 0, 0 }, { 2, 0x10000, 1, sizeof(Counter), 100, 0, 0 }, { 3, 0x10100, 0, sizeof(Counter), 100, 0, 0 } } };
    HANDLE h = NULL;
    IS(PerfStartProviderEx(&t.provider, NULL, &h), 0); CHECK(h);
    CHECK(!PerfCreateInstance(h, &t.set, L"none", 1)); IS(PerfSetCounterSetInfo(h, &t, 60), ERROR_INVALID_PARAMETER);
    IS(PerfSetCounterSetInfo(h, &t, sizeof t), 0); IS(PerfSetCounterSetInfo(h, &t, sizeof t), ERROR_ALREADY_EXISTS);
    BYTE *b = PerfCreateInstance(h, &t.set, L"a tab", 77);
    CHECK(b);
    if (b) {
        ULONG *at = (ULONG *)(b + 16), ours = 5;
        Counter *c = (Counter *)(b + 32);
        CHECK(!memcmp(b, &t.set, 16)); IS(at[1], 77); CHECK(!wcscmp((WCHAR *)(b + at[2]), L"a tab")); IS(at[3], 12); CHECK(at[2] + at[3] <= at[0]);
        IS(PerfSetULongCounterValue(h, b, 1, 40), 0); IS(PerfIncrementULongCounterValue(h, b, 1, 2), 0); IS(*(ULONG *)(b + c[0].offset), 42);
        IS(PerfSetCounterRefValue(h, b, 2, &ours), 0); CHECK(*(ULONG **)(b + c[1].offset) == &ours); IS(PerfSetULongCounterValue(h, b, 2, 1), ERROR_INVALID_PARAMETER);
        IS(PerfSetULongLongCounterValue(h, b, 3, 1ull << 40), 0); IS(PerfDecrementULongLongCounterValue(h, b, 3, 1), 0); CHECK(*(ULONGLONG *)(b + c[2].offset) == (1ull << 40) - 1);
        IS(PerfSetULongCounterValue(h, b, 9, 1), ERROR_NOT_FOUND); IS(PerfDeleteInstance(h, b), 0);
    }
    IS(PerfStopProvider(h), 0); IS(PerfStopProvider(NULL), ERROR_INVALID_HANDLE);
}

// What Forza Horizon 5 doesn't start without: memory by VirtualAllocFromApp, Xbox's windows over a game, and a function of ntdll's.
static void from_app() {
    HMODULE memory = LoadLibraryA("api-ms-win-core-memory-l1-1-3.dll"), game = LoadLibraryA("api-ms-win-gaming-tcui-l1-1-0.dll");
    CHECK(memory && game);
    auto alloc = (void *(WINAPI *)(void *, SIZE_T, ULONG, ULONG))GetProcAddress(memory, "VirtualAllocFromApp");
    auto protect = (BOOL (WINAPI *)(void *, SIZE_T, ULONG, ULONG *))GetProcAddress(memory, "VirtualProtectFromApp");
    auto pending = (HRESULT (WINAPI *)(BOOL))GetProcAddress(game, "ProcessPendingGameUI");
    CHECK(GetProcAddress(game, "ShowPlayerPickerUI") && GetProcAddress(game, "ShowProfileCardUI"));
    CHECK(alloc && protect && pending);
    if (!alloc || !protect || !pending) return;
    IS(pending(TRUE), S_OK);
    // The current folder, with sizes in bytes.
    auto folder = (ULONG (NTAPI *)(ULONG, WCHAR *))GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetCurrentDirectory_U");
    CHECK(folder);
    WCHAR ours[MAX_PATH], theirs[MAX_PATH] = L"?";
    DWORD length = GetCurrentDirectoryW(MAX_PATH, ours);
    if (folder) { IS(folder(2 * length, theirs), 2 * length + 2); CHECK(theirs[0] == '?'); IS(folder(2 * length + 2, theirs), 2 * length); CHECK(!wcscmp(ours, theirs)); }
    char *p = (char *)alloc(NULL, 0x3000, MEM_RESERVE, PAGE_READWRITE);
    CHECK(p && alloc(p + 0x1000, 0x1000, MEM_COMMIT, PAGE_READWRITE) == p + 0x1000);
    if (!p) return;
    IS(p[0x1000], 0);
    p[0x1000] = (char)0xC3;     // ret
    // Memory of a large page's size, of ordinary pages. Large ones need a privilege that a user doesn't have.
    SIZE_T large = GetLargePageMinimum();
    IS(large, 0x200000); IS(*(volatile ULONG *)0x7FFE0244, 0x200000);
    char *whole = (char *)alloc(NULL, large, MEM_COMMIT, PAGE_READWRITE);
    CHECK(whole);
    if (whole) { whole[0] = whole[large - 1] = 1; CHECK(VirtualFree(whole, 0, MEM_RELEASE)); }
    CHECK(!VirtualAlloc(NULL, large, MEM_RESERVE | MEM_COMMIT | MEM_LARGE_PAGES, PAGE_READWRITE)); IS(GetLastError(), ERROR_PRIVILEGE_NOT_HELD);
    // The keys that the browser in its folder asks for as it loads.
    HMODULE keys = LoadLibraryA("ncrypt.dll");
    auto provider = (LONG (WINAPI *)(ULONG_PTR *, const WCHAR *, DWORD))GetProcAddress(keys, "NCryptOpenStorageProvider");
    auto next = (LONG (WINAPI *)(ULONG_PTR, const WCHAR *, void **, void **, DWORD))GetProcAddress(keys, "NCryptEnumKeys");
    CHECK(provider && next);
    ULONG_PTR store = 0; void *name = &store, *state = NULL;
    if (provider && next) { IS(provider(&store, NULL, 0), 0); IS(next(store, NULL, &name, &state, 0), (LONG)0x8009002A); CHECK(!name); IS(next(0, NULL, &name, &state, 0), (LONG)0x80090026); }
    HMODULE shell = LoadLibraryA("shlwapi.dll");
    CHECK(GetProcAddress(shell, MAKEINTRESOURCEA(14)) && GetProcAddress(shell, MAKEINTRESOURCEA(14)) == GetProcAddress(shell, "GetAcceptLanguagesA"));
    CHECK(GetProcAddress(shell, MAKEINTRESOURCEA(15)) && GetProcAddress(shell, MAKEINTRESOURCEA(15)) == GetProcAddress(shell, "GetAcceptLanguagesW"));
    // A WebView2 shows its page without DirectComposition only with this.
    char switches[100] = ""; DWORD room = sizeof switches;
    IS(RegGetValueA(HKEY_LOCAL_MACHINE, "Software\\Policies\\Microsoft\\Edge\\WebView2\\AdditionalBrowserArguments", "*", RRF_RT_REG_SZ, NULL, switches, &room), 0);
    CHECK(strstr(switches, "UseSwapChainsInSoftware"));
    // None that runs, and none that is written and runs.
    for (ULONG runs = PAGE_EXECUTE; runs <= PAGE_EXECUTE_WRITECOPY; runs <<= 1) { CHECK(!alloc(NULL, 0x1000, MEM_RESERVE | MEM_COMMIT, runs)); IS(GetLastError(), ERROR_INVALID_PARAMETER); }
    ULONG was = 0;
    CHECK(!protect(p + 0x1000, 0x1000, PAGE_EXECUTE_READWRITE, &was)); IS(GetLastError(), ERROR_INVALID_PARAMETER);
    CHECK(protect(p + 0x1000, 0x1000, PAGE_EXECUTE_READ, &was)); IS(was, PAGE_READWRITE);
    ((void (*)())(p + 0x1000))();
    CHECK(VirtualFree(p, 0, MEM_RELEASE));
}

// ntdll's bitmaps, and what a program says to a debugger.
struct Bits { ULONG count; ULONG *words; };
static void bitmaps() {
    HMODULE n = GetModuleHandleA("ntdll.dll");
#define NT(result, name, ...) auto name = (result (NTAPI *)(__VA_ARGS__))GetProcAddress(n, #name); CHECK(name)
    NT(void, RtlInitializeBitMap, Bits *, ULONG *, ULONG);
    NT(void, RtlSetBits, Bits *, ULONG, ULONG);
    NT(void, RtlClearBits, Bits *, ULONG, ULONG);
    NT(void, RtlClearAllBits, Bits *);
    NT(ULONG, RtlFindClearBits, Bits *, ULONG, ULONG);
    NT(ULONG, RtlFindClearBitsAndSet, Bits *, ULONG, ULONG);
    NT(ULONG, RtlFindSetBits, Bits *, ULONG, ULONG);
    NT(ULONG, RtlNumberOfSetBits, Bits *);
    NT(BOOLEAN, RtlAreBitsSet, Bits *, ULONG, ULONG);
    NT(BOOLEAN, RtlAreBitsClear, Bits *, ULONG, ULONG);
    ULONG words[3] = { 0xFFFFFFFF, 0xFFFFFFFF, 0x5A5A5A5A };
    Bits b;
    RtlInitializeBitMap(&b, words, 64);
    RtlClearAllBits(&b);
    CHECK(words[0] == 0 && words[1] == 0 && words[2] == 0x5A5A5A5A);
    RtlSetBits(&b, 30, 5);
    CHECK(words[0] == 0xC0000000 && words[1] == 7 && RtlNumberOfSetBits(&b) == 5);
    CHECK(RtlAreBitsSet(&b, 30, 5) && !RtlAreBitsSet(&b, 29, 2) && RtlAreBitsClear(&b, 35, 29) && !RtlAreBitsClear(&b, 60, 5));
    CHECK(RtlFindSetBits(&b, 5, 0) == 30 && RtlFindSetBits(&b, 6, 0) == 0xFFFFFFFF);
    CHECK(RtlFindClearBits(&b, 30, 0) == 0 && RtlFindClearBits(&b, 31, 0) == 0xFFFFFFFF);
    CHECK(RtlFindClearBitsAndSet(&b, 8, 40) == 40 && words[1] == 0xFF07);
    RtlClearBits(&b, 31, 2);
    CHECK(words[0] == 0x40000000 && words[1] == 0xFF06);
    auto print = (ULONG (__cdecl *)(ULONG, ULONG, PCSTR, ...))GetProcAddress(n, "DbgPrintEx");
    CHECK(print && print(0, 0, "bits %d %s\n", 5, "set") == 0);
}

// What a signature of a program signs, as CryptDecodeObjectEx takes it apart by its OID or its number.
static void signed_content() {
    auto decode = (BOOL (WINAPI *)(DWORD, LPCSTR, const BYTE *, DWORD, DWORD, void *, void *, DWORD *))(void *)GetProcAddress(LoadLibraryA("crypt32.dll"), "CryptDecodeObjectEx");
    BYTE der[78] = { 0x30, 0x4C, 0x30, 0x17, 6, 10, 0x2B, 6, 1, 4, 1, 0x82, 0x37, 2, 1, 15, 0x30, 9, 3, 1, 0, 0xA0, 4, 0xA2, 2, 0x80, 0,
        0x30, 0x31, 0x30, 0x0D, 6, 9, 0x60, 0x86, 0x48, 1, 0x65, 3, 4, 2, 1, 5, 0, 4, 32 };
    for (int i = 0; i < 32; i++) der[46 + i] = BYTE(i + 1);
    struct Indirect { CRYPT_ATTRIBUTE_TYPE_VALUE data; CRYPT_ALGORITHM_IDENTIFIER algorithm; CRYPT_HASH_BLOB digest; } *a = NULL;
    for (LPCSTR kind : { "1.3.6.1.4.1.311.2.1.4", (LPCSTR)2003 }) {
        DWORD n = 0; a = NULL;
        CHECK(decode(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, kind, der, sizeof der, 0x8000, NULL, &a, &n) && a); if (!a) return;
        CHECK(n > sizeof *a); CHECK(!strcmp(a->data.pszObjId, "1.3.6.1.4.1.311.2.1.15")); IS(a->data.Value.cbData, 11); CHECK(!memcmp(a->data.Value.pbData, der + 16, 11));
        CHECK(!strcmp(a->algorithm.pszObjId, "2.16.840.1.101.3.4.2.1")); IS(a->algorithm.Parameters.cbData, 2); IS(a->digest.cbData, 32); CHECK(!memcmp(a->digest.pbData, der + 46, 32));
    }
    struct Link { DWORD kind; LPWSTR file; }; struct Image { CRYPT_BIT_BLOB flags; Link *file; } *m = NULL; DWORD n = 0;
    CHECK(decode(X509_ASN_ENCODING, a->data.pszObjId, a->data.Value.pbData, a->data.Value.cbData, 0x8000, NULL, &m, &n) && m); if (!m) return;
    IS(m->flags.cbData, 0); CHECK(m->file != NULL); IS(m->file->kind, 3); CHECK(m->file->file && !*m->file->file);
    CHECK(!decode(X509_ASN_ENCODING, "1.3.6.1.4.1.311.2.1.4", der, 40, 0x8000, NULL, &m, &n));
    LocalFree(a);
    // PKCS_CONTENT_INFO, as a time stamp in a signature is one: its type, and the content as it is encoded, or none.
    auto encode = (BOOL (WINAPI *)(DWORD, LPCSTR, const void *, DWORD, void *, void *, DWORD *))(void *)GetProcAddress(GetModuleHandleA("crypt32.dll"), "CryptEncodeObjectEx");
    static const BYTE info[] = { 0x30, 15, 6, 9, 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 1, 7, 2, 0xA0, 2, 0x30, 0 };
    for (int whole = 1; whole >= 0; whole--) {
        BYTE one[17], back[32]; CRYPT_CONTENT_INFO *c = NULL; DWORD size = whole ? 17 : 13, m = sizeof back;
        memcpy(one, info, 17); if (!whole) one[1] = 11;
        n = 0; CHECK(decode(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, PKCS_CONTENT_INFO, one, size, 0, NULL, NULL, &n) && n > sizeof *c);
        CHECK(decode(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, PKCS_CONTENT_INFO, one, size, 0x8000, NULL, &c, &n) && c); if (!c) return;
        CHECK(!strcmp(c->pszObjId, szOID_RSA_signedData)); IS(c->Content.cbData, whole ? 2 : 0); if (whole) CHECK(c->Content.pbData[0] == 0x30 && !c->Content.pbData[1]);
        CHECK(encode(PKCS_7_ASN_ENCODING, PKCS_CONTENT_INFO, c, 0, NULL, back, &m)); IS(m, size); CHECK(!memcmp(back, one, size));
        LocalFree(c);
    }
}
// ProcessWorkingSetWatch: the short query leaves all the records for the next one.
static void working_set() {
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    auto set = (LONG (NTAPI *)(HANDLE, ULONG, void *, ULONG))(void *)GetProcAddress(nt, "NtSetInformationProcess");
    auto get = (LONG (NTAPI *)(HANDLE, ULONG, void *, ULONG, ULONG *))(void *)GetProcAddress(nt, "NtQueryInformationProcess");
    CHECK(set && get); if (!set || !get) return;
    HANDLE h = GetCurrentProcess();
    struct Change { void *pc, *page; };
    static Change changes[4096];
    ULONG used = 0;
    IS((DWORD)get(h, 15, changes, sizeof changes, &used), 0xC0000001);
    IS(set(h, 15, NULL, 0), 0);
    IS((DWORD)set(h, 15, NULL, 0), 0xC0000048);
    char *p = (char *)VirtualAlloc(NULL, 8192, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(p != NULL); if (!p) return;
    ((volatile char *)p)[0] = 1; ((volatile char *)p)[4096] = 2;
    IS((DWORD)get(h, 15, changes, sizeof(Change), &used), 0xC0000023);
    CHECK(used >= 3 * sizeof(Change));
    IS(get(h, 15, changes, sizeof changes, &used), 0);
    bool first = false, second = false, end = false;
    for (unsigned i = 0; i < used / sizeof(Change) && i < 4096; i++) {
        if (!changes[i].pc) { end = true; break; }
        if (changes[i].page == p) first = true;
        if (changes[i].page == p + 4096) second = true;
    }
    CHECK(first && second && end);
    VirtualFree(p, 0, MEM_RELEASE);
    // The extended form gives the thread too, and consumes the same list.
    struct Extended { Change where; ULONG_PTR thread, flags; };
    static Extended more[4096];
    p = (char *)VirtualAlloc(NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(p != NULL); if (!p) return;
    *(volatile char *)p = 1;
    IS(get(h, 42, more, sizeof more, &used), 0);
    bool found = false;
    for (unsigned i = 0; i < used / sizeof(Extended) && i < 4096 && more[i].where.pc; i++) {
        if (more[i].where.page == p && more[i].thread == GetCurrentThreadId()) found = true;
    }
    CHECK(found);
    VirtualFree(p, 0, MEM_RELEASE);
}
static void memory() {
    bitmaps();
    // Code runs from a heap made for it: mov eax, 77; ret, or mov w0, 77; ret.
    HANDLE code = HeapCreate(HEAP_CREATE_ENABLE_EXECUTE, 0, 0);
#ifdef __aarch64__
    static const unsigned give[] = { 0x52800000 | 77 << 5, 0xD65F03C0 };
#else
    static const unsigned char give[] = { 0xB8, 77, 0, 0, 0, 0xC3 };
#endif
    void *small = HeapAlloc(code, 0, sizeof give), *large = HeapAlloc(code, 0, 0x90000);
    CHECK(small && large);
    memcpy(small, give, sizeof give);
    memcpy(large, give, sizeof give);
    CHECK(((int (*)())small)() == 77 && ((int (*)())large)() == 77);
    CHECK(HeapDestroy(code));
#ifdef _WIN64
    // Memory near a system DLL, as what puts code of its own before a function looks for it: up from there, and down.
    for (int up = 0; up < 2; up++) {
        char *from = (char *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtOpenFile"), *at = (char *)((ULONG_PTR)from & ~(ULONG_PTR)0xFFFF), *got = NULL;
        MEMORY_BASIC_INFORMATION m;
        for (int i = 0; i < 4096 && !got; i++) {
            at += up ? 0x10000 : -0x10000;
            if (VirtualQuery(at, &m, sizeof m) != sizeof m) break;
            if (m.State == MEM_FREE) got = (char *)VirtualAlloc(at, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        }
        CHECK(got && got - from < 0x7FFF0000ll && from - got < 0x7FFF0000ll);
        if (got) { memcpy(got, give, sizeof give); CHECK(((int (*)())(void *)got)() == 77); VirtualFree(got, 0, MEM_RELEASE); }
    }
#endif
    placeholders();
    from_app();
    counters();
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    DWORD page = si.dwPageSize;
    char *p = (char *)VirtualAlloc(NULL, 4 * page, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE);
    CHECK(p != NULL);
    if (p) {
        // MemoryWorkingSetExInformation takes the addresses in the buffer, one pair of words per page.
        FROM("ntdll.dll", LONG, NtQueryVirtualMemory, (HANDLE, void *, ULONG, void *, SIZE_T, SIZE_T *)) {
            struct Entry { void *address; ULONG_PTR bits; } list[] = { { p + 1, 0 }, { NULL, 1 } };
            SIZE_T used = 0;
            IS((DWORD)pNtQueryVirtualMemory(GetCurrentProcess(), NULL, 4, list, sizeof(Entry) - 1, &used), 0xC0000004);
            IS(pNtQueryVirtualMemory(GetCurrentProcess(), NULL, 4, list, sizeof list, &used), 0);
            IS(used, sizeof list); CHECK(list[0].address == p + 1);
            IS(list[0].bits & 1, 1); IS(list[0].bits >> 4 & 0x7FF, PAGE_READWRITE); IS(list[1].bits & 1, 0);
        }
        p[page + 5] = 1;
        p[3 * page] = 2;
        void *at[8]; ULONG_PTR n = 8; ULONG each = 0;
        IS(GetWriteWatch(WRITE_WATCH_FLAG_RESET, p, 4 * page, at, &n, &each), 0);
        CHECK(n >= 2);
        IS(each, page);
        IS(ResetWriteWatch(p, 4 * page), 0);
        // The native calls and the Win32 calls see one watch. Reset only the first of two written pages.
        HMODULE nt = GetModuleHandleA("ntdll.dll");
        auto get = (LONG (NTAPI *)(HANDLE, ULONG, void *, SIZE_T, void **, ULONG_PTR *, ULONG *))(void *)GetProcAddress(nt, "NtGetWriteWatch");
        auto reset = (LONG (NTAPI *)(HANDLE, void *, SIZE_T))(void *)GetProcAddress(nt, "NtResetWriteWatch");
        CHECK(get && reset);
        if (get && reset) {
            p[1] = 3; p[page + 5] = 4;
            IS(reset(GetCurrentProcess(), p, page), 0);
            n = 8; each = 0;
            IS(get(GetCurrentProcess(), WRITE_WATCH_FLAG_RESET, p, 4 * page, at, &n, &each), 0);
            IS(n, 1); IS(each, page); CHECK(at[0] == p + page);
            n = 8;
            IS(GetWriteWatch(0, p, 4 * page, at, &n, &each), 0);
            IS(n, 0);
        }
        VirtualFree(p, 0, MEM_RELEASE);
    }
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, 100);
    CHECK(g != NULL);
    void *q = GlobalLock(g);
    CHECK(q != NULL);
    CHECK(GlobalHandle(q) == g);
    GlobalUnlock(g);
    GlobalFree(g);
    SIZE_T lo = 0, hi = 0;
    CHECK(GetProcessWorkingSetSize(GetCurrentProcess(), &lo, &hi));
    CHECK(lo && hi >= lo);
    MEMORYSTATUSEX ms = { sizeof ms };
    CHECK(GlobalMemoryStatusEx(&ms));
    ULONGLONG kb = 0;
    CHECK(GetPhysicallyInstalledSystemMemory(&kb));
    CHECK(kb * 1024 >= ms.ullTotalPhys);
    PROCESS_MEMORY_COUNTERS mc = { sizeof mc };
    CHECK(GetProcessMemoryInfo(GetCurrentProcess(), &mc, sizeof mc));
    CHECK(mc.WorkingSetSize != 0);
    working_set();
    CHECK(GetSystemFirmwareTable('ACPI', 0, NULL, 0) == 0 || GetLastError() == 0);
    // SMBIOS: every structure in its place, those that programs look for, and a number that the registry's isn't.
    DWORD ids[2] = { 9, 9 }; IS(EnumSystemFirmwareTables('RSMB', NULL, 0), 4); IS(EnumSystemFirmwareTables('RSMB', ids, sizeof ids), 4); IS(ids[0], 0); IS(ids[1], 9);
    signed_content();
    UINT whole = GetSystemFirmwareTable('RSMB', 0, NULL, 0); CHECK(whole > 8);
    static BYTE raw[4096]; memset(raw, 0xEE, sizeof raw); IS(GetSystemFirmwareTable('RSMB', 0, raw, 8), whole); IS(raw[0], 0xEE); IS(GetSystemFirmwareTable('RSMB', 0, raw, sizeof raw), whole); IS(raw[whole], 0xEE);
    IS(*(DWORD *)(raw + 4), whole - 8); IS(raw[1], 2);
    // NtQuerySystemInformation gives the same: SYSTEM_FIRMWARE_TABLE_INFORMATION has the provider, what to do, the table and the room.
    auto query = (LONG (NTAPI *)(ULONG, void *, ULONG, ULONG *))(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
    static DWORD asked[1028]; asked[0] = 'RSMB'; asked[1] = 1; ULONG got = 0;
    IS((DWORD)query(76, asked, 16, &got), 0xC0000023); IS(got, 16 + whole); IS(asked[3], whole);
    // What the structure says of its room doesn't count, only the call's size; nor does the table's number, as there is one.
    asked[2] = 0x12345; asked[3] = 0; IS((DWORD)query(76, asked, 16 + whole, &got), 0); IS(asked[3], whole); CHECK(!memcmp(asked + 4, raw, whole)); memset(asked + 4, 0, whole);
    asked[3] = sizeof asked - 16; IS((DWORD)query(76, asked, sizeof asked, &got), 0); IS(asked[3], whole); CHECK(!memcmp(asked + 4, raw, whole)); IS((DWORD)query(76, asked, 8, &got), 0xC0000004);
    unsigned found = 0; bool ended = false; const BYTE *at = raw + 8, *end = raw + whole; const char *maker = NULL; ULONGLONG memory = 0;
    while (at + 4 <= end && !ended) {
        const BYTE *text = at + at[1]; int texts = 0; const char *first = (const char *)text;
        while (*text) { texts++; text += strlen((const char *)text) + 1; }
        if (at[0] < 32) found |= 1u << at[0];
        if (at[0] == 0) { CHECK(at[1] >= 0x18); IS(texts, 3); }
        if (at[0] == 1) { IS(at[1], 0x1B); IS(texts, 5); maker = first; }
        if (at[0] == 4) { IS(at[1], 0x2A); IS(texts, 3); IS(at[0x25], GetActiveProcessorCount(0)); }
        if (at[0] == 16) IS(at[1], 0x17);
        if (at[0] == 17) { IS(at[1], 0x22); WORD n = *(WORD *)(at + 12); memory = n == 0x7FFF ? *(DWORD *)(at + 0x1C) : n; }
        ended = at[0] == 127; at = text + (texts ? 1 : 2);
    }
    CHECK(ended); CHECK(at == end); IS(found, 1 << 0 | 1 << 1 | 1 << 2 | 1 << 3 | 1 << 4 | 1 << 16 | 1 << 17); IS(memory, kb / 1024);
    char value[64] = ""; DWORD room = sizeof value; IS(RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemManufacturer", RRF_RT_REG_SZ, NULL, value, &room), 0); CHECK(maker && !strcmp(value, maker));
    room = sizeof value; IS(RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", "MachineGuid", RRF_RT_REG_SZ, NULL, value, &room), 0); IS(room, 37); IS(value[14], '4');
    char again[64] = ""; room = sizeof again; IS(RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", "MachineGuid", RRF_RT_REG_SZ, NULL, again, &room), 0); CHECK(!strcmp(value, again));
    DWORD mhz = 0; room = sizeof mhz; IS(RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz", RRF_RT_REG_DWORD, NULL, &mhz, &room), 0); CHECK(mhz > 100);
    room = sizeof value; IS(RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", RRF_RT_REG_SZ, NULL, value, &room), 0); CHECK(room > 4);
}

// An inheritable handle has OBJ_INHERIT in SystemHandleInformation.
static void system_handles() {
    FROM("ntdll.dll", LONG, NtQuerySystemInformation, (ULONG, void *, ULONG, ULONG *)) {
        HANDLE h = CreateEventW(NULL, TRUE, FALSE, NULL);
        CHECK(h != NULL); if (!h) return;
        CHECK(SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT));
        struct Entry { USHORT pid, trace; BYTE type, flags; USHORT handle; void *object; ULONG access; };
        struct List { ULONG count; Entry entries[1]; } small = {};
        ULONG used = 0;
        IS((DWORD)pNtQuerySystemInformation(16, NULL, 0, &used), 0xC0000004); IS(used, sizeof small);
        IS((DWORD)pNtQuerySystemInformation(16, &small, sizeof small, &used), 0xC0000004);
        CHECK(used > sizeof small);
        std::vector<BYTE> room(used + 65536);
        IS(pNtQuerySystemInformation(16, room.data(), room.size(), &used), 0);
        auto list = (List *)room.data();
        bool found = false;
        for (ULONG i = 0; i < list->count && sizeof(List) + i * sizeof(Entry) <= room.size(); i++) {
            Entry &e = list->entries[i];
            if (e.pid == (USHORT)GetCurrentProcessId() && e.handle == (USHORT)(ULONG_PTR)h) {
                CHECK(e.flags & 2); CHECK(e.access & EVENT_MODIFY_STATE); found = true; break;
            }
        }
        CHECK(found);
        CloseHandle(h);
    }
}
static void process() {
    system_handles();
    {   // ntdll's variables with counted strings, a process by its number, and names from the system's root.
        struct U { USHORT length, room; WCHAR *text; };
        struct A { ULONG size; HANDLE root; U *name; ULONG flags; void *a, *b; };
        SetEnvironmentVariableW(L"MAST_ONE", L"value");
        WCHAR name[] = L"MAST_ONE", room[16]; U n = { 16, 18, name }, v = { 0, sizeof room, room };
        FROM("ntdll.dll", LONG, RtlQueryEnvironmentVariable_U, (void *, U *, U *)) {
            IS(pRtlQueryEnvironmentVariable_U(NULL, &n, &v), 0); IS(v.length, 10); CHECK(!wcscmp(room, L"value"));
            v.room = 8; IS(pRtlQueryEnvironmentVariable_U(NULL, &n, &v), (LONG)0xC0000023); IS(v.length, 10);
            v.room = sizeof room; n.length = 14; IS(pRtlQueryEnvironmentVariable_U(NULL, &n, &v), (LONG)0xC0000100);
        }
        // C functions, a digest and a search that it exports. The types here are of WINAPI, which is these functions' own way
        // only in 64 bits.
        if (sizeof(void *) == 8) { FROM("ntdll.dll", int, _wcsicmp, (const WCHAR *, const WCHAR *)) IS(p_wcsicmp(L"Mast", L"mAST"), 0); }
        if (sizeof(void *) == 8) { FROM("ntdll.dll", ULONG, wcstoul, (const WCHAR *, WCHAR **, int)) IS(pwcstoul(L"0x1F", NULL, 16), 0x1Fu); }
        if (sizeof(void *) == 8) { FROM("ntdll.dll", void *, memset, (void *, int, size_t)) { char b[4] = {}; pmemset(b, 7, 3); CHECK(b[2] == 7 && !b[3]); } }
        FROM("ntdll.dll", LONG, RtlFindCharInUnicodeString, (ULONG, U *, U *, USHORT *)) {
            WCHAR path[] = L"a\\b\\c", slash[] = L"\\"; U p = { 10, 12, path }, c = { 2, 4, slash }; USHORT at = 9;
            IS(pRtlFindCharInUnicodeString(1, &p, &c, &at), 0); IS(at, 6);
            c.length = 0; IS(pRtlFindCharInUnicodeString(1, &p, &c, &at), (LONG)0xC0000225); IS(at, 0);
        }
        FROM("bcrypt.dll", LONG, BCryptOpenAlgorithmProvider, (void **, const WCHAR *, const WCHAR *, ULONG)) {
            void *a = NULL; IS(pBCryptOpenAlgorithmProvider(&a, L"SHA256", NULL, 0x20), 0);
            IS(pBCryptOpenAlgorithmProvider(&a, L"AES", NULL, 0x20) < 0, 1); IS(pBCryptOpenAlgorithmProvider(&a, L"SHA256", NULL, 0x4000), (LONG)0xC000000D);
        }
        FROM("ntdll.dll", LONG, RtlExpandEnvironmentStrings, (void *, const WCHAR *, SIZE_T, WCHAR *, SIZE_T, SIZE_T *)) {
            SIZE_T got = 0;
            IS(pRtlExpandEnvironmentStrings(NULL, L"a%MAST_ONE%b", 12, room, 16, &got), 0); IS(got, 8u); CHECK(!wcscmp(room, L"avalueb"));
            IS(pRtlExpandEnvironmentStrings(NULL, L"a%MAST_ONE%b", 12, room, 7, &got), (LONG)0xC0000023); IS(got, 8u);
        }
        FROM("ntdll.dll", LONG, RtlDosPathNameToNtPathName_U_WithStatus, (const WCHAR *, U *, WCHAR **, void *)) {
            U full = {}; WCHAR *part = NULL;
            IS(pRtlDosPathNameToNtPathName_U_WithStatus(L"C:\\Windows\\win.ini", &full, &part, NULL), 0);
            CHECK(full.text && !wcscmp(full.text, L"\\??\\C:\\Windows\\win.ini") && part && !wcscmp(part, L"win.ini"));
        }
        FROM("ntdll.dll", LONG, NtOpenProcess, (HANDLE *, ACCESS_MASK, A *, HANDLE *)) {
            HANDLE h = NULL, client[2] = { (HANDLE)(ULONG_PTR)GetCurrentProcessId(), NULL }; A a = { sizeof a };
            IS(pNtOpenProcess(&h, PROCESS_QUERY_INFORMATION, &a, client), 0); IS(GetProcessId(h), GetCurrentProcessId()); CloseHandle(h);
            client[0] = (HANDLE)(ULONG_PTR)0x7FFFFFF0; IS(pNtOpenProcess(&h, PROCESS_QUERY_INFORMATION, &a, client), (LONG)0xC000000B);
        }
        FROM("ntdll.dll", LONG, NtOpenFile, (HANDLE *, ACCESS_MASK, A *, void *, ULONG, ULONG)) {
            WCHAR root[] = L"\\SystemRoot\\System32\\CatRoot\\{F750E6C3-38EE-11D1-85E5-00C04FC295EE}", bad[] = L"\\SystemRootless";
            U r = { sizeof root - 2, sizeof root, root }, w = { sizeof bad - 2, sizeof bad, bad }; A a = { sizeof a, NULL, &r, 0x40 }, x = { sizeof x, NULL, &w, 0x40 };
            HANDLE h = NULL; ULONG_PTR io[2];
            IS(pNtOpenFile(&h, FILE_LIST_DIRECTORY | SYNCHRONIZE, &a, io, 7, 0x21), 0); CloseHandle(h);
            CHECK(pNtOpenFile(&h, FILE_LIST_DIRECTORY | SYNCHRONIZE, &x, io, 7, 0x21) < 0);
            WCHAR volume[] = L"\\Device\\HarddiskVolume3\\Windows"; U v = { sizeof volume - 2, sizeof volume, volume }; a.name = &v;
            IS(pNtOpenFile(&h, FILE_LIST_DIRECTORY | SYNCHRONIZE, &a, io, 7, 0x21), 0); CloseHandle(h);
        }
    }
    PROCESS_POWER_THROTTLING_STATE t = { PROCESS_POWER_THROTTLING_CURRENT_VERSION, 1, 0 };
    CHECK(SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &t, sizeof t));
    THREAD_POWER_THROTTLING_STATE u = { THREAD_POWER_THROTTLING_CURRENT_VERSION, 1, 0 };
    CHECK(SetThreadInformation(GetCurrentThread(), ThreadPowerThrottling, &u, sizeof u));
    FAILS(SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &t, 3), ERROR_BAD_LENGTH);
    CHECK(SetProcessShutdownParameters(0x300, 1));
    DWORD level = 0, flags = 0;
    CHECK(GetProcessShutdownParameters(&level, &flags));
    IS(level, 0x300); IS(flags, 1);
    DWORD session = 99;
    CHECK(ProcessIdToSessionId(GetCurrentProcessId(), &session));
    IS(session, WTSGetActiveConsoleSessionId());
    UINT32 n = 0;
    FROM("kernel32.dll", LONG, GetCurrentPackageFullName, (UINT32 *, PWSTR)) IS(pGetCurrentPackageFullName(&n, NULL), 15700);
    PROCESS_MITIGATION_DEP_POLICY dep = {};
    CHECK(GetProcessMitigationPolicy(GetCurrentProcess(), ProcessDEPPolicy, &dep, sizeof dep));
    CHECK(dep.Enable);
    ULONG need = 0;
    CHECK(!GetSystemCpuSetInformation(NULL, 0, &need, GetCurrentProcess(), 0));
    IS(GetLastError(), ERROR_INSUFFICIENT_BUFFER);
    std::vector<BYTE> b(need);
    CHECK(GetSystemCpuSetInformation((PSYSTEM_CPU_SET_INFORMATION)b.data(), need, &need, GetCurrentProcess(), 0));
    CHECK(need >= sizeof(SYSTEM_CPU_SET_INFORMATION));
    CHECK(!CheckRemoteDebuggerPresent(GetCurrentProcess(), NULL));
    BOOL debugged = TRUE;
    CHECK(CheckRemoteDebuggerPresent(GetCurrentProcess(), &debugged));
    IS(debugged, FALSE);
    char name[MAX_PATH];
    CHECK(GetModuleBaseNameA(GetCurrentProcess(), NULL, name, sizeof name));
    CHECK(!_stricmp(name, "program.exe"));
    DWORD ids[1024], got = 0;
    CHECK(EnumProcesses(ids, sizeof ids, &got));
    bool me = false;
    for (DWORD i = 0; i < got / 4; i++) me |= ids[i] == GetCurrentProcessId();
    CHECK(me);
    SYNCHRONIZATION_BARRIER bar;
    CHECK(InitializeSynchronizationBarrier(&bar, 1, 0));
    CHECK(EnterSynchronizationBarrier(&bar, 0));
    CHECK(DeleteSynchronizationBarrier(&bar));
}

static void texts() {
    WCHAR w[64];
    IS(NormalizeString(NormalizationC, L"e\x0301", -1, w, 64), 2);
    IS(w[0], 0xE9);
    IS(NormalizeString(NormalizationD, L"\x00E9", 1, w, 64), 2);
    CHECK(IsNormalizedString(NormalizationC, L"\x00E9", -1));
    CHECK(!IsNormalizedString(NormalizationC, L"e\x0301", -1));
    // Kana, width and words' capitals, and what a comparison leaves out.
    auto mapped = [](DWORD flags, const WCHAR *from, const WCHAR *want, int line) {
        WCHAR b[64] = {};
        int n = LCMapStringEx(L"ja-JP", flags, from, -1, b, 64, NULL, NULL, 0), m = LCMapStringEx(L"ja-JP", flags, from, -1, NULL, 0, NULL, NULL, 0);
        if (n != (int)wcslen(want) + 1 || m != n || wcscmp(b, want)) { printf("  line %d: flags %lx give %d of %d:", line, flags, n, m); for (WCHAR *c = b; *c; c++) printf(" %04x", *c); printf("\n"); failures++; }
    };
    mapped(LCMAP_KATAKANA, L"\x3072\x3089\x304C\x306A x", L"\x30D2\x30E9\x30AC\x30CA x", __LINE__);
    mapped(LCMAP_HIRAGANA, L"\x30AB\x30FC\x30D7", L"\x304B\x30FC\x3077", __LINE__);
    mapped(LCMAP_FULLWIDTH, L"\xFF76\xFF9E\xFF8A\xFF9F\xFF9D A1", L"\x30AC\x30D1\x30F3\x3000\xFF21\xFF11", __LINE__);
    mapped(LCMAP_HALFWIDTH, L"\x30AC\x30D1\x30F3\x30F4\x3000\xFF21\xFF11\x3042", L"\xFF76\xFF9E\xFF8A\xFF9F\xFF9D\xFF73\xFF9E A1\x3042", __LINE__);
    mapped(LCMAP_KATAKANA | LCMAP_HALFWIDTH, L"\x304C\x3093", L"\xFF76\xFF9E\xFF9D", __LINE__);
    mapped(LCMAP_HIRAGANA | LCMAP_FULLWIDTH, L"\xFF76\xFF9E", L"\x304C", __LINE__);
    mapped(LCMAP_TITLECASE, L"the wIND isn't 2nd", L"The Wind Isn't 2nd", __LINE__);
    FAILS(LCMapStringEx(L"ja-JP", LCMAP_HALFWIDTH | LCMAP_FULLWIDTH, L"a", 1, w, 64, NULL, NULL, 0), ERROR_INVALID_FLAGS);
    FAILS(LCMapStringEx(L"ja-JP", LCMAP_HIRAGANA | LCMAP_KATAKANA, L"a", 1, w, 64, NULL, NULL, 0), ERROR_INVALID_FLAGS);
#define ORDER(flags, a, b) CompareStringEx(L"ja-JP", flags, a, -1, b, -1, NULL, NULL, 0)
    IS(ORDER(NORM_IGNOREKANATYPE, L"\x3072", L"\x30D2"), CSTR_EQUAL); CHECK(ORDER(0, L"\x3072", L"\x30D2") != CSTR_EQUAL);
    IS(ORDER(NORM_IGNOREWIDTH, L"\xFF76\xFF9E" L"A", L"\x30AC\xFF21"), CSTR_EQUAL);
    IS(ORDER(SORT_DIGITSASNUMBERS, L"file2", L"file10"), CSTR_LESS_THAN); IS(ORDER(0, L"file2", L"file10"), CSTR_GREATER_THAN);
    IS(ORDER(SORT_DIGITSASNUMBERS, L"a10b", L"a010B"), CSTR_LESS_THAN); IS(ORDER(SORT_DIGITSASNUMBERS | NORM_IGNORECASE, L"a10b", L"a010B"), CSTR_EQUAL);
    IS(ORDER(SORT_DIGITSASNUMBERS, L"a", L"a1"), CSTR_LESS_THAN); IS(ORDER(SORT_DIGITSASNUMBERS, L"a9z", L"a10"), CSTR_LESS_THAN);
    IS(ORDER(0, L"caf\x00E9", L"cafe\x0301"), CSTR_EQUAL); CHECK(ORDER(0, L"cafe", L"cafe\x0301") == CSTR_LESS_THAN);
    unsigned char k2[64], k10[64];
    CHECK(LCMapStringEx(L"en-US", LCMAP_SORTKEY | SORT_DIGITSASNUMBERS, L"file2", -1, (WCHAR *)k2, 64, NULL, NULL, 0) && LCMapStringEx(L"en-US", LCMAP_SORTKEY | SORT_DIGITSASNUMBERS, L"file10", -1, (WCHAR *)k10, 64, NULL, NULL, 0));
    CHECK(strcmp((char *)k2, (char *)k10) < 0);
    IS(FoldStringW(MAP_FOLDDIGITS, L"\x0663", 1, w, 64), 1);
    IS(w[0], '3');
    int n = IdnToAscii(0, L"b\x00FC" L"cher.example", -1, w, 64);
    CHECK(n > 0 && !wcscmp(w, L"xn--bcher-kva.example"));
    n = IdnToUnicode(0, L"xn--bcher-kva.example", -1, w, 64);
    CHECK(n > 0 && !wcscmp(w, L"b\x00FC" L"cher.example"));
    char t[64];
    CHECK(CharToOemBuffW(L"\x00E9z", t, 3));
    CHECK((BYTE)t[0] == 0x82 && t[1] == 'z' && !t[2]);
    CHECK(OemToCharA(t, t));
    CHECK((BYTE)t[0] == 0xE9);
    IS(CharUpperBuffA(t, 2), 2);
    CHECK((BYTE)t[0] == 0xC9 && t[1] == 'Z');
    IS(CharUpperBuffW(wcscpy(w, L"ab\x00E9"), 3), 3);
    CHECK(!wcscmp(w, L"AB\x00C9"));
}

static void paths() {
    FROM("api-ms-win-core-path-l1-1-0.dll", HRESULT, PathCchCombine, (PWSTR, size_t, PCWSTR, PCWSTR)) {
        WCHAR w[MAX_PATH];
        IS(pPathCchCombine(w, MAX_PATH, L"C:\\a\\b", L"..\\c.txt"), S_OK);
        CHECK(!wcscmp(w, L"C:\\a\\c.txt"));
        IS(pPathCchCombine(w, 4, L"C:\\a\\b", L"c.txt"), HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER));
    }
    FROM("kernelbase.dll", HRESULT, PathCchRemoveFileSpec, (PWSTR, size_t)) {
        WCHAR w[MAX_PATH] = L"C:\\a\\b";
        IS(pPathCchRemoveFileSpec(w, MAX_PATH), S_OK);
        CHECK(!wcscmp(w, L"C:\\a"));
        IS(pPathCchRemoveFileSpec(w, MAX_PATH), S_OK);
        CHECK(!wcscmp(w, L"C:\\"));
        IS(pPathCchRemoveFileSpec(w, MAX_PATH), S_FALSE);
    }
    FROM("kernelbase.dll", HRESULT, PathCchRenameExtension, (PWSTR, size_t, PCWSTR)) {
        WCHAR w[MAX_PATH] = L"C:\\a.txt";
        IS(pPathCchRenameExtension(w, MAX_PATH, L"dat"), S_OK);
        CHECK(!wcscmp(w, L"C:\\a.dat"));
    }
    char t[128]; DWORD n = sizeof t;
    IS(UrlUnescapeA((LPSTR)"a%20b%41", t, &n, 0), S_OK);
    CHECK(!strcmp(t, "a bA")); IS(n, 4);
    WCHAR w[128]; n = 128;
    IS(UrlEscapeW(L"http://x/a b?c d", w, &n, 0), S_OK);
    CHECK(!wcscmp(w, L"http://x/a%20b?c%20d"));
    IS(PathGetCharTypeW(L'*'), GCT_WILD); IS(PathGetCharTypeW(L'\\'), GCT_SEPARATOR);
    IStream *s = NULL;
    put("stream.txt", "some bytes");
    IS(SHCreateStreamOnFileA("stream.txt", STGM_READ, &s), S_OK);
    if (s) { ULONG got = 0; IS(s->Read(t, 100, &got), S_OK); IS(got, 10); CHECK(!memcmp(t, "some bytes", 10)); s->Release(); }
}

static volatile LONG io_bytes;
static HANDLE io_done;
static VOID CALLBACK io(PTP_CALLBACK_INSTANCE, PVOID, PVOID, ULONG e, ULONG_PTR n, PTP_IO) { io_bytes = e ? -1 : (LONG)n; SetEvent(io_done); }
static void pool() {
    put("io.txt", "0123456789");
    HANDLE f = CreateFileA("io.txt", GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    CHECK(f != INVALID_HANDLE_VALUE);
    io_done = CreateEventA(NULL, FALSE, FALSE, NULL);
    PTP_IO t = CreateThreadpoolIo(f, io, NULL, NULL);
    CHECK(t != NULL);
    if (!t) return;
    OVERLAPPED o = {};
    char b[32];
    StartThreadpoolIo(t);
    if (!ReadFile(f, b, sizeof b, NULL, &o)) IS(GetLastError(), ERROR_IO_PENDING);
    IS(WaitForSingleObject(io_done, 5000), 0);
    IS(io_bytes, 10);
    WaitForThreadpoolIoCallbacks(t, FALSE);
    CloseThreadpoolIo(t);
    CloseHandle(f);
}

static void crypto() {
    HCRYPTPROV p = 0;
    CHECK(CryptAcquireContextA(&p, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT));
    struct { BLOBHEADER h; DWORD n; BYTE key[16]; } blob = { { PLAINTEXTKEYBLOB, CUR_BLOB_VERSION, 0, CALG_AES_128 }, 16, {} };
    // FIPS 197, appendix C.1.
    for (int i = 0; i < 16; i++) blob.key[i] = i;
    HCRYPTKEY k = 0;
    CHECK(CryptImportKey(p, (BYTE *)&blob, sizeof blob, 0, 0, &k));
    DWORD mode = CRYPT_MODE_ECB;
    CHECK(CryptSetKeyParam(k, KP_MODE, (BYTE *)&mode, 0));
    BYTE d[32];
    for (int i = 0; i < 16; i++) d[i] = i * 0x11;
    static const BYTE want[16] = { 0x69, 0xC4, 0xE0, 0xD8, 0x6A, 0x7B, 0x04, 0x30, 0xD8, 0xCD, 0xB7, 0x80, 0x70, 0xB4, 0xC5, 0x5A };
    DWORD n = 16;
    CHECK(CryptEncrypt(k, 0, FALSE, 0, d, &n, sizeof d));
    IS(n, 16);
    CHECK(!memcmp(d, want, 16));
    CHECK(CryptDecrypt(k, 0, FALSE, 0, d, &n));
    CHECK(d[1] == 0x11 && d[15] == 0xFF);
    CryptDestroyKey(k);
    HCRYPTHASH h = 0;
    CHECK(CryptCreateHash(p, CALG_SHA_256, 0, 0, &h));
    CHECK(CryptHashData(h, (const BYTE *)"password", 8, 0));
    CHECK(CryptDeriveKey(p, CALG_AES_256, h, 0, &k));
    char text[64] = "a message of some length";
    n = 25;
    CHECK(CryptEncrypt(k, 0, TRUE, 0, (BYTE *)text, &n, sizeof text));
    IS(n, 32);
    CHECK(CryptDecrypt(k, 0, TRUE, 0, (BYTE *)text, &n));
    IS(n, 25);
    CHECK(!strcmp(text, "a message of some length"));
    CryptDestroyKey(k); CryptDestroyHash(h); CryptReleaseContext(p, 0);
}

static void trustees() {
    LUID l = {};
    CHECK(AllocateLocallyUniqueId(&l));
    CHECK(l.LowPart || l.HighPart);
    EXPLICIT_ACCESSA e;
    BuildExplicitAccessWithNameA(&e, (LPSTR)"Everyone", GENERIC_READ, SET_ACCESS, NO_INHERITANCE);
    PACL acl = NULL;
    IS(SetEntriesInAclA(1, &e, NULL, &acl), 0);
    CHECK(acl && acl->AceCount == 1);
    ULONG count = 0; PEXPLICIT_ACCESSA list = NULL;
    IS(GetExplicitEntriesFromAclA(acl, &count, &list), 0);
    IS(count, 1);
    LocalFree(list); LocalFree(acl);
    CHECK(ImpersonateSelf(SecurityImpersonation));
    HANDLE t = NULL;
    CHECK(OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &t));
    CloseHandle(t);
    CHECK(RevertToSelf());
    FAILS(OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &t), ERROR_NO_TOKEN);
    FAILS(LogonUserA("nobody", ".", "x", LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT, &t), ERROR_LOGON_FAILURE);
}

static SERVICE_STATUS_HANDLE status_handle;
static HANDLE stop;
static void state(DWORD now) {
    SERVICE_STATUS s = { SERVICE_WIN32_OWN_PROCESS, now, now == SERVICE_RUNNING ? (DWORD)SERVICE_ACCEPT_STOP : 0 };
    SetServiceStatus(status_handle, &s);
}
static VOID WINAPI control(DWORD c) { if (c == SERVICE_CONTROL_STOP) { state(SERVICE_STOP_PENDING); SetEvent(stop); } }
static VOID WINAPI service_main(DWORD, LPSTR *) {
    stop = CreateEventA(NULL, TRUE, FALSE, NULL);
    // A service is in session 0: what it names is the machine's, also with Local\ before it.
    CreateMutexA(NULL, FALSE, "MastServiceBare"); CreateMutexA(NULL, FALSE, "Local\\MastServiceLocal"); CreateMutexA(NULL, FALSE, "Global\\MastServiceGlobal");
    status_handle = RegisterServiceCtrlHandlerA("MastTest", control);
    state(SERVICE_RUNNING);
    WaitForSingleObject(stop, 20000);
    state(SERVICE_STOPPED);
}
static DWORD wait_for(SC_HANDLE s, DWORD want) {
    SERVICE_STATUS st = {};
    for (int i = 0; i < 100; i++) { QueryServiceStatus(s, &st); if (st.dwCurrentState == want) break; Sleep(50); }
    return st.dwCurrentState;
}
static void services() {
    SC_HANDLE m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    CHECK(m != NULL);
    FAILS(OpenServiceA(m, "NoSuchService", SERVICE_QUERY_STATUS), ERROR_SERVICE_DOES_NOT_EXIST);
    // Those of Windows' own whose work Mast does run already.
    for (const char *name : { "Winmgmt", "bits", "Schedule", "msiserver", "NlaSvc" }) {
        SC_HANDLE own = OpenServiceA(m, name, SERVICE_QUERY_STATUS | SERVICE_START);
        CHECK(own != NULL); if (!own) continue;
        SERVICE_STATUS now = {}; CHECK(QueryServiceStatus(own, &now)); IS(now.dwCurrentState, SERVICE_RUNNING);
        FAILS(StartServiceA(own, 0, NULL), ERROR_SERVICE_ALREADY_RUNNING);
        CloseServiceHandle(own);
    }
    std::string line = "\"" + self + "\" service";
    SC_HANDLE s = OpenServiceA(m, "MastTest", SERVICE_ALL_ACCESS);
    if (s) { DeleteService(s); CloseServiceHandle(s); }
    s = CreateServiceA(m, "MastTest", "Mast's test", SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, line.c_str(), NULL, NULL, NULL, NULL, NULL);
    CHECK(s != NULL);
    IS(wait_for(s, SERVICE_STOPPED), SERVICE_STOPPED);
    SERVICE_DESCRIPTIONW about = { (LPWSTR)L"What it is for" };
    CHECK(ChangeServiceConfig2W(s, SERVICE_CONFIG_DESCRIPTION, &about));
    SC_ACTION acts[2] = { { SC_ACTION_RESTART, 1000 }, { SC_ACTION_NONE, 0 } };
    SERVICE_FAILURE_ACTIONSW failing = { 60, NULL, (LPWSTR)L"cmd", 2, acts };
    CHECK(ChangeServiceConfig2W(s, SERVICE_CONFIG_FAILURE_ACTIONS, &failing));
    alignas(8) BYTE room[512]; DWORD need = 0;
    FAILS(QueryServiceConfig2W(s, SERVICE_CONFIG_DESCRIPTION, NULL, 0, &need), ERROR_INSUFFICIENT_BUFFER);
    CHECK(need > sizeof about && QueryServiceConfig2W(s, SERVICE_CONFIG_DESCRIPTION, room, sizeof room, &need));
    CHECK(!wcscmp(((SERVICE_DESCRIPTIONW *)room)->lpDescription, about.lpDescription));
    CHECK(QueryServiceConfig2W(s, SERVICE_CONFIG_FAILURE_ACTIONS, room, sizeof room, &need));
    SERVICE_FAILURE_ACTIONSW *f = (SERVICE_FAILURE_ACTIONSW *)room;
    CHECK(f->dwResetPeriod == 60 && f->cActions == 2 && f->lpsaActions[0].Delay == 1000 && !f->lpRebootMsg && !wcscmp(f->lpCommand, L"cmd"));
    CHECK(StartServiceA(s, 0, NULL));
    IS(wait_for(s, SERVICE_RUNNING), SERVICE_RUNNING);
    for (std::string name : { "MastServiceBare", "MastServiceLocal", "MastServiceGlobal" }) {
        HANDLE h = OpenMutexA(SYNCHRONIZE, FALSE, ("Global\\" + name).c_str());
        CHECK(h); CloseHandle(h);
        FAILS(OpenMutexA(SYNCHRONIZE, FALSE, name.c_str()), ERROR_FILE_NOT_FOUND);
    }
    FAILS(StartServiceA(s, 0, NULL), ERROR_SERVICE_ALREADY_RUNNING);
    SERVICE_STATUS st;
    CHECK(ControlService(s, SERVICE_CONTROL_STOP, &st));
    IS(wait_for(s, SERVICE_STOPPED), SERVICE_STOPPED);
    FAILS(ControlService(s, SERVICE_CONTROL_STOP, &st), ERROR_SERVICE_NOT_ACTIVE);
    // Its settings again: what isn't given stays.
    CHECK(ChangeServiceConfigW(s, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE, NULL, NULL, NULL, L"RpcSs\0EventLog\0", NULL, NULL, L"Changed name"));
    {
        std::vector<BYTE> room(4096);
        QUERY_SERVICE_CONFIGW *c = (QUERY_SERVICE_CONFIGW *)room.data();
        DWORD need = 0;
        CHECK(QueryServiceConfigW(s, c, room.size(), &need));
        IS(c->dwStartType, SERVICE_DISABLED);
        CHECK(c->dwServiceType == SERVICE_WIN32_OWN_PROCESS && c->lpBinaryPathName[0]);
        CHECK(!lstrcmpW(c->lpDisplayName, L"Changed name") && !lstrcmpW(c->lpDependencies, L"RpcSs") && !lstrcmpW(c->lpDependencies + 6, L"EventLog"));
        CHECK(ChangeServiceConfigA(s, SERVICE_NO_CHANGE, SERVICE_DEMAND_START, SERVICE_NO_CHANGE, NULL, NULL, NULL, "", NULL, NULL, "Narrow name"));
        CHECK(QueryServiceConfigW(s, c, room.size(), &need));
        CHECK(c->dwStartType == SERVICE_DEMAND_START && !lstrcmpW(c->lpDisplayName, L"Narrow name") && !c->lpDependencies[0]);
        CHECK(!ChangeServiceConfigW(s, SERVICE_NO_CHANGE, 9, SERVICE_NO_CHANGE, NULL, NULL, NULL, NULL, NULL, NULL, NULL) && GetLastError() == ERROR_INVALID_PARAMETER);
        // Its security: asked for by size, changed as an absolute descriptor, and read back.
        need = 0;
        CHECK(!QueryServiceObjectSecurity(s, DACL_SECURITY_INFORMATION, room.data(), 0, &need) && GetLastError() == ERROR_INSUFFICIENT_BUFFER && need >= 20);
        CHECK(QueryServiceObjectSecurity(s, DACL_SECURITY_INFORMATION, room.data(), need, &need));
        BOOL present = FALSE, usual = FALSE;
        PACL list = NULL;
        CHECK(GetSecurityDescriptorDacl(room.data(), &present, &list, &usual) && present && list);
        SID_IDENTIFIER_AUTHORITY world = SECURITY_WORLD_SID_AUTHORITY;
        PSID everyone = NULL;
        CHECK(AllocateAndInitializeSid(&world, 1, 0, 0, 0, 0, 0, 0, 0, 0, &everyone));
        BYTE acl[256];
        InitializeAcl((PACL)acl, sizeof acl, ACL_REVISION);
        CHECK(AddAccessAllowedAce((PACL)acl, ACL_REVISION, SERVICE_START | SERVICE_QUERY_STATUS, everyone));
        SECURITY_DESCRIPTOR d;
        InitializeSecurityDescriptor(&d, SECURITY_DESCRIPTOR_REVISION);
        SetSecurityDescriptorDacl(&d, TRUE, (PACL)acl, FALSE);
        CHECK(SetServiceObjectSecurity(s, DACL_SECURITY_INFORMATION, &d));
        CHECK(QueryServiceObjectSecurity(s, DACL_SECURITY_INFORMATION, room.data(), room.size(), &need));
        list = NULL;
        CHECK(GetSecurityDescriptorDacl(room.data(), &present, &list, &usual) && present && list && list->AceCount == 1);
        ACCESS_ALLOWED_ACE *ace = NULL;
        CHECK(list && GetAce(list, 0, (void **)&ace) && ace->Mask == (SERVICE_START | SERVICE_QUERY_STATUS) && EqualSid(&ace->SidStart, everyone));
        PSID owner = NULL;
        CHECK(QueryServiceObjectSecurity(s, OWNER_SECURITY_INFORMATION, room.data(), room.size(), &need) && GetSecurityDescriptorOwner(room.data(), &owner, &usual) && owner);
        CHECK(!SetServiceObjectSecurity(NULL, DACL_SECURITY_INFORMATION, &d) && GetLastError() == ERROR_INVALID_HANDLE);
        FreeSid(everyone);
    }
    CHECK(DeleteService(s));
    CloseServiceHandle(s);
    FAILS(OpenServiceA(m, "MastTest", SERVICE_QUERY_STATUS), ERROR_SERVICE_DOES_NOT_EXIST);
    CloseServiceHandle(m);
}

static void credentials() {
    CREDENTIALA c = {};
    c.Type = CRED_TYPE_GENERIC;
    c.TargetName = (LPSTR)"mast:test";
    c.UserName = (LPSTR)"somebody";
    c.CredentialBlob = (LPBYTE)"abc";
    c.CredentialBlobSize = 3;
    c.Persist = CRED_PERSIST_SESSION;
    CHECK(CredWriteA(&c, 0));
    PCREDENTIALA got = NULL;
    CHECK(CredReadA("mast:test", CRED_TYPE_GENERIC, 0, &got));
    if (got) { CHECK(!strcmp(got->UserName, "somebody") && got->CredentialBlobSize == 3 && !memcmp(got->CredentialBlob, "abc", 3)); CredFree(got); }
    DWORD n = 0; PCREDENTIALA *all = NULL;
    CHECK(CredEnumerateA("mast:*", 0, &n, &all));
    IS(n, 1);
    CredFree(all);
    CHECK(CredDeleteA("mast:test", CRED_TYPE_GENERIC, 0));
    FAILS(CredReadA("mast:test", CRED_TYPE_GENERIC, 0, &got), ERROR_NOT_FOUND);
}

static void registry() {
    HKEY k;
    IS(RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\MastTest", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL), 0);
    IS(RegSetKeyValueA(k, "sub", "v", REG_SZ, "x", 2), 0);
    IS(RegSetValueExA(k, "one", 0, REG_SZ, (const BYTE *)"first", 6), 0);
    DWORD two = 2;
    IS(RegSetValueExA(k, "two", 0, REG_DWORD, (const BYTE *)&two, 4), 0);
    struct U { USHORT length, room; const WCHAR *text; } name = { 6, 8, L"two" };
    FROM("ntdll.dll", LONG, NtQueryValueKey, (HANDLE, U *, ULONG, void *, ULONG, ULONG *)) {
        alignas(8) DWORD info[12] = {};
        ULONG used = 0;
        // PartialInformationAlign64 starts with the type, FullInformationAlign64 aligns the data after the name.
        IS((DWORD)pNtQueryValueKey(k, &name, 4, NULL, 0, &used), 0xC0000023); IS(used, 12);
        IS((DWORD)pNtQueryValueKey(k, &name, 4, info, 8, &used), 0x80000005); IS(used, 12);
        IS(info[0], REG_DWORD); IS(info[1], 4); IS(info[2], 0);
        IS(pNtQueryValueKey(k, &name, 4, info, 12, &used), 0); IS(info[2], two);
        IS(pNtQueryValueKey(k, &name, 3, info, sizeof info, &used), 0);
        IS((DWORD)pNtQueryValueKey(k, &name, 3, info + 1, 40, &used), 0x80000002); IS((DWORD)pNtQueryValueKey(k, &name, 4, info + 1, 40, &used), 0x80000002);
        IS(used, 36); IS(info[1], REG_DWORD); IS(info[2], 32); IS(info[4], 6); IS(info[8], two);
    }
    FROM("ntdll.dll", LONG, NtEnumerateValueKey, (HANDLE, ULONG, ULONG, void *, ULONG, ULONG *)) {
        alignas(8) DWORD info[12] = {};
        ULONG used = 0;
        IS((DWORD)pNtEnumerateValueKey(k, 0, 3, info, sizeof info, &used), 0xC000000D);
        IS((DWORD)pNtEnumerateValueKey(k, 0, 4, info, sizeof info, &used), 0xC000000D);
    }
    VALENTA v[2] = {};
    v[0].ve_valuename = (LPSTR)"one"; v[1].ve_valuename = (LPSTR)"two";
    char b[64]; DWORD n = sizeof b;
    IS(RegQueryMultipleValuesA(k, v, 2, b, &n), 0);
    CHECK(!strcmp((char *)v[0].ve_valueptr, "first") && v[1].ve_type == REG_DWORD && *(DWORD *)v[1].ve_valueptr == 2);
    IS(RegDeleteKeyValueA(k, "sub", "v"), 0);
    IS(RegDeleteTreeA(k, NULL), 0);
    RegCloseKey(k);
    IS(RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\MastTest"), 0);
    IS(RegDisablePredefinedCache(), 0);

    // The two views of the machine's software: each has its own, and a delete says which it means.
    const char *both = "Software\\MastViews";
    HKEY wide, narrow;
    IS(RegCreateKeyExA(HKEY_LOCAL_MACHINE, both, 0, NULL, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, NULL, &wide, NULL), 0);
    IS(RegCreateKeyExA(HKEY_LOCAL_MACHINE, both, 0, NULL, 0, KEY_ALL_ACCESS | KEY_WOW64_32KEY, NULL, &narrow, NULL), 0);
    IS(RegSetValueExA(wide, "bits", 0, REG_SZ, (const BYTE *)"64", 3), 0);
    IS(RegSetValueExA(narrow, "bits", 0, REG_SZ, (const BYTE *)"32", 3), 0);
    RegCloseKey(wide); RegCloseKey(narrow);
    n = sizeof b;
    IS(RegGetValueA(HKEY_LOCAL_MACHINE, both, "bits", RRF_RT_REG_SZ | 0x00010000, NULL, b, &n), 0);
    CHECK(!strcmp(b, "64"));
    n = sizeof b;
    IS(RegGetValueA(HKEY_LOCAL_MACHINE, both, "bits", RRF_RT_REG_SZ | 0x00020000, NULL, b, &n), 0);
    CHECK(!strcmp(b, "32"));
    n = sizeof b;
    IS(RegGetValueA(HKEY_LOCAL_MACHINE, both, "bits", RRF_RT_REG_SZ | 0x00030000, NULL, b, &n), ERROR_INVALID_PARAMETER);
    IS(RegDeleteKeyExA(HKEY_LOCAL_MACHINE, both, KEY_WOW64_32KEY, 0), 0);
    IS(RegOpenKeyExA(HKEY_LOCAL_MACHINE, both, 0, KEY_READ | KEY_WOW64_32KEY, &narrow), ERROR_FILE_NOT_FOUND);
    IS(RegOpenKeyExA(HKEY_LOCAL_MACHINE, both, 0, KEY_READ | KEY_WOW64_64KEY, &wide), 0);
    RegCloseKey(wide);
    IS(RegDeleteKeyExA(HKEY_LOCAL_MACHINE, both, KEY_WOW64_64KEY, 0), 0);

    // HKEY_CLASSES_ROOT shows the user's classes and the machine's as one, the user's first.
    HKEY user, machine;
    IS(RegCreateKeyA(HKEY_CURRENT_USER, "Software\\Classes\\MastBoth", &user), 0);
    IS(RegCreateKeyA(HKEY_LOCAL_MACHINE, "Software\\Classes\\MastBoth", &machine), 0);
    IS(RegSetValueExA(user, "name", 0, REG_SZ, (const BYTE *)"user", 5), 0);
    IS(RegSetValueExA(machine, "name", 0, REG_SZ, (const BYTE *)"machine", 8), 0);
    IS(RegSetValueExA(machine, "more", 0, REG_SZ, (const BYTE *)"below", 6), 0);
    for (const char *one : { "a", "both" }) { IS(RegCreateKeyA(user, one, &k), 0); RegCloseKey(k); }
    for (const char *one : { "both", "z" }) { IS(RegCreateKeyA(machine, one, &k), 0); RegCloseKey(k); }
    IS(RegOpenKeyA(HKEY_CLASSES_ROOT, "MastBoth", &k), 0);
    n = sizeof b; IS(RegQueryValueExA(k, "name", NULL, NULL, (BYTE *)b, &n), 0); CHECK(!strcmp(b, "user"));
    n = sizeof b; IS(RegQueryValueExA(k, "more", NULL, NULL, (BYTE *)b, &n), 0); CHECK(!strcmp(b, "below"));
    DWORD keys = 0, values = 0;
    IS(RegQueryInfoKeyA(k, NULL, NULL, NULL, &keys, NULL, NULL, &values, NULL, NULL, NULL, NULL), 0);
    IS(keys, 3);
    IS(values, 2);
    int seen = 0;
    for (DWORD i = 0; n = sizeof b, !RegEnumKeyExA(k, i, b, &n, NULL, NULL, NULL, NULL); i++) seen += !strcmp(b, "a") ? 1 : !strcmp(b, "both") ? 10 : !strcmp(b, "z") ? 100 : 1000;
    IS(seen, 111);
    HKEY under;
    IS(RegOpenKeyA(k, "z", &under), 0);
    RegCloseKey(under); RegCloseKey(k); RegCloseKey(user); RegCloseKey(machine);
    IS(RegDeleteTreeA(HKEY_CURRENT_USER, "Software\\Classes\\MastBoth"), 0);
    IS(RegDeleteTreeA(HKEY_LOCAL_MACHINE, "Software\\Classes\\MastBoth"), 0);

    {
    // When the container was made and the number it has, which are the same for both kinds of programs.
    DWORD date[2] = {}, size; ULONGLONG time = 0; char product[2][64] = {};
    const char *windows = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    for (int i = 0; i < 2; i++) {
        IS(RegOpenKeyExA(HKEY_LOCAL_MACHINE, windows, 0, KEY_READ | (i ? KEY_WOW64_32KEY : KEY_WOW64_64KEY), &k), 0);
        size = 4; IS(RegGetValueA(k, NULL, "InstallDate", RRF_RT_REG_DWORD, NULL, &date[i], &size), 0);
        size = 8; IS(RegGetValueA(k, NULL, "InstallTime", RRF_RT_REG_QWORD, NULL, &time, &size), 0);
        size = 64; IS(RegGetValueA(k, NULL, "ProductId", RRF_RT_REG_SZ, NULL, product[i], &size), 0);
        size = 64; IS(RegGetValueA(k, NULL, "RegisteredOwner", RRF_RT_REG_SZ, NULL, b, &size), 0); CHECK(b[0]);
        RegCloseKey(k);
    }
    // What else programs look for: the processors, the profiles, the adapters and the keyboard, as the functions beside them say.
    auto text = [](const char *key, const char *value, DWORD flags) -> std::string {
        char t[512] = ""; DWORD n = sizeof t;
        LONG e = RegGetValueA(HKEY_LOCAL_MACHINE, key, value, flags, NULL, t, &n);
        if (e) printf("  %s, %s: %ld\n", key, value, e);
        return e ? "" : t;
    };
    const char *variables = "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment";
    SYSTEM_INFO machine; GetNativeSystemInfo(&machine);
    IS(atoi(text(variables, "NUMBER_OF_PROCESSORS", RRF_RT_REG_SZ).c_str()), (int)machine.dwNumberOfProcessors);
    CHECK(text(variables, "PROCESSOR_ARCHITECTURE", RRF_RT_REG_SZ) == "AMD64");
    char kept[64] = ""; GetEnvironmentVariableA("PROCESSOR_ARCHITECTURE", kept, sizeof kept);
    CHECK(!strcmp(kept, sizeof(void *) == 4 ? "x86" : "AMD64"));
    kept[0] = 0; GetEnvironmentVariableA("PROCESSOR_IDENTIFIER", kept, sizeof kept);
    CHECK(text(variables, "PROCESSOR_IDENTIFIER", RRF_RT_REG_SZ) == kept);
    HANDLE token; TOKEN_USER *me = (TOKEN_USER *)malloc(256); char *sid = NULL; DWORD given = 0;
    CHECK(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) && GetTokenInformation(token, TokenUser, me, 256, &given) && ConvertSidToStringSidA(me->User.Sid, &sid));
    kept[0] = 0; GetEnvironmentVariableA("USERPROFILE", kept, sizeof kept);
    CHECK(text(("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList\\" + std::string(sid ? sid : "")).c_str(), "ProfileImagePath", RRF_RT_REG_SZ) == kept);
    LocalFree(sid); free(me); CloseHandle(token);
    DWORD separation = 0, n4 = 4;
    IS(RegGetValueA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\PriorityControl", "Win32PrioritySeparation", RRF_RT_REG_DWORD, NULL, &separation, &n4), 0); IS(separation, 2u);
    char layout[KL_NAMELENGTH]; CHECK(GetKeyboardLayoutNameA(layout));
    CHECK(!text(("SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts\\" + std::string(layout)).c_str(), "Layout Text", RRF_RT_REG_SZ).empty());
    ULONG room = 0; GetAdaptersInfo(NULL, &room);
    if (room) {
        std::vector<BYTE> list(room); auto *a = (IP_ADAPTER_INFO *)list.data();
        IS(GetAdaptersInfo(a, &room), 0u);
        for (int card = 1; a; a = a->Next, card++) {
            CHECK(text(("SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\" + std::string(a->AdapterName)).c_str(), "IPAddress", RRF_RT_REG_MULTI_SZ) == a->IpAddressList.IpAddress.String);
            CHECK(text(("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards\\" + std::to_string(card)).c_str(), "ServiceName", RRF_RT_REG_SZ) == a->AdapterName);
        }
    }
    // Every font of the list is a file with fonts in it. Arial is there by Windows' name for its file.
    int fonts = 0, bad = 0; bool arial = false;
    IS(RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, KEY_READ, &k), 0);
    for (;; fonts++) {
        WCHAR face[1024], file[MAX_PATH]; DWORD length = 1024, kind = 0; size = sizeof file;
        if (RegEnumValueW(k, fonts, face, &length, NULL, &kind, (BYTE *)file, &size)) break;
        std::wstring whole = std::wstring(L"C:\\Windows\\Fonts\\") + file;
        if (kind != REG_SZ || GetFileAttributesW(whole.c_str()) == INVALID_FILE_ATTRIBUTES) { if (bad++ < 5) printf("  no font: %ls, %ls\n", face, file); }
        if (!wcscmp(face, L"Arial (TrueType)")) { arial = !_wcsicmp(file, L"arial.ttf"); IS(AddFontResourceExW(whole.c_str(), FR_PRIVATE, NULL), 1); RemoveFontResourceExW(whole.c_str(), FR_PRIVATE, NULL); }
    }
    RegCloseKey(k);
    CHECK(fonts > 20 && !bad && arial);
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    DWORD now = (DWORD)(((ULONGLONG)ft.dwHighDateTime << 32 | ft.dwLowDateTime) / 10000000 - 11644473600);
    CHECK(date[0] == date[1] && date[0] <= now && date[0] > now - 86400 && time / 10000000 - 11644473600 == date[0]);
    CHECK(!strncmp(product[0], "Mast-", 5) && strlen(product[0]) == 13 && !strcmp(product[0], product[1]));
    }
}

// The graphics kernel's adapter, by each of the ways there are to it.
static void adapters() {
    struct Info { UINT handle; LUID luid; ULONG sources; BOOL precise; } one = {};
    struct Two { ULONG count; Info *list; } two = { 1, &one };
    struct Three { ULONG64 filter; ULONG count; Info *list; } three = { 3, 0, NULL };
    struct { ULONG count; Info list[16]; ULONG guard; } all;
    struct { struct { const WCHAR *name; UINT handle; LUID luid; } a; ULONG guard; } named;
    HMODULE gdi = GetModuleHandleA("gdi32.dll");
    typedef LONG (WINAPI *Ask)(void *);
    auto ask = [&](const char *name) { Ask f = (Ask)(void *)GetProcAddress(gdi, name); if (!f) { printf("  no %s\n", name); failures++; } return f; };
    Ask first = ask("D3DKMTEnumAdapters"), second = ask("D3DKMTEnumAdapters2"), third = ask("D3DKMTEnumAdapters3"), by_name = ask("D3DKMTOpenAdapterFromDeviceName"),
        close = ask("D3DKMTCloseAdapter"), owned = ask("D3DKMTCheckVidPnExclusiveOwnership"), planes = ask("D3DKMTGetMultiPlaneOverlayCaps");
    if (!first || !second || !third || !by_name || !close || !owned || !planes) return;
    IS(second(&two), 0); IS(two.count, 1); CHECK(one.handle && one.sources >= 1);
    IS(third(&three), 0); IS(three.count, 1);
    Info again = {}; three.list = &again; three.count = 0;
    IS(third(&three), (LONG)0xC0000023);
    three.count = 4; IS(third(&three), 0); IS(three.count, 1); CHECK(!memcmp(&again, &one, sizeof one));
    memset(&all, 0xEE, sizeof all);
    IS(first(&all), 0); IS(all.count, 1); CHECK(!memcmp(&all.list[0], &one, sizeof one)); IS(all.guard, 0xEEEEEEEE);
    IS(first(NULL), (LONG)0xC000000D); IS(third(NULL), (LONG)0xC000000D); IS(by_name(NULL), (LONG)0xC000000D);
    // The names of the adapter's two interfaces lead to it, and no other name does.
    FROM("cfgmgr32.dll", DWORD, CM_Get_Device_Interface_ListW, (const GUID *, const WCHAR *, WCHAR *, ULONG, ULONG)) {
        const GUID classes[] = { { 0x5B45201D, 0xF2F2, 0x4F3B, { 0x85, 0xBB, 0x30, 0xFF, 0x1F, 0x95, 0x35, 0x99 } }, { 0x1CA05180, 0xA699, 0x450A, { 0x9A, 0x0C, 0xDE, 0x4F, 0xBE, 0x3D, 0xDD, 0x89 } } };
        for (auto &c : classes) {
            WCHAR path[400] = L"";
            IS(pCM_Get_Device_Interface_ListW(&c, NULL, path, 400, 0), 0); CHECK(path[0]);
            memset(&named, 0xEE, sizeof named);
            named.a.name = path;
            IS(by_name(&named), 0); IS(named.a.handle, one.handle); CHECK(!memcmp(&named.a.luid, &one.luid, sizeof(LUID))); IS(named.guard, 0xEEEEEEEE);
            IS(close(&named.a.handle), 0);
        }
    }
    named.a.name = L"\\\\?\\PCI#VEN_0000&DEV_0000#1#{5b45201d-f2f2-4f3b-85bb-30ff1f953599}"; IS(by_name(&named), (LONG)0xC000000D);
    named.a.name = L""; IS(by_name(&named), (LONG)0xC000000D);
    named.a.name = NULL; IS(by_name(&named), (LONG)0xC000000D);
    // Nobody has a display alone, and there is one plane.
    UINT of[8] = { one.handle, 0 };
    IS(owned(of), 0); of[1] = 77; IS(owned(of), (LONG)0xC000000D); of[1] = 0;
    IS(planes(of), 0); IS(of[2], 1); IS(of[3], 1); IS(of[4], 0); IS(of[5], 0); CHECK(((float *)of)[6] == 1 && ((float *)of)[7] == 1);
    of[0] = 1; IS(planes(of), (LONG)0xC000000D);
    FROM("gdi32.dll", BOOLEAN, D3DKMTCheckExclusiveOwnership, (void)) IS(pD3DKMTCheckExclusiveOwnership(), FALSE);
    int level = 9;
    FROM("gdi32.dll", LONG, D3DKMTGetProcessSchedulingPriorityClass, (HANDLE, int *)) {
        HANDLE own = GetCurrentProcess();
        IS(pD3DKMTGetProcessSchedulingPriorityClass(own, &level), 0); IS(level, 2);
        FROM("gdi32.dll", LONG, D3DKMTSetProcessSchedulingPriorityClass, (HANDLE, int)) { IS(pD3DKMTSetProcessSchedulingPriorityClass(own, 4), 0); IS(pD3DKMTSetProcessSchedulingPriorityClass(own, 6), (LONG)0xC000000D); }
        IS(pD3DKMTGetProcessSchedulingPriorityClass(own, &level), 0); IS(level, 4);
    }
    // The memory is what the registry says.
    ULONG64 sizes[3] = {}, known = 0; DWORD n = sizeof known;
    struct { UINT handle, type; void *data; UINT size; } q = { one.handle, 3, sizes, sizeof sizes };
    Ask query = ask("D3DKMTQueryAdapterInfo");
    IS(query(&q), 0);
    IS(RegGetValueA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", "HardwareInformation.qwMemorySize", RRF_RT_ANY, NULL, &known, &n), 0);
    CHECK(sizes[0] == known && sizes[2] > 0);
    UINT count = 9; q.type = 30; q.data = &count; q.size = 4; IS(query(&q), 0); IS(count, 1);
}

static void images() {
    std::string copy = "sum.exe";
    CHECK(CopyFileA(self.c_str(), copy.c_str(), FALSE));
    HMODULE m = GetModuleHandleA(NULL);
    PIMAGE_NT_HEADERS nt = ImageNtHeader(m);
    CHECK(nt && nt->Signature == IMAGE_NT_SIGNATURE);
    if (nt) {
        PIMAGE_SECTION_HEADER s = ImageRvaToSection(nt, m, nt->OptionalHeader.AddressOfEntryPoint);
        CHECK(s && !memcmp(s->Name, ".text", 5));
    }
    char t[256];
    CHECK(UnDecorateSymbolName("?f@@YAHH@Z", t, sizeof t, UNDNAME_NAME_ONLY));
    CHECK(!strcmp(t, "f"));
    FROM("dbghelp.dll", BOOL, SymMatchStringA, (PCSTR, PCSTR, BOOL)) {
        CHECK(pSymMatchStringA("program.cpp", "prog*.cpp", FALSE));
        CHECK(!pSymMatchStringA("program.cpp", "x*", FALSE));
    }
}

static void fresh(const char *path, const char *what) { HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD n; WriteFile(h, what, strlen(what), &n, NULL); CloseHandle(h); }
static std::string has(const char *path) {
    char t[64]; DWORD n = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? "nothing" : "folder";
    ReadFile(h, t, sizeof t, &n, NULL); CloseHandle(h);
    return std::string(t, n);
}
static int operation(UINT what, const char *from, const char *to, int flags, BOOL *aborted = NULL, LPVOID *names = NULL) {
    // Texts with a | between them, and two zeros at the end.
    auto list = [](const char *t) { std::string s(t); for (char &c : s) if (c == '|') c = 0; s += '\0'; return s; };
    std::string a = list(from), b = list(to ? to : "");
    SHFILEOPSTRUCTA op = { 0, what, a.c_str(), to ? b.c_str() : NULL, (FILEOP_FLAGS)(FOF_NO_UI | flags) };
    int r = SHFileOperationA(&op);
    if (aborted) *aborted = op.fAnyOperationsAborted;
    if (names) *names = op.hNameMappings;
    return r;
}
// SHFileOperation, with what its page says of names that are taken, folders that aren't there and places inside the source.
static void files() {
    SHCreateDirectoryExA(NULL, "C:\\ops\\x\\in", NULL);
    CreateDirectoryA("C:\\ops\\y", NULL);
    fresh("C:\\ops\\x\\f.txt", "new"); fresh("C:\\ops\\x\\g.txt", "g"); fresh("C:\\ops\\x\\in\\deep.txt", "deep"); fresh("C:\\ops\\y\\f.txt", "old");
    BOOL aborted = 5;
    struct { UINT n; SHNAMEMAPPINGW *all; } *names = NULL;
    IS(operation(FO_COPY, "C:\\ops\\x\\f.txt|C:\\ops\\x\\g.txt", "C:\\ops\\y", FOF_RENAMEONCOLLISION | FOF_WANTMAPPINGHANDLE, &aborted, (LPVOID *)&names), 0);
    CHECK(has("C:\\ops\\y\\f.txt") == "old" && has("C:\\ops\\y\\f (2).txt") == "new" && has("C:\\ops\\y\\g.txt") == "g" && !aborted);
    CHECK(names && names->n == 1 && !wcscmp(names->all->pszOldPath, L"C:\\ops\\y\\f.txt") && !wcscmp(names->all->pszNewPath, L"C:\\ops\\y\\f (2).txt") && names->all->cchOldPath == 14 && names->all->cchNewPath == 18);
    SHFreeNameMappings(names);
    IS(operation(FO_MOVE, "C:\\ops\\y\\g.txt", "C:\\ops\\y\\f.txt", FOF_RENAMEONCOLLISION | FOF_WANTMAPPINGHANDLE, NULL, (LPVOID *)&names), 0);
    CHECK(has("C:\\ops\\y\\f.txt") == "old" && has("C:\\ops\\y\\f (3).txt") == "g" && has("C:\\ops\\y\\g.txt") == "nothing");
    SHFreeNameMappings(names);
    IS(operation(FO_COPY, "C:\\ops\\y\\f.txt", "C:\\ops\\y", FOF_RENAMEONCOLLISION | FOF_WANTMAPPINGHANDLE, NULL, (LPVOID *)&names), 0);
    CHECK(has("C:\\ops\\y\\f (4).txt") == "old");
    SHFreeNameMappings(names);
    // The same file, one under the source, and several to one name: nothing is lost and nothing is made.
    IS(operation(FO_COPY, "C:\\ops\\y\\f.txt", "C:\\ops\\Y", 0, &aborted), 0x71);
    CHECK(aborted && has("C:\\ops\\y\\f.txt") == "old");
    IS(operation(FO_COPY, "C:\\ops\\x", "C:\\ops\\X\\new\\er", 0), 0x76);
    IS(operation(FO_MOVE, "C:\\ops\\x\\", "\\\\?\\C:\\ops\\x\\in", 0), 0x76);
    CHECK(has("C:\\ops\\x\\new") == "nothing" && has("C:\\ops\\x\\in\\x") == "nothing" && has("C:\\ops\\x\\f.txt") == "new");
    IS(operation(FO_COPY, "C:\\ops\\x\\*", "C:\\ops\\x\\in", 0), 0x76);
    CHECK(has("C:\\ops\\x\\in\\f.txt") == "new" && has("C:\\ops\\x\\in\\in") == "nothing");
    IS(operation(FO_COPY, "C:\\ops\\x\\f.txt|C:\\ops\\x\\g.txt", "C:\\ops\\one", FOF_MULTIDESTFILES), 0x72);
    IS(operation(FO_COPY, "C:\\ops\\x\\f.txt|C:\\ops\\x\\g.txt", "C:\\ops\\one", 0), 0);
    CHECK(has("C:\\ops\\one\\f.txt") == "new" && has("C:\\ops\\one\\g.txt") == "g");
    IS(operation(FO_COPY, "C:\\ops\\x\\f.txt|C:\\ops\\x\\g.txt", "C:\\ops\\p\\q\\1|C:\\ops\\r\\2", FOF_MULTIDESTFILES), 0);
    CHECK(has("C:\\ops\\p\\q\\1") == "new" && has("C:\\ops\\r\\2") == "g");
    // A folder onto one of its name: what both have is in it after.
    SHCreateDirectoryExA(NULL, "C:\\ops\\z\\x\\in", NULL);
    fresh("C:\\ops\\z\\x\\in\\own.txt", "own");
    IS(operation(FO_COPY, "C:\\ops\\x", "C:\\ops\\w", FOF_NORECURSION), 0);
    CHECK(has("C:\\ops\\w\\f.txt") == "new" && has("C:\\ops\\w\\in") == "nothing");
    IS(operation(FO_MOVE, "C:\\ops\\x", "C:\\ops\\z", 0), 0);
    CHECK(has("C:\\ops\\z\\x\\in\\own.txt") == "own" && has("C:\\ops\\z\\x\\in\\deep.txt") == "deep" && has("C:\\ops\\z\\x\\f.txt") == "new" && has("C:\\ops\\x") == "nothing");
    IS(operation(FO_COPY, "C:\\ops\\z", "C:\\ops\\y\\f.txt", 0), 0x7E);
    IS(operation(FO_RENAME, "C:\\ops\\y\\f.txt", "C:\\ops\\f.txt", 0), 0x73);
    IS(operation(FO_RENAME, "C:\\ops\\y\\f.txt", "C:\\ops\\y\\f (2).txt", 0), ERROR_ALREADY_EXISTS);
    IS(operation(FO_RENAME, "C:\\ops\\y\\f.txt", "C:\\ops\\y\\F.TXT", 0), 0);
    IS(operation(FO_DELETE, "C:\\ops\\z\\x", NULL, FOF_NORECURSION), 0);
    CHECK(has("C:\\ops\\z\\x\\f.txt") == "nothing" && has("C:\\ops\\z\\x\\in\\own.txt") == "own");
    IS(operation(FO_DELETE, "C:\\ops\\no.txt", NULL, 0), 2);
    IS(operation(FO_DELETE, "C:\\ops", NULL, 0), 0);
    CHECK(has("C:\\ops") == "nothing");
}
// What the Mac was asked to open since the last call, of which run.sh has the runtime write a list.
static std::string opened() {
    static size_t seen;
    char t[8192]; DWORD n = 0;
    HANDLE h = CreateFileA("opened.txt", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { if (!ReadFile(h, t, sizeof t, &n, NULL)) n = 0; CloseHandle(h); }
    std::string all(t, n), r = all.substr(seen < all.size() ? seen : all.size());
    seen = all.size();
    return r;
}
static bool ends(const std::string &s, const char *end) { size_t n = strlen(end); return s.size() >= n && !s.compare(s.size() - n, n, end); }
static void explorer(const char *line, const char *what, const char *end) {
    char c[600];
    snprintf(c, sizeof c, "%s", line);
    STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { fail(line, __LINE__, GetLastError()); return; }
    IS(WaitForSingleObject(pi.hProcess, 30000), WAIT_OBJECT_0);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    std::string s = opened();
    if (s.compare(0, strlen(what), what) || !ends(s, end) || s.find('\n') != s.size() - 1) { printf("  %s: %s", line, s.c_str()); failures++; }
}
static void explorers() {
    opened();
    CreateDirectoryA("C:\\shown here", NULL);
    fresh("C:\\shown here\\a, b.txt", "x");
    fresh("C:\\shown here\\two.txt", "x");
    // By its name, as programs start it, and by the path that is Windows' own.
    explorer("explorer /select,\"C:\\shown here\\a, b.txt\"", "reveal ", "/shown here/a, b.txt\n");
    explorer("C:\\Windows\\explorer.exe /select, C:\\shown here\\two.txt", "reveal ", "/shown here/two.txt\n");
    explorer("explorer.exe \"/select,C:\\shown here\\two.txt\"", "reveal ", "/shown here/two.txt\n");
    explorer("explorer.exe /n,/e,/select,C:\\shown here\\gone.txt", "file ", "/shown here\n");
    explorer("explorer.exe \"C:\\shown here\"", "file ", "/shown here\n");
    explorer("explorer.exe /e,/root,C:\\shown here", "file ", "/shown here\n");
    explorer("explorer.exe https://example.com/a,b", "url ", "https://example.com/a,b\n");
    explorer("explorer.exe shell:SavedGames", "file ", "/Saved Games\n");
    explorer("explorer.exe", "file ", "\n");
    // The same without a program.
    IS((INT_PTR)ShellExecuteA(NULL, NULL, "shell:Local AppData\\Temp", NULL, NULL, SW_SHOWNORMAL) > 32, 1);
    CHECK(ends(opened(), "/AppData/Local/Temp\n"));
    IS((INT_PTR)ShellExecuteA(NULL, "open", "ms-settings:sound", NULL, NULL, SW_SHOWNORMAL) > 32, 1);
    CHECK(opened() == "url x-apple.systempreferences:\n");
    IS((INT_PTR)ShellExecuteA(NULL, "open", "shell:No Such Folder", NULL, NULL, SW_SHOWNORMAL), SE_ERR_FNF);
    CHECK(opened().empty());
    // A folder and an item in it, whose list is from the folder on.
    LPITEMIDLIST folder = ILCreateFromPathA("C:\\shown here"), item = ILCreateFromPathA("C:\\shown here\\two.txt");
    CHECK(folder && item);
    if (folder && item) {
        LPCITEMIDLIST child = ILFindLastID(item);
        IS(SHOpenFolderAndSelectItems(folder, 1, &child, 0), S_OK);
        CHECK(ends(opened(), "/shown here/two.txt\n"));
        IS(SHOpenFolderAndSelectItems(item, 0, NULL, 0), S_OK);
        CHECK(ends(opened(), "/shown here/two.txt\n"));
    }
    ILFree(folder); ILFree(item);
}
static void known_folders() {
    // Each by its number, and by its id where it has one.
    struct { int csidl; const char *end; } old[] = { { 0x0C, "\\Documents" }, { 0x13, "\\Network Shortcuts" }, { 0x1B, "\\Printer Shortcuts" }, { 0x1D, "\\Startup" }, { 0x1E, "\\Startup" },
        { 0x1F, "\\Favorites" }, { 0x39, "\\0409" }, { 0x3A, "\\OEM Links" }, { 0x3B, "\\Burn" } };
    for (auto &o : old) { char t[MAX_PATH] = ""; IS(SHGetFolderPathA(NULL, o.csidl | CSIDL_FLAG_CREATE, NULL, 0, t), S_OK); if (!ends(t, o.end)) { printf("  %x: %s\n", o.csidl, t); failures++; } }
    struct { const GUID *id; const wchar_t *end; } list[] = { { &FOLDERID_QuickLaunch, L"\\Quick Launch" }, { &FOLDERID_UserPinned, L"\\User Pinned" }, { &FOLDERID_Libraries, L"\\Libraries" },
        { &FOLDERID_SavedSearches, L"\\Searches" }, { &FOLDERID_CDBurning, L"\\Burn" }, { &FOLDERID_Playlists, L"\\Playlists" } };
    for (auto &f : list) {
        PWSTR p = NULL;
        IS(SHGetKnownFolderPath(*f.id, KF_FLAG_CREATE, NULL, &p), S_OK);
        CHECK(p && wcslen(p) > wcslen(f.end) && !wcscmp(p + wcslen(p) - wcslen(f.end), f.end) && GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES);
        CoTaskMemFree(p);
    }
    PIDLIST_ABSOLUTE l = NULL;
    char t[MAX_PATH] = "";
    IS(SHParseDisplayName(L"shell:Personal", NULL, &l, 0, NULL), S_OK);
    CHECK(l && SHGetPathFromIDListA(l, t) && ends(t, "\\Documents"));
    CoTaskMemFree(l);
}
static void shell() {
    files();
    explorers();
    known_folders();
    SHSTOCKICONINFO i = { sizeof i };
    IS(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON, &i), S_OK);
    CHECK(i.hIcon && DestroyIcon(i.hIcon));
    IS(SetCurrentProcessExplicitAppUserModelID(L"Mast.Test"), S_OK);
    PWSTR id = NULL;
    IS(GetCurrentProcessExplicitAppUserModelID(&id), S_OK);
    CHECK(id && !wcscmp(id, L"Mast.Test"));
    CoTaskMemFree(id);
    PIDLIST_ABSOLUTE l = NULL;
    IS(SHGetKnownFolderIDList(FOLDERID_Documents, 0, NULL, &l), S_OK);
    char t[MAX_PATH];
    CHECK(l && SHGetPathFromIDListA(l, t));
    CoTaskMemFree(l);
    APPBARDATA bar = { sizeof bar };
    IS(SHAppBarMessage(ABM_GETTASKBARPOS, &bar), 0);
}

static VOID CALLBACK nothing(DWORD, DWORD, LPWSAOVERLAPPED, DWORD) {}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static bool message(HWND h, UINT want, MSG *m) {
    for (int i = 0; i < 200; i++) { while (PeekMessageA(m, h, 0, 0, PM_REMOVE)) { if (m->message == want) return true; DispatchMessageA(m); } Sleep(20); }
    return false;
}
static HWND window(const char *name, WNDPROC p, DWORD style) {
    WNDCLASSA c = {};
    c.lpfnWndProc = p; c.lpszClassName = name; c.hInstance = GetModuleHandleA(NULL);
    RegisterClassA(&c);
    return CreateWindowA(name, name, style, 50, 50, 640, 480, NULL, NULL, c.hInstance, NULL);
}
static void network() {
    (void)nothing;
    WSADATA d;
    IS(WSAStartup(0x202, &d), 0);
    DWORD size = 0; int e = 0;
    FROM("ws2_32.dll", int, WSCEnumProtocols, (LPINT, LPWSAPROTOCOL_INFOW, LPDWORD, LPINT)) {
        IS(pWSCEnumProtocols(NULL, NULL, &size, &e), SOCKET_ERROR);
        IS(e, WSAENOBUFS);
    }
    std::vector<BYTE> b(size);
    int n = WSAEnumProtocolsW(NULL, (LPWSAPROTOCOL_INFOW)b.data(), &size);
    CHECK(n >= 4);
    ADDRINFOEXW *a = NULL;
    IS(GetAddrInfoExW(L"127.0.0.1", L"80", NS_ALL, NULL, NULL, &a, NULL, NULL, NULL, NULL), 0);
    CHECK(a && a->ai_family == AF_INET && ((sockaddr_in *)a->ai_addr)->sin_port == htons(80));
    if (a) FreeAddrInfoExW(a);
    HANDLE q;
    WSAQUERYSETW s = { sizeof s };
    s.dwNameSpace = NS_ALL;
    IS(WSALookupServiceBeginW(&s, LUP_RETURN_ALL, &q), SOCKET_ERROR);
    IS(WSAGetLastError(), WSASERVICE_NOT_FOUND);
    // A connection to this program itself, told of by messages.
    HWND h = window("MastNet", proc, WS_OVERLAPPED);
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0), c = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in at = { AF_INET };
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = sizeof at;
    IS(bind(l, (sockaddr *)&at, sizeof at), 0);
    IS(getsockname(l, (sockaddr *)&at, &len), 0);
    IS(listen(l, 1), 0);
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    IS(WSAAsyncSelect(l, h, WM_USER + 1, FD_ACCEPT), 0);
    IS(connect(c, (sockaddr *)&at, sizeof at), 0);
    MSG m;
    CHECK(message(h, WM_USER + 1, &m));
    IS(WSAGETSELECTEVENT(m.lParam), FD_ACCEPT);
    IS(m.wParam, l);
    SOCKET r = accept(l, NULL, NULL);
    CHECK(r != INVALID_SOCKET);
    IS(WSAAsyncSelect(r, h, WM_USER + 2, FD_READ | FD_CLOSE), 0);
    WSABUF buf = { 5, (char *)"hello" };
    WSAMSG w = {};
    w.lpBuffers = &buf; w.dwBufferCount = 1;
    DWORD sent = 0;
    IS(WSASendMsg(c, &w, 0, &sent, NULL, NULL), 0);
    IS(sent, 5);
    CHECK(message(h, WM_USER + 2, &m));
    IS(WSAGETSELECTEVENT(m.lParam), FD_READ);
    char t[16];
    IS(recv(r, t, sizeof t, 0), 5);
    IS(WSASendDisconnect(c, NULL), 0);
    CHECK(message(h, WM_USER + 2, &m));
    IS(WSAGETSELECTEVENT(m.lParam), FD_CLOSE);
    closesocket(r); closesocket(c); closesocket(l);
    char host[MAXGETHOSTSTRUCT];
    CHECK(WSAAsyncGetHostByName(h, WM_USER + 3, "127.0.0.1", host, sizeof host) != 0);
    CHECK(message(h, WM_USER + 3, &m));
    IS(WSAGETASYNCERROR(m.lParam), 0);
    CHECK(((hostent *)host)->h_length == 4 && *(DWORD *)((hostent *)host)->h_addr_list[0] == htonl(INADDR_LOOPBACK));
    // The others of that kind, and what all of them say of a buffer that is too small.
    DWORD here = htonl(INADDR_LOOPBACK);
    CHECK(WSAAsyncGetHostByAddr(h, WM_USER + 3, (char *)&here, 4, AF_INET, host, sizeof host) != 0);
    CHECK(message(h, WM_USER + 3, &m));
    IS(WSAGETASYNCERROR(m.lParam), 0);
    CHECK(!strcmp(((hostent *)host)->h_name, "localhost") && *(DWORD *)((hostent *)host)->h_addr_list[0] == here && !((hostent *)host)->h_addr_list[1]);
    auto *service = (servent *)host;
    CHECK(WSAAsyncGetServByName(h, WM_USER + 3, "http", "tcp", host, sizeof host) != 0);
    CHECK(message(h, WM_USER + 3, &m));
    IS(WSAGETASYNCERROR(m.lParam), 0);
    CHECK(!strcmp(service->s_name, "http") && !strcmp(service->s_proto, "tcp") && service->s_port == htons(80) && service->s_aliases && (char *)service->s_aliases >= host && (char *)service->s_aliases < host + sizeof host);
    IS(WSAGETASYNCBUFLEN(m.lParam) > sizeof(servent), 1);
    int all = WSAGETASYNCBUFLEN(m.lParam);
    for (int size : { all, all - 1 }) {
        CHECK(WSAAsyncGetServByPort(h, WM_USER + 3, htons(80), "tcp", host, size) != 0);
        CHECK(message(h, WM_USER + 3, &m));
        IS(WSAGETASYNCERROR(m.lParam), size == all ? 0 : WSAENOBUFS);
        IS(WSAGETASYNCBUFLEN(m.lParam), all);
    }
    CHECK(WSAAsyncGetServByName(h, WM_USER + 3, "no such service", NULL, host, sizeof host) != 0);
    CHECK(message(h, WM_USER + 3, &m));
    IS(WSAGETASYNCERROR(m.lParam), WSANO_DATA);
    auto *protocol = (protoent *)host;
    CHECK(WSAAsyncGetProtoByName(h, WM_USER + 3, "udp", host, sizeof host) != 0);
    CHECK(message(h, WM_USER + 3, &m));
    CHECK(!WSAGETASYNCERROR(m.lParam) && !strcmp(protocol->p_name, "udp") && protocol->p_proto == 17 && !strcmp(protocol->p_aliases[0], "UDP"));
    CHECK(WSAAsyncGetProtoByNumber(h, WM_USER + 3, 6, host, sizeof host) != 0);
    CHECK(message(h, WM_USER + 3, &m));
    CHECK(!WSAGETASYNCERROR(m.lParam) && !strcmp(protocol->p_name, "tcp") && protocol->p_proto == 6);
    IS(WSAAsyncGetProtoByNumber((HWND)0x1234, WM_USER + 3, 6, host, sizeof host) == 0, 1);
    // The functions of names in ANSI.
    ADDRINFOEXA hints = {}, *found = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_CANONNAME;
    IS(GetAddrInfoExA("localhost", "80", NS_DNS, NULL, &hints, &found, NULL, NULL, NULL, NULL), 0);
    CHECK(found && !found->ai_next && ((sockaddr_in *)found->ai_addr)->sin_port == htons(80) && ((sockaddr_in *)found->ai_addr)->sin_addr.s_addr == here && found->ai_canonname && !strcmp(found->ai_canonname, "localhost"));
    FreeAddrInfoEx(found);
    HANDLE unwanted;
    IS(GetAddrInfoExA("127.0.0.1", "80", NS_DNS, NULL, &hints, &found, NULL, NULL, NULL, &unwanted), WSAEINVAL);
    WSANAMESPACE_INFOA spaces[4];
    DWORD room = sizeof spaces;
    IS(WSAEnumNameSpaceProvidersA(&room, spaces), 1);
    CHECK(spaces[0].dwNameSpace == NS_DNS && spaces[0].fActive && !strcmp(spaces[0].lpszIdentifier, "DNS"));
    HANDLE i = IcmpCreateFile();
    CHECK(i != INVALID_HANDLE_VALUE);
    BYTE reply[sizeof(ICMP_ECHO_REPLY) + 64];
    IS(IcmpSendEcho(i, htonl(INADDR_LOOPBACK), (LPVOID)"ping", 4, NULL, reply, sizeof reply, 2000), 1);
    ICMP_ECHO_REPLY *er = (ICMP_ECHO_REPLY *)reply;
    CHECK(er->Status == IP_SUCCESS && er->Address == htonl(INADDR_LOOPBACK) && er->DataSize == 4 && !memcmp(er->Data, "ping", 4));
    CHECK(IcmpCloseHandle(i));
    ULONG need = 0;
    DWORD g = GetInterfaceInfo(NULL, &need);
    CHECK(g == ERROR_INSUFFICIENT_BUFFER || g == ERROR_NO_DATA);
    MIB_IFROW row = {};
    row.dwIndex = 1;
    IS(GetIfEntry(&row), 0);
    IS(row.dwType, IF_TYPE_SOFTWARE_LOOPBACK);
    WSACleanup();
}

static LRESULT CALLBACK frame(HWND h, UINT m, WPARAM w, LPARAM l) { return DefFrameProcA(h, (HWND)GetWindowLongPtrA(h, GWLP_USERDATA), m, w, l); }
static int activations;
static LRESULT CALLBACK child(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_MDIACTIVATE && (HWND)l == h) activations++; return DefMDIChildProcA(h, m, w, l); }
static void windows() {
    CHECK(OpenInputDesktop(0, FALSE, GENERIC_READ) != NULL);
    CHECK(SetThreadDesktop(GetThreadDesktop(GetCurrentThreadId())));
    CHECK(SetProcessWindowStation(GetProcessWindowStation()));
    HWND f = window("MastFrame", frame, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN);
    CHECK(f != NULL);
    HMENU bar = CreateMenu(), list = CreatePopupMenu();
    AppendMenuA(bar, MF_POPUP, (UINT_PTR)list, "&Window");
    AppendMenuA(list, MF_STRING, 10, "&Tile");
    SetMenu(f, bar);
    CLIENTCREATESTRUCT cc = { list, 100 };
    HWND client = CreateWindowA("MDICLIENT", NULL, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 400, 300, f, NULL, NULL, &cc);
    CHECK(client != NULL);
    SetWindowLongPtrA(f, GWLP_USERDATA, (LONG_PTR)client);
    WNDCLASSA c = {};
    c.lpfnWndProc = child; c.lpszClassName = "MastChild"; c.hInstance = GetModuleHandleA(NULL);
    RegisterClassA(&c);
    MDICREATESTRUCTA mc = { "MastChild", "One", c.hInstance, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 0, 0 };
    HWND one = (HWND)SendMessageA(client, WM_MDICREATE, 0, (LPARAM)&mc);
    mc.szTitle = "Two";
    HWND two = (HWND)SendMessageA(client, WM_MDICREATE, 0, (LPARAM)&mc);
    CHECK(one && two);
    IS(GetDlgCtrlID(one), 100); IS(GetDlgCtrlID(two), 101);
    char t[64];
    GetWindowTextA(two, t, sizeof t);
    CHECK(!strcmp(t, "Two"));
    IS(SendMessageA(client, WM_MDIGETACTIVE, 0, 0), two);
    IS(GetMenuItemCount(list), 4);
    GetMenuStringA(list, 101, t, sizeof t, MF_BYCOMMAND);
    CHECK(!strcmp(t, "&2 Two"));
    CHECK(GetMenuState(list, 101, MF_BYCOMMAND) & MF_CHECKED);
    SendMessageA(f, WM_COMMAND, 100, 0);
    IS(SendMessageA(client, WM_MDIGETACTIVE, 0, 0), one);
    CHECK(activations >= 3);
    SendMessageA(client, WM_MDINEXT, 0, 0);
    IS(SendMessageA(client, WM_MDIGETACTIVE, 0, 0), two);
    SendMessageA(client, WM_MDIMAXIMIZE, (WPARAM)two, 0);
    BOOL zoomed = FALSE;
    SendMessageA(client, WM_MDIGETACTIVE, 0, (LPARAM)&zoomed);
    CHECK(zoomed && IsZoomed(two));
    SendMessageA(client, WM_MDIRESTORE, (WPARAM)two, 0);
    CHECK(!IsZoomed(two));
    SendMessageA(two, WM_CLOSE, 0, 0);
    CHECK(!IsWindow(two));
    IS(SendMessageA(client, WM_MDIGETACTIVE, 0, 0), one);
    CHECK(RegisterHotKey(f, 5, MOD_CONTROL | MOD_ALT, 'M'));
    FAILS(RegisterHotKey(NULL, 6, MOD_CONTROL | MOD_ALT, 'M'), ERROR_HOTKEY_ALREADY_REGISTERED);
    CHECK(UnregisterHotKey(f, 5));
    FAILS(UnregisterHotKey(f, 5), ERROR_HOTKEY_NOT_REGISTERED);
    DestroyWindow(f);
    CHECK(!IsWindow(one));
}

static int records, comments;
static int CALLBACK each(HDC dc, HANDLETABLE *t, const ENHMETARECORD *r, int n, LPARAM p) {
    records++;
    if (r->iType == EMR_GDICOMMENT) comments++;
    return dc ? PlayEnhMetaFileRecord(dc, t, r, n) : (int)p;
}
static void put32(std::vector<BYTE> &b, std::initializer_list<int> l) { for (int v : l) { b.insert(b.end(), (BYTE *)&v, (BYTE *)&v + 4); } }
static void drawing() {
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bm = CreateBitmap(100, 100, 1, 32, NULL);
    SelectObject(dc, bm);
    PatBlt(dc, 0, 0, 100, 100, WHITENESS);
    // A metafile made by hand: a red rectangle over the left half of a device of 200 by 200 pixels, 100 mm each way.
    std::vector<BYTE> b;
    put32(b, { EMR_HEADER, 108, 0, 0, 199, 199, 0, 0, 10000, 10000, ENHMETA_SIGNATURE, 0x10000, 0, 6, 2, 0, 0, 0, 200, 200, 100, 100, 0, 0, 0, 100000, 100000 });
    put32(b, { EMR_CREATEBRUSHINDIRECT, 24, 1, BS_SOLID, RGB(255, 0, 0), 0 });
    put32(b, { EMR_SELECTOBJECT, 12, 1 });
    put32(b, { EMR_SELECTOBJECT, 12, (int)(ENHMETA_STOCK_OBJECT | NULL_PEN) });
    put32(b, { EMR_RECTANGLE, 24, 0, 0, 101, 201 });
    put32(b, { EMR_EOF, 20, 0, 16, 20 });
    *(DWORD *)&b[48] = b.size();
    HENHMETAFILE m = SetEnhMetaFileBits(b.size(), b.data());
    CHECK(m != NULL);
    IS(GetEnhMetaFileBits(m, 0, NULL), b.size());
    RECT r = { 0, 0, 100, 100 };
    CHECK(PlayEnhMetaFile(dc, m, &r));
    IS(GetPixel(dc, 10, 50), RGB(255, 0, 0));
    IS(GetPixel(dc, 45, 95), RGB(255, 0, 0));
    IS(GetPixel(dc, 60, 50), RGB(255, 255, 255));
    PatBlt(dc, 0, 0, 100, 100, WHITENESS);
    CHECK(EnumEnhMetaFile(dc, m, each, NULL, &r));
    IS(records, 6);
    IS(GetPixel(dc, 10, 50), RGB(255, 0, 0));
    DeleteEnhMetaFile(m);
    HDC rec = CreateEnhMetaFileA(NULL, "test.emf", NULL, "Mast\0picture\0");
    CHECK(rec != NULL);
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    RECT q = { 20, 20, 60, 40 };
    FillRect(rec, &q, blue);
    CHECK(GdiComment(rec, 5, (const BYTE *)"abcde"));
    m = CloseEnhMetaFile(rec);
    CHECK(m != NULL);
    ENHMETAHEADER h = {};
    CHECK(GetEnhMetaFileHeader(m, sizeof h, &h) != 0);
    IS(h.dSignature, ENHMETA_SIGNATURE);
    IS(h.rclBounds.left, 20); IS(h.rclBounds.right, 59);
    records = 0;
    CHECK(EnumEnhMetaFile(NULL, m, each, (LPVOID)1, NULL));
    IS(comments, 1);
    PatBlt(dc, 0, 0, 100, 100, WHITENESS);
    CHECK(PlayEnhMetaFile(dc, m, &r));
    IS(GetPixel(dc, 50, 50), RGB(0, 0, 255));
    DeleteEnhMetaFile(m);
    m = GetEnhMetaFileA("test.emf");
    CHECK(m != NULL);
    DeleteEnhMetaFile(m);
    // A box, filled from inside up to its edge.
    PatBlt(dc, 0, 0, 100, 100, WHITENESS);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, 10, 10, 50, 50);
    SelectObject(dc, blue);
    CHECK(ExtFloodFill(dc, 30, 30, RGB(0, 0, 0), FLOODFILLBORDER));
    IS(GetPixel(dc, 11, 11), RGB(0, 0, 255)); IS(GetPixel(dc, 48, 48), RGB(0, 0, 255));
    IS(GetPixel(dc, 10, 10), RGB(0, 0, 0)); IS(GetPixel(dc, 60, 60), RGB(255, 255, 255));
    CHECK(ExtFloodFill(dc, 60, 60, RGB(255, 255, 255), FLOODFILLSURFACE));
    IS(GetPixel(dc, 99, 0), RGB(0, 0, 255));
    CHECK(!ExtFloodFill(dc, 10, 10, RGB(0, 0, 0), FLOODFILLBORDER));
    IS(GetPixel(dc, 10, 30), RGB(0, 0, 0));
    // From black to red, and a triangle that is blue at one corner; what is beside it stays.
    PatBlt(dc, 0, 0, 100, 100, WHITENESS);
    TRIVERTEX v[5] = { { 0, 0, 0, 0, 0, 0 }, { 64, 10, 0xFF00, 0, 0, 0 }, { 0, 20, 0, 0, 0xFF00, 0 }, { 60, 20, 0, 0, 0xFF00, 0 }, { 0, 80, 0, 0, 0xFF00, 0 } };
    GRADIENT_RECT box = { 0, 1 };
    CHECK(GdiGradientFill(dc, v, 5, &box, 1, GRADIENT_FILL_RECT_H));
    CHECK(GetRValue(GetPixel(dc, 1, 5)) < 12 && GetRValue(GetPixel(dc, 62, 5)) > 240);
    int half = GetRValue(GetPixel(dc, 32, 5));
    CHECK(half > 118 && half < 138);
    IS(GetPixel(dc, 64, 5), RGB(255, 255, 255)); IS(GetPixel(dc, 5, 10), RGB(255, 255, 255));
    CHECK(GdiGradientFill(dc, v, 5, &box, 1, GRADIENT_FILL_RECT_V));
    CHECK(GetRValue(GetPixel(dc, 30, 0)) < GetRValue(GetPixel(dc, 30, 9)));
    GRADIENT_TRIANGLE three = { 2, 3, 4 };
    CHECK(GdiGradientFill(dc, v, 5, &three, 1, GRADIENT_FILL_TRIANGLE));
    IS(GetPixel(dc, 10, 30), RGB(0, 0, 255)); IS(GetPixel(dc, 55, 75), RGB(255, 255, 255));
    box.LowerRight = 5;
    CHECK(!GdiGradientFill(dc, v, 5, &box, 1, GRADIENT_FILL_RECT_H));
}

static void glyphs() {
    HDC dc = CreateCompatibleDC(NULL);
    HFONT f = CreateFontA(-64, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    SelectObject(dc, f);
    MAT2 one = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
    GLYPHMETRICS g = {};
    DWORD n = GetGlyphOutlineA(dc, 'H', GGO_GRAY8_BITMAP, &g, 0, NULL, &one);
    CHECK(n != GDI_ERROR && n != 0);
    if (n == GDI_ERROR || !n) return;
    // The capital H of a 64 pixel Arial is 46 pixels tall.
    CHECK(g.gmBlackBoxY >= 44 && g.gmBlackBoxY <= 48 && g.gmptGlyphOrigin.y == (LONG)g.gmBlackBoxY);
    IS(n, ((g.gmBlackBoxX + 3) & ~3) * g.gmBlackBoxY);
    std::vector<BYTE> b(n);
    IS(GetGlyphOutlineA(dc, 'H', GGO_GRAY8_BITMAP, &g, n, b.data(), &one), n);
    UINT row = (g.gmBlackBoxX + 3) & ~3, mid = g.gmBlackBoxX / 2;
    // Both stems and the bar are solid, and there is nothing between the stems above the bar.
    IS(b[row * 10 + 3], 64); IS(b[row * 10 + g.gmBlackBoxX - 4], 64); IS(b[row * 10 + mid], 0);
    bool bar = false;
    for (UINT y = 0; y < g.gmBlackBoxY; y++) bar |= b[row * y + mid] == 64;
    CHECK(bar);
    n = GetGlyphOutlineA(dc, 'O', GGO_NATIVE, &g, 0, NULL, &one);
    CHECK(n != GDI_ERROR && n > sizeof(TTPOLYGONHEADER));
    b.assign(n, 0);
    IS(GetGlyphOutlineA(dc, 'O', GGO_NATIVE, &g, n, b.data(), &one), n);
    int contours = 0, curves = 0;
    DWORD at = 0;
    while (at < n) {
        TTPOLYGONHEADER *h = (TTPOLYGONHEADER *)&b[at];
        IS(h->dwType, TT_POLYGON_TYPE);
        if (h->cb < sizeof *h || at + h->cb > n) { fail("a contour's size", __LINE__, h->cb); break; }
        for (DWORD k = sizeof *h; k < h->cb;) { TTPOLYCURVE *c = (TTPOLYCURVE *)&b[at + k]; if (c->wType == TT_PRIM_QSPLINE) curves++; k += 4 + 8 * c->cpfx; }
        at += h->cb;
        contours++;
    }
    IS(contours, 2);
    CHECK(curves >= 8);
    IS(GetGlyphOutlineA(dc, ' ', GGO_NATIVE, &g, 0, NULL, &one), 0);
    CHECK(g.gmCellIncX > 10);
}

static BYTE *word(BYTE *p, int v) { p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8); return p + 2; }
static void put16(std::vector<BYTE> &b, std::initializer_list<int> l) { BYTE w[2]; for (int v : l) { word(w, v); b.insert(b.end(), w, w + 2); } }
static int kinds;
static int CALLBACK each_old(HDC dc, HANDLETABLE *t, METARECORD *r, int n, LPARAM p) {
    kinds++;
    return dc ? PlayMetaFileRecord(dc, t, r, n) : (int)p;
}
static void old_metafiles() {
    HDC dc = CreateCompatibleDC(NULL);
    SelectObject(dc, CreateBitmap(100, 100, 1, 32, NULL));
    // A window of 1000 by 1000, a red brush, no pen, and a rectangle over the left half; then a green triangle at the right.
    std::vector<BYTE> b;
    put16(b, { 1, 9, 0x300, 0, 0, 3, 11, 0, 0 });
    put16(b, { 4, 0, META_SETMAPMODE, MM_ANISOTROPIC });
    put16(b, { 5, 0, META_SETWINDOWORG, 0, 0 });
    put16(b, { 5, 0, META_SETWINDOWEXT, 1000, 1000 });
    put16(b, { 7, 0, META_CREATEBRUSHINDIRECT, BS_SOLID, 0x00FF, 0, 0 });
    put16(b, { 8, 0, META_CREATEPENINDIRECT, PS_NULL, 0, 0, 0, 0 });
    put16(b, { 4, 0, META_SELECTOBJECT, 0 });
    put16(b, { 4, 0, META_SELECTOBJECT, 1 });
    put16(b, { 7, 0, META_RECTANGLE, 1010, 510, 0, 0 });
    put16(b, { 7, 0, META_CREATEBRUSHINDIRECT, BS_SOLID, 0xFF00, 0, 0 });
    put16(b, { 4, 0, META_SELECTOBJECT, 2 });
    put16(b, { 10, 0, META_POLYGON, 3, 600, 0, 1000, 0, 1000, 400 });
    put16(b, { 3, 0, 0 });
    *(DWORD *)&b[6] = b.size() / 2;
    HMETAFILE m = SetMetaFileBitsEx(b.size(), b.data());
    CHECK(m != NULL);
    IS(GetMetaFileBitsEx(m, 0, NULL), b.size());
    std::vector<BYTE> c(b.size());
    IS(GetMetaFileBitsEx(m, c.size(), c.data()), b.size());
    CHECK(b == c);
    auto check = [&](int line) {
        COLORREF l = GetPixel(dc, 10, 50), k = GetPixel(dc, 45, 95), w = GetPixel(dc, 60, 80), g = GetPixel(dc, 95, 10);
        if (l != RGB(255, 0, 0) || k != RGB(255, 0, 0) || w != RGB(255, 255, 255) || g != RGB(0, 255, 0)) { printf("  line %d: the picture is %lx %lx %lx %lx\n", line, l, k, w, g); failures++; }
    };
    auto fresh = [&] { PatBlt(dc, 0, 0, 100, 100, WHITENESS); };
    fresh();
    int level = SaveDC(dc);
    SetMapMode(dc, MM_ANISOTROPIC);
    SetViewportExtEx(dc, 100, 100, NULL);
    HGDIOBJ brush = GetCurrentObject(dc, OBJ_BRUSH);
    CHECK(PlayMetaFile(dc, m));
    CHECK(GetCurrentObject(dc, OBJ_BRUSH) == brush);
    RestoreDC(dc, level);
    check(__LINE__);
    fresh();
    level = SaveDC(dc);
    SetMapMode(dc, MM_ANISOTROPIC);
    SetViewportExtEx(dc, 100, 100, NULL);
    CHECK(EnumMetaFile(dc, m, each_old, 0));
    CHECK(kinds >= 11);
    RestoreDC(dc, level);
    check(__LINE__);
    // As an enhanced one, and back.
    METAFILEPICT pict = { MM_ANISOTROPIC, 5000, 5000, NULL };
    HENHMETAFILE e = SetWinMetaFileBits(b.size(), b.data(), NULL, &pict);
    CHECK(e != NULL);
    ENHMETAHEADER h = {};
    CHECK(GetEnhMetaFileHeader(e, sizeof h, &h) != 0);
    IS(h.rclFrame.right - h.rclFrame.left, 5000);
    RECT r = { 0, 0, 100, 100 };
    fresh();
    CHECK(PlayEnhMetaFile(dc, e, &r));
    check(__LINE__);
    UINT n = GetWinMetaFileBits(e, 0, NULL, MM_ANISOTROPIC, dc);
    CHECK(n > 24);
    c.assign(n, 0);
    IS(GetWinMetaFileBits(e, n, c.data(), MM_ANISOTROPIC, dc), n);
    HMETAFILE again = SetMetaFileBitsEx(n, c.data());
    CHECK(again != NULL);
    fresh();
    level = SaveDC(dc);
    SetMapMode(dc, MM_ANISOTROPIC);
    SetViewportExtEx(dc, 100, 100, NULL);
    CHECK(PlayMetaFile(dc, again));
    RestoreDC(dc, level);
    check(__LINE__);
    DeleteEnhMetaFile(e);
    CHECK(DeleteMetaFile(again));
    CHECK(DeleteMetaFile(m));
    CHECK(!DeleteMetaFile(m));
    // One that is recorded.
    HDC rec = CreateMetaFileA("test.wmf");
    CHECK(rec != NULL);
    SetMapMode(rec, MM_ANISOTROPIC);
    SetWindowExtEx(rec, 1000, 1000, NULL);
    RECT q = { 0, 0, 500, 1000 };
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    FillRect(rec, &q, red);
    m = CloseMetaFile(rec);
    CHECK(m != NULL);
    HMETAFILE file = GetMetaFileA("test.wmf");
    CHECK(file != NULL);
    fresh();
    level = SaveDC(dc);
    SetMapMode(dc, MM_ANISOTROPIC);
    SetViewportExtEx(dc, 100, 100, NULL);
    CHECK(PlayMetaFile(dc, file));
    RestoreDC(dc, level);
    IS(GetPixel(dc, 10, 50), RGB(255, 0, 0)); IS(GetPixel(dc, 60, 50), RGB(255, 255, 255));
    DeleteMetaFile(m); DeleteMetaFile(file);
}

static HSZ h_service, h_topic, h_item;
static char told[32];
static int advised, ended;
static HDDEDATA CALLBACK server(UINT type, UINT fmt, HCONV, HSZ one, HSZ two, HDDEDATA data, ULONG_PTR, ULONG_PTR) {
    DWORD id = 0;
    switch (type) {
    case XTYP_CONNECT: return (HDDEDATA)(ULONG_PTR)(!DdeCmpStringHandles(one, h_topic) && !DdeCmpStringHandles(two, h_service));
    case XTYP_REQUEST: case XTYP_ADVREQ:
        if (DdeCmpStringHandles(two, h_item)) return NULL;
        id = *(DWORD *)(told + 28);
        return DdeCreateDataHandle(id, (LPBYTE)"value", 6, 0, two, fmt, 0);
    case XTYP_POKE: DdeGetData(data, (LPBYTE)told, 16, 0); return (HDDEDATA)DDE_FACK;
    case XTYP_EXECUTE: DdeGetData(data, (LPBYTE)told, 16, 0); return (HDDEDATA)DDE_FACK;
    case XTYP_ADVSTART: return (HDDEDATA)TRUE;
    case XTYP_DISCONNECT: ended++; return NULL;
    }
    return NULL;
}
static HDDEDATA CALLBACK client(UINT type, UINT, HCONV, HSZ, HSZ, HDDEDATA data, ULONG_PTR, ULONG_PTR) {
    if (type == XTYP_ADVDATA) { char t[8] = {}; DdeGetData(data, (LPBYTE)t, 8, 0); if (!strcmp(t, "value")) advised++; return (HDDEDATA)DDE_FACK; }
    return NULL;
}
static void dde() {
    DWORD s = 0, c = 0;
    IS(DdeInitializeA(&s, server, APPCLASS_STANDARD, 0), DMLERR_NO_ERROR);
    IS(DdeInitializeA(&c, client, APPCMD_CLIENTONLY, 0), DMLERR_NO_ERROR);
    *(DWORD *)(told + 28) = s;
    h_service = DdeCreateStringHandleA(s, "MastService", CP_WINANSI);
    h_topic = DdeCreateStringHandleA(s, "Topic", CP_WINANSI);
    h_item = DdeCreateStringHandleW(s, L"Item", CP_WINUNICODE);
    char t[32];
    IS(DdeQueryStringA(s, h_item, t, sizeof t, CP_WINANSI), 4);
    CHECK(!strcmp(t, "Item"));
    CHECK(DdeNameService(s, h_service, 0, DNS_REGISTER) != NULL);
    HSZ other = DdeCreateStringHandleA(c, "Other", CP_WINANSI);
    CHECK(DdeConnect(c, other, h_topic, NULL) == NULL);
    IS(DdeGetLastError(c), DMLERR_NO_CONV_ESTABLISHED);
    IS(DdeGetLastError(c), DMLERR_NO_ERROR);
    HCONV v = DdeConnect(c, h_service, h_topic, NULL);
    CHECK(v != NULL);
    HDDEDATA d = DdeClientTransaction(NULL, 0, v, h_item, CF_TEXT, XTYP_REQUEST, 1000, NULL);
    CHECK(d != NULL);
    DWORD n = 0;
    LPBYTE p = DdeAccessData(d, &n);
    CHECK(p && n == 6 && !strcmp((char *)p, "value"));
    DdeUnaccessData(d);
    CHECK(DdeFreeDataHandle(d));
    CHECK(DdeClientTransaction((LPBYTE)"poked", 6, v, h_item, CF_TEXT, XTYP_POKE, 1000, NULL) != NULL);
    CHECK(!strcmp(told, "poked"));
    CHECK(DdeClientTransaction((LPBYTE)"[run]", 6, v, 0, 0, XTYP_EXECUTE, 1000, NULL) != NULL);
    CHECK(!strcmp(told, "[run]"));
    CHECK(DdeClientTransaction(NULL, 0, v, h_item, CF_TEXT, XTYP_ADVSTART, 1000, NULL) != NULL);
    CHECK(DdePostAdvise(s, h_topic, h_item));
    IS(advised, 1);
    CHECK(DdeDisconnect(v));
    IS(ended, 1);
    CHECK(DdeUninitialize(c)); CHECK(DdeUninitialize(s));
    LPARAM l = PackDDElParam(WM_DDE_ACK, (UINT_PTR)0x123456789, 0x42);
    UINT_PTR lo = 0, hi = 0;
    CHECK(UnpackDDElParam(WM_DDE_ACK, l, &lo, &hi));
    CHECK(lo == (UINT_PTR)0x123456789 && hi == 0x42);
    CHECK(FreeDDElParam(WM_DDE_ACK, l));
}

static SYNCHRONIZATION_BARRIER gate;
static volatile LONG arrived, firsts, early;
static DWORD WINAPI through(LPVOID) {
    InterlockedIncrement(&arrived);
    if (EnterSynchronizationBarrier(&gate, 0)) InterlockedIncrement(&firsts);
    if (arrived != 4) InterlockedIncrement(&early);
    return 0;
}
static void barriers() {
    CHECK(InitializeSynchronizationBarrier(&gate, 4, -1));
    HANDLE h[4];
    for (int i = 0; i < 4; i++) { h[i] = CreateThread(NULL, 0, through, NULL, 0, NULL); Sleep(20); }
    IS(WaitForMultipleObjects(4, h, TRUE, 5000), 0);
    IS(firsts, 1);
    IS(early, 0);
    CHECK(DeleteSynchronizationBarrier(&gate));
}

/// The small DLLs, by GetProcAddress, as programs that can do without them ask for them.
// The DLLs of bridges are files in System32 to a program that looks before it loads, as NVIDIA's NGX does.
static void shown() {
    for (const char *name : { "dxgi.dll", "D3D11.DLL", sizeof(void *) == 8 ? "nvapi64.dll" : "nvapi.dll" }) {
        std::string path = std::string("C:\\Windows\\System32\\") + name;
        DWORD a = GetFileAttributesA(path.c_str());
        CHECK(a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY));
        WIN32_FIND_DATAA found;
        HANDLE h = FindFirstFileA(path.c_str(), &found);
        CHECK(h != INVALID_HANDLE_VALUE && found.nFileSizeLow > 1024);
        FindClose(h);
        HMODULE data = LoadLibraryExA(path.c_str(), NULL, LOAD_LIBRARY_AS_DATAFILE);
        CHECK(data && FindResourceA(data, MAKEINTRESOURCEA(1), (LPCSTR)RT_VERSION));
        FreeLibrary(data);
        CHECK(LoadLibraryA(path.c_str()));
    }
    // NVIDIA has no 32-bit one, and there is none of a name that nobody has.
    CHECK((GetFileAttributesA("C:\\Windows\\System32\\_nvngx.dll") != INVALID_FILE_ATTRIBUTES) == (sizeof(void *) == 8));
    CHECK(GetFileAttributesA("C:\\Windows\\System32\\nobodys.dll") == INVALID_FILE_ATTRIBUTES);
}
// An image's file as MapAndLoad maps it: its headers, its imports at their places in the file, and a new checksum for a changed one.
static void images(const std::string &self) {
    FROM("imagehlp.dll", BOOL, MapAndLoad, (LPCSTR, LPCSTR, LOADED_IMAGE *, BOOL, BOOL)) {
    FROM("imagehlp.dll", BOOL, UnMapAndLoad, (LOADED_IMAGE *)) {
    FROM("imagehlp.dll", LOADED_IMAGE *, ImageLoad, (LPCSTR, LPCSTR)) {
    FROM("imagehlp.dll", BOOL, ImageUnload, (LOADED_IMAGE *)) {
    FROM("dbghelp.dll", void *, ImageDirectoryEntryToData, (void *, BOOLEAN, USHORT, ULONG *)) {
    FROM("dbghelp.dll", void *, ImageRvaToVa, (IMAGE_NT_HEADERS *, void *, ULONG, IMAGE_SECTION_HEADER **)) {
    FROM("imagehlp.dll", DWORD, MapFileAndCheckSumA, (LPCSTR, DWORD *, DWORD *)) {
        // One with more room than the structure, to see what is written behind it.
        struct { LOADED_IMAGE i; BYTE rest[64]; } m;
        memset(&m, 0xCC, sizeof m);
        CHECK(pMapAndLoad(self.c_str(), NULL, &m.i, FALSE, TRUE));
        for (BYTE b : m.rest) if (b != 0xCC) { IS(b, 0xCC); break; }
        WIN32_FILE_ATTRIBUTE_DATA facts;
        CHECK(GetFileAttributesExA(self.c_str(), GetFileExInfoStandard, &facts));
        IS(m.i.SizeOfImage, facts.nFileSizeLow);
        IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)m.i.FileHeader;
        IS(nt->Signature, IMAGE_NT_SIGNATURE);
        CHECK(!memcmp(m.i.MappedAddress, "MZ", 2) && m.i.ModuleName && *m.i.ModuleName);
        IS(m.i.NumberOfSections, nt->FileHeader.NumberOfSections);
        CHECK(m.i.Sections == IMAGE_FIRST_SECTION(nt));
        IS(m.i.Characteristics, nt->FileHeader.Characteristics);
        CHECK(m.i.hFile != INVALID_HANDLE_VALUE && GetFileSize(m.i.hFile, NULL) == facts.nFileSizeLow);
        // The imports, in the file and in the program itself.
        std::string names[2];
        for (int mapped = 0; mapped < 2; mapped++) {
            BYTE *base = mapped ? (BYTE *)GetModuleHandleA(NULL) : m.i.MappedAddress;
            ULONG size = 0;
            IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)pImageDirectoryEntryToData(base, mapped, IMAGE_DIRECTORY_ENTRY_IMPORT, &size);
            CHECK(d && size >= sizeof *d);
            for (; d && d->Name; d++) names[mapped] += std::string(mapped ? (char *)base + d->Name : (char *)pImageRvaToVa(nt, base, d->Name, NULL)) + ";";
        }
        CHECK(names[0].find("KERNEL32.dll;") != std::string::npos);
        CHECK(names[0] == names[1]);
        LOADED_IMAGE copy = m.i;
        CHECK(pUnMapAndLoad(&copy));
        // One that is changed, found by its folder and without its extension.
        char folder[MAX_PATH], bare[] = "mast mapped";
        GetTempPathA(sizeof folder, folder);
        std::string changed = std::string(folder) + bare + ".exe", none = std::string(folder) + "mast no image.exe";
        CHECK(CopyFileA(self.c_str(), changed.c_str(), FALSE));
        CHECK(pMapAndLoad(bare, folder, &m.i, FALSE, FALSE));
        m.i.FileHeader->FileHeader.TimeDateStamp = 0x12345678;
        CHECK(pUnMapAndLoad(&m.i));
        DWORD old = 0, now = 1;
        IS(pMapFileAndCheckSumA(changed.c_str(), &old, &now), 0);
        IS(old, now);
        CHECK(pMapAndLoad(changed.c_str(), NULL, &m.i, FALSE, TRUE));
        IS(m.i.FileHeader->FileHeader.TimeDateStamp, 0x12345678);
        CHECK(pUnMapAndLoad(&m.i));
        // ImageLoad's are kept until ImageUnload.
        LOADED_IMAGE *a = pImageLoad(changed.c_str(), NULL), *b = pImageLoad(self.c_str(), NULL);
        CHECK(a && b && a != b && pImageLoad(changed.c_str(), NULL) == a);
        CHECK(pImageUnload(a) && pImageUnload(b));
        FAILS(pImageUnload(a), ERROR_INVALID_PARAMETER);
        CHECK(DeleteFileA(changed.c_str()));
        FAILS(pMapAndLoad(changed.c_str(), NULL, &m.i, FALSE, TRUE), ERROR_FILE_NOT_FOUND);
        HANDLE h = CreateFileA(none.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD n = 0;
        WriteFile(h, "MZ, but no image", 16, &n, NULL);
        CloseHandle(h);
        FAILS(pMapAndLoad(none.c_str(), NULL, &m.i, FALSE, TRUE), ERROR_BAD_EXE_FORMAT);
        CHECK(DeleteFileA(none.c_str()));
    } } } } } } }
}
static void small() {
    {   // The names of services: `class/instance:port/service`.
        FROM("ntdsapi.dll", DWORD, DsMakeSpnW, (const WCHAR *, const WCHAR *, const WCHAR *, USHORT, const WCHAR *, DWORD *, WCHAR *)) {
            WCHAR to[64]; DWORD n = 64;
            IS(pDsMakeSpnW(L"HTTP", L"host.example", NULL, 0, NULL, &n, to), 0u); IS(n, 18u); CHECK(!wcscmp(to, L"HTTP/host.example"));
            n = 64; IS(pDsMakeSpnW(L"ldap", L"example", L"host", 389, NULL, &n, to), 0u); CHECK(!wcscmp(to, L"ldap/host:389/example"));
            n = 4; IS(pDsMakeSpnW(L"HTTP", L"host.example", NULL, 0, NULL, &n, to), (DWORD)ERROR_BUFFER_OVERFLOW); IS(n, 18u);
        }
        FROM("ntdsapi.dll", DWORD, DsGetSpnA, (int, const char *, const char *, USHORT, USHORT, const char **, const USHORT *, DWORD *, char ***)) {
            const char *hosts[] = { "one", "two" }; USHORT ports[] = { 0, 80 }; DWORD n = 0; char **names = NULL;
            IS(pDsGetSpnA(0, "HTTP", NULL, 0, 2, hosts, ports, &n, &names), 0u); IS(n, 2u);
            CHECK(names && !strcmp(names[0], "HTTP/one") && !strcmp(names[1], "HTTP/two:80"));
            FROM("ntdsapi.dll", void, DsFreeSpnArrayA, (DWORD, char **)) pDsFreeSpnArrayA(n, names);
        }
        // A list that is protected and inherited, as setups give the folder that they work in, and one that lets everybody in.
        FROM("advapi32.dll", BOOL, ConvertStringSecurityDescriptorToSecurityDescriptorW, (const WCHAR *, DWORD, void **, ULONG *)) {
            void *sd = NULL; SECURITY_DESCRIPTOR_CONTROL control = 0; DWORD revision; BOOL there = FALSE, defaulted; ACL *acl = NULL;
            CHECK(pConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:PAI(A;;FA;;;BA)(A;OICIIO;GA;;;BA)(A;;FA;;;SY)(A;OICIIO;GA;;;SY)", 1, &sd, NULL));
            CHECK(GetSecurityDescriptorControl(sd, &control, &revision)); IS(control & 0x1404, 0x1404);
            CHECK(GetSecurityDescriptorDacl(sd, &there, &acl, &defaulted) && there && acl); IS(acl->AceCount, 4); LocalFree(sd);
            CHECK(pConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:NO_ACCESS_CONTROL", 1, &sd, NULL));
            CHECK(GetSecurityDescriptorDacl(sd, &there, &acl, &defaulted) && there && !acl); LocalFree(sd);
        }
    }
    HMONITOR m = MonitorFromPoint(POINT { 1, 1 }, MONITOR_DEFAULTTOPRIMARY);
    { FROM("shcore.dll", HRESULT, GetDpiForMonitor, (HMONITOR, int, UINT *, UINT *)) {
        UINT x = 0, y = 1;
        IS(pGetDpiForMonitor(m, 0, &x, &y), S_OK);
        CHECK(x == y && x >= 96);
        IS(pGetDpiForMonitor(m, 3, &x, &y), E_INVALIDARG);
        IS(pGetDpiForMonitor((HMONITOR)0x123, 0, &x, &y), E_INVALIDARG);
    } }
    { FROM("shcore.dll", HRESULT, SetProcessDpiAwareness, (int)) {
        IS(pSetProcessDpiAwareness(7), E_INVALIDARG);
        IS(pSetProcessDpiAwareness(2), S_OK);
        IS(pSetProcessDpiAwareness(1), E_ACCESSDENIED);
        FROM("shcore.dll", HRESULT, GetProcessDpiAwareness, (HANDLE, int *)) { int v = 9; IS(pGetProcessDpiAwareness(NULL, &v), S_OK); IS(v, 2); }
    } }
    { FROM("wtsapi32.dll", void, WTSFreeMemory, (void *)) {
        FROM("wtsapi32.dll", BOOL, WTSQuerySessionInformationW, (HANDLE, DWORD, int, LPWSTR *, DWORD *)) {
            LPWSTR w = NULL; DWORD n = 0; WCHAR name[64]; DWORD room = 64;
            CHECK(pWTSQuerySessionInformationW(NULL, (DWORD)-1, 5, &w, &n)); // WTSUserName
            CHECK(GetUserNameW(name, &room));
            CHECK(w && !wcscmp(w, name));
            IS(n, 2 * room);
            pWTSFreeMemory(w);
            CHECK(pWTSQuerySessionInformationW(NULL, (DWORD)-1, 8, &w, &n)); // WTSConnectState
            IS(n, 4); IS(*(DWORD *)w, 0);
            pWTSFreeMemory(w);
            // WTSSessionInfo and WTSSessionInfoEx: by the second a program asks whether the screen is locked.
            FILETIME ft; GetSystemTimeAsFileTime(&ft); LONGLONG now = (LONGLONG)ft.dwHighDateTime << 32 | ft.dwLowDateTime;
            CHECK(pWTSQuerySessionInformationW(NULL, (DWORD)-1, 24, &w, &n)); IS(n, sizeof(WTSINFOW));
            if (n == sizeof(WTSINFOW)) { auto *i = (WTSINFOW *)w; CHECK(i->State == WTSActive && i->SessionId == 1 && !wcscmp(i->UserName, name) && !wcscmp(i->WinStationName, L"Console") && i->Domain[0]); CHECK(i->LogonTime.QuadPart > 0 && i->LogonTime.QuadPart < now && i->CurrentTime.QuadPart >= now); pWTSFreeMemory(w); }
            CHECK(pWTSQuerySessionInformationW(NULL, (DWORD)-1, 25, &w, &n)); IS(n, sizeof(WTSINFOEXW));
            if (n == sizeof(WTSINFOEXW)) { auto *i = (WTSINFOEXW *)w; auto &d = i->Data.WTSInfoExLevel1; IS(i->Level, 1); CHECK(d.SessionId == 1 && d.SessionState == WTSActive && d.SessionFlags == WTS_SESSIONSTATE_UNLOCK && !wcscmp(d.UserName, name) && !wcscmp(d.WinStationName, L"Console") && d.DomainName[0]); CHECK(d.LogonTime.QuadPart > 0 && d.LogonTime.QuadPart < now && d.CurrentTime.QuadPart >= now); pWTSFreeMemory(w); }
            FROM("wtsapi32.dll", BOOL, WTSQuerySessionInformationA, (HANDLE, DWORD, int, LPWSTR *, DWORD *)) {
                CHECK(pWTSQuerySessionInformationA(NULL, (DWORD)-1, 25, &w, &n)); IS(n, sizeof(WTSINFOEXA));
                if (n == sizeof(WTSINFOEXA)) { auto &d = ((WTSINFOEXA *)w)->Data.WTSInfoExLevel1; CHECK(!strcmp(d.WinStationName, "Console") && d.UserName[0] && d.CurrentTime.QuadPart >= now); pWTSFreeMemory(w); }
                CHECK(pWTSQuerySessionInformationA(NULL, (DWORD)-1, 24, &w, &n)); IS(n, sizeof(WTSINFOA));
                if (n == sizeof(WTSINFOA)) { auto *i = (WTSINFOA *)w; CHECK(!strcmp(i->WinStationName, "Console") && i->UserName[0] && i->CurrentTime.QuadPart >= now); pWTSFreeMemory(w); }
            }
            CHECK(pWTSQuerySessionInformationW(NULL, (DWORD)-1, 29, &w, &n)); CHECK(n == 1 && !*(BYTE *)w); pWTSFreeMemory(w);      // WTSIsRemoteSession
            FAILS(pWTSQuerySessionInformationW(NULL, (DWORD)-1, 17, &w, &n), ERROR_NOT_SUPPORTED);
            FAILS(pWTSQuerySessionInformationW(NULL, (DWORD)-1, 99, &w, &n), ERROR_INVALID_PARAMETER);
        }
        FROM("wtsapi32.dll", BOOL, WTSQueryUserToken, (ULONG, HANDLE *)) { HANDLE h; FAILS(pWTSQueryUserToken(1, &h), ERROR_PRIVILEGE_NOT_HELD); }
    } }
    { FROM("winspool.drv", BOOL, EnumPrintersW, (DWORD, LPWSTR, DWORD, BYTE *, DWORD, DWORD *, DWORD *)) {
        DWORD need = 5, n = 5;
        CHECK(pEnumPrintersW(2, NULL, 4, NULL, 0, &need, &n) || GetLastError() == ERROR_INSUFFICIENT_BUFFER);
        FROM("winspool.drv", BOOL, OpenPrinterW, (LPWSTR, HANDLE *, void *)) { HANDLE h; FAILS(pOpenPrinterW((LPWSTR)L"no such printer", &h, NULL), ERROR_INVALID_PRINTER_NAME); }
    } }
    { FROM("secur32.dll", BOOLEAN, GetUserNameExW, (int, LPWSTR, ULONG *)) {
        WCHAR b[128]; ULONG n = 128;
        CHECK(pGetUserNameExW(2, b, &n)); // NameSamCompatible
        CHECK(wcschr(b, '\\') && n == wcslen(b));
        ULONG one = 1;
        CHECK(!pGetUserNameExW(2, b, &one) && GetLastError() == ERROR_MORE_DATA && one == n + 1);
    } }
    { FROM("netapi32.dll", DWORD, NetApiBufferFree, (void *)) {
        FROM("netapi32.dll", DWORD, NetGetJoinInformation, (LPCWSTR, LPWSTR *, int *)) {
            LPWSTR w = NULL; int st = -1;
            IS(pNetGetJoinInformation(NULL, &w, &st), 0);
            CHECK(w && *w && st >= 1 && st <= 3);
            IS(pNetApiBufferFree(w), 0);
        }
    } }
    { FROM("bcryptprimitives.dll", BOOL, ProcessPrng, (BYTE *, SIZE_T)) {
        BYTE b[32] = {}, z[32] = {};
        CHECK(pProcessPrng(b, 32) && memcmp(b, z, 32));
    } }
    { FROM("msdmo.dll", HRESULT, MoInitMediaType, (void *, DWORD)) {
        BYTE b[88];
        IS(pMoInitMediaType(b, 18), S_OK);
        const int size = sizeof(void *) == 8 ? 72 : 64, place = sizeof(void *) == 8 ? 80 : 68;
        IS(*(DWORD *)(b + size), 18);
        CHECK(*(void **)(b + place));
        FROM("msdmo.dll", HRESULT, MoFreeMediaType, (void *)) { IS(pMoFreeMediaType(b), S_OK); CHECK(!*(void **)(b + place)); }
    } }
    { FROM("usp10.dll", HRESULT, ScriptItemize, (const WCHAR *, int, int, void *, void *, void *, int *)) {
        // Latin, then Hebrew, which runs from right to left.
        const WCHAR w[] = L"ab \x05D0\x05D1";
        int items[16], n = 0;
        IS(pScriptItemize(w, 5, 8, NULL, NULL, items, &n), S_OK);
        CHECK(n >= 2 && items[0] == 0 && items[2 * n] == 5 && items[2 * (n - 1)] == 3);
        IS(items[2 * (n - 1) + 1] >> 10 & 1, 1);
        IS(items[2 * (n - 1) + 1] >> 16 & 31, 1);
        // A number in it runs from left to right, and so has an item and a level of its own.
        struct { const WCHAR *text; WORD base; const char *want; } texts[] = {
            { L"\x05D0\x05D1 12 (x)", 0, "0:1 3:2 5:0" }, { L"\x05D0\x05D1 12 \x05D2", 1, "0:1 3:2 5:1" }, { L"\x0627 1,2", 0, "0:1 2:2" }, { L"\x05D0 $1.50-", 0, "0:1 2:2 7:0" }, { L"a \x05D0, b", 0, "0:0 2:1 3:0" },
            { L"a 12 \x05D0", 0, "0:0 5:1" }, { L"ab 12", 1, "0:2" }, { L"\x05D0 (\x05D1) \x05D2", 0, "0:1" }, { L"\x05D0\x05B0 \x0661\x0662", 1, "0:1 3:2" }, { L" .", 0, "0:0" }, { L" .", 1, "0:1" },
        };
        for (auto &v : texts) {
            DWORD more[32] = {}; int count = 0, length = wcslen(v.text); std::string got;
            DWORD control = 0; IS(pScriptItemize(v.text, length, 8, &control, &v.base, more, &count), S_OK);
            for (int k = 0; k < count; k++) { char one[32]; snprintf(one, sizeof one, "%s%lu:%lu", k ? " " : "", more[2 * k], more[2 * k + 1] >> 16 & 31); got += one; IS(more[2 * k + 1] >> 10 & 1, more[2 * k + 1] >> 16 & 1); }
            IS(more[2 * count], length);
            if (got != v.want) { printf("  line %d: the items are %s, not %s\n", __LINE__, got.c_str(), v.want); failures++; }
        }
        IS(pScriptItemize(w, 5, 1, NULL, NULL, items, &n), E_INVALIDARG);
        IS(pScriptItemize(w, 5, 2, NULL, NULL, items, &n), E_OUTOFMEMORY);
        IS(pScriptItemize(w, 2, 8, NULL, NULL, items, &n), S_OK);
        FROM("usp10.dll", HRESULT, ScriptShape, (HDC, void **, const WCHAR *, int, int, void *, WORD *, WORD *, WORD *, int *)) {
            HDC dc = CreateCompatibleDC(NULL);
            void *cache = NULL;
            WORD g[4], clusters[4], looks[4], want[2]; int made = 0;
            IS(pScriptShape(NULL, &cache, w, 2, 4, items + 1, g, clusters, looks, &made), E_PENDING);
            IS(pScriptShape(dc, &cache, w, 2, 1, items + 1, g, clusters, looks, &made), E_OUTOFMEMORY);
            IS(pScriptShape(dc, &cache, w, 2, 4, items + 1, g, clusters, looks, &made), S_OK);
            IS(made, 2);
            GetGlyphIndicesW(dc, w, 2, want, 0);
            CHECK(g[0] == want[0] && g[1] == want[1] && clusters[1] == 1);
            FROM("usp10.dll", HRESULT, ScriptPlace, (HDC, void **, const WORD *, int, const WORD *, void *, int *, void *, ABC *)) {
                int adv[2]; LONG offsets[4]; ABC abc; SIZE z;
                IS(pScriptPlace(dc, &cache, g, 2, looks, items + 1, adv, offsets, &abc), S_OK);
                GetTextExtentPoint32W(dc, w, 2, &z);
                IS(adv[0] + adv[1], z.cx);
                IS(abc.abcA + (int)abc.abcB + abc.abcC, z.cx);
            }
            FROM("usp10.dll", HRESULT, ScriptFreeCache, (void **)) { IS(pScriptFreeCache(&cache), S_OK); CHECK(!cache); }
            DeleteDC(dc);
        }
    } }
    { FROM("pdh.dll", LONG, PdhOpenQueryW, (LPCWSTR, DWORD_PTR, HANDLE *)) {
        FROM("pdh.dll", LONG, PdhAddEnglishCounterW, (HANDLE, LPCWSTR, DWORD_PTR, HANDLE *)) {
        FROM("pdh.dll", LONG, PdhCollectQueryData, (HANDLE)) {
        FROM("pdh.dll", LONG, PdhGetFormattedCounterValue, (HANDLE, DWORD, DWORD *, void *)) {
            HANDLE q, c, d; struct { DWORD st; double v; } r;
            IS(pPdhOpenQueryW(NULL, 0, &q), 0);
            IS((DWORD)pPdhCollectQueryData(q), 0x800007D5);
            IS(pPdhAddEnglishCounterW(q, L"\\Processor(_Total)\\% Processor Time", 0, &c), 0);
            IS(pPdhAddEnglishCounterW(q, L"\\Memory\\Available MBytes", 0, &d), 0);
            HANDLE none;
            IS((DWORD)pPdhAddEnglishCounterW(q, L"nothing", 0, &none), 0xC0000BC0);
            IS((DWORD)pPdhAddEnglishCounterW(q, L"\\Nothing(*)\\Usage", 0, &none), 0xC0000BB8);
            IS((DWORD)pPdhAddEnglishCounterW(q, L"\\Memory\\Nothing", 0, &none), 0xC0000BB9);
            // What DOOM, BeamNG, Steam and Unreal Engine ask for.
            HANDLE each, one, pages, card, disk;
            IS(pPdhAddEnglishCounterW(q, L"\\Processor(*)\\% Processor Time", 0, &each), 0);
            IS(pPdhAddEnglishCounterW(q, L"\\Processor(0)\\% Processor Time", 0, &one), 0);
            IS(pPdhAddEnglishCounterW(q, L"\\Processor(999)\\% Processor Time", 0, &none), 0);
            IS(pPdhAddEnglishCounterW(q, L"\\Memory\\Pages Input/sec", 0, &pages), 0);
            IS(pPdhAddEnglishCounterW(q, L"\\LogicalDisk(C:)\\Avg. Disk Queue Length", 0, &disk), 0);
            IS(pPdhAddEnglishCounterW(q, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &card), 0);
            IS(pPdhCollectQueryData(q), 0);
            IS((DWORD)pPdhGetFormattedCounterValue(c, 0x200, NULL, &r), 0xC0000BC6);
            Sleep(300);
            IS(pPdhCollectQueryData(q), 0);
            IS(pPdhGetFormattedCounterValue(c, 0x200, NULL, &r), 0);
            CHECK(r.st <= 1 && r.v >= 0 && r.v <= 100);
            IS(pPdhGetFormattedCounterValue(d, 0x200, NULL, &r), 0);
            CHECK(r.v > 1);
            DWORD kind = 0;
            IS(pPdhGetFormattedCounterValue(one, 0x200, &kind, &r), 0); CHECK(r.v >= 0 && r.v <= 100 && kind == PERF_100NSEC_TIMER_INV);
            IS(pPdhGetFormattedCounterValue(pages, 0x200, &kind, &r), 0); CHECK(r.v >= 0 && kind == PERF_COUNTER_COUNTER);
            IS(pPdhGetFormattedCounterValue(disk, 0x200, &kind, &r), 0); CHECK(r.v >= 0 && r.v < 10000 && kind == PERF_COUNTER_100NS_QUEUELEN_TYPE);
            IS((DWORD)pPdhGetFormattedCounterValue(none, 0x200, NULL, &r), 0xC0000BC6); IS(r.st, 0x800007D1);
            FROM("pdh.dll", LONG, PdhGetFormattedCounterArrayW, (HANDLE, DWORD, DWORD *, DWORD *, void *)) {
                struct Item { union { WCHAR *name; ULONGLONG room; }; DWORD st; union { double v; LONGLONG n; }; };
                IS(sizeof(Item), 24);
                SYSTEM_INFO si; GetSystemInfo(&si);
                DWORD size = 0, n = 0;
                IS((DWORD)pPdhGetFormattedCounterArrayW(each, 0x200, &size, &n, NULL), 0x800007D2); IS(n, si.dwNumberOfProcessors + 1);
                std::vector<BYTE> room(size); auto *item = (Item *)room.data();
                IS(pPdhGetFormattedCounterArrayW(each, 0x200, &size, &n, item), 0);
                bool good = true;
                for (DWORD i = 0; i < n; i++) good = good && item[i].v >= 0 && item[i].v <= 100 && (i + 1 == n ? !wcscmp(item[i].name, L"_Total") : _wtoi(item[i].name) == (int)i);
                CHECK(good);
                size = 0;
                IS((DWORD)pPdhGetFormattedCounterArrayW(card, 0x400, &size, &n, NULL), 0x800007D2); IS(n, 1);
                room.resize(size); item = (Item *)room.data();
                IS(pPdhGetFormattedCounterArrayW(card, 0x400, &size, &n, item), 0);
                CHECK(!wcsncmp(item->name, L"luid_0x", 7) && item->n > 0);
            }
            FROM("pdh.dll", LONG, PdhCloseQuery, (HANDLE)) { IS(pPdhCloseQuery(q), 0); IS((DWORD)pPdhCloseQuery(q), 0xC0000BBC); }
        } } }
    } }
    { FROM("imagehlp.dll", DWORD, MapFileAndCheckSumA, (LPCSTR, DWORD *, DWORD *)) {
        DWORD old = 1, now = 0;
        IS(pMapFileAndCheckSumA(self.c_str(), &old, &now), 0);
        CHECK(now != 0 && (old == 0 || old == now));
        IS(pMapFileAndCheckSumA("no such file", &old, &now), 1);
        FROM("imagehlp.dll", BOOL, ImageEnumerateCertificates, (HANDLE, WORD, DWORD *, DWORD *, DWORD)) {
            HANDLE h = CreateFileA(self.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            DWORD n = 7;
            CHECK(pImageEnumerateCertificates(h, 255, &n, NULL, 0));
            IS(n, 0);
            CloseHandle(h);
        }
        images(self);
    } }
    { FROM("dnsapi.dll", LONG, DnsQuery_W, (LPCWSTR, WORD, DWORD, void *, void **, void **)) {
        BYTE *r = NULL;
        IS(pDnsQuery_W(L"localhost", 1, 0, NULL, (void **)&r, NULL), 0);
        if (r) {
            BYTE *type = r + 2 * sizeof(void *);
            CHECK(!_wcsicmp(((LPWSTR *)r)[1], L"localhost"));
            IS(*(WORD *)type, 1); IS(*(WORD *)(type + 2), 4); IS(*(DWORD *)(type + 16), 0x0100007F);
            FROM("dnsapi.dll", void, DnsFree, (void *, int)) pDnsFree(r, 1);
        }
        FROM("dnsapi.dll", LONG, DnsQuery_A, (LPCSTR, WORD, DWORD, void *, void **, void **)) {
            r = NULL;
            IS(pDnsQuery_A("localhost", 1, 0, NULL, (void **)&r, NULL), 0);
            CHECK(r && !_stricmp(((LPSTR *)r)[1], "localhost"));
            if (r) IS(*(DWORD *)(r + 2 * sizeof(void *) + 16), 0x0100007F);
            FROM("dnsapi.dll", void, DnsRecordListFree, (void *, int)) pDnsRecordListFree(r, 1);
        }
        // The same with its answer in a structure, at once as no routine is given.
        FROM("dnsapi.dll", LONG, DnsQueryEx, (void *, void *, void *)) {
            struct { ULONG version; LPCWSTR name; WORD type; ULONG64 options; void *servers; ULONG adapter; void *routine, *own; } q = { 1, L"localhost", 1, 0, NULL, 0, NULL, NULL };
            struct { ULONG version; LONG status; ULONG64 options; BYTE *records; void *reserved; } a = { 1, 77, 0, NULL, NULL };
            IS(pDnsQueryEx(&q, &a, NULL), 0);
            IS(a.status, 0);
            CHECK(a.records && !_wcsicmp(((LPWSTR *)a.records)[1], L"localhost"));
            if (a.records) IS(*(DWORD *)(a.records + 2 * sizeof(void *) + 16), 0x0100007F);
            FROM("dnsapi.dll", void, DnsFree, (void *, int)) pDnsFree(a.records, 1);
            a.version = 9;
            CHECK(pDnsQueryEx(&q, &a, NULL) != 0);
        }
        // What the network is set up with. A Mac without one has no servers.
        FROM("dnsapi.dll", LONG, DnsQueryConfig, (int, DWORD, LPCWSTR, void *, void *, DWORD *)) {
            DWORD size = 0;
            LONG r = pDnsQueryConfig(6, 0, NULL, NULL, NULL, &size);
            if (r != 9852) {
                IS(r, ERROR_MORE_DATA);
                DWORD list[64] = { 0 };
                CHECK(size >= 8 && size <= sizeof list);
                size--;
                IS(pDnsQueryConfig(6, 0, NULL, NULL, list, &size), ERROR_MORE_DATA);
                IS(list[0], 0);
                IS(pDnsQueryConfig(6, 0, NULL, NULL, list, &size), 0);
                IS(size, 4 + 4 * list[0]); CHECK(list[1] != 0);
                DWORD *own = NULL, its = 0;
                IS(pDnsQueryConfig(6, 1, NULL, NULL, &own, &its), 0);
                CHECK(own && its == size && !memcmp(own, list, size));
                LocalFree(own);
            }
            WCHAR host[256], full[512], domain[256]; char narrow[256];
            size = sizeof host; IS(pDnsQueryConfig(12, 0, NULL, NULL, host, &size), 0); IS(size, 2 * wcslen(host) + 2);
            size = sizeof narrow; IS(pDnsQueryConfig(13, 0, NULL, NULL, narrow, &size), 0); IS(size, wcslen(host) + 1);
            size = sizeof domain; IS(pDnsQueryConfig(0, 0, NULL, NULL, domain, &size), 0);
            size = sizeof full; IS(pDnsQueryConfig(15, 0, NULL, NULL, full, &size), 0);
            CHECK(host[0] && !wcschr(host, '.') && !wcsncmp(full, host, wcslen(host)));
            IS(wcslen(full), wcslen(host) + (domain[0] ? 1 + wcslen(domain) : 0));
            DWORD number = 7; size = 4; IS(pDnsQueryConfig(9, 0, NULL, NULL, &number, &size), 0); IS(number, 0);
            CHECK(pDnsQueryConfig(8, 0, NULL, NULL, &number, &size) != 0);
        }
        FROM("dnsapi.dll", BOOL, DnsNameCompare_W, (LPCWSTR, LPCWSTR)) { CHECK(pDnsNameCompare_W(L"Example.com.", L"example.COM")); CHECK(!pDnsNameCompare_W(L"a.com", L"b.com")); }
        FROM("dnsapi.dll", BOOL, DnsFlushResolverCache, (void)) CHECK(pDnsFlushResolverCache());
    } }
    { FROM("wsock32.dll", int, setsockopt, (SOCKET, int, int, const char *, int)) {
        WSADATA d; WSAStartup(0x101, &d);
        HMODULE w = GetModuleHandleA("wsock32.dll");
        IS(GetProcAddress(w, (LPCSTR)21) == (FARPROC)(void *)psetsockopt, 1);
        CHECK(GetProcAddress(w, (LPCSTR)115) && GetProcAddress(w, (LPCSTR)23));
        // Three numbers aren't those of ws2_32.
        IS(GetProcAddress(w, (LPCSTR)10) == GetProcAddress(w, "inet_addr"), 1);
        IS(GetProcAddress(w, (LPCSTR)11) == GetProcAddress(w, "inet_ntoa"), 1);
        IS(GetProcAddress(w, (LPCSTR)12) == GetProcAddress(w, "ioctlsocket"), 1);
        auto addr = (unsigned long (WINAPI *)(const char *))(void *)GetProcAddress(w, (LPCSTR)10);
        IS(addr("1.2.3.4"), 0x04030201);
        SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
        // IP_TTL was 7 in Windows Sockets 1.1, and is 4.
        DWORD v = 33, got = 0; int n = 4;
        IS(psetsockopt(s, IPPROTO_IP, 7, (char *)&v, 4), 0);
        IS(getsockopt(s, IPPROTO_IP, 4, (char *)&got, &n), 0);
        IS(got, 33);
        closesocket(s);
    } }
    { FROM("wer.dll", HRESULT, WerReportCreate, (LPCWSTR, int, void *, HANDLE *)) {
        HANDLE h = NULL;
        IS(pWerReportCreate(L"MastTest", 0, NULL, &h), S_OK);
        FROM("wer.dll", HRESULT, WerReportCloseHandle, (HANDLE)) IS(pWerReportCloseHandle(h), S_OK);
    } }
    { FROM("ktmw32.dll", HANDLE, CreateTransaction, (void *, void *, DWORD, DWORD, DWORD, DWORD, LPWSTR)) {
        HANDLE h = pCreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
        CHECK(h != INVALID_HANDLE_VALUE);
        FROM("ktmw32.dll", BOOL, CommitTransaction, (HANDLE)) CHECK(pCommitTransaction(h));
        CloseHandle(h);
    } }
    // No service for wireless networks runs, so that no handle is right; and each name is there, as Steam looks for them.
    { FROM("wlanapi.dll", DWORD, WlanOpenHandle, (DWORD, void *, DWORD *, HANDLE *)) {
        DWORD version = 0;
        HANDLE h = (HANDLE)5;
        IS(pWlanOpenHandle(2, NULL, &version, &h), ERROR_SERVICE_NOT_ACTIVE);
        CHECK(!h);
        const GUID g = {};
        FROM("wlanapi.dll", DWORD, WlanQueryInterface, (HANDLE, const GUID *, int, void *, DWORD *, void **, int *)) {
            DWORD n = 0;
            void *data = NULL;
            IS(pWlanQueryInterface((HANDLE)4, &g, 7, NULL, &n, &data, NULL), ERROR_INVALID_HANDLE);
        }
        FROM("wlanapi.dll", DWORD, WlanScan, (HANDLE, const GUID *, void *, void *, void *)) IS(pWlanScan((HANDLE)4, &g, NULL, NULL, NULL), ERROR_INVALID_HANDLE);
        for (auto name : { "WlanSetInterface", "WlanGetInterfaceCapability", "WlanGetNetworkBssList", "WlanConnect", "WlanDisconnect", "WlanGetProfileList", "WlanGetProfile", "WlanSetProfile", "WlanDeleteProfile" }) from("wlanapi.dll", name, (FARPROC)NULL);
    } }
    { FROM("qwave.dll", BOOL, QOSSetFlow, (HANDLE, ULONG, int, ULONG, void *, DWORD, OVERLAPPED *)) {
        DWORD kind = 0;
        SetLastError(0);
        CHECK(!pQOSSetFlow((HANDLE)4, 1, 0, sizeof kind, &kind, 0, NULL) && GetLastError() == ERROR_INVALID_HANDLE);
    } }
    // Every one of these DLLs is there, with something that programs import.
    static const char *const others[][2] = {
        { "urlmon.dll", "ObtainUserAgentString" }, { "cryptbase.dll", "SystemFunction036" }, { "cryptsp.dll", "CryptGetHashParam" },
        { "wevtapi.dll", "EvtQuery" }, { "credui.dll", "CredUIPromptForCredentialsW" }, { "cryptui.dll", "CryptUIDlgCertMgr" },
        { "tbs.dll", "Tbsi_Context_Create" }, { "ndfapi.dll", "NdfCreateWebIncident" }, { "faultrep.dll", "ReportFault" },
        { "sfc.dll", "SfcIsFileProtected" }, { "qwave.dll", "QOSCreateHandle" }, { "wlanapi.dll", "WlanOpenHandle" },
        { "dhcpcsvc.dll", "DhcpRequestParams" }, { "bthprops.cpl", "BluetoothFindFirstRadio" }, { "bluetoothapis.dll", "BluetoothGATTGetServices" },
    };
    for (auto &o : others) from(o[0], o[1], (FARPROC)NULL);
}

// Which processors a thread may run on and where it is, the background mode, and what an ended process used.
static void processors() {
    DWORD_PTR own = 0, all = 0;
    CHECK(GetProcessAffinityMask(GetCurrentProcess(), &own, &all) && own == all && all);
    SYSTEM_INFO si; GetSystemInfo(&si);
    CHECK(GetCurrentProcessorNumber() < si.dwNumberOfProcessors);
    DWORD_PTR before = all;
    for (DWORD i = 0; i < si.dwNumberOfProcessors; i++) {
        IS(SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << i), before);
        before = (DWORD_PTR)1 << i;
        IS(GetCurrentProcessorNumber(), i);
        PROCESSOR_NUMBER at; memset(&at, 0xAA, sizeof at); GetCurrentProcessorNumberEx(&at);
        CHECK(at.Group == 0 && at.Number == i && at.Reserved == 0);
    }
    GROUP_AFFINITY g[2]; memset(g, 0xAA, sizeof g);
    CHECK(GetThreadGroupAffinity(GetCurrentThread(), g) && g[0].Mask == before && g[0].Group == 0 && g[1].Group == 0xAAAA);
    if (si.dwNumberOfProcessors < 8 * sizeof(DWORD_PTR)) FAILS(SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << si.dwNumberOfProcessors), 87);
    FAILS(SetThreadAffinityMask(GetCurrentThread(), 0), 87);
    IS(SetThreadAffinityMask(GetCurrentThread(), all), before);
    // Sound engines give all bits for "any processor", 32 or as many as fit, and end their thread if it fails. Only those there count.
    for (DWORD_PTR any : { (DWORD_PTR)0xFFFFFFFF, ~(DWORD_PTR)0 }) {
        IS(SetThreadAffinityMask(GetCurrentThread(), 1), all);
        IS(SetThreadAffinityMask(GetCurrentThread(), any), 1);
        CHECK(GetThreadGroupAffinity(GetCurrentThread(), g) && g[0].Mask == (all & any));
        IS(SetThreadAffinityMask(GetCurrentThread(), all), all & any);
    }
    if (si.dwNumberOfProcessors > 1) {
        CHECK(SetProcessAffinityMask(GetCurrentProcess(), 1) && GetProcessAffinityMask(GetCurrentProcess(), &own, &all) && own == 1 && all != 1);
        FAILS(SetThreadAffinityMask(GetCurrentThread(), 2), 87);
        CHECK(SetThreadAffinityMask(GetCurrentThread(), 3) && GetThreadGroupAffinity(GetCurrentThread(), g) && g[0].Mask == 1);
        CHECK(SetProcessAffinityMask(GetCurrentProcess(), all) && SetThreadAffinityMask(GetCurrentThread(), all) == 1);
        IS(SetThreadIdealProcessor(GetCurrentThread(), 1), 0);
        IS(SetThreadIdealProcessor(GetCurrentThread(), 8 * sizeof(void *)), 1);
        ULONG sets[4] = { 256, 257 }, got[4] = {}, need = 9;
        CHECK(SetThreadSelectedCpuSets(GetCurrentThread(), sets, 2));
        FAILS(GetThreadSelectedCpuSets(GetCurrentThread(), got, 1, &need), 122);
        CHECK(need == 2 && GetThreadSelectedCpuSets(GetCurrentThread(), got, 4, &need) && need == 2 && got[0] == 256 && got[1] == 257);
        CHECK(SetThreadSelectedCpuSets(GetCurrentThread(), NULL, 0) && GetThreadSelectedCpuSets(GetCurrentThread(), got, 4, &need) && need == 0);
    }
    CHECK(SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL));
    CHECK(SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN));
    FAILS(SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN), ERROR_THREAD_MODE_ALREADY_BACKGROUND);
    CHECK(SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END));
    FAILS(SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END), ERROR_THREAD_MODE_NOT_BACKGROUND);
    IS(GetThreadPriority(GetCurrentThread()), THREAD_PRIORITY_ABOVE_NORMAL);
    CHECK(SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL));

    MEMORYSTATUSEX m = { sizeof m }; MEMORYSTATUS o = { sizeof o };
    CHECK(GlobalMemoryStatusEx(&m) && m.ullAvailPhys >= m.ullTotalPhys / 4 && m.ullAvailPhys <= m.ullTotalPhys);
    long long share = 100 - (long long)(m.ullAvailPhys / (m.ullTotalPhys / 100)) - (long long)m.dwMemoryLoad;
    CHECK(share >= -2 && share <= 2);
    GlobalMemoryStatus(&o); CHECK(o.dwAvailPhys <= o.dwTotalPhys && o.dwMemoryLoad <= 75);

    std::string line = "\"" + self + "\" busy";
    STARTUPINFOA su = { sizeof su }; PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, &line[0], NULL, NULL, FALSE, 0, NULL, NULL, &su, &pi)) { fail("CreateProcess", __LINE__, GetLastError()); return; }
    IS(WaitForSingleObject(pi.hProcess, 30000), 0);
    ULONGLONG made = 0, ended = 0, kernel = 0, user = 0;
    CHECK(GetProcessTimes(pi.hProcess, (FILETIME *)&made, (FILETIME *)&ended, (FILETIME *)&kernel, (FILETIME *)&user));
    CHECK(made && ended > made && ended - made < 300000000ull);
    CHECK(kernel + user >= 1000000ull && user);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}

// API sets by name, each with a function that isn't in the DLL that most of its neighbours are in.
static void sets() {
    static const char *const names[][2] = {
        { "api-ms-win-core-heap-l2-1-0.dll", "GlobalAlloc" }, { "api-ms-win-core-heap-obsolete-l1-1-0.dll", "LocalSize" }, { "api-ms-win-core-com-l2-1-1.dll", "StgOpenStorage" },
        { "api-ms-win-core-com-l1-1-0.dll", "CoCreateInstance" }, { "api-ms-win-core-com-midlproxystub-l1-1-0.dll", "NdrDllGetClassObject" },
        { "api-ms-win-core-debug-minidump-l1-1-0.dll", "MiniDumpWriteDump" }, { "api-ms-win-core-perfcounters-l1-1-0.dll", "PerfStartProvider" },
        { "api-ms-win-core-registry-l1-1-0.dll", "RegLoadAppKeyW" }, { "api-ms-win-core-registry-l1-1-0.dll", "RegOpenKeyExW" }, { "api-ms-win-core-registry-l2-1-0.dll", "RegOpenKeyW" },
        { "api-ms-win-core-shutdown-l1-1-0.dll", "InitiateSystemShutdownExW" }, { "api-ms-win-core-string-l2-1-0.dll", "CharNextW" }, { "api-ms-win-core-string-l2-1-1.dll", "SHLoadIndirectString" },
        { "api-ms-win-core-string-l1-1-0.dll", "MultiByteToWideChar" }, { "api-ms-win-core-stringansi-l1-1-0.dll", "CharNextA" }, { "api-ms-win-core-url-l1-1-0.dll", "PathCreateFromUrlW" },
        { "api-ms-win-eventlog-legacy-l1-1-0.dll", "RegisterEventSourceW" }, { "api-ms-win-mm-time-l1-1-0.dll", "timeGetTime" }, { "api-ms-win-ntuser-sysparams-l1-1-0.dll", "GetSystemMetrics" },
        { "api-ms-win-shell-shdirectory-l1-1-0.dll", "SHGetFolderPathW" }, { "api-ms-win-shcore-path-l1-1-0.dll", "PathIsNetworkPathW" }, { "api-ms-win-shcore-registry-l1-1-0.dll", "SHDeleteKeyA" },
        { "api-ms-win-shcore-stream-l1-1-0.dll", "IStream_Copy" }, { "api-ms-win-shcore-unicodeansi-l1-1-0.dll", "SHAnsiToUnicode" }, { "api-ms-win-security-base-l1-2-0.dll", "CheckTokenMembershipEx" },
        { "api-ms-win-core-processthreads-l1-1-0.dll", "SetThreadToken" }, { "api-ms-win-core-timezone-l1-1-0.dll", "EnumDynamicTimeZoneInformation" },
    };
    for (auto &n : names) from(n[0], n[1], (FARPROC)NULL);
    // Of a function that two DLLs have it is the same one.
    HMODULE a = LoadLibraryA("api-ms-win-core-heap-l2-1-0.dll"), b = GetModuleHandleA("kernel32.dll");
    CHECK(a && GetProcAddress(a, "GlobalAlloc") == GetProcAddress(b, "GlobalAlloc"));

    FROM("netapi32.dll", DWORD, NetStatisticsGet, (const WCHAR *, const WCHAR *, DWORD, DWORD, BYTE **)) { FROM("netapi32.dll", DWORD, NetApiBufferFree, (void *)) {
        BYTE *at = NULL; FILETIME f; GetSystemTimeAsFileTime(&f);
        long long now = ((long long)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000000 - 11644473600ll;
        IS(pNetStatisticsGet(NULL, L"LanmanWorkstation", 0, 0, &at), 0);
        CHECK(at && *(long long *)at > 0 && llabs(now - (long long)(GetTickCount64() / 1000) - *(long long *)at) < 5 && *(long long *)(at + 8) == 0);
        IS(pNetApiBufferFree(at), 0);
        IS(pNetStatisticsGet(NULL, L"LanmanServer", 0, 0, &at), 0); CHECK(at && *(DWORD *)at > 0); IS(pNetApiBufferFree(at), 0);
        IS(pNetStatisticsGet(NULL, L"LanmanWorkstation", 1, 0, &at), 124);
        IS(pNetStatisticsGet(NULL, L"Nobody", 0, 0, &at), 2185);
    } }
}

// What windows are told and by whom: message-only windows and ones that are never shown.
static int menus, commands, told_times, held, old_ones, busy_ones, texts_told;
static LPARAM last_menu, last_command;
static HWND neighbour;
static DWORD in_send;
static std::wstring setting;
static LRESULT CALLBACK listener(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CONTEXTMENU: menus++; last_menu = l; return 0;
    case WM_APPCOMMAND: commands++; last_command = l; return TRUE;
    case WM_APP: in_send = InSendMessageEx(NULL); return 7;
    case WM_APP + 1: { BOOL r = ReplyMessage(5); in_send = InSendMessageEx(NULL); Sleep(300); held = r; return 9; }
    case WM_APP + 2: Sleep(400); return 0;
    case WM_APP + 3: told_times++; return 0;
    case WM_APP + 4: if (neighbour && neighbour != h) { HWND n = neighbour; neighbour = NULL; DestroyWindow(n); } told_times++; return 0;
    case WM_SETTINGCHANGE: if (l) { setting = (LPCWSTR)l; texts_told++; in_send = InSendMessageEx(NULL); } return 0;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && neighbour) { HWND n = neighbour; neighbour = NULL; DestroyWindow(n); DestroyWindow(h); return 0; } break;
    }
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK another(HWND h, UINT m, WPARAM w, LPARAM l) { return m == WM_APP ? 22 : DefWindowProcW(h, m, w, l); }
static HWND lonely(LPCWSTR c, HWND parent = HWND_MESSAGE) { return CreateWindowExW(0, c, L"", WS_POPUP, 0, 0, 10, 10, parent, NULL, GetModuleHandleW(NULL), NULL); }
static HWND over_there, top_there;
static DWORD WINAPI listens(void *ready) {
    over_there = lonely(L"MastListener"); top_there = lonely(L"MastListener", NULL);
    SetEvent((HANDLE)ready);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    DestroyWindow(over_there); DestroyWindow(top_there);
    return 0;
}
static void CALLBACK old_timer(HWND, UINT, UINT_PTR, DWORD) { old_ones++; }
static void CALLBACK busy_timer(HWND, UINT, UINT_PTR, DWORD) { busy_ones++; Sleep(15); }
static SIZE_T in_use() { PROCESS_MEMORY_COUNTERS c = { sizeof c }; GetProcessMemoryInfo(GetCurrentProcess(), &c, sizeof c); return c.PagefileUsage; }
static DWORD WINAPI opens(void *) { return OpenClipboard(NULL); }
static void messages() {
    WNDCLASSW c = {};
    c.lpfnWndProc = listener; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"MastListener";
    CHECK(RegisterClassW(&c));
    HWND h = lonely(L"MastListener");
    CHECK(h != NULL);
    // The context menu: from the mouse with its place, from the keyboard with -1, -1.
    SendMessageW(h, WM_RBUTTONUP, 0, MAKELPARAM(3, 4)); IS(menus, 1); IS(last_menu, MAKELPARAM(3, 4));
    SendMessageW(h, WM_NCRBUTTONUP, HTCAPTION, MAKELPARAM(5, 6)); IS(menus, 2); IS(last_menu, MAKELPARAM(5, 6));
    SendMessageW(h, WM_KEYUP, VK_APPS, 0); IS(menus, 3); IS(last_menu, -1);
    BYTE keys[256];
    GetKeyboardState(keys); keys[VK_SHIFT] = 0x80; SetKeyboardState(keys);
    SendMessageW(h, WM_SYSKEYDOWN, VK_F10, 0); IS(menus, 4); IS(last_menu, -1);
    keys[VK_SHIFT] = 0; SetKeyboardState(keys);
    SendMessageW(h, WM_SYSKEYDOWN, VK_F10, 0); IS(menus, 4);
    for (LPCWSTR name : { L"SysListView32", L"SysTreeView32" }) {
        // These tell of it as the button goes down, once.
        LoadLibraryW(L"comctl32.dll");
        HWND p = lonely(L"MastListener", NULL), v = CreateWindowExW(0, name, L"", WS_CHILD, 0, 0, 50, 50, p, NULL, NULL, NULL);
        CHECK(v != NULL);
        menus = 0;
        SendMessageW(v, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(3, 4)); SendMessageW(v, WM_RBUTTONUP, 0, MAKELPARAM(3, 4));
        IS(menus, 1);
        DestroyWindow(p);
    }
    // The mouse's side buttons go back and forward.
    SendMessageW(h, WM_XBUTTONUP, MAKEWPARAM(MK_CONTROL, XBUTTON1), 0); IS(commands, 1);
    IS(GET_APPCOMMAND_LPARAM(last_command), APPCOMMAND_BROWSER_BACKWARD); IS(GET_DEVICE_LPARAM(last_command), FAPPCOMMAND_MOUSE); IS(GET_KEYSTATE_LPARAM(last_command), MK_CONTROL);
    SendMessageW(h, WM_NCXBUTTONUP, MAKEWPARAM(HTCAPTION, XBUTTON2), 0); IS(commands, 2); IS(GET_APPCOMMAND_LPARAM(last_command), APPCOMMAND_BROWSER_FORWARD);
    // When and where the last message was made.
    MSG m;
    PostMessageW(h, WM_USER, 0, 0);
    Sleep(30);
    CHECK(GetMessageW(&m, NULL, 0, 0));
    Sleep(120);
    IS((DWORD)GetMessageTime(), m.time);
    IS(GetMessagePos(), (DWORD)MAKELONG(m.pt.x, m.pt.y));
    POINT at;
    GetCursorPos(&at);
    IS(m.pt.x, at.x); IS(m.pt.y, at.y);
    // A timer that is always due doesn't keep the others from theirs.
    UINT_PTR a = SetTimer(NULL, 0, 100, old_timer), b = SetTimer(NULL, 0, 10, busy_timer);
    for (ULONGLONG end = GetTickCount64() + 1000; GetTickCount64() < end;) if (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); else Sleep(1);
    KillTimer(NULL, a); KillTimer(NULL, b);
    CHECK(old_ones >= 4); CHECK(busy_ones >= 20);
    // A key that went down since the last look, though it is up again.
    GetAsyncKeyState(VK_F13);
    keybd_event(VK_F13, 0, 0, 0); keybd_event(VK_F13, 0, KEYEVENTF_KEYUP, 0);
    IS((USHORT)GetAsyncKeyState(VK_F13), 1); IS((USHORT)GetAsyncKeyState(VK_F13), 0);
    // Between threads.
    HANDLE ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    DWORD id;
    HANDLE t = CreateThread(NULL, 0, listens, ready, 0, &id);
    IS(WaitForSingleObject(ready, 10000), WAIT_OBJECT_0);
    SendMessageW(h, WM_APP, 0, 0); IS(in_send, ISMEX_NOSEND);
    IS(SendMessageW(over_there, WM_APP, 0, 0), 7); IS(in_send, ISMEX_SEND);
    ULONGLONG from = GetTickCount64();
    IS(SendMessageW(over_there, WM_APP + 1, 0, 0), 5);
    CHECK(GetTickCount64() - from < 250);
    IS(SendMessageW(over_there, WM_NULL, 0, 0), 0);
    IS(held, TRUE); IS(in_send, ISMEX_SEND | ISMEX_REPLIED);
    IS(ReplyMessage(0), FALSE);
    for (int i = 0; i < 1000; i++) SendMessageW(over_there, WM_APP, 0, 0);
    SIZE_T before = in_use();
    for (int i = 0; i < 60000; i++) SendMessageW(over_there, WM_APP, 0, 0);
    SIZE_T after = in_use();
    CHECK(after < before + 640 * 1024);
    // To all windows without waiting for a thread that is busy, and with a text of the sender's that it changes at once.
    PostMessageW(over_there, WM_APP + 2, 0, 0);
    Sleep(50);
    wchar_t text[] = L"Environment";
    from = GetTickCount64();
    CHECK(SendNotifyMessageW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)text));
    CHECK(SendNotifyMessageW(top_there, WM_APP + 3, 0, 0));
    CHECK(SendNotifyMessageA(top_there, WM_SETTINGCHANGE, 0, (LPARAM)"narrow"));
    CHECK(GetTickCount64() - from < 250);
    text[0] = 0;
    SendMessageW(top_there, WM_NULL, 0, 0);
    IS(told_times, 1); IS(texts_told, 2); IS(in_send, ISMEX_NOTIFY); CHECK(setting == L"narrow");
    PostThreadMessageW(id, WM_QUIT, 0, 0);
    IS(WaitForSingleObject(t, 10000), WAIT_OBJECT_0);
    FAILS(SendNotifyMessageW(top_there, WM_APP, 0, 0), ERROR_INVALID_WINDOW_HANDLE);
    // Windows that end others while all are told something.
    for (int round = 0; round < 50; round++) {
        HWND w[4];
        for (HWND &x : w) x = lonely(L"MastListener", NULL);
        told_times = 0; neighbour = w[round % 4];
        SendMessageW(HWND_BROADCAST, WM_APP + 4, 0, 0);
        CHECK(told_times == 3 || told_times == 4);
        SetActiveWindow(w[(round + 1) % 4]);
        neighbour = w[(round + 2) % 4];
        SetActiveWindow(neighbour);
        CHECK(!IsWindow(w[(round + 1) % 4]) && !IsWindow(w[(round + 2) % 4]));
        neighbour = NULL;
        for (HWND x : w) if (IsWindow(x)) DestroyWindow(x);
    }
    // A thread that ends with the clipboard open leaves it to the others.
    t = CreateThread(NULL, 0, opens, NULL, 0, NULL);
    IS(WaitForSingleObject(t, 10000), WAIT_OBJECT_0);
    DWORD opened = 0;
    CHECK(GetExitCodeThread(t, &opened) && opened == TRUE);
    CHECK(OpenClipboard(h)); IS(GetOpenClipboardWindow(), h); CHECK(CloseClipboard());
    HWND brief = lonely(L"MastListener");
    CHECK(OpenClipboard(brief)); DestroyWindow(brief); IS(GetOpenClipboardWindow(), NULL); CHECK(CloseClipboard());
    CloseHandle(t);
    // Two modules have a class of the same name.
    HINSTANCE me = c.hInstance, dll = GetModuleHandleW(L"kernel32.dll");
    WNDCLASSW d = {}, got;
    d.lpfnWndProc = another; d.hInstance = dll; d.lpszClassName = L"MastListener";
    ATOM second = RegisterClassW(&d);
    CHECK(second != 0);
    FAILS(RegisterClassW(&d), ERROR_CLASS_ALREADY_EXISTS);
    FAILS(RegisterClassW(&c), ERROR_CLASS_ALREADY_EXISTS);
    HWND x = CreateWindowExW(0, L"MastListener", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, dll, NULL);
    IS(SendMessageW(x, WM_APP, 0, 0), 22); IS(SendMessageW(h, WM_APP, 0, 0), 7);
    HWND y = CreateWindowExW(0, MAKEINTRESOURCEW(second), L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, me, NULL);
    IS(SendMessageW(y, WM_APP, 0, 0), 7);
    CHECK(GetClassInfoW(dll, L"MastListener", &got)); CHECK(got.lpfnWndProc == another);
    CHECK(GetClassInfoW(me, L"MastListener", &got)); CHECK(got.lpfnWndProc == listener);
    CHECK(GetClassInfoW(dll, L"Button", &got));
    DestroyWindow(x); DestroyWindow(y);
    CHECK(UnregisterClassW(L"MastListener", dll));
    FAILS(UnregisterClassW(L"MastListener", dll), ERROR_CLASS_DOES_NOT_EXIST);
    CHECK(GetClassInfoW(me, L"MastListener", &got));
    DestroyWindow(h);
    // One for all modules is found from any.
    c.style = CS_GLOBALCLASS; c.lpszClassName = L"MastForAll";
    CHECK(RegisterClassW(&c)); CHECK(GetClassInfoW(dll, L"MastForAll", &got));
    CHECK(UnregisterClassW(L"MastForAll", me)); CHECK(UnregisterClassW(L"MastListener", me));
}

// What a program sets for the system it finds again, and nothing is said to be there that wasn't written. The display's configuration.
static void settings() {
    int mouse[3] = { -1, -1, -1 };
    CHECK(SystemParametersInfoW(SPI_GETMOUSE, 0, mouse, 0)); CHECK(mouse[0] >= 0 && mouse[1] >= 0 && mouse[2] >= 0);
    int raw[3] = { 0, 0, 0 }, back[3] = { 9, 9, 9 };
    CHECK(SystemParametersInfoW(SPI_SETMOUSE, 0, raw, 0)); CHECK(SystemParametersInfoW(SPI_GETMOUSE, 0, back, 0)); CHECK(!memcmp(raw, back, sizeof raw));
    CHECK(SystemParametersInfoW(SPI_SETMOUSE, 0, mouse, 0));
    int speed = 0;
    CHECK(SystemParametersInfoW(SPI_GETMOUSESPEED, 0, &speed, 0)); IS(speed, 10);
    CHECK(SystemParametersInfoW(SPI_SETMOUSESPEED, 0, (void *)(INT_PTR)4, 0)); CHECK(SystemParametersInfoA(SPI_GETMOUSESPEED, 0, &speed, 0)); IS(speed, 4);
    FAILS(SystemParametersInfoW(SPI_SETMOUSESPEED, 0, (void *)(INT_PTR)21, 0), ERROR_INVALID_PARAMETER);
    IS(GetDoubleClickTime(), 500);
    CHECK(SetDoubleClickTime(300)); IS(GetDoubleClickTime(), 300);
    CHECK(SystemParametersInfoW(SPI_SETDOUBLECLICKTIME, 9000, NULL, 0)); IS(GetDoubleClickTime(), 5000);
    CHECK(SetDoubleClickTime(0)); IS(GetDoubleClickTime(), 500);
    // Games switch these keys off and put them back as they were.
    STICKYKEYS sticky = { sizeof sticky, 0xAAAAAAAA }, off = { sizeof off, 0 }, now = { sizeof now, 0xAAAAAAAA };
    CHECK(SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof sticky, &sticky, 0)); IS(sticky.dwFlags & SKF_STICKYKEYSON, 0);
    CHECK(SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof off, &off, 0)); CHECK(SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof now, &now, 0)); IS(now.dwFlags, 0);
    CHECK(SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof sticky, &sticky, 0));
    FILTERKEYS filter = { sizeof filter, 0xAAAAAAAA, 7, 7, 7, 7 };
    CHECK(SystemParametersInfoW(SPI_GETFILTERKEYS, sizeof filter, &filter, 0)); IS(filter.dwFlags & FKF_FILTERKEYSON, 0);
    TOGGLEKEYS toggle = { sizeof toggle, 0xAAAAAAAA };
    CHECK(SystemParametersInfoW(SPI_GETTOGGLEKEYS, sizeof toggle, &toggle, 0)); IS(toggle.dwFlags & TKF_TOGGLEKEYSON, 0);
    toggle.cbSize = 4; FAILS(SystemParametersInfoW(SPI_GETTOGGLEKEYS, 4, &toggle, 0), ERROR_INVALID_PARAMETER);
    int some[8] = { 77 };
    FAILS(SystemParametersInfoW(0x2FFE, 0, some, 0), ERROR_INVALID_PARAMETER); FAILS(SystemParametersInfoW(0x7777, 0, some, 0), ERROR_INVALID_PARAMETER); IS(some[0], 77);
    IS(GetSystemMetrics(SM_CONVERTIBLESLATEMODE), 1);
    // When somebody last did something: never later than now, and what the program sends counts.
    LASTINPUTINFO last = { sizeof last, 0 };
    CHECK(GetLastInputInfo(&last)); CHECK((int)(GetTickCount() - last.dwTime) >= -20);
    Sleep(200);
    DWORD before = GetTickCount();
    keybd_event(VK_F13, 0, 0, 0); keybd_event(VK_F13, 0, KEYEVENTF_KEYUP, 0);
    CHECK(GetLastInputInfo(&last)); CHECK((int)(last.dwTime - before) >= -20);
    last.cbSize = 4; CHECK(!GetLastInputInfo(&last));

    UINT32 paths = 0, modes = 0;
    IS(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &modes), ERROR_SUCCESS);
    IS(GetDisplayConfigBufferSizes(0, &paths, &modes), ERROR_INVALID_PARAMETER);
    CHECK(paths > 0 && modes == 2 * paths);
    std::vector<DISPLAYCONFIG_PATH_INFO> p(paths); std::vector<DISPLAYCONFIG_MODE_INFO> q(modes);
    DISPLAYCONFIG_TOPOLOGY_ID topology = (DISPLAYCONFIG_TOPOLOGY_ID)0;
    IS(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, p.data(), &modes, q.data(), &topology), ERROR_INVALID_PARAMETER);
    IS(QueryDisplayConfig(QDC_DATABASE_CURRENT, &paths, p.data(), &modes, q.data(), NULL), ERROR_INVALID_PARAMETER);
    IS(QueryDisplayConfig(QDC_DATABASE_CURRENT, &paths, p.data(), &modes, q.data(), &topology), ERROR_SUCCESS); CHECK(topology != 0);
    IS(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, p.data(), &modes, q.data(), NULL), ERROR_SUCCESS);
    auto &signal = q[p[0].targetInfo.modeInfoIdx].targetMode.targetVideoSignalInfo;
    DISPLAYCONFIG_TARGET_PREFERRED_MODE best = {};
    best.header = { DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_PREFERRED_MODE, sizeof best, p[0].targetInfo.adapterId, p[0].targetInfo.id };
    IS(DisplayConfigGetDeviceInfo(&best.header), ERROR_SUCCESS);
    auto &b = best.targetMode.targetVideoSignalInfo;
    IS(b.activeSize.cx, best.width); IS(b.activeSize.cy, best.height); CHECK(best.width >= 640 && best.height >= 480);
    CHECK(b.vSyncFreq.Denominator == 1 && b.vSyncFreq.Numerator >= 24 && b.vSyncFreq.Numerator <= 1000);
    IS(b.pixelRate, (UINT64)best.width * best.height * b.vSyncFreq.Numerator); IS(b.scanLineOrdering, signal.scanLineOrdering);
    best.header.size = 40; IS(DisplayConfigGetDeviceInfo(&best.header), ERROR_INSUFFICIENT_BUFFER);
    // Nobody can switch the display's advanced color from here, which is said.
    DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color = {};
    color.header = { DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO, sizeof color, p[0].targetInfo.adapterId, p[0].targetInfo.id };
    IS(DisplayConfigGetDeviceInfo(&color.header), ERROR_SUCCESS);
    DISPLAYCONFIG_SET_ADVANCED_COLOR_STATE set = {};
    set.header = { DISPLAYCONFIG_DEVICE_INFO_SET_ADVANCED_COLOR_STATE, sizeof set, p[0].targetInfo.adapterId, p[0].targetInfo.id };
    set.enableAdvancedColor = !color.advancedColorEnabled; IS(DisplayConfigSetDeviceInfo(&set.header), ERROR_NOT_SUPPORTED);
    set.enableAdvancedColor = color.advancedColorEnabled; IS(DisplayConfigSetDeviceInfo(&set.header), ERROR_SUCCESS);
}

/// A DIB section, bottom up, or top down for a height below 0; with masks, or 256 greys for 8 bits.
static HBITMAP section(int w, int h, int depth, void *bits, std::vector<DWORD> masks = {}) {
    struct { BITMAPINFOHEADER h; DWORD c[256]; } i = {};
    i.h = { sizeof i.h, w, h, 1, (WORD)depth, (DWORD)(masks.empty() ? BI_RGB : BI_BITFIELDS) };
    for (size_t k = 0; k < masks.size(); k++) i.c[k] = masks[k];
    if (depth == 8) for (int k = 0; k < 256; k++) i.c[k] = k * 0x10101;
    HBITMAP b = CreateDIBSection(NULL, (BITMAPINFO *)&i, DIB_RGB_COLORS, (void **)bits, NULL, 0);
    CHECK(b);
    return b;
}
static double ms() { LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); return 1000.0 * n.QuadPart / f.QuadPart; }
/// The same drawing on any DC of 200 by 100 pixels; `bits` of a section are what its program writes between two calls.
static void draw_many(HDC dc, bool text) {
    PatBlt(dc, 0, 0, 200, 100, WHITENESS);
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0)); HPEN blue = CreatePen(PS_SOLID, 3, RGB(0, 0, 255));
    RECT r = { 10, 10, 60, 40 }; FillRect(dc, &r, red);
    HGDIOBJ old = SelectObject(dc, blue), brush = SelectObject(dc, red);
    MoveToEx(dc, 0, 99, NULL); LineTo(dc, 150, 0);
    Ellipse(dc, 100, 20, 180, 90);
    SetPixel(dc, 199, 99, RGB(0, 255, 0)); SetPixel(dc, -1, 5, RGB(0, 255, 0));
    HRGN clip = CreateEllipticRgn(20, 20, 120, 80); SelectClipRgn(dc, clip);
    PatBlt(dc, 0, 0, 200, 100, DSTINVERT);
    Rectangle(dc, 50, 50, 90, 70);
    // Onto itself, overlapping, with the source partly outside the clip.
    BitBlt(dc, 15, 12, 100, 60, dc, 5, 5, SRCCOPY);
    SelectClipRgn(dc, NULL); DeleteObject(clip);
    BitBlt(dc, 120, 40, 90, 70, dc, 100, 10, SRCINVERT);
    StretchBlt(dc, 5, 60, 80, 30, dc, 90, 10, 40, 60, SRCCOPY);
    StretchBlt(dc, 199, 0, -50, 30, dc, 0, 0, 50, 30, SRCCOPY);
    if (text) { SetTextColor(dc, RGB(0, 128, 64)); SetBkMode(dc, TRANSPARENT); TextOutA(dc, 30, 30, "Some words", 10); SetBkMode(dc, OPAQUE); TextOutA(dc, -10, 80, "Others", 6); }
    SelectObject(dc, red); ExtFloodFill(dc, 198, 97, GetPixel(dc, 198, 97), FLOODFILLSURFACE);
    SelectObject(dc, old); SelectObject(dc, brush); DeleteObject(red); DeleteObject(blue);
}
static void sections() {
    HDC dc = CreateCompatibleDC(NULL);
    char *guard = (char *)VirtualAlloc(NULL, 0x20000, MEM_RESERVE, PAGE_NOACCESS);
    VirtualAlloc(guard, 0x10000, MEM_COMMIT, PAGE_READWRITE);
    char *end = guard + 0x10000;
    {   // Bands: the memory has their rows only, here at the end of a page.
        DWORD *px;
        HBITMAP b = section(4, 4, 32, &px);
        for (int k = 0; k < 16; k++) px[k] = 0x111111 * (k / 4 + 1);
        BITMAPINFO i = { { sizeof i.bmiHeader, 4, 4, 1, 32 } };
        DWORD *line = (DWORD *)end - 4;
        for (int y = 0; y < 4; y++) { IS(GetDIBits(dc, b, y, 1, line, &i, DIB_RGB_COLORS), 1); IS(line[0] & 0xFFFFFF, 0x111111 * (y + 1)); IS(line[3] & 0xFFFFFF, 0x111111 * (y + 1)); }
        IS(GetDIBits(dc, b, 3, 5, line, &i, DIB_RGB_COLORS), 1);
        IS(GetDIBits(dc, b, 4, 1, line, &i, DIB_RGB_COLORS), 0);
        IS(GetDIBits(dc, b, 1, 2, line - 4, &i, DIB_RGB_COLORS), 2); IS(line[-4] & 0xFFFFFF, 0x222222); IS(line[0] & 0xFFFFFF, 0x333333);
        // All of it, upside down.
        i.bmiHeader.biHeight = -4;
        IS(GetDIBits(dc, b, 0, 4, line - 12, &i, DIB_RGB_COLORS), 4); IS(line[-12] & 0xFFFFFF, 0x444444); IS(line[0] & 0xFFFFFF, 0x111111);
        i.bmiHeader.biHeight = 4;
        for (int k = 0; k < 4; k++) line[k] = 0xABCDEF;
        IS(SetDIBits(dc, b, 2, 1, line, &i, DIB_RGB_COLORS), 1);
        IS(px[4] & 0xFFFFFF, 0x222222); IS(px[8] & 0xFFFFFF, 0xABCDEF); IS(px[12] & 0xFFFFFF, 0x444444);
        IS(SetDIBits(dc, b, 4, 1, line, &i, DIB_RGB_COLORS), 0);
        HGDIOBJ old = SelectObject(dc, b);
        PatBlt(dc, 0, 0, 4, 4, BLACKNESS);
        IS(SetDIBitsToDevice(dc, 0, 0, 4, 4, 0, 0, 2, 1, line, &i, DIB_RGB_COLORS), 1);
        IS(px[0] & 0xFFFFFF, 0); IS(px[4] & 0xFFFFFF, 0); IS(px[8] & 0xFFFFFF, 0xABCDEF); IS(px[12] & 0xFFFFFF, 0);
        // A picture band by band is the same as at once.
        DWORD all[64], once[16];
        i.bmiHeader.biHeight = 16;
        for (int k = 0; k < 64; k++) all[k] = 0x10203 * k;
        SetDIBitsToDevice(dc, 0, 0, 4, 4, 0, 5, 0, 16, all, &i, DIB_RGB_COLORS); memcpy(once, px, sizeof once);
        PatBlt(dc, 0, 0, 4, 4, WHITENESS);
        for (int y = 0; y < 16; y += 3) IS(SetDIBitsToDevice(dc, 0, 0, 4, 4, 0, 5, y, 3, all + 4 * y, &i, DIB_RGB_COLORS), y == 15 ? 1 : 3);
        CHECK(!memcmp(once, px, sizeof once));
        SelectObject(dc, old); DeleteObject(b);
    }
    {   // The old header, whose colors are three bytes each.
        DWORD *px;
        HBITMAP b = section(4, 4, 32, &px);
        struct { BITMAPCOREHEADER h; BYTE table[768], after[256]; } i = { { sizeof i.h, 4, 4, 1, 8 } };
        memset(i.after, 0xEE, sizeof i.after);
        px[0] = 0xFFFFFF;
        BYTE out[16];
        IS(GetDIBits(dc, b, 0, 4, out, (BITMAPINFO *)&i, DIB_RGB_COLORS), 4);
        IS(i.after[0], 0xEE); IS(i.table[3 * out[0]], 0xFF); IS(i.table[3 * out[1]], 0);
        DeleteObject(b);
    }
    {   // The bytes of a section of 32 bits, and only as many as there are.
        DWORD *px, *four = (DWORD *)end - 4;
        HBITMAP b = section(4, 4, 32, &px);
        for (int k = 0; k < 4; k++) four[k] = 0x55667788;
        IS(SetBitmapBits(b, 16, four), 16); IS(px[12], 0x55667788); IS(px[8], 0);
        IS(GetBitmapBits(b, 16, four), 16); IS(four[0], 0x55667788);
        DeleteObject(b);
        b = CreateBitmap(4, 4, 1, 32, NULL);
        IS(SetBitmapBits(b, 16, four), 16);
        HGDIOBJ old = SelectObject(dc, b); IS(GetPixel(dc, 0, 0), RGB(0x66, 0x77, 0x88)); IS(GetPixel(dc, 0, 1), 0);
        SelectObject(dc, old); DeleteObject(b);
    }
    {   // Pixels that nobody drew on stay, whatever the format's masks are, and have the colors that it says.
        DWORD *px;
        HBITMAP b = section(4, 4, 32, &px, { 0xFF, 0xFF00, 0xFF0000 });
        for (int k = 0; k < 16; k++) px[k] = 0xFF;
        HGDIOBJ old = SelectObject(dc, b);
        for (int k = 0; k < 3; k++) { SetPixel(dc, 0, 0, RGB(0, 0, 255)); IS(px[15], 0xFF); IS(px[12] & 0xFFFFFF, 0xFF0000); }
        IS(GetPixel(dc, 3, 0), RGB(255, 0, 0));
        SelectObject(dc, old); DeleteObject(b);
        WORD *w;
        b = section(4, 4, 16, &w, { 0xF00, 0xF0, 0xF });
        for (int k = 0; k < 16; k++) w[k] = 0xF00;
        old = SelectObject(dc, b); SetPixel(dc, 0, 0, RGB(0, 255, 0)); IS(w[15], 0xF00); IS(w[12], 0xF0); IS(GetPixel(dc, 3, 0), RGB(255, 0, 0));
        // Masks that no format of 16 bits has.
        struct { BITMAPINFOHEADER h; DWORD c[3]; } i = { { sizeof i.h, 4, 1, 1, 16, BI_BITFIELDS }, { 0xFFFFFFFF, 0, 0x80000000 } };
        WORD four[4] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
        StretchDIBits(dc, 0, 0, 4, 1, 0, 0, 4, 1, four, (BITMAPINFO *)&i, DIB_RGB_COLORS, SRCCOPY);
        SelectObject(dc, old); DeleteObject(b);
    }
    {   // HALFTONE: what is made smaller has the averages of the pixels that come together, and stays as it is otherwise.
        DWORD *px, *to;
        HBITMAP b = section(8, 8, 32, &px), c = section(8, 8, 32, &to);
        for (int k = 0; k < 64; k++) px[k] = k & 1 ? 0xFFFFFF : 0;
        HDC from = CreateCompatibleDC(NULL); HGDIOBJ old = SelectObject(dc, c), was = SelectObject(from, b);
        IS(SetStretchBltMode(dc, HALFTONE), BLACKONWHITE);
        CHECK(StretchBlt(dc, 0, 0, 4, 4, from, 0, 0, 8, 8, SRCCOPY)); IS(to[8 * 7] & 0xFFFFFF, 0x808080); IS(to[8 * 4 + 3] & 0xFFFFFF, 0x808080); IS(to[4] & 0xFFFFFF, 0);
        CHECK(StretchBlt(dc, 7, 7, -4, -4, from, 0, 0, 8, 8, SRCCOPY)); IS(to[12] & 0xFFFFFF, 0x808080);
        CHECK(StretchBlt(dc, 0, 0, 8, 4, from, 0, 0, 8, 8, SRCCOPY)); IS(to[56] & 0xFFFFFF, 0); IS(to[57] & 0xFFFFFF, 0xFFFFFF);
        CHECK(BitBlt(dc, 0, 0, 8, 8, from, 0, 0, SRCCOPY)); CHECK(!memcmp(to, px, 256));
        SetStretchBltMode(dc, COLORONCOLOR); CHECK(StretchBlt(dc, 0, 0, 4, 4, from, 0, 0, 8, 8, SRCCOPY)); IS(to[56] & 0xFFFFFF, 0);
        SetStretchBltMode(dc, BLACKONWHITE); SelectObject(dc, old); SelectObject(from, was); DeleteDC(from); DeleteObject(b); DeleteObject(c);
    }
    {   // Indexes stay too, also where the table has a color twice.
        BYTE *px;
        HBITMAP b = section(16, 16, 8, &px);
        HGDIOBJ old = SelectObject(dc, b);
        RGBQUAD q[256] = {};
        SetDIBColorTable(dc, 0, 256, q);
        for (int k = 0; k < 256; k++) px[k] = k;
        SetPixel(dc, 0, 0, 0);
        IS(px[100], 100); IS(px[200], 200);
        for (int k = 0; k < 256; k++) q[k].rgbRed = k;
        SetDIBColorTable(dc, 0, 256, q);
        struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } i = { { sizeof i.h, 16, 16, 1, 8 } };
        BYTE out[256];
        IS(GetDIBits(dc, b, 0, 16, out, (BITMAPINFO *)&i, DIB_RGB_COLORS), 16);
        IS(out[77], 77); IS(i.c[77].rgbRed, 77); IS(i.c[77].rgbBlue, 0);
        SelectObject(dc, old); DeleteObject(b);
    }
    {   // The same drawing gives the same picture on a section of any format as on one of 32 bits.
        DWORD *want, *px; BYTE *b24; WORD *b16;
        HBITMAP a = section(200, -100, 32, &want), b = section(200, 100, 24, &b24), c = section(200, -100, 32, &px, { 0xFF, 0xFF00, 0xFF0000 }), d = section(200, 100, 16, &b16, { 0xF800, 0x7E0, 0x1F });
        HGDIOBJ old = SelectObject(dc, a); draw_many(dc, true);
        SelectObject(dc, b); draw_many(dc, true);
        SelectObject(dc, c); draw_many(dc, true);
        int differ = 0, turned = 0, small = 0;
        for (int y = 0; y < 100; y++) for (int x = 0; x < 200; x++) {
            DWORD v = want[200 * (99 - y) + x] & 0xFFFFFF, r = px[200 * (99 - y) + x];
            BYTE *p = b24 + 600 * y + 3 * x;
            differ += v != (p[0] | p[1] << 8 | (DWORD)p[2] << 16);
            turned += v != ((r & 0xFF) << 16 | (r & 0xFF00) | (r >> 16 & 0xFF));
        }
        IS(differ, 0); IS(turned, 0);
        // Without letters, whose edges a format of 16 bits rounds twice.
        SelectObject(dc, a); draw_many(dc, false);
        SelectObject(dc, d); draw_many(dc, false);
        for (int y = 0; y < 100; y++) for (int x = 0; x < 200; x++) { DWORD v = want[200 * (99 - y) + x]; small += (v >> 8 & 0xF800) != (b16[200 * y + x] & 0xF800u) || (v >> 3 & 0x1F) != (b16[200 * y + x] & 0x1Fu); }
        IS(small, 0);
        // What the program writes itself is there for the next call.
        SelectObject(dc, b); memset(b24, 0x40, 600 * 100); SetPixel(dc, 0, 0, 0); IS(GetPixel(dc, 50, 50), RGB(0x40, 0x40, 0x40));
        SelectObject(dc, old); DeleteObject(a); DeleteObject(b); DeleteObject(c); DeleteObject(d);
        // And a small drawing on a large one doesn't wait for all of it.
        b = section(1024, 768, 24, &b24); SelectObject(dc, b);
        double t = ms(); for (int k = 0; k < 2000; k++) SetPixel(dc, k % 1000, 5, 255); t = ms() - t;
        if (t > 200) fail("2000 pixels on a section of 24 bits, ms", __LINE__, (long)t);
        SelectObject(dc, old); DeleteObject(b);
        b = section(640, 480, 24, &b24); SelectObject(dc, b);
        HBRUSH red = CreateSolidBrush(255); HGDIOBJ was = SelectObject(dc, red);
        t = ms(); CHECK(ExtFloodFill(dc, 5, 5, 0, FLOODFILLSURFACE)); t = ms() - t;
        SelectObject(dc, was); DeleteObject(red);
        IS(GetPixel(dc, 639, 479), 0xFF);
        if (t > 1000) fail("a flood fill on a section of 24 bits, ms", __LINE__, (long)t);
        SelectObject(dc, old); DeleteObject(b);
    }
    DeleteDC(dc); VirtualFree(guard, 0, MEM_RELEASE);
}
/// What DCs hold, and what goes when they let go of it.
static void selections() {
    HDC dc = CreateCompatibleDC(NULL), other = CreateCompatibleDC(NULL);
    HPEN p = CreatePen(PS_SOLID, 1, 255);
    HGDIOBJ old = SelectObject(dc, p); DeleteObject(p); IS(GetObjectType(p), OBJ_PEN);
    SelectObject(dc, old); IS(GetObjectType(p), 0);
    // Selected between SaveDC and RestoreDC.
    p = CreatePen(PS_SOLID, 1, 255);
    IS(SaveDC(dc), 1); SelectObject(dc, p); CHECK(RestoreDC(dc, -1)); CHECK(DeleteObject(p)); IS(GetObjectType(p), 0);
    // Selected before, and deleted while the saved state alone has it.
    p = CreatePen(PS_SOLID, 1, 255);
    SelectObject(dc, p); SaveDC(dc); SelectObject(dc, old); DeleteObject(p); IS(GetObjectType(p), OBJ_PEN);
    RestoreDC(dc, -1); CHECK(GetCurrentObject(dc, OBJ_PEN) == p); IS(GetObjectType(p), OBJ_PEN);
    SelectObject(dc, old); IS(GetObjectType(p), 0);
    // Two states thrown away at once, and a DC that goes with one.
    p = CreatePen(PS_SOLID, 1, 255);
    SaveDC(dc); SelectObject(dc, p); SaveDC(dc); SaveDC(dc); RestoreDC(dc, 1); DeleteObject(p); IS(GetObjectType(p), 0);
    p = CreatePen(PS_SOLID, 1, 255);
    HDC third = CreateCompatibleDC(NULL); SelectObject(third, p); SaveDC(third); DeleteObject(p); DeleteDC(third); IS(GetObjectType(p), 0);
    // A bitmap is in one DC at a time.
    HBITMAP b = CreateBitmap(10, 10, 1, 32, NULL);
    SaveDC(dc); SelectObject(dc, b); CHECK(!SelectObject(other, b)); RestoreDC(dc, -1);
    HGDIOBJ was = SelectObject(other, b); CHECK(was); SelectObject(other, was);
    HGDIOBJ first = SelectObject(dc, b); SaveDC(dc); SelectObject(dc, first); RestoreDC(dc, -1); CHECK(GetCurrentObject(dc, OBJ_BITMAP) == b); CHECK(!SelectObject(other, b));
    SelectObject(dc, first); CHECK(DeleteObject(b)); IS(GetObjectType(b), 0);
    // The handle of what is gone isn't the next one's.
    p = CreatePen(PS_SOLID, 1, 255); DeleteObject(p); HPEN q = CreatePen(PS_SOLID, 1, 255); CHECK(p != q); DeleteObject(p); IS(GetObjectType(q), OBJ_PEN); DeleteObject(q);
    // Many rounds, none of which leaves anything.
    PROCESS_MEMORY_COUNTERS before = {}, after = {};
    for (int round = 0; round < 2; round++) {
        for (int k = 0; k < 3000; k++) {
            HBITMAP m = CreateBitmap(100, 100, 1, 32, NULL); HFONT f = CreateFontA(-20, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "Arial");
            SaveDC(dc); SelectObject(dc, m); SelectObject(dc, f); PatBlt(dc, 0, 0, 100, 100, WHITENESS); RestoreDC(dc, -1); DeleteObject(m); DeleteObject(f);
        }
        GetProcessMemoryInfo(GetCurrentProcess(), round ? &after : &before, sizeof before);
    }
    if (after.WorkingSetSize > before.WorkingSetSize + (30 << 20)) fail("bytes that selected objects left", __LINE__, (long)(after.WorkingSetSize - before.WorkingSetSize));
    DeleteDC(dc); DeleteDC(other);
}
/// Icons and cursors: those that programs share, and those that are their own.
static void icons() {
    std::string copy = "icons.exe";
    CHECK(CopyFileA(self.c_str(), copy.c_str(), FALSE));
    // A picture of 32 by 32 pixels, all of one color, as an icon's resource and a cursor's, whose hot spot comes first.
    struct { WORD x, y; BITMAPINFOHEADER h; DWORD px[32 * 32], mask[32]; } image = { 3, 4, { sizeof(BITMAPINFOHEADER), 32, 64, 1, 32 } };
    for (DWORD &p : image.px) p = 0xFF336699;
#pragma pack(push, 2)
    struct { WORD zero, kind, n; union { struct { BYTE w, h, colors, zero; } icon; struct { WORD w, h; } cursor; } size; WORD planes, bits; DWORD bytes; WORD id; } group = { 0, 1, 1, { { 32, 32, 0, 0 } }, 1, 32, sizeof image - 4, 1 };
#pragma pack(pop)
    HANDLE u = BeginUpdateResourceA(copy.c_str(), FALSE);
    CHECK(UpdateResourceA(u, RT_ICON, MAKEINTRESOURCEA(1), 0x409, &image.h, sizeof image - 4));
    CHECK(UpdateResourceA(u, RT_GROUP_ICON, MAKEINTRESOURCEA(6), 0x409, &group, sizeof group));
    CHECK(UpdateResourceA(u, RT_GROUP_ICON, "NAMED", 0x409, &group, sizeof group));
    group.kind = 2; group.size.cursor = { 32, 64 }; group.bytes = sizeof image; group.id = 2;
    CHECK(UpdateResourceA(u, RT_CURSOR, MAKEINTRESOURCEA(2), 0x409, &image, sizeof image));
    CHECK(UpdateResourceA(u, RT_GROUP_CURSOR, MAKEINTRESOURCEA(5), 0x409, &group, sizeof group));
    CHECK(EndUpdateResourceA(u, FALSE));
    HMODULE m = LoadLibraryExA(copy.c_str(), NULL, LOAD_LIBRARY_AS_DATAFILE);
    CHECK(m);
    ICONINFO info = {};
    HCURSOR c = LoadCursorA(m, MAKEINTRESOURCEA(5)); CHECK(c && c == LoadCursorW(m, MAKEINTRESOURCEW(5)));
    CHECK(DestroyCursor(c)); CHECK(GetIconInfo(c, &info)); IS(info.xHotspot, 3); IS(info.yHotspot, 4); DeleteObject(info.hbmColor); DeleteObject(info.hbmMask);
    HICON i = LoadIconA(m, MAKEINTRESOURCEA(6)), n = LoadIconA(m, "NAMED");
    CHECK(i && (HANDLE)i != (HANDLE)c && i == LoadIconA(m, MAKEINTRESOURCEA(6)) && n && n != i && n == LoadIconW(m, L"NAMED"));
    CHECK(LoadImageA(m, MAKEINTRESOURCEA(6), IMAGE_ICON, 16, 16, LR_SHARED) == LoadImageA(m, MAKEINTRESOURCEA(6), IMAGE_ICON, 16, 16, LR_SHARED));
    // One of the program's own goes when it says so.
    HICON own = (HICON)LoadImageA(m, MAKEINTRESOURCEA(6), IMAGE_ICON, 32, 32, 0), second = (HICON)LoadImageA(m, MAKEINTRESOURCEA(6), IMAGE_ICON, 32, 32, 0);
    CHECK(own && second && own != second && own != i);
    CHECK(DestroyIcon(own)); FAILS(GetIconInfo(own, &info), ERROR_INVALID_CURSOR_HANDLE); CHECK(GetIconInfo(second, &info)); DeleteObject(info.hbmColor); DeleteObject(info.hbmMask); CHECK(DestroyIcon(second));
    FreeLibrary(m); DeleteFileA(copy.c_str());

    // Half clear white on black is grey, and GetIconInfo gives the white back.
    HBITMAP mask = CreateBitmap(4, 4, 1, 1, NULL); DWORD *px, half[16];
    for (DWORD &p : half) p = 0x80FFFFFF;
    HBITMAP color = CreateBitmap(4, 4, 1, 32, half), b = section(4, 4, 32, &px);
    info = { TRUE, 0, 0, mask, color };
    HICON h = CreateIconIndirect(&info); CHECK(h);
    HDC dc = CreateCompatibleDC(NULL); HGDIOBJ old = SelectObject(dc, b);
    CHECK(DrawIconEx(dc, 0, 0, h, 4, 4, 0, NULL, DI_NORMAL)); IS(px[5] & 0xFFFFFF, 0x808080);
    ICONINFO got = {}; CHECK(GetIconInfo(h, &got)); DWORD back[16] = {}; IS(GetBitmapBits(got.hbmColor, sizeof back, back), 64); IS(back[5], 0x80FFFFFF);
    DeleteObject(got.hbmColor); DeleteObject(got.hbmMask); DestroyIcon(h); DeleteObject(mask); DeleteObject(color);
    SelectObject(dc, old); DeleteObject(b); DeleteDC(dc);
}
/// What a DC says of its display, its colors and its font.
static int CALLBACK a_profile(LPWSTR name, LPARAM to) { *(std::wstring *)to = name; return 7; }
static void capabilities() {
    HDC dc = CreateCompatibleDC(NULL);
    DEVMODEW mode = {}; mode.dmSize = sizeof mode;
    CHECK(EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &mode)); IS(GetDeviceCaps(dc, VREFRESH), mode.dmDisplayFrequency);
    IS(GetDeviceCaps(dc, COLORMGMTCAPS), CM_GAMMA_RAMP);
    // The profile: a file that is there.
    DWORD n = 0; WCHAR path[MAX_PATH] = {}; char narrow[MAX_PATH] = {};
    CHECK(GetICMProfileW(dc, &n, NULL)); CHECK(n > 10 && n < MAX_PATH);
    DWORD less = n - 1; FAILS(GetICMProfileW(dc, &less, path), ERROR_INSUFFICIENT_BUFFER); IS(less, n);
    less = MAX_PATH; CHECK(GetICMProfileW(dc, &less, path)); IS(less, n); IS(wcslen(path), n - 1);
    less = MAX_PATH; CHECK(GetICMProfileA(dc, &less, narrow)); IS(strlen(narrow), n - 1);
    FILE *f = _wfopen(path, L"rb"); CHECK(f); BYTE head[128] = {};
    if (f) { IS(fread(head, 1, 128, f), 128); fseek(f, 0, SEEK_END); IS(ftell(f), head[0] << 24 | head[1] << 16 | head[2] << 8 | head[3]); fclose(f); }
    CHECK(!memcmp(head + 36, "acsp", 4)); CHECK(!memcmp(head + 16, "RGB ", 4));
    std::wstring name; IS(EnumICMProfilesW(dc, a_profile, (LPARAM)&name), 7); CHECK(name == path);
    IS(SetICMMode(dc, ICM_QUERY), ICM_OFF); CHECK(SetICMMode(dc, ICM_ON)); IS(SetICMMode(dc, ICM_QUERY), ICM_ON); CHECK(SetICMMode(dc, ICM_OFF)); IS(SetICMMode(dc, ICM_QUERY), ICM_OFF);
    // The characters of a font are its own.
    HFONT arial = CreateFontA(-20, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "Arial"); HGDIOBJ old = SelectObject(dc, arial);
    DWORD size = GetFontUnicodeRanges(dc, NULL); std::vector<BYTE> room(size + 4, 0xEE); GLYPHSET *g = (GLYPHSET *)room.data();
    IS(GetFontUnicodeRanges(dc, g), size); IS(g->cbThis, size); IS(room[size], 0xEE); IS(size, 16 + 4 * g->cRanges);
    DWORD total = 0; bool latin = false, han = false; int missing = 0;
    for (DWORD k = 0; k < g->cRanges; k++) {
        WCRANGE r = g->ranges[k]; total += r.cGlyphs; WCHAR ends[2] = { r.wcLow, (WCHAR)(r.wcLow + r.cGlyphs - 1) }; WORD glyphs[2];
        GetGlyphIndicesW(dc, ends, 2, glyphs, GGI_MARK_NONEXISTING_GLYPHS); missing += glyphs[0] == 0xFFFF || glyphs[1] == 0xFFFF;
        latin |= r.wcLow <= 'A' && 'A' < r.wcLow + r.cGlyphs; han |= r.wcLow <= 0x4E00 && 0x4E00 < r.wcLow + r.cGlyphs;
    }
    IS(total, g->cGlyphsSupported); IS(missing, 0); CHECK(latin && !han);
    // Arial has Arabic and Hebrew letters.
    IS(GetFontLanguageInfo(dc) & (GCP_REORDER | GCP_GLYPHSHAPE), GCP_REORDER | GCP_GLYPHSHAPE); IS(GetFontLanguageInfo(NULL), GCP_ERROR);
    SelectObject(dc, old); DeleteObject(arial); DeleteDC(dc);
}
/// Regions against pictures of them.
static void regions() {
    enum { W = 40, H = 40 };
    static BYTE a[H][W], b[H][W];
    unsigned seed = 12345;
    auto next = [&](int n) { seed = seed * 1103515245 + 12345; return (int)((seed >> 16) % n); };
    HRGN x = CreateRectRgn(0, 0, 0, 0), y = CreateRectRgn(0, 0, 0, 0);
    memset(a, 0, sizeof a);
    auto rects = [&](HRGN r, std::vector<RECT> &to) {
        std::vector<char> data(GetRegionData(r, 0, NULL)); RGNDATA *d = (RGNDATA *)data.data();
        GetRegionData(r, data.size(), d); to.assign((RECT *)d->Buffer, (RECT *)d->Buffer + d->rdh.nCount);
    };
    int wrong = 0, bad_order = 0, bad_kind = 0, other = 0;
    for (int round = 0; round < 3000; round++) {
        memset(b, 0, sizeof b); SetRectRgn(y, 0, 0, 0, 0);
        for (int n = next(4) + 1; n; n--) {
            int l = next(W), t = next(H), r = l + 1 + next(W - l), u = t + 1 + next(H - t);
            HRGN one = CreateRectRgn(l, t, r, u); CombineRgn(y, y, one, RGN_OR); DeleteObject(one);
            for (int j = t; j < u; j++) for (int i = l; i < r; i++) b[j][i] = 1;
        }
        static const int modes[] = { RGN_AND, RGN_OR, RGN_XOR, RGN_DIFF, RGN_OR, RGN_XOR };
        int mode = modes[next(6)], got = CombineRgn(x, x, y, mode), pixels = 0;
        for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { bool p = a[j][i], q = b[j][i]; a[j][i] = mode == RGN_AND ? p && q : mode == RGN_OR ? p || q : mode == RGN_XOR ? p != q : p && !q; pixels += a[j][i]; }
        std::vector<RECT> list; rects(x, list);
        static BYTE c[H][W]; memset(c, 0, sizeof c); int area = 0;
        for (size_t k = 0; k < list.size(); k++) {
            RECT r = list[k]; area += (r.right - r.left) * (r.bottom - r.top);
            for (int j = r.top; j < r.bottom; j++) for (int i = r.left; i < r.right; i++) c[j][i] = 1;
            // In bands: from the top down, and from left to right with something between.
            if (k) { RECT s = list[k - 1]; if (!(r.top == s.top ? r.bottom == s.bottom && r.left > s.right : r.top >= s.bottom)) bad_order++; }
        }
        wrong += memcmp(a, c, sizeof a) != 0 || area != pixels;
        bad_kind += got != (list.empty() ? NULLREGION : list.size() == 1 ? SIMPLEREGION : COMPLEXREGION);
        // The same pixels, row by row and as one list, are an equal region.
        if (round % 50 == 0) {
            std::vector<char> data(sizeof(RGNDATAHEADER)); int n = 0;
            for (int j = H - 1; j >= 0; j--) for (int i = 0; i < W; i++) if (a[j][i]) { RECT r = { i, j, i + 1, j + 1 }; data.insert(data.end(), (char *)&r, (char *)(&r + 1)); n++; }
            RGNDATAHEADER h = { sizeof h, RDH_RECTANGLES, (DWORD)n, (DWORD)(16 * n), { 0, 0, W, H } }; memcpy(data.data(), &h, sizeof h);
            if (n) { HRGN z = ExtCreateRegion(NULL, data.size(), (RGNDATA *)data.data()); other += !z || !EqualRgn(x, z); DeleteObject(z); }
        }
    }
    IS(wrong, 0); IS(bad_order, 0); IS(bad_kind, 0); IS(other, 0);
    // A window's shape made from a picture: thousands of rectangles.
    int n = 5000;
    std::vector<char> data(sizeof(RGNDATAHEADER) + 16 * n); RGNDATAHEADER h = { sizeof h, RDH_RECTANGLES, (DWORD)n, (DWORD)(16 * n), { 0, 0, 0, 0 } }; memcpy(data.data(), &h, sizeof h);
    RECT *r = (RECT *)(data.data() + sizeof h);
    for (int k = 0; k < n; k++) { int row = k / 4; r[k] = { k % 4 * 50 + row % 7, row, k % 4 * 50 + 30 + row % 5, row + 1 }; }
    double t = ms(); HRGN z = ExtCreateRegion(NULL, data.size(), (RGNDATA *)data.data()); t = ms() - t;
    CHECK(z && GetRegionData(z, 0, NULL) == data.size());
    if (t > 100) fail("a region of 5000 rectangles, ms", __LINE__, (long)t);
    SetRectRgn(y, 0, 0, 0, 0);
    t = ms(); for (int k = 0; k < n; k++) { HRGN one = CreateRectRgnIndirect(r + k); CombineRgn(y, y, one, RGN_OR); DeleteObject(one); } t = ms() - t;
    CHECK(EqualRgn(y, z));
    if (t > 1500) fail("5000 rectangles one after the other, ms", __LINE__, (long)t);
    DeleteObject(x); DeleteObject(y); DeleteObject(z);
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    char t[MAX_PATH];
    GetModuleFileNameA(NULL, t, sizeof t);
    self = t;
    std::string what = argv[1];
    setvbuf(stdout, NULL, _IONBF, 0);
    if (what == "service") { SERVICE_TABLE_ENTRYA e[] = { { (LPSTR)"MastTest", service_main }, { NULL, NULL } }; return StartServiceCtrlDispatcherA(e) ? 0 : 1; }
    if (what == "busy") { DWORD until = GetTickCount() + 300; volatile unsigned n = 0; while (GetTickCount() < until) n++; return 0; }
    static const struct { const char *name; void (*run)(); } parts[] = {
        { "power", power }, { "sleeps", sleeps }, { "atoms", atoms }, { "contexts", contexts }, { "resources", resources }, { "volumes", volumes }, { "companions", companions }, { "loader_lock", loader_lock },
        { "memory", memory }, { "process", process }, { "texts", texts }, { "paths", paths }, { "pool", pool }, { "crypto", crypto },
        { "trustees", trustees }, { "services", services }, { "credentials", credentials }, { "registry", registry }, { "adapters", adapters },
        { "images", images }, { "shell", shell }, { "network", network }, { "windows", windows }, { "drawing", drawing }, { "glyphs", glyphs },
        { "old_metafiles", old_metafiles }, { "dde", dde }, { "barriers", barriers }, { "shown", shown }, { "small", small }, { "processors", processors }, { "sets", sets }, { "messages", messages }, { "settings", settings },
        { "sections", sections }, { "selections", selections }, { "icons", icons }, { "regions", regions }, { "capabilities", capabilities },
    };
    for (auto &p : parts) if (what == p.name) { p.run(); printf("%s: done, %d failed\n", p.name, failures); return failures != 0; }
    return 2;
}
