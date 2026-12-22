// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WebSockets, see socket.hpp.
#import <Foundation/Foundation.h>
#import <Network/Network.h>
#import <Network/NSURLSession+Network.h>
#include <chrono>
#define BOOL WindowsBOOL
#include "socket.hpp"
#undef BOOL

namespace net {
// What the delegate and the functions share.
struct SocketState {
    std::mutex lock;
    std::condition_variable changed;
    bool opened = false, ended = false, stopped = false, peer_closed = false, shut = false, asked = false;
    DWORD error = OK, wrong = 0;
    long status = 0;                                            // of the answer
    NSHTTPURLResponse *answer = nil;
    uint16_t close_status = 0;
    std::string close_reason;
    NSURLSessionWebSocketMessage *message = nil;                // came and isn't given whole yet
    size_t at = 0;
    std::chrono::steady_clock::time_point heard = std::chrono::steady_clock::now();
    // For the delegate.
    std::string host, user, pass, proxy_user, proxy_pass;
    DWORD ignore = 0;
    bool revocation = false, has_user = false, follow = true, secure_to_plain = false, secure = false;
    int redirects = 0, most_redirects = 10;
    bool too_many = false;
    Security security;
    Events *events = nullptr;                                   // while it opens
};
static DWORD number_of(NSError *e, SocketState &s) {
    if (s.wrong) return SECURE_FAILURE;
    if (s.too_many) return REDIRECT_FAILED;
    if ([e.domain isEqual:NSURLErrorDomain]) switch (e.code) {
        case NSURLErrorTimedOut: return TIMEOUT;
        case NSURLErrorCannotFindHost: case NSURLErrorDNSLookupFailed: return NOT_RESOLVED;
        case NSURLErrorCannotConnectToHost: case NSURLErrorNotConnectedToInternet: case NSURLErrorDataNotAllowed: return CANNOT_CONNECT;
        case NSURLErrorBadServerResponse: return INVALID_RESPONSE;
        case NSURLErrorSecureConnectionFailed: case NSURLErrorServerCertificateUntrusted: case NSURLErrorServerCertificateHasBadDate: case NSURLErrorServerCertificateHasUnknownRoot: case NSURLErrorServerCertificateNotYetValid: return SECURE_FAILURE;
        case NSURLErrorClientCertificateRequired: case NSURLErrorClientCertificateRejected: return CLIENT_CERT_NEEDED;
        case NSURLErrorCancelled: return CANCELLED;
        default: return s.opened ? ABORTED : CANNOT_CONNECT;
    }
    if ([e.domain isEqual:NSPOSIXErrorDomain] && !s.opened && (e.code == ECONNREFUSED || e.code == EHOSTUNREACH || e.code == ENETUNREACH || e.code == ENETDOWN || e.code == EPERM || e.code == EACCES)) return CANNOT_CONNECT;
    return ABORTED;
}
} // namespace net

