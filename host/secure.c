// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The Mac's Security for the runtime: TLS connections whose bytes the program carries itself, as with Schannel, the
// trust in chains of certificates, keys of two parts, and AES-GCM. One call for all, by the numbers of runtime/src/secure.rt.
// Nothing here waits for a socket or the main thread. Asking for trust can take as long as the network does, so the
// runtime lets its lock go around it.

#include <CommonCrypto/CommonCrypto.h>
#include <Security/Security.h>
#include <Security/SecureTransport.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define P(x) ((void *)(uintptr_t)(x))
#define N(x) ((uint64_t)(uintptr_t)(x))

// TLS.

typedef struct {
    SSLContextRef ssl;
    const uint8_t *in;       // what the peer sent and the connection hasn't read, only during a call
    size_t in_size;
    uint8_t *out;            // what the peer shall get
    size_t out_size, out_room;
    SecTrustRef trust;
    int asked;               // whether the server wants a certificate of the client's
} session;

static OSStatus take(SSLConnectionRef c, void *to, size_t *size) {
    session *s = (session *)c;
    size_t n = *size < s->in_size ? *size : s->in_size;
    memcpy(to, s->in, n);
    s->in += n;
    s->in_size -= n;
    OSStatus r = n == *size ? noErr : errSSLWouldBlock;
    *size = n;
    return r;
}
static OSStatus hand(SSLConnectionRef c, const void *from, size_t *size) {
    session *s = (session *)c;
    if (s->out_size + *size > s->out_room) {
        size_t room = 2 * (s->out_size + *size);
        uint8_t *more = realloc(s->out, room);
        if (!more) return errSecAllocate;
        s->out = more;
        s->out_room = room;
    }
    memcpy(s->out + s->out_size, from, *size);
    s->out_size += *size;
    return noErr;
}
static void end(session *s) {
    if (s->ssl) CFRelease(s->ssl);
    if (s->trust) CFRelease(s->trust);
    free(s->out);
    free(s);
}
// A client's connection to the host of that name, with versions from SSLProtocol's numbers.
static session *begin(const char *host, size_t size, uint64_t least, uint64_t most) {
    session *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->ssl = SSLCreateContext(NULL, kSSLClientSide, kSSLStreamType);
    if (!s->ssl || SSLSetIOFuncs(s->ssl, take, hand) || SSLSetConnection(s->ssl, s)
        || SSLSetProtocolVersionMin(s->ssl, (SSLProtocol)least) || SSLSetProtocolVersionMax(s->ssl, (SSLProtocol)most)
        || SSLSetSessionOption(s->ssl, kSSLSessionOptionBreakOnServerAuth, true)
        || SSLSetSessionOption(s->ssl, kSSLSessionOptionBreakOnCertRequested, true)
        || (size && SSLSetPeerDomainName(s->ssl, host, size))) { end(s); return NULL; }
    // One record for each write, as EncryptMessage makes.
    SSLSetSessionOption(s->ssl, kSSLSessionOptionSendOneByteRecord, false);
    return s;
}
// Goes on with the handshake: 0 when it is done, 1 when more must come from the server, 2 when the server's certificates
// are there to be looked at, after which the next call goes on, or the error as 32 bits. `used` gets what was read.
static uint64_t step(session *s, const uint8_t *in, size_t size, uint64_t *used) {
    s->in = in;
    s->in_size = size;
    OSStatus r;
    do {
        r = SSLHandshake(s->ssl);
        // Without a certificate the client says that it has none, and the server decides.
        if (r == errSSLClientCertRequested) s->asked = 1;
    } while (r == errSSLClientCertRequested);
    *used = size - s->in_size;
    s->in = NULL;
    s->in_size = 0;
    if (r == errSSLServerAuthCompleted) {
        if (s->trust) CFRelease(s->trust);
        s->trust = NULL;
        SSLCopyPeerTrust(s->ssl, &s->trust);
        return 2;
    }
    return r == noErr ? 0 : r == errSSLWouldBlock ? 1 : (uint32_t)r;
}
// The text in one record. The status: 0, 1 if it had none, 2 if the peer closed, or the error.
static uint64_t open_record(session *s, const uint8_t *in, size_t size, uint8_t *to, size_t room, uint64_t *status) {
    s->in = in;
    s->in_size = size;
    size_t whole = 0;
    OSStatus r = noErr;
    while (whole < room) {
        size_t n = 0;
        r = SSLRead(s->ssl, to + whole, room - whole, &n);
        whole += n;
        if (r != noErr || n == 0) break;
    }
    s->in = NULL;
    s->in_size = 0;
    *status = whole || r == noErr ? 0 : r == errSSLWouldBlock ? 1 : r == errSSLClosedGraceful ? 2 : (uint32_t)r;
    return whole;
}

// Trust.

typedef struct { SecTrustRef trust; uint64_t error; } verdict;

