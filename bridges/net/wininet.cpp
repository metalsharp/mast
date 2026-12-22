// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// wininet.dll: sessions, connections and HTTP requests, their options, and cookies, from Microsoft's documentation.
//
// Nothing is cached, so every request goes to the server, and flags about the cache only make headers. A redirect from
// http to https is followed as Windows does since it stopped warning of it; one from https to http needs
// INTERNET_FLAG_IGNORE_REDIRECT_TO_HTTP. FTP and Gopher aren't here, see cache.cpp.
#include <algorithm>
#include <cstring>
#include <ctime>
#include "handles.hpp"

namespace net {
template <class C> struct Buffers { DWORD size; void *next; const C *headers; DWORD headers_n, headers_total; void *buffer; DWORD buffer_n, buffer_total, offset_low, offset_high; };
template <class C> struct CertificateInfo { FILETIME until, from; C *subject, *issuer, *protocol, *signature, *cipher; DWORD bits; };
template <class C> struct ProxyInfo { DWORD access; const C *proxy, *bypass; };
template <class C> struct ConnOption { DWORD option; union { DWORD number; C *text; FILETIME time; }; };
template <class C> struct ConnOptions { DWORD size; const C *connection; DWORD count, error; void *list; };
struct COOKIE2 { WCHAR *name, *value, *domain, *path; DWORD flags; FILETIME expires; BOOL has_expires; };
} // namespace net
using InternetBuffersA = net::Buffers<char>;
using InternetBuffersW = net::Buffers<WCHAR>;
using InternetCertificateInfoA = net::CertificateInfo<char>;
using InternetCertificateInfoW = net::CertificateInfo<WCHAR>;
using InternetProxyInfoA = net::ProxyInfo<char>;
using InternetProxyInfoW = net::ProxyInfo<WCHAR>;
using InternetConnOptionA = net::ConnOption<char>;
using InternetConnOptionW = net::ConnOption<WCHAR>;
using InternetConnOptionsA = net::ConnOptions<char>;
using InternetConnOptionsW = net::ConnOptions<WCHAR>;
using InternetCookie2 = net::COOKIE2;
using InternetFileTime = net::FILETIME;
#define BOTH_KINDS(name, fields) MBI_STRUCTURE(name##A, fields) MBI_STRUCTURE(name##W, fields)
BOTH_KINDS(InternetBuffers, "size:self next:ptr headers:ptr headers_n:u32 headers_total:u32 buffer:ptr buffer_n:u32 buffer_total:u32 offset_low:u32 offset_high:u32")
BOTH_KINDS(InternetCertificateInfo, "times:u32*4 subject:ptr issuer:ptr protocol:ptr signature:ptr cipher:ptr bits:u32")
BOTH_KINDS(InternetProxyInfo, "access:u32 proxy:ptr bypass:ptr")
MBI_STRUCTURE(InternetFileTime, "low:u32 high:u32")
BOTH_KINDS(InternetConnOption, "option:u32 value:union:ptr@option=2,3,4,6,9|InternetFileTime")
BOTH_KINDS(InternetConnOptions, "size:self connection:ptr count:u32 error:u32 list:ptr")
MBI_STRUCTURE(InternetCookie2, "name:ptr value:ptr domain:ptr path:ptr flags:u32 expires:u32*2 has_expires:i32")

namespace net {
namespace {

constexpr DWORD FLAG_ASYNC = 0x10000000, FLAG_RELOAD = 0x80000000, FLAG_NO_CACHE_WRITE = 0x04000000, FLAG_SECURE = 0x00800000, FLAG_NO_AUTO_REDIRECT = 0x00200000,
    FLAG_NO_COOKIES = 0x00080000, FLAG_NO_AUTH = 0x00040000, FLAG_TO_HTTP = 0x00008000, FLAG_PRAGMA_NOCACHE = 0x00000100;
enum : DWORD { RESOLVING = 10, RESOLVED = 11, CONNECTING = 20, CONNECTED = 21, SENDING = 30, SENT = 31, RECEIVING = 40, RECEIVED = 41, CLOSING = 50, CLOSED = 51,
    HANDLE_CREATED = 60, HANDLE_CLOSING = 70, REQUEST_COMPLETE = 100, REDIRECTED = 110, INTERMEDIATE = 120, COOKIE_SENT = 320, COOKIE_RECEIVED = 321 };
struct AsyncResult { uint64_t result; DWORD error; };
void call_result(uint64_t callback, uint64_t id, uint64_t context, DWORD status, uint64_t result, DWORD error) {
    AsyncResult r = { result, error };
    DWORD v[] = { static_cast<DWORD>(result), error };
    if (host->narrow) call_status(callback, id, context, status, v, sizeof v); else call_status(callback, id, context, status, &r, sizeof r);
}
static_assert(sizeof(AsyncResult) == 16 && sizeof(Buffers<char>) == 56);
constexpr uint64_t INVALID_CALLBACK = ~0ull;

Table table(0xCC0000);
std::shared_ptr<Jar> jar() { static auto j = std::make_shared<Jar>(true); return j; }

// What handles take over from the handle that they are made from.
struct Options {
    Settings s;
    std::map<DWORD, DWORD> plain;                               // options that are only remembered
    Options() { s.jar = jar(); }
};
std::mutex common_lock;
Options &common() { static Options o; return o; }               // those of no handle

class Object : public Handle, public Events {
public:
    Options options;                                            // with `lock`
    bool async = false, wide = false;
    DWORD type = 1;                                             // INTERNET_HANDLE_TYPE_...
    void take_over(const std::shared_ptr<Object> &p, uint64_t c) {
        parent = p;
        async = p->async;
        wide = p->wide;
        callback = p->callback.load();
        context = c;
        std::lock_guard g(p->lock);
        options = p->options;
    }
    bool pends() const { return async && callback && context; }
    void tell(DWORD status, const void *info = nullptr, DWORD n = 0) { if (callback && context) call_status(callback, id, context, status, info, n); }
    void tell_text(DWORD status, const std::string &t) {
        if (!callback || !context) return;
        if (wide) { auto w = as<WCHAR>(t); tell(status, w.c_str(), static_cast<DWORD>((w.size() + 1) * 2)); } else tell(status, t.c_str(), static_cast<DWORD>(t.size() + 1));
    }
    void gone() override { uint64_t h = id; tell(HANDLE_CLOSING, &h, pointer_size()); }
};
class Session final : public Object {};
class Connection final : public Object {
public:
    std::string server, user, pass;
    uint16_t port = 0;
    bool has_user = false;
};

class Request final : public Object {
public:
    DWORD flags = 0;
    std::recursive_mutex working;                               // one operation at a time
    std::atomic<bool> pending{false};
    std::string method, version;
    Url url;
    Headers headers;                                            // with `lock`
    std::shared_ptr<Exchange> exchange, ranged;                 // with `lock`; `ranged` has the body from another place on
    uint64_t position = 0;
    int64_t wanted = -1;                                        // where InternetSetFilePointer wants to be
    bool owns_connection = false;

    std::shared_ptr<Exchange> current() { std::lock_guard g(lock); return exchange; }
    std::shared_ptr<Exchange> body() { std::lock_guard g(lock); return ranged ? ranged : exchange; }
    void stop() override {
        std::shared_ptr<Exchange> a, b;
        { std::lock_guard g(lock); a = exchange; b = ranged; }
        if (a) a->cancel();
        if (b) b->cancel();
    }
    void gone() override {
        Object::gone();
        if (owns_connection) if (auto c = table.take(parent->id)) c->close();
    }
    std::shared_ptr<Exchange> make() {
        std::lock_guard g(lock);
        auto s = options.s;
        s.follow = !(flags & FLAG_NO_AUTO_REDIRECT);
        s.secure_to_plain = (flags | s.ignore) & FLAG_TO_HTTP;
        s.authenticate = s.authenticate && !(flags & FLAG_NO_AUTH);
        s.authenticate_proxy = !(flags & FLAG_NO_AUTH);
        s.ignore |= flags & IGNORE_ALL;
        s.most_head = 1 << 20;
        if (flags & FLAG_NO_COOKIES) s.jar = nullptr;
        auto e = std::make_shared<Exchange>(*this, s);
        e->method = method;
        e->version = version;
        e->url = url;
        e->headers = headers;
        return e;
    }
    DWORD send(const void *data, DWORD n, uint64_t total) {
        auto e = make();
        { std::lock_guard g(lock); exchange = e; ranged = nullptr; }
        if (is_closed()) return CANCELLED;
        position = 0;
        wanted = -1;
        return e->send(data, n, total);
    }
    DWORD receive() { auto e = current(); return e ? e->receive() : static_cast<DWORD>(WRONG_STATE); }
    // Gets the body again from another place: by a range if the server knows them, else by reading up to there.
    DWORD move() {
        auto to = static_cast<uint64_t>(wanted);
        wanted = -1;
        if (to == position) return OK;
        auto e = make();
        set(e->headers, "Range", "bytes=" + std::to_string(to) + "-");
        { std::lock_guard g(lock); ranged = e; }
        if (is_closed()) return CANCELLED;
        DWORD r = e->send(nullptr, 0, 0);
        if (!r) r = e->receive();
        if (r) return r;
        position = to;
        if (e->response->status == 206 || e->response->status == 416) return OK;
        if (e->response->status != 200) return INVALID_RESPONSE;
        char skipped[4096];
        for (uint64_t left = to; left; ) {
            DWORD got;
            if ((r = e->read(skipped, static_cast<DWORD>(std::min<uint64_t>(left, sizeof skipped)), &got, true))) return r;
            if (!got) break;
            left -= got;
        }
        return OK;
    }
    DWORD read(void *to, DWORD n, DWORD *got, bool fill) {
        if (!current()) return WRONG_STATE;
        if (wanted >= 0) if (DWORD e = move()) return e;
        auto from = body();
        DWORD e = from->read(to, n, got, fill);
        position += *got;
        return e;
    }

