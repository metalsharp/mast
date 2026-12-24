// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/fuzz/files.c: gives Windows' readers of files damaged ones: files KIND FILE FIRST COUNT. The rounds FIRST to FIRST + COUNT - 1
// damage the file each in its own way, the same each time. A reader may refuse a file or read some of it. A fault, a damaged heap or
// ten seconds without an end are Mast's: the program says which round it was and ends with 77, 78 or 79.

#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <commctrl.h>
#include <msi.h>
#include <msiquery.h>
#include <objidl.h>
#include <oleauto.h>
#include <richedit.h>
#include <setupapi.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <wincrypt.h>
#include <d3dcompiler.h>
#include <msxml2.h>

static volatile LONG round_now, moved;
static const char *kind;
// How many files a reader took, at least in part.
static unsigned long taken;
static uint64_t next(uint64_t *s) { uint64_t z = *s += 0x9E3779B97F4A7C15; z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9; z = (z ^ z >> 27) * 0x94D049BB133111EB; return z ^ z >> 31; }
static void out(const char *what, DWORD code, void *at) {
    char t[200];
    DWORD n = sprintf(t, "%s: round %ld: %s %lx at %p\n", kind, round_now, what, code, at);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, n, &n, NULL);
}
static LONG CALLBACK fault(EXCEPTION_POINTERS *e) {
    DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c != STATUS_ACCESS_VIOLATION && c != STATUS_ILLEGAL_INSTRUCTION && c != STATUS_INTEGER_DIVIDE_BY_ZERO && c != STATUS_STACK_OVERFLOW && c != STATUS_HEAP_CORRUPTION) return EXCEPTION_CONTINUE_SEARCH;
    out("a fault", c, e->ExceptionRecord->ExceptionAddress);
    TerminateProcess(GetCurrentProcess(), 77);
    return 0;
}
static DWORD WINAPI watch(void *p) {
    (void)p;
    for (;;) { LONG was = moved; Sleep(10000); if (was == moved) { out("no end", 0, 0); TerminateProcess(GetCurrentProcess(), 79); } }
    return 0;
}
// Text is damaged as text: letters, digits and marks of its own.
static size_t damage(uint64_t *r, uint8_t *p, size_t n, int text) {
    static const uint32_t odd[] = {0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF, 0xFFFFF000, 0x1000};
    // Most of what a reader decides by is near the front.
    size_t front = next(r) % 3 && n > 2048 ? 2048 : n;
    for (int i = 1 + next(r) % 8; i > 0; i--) {
        size_t at = next(r) % front, from = next(r) % n, k = next(r) % 64;
        uint32_t v = odd[next(r) % 14];
        if (text) switch (next(r) % 4) {
            case 0: p[at] = p[from]; continue;
            case 1: p[at] = "<>(){}[];:\"'\\/=,.*-+0123456789 \n"[next(r) % 32]; continue;
            case 2: if (at + k <= n && from + k <= n) memmove(p + at, p + from, k); continue;
            default: if (at + 40 < n) memset(p + at, p[from], next(r) % 40); continue;
        }
        switch (next(r) % 7) {
            case 0: p[at] ^= 1 << next(r) % 8; break;
            case 1: p[at] = next(r); break;
            case 2: at &= ~(size_t)1; if (at + 2 <= n) memcpy(p + at, &v, 2); break;
            case 3: at &= ~(size_t)3; if (at + 4 <= n) memcpy(p + at, &v, 4); break;
            case 4: at &= ~(size_t)3; if (at + 4 <= n) { uint32_t w; memcpy(&w, p + at, 4); w += next(r) % 33 - 16; memcpy(p + at, &w, 4); } break;
            case 5: if (at + k <= n && from + k <= n) memmove(p + at, p + from, k); break;
            case 6: v = v << 24 | (v << 8 & 0xFF0000) | (v >> 8 & 0xFF00) | v >> 24; if (at + 4 <= n) memcpy(p + at, &v, 4); break; // big-endian
        }
    }
    return next(r) % 8 == 0 ? 1 + next(r) % n : n;
}