// Certificates one after the other in memory: 8 bytes with the size, then the DER, up to the next multiple of 8.
static CFMutableArrayRef certificates(const uint8_t *at, uint64_t count) {
    CFMutableArrayRef list = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    for (uint64_t i = 0; i < count; i++) {
        uint64_t size;
        memcpy(&size, at, 8);
        CFDataRef d = CFDataCreate(NULL, at + 8, (CFIndex)size);
        SecCertificateRef c = SecCertificateCreateWithData(NULL, d);
        CFRelease(d);
        if (c) { CFArrayAppendValue(list, c); CFRelease(c); }
        else if (i == 0) { CFRelease(list); return NULL; }
        at += 8 + ((size + 7) & ~7ull);
    }
    return list;
}
static void complete(SecTrustRef *trust, CFMutableArrayRef list, SecPolicyRef policy);
// Judges the first of the certificates with the help of the others. `how`: 1 for a TLS server, 2 for a signer of code,
// 0 for any use; 16 if it may ask the network; 32 if only the given roots count; from bit 32 on the time in seconds since 1970, or 0 for now.
static verdict *judge(const uint8_t *at, uint64_t count, const char *host, uint64_t how, const uint8_t *roots, uint64_t root_count) {
    CFMutableArrayRef list = certificates(at, count);
    if (!list) return NULL;
    SecPolicyRef policy = NULL;
    if ((how & 15) == 1) {
        CFStringRef name = host && *host ? CFStringCreateWithCString(NULL, host, kCFStringEncodingUTF8) : NULL;
        policy = SecPolicyCreateSSL(true, name);
        if (name) CFRelease(name);
    } else if ((how & 15) == 2) policy = SecPolicyCreateWithProperties(kSecPolicyAppleCodeSigning, NULL);
    if (!policy) policy = SecPolicyCreateBasicX509();
    verdict *v = calloc(1, sizeof *v);
    OSStatus r = SecTrustCreateWithCertificates(list, policy, &v->trust);
    if (r) { CFRelease(list); CFRelease(policy); free(v); return NULL; }
    if (how & 16) complete(&v->trust, list, policy);
    CFRelease(list);
    CFRelease(policy);
    if (root_count) {
        CFMutableArrayRef anchors = certificates(roots, root_count);
        if (anchors) { SecTrustSetAnchorCertificates(v->trust, anchors); SecTrustSetAnchorCertificatesOnly(v->trust, (how & 32) != 0); CFRelease(anchors); }
    }
    SecTrustSetNetworkFetchAllowed(v->trust, (how & 16) != 0);
    if (how >> 32) {
        CFDateRef when = CFDateCreate(NULL, (double)(how >> 32) - kCFAbsoluteTimeIntervalSince1970);
        SecTrustSetVerifyDate(v->trust, when);
        CFRelease(when);
    }
    CFErrorRef why = NULL;
    if (!SecTrustEvaluateWithError(v->trust, &why)) {
        v->error = why ? (uint32_t)CFErrorGetCode(why) : (uint32_t)errSecNotTrusted;
        if (!v->error) v->error = (uint32_t)errSecNotTrusted;
    }
    if (why) CFRelease(why);
    return v;
}
static uint64_t certificate(SecTrustRef trust, uint64_t i, void *to, uint64_t room) {
    if (!trust) return 0;
    CFArrayRef chain = SecTrustCopyCertificateChain(trust);
    if (!chain) return 0;
    uint64_t size = 0;
    if ((CFIndex)i < CFArrayGetCount(chain)) {
        CFDataRef d = SecCertificateCopyData((SecCertificateRef)CFArrayGetValueAtIndex(chain, (CFIndex)i));
        size = (uint64_t)CFDataGetLength(d);
        if (to && size <= room) memcpy(to, CFDataGetBytePtr(d), size);
        CFRelease(d);
    }
    CFRelease(chain);
    return size;
}

// Revocation. The Mac asks with OCSP and has a list of its own, but many authorities have only the lists of RFC 5280
// now, whose places the certificates name. Those are fetched here by plain HTTP, as they are signed themselves.

