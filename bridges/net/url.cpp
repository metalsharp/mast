// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Text, dates and URLs, from Microsoft's documentation of InternetCrackUrl and its like and from RFC 3986 and 7231.
#include <algorithm>
#include <cstring>
#include <ctime>
#include <arpa/inet.h>
#include "net.hpp"

namespace net {

std::string bytes(const char *t, size_t n) { return t ? std::string(t, n) : std::string(); }
std::string bytes(const WCHAR *t, size_t n) { return t ? narrow(std::u16string(t, n).c_str()) : std::string(); }
template <> std::string as<char>(const std::string &t) { return t; }
// A header that isn't UTF-8 is Latin-1.
template <> std::u16string as<WCHAR>(const std::string &t) {
    for (size_t i = 0; i < t.size();) {
        auto c = static_cast<uint8_t>(t[i]);
        size_t more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 9;
        bool good = i + more < t.size();
        for (size_t k = 1; good && k <= more; k++) good = (t[i + k] & 0xC0) == 0x80;
        if (!good) { std::u16string w; for (char x : t) w += static_cast<char16_t>(static_cast<uint8_t>(x)); return w; }
        i += more + 1;
    }
    return widen(t);
}
std::string lower(std::string t) { for (auto &c : t) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32); return t; }
bool same(const std::string &a, const std::string &b) { return a.size() == b.size() && lower(a) == lower(b); }
std::string trim(const std::string &t) {
    size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : t.substr(a, b - a + 1);
}
std::vector<std::string> split(const std::string &t, const char *at) {
    std::vector<std::string> out;
    for (size_t i = 0; i <= t.size();) {
        size_t e = std::min(t.find_first_of(at, i), t.size());
        auto part = trim(t.substr(i, e - i));
        if (!part.empty()) out.push_back(part);
        i = e + 1;
    }
    return out;
}
bool matches(const std::string &pattern, const std::string &text) {
    size_t p = 0, t = 0, star = std::string::npos, mark = 0;
    while (t < text.size()) {
        if (p < pattern.size() && pattern[p] == '*') { star = p++; mark = t; }
        else if (p < pattern.size() && pattern[p] == text[t]) { p++; t++; }
        else if (star != std::string::npos) { p = star + 1; t = ++mark; }
        else return false;
    }
    while (p < pattern.size() && pattern[p] == '*') p++;
    return p == pattern.size();
}

