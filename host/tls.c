// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// TLS 1.0 to 1.3 by GnuTLS, whose library is in the framework and loaded at the first connection. The program carries the
// bytes itself, as with Schannel: what came is given to a call, and what is to be sent waits until it is asked for.
// `host/secure.c` hands the numbers 1 to 12 of its call to here.

#include <dlfcn.h>
#include <errno.h>
#include <gnutls/gnutls.h>
#include <gnutls/x509.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <Security/Security.h>
#include "tls.h"

#define P(x) ((void *)(uintptr_t)(x))
#define N(x) ((uint64_t)(uintptr_t)(x))

#define FUNCTIONS(F) F(gnutls_global_init) F(gnutls_init) F(gnutls_deinit) F(gnutls_strerror) F(gnutls_priority_set_direct) \
    F(gnutls_certificate_allocate_credentials) F(gnutls_certificate_free_credentials) F(gnutls_credentials_set) \
    F(gnutls_transport_set_ptr) F(gnutls_transport_set_push_function) F(gnutls_transport_set_pull_function) F(gnutls_transport_set_errno) \
    F(gnutls_server_name_set) F(gnutls_handshake) F(gnutls_record_recv) F(gnutls_record_send) F(gnutls_bye) F(gnutls_error_is_fatal) \
    F(gnutls_alert_send_appropriate) F(gnutls_protocol_get_version) F(gnutls_kx_get) F(gnutls_cipher_get) F(gnutls_mac_get) \
    F(gnutls_cipher_suite_info) F(gnutls_certificate_get_peers) F(gnutls_certificate_client_get_request_status) \
    F(gnutls_alpn_set_protocols) F(gnutls_alpn_get_selected_protocol) \
    F(gnutls_x509_crt_init) F(gnutls_x509_crt_import) F(gnutls_x509_crt_deinit) F(gnutls_x509_privkey_init) F(gnutls_x509_privkey_import) \
    F(gnutls_x509_privkey_import_ecc_raw) F(gnutls_x509_privkey_deinit) F(gnutls_certificate_set_x509_key) F(gnutls_certificate_server_set_request)
#define DECLARE(f) static __typeof__(&f) p_##f;
FUNCTIONS(DECLARE)

static int there;
static void load(void) {
    Dl_info own;
    char path[4096];
    if (!dladdr((void *)load, &own)) return;
    const char *end = strrchr(own.dli_fname, '/');
    snprintf(path, sizeof path, "%.*s/Bundled/libgnutls.30.dylib", (int)(end - own.dli_fname), own.dli_fname);
    void *l = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!l) { fprintf(stderr, "mast: %s\n", dlerror()); return; }
#define FIND(f) if (!(p_##f = (__typeof__(p_##f))dlsym(l, #f))) { fprintf(stderr, "mast: GnuTLS has no " #f "\n"); return; }
    FUNCTIONS(FIND)
    there = p_gnutls_global_init() == 0;
}

typedef struct {
    gnutls_session_t tls;
    gnutls_certificate_credentials_t own;
    const uint8_t *in;       // what the peer sent and the connection hasn't read, only during a call
    size_t in_size;
    uint8_t *out;            // what the peer shall get
    size_t out_size, out_room;
    int shown, waiting;      // the peer's certificates were told of, and the handshake's result waits
    int server;
    uint64_t result;
} session;

