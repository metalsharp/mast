// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// winhttp.dll: sessions, connections, requests and WebSockets, their options, and proxies, from Microsoft's
// documentation.
//
// The Mac's proxy settings stand for Windows'. What a program sets as the default proxy holds in its own process only.
#include <algorithm>
#include <cstring>
#include <notify.h>
#include "handles.hpp"
#include "socket.hpp"

namespace net {
struct AsyncResult { uint64_t function; DWORD error; };
struct SocketResult { AsyncResult result; int32_t operation; };
struct ExtendedHeader { const void *name, *value; };
struct ProxyInfo { DWORD access; WCHAR *proxy, *bypass; };
struct CertificateInfo { FILETIME until, from; WCHAR *subject, *issuer, *protocol, *signature, *cipher; DWORD bits; };
struct AutoProxy { DWORD flags, detect; const WCHAR *script; void *reserved; DWORD reserved2; BOOL logon; };
struct IeProxy { BOOL detect; WCHAR *script, *proxy, *bypass; };
struct ResultEntry { BOOL proxy, bypass; int32_t scheme; WCHAR *name; WORD port; };
struct ProxyResult { DWORD count; void *entries; };
struct ConnectionGroup { DWORD connections; GUID group; };
struct HostGroups { const WCHAR *host; DWORD count; void *groups; };
struct GroupsResult { DWORD hosts; void *list; };
} // namespace net
// Their names tell them from wininet.dll's.
using WinHttpExtendedHeader = net::ExtendedHeader;
using WinHttpProxyInfo = net::ProxyInfo;
using WinHttpCertificateInfo = net::CertificateInfo;
using WinHttpAutoProxy = net::AutoProxy;
using WinHttpIeProxy = net::IeProxy;
using WinHttpResultEntry = net::ResultEntry;
using WinHttpProxyResult = net::ProxyResult;
using WinHttpHostGroups = net::HostGroups;
using WinHttpGroupsResult = net::GroupsResult;
MBI_STRUCTURE(WinHttpExtendedHeader, "name:ptr value:ptr")
MBI_STRUCTURE(WinHttpProxyInfo, "access:u32 proxy:ptr bypass:ptr")
MBI_STRUCTURE(WinHttpCertificateInfo, "times:u32*4 subject:ptr issuer:ptr protocol:ptr signature:ptr cipher:ptr bits:u32")
MBI_STRUCTURE(WinHttpAutoProxy, "flags:u32 detect:u32 script:ptr reserved:ptr reserved2:u32 logon:i32")
MBI_STRUCTURE(WinHttpIeProxy, "detect:i32 script:ptr proxy:ptr bypass:ptr")
MBI_STRUCTURE(WinHttpResultEntry, "proxy:i32 bypass:i32 scheme:i32 name:ptr port:u16")
MBI_STRUCTURE(WinHttpProxyResult, "count:u32 entries:ptr")
MBI_STRUCTURE(WinHttpHostGroups, "host:ptr count:u32 groups:ptr")
MBI_STRUCTURE(WinHttpGroupsResult, "hosts:u32 list:ptr")

namespace net {
namespace {

constexpr DWORD FLAG_SECURE_DEFAULTS = 0x30000000, FLAG_SECURE = 0x00800000, FLAG_REFRESH = 0x00000100, FLAG_ESCAPE_PERCENT = 4, FLAG_ESCAPE_DISABLE = 0x40, FLAG_ESCAPE_DISABLE_QUERY = 0x80;
enum : DWORD { RESOLVING = 1, RESOLVED = 2, CONNECTING = 4, CONNECTED = 8, SENDING = 0x10, SENT = 0x20, RECEIVING = 0x40, RECEIVED = 0x80, CLOSING = 0x100, CLOSED = 0x200, HANDLE_CREATED = 0x400, HANDLE_CLOSING = 0x800,
    REDIRECTED = 0x4000, INTERMEDIATE = 0x8000, INSECURE = 0x10000, HEADERS_AVAILABLE = 0x20000, DATA_AVAILABLE = 0x40000, READ_COMPLETE = 0x80000, WRITE_COMPLETE = 0x100000, REQUEST_ERROR = 0x200000,
    SENDREQUEST_COMPLETE = 0x400000, PROXY_COMPLETE = 0x1000000, CLOSE_COMPLETE = 0x2000000, SHUTDOWN_COMPLETE = 0x4000000 };
enum Function : uint64_t { API_RECEIVE = 1, API_QUERY = 2, API_READ = 3, API_WRITE = 4, API_SEND = 5, API_PROXY = 6 };
enum : DWORD { ACCESS_DENIED = 5, AUTODETECTION_FAILED = 12180, NO_PROXY_FOUND = 12178 };
enum : DWORD { SESSION = 1, CONNECT = 2, REQUEST = 3, RESOLVER = 4, WEBSOCKET = 5 };       // WINHTTP_HANDLE_TYPE_...
struct SocketStatus { DWORD n; int32_t kind; };
static_assert(sizeof(AsyncResult) == 16 && sizeof(SocketResult) == 24);
constexpr uint64_t INVALID_CALLBACK = ~0ull;

// Options' numbers.
enum : DWORD { O_CALLBACK = 1, O_RESOLVE_TIMEOUT = 2, O_CONNECT_TIMEOUT = 3, O_CONNECT_RETRIES = 4, O_SEND_TIMEOUT = 5, O_RECEIVE_TIMEOUT = 6, O_RESPONSE_TIMEOUT = 7, O_HANDLE_TYPE = 9, O_READ_BUFFER = 12, O_WRITE_BUFFER = 13,
    O_PARENT = 21, O_EXTENDED_ERROR = 24, O_SECURITY_FLAGS = 31, O_CERTIFICATE_STRUCT = 32, O_URL = 34, O_KEY_BITS = 36, O_PROXY = 38, O_USER_AGENT = 41, O_CONTEXT = 45, O_CLIENT_CERT = 47, O_PRIORITY = 58,
    O_HTTP_VERSION = 59, O_DISABLE = 63, O_CODEPAGE = 68, O_MAX_CONNECTIONS = 73, O_MAX_CONNECTIONS_1_0 = 74, O_AUTOLOGON = 77, O_CERTIFICATE_CONTEXT = 78, O_ENABLE = 79, O_THREADS = 80, O_PASSPORT = 83,
    O_PROTOCOLS = 84, O_TRACING = 85, O_REDIRECT_POLICY = 88, O_MOST_REDIRECTS = 89, O_MOST_CONTINUES = 90, O_MOST_HEAD = 91, O_MOST_DRAINED = 92, O_CONNECTION_INFO = 93, O_ISSUERS = 94, O_SPN = 96, O_UNLOAD_EVENT = 99,
    O_REJECT_USERPWD = 100, O_GLOBAL_CREDENTIALS = 101, O_RECEIVE_CONNECT_RESPONSE = 103, O_IS_CONNECT_RESPONSE = 104, O_SERVER_SPN = 106, O_PROXY_SPN = 107, O_UNSAFE_HEADERS = 110, O_NON_BLOCKING = 111, O_UPGRADE = 114, O_CLOSE_TIMEOUT = 115,
    O_KEEP_ALIVE = 116, O_DECOMPRESSION = 118, O_SOCKET_IN = 122, O_SOCKET_OUT = 123, O_ENABLE_PROTOCOL = 133, O_PROTOCOL_USED = 134, O_ENCODE_EXTRA = 138, O_DISABLE_STREAM_QUEUE = 139, O_FAST_FALLBACK = 140,
    O_EXPIRE = 143, O_NO_FALLBACK = 144, O_PROTOCOL_REQUIRED = 145, O_FAST_OPEN = 153, O_FALSE_START = 154, O_REVOCATION_OFFLINE = 155, O_RESET_CODE = 159, O_STREAM_END = 160, O_HTTP2_CERTIFICATE = 161, O_HTTP2_KEEP_ALIVE = 164, O_GROUP = 178, O_MATCH_GROUP = 179,
    O_USERNAME = 0x1000, O_PASSWORD = 0x1001, O_PROXY_USERNAME = 0x1002, O_PROXY_PASSWORD = 0x1003 };

Table table(0x1DD0000);
struct Context { DWORD encoding; void *bytes; DWORD size; void *facts, *store; };       // CERT_CONTEXT

struct Options {
    Settings s;
    DWORD resolve_timeout = 0, enabled = 0, disabled = 0, policy = 1;       // DISALLOW_HTTPS_TO_HTTP
    DWORD close_timeout = 10000, keep_alive = 30000;
    std::map<DWORD, DWORD> plain;
    Options() { s.of_winhttp = true; s.response_timeout = 90000; s.most_redirects = 10; }
};
std::mutex common_lock;
ProxyChoice &default_proxy() { static ProxyChoice p; return p; }

class Object : public Handle, public Events {
public:
    Options options;                                            // with `lock`
    bool async = false, only_new_tls = false;
    DWORD type = SESSION;
    std::atomic<DWORD> mask{0};
    void take_over(const std::shared_ptr<Object> &p) {
        parent = p;
        async = p->async;
        only_new_tls = p->only_new_tls;
        callback = p->callback.load();
        mask = p->mask.load();
        context = p->context.load();
        std::lock_guard g(p->lock);
        options = p->options;
    }
    void tell(DWORD status, const void *info = nullptr, DWORD n = 0) { tell(status, info, n, n); }
    void tell(DWORD status, const void *info, DWORD n, DWORD size) { if (mask & status) lend_status(callback, id, context, status, info, n, size); }
    // With a buffer of the program's, which it gets as it gave it.
    void tell_buffer(DWORD status, const void *info, DWORD n) { if (mask & status) call_status(callback, id, context, status, info, n, n); }
    void tell_handle(DWORD status, uint64_t h) { tell(status, &h, pointer_size()); }
    void tell_error(uint64_t function, DWORD error) {
        AsyncResult r = { function, error };
        DWORD v[] = { static_cast<DWORD>(function), error };
        if (host->narrow) tell(REQUEST_ERROR, v, sizeof v); else tell(REQUEST_ERROR, &r, sizeof r);
    }
    void tell_error(uint64_t function, DWORD error, int32_t operation) {
        SocketResult r = { { function, error }, operation };
        DWORD v[] = { static_cast<DWORD>(function), error, static_cast<DWORD>(operation) };
        if (host->narrow) tell(REQUEST_ERROR, v, sizeof v); else tell(REQUEST_ERROR, &r, sizeof r);
    }
    void tell_text(DWORD status, const std::string &t) { if (callback && mask & status) { auto w = as<WCHAR>(t); auto size = static_cast<DWORD>((w.size() + 1) * 2); tell(status, w.c_str(), status == REDIRECTED ? static_cast<DWORD>(w.size()) : size, size); } }
    void gone() override { tell_handle(HANDLE_CLOSING, id); }
};
class Session final : public Object {};
class Connection final : public Object {
public:
    std::string server;
    uint16_t port = 0;
};

class Request final : public Object {
public:
    DWORD flags = 0;
    std::recursive_mutex working;
    std::atomic<bool> pending{false}, upgrade{false}, sent_once{false}, answered{false};
    std::string method, version;
    Url url;
    Headers headers;                                            // with `lock`
    std::shared_ptr<Exchange> exchange;                         // with `lock`

