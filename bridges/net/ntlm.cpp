// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// NTLM and its place in Negotiate, see ntlm.hpp. The numbers in comments are sections of [MS-NLMP].
#include <CommonCrypto/CommonCrypto.h>
#include <sys/time.h>
#include <wctype.h>
#include <xlocale.h>
#include <cstring>
#include "ntlm.hpp"

// NTLM is of MD4, MD5 and RC4.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace net::ntlm {

// 2.2.2.5
enum : uint32_t { UNICODE = 1, OEM = 2, REQUEST_TARGET = 4, SIGN = 0x10, SEAL = 0x20, NTLM = 0x200, ALWAYS_SIGN = 0x8000, EXTENDED = 0x80000, TARGET_INFO = 0x800000, VERSION = 0x2000000, KEY_128 = 0x20000000, KEY_EXCHANGE = 0x40000000, KEY_56 = 0x80000000 };
constexpr uint32_t OURS = UNICODE | OEM | REQUEST_TARGET | SIGN | NTLM | ALWAYS_SIGN | EXTENDED | VERSION | KEY_128 | KEY_EXCHANGE | KEY_56;
static const std::string OUR_VERSION("\x0A\0\x61\x4A\0\0\0\x0F", 8);     // Windows 10.0.19041, revision 15 of NTLM
static const std::string MARK("NTLMSSP\0", 8);

static std::string little(uint64_t v, size_t n) { std::string o; for (size_t i = 0; i < n; i++) o += static_cast<char>(v >> (8 * i)); return o; }
static uint32_t number(const std::string &t, size_t at, size_t n) { uint32_t v = 0; for (size_t i = 0; i < n; i++) v |= static_cast<uint32_t>(static_cast<uint8_t>(t[at + i])) << (8 * i); return v; }
static std::string wide(const std::u16string &t) { std::string o; for (char16_t c : t) o += little(c, 2); return o; }
static std::string upper(const std::u16string &t) {
    static locale_t l = newlocale(LC_CTYPE_MASK, "en_US.UTF-8", nullptr);
    std::u16string o;
    for (char16_t c : t) o += static_cast<char16_t>(towupper_l(c, l));
    return wide(o);
}
static std::string md4(const std::string &t) { std::string d(16, 0); CC_MD4(t.data(), static_cast<CC_LONG>(t.size()), reinterpret_cast<uint8_t *>(d.data())); return d; }
static std::string md5(const std::string &t) { std::string d(16, 0); CC_MD5(t.data(), static_cast<CC_LONG>(t.size()), reinterpret_cast<uint8_t *>(d.data())); return d; }
static std::string hmac(const std::string &key, const std::string &t) { std::string d(16, 0); CCHmac(kCCHmacAlgMD5, key.data(), key.size(), t.data(), t.size(), d.data()); return d; }
static std::string random_bytes(size_t n) { std::string t(n, 0); arc4random_buf(t.data(), n); return t; }
std::string rc4(const std::string &key, const std::string &data) {
    std::string o(data.size(), 0);
    size_t n = 0;
    CCCrypt(kCCEncrypt, kCCAlgorithmRC4, 0, key.data(), key.size(), nullptr, data.data(), data.size(), o.data(), o.size(), &n);
    return o;
}

Credentials credentials(const std::u16string &user, const std::u16string &password) {
    size_t s = user.find(u'\\');
    if (s != std::u16string::npos) return { user.substr(s + 1), user.substr(0, s), password };
    return { user, u"", password };
}

// 3.3.2
Answer answer(const Credentials &c, const std::string &server, const std::string &client, uint64_t time, const std::string &names) {
    auto key = hmac(md4(wide(c.password)), upper(c.user) + wide(c.domain));
    auto temp = std::string("\1\1\0\0\0\0\0\0", 8) + little(time, 8) + client + std::string(4, 0) + names + std::string(4, 0);
    auto proof = hmac(key, server + temp);
    return { proof + temp, hmac(key, server + client) + client, hmac(key, proof) };
}
// 3.4.5.2 and 3.4.5.3, with extended session security and 128 bits.
static std::string key_for(const std::string &session_key, const char *what) { return md5(session_key + std::string(what, strlen(what) + 1)); }
std::string signing_key(const std::string &k) { return key_for(k, "session key to client-to-server signing key magic constant"); }
std::string sealing_key(const std::string &k) { return key_for(k, "session key to client-to-server sealing key magic constant"); }
// 3.4.4.2, of the first message.
std::string signature(const std::string &session_key, const std::string &message) {
    auto sum = hmac(signing_key(session_key), std::string(4, 0) + message).substr(0, 8);
    return little(1, 4) + rc4(sealing_key(session_key), sum) + std::string(4, 0);
}

