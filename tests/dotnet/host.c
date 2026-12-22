// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/dotnet/host.c: a native program that hosts .NET's runtime by mscoree.dll, with a program for .NET as its argument
// (tests/dotnet/hosted.cs). mingw-w64 has no mscoree.h, so that the interfaces are declared here, as Microsoft's pages have them.

#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <stdio.h>

static int failed_count, checks;
#define CHECK(x) do { checks++; if (!(x)) { failed_count++; printf("  line %d: %s: error %lx\n", __LINE__, #x, (unsigned long)GetLastError()); } } while (0)
#define IS(x, y) do { long long a_ = (long long)(x), b_ = (long long)(y); checks++; if (a_ != b_) { failed_count++; printf("  line %d: %s is %llx, not %llx\n", __LINE__, #x, a_, b_); } } while (0)

DEFINE_GUID(CLSID_Meta, 0x9280188D, 0x0E8E, 0x4867, 0xB3, 0x0C, 0x7F, 0xA8, 0x38, 0x84, 0xE8, 0xDE);
DEFINE_GUID(IID_Meta, 0xD332DB9E, 0xB9B3, 0x4125, 0x82, 0x07, 0xA1, 0x48, 0x84, 0xF5, 0x32, 0x16);
DEFINE_GUID(IID_Info, 0xBD39D1D2, 0xBA2F, 0x486A, 0x89, 0xB0, 0xB4, 0xB0, 0xCB, 0x46, 0x68, 0x91);
DEFINE_GUID(CLSID_Host, 0x90F1A06E, 0x7712, 0x4762, 0x86, 0xB5, 0x7A, 0x5E, 0xBA, 0x6B, 0xDB, 0x02);
DEFINE_GUID(IID_Host, 0x90F1A06C, 0x7712, 0x4762, 0x86, 0xB5, 0x7A, 0x5E, 0xBA, 0x6B, 0xDB, 0x02);
DEFINE_GUID(CLSID_Old, 0xCB2F6723, 0xAB3A, 0x11D2, 0x9C, 0x40, 0x00, 0xC0, 0x4F, 0xA3, 0x0A, 0x3E);
DEFINE_GUID(IID_Old, 0xCB2F6722, 0xAB3A, 0x11D2, 0x9C, 0x40, 0x00, 0xC0, 0x4F, 0xA3, 0x0A, 0x3E);
DEFINE_GUID(IID_Setup, 0x27FFF232, 0xA7A8, 0x40DD, 0x8D, 0x4A, 0x73, 0x4A, 0xD5, 0x9F, 0xCD, 0x41);
DEFINE_GUID(IID_Domain, 0x05F696DC, 0x2B29, 0x3663, 0xAD, 0x8B, 0xC4, 0x38, 0x9C, 0xF2, 0xA7, 0x13);
DEFINE_GUID(CLSID_Greeter, 0x5D0C2B1E, 0x7E0A, 0x4B7B, 0x9A, 0x51, 0x3B, 0x1F, 0x6C, 0x2D, 0x4E, 0x8F);
DEFINE_GUID(IID_Greeter, 0x6E1D3C2F, 0x8F1B, 0x4C8C, 0xAB, 0x62, 0x4C, 0x20, 0x7D, 0x3E, 0x5F, 0x90);

typedef void **Object;
#define CALL(o, i, types, ...) (((HRESULT (WINAPI *) types)(*(void ***)(o))[i])(__VA_ARGS__))

