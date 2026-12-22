// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// More of crypt32: OIDs, names' values, public keys, certificates that a program signs, signed messages, certificates as bytes, and PFX
// files that are made. What it prints is the same for 32-bit and 64-bit programs, see certs.txt.
#define _WIN32_WINNT 0x0A00
#define CRYPT_OID_INFO_HAS_EXTRA_FIELDS
#include <windows.h>
#include <wincrypt.h>
#include <ncrypt.h>
#include "certs.h"

#define ENCODING (X509_ASN_ENCODING | PKCS_7_ASN_ENCODING)
void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[600];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
static BOOL same(const void *a, const void *b, DWORD n) { const BYTE *p = a, *q = b; while (n--) if (*p++ != *q++) return FALSE; return TRUE; }

static void oid(const char *what, DWORD kind, const void *key, DWORD group) {
    PCCRYPT_OID_INFO i = CryptFindOIDInfo(kind, (void *)key, group);
    if (!i) { say("%s: none\n", what); return; }
    say("%s: %d %s %ls %d %x %ls %ls", what, i->cbSize == sizeof *i, i->pszOID, i->pwszName, i->dwGroupId, i->Algid, i->pwszCNGAlgid, i->pwszCNGExtraAlgid);
    if (i->ExtraInfo.cbData >= 4) say(" %x", *(DWORD *)i->ExtraInfo.pbData);
    say("\n");
}
static void oids(void) {
    ALG_ID sha256 = CALG_SHA_256, sign[2] = { CALG_SHA_256, CALG_RSA_SIGN };
    LPCWSTR pair[2] = { L"SHA384", L"ECDSA" };
    oid("oid", CRYPT_OID_INFO_OID_KEY, szOID_RSA_SHA256RSA, 0);
    oid("name", CRYPT_OID_INFO_NAME_KEY, L"SHA1", CRYPT_HASH_ALG_OID_GROUP_ID);
    oid("number", CRYPT_OID_INFO_ALGID_KEY, &sha256, 0);
    oid("signature", CRYPT_OID_INFO_SIGN_KEY, sign, CRYPT_SIGN_ALG_OID_GROUP_ID);
    oid("cng", CRYPT_OID_INFO_CNG_SIGN_KEY, pair, 0);
    oid("usage", CRYPT_OID_INFO_OID_KEY, szOID_PKIX_KP_SERVER_AUTH, 0);
    oid("other group", CRYPT_OID_INFO_OID_KEY, szOID_PKIX_KP_SERVER_AUTH, CRYPT_HASH_ALG_OID_GROUP_ID);
    oid("unknown", CRYPT_OID_INFO_OID_KEY, "1.2.3.4", 0);
}
static void values(void) {
    WCHAR w[40], some[] = L"\x00E4 text";
    char a[4];
    CERT_RDN_VALUE_BLOB v = { sizeof some - 2, (BYTE *)some }, p = { 5, (BYTE *)"plain" };
    DWORD n = CertRDNValueToStrW(CERT_RDN_UTF8_STRING, &v, w, 40);
    say("value: %d %d %d", n, w[0], w[5]);
    n = CertRDNValueToStrA(CERT_RDN_PRINTABLE_STRING, &p, a, 4);
    say(", cut %d %s", n, a);
    n = CertRDNValueToStrA(CERT_RDN_PRINTABLE_STRING, &p, NULL, 0);
    say(", needs %d\n", n);
    BYTE *m = CryptMemAlloc(8);
    m[0] = 7;
    m = CryptMemRealloc(m, 4000);
    say("memory: %d\n", m[0]);
    CryptMemFree(m);
}
static NCRYPT_KEY_HANDLE new_key(NCRYPT_PROV_HANDLE provider, LPCWSTR algorithm, DWORD policy) {
    NCRYPT_KEY_HANDLE key = 0;
    NCryptCreatePersistedKey(provider, &key, algorithm, NULL, 0, 0);
    if (policy) NCryptSetProperty(key, NCRYPT_EXPORT_POLICY_PROPERTY, (BYTE *)&policy, sizeof policy, 0);
    NCryptFinalizeKey(key, 0);
    return key;
}
// A public key goes out of ncrypt and into bcrypt, where it knows the other half's signature; and a certificate is made with it.
static PCCERT_CONTEXT keys(const char *what, NCRYPT_KEY_HANDLE key, const char *way, BOOL rsa) {
    DWORD n = 0, m = 0;
    CryptExportPublicKeyInfo(key, 0, ENCODING, NULL, &n);
    CERT_PUBLIC_KEY_INFO *info = LocalAlloc(0, n);
    BOOL done = CryptExportPublicKeyInfo(key, 0, ENCODING, info, &n);
    say("%s: %d %s", what, done, info->Algorithm.pszObjId);
    BCRYPT_KEY_HANDLE public = NULL;
    done = CryptImportPublicKeyInfoEx2(ENCODING, info, 0, NULL, &public);
    BYTE hash[32], signature[512];
    for (int i = 0; i < 32; i++) hash[i] = (BYTE)(i * 7);
    BCRYPT_PKCS1_PADDING_INFO padding = { BCRYPT_SHA256_ALGORITHM };
    SECURITY_STATUS r = NCryptSignHash(key, rsa ? &padding : NULL, hash, 32, signature, sizeof signature, &m, rsa ? BCRYPT_PAD_PKCS1 : 0);
    NTSTATUS good = BCryptVerifySignature(public, rsa ? &padding : NULL, hash, 32, signature, m, rsa ? BCRYPT_PAD_PKCS1 : 0);
    hash[3]++;
    NTSTATUS bad = BCryptVerifySignature(public, rsa ? &padding : NULL, hash, 32, signature, m, rsa ? BCRYPT_PAD_PKCS1 : 0);
    say(", import %d, sign %x, verify %x, wrong %x\n", done, r, good, bad);
    BCryptDestroyKey(public);

    BYTE name[100], serial[] = { 0x34, 0x12 }, use[] = { 3, 2, 7, 0x80 };
    CERT_NAME_BLOB subject = { sizeof name, name };
    CertStrToNameW(ENCODING, L"CN=made by hand", CERT_X500_NAME_STR, NULL, name, &subject.cbData, NULL);
    CERT_EXTENSION extension = { szOID_KEY_USAGE, TRUE, { sizeof use, use } };
    CERT_INFO c;
    memset(&c, 0, sizeof c);
    c.dwVersion = CERT_V3;
    c.SerialNumber.cbData = 2;
    c.SerialNumber.pbData = serial;
    c.SignatureAlgorithm.pszObjId = (char *)way;
    c.Issuer = c.Subject = subject;
    c.NotBefore.dwHighDateTime = 0x01DB0000;
    c.NotAfter.dwHighDateTime = 0x01E00000;
    c.SubjectPublicKeyInfo = *info;
    c.cExtension = 1;
    c.rgExtension = &extension;
    CRYPT_ALGORITHM_IDENTIFIER algorithm = { (char *)way, { 0, NULL } };
    BYTE encoded[2000];
    n = sizeof encoded;
    done = CryptSignAndEncodeCertificate(key, 0, X509_ASN_ENCODING, X509_CERT_TO_BE_SIGNED, &c, &algorithm, NULL, encoded, &n);
    say("  signed %d", done);
    PCCERT_CONTEXT x = CertCreateContext(CERT_STORE_CERTIFICATE_CONTEXT, ENCODING, encoded, n, 0, NULL);
    if (!x) { say(", no certificate %x\n", GetLastError()); return NULL; }
    WCHAR text[60];
    CertNameToStrW(ENCODING, &x->pCertInfo->Subject, CERT_X500_NAME_STR, text, 60);
    say(", %ls, serial %x, extensions %d, time %x", text, *(WORD *)x->pCertInfo->SerialNumber.pbData, x->pCertInfo->cExtension, x->pCertInfo->NotAfter.dwHighDateTime);
    done = CryptVerifyCertificateSignature(0, ENCODING, encoded, n, info);
    encoded[60] ^= 1;
    BOOL other = CryptVerifyCertificateSignature(0, ENCODING, encoded, n, info);
    say(", right %d, changed %d\n", done, other);
    if (rsa) {
        HCRYPTPROV provider = 0;
        HCRYPTKEY k = 0;
        CryptAcquireContextW(&provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT);
        done = CryptImportPublicKeyInfo(provider, ENCODING, info, &k);
        say("  into the CryptoAPI %d %d\n", done, k != 0);
        CryptDestroyKey(k);
        CryptReleaseContext(provider, 0);
    }
    LocalFree(info);
    CertSetCertificateContextProperty(x, CERT_NCRYPT_KEY_HANDLE_PROP_ID, 0, (void *)key);
    return x;
}
static void elements(PCCERT_CONTEXT x) {
    WCHAR friendly[] = L"a friend", back[20];
    CRYPT_DATA_BLOB b = { sizeof friendly, (BYTE *)friendly };
    CertSetCertificateContextProperty(x, CERT_FRIENDLY_NAME_PROP_ID, 0, &b);
    DWORD n = 0, kind = 9;
    CertSerializeCertificateStoreElement(x, 0, NULL, &n);
    BYTE *p = LocalAlloc(0, n);
    BOOL done = CertSerializeCertificateStoreElement(x, 0, p, &n);
    say("element: %d", done);
    HCERTSTORE store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    PCCERT_CONTEXT y = NULL;
    done = CertAddSerializedElementToStore(store, p, n, CERT_STORE_ADD_ALWAYS, 0, CERT_STORE_CERTIFICATE_CONTEXT_FLAG, &kind, (const void **)&y);
    DWORD size = sizeof back;
    back[0] = 0;
    BOOL has = y && CertGetCertificateContextProperty(y, CERT_FRIENDLY_NAME_PROP_ID, back, &size);
    say(", back %d, kind %d, the same %d, named %d %ls", done, kind, y && y->cbCertEncoded == x->cbCertEncoded && same(y->pbCertEncoded, x->pbCertEncoded, x->cbCertEncoded), has, back);
    CertFreeCertificateContext(y);
    done = CertAddSerializedElementToStore(store, p, 20, CERT_STORE_ADD_ALWAYS, 0, CERT_STORE_CERTIFICATE_CONTEXT_FLAG, NULL, NULL);
    say(", cut %d\n", done);
    CertCloseStore(store, 0);
    LocalFree(p);
}
static void files(PCCERT_CONTEXT a, PCCERT_CONTEXT b) {
    HCERTSTORE store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    CertAddCertificateContextToStore(store, a, CERT_STORE_ADD_ALWAYS, NULL);
    CertAddCertificateContextToStore(store, b, CERT_STORE_ADD_ALWAYS, NULL);
    CRYPT_DATA_BLOB f = { 0, NULL };
    BOOL asked = PFXExportCertStoreEx(store, &f, L"secret", NULL, EXPORT_PRIVATE_KEYS | REPORT_NO_PRIVATE_KEY | REPORT_NOT_ABLE_TO_EXPORT_PRIVATE_KEY);
    f.cbData += 16;
    f.pbData = LocalAlloc(0, f.cbData);
    BOOL done = PFXExportCertStoreEx(store, &f, L"secret", NULL, EXPORT_PRIVATE_KEYS | REPORT_NO_PRIVATE_KEY | REPORT_NOT_ABLE_TO_EXPORT_PRIVATE_KEY);
    say("pfx: %d %d", asked, done);
    HANDLE h = CreateFileW(L"made.pfx", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n;
    WriteFile(h, f.pbData, f.cbData, &n, NULL);
    CloseHandle(h);
    CertCloseStore(store, 0);
    store = PFXImportCertStore(&f, L"other", 0);
    say(", other password %d", store != NULL);
    store = PFXImportCertStore(&f, L"secret", 0);
    say(", back %d:", store != NULL);
    PCCERT_CONTEXT x = NULL;
    while ((x = CertEnumCertificatesInStore(store, x))) {
        HCRYPTPROV_OR_NCRYPT_KEY_HANDLE k = 0;
        DWORD spec = 0;
        BOOL has = CryptAcquireCertificatePrivateKey(x, CRYPT_ACQUIRE_ONLY_NCRYPT_KEY_FLAG | CRYPT_ACQUIRE_COMPARE_KEY_FLAG, NULL, &k, &spec, NULL);
        say(" key %d", has);
    }
    say("\n");
    // These keys weren't imported to leave again.
    CRYPT_DATA_BLOB g = { 0, NULL };
    done = PFXExportCertStore(store, &g, L"secret", EXPORT_PRIVATE_KEYS | REPORT_NOT_ABLE_TO_EXPORT_PRIVATE_KEY);
    DWORD error = GetLastError();
    say("not again: %d %x", done, error);
    done = PFXExportCertStore(store, &g, L"secret", 0);
    say(", without keys %d\n", done);
    CertCloseStore(store, 0);
}
static void messages(void) {
    CRYPT_VERIFY_MESSAGE_PARA p;
    memset(&p, 0, sizeof p);
    p.cbSize = sizeof p;
    p.dwMsgAndCertEncodingType = ENCODING;
    char text[40];
    DWORD n = sizeof text;
    PCCERT_CONTEXT x = NULL;
    BOOL done = CryptVerifyMessageSignature(&p, 0, message, sizeof message, (BYTE *)text, &n, &x);
    WCHAR name[40] = L"";
    if (x) CertGetNameStringW(x, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, name, 40);
    text[done ? n : 0] = 0;
    say("message: %d \"%s\" by %ls", done, text, name);
    CertFreeCertificateContext(x);
    BYTE *c = LocalAlloc(0, sizeof message);
    memcpy(c, message, sizeof message);
    for (DWORD i = 0; i + 11 < sizeof message; i++) if (same(c + i, "signed text", 11)) { c[i] = 'S'; break; }
    done = CryptVerifyMessageSignature(&p, 0, c, sizeof message, NULL, NULL, NULL);
    DWORD error = GetLastError();
    say(", changed %d %x", done, error);
    done = CryptVerifyMessageSignature(&p, 1, message, sizeof message, NULL, NULL, NULL);
    error = GetLastError();
    say(", second signer %d %x\n", done, error);
    LocalFree(c);
}
void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    oids();
    values();
    NCRYPT_PROV_HANDLE provider = 0;
    NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0);
    NCRYPT_KEY_HANDLE r = new_key(provider, BCRYPT_RSA_ALGORITHM, NCRYPT_ALLOW_EXPORT_FLAG | NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG);
    NCRYPT_KEY_HANDLE e = new_key(provider, BCRYPT_ECDSA_P256_ALGORITHM, NCRYPT_ALLOW_EXPORT_FLAG | NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG);
    PCCERT_CONTEXT a = keys("rsa", r, szOID_RSA_SHA256RSA, TRUE);
    PCCERT_CONTEXT b = keys("curve", e, szOID_ECDSA_SHA256, FALSE);
    if (a && b) { elements(a); files(a, b); }
    messages();
    ExitProcess(0);
}
