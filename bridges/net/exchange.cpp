// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// One HTTP/1.1 request and its answer, by RFC 9110 and 9112: the head, the body in its three framings, redirects,
// logins and decompression.
#include <algorithm>
#include <chrono>
#include <cstring>
#include <zlib.h>
#include "http2.hpp"
#include "socket.hpp"

asm(".linker_option \"-lz\"");

namespace net {

constexpr size_t PIECE = 65536;
constexpr size_t MOST_DRAINED = 65536;                          // of a body nobody wants, to use its connection again

Exchange::~Exchange() { finish(); end_inflater(); }
void Exchange::end_inflater() {
    if (!inflater) return;
    inflateEnd(static_cast<z_stream *>(inflater));
    delete static_cast<z_stream *>(inflater);
    inflater = nullptr;
}
void Exchange::cancel() {
    stopped = true;
    std::lock_guard g(wire_lock);
    if (wire) wire->interrupt();
}
void Exchange::drop_wire() {
    std::shared_ptr<Wire> gone;
    { std::lock_guard g(wire_lock); gone.swap(wire); }
    if (!gone || gone->is_stream) return;                       // the connection stays
    if (!stopped) events.closing();
    gone.reset();
    if (!stopped) events.closed();
}

bool Exchange::elsewhere() {
    if (!wire) return false;
    if (wire->reset_code) { std::lock_guard g(lock); reset_code = *wire->reset_code; }
    auto advice = wire->advice;
    if (advice == Wire::nothing || written || stopped || moved++ > 2) return false;
    if (advice == Wire::older) older = true;
    drop_wire();
    return true;
}

DWORD Exchange::open_wire(bool fresh) {
    if (stopped) return CANCELLED;
    Target t;
    t.secure = url.secure();
    t.host = url.host;
    t.port = url.port;
    t.ignore = settings.ignore & IGNORE_ALL;
    t.protocols = settings.protocols;
    t.revocation = settings.revocation;
    if (t.secure) t.client = settings.client;
    t.http2 = settings.http2 && !older && t.secure && upgrade.empty() && (!t.client.identity || settings.http2_with_certificate);
    const bool only_new = settings.http2_required;
    if (only_new && !t.http2) return PROTOCOL_MISMATCH;
    // What speaks HTTP no longer has to pass a proxy unseen.
    const bool tunnel = t.secure || !upgrade.empty();
    DWORD error = CANNOT_CONNECT;
    for (auto &h : hops(settings.proxy, url)) {
        hop = t.hop = h;
        t.tunnel = h.kind == Hop::http && tunnel;
        if (t.tunnel) { t.agent = settings.agent; if (proxy.given) t.login = std::make_shared<Login>(proxy); }
        { std::lock_guard g(lock); via_proxy = h.kind != Hop::direct; }
        auto keep_facts = [&](const Wire &w) { std::lock_guard g(lock); security = w.security; remote = w.remote; local = w.local; remote_port = w.remote_port; local_port = w.local_port; http2 = w.is_stream; };
        // One that is logged in for this name is the best.
        std::shared_ptr<Wire> old;
        for (int i = 0; !fresh && !old && i < 4; i++) {
            if ((i & 1 && !server.given) || (i & 2 && !(proxy.given && h.kind == Hop::http))) continue;
            t.owner = i & 1 ? server.owner() : "";
            t.proxy_owner = i & 2 ? proxy.owner() : "";
            if (t.http2) old = http2::on_known(t, settings.match, settings.marked, settings.http2_queue);
            if (!old && !only_new) old = pooled(t.key(), settings.match, settings.marked);
        }
        t.owner.clear();
        t.proxy_owner.clear();
        if (old) {
            std::lock_guard g(wire_lock);
            wire = old;
            if (!settings.group.empty() && !wire->is_stream) wire->group = settings.group;
            if (stopped) return CANCELLED;
            keep_facts(*wire);
            return OK;
        }
        auto made = make_wire(t);
        made->group = settings.group.empty() ? settings.match : settings.group;
        { std::lock_guard g(wire_lock); if (stopped) return CANCELLED; wire = made; }
        auto &name = h.kind == Hop::direct ? url.host : h.host;
        events.resolving(name);
        error = made->connect(settings.connect_timeout);
        keep_facts(*made);
        if (t.login && error != TIMEOUT && error != CANCELLED) {
            if (!error && !t.login->header.empty()) made->target.proxy_owner = proxy.owner();
            proxy = *t.login;
            if (!error) proxy.done();
        }
        if (!error) {
            events.resolved(name, made->remote);
            events.connecting(made->remote, made->remote_port);
            events.connected(made->remote, made->remote_port);
            if (only_new && !made->http2) { drop_wire(); return PROTOCOL_MISMATCH; }
            if (made->http2) {
                auto stream = http2::on_new(made, settings.http2_keep_alive);
                std::lock_guard g(wire_lock);
                wire = stream;
                std::lock_guard h(lock);
                http2 = true;
            }
            return stopped ? CANCELLED : OK;
        }
        int refused = made->refusal.status;
        if (refused == 407) {
            // As if the server had said it: the program sees the status and may log in.
            auto r = std::make_shared<Response>(made->refusal);
            { std::lock_guard g(lock); response = r; }
            std::lock_guard g(wire_lock);
            wire.reset();
            return LOGIN_FAILURE;
        }
        { std::lock_guard g(wire_lock); wire.reset(); }
        if (error == CANCELLED) return error;
        if (error == INVALID_CERT) {
            DWORD wrong = made->security.wrong;
            events.insecure(wrong);
            if (settings.of_winhttp) return SECURE_FAILURE;
            return wrong & WRONG_CA ? CERT_AUTHORITY : wrong & WRONG_NAME ? CERT_NAME : wrong & WRONG_DATE ? CERT_DATE : wrong & WRONG_REVOKED ? CERT_REVOKED : static_cast<DWORD>(INVALID_CERT);
        }
        if (error == CHANNEL_ERROR) { events.insecure(WRONG_CHANNEL); return settings.of_winhttp ? SECURE_FAILURE : CHANNEL_ERROR; }
        if (error == CLIENT_CERT_NEEDED || error == NO_PRIVATE_KEY) return error;
    }
    return error;
}

// Bytes that would end the line or the word they are in.
static std::string one_line(std::string t) { std::erase_if(t, [](char c) { return c == '\r' || c == '\n' || !c; }); return t; }
static std::string one_word(const std::string &t) {
    std::string o;
    char x[4];
    for (char c : t) if (static_cast<uint8_t>(c) <= 32 || c == 127) { snprintf(x, sizeof x, "%%%02X", static_cast<uint8_t>(c)); o += x; } else o += c;
    return o;
}

std::string Exchange::make_head(bool with_body) {
    bool plain_proxy = hop.kind == Hop::http && !url.secure() && upgrade.empty();
    Asked a{ one_word(method), one_word(plain_proxy ? url.text() : url.path), version, headers };
    auto add = [&](const char *name, const std::string &value) { if (!value.empty() && !find(a.headers, name)) a.headers.push_back({ name, value }); };
    if (settings.decode == Settings::winhttp) set(a.headers, "Accept-Encoding", settings.decode_kinds == 1 ? "gzip" : settings.decode_kinds == 2 ? "deflate" : "gzip, deflate");
    add("User-Agent", settings.agent);
    add("Host", url.authority());
    if (!with_body) { remove(a.headers, "Transfer-Encoding"); set(a.headers, "Content-Length", "0"); }
    bool chunked = has_token(a.headers, "Transfer-Encoding", "chunked");
    if (with_body && !chunked && total != UNKNOWN && (total || method == "POST" || method == "PUT")) set(a.headers, "Content-Length", std::to_string(total));
    if (!upgrade.empty()) {
        set(a.headers, "Connection", "Upgrade");
        set(a.headers, "Upgrade", "websocket");
        set(a.headers, "Sec-WebSocket-Version", "13");
        set(a.headers, "Sec-WebSocket-Key", upgrade);
        remove(a.headers, "Sec-WebSocket-Extensions");
    }
    add("Connection", settings.keep_alive ? "Keep-Alive" : "Close");
    add("Authorization", server.header);
    if (plain_proxy) add("Proxy-Authorization", proxy.header);
    DWORD sent_cookies = 0;
    if (settings.jar) {
        auto c = settings.jar->header(url);
        if (!c.empty()) {
            sent_cookies = static_cast<DWORD>(std::count(c.begin(), c.end(), ';')) + 1;
            auto *own = const_cast<std::string *>(find(a.headers, "Cookie"));
            if (own) *own += "; " + c; else a.headers.push_back({ "Cookie", c });
        }
    }
    std::string head = a.method + " " + a.target + " " + a.version + "\r\n";
    for (auto &h : a.headers) head += one_line(h.name) + ": " + one_line(h.value) + "\r\n";
    head += "\r\n";
    { std::lock_guard g(lock); asked = std::move(a); }
    if (sent_cookies) events.cookies_sent(sent_cookies);
    return head;
}

// With TLS 1.3 a server refuses a certificate, or that there is none, once the connection is there.
static DWORD refused(DWORD e, const Wire &w) { return (e == ABORTED || e == RESET) && w.security.client_cert_asked && !w.used ? static_cast<DWORD>(CLIENT_CERT_NEEDED) : e; }

DWORD Exchange::transmit(bool fresh) {
    for (;;) {
        head_sent = false;
        // A login that belongs to the connection goes on there.
        bool stays = wire && (server.bound() || proxy.bound());
        if (!stays) if (DWORD e = open_wire(fresh)) {
            // The proxy asked for a login before it connects.
            if (e == LOGIN_FAILURE && wants_auth(*response, true)) continue;
            return e;
        }
        const bool with_body = !((server.more || proxy.more) && (body_n || total));
        const DWORD n = with_body ? body_n : 0;
        auto first = make_head(with_body);
        size_t head = first.size();
        bool joined = n && n <= PIECE;
        if (joined) first.append(static_cast<const char *>(body), n);
        events.sending();
        bool used = wire->used;
        DWORD e = wire->put(first.data(), first.size(), settings.send_timeout);
        if (!e && n && !joined) e = wire->put(body, n, settings.send_timeout);
        if (e && elsewhere()) { fresh = true; continue; }
        if (e && used && !fresh && !stays && (e == ABORTED || e == RESET)) { drop_wire(); fresh = true; continue; }
        if (e) { e = refused(e, *wire); drop_wire(); return stopped ? static_cast<DWORD>(CANCELLED) : e; }
        events.sent(static_cast<DWORD>(head + n));
        head_sent = true;
        if (stopped) return CANCELLED;
        if (with_body) return OK;
        // The body waits for the login's end.
        auto r = std::make_unique<Response>();
        if ((e = read_answer(*r))) { drop_wire(); return stopped ? static_cast<DWORD>(CANCELLED) : e; }
        if ((r->status == 401 || r->status == 407)) {
            body_begins(*r);
            if (wants_auth(*r, r->status == 407)) { if (server.bound() && wire && wire->is_stream) { older = true; drop_wire(); } else if ((e = drain())) return e; continue; }
        }
        early = std::move(r);
        return OK;
    }
}

DWORD Exchange::send(const void *b, DWORD n, uint64_t all) {
    if (stopped) return CANCELLED;
    if (!goes_on) finish();
    body = b;
    body_n = b ? n : 0;
    total = all;
    written = 0;
    if (!goes_on) redirects = 0;
    early.reset();
    again = false;
    moved = 0;
    if (!goes_on) {
        older = false;
        server = {}, proxy = {};
        server.given = settings.has_user && settings.authenticate;
        server.only = settings.scheme;
        server.user = settings.user;
        server.pass = settings.pass;
        proxy.proxy = true;
        proxy.given = settings.has_proxy_user && settings.authenticate_proxy;
        proxy.only = settings.proxy_scheme;
        proxy.user = settings.proxy_user;
        proxy.pass = settings.proxy_pass;
        // Basic alone was wanted, which needs no question.
        for (auto *l : { &server, &proxy }) if (l->given && l->only == BASIC) l->header = "Basic " + base64(l->user + ":" + l->pass);
    }
    goes_on = false;
    { std::lock_guard g(lock); response.reset(); }
    DWORD e = transmit(false);
    // A proxy's 407 instead of a connection is an answer without a body.
    return e == LOGIN_FAILURE && response ? OK : e;
}
DWORD Exchange::write(const void *data, DWORD n) {
    if ((!head_sent && response) || early) return OK;
    if (!head_sent || !wire) return WRONG_STATE;
    DWORD e = wire->put(data, n, settings.send_timeout);
    if (!e) written += n;
    return stopped ? static_cast<DWORD>(CANCELLED) : e;
}

DWORD Exchange::more(DWORD timeout) {
    DWORD e = wire->fill(timeout);
    return stopped ? static_cast<DWORD>(CANCELLED) : e;
}
DWORD Exchange::read_head(Response &out) {
    using clock = std::chrono::steady_clock;
    auto start = clock::now();
    size_t end, searched = 0;
    for (;;) {
        // Empty lines before the status line don't count.
        while (wire->have() && (wire->in[wire->at] == '\r' || wire->in[wire->at] == '\n')) wire->at++;
        size_t lf = wire->in.find("\n", wire->at + searched);
        end = std::string::npos;
        while (lf != std::string::npos) {
            size_t k = lf + 1;
            if (k < wire->in.size() && wire->in[k] == '\r') k++;
            if (k < wire->in.size() && wire->in[k] == '\n') { end = k + 1; break; }
            lf = wire->in.find("\n", lf + 1);
        }
        if (end != std::string::npos && end - wire->at > settings.most_head) return HEAD_TOO_LARGE;
        if (end != std::string::npos) break;
        if (wire->have() > settings.most_head) return HEAD_TOO_LARGE;
        if (wire->have() >= 5 && !same(wire->in.substr(wire->at, 5), "HTTP/")) return INVALID_RESPONSE;
        if (wire->ended) return wire->have() ? static_cast<DWORD>(INVALID_RESPONSE) : ABORTED;
        searched = wire->have() > 3 ? wire->have() - 3 : 0;
        DWORD wait = settings.receive_timeout ? settings.receive_timeout : FOREVER;
        if (settings.response_timeout && settings.response_timeout != FOREVER) {
            auto gone = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - start).count();
            if (gone >= settings.response_timeout) return TIMEOUT;
            wait = std::min(wait, settings.response_timeout - static_cast<DWORD>(gone));
        }
        if (DWORD e = more(wait)) return e;
    }
    auto head = wire->in.substr(wire->at, end - wire->at);
    size_t line_end = head.find('\n');
    auto line = trim(head.substr(0, line_end));
    size_t s = line.find(' ');
    if (!same(line.substr(0, 5), "HTTP/") || s == std::string::npos) return INVALID_RESPONSE;
    out.version = line.substr(0, s);
    auto rest = trim(line.substr(s));
    if (rest.size() < 3 || !isdigit(static_cast<uint8_t>(rest[0])) || !isdigit(static_cast<uint8_t>(rest[1])) || !isdigit(static_cast<uint8_t>(rest[2]))) return INVALID_RESPONSE;
    out.status = atoi(rest.substr(0, 3).c_str());
    out.reason = trim(rest.substr(3));
    for (size_t i = line_end + 1; i < head.size();) {
        size_t e = std::min(head.find('\n', i), head.size());
        auto one = head.substr(i, e - i);
        i = e + 1;
        if (!one.empty() && one.back() == '\r') one.pop_back();
        if (one.empty()) continue;
        // A line that begins with a blank goes on with the one before.
        if ((one[0] == ' ' || one[0] == '\t') && !out.headers.empty()) { out.headers.back().value += " " + trim(one); continue; }
        size_t c = one.find(':');
        if (c == std::string::npos) continue;
        out.headers.push_back({ trim(one.substr(0, c)), trim(one.substr(c + 1)) });
    }
    wire->at = end;
    return OK;
}