static const char *const DAYS[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const char *const MONTHS[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
std::string http_date(const SYSTEMTIME &t) {
    if (t.weekday > 6 || t.month < 1 || t.month > 12 || t.day < 1 || t.day > 31 || t.hour > 23 || t.minute > 59 || t.second > 59) return "";
    char s[64];
    snprintf(s, sizeof s, "%s, %02d %s %04d %02d:%02d:%02d GMT", DAYS[t.weekday], t.day, MONTHS[t.month - 1], t.year, t.hour, t.minute, t.second);
    return s;
}
int64_t unix_time(const SYSTEMTIME &t) {
    tm m = {};
    m.tm_year = t.year - 1900; m.tm_mon = t.month - 1; m.tm_mday = t.day; m.tm_hour = t.hour; m.tm_min = t.minute; m.tm_sec = t.second;
    return timegm(&m);
}
FILETIME file_time(int64_t s) {
    auto v = static_cast<uint64_t>(s + 11644473600) * 10000000;
    return { static_cast<DWORD>(v), static_cast<DWORD>(v >> 32) };
}
// All three forms of RFC 7231, and what is close to them: words for the month, numbers for the rest.
bool parse_date(const std::string &t, SYSTEMTIME &out) {
    SYSTEMTIME r = {};
    int day = -1, month = -1, year = -1, offset = 0;
    bool time = false;
    for (size_t i = 0; i < t.size();) {
        if (isalpha(static_cast<uint8_t>(t[i]))) {
            size_t e = i;
            while (e < t.size() && isalpha(static_cast<uint8_t>(t[e]))) e++;
            auto w = lower(t.substr(i, 3));
            for (int k = 0; k < 12; k++) if (e - i >= 3 && w == lower(MONTHS[k])) month = k + 1;
            i = e;
        } else if (isdigit(static_cast<uint8_t>(t[i]))) {
            int a, b, c, n = 0;
            if (!time && sscanf(t.c_str() + i, "%2d:%2d:%2d%n", &a, &b, &c, &n) == 3 && n) {
                r.hour = static_cast<WORD>(a); r.minute = static_cast<WORD>(b); r.second = static_cast<WORD>(c);
                time = true;
                i += static_cast<size_t>(n);
                continue;
            }
            size_t e = i;
            int v = 0;
            while (e < t.size() && isdigit(static_cast<uint8_t>(t[e])) && e - i < 9) v = v * 10 + (t[e++] - '0');
            bool sign = i && (t[i - 1] == '+' || t[i - 1] == '-') && time && year >= 0 && e - i == 4;
            if (sign) offset = (v / 100 * 60 + v % 100) * (t[i - 1] == '+' ? 1 : -1);
            else if (e - i <= 2 && day < 0) day = v;
            else if (year < 0) year = e - i <= 2 ? v + (v < 70 ? 2000 : 1900) : v;
            i = e;
        } else i++;
    }
    if (day < 1 || day > 31 || month < 0 || year < 1601 || r.hour > 23 || r.minute > 59 || r.second > 60) return false;
    r.year = static_cast<WORD>(year); r.month = static_cast<WORD>(month); r.day = static_cast<WORD>(day);
    time_t s = unix_time(r) - offset * 60;
    tm m;
    gmtime_r(&s, &m);
    out = { static_cast<WORD>(m.tm_year + 1900), static_cast<WORD>(m.tm_mon + 1), static_cast<WORD>(m.tm_wday), static_cast<WORD>(m.tm_mday), static_cast<WORD>(m.tm_hour), static_cast<WORD>(m.tm_min), static_cast<WORD>(m.tm_sec), 0 };
    return true;
}

// INTERNET_SCHEME, which starts elsewhere in winhttp.h.
struct Scheme { const char *name; int wininet, winhttp; uint16_t port; };
static constexpr Scheme SCHEMES[] = {
    { "ftp", 1, 3, 21 }, { "gopher", 2, 0, 70 }, { "http", 3, 1, 80 }, { "https", 4, 2, 443 }, { "file", 5, 0, 0 }, { "news", 6, 0, 0 },
    { "mailto", 7, 0, 0 }, { "socks", 8, 4, 1080 }, { "javascript", 9, 0, 0 }, { "vbscript", 10, 0, 0 }, { "res", 11, 0, 0 },
};
template <class C> static const Scheme *scheme_of(const C *t, size_t n) {
    for (auto &s : SCHEMES) {
        size_t k = 0;
        while (k < n && s.name[k] && (t[k] | 32) == s.name[k] && t[k] < 128) k++;
        if (k == n && !s.name[k]) return &s;
    }
    return nullptr;
}
static int hex(uint32_t c) { return c >= '0' && c <= '9' ? static_cast<int>(c - '0') : (c | 32) >= 'a' && (c | 32) <= 'f' ? static_cast<int>((c | 32) - 'a' + 10) : -1; }
template <class C> static Text<C> unescaped(const Text<C> &t) {
    Text<C> out;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 2 < t.size() && hex(static_cast<uint16_t>(t[i + 1])) >= 0 && hex(static_cast<uint16_t>(t[i + 2])) >= 0) {
            out += static_cast<C>(hex(static_cast<uint16_t>(t[i + 1])) << 4 | hex(static_cast<uint16_t>(t[i + 2])));
            i += 2;
        } else out += t[i];
    }
    return out;
}
static bool unsafe(uint32_t c) { return c <= 0x20 || c >= 0x7F || strchr("\"<>\\^`{|}", static_cast<int>(c)); }
template <class C> static Text<C> escaped(const Text<C> &t, bool percent, bool spaces_only) {
    static const char digits[] = "0123456789ABCDEF";
    Text<C> out;
    for (size_t i = 0; i < t.size(); i++) {
        uint32_t c = static_cast<std::make_unsigned_t<std::conditional_t<sizeof(C) == 1, char, short>>>(t[i]);
        bool code = spaces_only ? c == ' ' : unsafe(c) || (percent && c == '%');
        if (!code) { out += t[i]; continue; }
        std::string raw;
        if constexpr (sizeof(C) == 1) raw = std::string(1, t[i]);
        else {
            bool pair = c >= 0xD800 && c < 0xDC00 && i + 1 < t.size();
            raw = bytes(reinterpret_cast<const WCHAR *>(t.data()) + i, pair ? 2 : 1);
            if (pair) i++;
            if (raw.empty()) raw = std::string(1, 0);
        }
        for (char r : raw) { out += static_cast<C>('%'); out += static_cast<C>(digits[static_cast<uint8_t>(r) >> 4]); out += static_cast<C>(digits[r & 15]); }
    }
    return out;
}
std::string escape(const std::string &t, bool percent) { return escaped<char>(t, percent, false); }