    // What the exchange tells.
    void resolving(const std::string &name) override { tell_text(RESOLVING, name); }
    void resolved(const std::string &name, const std::string &) override { tell_text(RESOLVED, name); }
    void address(DWORD status, const std::string &ip, uint16_t port);
    void connecting(const std::string &ip, uint16_t port) override { address(CONNECTING, ip, port); }
    void connected(const std::string &ip, uint16_t port) override { address(CONNECTED, ip, port); }
    void sending() override { tell(SENDING); }
    void sent(DWORD n) override { tell(SENT, &n, sizeof n); }
    void receiving() override { tell(RECEIVING); }
    void received(DWORD n) override { tell(RECEIVED, &n, sizeof n); }
    void closing() override { tell(CLOSING); }
    void closed() override { tell(CLOSED); }
    void redirect(const std::string &to) override { tell_text(REDIRECTED, to); }
    void intermediate(DWORD status) override { tell(INTERMEDIATE, &status, sizeof status); }
    void cookies_sent(DWORD n) override { tell(COOKIE_SENT, &n, sizeof n); }
    void cookies_received(DWORD n) override { tell(COOKIE_RECEIVED, &n, sizeof n); }
};
void Request::address(DWORD status, const std::string &ip, uint16_t port) { uint8_t s[28]; tell(status, s, socket_address(ip, port, s)); }

template <class T> Use<T> find_handle(uint64_t h) { DWORD e; auto u = table.use<T>(h, e); if (!u) fail(e); return u; }

// Does an operation at once, or on another thread with INTERNET_STATUS_REQUEST_COMPLETE at its end.
BOOL perform(Use<Request> &r, std::function<DWORD(Request &)> what) {
    if (!r->pends()) {
        std::lock_guard g(r->working);
        return answer(what(*r));
    }
    if (r->pending.exchange(true)) return fail(12026);          // ERROR_INTERNET_REQUEST_PENDING
    auto kept = std::make_shared<Use<Request>>(std::move(r));
    run([kept, what] {
        auto &q = **kept;
        DWORD e;
        { std::lock_guard g(q.working); e = what(q); }
        q.pending = false;
        if (q.callback && q.context) call_result(q.callback, q.id, q.context, REQUEST_COMPLETE, !e, e);
    });
    return fail(IO_PENDING);
}

uint64_t created(const std::shared_ptr<Object> &made, const std::shared_ptr<Object> &by) {
    uint64_t h = table.add(made);
    if (made->context) call_result(by->callback, by->id, made->context, HANDLE_CREATED, h, 0);
    return h;
}

template <class C> uint64_t open_session(const C *agent, DWORD access, const C *proxy, const C *bypass, DWORD flags) {
    if (access > 4 || access == 2) { fail(BAD_PARAMETER); return 0; }
    if (access == 3 && (!proxy || !*proxy)) { fail(BAD_PARAMETER); return 0; }
    auto s = std::make_shared<Session>();
    { std::lock_guard g(common_lock); s->options = common(); }
    s->async = flags & FLAG_ASYNC;
    s->wide = sizeof(C) == 2;
    s->options.s.agent = bytes(agent);
    if (access == 1) s->options.s.proxy = { ProxyChoice::direct, "", "" };
    if (access == 3) s->options.s.proxy = { ProxyChoice::named, bytes(proxy), bytes(bypass) };
    return table.add(s);
}
HANDLE InternetOpenA(const char *a, DWORD t, const char *p, const char *b, DWORD f) { return open_session(a, t, p, b, f); }
HANDLE InternetOpenW(const WCHAR *a, DWORD t, const WCHAR *p, const WCHAR *b, DWORD f) { return open_session(a, t, p, b, f); }

template <class C> uint64_t connect(uint64_t session, const C *server, WORD port, const C *user, const C *pass, DWORD service, DWORD flags, uint64_t context) {
    auto s = find_handle<Session>(session);
    if (!s) return 0;
    if (!server || !*server) { fail(BAD_PARAMETER); return 0; }
    if (service == 1 || service == 2) { fail(CANNOT_CONNECT); return 0; }       // FTP and Gopher
    if (service != 3) { fail(BAD_PARAMETER); return 0; }
    auto c = std::make_shared<Connection>();
    c->take_over(s.shared(), context);
    c->wide = sizeof(C) == 2;
    c->type = 4;
    c->server = trim(bytes(server));
    if (c->server.size() > 2 && c->server[0] == '[') c->server = c->server.substr(1, c->server.size() - 2);
    c->port = port;
    if (user && *user) { c->options.s.user = bytes(user); c->options.s.pass = bytes(pass); c->options.s.has_user = true; }
    return created(c, s.shared());
}
HANDLE InternetConnectA(HANDLE h, const char *n, WORD p, const char *u, const char *w, DWORD s, DWORD f, uintptr_t c) { return connect(h, n, p, u, w, s, f, c); }
HANDLE InternetConnectW(HANDLE h, const WCHAR *n, WORD p, const WCHAR *u, const WCHAR *w, DWORD s, DWORD f, uintptr_t c) { return connect(h, n, p, u, w, s, f, c); }

std::shared_ptr<Request> make_request(const std::shared_ptr<Connection> &c, const std::string &method, const std::string &object, DWORD flags, uint64_t context) {
    auto r = std::make_shared<Request>();
    r->take_over(c, context);
    r->type = 13;
    r->flags = flags;
    r->method = method.empty() ? "GET" : method;
    r->version = "HTTP/1.1";
    r->url.scheme = flags & FLAG_SECURE ? "https" : "http";
    r->url.host = c->server;
    r->url.port = c->port ? c->port : flags & FLAG_SECURE ? 443 : 80;
    auto path = escape(object, false);
    r->url.path = path.empty() || path[0] != '/' ? "/" + path : path;
    if (flags & FLAG_RELOAD) r->headers.push_back({ "Cache-Control", "no-cache" });
    if (flags & FLAG_PRAGMA_NOCACHE) r->headers.push_back({ "Pragma", "no-cache" });
    return r;
}
template <class C> uint64_t open_request(uint64_t connection, const C *verb, const C *object, const C *version, const C *referrer, const void *accept, DWORD flags, uint64_t context) {
    auto c = find_handle<Connection>(connection);
    if (!c) return 0;
    auto r = make_request(c.shared(), bytes(verb), bytes(object), flags, context);
    r->wide = sizeof(C) == 2;
    if (same(bytes(version), "HTTP/1.0")) r->version = "HTTP/1.0";
    Headers first;
    std::string kinds;
    if (accept) for (size_t i = 0; auto *t = reinterpret_cast<const C *>(get_pointer(accept, i)); i++) kinds += (kinds.empty() ? "" : ", ") + bytes(t);
    if (!kinds.empty()) first.push_back({ "Accept", kinds });
    if (referrer && *referrer) first.push_back({ "Referer", bytes(referrer) });
    r->headers.insert(r->headers.begin(), first.begin(), first.end());
    return created(r, c.shared());
}
HANDLE HttpOpenRequestA(HANDLE h, const char *v, const char *o, const char *n, const char *r, const void *a, DWORD f, uintptr_t c) { return open_request(h, v, o, n, r, a, f, c); }
HANDLE HttpOpenRequestW(HANDLE h, const WCHAR *v, const WCHAR *o, const WCHAR *n, const WCHAR *r, const void *a, DWORD f, uintptr_t c) { return open_request(h, v, o, n, r, a, f, c); }

// Headers as an argument: their length in characters, or -1 for up to the zero.
template <class C> bool headers_of(const C *t, DWORD n, Headers &out) {
    if (!t) return true;
    size_t most = n == 0xFFFFFFFF ? length(t) : n;
    return parse(bytes(t, most), out);
}
// What a send adds takes the place of what has the same name.
template <class C> DWORD take_headers(Request &r, const C *t, DWORD n) {
    Headers more;
    if (!headers_of(t, n, more)) return INVALID_HEADER;
    std::lock_guard g(r.lock);
    for (auto &h : more) remove(r.headers, h.name);
    r.headers.insert(r.headers.end(), more.begin(), more.end());
    return OK;
}
template <class C> BOOL add_headers(uint64_t request, const C *t, DWORD n, DWORD how) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    Headers more;
    if (!t || !n) return fail(BAD_PARAMETER);
    if (!headers_of(t, n, more)) return fail(INVALID_HEADER);
    std::lock_guard g(r->lock);
    return answer(change(r->headers, more, how));
}
BOOL HttpAddRequestHeadersA(HANDLE h, const char *t, DWORD n, DWORD f) { return add_headers(h, t, n, f); }
BOOL HttpAddRequestHeadersW(HANDLE h, const WCHAR *t, DWORD n, DWORD f) { return add_headers(h, t, n, f); }

template <class C> BOOL send_request(uint64_t request, const C *headers, DWORD n, const void *data, DWORD data_n) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (DWORD e = take_headers(*r, headers, n)) return fail(e);
    return perform(r, [=](Request &q) { DWORD e = q.send(data, data ? data_n : 0, data ? data_n : 0); return e ? e : q.receive(); });
}
BOOL HttpSendRequestA(HANDLE h, const char *t, DWORD n, const void *d, DWORD m) { return send_request(h, t, n, d, m); }
BOOL HttpSendRequestW(HANDLE h, const WCHAR *t, DWORD n, const void *d, DWORD m) { return send_request(h, t, n, d, m); }