void Exchange::body_begins(Response &r) {
    ready_bytes.clear();
    ready_at = 0;
    end_inflater();
    inflated_any = false;
    left = 0;
    auto *n = find(r.headers, "Content-Length");
    if (method == "HEAD" || r.status / 100 == 1 || r.status == 204 || r.status == 304) framing = none;
    else if (settings.http2_to_end && wire && wire->is_stream) framing = open;
    else if (has_token(r.headers, "Transfer-Encoding", "chunked")) { framing = chunked; chunk = chunk_size; }
    else if (n && !n->empty() && isdigit(static_cast<uint8_t>((*n)[0]))) { framing = sized; left = strtoull(n->c_str(), nullptr, 10); }
    else framing = open;
    keep = settings.keep_alive && framing != open && !has_token(r.headers, "Connection", "close") && !has_token(asked.headers, "Connection", "close") &&
        (r.version != "HTTP/1.0" || has_token(r.headers, "Connection", "keep-alive") || has_token(r.headers, "Proxy-Connection", "keep-alive"));
    body_done = framing == none || (framing == sized && !left);

    // Decompression, if it is wanted.
    auto *kind = find(r.headers, "Content-Encoding");
    DWORD is = !kind ? 0 : same(*kind, "gzip") || same(*kind, "x-gzip") ? 1 : same(*kind, "deflate") ? 2 : 0;
    bool decode = settings.decode != Settings::no && is & settings.decode_kinds && framing != none;
    if (settings.decode == Settings::wininet)
        decode = decode && (has_token(asked.headers, "Accept-Encoding", *kind)) && !find(r.headers, "Content-Encoding", 1) && !has_token(r.headers, "Cache-Control", "no-transform") && !find(r.headers, "Content-Range");
    { std::lock_guard g(lock); decoded = decode; encoded_length = decode && framing == sized ? left : 0; }
    if (decode) {
        auto *z = new z_stream();
        if (inflateInit2(z, 15 + 32) != Z_OK) { delete z; z = nullptr; }       // gzip or zlib, as it begins
        inflater = z;
        if (settings.decode == Settings::wininet) { remove(r.headers, "Content-Encoding"); remove(r.headers, "Content-Length"); }
    }
}
void Exchange::body_ends() {
    body_done = true;
    if (!wire) return;
    if (wire->is_stream) { wire->rest(); drop_wire(); return; }
    // A login goes on with it, if the server lets it.
    if (keep && !wire->ended && (server.bound() || proxy.bound())) return;
    if (!keep || wire->have() || wire->ended) { drop_wire(); return; }
    std::shared_ptr<Wire> w;
    { std::lock_guard g(wire_lock); if (stopped) return; w.swap(wire); }
    to_pool(std::move(w));
}
DWORD Exchange::drain() {
    char t[4096];
    for (size_t sum = 0; !body_done && sum < MOST_DRAINED;) {
        if (framing == open || (framing == sized && left > MOST_DRAINED)) break;
        size_t n = 0;
        if (raw(t, sizeof t, &n)) break;
        sum += n;
    }
    if (!body_done) drop_wire(); else if (wire) body_ends();
    body_done = true;
    return stopped ? static_cast<DWORD>(CANCELLED) : OK;
}
void Exchange::finish() {
    if (wire && head_sent && !body_done && framing == sized && wire->have() >= left) { wire->at += left; left = 0; body_ends(); }
    if (wire) drop_wire();
    body_done = true;
    head_sent = false;
}