// Where the parts of a URL are.
struct Span { size_t at = 0, n = 0; };
struct Spans { Span scheme, user, pass, host, path, extra; const Scheme *known = nullptr; uint16_t port = 0; bool authority = false, has_user = false; };
template <class C> static DWORD spans(const C *u, size_t n, Spans &s) {
    size_t colon = 0;
    while (colon < n && u[colon] != ':' && u[colon] != '/' && u[colon] != '?') colon++;
    if (!colon || colon == n || u[colon] != ':') return BAD_SCHEME;
    s.scheme = { 0, colon };
    s.known = scheme_of(u, colon);
    s.port = s.known ? s.known->port : 0;
    size_t at = colon + 1;
    if (at + 1 < n && u[at] == '/' && u[at + 1] == '/') {
        at += 2;
        s.authority = true;
        size_t start = at;
        while (at < n && u[at] != '/' && u[at] != '?' && u[at] != '#') at++;
        size_t h = start;
        for (size_t k = start; k < at; k++) if (u[k] == '@') h = k + 1;
        if (h > start) {
            size_t c = start;
            while (c < h - 1 && u[c] != ':') c++;
            s.has_user = true;
            s.user = { start, c - start };
            if (c < h - 1) s.pass = { c + 1, h - 1 - (c + 1) };
        }
        // host:port, and [v6]:port.
        size_t p = at;
        for (size_t k = at; k > h; ) { k--; if (u[k] == ']') break; if (u[k] == ':') { p = k; break; } }
        s.host = { h, p - h };
        if (p < at) {
            uint32_t v = 0;
            if (p + 1 == at) return INVALID_URL;
            for (size_t d = p + 1; d < at; d++) {
                if (u[d] < '0' || u[d] > '9') return INVALID_URL;
                v = v * 10 + static_cast<uint32_t>(u[d] - '0');
                if (v > 65535) return INVALID_URL;
            }
            s.port = static_cast<uint16_t>(v);
        }
    }
    size_t path = at;
    while (at < n && u[at] != '?' && u[at] != '#') at++;
    s.path = { path, at - path };
    s.extra = { at, n - at };
    return OK;
}

template <class C> DWORD crack(const C *url, DWORD n, DWORD flags, Components<C> *out, bool winhttp) {
    if (!url || !out || out->size != sizeof *out) return BAD_PARAMETER;
    size_t count = 0;
    while (url[count] && (!n || count < n)) count++;
    Spans s;
    if (DWORD e = spans(url, count, s)) return e;
    if (winhttp && (!s.known || (s.known->winhttp != 1 && s.known->winhttp != 2))) return BAD_SCHEME;
    if (winhttp && (!s.authority || !s.host.n)) return INVALID_URL;
    if (flags & ICU_REJECT_USERPWD && s.has_user) return INVALID_URL;
    out->number = !s.known ? -1 : winhttp ? s.known->winhttp : s.known->wininet;
    out->port = s.port;
    // Without a place for the extra information it is a part of the path.
    if (!out->extra && !out->extra_n) { s.path.n += s.extra.n; s.extra.n = 0; }
    bool decode = flags & ICU_DECODE || (!winhttp && flags & ICU_ESCAPE), encode = winhttp && flags & ICU_ESCAPE;
    DWORD error = OK;
    auto give = [&](C *&to, DWORD &room, Span part, bool code) {
        if (!to && !room) return;
        if (!to) {
            if (code && (decode || encode)) { error = BAD_PARAMETER; return; }
            to = part.n || winhttp ? const_cast<C *>(url + part.at) : nullptr;
            room = static_cast<DWORD>(part.n);
            return;
        }
        Text<C> t(url + part.at, part.n);
        if (code && decode) t = unescaped(t);
        if (code && encode) t = escaped(t, false, false);
        if (room <= t.size()) { room = static_cast<DWORD>(t.size() + 1); if (!error) error = SMALL; return; }
        std::copy_n(t.c_str(), t.size() + 1, to);
        room = static_cast<DWORD>(t.size());
    };
    give(out->scheme, out->scheme_n, s.scheme, false);
    give(out->host, out->host_n, s.host, false);
    give(out->user, out->user_n, s.user, true);
    give(out->pass, out->pass_n, s.pass, true);
    give(out->path, out->path_n, s.path, true);
    give(out->extra, out->extra_n, s.extra, true);
    return error;
}

