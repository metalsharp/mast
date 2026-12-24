// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tls: a GnuTLS client and server in one process that reach each other only through callbacks, as a bridge uses it. They
// shake hands with TLS 1.3, TLS 1.2 and DTLS 1.2, look at the certificate and exchange data.
#include <gnutls/dtls.h>
#include <gnutls/gnutls.h>
#include <gnutls/x509.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int bad;
#define MUST(e) do { int r_ = (e); if (r_ < 0) { printf("  FAILED: %s: %s\n", #e, gnutls_strerror(r_)); return 1; } } while (0)

struct pipe { unsigned char data[1 << 18]; size_t start[4096], first, last; }; // datagrams, or pieces of a stream
struct end { gnutls_session_t s; struct pipe *in, *out; int datagrams; };

static ssize_t push(gnutls_transport_ptr_t p, const void *d, size_t n) {
  struct pipe *q = ((struct end *)p)->out;
  size_t at = q->start[q->last];
  if (at + n > sizeof q->data || q->last == 4095) abort();
  memcpy(q->data + at, d, n); q->start[++q->last] = at + n;
  return n;
}
static ssize_t pull(gnutls_transport_ptr_t p, void *d, size_t n) {
  struct end *e = p; struct pipe *q = e->in;
  if (q->first == q->last) { gnutls_transport_set_errno(e->s, EAGAIN); return -1; }
  size_t at = q->start[q->first], have = q->start[q->first + 1] - at;
  if (n > have) n = have;
  memcpy(d, q->data + at, n);
  if (e->datagrams || n == have) q->first++; else q->start[q->first] = at + n;
  return n;
}
static int wait_for(gnutls_transport_ptr_t p, unsigned ms) { struct end *e = p; (void)ms; return e->in->first != e->in->last; }

static int certificate(gnutls_certificate_credentials_t server, gnutls_certificate_credentials_t client) {
  gnutls_x509_privkey_t key; gnutls_x509_crt_t c; unsigned char serial = 1;
  MUST(gnutls_x509_privkey_init(&key)); MUST(gnutls_x509_crt_init(&c));
  MUST(gnutls_x509_privkey_generate(key, GNUTLS_PK_ECDSA, GNUTLS_CURVE_TO_BITS(GNUTLS_ECC_CURVE_SECP256R1), 0));
  MUST(gnutls_x509_crt_set_version(c, 3)); MUST(gnutls_x509_crt_set_serial(c, &serial, 1));
  MUST(gnutls_x509_crt_set_activation_time(c, time(NULL) - 60)); MUST(gnutls_x509_crt_set_expiration_time(c, time(NULL) + 3600));
  MUST(gnutls_x509_crt_set_dn(c, "CN=check.test", NULL)); MUST(gnutls_x509_crt_set_key(c, key)); MUST(gnutls_x509_crt_set_basic_constraints(c, 1, 0));
  MUST(gnutls_x509_crt_set_subject_alt_name(c, GNUTLS_SAN_DNSNAME, "check.test", 10, GNUTLS_FSAN_SET));
  MUST(gnutls_x509_crt_set_key_usage(c, GNUTLS_KEY_DIGITAL_SIGNATURE | GNUTLS_KEY_KEY_CERT_SIGN));
  MUST(gnutls_x509_crt_sign2(c, c, key, GNUTLS_DIG_SHA256, 0));
  MUST(gnutls_certificate_set_x509_key(server, &c, 1, key)); MUST(gnutls_certificate_set_x509_trust(client, &c, 1));
  gnutls_x509_crt_deinit(c); gnutls_x509_privkey_deinit(key);
  return 0;
}

