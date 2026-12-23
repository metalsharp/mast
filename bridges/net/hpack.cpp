// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// HPACK, see hpack.hpp. The numbers are those of RFC 7541's appendices.
#include <algorithm>
#include <array>
#include "hpack.hpp"

namespace net::hpack {

// The table that never changes, from 1 on.
static constexpr const char *FIXED[] = {
    ":authority", "", ":method", "GET", ":method", "POST", ":path", "/", ":path", "/index.html", ":scheme", "http", ":scheme", "https", ":status", "200", ":status", "204", ":status", "206",
    ":status", "304", ":status", "400", ":status", "404", ":status", "500", "accept-charset", "", "accept-encoding", "gzip, deflate", "accept-language", "", "accept-ranges", "", "accept", "",
    "access-control-allow-origin", "", "age", "", "allow", "", "authorization", "", "cache-control", "", "content-disposition", "", "content-encoding", "", "content-language", "", "content-length", "",
    "content-location", "", "content-range", "", "content-type", "", "cookie", "", "date", "", "etag", "", "expect", "", "expires", "", "from", "", "host", "", "if-match", "", "if-modified-since", "",
    "if-none-match", "", "if-range", "", "if-unmodified-since", "", "last-modified", "", "link", "", "location", "", "max-forwards", "", "proxy-authenticate", "", "proxy-authorization", "", "range", "",
    "referer", "", "refresh", "", "retry-after", "", "server", "", "set-cookie", "", "strict-transport-security", "", "transfer-encoding", "", "user-agent", "", "vary", "", "via", "", "www-authenticate", "",
};
static constexpr size_t FIXED_COUNT = sizeof FIXED / sizeof *FIXED / 2;
static_assert(FIXED_COUNT == 61);

// How many bits the code of each byte has, and at last that of the end. The codes themselves follow from it, as they count up by
// length and then by byte.
static constexpr uint8_t BITS[257] = {
    13, 23, 28, 28, 28, 28, 28, 28, 28, 24, 30, 28, 28, 30, 28, 28, 28, 28, 28, 28, 28, 28, 30, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    6, 10, 10, 12, 13, 6, 8, 11, 10, 10, 8, 11, 8, 6, 6, 6, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 7, 8, 15, 6, 12, 10,
    13, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 8, 7, 8, 13, 19, 13, 14, 6,
    15, 5, 6, 5, 6, 5, 6, 6, 6, 5, 7, 7, 6, 6, 6, 5, 6, 7, 6, 5, 5, 6, 7, 7, 7, 7, 7, 15, 11, 14, 13, 28,
    20, 22, 20, 20, 22, 22, 22, 23, 22, 23, 23, 23, 23, 23, 24, 23, 24, 24, 22, 23, 24, 23, 23, 23, 23, 21, 22, 23, 22, 23, 23, 24,
    22, 21, 20, 22, 22, 23, 23, 21, 23, 22, 22, 24, 21, 22, 23, 23, 21, 21, 22, 21, 23, 22, 23, 23, 20, 22, 22, 22, 23, 22, 22, 23,
    26, 26, 20, 19, 22, 23, 22, 25, 26, 26, 26, 27, 27, 26, 24, 25, 19, 21, 26, 27, 27, 26, 27, 24, 21, 21, 26, 26, 28, 27, 27, 27,
    20, 24, 20, 21, 22, 21, 21, 23, 22, 22, 25, 25, 24, 24, 26, 23, 26, 27, 26, 26, 27, 27, 27, 27, 27, 28, 27, 27, 27, 27, 27, 26,
    30,
};
struct Codes {
    std::array<uint32_t, 257> code{};
    std::array<uint16_t, 257> order{};                          // the bytes by their codes
    std::array<uint32_t, 32> first{}, count{}, start{};         // of each length: its first code, how many, and where in `order`
    Codes() {
        uint32_t c = 0;
        uint32_t n = 0;
        for (uint32_t bits = 1; bits <= 30; bits++) {
            c <<= 1;
            first[bits] = c;
            start[bits] = n;
            for (uint16_t i = 0; i < 257; i++) if (BITS[i] == bits) { code[i] = c++; order[n++] = i; count[bits]++; }
        }
    }
};
static const Codes &codes() { static const Codes c; return c; }

std::string huffman(const std::string &t) {
    std::string out;
    uint64_t held = 0;
    int bits = 0;
    for (char c : t) {
        auto b = static_cast<uint8_t>(c);
        held = held << BITS[b] | codes().code[b];
        for (bits += BITS[b]; bits >= 8; bits -= 8) out += static_cast<char>(held >> (bits - 8));
        held &= (1u << bits) - 1;
    }
    if (bits) out += static_cast<char>(held << (8 - bits) | (0xFF >> bits));
    return out;
}
bool unhuffman(const std::string &t, std::string &out) {
    auto &k = codes();
    uint32_t c = 0, bits = 0;
    for (char byte : t) for (int i = 7; i >= 0; i--) {
        c = c << 1 | (static_cast<uint8_t>(byte) >> i & 1);
        if (++bits > 30) return false;
        if (c - k.first[bits] < k.count[bits]) {
            auto s = k.order[k.start[bits] + c - k.first[bits]];
            if (s == 256) return false;
            out += static_cast<char>(s);
            c = bits = 0;
        }
    }
    // What is left is the beginning of the end's code, all ones, and less than a byte.
    return bits < 8 && c == (1u << bits) - 1;
}

static void number(std::string &out, uint8_t flags, int bits, uint64_t v) {
    const uint64_t most = (1u << bits) - 1;
    if (v < most) { out += static_cast<char>(flags | v); return; }
    out += static_cast<char>(flags | most);
    for (v -= most; v >= 128; v >>= 7) out += static_cast<char>(v | 128);
    out += static_cast<char>(v);
}
static bool number(const std::string &t, size_t &i, int bits, uint64_t &v) {
    const uint64_t most = (1u << bits) - 1;
    if (i >= t.size()) return false;
    if ((v = static_cast<uint8_t>(t[i++]) & most) < most) return true;
    for (int shift = 0; shift <= 28; shift += 7) {
        if (i >= t.size()) return false;
        auto b = static_cast<uint8_t>(t[i++]);
        v += static_cast<uint64_t>(b & 127) << shift;
        if (!(b & 128)) return true;
    }
    return false;
}
static void text(std::string &out, const std::string &t) {
    auto h = huffman(t);
    bool shorter = h.size() < t.size();
    number(out, shorter ? 128 : 0, 7, shorter ? h.size() : t.size());
    out += shorter ? h : t;
}
static bool text(const std::string &t, size_t &i, std::string &out) {
    if (i >= t.size()) return false;
    bool packed = t[i] & 128;
    uint64_t n;
    if (!number(t, i, 7, n) || n > t.size() - i) return false;
    auto raw = t.substr(i, n);
    i += n;
    if (!packed) { out = std::move(raw); return true; }
    out.clear();
    return unhuffman(raw, out);
}

std::string encode(const std::vector<Field> &fields, bool shrink) {
    std::string out;
    if (shrink) out += 0x20;
    for (auto &[name, value] : fields) {
        size_t named = 0, whole = 0;
        for (size_t i = 0; i < FIXED_COUNT && !whole; i++) if (name == FIXED[2 * i]) { if (!named) named = i + 1; if (*FIXED[2 * i + 1] && value == FIXED[2 * i + 1]) whole = i + 1; }
        if (whole) { number(out, 128, 7, whole); continue; }
        bool secret = name == "authorization" || name == "proxy-authorization" || name == "cookie";
        number(out, secret ? 16 : 0, 4, named);
        if (!named) text(out, name);
        text(out, value);
    }
    return out;
}

void Decoder::shrink(size_t to) { while (size > to) { size -= table.back().first.size() + table.back().second.size() + 32; table.pop_back(); } }
bool Decoder::at(uint64_t i, Field &out) const {
    if (!i) return false;
    if (i <= FIXED_COUNT) { out = { FIXED[2 * i - 2], FIXED[2 * i - 1] }; return true; }
    i -= FIXED_COUNT + 1;
    if (i >= table.size()) return false;
    out = table[i];
    return true;
}
bool Decoder::decode(const std::string &t, std::vector<Field> &out, size_t most) {
    size_t sum = 0;
    for (size_t i = 0; i < t.size();) {
        auto b = static_cast<uint8_t>(t[i]);
        uint64_t n;
        Field f;
        if (b & 128) { if (!number(t, i, 7, n) || !at(n, f)) return false; }
        else if ((b & 0xE0) == 0x20) {
            // A new size of the table, only before the first field.
            if (!number(t, i, 5, n) || n > 4096 || !out.empty()) return false;
            shrink(room = n);
            continue;
        } else {
            bool keeps = b & 64;
            if (!number(t, i, keeps ? 6 : 4, n)) return false;
            if (n) { if (!at(n, f)) return false; } else if (!text(t, i, f.first)) return false;
            if (!text(t, i, f.second)) return false;
            if (keeps) {
                size_t k = f.first.size() + f.second.size() + 32;
                shrink(k > room ? 0 : room - k);
                if (k <= room) { table.push_front(f); size += k; }
            }
        }
        if ((sum += f.first.size() + f.second.size() + 32) > most) return false;
        out.push_back(std::move(f));
    }
    return true;
}

} // namespace net::hpack
