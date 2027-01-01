// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// advapi32's security, ETW, event log and CryptoAPI; crypt32; dbghelp; and user32's queue and keys.

#include "../test.h"

static u8 b[4096], c[4096];
static u32 n;

static void sids(void) {
    u8 nt[6] = {0, 0, 0, 0, 0, 5}; void *sid = 0; char *text = 0;
    FOR(AllocateAndInitializeSid); CASE("BUILTIN\\Administrators"); LAST(AllocateAndInitializeSid(nt, 2, 32, 544, 0, 0, 0, 0, 0, 0, &sid), 1, ANY);
    FOR(GetLengthSid); CASE("two subauthorities"); IS("result", GetLengthSid(sid), 16);
    FOR(ConvertSidToStringSidA); CASE("as text"); LAST(ConvertSidToStringSidA(sid, &text), 1, ANY); TEXT("text", text, "S-1-5-32-544"); LocalFree(text);
    FOR(IsWellKnownSid); CASE("WinBuiltinAdministratorsSid"); IS("result", IsWellKnownSid(sid, 26), 1); CASE("not WinBuiltinUsersSid"); IS("result", IsWellKnownSid(sid, 27), 0);
    n = sizeof b; FOR(CreateWellKnownSid); CASE("WinBuiltinAdministratorsSid"); LAST(CreateWellKnownSid(26, 0, b, &n), 1, ANY); IS("size", n, 16);
    FOR(EqualSid); CASE("the same"); IS("result", EqualSid(sid, b), 1);
    n = 4; FOR(CreateWellKnownSid); CASE("too small"); LAST(CreateWellKnownSid(1, 0, b, &n), 0, ERROR_INSUFFICIENT_BUFFER); IS("size", n, 12);
    FOR(FreeSid); CASE("one of AllocateAndInitializeSid"); IS("result", FreeSid(sid), 0);
    FOR(ConvertStringSidToSidA); CASE("Everyone"); LAST(ConvertStringSidToSidA("S-1-1-0", &sid), 1, ANY); IS("WinWorldSid", IsWellKnownSid(sid, 1), 1); LocalFree(sid);
    CASE("an abbreviation"); LAST(ConvertStringSidToSidA("BU", &sid), 1, ANY); IS("WinBuiltinUsersSid", IsWellKnownSid(sid, 27), 1); LocalFree(sid);
    CASE("not a SID"); LAST(ConvertStringSidToSidA("S-x", &sid), 0, 1337);
    char name[64], domain[64]; u32 nn = 64, dn = 64, use = 0;
    n = sizeof b; CreateWellKnownSid(22, 0, b, &n);
    FOR(LookupAccountSidA); CASE("LocalSystem"); LAST(LookupAccountSidA(0, b, name, &nn, domain, &dn, &use), 1, ANY); TEXT("name", name, "SYSTEM"); TEXT("domain", domain, "NT AUTHORITY"); IS("SidTypeWellKnownGroup", use, 5);
}

static void acls(void) {
    u8 world[16]; u32 size = 16; CreateWellKnownSid(1, 0, world, &size);
    FOR(InitializeAcl); CASE("ACL_REVISION"); LAST(InitializeAcl(b, 256, 2), 1, ANY);
    FOR(AddAccessAllowedAce); CASE("Everyone may read"); LAST(AddAccessAllowedAce(b, 2, 0x80000000u, world), 1, ANY);
    FOR(AddAccessDeniedAce); CASE("Everyone may not delete"); LAST(AddAccessDeniedAce(b, 2, 0x10000, world), 1, ANY);
    u32 info[3]; FOR(GetAclInformation); CASE("AclSizeInformation"); LAST(GetAclInformation(b, info, 12, 2), 1, ANY); IS("aces", info[0], 2); IS("used", info[1], 8 + 2 * 20); IS("free", info[2], 256 - 48);
    void *ace; FOR(GetAce); CASE("the second"); LAST(GetAce(b, 1, &ace), 1, ANY); IS("ACCESS_DENIED_ACE_TYPE", *(u8 *)ace, 1); IS("mask", *(u32 *)((u8 *)ace + 4), 0x10000);
    CASE("past the last"); LAST(GetAce(b, 2, &ace), 0, ERROR_INVALID_PARAMETER);
    FOR(DeleteAce); CASE("the first"); LAST(DeleteAce(b, 0), 1, ANY); GetAclInformation(b, info, 12, 2); IS("aces", info[0], 1);
    FOR(IsValidAcl); CASE("one ACE"); IS("result", IsValidAcl(b), 1);
}