    std::shared_ptr<Exchange> current() { std::lock_guard g(lock); return exchange; }
    void stop() override {
        if (auto e = current()) e->cancel();
    }
    DWORD send(const void *data, DWORD n, uint64_t total) {
        std::shared_ptr<Exchange> e;
        {
            std::lock_guard g(lock);
            auto &o = options;
            auto set = o.s;
            set.follow = o.policy != 0 && !(o.disabled & 2);
            set.secure_to_plain = o.policy == 2;     // ALWAYS
            set.keep_alive = !(o.disabled & 8);
            set.authenticate = set.authenticate_proxy = !(o.disabled & 4);
            if (o.disabled & 1) set.jar = nullptr;
            set.revocation = o.enabled & 1;
            auto plain = [&](DWORD option) { auto i = o.plain.find(option); return i == o.plain.end() ? 0 : i->second; };
            set.port_in_service = plain(O_SPN) & 1;
            // Of HTTP/2 and 3 the first alone is there.
            set.http2 = plain(O_ENABLE_PROTOCOL) & 1;
            set.http2_required = plain(O_ENABLE_PROTOCOL) && plain(O_PROTOCOL_REQUIRED);
            set.http2_with_certificate = plain(O_HTTP2_CERTIFICATE);
            set.http2_queue = !plain(O_DISABLE_STREAM_QUEUE);
            set.http2_to_end = plain(O_STREAM_END);
            set.http2_keep_alive = plain(O_HTTP2_KEEP_ALIVE);
            e = std::make_shared<Exchange>(*this, set);
            e->method = method;
            e->version = version;
            e->url = url;
            e->headers = headers;
            // WinHttpSetCredentials' hold for one send alone.
            if (once) { o.s.has_user = false; o.s.scheme = 0; }
            if (once_proxy) { o.s.has_proxy_user = false; o.s.proxy_scheme = 0; }
            once = once_proxy = false;
            if (exchange) e->go_on(*exchange);
            exchange = e;
            if (upgrade) e->upgrade = Socket::new_key();
        }
        answered = false;
        sent_once = true;
        if (is_closed()) return CANCELLED;
        return e->send(data, n, total);
    }
    DWORD receive() {
        auto e = current();
        if (!e) return WRONG_STATE;
        DWORD r = e->receive();
        if (!r) answered = true;
        return r;
    }
    bool once = false, once_proxy = false;