template <class C> DWORD create(const Components<C> *p, DWORD flags, C *to, DWORD *n, bool winhttp) {
    if (!p || p->size != sizeof *p || !n) return BAD_PARAMETER;
    auto part = [](const C *t, DWORD k) { return !t ? Text<C>() : k ? Text<C>(t, k) : Text<C>(t); };
    auto ascii = [](const std::string &t) { return as<C>(t); };
    if (flags & ICU_REJECT_USERPWD && (p->user || p->pass)) return INVALID_URL;
    if (p->pass && !p->user) return BAD_PARAMETER;
    auto scheme = part(p->scheme, p->scheme_n);
    const Scheme *known = nullptr;
    if (scheme.empty()) {
        for (auto &s : SCHEMES) if (p->number == (winhttp ? s.winhttp : s.wininet) && p->number) known = &s;
        if (!known) known = &SCHEMES[2];
        scheme = ascii(known->name);
    } else known = scheme_of(scheme.data(), scheme.size());
    auto name = known ? std::string(known->name) : std::string();
    Text<C> url = scheme + ascii(name == "mailto" || name == "news" || name == "javascript" || name == "vbscript" || name == "res" ? ":" : "://");
    if (p->user) {
        url += part(p->user, p->user_n);
        if (p->pass) url += ascii(":") + part(p->pass, p->pass_n);
        url += ascii("@");
    }
    auto host = part(p->host, p->host_n);
    if (host.find(C(':')) != Text<C>::npos && host[0] != C('[')) host = ascii("[") + host + ascii("]");
    url += host;
    if (!host.empty() && p->port && !(known && known->port == p->port)) url += ascii(":" + std::to_string(p->port));
    auto path = part(p->path, p->path_n), extra = part(p->extra, p->extra_n);
    if (!path.empty() && path[0] != C('/') && path[0] != C('\\') && !host.empty()) path = ascii("/") + path;
    if (flags & ICU_ESCAPE) { path = escaped(path, false, false); extra = escaped(extra, false, false); }
    url += path + extra;
    if (!to || *n <= url.size()) { *n = static_cast<DWORD>(url.size() + 1); return SMALL; }
    std::copy_n(url.c_str(), url.size() + 1, to);
    *n = static_cast<DWORD>(url.size());
    return OK;
}