static int handshake(const char *name, const char *priority, gnutls_protocol_t version, int datagrams, gnutls_certificate_credentials_t sc, gnutls_certificate_credentials_t cc) {
  static struct pipe a, b; memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
  struct end client = {.in = &a, .out = &b, .datagrams = datagrams}, server = {.in = &b, .out = &a, .datagrams = datagrams}, *both[2] = {&client, &server};
  int flags = GNUTLS_NONBLOCK | (datagrams ? GNUTLS_DATAGRAM : 0), done[2] = {0};
  MUST(gnutls_init(&client.s, GNUTLS_CLIENT | flags)); MUST(gnutls_init(&server.s, GNUTLS_SERVER | flags));
  MUST(gnutls_credentials_set(client.s, GNUTLS_CRD_CERTIFICATE, cc)); MUST(gnutls_credentials_set(server.s, GNUTLS_CRD_CERTIFICATE, sc));
  MUST(gnutls_server_name_set(client.s, GNUTLS_NAME_DNS, "check.test", 10));
  gnutls_session_set_verify_cert(client.s, "check.test", 0);
  for (int i = 0; i < 2; i++) {
    MUST(gnutls_priority_set_direct(both[i]->s, priority, NULL));
    gnutls_transport_set_ptr(both[i]->s, both[i]); gnutls_transport_set_push_function(both[i]->s, push);
    gnutls_transport_set_pull_function(both[i]->s, pull); gnutls_transport_set_pull_timeout_function(both[i]->s, wait_for);
    if (datagrams) gnutls_dtls_set_mtu(both[i]->s, 1400);
  }
  for (int turn = 0; turn < 200 && !(done[0] && done[1]); turn++) {
    int i = turn & 1, r = done[i] ? 0 : gnutls_handshake(both[i]->s);
    if (!r) done[i] = 1; else if (gnutls_error_is_fatal(r)) { printf("  FAILED: %s: %s\n", name, gnutls_strerror(r)); return 1; }
  }
  if (!done[0] || !done[1]) { printf("  FAILED: %s: the handshake doesn't end\n", name); return 1; }
  if (gnutls_protocol_get_version(client.s) != version) { printf("  FAILED: %s: got %s\n", name, gnutls_protocol_get_name(gnutls_protocol_get_version(client.s))); return 1; }
  static unsigned char out[100000], in[100000]; size_t size = datagrams ? 1000 : sizeof out;
  for (size_t i = 0; i < size; i++) out[i] = i * 31 >> 3;
  for (int i = 0; i < 2; i++) {
    size_t sent = 0, got = 0; ssize_t r; memset(in, 0, sizeof in);
    while (sent < size) { r = gnutls_record_send(both[i]->s, out + sent, size - sent); MUST(r); sent += r; }
    while (got < size) { r = gnutls_record_recv(both[!i]->s, in + got, sizeof in - got); if (r == GNUTLS_E_AGAIN && both[!i]->in->first != both[!i]->in->last) continue; if (r <= 0 && r != GNUTLS_E_AGAIN) { MUST(r); } if (r <= 0) break; got += r; }
    if (got != size || memcmp(in, out, size)) { printf("  FAILED: %s: %zu of %zu bytes\n", name, got, size); return 1; }
  }
  char *text = gnutls_session_get_desc(client.s); printf("  %s: %s\n", name, text); gnutls_free(text);
  gnutls_deinit(client.s); gnutls_deinit(server.s);
  return 0;
}

int main(void) {
  gnutls_certificate_credentials_t server, client;
  printf("  GnuTLS %s\n", gnutls_check_version(NULL));
  MUST(gnutls_global_init());
  MUST(gnutls_certificate_allocate_credentials(&server)); MUST(gnutls_certificate_allocate_credentials(&client));
  if (certificate(server, client)) return 1;
  bad |= handshake("TLS 1.3", "NORMAL:-VERS-ALL:+VERS-TLS1.3", GNUTLS_TLS1_3, 0, server, client);
  bad |= handshake("TLS 1.2", "NORMAL:-VERS-ALL:+VERS-TLS1.2", GNUTLS_TLS1_2, 0, server, client);
  bad |= handshake("DTLS 1.2", "NORMAL:-VERS-ALL:+VERS-DTLS1.2", GNUTLS_DTLS1_2, 1, server, client);
  bad |= handshake("TLS 1.0", "NORMAL:-VERS-ALL:+VERS-TLS1.0:%VERIFY_ALLOW_SIGN_WITH_SHA1:+SIGN-ECDSA-SHA1", GNUTLS_TLS1_0, 0, server, client);
  bad |= handshake("DTLS 1.0", "NORMAL:-VERS-ALL:+VERS-DTLS1.0:%VERIFY_ALLOW_SIGN_WITH_SHA1:+SIGN-ECDSA-SHA1", GNUTLS_DTLS1_0, 1, server, client);
  int trusted = gnutls_certificate_set_x509_system_trust(client);
  printf("  the Mac's own trusted certificates: %d\n", trusted);
  if (trusted < 10) bad = 1, printf("  FAILED: too few\n");
  return bad;
}
