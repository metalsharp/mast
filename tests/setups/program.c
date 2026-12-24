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
    } else {
        ULONG how = 0;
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

int main(int argc, char **argv) {
    const char *p = argc > 1 ? argv[1] : "";
    if (!strcmp(p, "run")) { /* run PROGRAM ARGUMENTS */
        char l[600] = ""; for (int i = 2; i < argc; i++) { strcat(l, argv[i]); strcat(l, " "); }
        STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION i; DWORD x = 99; if (!CreateProcessA(NULL, l, NULL, NULL, TRUE, 0, NULL, NULL, &s, &i)) { printf("not started: %lu\n", GetLastError()); return 99; }
        WaitForSingleObject(i.hProcess, INFINITE); GetExitCodeProcess(i.hProcess, &x); return (int)x;
    }
    if (!strcmp(p, "base")) { CHECK((ULONG_PTR)GetModuleHandleA(NULL) == ((ULONG_PTR)1 << 16 << 16)); void *q = malloc(1000); CHECK(q); free(q); }
    else if (!strcmp(p, "fusion")) fusion(0); else if (!strcmp(p, "unfusion")) fusion(1); else if (!strcmp(p, "inf")) inf(); else if (!strcmp(p, "rights")) rights();
    else if (!strcmp(p, "versions")) versions(); else if (!strcmp(p, "delay")) delay(); else if (!strcmp(p, "media")) media(); else if (!strcmp(p, "names")) names(); else if (!strcmp(p, "over")) over();
    else { printf("no such part\n"); return 2; }
    printf("%s: done, %d failed\n", p, failed);
    return failed;
}