    void resolving(const std::string &name) override { tell_text(RESOLVING, name); }
    void resolved(const std::string &name, const std::string &) override { tell_text(RESOLVED, name); }
    void connecting(const std::string &ip, uint16_t) override { tell_text(CONNECTING, ip); }
    void connected(const std::string &ip, uint16_t) override { tell_text(CONNECTED, ip); }
    void sending() override { tell(SENDING); }
    void sent(DWORD n) override { tell(SENT, &n, sizeof n); }
    void receiving() override { tell(RECEIVING); }
    void received(DWORD n) override { tell(RECEIVED, &n, sizeof n); }
    void closing() override { tell(CLOSING); }
    void closed() override { tell(CLOSED); }
    void redirect(const std::string &to) override { tell_text(REDIRECTED, to); }
    void intermediate(DWORD status) override { tell(INTERMEDIATE, &status, sizeof status); }
    void insecure(DWORD wrong) override { tell(INSECURE, &wrong, sizeof wrong); }
};
class SocketHandle final : public Object {
public:
    std::shared_ptr<Socket> socket;
    std::atomic<bool> sends{false}, receives{false};
    void stop() override { socket->cancel(); }
};
class Resolver final : public Object {
public:
    std::vector<Hop> found;                                     // with `lock`
    bool done = false;
    std::atomic<bool> pending{false};
};

template <class T> Use<T> find_handle(uint64_t h) { DWORD e; auto u = table.use<T>(h, e); if (!u) fail(e); return u; }

// Whether the next `n` bytes of an asynchronous request's answer, or its end, are here. Then WinHttpQueryDataAvailable and
// WinHttpReadData do their work before they return, as their documentation says they may, and programs count on it: God of War
// Ragnarök asks for as long as the number that it gets from the call itself is 0. A program that reads on in its notifications
// gets every other one from another thread, so that its stack doesn't fill up.
thread_local int inside = 0;
bool at_once(Use<Request> &r, DWORD n) {
    if (inside || r->pending || !r->working.try_lock()) return false;
    std::lock_guard g(r->working, std::adopt_lock);
    auto e = r->current();
    return e && !r->is_closed() && e->ready(n);
}

// Does an operation at once, or on another thread with a notification at its end. `done` tells of the success.
// `now`: at once for an asynchronous request too, with the notification before the call returns.
BOOL perform(Use<Request> &r, Function function, std::function<DWORD(Request &)> what, std::function<void(Request &)> done, bool now = false) {
    if (!r->async) {
        std::lock_guard g(r->working);
        return answer(what(*r));
    }
    if (r->pending.exchange(true)) return fail(WRONG_STATE);
    auto kept = std::make_shared<Use<Request>>(std::move(r));
    auto work = [kept, function, what, done] {
        auto &q = **kept;
        DWORD e;
        { std::lock_guard g(q.working); e = what(q); }
        q.pending = false;
        if (!e) done(q); else q.tell_error(function, e);
    };
    if (now) { inside++; work(); inside--; } else run(work);
    host->set_last_error(OK);
    return 1;
}
uint64_t created(const std::shared_ptr<Object> &made) {
    uint64_t h = table.add(made);
    made->tell_handle(HANDLE_CREATED, h);
    return h;
}

HANDLE WinHttpOpen(const WCHAR *agent, DWORD access, const WCHAR *proxy, const WCHAR *bypass, DWORD flags) {
    if (access == 2 || access > 4 || flags & ~FLAG_SECURE_DEFAULTS) { fail(BAD_PARAMETER); return 0; }
    if (access == 3 ? !proxy || !*proxy : proxy || bypass) { fail(BAD_PARAMETER); return 0; }
    auto s = std::make_shared<Session>();
    s->async = flags & FLAG_SECURE_DEFAULTS;
    s->only_new_tls = (flags & FLAG_SECURE_DEFAULTS) == FLAG_SECURE_DEFAULTS;
    auto &o = s->options.s;
    if (s->only_new_tls) o.protocols = 0x2800;                  // TLS 1.2 and 1.3
    o.agent = bytes(agent);
    o.jar = std::make_shared<Jar>(false);
    if (access == 1) o.proxy = { ProxyChoice::direct, "", "" };
    if (access == 3) o.proxy = { ProxyChoice::named, bytes(proxy), bytes(bypass) };
    if (!access) { std::lock_guard g(common_lock); o.proxy = default_proxy(); }
    return table.add(s);
}
HANDLE WinHttpConnect(HANDLE session, const WCHAR *server, WORD port, DWORD reserved) {
    auto s = find_handle<Session>(session);
    if (!s) return 0;
    if (!server || !*server || reserved) { fail(BAD_PARAMETER); return 0; }
    auto name = trim(bytes(server));
    if (name.find_first_of("/?#@ ") != std::string::npos) { fail(INVALID_URL); return 0; }
    auto c = std::make_shared<Connection>();
    c->take_over(s.shared());
    c->type = CONNECT;
    c->server = name.size() > 2 && name[0] == '[' ? name.substr(1, name.size() - 2) : name;
    c->port = port;
    return created(c);
}
HANDLE WinHttpOpenRequest(HANDLE connection, const WCHAR *verb, const WCHAR *object, const WCHAR *version, const WCHAR *referrer, const void *accept, DWORD flags) {
    auto c = find_handle<Connection>(connection);
    if (!c) return 0;
    if (flags & ~(FLAG_SECURE | FLAG_REFRESH | FLAG_ESCAPE_PERCENT | FLAG_ESCAPE_DISABLE | FLAG_ESCAPE_DISABLE_QUERY | 8)) { fail(BAD_PARAMETER); return 0; }
    auto r = std::make_shared<Request>();
    // The session's options as they are now, as a connection has none of its own.
    r->take_over(std::static_pointer_cast<Object>(c->parent));
    r->parent = c.shared();
    r->callback = c->callback.load();
    r->mask = c->mask.load();
    r->context = c->context.load();
    r->type = REQUEST;
    r->flags = flags;
    r->method = verb && *verb ? bytes(verb) : "GET";
    r->version = same(bytes(version), "HTTP/1.0") ? "HTTP/1.0" : "HTTP/1.1";
    r->url.scheme = flags & FLAG_SECURE ? "https" : "http";
    r->url.host = c->server;
    r->url.port = c->port ? c->port : flags & FLAG_SECURE ? 443 : 80;
    auto path = bytes(object);
    if (!(flags & FLAG_ESCAPE_DISABLE)) {
        size_t q = std::min(path.find('?'), path.size());
        path = escape(path.substr(0, q), flags & FLAG_ESCAPE_PERCENT) + (flags & FLAG_ESCAPE_DISABLE_QUERY ? path.substr(q) : escape(path.substr(q), flags & FLAG_ESCAPE_PERCENT));
    }
    r->url.path = path.empty() || path[0] != '/' ? "/" + path : path;
    std::string kinds;
    if (accept) for (size_t i = 0; auto *t = reinterpret_cast<const WCHAR *>(get_pointer(accept, i)); i++) kinds += (kinds.empty() ? "" : ", ") + bytes(t);
    if (!kinds.empty()) r->headers.push_back({ "Accept", kinds });
    if (referrer && *referrer) r->headers.push_back({ "Referer", bytes(referrer) });
    if (flags & FLAG_REFRESH) { r->headers.push_back({ "Pragma", "no-cache" }); r->headers.push_back({ "Cache-Control", "no-cache" }); }
    return created(r);
}
BOOL WinHttpCloseHandle(HANDLE h) {
    auto o = table.take(h);
    if (!o) return fail(BAD_HANDLE);
    o->close();
    host->set_last_error(OK);
    return 1;
}

BOOL WinHttpAddRequestHeaders(HANDLE request, const WCHAR *t, DWORD n, DWORD how) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    Headers more;
    if (!t || !n) return fail(BAD_PARAMETER);
    if (!parse(bytes(t, n == 0xFFFFFFFF ? length(t) : n), more)) return fail(BAD_PARAMETER);
    std::lock_guard g(r->lock);
    return answer(change(r->headers, more, how));
}
DWORD WinHttpAddRequestHeadersEx(HANDLE request, DWORD how, uint64_t flags, uint64_t extra, DWORD count, mbi::in<ExtendedHeader, mbi::times(4)> given) {
    const ExtendedHeader *list = given;
    DWORD e;
    auto r = table.use<Request>(request, e);
    if (!r) return e;
    if (!list || !count || flags & ~1ull || extra) return BAD_PARAMETER;
    Headers more;
    for (DWORD i = 0; i < count; i++) {
        if (!list[i].name || !list[i].value) return BAD_PARAMETER;
        auto text = [&](const void *t) { return flags & 1 ? bytes(static_cast<const WCHAR *>(t)) : bytes(static_cast<const char *>(t)); };
        more.push_back({ text(list[i].name), text(list[i].value) });
    }
    std::lock_guard g(r->lock);
    return change(r->headers, more, how);
}

BOOL WinHttpSendRequest(HANDLE request, const WCHAR *headers, DWORD headers_n, const void *data, DWORD n, DWORD total, uintptr_t context) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (r->pending) return fail(WRONG_STATE);
    if (headers && headers_n) {
        Headers more;
        if (!parse(bytes(headers, headers_n == 0xFFFFFFFF ? length(headers) : headers_n), more)) return fail(BAD_PARAMETER);
        std::lock_guard g(r->lock);
        for (auto &h : more) remove(r->headers, h.name);
        r->headers.insert(r->headers.end(), more.begin(), more.end());
    }
    if (context) r->context = context;
    if (!data) n = 0;
    uint64_t all = std::max(n, total);
    if (!total || total == n) { std::lock_guard g(r->lock); if (find(r->headers, "Content-Length") || has_token(r->headers, "Transfer-Encoding", "chunked")) all = n ? all : Exchange::UNKNOWN; }
    return perform(r, API_SEND, [=](Request &q) { return q.send(data, n, all); }, [=](Request &q) { q.tell_buffer(SENDREQUEST_COMPLETE, data, n); });
}
BOOL WinHttpWriteData(HANDLE request, const void *data, DWORD n, DWORD *put) {
    if (put) *put = 0;
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!data && n) return fail(BAD_PARAMETER);
    if (!r->async && !put) return fail(BAD_PARAMETER);
    if (!r->sent_once || r->upgrade) return fail(WRONG_STATE);
    return perform(r, API_WRITE, [=](Request &q) { DWORD e = q.current()->write(data, n); if (!e && !q.async && put) *put = n; return e; }, [=](Request &q) { q.tell(WRITE_COMPLETE, &n, sizeof n); });
}
BOOL WinHttpReceiveResponse(HANDLE request, void *reserved) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (reserved) return fail(BAD_PARAMETER);
    if (!r->sent_once || r->pending) return fail(WRONG_STATE);
    return perform(r, API_RECEIVE, [](Request &q) { return q.receive(); }, [](Request &q) { q.tell(HEADERS_AVAILABLE); });
}
BOOL WinHttpQueryDataAvailable(HANDLE request, DWORD *n) {
    if (n) *n = 0;
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!r->async && !n) return fail(BAD_PARAMETER);
    if (!r->answered || r->pending) return fail(WRONG_STATE);
    auto count = std::make_shared<DWORD>(0);
    bool now = !r->async || at_once(r, 1);
    return perform(r, API_QUERY, [=](Request &q) { DWORD e = q.current()->available(count.get()); if (n && now) *n = *count; return e; }, [=](Request &q) { q.tell(DATA_AVAILABLE, count.get(), sizeof(DWORD)); }, now);
}
DWORD read_data(uint64_t request, void *to, DWORD n, DWORD *got, bool fill) {
    if (got) *got = 0;
    DWORD e;
    auto r = table.use<Request>(request, e);
    if (!r) return e;
    if ((!to && n) || (!r->async && !got)) return BAD_PARAMETER;
    if (!r->answered || r->pending) return WRONG_STATE;
    auto count = std::make_shared<DWORD>(0);
    bool now = !r->async || at_once(r, fill ? n : std::min<DWORD>(n, 1));
    if (perform(r, API_READ, [=](Request &q) { DWORD x = q.current()->read(to, n, count.get(), fill); if (got && now) *got = *count; return x; }, [=](Request &q) { q.tell_buffer(READ_COMPLETE, to, *count); }, now)) return OK;
    return host->get_last_error();
}
BOOL WinHttpReadData(HANDLE request, void *to, DWORD n, DWORD *got) { return answer(read_data(request, to, n, got, true)); }
DWORD WinHttpReadDataEx(HANDLE request, void *to, DWORD n, DWORD *got, uint64_t flags, DWORD reserved, void *more) { return flags & ~1ull || reserved || more ? static_cast<DWORD>(BAD_PARAMETER) : read_data(request, to, n, got, flags & 1); }

