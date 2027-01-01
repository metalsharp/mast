// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Small DLLs that programs name and rarely call: each loads, has its functions, and says what is so.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("  %d: %s, error %lu\n", __LINE__, #x, GetLastError()); } } while (0)
static int checks, failed;
static void *f(const char *dll, const char *name) {
    HMODULE m = LoadLibraryA(dll);
    void *p = m ? (void *)GetProcAddress(m, name) : 0;
    checks++;
    if (!p) { failed++; printf("  %s has no %s\n", dll, (ULONG_PTR)name < 0x10000 ? "such number" : name); ExitProcess(1); }
    return p;
}
// Calls FUNCTION of DLL as RESULT (WINAPI *)(...).
#define CALL(dll, result, name, types, ...) (((result (WINAPI *) types)f(dll, #name))(__VA_ARGS__))
#define ERR(e, call) (SetLastError(0), !(call) && GetLastError() == (DWORD)(e))
#define BAD ((HANDLE)(LONG_PTR)-1)

#pragma pack(push, 4)
typedef struct { BYTE *stream; UINT length; BOOL dynamic; } Octets;
typedef struct { UINT count; UINT *ids; } Oid;
typedef struct { BYTE type; union { LONG number; ULARGE_INTEGER counter; Octets octets; Oid oid; } value; } Any;
typedef struct { Oid name; Any value; } Bind;
typedef struct { Bind *list; UINT count; } List;
#pragma pack(pop)

static void snmp(void) {
    const char *d = "snmpapi.dll";
    CHECK(sizeof(Bind) == (sizeof(void *) == 8 ? 32 : 24));
    UINT a[] = {1, 3, 6, 1}, b[] = {1, 3, 7}, many[128];
    Oid x = {4, a}, y = {3, b}, z = {0, 0}, big = {128, many};
    int (WINAPI *cmp)(Oid *, Oid *) = f(d, "SnmpUtilOidCmp"), (WINAPI *ncmp)(Oid *, Oid *, UINT) = f(d, "SnmpUtilOidNCmp");
    int (WINAPI *cpy)(Oid *, Oid *) = f(d, "SnmpUtilOidCpy"), (WINAPI *append)(Oid *, Oid *) = f(d, "SnmpUtilOidAppend");
    void (WINAPI *drop)(Oid *) = f(d, "SnmpUtilOidFree");
    const char *(WINAPI *text)(Oid *) = f(d, "SnmpUtilOidToA");
    CHECK(cmp(&x, &y) < 0 && cmp(&y, &x) > 0 && cmp(&x, &x) == 0 && ncmp(&x, &y, 2) == 0 && ncmp(&x, &y, 3) < 0 && cmp(&x, &z) > 0);
    CHECK(cpy(&z, &x) && z.count == 4 && z.ids != a && append(&z, &y) && z.count == 7 && z.ids[6] == 7);
    CHECK(!strcmp(text(&z), "1.3.6.1.1.3.7") && ERR(12, append(&z, &big)) && z.count == 7);
    drop(&z);
    CHECK(z.count == 0 && z.ids == 0 && !strcmp(text(&z), "<null oid>") && !strcmp(text(0), "<null oid>"));
    for (int i = 0; i < 128; i++) many[i] = 1000000;
    CHECK(strlen(text(&big)) == 256 && !strcmp(text(&big) + 253, "..."));
    Octets p = {(BYTE *)"abc", 3, 0}, q = {(BYTE *)"abd", 3, 0}, r;
    CHECK(CALL(d, int, SnmpUtilOctetsCmp, (Octets *, Octets *), &p, &q) < 0 && CALL(d, int, SnmpUtilOctetsNCmp, (Octets *, Octets *, UINT), &p, &q, 2) == 0);
    CHECK(CALL(d, int, SnmpUtilOctetsCpy, (Octets *, Octets *), &r, &p) && r.dynamic && r.length == 3 && !memcmp(r.stream, "abc", 3) && r.stream != p.stream);
    CALL(d, void, SnmpUtilOctetsFree, (Octets *), &r);
    CHECK(!r.stream && !r.length);
    Bind binds[3] = {{{4, a}, {4, {.octets = {(BYTE *)"abc", 3, 0}}}}, {{3, b}, {0x46, {.counter = {.QuadPart = 0x123456789ABCull}}}}, {{4, a}, {6, {.oid = {3, b}}}}};
    List from = {binds, 3}, to = {0, 0};
    CHECK(CALL(d, int, SnmpUtilVarBindListCpy, (List *, List *), &to, &from) && to.count == 3 && to.list != binds);
    CHECK(!memcmp(to.list[0].value.value.octets.stream, "abc", 3) && to.list[1].value.value.counter.QuadPart == 0x123456789ABCull);
    CHECK(to.list[2].value.type == 6 && to.list[2].value.value.oid.count == 3 && to.list[2].value.value.oid.ids[2] == 7 && to.list[2].name.ids != a);
    CALL(d, void, SnmpUtilVarBindListFree, (List *), &to);
    CHECK(!to.list && !to.count);
    BYTE *m = CALL(d, BYTE *, SnmpUtilMemAlloc, (UINT), 16);
    CHECK(m && !m[15]);
    m[15] = 5; m = CALL(d, BYTE *, SnmpUtilMemReAlloc, (void *, UINT), m, 4000);
    CHECK(m && m[15] == 5);
    CALL(d, void, SnmpUtilMemFree, (void *), m);
    CHECK(CALL(d, DWORD, SnmpSvcGetUptime, (void)) > 0);
    ((void (*)(int, const char *, ...))f(d, "SnmpUtilDbgPrint"))(1, "%d %d", 1, 2);
}