template <class C> BOOL send_parts(uint64_t request, const Buffers<C> *in, const Buffers<C> *out, DWORD flags, uint64_t context) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if ((in && in->size != sizeof *in) || (out && out->size != sizeof *out)) return fail(BAD_PARAMETER);
    if (in) if (DWORD e = take_headers(*r, in->headers, in->headers_n)) return fail(e);
    if (context) r->context = context;
    const void *data = in ? in->buffer : nullptr;
    DWORD n = data ? in->buffer_n : 0;
    uint64_t total = in ? std::max(in->buffer_total, n) : 0;
    { std::lock_guard g(r->lock); if (!total && find(r->headers, "Content-Length")) total = Exchange::UNKNOWN; }
    return perform(r, [=](Request &q) { return q.send(data, n, total); });
}
BOOL HttpSendRequestExA(HANDLE h, const InternetBuffersA *i, const InternetBuffersA *o, DWORD f, uintptr_t c) { return send_parts(h, i, o, f, c); }
BOOL HttpSendRequestExW(HANDLE h, const InternetBuffersW *i, const InternetBuffersW *o, DWORD f, uintptr_t c) { return send_parts(h, i, o, f, c); }
BOOL HttpEndRequestA(HANDLE request, void *, DWORD, uintptr_t context) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (context) r->context = context;
    return perform(r, [](Request &q) { return q.receive(); });
}
BOOL InternetWriteFile(HANDLE request, const void *data, DWORD n, DWORD *put) {
    if (put) *put = 0;
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!put || (!data && n)) return fail(BAD_PARAMETER);
    return perform(r, [=](Request &q) { auto e = q.current(); DWORD x = e ? e->write(data, n) : static_cast<DWORD>(WRONG_STATE); if (!x) *put = n; return x; });
}

// Without waiting if what is wanted has come already.
BOOL read_file(Use<Request> &r, void *to, DWORD n, DWORD *got, bool fill, bool may_wait = true) {
    if (r->pends() && !r->pending && r->wanted < 0) {
        std::unique_lock g(r->working, std::try_to_lock);
        auto b = r->body();
        if (g && b && b->ready(n)) return answer(r->read(to, n, got, fill));
    }
    return perform(r, [=](Request &q) { return q.read(to, n, got, fill); });
}
BOOL InternetReadFile(HANDLE request, void *to, DWORD n, DWORD *got) {
    if (got) *got = 0;
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!got || (!to && n)) return fail(BAD_PARAMETER);
    return read_file(r, to, n, got, true);
}
// The size that was read goes into the program's own structure, later too.
BOOL read_buffers(uint64_t request, void *given, DWORD flags, uint64_t context) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!given || *static_cast<DWORD *>(given) != size_in_program<Buffers<char>>(40)) return fail(BAD_PARAMETER);
    if (context) r->context = context;
    Given<Buffers<char>> b(given);
    auto *count = reinterpret_cast<DWORD *>(static_cast<uint8_t *>(given) + (host->narrow ? 24 : offsetof(Buffers<char>, buffer_n)));
    DWORD n = *count;
    *count = 0;
    return read_file(r, b->buffer, n, count, !(flags & 8));      // IRF_NO_WAIT: what is there
}
BOOL InternetReadFileExA(HANDLE h, void *b, DWORD f, uintptr_t c) { return read_buffers(h, b, f, c); }
BOOL InternetReadFileExW(HANDLE h, void *b, DWORD f, uintptr_t c) { return read_buffers(h, b, f, c); }
BOOL InternetQueryDataAvailable(HANDLE request, DWORD *n, DWORD, uintptr_t) {
    if (n) *n = 0;
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!n) return fail(BAD_PARAMETER);
    auto ask = [=](Request &q) -> DWORD { if (q.wanted >= 0) if (DWORD e = q.move()) return e; auto b = q.body(); return b ? b->available(n) : static_cast<DWORD>(WRONG_STATE); };
    if (r->pends() && !r->pending && r->wanted < 0) {
        std::unique_lock g(r->working, std::try_to_lock);
        auto b = r->body();
        if (g && b && b->ready(1)) return answer(ask(*r));
    }
    return perform(r, ask);
}
DWORD InternetSetFilePointer(HANDLE request, LONG low, LONG *high, DWORD from, uintptr_t) {
    constexpr DWORD NOWHERE = 0xFFFFFFFF;
    auto r = find_handle<Request>(request);
    if (!r) return NOWHERE;
    if (from > 2) { fail(BAD_PARAMETER); return NOWHERE; }
    std::lock_guard g(r->working);
    auto e = r->current();
    if (!e || !e->response) { fail(WRONG_STATE); return NOWHERE; }
    if ((r->method != "GET" && r->method != "HEAD") || e->decoded || r->flags & FLAG_NO_CACHE_WRITE) { fail(WRONG_OPERATION); return NOWHERE; }
    int64_t by = high ? static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(*high)) << 32 | static_cast<uint32_t>(low)) : from == 0 ? static_cast<int64_t>(static_cast<uint32_t>(low)) : low;
    int64_t start = 0;
    if (from == 1) start = r->wanted >= 0 ? r->wanted : static_cast<int64_t>(r->position);
    if (from == 2) {
        auto *n = find(e->response->headers, "Content-Length");
        if (!n) { fail(WRONG_OPERATION); return NOWHERE; }
        start = strtoll(n->c_str(), nullptr, 10);
    }
    int64_t to = start + by;
    if (to < 0) { fail(131); return NOWHERE; }                  // ERROR_NEGATIVE_SEEK
    if (!high && to >> 32) { fail(BAD_PARAMETER); return NOWHERE; }
    r->wanted = static_cast<uint64_t>(to) == r->position ? -1 : to;
    if (high) *high = static_cast<LONG>(to >> 32);
    host->set_last_error(OK);
    return static_cast<DWORD>(to);
}