static UINT CALLBACK cabinet(PVOID c, UINT what, UINT_PTR a, UINT_PTR b) {
    (void)c; (void)b;
    if (what == SPFILENOTIFY_FILEINCABINET) { FILE_IN_CABINET_INFO_A *f = (void *)a; GetTempPathA(200, f->FullTargetName); strcat(f->FullTargetName, "fuzzed"); return FILEOP_DOIT; }
    return NO_ERROR;
}
static void streams(IStorage *s, int deep) {
    IEnumSTATSTG *e;
    if (deep > 8 || IStorage_EnumElements(s, 0, NULL, 0, &e)) return;
    STATSTG t;
    for (int i = 0; i < 200 && IEnumSTATSTG_Next(e, 1, &t, NULL) == S_OK; i++) {
        IStorage *in; IStream *x; char b[4096]; ULONG n;
        if (t.type == STGTY_STORAGE && !IStorage_OpenStorage(s, t.pwcsName, NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, NULL, 0, &in)) { streams(in, deep + 1); IStorage_Release(in); }
        else if (t.type == STGTY_STREAM && !IStorage_OpenStream(s, t.pwcsName, NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &x)) { for (int k = 0; k < 300 && !IStream_Read(x, b, sizeof b, &n) && n; k++) {} IStream_Release(x); }
        CoTaskMemFree(t.pwcsName);
    }
    IEnumSTATSTG_Release(e);
}
static void installer(const char *path) {
    MSIHANDLE d, v, r;
    if (MsiOpenDatabaseA(path, MSIDBOPEN_READONLY, &d)) return;
    taken++;
    char names[64][72]; int n = 0;
    if (!MsiDatabaseOpenViewA(d, "SELECT `Name` FROM `_Tables`", &v)) {
        if (!MsiViewExecute(v, 0)) while (n < 64 && !MsiViewFetch(v, &r)) { DWORD k = 72; if (MsiRecordGetStringA(r, 1, names[n], &k)) names[n][0] = 0; n++; MsiCloseHandle(r); }
        MsiCloseHandle(v);
    }
    for (int i = 0; i < n; i++) {
        char q[128]; sprintf(q, "SELECT * FROM `%s`", names[i]);
        if (MsiDatabaseOpenViewA(d, q, &v)) continue;
        if (!MsiViewExecute(v, 0)) for (int k = 0; k < 200 && !MsiViewFetch(v, &r); k++) {
            char t[256]; DWORD z;
            for (UINT c = 1; c <= MsiRecordGetFieldCount(r) && c < 40; c++) { z = sizeof t; MsiRecordGetStringA(r, c, t, &z); MsiRecordGetInteger(r, c); }
            MsiCloseHandle(r);
        }
        MsiCloseHandle(v);
    }
    MSIHANDLE s;
    if (!MsiGetSummaryInformationA(d, NULL, 0, &s)) { for (UINT i = 0; i < 20; i++) { UINT t; INT x; FILETIME f; char b[256]; DWORD z = sizeof b; MsiSummaryInfoGetPropertyA(s, i, &t, &x, &f, b, &z); } MsiCloseHandle(s); }
    MsiCloseHandle(d);
}
static void types(const WCHAR *path) {
    ITypeLib *l;
    if (LoadTypeLibEx(path, REGKIND_NONE, &l)) return;
    taken++;
    UINT n = ITypeLib_GetTypeInfoCount(l);
    for (UINT i = 0; i < n && i < 60; i++) {
        ITypeInfo *t; TYPEATTR *a; BSTR name = NULL;
        ITypeLib_GetDocumentation(l, i, &name, NULL, NULL, NULL); SysFreeString(name);
        if (ITypeLib_GetTypeInfo(l, i, &t)) continue;
        if (!ITypeInfo_GetTypeAttr(t, &a)) {
            for (UINT k = 0; k < a->cFuncs && k < 60; k++) { FUNCDESC *f; if (!ITypeInfo_GetFuncDesc(t, k, &f)) { BSTR s[12]; UINT got = 0; ITypeInfo_GetNames(t, f->memid, s, 12, &got); while (got) SysFreeString(s[--got]); ITypeInfo_ReleaseFuncDesc(t, f); } }
            for (UINT k = 0; k < a->cVars && k < 60; k++) { VARDESC *f; if (!ITypeInfo_GetVarDesc(t, k, &f)) ITypeInfo_ReleaseVarDesc(t, f); }
            for (UINT k = 0; k < a->cImplTypes && k < 10; k++) { HREFTYPE h; ITypeInfo *o; if (!ITypeInfo_GetRefTypeOfImplType(t, k, &h) && !ITypeInfo_GetRefTypeInfo(t, h, &o)) ITypeInfo_Release(o); }
            ITypeInfo_ReleaseTypeAttr(t, a);
        }
        ITypeInfo_Release(t);
    }
    ITypeLib_Release(l);
}
static void signatures(uint8_t *p, size_t n) {
    CERT_BLOB b = { (DWORD)n, p };
    HCERTSTORE s = NULL; HCRYPTMSG m = NULL; const void *c = NULL; DWORD e, t, f;
    if (!CryptQueryObject(CERT_QUERY_OBJECT_BLOB, &b, CERT_QUERY_CONTENT_FLAG_ALL, CERT_QUERY_FORMAT_FLAG_ALL, 0, &e, &t, &f, &s, &m, &c)) return;
    taken++;
    PCCERT_CONTEXT x = NULL;
    for (int i = 0; s && i < 30 && (x = CertEnumCertificatesInStore(s, x)); i++) {
        char name[256];
        CertGetNameStringA(x, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, name, sizeof name);
        for (DWORD k = 0; k < x->pCertInfo->cExtension && k < 30; k++) { CERT_EXTENSION *q = &x->pCertInfo->rgExtension[k]; void *v; DWORD z; if (CryptDecodeObjectEx(X509_ASN_ENCODING, q->pszObjId, q->Value.pbData, q->Value.cbData, CRYPT_DECODE_ALLOC_FLAG, NULL, &v, &z)) LocalFree(v); }
    }
    for (DWORD i = 1; m && i < 36; i++) { DWORD z = 0; if (CryptMsgGetParam(m, i, 0, NULL, &z) && z < 1 << 20) { void *v = malloc(z); CryptMsgGetParam(m, i, 0, v, &z); free(v); } }
    if (x) CertFreeCertificateContext(x);
    if (s) CertCloseStore(s, 0);
    if (m) CryptMsgClose(m);
    if (c && t == CERT_QUERY_CONTENT_CERT) CertFreeCertificateContext(c);
}
static uint8_t *rich_at; static size_t rich_left;
static DWORD CALLBACK rich(DWORD_PTR c, LPBYTE to, LONG n, LONG *did) { (void)c; if ((size_t)n > rich_left) n = rich_left; memcpy(to, rich_at, n); rich_at += n; rich_left -= n; *did = n; return 0; }
typedef HRESULT (WINAPI *compile_type)(const void *, SIZE_T, const char *, const void *, void *, const char *, const char *, UINT, UINT, ID3DBlob **, ID3DBlob **);
typedef HRESULT (WINAPI *text_type)(const void *, SIZE_T, UINT, const char *, ID3DBlob **);