typedef struct { uint32_t tag; const uint8_t *at, *end, *start; } der;   // `end` is also where the next one begins
static int next(const uint8_t *p, const uint8_t *end, der *d) {
    if (end - p < 2) return 0;
    d->start = p;
    d->tag = *p++;
    size_t n = *p++;
    if (n & 0x80) {
        int k = n & 0x7F;
        if (k == 0 || k > 4 || end - p < k) return 0;
        for (n = 0; k; k--) n = n << 8 | *p++;
    }
    if ((size_t)(end - p) < n) return 0;
    d->at = p;
    d->end = p + n;
    return 1;
}
static int is(der d, const char *oid, size_t n) { return d.tag == 6 && (size_t)(d.end - d.at) == n && !memcmp(d.at, oid, n); }
// The parts of a certificate that this needs: its number, and its extensions.
static int parts(const uint8_t *p, const uint8_t *end, der *number, der *extensions) {
    der d, e;
    if (!next(p, end, &d) || !next(d.at, d.end, &d) || !next(d.at, d.end, number)) return 0;
    if (number->tag == 0xA0 && !next(number->end, d.end, number)) return 0;
    extensions->tag = 0;
    for (p = number->end; next(p, d.end, &e); p = e.end) if (e.tag == 0xA3) return next(e.at, e.end, extensions);
    return 1;
}
// The value of an extension of a list of them.
static int extension(der list, const char *oid, size_t n, der *value) {
    der e, name;
    if (!list.tag) return 0;
    for (const uint8_t *p = list.at; next(p, list.end, &e); p = e.end) {
        if (!next(e.at, e.end, &name) || !is(name, oid, n)) continue;
        if (!next(name.end, e.end, value)) return 0;
        if (value->tag == 1 && !next(value->end, e.end, value)) return 0;
        return next(value->at, value->end, value);
    }
    return 0;
}
// The first http address of the list's places: DistributionPoint, its name, fullName, a URI.
static int place(der points, char *to, size_t room) {
    der point, name, full, uri;
    for (const uint8_t *p = points.at; next(p, points.end, &point); p = point.end) {
        if (!next(point.at, point.end, &name) || name.tag != 0xA0 || !next(name.at, name.end, &full) || full.tag != 0xA0) continue;
        for (const uint8_t *q = full.at; next(q, full.end, &uri); q = uri.end) {
            size_t n = (size_t)(uri.end - uri.at);
            if (uri.tag == 0x86 && n > 7 && n < room && !memcmp(uri.at, "http://", 7)) { memcpy(to, uri.at, n); to[n] = 0; return 1; }
        }
    }
    return 0;
}
static int64_t now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static int ready(int fd, short what, int64_t until) {
    struct pollfd p = { fd, what, 0 };
    int64_t left = until - now();
    int r;
    while ((r = left > 0 ? poll(&p, 1, (int)left) : 0) < 0 && errno == EINTR) left = until - now();
    return r > 0;
}
// The body that an address gives, at most 32 MB within 10 seconds, or NULL. No other address is followed.
static uint8_t *fetch(const char *address, size_t *size) {
    char host[256], ask[2048];
    const char *path = strchr(address + 7, '/'), *port = "80";
    size_t n = path ? (size_t)(path - address - 7) : strlen(address + 7);
    if (!n || n >= sizeof host) return NULL;
    memcpy(host, address + 7, n);
    host[n] = 0;
    int m = snprintf(ask, sizeof ask, "GET %s HTTP/1.0\r\nHost: %s\r\nAccept: */*\r\nConnection: close\r\n\r\n", path ? path : "/", host);
    if (m <= 0 || m >= (int)sizeof ask) return NULL;
    char *colon = strchr(host, ':');
    if (colon) { *colon = 0; port = colon + 1; }
    struct addrinfo want = { .ai_socktype = SOCK_STREAM, .ai_flags = AI_ADDRCONFIG }, *list;
    if (getaddrinfo(host, port, &want, &list)) return NULL;
    int64_t until = now() + 10000;
    int fd = -1;
    for (struct addrinfo *a = list; a && fd < 0; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        int yes = 1, bad = 0;
        socklen_t k = sizeof bad;
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes);
        fcntl(fd, F_SETFL, O_NONBLOCK);
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        if (connect(fd, a->ai_addr, a->ai_addrlen) && (errno != EINPROGRESS || !ready(fd, POLLOUT, a->ai_next ? now() + 3000 : until)
            || getsockopt(fd, SOL_SOCKET, SO_ERROR, &bad, &k) || bad)) { close(fd); fd = -1; }
    }
    freeaddrinfo(list);
    if (fd < 0) return NULL;
    uint8_t *b = NULL;
    size_t have = 0, room = 0;
    int good = ready(fd, POLLOUT, until) && write(fd, ask, (size_t)m) == m;
    while (good) {
        if (have == room) {
            uint8_t *more = room >= 32u << 20 ? NULL : realloc(b, room = room ? 2 * room : 65536);
            if (!more) { good = 0; break; }
            b = more;
        }
        ssize_t r = read(fd, b + have, room - have);
        if (r == 0) break;
        if (r > 0) have += (size_t)r;
        else if (errno != EINTR && (errno != EAGAIN || !ready(fd, POLLIN, until))) good = 0;
    }
    close(fd);
    uint8_t *body = good && have > 16 && !memcmp(b, "HTTP/1.", 7) && !memcmp(b + 8, " 200", 4) ? memmem(b, have, "\r\n\r\n", 4) : NULL;
    if (!body) { free(b); return NULL; }
    *size = have - (size_t)(body + 4 - b);
    memmove(b, body + 4, *size);
    return b;
}
static SecKeyAlgorithm message(der oid) {
    static const struct { const char *oid; size_t n; const SecKeyAlgorithm *how; } known[] = {
        { "\x2A\x86\x48\x86\xF7\x0D\x01\x01\x05", 9, &kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA1 },
        { "\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0B", 9, &kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA256 },
        { "\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0C", 9, &kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA384 },
        { "\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0D", 9, &kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA512 },
        { "\x2A\x86\x48\xCE\x3D\x04\x03\x02", 8, &kSecKeyAlgorithmECDSASignatureMessageX962SHA256 },
        { "\x2A\x86\x48\xCE\x3D\x04\x03\x03", 8, &kSecKeyAlgorithmECDSASignatureMessageX962SHA384 },
        { "\x2A\x86\x48\xCE\x3D\x04\x03\x04", 8, &kSecKeyAlgorithmECDSASignatureMessageX962SHA512 },
    };
    for (size_t i = 0; i < sizeof known / sizeof *known; i++) if (is(oid, known[i].oid, known[i].n)) return *known[i].how;
    return NULL;
}
static time_t when(der d) {
    struct tm t = { 0 };
    char s[20] = { 0 };
    size_t n = (size_t)(d.end - d.at);
    if (n < 13 || n > 15) return 0;
    memcpy(s, d.at, n);
    return strptime(s, d.tag == 0x18 ? "%Y%m%d%H%M%SZ" : "%y%m%d%H%M%SZ", &t) ? timegm(&t) : 0;
}
// What a list says of a certificate's number: 0 good, 1 revoked, 2 if the list doesn't count: another's, too old, not
// signed by `issuer`, or with a critical extension that this doesn't know.
static uint64_t listed(const uint8_t *p, size_t size, const char *address, SecKeyRef issuer, der number, int authority) {
    der whole, list, how, signature, d, revoked = { 0 }, oid, e;
    if (!next(p, p + size, &whole) || !next(whole.at, whole.end, &list) || !next(list.end, whole.end, &how) || !next(how.at, how.end, &oid)
        || !next(how.end, whole.end, &signature) || signature.tag != 3 || signature.end - signature.at < 2) return 2;
    SecKeyAlgorithm algorithm = message(oid);
    if (!algorithm) return 2;
    CFDataRef text = CFDataCreateWithBytesNoCopy(NULL, list.start, list.end - list.start, kCFAllocatorNull);
    CFDataRef sign = CFDataCreateWithBytesNoCopy(NULL, signature.at + 1, signature.end - signature.at - 1, kCFAllocatorNull);
    int good = SecKeyVerifySignature(issuer, algorithm, text, sign, NULL);
    CFRelease(text);
    CFRelease(sign);
    if (!good || !next(list.at, list.end, &d)) return 2;
    if (d.tag == 2 && !next(d.end, list.end, &d)) return 2;                                   // the version, then the algorithm
    if (!next(d.end, list.end, &d) || !next(d.end, list.end, &d)) return 2;                   // the issuer, and when it was made
    if (!next(d.end, list.end, &d) || (d.tag != 0x17 && d.tag != 0x18) || when(d) < time(NULL)) return 2;
    const uint8_t *at = d.end;
    if (next(at, list.end, &d) && d.tag == 0x30) { revoked = d; at = d.end; }
    if (next(at, list.end, &d) && d.tag == 0xA0) {
        if (!next(d.at, d.end, &d)) return 2;
        for (at = d.at; next(at, d.end, &e); at = e.end) {
            der critical;
            if (!next(e.at, e.end, &oid) || !next(oid.end, e.end, &critical) || critical.tag != 1 || !*critical.at) continue;
            // issuingDistributionPoint: the list is a part: of one place, or only for authorities or for the others.
            der whom, f;
            if (!is(oid, "\x55\x1D\x1C", 3) || !next(critical.end, e.end, &whom) || !next(whom.at, whom.end, &whom)) return 2;
            for (const uint8_t *q = whom.at; next(q, whom.end, &f); q = f.end) {
                int yes = f.at < f.end && *f.at;
                if (f.tag == 0xA0 ? !memmem(f.at, (size_t)(f.end - f.at), address, strlen(address)) : f.tag == 0x81 ? yes && authority
                    : f.tag == 0x82 ? yes && !authority : f.tag != 0x84 || yes) return 2;
            }
        }
    }
    size_t n = (size_t)(number.end - number.at);
    if (revoked.tag) for (at = revoked.at; next(at, revoked.end, &e); at = e.end)
        if (next(e.at, e.end, &d) && (size_t)(d.end - d.at) == n && !memcmp(d.at, number.at, n)) return 1;
    return 0;
}
// What was fetched, lists and certificates.
static struct { char *address; uint8_t *body; size_t size; } kept[16];
static unsigned turn;
static pthread_mutex_t lists = PTHREAD_MUTEX_INITIALIZER;
static void keep(const char *address, uint8_t *body, size_t size) {
    pthread_mutex_lock(&lists);
    unsigned i = turn++ % 16;
    free(kept[i].address);
    free(kept[i].body);
    kept[i].address = strdup(address);
    kept[i].body = body;
    kept[i].size = size;
    pthread_mutex_unlock(&lists);
}
// Whether a certificate was revoked by its issuer: 0 no, 1 yes, 2 that can't be found out.
static uint64_t revoked(SecCertificateRef c, SecCertificateRef by) {
    char address[1024];
    der number, extensions, points;
    CFDataRef d = SecCertificateCopyData(c);
    const uint8_t *p = CFDataGetBytePtr(d);
    uint64_t r = 2;
    SecKeyRef issuer = SecCertificateCopyKey(by);
    if (issuer && parts(p, p + CFDataGetLength(d), &number, &extensions) && extension(extensions, "\x55\x1D\x1F", 3, &points) && place(points, address, sizeof address)) {
        // basicConstraints says whether the certificate is an authority's.
        der basic, flag;
        int authority = extension(extensions, "\x55\x1D\x13", 3, &basic) && next(basic.at, basic.end, &flag) && flag.tag == 1 && *flag.at;
        pthread_mutex_lock(&lists);
        for (int i = 0; i < 16 && r == 2; i++) if (kept[i].address && !strcmp(kept[i].address, address)) r = listed(kept[i].body, kept[i].size, address, issuer, number, authority);
        pthread_mutex_unlock(&lists);
        size_t size;
        uint8_t *body = r == 2 ? fetch(address, &size) : NULL;
        if (body) {
            r = listed(body, size, address, issuer, number, authority);
            keep(address, body, size);
        }
    }
    if (issuer) CFRelease(issuer);
    CFRelease(d);
    return r;
}
// The certificate of the one that issued another, from the place that authorityInfoAccess names, or NULL.
static SecCertificateRef issuer_of(SecCertificateRef c) {
    char address[1024];
    der number, extensions, places, one, name, uri;
    CFDataRef d = SecCertificateCopyData(c), found = NULL;
    const uint8_t *p = CFDataGetBytePtr(d);
    *address = 0;
    if (parts(p, p + CFDataGetLength(d), &number, &extensions) && extension(extensions, "\x2B\x06\x01\x05\x05\x07\x01\x01", 8, &places))
        for (p = places.at; !*address && next(p, places.end, &one); p = one.end) {
            if (!next(one.at, one.end, &name) || !is(name, "\x2B\x06\x01\x05\x05\x07\x30\x02", 8) || !next(name.end, one.end, &uri)) continue;
            size_t n = (size_t)(uri.end - uri.at);
            if (uri.tag == 0x86 && n > 7 && n < sizeof address && !memcmp(uri.at, "http://", 7)) { memcpy(address, uri.at, n); address[n] = 0; }
        }
    CFRelease(d);
    if (!*address) return NULL;
    pthread_mutex_lock(&lists);
    for (int i = 0; i < 16 && !found; i++) if (kept[i].address && !strcmp(kept[i].address, address)) found = CFDataCreate(NULL, kept[i].body, (CFIndex)kept[i].size);
    pthread_mutex_unlock(&lists);
    if (!found) {
        size_t size;
        uint8_t *body = fetch(address, &size);
        if (!body) return NULL;
        found = CFDataCreate(NULL, body, (CFIndex)size);
        keep(address, body, size);
    }
    SecCertificateRef r = SecCertificateCreateWithData(NULL, found);
    CFRelease(found);
    return r;
}
// Fetches the issuers that a chain lacks at its end, which the Mac doesn't, and gives it a new trust with them. What they
// are worth is judged as if they had come along.
static void complete(SecTrustRef *trust, CFMutableArrayRef list, SecPolicyRef policy) {
    for (int i = 0; i < 4; i++) {
        CFErrorRef why = NULL;
        bool good = SecTrustEvaluateWithError(*trust, &why);
        if (why) CFRelease(why);
        CFArrayRef chain = good ? NULL : SecTrustCopyCertificateChain(*trust);
        if (!chain) return;
        SecCertificateRef last = (SecCertificateRef)CFArrayGetValueAtIndex(chain, CFArrayGetCount(chain) - 1), above = NULL;
        CFDataRef by = SecCertificateCopyNormalizedIssuerSequence(last), of = SecCertificateCopyNormalizedSubjectSequence(last);
        if (by && of && !CFEqual(by, of)) above = issuer_of(last);
        if (by) CFRelease(by);
        if (of) CFRelease(of);
        CFRelease(chain);
        if (!above) return;
        CFArrayAppendValue(list, above);
        CFRelease(above);
        SecTrustRef t = NULL;
        if (SecTrustCreateWithCertificates(list, policy, &t)) return;
        CFRelease(*trust);
        *trust = t;
    }
}
// Asks for the certificate `i` of a chain: the authority's list first, then the Mac. 3 if no one is above it.
static uint64_t asked(SecTrustRef trust, uint64_t i) {
    CFArrayRef chain = trust ? SecTrustCopyCertificateChain(trust) : NULL;
    if (!chain) return 2;
    uint64_t r = 3;
    if ((CFIndex)i + 1 < CFArrayGetCount(chain)) {
        SecCertificateRef c = (SecCertificateRef)CFArrayGetValueAtIndex(chain, (CFIndex)i), by = (SecCertificateRef)CFArrayGetValueAtIndex(chain, (CFIndex)i + 1);
        r = revoked(c, by);
        if (r == 2) {
            const void *two[2] = { c, by };
            CFArrayRef pair = CFArrayCreate(NULL, two, 2, &kCFTypeArrayCallBacks), top = CFArrayCreate(NULL, two + 1, 1, &kCFTypeArrayCallBacks);
            SecPolicyRef policy = SecPolicyCreateRevocation(kSecRevocationUseAnyAvailableMethod | kSecRevocationRequirePositiveResponse);
            SecTrustRef t = NULL;
            CFErrorRef why = NULL;
            if (!SecTrustCreateWithCertificates(pair, policy, &t)) {
                SecTrustSetAnchorCertificates(t, top);
                if (SecTrustEvaluateWithError(t, &why)) r = 0;
                else if (why && CFErrorGetCode(why) == errSecCertificateRevoked) r = 1;
            }
            if (why) CFRelease(why);
            if (t) CFRelease(t);
            CFRelease(policy);
            CFRelease(pair);
            CFRelease(top);
        }
    }
    CFRelease(chain);
    return r;
}