// What Adobe AIR's runtime (Brawlhalla) imports: msi.dll's number 84, urlmon.dll's CopyStgMedium and mscms.dll.
typedef struct { IUnknownVtbl *v; LONG refs; } Counted;
static HRESULT WINAPI counted_query(IUnknown *u, REFIID r, void **o) { (void)u; (void)r; *o = 0; return E_NOINTERFACE; }
static ULONG WINAPI counted_add(IUnknown *u) { return ++((Counted *)u)->refs; }
static ULONG WINAPI counted_release(IUnknown *u) { return --((Counted *)u)->refs; }
static IUnknownVtbl counted_table = {counted_query, counted_add, counted_release};
typedef struct { DWORD type; void *data; DWORD size; } Profile;
static void air(void) {
    const WCHAR *product = L"{00000000-0000-0000-0000-000000000001}";
    UINT (WINAPI *missing)(LPCWSTR, LPCWSTR, int) = f("msi.dll", (const char *)84);
    CHECK(missing == f("msi.dll", "MsiInstallMissingComponentW") && f("msi.dll", (const char *)83) == f("msi.dll", "MsiInstallMissingComponentA"));
    CHECK(missing(product, L"{00000000-0000-0000-0000-000000000002}", 3) == 1605);
    CHECK(CALL("msi.dll", UINT, MsiInstallMissingFileW, (LPCWSTR, LPCWSTR), product, L"a.dll") == 1605 && f("msi.dll", (const char *)86) == f("msi.dll", "MsiInstallMissingFileW"));

    HRESULT (WINAPI *copy)(const STGMEDIUM *, STGMEDIUM *) = f("urlmon.dll", "CopyStgMedium");
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, 5);
    memcpy(GlobalLock(g), "abcd", 5);
    GlobalUnlock(g);
    Counted owner = {&counted_table, 1};
    STGMEDIUM a = {0}, b = {0};
    a.tymed = TYMED_HGLOBAL; a.hGlobal = g; a.pUnkForRelease = (IUnknown *)&owner;
    CHECK(copy(&a, &b) == S_OK && b.tymed == TYMED_HGLOBAL && b.hGlobal && b.hGlobal != g && b.pUnkForRelease == (IUnknown *)&owner && owner.refs == 2);
    CHECK(GlobalSize(b.hGlobal) >= 5 && !strcmp(GlobalLock(b.hGlobal), "abcd"));
    GlobalUnlock(b.hGlobal);
    GlobalFree(b.hGlobal); b.hGlobal = 0;
    ReleaseStgMedium(&b);
    CHECK(owner.refs == 1);
    a.tymed = TYMED_FILE; a.lpszFileName = (LPOLESTR)L"C:\\a.txt"; a.pUnkForRelease = 0;
    CHECK(copy(&a, &b) == S_OK && b.tymed == TYMED_FILE && b.lpszFileName != a.lpszFileName && !lstrcmpW(b.lpszFileName, L"C:\\a.txt") && !b.pUnkForRelease);
    CoTaskMemFree(b.lpszFileName);
    a.tymed = TYMED_ISTREAM; a.pstm = (IStream *)&owner;
    CHECK(copy(&a, &b) == S_OK && b.pstm == (IStream *)&owner && owner.refs == 2);
    CHECK(copy(0, &b) == E_POINTER && copy(&a, 0) == E_POINTER);

    const char *d = "mscms.dll";
    Profile srgb = {1, L"sRGB Color Space Profile.icm", sizeof L"sRGB Color Space Profile.icm"};
    HANDLE p = CALL(d, HANDLE, OpenColorProfileW, (Profile *, DWORD, DWORD, DWORD), &srgb, 1, 1, 3);
    CHECK(p && ERR(87, CALL(d, HANDLE, OpenColorProfileW, (Profile *, DWORD, DWORD, DWORD), 0, 1, 1, 3)));
    LOGCOLORSPACEW space = {0x50534F43, 0x400, sizeof space, LCS_sRGB, LCS_GM_IMAGES};
    HANDLE t = CALL(d, HANDLE, CreateColorTransformW, (LOGCOLORSPACEW *, HANDLE, HANDLE, DWORD), &space, p, 0, 0);
    CHECK(t && ERR(87, CALL(d, HANDLE, CreateColorTransformW, (LOGCOLORSPACEW *, HANDLE, HANDLE, DWORD), &space, 0, 0, 0)));
    BOOL (WINAPI *translate)(HANDLE, void *, DWORD, DWORD, DWORD, DWORD, void *, DWORD, DWORD, void *, LPARAM) = f(d, "TranslateBitmapBits");
    BYTE quads[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, out[16] = {0};
    // BM_xRGBQUADS 8 to BM_BGRTRIPLETS 4: two pixels of the first row of two, each row padded to 8 bytes.
    CHECK(translate(t, quads, 8, 2, 2, 8, out, 4, 8, 0, 0) && !memcmp(out, "\3\2\1\7\6\5\0\0\13\12\11\17\16\15", 14));
    memset(out, 0, sizeof out);
    // To BM_xBGRQUADS 0x10 with a stride of its own, and the fourth byte kept.
    CHECK(translate(t, quads, 8, 1, 2, 8, out, 0x10, 4, 0, 0) && !memcmp(out, "\3\2\1\4\13\12\11\14", 8));
    CHECK(ERR(87, translate(t, quads, 0x201, 1, 1, 0, out, 8, 0, 0, 0)) && ERR(6, translate(p, quads, 8, 1, 1, 0, out, 8, 0, 0, 0)));
    CHECK(CALL(d, BOOL, DeleteColorTransform, (HANDLE), t) && CALL(d, BOOL, CloseColorProfile, (HANDLE), p));
    CHECK(ERR(6, CALL(d, BOOL, CloseColorProfile, (HANDLE), p)));
}