@interface MastNetSocket : NSObject <NSURLSessionWebSocketDelegate>
- (instancetype)initWithState:(std::shared_ptr<net::SocketState>)state;
@end
@implementation MastNetSocket {
    std::shared_ptr<net::SocketState> s;
}
- (instancetype)initWithState:(std::shared_ptr<net::SocketState>)state { if ((self = [super init])) s = std::move(state); return self; }
- (void)URLSession:(NSURLSession *)session webSocketTask:(NSURLSessionWebSocketTask *)task didOpenWithProtocol:(NSString *)protocol {
    std::lock_guard g(s->lock);
    s->answer = (NSHTTPURLResponse *)task.response;
    s->opened = true;
    s->heard = std::chrono::steady_clock::now();
    s->changed.notify_all();
}
- (void)URLSession:(NSURLSession *)session webSocketTask:(NSURLSessionWebSocketTask *)task didCloseWithCode:(NSURLSessionWebSocketCloseCode)code reason:(NSData *)reason {
    std::lock_guard g(s->lock);
    s->peer_closed = true;
    s->close_status = code ? static_cast<uint16_t>(code) : 1005;
    s->close_reason.assign(static_cast<const char *>(reason.bytes), reason.length);
    s->changed.notify_all();
}
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error {
    std::lock_guard g(s->lock);
    if (!s->opened) s->answer = (NSHTTPURLResponse *)task.response;
    if (!s->error && error) s->error = net::number_of(error, *s);
    s->ended = true;
    s->changed.notify_all();
}
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task willPerformHTTPRedirection:(NSHTTPURLResponse *)response newRequest:(NSURLRequest *)request completionHandler:(void (^)(NSURLRequest *))go {
    net::Events *tell = nullptr;
    {
        std::lock_guard g(s->lock);
        bool secure = [@[ @"https", @"wss" ] containsObject:request.URL.scheme.lowercaseString];
        if (!s->follow || (s->secure && !secure && !s->secure_to_plain)) { go(nil); return; }
        if (++s->redirects > s->most_redirects) { s->too_many = true; go(nil); return; }
        s->secure = secure;
        s->host = request.URL.host.UTF8String ?: "";
        tell = s->events;
    }
    if (tell) tell->redirect(request.URL.absoluteString.UTF8String ?: "");
    go(request);
}
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didReceiveChallenge:(NSURLAuthenticationChallenge *)challenge completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))answer {
    auto *space = challenge.protectionSpace;
    if ([space.authenticationMethod isEqual:NSURLAuthenticationMethodServerTrust]) {
        std::string host;
        DWORD ignore;
        bool revocation;
        { std::lock_guard g(s->lock); host = space.host.UTF8String ?: ""; ignore = s->ignore; revocation = s->revocation; }
        SecTrustRef trust = space.serverTrust;
        net::Certificate c;
        DWORD wrong = net::not_ignored(net::check_trust(trust, host, revocation, c), ignore);
        { std::lock_guard g(s->lock); s->wrong = wrong; s->security.wrong = wrong; s->security.certificate = c; }
        if (wrong) { answer(NSURLSessionAuthChallengeCancelAuthenticationChallenge, nil); return; }
        // What is ignored was already found out, and the Mac isn't asked again.
        CFDataRef exceptions = SecTrustCopyExceptions(trust);
        if (exceptions) { SecTrustSetExceptions(trust, exceptions); CFRelease(exceptions); }
        answer(NSURLSessionAuthChallengeUseCredential, [NSURLCredential credentialForTrust:trust]);
        return;
    }
    if ([space.authenticationMethod isEqual:NSURLAuthenticationMethodClientCertificate]) { answer(NSURLSessionAuthChallengeUseCredential, nil); return; }
    std::lock_guard g(s->lock);
    if (!space.isProxy && s->has_user && !challenge.previousFailureCount && !s->redirects) answer(NSURLSessionAuthChallengeUseCredential, [NSURLCredential credentialWithUser:@(s->user.c_str()) password:@(s->pass.c_str()) persistence:NSURLCredentialPersistenceNone]);
    else answer(NSURLSessionAuthChallengeRejectProtectionSpace, nil);
}
@end

namespace net {
namespace {

class TaskSocket final : public Socket {
    std::shared_ptr<SocketState> s = std::make_shared<SocketState>();
    NSURLSession *session = nil;
    NSURLSessionWebSocketTask *task = nil;
    std::string gathered;
    bool gathers = false;
    dispatch_source_t timer = nil;

    template <class F> bool wait(std::unique_lock<std::mutex> &g, DWORD ms, F done) {
        if (ms == FOREVER || !ms) { s->changed.wait(g, done); return true; }
        return s->changed.wait_for(g, std::chrono::milliseconds(ms), done);
    }
    DWORD ended() { return s->stopped ? static_cast<DWORD>(CANCELLED) : s->error && s->error != CANCELLED ? s->error : static_cast<DWORD>(ABORTED); }
    // With the lock: asks the task for a message if none is there or asked for.
    void ask() {
        if (s->asked || s->message || s->ended || s->peer_closed || s->shut) return;
        s->asked = true;
        auto state = s;
        [task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage *m, NSError *) {
            std::lock_guard g(state->lock);
            state->asked = false;
            state->message = m;
            state->at = 0;
            if (m) state->heard = std::chrono::steady_clock::now();
            else state->changed.notify_all();                   // the delegate tells why
            state->changed.notify_all();
        }];
    }
    void ping_later() {
        auto state = s;
        auto *t = task;
        uint64_t every = keep_alive * NSEC_PER_MSEC;
        timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0));
        dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(every)), every, NSEC_PER_SEC);
        dispatch_source_set_event_handler(timer, ^{
            [t sendPingWithPongReceiveHandler:^(NSError *e) { std::lock_guard g(state->lock); if (!e) state->heard = std::chrono::steady_clock::now(); }];
        });
        dispatch_resume(timer);
    }