std::shared_ptr<Wire> Exchange::take_wire() {
    std::shared_ptr<Wire> w;
    std::lock_guard g(wire_lock);
    if (!stopped) w.swap(wire);
    return w;
}

void Exchange::go_on(Exchange &from) {
    if (!from.again) return;
    from.again = false;
    server = std::move(from.server);
    proxy = std::move(from.proxy);
    hop = from.hop;
    older = from.older;
    goes_on = true;
    if ((redirects = from.redirects)) {
        // It was sent elsewhere, where what was for the first server alone doesn't go.
        if (!same(url.host, from.url.host) || url.port != from.url.port || url.secure() != from.url.secure()) for (auto *h : { "Host", "Authorization" }) remove(headers, h);
        url = from.url;
    }
    std::shared_ptr<Wire> w;
    if (server.bound() || proxy.bound()) w = from.take_wire();
    std::lock_guard g(wire_lock);
    wire = std::move(w);
}

bool Exchange::wants_auth(const Response &r, bool of_proxy) {
    auto connect = of_proxy && (url.secure() || !upgrade.empty());
    auto target = connect ? (url.host.find(':') != std::string::npos ? "[" + url.host + "]" : url.host) + ":" + std::to_string(url.port) : one_word(of_proxy ? url.text() : url.path);
    auto &login = of_proxy ? proxy : server;
    auto before = login.header;
    // What was said already isn't said again.
    auto service = "HTTP/" + (of_proxy ? hop.host : url.host);
    if (!of_proxy && settings.port_in_service) service += ":" + std::to_string(url.port);
    if (!login.next(r.headers, connect ? "CONNECT" : method, target, service, !of_proxy && url.secure() && wire ? wire->security.certificate.der : "")) return false;
    if (login.bound()) { std::lock_guard g(lock); (of_proxy ? proxy_service : this->service) = service; }
    return login.header != before;
}