static ssize_t take(gnutls_transport_ptr_t c, void *to, size_t size) {
    session *s = c;
    if (!s->in_size) { p_gnutls_transport_set_errno(s->tls, EAGAIN); return -1; }
    size_t n = size < s->in_size ? size : s->in_size;
    memcpy(to, s->in, n);
    s->in += n;
    s->in_size -= n;
    return (ssize_t)n;
}
static ssize_t hand(gnutls_transport_ptr_t c, const void *from, size_t size) {
    session *s = c;
    if (s->out_size + size > s->out_room) {
        size_t room = 2 * (s->out_size + size);
        uint8_t *more = realloc(s->out, room);
        if (!more) { p_gnutls_transport_set_errno(s->tls, ENOMEM); return -1; }
        s->out = more;
        s->out_room = room;
    }
    memcpy(s->out + s->out_size, from, size);
    s->out_size += size;
    return (ssize_t)size;
}
static void end(session *s) {
    if (s->tls) p_gnutls_deinit(s->tls);
    if (s->own) p_gnutls_certificate_free_credentials(s->own);
    free(s->out);
    free(s);
}
// The errors that `runtime/src/sspi.rt` knows, which are Secure Transport's numbers.
static uint64_t error(int r) {
    int e;
    switch (r) {
    case GNUTLS_E_NO_CIPHER_SUITES: case GNUTLS_E_INSUFFICIENT_SECURITY: case GNUTLS_E_FATAL_ALERT_RECEIVED: case GNUTLS_E_NO_COMMON_KEY_SHARE: e = -9801; break;
    case GNUTLS_E_UNSUPPORTED_VERSION_PACKET: e = -9836; break;
    case GNUTLS_E_DECRYPTION_FAILED: case GNUTLS_E_INVALID_SESSION: e = -9846; break;
    case GNUTLS_E_NO_APPLICATION_PROTOCOL: e = -9900; break;     // which Secure Transport has no number for
    case GNUTLS_E_INTERNAL_ERROR: case GNUTLS_E_MEMORY_ERROR: e = -9810; break;
    default: e = -9800;
    }
    return (uint32_t)e;
}
// A client's connection to the host of that name, with the versions 4, 7, 8 and 10 for TLS 1.0 to 1.3. As a server: 1, and 2
// too if it asks the client for a certificate, which the client needn't have.
static session *begin(const char *host, size_t size, uint64_t least, uint64_t most, uint64_t server) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load);
    session *s = there ? calloc(1, sizeof *s) : NULL;
    if (!s) return NULL;
    // The runtime judges the certificates itself, and sessions aren't resumed between connections.
    char how[256] = "NORMAL:-VERS-ALL";
    if (least <= 4 && most >= 4) strcat(how, ":+VERS-TLS1.0");
    if (least <= 7 && most >= 7) strcat(how, ":+VERS-TLS1.1");
    if (least <= 8 && most >= 8) strcat(how, ":+VERS-TLS1.2");
    if (most >= 10) strcat(how, ":+VERS-TLS1.3");
    // Servers of old versions sign with SHA-1.
    if (least < 8) strcat(how, ":+SIGN-RSA-SHA1:%VERIFY_ALLOW_SIGN_WITH_SHA1");
    const char *wrong;
    s->server = server & 1;
    // The program chose its certificate, so it is sent whichever authorities the server names.
    if (p_gnutls_init(&s->tls, (server & 1 ? GNUTLS_SERVER : GNUTLS_CLIENT | GNUTLS_FORCE_CLIENT_CERT) | GNUTLS_NONBLOCK | GNUTLS_NO_SIGNAL) || p_gnutls_priority_set_direct(s->tls, how, &wrong)
        || p_gnutls_certificate_allocate_credentials(&s->own) || p_gnutls_credentials_set(s->tls, GNUTLS_CRD_CERTIFICATE, s->own)) { end(s); return NULL; }
    if (server & 2) p_gnutls_certificate_server_set_request(s->tls, GNUTLS_CERT_REQUEST);
    p_gnutls_transport_set_ptr(s->tls, s);
    p_gnutls_transport_set_pull_function(s->tls, take);
    p_gnutls_transport_set_push_function(s->tls, hand);
    // An address isn't a name that a server is asked for by.
    char name[256];
    uint8_t address[16];
    if (size && size < sizeof name) {
        memcpy(name, host, size);
        name[size] = 0;
        if (inet_pton(AF_INET, name, address) != 1 && inet_pton(AF_INET6, name, address) != 1) p_gnutls_server_name_set(s->tls, GNUTLS_NAME_DNS, name, size);
    }
    return s;
}
// The connection's own certificate and those above it, each in DER with its size before it in 4 bytes, and its private key, which
// is a SecKeyRef. 0, or an error.
static uint64_t identify(session *s, const uint8_t *all, size_t size, SecKeyRef key) {
    gnutls_x509_crt_t list[16];
    unsigned count = 0;
    gnutls_x509_privkey_t own = NULL;
    int r = 0;
    for (size_t i = 0; !r && i + 4 <= size && count < 16;) {
        uint32_t n;
        memcpy(&n, all + i, 4);
        i += 4;
        if (n > size - i || (r = p_gnutls_x509_crt_init(&list[count]))) break;
        r = p_gnutls_x509_crt_import(list[count++], &(gnutls_datum_t){ (unsigned char *)all + i, n }, GNUTLS_X509_FMT_DER);
        i += n;
    }
    CFDataRef bytes = key ? SecKeyCopyExternalRepresentation(key, NULL) : NULL;
    if (!r) r = bytes ? p_gnutls_x509_privkey_init(&own) : GNUTLS_E_INVALID_REQUEST;
    if (!r) {
        uint8_t *p = (uint8_t *)CFDataGetBytePtr(bytes);
        size_t n = (size_t)CFDataGetLength(bytes);
        if (n && *p == 4) {                                     // 4, x, y and the private number
            unsigned k = (unsigned)(n - 1) / 3;
            gnutls_datum_t x = { p + 1, k }, y = { p + 1 + k, k }, d = { p + 1 + 2 * k, k };
            r = p_gnutls_x509_privkey_import_ecc_raw(own, k == 32 ? GNUTLS_ECC_CURVE_SECP256R1 : k == 48 ? GNUTLS_ECC_CURVE_SECP384R1 : GNUTLS_ECC_CURVE_SECP521R1, &x, &y, &d);
        } else r = p_gnutls_x509_privkey_import(own, &(gnutls_datum_t){ p, (unsigned)n }, GNUTLS_X509_FMT_DER);
    }
    if (!r) r = p_gnutls_certificate_set_x509_key(s->own, list, (int)count, own);
    if (own) p_gnutls_x509_privkey_deinit(own);
    if (bytes) CFRelease(bytes);
    while (count) p_gnutls_x509_crt_deinit(list[--count]);
    return r < 0 ? error(r) : 0;
}
// Goes on with the handshake: 0 when it is done, 1 when more must come from the peer, 2 when the peer's certificates
// are there to be looked at, after which the next call goes on, or the error as 32 bits. `used` gets what was read. What
// there is to be sent by then isn't sent before the runtime has judged them.
static uint64_t step(session *s, const uint8_t *in, size_t size, uint64_t *used) {
    if (s->waiting) { s->waiting = 0; *used = 0; return s->result; }
    s->in = in;
    s->in_size = size;
    int r;
    do r = p_gnutls_handshake(s->tls); while (r < 0 && r != GNUTLS_E_AGAIN && !p_gnutls_error_is_fatal(r));
    *used = size - s->in_size;
    s->in = NULL;
    s->in_size = 0;
    if (r < 0 && r != GNUTLS_E_AGAIN) p_gnutls_alert_send_appropriate(s->tls, r);
    uint64_t result = r == 0 ? 0 : r == GNUTLS_E_AGAIN ? 1 : error(r);
    unsigned count = 0;
    if (!s->shown && result < 2 && p_gnutls_certificate_get_peers(s->tls, &count) && count) {
        s->shown = s->waiting = 1;
        s->result = result;
        return 2;
    }
    return result;
}
// The text in one record. The status: 0, 1 if it had none, 2 if the peer closed, or the error. TLS 1.3's tickets and new
// keys come so too, and have no text.
static uint64_t open_record(session *s, const uint8_t *in, size_t size, uint8_t *to, size_t room, uint64_t *status) {
    s->in = in;
    s->in_size = size;
    size_t whole = 0;
    ssize_t r = 0;
    while (whole < room) {
        r = p_gnutls_record_recv(s->tls, to + whole, room - whole);
        if (r > 0) { whole += (size_t)r; continue; }
        if (r == 0 || r == GNUTLS_E_AGAIN || p_gnutls_error_is_fatal((int)r)) break;
    }
    s->in = NULL;
    s->in_size = 0;
    *status = whole ? 0 : r == GNUTLS_E_AGAIN ? 1 : r == 0 ? 2 : error((int)r);
    return whole;
}
static uint64_t version(session *s) {
    switch (p_gnutls_protocol_get_version(s->tls)) { case GNUTLS_TLS1_0: return 4; case GNUTLS_TLS1_1: return 7; case GNUTLS_TLS1_2: return 8; case GNUTLS_TLS1_3: return 10; default: return 0; }
}
// The suite's number in TLS.
static uint64_t suite(session *s) {
    gnutls_cipher_algorithm_t cipher = p_gnutls_cipher_get(s->tls), c;
    gnutls_mac_algorithm_t mac = p_gnutls_mac_get(s->tls), m;
    gnutls_kx_algorithm_t kx = p_gnutls_kx_get(s->tls), k;
    gnutls_protocol_t least;
    int new = version(s) == 10;
    unsigned char id[2];
    for (size_t i = 0; p_gnutls_cipher_suite_info(i, id, &k, &c, &m, &least); i++)
        if (c == cipher && m == mac && (new ? least == GNUTLS_TLS1_3 : least != GNUTLS_TLS1_3 && k == kx)) return (uint64_t)id[0] << 8 | id[1];
    return 0;
}

