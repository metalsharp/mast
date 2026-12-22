// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/system/security.cpp: bcrypt's and ncrypt's keys, Schannel by secur32, crypt32's chains and wintrust, see security.sh.
#define _WIN32_WINNT 0x0A00
#define SECURITY_WIN32
#define SCHANNEL_USE_BLACKLISTS
#include <winsock2.h>
#include <windows.h>
#include <winternl.h>
#include <bcrypt.h>
#include <ncrypt.h>
#include <wincrypt.h>
#include <security.h>
#include <schannel.h>
#include <wintrust.h>
#include <softpub.h>
#include <mscat.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int failures;
#define CHECK(x) do { SetLastError(0); if (!(x)) { printf("  line %d: %s (%lx)\n", __LINE__, #x, GetLastError()); failures++; } } while (0)
#define IS(x, v) do { long long r_ = (long long)(x), v_ = (long long)(v); if (r_ != v_) { printf("  line %d: %s is %llx, not %llx (%lx)\n", __LINE__, #x, r_, v_, GetLastError()); failures++; } } while (0)
typedef std::vector<BYTE> Bytes;
static Bytes hex(const char *t) { Bytes b; for (; t[0] && t[1]; t += 2) { unsigned v; sscanf(t, "%2x", &v); b.push_back((BYTE)v); } return b; }
static bool are(const void *at, const char *t) { Bytes b = hex(t); return !memcmp(at, b.data(), b.size()); }