DWORD Exchange::read_answer(Response &r) {
    for (;;) {
        r = {};
        if (DWORD e = read_head(r)) return e;
        events.received(static_cast<DWORD>(wire->in.size()));
        if (stopped) return CANCELLED;
        if (r.status / 100 != 1 || r.status == 101) return OK;
        events.intermediate(static_cast<DWORD>(r.status));
    }
}

DWORD Exchange::receive() {
    if (!head_sent) return response ? OK : WRONG_STATE;
    for (;;) {
        events.receiving();
        Response r;
        bool used = wire->used && !wire->have();
        DWORD e = OK;
        if (early) { r = std::move(*early); early.reset(); } else e = read_answer(r);
        if (e) {
            if (elsewhere()) { if ((e = transmit(true))) return e; continue; }
            // The server closed a connection that rested, as our request came.
            if (used && !wire->have() && !written && (e == ABORTED || e == RESET) && !stopped) {
                drop_wire();
                if ((e = transmit(true))) return e;
                continue;
            }
            e = refused(e, *wire);
            drop_wire();
            return stopped ? static_cast<DWORD>(CANCELLED) : e;
        }
        // Whose login the connection has now.
        if (r.status != 407 && proxy.bound()) { wire->target.proxy_owner = proxy.owner(); proxy.done(); }
        if (r.status != 407 && r.status != 401 && server.bound()) { wire->target.owner = server.owner(); server.done(); }
        if (settings.jar) {
            DWORD taken = 0;
            for (auto &h : r.headers) if (same(h.name, "Set-Cookie")) taken += settings.jar->take(url, h.value);
            if (taken) events.cookies_received(taken);
        }
        if (r.status == 101) {
            // Nothing else was asked for.
            if (upgrade.empty() || !Socket::accepts(r.headers, upgrade)) { drop_wire(); return INVALID_RESPONSE; }
            std::lock_guard g(lock);
            response = std::make_shared<Response>(r);
            return OK;
        }
        body_begins(r);
        auto now = std::make_shared<Response>(r);
        { std::lock_guard g(lock); response = now; }

        if ((r.status == 401 && wants_auth(r, false)) || (r.status == 407 && wants_auth(r, true))) {
            // NTLM logs a connection in, which HTTP/2 shares.
            if (server.bound() && wire && wire->is_stream) { older = true; drop_wire(); }
            else if ((e = drain())) return e;
            if (written) { again = true; return RESEND; }
            if ((e = transmit(false))) return e;
            continue;
        }
        // One that was refused leaves a connection that nobody else may have.
        if (server.bound() || proxy.bound()) keep = false;
        auto *location = find(r.headers, "Location");
        bool moved = r.status == 301 || r.status == 302 || r.status == 303 || r.status == 307 || r.status == 308;
        if (moved && location && !location->empty() && settings.follow) {
            Url to;
            auto text = combine(url.text(), escape(*location, false));
            if (!parse(text, to)) return REDIRECT_FAILED;
            bool less = url.secure() && !to.secure() && !settings.secure_to_plain;
            if (less && !settings.of_winhttp) return SECURE_TO_PLAIN;
            if (!less) {
                if (++redirects > settings.most_redirects) return REDIRECT_FAILED;
                bool to_get = method != "HEAD" && (r.status == 303 || (r.status < 303 && method == "POST"));
                again = !to_get && written;
                events.redirect(to.text());
                if ((e = drain())) return e;
                if (to_get) {
                    method = "GET";
                    body = nullptr;
                    body_n = 0;
                    total = 0;
                    for (auto *h : { "Content-Length", "Content-Type", "Transfer-Encoding", "Content-Encoding" }) remove(headers, h);
                    written = 0;
                }
                if (!same(to.host, url.host) || to.port != url.port || to.secure() != url.secure()) {
                    // What was for the other server alone.
                    remove(headers, "Host");
                    remove(headers, "Authorization");
                    server = {};
                }
                { std::lock_guard g(lock); url = to; }
                if (again) return RESEND;
                if ((e = transmit(false))) return e;
                continue;
            }
        }
        if (body_done) body_ends();
        return OK;
    }
}

