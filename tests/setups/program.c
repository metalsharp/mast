/* Copyright 2026 MetalSharp
   SPDX-License-Identifier: AGPL-3.0-only

   program.exe PART: what installers of redistributables call. */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <wincrypt.h>
#include <setupapi.h>
#include <stdio.h>
#include <string.h>

static int failed;
static void check(int ok, const char *what) { if (!ok) { failed++; printf("  not so: %s (error %lu)\n", what, GetLastError()); } }
#define CHECK(x) check(!!(x), #x)
static int there(const char *p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }
static void put(const char *p, const char *t) { FILE *f = fopen(p, "wb"); fputs(t, f); fclose(f); }

/* The .NET assembly cache, by Microsoft's page "DOC: Global Assembly Cache (GAC) APIs". */
typedef struct Cache Cache;
typedef struct { ULONG size; DWORD flags; ULARGE_INTEGER kilobytes; WCHAR *path; ULONG room; } Info;
struct Cache { struct {
    HRESULT(WINAPI *QueryInterface)(Cache *, REFIID, void **); ULONG(WINAPI *AddRef)(Cache *); ULONG(WINAPI *Release)(Cache *);
    HRESULT(WINAPI *Uninstall)(Cache *, DWORD, const WCHAR *, const void *, ULONG *);
    HRESULT(WINAPI *Query)(Cache *, DWORD, const WCHAR *, Info *);
    HRESULT(WINAPI *CreateItem)(Cache *, DWORD, void *, void **, const WCHAR *);
    HRESULT(WINAPI *CreateScavenger)(Cache *, void **);
    HRESULT(WINAPI *Install)(Cache *, DWORD, const WCHAR *, const void *); } *f; };
static void fusion(int remove) {
    HMODULE m = LoadLibraryA("fusion.dll");
    HRESULT(WINAPI *create)(Cache **, DWORD) = (void *)GetProcAddress(m, "CreateAssemblyCache");
    Cache *c = NULL;
    CHECK(create && create(&c, 0) == S_OK && c);
    if (!c) return;
    WCHAR path[MAX_PATH]; Info i = { sizeof i, 0, { { 0 } }, path, MAX_PATH };
    if (!remove) {
        CHECK(FAILED(c->f->Query(c, 0, L"MastShared", &i)));
        CHECK(c->f->Install(c, 0, L"MastShared.dll", NULL) == S_OK);
        CHECK(SUCCEEDED(c->f->Install(c, 1, L"MastShared.dll", NULL)));      /* again, IASSEMBLYCACHE_INSTALL_FLAG_REFRESH */
        CHECK(FAILED(c->f->Install(c, 0, L"nothing.dll", NULL)));
        CHECK(FAILED(c->f->Install(c, 0, L"MastPrivate.dll", NULL)));        /* has no strong name */
        i.room = MAX_PATH;
        CHECK(c->f->Query(c, 0, L"MastShared", &i) == S_OK && wcsstr(path, L"\\GAC_MSIL\\MastShared\\") && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES);
        /* Those of .NET 1 are in a folder of their own, which is the cache's path too, and their names have no processor. */
        HRESULT(WINAPI *place)(DWORD, WCHAR *, DWORD *) = (void *)GetProcAddress(m, "GetCachePath"); DWORD n = MAX_PATH;
        CHECK(c->f->Install(c, 0, L"MastOld.dll", NULL) == S_OK); i.room = MAX_PATH;
        CHECK(c->f->Query(c, 0, L"MastOld", &i) == S_OK && wcsstr(path, L"\\assembly\\GAC\\MastOld\\") && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES);
        CHECK(place(2, path, &n) == S_OK && !wcsicmp(path, L"C:\\Windows\\assembly\\GAC"));
    } else {
        ULONG how = 0;
        CHECK(c->f->Uninstall(c, 0, L"MastOld", NULL, &how) == S_OK && how == 1);
        CHECK(c->f->Uninstall(c, 0, L"MastShared", NULL, &how) == S_OK && how == 1);
        CHECK(FAILED(c->f->Query(c, 0, L"MastShared", &i)));
        CHECK(c->f->Uninstall(c, 0, L"MastShared", NULL, &how) == S_FALSE && how == 3);
    }
    c->f->Release(c);
}