// Keys. Their bytes: for RSA the PKCS #1 key, for a curve X9.63's point and, for a private key, its number after it.

static CFDictionaryRef key_facts(uint64_t kind, uint64_t bits) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    int32_t b = (int32_t)bits;
    CFNumberRef n = CFNumberCreate(NULL, kCFNumberSInt32Type, &b);
    CFDictionarySetValue(d, kSecAttrKeyType, kind & 2 ? kSecAttrKeyTypeECSECPrimeRandom : kSecAttrKeyTypeRSA);
    CFDictionarySetValue(d, kSecAttrKeyClass, kind & 1 ? kSecAttrKeyClassPrivate : kSecAttrKeyClassPublic);
    CFDictionarySetValue(d, kSecAttrKeySizeInBits, n);
    CFRelease(n);
    return d;
}
// How a digest is signed: the hash (0 none, 2 SHA-1, 3 SHA-256, 4 SHA-384, 5 SHA-512), and 16 for PSS, 32 for a curve
// with the two numbers side by side, 48 for a curve in DER.
static SecKeyAlgorithm signing(uint64_t how) {
    switch (how) {
    case 0: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15Raw;
    case 2: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA1;
    case 3: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA256;
    case 4: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA384;
    case 5: return kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA512;
    case 16 + 2: return kSecKeyAlgorithmRSASignatureDigestPSSSHA1;
    case 16 + 3: return kSecKeyAlgorithmRSASignatureDigestPSSSHA256;
    case 16 + 4: return kSecKeyAlgorithmRSASignatureDigestPSSSHA384;
    case 16 + 5: return kSecKeyAlgorithmRSASignatureDigestPSSSHA512;
    case 32: return kSecKeyAlgorithmECDSASignatureDigestRFC4754;
    case 48: return kSecKeyAlgorithmECDSASignatureDigestX962;
    }
    return NULL;
}
// How RSA encrypts: 0 as it is, 1 PKCS #1, or 16 and a hash for OAEP.
static SecKeyAlgorithm encrypting(uint64_t how) {
    switch (how) {
    case 0: return kSecKeyAlgorithmRSAEncryptionRaw;
    case 1: return kSecKeyAlgorithmRSAEncryptionPKCS1;
    case 16 + 2: return kSecKeyAlgorithmRSAEncryptionOAEPSHA1;
    case 16 + 3: return kSecKeyAlgorithmRSAEncryptionOAEPSHA256;
    case 16 + 4: return kSecKeyAlgorithmRSAEncryptionOAEPSHA384;
    case 16 + 5: return kSecKeyAlgorithmRSAEncryptionOAEPSHA512;
    }
    return NULL;
}
// Gives the bytes of `d` and lets go of it: its size, and the bytes if they fit.
static uint64_t give(CFDataRef d, void *to, uint64_t room) {
    if (!d) return 0;
    uint64_t size = (uint64_t)CFDataGetLength(d);
    if (to && size <= room) memcpy(to, CFDataGetBytePtr(d), size);
    CFRelease(d);
    return size;
}
static CFDataRef bytes(uint64_t at, uint64_t size) { return CFDataCreateWithBytesNoCopy(NULL, P(at), (CFIndex)size, kCFAllocatorNull); }