DWORD Exchange::raw(void *to, size_t n, size_t *got) {
    *got = 0;
    if (body_done) return OK;
    if (!wire) return stopped ? static_cast<DWORD>(CANCELLED) : ABORTED;
    auto take = [&](size_t most) {
        size_t k = std::min({ n, wire->have(), most });
        memcpy(to, wire->in.data() + wire->at, k);
        wire->at += k;
        *got = k;
    };
    DWORD wait = settings.receive_timeout ? settings.receive_timeout : FOREVER;
    if (framing != chunked) {
        if (!wire->have()) {
            if (DWORD e = more(wait)) return e;
            if (!wire->have()) {
                if (framing == sized) return ABORTED;           // it ended too early
                body_ends();
                return OK;
            }
        }
        take(framing == sized ? left : SIZE_MAX);
        if (framing == sized && !(left -= *got)) body_ends();
        return OK;
    }
    for (;;) {
        if (chunk == chunk_data) {
            if (wire->have()) {
                take(left);
                if (!(left -= *got)) chunk = chunk_end;
                return OK;
            }
        } else {
            size_t e = wire->in.find('\n', wire->at);
            if (e != std::string::npos) {
                auto line = trim(wire->in.substr(wire->at, e - wire->at));
                wire->at = e + 1;
                if (chunk == chunk_end) { if (!line.empty()) return INVALID_RESPONSE; chunk = chunk_size; continue; }
                if (chunk == trailer) { if (line.empty()) { body_ends(); return OK; } continue; }
                char *end;
                if (line.empty() || !isxdigit(static_cast<uint8_t>(line[0]))) return INVALID_RESPONSE;
                left = strtoull(line.c_str(), &end, 16);
                if (*end && *end != ';' && *end != ' ' && *end != '\t') return INVALID_RESPONSE;
                chunk = left ? chunk_data : trailer;
                continue;
            }
            if (wire->have() > 16384) return INVALID_RESPONSE;
        }
        if (wire->ended) return ABORTED;
        if (DWORD e = more(wait)) return e;
    }
}