static void keys() {
    BCRYPT_ALG_HANDLE a;
    BCRYPT_KEY_HANDLE k, k2;
    BYTE out[600];
    ULONG n = 0;
    // FIPS 197, appendix C.1.
    IS(BCryptOpenAlgorithmProvider(&a, BCRYPT_AES_ALGORITHM, NULL, 0), 0);
    IS(BCryptGetProperty(a, BCRYPT_BLOCK_LENGTH, out, 4, &n, 0), 0);
    IS(*(ULONG *)out, 16);
    IS(BCryptSetProperty(a, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_ECB, sizeof BCRYPT_CHAIN_MODE_ECB, 0), 0);
    Bytes key = hex("000102030405060708090a0b0c0d0e0f"), text = hex("00112233445566778899aabbccddeeff");
    IS(BCryptGenerateSymmetricKey(a, &k, NULL, 0, key.data(), 16, 0), 0);
    IS(BCryptEncrypt(k, text.data(), 16, NULL, NULL, 0, out, 16, &n, 0), 0);
    CHECK(are(out, "69c4e0d86a7b0430d8cdb78070b4c55a"));
    IS(BCryptEncrypt(k, text.data(), 15, NULL, NULL, 0, out, 32, &n, 0), 0xC0000206 - 0x100000000LL);
    // CBC of NIST SP 800-38A, F.2.1, and the padding there and back.
    IS(BCryptSetProperty(k, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_CBC, sizeof BCRYPT_CHAIN_MODE_CBC, 0), 0);
    BCryptDestroyKey(k);
    key = hex("2b7e151628aed2a6abf7158809cf4f3c");
    text = hex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51");
    IS(BCryptGenerateSymmetricKey(BCRYPT_AES_CBC_ALG_HANDLE, &k, NULL, 0, key.data(), 16, 0), 0);
    Bytes iv = hex("000102030405060708090a0b0c0d0e0f");
    IS(BCryptEncrypt(k, text.data(), 32, NULL, iv.data(), 16, out, 32, &n, 0), 0);
    CHECK(are(out, "7649abac8119b246cee98e9b12e9197d5086cb9b507219ee95db113a917678b2"));
    CHECK(are(iv.data(), "5086cb9b507219ee95db113a917678b2"));
    iv = hex("000102030405060708090a0b0c0d0e0f");
    IS(BCryptEncrypt(k, text.data(), 20, NULL, NULL, 0, NULL, 0, &n, BCRYPT_BLOCK_PADDING), 0);
    IS(n, 32);
    IS(BCryptEncrypt(k, text.data(), 20, NULL, iv.data(), 16, out, 32, &n, BCRYPT_BLOCK_PADDING), 0);
    iv = hex("000102030405060708090a0b0c0d0e0f");
    BYTE back[64];
    IS(BCryptDecrypt(k, out, 32, NULL, iv.data(), 16, back, sizeof back, &n, BCRYPT_BLOCK_PADDING), 0);
    CHECK(n == 20 && !memcmp(back, text.data(), 20));
    BCryptDestroyKey(k);
    BCryptCloseAlgorithmProvider(a, 0);

    // AES-GCM, test case 4 of its paper.
    key = hex("feffe9928665731c6d6a8f9467308308");
    text = hex("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39");
    Bytes nonce = hex("cafebabefacedbaddecaf888"), extra = hex("feedfacedeadbeeffeedfacedeadbeefabaddad2");
    IS(BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &k, NULL, 0, key.data(), 16, 0), 0);
    BYTE tag[16];
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = nonce.data(); info.cbNonce = 12; info.pbAuthData = extra.data(); info.cbAuthData = 20; info.pbTag = tag; info.cbTag = 16;
    IS(BCryptEncrypt(k, text.data(), 60, &info, NULL, 0, out, 60, &n, 0), 0);
    CHECK(are(out, "42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e2329aca12e"));
    CHECK(are(tag, "5bc94fbc3221a5db94fae95ae7121a47"));
    IS(BCryptDecrypt(k, out, 60, &info, NULL, 0, out, 60, &n, 0), 0);
    CHECK(!memcmp(out, text.data(), 60));
    tag[3] ^= 1;
    IS((ULONG)BCryptDecrypt(k, out, 60, &info, NULL, 0, out, 60, &n, 0), 0xC000A002);
    BCryptDestroyKey(k);

    // PBKDF2 of RFC 6070.
    IS(BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA1_ALG_HANDLE, (PUCHAR)"password", 8, (PUCHAR)"salt", 4, 4096, out, 20, 0), 0);
    CHECK(are(out, "4b007901b765489abead49d926f721d065a429c1"));

    // Two of ECDH agree, by way of a blob.
    BCRYPT_KEY_HANDLE p, q, other;
    BYTE blob[400];
    IS(BCryptGenerateKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, &p, 256, 0), 0);
    IS(BCryptFinalizeKeyPair(p, 0), 0);
    IS(BCryptGenerateKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, &q, 256, 0), 0);
    IS(BCryptFinalizeKeyPair(q, 0), 0);
    IS(BCryptExportKey(q, NULL, BCRYPT_ECCPUBLIC_BLOB, blob, sizeof blob, &n, 0), 0);
    IS(n, 72);
    IS(((BCRYPT_ECCKEY_BLOB *)blob)->dwMagic, BCRYPT_ECDH_PUBLIC_P256_MAGIC);
    IS(BCryptImportKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, NULL, BCRYPT_ECCPUBLIC_BLOB, &other, blob, n, 0), 0);
    BCRYPT_SECRET_HANDLE one, two;
    IS(BCryptSecretAgreement(p, other, &one, 0), 0);
    IS(BCryptSecretAgreement(q, p, &two, 0), 0);
    BYTE x[32], y[32];
    BCryptBuffer hash = { sizeof BCRYPT_SHA256_ALGORITHM, KDF_HASH_ALGORITHM, (void *)BCRYPT_SHA256_ALGORITHM };
    BCryptBufferDesc list = { BCRYPTBUFFER_VERSION, 1, &hash };
    IS(BCryptDeriveKey(one, BCRYPT_KDF_HASH, &list, x, 32, &n, 0), 0);
    IS(n, 32);
    IS(BCryptDeriveKey(two, BCRYPT_KDF_HASH, &list, y, 32, &n, 0), 0);
    CHECK(!memcmp(x, y, 32));
    BCryptDestroySecret(one); BCryptDestroySecret(two); BCryptDestroyKey(p); BCryptDestroyKey(q); BCryptDestroyKey(other);

    // Signatures.
    BYTE digest[32], sign[600];
    IS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, (PUCHAR)"abc", 3, digest, 32), 0);
    CHECK(are(digest, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    IS(BCryptGenerateKeyPair(BCRYPT_RSA_ALG_HANDLE, &k, 2048, 0), 0);
    IS(BCryptFinalizeKeyPair(k, 0), 0);
    BCRYPT_PKCS1_PADDING_INFO pad = { BCRYPT_SHA256_ALGORITHM };
    IS(BCryptSignHash(k, &pad, digest, 32, sign, sizeof sign, &n, BCRYPT_PAD_PKCS1), 0);
    IS(n, 256);
    IS(BCryptExportKey(k, NULL, BCRYPT_RSAPUBLIC_BLOB, out, sizeof out, &n, 0), 0);
    IS(BCryptImportKeyPair(BCRYPT_RSA_ALG_HANDLE, NULL, BCRYPT_RSAPUBLIC_BLOB, &k2, out, n, 0), 0);
    IS(BCryptVerifySignature(k2, &pad, digest, 32, sign, 256, BCRYPT_PAD_PKCS1), 0);
    digest[0] ^= 1;
    IS((ULONG)BCryptVerifySignature(k2, &pad, digest, 32, sign, 256, BCRYPT_PAD_PKCS1), 0xC000A000);
    BCRYPT_OAEP_PADDING_INFO oaep = { BCRYPT_SHA1_ALGORITHM, NULL, 0 };
    IS(BCryptEncrypt(k2, digest, 32, &oaep, NULL, 0, sign, 256, &n, BCRYPT_PAD_OAEP), 0);
    IS(BCryptDecrypt(k, sign, 256, &oaep, NULL, 0, back, sizeof back, &n, BCRYPT_PAD_OAEP), 0);
    CHECK(n == 32 && !memcmp(back, digest, 32));
    BCryptDestroyKey(k2);
    IS(BCryptExportKey(k, NULL, BCRYPT_RSAFULLPRIVATE_BLOB, NULL, 0, &n, 0), 0);
    Bytes full(n);
    IS(BCryptExportKey(k, NULL, BCRYPT_RSAFULLPRIVATE_BLOB, full.data(), n, &n, 0), 0);
    IS(BCryptImportKeyPair(BCRYPT_RSA_ALG_HANDLE, NULL, BCRYPT_RSAFULLPRIVATE_BLOB, &k2, full.data(), n, 0), 0);
    BCryptDestroyKey(k); BCryptDestroyKey(k2);

    NCRYPT_PROV_HANDLE prov;
    NCRYPT_KEY_HANDLE nk;
    IS(NCryptOpenStorageProvider(&prov, MS_KEY_STORAGE_PROVIDER, 0), 0);
    IS((ULONG)NCryptOpenKey(prov, &nk, L"MastTest", 0, 0), 0x80090016);
    IS(NCryptCreatePersistedKey(prov, &nk, BCRYPT_ECDSA_P256_ALGORITHM, L"MastTest", 0, 0), 0);
    IS(NCryptFinalizeKey(nk, 0), 0);
    DWORD m = 0;
    IS(NCryptSignHash(nk, NULL, digest, 32, sign, sizeof sign, &m, 0), 0);
    IS(m, 64);
    NCryptFreeObject(nk);
    IS(NCryptOpenKey(prov, &nk, L"MastTest", 0, 0), 0);
    IS(NCryptVerifySignature(nk, NULL, digest, 32, sign, 64, 0), 0);
    IS((ULONG)NCryptExportKey(nk, 0, BCRYPT_ECCPRIVATE_BLOB, NULL, blob, sizeof blob, &m, 0), 0x80090029);
    IS(NCryptDeleteKey(nk, 0), 0);
    NCryptFreeObject(prov);
}

// SCH_CREDENTIALS, the structure of programs that know of TLS 1.3, which not every version of the headers has.
struct Parameters { DWORD ids; void *names; DWORD disabled, suites; void *list; DWORD flags; };
struct Newer { DWORD version, format, certificates; PCCERT_CONTEXT *own; HCERTSTORE root; DWORD mappers; void **mapper; DWORD life, flags, count; Parameters *parameters; };

// A request by TLS to a server on this Mac. `manual` leaves the certificate, which nobody trusts, to this program, and `newest`
// asks for TLS 1.3.
static void request(int port, bool manual, bool good_name, bool newest) {
    static SecurityFunctionTableW *f;
    f = InitSecurityInterfaceW();
    CHECK(f && f->InitializeSecurityContextW && f->EncryptMessage && f->DecryptMessage);
    if (!f) return;
    SCHANNEL_CRED c = {};
    c.dwVersion = SCHANNEL_CRED_VERSION;
    c.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
    c.dwFlags = SCH_CRED_NO_DEFAULT_CREDS | (manual ? SCH_CRED_MANUAL_CRED_VALIDATION : SCH_CRED_AUTO_CRED_VALIDATION);
    CredHandle cred;
    TimeStamp ts;
    Newer n = {};
    n.version = 5;
    n.flags = c.dwFlags;
    IS(f->AcquireCredentialsHandleW(NULL, (LPWSTR)UNISP_NAME_W, SECPKG_CRED_OUTBOUND, NULL, newest ? (void *)&n : &c, NULL, NULL, &cred, &ts), SEC_E_OK);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a = {};
    a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(s, (sockaddr *)&a, sizeof a)) { printf("  no server\n"); failures++; return; }
    CtxtHandle ctx;
    DWORD flags = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM, got = 0;
    SecBuffer out = { 0, SECBUFFER_TOKEN, NULL };
    SecBufferDesc od = { SECBUFFER_VERSION, 1, &out };
    SECURITY_STATUS r = f->InitializeSecurityContextW(&cred, NULL, (LPWSTR)L"localhost", flags, 0, 0, NULL, 0, &ctx, &od, &got, &ts);
    IS(r, SEC_I_CONTINUE_NEEDED);
    CHECK(out.cbBuffer > 40);
    send(s, (char *)out.pvBuffer, out.cbBuffer, 0);
    f->FreeContextBuffer(out.pvBuffer);
    std::string in;
    char b[5000];
    bool more = true;
    while (r == SEC_I_CONTINUE_NEEDED || r == SEC_E_INCOMPLETE_MESSAGE) {
        if (more) { int n = recv(s, b, 700, 0); if (n <= 0) { printf("  the server went\n"); failures++; break; } in.append(b, n); }
        SecBuffer i[2] = { { (ULONG)in.size(), SECBUFFER_TOKEN, &in[0] }, { 0, SECBUFFER_EMPTY, NULL } };
        SecBufferDesc id = { SECBUFFER_VERSION, 2, i };
        out = { 0, SECBUFFER_TOKEN, NULL };
        r = f->InitializeSecurityContextW(&cred, &ctx, NULL, flags, 0, 0, &id, 0, NULL, &od, &got, &ts);
        more = true;
        if (r == SEC_E_INCOMPLETE_MESSAGE) continue;
        if (out.cbBuffer) { send(s, (char *)out.pvBuffer, out.cbBuffer, 0); f->FreeContextBuffer(out.pvBuffer); }
        if (i[1].BufferType == SECBUFFER_EXTRA) { in = in.substr(in.size() - i[1].cbBuffer); more = false; } else in.clear();
    }
    if (!manual) { IS(r, SEC_E_UNTRUSTED_ROOT); f->DeleteSecurityContext(&ctx); f->FreeCredentialsHandle(&cred); closesocket(s); return; }
    IS(r, SEC_E_OK);
    if (r != SEC_E_OK) return;
    SecPkgContext_StreamSizes z;
    IS(f->QueryContextAttributesW(&ctx, SECPKG_ATTR_STREAM_SIZES, &z), SEC_E_OK);
    IS(z.cbMaximumMessage, 16384);
    SecPkgContext_ConnectionInfo about;
    IS(f->QueryContextAttributesW(&ctx, SECPKG_ATTR_CONNECTION_INFO, &about), SEC_E_OK);
    IS(about.dwProtocol, newest ? 0x2000 : SP_PROT_TLS1_2_CLIENT);
    CHECK(about.dwCipherStrength >= 128);

    PCCERT_CONTEXT cert = NULL;
    IS(f->QueryContextAttributesW(&ctx, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &cert), SEC_E_OK);
    CERT_CHAIN_PARA para = { sizeof para };
    PCCERT_CHAIN_CONTEXT chain = NULL;
    CHECK(CertGetCertificateChain(NULL, cert, NULL, cert->hCertStore, &para, 0, NULL, &chain));
    IS(chain->TrustStatus.dwErrorStatus, CERT_TRUST_IS_UNTRUSTED_ROOT);
    HTTPSPolicyCallbackData https = {};
    https.cbStruct = sizeof https; https.dwAuthType = AUTHTYPE_SERVER; https.pwszServerName = (WCHAR *)(good_name ? L"localhost" : L"example.com");
    CERT_CHAIN_POLICY_PARA pp = { sizeof pp, 0, &https };
    CERT_CHAIN_POLICY_STATUS ps = { sizeof ps };
    CHECK(CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &pp, &ps));
    IS(ps.dwError, (DWORD)CERT_E_UNTRUSTEDROOT);
    CertFreeCertificateChain(chain);
    // With the certificate as the only root it is right.
    HCERTSTORE roots = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    CHECK(CertAddCertificateContextToStore(roots, cert, CERT_STORE_ADD_ALWAYS, NULL));
    CERT_CHAIN_ENGINE_CONFIG ec = { sizeof ec };
    ec.hExclusiveRoot = roots;
    HCERTCHAINENGINE engine = NULL;
    CHECK(CertCreateCertificateChainEngine(&ec, &engine));
    CHECK(CertGetCertificateChain(engine, cert, NULL, NULL, &para, 0, NULL, &chain));
    IS(chain->TrustStatus.dwErrorStatus, 0);
    CHECK(CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &pp, &ps));
    IS(ps.dwError, good_name ? 0 : (DWORD)CERT_E_CN_NO_MATCH);
    CertFreeCertificateChain(chain);
    CertFreeCertificateChainEngine(engine);
    CertCloseStore(roots, 0);
    CertFreeCertificateContext(cert);

    std::string ask = "GET / HTTP/1.0\r\n\r\n", m(z.cbHeader + ask.size() + z.cbTrailer, 0);
    memcpy(&m[z.cbHeader], ask.data(), ask.size());
    SecBuffer e[4] = { { z.cbHeader, SECBUFFER_STREAM_HEADER, &m[0] }, { (ULONG)ask.size(), SECBUFFER_DATA, &m[z.cbHeader] },
        { z.cbTrailer, SECBUFFER_STREAM_TRAILER, &m[z.cbHeader + ask.size()] }, { 0, SECBUFFER_EMPTY, NULL } };
    SecBufferDesc ed = { SECBUFFER_VERSION, 4, e };
    IS(f->EncryptMessage(&ctx, 0, &ed, 0), SEC_E_OK);
    send(s, m.data(), e[0].cbBuffer + e[1].cbBuffer + e[2].cbBuffer, 0);
    std::string text;
    r = SEC_E_INCOMPLETE_MESSAGE;
    for (;;) {
        if (in.empty() || r == SEC_E_INCOMPLETE_MESSAGE) { int n = recv(s, b, sizeof b, 0); if (n <= 0) break; in.append(b, n); }
        SecBuffer d[4] = { { (ULONG)in.size(), SECBUFFER_DATA, &in[0] }, {}, {}, {} };
        SecBufferDesc dd = { SECBUFFER_VERSION, 4, d };
        r = f->DecryptMessage(&ctx, &dd, 0, NULL);
        if (r == SEC_E_INCOMPLETE_MESSAGE) continue;
        if (r != SEC_E_OK) break;
        std::string rest;
        for (auto &x : d) { if (x.BufferType == SECBUFFER_DATA) text.append((char *)x.pvBuffer, x.cbBuffer); if (x.BufferType == SECBUFFER_EXTRA) rest = in.substr(in.size() - x.cbBuffer); }
        in = rest;
    }
    CHECK(r == SEC_I_CONTEXT_EXPIRED || r == SEC_E_OK || r == SEC_E_INCOMPLETE_MESSAGE);
    CHECK(text.find("200 ok") != std::string::npos && text.find(newest ? "TLSv1.3" : "TLSv1.2") != std::string::npos);
    DWORD shut = SCHANNEL_SHUTDOWN;
    SecBuffer t = { sizeof shut, SECBUFFER_TOKEN, &shut };
    SecBufferDesc td = { SECBUFFER_VERSION, 1, &t };
    IS(f->ApplyControlToken(&ctx, &td), SEC_E_OK);
    out = { 0, SECBUFFER_TOKEN, NULL };
    IS(f->InitializeSecurityContextW(&cred, &ctx, NULL, flags, 0, 0, NULL, 0, NULL, &od, &got, &ts), SEC_E_OK);
    CHECK(out.cbBuffer > 5);
    f->FreeContextBuffer(out.pvBuffer);
    IS(f->DeleteSecurityContext(&ctx), SEC_E_OK);
    IS(f->FreeCredentialsHandle(&cred), SEC_E_OK);
    closesocket(s);
}
static void tls(int port) {
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    for (bool newest : { false, true }) {
        request(port, true, true, newest);
        request(port, true, false, newest);
        request(port, false, true, newest);
    }
    CredHandle c;
    TimeStamp t;
    IS(AcquireCredentialsHandleA(NULL, (LPSTR)"NTLM", SECPKG_CRED_OUTBOUND, NULL, NULL, NULL, NULL, &c, &t), SEC_E_SECPKG_NOT_FOUND);
    PSecPkgInfoA about = NULL;
    IS(QuerySecurityPackageInfoA((LPSTR)UNISP_NAME_A, &about), SEC_E_OK);
    CHECK(about && !strcmp(about->Name, UNISP_NAME_A) && about->wRPCID == UNISP_RPC_ID);
    FreeContextBuffer(about);
}