std::string negotiate_message() { return MARK + little(1, 4) + little(OURS, 4) + std::string(16, 0) + OUR_VERSION; }

std::string authenticate_message(const Credentials &c, const std::string &negotiate, const std::string &challenge, const std::u16string &service, const std::string &certificate, std::string &session_key) {
    session_key.clear();
    if (challenge.size() < 32 || challenge.substr(0, 8) != MARK || number(challenge, 8, 4) != 2) return "";
    uint32_t flags = number(challenge, 20, 4);
    if (!(flags & UNICODE) || !(flags & NTLM)) return "";
    auto server = challenge.substr(24, 8);
    std::string info;
    if (flags & TARGET_INFO) {
        if (challenge.size() < 48) return "";
        size_t n = number(challenge, 40, 2), at = number(challenge, 44, 4);
        if (at > challenge.size() || n > challenge.size() - at) return "";
        info = challenge.substr(at, n);
    }
    // 2.2.2.1: pairs of a number and a value, up to one that is 0. 3.1.5.1.2 says what the client adds.
    enum : uint32_t { END = 0, FLAGS = 6, TIME = 7, TARGET = 9, BINDING = 10 };
    std::string names;
    uint32_t marks = 0;
    uint64_t time = 0;
    for (size_t i = 0; i + 4 <= info.size();) {
        uint32_t id = number(info, i, 2);
        size_t n = number(info, i + 2, 2);
        if (id == END) break;
        if (n > info.size() - i - 4) return "";
        if (id == TIME && n == 8) time = number(info, i + 4, 4) | static_cast<uint64_t>(number(info, i + 8, 4)) << 32;
        if (id == FLAGS && n == 4) marks = number(info, i + 4, 4);
        else if (id != TARGET && id != BINDING) names += info.substr(i, 4 + n);
        i += 4 + n;
    }
    const bool sealed = time != 0;                              // the server's time says that it knows the MIC
    if (!info.empty()) {
        if (sealed) marks |= 2;
        if (marks) names += little(FLAGS, 2) + little(4, 2) + little(marks, 4);
        names += little(BINDING, 2) + little(16, 2) + channel_binding(certificate);
        auto target = wide(service);
        names += little(TARGET, 2) + little(target.size(), 2) + target + std::string(4, 0);
    }
    if (!time) {
        timeval now;
        gettimeofday(&now, nullptr);
        time = (static_cast<uint64_t>(now.tv_sec) + 11644473600) * 10000000 + static_cast<uint64_t>(now.tv_usec) * 10;
    }
    auto a = answer(c, server, random_bytes(8), time, names);
    if (sealed) a.lm = std::string(24, 0);
    flags &= OURS | TARGET_INFO;
    flags &= ~static_cast<uint32_t>(OEM);
    std::string key = a.session_key, sent_key;
    if (flags & KEY_EXCHANGE && flags & SIGN) { key = random_bytes(16); sent_key = rc4(a.session_key, key); }

    std::string head = MARK + little(3, 4), payload;
    const size_t start = 64 + 8 + 16;                           // the fields, the version and the MIC
    auto field = [&](const std::string &t) { head += little(t.size(), 2) + little(t.size(), 2) + little(start + payload.size(), 4); payload += t; };
    field(a.lm);
    field(a.nt);
    field(wide(c.domain));
    field(wide(c.user));
    field("");                                                  // the workstation: the Mac's name is its owner's
    field(sent_key);
    head += little(flags, 4) + (flags & VERSION ? OUR_VERSION : std::string(8, 0));
    auto whole = head + std::string(16, 0) + payload;
    if (sealed) whole.replace(head.size(), 16, hmac(key, negotiate + challenge + whole));
    if (sealed && flags & EXTENDED && flags & KEY_128 && flags & KEY_EXCHANGE && flags & SIGN) session_key = key;
    return whole;
}

