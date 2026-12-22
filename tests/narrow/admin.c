// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// advapi32: privileges' names, entries for objects in access control lists, private objects' descriptors, services in
// lists, a signature by RSA, the hardware profile, and the registry's rarer functions.
#include <windows.h>
#include <wincrypt.h>
#include <aclapi.h>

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

static char t[4000];
static WCHAR w[1000];
static void privileges(void) {
    LUID id;
    DWORD n = 100, language = 0;
    LookupPrivilegeValueA(NULL, "SeDebugPrivilege", &id);
    say("privileges: %d", LookupPrivilegeNameA(NULL, &id, t, &n));
    say(" %s %lu", t, n);
    n = 3;
    say(" %d", LookupPrivilegeNameW(NULL, &id, w, &n));
    say(" %lu %lu", GetLastError(), n);
    n = 100;
    say(" %d", LookupPrivilegeDisplayNameA(NULL, "SeDebugPrivilege", t, &n, &language));
    say(" %s %lx", t, language);
    say(" %d %d\n", AreAllAccessesGranted(7, 3), AreAnyAccessesGranted(4, 3));
}
static void lists(void) {
    static DWORD_PTR room[64];
    ACL *acl = (ACL *)room;
    SID_IDENTIFIER_AUTHORITY world = SECURITY_WORLD_SID_AUTHORITY;
    PSID everyone;
    GUID type = { 1, 2, 3, { 4 } };
    void *free = NULL, *entry = NULL;
    AllocateAndInitializeSid(&world, 1, 0, 0, 0, 0, 0, 0, 0, 0, &everyone);
    say("lists: %d", InitializeAcl(acl, 200, ACL_REVISION_DS));
    say(" %d", AddAccessAllowedObjectAce(acl, ACL_REVISION_DS, 0, 1, &type, NULL, everyone));
    say(" %d", AddAuditAccessAce(acl, ACL_REVISION_DS, 2, everyone, TRUE, FALSE));
    say(" %d", GetAce(acl, 0, &entry));
    ACCESS_ALLOWED_OBJECT_ACE *a = entry;
    say(" %d %d %lu %lu", a->Header.AceType, a->Header.AceSize, a->Flags, a->ObjectType.Data1);
    say(" %d", GetAce(acl, 1, &entry));
    say(" %d %x", ((ACE_HEADER *)entry)->AceType, ((ACE_HEADER *)entry)->AceFlags);
    say(" %d", FindFirstFreeAce(acl, &free));
    say(" %d %d\n", (int)((char *)free - (char *)acl), IsValidAcl(acl));
    PSECURITY_DESCRIPTOR one = NULL;
    SECURITY_DESCRIPTOR new;
    GENERIC_MAPPING map = { 1, 2, 4, 7 };
    DWORD n = 0;
    HANDLE token;
    OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token);
    say("private: %d", CreatePrivateObjectSecurity(NULL, NULL, &one, FALSE, token, &map));
    InitializeSecurityDescriptor(&new, 1);
    SetSecurityDescriptorDacl(&new, TRUE, NULL, FALSE);
    say(" %d", SetPrivateObjectSecurity(DACL_SECURITY_INFORMATION, &new, &one, &map, token));
    say(" %d", GetPrivateObjectSecurity(one, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, t, sizeof t, &n));
    BOOL present = 0, defaulted = 0;
    ACL *got = acl;
    GetSecurityDescriptorDacl(t, &present, &got, &defaulted);
    say(" %d %d", present, got == NULL);
    say(" %d\n", DestroyPrivateObjectSecurity(&one));
    CloseHandle(token);
    EXPLICIT_ACCESSA e;
    BuildExplicitAccessWithNameA(&e, "Everyone", 5, GRANT_ACCESS, 0);
    say("trustees: %s %d", GetTrusteeNameA(&e.Trustee), GetTrusteeFormA(&e.Trustee) == TRUSTEE_IS_NAME);
    ACCESS_MASK mask = 0;
    ACL *made = NULL;
    say(" %lu", SetEntriesInAclA(1, &e, NULL, &made));
    say(" %lu", GetEffectiveRightsFromAclA(made, &e.Trustee, &mask));
    say(" %lx\n", mask);
    LocalFree(made);
    FreeSid(everyone);
}
static void services(void) {
    SC_HANDLE m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE);
    DWORD needed = 0, count = 0, resume = 0;
    say("services: %d", EnumServicesStatusExA(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, NULL, 0, &needed, &count, &resume, NULL));
    say(" %d %lu", GetLastError() == ERROR_MORE_DATA, count);
    void *p = HeapAlloc(GetProcessHeap(), 0, needed);
    resume = 0;
    say(" %d", EnumServicesStatusExA(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, p, needed, &needed, &count, &resume, NULL));
    ENUM_SERVICE_STATUS_PROCESSA *l = p;
    int found = 0;
    for (DWORD i = 0; i < count; i++) if (!lstrcmpiA(l[i].lpServiceName, "Audiosrv")) { found = 1; say(" %s %lu", l[i].lpDisplayName, l[i].ServiceStatusProcess.dwCurrentState); }
    say(" %d %lu", found, resume);
    // In parts: as many as there are at once.
    DWORD whole = count, sum = 0, size = needed;
    resume = 0;
    for (int i = 0; i < 200; i++) {
        BOOL r = EnumServicesStatusW(m, SERVICE_WIN32, SERVICE_STATE_ALL, (void *)t, 600, &size, &count, &resume);
        sum += count;
        if (r || GetLastError() != ERROR_MORE_DATA) break;
    }
    say(" %d", sum == whole);
    DWORD n = 100;
    say(" %d", GetServiceDisplayNameA(m, "Dnscache", t, &n));
    say(" %s %lu", t, n);
    n = 100;
    say(" %d", GetServiceKeyNameA(m, "DNS Client", t, &n));
    say(" %s", t);
    say(" %d", GetServiceKeyNameA(m, "No such service", t, &n));
    say(" %lu\n", GetLastError());
    HeapFree(GetProcessHeap(), 0, p);
    CloseServiceHandle(m);
}
// A public key of RSA with 1024 bits, made for this test, and its signature of the SHA-256 of "signed text", the last bytes first.
static const BYTE key[] = { 6, 2, 0, 0, 0, 0x24, 0, 0, 'R', 'S', 'A', '1', 0, 4, 0, 0, 1, 0, 1, 0, 0x7f, 0xef, 0xa0, 0xe4, 0x0d, 0x50, 0x0f, 0x10, 0x54, 0xbb, 0xfc, 0x48, 0xb6, 0xb5, 0x11, 0xce, 0xfd, 0xee, 0x90, 0x35, 0x47, 0xfc, 0x04, 0xcb, 0xb3, 0x79, 0xf7, 0xf8, 0x9d, 0x32, 0xde, 0xdc, 0x9a, 0x6e, 0xfe, 0x4f, 0x55, 0xf5, 0xb2, 0xe3, 0xf0, 0x0f, 0x2f, 0xa5, 0x02, 0xae, 0x3d, 0xa7, 0xbc, 0xaf, 0x0f, 0x24, 0x4c, 0x02, 0x95, 0x26, 0xd8, 0xdb, 0x48, 0xad, 0x04, 0xce, 0x8e, 0x6a, 0x99, 0xf4, 0xf0, 0x61, 0xd4, 0x96, 0x16, 0x35, 0x8f, 0xb9, 0x42, 0x7f, 0xf0, 0x4e, 0xeb, 0x88, 0xe8, 0x2e, 0x8b, 0x5f, 0xcf, 0x73, 0x24, 0x5c, 0xb3, 0xba, 0x37, 0x30, 0x2f, 0xcc, 0xf4, 0x4b, 0x0c, 0xfd, 0x42, 0x25, 0x8b, 0x2c, 0xf7, 0x85, 0x38, 0x61, 0x86, 0xb0, 0xf7, 0xc2, 0x4a, 0x1b, 0xe2, 0xee, 0x99, 0x91, 0x99, 0x5b, 0x45, 0xa6, 0xc3, 0xae, 0x6a, 0x0f, 0xc1, 0x27, 0x39, 0xa4 };
static BYTE sign[] = { 0x24, 0xe0, 0x29, 0x3f, 0xd8, 0xff, 0x78, 0x18, 0xca, 0xf4, 0x11, 0x61, 0xb9, 0x12, 0xa9, 0x93, 0xe0, 0xfc, 0x67, 0xa1, 0x68, 0x86, 0xc4, 0x6d, 0x14, 0xa6, 0x82, 0xeb, 0x18, 0x03, 0xeb, 0xc8, 0xa4, 0xa6, 0xcb, 0xcd, 0xaa, 0x10, 0x63, 0x23, 0x07, 0xc6, 0xf7, 0xfc, 0xc2, 0x2e, 0x49, 0xad, 0x5c, 0x94, 0xbd, 0x43, 0x7f, 0x77, 0x95, 0xd0, 0xf9, 0xba, 0x46, 0xce, 0x63, 0x42, 0xd4, 0x12, 0x5d, 0x03, 0x7e, 0x02, 0xdb, 0x17, 0xca, 0xb9, 0xb1, 0x34, 0xfb, 0x2d, 0x4a, 0xbb, 0xf3, 0xfa, 0xab, 0xaa, 0xe4, 0x4d, 0x27, 0x9b, 0x40, 0x09, 0x43, 0xdb, 0x99, 0x97, 0x44, 0xde, 0xba, 0xde, 0x9f, 0x95, 0xe7, 0x28, 0xc5, 0x9d, 0x6a, 0xe2, 0x14, 0x61, 0xbc, 0x4e, 0x4a, 0x9c, 0x99, 0x3a, 0xd8, 0xf3, 0x2c, 0x7f, 0xc9, 0x4d, 0xed, 0x00, 0x40, 0x7f, 0xe9, 0x5e, 0x62, 0x3f, 0x19, 0x82 };
static void signatures(void) {
    HCRYPTPROV p = 0;
    HCRYPTKEY k = 0;
    HCRYPTHASH h = 0;
    DWORD kind = 0, n = sizeof t;
    say("signatures: %d", CryptAcquireContextA(&p, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT));
    say(" %d", CryptImportKey(p, key, sizeof key, 0, 0, &k));
    say(" %d", CryptCreateHash(p, CALG_SHA_256, 0, 0, &h));
    say(" %d", CryptHashData(h, (const BYTE *)"signed text", 11, 0));
    say(" %d", CryptVerifySignatureA(h, sign, 128, k, NULL, 0));
    sign[5] ^= 1;
    say(" %d", CryptVerifySignatureA(h, sign, 128, k, NULL, 0));
    say(" %lx", GetLastError());
    say(" %d", CryptEnumProviderTypesA(1, NULL, 0, &kind, t, &n));
    say(" %lu %s %lu\n", kind, t, n);
    CryptDestroyHash(h);
    CryptDestroyKey(k);
    CryptReleaseContext(p, 0);
}
static void rest(void) {
    HW_PROFILE_INFOA a, b;
    HW_PROFILE_INFOW c;
    say("profile: %d %d", GetCurrentHwProfileA(&a), GetCurrentHwProfileA(&b));
    say(" %d %d %d", GetCurrentHwProfileW(&c), lstrlenA(a.szHwProfileGuid), lstrcmpA(a.szHwProfileGuid, b.szHwProfileGuid));
    say(" %s %ls\n", a.szHwProfileName, c.szHwProfileName);
    HKEY k = NULL;
    LONG (WINAPI *copy)(HKEY, LPCSTR, HKEY) = (void *)GetProcAddress(GetModuleHandleA("advapi32.dll"), "RegCopyTreeA");
    LONG (WINAPI *rename)(HKEY, LPCWSTR, LPCWSTR) = (void *)GetProcAddress(GetModuleHandleA("advapi32.dll"), "RegRenameKey");
    LONG (WINAPI *text)(HKEY, LPCWSTR, LPWSTR, DWORD, DWORD *, DWORD, LPCWSTR) = (void *)GetProcAddress(GetModuleHandleA("advapi32.dll"), "RegLoadMUIStringW");
    RegCreateKeyA(HKEY_CURRENT_USER, "Software\\MastAdmin\\From\\Below", &k);
    RegSetValueExA(k, "Text", 0, REG_SZ, (const BYTE *)"plain", 6);
    RegCloseKey(k);
    RegCreateKeyA(HKEY_CURRENT_USER, "Software\\MastAdmin\\To", &k);
    say("registry: %ld", copy(HKEY_CURRENT_USER, "Software\\MastAdmin\\From", k));
    say(" %ld", rename(k, L"Below", L"Other"));
    RegCloseKey(k);
    say(" %ld", RegOpenKeyA(HKEY_CURRENT_USER, "Software\\MastAdmin\\To\\Below", &k));
    say(" %ld", RegOpenKeyA(HKEY_CURRENT_USER, "Software\\MastAdmin\\To\\Other", &k));
    DWORD n = 0;
    say(" %ld", text(k, L"Text", w, sizeof w, &n, 0, NULL));
    say(" %ls %lu", w, n);
    n = 0;
    say(" %ld", RegGetKeySecurity(k, OWNER_SECURITY_INFORMATION, NULL, &n));
    say(" %d", n > 20);
    RegCloseKey(k);
    RegOpenKeyA(HKEY_CURRENT_USER, "Software", &k);
    say(" %ld\n", RegDeleteTreeA(k, "MastAdmin"));
    RegCloseKey(k);
    BYTE secret[24];
    BOOLEAN (WINAPI *hide)(void *, ULONG, ULONG) = (void *)GetProcAddress(GetModuleHandleA("advapi32.dll"), "SystemFunction040");
    BOOLEAN (WINAPI *show)(void *, ULONG, ULONG) = (void *)GetProcAddress(GetModuleHandleA("advapi32.dll"), "SystemFunction041");
    memcpy(secret, "a secret of 24 bytes....", 24);
    say("memory: %x", hide(secret, 24, 0));
    say(" %d %d", memcmp(secret, "a secret of 24 b", 16) != 0, memcmp(secret + 16, "ytes....", 8) != 0);
    say(" %x", show(secret, 24, 0));
    say(" %d %x\n", memcmp(secret, "a secret of 24 bytes....", 24), hide(secret, 7, 0) != 0);
}
void start(void) {
    privileges();
    lists();
    services();
    signatures();
    rest();
    ExitProcess(0);
}