static void descriptors(void) {
    void *sd = 0; char *text = 0; u32 size = 0;
    FOR(ConvertStringSecurityDescriptorToSecurityDescriptorA); CASE("owner, group and a DACL");
    LAST(ConvertStringSecurityDescriptorToSecurityDescriptorA("O:BAG:SYD:(A;;GA;;;WD)(D;OICI;FA;;;AN)", 1, &sd, &size), 1, ANY);
    FOR(IsValidSecurityDescriptor); CASE("that one"); IS("result", IsValidSecurityDescriptor(sd), 1);
    i32 present = 0, defaulted = 1; void *acl = 0;
    FOR(GetSecurityDescriptorDacl); CASE("that one"); LAST(GetSecurityDescriptorDacl(sd, &present, &acl, &defaulted), 1, ANY); IS("present", present, 1); IS("defaulted", defaulted, 0); u32 info[3]; GetAclInformation(acl, info, 12, 2); IS("aces", info[0], 2);
    FOR(ConvertSecurityDescriptorToStringSecurityDescriptorA); CASE("the same text"); LAST(ConvertSecurityDescriptorToStringSecurityDescriptorA(sd, 1, 7, &text, 0), 1, ANY); TEXT("text", text, "O:BAG:SYD:(A;;GA;;;WD)(D;OICI;FA;;;AN)"); LocalFree(text);
    FOR(GetSecurityDescriptorLength); CASE("self-relative"); IS("result", GetSecurityDescriptorLength(sd), size);
    LocalFree(sd);
    FOR(InitializeSecurityDescriptor); CASE("SECURITY_DESCRIPTOR_REVISION"); LAST(InitializeSecurityDescriptor(c, 1), 1, ANY);
    FOR(SetSecurityDescriptorDacl); CASE("no DACL: everyone may"); LAST(SetSecurityDescriptorDacl(c, 1, 0, 0), 1, ANY);
    u32 control; u32 revision; FOR(GetSecurityDescriptorControl); CASE("SE_DACL_PRESENT"); LAST(GetSecurityDescriptorControl(c, &control, &revision), 1, ANY); IS("control", control & 0xFFFF, 4); IS("revision", revision, 1);
    void *owner = 0; FOR(GetNamedSecurityInfoA); CASE("a folder's owner"); IS("result", GetNamedSecurityInfoA("C:\\Windows", 1, 1 | 4, &owner, 0, &acl, 0, &sd), 0); IS("valid owner", IsValidSid(owner), 1); IS("a DACL", acl != 0, 1); LocalFree(sd);
    CASE("none"); IS("result", GetNamedSecurityInfoA("C:\\No such folder", 1, 1, &owner, 0, 0, 0, &sd), ERROR_FILE_NOT_FOUND);
    u8 system[16]; n = sizeof system; CreateWellKnownSid(22, 0, system, &n);
    FOR(SetNamedSecurityInfoA); CASE("SYSTEM as the owner, by a user"); IS("result", SetNamedSecurityInfoA("C:\\Windows\\Temp", 1, 1, system, 0, 0, 0), 1307);
    CASE("an owner without OWNER_SECURITY_INFORMATION"); IS("result", SetNamedSecurityInfoA("C:\\Windows\\Temp", 1, 0, system, 0, 0, 0), 0);
    // A DACL of zeros, to inherit the folder's ACEs, as WiX's Burn sets on the files that it caches; and one that isn't valid.
    u8 zeros[8] = {0}, broken[8] = {2, 0, 4, 0, 1, 0, 0, 0};
    CASE("UNPROTECTED_DACL_SECURITY_INFORMATION with a DACL of zeros"); IS("result", SetNamedSecurityInfoA("C:\\Windows\\Temp", 1, 0x20000004, 0, 0, zeros, 0), 0);
    CASE("a DACL whose size is too small"); IS("result", SetNamedSecurityInfoA("C:\\Windows\\Temp", 1, 4, 0, 0, broken, 0), 1336);
}