int main(int argc, char **argv) {
    if (argc != 5) { puts("files KIND FILE FIRST COUNT"); return 2; }
    kind = argv[1];
    HANDLE h = CreateFileA(argv[2], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { printf("%s: no file %s\n", kind, argv[2]); return 2; }
    DWORD size = GetFileSize(h, NULL), did, first = strtoul(argv[3], 0, 0), count = strtoul(argv[4], 0, 0);
    uint8_t *whole = malloc(size), *p = VirtualAlloc(NULL, size + 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    ReadFile(h, whole, size, &did, NULL);
    CloseHandle(h);
    AddVectoredExceptionHandler(1, fault);
    CreateThread(NULL, 0, watch, NULL, 0, NULL);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    MsiSetInternalUI(INSTALLUILEVEL_NONE, NULL);
    int text = strstr("hlsl xml inf rtf", kind) != NULL;
    HMODULE compiler = LoadLibraryA("d3dcompiler_47.dll");
    compile_type compile = (compile_type)(void *)GetProcAddress(compiler, "D3DCompile");
    text_type disassemble = (text_type)(void *)GetProcAddress(compiler, "D3DDisassemble");
    HWND edit = NULL;
    if (!strcmp(kind, "rtf")) { LoadLibraryA("msftedit.dll"); edit = CreateWindowExW(0, L"RICHEDIT50W", L"", ES_MULTILINE | WS_POPUP, 0, 0, 300, 200, NULL, NULL, NULL, NULL); }
    ID3DBlob *code = NULL;
    if (!strcmp(kind, "dxbc")) {
        // Damaged machine code of shaders: the file is HLSL, which is translated first.
        if (compile(whole, size, "s", NULL, NULL, "main", "ps_5_0", 0, 0, &code, NULL)) { puts("dxbc: the shader isn't one"); return 2; }
        whole = ID3D10Blob_GetBufferPointer(code); size = ID3D10Blob_GetBufferSize(code);
    }
    char path[MAX_PATH]; WCHAR wide[MAX_PATH];
    GetTempPathA(sizeof path, path);
    sprintf(path + strlen(path), "fuzz%lu.%s", GetCurrentProcessId(), kind);
    MultiByteToWideChar(CP_ACP, 0, path, -1, wide, MAX_PATH);
    int in_memory = strstr("cert pfx hlsl dxbc rtf ttf xml", kind) != NULL;
    // The first time with the whole file: a reader that refuses it would see nothing of the others.
    for (DWORD i = first, whole_one = 1; i < first + count; whole_one ? (whole_one = 0) : i++) {
        round_now = i; moved++;
        uint64_t r = i * 0x100000001B3ull + kind[0];
        // At the end of its memory, so that reading past it is a fault.
        size_t n = size;
        memcpy(p, whole, size);
        if (!whole_one) n = damage(&r, p, size, text);
        if (!in_memory) {
            h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            WriteFile(h, p, n, &did, NULL);
            CloseHandle(h);
        }
        if (!strcmp(kind, "cab")) taken += SetupIterateCabinetA(path, 0, cabinet, NULL) != 0;
        else if (!strcmp(kind, "msi")) installer(path);
        else if (!strcmp(kind, "stg")) { IStorage *s; if (!StgOpenStorage(wide, NULL, STGM_READ | STGM_SHARE_DENY_WRITE, NULL, 0, &s)) { taken++; streams(s, 0); IStorage_Release(s); } }
        else if (!strcmp(kind, "tlb")) types(wide);
        else if (!strcmp(kind, "cert")) signatures(p, n);
        else if (!strcmp(kind, "pfx")) { CRYPT_DATA_BLOB b = { (DWORD)n, p }; HCERTSTORE s = PFXImportCertStore(&b, L"secret", PKCS12_NO_PERSIST_KEY); if (s) { taken++; CertCloseStore(s, 0); } }
        else if (!strcmp(kind, "ttf")) { DWORD k = 0; HANDLE f = AddFontMemResourceEx(p, n, NULL, &k); if (f) { taken++; RemoveFontMemResourceEx(f); } }
        else if (!strcmp(kind, "ico")) { HICON f = LoadImageA(NULL, path, IMAGE_ICON, 0, 0, LR_LOADFROMFILE); if (f) { taken++; DestroyIcon(f); } }
        else if (!strcmp(kind, "bmp")) { HBITMAP f = LoadImageA(NULL, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE); if (f) { taken++; DeleteObject(f); } }
        else if (!strcmp(kind, "lnk")) {
            IShellLinkW *l; IPersistFile *f; WCHAR t[MAX_PATH]; WIN32_FIND_DATAW d;
            if (!CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&l)) {
                if (!IShellLinkW_QueryInterface(l, &IID_IPersistFile, (void **)&f)) { if (!IPersistFile_Load(f, wide, 0)) { taken++; IShellLinkW_GetPath(l, t, MAX_PATH, &d, 0); IShellLinkW_GetArguments(l, t, MAX_PATH); IShellLinkW_GetIconLocation(l, t, MAX_PATH, (int *)&did); } IPersistFile_Release(f); }
                IShellLinkW_Release(l);
            }
        }
        else if (!strcmp(kind, "inf")) {
            UINT line; HINF f = SetupOpenInfFileA(path, NULL, INF_STYLE_WIN4 | INF_STYLE_OLDNT, &line);
            if (f != INVALID_HANDLE_VALUE) { taken++; INFCONTEXT c; char t[300]; for (int k = 0; SetupFindFirstLineA(f, k ? "Strings" : "Version", NULL, &c) && k < 2; k++) do SetupGetLineTextA(&c, NULL, NULL, NULL, t, sizeof t, &did); while (SetupFindNextLine(&c, &c)); SetupCloseInfFile(f); }
        }
        else if (!strcmp(kind, "wav")) { HMODULE m = LoadLibraryA("winmm.dll"); BOOL (WINAPI *play)(LPCSTR, HMODULE, DWORD) = (void *)GetProcAddress(m, "PlaySoundA"); taken += play(path, NULL, 0x20003) != 0; play(NULL, NULL, 0); }
        else if (!strcmp(kind, "hlsl")) { ID3DBlob *a = NULL, *b = NULL; static const char *models[] = { "ps_5_0", "ps_4_0", "ps_3_0", "ps_2_0" }; compile(p, n, "s", NULL, NULL, "main", models[whole_one ? 0 : i % 4], 0, 0, &a, &b); if (a) { taken++; ID3D10Blob_Release(a); } if (b) ID3D10Blob_Release(b); }
        else if (!strcmp(kind, "dxbc")) { ID3DBlob *a = NULL; disassemble(p, n, 0, NULL, &a); if (a) { taken++; ID3D10Blob_Release(a); } }
        else if (!strcmp(kind, "rtf")) { rich_at = p; rich_left = n; EDITSTREAM s = { 0, 0, rich }; SendMessageW(edit, EM_STREAMIN, SF_RTF, (LPARAM)&s); taken += SendMessageW(edit, WM_GETTEXTLENGTH, 0, 0) != 0; }
        else if (!strcmp(kind, "xml")) {
            IXMLDOMDocument *d; CLSID c;
            if (!CLSIDFromProgID(L"MSXML2.DOMDocument.6.0", &c) && !CoCreateInstance(&c, NULL, CLSCTX_INPROC_SERVER, &IID_IXMLDOMDocument, (void **)&d)) {
                WCHAR *t = malloc(2 * n + 2); int k = MultiByteToWideChar(CP_UTF8, 0, (char *)p, n, t, n); BSTR b = SysAllocStringLen(t, k), back = NULL; VARIANT_BOOL ok = 0;
                IXMLDOMDocument2 *e; // Version 6 reads no DTD unless it is told to.
                if (!IXMLDOMDocument_QueryInterface(d, &IID_IXMLDOMDocument2, (void **)&e)) { BSTR q = SysAllocString(L"ProhibitDTD"); VARIANT no; V_VT(&no) = VT_BOOL; V_BOOL(&no) = 0; IXMLDOMDocument2_setProperty(e, q, no); SysFreeString(q); IXMLDOMDocument2_Release(e); }
                IXMLDOMDocument_put_async(d, 0); IXMLDOMDocument_loadXML(d, b, &ok); if (ok) { taken++; IXMLDOMDocument_get_xml(d, &back); }
                SysFreeString(b); SysFreeString(back); free(t); IXMLDOMDocument_Release(d);
            }
        }
        else { puts("no such kind"); return 2; }
        if (whole_one && !taken) { printf("%s: the whole file isn't read, error %lu\n", kind, GetLastError()); return 2; }
        if (!HeapValidate(GetProcessHeap(), 0, NULL)) { out("a damaged heap", 0, 0); TerminateProcess(GetCurrentProcess(), 78); }
    }
    DeleteFileA(path);
    printf("%s: %lu files from %lu on, %lu of them read\n", kind, count, first, taken);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 0);
}
