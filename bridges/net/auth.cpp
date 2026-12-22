// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Logins of HTTP, by RFC 7617 (Basic) and RFC 7616 (Digest). NTLM and Negotiate aren't here.
#include <CommonCrypto/CommonDigest.h>
#include <cstdlib>
#include "net.hpp"

namespace net {

std::string base64(const std::string &t) {
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < t.size(); i += 3) {
        uint32_t v = 0;
        size_t n = std::min<size_t>(3, t.size() - i);
        for (size_t k = 0; k < 3; k++) v = v << 8 | (k < n ? static_cast<uint8_t>(t[i + k]) : 0u);
        for (size_t k = 0; k < 4; k++) out += k <= n ? digits[v >> (18 - 6 * k) & 63] : '=';
    }
    return out;
}
DWORD scheme_number(const std::string &name) {
    auto n = lower(name);
    return n == "basic" ? BASIC : n == "digest" ? DIGEST : n == "ntlm" ? NTLM : n == "negotiate" ? NEGOTIATE : n.starts_with("passport") ? PASSPORT : 0;
}
// A header may have more than one challenge, and each has its values, between commas.
std::vector<Challenge> challenges(const Headers &h, bool proxy) {
    std::vector<Challenge> out;
    const char *name = proxy ? "Proxy-Authenticate" : "WWW-Authenticate";
    for (size_t index = 0; auto *text = find(h, name, index); index++) {
        auto &t = *text;
        for (size_t i = 0; i < t.size();) {
            if (t[i] == ' ' || t[i] == ',' || t[i] == '\t') { i++; continue; }
            size_t e = std::min(t.find_first_of(" ,=\t", i), t.size());
            auto word = t.substr(i, e - i);
            size_t after = std::min(t.find_first_not_of(" \t", e), t.size());
            if (after == t.size() || t[after] != '=' || out.empty()) { out.push_back({ word, {} }); i = std::max(e, i + 1); continue; }
            i = std::min(t.find_first_not_of(" \t", after + 1), t.size());
            std::string value;
            if (i < t.size() && t[i] == '"') {
                for (i++; i < t.size() && t[i] != '"'; i++) { if (t[i] == '\\' && i + 1 < t.size()) i++; value += t[i]; }
                i++;
            } else { e = std::min(t.find_first_of(" ,\t", i), t.size()); value = t.substr(i, e - i); i = e; }
            out.back().values[lower(word)] = value;
        }
    }
    return out;
}

static std::string hashed(const std::string &t, bool sha) {
    uint8_t d[CC_SHA256_DIGEST_LENGTH];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"    // Digest is MD5
    if (sha) CC_SHA256(t.data(), static_cast<CC_LONG>(t.size()), d); else CC_MD5(t.data(), static_cast<CC_LONG>(t.size()), d);
#pragma clang diagnostic pop
    std::string out;
    char x[3];
    for (int i = 0; i < (sha ? CC_SHA256_DIGEST_LENGTH : CC_MD5_DIGEST_LENGTH); i++) { snprintf(x, sizeof x, "%02x", d[i]); out += x; }
    return out;
}
static std::string digest(const Challenge &c, const std::string &user, const std::string &pass, const std::string &method, const std::string &target) {
    auto get = [&](const char *k) { auto i = c.values.find(k); return i == c.values.end() ? std::string() : i->second; };
    auto kind = lower(get("algorithm"));
    bool sha = kind.starts_with("sha-256"), session = kind.ends_with("-sess");
    if (!kind.empty() && !sha && !kind.starts_with("md5")) return "";
    char random[17];
    snprintf(random, sizeof random, "%08x%08x", arc4random(), arc4random());
    std::string qop, realm = get("realm"), nonce = get("nonce");
    for (auto &q : split(get("qop"), ",")) if (lower(q) == "auth") qop = "auth";
    if (qop.empty() && !get("qop").empty()) return "";
    auto a1 = hashed(user + ":" + realm + ":" + pass, sha);
    if (session) a1 = hashed(a1 + ":" + nonce + ":" + random, sha);
    auto a2 = hashed(method + ":" + target, sha);
    auto answer = hashed(qop.empty() ? a1 + ":" + nonce + ":" + a2 : a1 + ":" + nonce + ":00000001:" + random + ":" + qop + ":" + a2, sha);
    auto quoted = [](const std::string &t) { std::string o = "\""; for (char x : t) { if (x == '"' || x == '\\') o += '\\'; o += x; } return o + "\""; };
    auto out = "Digest username=" + quoted(user) + ", realm=" + quoted(realm) + ", nonce=" + quoted(nonce) + ", uri=" + quoted(target) + ", response=\"" + answer + "\"";
    if (!get("algorithm").empty()) out += ", algorithm=" + get("algorithm");
    if (!get("opaque").empty()) out += ", opaque=" + quoted(get("opaque"));
    if (!qop.empty() || session) out += ", cnonce=\"" + std::string(random) + "\"";
    if (!qop.empty()) out += ", qop=" + qop + ", nc=00000001";
    return out;
}
std::string authorization(const std::vector<Challenge> &asked, DWORD only, const std::string &user, const std::string &pass, const std::string &method, const std::string &target) {
    for (DWORD want : { DWORD(DIGEST), DWORD(BASIC) }) {
        if (only && !(only & want)) continue;
        for (auto &c : asked) {
            if (scheme_number(c.scheme) != want) continue;
            auto t = want == BASIC ? "Basic " + base64(user + ":" + pass) : digest(c, user, pass, method, target);
            if (!t.empty()) return t;
        }
    }
    return "";
}

} // namespace net