static void inf(void) {
    CreateDirectoryA("in", NULL); put("in\\one.txt", "one"); put("in\\two.txt", "two");
    put("in\\t.inf", "[Version]\r\nSignature=\"$CHICAGO$\"\r\n[SourceDisksNames]\r\n1=%Disk%,,,\r\n[SourceDisksFiles]\r\none.txt=1\r\ntwo.txt=1\r\n"
        "[DestinationDirs]\r\nCopies=11,MastInf\r\nGone=11,MastInf\r\n[DefaultInstall]\r\nCopyFiles=Copies\r\nAddReg=Add\r\n[Out]\r\nDelFiles=Gone\r\nDelReg=Del\r\n"
        "[Copies]\r\none.txt\r\nrenamed.txt,two.txt\r\n[Gone]\r\none.txt\r\nrenamed.txt\r\n[Add]\r\nHKCU,Software\\MastInf,Text,,\"a %Disk%\"\r\nHKCU,Software\\MastInf,Number,0x10001,7\r\n"
        "HKCU,Software\\MastInf,Bytes,1,1,2,ff\r\n[Del]\r\nHKCU,Software\\MastInf\r\n[Strings]\r\nDisk=\"disk\"\r\n");
    char folder[MAX_PATH], t[MAX_PATH]; GetFullPathNameA("in", MAX_PATH, folder, NULL); GetFullPathNameA("in\\t.inf", MAX_PATH, t, NULL);
    UINT line = 0; HINF h = SetupOpenInfFileA(t, NULL, INF_STYLE_OLDNT | INF_STYLE_WIN4, &line);
    CHECK(h != INVALID_HANDLE_VALUE);
    INFCONTEXT x; char w[100]; INT n = 0;
    CHECK(SetupGetLineCountA(h, "Copies") == 2);
    CHECK(SetupFindFirstLineA(h, "Add", NULL, &x) && SetupGetStringFieldA(&x, 5, w, 100, NULL) && !strcmp(w, "a disk"));
    CHECK(SetupFindNextLine(&x, &x) && SetupGetIntField(&x, 5, &n) && n == 7);
    HSPFILEQ q = SetupOpenFileQueue();
    CHECK(SetupInstallFilesFromInfSectionA(h, NULL, q, "DefaultInstall", folder, SP_COPY_NEWER_OR_SAME));
    void *k = SetupInitDefaultQueueCallbackEx(NULL, INVALID_HANDLE_VALUE, 0, 0, NULL);
    CHECK(SetupCommitFileQueueA(NULL, q, SetupDefaultQueueCallbackA, k));
    SetupTermDefaultQueueCallback(k); SetupCloseFileQueue(q);
    CHECK(there("C:\\Windows\\System32\\MastInf\\one.txt") && there("C:\\Windows\\System32\\MastInf\\renamed.txt"));
    CHECK(SetupInstallFromInfSectionA(NULL, h, "DefaultInstall", SPINST_REGISTRY, NULL, NULL, 0, NULL, NULL, NULL, NULL));
    HKEY r; BYTE v[20]; DWORD size = sizeof v, kind = 0;
    CHECK(RegOpenKeyA(HKEY_CURRENT_USER, "Software\\MastInf", &r) == 0);
    CHECK(RegQueryValueExA(r, "Number", NULL, &kind, v, &size) == 0 && kind == REG_DWORD && *(DWORD *)v == 7);
    size = sizeof v; CHECK(RegQueryValueExA(r, "Bytes", NULL, &kind, v, &size) == 0 && kind == REG_BINARY && size == 3 && v[2] == 0xFF);
    RegCloseKey(r); SetupCloseInfFile(h);
    /* advpack's way, as rundll32 has it */
    char c[600]; snprintf(c, sizeof c, "rundll32.exe advpack.dll,LaunchINFSectionEx %s,Out,,36", t);
    STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION p; CHECK(CreateProcessA(NULL, c, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &s, &p));
    /* A 32-bit program's System32 is SysWOW64, also for what it starts. */
    BOOL other = FALSE; IsWow64Process(p.hProcess, &other); CHECK(other == (sizeof(void *) == 4)); ResumeThread(p.hThread);
    WaitForSingleObject(p.hProcess, 20000); CloseHandle(p.hProcess); CloseHandle(p.hThread);
    CHECK(!there("C:\\Windows\\System32\\MastInf\\one.txt"));
    CHECK(RegOpenKeyA(HKEY_CURRENT_USER, "Software\\MastInf", &r) == ERROR_FILE_NOT_FOUND);
}