BOOL WinHttpQueryHeaders(HANDLE request, DWORD level, const WCHAR *name, void *to, DWORD *size, DWORD *index) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!size || ((level & 0xFFFF) == 0xFFFF && !name)) return fail(BAD_PARAMETER);
    if (level & 0x02000000) return fail(HEADER_NOT_FOUND);      // trailers aren't kept
    auto custom = (level & 0xFFFF) == 0xFFFF ? bytes(name) : "";
    auto e = r->current();
    if (level & 0x80000000 && !e) {
        std::lock_guard g(r->lock);
        Asked a{ r->method, r->url.path, r->version, r->headers };
        return answer(query<WCHAR>(a, nullptr, level, custom, to, size, index));
    }
    if (!e || (!(level & 0x80000000) && !r->answered && !e->response)) return fail(WRONG_STATE);
    std::lock_guard g(e->lock);
    return answer(query<WCHAR>(e->asked, e->response.get(), level, custom, to, size, index));
}
DWORD WinHttpQueryHeadersEx(HANDLE request, DWORD level, uint64_t flags, uint32_t, DWORD *index, const void *name, void *to, DWORD *size, mbi::out<void *> list, DWORD *count) {
    DWORD error;
    auto r = table.use<Request>(request, error);
    if (!r) return error;
    constexpr DWORD OF_REQUEST = 0x80000000, AS_CAME = 0x01000000, TRAILERS = 0x02000000;
    DWORD what = level & 0xFFFF;
    if (flags || !size || !count || level & 0x68000000 || what == 18 || what == 19 || what == 20 || what == 22 || (what == 0xFFFF && (!name || !get_pointer(name)))) return BAD_PARAMETER;
    bool narrow = level & AS_CAME;
    auto e = r->current();
    if (!e) return WRONG_STATE;
    Headers found;
    {
        std::lock_guard g(e->lock);
        if (!(level & OF_REQUEST) && !e->response) return WRONG_STATE;
        auto &all = level & OF_REQUEST ? e->asked.headers : e->response->headers;
        if (level & TRAILERS) return HEADER_NOT_FOUND;
        if (what == 21) found = all;
        else {
            auto wanted = what == 0xFFFF ? narrow ? bytes(reinterpret_cast<const char *>(get_pointer(name))) : bytes(reinterpret_cast<const WCHAR *>(get_pointer(name))) : header_name(what);
            if (wanted.empty()) return INVALID_QUERY;
            auto *v = find(all, wanted, index ? *index : 0);
            if (!v) return HEADER_NOT_FOUND;
            found.push_back({ wanted, *v });
        }
    }
    // The array, then the texts.
    std::string texts;
    auto add = [&](const std::string &t) {
        size_t at = texts.size();
        if (narrow) texts.append(t.c_str(), t.size() + 1); else { auto w = as<WCHAR>(t); texts.append(reinterpret_cast<const char *>(w.c_str()), (w.size() + 1) * 2); }
        return at;
    };
    std::vector<std::pair<size_t, size_t>> places;
    for (auto &h : found) { size_t a = add(h.name); places.push_back({ a, add(h.value) }); }
    size_t head = found.size() * size_in_program<ExtendedHeader>(8);
    auto need = static_cast<DWORD>(head + texts.size());
    if (!to || *size < need) { *size = need; return SMALL; }
    std::vector<ExtendedHeader> out(found.size());
    auto *base = static_cast<char *>(to) + head;
    memcpy(base, texts.data(), texts.size());
    for (size_t i = 0; i < found.size(); i++) out[i] = { base + places[i].first, base + places[i].second };
    put_structures(out.data(), to, out.size());
    *size = need;
    *count = static_cast<DWORD>(found.size());
    if (list) *list = to;
    if (index && what != 21) ++*index;
    return OK;
}

uintptr_t WinHttpSetStatusCallback(HANDLE handle, uintptr_t f, DWORD mask, uintptr_t) {
    DWORD e;
    auto h = table.use<Object>(handle, e);
    if (!h) { fail(e); return INVALID_CALLBACK; }
    h->mask = mask;
    host->set_last_error(OK);
    return h->callback.exchange(f);
}
BOOL WinHttpSetTimeouts(HANDLE handle, int32_t resolve, int32_t connect, int32_t send, int32_t receive) {
    auto h = find_handle<Object>(handle);
    if (!h) return 0;
    if (h->type != SESSION && h->type != REQUEST) return fail(WRONG_TYPE);
    if (resolve < -1 || connect < -1 || send < -1 || receive < -1) return fail(BAD_PARAMETER);
    auto ms = [](int32_t t) { return t <= 0 ? FOREVER : static_cast<DWORD>(t); };
    std::lock_guard g(h->lock);
    h->options.resolve_timeout = static_cast<DWORD>(resolve);
    h->options.s.connect_timeout = ms(connect);
    h->options.s.send_timeout = ms(send);
    h->options.s.receive_timeout = ms(receive);
    return 1;
}
BOOL WinHttpSetCredentials(HANDLE request, DWORD target, DWORD scheme, const WCHAR *user, const WCHAR *pass, void *reserved) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    bool one = scheme && !(scheme & (scheme - 1)) && scheme <= NEGOTIATE;
    if (target > 1 || !one || reserved || (scheme & (BASIC | DIGEST) && (!user || !pass))) return fail(BAD_PARAMETER);
    if (r->pending) return fail(WRONG_STATE);
    std::lock_guard g(r->lock);
    auto &s = r->options.s;
    // Without a name the login would be that of the Mac's user, which no program gets.
    if (target) { s.proxy_user = bytes(user); s.proxy_pass = bytes(pass); s.has_proxy_user = user; s.proxy_scheme = scheme; r->once_proxy = true; }
    else { s.user = bytes(user); s.pass = bytes(pass); s.has_user = user; s.scheme = scheme; r->once = true; }
    return 1;
}
BOOL WinHttpQueryAuthSchemes(HANDLE request, DWORD *supported, DWORD *first, DWORD *target) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!supported || !first || !target) return fail(BAD_PARAMETER);
    auto e = r->current();
    std::shared_ptr<const Response> response;
    if (e) { std::lock_guard g(e->lock); response = e->response; }
    if (!response) return fail(WRONG_STATE);
    if (response->status != 401 && response->status != 407) return fail(INVALID_OPERATION);
    *supported = *first = 0;
    *target = response->status == 407;
    for (auto &c : challenges(response->headers, *target)) {
        DWORD n = scheme_number(c.scheme);
        *supported |= n;
        if (!*first) *first = n;
    }
    return *supported ? 1 : fail(INVALID_OPERATION);
}
BOOL WinHttpCheckPlatform() { return 1; }

// Options.
// Numbers that are kept and given back, and what they are at first.
const std::map<DWORD, DWORD> PLAIN = { { O_CONNECT_RETRIES, 5 }, { O_READ_BUFFER, 8192 }, { O_WRITE_BUFFER, 8192 }, { O_PRIORITY, 0 }, { O_CODEPAGE, 65001 }, { O_MAX_CONNECTIONS, 0xFFFFFFFF }, { O_MAX_CONNECTIONS_1_0, 0xFFFFFFFF },
    { O_AUTOLOGON, 0 }, { O_THREADS, 0 }, { O_PASSPORT, 0 }, { O_TRACING, 0 }, { O_MOST_CONTINUES, 10 }, { O_MOST_DRAINED, 1 << 20 }, { O_SPN, 0 }, { O_REJECT_USERPWD, 0 }, { O_GLOBAL_CREDENTIALS, 0 }, { O_RECEIVE_CONNECT_RESPONSE, 0 },
    { O_UNSAFE_HEADERS, 0 }, { O_NON_BLOCKING, 0 }, { O_SOCKET_IN, 32768 }, { O_SOCKET_OUT, 32768 }, { O_ENABLE_PROTOCOL, 0 }, { O_ENCODE_EXTRA, 0 }, { O_DISABLE_STREAM_QUEUE, 0 }, { O_FAST_FALLBACK, 0 },
    { O_NO_FALLBACK, 0 }, { O_PROTOCOL_REQUIRED, 0 }, { O_FAST_OPEN, 0 }, { O_FALSE_START, 0 }, { O_REVOCATION_OFFLINE, 0 }, { O_STREAM_END, 0 }, { O_HTTP2_CERTIFICATE, 0 },
    { O_HTTP2_KEEP_ALIVE, 0 } };
// 32-bit programs have it with its addresses at 4 or at 8, as their compiler packs it.
struct ConnectionInfo { DWORD size; alignas(8) uint8_t local[128], remote[128]; };
static_assert(sizeof(ProxyInfo) == 24 && sizeof(CertificateInfo) == 64 && sizeof(ConnectionInfo) == 264);

