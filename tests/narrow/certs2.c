// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Still more of crypt32, and wintrust and cryptui: revocation and trust lists, stores with their properties, messages of every kind, countersignatures, time
// stamps, OID functions, PKCS #8, a catalog, and the signature of a PE file. What it prints is the same for 32-bit and 64-bit programs, see certs2.txt.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <wincrypt.h>
#include <ncrypt.h>
#include <wintrust.h>
#include <mscat.h>
#include <mssip.h>
#include <softpub.h>
#include <cryptuiapi.h>
#include "certs2.h"

#define ENCODING (X509_ASN_ENCODING | PKCS_7_ASN_ENCODING)
void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[900];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
static BOOL same(const void *a, const void *b, DWORD n) { const BYTE *p = a, *q = b; while (n--) if (*p++ != *q++) return FALSE; return TRUE; }
static BYTE *room(DWORD n) { return LocalAlloc(LPTR, n + 16); }
static DWORD error(BOOL done) { return done ? 0 : GetLastError(); }
static const BYTE text[] = "hidden text";
#define TEXT_SIZE 11

static PCCERT_CONTEXT root, one, two;
static NCRYPT_KEY_HANDLE key, curve;
static PCCERT_CONTEXT mine;

static void lists(void) {
    HCERTSTORE store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    PCCRL_CONTEXT c = CertCreateCRLContext(ENCODING, list_bytes, sizeof list_bytes);
    if (!c) { say("crl: none %x\n", GetLastError()); return; }
    say("crl: %d entries, %d extensions, version %d, encoding %x, serial %x", c->pCrlInfo->cCRLEntry, c->pCrlInfo->cExtension, c->pCrlInfo->dwVersion, c->dwCertEncodingType,
        *(WORD *)c->pCrlInfo->rgCRLEntry[0].SerialNumber.pbData);
    PCRL_ENTRY e = NULL;
    BOOL looked = CertFindCertificateInCRL(one, c, 0, NULL, &e);
    say(", one %d %d", looked, e != NULL);
    looked = CertFindCertificateInCRL(two, c, 0, NULL, &e);
    say(", two %d %d", looked, e != NULL);
    PCRL_INFO info[1] = { c->pCrlInfo };
    say(", revoked %d %d", !CertVerifyCRLRevocation(ENCODING, one->pCertInfo, 1, info), !CertVerifyCRLRevocation(ENCODING, two->pCertInfo, 1, info));
    FILETIME early = { 0, 0x01000000 }, late = { 0, 0x7F000000 };
    say(", time %d %d %d\n", CertVerifyCRLTimeValidity(NULL, c->pCrlInfo), CertVerifyCRLTimeValidity(&early, c->pCrlInfo), CertVerifyCRLTimeValidity(&late, c->pCrlInfo));
    BOOL added = CertAddCRLContextToStore(store, c, CERT_STORE_ADD_NEW, NULL);
    BOOL again = CertAddEncodedCRLToStore(store, ENCODING, list_bytes, sizeof list_bytes, CERT_STORE_ADD_NEW, NULL);
    say("  added %d, again %d %x", added, again, error(again));
    PCCRL_CONTEXT f = CertFindCRLInStore(store, ENCODING, 0, CRL_FIND_ISSUED_BY, root, NULL);
    PCCRL_CONTEXT g = CertFindCRLInStore(store, ENCODING, 0, CRL_FIND_ISSUED_BY, one, NULL);
    say(", by root %d, by one %d", f != NULL, g != NULL);
    DWORD flags = CERT_STORE_SIGNATURE_FLAG | CERT_STORE_TIME_VALIDITY_FLAG;
    g = CertGetCRLFromStore(store, root, NULL, &flags);
    say(", from store %d %x", g != NULL, flags);
    flags = CERT_STORE_REVOCATION_FLAG | CERT_STORE_SIGNATURE_FLAG;
    CertAddCertificateContextToStore(store, root, CERT_STORE_ADD_ALWAYS, NULL);
    PCCERT_CONTEXT i = CertGetIssuerCertificateFromStore(store, one, NULL, &flags);
    say(", issuer's flags %d %x", i != NULL, flags);
    flags = CERT_STORE_REVOCATION_FLAG | CERT_STORE_SIGNATURE_FLAG;
    BOOL has = CertVerifySubjectCertificateContext(two, i, &flags);
    say(", subject's %d %x", has, flags);
    BYTE hash[20];
    DWORD n = sizeof hash, id = 0, count = 0;
    has = CertGetCRLContextProperty(f, CERT_HASH_PROP_ID, hash, &n);
    say(", hash %d %d", has, n);
    n = 0;
    CertSerializeCRLStoreElement(f, 0, NULL, &n);
    BYTE *p = room(n);
    has = CertSerializeCRLStoreElement(f, 0, p, &n);
    say(", as bytes %d", has);
    has = CertAddSerializedElementToStore(store, p, n, CERT_STORE_ADD_ALWAYS, 0, CERT_STORE_ALL_CONTEXT_FLAG, &id, NULL);
    count = 0;
    PCCRL_CONTEXT x = NULL;
    while ((x = CertEnumCRLsInStore(store, x))) count++;
    say(" and back %d kind %d, now %d", has, id, count);
    say(", deleted %d\n", CertDeleteCRLFromStore(CertDuplicateCRLContext(f)));
    LocalFree(p);
    CertFreeCRLContext(f);
    CertFreeCRLContext(g);
    CertFreeCRLContext(c);
    CertFreeCertificateContext(i);

    // All of a store as one thing, and back.
    CRYPT_DATA_BLOB b = { 0, NULL }, name = { 12, (BYTE *)L"a name" };
    WCHAR friendly[10] = L"";
    CRYPT_DATA_BLOB title = { 14, (BYTE *)L"rooted" };
    PCCERT_CONTEXT y = CertEnumCertificatesInStore(store, NULL);
    CertSetCertificateContextProperty(y, CERT_FRIENDLY_NAME_PROP_ID, 0, &title);
    CertFreeCertificateContext(y);
    CertSetStoreProperty(store, CERT_STORE_LOCALIZED_NAME_PROP_ID, 0, &name);
    n = 0;
    has = CertGetStoreProperty(store, CERT_STORE_LOCALIZED_NAME_PROP_ID, NULL, &n);
    say("store: property %d %d", has, n);
    CertSaveStore(store, ENCODING, CERT_STORE_SAVE_AS_STORE, CERT_STORE_SAVE_TO_MEMORY, &b, 0);
    b.pbData = room(b.cbData);
    has = CertSaveStore(store, ENCODING, CERT_STORE_SAVE_AS_STORE, CERT_STORE_SAVE_TO_MEMORY, &b, 0);
    HCERTSTORE other = CertOpenStore(CERT_STORE_PROV_SERIALIZED, 0, 0, 0, &b);
    y = other ? CertEnumCertificatesInStore(other, NULL) : NULL;
    n = sizeof friendly;
    if (y) CertGetCertificateContextProperty(y, CERT_FRIENDLY_NAME_PROP_ID, friendly, &n);
    say(", saved %d, opened %d, %ls, crl %d", has, other != NULL, friendly, CertEnumCRLsInStore(other, NULL) != NULL);
    CertFreeCertificateContext(y);
    CertCloseStore(other, 0);
    LocalFree(b.pbData);
    has = CertSaveStore(store, ENCODING, CERT_STORE_SAVE_AS_PKCS7, CERT_STORE_SAVE_TO_FILENAME_W, L"store.p7b", 0);
    other = CertOpenStore(CERT_STORE_PROV_FILENAME_W, ENCODING, 0, CERT_STORE_READONLY_FLAG, L"store.p7b");
    y = other ? CertEnumCertificatesInStore(other, NULL) : NULL;
    say(", pkcs7 %d %d %d\n", has, other != NULL, y && same(y->pbCertEncoded, root_bytes, sizeof root_bytes));
    CertFreeCertificateContext(y);
    CertCloseStore(other, 0);
    CertCloseStore(store, 0);
}
static BOOL WINAPI on_store(const void *system, DWORD flags, PCERT_SYSTEM_STORE_INFO info, void *reserved, void *arg) {
    if (lstrcmpiW(system, L"mast test") == 0 || lstrcmpiW(system, L"MY") == 0) ++*(DWORD *)arg;
    return TRUE;
}
static BOOL WINAPI on_place(LPCWSTR name, DWORD flags, void *reserved, void *arg) { ++*(DWORD *)arg; return TRUE; }
static void systems(void) {
    HCERTSTORE s = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0, CERT_SYSTEM_STORE_CURRENT_USER, L"mast test");
    BOOL a = CertAddCertificateContextToStore(s, two, CERT_STORE_ADD_REPLACE_EXISTING, NULL);
    BOOL b = CertAddEncodedCertificateToSystemStoreW(L"mast test", one_bytes, sizeof one_bytes);
    CertCloseStore(s, 0);
    s = CertOpenSystemStoreW(0, L"mast test");
    DWORD count = 0, found = 0, places = 0;
    PCCERT_CONTEXT c = NULL;
    while ((c = CertEnumCertificatesInStore(s, c))) count++;
    CertCloseStore(s, 0);
    CertEnumSystemStore(CERT_SYSTEM_STORE_CURRENT_USER, NULL, &found, on_store);
    CertEnumSystemStoreLocation(0, &places, on_place);
    say("system: %d %d, kept %d, listed %d, places %d", a, b, count, found, places > 2);
    a = CertUnregisterSystemStore(L"mast test", CERT_SYSTEM_STORE_CURRENT_USER);
    s = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0, CERT_SYSTEM_STORE_CURRENT_USER | CERT_STORE_OPEN_EXISTING_FLAG, L"mast test");
    say(", removed %d %x, my is %ls\n", a, error(s != NULL), CryptFindLocalizedName(L"My"));
}
static void facts(void) {
    ALG_ID id = CertOIDToAlgId(szOID_NIST_sha256);
    say("facts: %x %s", id, CertAlgIdToOID(CALG_SHA1));
    BYTE a[] = { 5, 0, 0 }, b[] = { 5 };
    CRYPT_INTEGER_BLOB x = { 3, a }, y = { 1, b };
    say(", integers %d", CertCompareIntegerBlob(&x, &y));
    DWORD n = 0;
    CertGetEnhancedKeyUsage(two, 0, NULL, &n);
    PCERT_ENHKEY_USAGE u = (void *)room(n);
    CertGetEnhancedKeyUsage(two, 0, u, &n);
    say(", usages %d %s", u->cUsageIdentifier, u->rgpszUsageIdentifier[0]);
    PCCERT_CONTEXT c = CertCreateCertificateContext(ENCODING, two_bytes, sizeof two_bytes);
    CertAddEnhancedKeyUsageIdentifier(c, szOID_PKIX_KP_CLIENT_AUTH);
    CertAddEnhancedKeyUsageIdentifier(c, szOID_PKIX_KP_CODE_SIGNING);
    CertRemoveEnhancedKeyUsageIdentifier(c, szOID_PKIX_KP_CLIENT_AUTH);
    n = 0;
    CertGetEnhancedKeyUsage(c, CERT_FIND_PROP_ONLY_ENHKEY_USAGE_FLAG, NULL, &n);
    u = (void *)room(n);
    CertGetEnhancedKeyUsage(c, CERT_FIND_PROP_ONLY_ENHKEY_USAGE_FLAG, u, &n);
    say(", set %d %s", u->cUsageIdentifier, u->cUsageIdentifier ? u->rgpszUsageIdentifier[0] : "");
    CertFreeCertificateContext(c);
    PCCERT_CONTEXT pair[2] = { root, two };
    int oids = 0;
    n = 0;
    CertGetValidUsages(2, pair, &oids, NULL, &n);
    LPSTR *names = (void *)room(n);
    CertGetValidUsages(2, pair, &oids, names, &n);
    say(", valid %d %s", oids, oids > 0 ? names[0] : "");
    say(", nested %d", CertVerifyValidityNesting(two->pCertInfo, root->pCertInfo));
    CERT_REVOCATION_STATUS status = { sizeof status };
    PVOID which[1] = { (void *)two };
    BOOL r = CertVerifyRevocation(ENCODING, CERT_CONTEXT_REVOCATION_TYPE, 1, which, 0, NULL, &status);
    say(", revocation %d %x\n", r, status.dwError);
    CERT_RDN_ATTR attribute = { szOID_COMMON_NAME, CERT_RDN_ANY_TYPE, { 0, NULL } };
    CERT_RDN rdn = { 1, &attribute };
    r = CertIsRDNAttrsInCertificateName(ENCODING, 0, &one->pCertInfo->Subject, &rdn);
    attribute.Value.cbData = 13;
    attribute.Value.pbData = (BYTE *)"mast test one";
    say("  has a name %d, this one %d", r, CertIsRDNAttrsInCertificateName(ENCODING, 0, &one->pCertInfo->Subject, &rdn));
    r = CertIsRDNAttrsInCertificateName(ENCODING, 0, &two->pCertInfo->Subject, &rdn);
    say(", the other %x", error(r));
    CERT_NAME_INFO *name = NULL;
    n = 0;
    CryptDecodeObjectEx(ENCODING, X509_NAME, one->pCertInfo->Subject.pbData, one->pCertInfo->Subject.cbData, CRYPT_DECODE_ALLOC_FLAG, NULL, &name, &n);
    PCERT_RDN_ATTR f = CertFindRDNAttr(szOID_COMMON_NAME, name);
    BYTE *line = room(200);
    memcpy(line, f->Value.pbData, f->Value.cbData);
    say(", \"%ls\" %d", line, CertFindRDNAttr(szOID_COUNTRY_NAME, name) != NULL);
    CRYPT_ATTRIBUTE as[2] = { { szOID_RSA_signingTime, 0, NULL }, { szOID_RSA_contentType, 0, NULL } };
    say(", attribute %d", (int)(CertFindAttribute(szOID_RSA_contentType, 2, as) - as));
    PCERT_EXTENSION e = CertFindExtension(szOID_ENHANCED_KEY_USAGE, two->pCertInfo->cExtension, two->pCertInfo->rgExtension);
    n = 400;
    WCHAR *w = (void *)room(n);
    r = CryptFormatObject(X509_ASN_ENCODING, 0, 0, NULL, szOID_ENHANCED_KEY_USAGE, e->Value.pbData, e->Value.cbData, w, &n);
    say("\n  format %d: %ls\n", r, w);
    n = 400;
    e = CertFindExtension(szOID_KEY_USAGE, two->pCertInfo->cExtension, two->pCertInfo->rgExtension);
    r = CryptFormatObject(X509_ASN_ENCODING, 0, 0, NULL, szOID_KEY_USAGE, e->Value.pbData, e->Value.cbData, w, &n);
    say("  format %d: %ls\n", r, w);
}
static int WINAPI function(void) { return 77; }
static BOOL WINAPI on_function(DWORD encoding, LPCSTR name, LPCSTR id, DWORD count, const DWORD types[], LPCWSTR const names[], const BYTE *const data[], const DWORD sizes[], void *arg) {
    for (DWORD i = 0; i < count; i++) say(" %ls=%ls", names[i], types[i] == REG_SZ ? (LPCWSTR)data[i] : L"?");
    return TRUE;
}
static BOOL WINAPI on_info(PCCRYPT_OID_INFO i, void *arg) { ++*(DWORD *)arg; return TRUE; }
static void functions(void) {
    HCRYPTOIDFUNCSET set = CryptInitOIDFunctionSet("MastTestFunction", 0);
    CRYPT_OID_FUNC_ENTRY entry = { "1.2.3.4", (void *)function };
    BOOL a = CryptInstallOIDFunctionAddress(NULL, X509_ASN_ENCODING, "MastTestFunction", 1, &entry, 0);
    void *address = NULL;
    HCRYPTOIDFUNCADDR h = NULL;
    BOOL b = CryptGetOIDFunctionAddress(set, X509_ASN_ENCODING, "1.2.3.4", 0, &address, &h);
    say("functions: %d %d %d", a, b, address ? ((int (WINAPI *)(void))address)() : 0);
    CryptFreeOIDFunctionAddress(h, 0);
    b = CryptGetOIDFunctionAddress(set, X509_ASN_ENCODING, "1.2.3.5", 0, &address, &h);
    say(", other %d", b);
    a = CryptRegisterOIDFunction(X509_ASN_ENCODING, "MastTestFunction", "1.2.3.6", L"kernel32.dll", "GetTickCount");
    say(", registered %d:", a);
    CryptEnumOIDFunction(X509_ASN_ENCODING, "MastTestFunction", "1.2.3.6", 0, NULL, on_function);
    b = CryptGetOIDFunctionAddress(set, X509_ASN_ENCODING, "1.2.3.6", 0, &address, &h);
    say(" found %d %d", b, address == (void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetTickCount"));
    if (b) CryptFreeOIDFunctionAddress(h, 0);
    say(", unregistered %d", CryptUnregisterOIDFunction(X509_ASN_ENCODING, "MastTestFunction", "1.2.3.6"));
    CryptRegisterDefaultOIDFunction(X509_ASN_ENCODING, "MastTestFunction", CRYPT_REGISTER_LAST_INDEX, L"some.dll");
    WCHAR dlls[40];
    DWORD n = 40, count = 0;
    CryptGetDefaultOIDDllList(set, X509_ASN_ENCODING, dlls, &n);
    say(", default %ls %d", dlls, n);
    CryptUnregisterDefaultOIDFunction(X509_ASN_ENCODING, "MastTestFunction", L"some.dll");
    CryptEnumOIDInfo(CRYPT_HASH_ALG_OID_GROUP_ID, 0, &count, on_info);
    say(", hashes %d\n", count > 3);
}
static void signer_info(HCRYPTMSG m) {
    DWORD n = 0, count = 0;
    CryptMsgGetParam(m, CMSG_SIGNER_INFO_PARAM, 0, NULL, &n);
    CMSG_SIGNER_INFO *i = (void *)room(n);
    BOOL done = CryptMsgGetParam(m, CMSG_SIGNER_INFO_PARAM, 0, i, &n);
    n = sizeof count;
    CryptMsgGetParam(m, CMSG_CERT_COUNT_PARAM, 0, &count, &n);
    say(", signer %d version %d %s %s attributes %d %d, certificates %d", done, i->dwVersion, i->HashAlgorithm.pszObjId, i->HashEncryptionAlgorithm.pszObjId, i->AuthAttrs.cAttr, i->UnauthAttrs.cAttr, count);
    LocalFree(i);
}
static void sign_one(const char *what, NCRYPT_KEY_HANDLE k, PCCERT_CONTEXT c, BOOL detached, BOOL by_key) {
    CMSG_SIGNER_ENCODE_INFO s;
    memset(&s, 0, sizeof s);
    s.cbSize = sizeof s;
    s.pCertInfo = c->pCertInfo;
    s.hNCryptKey = k;
    s.HashAlgorithm.pszObjId = szOID_NIST_sha256;
    BYTE time[] = { 0x17, 13, '2', '5', '0', '1', '0', '2', '0', '3', '0', '4', '0', '5', 'Z' };
    CRYPT_ATTR_BLOB value = { sizeof time, time };
    CRYPT_ATTRIBUTE attribute = { szOID_RSA_signingTime, 1, &value };
    CERT_BLOB cert = { c->cbCertEncoded, c->pbCertEncoded };
    CMSG_SIGNED_ENCODE_INFO e;
    memset(&e, 0, sizeof e);
    if (!detached) { s.cAuthAttr = 1; s.rgAuthAttr = &attribute; }
#ifdef CMSG_SIGNER_ENCODE_INFO_HAS_CMS_FIELDS
    BYTE id[20];
    DWORD z = sizeof id;
    if (by_key) { CertGetCertificateContextProperty(c, CERT_KEY_IDENTIFIER_PROP_ID, id, &z); s.SignerId.dwIdChoice = CERT_ID_KEY_IDENTIFIER; s.SignerId.KeyId.cbData = z; s.SignerId.KeyId.pbData = id; }
#endif
    e.cbSize = sizeof e;
    e.cSigners = 1;
    e.rgSigners = &s;
    e.cCertEncoded = 1;
    e.rgCertEncoded = &cert;
    DWORD flags = detached ? CMSG_DETACHED_FLAG : 0;
    DWORD expected = CryptMsgCalculateEncodedLength(ENCODING, flags, CMSG_SIGNED, &e, NULL, TEXT_SIZE);
    HCRYPTMSG m = CryptMsgOpenToEncode(ENCODING, flags, CMSG_SIGNED, &e, NULL, NULL);
    if (!m) { say("%s: not opened %x\n", what, GetLastError()); return; }
    BOOL a = CryptMsgUpdate(m, text, 5, FALSE), b = CryptMsgUpdate(m, text + 5, TEXT_SIZE - 5, TRUE);
    DWORD n = 0;
    CryptMsgGetParam(m, CMSG_CONTENT_PARAM, 0, NULL, &n);
    BYTE *p = room(n + 16);
    BOOL done = CryptMsgGetParam(m, CMSG_CONTENT_PARAM, 0, p, &n);
    CryptMsgClose(m);
    say("%s: %d %d %d, length %d", what, a, b, done, n <= expected && expected - n < 16);
    // The message in two parts, and then the content if it is detached.
    m = CryptMsgOpenToDecode(ENCODING, flags, 0, 0, NULL, NULL);
    a = CryptMsgUpdate(m, p, 30, FALSE);
    b = CryptMsgUpdate(m, p + 30, n - 30, TRUE);
    if (detached) { CryptMsgUpdate(m, text, 7, FALSE); CryptMsgUpdate(m, text + 7, TEXT_SIZE - 7, TRUE); }
    say(", read %d %d", a, b);
    signer_info(m);
    PCCERT_CONTEXT by = NULL;
    DWORD index = 9;
    a = CryptMsgGetAndVerifySigner(m, 0, NULL, 0, &by, &index);
    say(", verified %d %d %d", a, index, by && same(by->pbCertEncoded, c->pbCertEncoded, c->cbCertEncoded));
    a = CryptMsgControl(m, 0, CMSG_CTRL_VERIFY_SIGNATURE, c->pCertInfo);
    b = CryptMsgControl(m, 0, CMSG_CTRL_VERIFY_SIGNATURE, root->pCertInfo);
    say(", control %d, other %x\n", a, error(b));
    CertFreeCertificateContext(by);
    // Two countersignatures: added to the message, and by itself.
    s.cAuthAttr = 0;
    n = 0;
    CryptMsgGetParam(m, CMSG_ENCODED_SIGNER, 0, NULL, &n);
    BYTE *signer = room(n);
    CryptMsgGetParam(m, CMSG_ENCODED_SIGNER, 0, signer, &n);
    DWORD q = 0;
    CryptMsgCountersignEncoded(ENCODING, signer, n, 1, &s, NULL, &q);
    BYTE *counter = room(q);
    a = CryptMsgCountersignEncoded(ENCODING, signer, n, 1, &s, counter, &q);
    b = CryptMsgVerifyCountersignatureEncoded(0, ENCODING, signer, n, counter, q, c->pCertInfo);
    counter[q - 5] ^= 1;
    done = CryptMsgVerifyCountersignatureEncoded(0, ENCODING, signer, n, counter, q, c->pCertInfo);
    say("  countersigned %d, right %d, changed %x", a, b, error(done));
    a = CryptMsgCountersign(m, 0, 1, &s);
    say(", in it %d", a);
    signer_info(m);
    CMSG_CTRL_DEL_SIGNER_UNAUTH_ATTR_PARA remove = { sizeof remove, 0, 0 };
    say(", removed %d\n", CryptMsgControl(m, 0, CMSG_CTRL_DEL_SIGNER_UNAUTH_ATTR, &remove));
    CryptMsgClose(m);
    if (!detached && k == key) {
        HANDLE f = CreateFileW(L"signed.p7", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        n = 0;
        m = CryptMsgOpenToEncode(ENCODING, 0, CMSG_SIGNED, &e, NULL, NULL);
        CryptMsgUpdate(m, text, TEXT_SIZE, TRUE);
        CryptMsgGetParam(m, CMSG_CONTENT_PARAM, 0, NULL, &n);
        CryptMsgGetParam(m, CMSG_CONTENT_PARAM, 0, p, &n);
        CryptMsgClose(m);
        WriteFile(f, p, n, &q, NULL);
        CloseHandle(f);
    }
    LocalFree(p);
}
static void whole(void) {
    CRYPT_SIGN_MESSAGE_PARA s;
    memset(&s, 0, sizeof s);
    s.cbSize = sizeof s;
    s.dwMsgEncodingType = ENCODING;
    s.pSigningCert = mine;
    s.HashAlgorithm.pszObjId = szOID_NIST_sha384;
    s.cMsgCert = 1;
    s.rgpMsgCert = &mine;
    const BYTE *parts[2] = { text, text + 4 };
    DWORD sizes[2] = { 4, TEXT_SIZE - 4 }, n = 0;
    CryptSignMessage(&s, FALSE, 2, parts, sizes, NULL, &n);
    BYTE *p = room(n), back[600];
    BOOL a = CryptSignMessage(&s, FALSE, 2, parts, sizes, p, &n);
    say("whole: signed %d, signers %d", a, CryptGetMessageSignerCount(ENCODING, p, n));
    CRYPT_VERIFY_MESSAGE_PARA v;
    memset(&v, 0, sizeof v);
    v.cbSize = sizeof v;
    v.dwMsgAndCertEncodingType = ENCODING;
    PCCERT_CONTEXT c = NULL;
    DWORD m = sizeof back;
    memset(back, 0, sizeof back);
    a = CryptVerifyMessageSignature(&v, 0, p, n, back, &m, &c);
    say(", verified %d \"%s\" %d", a, back, c != NULL);
    m = 3;
    a = CryptVerifyMessageSignature(&v, 0, p, n, back, &m, NULL);
    say(", small %x %d", error(a), m);
    a = CryptVerifyMessageSignatureWithKey(NULL, &mine->pCertInfo->SubjectPublicKeyInfo, p, n, NULL, NULL);
    say(", by key %d", a);
    HCERTSTORE store = CryptGetMessageCertificates(ENCODING, 0, 0, p, n);
    say(", certificates %d", CertEnumCertificatesInStore(store, NULL) != NULL);
    CertCloseStore(store, 0);
    n += 100;
    a = CryptSignMessage(&s, TRUE, 2, parts, sizes, p, &n);
    const BYTE *all[1] = { text };
    DWORD size = TEXT_SIZE;
    BOOL b = CryptVerifyDetachedMessageSignature(&v, 0, p, n, 1, all, &size, NULL);
    size--;
    BOOL d = CryptVerifyDetachedMessageSignature(&v, 0, p, n, 1, all, &size, NULL);
    say(", detached %d %d, shorter %x\n", a, b, error(d));

    CRYPT_HASH_MESSAGE_PARA h;
    memset(&h, 0, sizeof h);
    h.cbSize = sizeof h;
    h.dwMsgEncodingType = ENCODING;
    h.HashAlgorithm.pszObjId = szOID_NIST_sha256;
    BYTE hash[32];
    DWORD hashed = sizeof hash;
    n = 300;
    p = room(n);
    size = TEXT_SIZE;
    a = CryptHashMessage(&h, FALSE, 1, all, &size, p, &n, hash, &hashed);
    m = sizeof back;
    b = CryptVerifyMessageHash(&h, p, n, back, &m, NULL, NULL);
    p[n - 1] ^= 1;
    d = CryptVerifyMessageHash(&h, p, n, back, &m, NULL, NULL);
    say("hashed: %d %d %d, %d, right %d %d, changed %x", a, n, hashed, hash[0], b, m, error(d));

    CRYPT_DECRYPT_MESSAGE_PARA o;
    memset(&o, 0, sizeof o);
    HCERTSTORE own = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    CertAddCertificateContextToStore(own, mine, CERT_STORE_ADD_ALWAYS, NULL);
    o.cbSize = sizeof o;
    o.dwMsgAndCertEncodingType = ENCODING;
    o.cCertStore = 1;
    o.rghCertStore = &own;
    static const struct { const char *name, *oid; } ways[] = { { "aes", szOID_NIST_AES256_CBC }, { "3des", szOID_RSA_DES_EDE3_CBC }, { "rc2", szOID_RSA_RC2CBC }, { "rc4", szOID_RSA_RC4 } };
    for (int i = 0; i < 4; i++) {
        CRYPT_ENCRYPT_MESSAGE_PARA e;
        memset(&e, 0, sizeof e);
        e.cbSize = sizeof e;
        e.dwMsgEncodingType = ENCODING;
        e.ContentEncryptionAlgorithm.pszObjId = (char *)ways[i].oid;
        n = 0;
        CryptEncryptMessage(&e, 1, &mine, text, TEXT_SIZE, NULL, &n);
        p = room(n);
        a = CryptEncryptMessage(&e, 1, &mine, text, TEXT_SIZE, p, &n);
        m = sizeof back;
        memset(back, 0, sizeof back);
        b = CryptDecryptMessage(&o, p, n, back, &m, NULL);
        say("%s%s %d %d \"%s\"", i ? ", " : "\nsealed: ", ways[i].name, a, b, back);
        if (i == 0) {
            DWORD kind = 0, inner = 9;
            m = sizeof back;
            b = CryptDecodeMessage(CMSG_ALL_FLAGS, &o, &v, 0, p, n, 0, &kind, &inner, back, &m, NULL, NULL);
            say(" decoded %d %d %d", b, kind, inner);
            n = 0;
            CryptSignAndEncryptMessage(&s, &e, 1, &mine, text, TEXT_SIZE, NULL, &n);
            p = room(n);
            a = CryptSignAndEncryptMessage(&s, &e, 1, &mine, text, TEXT_SIZE, p, &n);
            m = sizeof back;
            b = CryptDecryptAndVerifyMessageSignature(&o, &v, 0, p, n, back, &m, NULL, NULL);
            say(" both %d %d %d", a, b, m);
        }
    }
    say("\n");
    // What openssl sealed, with the key that comes from the file.
    CRYPT_DATA_BLOB f = { sizeof pfx_bytes, (BYTE *)pfx_bytes };
    say("others': is a pfx %d, password %d %d", PFXIsPFXBlob(&f), PFXVerifyPassword(&f, L"secret", 0), PFXVerifyPassword(&f, L"other", 0));
    HCERTSTORE theirs = PFXImportCertStore(&f, L"secret", 0);
    m = sizeof back;
    memset(back, 0, sizeof back);
    a = CryptDecryptMessage(&o, sealed_bytes, sizeof sealed_bytes, back, &m, NULL);
    say(", without the key %x", error(a));
    o.rghCertStore = &theirs;
    m = sizeof back;
    a = CryptDecryptMessage(&o, sealed_bytes, sizeof sealed_bytes, back, &m, &c);
    say(", with it %d \"%s\" %d", a, back, a && same(c->pbCertEncoded, two_bytes, sizeof two_bytes));
    m = sizeof back;
    memset(back, 0, sizeof back);
    a = CryptDecryptMessage(&o, sealed_ber_bytes, sizeof sealed_ber_bytes, back, &m, NULL);
    say(", ber %x \"%s\"\n", error(a), back);
    HCRYPTMSG z = CryptMsgOpenToDecode(ENCODING, 0, 0, 0, NULL, NULL);
    CryptMsgUpdate(z, sealed_bytes, sizeof sealed_bytes, TRUE);
    DWORD kind = 0, count = 0;
    n = 4; CryptMsgGetParam(z, CMSG_TYPE_PARAM, 0, &kind, &n);
    n = 4; CryptMsgGetParam(z, CMSG_RECIPIENT_COUNT_PARAM, 0, &count, &n);
    n = 0;
    CryptMsgGetParam(z, CMSG_RECIPIENT_INFO_PARAM, 0, NULL, &n);
    CERT_INFO *i = (void *)room(n);
    a = CryptMsgGetParam(z, CMSG_RECIPIENT_INFO_PARAM, 0, i, &n);
    c = CertGetSubjectCertificateFromStore(theirs, ENCODING, i);
    say("  type %d, recipients %d, first %d %x, known %d\n", kind, count, a, *(WORD *)i->SerialNumber.pbData, c != NULL);
    CryptMsgClose(z);

    PCRYPT_TIMESTAMP_CONTEXT t = NULL;
    a = CryptVerifyTimeStampSignature(stamp_bytes, sizeof stamp_bytes, text, TEXT_SIZE, NULL, &t, &c, &store);
    if (!a) { say("stamp: %x\n", GetLastError()); return; }
    WCHAR name[40];
    CertGetNameStringW(c, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, name, 40);
    say("stamp: version %d, policy %s, %s, serial %d, ordered %d, accuracy %d %d, by %ls", t->pTimeStamp->dwVersion, t->pTimeStamp->pszTSAPolicyId, t->pTimeStamp->HashAlgorithm.pszObjId,
        *t->pTimeStamp->SerialNumber.pbData, t->pTimeStamp->fOrdering, t->pTimeStamp->pvAccuracy->dwSeconds, t->pTimeStamp->pvAccuracy->dwMillis, name);
    a = CryptVerifyTimeStampSignature(stamp_bytes, sizeof stamp_bytes, text, TEXT_SIZE - 1, NULL, &t, NULL, NULL);
    say(", other text %x\n", error(a));
}
static BOOL WINAPI on_stream(const void *arg, BYTE *p, DWORD n, BOOL last) { DWORD *all = (DWORD *)arg; all[0] += n; if (last) all[1]++; return TRUE; }
static void stream(void) {
    DWORD all[2] = { 0, 0 }, n = 4, kind;
    CMSG_STREAM_INFO s = { CMSG_INDEFINITE_LENGTH, on_stream, all };
    HCRYPTMSG m = CryptMsgOpenToDecode(ENCODING, 0, 0, 0, NULL, &s);
    CryptMsgUpdate(m, stamp_bytes, 10, FALSE);
    BOOL a = CryptMsgGetParam(m, CMSG_SIGNER_COUNT_PARAM, 0, &kind, &n);
    say("stream: early %x", error(a));
    a = CryptMsgUpdate(m, stamp_bytes + 10, sizeof stamp_bytes - 10, TRUE);
    n = 0;
    CryptMsgGetParam(m, CMSG_CONTENT_PARAM, 0, NULL, &n);
    say(", done %d, all %d, last %d\n", a, all[0] == n && n != 0, all[1]);
    CryptMsgClose(m);
}
static BOOL CALLBACK on_provider(CRYPT_PRIVATE_KEY_INFO *info, HCRYPTPROV *to, void *arg) { return FALSE; }
static void keys8(void) {
    DWORD n = 0;
    BOOL a = CryptExportPKCS8(key, 0, szOID_RSA_RSA, 0, NULL, NULL, &n);
    BYTE *p = room(n);
    a = CryptExportPKCS8(key, 0, szOID_RSA_RSA, 0, NULL, p, &n);
    CRYPT_PRIVATE_KEY_INFO *info = NULL;
    DWORD m = 0;
    BOOL b = CryptDecodeObjectEx(ENCODING, PKCS_PRIVATE_KEY_INFO, p, n, CRYPT_DECODE_ALLOC_FLAG, NULL, &info, &m);
    say("pkcs8: %d %d %s", a, b, b ? info->Algorithm.pszObjId : "");
    CRYPT_PKCS8_IMPORT_PARAMS q = { { n, p }, on_provider, 0, NULL, 0 };
    a = CryptImportPKCS8(q, 0, NULL, NULL);
    say(", refused by the caller %d\n", a);
}

static HMODULE trust, ui;
// These have no declarations in mingw-w64's header.
typedef struct { DWORD cbStruct, dwPublicVersion; LPWSTR pwszP7File; HCRYPTPROV hProv; DWORD dwEncodingType, fdwStoreFlags; HANDLE hReserved, hAttrs; HCRYPTMSG hCryptMsg; HANDLE hSorted; } CAT_STORE;
CAT_STORE *WINAPI CryptCATStoreFromHandle(HANDLE);
HANDLE WINAPI CryptCATHandleFromStore(CAT_STORE *);
BOOL WINAPI IsCatalogFile(HANDLE, WCHAR *);
#define TRUST(name) ((__typeof__(&name))(void *)GetProcAddress(trust, #name))
static void catalogs(void) {
    // A catalog with one member, made as a trust list whose subjects are named by their hashes as text.
    WCHAR tag[] = L"00112233445566778899AABBCCDDEEFF00112233";
    BYTE value[] = { 0x30, 21, 0x1E, 6, 0, 'O', 0, 'S', 0, 'x', 2, 4, 0x10, 1, 0, 1, 4, 5, 'v', 'a', 'l', 'u', 'e' };
    CRYPT_ATTR_BLOB v = { sizeof value, value };
    CRYPT_ATTRIBUTE attribute = { "1.3.6.1.4.1.311.12.2.1", 1, &v };
    CTL_ENTRY entry = { { sizeof tag, (BYTE *)tag }, 1, &attribute };
    CERT_EXTENSION extension = { "1.3.6.1.4.1.311.12.2.1", FALSE, { sizeof value, value } };
    char *usage[] = { "1.3.6.1.4.1.311.12.1.1" };
    CTL_INFO c;
    memset(&c, 0, sizeof c);
    c.SubjectUsage.cUsageIdentifier = 1;
    c.SubjectUsage.rgpszUsageIdentifier = usage;
    c.ThisUpdate.dwHighDateTime = 0x01DB0000;
    c.SubjectAlgorithm.pszObjId = "1.3.6.1.4.1.311.12.1.2";
    c.cCTLEntry = 1;
    c.rgCTLEntry = &entry;
    c.cExtension = 1;
    c.rgExtension = &extension;
    CMSG_SIGNER_ENCODE_INFO s;
    memset(&s, 0, sizeof s);
    s.cbSize = sizeof s;
    s.pCertInfo = mine->pCertInfo;
    s.hNCryptKey = key;
    s.HashAlgorithm.pszObjId = szOID_NIST_sha256;
    CERT_BLOB cert = { mine->cbCertEncoded, mine->pbCertEncoded };
    CMSG_SIGNED_ENCODE_INFO e;
    memset(&e, 0, sizeof e);
    e.cbSize = sizeof e;
    e.cSigners = 1;
    e.rgSigners = &s;
    e.cCertEncoded = 1;
    e.rgCertEncoded = &cert;
    DWORD n = 0;
    CryptMsgEncodeAndSignCTL(ENCODING, &c, &e, 0, NULL, &n);
    BYTE *p = room(n);
    BOOL a = CryptMsgEncodeAndSignCTL(ENCODING, &c, &e, 0, p, &n);
    PCCTL_CONTEXT x = CertCreateCTLContext(ENCODING, p, n);
    say("ctl: %d %d, entries %d, usage %s", a, x != NULL, x ? x->pCtlInfo->cCTLEntry : 0, x ? x->pCtlInfo->SubjectUsage.rgpszUsageIdentifier[0] : "");
    if (!x) { say(" %x\n", GetLastError()); return; }
    CTL_ANY_SUBJECT_INFO subject = { { "1.3.6.1.4.1.311.12.1.2", { 0, NULL } }, { sizeof tag, (BYTE *)tag } };
    PCTL_ENTRY f = CertFindSubjectInCTL(ENCODING, CTL_ANY_SUBJECT_TYPE, &subject, x, 0);
    PCCERT_CONTEXT by = NULL;
    a = CryptMsgGetAndVerifySigner(x->hCryptMsg, 0, NULL, 0, &by, NULL);
    say(", subject %d, signed %d", f != NULL && f->cAttribute == 1, a);
    HCERTSTORE store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    a = CertAddCTLContextToStore(store, x, CERT_STORE_ADD_ALWAYS, NULL);
    CTL_FIND_USAGE_PARA u = { sizeof u, { 1, usage }, { 0, NULL }, NULL };
    PCCTL_CONTEXT y = CertFindCTLInStore(store, ENCODING, 0, CTL_FIND_USAGE, &u, NULL);
    say(", in a store %d %d\n", a, y != NULL);
    CertFreeCTLContext(y);
    CertFreeCTLContext(x);
    CertCloseStore(store, 0);
    HANDLE h = CreateFileW(L"made.cat", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD did;
    WriteFile(h, p, n, &did, NULL);
    CloseHandle(h);
    h = TRUST(CryptCATOpen)(L"made.cat", CRYPTCAT_OPEN_EXISTING | CRYPTCAT_OPEN_VERIFYSIGHASH, 0, 0, 0);
    say("catalog: %d %d", TRUST(IsCatalogFile)(NULL, L"made.cat"), h != INVALID_HANDLE_VALUE);
    if (h == INVALID_HANDLE_VALUE) { say(" %x\n", GetLastError()); return; }
    CAT_STORE *t = TRUST(CryptCATStoreFromHandle)(h);
    say(", %d %x %ls %d", t->cbStruct == sizeof *t, t->dwPublicVersion, t->pwszP7File, TRUST(CryptCATHandleFromStore)(t) == h);
    CRYPTCATATTRIBUTE *own = TRUST(CryptCATEnumerateCatAttr)(h, NULL);
    say(", own %ls %x %d", own->pwszReferenceTag, own->dwAttrTypeAndAction, own->cbValue);
    CRYPTCATMEMBER *m = TRUST(CryptCATEnumerateMember)(h, NULL);
    say(", member %ls %d", m->pwszReferenceTag, m->cbStruct == sizeof *m);
    CRYPTCATATTRIBUTE *of = TRUST(CryptCATGetAttrInfo)(h, m, L"osx");
    say(", its %.5s", (char *)(of ? of->pbValue : (BYTE *)"none!"));
    say(", next %d %d, by tag %d", TRUST(CryptCATEnumerateMember)(h, m) != NULL, TRUST(CryptCATEnumerateAttr)(h, m, of) != NULL, TRUST(CryptCATGetMemberInfo)(h, tag) == m);
    say(", closed %d\n", TRUST(CryptCATClose)(h));
    h = TRUST(CryptCATOpen)(L"none.cat", 0, 0, 0, 0);
    say("  none %d %d\n", h == INVALID_HANDLE_VALUE, GetLastError());
}
static LONG verify(LPCWSTR name) {
    WINTRUST_FILE_INFO f = { sizeof f, name };
    WINTRUST_DATA d;
    memset(&d, 0, sizeof d);
    d.cbStruct = sizeof d;
    d.dwUIChoice = WTD_UI_NONE;
    d.dwUnionChoice = WTD_CHOICE_FILE;
    d.pFile = &f;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    return TRUST(WinVerifyTrust)(NULL, &action, &d);
}
// Signs a copy of this very program, as signtool does it: the indirect data, the message over it, and the message into the file.
static void images(void) {
    WCHAR path[MAX_PATH];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    CopyFileW(path, L"copy.exe", FALSE);
    say("image: before %x", verify(L"copy.exe"));
    GUID subject;
    BOOL a = CryptSIPRetrieveSubjectGuid(L"copy.exe", NULL, &subject);
    SIP_DISPATCH_INFO sip;
    memset(&sip, 0, sizeof sip);
    sip.cbSize = sizeof sip;
    BOOL b = CryptSIPLoad(&subject, 0, &sip);
    say(", kind %d %x, functions %d", a, subject.Data1, b && sip.pfGet && sip.pfPut && sip.pfCreate && sip.pfVerify && sip.pfRemove);
    if (!b) { say("\n"); return; }
    SIP_SUBJECTINFO i;
    memset(&i, 0, sizeof i);
    i.cbSize = sizeof i;
    i.pgSubjectType = &subject;
    i.hFile = INVALID_HANDLE_VALUE;
    i.pwsFileName = L"copy.exe";
    i.DigestAlgorithm.pszObjId = szOID_NIST_sha256;
    i.dwEncodingType = ENCODING;
    DWORD n = 0;
    sip.pfCreate(&i, &n, NULL);
    SIP_INDIRECT_DATA *d = (void *)room(n);
    a = sip.pfCreate(&i, &n, d);
    say(", data %d %s %d", a, (char *)d->Data.pszObjId, d->Digest.cbData);
    // SpcIndirectDataContent by hand: the attribute, then the algorithm and the hash.
    static const BYTE start[] = { 0x30, 0x33, 6, 10, 0x2B, 6, 1, 4, 1, 0x82, 0x37, 2, 1, 15 }, middle[] = { 0x30, 0x31, 0x30, 13, 6, 9, 0x60, 0x86, 0x48, 1, 0x65, 3, 4, 2, 1, 5, 0, 4, 0x20 };
    BYTE content[200];
    DWORD m = 2;
    memcpy(content + m, start, sizeof start); m += sizeof start;
    memcpy(content + m, d->Data.Value.pbData, d->Data.Value.cbData); m += d->Data.Value.cbData;
    memcpy(content + m, middle, sizeof middle); m += sizeof middle;
    memcpy(content + m, d->Digest.pbData, 32); m += 32;
    content[0] = 0x30;
    content[1] = (BYTE)(m - 2);
    CMSG_SIGNER_ENCODE_INFO s;
    memset(&s, 0, sizeof s);
    s.cbSize = sizeof s;
    s.pCertInfo = mine->pCertInfo;
    s.hNCryptKey = key;
    s.HashAlgorithm.pszObjId = szOID_NIST_sha256;
    CERT_BLOB cert = { mine->cbCertEncoded, mine->pbCertEncoded };
    CMSG_SIGNED_ENCODE_INFO e;
    memset(&e, 0, sizeof e);
    e.cbSize = sizeof e;
    e.cSigners = 1;
    e.rgSigners = &s;
    e.cCertEncoded = 1;
    e.rgCertEncoded = &cert;
    HCRYPTMSG h = CryptMsgOpenToEncode(ENCODING, 0, CMSG_SIGNED, &e, SPC_INDIRECT_DATA_OBJID, NULL);
    a = CryptMsgUpdate(h, content, m, TRUE);
    n = 0;
    CryptMsgGetParam(h, CMSG_CONTENT_PARAM, 0, NULL, &n);
    BYTE *p = room(n), *q;
    CryptMsgGetParam(h, CMSG_CONTENT_PARAM, 0, p, &n);
    CryptMsgClose(h);
    DWORD index = 9, size = 0, encoding = 0;
    b = sip.pfPut(&i, ENCODING, &index, n, p);
    say(", signed %d, put %d %d\n", a, b, index);
    sip.pfGet(&i, &encoding, 0, &size, NULL);
    q = room(size);
    a = sip.pfGet(&i, &encoding, 0, &size, q);
    say("  got %d %d, verified %d", a, size >= n && same(p, q, n), sip.pfVerify(&i, d));
    say(", trust %x", verify(L"copy.exe"));
    HCERTSTORE store = NULL;
    HCRYPTMSG made = NULL;
    DWORD content_type = 0;
    a = CryptQueryObject(CERT_QUERY_OBJECT_FILE, L"copy.exe", CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED, CERT_QUERY_FORMAT_FLAG_BINARY, 0, NULL, &content_type, NULL, &store, &made, NULL);
    say(", queried %d %d", a, content_type);
    PCCERT_CONTEXT by = NULL;
    a = CryptMsgGetAndVerifySigner(made, 1, &store, 0, &by, NULL);
    char inner[40] = "";
    n = sizeof inner;
    CryptMsgGetParam(made, CMSG_INNER_CONTENT_TYPE_PARAM, 0, inner, &n);
    say(", signer %d, %s", a, inner);
    CryptMsgClose(made);
    CertCloseStore(store, 0);
    HANDLE f = CreateFileW(L"copy.exe", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    DWORD byte = 0xAB, did;
    SetFilePointer(f, 0x4E, NULL, FILE_BEGIN);
    WriteFile(f, &byte, 1, &did, NULL);
    CloseHandle(f);
    a = sip.pfVerify(&i, d);
    say(", changed %x %x", error(a), verify(L"copy.exe"));
    a = sip.pfRemove(&i, 0);
    b = sip.pfGet(&i, &encoding, 0, &size, NULL);
    say(", removed %d %x\n", a, error(b));
    DWORD flags = 0;
    ((void (WINAPI *)(DWORD *))(void *)GetProcAddress(trust, "WintrustGetRegPolicyFlags"))(&flags);
    say("policy: %x", flags);
    a = ((BOOL (WINAPI *)(DWORD))(void *)GetProcAddress(trust, "WintrustSetRegPolicyFlags"))(flags | 0x40);
    ((void (WINAPI *)(DWORD *))(void *)GetProcAddress(trust, "WintrustGetRegPolicyFlags"))(&flags);
    say(" %d %x, self-signed %d %d", a, flags, TRUST(WTHelperCertIsSelfSigned)(ENCODING, root->pCertInfo), TRUST(WTHelperCertIsSelfSigned)(ENCODING, one->pCertInfo));
    // As it was, for the program of the other width has the same registry.
    ((BOOL (WINAPI *)(DWORD))(void *)GetProcAddress(trust, "WintrustSetRegPolicyFlags"))(flags & ~0x40);
    CRYPTUI_WIZ_IMPORT_SRC_INFO from;
    memset(&from, 0, sizeof from);
    from.dwSize = sizeof from;
    from.dwSubjectChoice = CRYPTUI_WIZ_IMPORT_SUBJECT_CERT_CONTEXT;
    from.pCertContext = one;
    store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    a = ((BOOL (WINAPI *)(DWORD, HWND, LPCWSTR, PCCRYPTUI_WIZ_IMPORT_SRC_INFO, HCERTSTORE))(void *)GetProcAddress(ui, "CryptUIWizImport"))(CRYPTUI_WIZ_NO_UI, NULL, NULL, &from, store);
    say(", imported %d %d\n", a, CertEnumCertificatesInStore(store, NULL) != NULL);
    CertCloseStore(store, 0);
}
static PCCERT_CONTEXT certificate(NCRYPT_KEY_HANDLE k, LPCWSTR subject, char *way) {
    BYTE name[100], serial[] = { 0x34, 0x12 };
    CERT_NAME_BLOB b = { sizeof name, name };
    CertStrToNameW(ENCODING, subject, CERT_X500_NAME_STR, NULL, name, &b.cbData, NULL);
    CRYPT_ALGORITHM_IDENTIFIER algorithm = { way, { 0, NULL } };
    PCCERT_CONTEXT c = CertCreateSelfSignCertificate(k, &b, CERT_CREATE_SELFSIGN_NO_KEY_INFO, NULL, &algorithm, NULL, NULL, NULL);
    (void)serial;
    if (c) CertSetCertificateContextProperty(c, CERT_NCRYPT_KEY_HANDLE_PROP_ID, CERT_SET_PROPERTY_INHIBIT_PERSIST_FLAG, (void *)k);
    return c;
}
static NCRYPT_KEY_HANDLE new_key(NCRYPT_PROV_HANDLE provider, LPCWSTR algorithm) {
    NCRYPT_KEY_HANDLE k = 0;
    DWORD policy = NCRYPT_ALLOW_EXPORT_FLAG | NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG;
    NCryptCreatePersistedKey(provider, &k, algorithm, NULL, 0, 0);
    NCryptSetProperty(k, NCRYPT_EXPORT_POLICY_PROPERTY, (BYTE *)&policy, sizeof policy, 0);
    NCryptFinalizeKey(k, 0);
    return k;
}
void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    trust = LoadLibraryW(L"wintrust.dll");
    ui = LoadLibraryW(L"cryptui.dll");
    root = CertCreateCertificateContext(ENCODING, root_bytes, sizeof root_bytes);
    one = CertCreateCertificateContext(ENCODING, one_bytes, sizeof one_bytes);
    two = CertCreateCertificateContext(ENCODING, two_bytes, sizeof two_bytes);
    NCRYPT_PROV_HANDLE provider = 0;
    NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0);
    key = new_key(provider, BCRYPT_RSA_ALGORITHM);
    curve = new_key(provider, BCRYPT_ECDSA_P256_ALGORITHM);
    mine = certificate(key, L"CN=mast signer", szOID_RSA_SHA256RSA);
    PCCERT_CONTEXT other = certificate(curve, L"CN=mast curve", szOID_ECDSA_SHA256);
    say("made: %d %d\n", mine != NULL, other != NULL);
    lists();
    systems();
    facts();
    functions();
    if (mine && other) {
        sign_one("signed", key, mine, FALSE, FALSE);
        sign_one("detached", key, mine, TRUE, FALSE);
        sign_one("curve", curve, other, FALSE, FALSE);
        whole();
        stream();
        keys8();
        catalogs();
        images();
    }
    ExitProcess(0);
}