static void rights(void) {
    /* Whether this one is an administrator, as the examples of CheckTokenMembership and AccessCheck ask it. */
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY; PSID admins; BOOL in = FALSE;
    CHECK(AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &admins));
    CHECK(CheckTokenMembership(NULL, admins, &in));
    HANDLE t, two; CHECK(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &t)); CHECK(DuplicateToken(t, SecurityImpersonation, &two));
    SECURITY_DESCRIPTOR d; InitializeSecurityDescriptor(&d, 1); BYTE acl[200]; InitializeAcl((ACL *)acl, 200, ACL_REVISION); AddAccessAllowedAce((ACL *)acl, ACL_REVISION, 3, admins);
    SetSecurityDescriptorOwner(&d, admins, FALSE); SetSecurityDescriptorGroup(&d, admins, FALSE); SetSecurityDescriptorDacl(&d, TRUE, (ACL *)acl, FALSE);
    GENERIC_MAPPING g = { 1, 2, 0, 3 }; PRIVILEGE_SET ps; DWORD n = sizeof ps, got = 0; BOOL yes = FALSE;
    CHECK(AccessCheck(&d, two, 1, &g, &ps, &n, &got, &yes));
    check(yes == in, "the same answer from both");
    printf("  administrator: %d, access %d\n", in, yes);
    /* The copy of this program whose manifest asks for an administrator is one. */
    if (strstr(GetCommandLineA(), "admin.exe")) CHECK(in);
}

static void versions(void) {
    typedef struct { DWORD size, major, minor, build, platform; } V;
    const char *names[] = { "msi.dll", "shell32.dll", "comctl32.dll", "shlwapi.dll" };
    for (int i = 0; i < 4; i++) {
        HRESULT(CALLBACK *f)(V *) = (void *)GetProcAddress(LoadLibraryA(names[i]), "DllGetVersion"); V v = { sizeof v };
        check(f && f(&v) == S_OK && v.major >= 5, names[i]);
    }
    /* UTCTime */
    BYTE time[] = { 0x17, 13, '2', '6', '1', '2', '2', '2', '1', '0', '0', '0', '0', '0', 'Z' }; FILETIME ft; DWORD n = sizeof ft; SYSTEMTIME st;
    CHECK(CryptDecodeObject(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, (LPCSTR)17, time, sizeof time, 0, &ft, &n) && FileTimeToSystemTime(&ft, &st) && st.wYear == 2026 && st.wDay == 22 && st.wHour == 10);
}

static void delay(void) {
    put("later.txt", "x");
    if (!strstr(GetCommandLineA(), "admin.exe")) { CHECK(!MoveFileExA("later.txt", NULL, MOVEFILE_DELAY_UNTIL_REBOOT) && GetLastError() == ERROR_ACCESS_DENIED); return; }
    CHECK(MoveFileExA("later.txt", NULL, MOVEFILE_DELAY_UNTIL_REBOOT) && there("later.txt"));
    HKEY k; DWORD kind = 0, n = 0;
    CHECK(RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0, KEY_READ, &k) == 0);
    CHECK(RegQueryValueExA(k, "PendingFileRenameOperations", NULL, &kind, NULL, &n) == 0 && kind == REG_MULTI_SZ && n > 10);
    RegCloseKey(k);
}