template <class T> DWORD put_value(const T &v, void *to, DWORD *size) {
    static_assert(!std::is_same_v<T, uint64_t>, "put_address knows how large one is");
    // What has pointers in it is a described structure.
    DWORD n = sizeof v;
    if constexpr (std::is_same_v<T, ProxyInfo>) n = size_in_program<T>(12);
    if constexpr (std::is_same_v<T, CertificateInfo>) n = size_in_program<T>(40);
    if (!to || *size < n) { *size = n; return SMALL; }
    if constexpr (mbi::structure_name<T> != nullptr) put_structures(&v, to); else memcpy(to, &v, n);
    *size = n;
    return OK;
}
DWORD put_address(uint64_t v, void *to, DWORD *size) {
    if (!to || *size < pointer_size()) { *size = pointer_size(); return SMALL; }
    put_pointer(v, to);
    *size = pointer_size();
    return OK;
}
ProxyInfo proxy_info(const ProxyChoice &p) {
    auto servers = p.servers, bypass = p.bypass;
    if (p.how == ProxyChoice::system) { auto mac = system_proxy(); servers = mac.servers; bypass = mac.bypass; }
    if (p.how == ProxyChoice::direct || servers.empty()) return { 1, nullptr, nullptr };
    return { 3, program_text<WCHAR>(servers), bypass.empty() ? nullptr : program_text<WCHAR>(bypass) };
}
DWORD query_option(uint64_t handle, DWORD option, void *to, DWORD *size) {
    if (!size) return BAD_PARAMETER;
    DWORD error = OK;
    Use<Object> h;
    if (handle) { h = table.use<Object>(handle, error); if (!h) return error; }
    else if (option == O_PROXY) {
        if (!to || *size < size_in_program<ProxyInfo>(12)) { *size = size_in_program<ProxyInfo>(12); return SMALL; }
        ProxyChoice p;
        { std::lock_guard g(common_lock); p = default_proxy(); }
        return put_value(proxy_info(p), to, size);
    } else if (option == O_EXTENDED_ERROR) return put_value(extended_error, to, size);
    else if (option == O_HTTP_VERSION) { struct { DWORD major, minor; } v = { 1, 1 }; return put_value(v, to, size); }
    else if (option != O_THREADS && option != O_TRACING) return BAD_HANDLE;
    Options now;
    if (h) { std::lock_guard g(h->lock); now = h->options; }
    auto *r = dynamic_cast<Request *>(h ? &*h : nullptr);
    auto e = r ? r->current() : nullptr;
    auto number = [&](DWORD v) { return put_value(v, to, size); };
    auto text = [&](const std::string &t) { return give<WCHAR>(t, to, size); };
    switch (option) {
        case O_CALLBACK: return put_address(h->callback.load(), to, size);
        case O_RESOLVE_TIMEOUT: return number(now.resolve_timeout);
        case O_CONNECT_TIMEOUT: return number(now.s.connect_timeout);
        case O_SEND_TIMEOUT: return number(now.s.send_timeout);
        case O_RECEIVE_TIMEOUT: return number(now.s.receive_timeout);
        case O_RESPONSE_TIMEOUT: return number(now.s.response_timeout);
        case O_HANDLE_TYPE: return number(h->type);
        case O_PARENT: return put_address(h->parent ? h->parent->id : 0, to, size);
        case O_EXTENDED_ERROR: return number(extended_error);
        case O_CONTEXT: return put_address(h->context.load(), to, size);
        case O_USER_AGENT: return text(now.s.agent);
        case O_USERNAME: return r ? text(now.s.user) : static_cast<DWORD>(WRONG_TYPE);
        case O_PASSWORD: return r ? text(now.s.pass) : static_cast<DWORD>(WRONG_TYPE);
        case O_PROXY_USERNAME: return r ? text(now.s.proxy_user) : static_cast<DWORD>(WRONG_TYPE);
        case O_PROXY_PASSWORD: return r ? text(now.s.proxy_pass) : static_cast<DWORD>(WRONG_TYPE);
        case O_PROXY: if (!to || *size < size_in_program<ProxyInfo>(12)) { *size = size_in_program<ProxyInfo>(12); return SMALL; } return put_value(proxy_info(now.s.proxy), to, size);
        case O_SECURITY_FLAGS: {
            if (!r) return WRONG_TYPE;
            DWORD v = now.s.ignore;
            if (e) { std::lock_guard g(e->lock); if (e->url.secure() && e->response) v |= 0x20000001; }
            return number(v);
        }
        case O_KEY_BITS: { if (!r) return WRONG_TYPE; if (!e) return WRONG_STATE; std::lock_guard g(e->lock); return number(static_cast<DWORD>(e->security.bits)); }
        case O_CERTIFICATE_STRUCT: case O_CERTIFICATE_CONTEXT: {
            if (!r) return WRONG_TYPE;
            Security s;
            if (e) { std::lock_guard g(e->lock); s = e->security; }
            auto &c = s.certificate;
            if (c.der.empty()) return WRONG_STATE;
            if (option == O_CERTIFICATE_CONTEXT) {
                if (!to || *size < pointer_size()) { *size = pointer_size(); return SMALL; }
                uint64_t p = certificate_context(c.der);
                return p ? put_address(p, to, size) : static_cast<DWORD>(INTERNAL);
            }
            if (!to || *size < size_in_program<CertificateInfo>(40)) { *size = size_in_program<CertificateInfo>(40); return SMALL; }
            return put_value(CertificateInfo{ file_time(c.until), file_time(c.from), program_text<WCHAR>(c.subject), program_text<WCHAR>(c.issuer), nullptr, nullptr, nullptr, static_cast<DWORD>(s.bits) }, to, size);
        }
        case O_URL: {
            if (!r) return WRONG_TYPE;
            Url u = r->url;
            if (e) { std::lock_guard g(e->lock); u = e->url; }
            return text(u.text());
        }
        case O_HTTP_VERSION: { struct { DWORD major, minor; } v = { 1, 1 }; return put_value(v, to, size); }
        case O_ENABLE: return number(now.enabled);
        case O_DISABLE: return number(now.disabled);
        case O_PROTOCOLS: return number(now.s.protocols ? now.s.protocols : 0x2800);
        case O_REDIRECT_POLICY: return number(now.policy);
        case O_MOST_REDIRECTS: return number(static_cast<DWORD>(now.s.most_redirects));
        case O_MOST_HEAD: return number(static_cast<DWORD>(now.s.most_head));
        case O_CONNECTION_INFO: {
            if (!r) return WRONG_TYPE;
            if (!e || !r->answered) return WRONG_STATE;
            bool packed = host->narrow && *size == sizeof(ConnectionInfo) - 4;
            if (!to || (*size < sizeof(ConnectionInfo) && !packed)) { *size = sizeof(ConnectionInfo); return SMALL; }
            ConnectionInfo i = {};
            i.size = sizeof i;
            std::lock_guard g(e->lock);
            socket_address(e->local, e->local_port, i.local);
            socket_address(e->remote, e->remote_port, i.remote);
            if (packed) { i.size = *size; memcpy(to, &i.size, 4); memcpy(static_cast<uint8_t *>(to) + 4, i.local, sizeof i.local + sizeof i.remote); return OK; }
            return put_value(i, to, size);
        }
        case O_IS_CONNECT_RESPONSE: { if (!r) return WRONG_TYPE; if (!e) return number(0); std::lock_guard g(e->lock); return number(e->url.secure() && e->response && e->response->status == 407); }
        case O_SERVER_SPN: case O_PROXY_SPN: {
            if (!r) return WRONG_TYPE;
            if (!e) return WRONG_STATE;
            std::lock_guard g(e->lock);
            auto &t = option == O_SERVER_SPN ? e->service : e->proxy_service;
            return t.empty() ? static_cast<DWORD>(WRONG_STATE) : text(t);
        }
        case O_ISSUERS: {
            if (!r) return WRONG_TYPE;
            if (!e) return WRONG_STATE;
            if (!to || *size < pointer_size()) { *size = pointer_size(); return SMALL; }
            std::lock_guard g(e->lock);
            if (!e->security.client_cert_asked) return WRONG_STATE;
            // SecPkgContext_IssuerListInfoEx: the place of a list and its length; the list has sizes and places. All in one piece.
            auto &all = e->security.issuers;
            size_t p = pointer_size(), n = 0;
            for (auto &i : all) n += i.size();
            auto *b = static_cast<char *>(program_memory(2 * p + 2 * p * all.size() + n));
            if (!b) return NO_MEMORY;
            auto *entry = b + 2 * p, *bytes = entry + 2 * p * all.size();
            put_pointer(reinterpret_cast<uint64_t>(entry), b);
            DWORD count = static_cast<DWORD>(all.size());
            memcpy(b + p, &count, 4);
            for (auto &i : all) {
                DWORD k = static_cast<DWORD>(i.size());
                memcpy(entry, &k, 4);
                put_pointer(reinterpret_cast<uint64_t>(bytes), entry + p);
                memcpy(bytes, i.data(), k);
                entry += 2 * p;
                bytes += k;
            }
            put_pointer(reinterpret_cast<uint64_t>(b), to);
            *size = pointer_size();
            return OK;
        }
        case O_CLOSE_TIMEOUT: return number(now.close_timeout);
        case O_KEEP_ALIVE: return number(now.keep_alive);
        case O_DECOMPRESSION: return number(now.s.decode == Settings::winhttp ? now.s.decode_kinds : 0);
        case O_PROTOCOL_USED: case O_RESET_CODE: {
            if (!r) return WRONG_TYPE;
            if (!e) return option == O_RESET_CODE ? WRONG_STATE : number(0);
            std::lock_guard g(e->lock);
            return number(option == O_RESET_CODE ? e->reset_code : e->http2 ? 1 : 0);
        }
        case O_CLIENT_CERT: case O_UPGRADE: case O_EXPIRE: case O_GROUP: case O_MATCH_GROUP: case O_UNLOAD_EVENT: return BAD_PARAMETER;
        default: {
            auto i = PLAIN.find(option);
            if (i == PLAIN.end()) return INVALID_OPTION;
            auto k = now.plain.find(option);
            return number(k == now.plain.end() ? i->second : k->second);
        }
    }
}
BOOL WinHttpQueryOption(HANDLE h, DWORD o, void *t, DWORD *n) { return answer(query_option(h, o, t, n)); }