template <class C> uint64_t open_url(uint64_t session, const C *text, const C *headers, DWORD n, DWORD flags, uint64_t context) {
    auto s = find_handle<Session>(session);
    if (!s) return 0;
    if (!text) { fail(BAD_PARAMETER); return 0; }
    Url url;
    auto t = bytes(canonical(Text<C>(text), 0).c_str());
    auto kind = lower(t.substr(0, t.find(':')));
    if (kind == "ftp" || kind == "gopher") { fail(CANNOT_CONNECT); return 0; }
    if (kind != "http" && kind != "https") { fail(BAD_SCHEME); return 0; }
    if (!parse(t, url)) { fail(INVALID_URL); return 0; }
    auto c = std::make_shared<Connection>();
    c->take_over(s.shared(), context);
    c->type = 4;
    c->server = url.host;
    c->port = url.port;
    if (!url.user.empty()) { c->options.s.user = url.user; c->options.s.pass = url.pass; c->options.s.has_user = true; }
    auto r = make_request(c, "GET", url.path, url.secure() ? flags | FLAG_SECURE : flags & ~FLAG_SECURE, context);
    r->wide = sizeof(C) == 2;
    r->owns_connection = true;
    if (DWORD e = take_headers(*r, headers, n)) { fail(e); return 0; }
    created(c, s.shared());
    uint64_t h = created(r, c);
    auto open = [](Request &q) { DWORD e = q.send(nullptr, 0, 0); return e ? e : q.receive(); };
    if (!r->pends()) {
        DWORD e = CANCELLED;
        { Use<Request> u(r); if (u) { std::lock_guard g(r->working); e = open(*r); } }
        if (!e) return h;
        if (auto o = table.take(h)) o->close();
        fail(e);
        return 0;
    }
    auto by = std::make_shared<Use<Session>>(std::move(s));
    auto u = std::make_shared<Use<Request>>(r);
    run([=] {
        DWORD e = CANCELLED;
        if (*u) { std::lock_guard g((*u)->working); e = open(**u); }
        call_result((*by)->callback, (*by)->id, context, REQUEST_COMPLETE, e ? 0 : h, e);
        if (e) if (auto o = table.take(h)) o->close();
    });
    fail(IO_PENDING);
    return 0;
}
HANDLE InternetOpenUrlA(HANDLE h, const char *u, const char *t, DWORD n, DWORD f, uintptr_t c) { return open_url(h, u, t, n, f, c); }
HANDLE InternetOpenUrlW(HANDLE h, const WCHAR *u, const WCHAR *t, DWORD n, DWORD f, uintptr_t c) { return open_url(h, u, t, n, f, c); }

void close_tree(const std::shared_ptr<Handle> &h) {
    for (auto id : table.children(h.get())) if (auto c = table.take(id)) close_tree(c);
    h->close();
}
BOOL InternetCloseHandle(HANDLE h) {
    auto o = table.take(h);
    if (!o) return fail(BAD_HANDLE);
    close_tree(o);
    return 1;
}

template <class C> BOOL query_info(uint64_t request, DWORD level, void *to, DWORD *size, DWORD *index) {
    auto r = find_handle<Request>(request);
    if (!r) return 0;
    if (!size) return fail(BAD_PARAMETER);
    std::string name;
    if ((level & 0xFFFF) == 0xFFFF) {
        if (!to) return fail(BAD_PARAMETER);
        name = bytes(static_cast<const C *>(to));
    }
    auto e = r->current();
    if (!e) {
        // Before it is sent the request's own headers are known.
        std::lock_guard g(r->lock);
        Asked a{ r->method, r->url.path, r->version, r->headers };
        return answer(query<C>(a, nullptr, level, name, to, size, index));
    }
    std::lock_guard g(e->lock);
    return answer(query<C>(e->asked, e->response.get(), level, name, to, size, index));
}
BOOL HttpQueryInfoA(HANDLE h, DWORD l, void *t, DWORD *s, DWORD *i) { return query_info<char>(h, l, t, s, i); }
BOOL HttpQueryInfoW(HANDLE h, DWORD l, void *t, DWORD *s, DWORD *i) { return query_info<WCHAR>(h, l, t, s, i); }

template <class C> uint64_t set_callback(uint64_t handle, uint64_t f) {
    DWORD e;
    auto h = table.use<Object>(handle, e);
    if (!h) { fail(e); return INVALID_CALLBACK; }
    h->wide = sizeof(C) == 2;
    return h->callback.exchange(f);
}
uintptr_t InternetSetStatusCallbackA(HANDLE h, uintptr_t f) { return set_callback<char>(h, f); }
uintptr_t InternetSetStatusCallbackW(HANDLE h, uintptr_t f) { return set_callback<WCHAR>(h, f); }

// Options.
enum : DWORD { O_CALLBACK = 1, O_CONNECT_TIMEOUT = 2, O_CONNECT_RETRIES = 3, O_CONNECT_BACKOFF = 4, O_SEND_TIMEOUT = 5, O_RECEIVE_TIMEOUT = 6, O_DATA_SEND_TIMEOUT = 7, O_DATA_RECEIVE_TIMEOUT = 8,
    O_HANDLE_TYPE = 9, O_OLD_CONTEXT = 10, O_READ_BUFFER = 12, O_WRITE_BUFFER = 13, O_PARENT = 21, O_REQUEST_FLAGS = 23, O_EXTENDED_ERROR = 24, O_USERNAME = 28, O_PASSWORD = 29, O_SECURITY_FLAGS = 31,
    O_CERTIFICATE_STRUCT = 32, O_DATAFILE = 33, O_URL = 34, O_CERTIFICATE_TEXT = 35, O_KEY_BITS = 36, O_REFRESH = 37, O_PROXY = 38, O_SETTINGS_CHANGED = 39, O_VERSION = 40, O_USER_AGENT = 41,
    O_END_SESSION = 42, O_PROXY_USERNAME = 43, O_PROXY_PASSWORD = 44, O_CONTEXT = 45, O_CONNECTED_STATE = 50, O_SECONDARY_KEY = 53, O_HTTP_VERSION = 59, O_RESET_CACHE = 60, O_DECODING = 65,
    O_SOCKET_INFO = 67, O_CACHE_TIMES = 69, O_PER_CONNECTION = 75, O_DIGEST_UNLOAD = 76, O_IGNORE_OFFLINE = 77, O_SUPPRESS = 81, O_CLIENT_CERT = 84, O_PROXY_CHANGED = 95, O_SUPPRESS_SERVER_AUTH = 104,
    O_CHAIN = 105, O_ENCODED_LENGTH = 147, O_ENABLE_PROTOCOL = 148, O_PROTOCOL_USED = 149 };
// Numbers that are kept and given back, and what they are at first.
const std::map<DWORD, DWORD> PLAIN = { { O_CONNECT_RETRIES, 5 }, { O_CONNECT_BACKOFF, 5000 }, { O_DATA_SEND_TIMEOUT, 30000 }, { O_DATA_RECEIVE_TIMEOUT, 30000 }, { 11, 30000 }, { O_READ_BUFFER, 4096 }, { O_WRITE_BUFFER, 4096 },
    { 15, 0 }, { 16, 0 }, { 22, 1 }, { 26, 0 }, { 30, 0 }, { 46, 0 }, { 48, 0 }, { 49, 0 }, { 51, 0 }, { 52, 0 }, { 54, 0 }, { 55, 0 }, { 56, 0 }, { 57, 0 }, { 58, 0 }, { 62, 0 }, { 63, 0xFFFFFFFF }, { 64, 0 },
    { 68, 0 }, { 70, 0 }, { 73, 2 }, { 74, 4 }, { O_IGNORE_OFFLINE, 0 }, { 85, 0 }, { 86, 0 }, { 87, 0 }, { 88, 0 }, { 89, 0 }, { 90, 0 }, { 91, 0 }, { 92, 0 }, { 100, 65001 }, { 101, 0 }, { 102, 1 }, { 103, 2 },
    { 122, 0 }, { O_ENABLE_PROTOCOL, 0 }, { 155, 0 }, { 157, 0 }, { 176, 0 } };
static_assert(sizeof(ConnOption<char>) == 16 && sizeof(ConnOptions<char>) == 32 && sizeof(CertificateInfo<char>) == 64);