typedef struct { GUID major, sub; BOOL fixed, temporal; ULONG sample; GUID format; IUnknown *o; ULONG size; BYTE *at; } Type;
DEFINE_GUID(OWN, 0x5c0b6d1e, 0x3f51, 0x4c39, 0x9d, 0x1b, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60);
DEFINE_GUID(KIND, 0x5c0b6d1f, 0x3f51, 0x4c39, 0x9d, 0x1b, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60);
static void media(void) {
    HMODULE m = LoadLibraryA("msdmo.dll");
    HRESULT(WINAPI *reg)(LPCWSTR, REFGUID, REFGUID, DWORD, DWORD, const void *, DWORD, const void *) = (void *)GetProcAddress(m, "DMORegister");
    HRESULT(WINAPI *un)(REFGUID, REFGUID) = (void *)GetProcAddress(m, "DMOUnregister");
    HRESULT(WINAPI *name)(REFGUID, WCHAR *) = (void *)GetProcAddress(m, "DMOGetName");
    HRESULT(WINAPI *create)(Type **, DWORD) = (void *)GetProcAddress(m, "MoCreateMediaType");
    HRESULT(WINAPI *twice)(Type **, const Type *) = (void *)GetProcAddress(m, "MoDuplicateMediaType");
    HRESULT(WINAPI *del)(Type *) = (void *)GetProcAddress(m, "MoDeleteMediaType");
    GUID types[2] = { OWN, KIND }; WCHAR w[80] = L"";
    CHECK(reg(L"Mast's effect", &OWN, &KIND, 0, 1, types, 1, types) == S_OK);
    CHECK(name(&OWN, w) == S_OK && !wcscmp(w, L"Mast's effect"));
    CHECK(un(&OWN, &GUID_NULL) == S_OK && un(&OWN, &GUID_NULL) == S_FALSE && FAILED(name(&OWN, w)));
    Type *a, *b; CHECK(create(&a, 5) == S_OK && a->size == 5); memcpy(a->at, "four", 5); a->sub = KIND;
    CHECK(twice(&b, a) == S_OK && b->at != a->at && !strcmp((char *)b->at, "four") && IsEqualGUID(&b->sub, &KIND));
    CHECK(del(a) == S_OK && del(b) == S_OK);
}