static LONG trusted(const WCHAR *file, std::string *who) {
    WINTRUST_FILE_INFO f = { sizeof f, file };
    WINTRUST_DATA d = {};
    d.cbStruct = sizeof d; d.dwUIChoice = WTD_UI_NONE; d.fdwRevocationChecks = WTD_REVOKE_NONE; d.dwUnionChoice = WTD_CHOICE_FILE;
    d.pFile = &f; d.dwStateAction = WTD_STATEACTION_VERIFY;
    GUID g = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    LONG r = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &g, &d);
    CRYPT_PROVIDER_DATA *p = d.hWVTStateData ? WTHelperProvDataFromStateData(d.hWVTStateData) : NULL;
    CRYPT_PROVIDER_SGNR *s = p ? WTHelperGetProvSignerFromChain(p, 0, FALSE, 0) : NULL;
    CRYPT_PROVIDER_CERT *c = s ? WTHelperGetProvCertFromChain(s, 0) : NULL;
    char name[256];
    if (c && who && CertGetNameStringA(c->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, name, sizeof name)) *who = name;
    d.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &g, &d);
    return r;
}
static void signatures(const char *file) {
    WCHAR self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    IS((ULONG)trusted(self, NULL), (ULONG)TRUST_E_NOSIGNATURE);
    IS(trusted(L"C:\\Windows\\System32\\kernel32.dll", NULL), 0);
    if (!file) return;
    WCHAR w[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, file, -1, w, MAX_PATH);
    std::string who;
    LONG r = trusted(w, &who);
    printf("  %s: %lx, by %s\n", file, r, who.c_str());
    IS(r, 0);
    CHECK(!who.empty());
    // The same by the message itself.
    HCERTSTORE store = NULL;
    HCRYPTMSG msg = NULL;
    CHECK(CryptQueryObject(CERT_QUERY_OBJECT_FILE, w, CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED, CERT_QUERY_FORMAT_FLAG_BINARY, 0, NULL, NULL, NULL, &store, &msg, NULL));
    DWORD n = 0;
    CHECK(CryptMsgGetParam(msg, CMSG_SIGNER_INFO_PARAM, 0, NULL, &n));
    Bytes b(n);
    CHECK(CryptMsgGetParam(msg, CMSG_SIGNER_INFO_PARAM, 0, b.data(), &n));
    CMSG_SIGNER_INFO *i = (CMSG_SIGNER_INFO *)b.data();
    CERT_INFO ci = {};
    ci.Issuer = i->Issuer; ci.SerialNumber = i->SerialNumber;
    PCCERT_CONTEXT c = CertFindCertificateInStore(store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, CERT_FIND_SUBJECT_CERT, &ci, NULL);
    char name[256] = "";
    CHECK(c && CertGetNameStringA(c, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, name, sizeof name) && who == name);
    CHECK(i->AuthAttrs.cAttr >= 2);
    if (c) CertFreeCertificateContext(c);
    CryptMsgClose(msg);
    CertCloseStore(store, 0);
    // One byte changed: not the file that was signed.
    CHECK(CopyFileW(w, L"changed.bin", FALSE));
    HANDLE h = CreateFileW(L"changed.bin", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    BYTE x;
    DWORD m;
    SetFilePointer(h, 0x1200, NULL, FILE_BEGIN);
    ReadFile(h, &x, 1, &m, NULL);
    x ^= 1;
    SetFilePointer(h, 0x1200, NULL, FILE_BEGIN);
    WriteFile(h, &x, 1, &m, NULL);
    CloseHandle(h);
    IS((ULONG)trusted(L"changed.bin", NULL), (ULONG)TRUST_E_BAD_DIGEST);
    DeleteFileW(L"changed.bin");
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    std::string what = argc > 1 ? argv[1] : "";
    if (what == "keys") keys(); else if (what == "tls") tls(atoi(argv[2])); else if (what == "signatures") signatures(argc > 2 ? argv[2] : NULL); else return 2;
    printf("%s: done, %d failed\n", what.c_str(), failures);
    return failures != 0;
}