template <class T> DWORD put_value(const T &v, void *to, DWORD *size) {
    static_assert(mbi::structure_name<T> == nullptr);
    if (!to || *size < sizeof v) { *size = sizeof v; return SMALL; }
    memcpy(to, &v, sizeof v);
    *size = sizeof v;
    return OK;
}
DWORD put_address(uint64_t v, void *to, DWORD *size) {
    if (!to || *size < pointer_size()) { *size = pointer_size(); return SMALL; }
    put_pointer(v, to);
    *size = pointer_size();
    return OK;
}
std::string certificate_text(const Certificate &c, const Security &s) {
    auto line = [](const std::string &t) { std::string o; for (auto &x : split(t, "\r\n")) o += x + "\r\n"; return o; };
    return "Subject:\r\n" + line(c.subject) + "Issuer:\r\n" + line(c.issuer) + "Protocol:\tTLS\r\nPrivacy Strength:\tHigh (" + std::to_string(s.bits) + " bits)";
}
template <class C> void get_options(const ConnOptions<C> &o, std::vector<ConnOption<C>> &list) {
    const void *from = host->narrow ? host->structures_from_program(mbi::structure_name<ConnOption<C>>, reinterpret_cast<mbi_addr>(o.list), list.size()) : o.list;
    if (!list.empty()) memcpy(list.data(), from, list.size() * sizeof list[0]);
}
// A connection's proxy as flags: PROXY_TYPE_DIRECT 1, _PROXY 2, _AUTO_PROXY_URL 4, _AUTO_DETECT 8.
template <class C> DWORD query_connection(const ProxyChoice &p, void *given, DWORD *size) {
    DWORD whole = size_in_program<ConnOptions<C>>(20);
    if (!given || *size < whole) { *size = whole; return SMALL; }
    Given<ConnOptions<C>> o(given);
    if (o->size != sizeof(ConnOptions<C>) || !o->list) return BAD_PARAMETER;
    std::vector<ConnOption<C>> list(o->count);
    get_options(*o.operator->(), list);
    auto mac = p.how == ProxyChoice::system ? system_proxy() : SystemProxy{ false, "", p.how == ProxyChoice::named ? p.servers : "", p.bypass };
    for (DWORD i = 0; i < o->count; i++) {
        auto &x = list[i];
        auto text = [&](const std::string &t) { x.text = t.empty() ? nullptr : program_text<C>(t); };
        switch (x.option) {
            case 1: case 10: x.number = 1u | (mac.servers.empty() ? 0u : 2u) | (mac.script.empty() ? 0u : 4u) | (mac.detect ? 8u : 0u); break;
            case 2: text(mac.servers); break;
            case 3: text(mac.bypass); break;
            case 4: text(mac.script); break;
            case 5: x.number = 0; break;
            case 6: x.text = nullptr; break;
            case 7: x.number = 0; break;
            case 8: x.time = {}; break;
            case 9: x.text = nullptr; break;
            default: o->error = i; o.give(); return BAD_PARAMETER;
        }
    }
    put_structures(list.data(), o->list, list.size());
    return OK;
}
template <class C> DWORD set_connection(ProxyChoice &p, void *given) {
    Given<ConnOptions<C>> o(given);
    if (o->size != sizeof(ConnOptions<C>) || !o->list) return BAD_PARAMETER;
    std::vector<ConnOption<C>> list(o->count);
    get_options(*o.operator->(), list);
    auto now = p;
    DWORD flags = 0;
    bool has_flags = false;
    for (DWORD i = 0; i < o->count; i++) {
        auto &x = list[i];
        switch (x.option) {
            case 1: case 10: flags = x.number; has_flags = true; break;
            case 2: now.servers = bytes(x.text); break;
            case 3: now.bypass = bytes(x.text); break;
            case 4: case 5: case 6: case 7: case 8: case 9: break;
            default: o->error = i; o.give(); return BAD_PARAMETER;
        }
    }
    if (has_flags) now.how = flags & 2 && !now.servers.empty() ? ProxyChoice::named : flags & 12 ? ProxyChoice::system : ProxyChoice::direct;
    p = now;
    return OK;
}

template <class C> DWORD query_option(uint64_t handle, DWORD option, void *to, DWORD *size) {
    if (!size) return BAD_PARAMETER;
    DWORD error = OK;
    Use<Object> h;
    if (handle) { auto u = table.use<Object>(handle, error); if (!u) return error; h = std::move(u); }
    Options now;
    if (h) { std::lock_guard g(h->lock); now = h->options; } else { std::lock_guard g(common_lock); now = common(); }
    auto *r = dynamic_cast<Request *>(h ? &*h : nullptr);
    auto e = r ? r->current() : nullptr;
    auto number = [&](DWORD v) { return put_value(v, to, size); };
    auto text = [&](const std::string &t) { return give<C>(t, to, size); };
    switch (option) {
        case O_CALLBACK: return h ? put_address(h->callback.load(), to, size) : static_cast<DWORD>(WRONG_TYPE);
        case O_CONNECT_TIMEOUT: return number(now.s.connect_timeout);
        case O_SEND_TIMEOUT: return number(now.s.send_timeout);
        case O_RECEIVE_TIMEOUT: return number(now.s.receive_timeout);
        case O_HANDLE_TYPE: return h ? number(h->type) : static_cast<DWORD>(WRONG_TYPE);
        case O_OLD_CONTEXT: case O_CONTEXT: return h ? put_address(h->context.load(), to, size) : static_cast<DWORD>(WRONG_TYPE);
        case O_PARENT: return h ? put_address(h->parent ? h->parent->id : 0, to, size) : static_cast<DWORD>(WRONG_TYPE);
        case O_EXTENDED_ERROR: return number(extended_error);
        case O_USERNAME: return h ? text(now.s.user) : static_cast<DWORD>(WRONG_TYPE);
        case O_PASSWORD: return h ? text(now.s.pass) : static_cast<DWORD>(WRONG_TYPE);
        case O_PROXY_USERNAME: return text(now.s.proxy_user);
        case O_PROXY_PASSWORD: return text(now.s.proxy_pass);
        case O_USER_AGENT: return text(now.s.agent);
        case O_SECURITY_FLAGS: {
            if (!r) return WRONG_TYPE;
            DWORD v = now.s.ignore | (r->flags & (IGNORE_ALL | 0xC000));
            if (e) { std::lock_guard g(e->lock); if (e->url.secure() && e->security.bits) v |= 0x20000001; }        // SECURE and STRENGTH_STRONG
            return number(v);
        }
        case O_KEY_BITS: { if (!r) return WRONG_TYPE; if (!e) return number(0); std::lock_guard g(e->lock); return number(static_cast<DWORD>(e->security.bits)); }
        case O_CERTIFICATE_STRUCT: case O_CERTIFICATE_TEXT: {
            if (!r) return WRONG_TYPE;
            Security s;
            if (e) { std::lock_guard g(e->lock); s = e->security; }
            auto &c = s.certificate;
            if (c.der.empty()) return WRONG_STATE;
            if (option == O_CERTIFICATE_TEXT) return text(certificate_text(c, s));
            DWORD n = size_in_program<CertificateInfo<C>>(40);
            if (!to || *size < n) { *size = n; return SMALL; }
            *size = n;
            CertificateInfo<C> i = { file_time(c.until), file_time(c.from), program_text<C>(c.subject), program_text<C>(c.issuer), nullptr, nullptr, nullptr, static_cast<DWORD>(s.bits) };
            put_structures(&i, to);
            return OK;
        }
        case O_DATAFILE: return r ? 12028 : static_cast<DWORD>(WRONG_TYPE);     // ERROR_INTERNET_ITEM_NOT_FOUND: nothing is cached
        case O_URL: {
            if (!r) return WRONG_TYPE;
            Url u = r->url;
            if (e) { std::lock_guard g(e->lock); u = e->url; }
            return text(u.text());
        }
        case O_REQUEST_FLAGS: {
            if (!r) return WRONG_TYPE;
            DWORD v = 0x40;                                     // INTERNET_REQFLAG_CACHE_WRITE_DISABLED
            if (e) { std::lock_guard g(e->lock); if (e->via_proxy) v |= 4; }
            return number(v);
        }
        case O_PROXY: {
            auto &p = now.s.proxy;
            DWORD access = p.how == ProxyChoice::named ? 3 : 1;
            auto servers = p.servers, bypass = p.bypass;
            if (p.how == ProxyChoice::system) { auto mac = system_proxy(); servers = mac.servers; bypass = mac.bypass; access = servers.empty() ? 1 : 3; }
            // The texts are behind the structure.
            auto a = as<C>(servers), b = as<C>(bypass);
            bool none = access == 1;
            auto need = static_cast<DWORD>(size_in_program<ProxyInfo<C>>(12) + (none ? 0 : (a.size() + b.size() + 2) * sizeof(C)));
            if (!to || *size < need) { *size = need; return SMALL; }
            auto *at = reinterpret_cast<C *>(static_cast<uint8_t *>(to) + size_in_program<ProxyInfo<C>>(12));
            ProxyInfo<C> i = { access, none ? nullptr : at, none ? nullptr : at + a.size() + 1 };
            put_structures(&i, to);
            if (!none) { memcpy(at, a.c_str(), (a.size() + 1) * sizeof(C)); memcpy(at + a.size() + 1, b.c_str(), (b.size() + 1) * sizeof(C)); }
            *size = need;
            return OK;
        }
        case O_PER_CONNECTION: return query_connection<C>(now.s.proxy, to, size);
        case O_VERSION: { struct { DWORD major, minor; } v = { 1, 2 }; return put_value(v, to, size); }
        case O_HTTP_VERSION: { struct { DWORD major, minor; } v = { 1, 1 }; return put_value(v, to, size); }
        case O_CONNECTED_STATE: return number(connected() ? 1 : 2);
        case O_SECONDARY_KEY: return text("");
        case O_DECODING: return number(now.s.decode != Settings::no);
        case O_SOCKET_INFO: {
            if (!r) return WRONG_TYPE;
            struct { uint64_t socket; DWORD from, to, flags; } v = {};
            if (e) { std::lock_guard g(e->lock); v.from = e->local_port; v.to = e->remote_port; v.flags = (e->url.secure() ? 1u : 0u) | (e->via_proxy ? 2u : 0u); }
            // Its first field is as large as a pointer.
            if (host->narrow) { DWORD small[] = { 0, v.from, v.to, v.flags }; return put_value(small, to, size); }
            return put_value(v, to, size);
        }
        case O_CACHE_TIMES: {
            if (!r) return WRONG_TYPE;
            struct { FILETIME expires, modified; } v = {};
            if (e) {
                std::lock_guard g(e->lock);
                SYSTEMTIME t;
                if (e->response) if (auto *x = find(e->response->headers, "Expires")) if (parse_date(*x, t)) v.expires = file_time(unix_time(t));
                if (e->response) if (auto *x = find(e->response->headers, "Last-Modified")) if (parse_date(*x, t)) v.modified = file_time(unix_time(t));
            }
            return put_value(v, to, size);
        }
        case O_ENCODED_LENGTH: { if (!r) return WRONG_TYPE; uint64_t v = 0; if (e) { std::lock_guard g(e->lock); v = e->encoded_length; } return put_value(v, to, size); }
        case O_PROTOCOL_USED: return r ? number(0) : static_cast<DWORD>(WRONG_TYPE);
        default: {
            auto i = PLAIN.find(option);
            if (i == PLAIN.end()) return INVALID_OPTION;
            auto k = now.plain.find(option);
            return number(k == now.plain.end() ? i->second : k->second);
        }
    }
}
BOOL InternetQueryOptionA(HANDLE h, DWORD o, void *t, DWORD *s) { return answer(query_option<char>(h, o, t, s)); }
BOOL InternetQueryOptionW(HANDLE h, DWORD o, void *t, DWORD *s) { return answer(query_option<WCHAR>(h, o, t, s)); }