DWORD Exchange::decode_more() {
    if (!inflater) return DECODING_FAILED;
    auto *z = static_cast<z_stream *>(inflater);
    char in[16384];
    size_t n = 0;
    if (DWORD e = raw(in, sizeof in, &n)) return e;
    if (ready_at == ready_bytes.size()) { ready_bytes.clear(); ready_at = 0; }
    z->next_in = reinterpret_cast<Bytef *>(in);
    z->avail_in = static_cast<uInt>(n);
    while (z->avail_in) {
        size_t had = ready_bytes.size();
        ready_bytes.resize(had + PIECE);
        z->next_out = reinterpret_cast<Bytef *>(ready_bytes.data() + had);
        z->avail_out = PIECE;
        int r = inflate(z, Z_NO_FLUSH);
        ready_bytes.resize(had + PIECE - z->avail_out);
        if (r == Z_DATA_ERROR && !inflated_any && !z->total_out) {
            // "deflate" without zlib's header, which some servers send.
            inflated_any = true;
            inflateReset2(z, -15);
            z->next_in = reinterpret_cast<Bytef *>(in);
            z->avail_in = static_cast<uInt>(n);
            continue;
        }
        if (r == Z_STREAM_END) { inflated_any = true; if (z->avail_in) inflateReset(z); continue; }
        if (r != Z_OK && r != Z_BUF_ERROR) return DECODING_FAILED;
        if (z->total_out) inflated_any = true;
        if (r == Z_BUF_ERROR) break;
    }
    return OK;
}