// ASN.1: the value at `at` with this tag, whose content is from `at` to `end` then.
static bool open(const std::string &t, size_t &at, size_t &end, uint8_t tag) {
    if (end > t.size() || at + 2 > end || static_cast<uint8_t>(t[at]) != tag) return false;
    size_t n = static_cast<uint8_t>(t[at + 1]);
    at += 2;
    if (n & 0x80) {
        size_t k = n & 0x7F;
        if (!k || k > 4 || k > end - at) return false;
        for (n = 0; k--; at++) n = n << 8 | static_cast<uint8_t>(t[at]);
    }
    if (n > end - at) return false;
    end = at + n;
    return true;
}
static std::string value(uint8_t tag, const std::string &content) {
    std::string o(1, static_cast<char>(tag)), size;
    if (content.size() < 128) return o + static_cast<char>(content.size()) + content;
    for (size_t n = content.size(); n; n >>= 8) size.insert(size.begin(), static_cast<char>(n));
    return o + static_cast<char>(0x80 | size.size()) + size + content;
}

std::string channel_binding(const std::string &certificate) {
    if (certificate.empty()) return std::string(16, 0);
    // The certificate's signature says which hash is meant, with SHA-256 for MD5 and SHA-1.
    size_t at = 0, end = certificate.size();
    std::string algorithm;
    if (open(certificate, at, end, 0x30)) {
        size_t inner = at, inner_end = end;
        if (open(certificate, inner, inner_end, 0x30)) {
            size_t a = inner_end, a_end = end;
            if (open(certificate, a, a_end, 0x30)) algorithm = certificate.substr(a, a_end - a);
        }
    }
    auto has = [&](const char *id, size_t n) { return algorithm.find(std::string(id, n)) != std::string::npos; };
    // sha384WithRSAEncryption and sha512…, ecdsa-with-SHA384 and …512, and the hashes as RSASSA-PSS names them.
    bool sha384 = has("\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0C", 9) || has("\x2A\x86\x48\xCE\x3D\x04\x03\x03", 8) || has("\x60\x86\x48\x01\x65\x03\x04\x02\x02", 9);
    bool sha512 = has("\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0D", 9) || has("\x2A\x86\x48\xCE\x3D\x04\x03\x04", 8) || has("\x60\x86\x48\x01\x65\x03\x04\x02\x03", 9);
    uint8_t d[64];
    auto n = static_cast<CC_LONG>(certificate.size());
    if (sha512) CC_SHA512(certificate.data(), n, d); else if (sha384) CC_SHA384(certificate.data(), n, d); else CC_SHA256(certificate.data(), n, d);
    auto data = "tls-server-end-point:" + std::string(reinterpret_cast<char *>(d), sha512 ? 64 : sha384 ? 48 : 32);
    // RFC 2744's structure: no addresses, and this data.
    return md5(std::string(16, 0) + little(data.size(), 4) + data);
}

static const std::string SPNEGO("\x06\x06\x2B\x06\x01\x05\x05\x02", 8), NTLMSSP("\x06\x0A\x2B\x06\x01\x04\x01\x82\x37\x02\x02\x0A", 12);
static std::string mechanisms() { return value(0x30, NTLMSSP); }
std::string first_token(const std::string &message) {
    return value(0x60, SPNEGO + value(0xA0, value(0x30, value(0xA0, mechanisms()) + value(0xA2, value(0x04, message)))));
}
std::string next_token(const std::string &message, const std::string &session_key) {
    auto sum = session_key.empty() ? "" : value(0xA3, value(0x04, signature(session_key, mechanisms())));
    return value(0xA1, value(0x30, value(0xA2, value(0x04, message)) + sum));
}
std::string message_of(const std::string &token) {
    if (token.substr(0, 8) == MARK) return token;               // some servers do without the wrapping
    size_t at = 0, end = token.size();
    if (!open(token, at, end, 0xA1) || !open(token, at, end, 0x30)) return "";
    while (at < end) {
        size_t in = at, in_end = end;
        auto tag = static_cast<uint8_t>(token[at]);
        if (!open(token, in, in_end, tag)) return "";
        if (tag == 0xA2 && open(token, in, in_end, 0x04)) return token.substr(in, in_end - in);
        at = in_end;
    }
    return "";
}

} // namespace net::ntlm