// "." and ".." of a path.
template <class C> static Text<C> plain_path(const Text<C> &p) {
    std::vector<Text<C>> parts;
    bool rooted = !p.empty() && p[0] == C('/'), folder = false;
    for (size_t i = rooted ? 1 : 0; i <= p.size();) {
        size_t e = std::min(p.find(C('/'), i), p.size());
        auto one = p.substr(i, e - i);
        folder = false;
        if (one.size() == 1 && one[0] == C('.')) folder = true;
        else if (one.size() == 2 && one[0] == C('.') && one[1] == C('.')) { if (!parts.empty()) parts.pop_back(); folder = true; }
        else parts.push_back(one);
        i = e + 1;
    }
    Text<C> out;
    for (size_t i = 0; i < parts.size(); i++) { if (i || rooted) out += C('/'); out += parts[i]; }
    if (folder && (out.empty() || out.back() != C('/'))) out += C('/');
    return out;
}
template <class C> Text<C> canonical(const Text<C> &from, DWORD flags) {
    size_t a = 0, b = from.size();
    auto blank = [](C c) { return c == C(' ') || c == C('\t') || c == C('\r') || c == C('\n'); };
    while (a < b && blank(from[a])) a++;
    bool query = from.find(C('?')) < from.size();
    if (!(flags & ICU_BROWSER && query)) while (b > a && blank(from[b - 1])) b--;
    Text<C> u = from.substr(a, b - a);
    if (flags & ICU_DECODE) u = unescaped(u);
    Spans s;
    Text<C> head, path, extra;
    bool web = true;
    if (spans(u.data(), u.size(), s) == OK) {
        web = !s.known || s.known->port || s.known->wininet == 5;
        // "http:\\host\path" has its slashes the other way.
        if (web) {
            size_t e = std::min(u.find_first_of(as<C>("?#")), u.size());
            for (size_t i = 0; i < e; i++) if (u[i] == C('\\')) u[i] = C('/');
            spans(u.data(), u.size(), s);
        }
        head = u.substr(0, s.path.at);
        for (size_t i = 0; i < s.scheme.n; i++) if (head[i] >= C('A') && head[i] <= C('Z')) head[i] = C(head[i] + 32);
        for (size_t i = s.host.at; i < s.host.at + s.host.n; i++) if (head[i] >= C('A') && head[i] <= C('Z')) head[i] = C(head[i] + 32);
        path = u.substr(s.path.at, s.path.n);
        extra = u.substr(s.extra.at);
        if (path.empty() && s.authority && s.known && s.known->port) path = as<C>("/");
    } else {
        size_t e = std::min(u.find_first_of(as<C>("?#")), u.size());
        path = u.substr(0, e);
        extra = u.substr(e);
    }
    if (!web) return u;
    if (!(flags & ICU_NO_META)) path = plain_path(path);
    if (!(flags & ICU_NO_ENCODE)) path = escaped(path, flags & ICU_ENCODE_PERCENT, flags & ICU_ENCODE_SPACES_ONLY);
    return head + path + extra;
}
template <class C> Text<C> combine(const Text<C> &base, const Text<C> &r) {
    Spans s, own;
    if (r.empty()) return base;
    if (spans(r.data(), r.size(), own) == OK && own.scheme.n > 1) return r;
    if (spans(base.data(), base.size(), s) != OK) return r;
    auto is = [&](size_t i, char c) { return i < r.size() && (r[i] == C(c) || (c == '/' && r[i] == C('\\'))); };
    if (is(0, '/') && is(1, '/')) return base.substr(0, s.scheme.n + 1) + r;
    auto head = base.substr(0, s.path.at), path = base.substr(s.path.at, s.path.n);
    if (is(0, '/')) return head + r;
    if (is(0, '?')) return head + path + r;
    if (is(0, '#')) return base.substr(0, std::min(base.find(C('#')), base.size())) + r;
    size_t slash = path.rfind(C('/'));
    size_t e = std::min(r.find_first_of(as<C>("?#")), r.size());
    return head + (slash == Text<C>::npos ? as<C>("/") : path.substr(0, slash + 1)) + r.substr(0, e) + r.substr(e);
}

DWORD socket_address(const std::string &ip, uint16_t port, uint8_t *to) {
    memset(to, 0, 16);
    to[2] = static_cast<uint8_t>(port >> 8);
    to[3] = static_cast<uint8_t>(port);
    if (inet_pton(AF_INET, ip.c_str(), to + 4) == 1) { to[0] = 2; return 16; }
    memset(to + 4, 0, 24);
    if (inet_pton(AF_INET6, ip.c_str(), to + 8) == 1) to[0] = 23;
    return 28;
}

std::string Url::authority() const {
    auto h = host.find(':') != std::string::npos && host[0] != '[' ? "[" + host + "]" : host;
    return port == (secure() ? 443 : 80) ? h : h + ":" + std::to_string(port);
}
std::string Url::text() const { return scheme + "://" + authority() + path; }
bool parse(const std::string &text, Url &out) {
    Spans s;
    if (spans(text.data(), text.size(), s) != OK || !s.authority || !s.host.n || !s.known || (s.known->winhttp != 1 && s.known->winhttp != 2)) return false;
    out.scheme = s.known->name;
    out.user = unescaped(text.substr(s.user.at, s.user.n));
    out.pass = unescaped(text.substr(s.pass.at, s.pass.n));
    out.host = text.substr(s.host.at, s.host.n);
    if (out.host.size() > 2 && out.host[0] == '[') out.host = out.host.substr(1, out.host.size() - 2);
    out.port = s.port;
    auto rest = text.substr(s.path.at);
    rest = rest.substr(0, rest.find('#'));
    out.path = rest.empty() || rest[0] != '/' ? "/" + rest : rest;
    return true;
}

#define FORMS(C) \
    template DWORD crack<C>(const C *, DWORD, DWORD, Components<C> *, bool); \
    template DWORD create<C>(const Components<C> *, DWORD, C *, DWORD *, bool); \
    template Text<C> canonical<C>(const Text<C> &, DWORD); \
    template Text<C> combine<C>(const Text<C> &, const Text<C> &);
FORMS(char)
FORMS(WCHAR)

} // namespace net