template <class C> DWORD set_option(uint64_t handle, DWORD option, void *from, DWORD size) {
    DWORD error = OK;
    Use<Object> h;
    if (handle) { auto u = table.use<Object>(handle, error); if (!u) return error; h = std::move(u); }
    std::lock_guard g(h ? h->lock : common_lock);
    auto &now = h ? h->options : common();
    auto *r = dynamic_cast<Request *>(h ? &*h : nullptr);
    // Texts' sizes are in characters, and may count the zero.
    auto text = [&] { Text<C> t; for (DWORD i = 0; from && i < size && static_cast<const C *>(from)[i]; i++) t += static_cast<const C *>(from)[i]; return bytes(t.c_str()); };
    auto number = [&](DWORD &to) -> DWORD {
        if (!from) return BAD_PARAMETER;
        if (size != 4) return BAD_OPTION_LENGTH;
        memcpy(&to, from, 4);
        return OK;
    };
    DWORD v = 0;
    switch (option) {
        case O_CALLBACK: case O_OLD_CONTEXT: case O_CONTEXT: {
            uint64_t p = 0;
            if (!h) return WRONG_TYPE;
            if (!from) return BAD_PARAMETER;
            if (size != pointer_size()) return BAD_OPTION_LENGTH;
            p = get_pointer(from);
            (option == O_CALLBACK ? h->callback : h->context) = p;
            return OK;
        }
        case O_CONNECT_TIMEOUT: return number(now.s.connect_timeout);
        case O_SEND_TIMEOUT: return number(now.s.send_timeout);
        case O_RECEIVE_TIMEOUT: return number(now.s.receive_timeout);
        case O_USERNAME: if (!h) return WRONG_TYPE; now.s.user = text(); now.s.has_user = !now.s.user.empty(); return OK;
        case O_PASSWORD: if (!h) return WRONG_TYPE; now.s.pass = text(); return OK;
        case O_PROXY_USERNAME: now.s.proxy_user = text(); now.s.has_proxy_user = !now.s.proxy_user.empty(); return OK;
        case O_PROXY_PASSWORD: now.s.proxy_pass = text(); return OK;
        case O_USER_AGENT: now.s.agent = text(); return OK;
        case O_SECURITY_FLAGS: if (!r) return WRONG_TYPE; if ((error = number(v))) return error; now.s.ignore = v & (IGNORE_ALL | 0xC000); return OK;
        case O_DECODING: if ((error = number(v))) return error; now.s.decode = v ? Settings::wininet : Settings::no; return OK;
        case O_SUPPRESS_SERVER_AUTH: if (!r) return WRONG_TYPE; if (r->exchange) return WRONG_STATE; now.s.authenticate = false; return OK;
        case O_PROXY: {
            if (!from) return BAD_PARAMETER;
            if (size != size_in_program<ProxyInfo<C>>(12)) return BAD_OPTION_LENGTH;
            Given<ProxyInfo<C>> p(from);
            if (p->access == 1) now.s.proxy = { ProxyChoice::direct, "", "" };
            else if (p->access == 3 && p->proxy) now.s.proxy = { ProxyChoice::named, bytes(p->proxy), bytes(p->bypass) };
            else if (!p->access) now.s.proxy = {};
            else return BAD_PARAMETER;
            return OK;
        }
        case O_PER_CONNECTION:
            if (!from) return BAD_PARAMETER;
            if (size != size_in_program<ConnOptions<C>>(20)) return BAD_OPTION_LENGTH;
            return set_connection<C>(now.s.proxy, from);
        case O_HTTP_VERSION: if (!from) return BAD_PARAMETER; return size == 8 ? OK : BAD_OPTION_LENGTH;
        case O_CONNECTED_STATE: return from && size >= 4 ? OK : BAD_PARAMETER;
        case O_END_SESSION: jar()->end_session(); close_idle(); return OK;
        case O_REFRESH: case O_SETTINGS_CHANGED: case O_PROXY_CHANGED: case O_RESET_CACHE: case O_DIGEST_UNLOAD: case O_SECONDARY_KEY: case O_SUPPRESS: return OK;
        case O_CLIENT_CERT: return !from ? static_cast<DWORD>(OK) : NOT_SUPPORTED;      // the Mac has no key for it
        case O_HANDLE_TYPE: case O_PARENT: case O_REQUEST_FLAGS: case O_EXTENDED_ERROR: case O_CERTIFICATE_STRUCT: case O_CERTIFICATE_TEXT: case O_KEY_BITS: case O_DATAFILE: case O_URL:
        case O_VERSION: case O_SOCKET_INFO: case O_CACHE_TIMES: case O_CHAIN: case O_ENCODED_LENGTH: case O_PROTOCOL_USED: return NOT_SETTABLE;
        case O_IGNORE_OFFLINE: now.plain[option] = 1; return OK;
        default:
            if (option == 96) return OK;                        // INTERNET_OPTION_DATAFILE_EXT
            if (!PLAIN.count(option)) return INVALID_OPTION;
            if ((error = number(v))) return error;
            now.plain[option] = v;
            return OK;
    }
}
BOOL InternetSetOptionA(HANDLE h, DWORD o, void *t, DWORD s) { return answer(set_option<char>(h, o, t, s)); }
BOOL InternetSetOptionW(HANDLE h, DWORD o, void *t, DWORD s) { return answer(set_option<WCHAR>(h, o, t, s)); }
BOOL InternetSetOptionExA(HANDLE h, DWORD o, void *t, DWORD s, DWORD f) { return f & ~3u ? fail(BAD_PARAMETER) : InternetSetOptionA(h, o, t, s); }
BOOL InternetSetOptionExW(HANDLE h, DWORD o, void *t, DWORD s, DWORD f) { return f & ~3u ? fail(BAD_PARAMETER) : InternetSetOptionW(h, o, t, s); }