DWORD set_option(uint64_t handle, DWORD option, const void *from, DWORD size) {
    DWORD error = OK, v = 0;
    Use<Object> h;
    auto number = [&](DWORD &to) -> DWORD {
        if (!from || size < 4) return BAD_PARAMETER;
        memcpy(&to, from, 4);
        return OK;
    };
    if (handle) { h = table.use<Object>(handle, error); if (!h) return error; }
    else {
        // The process' own: its proxy, version, threads and tracing.
        if (option == O_HTTP_VERSION) return from && size == 8 ? OK : BAD_PARAMETER;
        if (option == O_THREADS || option == O_TRACING) return number(v);
        if (option != O_PROXY) return BAD_HANDLE;
    }
    std::lock_guard g(h ? h->lock : common_lock);
    auto *r = dynamic_cast<Request *>(h ? &*h : nullptr);
    auto choice = [&](ProxyChoice &to) -> DWORD {
        if (!from || size < size_in_program<ProxyInfo>(12)) return BAD_PARAMETER;
        Given<ProxyInfo> p(const_cast<void *>(from));
        if (p->access == 1) to = { ProxyChoice::direct, "", "" };
        else if (p->access == 3 && p->proxy) to = { ProxyChoice::named, bytes(p->proxy), bytes(p->bypass) };
        else if (!p->access || p->access == 4) to = {};
        else return BAD_PARAMETER;
        return OK;
    };
    if (!h) return choice(default_proxy());
    auto &now = h->options;
    if (option == O_CONTEXT) {
        if (!from || size < pointer_size()) return BAD_PARAMETER;
        h->context = get_pointer(from);
        return OK;
    }
    if (h->type == CONNECT) return WRONG_TYPE;
    auto text = [&] { std::u16string t; for (DWORD i = 0; from && i < size && static_cast<const WCHAR *>(from)[i]; i++) t += static_cast<const WCHAR *>(from)[i]; return bytes(t.c_str()); };
    bool idle = !r || !r->sent_once;
    switch (option) {
        case O_RESOLVE_TIMEOUT: return number(now.resolve_timeout);
        case O_CONNECT_TIMEOUT: return number(now.s.connect_timeout);
        case O_SEND_TIMEOUT: return number(now.s.send_timeout);
        case O_RECEIVE_TIMEOUT: return number(now.s.receive_timeout);
        case O_RESPONSE_TIMEOUT: return number(now.s.response_timeout);
        case O_USER_AGENT: now.s.agent = text(); return OK;
        case O_USERNAME: if (!r) return WRONG_TYPE; now.s.user = text(); now.s.has_user = true; return OK;
        case O_PASSWORD: if (!r) return WRONG_TYPE; now.s.pass = text(); return OK;
        case O_PROXY_USERNAME: if (!r) return WRONG_TYPE; now.s.proxy_user = text(); now.s.has_proxy_user = true; return OK;
        case O_PROXY_PASSWORD: if (!r) return WRONG_TYPE; now.s.proxy_pass = text(); return OK;
        case O_PROXY: return choice(now.s.proxy);
        case O_SECURITY_FLAGS: if (!r) return WRONG_TYPE; if ((error = number(v))) return error; if (v & ~IGNORE_ALL) return BAD_PARAMETER; now.s.ignore = v; return OK;
        case O_DISABLE: if (!r) return WRONG_TYPE; if ((error = number(v))) return error; if (v & ~15u) return BAD_PARAMETER; if (!idle) return WRONG_STATE; now.disabled = v; return OK;
        case O_ENABLE: if ((error = number(v))) return error; if (v & ~3u) return BAD_PARAMETER; now.enabled = v; return OK;
        case O_PROTOCOLS:
            if (h->type != SESSION && !r) return WRONG_TYPE;
            if ((error = number(v))) return error;
            if (v & ~0x2AA8u) return BAD_PARAMETER;             // SSL 2 and 3, TLS 1.0 to 1.3
            if (h->only_new_tls && v & ~0x2800u) return ACCESS_DENIED;
            if (v && !(v & 0x2A80)) return NOT_SUPPORTED;       // the Mac has no SSL 2 or 3
            now.s.protocols = v;
            return OK;
        case O_REDIRECT_POLICY: if ((error = number(v))) return error; if (v > 2) return BAD_PARAMETER; now.policy = v; return OK;
        case O_MOST_REDIRECTS: if ((error = number(v))) return error; now.s.most_redirects = static_cast<int>(std::min(v, 1000u)); return OK;
        case O_MOST_HEAD: if ((error = number(v))) return error; now.s.most_head = v; return OK;
        case O_CLIENT_CERT:
            if (!r) return WRONG_TYPE;
            now.s.client = {};
            if (!from) now.s.client.none = true;                // WINHTTP_NO_CLIENT_CERT_CONTEXT
            else if (size != size_in_program<Context>(20)) return BAD_PARAMETER;
            else now.s.client = client_certificate(from);
            return OK;
        case O_UPGRADE: if (!r) return WRONG_TYPE; if (from || size) return BAD_PARAMETER; if (!idle) return WRONG_STATE; r->upgrade = true; return OK;
        case O_CLOSE_TIMEOUT: return number(now.close_timeout);
        case O_KEEP_ALIVE: if ((error = number(v))) return error; if (v < 15000) return BAD_PARAMETER; now.keep_alive = v; return OK;
        case O_DECOMPRESSION: if ((error = number(v))) return error; if (v & ~3u) return BAD_PARAMETER; if (!idle) return WRONG_STATE; now.s.decode = v ? Settings::winhttp : Settings::no; now.s.decode_kinds = v; return OK;
        case O_EXPIRE: if (!r) return WRONG_TYPE; now.disabled |= 8; return OK;
        case O_GROUP: if (!r) return WRONG_TYPE; if (!from || size != sizeof(GUID)) return BAD_PARAMETER; now.s.group.assign(static_cast<const char *>(from), size); return OK;
        case O_MATCH_GROUP: {
            if (!r) return WRONG_TYPE;
            // 32-bit programs have it with its flags at 16 too.
            if (!from || size != 24) return BAD_PARAMETER;
            uint64_t flags;
            memcpy(&flags, static_cast<const char *>(from) + 16, 8);
            if (flags & ~1ull) return BAD_PARAMETER;
            now.s.match.assign(static_cast<const char *>(from), 16);
            now.s.marked = flags & 1;
            return OK;
        }
        case O_UNLOAD_EVENT: return h->type == SESSION ? NOT_SUPPORTED : static_cast<DWORD>(WRONG_TYPE);
        case O_CALLBACK: case O_HANDLE_TYPE: case O_PARENT: case O_EXTENDED_ERROR: case O_CERTIFICATE_STRUCT: case O_URL: case O_KEY_BITS: case O_CERTIFICATE_CONTEXT: case O_CONNECTION_INFO: case O_IS_CONNECT_RESPONSE:
        case O_SERVER_SPN: case O_PROXY_SPN: case O_ISSUERS: case O_PROTOCOL_USED: case O_RESET_CODE: return NOT_SETTABLE;
        case O_HTTP_VERSION: return BAD_PARAMETER;
        default:
            if (!PLAIN.count(option)) return INVALID_OPTION;
            if ((error = number(v))) return error;
            if ((option == O_ENABLE_PROTOCOL && v & ~3u) || (option == O_HTTP2_KEEP_ALIVE && v < 5000)) return BAD_PARAMETER;
            now.plain[option] = v;
            return OK;
    }
}
BOOL WinHttpSetOption(HANDLE h, DWORD o, const void *t, DWORD n) { return answer(set_option(h, o, t, n)); }

BOOL WinHttpCrackUrl(const WCHAR *u, DWORD n, DWORD f, mbi::io<ComponentsW> c) { return answer(crack(u, n, f, c.to, true)); }
BOOL WinHttpCreateUrl(const ComponentsW *c, DWORD f, WCHAR *t, DWORD *n) { return answer(create(c, f, t, n, true)); }
BOOL WinHttpTimeFromSystemTime(const SYSTEMTIME *t, WCHAR *to) {
    if (!t || !to) return fail(BAD_PARAMETER);
    auto s = http_date(*t);
    if (s.empty()) return fail(BAD_PARAMETER);
    DWORD n = 62;                                               // WINHTTP_TIME_FORMAT_BUFSIZE
    return answer(give<WCHAR>(s, to, &n));
}
BOOL WinHttpTimeToSystemTime(const WCHAR *t, SYSTEMTIME *to) { return !t || !to || !parse_date(bytes(t), *to) ? fail(BAD_PARAMETER) : 1; }