// AES-GCM, from NIST SP 800-38D: the counter's stream by CommonCrypto's AES, and the hash of the field of 2^128 here.

typedef struct { uint64_t high, low; } block;
static block load(const uint8_t *p, size_t n) {
    uint8_t b[16] = { 0 };
    memcpy(b, p, n < 16 ? n : 16);
    block r = { 0, 0 };
    for (int i = 0; i < 8; i++) { r.high = r.high << 8 | b[i]; r.low = r.low << 8 | b[8 + i]; }
    return r;
}
// The product with each of the 16 values of four bits, Shoup's tables.
static void prepare(block h, block t[16]) {
    t[0].high = t[0].low = 0;
    t[8] = h;
    for (int i = 4; i; i >>= 1) {
        block v = t[2 * i];
        uint64_t carry = v.low & 1;
        v.low = v.high << 63 | v.low >> 1;
        v.high = v.high >> 1 ^ (carry ? 0xE100000000000000ull : 0);
        t[i] = v;
    }
    for (int i = 2; i < 16; i <<= 1) for (int j = 1; j < i; j++) { t[i + j].high = t[i].high ^ t[j].high; t[i + j].low = t[i].low ^ t[j].low; }
}
static block times(block x, const block t[16]) {
    static const uint16_t last[16] = { 0, 0x1C20, 0x3840, 0x2460, 0x7080, 0x6CA0, 0x48C0, 0x54E0, 0xE100, 0xFD20, 0xD940, 0xC560, 0x9180, 0x8DA0, 0xA9C0, 0xB5E0 };
    block z = { 0, 0 };
    for (int i = 0; i < 32; i++) {
        uint64_t nibble = (i < 16 ? x.low >> 4 * i : x.high >> 4 * (i - 16)) & 15;
        if (i) {
            uint64_t rest = z.low & 15;
            z.low = z.high << 60 | z.low >> 4;
            z.high = z.high >> 4 ^ (uint64_t)last[rest] << 48;
        }
        z.high ^= t[nibble].high;
        z.low ^= t[nibble].low;
    }
    return z;
}
static block absorb(block y, const uint8_t *p, size_t n, const block t[16]) {
    for (size_t i = 0; i < n; i += 16) { block b = load(p + i, n - i); y.high ^= b.high; y.low ^= b.low; y = times(y, t); }
    return y;
}
static void put(block b, uint8_t *p) { for (int i = 7; i >= 0; i--) { p[i] = (uint8_t)b.high; p[8 + i] = (uint8_t)b.low; b.high >>= 8; b.low >>= 8; } }