int main(void) {
    DWORD n, m; HANDLE h; HRESULT e; WCHAR w[300]; void *p;
    // Drivers: the file first, then that there is no such device. A 32-bit program can't install one on a 64-bit Windows.
    BOOL re = 7;
    DWORD wow = sizeof(void *) == 4 ? 0xE0000235 : 0;
    CHECK(ERR(wow ? wow : 2, CALL("newdev.dll", BOOL, UpdateDriverForPlugAndPlayDevicesW, (HWND, LPCWSTR, LPCWSTR, DWORD, BOOL *), 0, L"USB\\X", L"C:\\none.inf", 0, &re)));
    CHECK(ERR(wow ? wow : 0xE000020B, CALL("newdev.dll", BOOL, UpdateDriverForPlugAndPlayDevicesA, (HWND, LPCSTR, LPCSTR, DWORD, BOOL *), 0, "USB\\X", "C:\\windows\\system32\\kernel32.dll", 1, &re)));
    CHECK(ERR(wow ? wow : 1004, CALL("newdev.dll", BOOL, DiInstallDriverW, (HWND, LPCWSTR, DWORD, BOOL *), 0, L"C:\\none.inf", 1, &re)));
    CHECK(ERR(wow ? wow : 2, CALL("newdev.dll", BOOL, DiInstallDriverA, (HWND, LPCSTR, DWORD, BOOL *), 0, "C:\\none.inf", 2, 0)));
    CHECK(wow || re == 0);

    LPVOID context = 0, session = 0; int result = -1;
    CHECK(CALL("amsi.dll", HRESULT, AmsiInitialize, (LPCWSTR, void **), 0, &context) == E_INVALIDARG);
    CHECK(CALL("amsi.dll", HRESULT, AmsiInitialize, (LPCWSTR, void **), L"test", &context) == S_OK && context);
    CHECK(CALL("amsi.dll", HRESULT, AmsiOpenSession, (void *, void **), context, &session) == S_OK && session);
    CHECK(CALL("amsi.dll", HRESULT, AmsiScanString, (void *, LPCWSTR, LPCWSTR, void *, int *), context, L"text", L"name", session, &result) == S_OK && result == 1);
    CHECK(CALL("amsi.dll", HRESULT, AmsiScanBuffer, (void *, void *, ULONG, LPCWSTR, void *, int *), context, w, 0, L"name", session, &result) == E_INVALIDARG);
    CALL("amsi.dll", void, AmsiCloseSession, (void *, void *), context, session);
    CALL("amsi.dll", void, AmsiUninitialize, (void *), context);

    CALL("dhcpcsvc6.dll", void, Dhcpv6CApiInitialize, (DWORD *), &n);
    struct { ULONG count; void *at; } none = {0, 0}; n = sizeof w;
    CHECK(CALL("dhcpcsvc6.dll", DWORD, Dhcpv6RequestParams, (BOOL, void *, LPWSTR, void *, __typeof__(none), BYTE *, DWORD *), 0, 0, L"{00000000-0000-0000-0000-000000000000}", 0, none, (BYTE *)w, &n) == 2);
    CHECK(CALL("dhcpcsvc6.dll", DWORD, Dhcpv6RequestParams, (BOOL, void *, LPWSTR, void *, __typeof__(none), BYTE *, DWORD *), 0, 0, L"x", 0, none, (BYTE *)w, &n) == 123);
    CHECK(CALL("dhcpcsvc6.dll", DWORD, Dhcpv6RequestParams, (BOOL, void *, LPWSTR, void *, __typeof__(none), BYTE *, DWORD *), 0, 0, 0, 0, none, (BYTE *)w, &n) == 87);
    CALL("dhcpcsvc6.dll", void, Dhcpv6CApiCleanup, (void));

    // Filters. The letter of a volume is found by the device's name and by its own.
    CHECK(CALL("fltlib.dll", HRESULT, FilterLoad, (LPCWSTR), L"none") == (HRESULT)0x80070002);
    n = 5; h = 0;
    CHECK(CALL("fltlib.dll", HRESULT, FilterFindFirst, (int, void *, DWORD, DWORD *, HANDLE *), 0, w, sizeof w, &n, &h) == (HRESULT)0x80070103 && n == 0 && h == BAD);
    CHECK(CALL("fltlib.dll", HRESULT, FilterConnectCommunicationPort, (LPCWSTR, DWORD, void *, WORD, void *, HANDLE *), L"\\port", 0, 0, 0, 0, &h) == (HRESULT)0x80070002);
    HRESULT (WINAPI *dos)(LPCWSTR, LPWSTR, DWORD) = f("fltlib.dll", "FilterGetDosName");
    WCHAR device[300], volume[300], name[8];
    CHECK(QueryDosDeviceW(L"C:", device, 300) && dos(device, name, 8) == S_OK && !lstrcmpW(name, L"C:"));
    CHECK(GetVolumeNameForVolumeMountPointW(L"C:\\", volume, 300));
    name[0] = 0; volume[1] = '?';
    CHECK(dos(volume, name, 8) == S_OK && !lstrcmpW(name, L"C:"));
    CHECK(dos(L"\\Device\\None", name, 8) == (HRESULT)0x801F0014 && dos(device, name, 2) == (HRESULT)0x8007007A && dos(0, name, 8) == E_INVALIDARG);

    GUID type[2]; memset(type, 0, sizeof type);
    CHECK(CALL("virtdisk.dll", DWORD, OpenVirtualDisk, (void *, LPCWSTR, int, int, void *, HANDLE *), type, L"C:\\none.vhd", 0x3F0000, 0, 0, &h) == 2);
    CHECK(CALL("virtdisk.dll", DWORD, OpenVirtualDisk, (void *, LPCWSTR, int, int, void *, HANDLE *), type, L"C:\\windows\\system32\\kernel32.dll", 0x3F0000, 0, 0, &h) == 0xC03A0014);
    n = 0;
    CHECK(CALL("virtdisk.dll", DWORD, GetAllAttachedVirtualDiskPhysicalPaths, (ULONG *, LPWSTR), &n, 0) == 122 && n == 2);
    CHECK(CALL("virtdisk.dll", DWORD, GetAllAttachedVirtualDiskPhysicalPaths, (ULONG *, LPWSTR), &n, w) == 0 && w[0] == 0);
    CHECK(CALL("virtdisk.dll", DWORD, DetachVirtualDisk, (HANDLE, int, ULONG), 0, 0, 0) == 6);

    re = 7;
    CHECK(CALL("wofutil.dll", HRESULT, WofIsExternalFile, (LPCWSTR, BOOL *, ULONG *, void *, ULONG *), L"C:\\windows\\system32\\kernel32.dll", &re, 0, 0, 0) == S_OK && re == 0);
    CHECK(CALL("wofutil.dll", HRESULT, WofIsExternalFile, (LPCWSTR, BOOL *, ULONG *, void *, ULONG *), L"C:\\none", &re, 0, 0, 0) == (HRESULT)0x80070002);
    CHECK(!CALL("wofutil.dll", BOOL, WofShouldCompressBinaries, (LPCWSTR, ULONG *), L"C:\\", &n));

    n = CALL("rtutils.dll", DWORD, TraceRegisterExA, (LPCSTR, DWORD), "test", 0);
    CHECK(n != 0xFFFFFFFF);
    ((DWORD (*)(DWORD, const char *, ...))f("rtutils.dll", "TracePrintfA"))(n, "%s %d", "x", 1);
    CHECK(CALL("rtutils.dll", DWORD, TraceDeregisterA, (DWORD), n) == 0);
    WCHAR *said = 0; char *bytes = 0;
    CHECK(CALL("rtutils.dll", DWORD, RouterGetErrorStringW, (DWORD, LPWSTR *), 5, &said) == 0 && said && lstrlenW(said) > 5);
    CHECK(CALL("rtutils.dll", DWORD, RouterGetErrorStringA, (DWORD, LPSTR *), 5, &bytes) == 0 && bytes && lstrlenA(bytes) == lstrlenW(said));
    LocalFree(said); LocalFree(bytes);
    h = CALL("rtutils.dll", HANDLE, RouterLogRegisterA, (LPCSTR), "test");
    CHECK(h);
    CALL("rtutils.dll", void, RouterLogDeregisterA, (HANDLE), h);

    CHECK(CALL("davclnt.dll", DWORD, DavCancelConnectionsToServer, (LPWSTR, BOOL), L"*", 0) == 2250 && CALL("davclnt.dll", DWORD, DavCancelConnectionsToServer, (LPWSTR, BOOL), L"x", 0) == 67);
    CHECK(CALL("davclnt.dll", DWORD, NPGetCaps, (DWORD), 2) == 0x2E0000);
    CHECK(CALL("ksuser.dll", DWORD, KsCreatePin, (HANDLE, void *, DWORD, HANDLE *), BAD, w, 0, &h) == 6);
    snmp();
    air();

    // What other DLLs have too.
    h = CALL("icmp.dll", HANDLE, IcmpCreateFile, (void));
    CHECK(h != BAD && CALL("icmp.dll", BOOL, IcmpCloseHandle, (HANDLE), h));
    CHECK(CALL("security.dll", void *, InitSecurityInterfaceW, (void)));
    p = 0; n = 0;
    CHECK(CALL("security.dll", LONG, EnumerateSecurityPackagesW, (ULONG *, void **), &n, &p) == 0 && n && CALL("security.dll", LONG, FreeContextBuffer, (void *), p) == 0);
    h = CALL("sechost.dll", HANDLE, OpenSCManagerW, (LPCWSTR, LPCWSTR, DWORD), 0, 0, 1);
    CHECK(h && CALL("sechost.dll", BOOL, CloseServiceHandle, (HANDLE), h));
    void *sid = 0; WCHAR *written = 0;
    CHECK(CALL("sechost.dll", BOOL, ConvertStringSidToSidW, (LPCWSTR, void **), L"S-1-5-18", &sid) && CALL("sechost.dll", BOOL, ConvertSidToStringSidW, (void *, LPWSTR *), sid, &written) && !lstrcmpW(written, L"S-1-5-18"));
    LocalFree(sid); LocalFree(written);
    CHECK(CALL("sechost.dll", DWORD, SubscribeServiceChangeNotifications, (HANDLE, int, void *, void *, void **), 0, 0, 0, 0, &p) == 50);
    COLORREF c = 0;
    e = ((HRESULT (WINAPI *)(DWORD, HPALETTE, COLORREF *))f("olepro32.dll", (const char *)421))(0x00123456, 0, &c);
    CHECK(e == S_OK && c == 0x123456);
    IStorage *g = 0;
    CHECK(CALL("coml2.dll", HRESULT, StgCreateDocfile, (LPCWSTR, DWORD, DWORD, IStorage **), 0, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE | STGM_DELETEONRELEASE, 0, &g) == S_OK && g);
    GUID id = {1, 2, 3, {4}}, back = {0};
    CHECK(CALL("coml2.dll", HRESULT, WriteClassStg, (IStorage *, REFGUID), g, &id) == S_OK && CALL("coml2.dll", HRESULT, ReadClassStg, (IStorage *, GUID *), g, &back) == S_OK && !memcmp(&id, &back, 16));
    g->lpVtbl->Release(g);
    (void)m;
    printf("small: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