// Proxies.
static_assert(sizeof(AutoProxy) == 32 && sizeof(IeProxy) == 32 && sizeof(ResultEntry) == 32 && sizeof(ProxyResult) == 16);
DWORD proxy_of(const WCHAR *url, const AutoProxy *o, std::vector<Hop> &out) {
    Url u;
    if (!url || !o || !(o->flags & (1 | 2 | 0x700)) || (o->flags & 2 && (!o->script || !*o->script)) || (o->flags & 1 && !(o->detect & 3))) return BAD_PARAMETER;
    if (!parse(bytes(url), u)) return INVALID_URL;
    auto mac = system_proxy();
    DWORD error = AUTODETECTION_FAILED;
    std::string script = o->flags & 2 ? bytes(o->script) : mac.script;
    if (!script.empty()) {
        auto kind = lower(script.substr(0, 5));
        if (!kind.starts_with("http:") && !kind.starts_with("https") && !(kind == "file:" && !(o->flags & 2))) return BAD_SCHEME;
        if (!(error = run_proxy_script(script, u, out))) return OK;
    }
    // The Mac's own detection, or its fixed proxies.
    if ((o->flags & 1 && mac.detect) || o->flags & 0x700) { out = hops({}, u); return OK; }
    return error;
}
std::string proxy_text(const std::vector<Hop> &list) {
    std::string t;
    for (auto &h : list) if (h.kind != Hop::direct) t += (t.empty() ? "" : ";") + std::string(h.kind == Hop::socks ? "socks=" : "") + h.host + ":" + std::to_string(h.port);
    return t;
}
BOOL WinHttpGetProxyForUrl(HANDLE session, const WCHAR *url, const AutoProxy *o, mbi::out<ProxyInfo> out) {
    auto s = find_handle<Session>(session);
    if (!s) return 0;
    if (!out) return fail(BAD_PARAMETER);
    std::vector<Hop> found;
    if (DWORD e = proxy_of(url, o, found)) return fail(e);
    auto t = proxy_text(found);
    *out = t.empty() ? ProxyInfo{ 1, nullptr, nullptr } : ProxyInfo{ 3, program_text<WCHAR>(t), nullptr };
    return 1;
}
DWORD WinHttpCreateProxyResolver(HANDLE session, mbi::out<HANDLE> out) {
    DWORD e;
    auto s = table.use<Session>(session, e);
    if (!s) return e;
    if (!out) return BAD_PARAMETER;
    if (!s->async) return WRONG_TYPE;
    auto r = std::make_shared<Resolver>();
    r->take_over(s.shared());
    r->type = RESOLVER;
    *out = created(r);
    return OK;
}
DWORD WinHttpGetProxyForUrlEx(HANDLE resolver, const WCHAR *url, const AutoProxy *o, uintptr_t context) {
    DWORD e;
    auto r = table.use<Resolver>(resolver, e);
    if (!r) return e;
    if (!url || !o) return BAD_PARAMETER;
    if (r->pending.exchange(true)) return WRONG_STATE;
    r->context = context;
    auto kept = std::make_shared<Use<Resolver>>(std::move(r));
    std::u16string u = url, script = o->flags & 2 && o->script ? o->script : u"";
    AutoProxy copy = *o;
    run([=] {
        auto &q = **kept;
        auto now = copy;
        now.script = script.c_str();
        std::vector<Hop> found;
        DWORD error = proxy_of(u.c_str(), &now, found);
        if (q.is_closed()) error = CANCELLED;
        { std::lock_guard g(q.lock); q.found = found; q.done = !error; }
        q.pending = false;
        if (!error) { q.tell(PROXY_COMPLETE); return; }
        q.tell_error(API_PROXY, error);
    });
    return IO_PENDING;
}
DWORD WinHttpGetProxyResult(HANDLE resolver, mbi::out<ProxyResult> out) {
    DWORD e;
    auto r = table.use<Resolver>(resolver, e);
    if (!r) return e;
    if (!out) return BAD_PARAMETER;
    std::lock_guard g(r->lock);
    if (!r->done) return WRONG_STATE;
    // One block, that WinHttpFreeProxyResult frees.
    size_t head = r->found.size() * size_in_program<ResultEntry>(20), n = head;
    for (auto &h : r->found) n += (h.host.size() + 1) * 2;
    auto *block = static_cast<uint8_t *>(program_memory(n + 1));
    if (!block) return NO_MEMORY;
    std::vector<ResultEntry> list(r->found.size());
    auto *text = reinterpret_cast<WCHAR *>(block + head);
    for (size_t i = 0; i < r->found.size(); i++) {
        auto &h = r->found[i];
        if (h.kind == Hop::direct) continue;
        auto w = as<WCHAR>(h.host);
        std::copy_n(w.c_str(), w.size() + 1, text);
        list[i] = { 1, 0, h.kind == Hop::socks ? 4 : 1, text, h.port };
        text += w.size() + 1;
    }
    put_structures(list.data(), block, list.size());
    *out = { static_cast<DWORD>(r->found.size()), block };
    return OK;
}
void WinHttpFreeProxyResult(mbi::io<ProxyResult> r) { if (r) { free_program_memory(r->entries); *r = {}; } }
DWORD WinHttpResetAutoProxy(HANDLE session, DWORD) { DWORD e; auto s = table.use<Session>(session, e); return s ? static_cast<DWORD>(OK) : e; }
BOOL WinHttpDetectAutoProxyConfigUrl(DWORD flags, mbi::out<WCHAR *> out) {
    if (!out || !flags || flags & ~3u) return fail(BAD_PARAMETER);
    *out = nullptr;
    auto script = system_proxy().script;
    if (script.empty()) return fail(AUTODETECTION_FAILED);
    *out = program_text<WCHAR>(script);
    return 1;
}
BOOL WinHttpGetIEProxyConfigForCurrentUser(mbi::out<IeProxy> out) {
    if (!out) return fail(BAD_PARAMETER);
    auto p = system_proxy();
    auto text = [](const std::string &t) { return t.empty() ? nullptr : program_text<WCHAR>(t); };
    *out = { p.detect, text(p.script), text(p.servers), text(p.bypass) };
    return 1;
}
BOOL WinHttpGetDefaultProxyConfiguration(mbi::out<ProxyInfo> out) {
    if (!out) return fail(BAD_PARAMETER);
    ProxyChoice p;
    { std::lock_guard g(common_lock); p = default_proxy(); }
    *out = proxy_info(p);
    return 1;
}
BOOL WinHttpSetDefaultProxyConfiguration(const ProxyInfo *p) {
    if (!p || (p->access != 1 && p->access != 3) || (p->access == 3 && (!p->proxy || !*p->proxy)) || (p->access == 1 && (p->proxy || p->bypass))) return fail(BAD_PARAMETER);
    std::lock_guard g(common_lock);
    default_proxy() = p->access == 1 ? ProxyChoice{ ProxyChoice::direct, "", "" } : ProxyChoice{ ProxyChoice::named, bytes(p->proxy), bytes(p->bypass) };
    return 1;
}

// Connections. A program may mark them, and ask for how many there are.
struct MatchGroup { GUID group; uint64_t flags; };              // 1: no connection that isn't marked
static_assert(sizeof(ConnectionGroup) == 20 && sizeof(MatchGroup) == 24 && sizeof(HostGroups) == 24 && sizeof(GroupsResult) == 16);
DWORD WinHttpQueryConnectionGroup(HANDLE handle, const GUID *group, uint64_t flags, mbi::out<void *> out) {
    DWORD e;
    auto h = table.use<Object>(handle, e);
    if (!h) return e;
    if (!out || flags & ~1ull) return BAD_PARAMETER;
    *out = nullptr;
    std::string name;
    uint16_t port;
    bool secure;
    if (auto *r = dynamic_cast<Request *>(&*h)) { std::lock_guard g(r->lock); name = r->url.host; port = r->url.port; secure = r->url.secure(); }
    else if (auto *c = dynamic_cast<Connection *>(&*h)) { name = c->server; secure = !(flags & 1); port = c->port ? c->port : secure ? 443 : 80; }
    else return WRONG_TYPE;
    std::vector<ConnectionGroup> list;
    for (auto &[id, n] : groups(name, port, secure)) {
        ConnectionGroup one = { n, {} };
        if (!id.empty()) memcpy(&one.group, id.data(), sizeof one.group);
        if (!group || one.group == *group) list.push_back(one);
    }
    // One block, that WinHttpFreeQueryConnectionGroupResult frees: the result, the host, its groups and its name.
    size_t head = size_in_program<GroupsResult>(8), host_n = size_in_program<HostGroups>(12), groups_n = list.size() * sizeof(ConnectionGroup);
    auto w = as<WCHAR>(name);
    auto *block = static_cast<uint8_t *>(program_memory(head + host_n + groups_n + (w.size() + 1) * 2));
    if (!block) return NO_MEMORY;
    auto *at_groups = block + head + host_n;
    if (!list.empty()) memcpy(at_groups, list.data(), groups_n);
    memcpy(at_groups + groups_n, w.c_str(), (w.size() + 1) * 2);
    HostGroups one = { reinterpret_cast<WCHAR *>(at_groups + groups_n), static_cast<DWORD>(list.size()), at_groups };
    put_structures(&one, block + head);
    GroupsResult r = { list.empty() ? 0u : 1u, list.empty() ? nullptr : block + head };
    put_structures(&r, block);
    *out = block;
    return OK;
}
void WinHttpFreeQueryConnectionGroupResult(void *r) { free_program_memory(r); }

// Changes of the Mac's proxies. The version is another after each.
std::atomic<DWORD> proxy_version{1};
struct Registration { uint64_t function, context, flags; };
std::map<uint64_t, Registration> &registrations() { static auto *r = new std::map<uint64_t, Registration>; return *r; }    // with common_lock
void watch_proxies() {
    static std::once_flag once;
    std::call_once(once, [] {
        int token;
        notify_register_dispatch("com.apple.system.config.proxy_change", &token, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^(int) {
            proxy_version++;
            run([] {
                std::vector<Registration> all;
                { std::lock_guard g(common_lock); for (auto &[id, r] : registrations()) all.push_back(r); }
                for (auto &r : all) { uint64_t v[] = { r.flags, r.context }; host->call_program(r.function, "vLZ", v); }
            });
        });
    });
}
DWORD WinHttpGetProxySettingsVersion(HANDLE session, DWORD *version) {
    DWORD e;
    auto s = table.use<Session>(session, e);
    if (!s) return e;
    if (!version) return BAD_PARAMETER;
    watch_proxies();
    *version = proxy_version;
    return OK;
}
DWORD WinHttpRegisterProxyChangeNotification(uint64_t flags, uintptr_t function, uintptr_t context, mbi::out<HANDLE> out) {
    if (!function || !out || !flags || flags & ~1ull) return BAD_PARAMETER;
    watch_proxies();
    static uint64_t next = 0x1DE0000;
    std::lock_guard g(common_lock);
    registrations()[next += 4] = { function, context, flags };
    *out = next;
    return OK;
}
DWORD WinHttpUnregisterProxyChangeNotification(HANDLE registration) {
    std::lock_guard g(common_lock);
    return registrations().erase(registration) ? OK : BAD_PARAMETER;
}

