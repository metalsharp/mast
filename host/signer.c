// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/signer.c: who signed a Windows program, for the question before a downloaded one runs for the first time, see host/app.m. A name
// is given only if the signature is the file's, unchanged, and its certificate leads to a root that macOS or Windows trusts. From
// Microsoft's "Windows Authenticode Portable Executable Signature Format", the PE format's page, and RFC 2315 and 5652.
//
// Whether the certificate was taken back later isn't asked.

#include <CommonCrypto/CommonDigest.h>
#include <Security/Security.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef struct { const uint8_t *all, *at, *end; int tag; } der;

// The element at the start of what is left, which then begins after it. Lengths of up to four bytes.
static int next(const uint8_t **p, const uint8_t *end, der *d) {
    const uint8_t *q = *p;
    if (end - q < 2) return 0;
    d->all = q; d->tag = *q++;
    size_t n = *q++;
    if (n & 0x80) {
        int k = n & 0x7F; n = 0;
        if (!k || k > 4 || end - q < k) return 0;
        while (k--) n = n << 8 | *q++;
    }
    if ((size_t)(end - q) < n) return 0;
    d->at = q; d->end = q + n; *p = d->end;
    return 1;
}
static size_t size(der d) { return (size_t)(d.end - d.at); }
static size_t whole(der d) { return (size_t)(d.end - d.all); }
static int same(der a, der b) { return whole(a) == whole(b) && !memcmp(a.all, b.all, whole(a)); }
static int is(der d, const void *oid, size_t n) { return d.tag == 6 && size(d) == n && !memcmp(d.at, oid, n); }

enum { MD5 = 1, SHA1, SHA256, SHA384, SHA512 };
static int digest_of(der d) {
    if (is(d, "\x2B\x0E\x03\x02\x1A", 5)) return SHA1;
    if (is(d, "\x60\x86\x48\x01\x65\x03\x04\x02\x01", 9)) return SHA256;
    if (is(d, "\x60\x86\x48\x01\x65\x03\x04\x02\x02", 9)) return SHA384;
    if (is(d, "\x60\x86\x48\x01\x65\x03\x04\x02\x03", 9)) return SHA512;
    // MD5 proves nothing any more.
    return 0;
}
typedef struct { int kind; CC_SHA1_CTX one; CC_SHA256_CTX two; CC_SHA512_CTX big; } hasher;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static void begin(hasher *h, int kind) {
    h->kind = kind;
    if (kind == SHA1) CC_SHA1_Init(&h->one); else if (kind == SHA256) CC_SHA256_Init(&h->two);
    else if (kind == SHA384) CC_SHA384_Init(&h->big); else CC_SHA512_Init(&h->big);
}
static void add(hasher *h, const uint8_t *p, size_t n) {
    while (n) {
        CC_LONG k = n > 1 << 30 ? 1 << 30 : (CC_LONG)n;
        if (h->kind == SHA1) CC_SHA1_Update(&h->one, p, k); else if (h->kind == SHA256) CC_SHA256_Update(&h->two, p, k);
        else if (h->kind == SHA384) CC_SHA384_Update(&h->big, p, k); else CC_SHA512_Update(&h->big, p, k);
        p += k, n -= k;
    }
}
static size_t finish(hasher *h, uint8_t *to) {
    if (h->kind == SHA1) return CC_SHA1_Final(to, &h->one), 20;
    if (h->kind == SHA256) return CC_SHA256_Final(to, &h->two), 32;
    if (h->kind == SHA384) return CC_SHA384_Final(to, &h->big), 48;
    return CC_SHA512_Final(to, &h->big), 64;
}
#pragma clang diagnostic pop

static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }

// The program's digest: all of the file but its checksum, the entry for its certificates, and those.
static size_t image_digest(const uint8_t *file, size_t n, int kind, size_t sum, size_t entry, size_t table, size_t room, uint8_t *to) {
    hasher h;
    begin(&h, kind);
    add(&h, file, sum);
    add(&h, file + sum + 4, entry - sum - 4);
    add(&h, file + entry + 8, table - entry - 8);
    add(&h, file + table + room, n - table - room);
    // Eight bytes at a time, with zeros after the last.
    static const uint8_t zeros[8];
    if ((n - room) % 8) add(&h, zeros, 8 - (n - room) % 8);
    return finish(&h, to);
}

extern CFArrayRef mast_roots_of_windows(void);
extern int mast_below_oldest(SecTrustRef trust);
extern void mast_complete(SecTrustRef *trust, CFMutableArrayRef list, SecPolicyRef policy);