uint64_t mast_tls(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    session *s = P(a);
    switch (what) {
    case 1: return N(begin(P(a), b, c, d, e));
    case 2: end(s); return 0;
    case 3: return step(s, P(b), c, P(d));
    case 4: {
        uint64_t size = s->out_size;
        if (b && size <= c) { memcpy(P(b), s->out, size); s->out_size = 0; }
        return size;
    }
    case 5: return open_record(s, P(b), c, P(d), e, P(f));
    case 6: { ssize_t r = p_gnutls_record_send(s->tls, P(b), c); return r < 0 ? error((int)r) : (uint64_t)r == c ? 0 : error(GNUTLS_E_INTERNAL_ERROR); }
    case 7: { int r = p_gnutls_bye(s->tls, GNUTLS_SHUT_WR); return r < 0 ? error(r) : 0; }
    case 8: return b == 0 ? version(s) : b == 1 ? suite(s) : (uint64_t)(p_gnutls_certificate_client_get_request_status(s->tls) != 0);
    case 9: {
        unsigned count = 0;
        const gnutls_datum_t *list = p_gnutls_certificate_get_peers(s->tls, &count);
        if (!list || b >= count) return 0;
        if (c && list[b].size <= d) memcpy(P(c), list[b].data, list[b].size);
        return list[b].size;
    }
    // The protocols above TLS that this side speaks, each with its length before it, as the extension has them.
    case 10: {
        gnutls_datum_t names[32];
        unsigned count = 0;
        uint8_t *p = P(b);
        for (uint64_t i = 0; i < c && i + 1 + p[i] <= c && count < 32; i += 1 + p[i]) names[count++] = (gnutls_datum_t){ p + i + 1, p[i] };
        int r = p_gnutls_alpn_set_protocols(s->tls, names, count, s->server ? GNUTLS_ALPN_MANDATORY | GNUTLS_ALPN_SERVER_PRECEDENCE : 0);
        return r < 0 ? error(r) : 0;
    }
    case 11: {
        gnutls_datum_t name;
        if (p_gnutls_alpn_get_selected_protocol(s->tls, &name)) return 0;
        if (name.size <= c) memcpy(P(b), name.data, name.size);
        return name.size;
    }
    case 12: return identify(s, P(b), c, P(d));
    }
    return 0;
}