// WebSockets. These functions give their error instead of setting it.
HANDLE WinHttpWebSocketCompleteUpgrade(HANDLE request, uintptr_t context) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    auto e = r->current();
    std::shared_ptr<Wire> wire;
    if (r->upgrade && r->answered && e && e->response->status == 101) wire = e->take_wire();
    if (!wire) { fail(WRONG_STATE); return 0; }
    auto w = std::make_shared<SocketHandle>();
    w->take_over(r.shared());
    w->type = WEBSOCKET;
    w->context = context;
    w->socket = std::make_shared<Socket>(wire, w->options.keep_alive);
    w->socket->start();
    return created(w);
}
// As documented a shutdown or a close fails while a send is pending.
enum Operation : int32_t { SEND_OPERATION, RECEIVE_OPERATION, CLOSE_OPERATION, SHUTDOWN_OPERATION };
// `what` says also what is told of its success.
struct Told { DWORD status; SocketStatus info; bool has_info; };
DWORD perform(Use<SocketHandle> &w, std::atomic<bool> SocketHandle::*busy, Operation operation, uint64_t function, std::function<DWORD(SocketHandle &, Told &)> what) {
    if (!w->async) { Told t = {}; return what(*w, t); }
    if (busy ? ((*w).*busy).exchange(true) : w->sends.load()) return INVALID_OPERATION;
    auto kept = std::make_shared<Use<SocketHandle>>(std::move(w));
    run([=] {
        auto &q = **kept;
        Told t = {};
        DWORD e = what(q, t);
        if (busy) q.*busy = false;
        if (!e) { q.tell(t.status, t.has_info ? &t.info : nullptr, t.has_info ? sizeof t.info : 0); return; }
        q.tell_error(function, e, operation);
    });
    return OK;
}
DWORD WinHttpWebSocketSend(HANDLE socket, int32_t kind, const void *data, DWORD n) {
    DWORD e;
    auto w = table.use<SocketHandle>(socket, e);
    if (!w) return e;
    if (kind < 0 || kind > 3 || (!data && n)) return BAD_PARAMETER;
    return perform(w, &SocketHandle::sends, SEND_OPERATION, API_WRITE, [=](SocketHandle &q, Told &t) { t = { WRITE_COMPLETE, { n, kind }, true }; return q.socket->send(static_cast<Socket::Kind>(kind), data, n, q.options.s.send_timeout); });
}
DWORD WinHttpWebSocketReceive(HANDLE socket, void *to, DWORD n, DWORD *got, int32_t *kind) {
    if (got) *got = 0;
    DWORD e;
    auto w = table.use<SocketHandle>(socket, e);
    if (!w) return e;
    if (!to || !n || (!w->async && (!got || !kind))) return BAD_PARAMETER;
    bool async = w->async;
    return perform(w, &SocketHandle::receives, RECEIVE_OPERATION, API_READ, [=](SocketHandle &q, Told &t) {
        Socket::Kind k = Socket::binary;
        DWORD count = 0, x = q.socket->receive(to, n, &count, &k, q.options.s.receive_timeout);
        t = { READ_COMPLETE, { count, k }, true };
        if (!async && !x) { *got = count; *kind = k; }
        return x;
    });
}
bool status_may_be(WORD status, const void *reason, DWORD n) { return n <= 123 && (reason || !n) && status >= 1000 && status < 5000; }
DWORD WinHttpWebSocketShutdown(HANDLE socket, WORD status, const void *reason, DWORD n) {
    DWORD e;
    auto w = table.use<SocketHandle>(socket, e);
    if (!w) return e;
    if (!status_may_be(status, reason, n)) return BAD_PARAMETER;
    std::string why(static_cast<const char *>(reason), n);
    return perform(w, nullptr, SHUTDOWN_OPERATION, API_WRITE, [=](SocketHandle &q, Told &t) { t.status = SHUTDOWN_COMPLETE; return q.socket->shut(status, why); });
}
DWORD WinHttpWebSocketClose(HANDLE socket, WORD status, const void *reason, DWORD n) {
    DWORD e;
    auto w = table.use<SocketHandle>(socket, e);
    if (!w) return e;
    if (!status_may_be(status, reason, n)) return BAD_PARAMETER;
    std::string why(static_cast<const char *>(reason), n);
    return perform(w, nullptr, CLOSE_OPERATION, API_WRITE, [=](SocketHandle &q, Told &t) { t.status = CLOSE_COMPLETE; return q.socket->close(status, why, q.options.close_timeout); });
}
DWORD WinHttpWebSocketQueryCloseStatus(HANDLE socket, WORD *status, void *reason, DWORD room, DWORD *used) {
    DWORD e;
    auto w = table.use<SocketHandle>(socket, e);
    if (!w) return e;
    if (!status || !used || (!reason && room)) return BAD_PARAMETER;
    uint16_t s;
    std::string why;
    if (!w->socket->closed(&s, &why)) return INVALID_OPERATION;
    *status = s;
    *used = static_cast<DWORD>(why.size());
    if (room < why.size()) return SMALL;
    if (reason) memcpy(reason, why.data(), why.size());
    return OK;
}

// What Mast has nothing for.
// With as many arguments as each function has, which 32-bit programs need.
template <class... T> DWORD nothing(T...) { return NOT_SUPPORTED; }
void free_nothing(void *) {}
DWORD free_nothing_of(int32_t, void *) { return OK; }

} // namespace

std::vector<mbi_export> winhttp_exports() {
#undef ONE
#define ONE(name) MBI_EXPORT(name, name)
#define NOTHING(name, ...) MBI_EXPORT(name, (nothing<__VA_ARGS__>))
    using P = void *;
    return {
        ONE(WinHttpOpen), ONE(WinHttpConnect), ONE(WinHttpOpenRequest), ONE(WinHttpCloseHandle), ONE(WinHttpAddRequestHeaders), ONE(WinHttpAddRequestHeadersEx), ONE(WinHttpSendRequest), ONE(WinHttpWriteData),
        ONE(WinHttpReceiveResponse), ONE(WinHttpQueryHeaders), ONE(WinHttpQueryHeadersEx), ONE(WinHttpQueryDataAvailable), ONE(WinHttpReadData), ONE(WinHttpReadDataEx), ONE(WinHttpSetStatusCallback),
        ONE(WinHttpSetTimeouts), ONE(WinHttpSetCredentials), ONE(WinHttpQueryAuthSchemes), ONE(WinHttpCheckPlatform), ONE(WinHttpQueryOption), ONE(WinHttpSetOption), ONE(WinHttpCrackUrl), ONE(WinHttpCreateUrl),
        ONE(WinHttpTimeFromSystemTime), ONE(WinHttpTimeToSystemTime), ONE(WinHttpGetProxyForUrl), ONE(WinHttpCreateProxyResolver), ONE(WinHttpGetProxyForUrlEx), ONE(WinHttpGetProxyResult), ONE(WinHttpFreeProxyResult),
        ONE(WinHttpResetAutoProxy), ONE(WinHttpDetectAutoProxyConfigUrl), ONE(WinHttpGetIEProxyConfigForCurrentUser), ONE(WinHttpGetDefaultProxyConfiguration), ONE(WinHttpSetDefaultProxyConfiguration),
        ONE(WinHttpWebSocketCompleteUpgrade), ONE(WinHttpWebSocketSend), ONE(WinHttpWebSocketReceive), ONE(WinHttpWebSocketShutdown), ONE(WinHttpWebSocketClose), ONE(WinHttpWebSocketQueryCloseStatus),
        NOTHING(WinHttpGetProxyForUrlEx2, HANDLE, P, P, DWORD, P, uintptr_t), NOTHING(WinHttpGetProxyResultEx, HANDLE, P), NOTHING(WinHttpGetProxySettingsEx, HANDLE, int32_t, P, uintptr_t), NOTHING(WinHttpGetProxySettingsResultEx, HANDLE, P), NOTHING(WinHttpReadProxySettings, HANDLE, P, BOOL, BOOL, P, P, P),
        NOTHING(WinHttpWriteProxySettings, HANDLE, BOOL, P), NOTHING(WinHttpSetProxySettingsPerUser, BOOL), ONE(WinHttpGetProxySettingsVersion), ONE(WinHttpRegisterProxyChangeNotification), ONE(WinHttpUnregisterProxyChangeNotification), ONE(WinHttpQueryConnectionGroup),
        NOTHING(WinHttpConnectionDeletePolicyEntries, HANDLE, int32_t), NOTHING(WinHttpConnectionDeletePolicyEntriesByAppSid, HANDLE, DWORD, P), NOTHING(WinHttpConnectionDeleteProxyInfo, P, int32_t), NOTHING(WinHttpConnectionSetPolicyEntries, HANDLE, int32_t, P),
        NOTHING(WinHttpConnectionSetProxyInfo, P, int32_t, P), NOTHING(WinHttpConnectionUpdateIfIndexTable, HANDLE, P),
        MBI_EXPORT(WinHttpFreeProxyResultEx, free_nothing), MBI_EXPORT(WinHttpFreeProxySettings, free_nothing), MBI_EXPORT(WinHttpFreeProxySettingsEx, free_nothing_of), ONE(WinHttpFreeQueryConnectionGroupResult),
    };
}

std::vector<mbi_structure> winhttp_structures() {
    return { mbi::structure<ExtendedHeader>, mbi::structure<ProxyInfo>, mbi::structure<CertificateInfo>, mbi::structure<AutoProxy>, mbi::structure<IeProxy>, mbi::structure<ResultEntry>, mbi::structure<ProxyResult>, mbi::structure<HostGroups>, mbi::structure<GroupsResult> };
}

} // namespace net