// URLs. The sizes are in characters.
template <class C> BOOL give_url(const Text<C> &t, C *to, DWORD *n) {
    if (!to || *n <= t.size()) { *n = static_cast<DWORD>(t.size() + 1); return fail(SMALL); }
    std::copy_n(t.c_str(), t.size() + 1, to);
    *n = static_cast<DWORD>(t.size());
    return 1;
}
template <class C> BOOL canonicalize(const C *url, C *to, DWORD *n, DWORD flags) { return url && n ? give_url(canonical(Text<C>(url), flags), to, n) : fail(BAD_PARAMETER); }
template <class C> BOOL combined(const C *base, const C *relative, C *to, DWORD *n, DWORD flags) { return base && relative && n ? give_url(canonical(combine(canonical(Text<C>(base), flags | ICU_NO_ENCODE), canonical(Text<C>(relative), ICU_NO_ENCODE | ICU_NO_META)), flags), to, n) : fail(BAD_PARAMETER); }
BOOL InternetCanonicalizeUrlA(const char *u, char *t, DWORD *n, DWORD f) { return canonicalize(u, t, n, f); }
BOOL InternetCanonicalizeUrlW(const WCHAR *u, WCHAR *t, DWORD *n, DWORD f) { return canonicalize(u, t, n, f); }
BOOL InternetCombineUrlA(const char *b, const char *r, char *t, DWORD *n, DWORD f) { return combined(b, r, t, n, f); }
BOOL InternetCombineUrlW(const WCHAR *b, const WCHAR *r, WCHAR *t, DWORD *n, DWORD f) { return combined(b, r, t, n, f); }
BOOL InternetCrackUrlA(const char *u, DWORD n, DWORD f, mbi::io<ComponentsA> c) { return answer(crack(u, n, f, c.to, false)); }
BOOL InternetCrackUrlW(const WCHAR *u, DWORD n, DWORD f, mbi::io<ComponentsW> c) { return answer(crack(u, n, f, c.to, false)); }
BOOL InternetCreateUrlA(const ComponentsA *c, DWORD f, char *t, DWORD *n) { return answer(create(c, f, t, n, false)); }
BOOL InternetCreateUrlW(const ComponentsW *c, DWORD f, WCHAR *t, DWORD *n) { return answer(create(c, f, t, n, false)); }

// Dates.
template <class C> BOOL time_text(const SYSTEMTIME *t, DWORD form, C *to, DWORD room) {
    if (!t || form || !to) return fail(BAD_PARAMETER);
    auto s = http_date(*t);
    if (s.empty()) return fail(BAD_PARAMETER);
    DWORD n = room;
    return answer(give<C>(s, to, &n));
}
template <class C> BOOL text_time(const C *t, SYSTEMTIME *to, DWORD) { return !t || !to ? fail(BAD_PARAMETER) : parse_date(bytes(t), *to) ? 1 : fail(BAD_PARAMETER); }
BOOL InternetTimeFromSystemTimeA(const SYSTEMTIME *t, DWORD f, char *o, DWORD n) { return time_text(t, f, o, n); }
BOOL InternetTimeFromSystemTimeW(const SYSTEMTIME *t, DWORD f, WCHAR *o, DWORD n) { return time_text(t, f, o, n); }
BOOL InternetTimeToSystemTimeA(const char *t, SYSTEMTIME *o, DWORD r) { return text_time(t, o, r); }
BOOL InternetTimeToSystemTimeW(const WCHAR *t, SYSTEMTIME *o, DWORD r) { return text_time(t, o, r); }

// Cookies.
constexpr DWORD COOKIE_HTTPONLY = 0x2000;
template <class C> bool cookie_url(const C *t, Url &u) { return t && parse(bytes(canonical(Text<C>(t), 0).c_str()), u); }
template <class C> BOOL set_cookie(const C *url, const C *name, const C *data, DWORD flags) {
    Url u;
    if (!data || !url) return fail(BAD_PARAMETER);
    if (!cookie_url(url, u)) return fail(INVALID_URL);
    auto line = name && *name ? bytes(name) + "=" + bytes(data) : bytes(data);
    if (flags & COOKIE_HTTPONLY) line += "; httponly";
    return jar()->take(u, line, true) ? 1 : fail(12162);        // ERROR_HTTP_COOKIE_DECLINED
}
template <class C> BOOL get_cookie(const C *url, const C *name, C *to, DWORD *n, DWORD flags) {
    Url u;
    if (!url || !n) return fail(BAD_PARAMETER);
    if (!cookie_url(url, u)) return fail(INVALID_URL);
    std::string text;
    auto wanted = bytes(name);
    for (auto &c : jar()->of(u, flags & COOKIE_HTTPONLY)) if (wanted.empty() || c.name == wanted) text += (text.empty() ? "" : "; ") + (c.name.empty() ? "" : c.name + "=") + c.value;
    if (text.empty()) return fail(NO_MORE_ITEMS);
    auto t = as<C>(text);
    // The size that is needed is in bytes, though the buffer's is in characters.
    auto need = static_cast<DWORD>((t.size() + 1) * sizeof(C));
    if (!to) { *n = need; return 1; }
    if (*n <= t.size()) { *n = need; return fail(SMALL); }
    std::copy_n(t.c_str(), t.size() + 1, to);
    *n = static_cast<DWORD>(t.size() + 1);
    return 1;
}
BOOL InternetSetCookieA(const char *u, const char *n, const char *d) { return set_cookie(u, n, d, 0); }
BOOL InternetSetCookieW(const WCHAR *u, const WCHAR *n, const WCHAR *d) { return set_cookie(u, n, d, 0); }
BOOL InternetGetCookieA(const char *u, const char *n, char *t, DWORD *s) { return get_cookie<char>(u, nullptr, t, s, 0); }
BOOL InternetGetCookieW(const WCHAR *u, const WCHAR *n, WCHAR *t, DWORD *s) { return get_cookie<WCHAR>(u, nullptr, t, s, 0); }
// InternetCookieState: ACCEPT 1, REJECT 5.
DWORD InternetSetCookieExA(const char *u, const char *n, const char *d, DWORD f, uintptr_t) { return set_cookie(u, n, d, f) ? 1 : 5; }
DWORD InternetSetCookieExW(const WCHAR *u, const WCHAR *n, const WCHAR *d, DWORD f, uintptr_t) { return set_cookie(u, n, d, f) ? 1 : 5; }
BOOL InternetGetCookieExA(const char *u, const char *n, char *t, DWORD *s, DWORD f, void *) { return get_cookie(u, n, t, s, f); }
BOOL InternetGetCookieExW(const WCHAR *u, const WCHAR *n, WCHAR *t, DWORD *s, DWORD f, void *) { return get_cookie(u, n, t, s, f); }
static_assert(sizeof(COOKIE2) == 48);
void InternetFreeCookies(void *c, DWORD) { free_program_memory(c); }
DWORD InternetGetCookieEx2(const WCHAR *url, const WCHAR *name, DWORD flags, mbi::out<void *> out, DWORD *count) {
    Url u;
    if (!url || !out || !count) return BAD_PARAMETER;
    *out = nullptr;
    *count = 0;
    if (!cookie_url(url, u)) return INVALID_URL;
    auto wanted = bytes(name);
    auto all = jar()->of(u, flags & COOKIE_HTTPONLY);
    std::erase_if(all, [&](const Jar::Cookie &c) { return !wanted.empty() && c.name != wanted; });
    // One block: the structures, then their texts.
    std::vector<std::u16string> texts;
    size_t head = all.size() * size_in_program<COOKIE2>(32), n = head;
    for (auto &c : all) for (auto *t : { &c.name, &c.value, &c.domain, &c.path }) { texts.push_back(as<WCHAR>(*t)); n += (texts.back().size() + 1) * 2; }
    if (all.empty()) return OK;
    auto *block = static_cast<uint8_t *>(program_memory(n));
    if (!block) return NO_MEMORY;
    std::vector<COOKIE2> c(all.size());
    auto *at = reinterpret_cast<WCHAR *>(block + head);
    auto put = [&](const std::u16string &t) { auto *p = at; std::copy_n(t.c_str(), t.size() + 1, at); at += t.size() + 1; return p; };
    for (size_t i = 0; i < all.size(); i++) {
        c[i].name = put(texts[4 * i]); c[i].value = put(texts[4 * i + 1]); c[i].domain = put(texts[4 * i + 2]); c[i].path = put(texts[4 * i + 3]);
        c[i].flags = (all[i].secure ? 1u : 0u) | (all[i].http_only ? COOKIE_HTTPONLY : 0u) | (all[i].host_only ? 0x4000u : 0u);
        c[i].has_expires = all[i].expires != 0;
        if (all[i].expires) c[i].expires = file_time(all[i].expires);
    }
    put_structures(c.data(), block, c.size());
    *out = block;
    *count = static_cast<DWORD>(all.size());
    return OK;
}
DWORD InternetSetCookieEx2(const WCHAR *url, const COOKIE2 *c, const WCHAR *, DWORD flags, DWORD *state) {
    Url u;
    if (!url || !c || !state) return BAD_PARAMETER;
    if (!cookie_url(url, u)) return INVALID_URL;
    auto line = (c->name ? bytes(c->name) + "=" : "") + bytes(c->value);
    if (c->domain && *c->domain) line += "; domain=" + bytes(c->domain);
    if (c->path && *c->path) line += "; path=" + bytes(c->path);
    if (c->flags & 1) line += "; secure";
    if ((c->flags | flags) & COOKIE_HTTPONLY) line += "; httponly";
    if (c->has_expires) {
        auto s = static_cast<int64_t>((static_cast<uint64_t>(c->expires.high) << 32 | c->expires.low) / 10000000) - 11644473600;
        line += "; max-age=" + std::to_string(s - time(nullptr));
    }
    *state = jar()->take(u, line, true) ? 1 : 5;
    return OK;
}

