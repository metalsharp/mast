// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Connections of the Mac's Network framework, the check of certificates by the Security framework, and the pool of
// connections that wait for their next request.
#import <Foundation/Foundation.h>
#import <Network/Network.h>
#import <Security/Security.h>
#include <arpa/inet.h>
#include <list>
#include <netinet/in.h>
// Objective-C has a BOOL of its own.
#define BOOL WindowsBOOL
#include "net.hpp"
#undef BOOL
#include "../../host/microsoft-roots.h"

namespace net {

thread_local DWORD extended_error;
// Winsock's number for one of the Mac's.
int winsock_error(int e) {
    switch (e) {
        case EPERM: case EACCES: return 10013;
        case EINVAL: return 10022;
        case EADDRINUSE: return 10048;
        case EADDRNOTAVAIL: return 10049;
        case ENETDOWN: return 10050;
        case ENETUNREACH: return 10051;
        case ECONNABORTED: case ECANCELED: return 10053;
        case ECONNRESET: case EPIPE: return 10054;
        case ENOTCONN: return 10057;
        case ETIMEDOUT: return 10060;
        case ECONNREFUSED: return 10061;
        case EHOSTDOWN: return 10064;
        case EHOSTUNREACH: return 10065;
        default: return e ? 10000 + e : 0;
    }
}

static std::string text(CFStringRef s) { return s ? std::string([(__bridge NSString *)s UTF8String] ?: "") : ""; }

// The fields that matter of a name in a certificate, a line for each as WinINet gives them.
static std::string name_of(SecCertificateRef c, CFStringRef which) {
    std::string out;
    NSDictionary *all = CFBridgingRelease(SecCertificateCopyValues(c, (__bridge CFArrayRef) @[ (__bridge id)which ], nullptr));
    NSArray *parts = all[(__bridge id)which][(__bridge id)kSecPropertyKeyValue];
    if (![parts isKindOfClass:NSArray.class]) return out;
    for (NSDictionary *p in parts) {
        id v = p[(__bridge id)kSecPropertyKeyValue];
        if ([v isKindOfClass:NSString.class]) out += (out.empty() ? "" : "\r\n") + std::string([v UTF8String]);
    }
    return out;
}
static bool has_names(SecCertificateRef c) {
    NSDictionary *all = CFBridgingRelease(SecCertificateCopyValues(c, (__bridge CFArrayRef) @[ (__bridge id)kSecOIDSubjectAltName ], nullptr));
    return all.count != 0;
}

// Microsoft Root Certificate Authority 2010 and 2011. The older ones are signed with SHA-1 and MD5, and no server needs them.
static NSArray *microsofts() {
    static NSArray *all = [] {
        NSMutableArray *a = [NSMutableArray array];
        for (int i : { 1, 2 }) {
            id c = CFBridgingRelease(SecCertificateCreateWithData(nullptr, (__bridge CFDataRef)[NSData dataWithBytes:microsoft_roots[i].at length:static_cast<NSUInteger>(microsoft_roots[i].size)]));
            if (c) [a addObject:c];
        }
        return a;
    }();
    return all;
}

DWORD check_trust(void *given, const std::string &host, bool revocation, Certificate &out) {
    auto trust = static_cast<SecTrustRef>(given);
    NSMutableArray *policies = [NSMutableArray array];
    [policies addObject:CFBridgingRelease(SecPolicyCreateSSL(true, (__bridge CFStringRef) @(host.c_str())))];
    if (revocation) [policies addObject:CFBridgingRelease(SecPolicyCreateRevocation(kSecRevocationUseAnyAvailableMethod | kSecRevocationRequirePositiveResponse))];
    SecTrustSetPolicies(trust, (__bridge CFArrayRef)policies);
    CFErrorRef error = nullptr;
    bool good = SecTrustEvaluateWithError(trust, &error);
    // Microsoft's update servers end at a root of its own, which every Windows has and the Mac doesn't. All else is judged as before.
    if (!good) {
        if (error) { CFRelease(error); error = nullptr; }
        SecTrustSetAnchorCertificates(trust, (__bridge CFArrayRef)microsofts());
        SecTrustSetAnchorCertificatesOnly(trust, false);
        good = SecTrustEvaluateWithError(trust, &error);
    }
    long code = error ? CFErrorGetCode(error) : 0;
    if (error) CFRelease(error);
    NSArray *chain = CFBridgingRelease(SecTrustCopyCertificateChain(trust));
    std::string common;
    bool named = true;
    if (chain.count) {
        auto leaf = (__bridge SecCertificateRef)chain[0];
        NSData *der = CFBridgingRelease(SecCertificateCopyData(leaf));
        out.der.assign(static_cast<const char *>(der.bytes), der.length);
        out.subject = name_of(leaf, kSecOIDX509V1SubjectName);
        out.issuer = name_of(leaf, kSecOIDX509V1IssuerName);
        NSDate *from = CFBridgingRelease(SecCertificateCopyNotValidBeforeDate(leaf)), *until = CFBridgingRelease(SecCertificateCopyNotValidAfterDate(leaf));
        out.from = static_cast<int64_t>(from.timeIntervalSince1970);
        out.until = static_cast<int64_t>(until.timeIntervalSince1970);
        CFStringRef c = nullptr;
        if (SecCertificateCopyCommonName(leaf, &c) == errSecSuccess && c) { common = text(c); CFRelease(c); }
        named = has_names(leaf);
    }
    if (good) return 0;
    // All that is wrong, not only the worst of it, as a program may ignore one thing and not another.
    DWORD wrong = 0;
    NSDictionary *result = CFBridgingRelease(SecTrustCopyResult(trust));
    NSArray *details = result[@"TrustResultDetails"];
    if ([details isKindOfClass:NSArray.class]) for (NSDictionary *d in details) for (NSString *k in d) {
        if ([k isEqual:@"SSLHostname"]) wrong |= WRONG_NAME;
        else if ([k isEqual:@"TemporalValidity"] || [k isEqual:@"ValidLeaf"] || [k isEqual:@"ValidIntermediates"] || [k isEqual:@"ValidRoot"]) wrong |= WRONG_DATE;
        else if ([k isEqual:@"ExtendedKeyUsage"]) wrong |= WRONG_USAGE;
        else if ([k isEqual:@"AnchorTrusted"]) wrong |= WRONG_CA;
        else if ([k isEqual:@"Revocation"]) wrong |= WRONG_REVOKED;
        else if ([k isEqual:@"RevocationResponseRequired"]) wrong |= WRONG_REVOCATION;
    }
    switch (code) {
        case errSecHostNameMismatch: wrong |= WRONG_NAME; break;
        case errSecCertificateExpired: case errSecCertificateNotValidYet: wrong |= WRONG_DATE; break;
        case errSecCertificateRevoked: wrong |= WRONG_REVOKED; break;
        case errSecIncompleteCertRevocationCheck: wrong |= WRONG_REVOCATION; break;
        case errSecNotTrusted: case errSecCreateChainFailed: if (!wrong) wrong |= WRONG_CA; break;
        default: break;
    }
    // A certificate without alternative names is for its common name on Windows. It is for no host on the Mac.
    if (wrong & WRONG_NAME && wrong & WRONG_CA && !named && matches(lower(common), lower(host))) wrong &= ~WRONG_NAME;
    // What only Apple asks of a certificate, such as how long it may last, counts as an authority that isn't known.
    return wrong ? wrong : static_cast<DWORD>(WRONG_CA);
}
ClientCertificate client_certificate(const std::vector<std::string> &chain, void *key) {
    ClientCertificate out;
    out.no_key = true;
    NSMutableArray *all = [NSMutableArray array];
    for (auto &der : chain) {
        id c = CFBridgingRelease(SecCertificateCreateWithData(nullptr, (__bridge CFDataRef)[NSData dataWithBytes:der.data() length:der.size()]));
        if (!c) break;
        [all addObject:c];
    }
    if (!all.count || !key) return out;
    id identity = CFBridgingRelease(SecIdentityCreate(nullptr, (__bridge SecCertificateRef)all[0], static_cast<SecKeyRef>(key)));
    if (!identity) return out;
    [all removeObjectAtIndex:0];
    auto s = sec_identity_create_with_certificates((__bridge SecIdentityRef)identity, (__bridge CFArrayRef)all);
    if (!s) return out;
    out.identity = std::shared_ptr<void>(const_cast<void *>(CFBridgingRetain(s)), [](void *p) { CFRelease(p); });
    out.key = std::to_string(chain[0].size()) + "-" + std::to_string(std::hash<std::string>()(chain[0]));
    out.no_key = false;
    return out;
}
DWORD not_ignored(DWORD wrong, DWORD ignore) {
    if (ignore & IGNORE_CA) wrong &= ~static_cast<DWORD>(WRONG_CA);
    if (ignore & IGNORE_NAME) wrong &= ~static_cast<DWORD>(WRONG_NAME);
    if (ignore & IGNORE_DATE) wrong &= ~static_cast<DWORD>(WRONG_DATE);
    if (ignore & IGNORE_USAGE) wrong &= ~static_cast<DWORD>(WRONG_USAGE);
    if (ignore & IGNORE_REVOCATION) wrong &= ~static_cast<DWORD>(WRONG_REVOCATION | WRONG_REVOKED);
    return wrong;
}

std::string Target::key() const {
    auto n = [](auto v) { return "|" + std::to_string(v); };
    return (secure ? "s" : "p") + lower(host) + n(port) + n(hop.kind) + hop.host + n(hop.port) + n(tunnel) + n(ignore) + n(protocols) + n(revocation) + "|" + owner + "|" + proxy_owner + "|" + client.key + (client.none ? "-" : "") + (http2 ? "|2" : "");
}

namespace {

dispatch_queue_t queue() { static dispatch_queue_t q = dispatch_queue_create("mast.net", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_CONCURRENT, QOS_CLASS_USER_INITIATED, 0)); return q; }

// What the Network framework's blocks share with a Wire, and outlives it.
struct Line {
    std::mutex lock;
    std::condition_variable changed;
    nw_connection_t connection = nil;
    bool ready = false, failed = false, stopped = false, receiving = false, ended = false, put_done = false;
    DWORD error = 0;
    int system = 0;
    size_t posted = 0;
    std::string came;
    Security security;
    Response refusal;
    std::string refusal_text;
};
constexpr size_t PIECE = 65536;

DWORD number_of(nw_error_t e, Line &l) {
    if (!e) return ABORTED;
    int code = nw_error_get_error_code(e);
    switch (nw_error_get_error_domain(e)) {
        case nw_error_domain_dns: l.system = 11001; return NOT_RESOLVED;        // WSAHOST_NOT_FOUND
        case nw_error_domain_tls:
            // The server's alerts 42 to 46 and 116 are about our certificate.
            if (l.security.client_cert_asked && (code == errSSLPeerBadCert || code == errSSLPeerHandshakeFail || code == errSSLPeerCertUnknown || code == errSSLPeerAccessDenied || code == errSSLClosedAbort || code == -9882 || code == errSSLPeerUnsupportedCert)) return CLIENT_CERT_NEEDED;
            return CHANNEL_ERROR;
        case nw_error_domain_posix:
            l.system = winsock_error(code);
            return code == ETIMEDOUT ? TIMEOUT : code == ECONNRESET ? RESET : ABORTED;
        default: return ABORTED;
    }
}

// The proxy's part of a connection through it: CONNECT and its answer, below TLS.
nw_protocol_options_t connect_through(std::shared_ptr<Line> line, const Target &t) {
    auto name = t.host.find(':') != std::string::npos ? "[" + t.host + "]" : t.host;
    auto to = name + ":" + std::to_string(t.port);
    std::string first = "CONNECT " + to + " HTTP/1.1\r\nHost: " + to + "\r\n" + (t.agent.empty() ? "" : "User-Agent: " + t.agent + "\r\n") + "Proxy-Connection: Keep-Alive\r\n";
    auto login = t.login;
    auto service = "HTTP/" + t.hop.host;
    auto ask = [=] { return first + (!login || login->header.empty() ? "" : "Proxy-Authorization: " + login->header + "\r\n") + "\r\n"; };
    auto definition = nw_framer_create_definition("mast-connect", NW_FRAMER_CREATE_FLAGS_DEFAULT, ^nw_framer_start_result_t(nw_framer_t f) {
        auto done = std::make_shared<bool>(false);
        auto skip = std::make_shared<size_t>(0);                // of the body of an answer that asks for a login
        nw_framer_set_input_handler(f, ^size_t(nw_framer_t framer) {
            while (!*done) {
                __block bool more = false;
                __block char c = 0;
                bool parsed = nw_framer_parse_input(framer, 1, 1, nullptr, ^size_t(uint8_t *at, size_t n, bool) {
                    if (!at || !n) return 0;
                    c = static_cast<char>(*at);
                    more = true;
                    return 1;
                });
                if (!parsed || !more) return 1;
                auto &head = line->refusal_text;
                if (*skip) { if (--*skip) continue; }
                else {
                    head += c;
                    if (head.size() > PIECE) { nw_framer_mark_failed_with_error(framer, EPROTO); return 0; }
                    if (!head.ends_with("\r\n\r\n")) continue;
                    Response r;
                    size_t e = head.find("\r\n"), s = head.find(' ');
                    if (s < e) { r.version = head.substr(0, s); r.status = atoi(head.c_str() + s + 1); size_t w = head.find(' ', s + 1); if (w < e) r.reason = head.substr(w + 1, e - w - 1); }
                    parse(head.substr(e), r.headers);
                    if (r.status / 100 == 1) { head.clear(); continue; }
                    auto *size = find(r.headers, "Content-Length");
                    bool stays = r.status == 407 && login && size && r.version != "HTTP/1.0" && !has_token(r.headers, "Connection", "close") && !has_token(r.headers, "Proxy-Connection", "close");
                    if (!stays || !login->next(r.headers, "CONNECT", to, service, "")) {
                        *done = true;
                        if (r.status / 100 == 2) {
                            nw_framer_pass_through_output(framer);
                            nw_framer_pass_through_input(framer);
                            nw_framer_mark_ready(framer);
                        } else {
                            { std::lock_guard g(line->lock); line->refusal = r; }
                            nw_framer_mark_failed_with_error(framer, ECONNREFUSED);
                        }
                        return 0;
                    }
                    if ((*skip = strtoull(size->c_str(), nullptr, 10))) continue;
                }
                // Once more on the same connection.
                head.clear();
                auto text = ask();
                nw_framer_write_output(framer, reinterpret_cast<const uint8_t *>(text.data()), text.size());
            }
            return 0;
        });
        nw_framer_set_output_handler(f, ^(nw_framer_t, nw_framer_message_t, size_t, bool) {});
        auto text = ask();
        nw_framer_write_output(f, reinterpret_cast<const uint8_t *>(text.data()), text.size());
        return nw_framer_start_result_will_mark_ready;
    });
    return nw_framer_create_options(definition);
}

class NetworkWire final : public Wire {
    std::shared_ptr<Line> line = std::make_shared<Line>();
    // Waits for `done` with the line's lock held. False: the time is over.
    template <class F> bool wait(std::unique_lock<std::mutex> &g, DWORD ms, F done) {
        auto over = [&] { return line->stopped || done(); };
        if (ms == FOREVER || !ms) { line->changed.wait(g, over); return true; }
        return line->changed.wait_for(g, std::chrono::milliseconds(ms), over);
    }
    void ask_for_more() {                                       // with the lock held
        if (line->receiving || line->ended || line->failed) return;
        line->receiving = true;
        auto l = line;
        nw_connection_receive(line->connection, 1, PIECE, ^(dispatch_data_t data, nw_content_context_t, bool complete, nw_error_t e) {
            std::lock_guard g(l->lock);
            l->receiving = false;
            if (data) dispatch_data_apply(data, ^bool(dispatch_data_t, size_t, const void *at, size_t n) { l->came.append(static_cast<const char *>(at), n); return true; });
            if (e) { l->failed = true; l->error = number_of(e, *l); }
            else if (complete) l->ended = true;
            l->changed.notify_all();
        });
    }
    DWORD failure() { extended_error = static_cast<DWORD>(line->system); return line->error ? line->error : ABORTED; }
public:
    explicit NetworkWire(const Target &t) { target = t; }
    ~NetworkWire() override {
        nw_connection_t c;
        { std::lock_guard g(line->lock); line->stopped = true; c = line->connection; line->connection = nil; }
        if (c) nw_connection_cancel(c);
    }
    DWORD connect(DWORD timeout) override {
        auto l = line;
        const bool through = target.hop.kind != Hop::direct;
        auto host_name = through ? target.hop.host : target.host;
        auto port = std::to_string(through ? target.hop.port : target.port);
        auto parameters = nw_parameters_create_secure_tcp(NW_PARAMETERS_DISABLE_PROTOCOL, ^(nw_protocol_options_t tcp) { nw_tcp_options_set_no_delay(tcp, true); });
        nw_parameters_set_prefer_no_proxy(parameters, true);    // hops() has already chosen
        auto stack = nw_parameters_copy_default_protocol_stack(parameters);
        if (target.hop.kind == Hop::socks) {
            auto proxy = nw_proxy_config_create_socksv5(nw_endpoint_create_host(host_name.c_str(), port.c_str()));
            auto privacy = nw_privacy_context_create("mast-socks");
            nw_privacy_context_add_proxy(privacy, proxy);
            nw_parameters_set_privacy_context(parameters, privacy);
            nw_parameters_set_prefer_no_proxy(parameters, false);
            host_name = target.host;
            port = std::to_string(target.port);
        } else if (target.tunnel) nw_protocol_stack_prepend_application_protocol(stack, connect_through(line, target));
        if (target.secure) {
            auto tls = nw_tls_create_options();
            auto o = nw_tls_copy_sec_protocol_options(tls);
            in6_addr six; in_addr four;
            auto name = target.host;
            if (!inet_pton(AF_INET, name.c_str(), &four) && !inet_pton(AF_INET6, name.c_str(), &six)) sec_protocol_options_set_tls_server_name(o, name.c_str());
            if (target.http2) sec_protocol_options_add_tls_application_protocol(o, "h2");
            sec_protocol_options_add_tls_application_protocol(o, "http/1.1");
            // A session that goes on doesn't have its certificate checked again, though this request may ignore less.
            sec_protocol_options_set_tls_resumption_enabled(o, false);
            sec_protocol_options_set_tls_tickets_enabled(o, false);
            // SP_PROT_TLS1_CLIENT 0x80, 1.1 0x200, 1.2 0x800, 1.3 0x2000.
            if (DWORD p = target.protocols & 0x2A80) {
                static constexpr struct { DWORD flag; uint16_t version; } versions[] = { { 0x80, 0x0301 }, { 0x200, 0x0302 }, { 0x800, 0x0303 }, { 0x2000, 0x0304 } };
                for (auto &v : versions) if (p & v.flag) { sec_protocol_options_set_min_tls_protocol_version(o, static_cast<tls_protocol_version_t>(v.version)); break; }
                for (auto &v : versions) if (p & v.flag) sec_protocol_options_set_max_tls_protocol_version(o, static_cast<tls_protocol_version_t>(v.version));
            }
            DWORD ignore = target.ignore;
            bool revocation = target.revocation;
            auto own = target.client.identity;
            sec_protocol_options_set_verify_block(o, ^(sec_protocol_metadata_t, sec_trust_t given, sec_protocol_verify_complete_t complete) {
                SecTrustRef trust = sec_trust_copy_ref(given);
                Certificate certificate;
                DWORD wrong = not_ignored(check_trust(trust, name, revocation, certificate), ignore);
                CFRelease(trust);
                { std::lock_guard g(l->lock); l->security.certificate = certificate; l->security.wrong = wrong; }
                complete(!wrong);
            }, queue());
            sec_protocol_options_set_challenge_block(o, ^(sec_protocol_metadata_t about, sec_protocol_challenge_complete_t complete) {
                auto issuers = std::make_shared<std::vector<std::string>>();
                sec_protocol_metadata_access_distinguished_names(about, ^(dispatch_data_t one) {
                    __block std::string name;
                    dispatch_data_apply(one, ^bool(dispatch_data_t, size_t, const void *at, size_t n) { name.append(static_cast<const char *>(at), n); return true; });
                    issuers->push_back(name);
                });
                { std::lock_guard g(l->lock); l->security.client_cert_asked = true; l->security.issuers = *issuers; }
                complete((__bridge sec_identity_t)own.get());
            }, queue());
            nw_protocol_stack_prepend_application_protocol(stack, tls);
        }
        auto c = nw_connection_create(nw_endpoint_create_host(host_name.c_str(), port.c_str()), parameters);
        if (!c) return CANNOT_CONNECT;
        auto serial = dispatch_queue_create_with_target("mast.net.wire", DISPATCH_QUEUE_SERIAL, queue());
        nw_connection_set_queue(c, serial);
        nw_connection_set_state_changed_handler(c, ^(nw_connection_state_t state, nw_error_t e) {
            std::lock_guard g(l->lock);
            if (state == nw_connection_state_ready) l->ready = true;
            // It waits for another network after a refusal. A program wants to hear of it.
            else if (state == nw_connection_state_failed || (state == nw_connection_state_waiting && !l->ready)) { if (!l->failed) { l->failed = true; l->error = number_of(e, *l); } }
            else if (state == nw_connection_state_cancelled) l->failed = true;
            l->changed.notify_all();
        });
        std::unique_lock g(line->lock);
        if (line->stopped) return CANCELLED;
        line->connection = c;
        nw_connection_start(c);
        bool in_time = wait(g, timeout, [&] { return line->ready || line->failed; });
        security = line->security;
        refusal = line->refusal;
        if (line->stopped) return CANCELLED;
        if (!in_time) { extended_error = 10060; line->failed = true; return TIMEOUT; }
        if (line->failed) {
            DWORD e = failure();
            if (security.wrong) return INVALID_CERT;
            return e == ABORTED || e == RESET ? static_cast<DWORD>(CANNOT_CONNECT) : e;
        }
        // The program hears of it even where the server would go on without one, unless it said that it has none.
        if (security.client_cert_asked && !target.client.identity && !target.client.none) return target.client.no_key ? NO_PRIVATE_KEY : CLIENT_CERT_NEEDED;
        g.unlock();
        learn(c);
        return OK;
    }
    void learn(nw_connection_t c) {
        auto address = [](nw_endpoint_t e, std::string &to, uint16_t &port) {
            if (!e || nw_endpoint_get_type(e) != nw_endpoint_type_address) return;
            char *t = nw_endpoint_copy_address_string(e);
            if (t) { to = t; to = to.substr(0, to.find('%')); free(t); }
            port = nw_endpoint_get_port(e);
        };
        if (auto path = nw_connection_copy_current_path(c)) {
            address(nw_path_copy_effective_remote_endpoint(path), remote, remote_port);
            address(nw_path_copy_effective_local_endpoint(path), local, local_port);
        }
        if (!target.secure) return;
        auto m = nw_connection_copy_protocol_metadata(c, nw_protocol_copy_tls_definition());
        if (!m) return;
        auto s = nw_tls_copy_sec_protocol_metadata(m);
#if __MAC_OS_X_VERSION_MIN_REQUIRED >= 150500
        auto *protocol = sec_protocol_metadata_copy_negotiated_protocol(s);
        http2 = protocol && !strcmp(protocol, "h2");
        free(const_cast<char *>(protocol));
#else
        // The one before it, whose text is the connection's own.
        auto *protocol = sec_protocol_metadata_get_negotiated_protocol(s);
        http2 = protocol && !strcmp(protocol, "h2");
#endif
        security.tls = sec_protocol_metadata_get_negotiated_tls_protocol_version(s);
        security.cipher = sec_protocol_metadata_get_negotiated_tls_ciphersuite(s);
        switch (security.cipher) {                              // those with AES-128
            case 0x1301: case 0xC02B: case 0xC02F: case 0xC009: case 0xC013: case 0xC023: case 0xC027: case 0x009C: case 0x002F: case 0x003C: security.bits = 128; break;
            default: security.bits = 256;
        }
    }
    DWORD put(const void *data, size_t n, DWORD timeout) override {
        auto l = line;
        for (auto *at = static_cast<const uint8_t *>(data); n; ) {
            size_t k = std::min(n, 4 * PIECE);
            // Copied, as after a timeout the memory is the program's again.
            auto piece = dispatch_data_create(at, k, nullptr, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
            std::unique_lock g(line->lock);
            if (line->stopped) return CANCELLED;
            if (line->failed) return failure();
            line->put_done = false;
            nw_connection_send(line->connection, piece, NW_CONNECTION_DEFAULT_MESSAGE_CONTEXT, false, ^(nw_error_t e) {
                std::lock_guard h(l->lock);
                l->put_done = true;
                if (e) { l->failed = true; l->error = number_of(e, *l); }
                l->changed.notify_all();
            });
            // One that breaks just then may never say what became of the piece.
            bool in_time = wait(g, timeout, [&] { return line->put_done || line->failed; });
            if (line->stopped) return CANCELLED;
            if (!in_time) { line->failed = true; extended_error = 10060; return TIMEOUT; }
            if (line->failed) return failure();
            at += k;
            n -= k;
        }
        return OK;
    }
    void post(std::string data) override {
        auto l = line;
        size_t n = data.size();
        auto piece = dispatch_data_create(data.data(), n, nullptr, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
        std::lock_guard g(line->lock);
        if (line->stopped || line->failed || !line->connection) return;
        line->posted += n;
        nw_connection_send(line->connection, piece, NW_CONNECTION_DEFAULT_MESSAGE_CONTEXT, false, ^(nw_error_t e) {
            std::lock_guard h(l->lock);
            l->posted -= n;
            if (e) { l->failed = true; l->error = number_of(e, *l); }
            l->changed.notify_all();
        });
    }
    DWORD sent(size_t most, DWORD timeout) override {
        std::unique_lock g(line->lock);
        bool in_time = wait(g, timeout, [&] { return line->posted <= most || line->failed; });
        return line->stopped ? CANCELLED : !in_time ? TIMEOUT : line->failed ? failure() : static_cast<DWORD>(OK);
    }
    DWORD fill(DWORD timeout) override {
        if (at) { in.erase(0, at); at = 0; }
        std::unique_lock g(line->lock);
        if (line->came.empty()) {
            if (line->stopped) return CANCELLED;
            ask_for_more();
            bool in_time = wait(g, timeout, [&] { return !line->came.empty() || line->ended || line->failed; });
            security.client_cert_asked = line->security.client_cert_asked;
            security.issuers = line->security.issuers;
            if (line->stopped) return CANCELLED;
            if (!in_time) { extended_error = 10060; return TIMEOUT; }
        }
        if (!line->came.empty()) { in += line->came; line->came.clear(); return OK; }
        if (line->ended) { ended = true; return OK; }
        return failure();
    }
    void interrupt() override {
        std::lock_guard g(line->lock);
        line->stopped = true;
        line->changed.notify_all();
        if (line->connection) nw_connection_cancel(line->connection);
    }
    bool alive() override { std::lock_guard g(line->lock); return !line->failed && !line->ended && !line->stopped && line->came.empty(); }
    bool up() override { std::lock_guard g(line->lock); return line->ready && !line->failed && !line->ended && !line->stopped; }
    // Listens while it rests, to hear when the server closes it.
    void rest() override { std::lock_guard g(line->lock); used = true; ask_for_more(); }
};

struct Resting { std::shared_ptr<Wire> wire; std::chrono::steady_clock::time_point since; };
std::mutex pool_lock;
std::multimap<std::string, Resting> pool;
constexpr auto REST = std::chrono::seconds(60);
constexpr size_t MOST_RESTING = 64;

} // namespace

std::mutex wires_lock;
std::list<std::weak_ptr<Wire>> &wires() { static auto *w = new std::list<std::weak_ptr<Wire>>; return *w; }

std::shared_ptr<Wire> make_wire(const Target &t) {
    auto w = std::make_shared<NetworkWire>(t);
    std::lock_guard g(wires_lock);
    wires().remove_if([](auto &one) { return one.expired(); });
    wires().push_back(w);
    return w;
}
std::map<std::string, DWORD> groups(const std::string &host, uint16_t port, bool secure) {
    std::vector<std::shared_ptr<Wire>> all;                     // let go of without the lock
    std::map<std::string, DWORD> out;
    std::lock_guard g(wires_lock);
    for (auto &one : wires()) if (auto w = one.lock()) {
        all.push_back(w);
        if (same(w->target.host, host) && w->target.port == port && w->target.secure == secure && w->up()) out[w->group]++;
    }
    return out;
}
std::shared_ptr<Wire> pooled(const std::string &key, const std::string &group, bool marked) {
    std::vector<std::shared_ptr<Wire>> gone;                    // closed without the lock
    std::lock_guard g(pool_lock);
    auto now = std::chrono::steady_clock::now();
    auto best = pool.end();                                     // the one that rested least, whose server has it the likeliest
    for (auto i = pool.begin(); i != pool.end();) {
        if (!i->second.wire->alive() || now - i->second.since >= REST) { gone.push_back(i->second.wire); i = pool.erase(i); continue; }
        bool fits = i->first == key && (group.empty() || i->second.wire->group == group || (!marked && i->second.wire->group.empty()));
        if (fits && (best == pool.end() || i->second.since > best->second.since)) best = i;
        ++i;
    }
    if (best == pool.end()) return nullptr;
    auto found = best->second.wire;
    pool.erase(best);
    return found;
}
void to_pool(std::shared_ptr<Wire> w) {
    std::shared_ptr<Wire> gone;
    w->rest();
    auto key = w->target.key();
    std::lock_guard g(pool_lock);
    if (pool.size() >= MOST_RESTING) {
        auto oldest = std::min_element(pool.begin(), pool.end(), [](auto &a, auto &b) { return a.second.since < b.second.since; });
        gone = oldest->second.wire;
        pool.erase(oldest);
    }
    pool.emplace(key, Resting{ std::move(w), std::chrono::steady_clock::now() });
}
void close_idle() { std::multimap<std::string, Resting> all; std::lock_guard g(pool_lock); all.swap(pool); }

bool connected() {
    // A program that the user keeps from the network, see host/sockets.c.
    static const char *wanted = getenv("MAST_NETWORK");
    if (wanted && !strcmp(wanted, "off")) return false;
    static std::mutex lock;
    static std::condition_variable first;
    static int state = -1;
    static std::once_flag once;
    static nw_path_monitor_t monitor;
    std::call_once(once, [] {
        monitor = nw_path_monitor_create();
        nw_path_monitor_set_queue(monitor, dispatch_queue_create("mast.net.path", DISPATCH_QUEUE_SERIAL));
        nw_path_monitor_set_update_handler(monitor, ^(nw_path_t p) {
            auto s = nw_path_get_status(p);
            std::lock_guard g(lock);
            state = s == nw_path_status_satisfied || s == nw_path_status_satisfiable;
            first.notify_all();
        });
        nw_path_monitor_start(monitor);
    });
    std::unique_lock g(lock);
    first.wait_for(g, std::chrono::seconds(2), [] { return state >= 0; });
    return state > 0;
}

} // namespace net
