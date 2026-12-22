// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// crypt32's encoder and decoder, names from text, certificates that sign themselves, and PFX files. What it prints is the
// same for 32-bit and 64-bit programs, see encode.txt. The keys of encode.h are of no use but for this.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <wincrypt.h>
#include <ncrypt.h>
#include "encode.h"

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[1024];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
static int same(const void *a, const void *b, int n) { const char *p = a, *q = b; while (n--) if (*p++ != *q++) return 0; return 1; }
static void hex(const char *what, const BYTE *p, DWORD n) {
    char text[400];
    DWORD i;
    for (i = 0; i < n && i < 190; i++) wsprintfA(text + 2 * i, "%02x", p[i]);
    text[2 * i] = 0;
    say("%s %d: %s\n", what, n, text);
}
#define ENCODING (X509_ASN_ENCODING | PKCS_7_ASN_ENCODING)
/// Encodes, says it, decodes it again and encodes that: the same bytes. The decoded structure is given back.
static void *both(const char *what, LPCSTR kind, const void *from) {
    BYTE *der = NULL, *again = NULL;
    void *back = NULL;
    DWORD n = 0, m = 0, k = 0, asked = 0;
    if (!CryptEncodeObjectEx(ENCODING, kind, from, CRYPT_ENCODE_ALLOC_FLAG, NULL, &der, &n)) { say("%s: error %x\n", what, GetLastError()); return NULL; }
    hex(what, der, n);
    CryptEncodeObjectEx(ENCODING, kind, from, 0, NULL, NULL, &asked);
    if (!CryptDecodeObjectEx(ENCODING, kind, der, n, CRYPT_DECODE_ALLOC_FLAG, NULL, &back, &m)) { say("  not decoded %x\n", GetLastError()); return NULL; }
    BOOL r = CryptEncodeObjectEx(ENCODING, kind, back, CRYPT_ENCODE_ALLOC_FLAG, NULL, &again, &k);
    say("  asked %d, again %d, the same %d\n", asked == n, r, k == n && same(der, again, n));
    LocalFree(der);
    LocalFree(again);
    return back;
}
static void text_name(const char *text, DWORD flags) {
    BYTE name[300];
    char back[200];
    DWORD n = sizeof name;
    LPCSTR error = NULL;
    SetLastError(0);
    if (!CertStrToNameA(X509_ASN_ENCODING, text, CERT_X500_NAME_STR | flags, NULL, name, &n, &error)) { say("[%s]: error %x at %d\n", text, GetLastError(), error ? (int)(error - text) : -1); return; }
    hex(text, name, n);
    CERT_NAME_BLOB blob = { n, name };
    CertNameToStrA(X509_ASN_ENCODING, &blob, CERT_X500_NAME_STR, back, sizeof back);
    say("  [%s]\n", back);
}
static void key_of(const char *what, PCCERT_CONTEXT c) {
    HCRYPTPROV_OR_NCRYPT_KEY_HANDLE key = 0;
    DWORD kind = 0, n = 0;
    BOOL mine = TRUE;
    BYTE hash[32], signature[600];
    memset(hash, 7, sizeof hash);
    BOOL r = CryptAcquireCertificatePrivateKey(c, CRYPT_ACQUIRE_ONLY_NCRYPT_KEY_FLAG | CRYPT_ACQUIRE_COMPARE_KEY_FLAG, NULL, &key, &kind, &mine);
    say("%s: key %d, kind %x, to free %d", what, r, kind, mine);
    if (r) {
        BCRYPT_PKCS1_PADDING_INFO info = { BCRYPT_SHA256_ALGORITHM };
        BOOL rsa = !lstrcmpA(c->pCertInfo->SubjectPublicKeyInfo.Algorithm.pszObjId, szOID_RSA_RSA);
        SECURITY_STATUS e = NCryptSignHash(key, rsa ? &info : NULL, hash, 32, signature, sizeof signature, &n, rsa ? BCRYPT_PAD_PKCS1 : 0);
        say(", signs %x with %d bytes", e, n);
        say(", right %x", NCryptVerifySignature(key, rsa ? &info : NULL, hash, 32, signature, n, rsa ? BCRYPT_PAD_PKCS1 : 0));
    }
    say("\n");
}
static void self_signed(const char *what, LPSTR algorithm, HCRYPTPROV_OR_NCRYPT_KEY_HANDLE key, BOOL more) {
    BYTE name[100];
    DWORD n = sizeof name;
    CertStrToNameA(X509_ASN_ENCODING, "CN=mast", CERT_X500_NAME_STR, NULL, name, &n, NULL);
    CERT_NAME_BLOB subject = { n, name };
    CRYPT_ALGORITHM_IDENTIFIER a = { algorithm, { 0, NULL } };
    SYSTEMTIME from = { 2026, 1, 0, 2, 3, 4, 5, 0 }, until = { 2051, 1, 0, 2, 3, 4, 5, 0 };
    BYTE usage[] = { 3, 2, 7, 128 };
    CERT_EXTENSION extension = { szOID_KEY_USAGE, TRUE, { sizeof usage, usage } };
    CERT_EXTENSIONS extensions = { 1, &extension };
    PCCERT_CONTEXT c = CertCreateSelfSignCertificate(key, &subject, 0, NULL, algorithm ? &a : NULL, &from, &until, more ? &extensions : NULL);
    if (!c) { say("%s: error %x\n", what, GetLastError()); return; }
    char text[100];
    CertNameToStrA(X509_ASN_ENCODING, &c->pCertInfo->Issuer, CERT_X500_NAME_STR, text, sizeof text);
    SYSTEMTIME a1, a2;
    FileTimeToSystemTime(&c->pCertInfo->NotBefore, &a1);
    FileTimeToSystemTime(&c->pCertInfo->NotAfter, &a2);
    say("%s: version %d, [%s], %d to %d, %s, %d extensions, signed right %d\n", what, c->pCertInfo->dwVersion, text, a1.wYear, a2.wYear, c->pCertInfo->SignatureAlgorithm.pszObjId, c->pCertInfo->cExtension,
        CryptVerifyCertificateSignature(0, X509_ASN_ENCODING, c->pbCertEncoded, c->cbCertEncoded, &c->pCertInfo->SubjectPublicKeyInfo));
    key_of("  its", c);
    // In a store it keeps its key.
    HCERTSTORE store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    PCCERT_CONTEXT held = NULL;
    CertAddCertificateContextToStore(store, c, CERT_STORE_ADD_ALWAYS, &held);
    CertFreeCertificateContext(c);
    key_of("  the store's", held);
    CertFreeCertificateContext(held);
    CertCloseStore(store, 0);
}
static void pfx(const char *what, const BYTE *p, DWORD n, LPCWSTR password) {
    CRYPT_DATA_BLOB blob = { n, (BYTE *)p };
    SetLastError(0);
    HCERTSTORE store = PFXImportCertStore(&blob, password, 0);
    if (!store) { say("%s: error %d\n", what, GetLastError()); return; }
    PCCERT_CONTEXT c = NULL;
    while ((c = CertEnumCertificatesInStore(store, c))) {
        char text[100];
        CertGetNameStringA(c, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, text, sizeof text);
        say("%s: [%s]\n", what, text);
        key_of("  its", c);
    }
    CertCloseStore(store, 0);
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    int five = -129;
    both("integer", X509_INTEGER, &five);
    BYTE some[] = { 1, 2, 3, 0x80 };
    CRYPT_DATA_BLOB blob = { 4, some };
    both("octets", X509_OCTET_STRING, &blob);
    both("key identifier", szOID_SUBJECT_KEY_IDENTIFIER, &blob);
    both("large integer", X509_MULTI_BYTE_INTEGER, &blob);
    CRYPT_BIT_BLOB bits = { 4, some, 7 };
    both("bits", X509_BITS, &bits);
    BYTE use = 0xA0;
    CRYPT_BIT_BLOB usage = { 1, &use, 0 };
    both("key usage", X509_KEY_USAGE, &usage);
    CERT_BASIC_CONSTRAINTS2_INFO limits = { TRUE, TRUE, 3 };
    CERT_BASIC_CONSTRAINTS2_INFO *l = both("constraints", X509_BASIC_CONSTRAINTS2, &limits);
    say("  %d %d %d\n", l->fCA, l->fPathLenConstraint, l->dwPathLenConstraint);
    LPSTR uses[] = { szOID_PKIX_KP_SERVER_AUTH, szOID_PKIX_KP_CLIENT_AUTH };
    CERT_ENHKEY_USAGE enhanced = { 2, uses };
    CERT_ENHKEY_USAGE *e = both("usages", X509_ENHANCED_KEY_USAGE, &enhanced);
    say("  %d %s %s\n", e->cUsageIdentifier, e->rgpszUsageIdentifier[0], e->rgpszUsageIdentifier[1]);
    CERT_ALT_NAME_ENTRY others[3];
    memset(others, 0, sizeof others);
    others[0].dwAltNameChoice = CERT_ALT_NAME_DNS_NAME; others[0].pwszDNSName = L"example.com";
    others[1].dwAltNameChoice = CERT_ALT_NAME_IP_ADDRESS; others[1].IPAddress = blob;
    others[2].dwAltNameChoice = CERT_ALT_NAME_REGISTERED_ID; others[2].pszRegisteredID = "1.3.6.1.4.1.311";
    CERT_ALT_NAME_INFO names = { 3, others };
    CERT_ALT_NAME_INFO *o = both("other names", X509_ALTERNATE_NAME, &names);
    say("  %d [%S] %d %s\n", o->cAltEntry, o->rgAltEntry[0].pwszDNSName, o->rgAltEntry[1].IPAddress.cbData, o->rgAltEntry[2].pszRegisteredID);
    CERT_RDN_ATTR attributes[2] = { { szOID_COMMON_NAME, CERT_RDN_UNICODE_STRING, { 0, (BYTE *)L"m\x00e4st" } }, { szOID_ORGANIZATION_NAME, CERT_RDN_PRINTABLE_STRING, { 0, (BYTE *)L"Mast" } } };
    CERT_RDN sets[2] = { { 1, attributes }, { 1, attributes + 1 } };
    CERT_NAME_INFO name = { 2, sets };
    CERT_NAME_INFO *w = both("name", X509_UNICODE_NAME, &name);
    say("  %d %s %d [%S]\n", w->cRDN, w->rgRDN[1].rgRDNAttr[0].pszObjId, w->rgRDN[1].rgRDNAttr[0].dwValueType, w->rgRDN[1].rgRDNAttr[0].Value.pbData);
    CRYPT_ECC_PRIVATE_KEY_INFO curve = { 1, { 4, some }, szOID_ECC_CURVE_P256, { 4, some, 0 } };
    both("curve's key", X509_ECC_PRIVATE_KEY, &curve);
    CRYPT_PRIVATE_KEY_INFO info = { 0, { szOID_ECC_PUBLIC_KEY, { 0, NULL } }, { 4, some }, NULL };
    both("private key", PKCS_PRIVATE_KEY_INFO, &info);
    CERT_ECC_SIGNATURE signature = { { 4, some }, { 3, some } };
    both("signature", X509_ECC_SIGNATURE, &signature);
    FILETIME time = { 0xD53E8000, 0x019DB1DE };
    both("time", X509_CHOICE_OF_TIME, &time);
    // An RSA key as the CryptoAPI has it.
    BYTE rsa[20 + 64] = { 6, 2, 0, 0, 0, 0xA4, 0, 0, 'R', 'S', 'A', '1', 0, 2, 0, 0, 1, 0, 1, 0 };
    for (int i = 20; i < 84; i++) rsa[i] = (BYTE)(200 + i);
    BYTE *r = both("rsa", RSA_CSP_PUBLICKEYBLOB, rsa);
    say("  the same %d\n", r && same(r, rsa, sizeof rsa));
    DWORD n = 0;
    void *none;
    SetLastError(0);
    BOOL bad = CryptDecodeObjectEx(ENCODING, X509_NAME, some, 4, CRYPT_DECODE_ALLOC_FLAG, NULL, &none, &n);
    DWORD error = GetLastError();
    say("wrong: %d %x", bad, error);
    bad = CryptEncodeObjectEx(ENCODING, "1.2.3", some, 0, NULL, NULL, &n);
    error = GetLastError();
    say(", unknown %d %x\n", bad, error);

    text_name("CN=mast, O=\"A, \"\"B\"\"\"; C=US", 0);
    text_name("CN=a+OU=b,O=c", 0);
    text_name("CN=a+OU=b,O=c", CERT_NAME_STR_NO_PLUS_FLAG | CERT_NAME_STR_REVERSE_FLAG);
    text_name("E=a@b.c, OID.2.5.4.3=x, 2.5.4.11=y", 0);
    text_name("CN=mast, WHAT=1", 0);
    text_name("CN=\"mast", 0);
    BYTE hash[64];
    n = sizeof hash;
    CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0, NULL, (const BYTE *)"abc", 3, hash, &n);
    hex("hash", hash, n);

    self_signed("default", NULL, 0, FALSE);
    self_signed("sha256", szOID_RSA_SHA256RSA, 0, TRUE);
    NCRYPT_PROV_HANDLE provider = 0;
    NCRYPT_KEY_HANDLE key = 0;
    NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0);
    NCryptCreatePersistedKey(provider, &key, BCRYPT_ECDSA_P256_ALGORITHM, NULL, 0, 0);
    NCryptFinalizeKey(key, 0);
    self_signed("curve", szOID_ECDSA_SHA256, key, FALSE);
    self_signed("wrong way", szOID_RSA_SHA256RSA, key, FALSE);
    NCryptFreeObject(key);
    NCryptFreeObject(provider);

    pfx("new", new_pfx, sizeof new_pfx, L"secret");
    pfx("old", old_pfx, sizeof old_pfx, L"secret");
    pfx("wrong password", new_pfx, sizeof new_pfx, L"other");
    pfx("no password", none_pfx, sizeof none_pfx, L"");
    pfx("no password at all", none_pfx, sizeof none_pfx, NULL);
    pfx("no file", some, sizeof some, NULL);
    ExitProcess(0);
}