// Whether there is a network.
template <class C> BOOL connected_state(DWORD *flags, C *name, DWORD n) {
    bool on = connected();
    // INTERNET_CONNECTION_LAN 2, _PROXY 4, _OFFLINE 0x20.
    if (flags) *flags = on ? 2 | (system_proxy().servers.empty() ? 0u : 4u) : 0x20;
    if (name && n) { auto t = as<C>(on ? "LAN Connection" : ""); size_t k = std::min<size_t>(t.size(), n - 1); std::copy_n(t.c_str(), k, name); name[k] = 0; }
    return on ? 1 : fail(DISCONNECTED);
}
BOOL InternetGetConnectedState(DWORD *f, DWORD) { return connected_state<char>(f, nullptr, 0); }
BOOL InternetGetConnectedStateExA(DWORD *f, char *t, DWORD n, DWORD) { return connected_state(f, t, n); }
BOOL InternetGetConnectedStateExW(DWORD *f, WCHAR *t, DWORD n, DWORD) { return connected_state(f, t, n); }
DWORD InternetAttemptConnect(DWORD) { return connected() ? OK : DISCONNECTED; }
template <class C> BOOL check_connection(const C *url, DWORD flags) {
    if (!url) return connected() ? 1 : fail(DISCONNECTED);
    Url u;
    if (!cookie_url(url, u)) return fail(INVALID_URL);
    Target t;
    t.host = u.host;
    t.port = u.port;
    t.hop = hops({}, u)[0];
    return answer(make_wire(t)->connect(10000));
}
BOOL InternetCheckConnectionA(const char *u, DWORD f, DWORD) { return check_connection(u, f); }
BOOL InternetCheckConnectionW(const WCHAR *u, DWORD f, DWORD) { return check_connection(u, f); }

// No answer of HTTP goes there, only FTP's.
template <class C> BOOL last_response(DWORD *error, C *to, DWORD *n) {
    if (!error || !n) return fail(BAD_PARAMETER);
    *error = 0;
    if (to && *n) *to = 0;
    *n = 0;
    return 1;
}
BOOL InternetGetLastResponseInfoA(DWORD *e, char *t, DWORD *n) { return last_response(e, t, n); }
BOOL InternetGetLastResponseInfoW(DWORD *e, WCHAR *t, DWORD *n) { return last_response(e, t, n); }

// Asks about what is wrong with a certificate by user32's MessageBox. There is no dialog for names and passwords.
DWORD InternetErrorDlg(HWND window, HANDLE request, DWORD error, DWORD flags, void *) {
    DWORD wrong_handle;
    auto r = table.use<Request>(request, wrong_handle);
    if (request && !r) return BAD_HANDLE;
    if (!window && !(flags & 8)) return BAD_HANDLE;
    DWORD ignore = 0;
    const WCHAR *what = nullptr;
    switch (error) {
        case CERT_AUTHORITY: ignore = IGNORE_CA; what = u"The security certificate of this server was issued by an authority that isn't trusted. Continue?"; break;
        case CERT_NAME: ignore = IGNORE_NAME; what = u"The security certificate of this server is for another name. Continue?"; break;
        case CERT_DATE: ignore = IGNORE_DATE; what = u"The security certificate of this server has expired or isn't valid yet. Continue?"; break;
        case CLIENT_CERT_NEEDED: return OK;
        case OK: {
            auto e = r ? r->current() : nullptr;
            int status = 0;
            if (e) { std::lock_guard g(e->lock); if (e->response) status = e->response->status; }
            return status == 401 || status == 407 ? CANCELLED_BY_USER : OK;
        }
        default: return CANCELLED_BY_USER;
    }
    if (!r || !window || flags & 8) return CANCELLED_BY_USER;
    static const mbi_addr box = program_function("user32.dll", "MessageBoxW");
    uint64_t v[] = { window, reinterpret_cast<uint64_t>(what), reinterpret_cast<uint64_t>(u"Security Alert"), 0x134 };       // MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2
    if (!box || host->call_program(box, "ikWWI", v) != 6) return CANCELLED_BY_USER;
    std::lock_guard g(r->lock);
    r->options.s.ignore |= ignore;
    return RESEND;                                              // ERROR_INTERNET_FORCE_RETRY
}

} // namespace

bool of_wininet(uint64_t h) { return table.get(h) != nullptr; }

std::vector<mbi_export> wininet_exports() {
#define BOTH(name) MBI_EXPORT(name##A, name##A), MBI_EXPORT(name##W, name##W)
#define ONE(name) MBI_EXPORT(name, name)
    return {
        BOTH(InternetOpen), BOTH(InternetConnect), BOTH(HttpOpenRequest), BOTH(HttpAddRequestHeaders), BOTH(HttpSendRequest), BOTH(HttpSendRequestEx),
        ONE(HttpEndRequestA), MBI_EXPORT(HttpEndRequestW, HttpEndRequestA), ONE(InternetWriteFile), ONE(InternetReadFile), BOTH(InternetReadFileEx), ONE(InternetQueryDataAvailable),
        ONE(InternetSetFilePointer), BOTH(InternetOpenUrl), ONE(InternetCloseHandle), BOTH(HttpQueryInfo),
        MBI_EXPORT(InternetSetStatusCallback, InternetSetStatusCallbackA), BOTH(InternetSetStatusCallback), BOTH(InternetQueryOption), BOTH(InternetSetOption), BOTH(InternetSetOptionEx),
        BOTH(InternetCanonicalizeUrl), BOTH(InternetCombineUrl), BOTH(InternetCrackUrl), BOTH(InternetCreateUrl),
        MBI_EXPORT(InternetTimeFromSystemTime, InternetTimeFromSystemTimeA), BOTH(InternetTimeFromSystemTime), MBI_EXPORT(InternetTimeToSystemTime, InternetTimeToSystemTimeA), BOTH(InternetTimeToSystemTime),
        BOTH(InternetSetCookie), BOTH(InternetGetCookie), BOTH(InternetSetCookieEx), BOTH(InternetGetCookieEx), ONE(InternetFreeCookies), ONE(InternetGetCookieEx2), ONE(InternetSetCookieEx2),
        ONE(InternetGetConnectedState), MBI_EXPORT(InternetGetConnectedStateEx, InternetGetConnectedStateExA), BOTH(InternetGetConnectedStateEx), ONE(InternetAttemptConnect), BOTH(InternetCheckConnection),
        BOTH(InternetGetLastResponseInfo), ONE(InternetErrorDlg),
    };
}

std::vector<mbi_structure> wininet_structures() {
#define KINDS(T) mbi::structure<T<char>>, mbi::structure<T<WCHAR>>
    return { KINDS(Components), KINDS(Buffers), KINDS(CertificateInfo), KINDS(ProxyInfo), mbi::structure<FILETIME>, KINDS(ConnOption), KINDS(ConnOptions), mbi::structure<COOKIE2> };
}

} // namespace net