typedef struct { uint64_t key, key_size, nonce, nonce_size, extra, extra_size, from, size, to, tag, tag_size, open; } gcm_call;
// Encrypts and writes the tag, or if `open` checks the tag first and then decrypts: 0, 1 for a wrong tag, 2 for a wrong size.
static uint64_t gcm(const gcm_call *c) {
    CCCryptorRef aes;
    if (c->nonce_size == 0 || CCCryptorCreate(kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, P(c->key), c->key_size, NULL, &aes)) return 2;
    uint8_t zero[16] = { 0 }, first[16] = { 0 }, mask[16], tag[16];
    size_t moved;
    CCCryptorUpdate(aes, zero, 16, tag, 16, &moved);
    block t[16];
    prepare(load(tag, 16), t);
    const uint8_t *nonce = P(c->nonce);
    if (c->nonce_size == 12) { memcpy(first, nonce, 12); first[15] = 1; }
    else {
        block y = absorb((block){ 0, 0 }, nonce, c->nonce_size, t);
        y.low ^= 8 * c->nonce_size;
        put(times(y, t), first);
    }
    CCCryptorUpdate(aes, first, 16, mask, 16, &moved);
    const uint8_t *from = P(c->from);
    uint8_t *to = P(c->to);
    block y = absorb((block){ 0, 0 }, P(c->extra), c->extra_size, t);
    uint32_t counter = (uint32_t)first[12] << 24 | first[13] << 16 | first[14] << 8 | first[15];
    if (c->open) y = absorb(y, from, c->size, t);
    uint64_t wrong = 0;
    if (c->open) {
        block z = { y.high ^ 8 * c->extra_size, y.low ^ 8 * c->size };
        put(times(z, t), tag);
        const uint8_t *given = P(c->tag);
        uint8_t differs = 0;
        for (uint64_t i = 0; i < c->tag_size && i < 16; i++) differs |= given[i] ^ tag[i] ^ mask[i];
        wrong = differs != 0;
    }
    for (uint64_t at = 0; at < c->size && !wrong;) {
        uint8_t counters[1024], stream[1024];
        size_t n = c->size - at < sizeof stream ? c->size - at : sizeof stream, whole = (n + 15) & ~(size_t)15;
        for (size_t i = 0; i < whole; i += 16) {
            counter++;
            memcpy(counters + i, first, 12);
            counters[i + 12] = (uint8_t)(counter >> 24); counters[i + 13] = (uint8_t)(counter >> 16);
            counters[i + 14] = (uint8_t)(counter >> 8); counters[i + 15] = (uint8_t)counter;
        }
        CCCryptorUpdate(aes, counters, whole, stream, sizeof stream, &moved);
        for (size_t i = 0; i < n; i++) to[at + i] = from[at + i] ^ stream[i];
        at += n;
    }
    CCCryptorRelease(aes);
    if (!c->open) {
        y = absorb(y, to, c->size, t);
        block z = { y.high ^ 8 * c->extra_size, y.low ^ 8 * c->size };
        put(times(z, t), tag);
        for (uint64_t i = 0; i < c->tag_size && i < 16; i++) ((uint8_t *)P(c->tag))[i] = tag[i] ^ mask[i];
    }
    return wrong;
}