static void tokens(void) {
    HANDLE token = 0; u32 size = 0;
    FOR(OpenProcessToken); CASE("TOKEN_QUERY"); LAST(OpenProcessToken((HANDLE)-1, 8, &token), 1, ANY);
    FOR(GetTokenInformation); CASE("TokenUser's size"); LAST(GetTokenInformation(token, 1, 0, 0, &size), 0, ERROR_INSUFFICIENT_BUFFER); TRUE_("size", size >= 16 + 12);
    CASE("TokenUser"); LAST(GetTokenInformation(token, 1, b, sizeof b, &size), 1, ANY); IS("valid", IsValidSid(*(void **)b), 1);
    CASE("TokenElevation"); u32 elevated = 7; LAST(GetTokenInformation(token, 20, &elevated, 4, &size), 1, ANY); IS("not elevated", elevated, 0);
    CASE("TokenIntegrityLevel"); LAST(GetTokenInformation(token, 25, b, sizeof b, &size), 1, ANY); u8 *label = *(u8 **)b; IS("authority", label[7], 16); IS("SECURITY_MANDATORY_MEDIUM_RID", *(u32 *)(label + 8), 0x2000);
    u8 users[16]; u32 n2 = 16; CreateWellKnownSid(27, 0, users, &n2); i32 member = 0;
    FOR(CheckTokenMembership); CASE("BUILTIN\\Users"); LAST(CheckTokenMembership(0, users, &member), 1, ANY); IS("member", member, 1);
    n2 = 16; CreateWellKnownSid(26, 0, users, &n2); CASE("BUILTIN\\Administrators, for denying only"); CheckTokenMembership(0, users, &member); IS("member", member, 0);
    HANDLE t2 = 0; FOR(OpenThreadToken); CASE("a thread that doesn't impersonate"); LAST(OpenThreadToken((HANDLE)-2, 8, 0, &t2), 0, 1008);
    CloseHandle(token);
}