int main(int argc, char **argv) {
    WCHAR dll[MAX_PATH] = L"", text[MAX_PATH];
    if (argc > 1) MultiByteToWideChar(CP_ACP, 0, argv[1], -1, dll, MAX_PATH);
    HMODULE m = LoadLibraryA("mscoree.dll");
    HRESULT (WINAPI *create)(REFCLSID, REFIID, void *) = (void *)GetProcAddress(m, "CLRCreateInstance");
    HRESULT (WINAPI *bind)(LPCWSTR, LPCWSTR, DWORD, REFCLSID, REFIID, void *) = (void *)GetProcAddress(m, "CorBindToRuntimeEx");
    HRESULT (WINAPI *version)(LPCWSTR, LPWSTR, DWORD, DWORD *) = (void *)GetProcAddress(m, "GetFileVersion");
    CHECK(create && bind && version);
    if (!create || !bind || !version) return 1;

    // The registry's keys that installers read.
    HKEY k;
    DWORD release = 0, size = sizeof release;
    IS(RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\v4\\Full", 0, KEY_READ, &k), 0);
    IS(RegQueryValueExA(k, "Release", 0, 0, (BYTE *)&release, &size), 0);
    CHECK(release >= 533320);
    RegCloseKey(k);

    void *meta = 0, *info = 0, *host = 0, *old = 0;
    IS(create(&IID_Meta, &IID_Meta, &meta), CLASS_E_CLASSNOTAVAILABLE);
    IS(create(&CLSID_Meta, &IID_Info, &meta), E_NOINTERFACE);
    IS(create(&CLSID_Meta, &IID_Meta, &meta), S_OK);
    DWORD n = MAX_PATH;
    IS(CALL(meta, 4, (void *, LPCWSTR, LPWSTR, DWORD *), meta, dll, text, &n), S_OK);
    CHECK(!lstrcmpW(text, L"v4.0.30319")); IS(n, 11);
    n = 3;
    IS(CALL(meta, 4, (void *, LPCWSTR, LPWSTR, DWORD *), meta, dll, text, &n), HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER)); IS(n, 11);
    IS(CALL(meta, 4, (void *, LPCWSTR, LPWSTR, DWORD *), meta, L"C:\\Windows\\System32\\kernel32.dll", text, &n), HRESULT_FROM_WIN32(ERROR_BAD_FORMAT));
    IS(version(dll, text, MAX_PATH, &n), S_OK); CHECK(!lstrcmpW(text, L"v4.0.30319"));
    IS(version(L"C:\\nothing.dll", text, MAX_PATH, &n), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND));
    // Those that are installed.
    IEnumUnknown *e = 0;
    IS(CALL(meta, 5, (void *, IEnumUnknown **), meta, &e), S_OK);
    IUnknown *u; int count = 0;
    while (e && IEnumUnknown_Next(e, 1, &u, 0) == S_OK) {
        void *i = 0;
        IS(IUnknown_QueryInterface(u, &IID_Info, &i), S_OK);
        n = MAX_PATH; IS(CALL(i, 3, (void *, LPWSTR, DWORD *), i, text, &n), S_OK);
        CHECK(!lstrcmpW(text, count ? L"v4.0.30319" : L"v2.0.50727"));
        IUnknown_Release((IUnknown *)i); IUnknown_Release(u); count++;
    }
    IS(count, 2);
    if (e) IEnumUnknown_Release(e);
    CHECK(FAILED(CALL(meta, 3, (void *, LPCWSTR, REFIID, void *), meta, L"v9.9", &IID_Info, &info)));
    IS(CALL(meta, 3, (void *, LPCWSTR, REFIID, void *), meta, L"v4.0.30319", &IID_Info, &info), S_OK);
    n = MAX_PATH; IS(CALL(info, 4, (void *, LPWSTR, DWORD *), info, text, &n), S_OK);
    CHECK(GetFileAttributesW(text) != INVALID_FILE_ATTRIBUTES);
    BOOL is = 0;
    IS(CALL(info, 10, (void *, BOOL *), info, &is), S_OK); IS(is, 1);
    IS(CALL(info, 9, (void *, REFCLSID, REFIID, void *), info, &CLSID_Host, &IID_Host, &host), S_OK);
    if (!host) goto end;
    DWORD out = 0;
    CHECK(FAILED(CALL(host, 11, (void *, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, DWORD *), host, dll, L"Mast.Hosted", L"Length", L"four", &out)));   // not started
    IS(CALL(host, 3, (void *), host), S_OK);
    IS(CALL(host, 3, (void *), host), S_FALSE);
    IS(CALL(host, 11, (void *, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, DWORD *), host, dll, L"Mast.Hosted", L"Length", L"four\x20AC", &out), S_OK);
    IS(out, 5);
    IS(CALL(host, 11, (void *, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, DWORD *), host, dll, L"Mast.Hosted", L"Throw", L"", &out), E_INVALIDARG);
    IS(CALL(host, 11, (void *, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, DWORD *), host, dll, L"Mast.Nothing", L"Length", L"", &out), (HRESULT)0x80131522);
    IS(CALL(host, 11, (void *, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, DWORD *), host, dll, L"Mast.Hosted", L"Nothing", L"", &out), (HRESULT)0x80131513);
    IS(CALL(info, 14, (void *, BOOL *, DWORD *), info, &is, &n), S_OK); IS(is, 1);

    // The older host, and the domain as an object.
    IS(bind(L"v2.0.50727", 0, 0, &CLSID_Old, &IID_Old, &old), S_OK);
    if (old) {
        CHECK(SUCCEEDED(CALL(old, 10, (void *), old)));
        IS(CALL(old, 13, (void *, IUnknown **), old, &u), S_OK);
        if (u) {
            IDispatch *d = 0;
            IS(IUnknown_QueryInterface(u, &IID_IDispatch, (void **)&d), S_OK);
            if (d) IDispatch_Release(d);
            IUnknown_Release(u);
        }
        // What the .NET custom actions of installers do: a domain whose assemblies are in a folder, and one of these loaded.
        IUnknown *setup = 0, *made = 0; void *with = 0, *domain = 0;
        IS(CALL(old, 18, (void *, IUnknown **), old, &setup), S_OK);
        if (setup) IS(IUnknown_QueryInterface(setup, &IID_Setup, &with), S_OK);
        if (with) {
            WCHAR folder[MAX_PATH], *part;
            GetFullPathNameW(dll, MAX_PATH, folder, &part); *part = 0;
            BSTR where = SysAllocString(folder);
            IS(CALL(with, 4, (void *, BSTR), with, where), S_OK);
            SysFreeString(where);
            IS(CALL(old, 17, (void *, LPCWSTR, IUnknown *, IUnknown *, IUnknown **), old, L"Actions", setup, 0, &made), S_OK);
            if (made) IS(IUnknown_QueryInterface(made, &IID_Domain, &domain), S_OK);
            if (domain) {
                BSTR said = 0; void *assembly = 0;
                IS(CALL(domain, 7, (void *, BSTR *), domain, &said), S_OK);
                CHECK(said && wcsstr(said, L"Actions"));
                SysFreeString(said);
                BSTR which = SysAllocString(L"hosted, Version=0.0.0.0, Culture=neutral, PublicKeyToken=null");
                IS(CALL(domain, 44, (void *, BSTR, void *), domain, which, &assembly), S_OK);
                SysFreeString(which);
                CHECK(assembly);
                if (assembly) IUnknown_Release((IUnknown *)assembly);
                IUnknown_Release((IUnknown *)domain);
            }
            if (made) IUnknown_Release(made);
            IUnknown_Release((IUnknown *)with);
        }
        if (setup) IUnknown_Release(setup);
        IUnknown_Release((IUnknown *)old);
    }

    // A class of the assembly's by COM, registered as RegAsm /codebase does.
    CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    const char *at = "Software\\Classes\\CLSID\\{5D0C2B1E-7E0A-4B7B-9A51-3B1F6C2D4E8F}\\InprocServer32";
    char base[MAX_PATH + 16];
    snprintf(base, sizeof base, "file:///%s", argc > 1 ? argv[1] : "");
    IS(RegCreateKeyA(HKEY_CURRENT_USER, at, &k), 0);
    RegSetValueExA(k, "", 0, REG_SZ, (BYTE *)"mscoree.dll", 12);
    RegSetValueExA(k, "ThreadingModel", 0, REG_SZ, (BYTE *)"Both", 5);
    RegSetValueExA(k, "Class", 0, REG_SZ, (BYTE *)"Mast.Greeter", 13);
    RegSetValueExA(k, "Assembly", 0, REG_SZ, (BYTE *)"hosted, Version=0.0.0.0, Culture=neutral, PublicKeyToken=null", 62);
    RegSetValueExA(k, "RuntimeVersion", 0, REG_SZ, (BYTE *)"v4.0.30319", 11);
    RegSetValueExA(k, "CodeBase", 0, REG_SZ, (BYTE *)base, (DWORD)strlen(base) + 1);
    RegCloseKey(k);
    void *g = 0;
    IS(CoCreateInstance(&CLSID_Greeter, 0, CLSCTX_INPROC_SERVER, &IID_Greeter, &g), S_OK);
    if (g) {
        // IUnknown's three methods, and then int Add(int, int) and string Greet(string).
        int sum = 0;
        IS(CALL(g, 3, (void *, int, int, int *), g, 40, 2, &sum), S_OK); IS(sum, 42);
        BSTR who = SysAllocString(L"Mast"), said = 0;
        IS(CALL(g, 4, (void *, BSTR, BSTR *), g, who, &said), S_OK);
        CHECK(said && !lstrcmpW(said, L"Hello, Mast"));
        SysFreeString(who); SysFreeString(said);
        IUnknown_Release((IUnknown *)g);
    }
    RegDeleteTreeA(HKEY_CURRENT_USER, "Software\\Classes\\CLSID\\{5D0C2B1E-7E0A-4B7B-9A51-3B1F6C2D4E8F}");
end:
    if (host) IUnknown_Release((IUnknown *)host);
    if (info) IUnknown_Release((IUnknown *)info);
    if (meta) IUnknown_Release((IUnknown *)meta);
    printf("host: %d checks, %d failed\n", checks, failed_count);
    fflush(stdout);
    return failed_count != 0;
}