/* Each name of a runtime of Visual C++ that a game asked for and didn't get. */
static void names(void) {
    static const char *const n[][2] = { { "msvcr100.dll", "__clean_type_info_names_internal" }, { "msvcr80.dll", "__clean_type_info_names_internal" }, { "secur32.dll", "GetComputerObjectNameW" }, { "fusion.dll", "CreateAssemblyNameObject" } };
    for (unsigned i = 0; i < sizeof n / sizeof *n; i++) check(!!GetProcAddress(LoadLibraryA(n[i][0]), n[i][1]), n[i][1]);
    /* The DLLs of Mast's bridges show as files, and to a 32-bit setup those of 64-bit programs too. */
    WIN32_FIND_DATAA f; void *old; HANDLE h = FindFirstFileA("C:\\Windows\\System32\\XAudio2_0.dll", &f); CHECK(h != INVALID_HANDLE_VALUE); FindClose(h);
    if (Wow64DisableWow64FsRedirection(&old)) {
        BYTE b[512] = { 0 }; DWORD got = 0; h = FindFirstFileA("C:\\Windows\\System32\\XAudio2_0.dll", &f); CHECK(h != INVALID_HANDLE_VALUE); FindClose(h);
        h = CreateFileA("C:\\Windows\\System32\\XAudio2_0.dll", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        CHECK(ReadFile(h, b, sizeof b, &got, NULL) && got == sizeof b && *(WORD *)(b + *(DWORD *)(b + 60) + 4) == IMAGE_FILE_MACHINE_AMD64); CloseHandle(h);
        Wow64RevertWow64FsRedirection(old);
    }
}

/* An installer's files over Mast's: a Visual C++ runtime is the installed one and starts by its own code, any other stays Mast's. */
static void over(void) {
    CHECK(CopyFileA("installed.dll", "C:\\Windows\\System32\\msvcr100.dll", FALSE));
    CHECK(CopyFileA("installed.dll", "C:\\Windows\\System32\\dbghelp.dll", FALSE));
    HMODULE r = LoadLibraryA("msvcr100.dll"), d = LoadLibraryA("dbghelp.dll"), w = LoadLibraryA("C:\\Windows\\System32\\msvcr120.dll");
    int (*f)(void) = (void *)GetProcAddress(r, "mast_test_started");
    CHECK(f && f() == 1);
    CHECK(d && !GetProcAddress(d, "mast_test_started") && GetProcAddress(d, "SymInitialize"));
    CHECK(w && GetProcAddress(w, "malloc"));
    DeleteFileA("C:\\Windows\\System32\\msvcr100.dll"); DeleteFileA("C:\\Windows\\System32\\dbghelp.dll");
    /* Those of 2008 are installed side by side. The runtime asks whether an assembly has it, and doesn't start otherwise. */
    const char *folder = sizeof(void *) == 8 ? "C:\\Windows\\WinSxS\\amd64_mast.test_0_9.0.1.2_none_0" : "C:\\Windows\\WinSxS\\x86_mast.test_0_9.0.1.2_none_0";
    char file[300], got[300] = "";
    ACTCTX_SECTION_KEYED_DATA data = {sizeof data};
    CHECK(!FindActCtxSectionStringA(0, NULL, 2, "msvcr90.dll", &data));
    CreateDirectoryA("C:\\Windows\\WinSxS", NULL);
    CHECK(CreateDirectoryA(folder, NULL));
    sprintf(file, "%s\\msvcr90.dll", folder);
    CHECK(CopyFileA("installed.dll", file, FALSE));
    CHECK(FindActCtxSectionStringA(0, NULL, 2, "MSVCR90.dll", &data) && !FindActCtxSectionStringA(0, NULL, 2, "msvcr100.dll", &data));
    HMODULE side = LoadLibraryA("msvcr90.dll");
    CHECK(side && GetModuleFileNameA(side, got, sizeof got) && !lstrcmpiA(got, file) && (f = (void *)GetProcAddress(side, "mast_test_started")) && f() == 1);
    DeleteFileA(file); RemoveDirectoryA(folder);
}

/* inseng.dll's install engine, as DirectX's web setup uses it. Its interfaces have no page of Microsoft's: the numbers of the
   methods are those that the setup was seen to call, see runtime/src/inseng.rt. */
typedef struct { void **f; LONG count; HANDLE end; int starts, stops, problems, steps, late, give_up; char order[100]; HRESULT part, all; DWORD most; } Hears;
static HRESULT WINAPI hears_ask(Hears *h, REFIID i, void **to) { (void)i; *to = h; h->count++; return S_OK; }
static ULONG WINAPI hears_add(Hears *h) { return InterlockedIncrement(&h->count); }
static ULONG WINAPI hears_release(Hears *h) { return InterlockedDecrement(&h->count); }
static HRESULT WINAPI hears_status(Hears *h, DWORD a, DWORD b) { (void)h; (void)a; (void)b; return S_OK; }
static HRESULT WINAPI hears_begin(Hears *h, DWORD size, DWORD room) { (void)room; h->most = size; return S_OK; }
static HRESULT WINAPI hears_start(Hears *h, const char *id, DWORD size, DWORD room, const char *name) { (void)size; (void)room; (void)name; h->starts++; strcat(h->order, id); return S_OK; }
static HRESULT WINAPI hears_step(Hears *h, const char *id, DWORD phase, const char *name, const char *text, DWORD done, DWORD all) {
    (void)id; (void)phase; (void)name; (void)text; if (done <= all) h->steps++; return h->give_up == 1 ? E_ABORT : S_OK; }
static HRESULT WINAPI hears_stop(Hears *h, const char *id, HRESULT r, DWORD phase, const char *name, DWORD status) { (void)id; (void)phase; (void)name; (void)status; h->stops++; h->part = r; return S_OK; }
static HRESULT WINAPI hears_end(Hears *h, HRESULT r, const char *text, DWORD status) { (void)text; (void)status; h->all = r; SetEvent(h->end); return S_OK; }
static HRESULT WINAPI hears_problem(Hears *h, DWORD what, DWORD *act) { (void)what; (void)act; h->problems++; return S_FALSE; }
static void *hears_methods[] = { hears_ask, hears_add, hears_release, hears_status, hears_begin, hears_start, hears_step, hears_stop, hears_end, hears_problem };
#define METHOD(o, i, types) ((HRESULT(WINAPI *) types)(*(void ***)(o))[i])
static const GUID engine_class = { 0x6E449686, 0xC509, 0x11CF, { 0xAA, 0xFA, 0, 0xAA, 0, 0xB6, 1, 0x5C } }, engine_iid = { 0x6E449689, 0xC509, 0x11CF, { 0xAA, 0xFA, 0, 0xAA, 0, 0xB6, 1, 0x5C } };
static void *engine_for(Hears *h, const char *port, const char *id) {
    char url[100], folder[MAX_PATH], cif[MAX_PATH]; void *e = NULL;
    memset(h, 0, sizeof *h); h->f = hears_methods; h->count = 1; h->end = CreateEventA(NULL, TRUE, FALSE, NULL); h->part = h->all = 0x5555;
    snprintf(url, sizeof url, "http://127.0.0.1:%s/base", port); GetFullPathNameA("got", MAX_PATH, folder, NULL); GetFullPathNameA("t.cif", MAX_PATH, cif, NULL);
    CHECK(CoCreateInstance(&engine_class, NULL, CLSCTX_INPROC_SERVER, &engine_iid, &e) == S_OK && e);
    if (!e) return NULL;
    CHECK(METHOD(e, 10, (void *, void *))(e, h) == S_OK && h->count == 2);
    CHECK(METHOD(e, 16, (void *, const char *))(e, url) == S_OK && METHOD(e, 17, (void *, const char *))(e, folder) == S_OK && METHOD(e, 25, (void *, const char *))(e, cif) == S_OK);
    CHECK(METHOD(e, 12, (void *, const char *, DWORD, DWORD))(e, id, 1, 0) == S_OK);
    return e;
}
static void engine_end(void *e, Hears *h) {
    CHECK(METHOD(e, 11, (void *))(e) == S_OK && h->count == 1);
    METHOD(e, 2, (void *))(e); CloseHandle(h->end);
}
static void engine_fails(const char *port, const char *id, const char *file, HRESULT r) {
    Hears h; char at[100]; void *e = engine_for(&h, port, id); if (!e) return;
    snprintf(at, sizeof at, "got\\%s", file);
    CHECK(METHOD(e, 5, (void *, DWORD))(e, 0x10) == S_OK && WaitForSingleObject(h.end, 30000) == WAIT_OBJECT_0);
    if (h.part != r || h.all != r || h.problems != 1 || h.stops != 1 || there(at)) { failed++; printf("  %s: part %lx, all %lx, problems %d, stops %d, file %d\n", id, h.part, h.all, h.problems, h.stops, there(at)); }
    engine_end(e, &h);
}
static void engine(const char *port) {
    char cif[2000] = "[Version]\r\nSignature=$Chicago$\r\n[Group]\r\nSectionType=Group\r\n"; Hears h; void *e, *file = NULL, *list = NULL, *c = NULL; DWORD sum = 0; int n = 0;
    static const char *names[] = { "Broken", "Page", "Missing", "Short", "Slow", "Changed", "Stranger" };
    CoInitialize(NULL);
    strcat(cif, "[Two]\r\nDisplayName=%Two%\r\nSectionType=Component\r\nPlatform=NT5\r\nSize=1,0\r\nURL1=\"two.cab\",3\r\nURL2=\"big.cab\",3\r\nDependencies=One,Other\r\n"
        "[One]\r\nDisplayName=First\r\nSectionType=Component\r\nSize=2,0\r\nURL1=\"one.cab\",3\r\n[Other]\r\nSectionType=Component\r\nPlatform=Win98\r\nSize=1,0\r\nURL1=\"no.cab\",3\r\n");
    for (int i = 0; i < 7; i++) sprintf(cif + strlen(cif), "[%s]\r\nSectionType=Component\r\nPlatform=NT5\r\nSize=300,0\r\nURL1=\"%s.cab\",3\r\n", names[i], names[i]);
    strcat(cif, "[Strings]\r\nTwo=\"Second\"\r\n"); for (char *p = cif; (p = strstr(p, "URL1=\"")); ) for (p += 6; *p != '"'; p++) *p |= *p == '.' ? 0 : 32;
    put("t.cif", cif);
    if (!(e = engine_for(&h, port, "Two"))) return;
    CHECK(METHOD(e, 12, (void *, const char *, DWORD, DWORD))(e, "Nobody", 1, 0) != S_OK);
    /* What was chosen, and how much it is. */
    CHECK(METHOD(e, 26, (void *, void **))(e, &file) == S_OK && file && METHOD(file, 3, (void *, void **, DWORD, void *))(file, &list, 0, NULL) == S_OK && list);
    while (list && METHOD(list, 3, (void *, void **))(list, &c) == S_OK) { n++; if (METHOD(c, 32, (void *))(c) == 1 && METHOD(c, 30, (void *))(c)) sum += METHOD(c, 34, (void *))(c); }
    CHECK(n == 10 && sum == 3 && !c);
    if (list) METHOD(list, 2, (void *))(list);
    if (file) METHOD(file, 2, (void *))(file);
    CHECK(METHOD(e, 5, (void *, DWORD))(e, 0x10) == S_OK && WaitForSingleObject(h.end, 30000) == WAIT_OBJECT_0);
    CHECK(h.all == S_OK && h.part == S_OK && h.starts == 2 && h.stops == 2 && h.problems == 0 && h.steps >= 2 && h.most == 3 && !strcmp(h.order, "OneTwo"));
    CHECK(there("got\\one.cab") && there("got\\two.cab") && there("got\\big.cab") && !there("got\\no.cab"));
    engine_end(e, &h);
    engine_fails(port, "Missing", "missing.cab", 0x800C0006); engine_fails(port, "Short", "short.cab", 0x800C0008);
    engine_fails(port, "Page", "page.cab", 0x8007000B); engine_fails(port, "Broken", "broken.cab", 0x8007000B);
    /* TRUST_E_BAD_DIGEST, and CERT_E_UNTRUSTEDROOT. */
    engine_fails(port, "Changed", "changed.cab", 0x80096010); engine_fails(port, "Stranger", "stranger.cab", 0x800B0109);
    engine_fails("1", "One", "nothing.cab", 0x800C0005);
    /* The program gives up: by an answer, and by taking its object away while the server says nothing more. */
    DeleteFileA("got\\big.cab");
    if ((e = engine_for(&h, port, "Two"))) {
        h.give_up = 1;
        CHECK(METHOD(e, 5, (void *, DWORD))(e, 0x10) == S_OK && WaitForSingleObject(h.end, 30000) == WAIT_OBJECT_0);
        CHECK(h.all == E_ABORT && h.problems == 0 && !there("got\\big.cab"));
        engine_end(e, &h);
    }
    if ((e = engine_for(&h, port, "Slow"))) {
        CHECK(METHOD(e, 5, (void *, DWORD))(e, 0x10) == S_OK);
        for (int i = 0; i < 200 && h.steps < 2; i++) Sleep(20);
        DWORD t = GetTickCount(); HANDLE end = h.end;
        CHECK(h.steps >= 2 && METHOD(e, 11, (void *))(e) == S_OK && h.count == 1 && GetTickCount() - t < 2000);
        METHOD(e, 2, (void *))(e);
        /* Nothing is told any more, and the file goes. */
        n = h.steps; CHECK(WaitForSingleObject(end, 10000) == WAIT_TIMEOUT && h.steps == n && h.stops == 0 && !there("got\\slow.cab"));
    }
}

int main(int argc, char **argv) {
    const char *p = argc > 1 ? argv[1] : "";
    if (!strcmp(p, "run")) { /* run PROGRAM ARGUMENTS */
        char l[600] = ""; for (int i = 2; i < argc; i++) { strcat(l, argv[i]); strcat(l, " "); }
        STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION i; DWORD x = 99; if (!CreateProcessA(NULL, l, NULL, NULL, TRUE, 0, NULL, NULL, &s, &i)) { printf("not started: %lu\n", GetLastError()); return 99; }
        WaitForSingleObject(i.hProcess, INFINITE); GetExitCodeProcess(i.hProcess, &x); return (int)x;
    }
    if (!strcmp(p, "base")) { CHECK((ULONG_PTR)GetModuleHandleA(NULL) == ((ULONG_PTR)1 << 16 << 16)); void *q = malloc(1000); CHECK(q); free(q); }
    else if (!strcmp(p, "fusion")) fusion(0); else if (!strcmp(p, "unfusion")) fusion(1); else if (!strcmp(p, "engine") && argc > 2) engine(argv[2]); else if (!strcmp(p, "inf")) inf(); else if (!strcmp(p, "rights")) rights();
    else if (!strcmp(p, "versions")) versions(); else if (!strcmp(p, "delay")) delay(); else if (!strcmp(p, "media")) media(); else if (!strcmp(p, "names")) names(); else if (!strcmp(p, "over")) over();
    else { printf("no such part\n"); return 2; }
    printf("%s: done, %d failed\n", p, failed);
    return failed;
}