public:
    ~TaskSocket() override {
        if (timer) dispatch_source_cancel(timer);
        [session invalidateAndCancel];
    }
    DWORD open(Exchange &e, Events &events) override {
        @autoreleasepool {
            auto &o = e.settings;
            auto u = e.url;
            auto *config = NSURLSessionConfiguration.ephemeralSessionConfiguration;
            config.HTTPShouldSetCookies = NO;
            config.HTTPCookieStorage = nil;
            config.URLCredentialStorage = nil;
            config.URLCache = nil;
            config.timeoutIntervalForRequest = 1e8;             // the times are kept here
            config.connectionProxyDictionary = @{};
            auto way = hops(o.proxy, u)[0];
            if (way.kind != Hop::direct) {
                auto at = nw_endpoint_create_host(way.host.c_str(), std::to_string(way.port).c_str());
                auto proxy = way.kind == Hop::socks ? nw_proxy_config_create_socksv5(at) : nw_proxy_config_create_http_connect(at, nil);
                if (o.has_proxy_user) nw_proxy_config_set_username_and_password(proxy, o.proxy_user.c_str(), o.proxy_pass.c_str());
                config.proxyConfigurations = @[ proxy ];
            }
            auto text = u.text();
            auto *request = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:@(text.c_str())]];
            if (!request.URL) return INVALID_URL;
            Headers headers = e.headers;
            if (!o.agent.empty() && !find(headers, "User-Agent")) headers.push_back({ "User-Agent", o.agent });
            if (o.has_user && o.scheme == BASIC && o.authenticate && !find(headers, "Authorization")) headers.push_back({ "Authorization", "Basic " + base64(o.user + ":" + o.pass) });
            if (o.jar) { auto c = o.jar->header(u); if (!c.empty()) headers.push_back({ "Cookie", c }); }
            for (auto &h : headers) { NSString *v = @(h.value.c_str()) ?: [[NSString alloc] initWithBytes:h.value.data() length:h.value.size() encoding:NSISOLatin1StringEncoding]; [request addValue:v forHTTPHeaderField:@(h.name.c_str()) ?: @""]; }
            s->host = u.host; s->secure = u.secure(); s->ignore = o.ignore & IGNORE_ALL; s->revocation = o.revocation;
            s->user = o.user; s->pass = o.pass; s->has_user = o.has_user && o.authenticate;
            s->follow = o.follow; s->secure_to_plain = o.secure_to_plain; s->most_redirects = o.most_redirects;
            s->events = &events;
            session = [NSURLSession sessionWithConfiguration:config delegate:[[MastNetSocket alloc] initWithState:s] delegateQueue:nil];
            auto *made = [session webSocketTaskWithRequest:request];
            made.maximumMessageSize = NSIntegerMax;
            { std::lock_guard g(s->lock); task = made; }
            events.resolving(way.kind == Hop::direct ? u.host : way.host);
            events.sending();
            std::unique_lock g(s->lock);
            if (s->stopped) return CANCELLED;
            [task resume];
            uint64_t most = o.connect_timeout == FOREVER || !o.connect_timeout || o.receive_timeout == FOREVER || !o.receive_timeout ? FOREVER : std::min<uint64_t>(uint64_t(o.connect_timeout) + o.receive_timeout, FOREVER - 1);
            bool in_time = wait(g, static_cast<DWORD>(most), [&] { return s->opened || s->ended || s->stopped; });
            s->events = nullptr;
            auto security = s->security;
            auto *answer = s->answer;
            DWORD error = s->stopped ? static_cast<DWORD>(CANCELLED) : !in_time ? static_cast<DWORD>(TIMEOUT) : s->opened || (answer && !s->wrong && !s->too_many) ? OK : s->error ? s->error : static_cast<DWORD>(CANNOT_CONNECT);
            DWORD wrong = s->wrong;
            g.unlock();
            if (wrong) events.insecure(wrong);
            if (error) return error;
            auto r = std::make_shared<Response>();
            r->version = "HTTP/1.1";
            r->status = static_cast<int>(answer.statusCode);
            r->reason = r->status == 101 ? "Switching Protocols" : [NSHTTPURLResponse localizedStringForStatusCode:r->status].UTF8String ?: "";
            for (NSString *k in answer.allHeaderFields) r->headers.push_back({ k.UTF8String ?: "", [answer.allHeaderFields[k] description].UTF8String ?: "" });
            if (o.jar) for (auto &h : r->headers) if (same(h.name, "Set-Cookie")) o.jar->take(u, h.value);
            security.bits = u.secure() ? 256 : 0;
            {
                std::lock_guard q(e.lock);
                e.asked = { "GET", u.path, "HTTP/1.1", headers };
                e.response = r;
                e.security = security;
                e.via_proxy = way.kind != Hop::direct;
                if (answer.URL) { Url now; auto t = std::string(answer.URL.absoluteString.UTF8String ?: ""); if (t.starts_with("ws")) t = "http" + t.substr(2); if (parse(t, now)) e.url = now; }
            }
            events.sent(0);
            if (r->status == 101) ping_later();
            return OK;
        }
    }
    DWORD send(Kind kind, const void *data, DWORD n, DWORD timeout) override {
        @autoreleasepool {
            {
                std::lock_guard g(s->lock);
                if (s->stopped) return CANCELLED;
                if (s->shut || s->peer_closed) return INVALID_OPERATION;
                if (s->ended) return ended();
            }
            bool part = kind == binary_part || kind == text_part;
            if (part || gathers) { gathered.append(static_cast<const char *>(data), n); gathers = part; if (part) return OK; data = gathered.data(); n = static_cast<DWORD>(gathered.size()); }
            NSURLSessionWebSocketMessage *m;
            if (kind == text) {
                NSString *t = [[NSString alloc] initWithBytes:data ?: "" length:n encoding:NSUTF8StringEncoding];
                if (t) m = [[NSURLSessionWebSocketMessage alloc] initWithString:t];
            } else m = [[NSURLSessionWebSocketMessage alloc] initWithData:[NSData dataWithBytes:data ?: "" length:n]];
            gathered.clear();
            if (!m) return BAD_PARAMETER;                       // no UTF-8
            struct Sent { bool done = false; NSError *error = nil; };
            auto sent = std::make_shared<Sent>();
            auto state = s;
            [task sendMessage:m completionHandler:^(NSError *e) { std::lock_guard g(state->lock); sent->done = true; sent->error = e; state->changed.notify_all(); }];
            std::unique_lock g(s->lock);
            if (!wait(g, timeout, [&] { return sent->done || s->stopped || s->ended; })) return TIMEOUT;
            return s->stopped || !sent->done || sent->error ? ended() : static_cast<DWORD>(OK);
        }
    }
    DWORD receive(void *to, DWORD n, DWORD *got, Kind *kind, DWORD timeout) override {
        *got = 0;
        std::unique_lock g(s->lock);
        auto done = [&] { return s->message || s->stopped || ((s->ended || s->peer_closed) && !s->asked); };
        for (;;) {
            ask();
            // The server is alive as long as it answers pings, unless the program wants less patience than that.
            if (timeout == FOREVER || !timeout) { s->changed.wait(g, done); break; }
            auto until = s->heard + std::chrono::milliseconds(timeout) + (timeout >= keep_alive ? std::chrono::milliseconds(keep_alive) : std::chrono::milliseconds(0));
            until = std::max(until, began(timeout));
            if (s->changed.wait_until(g, until, done)) break;
            auto now = std::chrono::steady_clock::now();
            if (now >= s->heard + std::chrono::milliseconds(timeout) || timeout < keep_alive) { from = {}; return TIMEOUT; }
        }
        from = {};
        if (s->stopped) return CANCELLED;
        if (s->message) {
            NSData *d = s->message.type == NSURLSessionWebSocketMessageTypeString ? [s->message.string dataUsingEncoding:NSUTF8StringEncoding] : s->message.data;
            bool words = s->message.type == NSURLSessionWebSocketMessageTypeString;
            auto k = static_cast<DWORD>(std::min<size_t>(n, d.length - s->at));
            memcpy(to, static_cast<const char *>(d.bytes) + s->at, k);
            s->at += k;
            *got = k;
            bool whole = s->at == d.length;
            *kind = words ? whole ? text : text_part : whole ? binary : binary_part;
            if (whole) s->message = nil;
            return OK;
        }
        if (s->peer_closed) { *kind = close_kind; return OK; }
        return ended();
    }
    DWORD shut(uint16_t status, const std::string &reason) override {
        {
            std::lock_guard g(s->lock);
            if (s->stopped) return CANCELLED;
            if (s->shut) return INVALID_OPERATION;
            if (s->ended && !s->peer_closed) return ended();
            s->shut = true;
            if (s->peer_closed) return OK;
        }
        [task cancelWithCloseCode:static_cast<NSURLSessionWebSocketCloseCode>(status) reason:reason.empty() ? nil : [NSData dataWithBytes:reason.data() length:reason.size()]];
        return OK;
    }
    DWORD close(uint16_t status, const std::string &reason, DWORD timeout) override {
        bool shut_already;
        { std::lock_guard g(s->lock); shut_already = s->shut; }
        if (!shut_already) if (DWORD e = shut(status, reason)) return e;
        std::unique_lock g(s->lock);
        s->message = nil;                                       // what still came is thrown away
        if (!wait(g, timeout, [&] { return s->peer_closed || s->ended || s->stopped; })) return TIMEOUT;
        return s->peer_closed ? static_cast<DWORD>(OK) : ended();
    }
    bool closed(uint16_t *status, std::string *reason) override {
        std::lock_guard g(s->lock);
        if (!s->peer_closed) return false;
        *status = s->close_status;
        *reason = s->close_reason;
        return true;
    }
    void cancel() override {
        NSURLSessionWebSocketTask *t;
        { std::lock_guard g(s->lock); s->stopped = true; t = task; s->changed.notify_all(); }
        [t cancel];
    }

private:
    // When this receive runs out of time at the earliest.
    std::chrono::steady_clock::time_point from;
    std::chrono::steady_clock::time_point began(DWORD timeout) {
        if (from == std::chrono::steady_clock::time_point()) from = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);
        return from;
    }
};

} // namespace

std::shared_ptr<Socket> Socket::make() { return std::make_shared<TaskSocket>(); }

} // namespace net