// Whether the certificates lead from the first to a trusted root, on a day that it was good on.
static int trusted(CFMutableArrayRef list, CFAbsoluteTime day) {
    SecPolicyRef policy = SecPolicyCreateBasicX509();
    SecTrustRef trust = NULL;
    int good = 0;
    if (SecTrustCreateWithCertificates(list, policy, &trust) == errSecSuccess) {
        // Some leave out the certificate between.
        mast_complete(&trust, list, policy);
        CFDateRef then = CFDateCreate(NULL, day);
        SecTrustSetVerifyDate(trust, then);
        good = SecTrustEvaluateWithError(trust, NULL);
        if (!good) {
            CFArrayRef roots = mast_roots_of_windows();
            SecTrustSetAnchorCertificates(trust, roots);
            SecTrustSetAnchorCertificatesOnly(trust, true);
            good = SecTrustEvaluateWithError(trust, NULL);
            CFRelease(roots);
        }
        if (!good && mast_below_oldest(trust)) good = SecTrustEvaluateWithError(trust, NULL);
        CFRelease(then);
        CFRelease(trust);
    }
    CFRelease(policy);
    return good;
}

// A day in the middle of the certificate's time. Programs are signed while it is good and stay valid after that, by a time stamp.
static CFAbsoluteTime middle(const uint8_t *p, const uint8_t *end) {
    CFAbsoluteTime t[2] = {0, 0};
    for (int i = 0; i < 2; i++) {
        der d;
        if (!next(&p, end, &d)) return CFAbsoluteTimeGetCurrent();
        char s[20] = "";
        size_t n = size(d) < 15 ? size(d) : 15;
        memcpy(s, d.at, n);
        int year = 0, month = 1, day = 1;
        if (d.tag == 0x17) { sscanf(s, "%2d%2d%2d", &year, &month, &day); year += year < 50 ? 2000 : 1900; } else sscanf(s, "%4d%2d%2d", &year, &month, &day);
        struct tm g = {.tm_year = year - 1900, .tm_mon = month - 1, .tm_mday = day};
        t[i] = (CFAbsoluteTime)timegm(&g) - kCFAbsoluteTimeIntervalSince1970;
    }
    return (t[0] + t[1]) / 2;
}