DWORD Exchange::read(void *to, DWORD n, DWORD *got, bool fill) {
    *got = 0;
    if (stopped) return CANCELLED;
    auto *at = static_cast<char *>(to);
    while (*got < n) {
        if (size_t have = ready_bytes.size() - ready_at) {
            auto k = static_cast<DWORD>(std::min<size_t>(have, n - *got));
            memcpy(at + *got, ready_bytes.data() + ready_at, k);
            ready_at += k;
            *got += k;
            continue;
        }
        if (body_done || (*got && !fill && !(wire && wire->have()))) break;
        DWORD e;
        size_t k = 0;
        if (decoded) e = decode_more();
        else { e = raw(at + *got, n - *got, &k); *got += static_cast<DWORD>(k); }
        // What came before the error is given first, and the next read meets it again.
        if (e) return *got && e != CANCELLED ? OK : e;
    }
    return OK;
}
DWORD Exchange::available(DWORD *n) {
    *n = 0;
    if (stopped) return CANCELLED;
    while (ready_at == ready_bytes.size() && !body_done) {
        DWORD e;
        if (decoded) e = decode_more();
        else {
            ready_bytes.resize(PIECE);
            ready_at = 0;
            size_t k = 0;
            e = raw(ready_bytes.data(), PIECE, &k);
            ready_bytes.resize(k);
        }
        if (e) return e;
    }
    *n = static_cast<DWORD>(ready_bytes.size() - ready_at);
    return OK;
}
bool Exchange::ready(DWORD n) {
    if (stopped || body_done || ready_bytes.size() - ready_at >= n) return true;
    return !decoded && framing != chunked && wire && ready_at == ready_bytes.size() && wire->have() >= std::min<uint64_t>(n, framing == sized ? left : n);
}

} // namespace net