typedef struct { uint64_t password, password_size, salt, salt_size, hash, rounds, to, size; } derive_call;

uint64_t mast_secure(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    session *s = P(a);
    verdict *v = P(a);
    SecKeyRef key = P(a);
    switch (what) {
    case 1: return N(begin(P(a), b, c, d));
    case 2: end(s); return 0;
    case 3: return step(s, P(b), c, P(d));
    case 4: {
        uint64_t size = s->out_size;
        if (b && size <= c) { memcpy(P(b), s->out, size); s->out_size = 0; }
        return size;
    }
    case 5: return open_record(s, P(b), c, P(d), e, P(f));
    case 6: { size_t done = 0; OSStatus r = SSLWrite(s->ssl, P(b), c, &done); return r ? (uint32_t)r : done == c ? 0 : (uint32_t)errSSLInternal; }
    case 7: return (uint32_t)SSLClose(s->ssl);
    case 8: {
        SSLProtocol p = kSSLProtocolUnknown;
        SSLCipherSuite suite = 0;
        if (b == 0) { SSLGetNegotiatedProtocolVersion(s->ssl, &p); return (uint64_t)p; }
        if (b == 1) { SSLGetNegotiatedCipher(s->ssl, &suite); return suite; }
        return (uint64_t)s->asked;
    }
    case 9: return certificate(s->trust, b, P(c), d);
    // The protocols above TLS that the client speaks, each with its length before it, as the extension has them.
    case 10: {
        CFMutableArrayRef names = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        const uint8_t *p = P(b);
        for (uint64_t i = 0; i < c && i + 1 + p[i] <= c; i += 1 + p[i]) {
            CFStringRef n = CFStringCreateWithBytes(NULL, p + i + 1, p[i], kCFStringEncodingASCII, false);
            if (n) { CFArrayAppendValue(names, n); CFRelease(n); }
        }
        OSStatus r = SSLSetALPNProtocols(s->ssl, names);
        CFRelease(names);
        return (uint32_t)r;
    }
    case 11: {
        CFArrayRef names = NULL;
        char text[256];
        uint64_t size = 0;
        if (SSLCopyALPNProtocols(s->ssl, &names) || !names) return 0;
        if (CFArrayGetCount(names) && CFStringGetCString(CFArrayGetValueAtIndex(names, 0), text, sizeof text, kCFStringEncodingASCII)) {
            size = strlen(text);
            if (size <= c) memcpy(P(b), text, size);
        }
        CFRelease(names);
        return size;
    }
    case 20: return N(judge(P(a), b, P(c), d, P(e), f));
    case 21: return v->error;
    case 22: return certificate(v->trust, b, P(c), d);
    case 23: CFRelease(v->trust); free(v); return 0;
    case 24: return asked(v->trust, b);
    // A key from its bytes: 0 RSA, 2 a curve, and 1 for a private one; and the number of its bits.
    case 30: {
        CFDictionaryRef facts = key_facts(a, d);
        CFDataRef data = CFDataCreate(NULL, P(b), (CFIndex)c);
        SecKeyRef k = SecKeyCreateWithData(data, facts, NULL);
        CFRelease(data);
        CFRelease(facts);
        return N(k);
    }
    case 31: {
        CFDictionaryRef facts = key_facts(a | 1, b);
        SecKeyRef k = SecKeyCreateRandomKey(facts, NULL);
        CFRelease(facts);
        return N(k);
    }
    case 32: return N(SecKeyCopyPublicKey(key));
    case 33: return give(SecKeyCopyExternalRepresentation(key, NULL), P(b), c);
    case 34: {
        SecKeyAlgorithm how = signing(b);
        if (!how) return 0;
        CFDataRef digest = bytes(c, d);
        uint64_t n = give(SecKeyCreateSignature(key, how, digest, NULL), P(e), f);
        CFRelease(digest);
        return n;
    }
    case 35: {
        SecKeyAlgorithm how = signing(b);
        if (!how) return 0;
        CFDataRef digest = bytes(c, d), signature = bytes(e, f);
        uint64_t good = SecKeyVerifySignature(key, how, digest, signature, NULL);
        CFRelease(digest);
        CFRelease(signature);
        return good;
    }
    case 36: case 37: {
        SecKeyAlgorithm how = encrypting(b);
        if (!how) return 0;
        CFDataRef from = bytes(c, d);
        uint64_t n = give(what == 36 ? SecKeyCreateEncryptedData(key, how, from, NULL) : SecKeyCreateDecryptedData(key, how, from, NULL), P(e), f);
        CFRelease(from);
        return n;
    }
    case 38: {
        CFDictionaryRef none = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        uint64_t n = give(SecKeyCopyKeyExchangeResult(key, kSecKeyAlgorithmECDHKeyExchangeStandard, P(b), none, NULL), P(c), d);
        CFRelease(none);
        return n;
    }
    case 39: CFRelease(key); return 0;
    // The public key of a certificate's DER.
    case 40: {
        CFDataRef data = bytes(a, b);
        SecCertificateRef held = SecCertificateCreateWithData(NULL, data);
        CFRelease(data);
        if (!held) return 0;
        SecKeyRef k = SecCertificateCopyKey(held);
        CFRelease(held);
        return N(k);
    }
    // A file with a secret is for its owner alone: whether it is now.
    case 60: return fchmod((int)a, 0600) == 0;
    case 50: return gcm(P(a));
    case 51: {
        const derive_call *k = P(a);
        static const CCPseudoRandomAlgorithm hashes[] = { 0, 0, kCCPRFHmacAlgSHA1, kCCPRFHmacAlgSHA256, kCCPRFHmacAlgSHA384, kCCPRFHmacAlgSHA512 };
        if (k->hash < 2 || k->hash > 5 || k->rounds == 0 || k->rounds > 0xFFFFFFFF) return 1;
        return (uint32_t)CCKeyDerivationPBKDF(kCCPBKDF2, P(k->password), k->password_size, P(k->salt), k->salt_size, hashes[k->hash], (unsigned)k->rounds, P(k->to), k->size);
    }
    }
    return 0;
}