static void crypto(void) {
    u64 provider = 0, hash = 0;
    FOR(CryptAcquireContextW); CASE("PROV_RSA_AES, CRYPT_VERIFYCONTEXT"); LAST(CryptAcquireContextW(&provider, 0, 0, 24, 0xF0000000u), 1, ANY);
    FOR(CryptCreateHash); CASE("CALG_SHA_256"); LAST(CryptCreateHash(provider, 0x800C, 0, 0, &hash), 1, ANY);
    FOR(CryptHashData); CASE("abc"); LAST(CryptHashData(hash, "abc", 3, 0), 1, ANY);
    u8 want[32] = {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
    n = 32; FOR(CryptGetHashParam); CASE("HP_HASHVAL"); SEE("windows/win32/seccrypto/hash-and-signature-algorithms"); LAST(CryptGetHashParam(hash, 2, b, &n, 0), 1, ANY); IS("size", n, 32); IS("FIPS 180's digest of abc", same_bytes(b, want, 32), 1);
    CASE("HP_HASHSIZE"); u32 hs = 0; n = 4; LAST(CryptGetHashParam(hash, 4, &hs, &n, 0), 1, ANY); IS("size", hs, 32);
    FOR(CryptHashData); CASE("after the value was read"); LAST(CryptHashData(hash, "x", 1, 0), 0, 0x8009000Cu);
    FOR(CryptDestroyHash); CASE("that one"); LAST(CryptDestroyHash(hash), 1, ANY);
    FOR(CryptCreateHash); CASE("an algorithm that isn't one"); LAST(CryptCreateHash(provider, 0x1234, 0, 0, &hash), 0, 0x80090008u);
    u32 type = 0; n = sizeof b; FOR(CryptEnumProvidersW); CASE("the first"); LAST(CryptEnumProvidersW(0, 0, 0, &type, b, &n), 1, ANY); IS("PROV_RSA_FULL", type, 1);
    n = sizeof b; CASE("after the last"); LAST(CryptEnumProvidersW(99, 0, 0, &type, b, &n), 0, ERROR_NO_MORE_ITEMS);
    u64 key = 0; FOR(CryptGetUserKey); CASE("there are no keys"); LAST(CryptGetUserKey(provider, 1, &key), 0, 0x8009000Du);
    CryptReleaseContext(provider, 0);
}

static void certificates(void) {
    HANDLE store = CertOpenSystemStoreW(0, L"ROOT");
    FOR(CertOpenSystemStoreW); CASE("ROOT"); TRUE_("result", store);
    const void *context = 0; u32 count = 0, good = 0;
    FOR(CertEnumCertificatesInStore); CASE("the Mac's roots");
    while ((context = CertEnumCertificatesInStore(store, context)) != 0) {
        count++;
        const u8 *ctx = context; u8 *info = *(u8 **)(ctx + 24);
        // A root is its own issuer, so its subject and issuer are the same name. X509_ASN_ENCODING alone is the kind, as Python wants it.
        if (*(u32 *)ctx == 1 && *(u32 *)(info + 48) == *(u32 *)(info + 80) && *(u64 *)(info + 72) > *(u64 *)(info + 64)) good++;
    }
    TRUE_("many", count > 20); IS("each decoded", good, count);
    context = CertFindCertificateInStore(store, 1, 0, 0x80007, L"Apple Root CA", 0);
    FOR(CertFindCertificateInStore); CASE("CERT_FIND_SUBJECT_STR_W"); TRUE_("found", context);
    wchar name[128];
    FOR(CertGetNameStringW); CASE("CERT_NAME_SIMPLE_DISPLAY_TYPE"); IS("result", CertGetNameStringW(context, 4, 0, 0, name, 128) > 1, 1); TRUE_("Apple", name[0] == 'A');
    n = 20; FOR(CertGetCertificateContextProperty); CASE("CERT_SHA1_HASH_PROP_ID"); LAST(CertGetCertificateContextProperty(context, 3, b, &n), 1, ANY); IS("size", n, 20);
    CASE("CERT_FRIENDLY_NAME_PROP_ID"); n = sizeof b; LAST(CertGetCertificateContextProperty(context, 11, b, &n), 0, 0x80092004u);
    const u8 *ctx = context; u32 der = *(u32 *)(ctx + 16); const u8 *bytes = *(u8 **)(ctx + 8);
    HANDLE memory = CertOpenStore((void *)2, 0, 0, 0, 0);
    FOR(CertAddEncodedCertificateToStore); CASE("a memory store"); LAST(CertAddEncodedCertificateToStore(memory, 1, bytes, der, 1, 0), 1, ANY);
    CASE("CERT_STORE_ADD_NEW again"); LAST(CertAddEncodedCertificateToStore(memory, 1, bytes, der, 1, 0), 0, 0x80092005u);
    FOR(CertFreeCertificateContext); CASE("a found one"); IS("result", CertFreeCertificateContext(context), 1);
    FOR(CertCloseStore); CASE("ROOT"); IS("result", CertCloseStore(store, 0), 1); CASE("memory"); IS("result", CertCloseStore(memory, 0), 1);
    n = sizeof b; FOR(CryptBinaryToStringA); CASE("CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF"); LAST(CryptBinaryToStringA("hello", 5, 0x40000001, (char *)b, &n), 1, ANY); TEXT("text", b, "aGVsbG8="); IS("length", n, 8);
    n = sizeof c; FOR(CryptStringToBinaryA); CASE("CRYPT_STRING_BASE64"); LAST(CryptStringToBinaryA("aGVsbG8=", 0, 1, c, &n, 0, 0), 1, ANY); IS("size", n, 5); IS("bytes", same_bytes(c, "hello", 5), 1);
}

static void symbols(void) {
    void *at = GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateFileW");
    u64 info[(88 + 128) / 8 + 1] = {0}; u8 *si = (u8 *)info; *(u32 *)si = 88; *(u32 *)(si + 80) = 128; u64 displacement = 7;
    FOR(SymInitialize); CASE("this process"); LAST(SymInitialize((HANDLE)-1, 0, 1), 1, ANY);
    FOR(SymFromAddr); CASE("an export"); LAST(SymFromAddr((HANDLE)-1, (u64)at, &displacement, si), 1, ANY); TEXT("name", si + 84, "CreateFileW"); IS("displacement", displacement, 0); IS("address", *(u64 *)(si + 56), (u64)at);
    FOR(SymGetModuleBase64); CASE("in kernel32"); IS("result", SymGetModuleBase64((HANDLE)-1, (u64)at), (u64)GetModuleHandleA("kernel32.dll"));
    char out[64]; FOR(UnDecorateSymbolName); CASE("a member function"); IS("result", UnDecorateSymbolName("?push@Stack@@QEAAXH@Z", out, 64, 0x1000), 11); TEXT("name", out, "Stack::push");
    CASE("a constructor"); UnDecorateSymbolName("??0Stack@@QEAA@XZ", out, 64, 0x1000); TEXT("name", out, "Stack::Stack");
    CASE("a name that isn't decorated"); UnDecorateSymbolName("plain", out, 64, 0); TEXT("name", out, "plain");
    FOR(SymCleanup); CASE("this process"); IS("result", SymCleanup((HANDLE)-1), 1);
}

static void queue(void) {
    u8 msg[48]; u32 me = GetCurrentThreadId();
    FOR(PeekMessageW); CASE("nothing yet"); IS("result", PeekMessageW(msg, 0, 0, 0, 1), 0);
    FOR(PostThreadMessageW); CASE("to this thread"); LAST(PostThreadMessageW(me, 0x400, 1, 2), 1, ANY);
    CASE("a thread that isn't"); LAST(PostThreadMessageW(0x7FFFFFF0, 0x400, 1, 2), 0, 1444);
    FOR(GetMessageW); CASE("the posted one"); IS("result", GetMessageW(msg, 0, 0, 0), 1); IS("message", *(u32 *)(msg + 8), 0x400); IS("wParam", *(u64 *)(msg + 16), 1); IS("lParam", *(u64 *)(msg + 24), 2);
    PostQuitMessage(3); CASE("WM_QUIT"); IS("result", GetMessageW(msg, 0, 0, 0), 0); IS("message", *(u32 *)(msg + 8), 0x12); IS("code", *(u64 *)(msg + 16), 3);
    FOR(MapVirtualKeyW); CASE("MAPVK_VK_TO_VSC of A"); IS("result", MapVirtualKeyW('A', 0), 30); CASE("MAPVK_VSC_TO_VK of the scan code of Enter"); IS("result", MapVirtualKeyW(28, 1), 0x0D); CASE("MAPVK_VK_TO_CHAR of VK_OEM_MINUS"); IS("result", MapVirtualKeyW(0xBD, 2), '-');
    FOR(GetSystemMetrics); CASE("SM_CXSCREEN"); TRUE_("result", GetSystemMetrics(0) > 0); CASE("SM_CMONITORS"); TRUE_("result", GetSystemMetrics(80) >= 1);
    FOR(CharUpperA); CASE("a string"); char t[] = "abc\xe9"; CharUpperA(t); TEXT("text", t, "ABC\xc9");
}

static void events(void) {
    u8 guid[16] = {1, 2, 3}; u64 reg = 0;
    FOR(EventRegister); CASE("a provider"); IS("result", EventRegister(guid, 0, 0, &reg), 0); TRUE_("handle", reg);
    FOR(EventEnabled); CASE("no session listens"); IS("result", EventEnabled(reg, b), 0);
    FOR(EventUnregister); CASE("that one"); IS("result", EventUnregister(reg), 0);
    HANDLE source = RegisterEventSourceW(0, L"Mast Conformance");
    FOR(RegisterEventSourceW); CASE("this machine"); TRUE_("result", source);
    const wchar *texts[1] = {L"a test"};
    FOR(ReportEventW); CASE("an information event"); LAST(ReportEventW(source, 4, 0, 1000, 0, 1, 0, texts, 0), 1, ANY);
    FOR(DeregisterEventSource); CASE("that one"); IS("result", DeregisterEventSource(source), 1);
    HANDLE key = 0, event = CreateEventW(0, 1, 0, 0);
    RegCreateKeyExA(HKCU, "Software\\Mast Watch", 0, 0, 0, 0xF003F, 0, &key, 0);
    FOR(RegNotifyChangeKeyValue); CASE("REG_NOTIFY_CHANGE_LAST_SET"); IS("result", RegNotifyChangeKeyValue(key, 0, 4, event, 1), 0);
    IS("not yet", WaitForSingleObject(event, 0), 0x102);
    RegSetValueExA(key, "x", 0, 1, "y", 2);
    CASE("a value is set"); IS("signaled", WaitForSingleObject(event, 0), 0);
    RegCloseKey(key); RegDeleteTreeA(HKCU, "Software\\Mast Watch"); RegDeleteKeyA(HKCU, "Software\\Mast Watch"); CloseHandle(event);
}

void test(void) { sids(); acls(); descriptors(); tokens(); crypto(); certificates(); symbols(); queue(); events(); }