// Goes through one SignedData. 1 with the signer's name if everything is right.
static int check(const uint8_t *file, size_t n, const uint8_t *p, const uint8_t *end, size_t sum, size_t entry, size_t table, size_t room, char *name, size_t space) {
    der d, data, version, algorithms, content, certificates = {0}, signers, one;
    // ContentInfo: its type, and the SignedData as [0].
    if (!next(&p, end, &d) || d.tag != 0x30) return 0;
    p = d.at, end = d.end;
    if (!next(&p, end, &d) || !is(d, "\x2A\x86\x48\x86\xF7\x0D\x01\x07\x02", 9) || !next(&p, end, &d) || d.tag != 0xA0) return 0;
    p = d.at;
    if (!next(&p, d.end, &data) || data.tag != 0x30) return 0;
    p = data.at, end = data.end;
    if (!next(&p, end, &version) || !next(&p, end, &algorithms) || !next(&p, end, &content) || !next(&p, end, &signers)) return 0;
    if (signers.tag == 0xA0) { certificates = signers; if (!next(&p, end, &signers)) return 0; }
    if (signers.tag == 0xA1 && !next(&p, end, &signers)) return 0;
    if (signers.tag != 0x31 || !certificates.all) return 0;

    // The content: SpcIndirectDataContent, whose last part is the digest of the program and its algorithm.
    const uint8_t *q = content.at;
    der type, box, spc, about, info, algorithm, value;
    if (!next(&q, content.end, &type) || !is(type, "\x2B\x06\x01\x04\x01\x82\x37\x02\x01\x04", 10) || !next(&q, content.end, &box) || box.tag != 0xA0) return 0;
    q = box.at;
    if (!next(&q, box.end, &spc)) return 0;
    q = spc.at;
    if (!next(&q, spc.end, &about) || !next(&q, spc.end, &info)) return 0;
    q = info.at;
    if (!next(&q, info.end, &algorithm) || !next(&q, info.end, &value)) return 0;
    q = algorithm.at;
    if (!next(&q, algorithm.end, &d)) return 0;
    uint8_t digest[64];
    int kind = digest_of(d);
    if (!kind || image_digest(file, n, kind, sum, entry, table, room, digest) != size(value) || memcmp(digest, value.at, size(value))) return 0;

    // The first signer: a version, its certificate's issuer and number, the digest's algorithm, what is signed, how, and the signature.
    q = signers.at;
    if (!next(&q, signers.end, &one)) return 0;
    der which, issuer, number, attributes, how, signature;
    q = one.at;
    if (!next(&q, one.end, &version) || !next(&q, one.end, &which) || !next(&q, one.end, &algorithm) || !next(&q, one.end, &attributes) || attributes.tag != 0xA0
        || !next(&q, one.end, &how) || !next(&q, one.end, &signature) || signature.tag != 4) return 0;
    q = which.at;
    if (!next(&q, which.end, &issuer) || !next(&q, which.end, &number)) return 0;
    q = algorithm.at;
    if (!next(&q, algorithm.end, &d) || !(kind = digest_of(d))) return 0;
    // The attributes have the digest of the content, without its tag and length.
    hasher h;
    begin(&h, kind);
    add(&h, spc.at, size(spc));
    size_t length = finish(&h, digest);
    int found = 0;
    for (q = attributes.at; next(&q, attributes.end, &d);) {
        const uint8_t *r = d.at;
        der key, values;
        if (!next(&r, d.end, &key) || !next(&r, d.end, &values) || !is(key, "\x2A\x86\x48\x86\xF7\x0D\x01\x09\x04", 9)) continue;
        r = values.at;
        found = next(&r, values.end, &value) && size(value) == length && !memcmp(value.at, digest, length);
    }
    if (!found) return 0;

    // The signer's certificate first, and the others after it.
    CFMutableArrayRef list = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    CFAbsoluteTime day = 0;
    found = 0;
    for (q = certificates.at; next(&q, certificates.end, &d);) {
        CFDataRef raw = CFDataCreate(NULL, d.all, (CFIndex)whole(d));
        SecCertificateRef c = SecCertificateCreateWithData(NULL, raw);
        CFRelease(raw);
        if (!c) continue;
        const uint8_t *r = d.at;
        der body, serial, x, by, time;
        int its = 0;
        if (next(&r, d.end, &body)) {
            r = body.at;
            if (next(&r, body.end, &serial) && (serial.tag != 0xA0 || next(&r, body.end, &serial)) && next(&r, body.end, &x) && next(&r, body.end, &by) && next(&r, body.end, &time))
                its = same(serial, number) && same(by, issuer);
        }
        if (its && !found) { CFArrayInsertValueAtIndex(list, 0, c); found = 1; day = middle(time.at, time.end); if (day > CFAbsoluteTimeGetCurrent()) day = CFAbsoluteTimeGetCurrent(); } else CFArrayAppendValue(list, c);
        CFRelease(c);
    }
    int good = 0;
    if (found) {
        SecCertificateRef c = (SecCertificateRef)CFArrayGetValueAtIndex(list, 0);
        SecKeyRef key = SecCertificateCopyKey(c);
        // What is signed is the attributes as a set, not as the [0] they are in the file.
        CFMutableDataRef set = CFDataCreateMutable(NULL, 0);
        CFDataAppendBytes(set, attributes.all, (CFIndex)whole(attributes));
        CFDataGetMutableBytePtr(set)[0] = 0x31;
        CFDataRef mark = CFDataCreate(NULL, signature.at, (CFIndex)size(signature));
        SecKeyAlgorithm rsa[] = {0, 0, kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA1, kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA256, kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA384, kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA512};
        SecKeyAlgorithm ec[] = {0, 0, kSecKeyAlgorithmECDSASignatureMessageX962SHA1, kSecKeyAlgorithmECDSASignatureMessageX962SHA256, kSecKeyAlgorithmECDSASignatureMessageX962SHA384, kSecKeyAlgorithmECDSASignatureMessageX962SHA512};
        for (int i = 0; key && !good && i < 2; i++) {
            SecKeyAlgorithm a = i ? ec[kind] : rsa[kind];
            if (SecKeyIsAlgorithmSupported(key, kSecKeyOperationTypeVerify, a)) good = SecKeyVerifySignature(key, a, set, mark, NULL);
        }
        good = good && trusted(list, day);
        if (good) {
            CFStringRef common = NULL;
            if (SecCertificateCopyCommonName(c, &common) != errSecSuccess || !common) common = SecCertificateCopySubjectSummary(c);
            good = common && CFStringGetCString(common, name, (CFIndex)space, kCFStringEncodingUTF8) && *name;
            if (common) CFRelease(common);
        }
        if (key) CFRelease(key);
        CFRelease(set);
        CFRelease(mark);
    }
    CFRelease(list);
    return good;
}

// The name of who signed the program, in `space` bytes. 1 with it, 0 if nobody did, and -1 if there is a signature that isn't good.
int mast_signer(const char *path, char *name, size_t space) {
    if (space) *name = 0;
    int f = open(path, O_RDONLY | O_CLOEXEC);
    if (f < 0) return 0;
    struct stat st;
    int r = 0;
    if (fstat(f, &st) == 0 && st.st_size > 0x200) {
        size_t n = (size_t)st.st_size;
        const uint8_t *p = mmap(NULL, n, PROT_READ, MAP_PRIVATE, f, 0);
        if (p != MAP_FAILED) {
            size_t head = u32(p + 0x3C);
            if (u16(p) == 0x5A4D && head < n - 0x200 && !memcmp(p + head, "PE\0\0", 4)) {
                size_t optional = head + 24, wide = u16(p + optional) == 0x20B, sum = optional + 64, count = optional + (wide ? 108 : 92), entry = count + 4 + 8 * 4;
                size_t table = u32(p + count) > 4 ? u32(p + entry) : 0, room = u32(p + entry + 4);
                if (table && room >= 8 && table > entry && table <= n && room <= n - table) {
                    size_t length = u32(p + table);
                    r = -1;
                    if (length > 8 && length <= room && u16(p + table + 6) == 2 && check(p, n, p + table + 8, p + table + length, sum, entry, table, room, name, space)) r = 1;
                }
            }
            munmap((void *)p, n);
        }
    }
    close(f);
    return r;
}
