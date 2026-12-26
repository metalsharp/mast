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
#include <iphlpapi.h>
#include <icmpapi.h>
#include <powrprof.h>
#include <psapi.h>
#include <aclapi.h>
#include <wincred.h>
#include <wincrypt.h>
#include <dbghelp.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <avrt.h>
#include <ddeml.h>
#include <stdio.h>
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
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    DWORD page = si.dwPageSize;
    char *p = (char *)VirtualAlloc(NULL, 4 * page, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE);
    CHECK(p != NULL);
    if (p) {
        p[page + 5] = 1;
        p[3 * page] = 2;
        void *at[8]; ULONG_PTR n = 8; ULONG each = 0;
        IS(GetWriteWatch(WRITE_WATCH_FLAG_RESET, p, 4 * page, at, &n, &each), 0);
        CHECK(n >= 2);
        IS(each, page);
        IS(ResetWriteWatch(p, 4 * page), 0);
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

static void process() {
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

static void shell() {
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
            CHECK(pPdhAddEnglishCounterW(q, L"nothing", 0, &none) != 0);
            IS(pPdhCollectQueryData(q), 0);
            IS((DWORD)pPdhGetFormattedCounterValue(c, 0x200, NULL, &r), 0xC0000BC6);
            Sleep(300);
            IS(pPdhCollectQueryData(q), 0);
            IS(pPdhGetFormattedCounterValue(c, 0x200, NULL, &r), 0);
            CHECK(r.st <= 1 && r.v >= 0 && r.v <= 100);
            IS(pPdhGetFormattedCounterValue(d, 0x200, NULL, &r), 0);
            CHECK(r.v > 1);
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

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    char t[MAX_PATH];
    GetModuleFileNameA(NULL, t, sizeof t);
    self = t;
    std::string what = argv[1];
    setvbuf(stdout, NULL, _IONBF, 0);
    if (what == "service") { SERVICE_TABLE_ENTRYA e[] = { { (LPSTR)"MastTest", service_main }, { NULL, NULL } }; return StartServiceCtrlDispatcherA(e) ? 0 : 1; }
    static const struct { const char *name; void (*run)(); } parts[] = {
        { "power", power }, { "atoms", atoms }, { "contexts", contexts }, { "resources", resources }, { "volumes", volumes }, { "companions", companions }, { "loader_lock", loader_lock },
        { "memory", memory }, { "process", process }, { "texts", texts }, { "paths", paths }, { "pool", pool }, { "crypto", crypto },
        { "trustees", trustees }, { "services", services }, { "credentials", credentials }, { "registry", registry },
        { "images", images }, { "shell", shell }, { "network", network }, { "windows", windows }, { "drawing", drawing }, { "glyphs", glyphs },
        { "old_metafiles", old_metafiles }, { "dde", dde }, { "barriers", barriers }, { "shown", shown }, { "small", small },
    };
    for (auto &p : parts) if (what == p.name) { p.run(); printf("%s: done, %d failed\n", p.name, failures); return failures != 0; }
    return 2;
}
