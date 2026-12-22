// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Headers, and what HttpQueryInfo and WinHttpQueryHeaders give of them, from Microsoft's list of query info flags.
#include <algorithm>
#include <cstring>
#include "net.hpp"

namespace net {

const std::string *find(const Headers &h, const std::string &name, size_t index) {
    for (auto &x : h) if (same(x.name, name) && !index--) return &x.value;
    return nullptr;
}
void remove(Headers &h, const std::string &name) { std::erase_if(h, [&](const Header &x) { return same(x.name, name); }); }
void set(Headers &h, const std::string &name, const std::string &value) {
    auto i = std::find_if(h.begin(), h.end(), [&](const Header &x) { return same(x.name, name); });
    if (i == h.end()) { h.push_back({ name, value }); return; }
    i->value = value;
    h.erase(std::remove_if(i + 1, h.end(), [&](const Header &x) { return same(x.name, name); }), h.end());
}
bool has_token(const Headers &h, const std::string &name, const std::string &token) {
    for (auto &x : h) if (same(x.name, name)) for (auto &t : split(x.value, ",")) if (same(t.substr(0, t.find(';')), token)) return true;
    return false;
}
bool parse(const std::string &lines, Headers &out) {
    Headers all;
    for (size_t i = 0; i < lines.size();) {
        size_t e = std::min(lines.find_first_of("\r\n", i), lines.size());
        auto line = lines.substr(i, e - i);
        i = e + 1;
        if (trim(line).empty()) continue;
        size_t c = line.find(':');
        if (c == std::string::npos || !c) return false;
        auto name = trim(line.substr(0, c));
        if (name.empty() || name.find_first_of(" \t\"(),/;<=>?@[\\]{}") != std::string::npos) return false;
        for (char k : name) if (static_cast<uint8_t>(k) <= 32 || static_cast<uint8_t>(k) >= 127) return false;
        all.push_back({ name, trim(line.substr(c + 1)) });
    }
    out.insert(out.end(), all.begin(), all.end());
    return true;
}
DWORD change(Headers &h, const Headers &by, DWORD flags) {
    Headers now = h;
    for (auto &x : by) {
        auto *there = const_cast<std::string *>(find(now, x.name));
        if (flags & REPLACE) {
            if (!there && !(flags & (ADD | ADD_IF_NEW))) return HEADER_NOT_FOUND;
            if (x.value.empty()) { remove(now, x.name); continue; }
            set(now, x.name, x.value);
        } else if (flags & ADD_IF_NEW) {
            if (there) return HEADER_EXISTS;
            now.push_back(x);
        } else if (there && flags & (COALESCE | COALESCE_SEMICOLON)) *there += (flags & COALESCE_SEMICOLON ? "; " : ", ") + x.value;
        else now.push_back(x);
    }
    h = std::move(now);
    return OK;
}

template <class C> DWORD give(const std::string &text, void *to, DWORD *size) {
    auto t = as<C>(text);
    auto need = static_cast<DWORD>((t.size() + 1) * sizeof(C));
    if (!to || *size < need) { *size = need; return SMALL; }
    memcpy(to, t.c_str(), need);
    *size = need - static_cast<DWORD>(sizeof(C));
    return OK;
}

// By the number of the attribute flag.
static const char *const NAMES[] = {
    "MIME-Version", "Content-Type", "Content-Transfer-Encoding", "Content-ID", "Content-Description", "Content-Length", "Content-Language", "Allow",
    "Public", "Date", "Expires", "Last-Modified", "Message-ID", "URI", "Derived-From", "Cost", "Link", "Pragma", nullptr, nullptr, nullptr, nullptr, nullptr,
    "Connection", "Accept", "Accept-Charset", "Accept-Encoding", "Accept-Language", "Authorization", "Content-Encoding", "Forwarded", "From",
    "If-Modified-Since", "Location", "Orig-URI", "Referer", "Retry-After", "Server", "Title", "User-Agent", "WWW-Authenticate", "Proxy-Authenticate",
    "Accept-Ranges", "Set-Cookie", "Cookie", nullptr, "Refresh", "Content-Disposition", "Age", "Cache-Control", "Content-Base", "Content-Location",
    "Content-MD5", "Content-Range", "ETag", "Host", "If-Match", "If-None-Match", "If-Range", "If-Unmodified-Since", "Max-Forwards", "Proxy-Authorization",
    "Range", "Transfer-Encoding", "Upgrade", "Vary", "Via", "Warning", "Expect", "Proxy-Connection", "Unless-Modified-Since", nullptr, nullptr, nullptr, nullptr,
    "Proxy-Support", "Authentication-Info", "PassportURLs", "PassportConfig", "X-Content-Type-Options", "P3P", "X-P2P-PeerDist", "Translate", "X-UA-Compatible",
    "Default-Style", "X-Frame-Options", "X-XSS-Protection",
};
enum : DWORD { VERSION = 18, STATUS_CODE = 19, STATUS_TEXT = 20, RAW = 21, RAW_LINES = 22, METHOD = 45, CUSTOM = 0xFFFF,
    OF_REQUEST = 0x80000000, AS_TIME = 0x40000000, AS_NUMBER = 0x20000000, ALL_OF_IT = 0x10000000, AS_NUMBER64 = 0x08000000, ALL_WITH_COMMA = 0x04000000 };

std::string header_name(DWORD n) { return n < std::size(NAMES) && NAMES[n] ? NAMES[n] : ""; }
template <class C> DWORD query(const Asked &request, const Response *response, DWORD level, const std::string &name, void *to, DWORD *size, DWORD *index) {
    if (!size) return BAD_PARAMETER;
    DWORD what = level & 0xFFFF;
    bool of_request = level & OF_REQUEST;
    if (!of_request && !response && what != METHOD) return WRONG_STATE;
    const Headers &headers = of_request || !response ? request.headers : response->headers;
    std::string text;
    switch (what) {
        case VERSION: text = of_request ? request.version : response->version; break;
        case STATUS_CODE: if (of_request) return INVALID_QUERY; text = std::to_string(response->status); break;
        case STATUS_TEXT: if (of_request) return INVALID_QUERY; text = response->reason; break;
        case METHOD: text = request.method; break;
        case RAW: case RAW_LINES: {
            std::string end = what == RAW ? std::string(1, 0) : "\r\n";
            text = (of_request ? request.method + " " + request.target + " " + request.version : response->line()) + end;
            for (auto &h : headers) text += h.name + ": " + h.value + end;
            if (what == RAW_LINES) text += end;
            break;
        }
        default: {
            const char *known = what < std::size(NAMES) ? NAMES[what] : nullptr;
            if (what != CUSTOM && !known) return INVALID_QUERY;
            std::string wanted = what == CUSTOM ? name : known;
            if (level & (ALL_OF_IT | ALL_WITH_COMMA)) {
                if (!find(headers, wanted, index ? *index : 0)) return HEADER_NOT_FOUND;
                for (auto &h : headers) if (same(h.name, wanted)) text += (text.empty() ? "" : ", ") + h.value;
                break;
            }
            auto *v = find(headers, wanted, index ? *index : 0);
            if (!v) return HEADER_NOT_FOUND;
            text = *v;
        }
    }
    DWORD e;
    if (level & (AS_NUMBER | AS_NUMBER64)) {
        size_t digits = 0;
        uint64_t v = 0;
        while (digits < text.size() && isdigit(static_cast<uint8_t>(text[digits])) && digits < 19) v = v * 10 + static_cast<uint64_t>(text[digits++] - '0');
        DWORD need = level & AS_NUMBER64 ? 8 : 4;
        if (!digits || (need == 4 && v > 0xFFFFFFFF)) return INVALID_HEADER;
        if (!to || *size < need) { *size = need; return SMALL; }
        memcpy(to, &v, need);
        *size = need;
        e = OK;
    } else if (level & AS_TIME) {
        SYSTEMTIME t;
        if (!parse_date(text, t)) return INVALID_HEADER;
        if (!to || *size < sizeof t) { *size = sizeof t; return SMALL; }
        memcpy(to, &t, sizeof t);
        *size = sizeof t;
        e = OK;
    } else e = give<C>(text, to, size);
    if (!e && index) ++*index;
    return e;
}

#define FORMS(C) \
    template DWORD give<C>(const std::string &, void *, DWORD *); \
    template DWORD query<C>(const Asked &, const Response *, DWORD, const std::string &, void *, DWORD *, DWORD *);
FORMS(char)
FORMS(WCHAR)

} // namespace net
