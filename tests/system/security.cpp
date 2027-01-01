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
#include <psapi.h>
#include <softpub.h>
#include <mscat.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "roots.h"

static int failures;
#define CHECK(x) do { SetLastError(0); if (!(x)) { printf("  line %d: %s (%lx)\n", __LINE__, #x, GetLastError()); failures++; } } while (0)
#define IS(x, v) do { long long r_ = (long long)(x), v_ = (long long)(v); if (r_ != v_) { printf("  line %d: %s is %llx, not %llx (%lx)\n", __LINE__, #x, r_, v_, GetLastError()); failures++; } } while (0)
typedef std::vector<BYTE> Bytes;
static Bytes hex(const char *t) { Bytes b; for (; t[0] && t[1]; t += 2) { unsigned v; sscanf(t, "%2x", &v); b.push_back((BYTE)v); } return b; }
static bool are(const void *at, const char *t) { Bytes b = hex(t); return !memcmp(at, b.data(), b.size()); }

static SIZE_T memory_used() {
    PROCESS_MEMORY_COUNTERS_EX c = {};
    c.cb = sizeof c;
    K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&c, sizeof c);
    return c.WorkingSetSize;
}
// Digests of data that comes in pieces, by CNG and by CryptoAPI, against those made at once.
static void hashes() {
    static const struct { const WCHAR *name; ALG_ID id; ULONG size; const char *abc; } all[] = {
        { L"MD5", CALG_MD5, 16, "900150983cd24fb0d6963f7d28e17f72" },
        { L"SHA1", CALG_SHA1, 20, "a9993e364706816aba3e25717850c26c9cd0d89d" },
        { L"SHA256", CALG_SHA_256, 32, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" },
        { L"SHA384", CALG_SHA_384, 48, "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7" },
        { L"SHA512", CALG_SHA_512, 64, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f" },
    };
    static const ULONG pieces[] = { 1, 63, 64, 65, 0, 128, 4000, 679 };
    Bytes data(5000), big(1 << 20, 'x');
    for (size_t i = 0; i < data.size(); i++) data[i] = (BYTE)(i * 7 + i / 256);
    HCRYPTPROV p = 0;
    CHECK(CryptAcquireContextA(&p, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT));
    for (auto &a : all) {
        BYTE want[64], got[64];
        BCRYPT_ALG_HANDLE plain, keyed;
        BCRYPT_HASH_HANDLE h, twin;
        IS(BCryptOpenAlgorithmProvider(&plain, a.name, NULL, 0), 0);
        IS(BCryptOpenAlgorithmProvider(&keyed, a.name, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG), 0);
        IS(BCryptHash(plain, NULL, 0, (PUCHAR)"abc", 3, got, a.size), 0);
        CHECK(are(got, a.abc));
        for (int k = 0; k < 2; k++) {
            ULONG at = 0;
            IS(BCryptHash(k ? keyed : plain, k ? (PUCHAR)"secret" : NULL, k ? 6 : 0, data.data(), (ULONG)data.size(), want, a.size), 0);
            IS(BCryptCreateHash(k ? keyed : plain, &h, NULL, 0, k ? (PUCHAR)"secret" : NULL, k ? 6 : 0, 0), 0);
            // Twice, as a hash begins again once it is finished; and a copy made in the middle goes on by itself.
            for (int round = 0; round < 2; round++) {
                at = 0;
                for (int i = 0; i < 8; i++) {
                    if (i == 4) IS(BCryptDuplicateHash(h, &twin, NULL, 0, 0), 0);
                    IS(BCryptHashData(h, data.data() + at, pieces[i], 0), 0);
                    at += pieces[i];
                }
                IS(at, data.size());
                IS(BCryptFinishHash(h, got, a.size, 0), 0);
                CHECK(!memcmp(got, want, a.size));
                IS(BCryptHashData(twin, data.data() + 193, (ULONG)data.size() - 193, 0), 0);
                IS(BCryptFinishHash(twin, got, a.size, 0), 0);
                CHECK(!memcmp(got, want, a.size));
                IS(BCryptDestroyHash(twin), 0);
            }
            IS(BCryptDestroyHash(h), 0);
            // CryptoAPI's: an HMAC has its key as a key's blob, and is told its hash after it was made.
            HCRYPTHASH c = 0, d = 0;
            HCRYPTKEY key = 0;
            if (k) {
                struct { BLOBHEADER h; DWORD n; BYTE key[6]; } blob = { { PLAINTEXTKEYBLOB, CUR_BLOB_VERSION, 0, CALG_RC2 }, 6, { 's', 'e', 'c', 'r', 'e', 't' } };
                CHECK(CryptImportKey(p, (BYTE *)&blob, sizeof blob, 0, CRYPT_IPSEC_HMAC_KEY, &key));
                HMAC_INFO info = {};
                info.HashAlgid = a.id;
                CHECK(CryptCreateHash(p, CALG_HMAC, key, 0, &c));
                CHECK(CryptSetHashParam(c, HP_HMAC_INFO, (BYTE *)&info, 0));
            } else CHECK(CryptCreateHash(p, a.id, 0, 0, &c));
            CHECK(CryptHashData(c, data.data(), 100, 0));
            CHECK(CryptDuplicateHash(c, NULL, 0, &d));
            CHECK(CryptHashData(c, data.data() + 100, (DWORD)data.size() - 100, 0));
            CHECK(CryptHashData(d, data.data() + 100, (DWORD)data.size() - 100, 0));
            HCRYPTHASH both[] = { c, d };
            for (HCRYPTHASH x : both) {
                DWORD n = sizeof got;
                CHECK(CryptGetHashParam(x, HP_HASHVAL, got, &n, 0));
                CHECK(n == a.size && !memcmp(got, want, n));
                CHECK(CryptDestroyHash(x));
            }
            if (key) CryptDestroyKey(key);
        }
        // No data at all, with a key that is none.
        IS(BCryptHash(keyed, NULL, 0, NULL, 0, want, a.size), 0);
        IS(BCryptHash(plain, NULL, 0, NULL, 0, got, a.size), 0);
        CHECK(memcmp(want, got, a.size));
        IS(BCryptCreateHash(keyed, &h, NULL, 0, NULL, 0, 0), 0);
        IS(BCryptFinishHash(h, got, a.size, 0), 0);
        CHECK(!memcmp(want, got, a.size));
        BCryptDestroyHash(h);
        BCryptCloseAlgorithmProvider(plain, 0);
        BCryptCloseAlgorithmProvider(keyed, 0);
    }
    // What was hashed isn't kept: a program checks a download of any size this way.
    BCRYPT_HASH_HANDLE h;
    HCRYPTHASH c = 0;
    BYTE one[32], two[32];
    DWORD n = 32;
    IS(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &h, NULL, 0, NULL, 0, 0), 0);
    CHECK(CryptCreateHash(p, CALG_SHA_256, 0, 0, &c));
    SIZE_T before = memory_used();
    for (int i = 0; i < 100; i++) { BCryptHashData(h, big.data(), (ULONG)big.size(), 0); CryptHashData(c, big.data(), (DWORD)big.size(), 0); }
    CHECK(memory_used() < before + (32 << 20));
    IS(BCryptFinishHash(h, one, 32, 0), 0);
    CHECK(CryptGetHashParam(c, HP_HASHVAL, two, &n, 0));
    CHECK(!memcmp(one, two, 32));
    BCryptDestroyHash(h);
    CryptDestroyHash(c);
    CryptReleaseContext(p, 0);
}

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

    // An ECDSA key that stays in memory. Verify with its public part alone.
    IS(BCryptOpenAlgorithmProvider(&a, BCRYPT_ECDSA_P256_ALGORITHM, NULL, 0), 0);
    IS(BCryptGenerateKeyPair(a, &k, 256, 0), 0);
    IS(BCryptFinalizeKeyPair(k, 0), 0);
    IS(BCryptSignHash(k, NULL, digest, 32, sign, sizeof sign, &n, 0), 0);
    IS(n, 64);
    IS(BCryptExportKey(k, NULL, BCRYPT_ECCPUBLIC_BLOB, blob, sizeof blob, &n, 0), 0);
    IS(BCryptImportKeyPair(a, NULL, BCRYPT_ECCPUBLIC_BLOB, &k2, blob, n, 0), 0);
    IS(BCryptVerifySignature(k2, NULL, digest, 32, sign, 64, 0), 0);
    BCryptDestroyKey(k); BCryptDestroyKey(k2); BCryptCloseAlgorithmProvider(a, 0);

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
    // Right or not, it doesn't end at Microsoft's root, whichever is asked for.
    for (DWORD flags = 0; flags <= 0x20000; flags += 0x20000) {
        CERT_CHAIN_POLICY_PARA mp = { sizeof mp, flags };
        CHECK(CertVerifyCertificateChainPolicy((LPCSTR)7, chain, &mp, &ps));
        IS(ps.dwError, (DWORD)CERT_E_UNTRUSTEDROOT);
    }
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

// Schannel's two sides.
static PCCERT_CONTEXT from_file(const char *name) {
    FILE *f = fopen(name, "rb");
    if (!f) { CHECK(!"the file"); return NULL; }
    static char b[16384];
    CRYPT_DATA_BLOB all = { (DWORD)fread(b, 1, sizeof b, f), (BYTE *)b };
    fclose(f);
    HCERTSTORE s = PFXImportCertStore(&all, L"test", CRYPT_USER_KEYSET);
    PCCERT_CONTEXT c = s ? CertEnumCertificatesInStore(s, NULL) : NULL;
    CHECK(c);
    if (s) CertCloseStore(s, 0);
    return c;
}
static SECURITY_STATUS credentials(PCCERT_CONTEXT own, DWORD use, DWORD protocols, CredHandle *to) {
    SCHANNEL_CRED c = {};
    c.dwVersion = SCHANNEL_CRED_VERSION;
    c.grbitEnabledProtocols = protocols;
    c.dwFlags = SCH_CRED_NO_DEFAULT_CREDS | (use == SECPKG_CRED_OUTBOUND ? SCH_CRED_MANUAL_CRED_VALIDATION : 0);
    if (own) { c.cCreds = 1; c.paCred = &own; }
    TimeStamp t;
    return AcquireCredentialsHandleW(NULL, (LPWSTR)UNISP_NAME_W, use, NULL, &c, NULL, NULL, to, &t);
}
// SEC_APPLICATION_PROTOCOLS with ALPN's names, each after its length.
static std::string protocols(const std::string &names) {
    std::string t(10, 0);
    *(DWORD *)&t[0] = (DWORD)names.size() + 6;
    *(DWORD *)&t[4] = 2;
    *(WORD *)&t[8] = (WORD)names.size();
    return t + names;
}
struct Side {
    bool server;
    CredHandle *cred;
    std::string names;
    CtxtHandle ctx = {};
    bool begun = false;
    SECURITY_STATUS r = SEC_I_CONTINUE_NEEDED;
    DWORD got = 0;
    std::string left;
    // Takes what came and gives what is to be sent.
    std::string step(const std::string &came, DWORD more = 0) {
        std::string out;
        left += came;
        while (r == SEC_I_CONTINUE_NEEDED || r == SEC_E_INCOMPLETE_MESSAGE) {
            if (left.empty() && (begun || server)) break;
            SecBuffer in[3] = { { (ULONG)left.size(), SECBUFFER_TOKEN, &left[0] }, { 0, SECBUFFER_EMPTY, NULL }, { (ULONG)names.size(), SECBUFFER_APPLICATION_PROTOCOLS, &names[0] } };
            SecBufferDesc id = { SECBUFFER_VERSION, names.empty() || begun ? 2ul : 3ul, in }, first = { SECBUFFER_VERSION, 1, in + 2 };
            SecBuffer o = { 0, SECBUFFER_TOKEN, NULL };
            SecBufferDesc od = { SECBUFFER_VERSION, 1, &o };
            TimeStamp t;
            if (server) r = AcceptSecurityContext(cred, begun ? &ctx : NULL, &id, ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_STREAM | ASC_REQ_CONFIDENTIALITY | ASC_REQ_EXTENDED_ERROR | more, 0, &ctx, &od, &got, &t);
            else r = InitializeSecurityContextW(cred, begun ? &ctx : NULL, (LPWSTR)L"localhost", ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM | ISC_REQ_CONFIDENTIALITY | ISC_REQ_EXTENDED_ERROR | more, 0, 0, begun ? &id : names.empty() ? NULL : &first, 0, &ctx, &od, &got, &t);
            bool was = begun;
            begun = true;
            if (r == SEC_E_INCOMPLETE_MESSAGE) { CHECK(in[1].BufferType == SECBUFFER_MISSING && in[1].cbBuffer); break; }
            if (o.pvBuffer) { out.append((char *)o.pvBuffer, o.cbBuffer); FreeContextBuffer(o.pvBuffer); }
            left = (was || server) && in[1].BufferType == SECBUFFER_EXTRA ? left.substr(left.size() - in[1].cbBuffer) : "";
        }
        return out;
    }
    std::string seal(std::string text) {
        SecPkgContext_StreamSizes z = {};
        IS(QueryContextAttributesW(&ctx, SECPKG_ATTR_STREAM_SIZES, &z), SEC_E_OK);
        std::string m = std::string(z.cbHeader, 0) + text + std::string(z.cbTrailer, 0);
        SecBuffer e[4] = { { z.cbHeader, SECBUFFER_STREAM_HEADER, &m[0] }, { (ULONG)text.size(), SECBUFFER_DATA, &m[z.cbHeader] }, { z.cbTrailer, SECBUFFER_STREAM_TRAILER, &m[z.cbHeader + text.size()] }, { 0, SECBUFFER_EMPTY, NULL } };
        SecBufferDesc d = { SECBUFFER_VERSION, 4, e };
        IS(EncryptMessage(&ctx, 0, &d, 0), SEC_E_OK);
        return m.substr(0, e[0].cbBuffer + e[1].cbBuffer + e[2].cbBuffer);
    }
    std::string open(std::string in) {
        SecBuffer e[4] = { { (ULONG)in.size(), SECBUFFER_DATA, &in[0] }, {}, {}, {} };
        SecBufferDesc d = { SECBUFFER_VERSION, 4, e };
        r = DecryptMessage(&ctx, &d, 0, NULL);
        std::string text;
        if (r == SEC_E_OK) for (auto &x : e) if (x.BufferType == SECBUFFER_DATA) text.assign((char *)x.pvBuffer, x.cbBuffer);
        return text;
    }
    std::string peer() {
        PCCERT_CONTEXT c = NULL;
        char b[64] = "";
        if (QueryContextAttributesW(&ctx, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &c) != SEC_E_OK) return "nobody";
        CertGetNameStringA(c, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, b, sizeof b);
        CertFreeCertificateContext(c);
        return b;
    }
};
static void both() {
    PCCERT_CONTEXT c = from_file("c.pfx"), d = from_file("d.pfx");
    if (!c || !d) return;
    CredHandle none, server, client, plain;
    IS(credentials(NULL, SECPKG_CRED_INBOUND, 0, &none), SEC_E_NO_CREDENTIALS);
    PCCERT_CONTEXT bare = CertCreateCertificateContext(X509_ASN_ENCODING, c->pbCertEncoded, c->cbCertEncoded);
    IS(credentials(bare, SECPKG_CRED_INBOUND, 0, &none), SEC_E_NO_CREDENTIALS);
    CertFreeCertificateContext(bare);
    for (DWORD v : { 0x400, 0x1000 }) for (int way = 0; way < 5; way++) for (size_t piece : { 100000, 99 }) {
        // 0 no certificate is asked for, 1 one is given, 2 there is none; 3 a protocol above that both have, 4 one that they don't.
        IS(credentials(way == 1 ? d : c, SECPKG_CRED_INBOUND, v, &server), SEC_E_OK);
        IS(credentials(way == 1 ? c : d, SECPKG_CRED_OUTBOUND, v * 2, &client), SEC_E_OK);
        IS(credentials(NULL, SECPKG_CRED_OUTBOUND, v * 2, &plain), SEC_E_OK);
        Side a = { true, &server, way > 2 ? protocols("\2h2\10http/1.1") : "" }, b = { false, way == 2 ? &plain : &client, way > 2 ? protocols(way == 3 ? "\10http/1.1\2h2" : "\1x") : "" };
        DWORD ask = way == 1 || way == 2 ? ASC_REQ_MUTUAL_AUTH : 0;
        auto to_server = b.step("");
        // The credentials needn't stay.
        for (int round = 0; round < 5 && (!to_server.empty()); round++) {
            std::string to_client;
            for (size_t i = 0; i < to_server.size(); i += piece) to_client += a.step(to_server.substr(i, piece), ask);
            to_server.clear();
            for (size_t i = 0; i < to_client.size(); i += piece) to_server += b.step(to_client.substr(i, piece));
        }
        if (way == 4) {
            IS(a.r, SEC_E_APPLICATION_PROTOCOL_MISMATCH);
            CHECK(b.r != SEC_E_OK && b.r != SEC_I_CONTINUE_NEEDED);
        } else {
            IS(a.r, SEC_E_OK);
            IS(b.r, SEC_E_OK);
            CHECK(a.peer() == (way == 1 ? "localhost" : "nobody") && b.peer() == (way == 1 ? "someone" : "localhost"));
            IS(!!(a.got & ASC_RET_MUTUAL_AUTH), way == 1);
            CHECK(a.got & ASC_RET_STREAM && a.got & ASC_RET_ALLOCATED_MEMORY);
            SecPkgContext_ConnectionInfo about = {};
            IS(QueryContextAttributesW(&a.ctx, SECPKG_ATTR_CONNECTION_INFO, &about), SEC_E_OK);
            IS(about.dwProtocol, v);
            PCCERT_CONTEXT mine = NULL;
            IS(QueryContextAttributesW(&a.ctx, SECPKG_ATTR_LOCAL_CERT_CONTEXT, &mine), SEC_E_OK);
            CHECK(mine && mine->cbCertEncoded == (way == 1 ? d : c)->cbCertEncoded);
            CertFreeCertificateContext(mine);
            SecPkgContext_ApplicationProtocol p = {};
            IS(QueryContextAttributesW(&a.ctx, SECPKG_ATTR_APPLICATION_PROTOCOL, &p), SEC_E_OK);
            CHECK(std::string((char *)p.ProtocolId, p.ProtocolIdSize) == (way == 3 ? "h2" : ""));
            CHECK(a.open(b.seal("to the server")) == "to the server");
            CHECK(b.open(a.seal(std::string(16384, 'x'))) == std::string(16384, 'x'));
            DWORD shut = SCHANNEL_SHUTDOWN, got;
            SecBuffer t = { sizeof shut, SECBUFFER_TOKEN, &shut };
            SecBufferDesc td = { SECBUFFER_VERSION, 1, &t };
            IS(ApplyControlToken(&a.ctx, &td), SEC_E_OK);
            t = { 0, SECBUFFER_TOKEN, NULL };
            TimeStamp ts;
            IS(AcceptSecurityContext(&server, &a.ctx, NULL, ASC_REQ_ALLOCATE_MEMORY, 0, &a.ctx, &td, &got, &ts), SEC_E_OK);
            b.open(std::string((char *)t.pvBuffer, t.cbBuffer));
            IS(b.r, SEC_I_CONTEXT_EXPIRED);
            FreeContextBuffer(t.pvBuffer);
        }
        IS(DeleteSecurityContext(&a.ctx), SEC_E_OK);
        IS(DeleteSecurityContext(&b.ctx), SEC_E_OK);
        for (auto *h : { &server, &client, &plain }) IS(FreeCredentialsHandle(h), SEC_E_OK);
    }
    CertFreeCertificateContext(c);
    CertFreeCertificateContext(d);
}
// A server for security.sh's openssl: says who came, and what they said, until both have come.
static void serve(int port) {
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    PCCERT_CONTEXT c = from_file("c.pfx");
    CredHandle cred;
    IS(credentials(c, SECPKG_CRED_INBOUND, 0x1400, &cred), SEC_E_OK);
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a = {};
    a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK(!bind(l, (sockaddr *)&a, sizeof a) && !listen(l, 5));
    for (int i = 0; i < 2; i++) {
        SOCKET s = accept(l, NULL, NULL);
        Side side = { true, &cred, "" };
        char b[4096];
        while (side.r == SEC_I_CONTINUE_NEEDED || side.r == SEC_E_INCOMPLETE_MESSAGE) {
            int n = recv(s, b, sizeof b, 0);
            if (n <= 0) break;
            auto out = side.step(std::string(b, n), ASC_REQ_MUTUAL_AUTH);
            send(s, out.data(), (int)out.size(), 0);
        }
        IS(side.r, SEC_E_OK);
        std::string in = side.left, text;
        while (side.r == SEC_E_OK && (text = side.open(in)).empty() && side.r == SEC_E_INCOMPLETE_MESSAGE) { int n = recv(s, b, sizeof b, 0); if (n <= 0) break; in.append(b, n); side.r = SEC_E_OK; }
        SecPkgContext_ConnectionInfo about = {};
        QueryContextAttributesW(&side.ctx, SECPKG_ATTR_CONNECTION_INFO, &about);
        sprintf(b, "%s said %.5s by %lx\n", side.peer().c_str(), text.c_str(), (unsigned long)about.dwProtocol);
        auto out = side.seal(b);
        send(s, out.data(), (int)out.size(), 0);
        shutdown(s, SD_SEND);
        while (recv(s, b, sizeof b, 0) > 0) {}
        closesocket(s);
        DeleteSecurityContext(&side.ctx);
    }
    FreeCredentialsHandle(&cred);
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
// What a WINTRUST_SIGNATURE_SETTINGS gets: how many signatures a file has besides its first, and the verdict on one of them.
struct Settings { DWORD size, index, flags, others, verified; void *policy; };
static LONG trusted_one(const WCHAR *file, Settings *s) {
    WINTRUST_FILE_INFO f = { sizeof f, file };
    struct { WINTRUST_DATA d; void *more[4]; } u = {};
    u.d.cbStruct = sizeof(void *) == 8 ? 88 : 52; u.d.dwUIChoice = WTD_UI_NONE; u.d.dwUnionChoice = WTD_CHOICE_FILE; u.d.pFile = &f;
    *(Settings **)((char *)&u + (sizeof(void *) == 8 ? 80 : 48)) = s;
    GUID g = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    return WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &g, &u.d);
}
static void signatures(const char *file) {
    WCHAR self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    IS((ULONG)trusted(self, NULL), (ULONG)TRUST_E_NOSIGNATURE);
    IS(trusted(L"C:\\Windows\\System32\\kernel32.dll", NULL), 0);
    Settings one = { sizeof one, 0, 3, 99, 99 };
    IS(trusted_one(L"C:\\Windows\\System32\\kernel32.dll", &one), 0);
    CHECK(one.others == 0 && one.verified == 0);
    if (!file) return;
    WCHAR w[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, file, -1, w, MAX_PATH);
    std::string who;
    LONG r = trusted(w, &who);
    printf("  %s: %lx, by %s\n", file, r, who.c_str());
    IS(r, 0);
    CHECK(!who.empty());
    one = { sizeof one, 0, 3, 99, 99 };
    IS(trusted_one(w, &one), 0);
    printf("  %lu more\n", one.others);
    Settings past = { sizeof past, one.others + 1, 3, 99, 99 };
    IS((ULONG)trusted_one(w, &past), (ULONG)TRUST_E_NOSIGNATURE);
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

// A root that Windows trusts and macOS dropped: right for a certificate that is for signing programs, and for no other.
static DWORD chain_errors(const unsigned char *der, DWORD n) {
    PCCERT_CONTEXT c = CertCreateCertificateContext(X509_ASN_ENCODING, der, n);
    CERT_CHAIN_PARA para = { sizeof para };
    PCCERT_CHAIN_CONTEXT chain = NULL;
    CHECK(c && CertGetCertificateChain(NULL, c, NULL, NULL, &para, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, NULL, &chain));
    DWORD errors = chain ? chain->TrustStatus.dwErrorStatus : ~0u;
    if (chain) CertFreeCertificateChain(chain);
    CertFreeCertificateContext(c);
    return errors;
}
// A time stamp of Symantec's, at the time that it was made: its authority goes on to Thawte Timestamping CA, which Windows trusts.
static DWORD stamp_errors() {
    PCCERT_CONTEXT c = CertCreateCertificateContext(X509_ASN_ENCODING, stamping_signer, sizeof stamping_signer);
    HCERTSTORE more = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    CHECK(more && CertAddEncodedCertificateToStore(more, X509_ASN_ENCODING, stamping_authority, sizeof stamping_authority, CERT_STORE_ADD_ALWAYS, NULL));
    SYSTEMTIME st = { 2016, 1, 5, 15, 20, 37, 10, 0 };
    FILETIME when;
    SystemTimeToFileTime(&st, &when);
    LPSTR stamping = (LPSTR)szOID_PKIX_KP_TIMESTAMP_SIGNING;
    CERT_CHAIN_PARA para = { sizeof para };
    para.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND; para.RequestedUsage.Usage.cUsageIdentifier = 1; para.RequestedUsage.Usage.rgpszUsageIdentifier = &stamping;
    PCCERT_CHAIN_CONTEXT chain = NULL;
    CHECK(c && CertGetCertificateChain(NULL, c, &when, more, &para, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, NULL, &chain));
    DWORD errors = chain ? chain->TrustStatus.dwErrorStatus : ~0u;
    CHECK(chain && chain->rgpChain[0]->cElement == 3);
    if (chain) CertFreeCertificateChain(chain);
    if (more) CertCloseStore(more, 0);
    CertFreeCertificateContext(c);
    return errors;
}
static void signers() {
    IS(chain_errors(signing_authority, sizeof signing_authority), 0);
    IS(chain_errors(its_root, sizeof its_root), CERT_TRUST_IS_UNTRUSTED_ROOT);
    IS(stamp_errors(), 0);
}

// Chains of the certificates that security.sh made: `errors` is what is wrong with one of a file, `policy` what the policy for a server says of
// it with `checks` let pass.
static PCCERT_CONTEXT certificate_in(const char *name) {
    Bytes b(8192);
    FILE *f = fopen(name, "rb");
    CHECK(f);
    if (!f) return NULL;
    b.resize(fread(b.data(), 1, b.size(), f));
    fclose(f);
    PCCERT_CONTEXT c = CertCreateCertificateContext(X509_ASN_ENCODING, b.data(), (DWORD)b.size());
    CHECK(c);
    return c;
}
struct Judged { DWORD errors, elements, policy; };
static Judged judged(PCCERT_CONTEXT c, HCERTCHAINENGINE engine, HCERTSTORE more, DWORD flags, DWORD checks) {
    CERT_CHAIN_PARA para = { sizeof para };
    PCCERT_CHAIN_CONTEXT chain = NULL;
    CHECK(CertGetCertificateChain(engine, c, NULL, more, &para, flags, NULL, &chain));
    HTTPSPolicyCallbackData https = {};
    https.cbStruct = sizeof https; https.dwAuthType = AUTHTYPE_SERVER; https.fdwChecks = checks;
    CERT_CHAIN_POLICY_PARA pp = { sizeof pp, 0, &https };
    CERT_CHAIN_POLICY_STATUS ps = { sizeof ps };
    CHECK(CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &pp, &ps));
    Judged j = { chain->TrustStatus.dwErrorStatus, chain->rgpChain[0]->cElement, ps.dwError };
    CertFreeCertificateChain(chain);
    CertFreeCertificateContext(c);
    return j;
}
static Judged judged(const char *name, HCERTCHAINENGINE engine, HCERTSTORE more, DWORD flags, DWORD checks) { return judged(certificate_in(name), engine, more, flags, checks); }
// The certificate in the store CA with this name, or NULL.
static PCCERT_CONTEXT in_ca(const wchar_t *name) {
    HCERTSTORE s = CertOpenSystemStoreW(0, L"CA");
    PCCERT_CONTEXT c = CertFindCertificateInStore(s, X509_ASN_ENCODING, 0, CERT_FIND_SUBJECT_STR_W, name, NULL);
    CertCloseStore(s, 0);
    return c;
}
#define STAMPER CertCreateCertificateContext(X509_ASN_ENCODING, stamper, sizeof stamper)
static const wchar_t STAMPS[] = L"DigiCert Trusted G4 RSA4096 SHA256 TimeStamping CA";
// What the program before this one learned: one is found without anybody's help.
static void learned() {
    Judged j = judged(STAMPER, NULL, NULL, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, 0);
    IS(j.errors, 0);
    IS(j.elements, 3);
    PCCERT_CONTEXT c = in_ca(STAMPS);
    CHECK(c && c->cbCertEncoded == sizeof its_issuer && !memcmp(c->pbCertEncoded, its_issuer, sizeof its_issuer));
    CHECK(!in_ca(L"Mast inter"));
}
static HCERTCHAINENGINE only(const char *root) {
    HCERTSTORE roots = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    PCCERT_CONTEXT c = certificate_in(root);
    CHECK(CertAddCertificateContextToStore(roots, c, CERT_STORE_ADD_ALWAYS, NULL));
    CertFreeCertificateContext(c);
    CERT_CHAIN_ENGINE_CONFIG ec = { sizeof ec };
    ec.hExclusiveRoot = roots;
    HCERTCHAINENGINE engine = NULL;
    CHECK(CertCreateCertificateChainEngine(&ec, &engine));
    CertCloseStore(roots, 0);
    return engine;
}
static void chains() {
    // One that has ended and that nobody trusts is both, so a program that lets old ones pass doesn't let it.
    Judged j = judged("ended.der", NULL, NULL, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, 0x2000);
    IS(j.errors, CERT_TRUST_IS_NOT_TIME_VALID | CERT_TRUST_IS_UNTRUSTED_ROOT);
    IS(j.policy, (DWORD)CERT_E_UNTRUSTEDROOT);
    HCERTCHAINENGINE its = only("ended.der");
    j = judged("ended.der", its, NULL, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, 0x2000);
    IS(j.errors, CERT_TRUST_IS_NOT_TIME_VALID);
    IS(j.policy, 0);
    IS(judged("ended.der", its, NULL, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, 0).policy, (DWORD)CERT_E_EXPIRED);
    CertFreeCertificateChainEngine(its);

    // An issuer that nobody gave is fetched from where the certificate says that it is, as a certificate or in a message, unless the program forbids it.
    HCERTCHAINENGINE below = only("root.der");
    j = judged("alone.der", below, NULL, 0x2000 /* CERT_CHAIN_DISABLE_AIA */, 0);
    IS(j.errors, CERT_TRUST_IS_PARTIAL_CHAIN);
    IS(j.elements, 1);
    IS(judged("alone.der", below, NULL, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, 0).errors, CERT_TRUST_IS_PARTIAL_CHAIN);
    for (const char *name : { "alone.der", "bundled.der" }) {
        j = judged(name, below, NULL, 0, 0);
        IS(j.errors, 0);
        IS(j.elements, 3);
    }
    // The store CA helps to build a chain. It isn't a reason for trust, and what the Mac doesn't trust doesn't get there by itself.
    CHECK(!in_ca(L"Mast inter"));
    HCERTSTORE ca = CertOpenSystemStoreW(0, L"CA");
    PCCERT_CONTEXT inter = certificate_in("inter.der"), kept = NULL;
    CHECK(CertAddCertificateContextToStore(ca, inter, CERT_STORE_ADD_ALWAYS, &kept));
    j = judged("alone.der", below, NULL, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, 0);
    IS(j.errors, 0);
    IS(j.elements, 3);
    j = judged("alone.der", NULL, NULL, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, 0);
    IS(j.errors, CERT_TRUST_IS_PARTIAL_CHAIN);
    IS(j.elements, 2);
    CHECK(CertDeleteCertificateFromStore(kept));
    CertFreeCertificateContext(inter);
    CertCloseStore(ca, 0);
    // Certificates that are deleted while they are enumerated, as the page of CertDeleteCertificateFromStore shows it.
    HCERTSTORE emptied = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    for (const char *file : { "alone.der", "inter.der", "alone.der" }) {
        PCCERT_CONTEXT one = certificate_in(file);
        CHECK(CertAddCertificateContextToStore(emptied, one, CERT_STORE_ADD_ALWAYS, NULL));
        CertFreeCertificateContext(one);
    }
    int deleted = 0;
    for (PCCERT_CONTEXT one = NULL; (one = CertEnumCertificatesInStore(emptied, one)) != NULL; deleted++) CHECK(CertDeleteCertificateFromStore(CertDuplicateCertificateContext(one)));
    IS(deleted, 3);
    CHECK(!CertEnumCertificatesInStore(emptied, NULL));
    CertCloseStore(emptied, 0);
    CertFreeCertificateChainEngine(below);
    // An engine's additional stores help as CA does.
    HCERTSTORE more = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL), roots = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    PCCERT_CONTEXT below_root = certificate_in("inter.der"), its_own = certificate_in("root.der"), named = certificate_in("alone.der");
    CHECK(CertAddCertificateContextToStore(more, below_root, CERT_STORE_ADD_ALWAYS, NULL) && CertAddCertificateContextToStore(roots, its_own, CERT_STORE_ADD_ALWAYS, NULL));
    CERT_CHAIN_ENGINE_CONFIG ec = { sizeof ec };
    ec.cAdditionalStore = 1; ec.rghAdditionalStore = &more; ec.hExclusiveRoot = roots;
    ec.dwFlags = CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL;
    HCERTCHAINENGINE helped = NULL;
    CHECK(CertCreateCertificateChainEngine(&ec, &helped));
    CertCloseStore(roots, 0);
    j = judged("alone.der", helped, NULL, 0, 0);
    IS(j.errors, 0);
    IS(j.elements, 3);
    // Servers by their IPv6 address.
    for (const wchar_t *server : { L"::1", L"[::1]", L"0:0:0:0:0:0:0:1", L"::2", L"mast.test", L"other.test" }) {
        CERT_CHAIN_PARA para = { sizeof para };
        PCCERT_CHAIN_CONTEXT chain = NULL;
        CHECK(CertGetCertificateChain(helped, named, NULL, NULL, &para, 0, NULL, &chain));
        HTTPSPolicyCallbackData https = {};
        https.cbStruct = sizeof https; https.dwAuthType = AUTHTYPE_SERVER; https.pwszServerName = (WCHAR *)server;
        CERT_CHAIN_POLICY_PARA pp = { sizeof pp, 0, &https };
        CERT_CHAIN_POLICY_STATUS ps = { sizeof ps };
        CHECK(CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &pp, &ps));
        IS(ps.dwError, wcschr(server, L'2') || *server == L'o' ? (DWORD)CERT_E_CN_NO_MATCH : 0);
        CertFreeCertificateChain(chain);
    }
    // One that is in the store Disallowed is refused.
    HCERTSTORE disallowed = CertOpenSystemStoreW(0, L"Disallowed");
    PCCERT_CONTEXT there = NULL;
    CHECK(CertAddCertificateContextToStore(disallowed, below_root, CERT_STORE_ADD_ALWAYS, &there));
    j = judged("alone.der", helped, NULL, 0, 0);
    IS(j.errors, CERT_TRUST_IS_EXPLICIT_DISTRUST);
    IS(j.policy, (DWORD)TRUST_E_EXPLICIT_DISTRUST);
    CHECK(CertDeleteCertificateFromStore(there));
    IS(judged("alone.der", helped, NULL, 0, 0).errors, 0);
    CertCloseStore(disallowed, 0);
    CertFreeCertificateChainEngine(helped);
    // Searches by uses, by a property and by an id.
    CHECK(CertAddCertificateContextToStore(more, named, CERT_STORE_ADD_ALWAYS, NULL));
    char server_use[] = szOID_PKIX_KP_SERVER_AUTH, client_use[] = szOID_PKIX_KP_CLIENT_AUTH;
    LPSTR uses[] = { server_use, client_use };
    CERT_ENHKEY_USAGE wanted = { 1, uses };
    auto found = [&](DWORD flags, DWORD kind, const void *what) {
        int n = 0;
        for (PCCERT_CONTEXT one = NULL; (one = CertFindCertificateInStore(more, X509_ASN_ENCODING, flags, kind, what, one)) != NULL;) n++;
        return n;
    };
    IS(found(0, CERT_FIND_ENHKEY_USAGE, &wanted), 1);
    IS(found(CERT_FIND_OPTIONAL_ENHKEY_USAGE_FLAG, CERT_FIND_ENHKEY_USAGE, &wanted), 2);
    wanted.cUsageIdentifier = 2;
    IS(found(0, CERT_FIND_ENHKEY_USAGE, &wanted), 0);
    IS(found(CERT_FIND_OR_ENHKEY_USAGE_FLAG, CERT_FIND_ENHKEY_USAGE, &wanted), 1);
    DWORD friendly = CERT_FRIENDLY_NAME_PROP_ID;
    IS(found(0, CERT_FIND_PROPERTY, &friendly), 0);
    PCCERT_CONTEXT first = CertEnumCertificatesInStore(more, NULL);
    CRYPT_DATA_BLOB friendly_name = { 10, (BYTE *)L"Mast" };
    CHECK(CertSetCertificateContextProperty(first, CERT_FRIENDLY_NAME_PROP_ID, 0, &friendly_name));
    IS(found(0, CERT_FIND_PROPERTY, &friendly), 1);
    CERT_ID id = {};
    id.dwIdChoice = CERT_ID_ISSUER_SERIAL_NUMBER;
    id.IssuerSerialNumber.Issuer = first->pCertInfo->Issuer; id.IssuerSerialNumber.SerialNumber = first->pCertInfo->SerialNumber;
    IS(found(0, CERT_FIND_CERT_ID, &id), 1);
    CertFreeCertificateContext(first);
    CertFreeCertificateContext(below_root); CertFreeCertificateContext(its_own); CertFreeCertificateContext(named);
    CertCloseStore(more, 0);
    // One that the Mac trusts is kept there for whoever reads the store later, also after a chain that wasn't good.
    CHECK(!in_ca(STAMPS));
    HCERTSTORE given = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    CHECK(CertAddEncodedCertificateToStore(given, X509_ASN_ENCODING, its_issuer, sizeof its_issuer, CERT_STORE_ADD_ALWAYS, NULL));
    PCCERT_CONTEXT c = STAMPER;
    CERT_CHAIN_PARA para = { sizeof para };
    PCCERT_CHAIN_CONTEXT chain = NULL;
    SYSTEMTIME late = { 2040, 1, 0, 1 };
    FILETIME then;
    SystemTimeToFileTime(&late, &then);
    CHECK(CertGetCertificateChain(NULL, c, &then, given, &para, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, NULL, &chain));
    CHECK(chain && chain->TrustStatus.dwErrorStatus & CERT_TRUST_IS_NOT_TIME_VALID);
    CertFreeCertificateChain(chain);
    CertFreeCertificateContext(c);
    CertCloseStore(given, 0);
    CHECK(in_ca(STAMPS));
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    std::string what = argc > 1 ? argv[1] : "";
    if (what == "keys") { hashes(); keys(); signers(); } else if (what == "tls") tls(atoi(argv[2])); else if (what == "both") both(); else if (what == "chains") chains(); else if (what == "learned") learned(); else if (what == "serve") serve(atoi(argv[2])); else if (what == "signatures") signatures(argc > 2 ? argv[2] : NULL); else return 2;
    printf("%s: done, %d failed\n", what.c_str(), failures);
    return failures != 0;
}
