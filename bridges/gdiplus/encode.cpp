// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Writing image files. JPEG is ImageIO's; the others are written here in the formats that GDI+'s encoders give. From the
// PNG, GIF89a and TIFF 6.0 specifications, and the codes of fax pages from ITU-T T.4 and T.6.
#include <ImageIO/ImageIO.h>
#include <unordered_map>
#include <zlib.h>
#include "codec.hpp"

static void be(Bytes &b, uint32_t v) { for (int k = 24; k >= 0; k -= 8) b.push_back(uint8_t(v >> k)); }
static void chunk(Bytes &out, const char *name, const Bytes &b) {
    be(out, uint32_t(b.size()));
    size_t at = out.size();
    out.insert(out.end(), name, name + 4);
    out.insert(out.end(), b.begin(), b.end());
    be(out, uint32_t(crc32(0, &out[at], uInt(out.size() - at))));
}
static std::string text_property(const Image &i, uint32_t id) {
    auto *p = property(i, id);
    if (!p || p->type != 2) return {};
    std::string s(p->value.begin(), p->value.end());
    while (!s.empty() && !s.back()) s.pop_back();
    return s;
}
bool encode_png(const Bitmap &b, Bytes &out) {
    out.assign({ 0x89, 'P', 'N', 'G', 13, 10, 26, 10 });
    bool indexed = b.format & FormatIndexed, alpha = b.format & FormatAlpha;
    int depth = indexed ? bits_of(b.format) : 8, samples = indexed ? 1 : alpha ? 4 : 3;
    Bytes head;
    be(head, uint32_t(b.w)); be(head, uint32_t(b.h));
    head.insert(head.end(), { uint8_t(depth), uint8_t(indexed ? 3 : alpha ? 6 : 2), 0, 0, 0 });
    chunk(out, "IHDR", head);
    chunk(out, "sRGB", { 0 });
    chunk(out, "gAMA", { 0, 0, 0xB1, 0x8F });
    if (indexed) {
        Bytes colors, clear;
        size_t last = 0;
        for (size_t i = 0; i < std::max<size_t>(1, b.palette.size()); i++) {
            ARGB c = i < b.palette.size() ? b.palette[i] : 0xFF000000;
            colors.insert(colors.end(), { uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c) });
            clear.push_back(uint8_t(c >> 24));
            if (c >> 24 != 255) last = i + 1;
        }
        chunk(out, "PLTE", colors);
        clear.resize(last);
        if (last) chunk(out, "tRNS", clear);
    }
    Bytes size;
    be(size, uint32_t(std::lround(b.dpi_x / 0.0254))); be(size, uint32_t(std::lround(b.dpi_y / 0.0254)));
    size.push_back(1);
    chunk(out, "pHYs", size);
    static constexpr std::pair<const char *, uint32_t> NAMES[] = { { "Title", 0x320 }, { "Author", 0x13B }, { "Description", 0x10E }, { "Copyright", 0x8298 }, { "Software", 0x131 }, { "Source", 0x110 } };
    for (auto &[name, id] : NAMES) if (auto t = text_property(b, id); !t.empty()) { Bytes v(name, name + strlen(name) + 1); v.insert(v.end(), t.begin(), t.end()); chunk(out, "tEXt", v); }
    size_t bytes = (size_t(b.w) * size_t(samples * depth) + 7) / 8, step = std::max<size_t>(1, size_t(samples * depth) / 8);
    Bytes raw, now(bytes), above(bytes), tried[5];
    raw.reserve((bytes + 1) * size_t(b.h));
    std::vector<ARGB> row(static_cast<size_t>(b.w));
    for (auto &t : tried) t.resize(bytes);
    for (int y = 0; y < b.h; y++) {
        if (indexed) memcpy(now.data(), b.row(y), bytes);
        else {
            b.load(y, 0, b.w, row.data());
            uint8_t *p = now.data();
            for (ARGB c : row) { *p++ = uint8_t(c >> 16); *p++ = uint8_t(c >> 8); *p++ = uint8_t(c); if (alpha) *p++ = uint8_t(c >> 24); }
        }
        // The filter whose differences are smallest; pictures with a palette need none.
        int best = 0;
        if (!indexed) {
            uint64_t least = ~0ull;
            for (int f = 0; f < 5; f++) {
                uint64_t sum = 0;
                for (size_t i = 0; i < bytes; i++) {
                    int l = i >= step ? now[i - step] : 0, u = above[i], c = i >= step ? above[i - step] : 0, by = 0;
                    if (f == 1) by = l; else if (f == 2) by = u; else if (f == 3) by = (l + u) / 2;
                    else if (f == 4) { int v = l + u - c, a = std::abs(v - l), d = std::abs(v - u), e = std::abs(v - c); by = a <= d && a <= e ? l : d <= e ? u : c; }
                    uint8_t v = uint8_t(now[i] - by);
                    tried[f][i] = v;
                    sum += uint64_t(std::abs(int8_t(v)));
                }
                if (sum < least) { least = sum; best = f; }
            }
        }
        raw.push_back(uint8_t(best));
        auto &t = indexed ? now : tried[best];
        raw.insert(raw.end(), t.begin(), t.end());
        std::swap(now, above);
    }
    uLongf n = compressBound(uLong(raw.size()));
    Bytes packed(n);
    if (compress2(packed.data(), &n, raw.data(), uLong(raw.size()), 6) != Z_OK) return false;
    packed.resize(n);
    chunk(out, "IDAT", packed);
    chunk(out, "IEND", {});
    return true;
}

static std::shared_ptr<Bitmap> with_palette(const Bitmap &b, INT format, std::vector<ARGB> palette, INT dither) {
    auto to = std::make_shared<Bitmap>(b.w, b.h, format);
    to->dpi_x = b.dpi_x; to->dpi_y = b.dpi_y; to->properties = b.properties;
    Pixels p = b.pixels();
    if (format & FormatIndexed) { to->palette = palette; spread(p, palette, dither, 0); }
    to->set(p);
    return to;
}

// LZW as GIF has it, the lowest bit first, or as TIFF does, the highest first and the longer codes one sooner.
static Bytes lzw(const Bytes &in, int least, bool tiff) {
    Bytes out;
    uint64_t held = 0;
    int have = 0, width = least + 1, next = 0;
    const int clear = 1 << least;
    std::unordered_map<uint32_t, uint16_t> table;
    auto put = [&](int code) {
        if (tiff) { held = held << width | uint32_t(code); have += width; while (have >= 8) { out.push_back(uint8_t(held >> (have - 8))); have -= 8; } }
        else { held |= uint64_t(uint32_t(code)) << have; have += width; while (have >= 8) { out.push_back(uint8_t(held)); held >>= 8; have -= 8; } }
    };
    auto again = [&] { put(clear); table.clear(); width = least + 1; next = clear + 2; };
    again();
    int now = -1;
    for (uint8_t v : in) {
        if (now < 0) { now = v; continue; }
        uint32_t key = uint32_t(now) << 8 | v;
        auto i = table.find(key);
        if (i != table.end()) { now = i->second; continue; }
        put(now);
        table[key] = uint16_t(next++);
        if (next + (tiff ? 1 : 0) > 1 << width && width < 12) width++;
        if (next >= (tiff ? 4094 : 4095)) again();
        now = v;
    }
    if (now >= 0) { put(now); next++; if (next + (tiff ? 1 : 0) > 1 << width && width < 12) width++; }
    put(clear + 1);
    if (have) out.push_back(uint8_t(tiff ? held << (8 - have) : held));
    return out;
}
static Bytes write_gif(const std::vector<Encoding::Page> &pages) {
    Writer w;
    const Bitmap &first = *pages[0].image;
    bool many = pages.size() > 1;
    w.put("GIF89a", 6);
    w.put(uint16_t(first.w)); w.put(uint16_t(first.h));
    w.put(uint8_t(0x70)); w.put(uint16_t(0));
    if (many) { uint16_t loops = 0; if (auto *p = property(first, 0x5101); p && p->value.size() >= 2) memcpy(&loops, p->value.data(), 2); w.put("\x21\xFF\x0BNETSCAPE2.0\x03\x01", 16); w.put(loops); w.put(uint8_t(0)); }
    for (size_t k = 0; k < pages.size(); k++) {
        std::shared_ptr<Bitmap> b = pages[k].image;
        if (!(b->format & FormatIndexed)) b = with_palette(*b, Format8, default_palette(Format8), 9);
        int clear = -1;
        for (size_t i = 0; i < b->palette.size() && clear < 0; i++) if (!(b->palette[i] >> 24)) clear = int(i);
        uint32_t delay = 0;
        if (auto *p = property(first, 0x5100); p && p->value.size() >= 4 * (k + 1)) memcpy(&delay, &p->value[4 * k], 4);
        else if (auto *q = property(*b, 0x5100); q && q->value.size() >= 4) memcpy(&delay, &q->value[0], 4);
        w.put("\x21\xF9\x04", 3);
        w.put(uint8_t((many ? 2 << 2 : 0) | (clear >= 0))); w.put(uint16_t(delay)); w.put(uint8_t(clear < 0 ? 0 : clear)); w.put(uint8_t(0));
        int bits = 1;
        while (size_t(1) << bits < b->palette.size() && bits < 8) bits++;
        w.put(uint8_t(0x2C)); w.put(uint32_t(0)); w.put(uint16_t(b->w)); w.put(uint16_t(b->h)); w.put(uint8_t(0x80 | (bits - 1)));
        for (size_t i = 0; i < size_t(1) << bits; i++) { ARGB c = i < b->palette.size() ? b->palette[i] : 0; w.put(uint8_t(c >> 16)); w.put(uint8_t(c >> 8)); w.put(uint8_t(c)); }
        Bytes v;
        v.reserve(size_t(b->w) * size_t(b->h));
        int depth = bits_of(b->format);
        for (int y = 0; y < b->h; y++) { const BYTE *p = b->row(y); for (int x = 0; x < b->w; x++) v.push_back(uint8_t((p[x * depth / 8] >> (8 - depth - x * depth % 8) & ((1 << depth) - 1)) & ((1 << bits) - 1))); }
        int least = std::max(2, bits);
        Bytes packed = lzw(v, least, false);
        w.put(uint8_t(least));
        for (size_t at = 0; at < packed.size(); at += 255) { size_t n = std::min<size_t>(255, packed.size() - at); w.put(uint8_t(n)); w.put(&packed[at], n); }
        w.put(uint8_t(0));
    }
    w.put(uint8_t(0x3B));
    return w.b;
}

static Bytes write_bmp(const Bitmap &source) {
    std::shared_ptr<Bitmap> made;
    const Bitmap *b = &source;
    INT f = b->format;
    if (!(f & FormatIndexed) && f != Format555 && f != Format565 && f != Format24 && f != Format32 && f != FormatARGB) { made = with_palette(source, f & FormatAlpha ? INT(FormatARGB) : INT(Format24), {}, 0); b = made.get(); f = b->format; }
    uint32_t colors = f & FormatIndexed ? uint32_t(std::min(b->palette.size(), size_t(1) << bits_of(f))) : 0, masks = f == Format565 ? 12 : 0;
    uint32_t stride = uint32_t(stride_of(b->w, f)), start = 54 + colors * 4 + masks;
    Writer w;
    w.put("BM", 2); w.put(start + stride * uint32_t(b->h)); w.put(uint32_t(0)); w.put(start);
    w.put(uint32_t(40)); w.put(b->w); w.put(b->h); w.put(uint16_t(1)); w.put(uint16_t(bits_of(f))); w.put(uint32_t(masks ? 3 : 0)); w.put(stride * uint32_t(b->h));
    w.put(int32_t(std::lround(b->dpi_x / 0.0254))); w.put(int32_t(std::lround(b->dpi_y / 0.0254))); w.put(colors); w.put(uint32_t(0));
    if (masks) { w.put(uint32_t(0xF800)); w.put(uint32_t(0x7E0)); w.put(uint32_t(0x1F)); }
    for (uint32_t i = 0; i < colors; i++) w.put(b->palette[i] & 0xFFFFFF);
    for (int y = b->h - 1; y >= 0; y--) w.put(b->row(y), stride);
    return w.b;
}

// Fax pages: runs of white and black.
namespace {
constexpr const char *RUNS[2][64] = {
    { "00110101", "000111", "0111", "1000", "1011", "1100", "1110", "1111", "10011", "10100", "00111", "01000", "001000", "000011", "110100", "110101", "101010", "101011", "0100111", "0001100", "0001000", "0010111",
      "0000011", "0000100", "0101000", "0101011", "0010011", "0100100", "0011000", "00000010", "00000011", "00011010", "00011011", "00010010", "00010011", "00010100", "00010101", "00010110", "00010111", "00101000",
      "00101001", "00101010", "00101011", "00101100", "00101101", "00000100", "00000101", "00001010", "00001011", "01010010", "01010011", "01010100", "01010101", "00100100", "00100101", "01011000", "01011001",
      "01011010", "01011011", "01001010", "01001011", "00110010", "00110011", "00110100" },
    { "0000110111", "010", "11", "10", "011", "0011", "0010", "00011", "000101", "000100", "0000100", "0000101", "0000111", "00000100", "00000111", "000011000", "0000010111", "0000011000", "0000001000", "00001100111",
      "00001101000", "00001101100", "00000110111", "00000101000", "00000010111", "00000011000", "000011001010", "000011001011", "000011001100", "000011001101", "000001101000", "000001101001", "000001101010",
      "000001101011", "000011010010", "000011010011", "000011010100", "000011010101", "000011010110", "000011010111", "000001101100", "000001101101", "000011011010", "000011011011", "000001010100", "000001010101",
      "000001010110", "000001010111", "000001100100", "000001100101", "000001010010", "000001010011", "000000100100", "000000110111", "000000111000", "000000100111", "000000101000", "000001011000", "000001011001",
      "000000101011", "000000101100", "000001011010", "000001100110", "000001100111" } };
constexpr const char *LONG_RUNS[2][27] = {
    { "11011", "10010", "010111", "0110111", "00110110", "00110111", "01100100", "01100101", "01101000", "01100111", "011001100", "011001101", "011010010", "011010011", "011010100", "011010101", "011010110", "011010111",
      "011011000", "011011001", "011011010", "011011011", "010011000", "010011001", "010011010", "011000", "010011011" },
    { "0000001111", "000011001000", "000011001001", "000001011011", "000000110011", "000000110100", "000000110101", "0000001101100", "0000001101101", "0000001001010", "0000001001011", "0000001001100", "0000001001101",
      "0000001110010", "0000001110011", "0000001110100", "0000001110101", "0000001110110", "0000001110111", "0000001010010", "0000001010011", "0000001010100", "0000001010101", "0000001011010", "0000001011011",
      "0000001100100", "0000001100101" } };
constexpr const char *LONGER_RUNS[13] = { "00000001000", "00000001100", "00000001101", "000000010010", "000000010011", "000000010100", "000000010101", "000000010110", "000000010111", "000000011100", "000000011101", "000000011110", "000000011111" };
struct Fax {
    Bytes out;
    int free = 0;
    void bits(const char *s) { for (; *s; s++) { if (!free) { out.push_back(0); free = 8; } free--; if (*s == '1') out.back() |= uint8_t(1 << free); } }
    void run(int n, bool black) {
        while (n >= 2560 + 64) { bits(LONGER_RUNS[12]); n -= 2560; }
        if (n >= 1792) { bits(LONGER_RUNS[(n - 1792) / 64]); n = (n - 1792) % 64; }
        else if (n >= 64) { bits(LONG_RUNS[black][n / 64 - 1]); n %= 64; }
        bits(RUNS[black][n]);
    }
    // Where the colour changes, the row's end last.
    static std::vector<int> changes(const uint8_t *row, int w) { std::vector<int> v; bool was = false; for (int x = 0; x < w; x++) { bool b = row[x >> 3] >> (7 - (x & 7)) & 1; if (b != was) { v.push_back(x); was = b; } } return v; }
    void row(const std::vector<int> &v, int w) { int at = 0; bool black = false; for (size_t i = 0; i <= v.size(); i++) { int e = i < v.size() ? v[i] : w; run(e - at, black); at = e; black = !black; } }
    void second(const std::vector<int> &above, const std::vector<int> &now, int w) {
        int a0 = -1;
        bool black = false;
        auto after = [&](const std::vector<int> &v, int x, bool odd) { for (size_t i = odd; i < v.size(); i += 2) if (v[i] > x) return i; return v.size(); };
        auto at = [&](const std::vector<int> &v, size_t i) { return i < v.size() ? v[i] : w; };
        while (a0 < w) {
            // The next change that turns away from the colour now, above and here.
            size_t b = after(above, a0, black);
            int b1 = at(above, b), b2 = at(above, b + 1), a1 = w, a2 = w;
            for (size_t i = black; i < now.size(); i += 2) if (now[i] > a0 || (a0 < 0 && now[i] == 0)) { a1 = now[i]; a2 = at(now, i + 1); break; }
            if (b2 < a1) { bits("0001"); a0 = b2; continue; }
            int d = a1 - b1;
            if (d >= -3 && d <= 3) { static constexpr const char *V[] = { "0000010", "000010", "010", "1", "011", "000011", "0000011" }; bits(V[d + 3]); a0 = a1; black = !black; if (a0 >= w) break; }
            else { bits("001"); int from = std::max(a0, 0); run(a1 - from, black); run(a2 - a1, !black); a0 = a2; }
        }
    }
};
}
Bytes write_tiff(const std::vector<Encoding::Page> &pages) {
    Writer w;
    w.put("II*\0", 4);
    w.put(uint32_t(0));
    size_t link = 4;
    for (size_t k = 0; k < pages.size(); k++) {
        std::shared_ptr<Bitmap> b = pages[k].image;
        const Options &o = pages[k].o;
        INT f = b->format, want = o.depth == 1 ? Format1 : o.depth == 4 ? Format4 : o.depth == 8 ? Format8 : o.depth == 24 ? Format24 : o.depth == 32 ? INT(FormatARGB) : f & FormatIndexed ? f : f & FormatAlpha ? INT(FormatARGB) : INT(Format24);
        bool fax = o.compression == 3 || o.compression == 4 || o.compression == 5;
        if (fax) want = Format1;
        if (want != f) b = with_palette(*b, want, default_palette(want), 9);
        int depth = bits_of(want), samples = depth <= 8 ? 1 : depth / 8;
        bool black = want == Format1 && b->palette.size() == 2;
        auto dark = [](ARGB c) { return (c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255) < 1275; };
        bool two = fax || (black && ((b->palette[0] == 0xFF000000 && b->palette[1] == 0xFFFFFFFF) || (b->palette[1] == 0xFF000000 && b->palette[0] == 0xFFFFFFFF)));
        // On a fax page white is 0.
        bool flip = fax && !b->palette.empty() && dark(b->palette[0]);
        size_t bytes = (size_t(b->w) * size_t(depth) + 7) / 8;
        Bytes raw;
        std::vector<ARGB> row(static_cast<size_t>(b->w));
        for (int y = 0; y < b->h; y++) {
            if (samples == 1) { raw.insert(raw.end(), b->row(y), b->row(y) + bytes); if (flip) for (size_t i = raw.size() - bytes; i < raw.size(); i++) raw[i] = uint8_t(~raw[i]); }
            else { b->load(y, 0, b->w, row.data()); for (ARGB c : row) { raw.push_back(uint8_t(c >> 16)); raw.push_back(uint8_t(c >> 8)); raw.push_back(uint8_t(c)); if (samples == 4) raw.push_back(uint8_t(c >> 24)); } }
        }
        int compression = o.compression == 6 ? 1 : o.compression == 3 ? 3 : o.compression == 4 ? 4 : o.compression == 5 ? 2 : 5;
        Bytes packed;
        if (fax) {
            Fax x;
            std::vector<int> above;
            for (int y = 0; y < b->h; y++) {
                auto now = Fax::changes(&raw[size_t(y) * bytes], b->w);
                if (compression == 4) x.second(above, now, b->w);
                else { if (compression == 3) x.bits("000000000001"); x.row(now, b->w); if (compression == 2) x.free = 0; }
                above = std::move(now);
            }
            if (compression == 4) x.bits("000000000001000000000001");
            packed = std::move(x.out);
        } else packed = compression == 5 ? lzw(raw, 8, true) : std::move(raw);
        w.pad();
        uint32_t data = uint32_t(w.b.size()), size = uint32_t(packed.size());
        w.put(packed.data(), packed.size());
        w.pad();
        struct Row { uint16_t tag, type; uint32_t count, value; };
        std::vector<Row> rows;
        auto place = [&](const void *p, size_t n) { w.pad(); auto at = uint32_t(w.b.size()); w.put(p, n); return at; };
        rows.push_back({ 0xFE, 4, 1, pages.size() > 1 ? 2u : 0u });
        rows.push_back({ 0x100, 4, 1, uint32_t(b->w) }); rows.push_back({ 0x101, 4, 1, uint32_t(b->h) });
        uint16_t depths[4] = { 8, 8, 8, 8 };
        if (samples == 1) rows.push_back({ 0x102, 3, 1, uint32_t(depth) }); else rows.push_back({ 0x102, 3, uint32_t(samples), place(depths, size_t(2 * samples)) });
        rows.push_back({ 0x103, 3, 1, uint32_t(compression) });
        rows.push_back({ 0x106, 3, 1, samples > 1 ? 2u : fax ? 0u : two ? (dark(b->palette[0]) ? 1u : 0u) : 3u });
        rows.push_back({ 0x111, 4, 1, data }); rows.push_back({ 0x115, 3, 1, uint32_t(samples) }); rows.push_back({ 0x116, 4, 1, uint32_t(b->h) }); rows.push_back({ 0x117, 4, 1, size });
        uint32_t x[2] = { uint32_t(std::lround(b->dpi_x * 1000)), 1000 }, y[2] = { uint32_t(std::lround(b->dpi_y * 1000)), 1000 };
        rows.push_back({ 0x11A, 5, 1, place(x, 8) }); rows.push_back({ 0x11B, 5, 1, place(y, 8) }); rows.push_back({ 0x128, 3, 1, 2 });
        if (pages.size() > 1) rows.push_back({ 0x129, 3, 2, uint32_t(k) | uint32_t(pages.size()) << 16 });
        if (samples == 1 && !two) {
            size_t n = size_t(1) << depth;
            std::vector<uint16_t> t(3 * n);
            for (size_t i = 0; i < n && i < b->palette.size(); i++) for (size_t c = 0; c < 3; c++) t[c * n + i] = uint16_t((b->palette[i] >> (16 - 8 * c) & 255) * 257);
            rows.push_back({ 0x140, 3, uint32_t(3 * n), place(t.data(), t.size() * 2) });
        }
        if (samples == 4) rows.push_back({ 0x152, 3, 1, 2 });
        for (uint32_t id : { 0x10Eu, 0x10Fu, 0x110u, 0x112u, 0x131u, 0x132u, 0x13Bu, 0x8298u }) if (auto *p = property(*pages[k].image, id); p && !p->value.empty()) {
            if (p->type == 2) { uint32_t v = 0; size_t n = p->value.size(); if (n <= 4) memcpy(&v, p->value.data(), n); else v = place(p->value.data(), n); rows.push_back({ uint16_t(id), 2, uint32_t(n), v }); }
            else if (p->type == 3 && p->value.size() == 2) rows.push_back({ uint16_t(id), 3, 1, uint32_t(p->value[0] | p->value[1] << 8) });
        }
        if (uint32_t at = write_directory(w, *pages[k].image, 1)) rows.push_back({ 0x8769, 4, 1, at });
        if (uint32_t at = write_directory(w, *pages[k].image, 2)) rows.push_back({ 0x8825, 4, 1, at });
        std::sort(rows.begin(), rows.end(), [](auto &a, auto &b) { return a.tag < b.tag; });
        w.pad();
        w.set(link, uint32_t(w.b.size()));
        w.put(uint16_t(rows.size()));
        for (auto &r : rows) { w.put(r.tag); w.put(r.type); w.put(r.count); w.put(r.value); }
        link = w.b.size();
        w.put(uint32_t(0));
    }
    return w.b;
}

static Bytes write_jpeg(const Bitmap &b, const Options &o) {
    Pixels p = b.pixels();
    bool gray = b.format & FormatIndexed && std::all_of(b.palette.begin(), b.palette.end(), [](ARGB c) { return (c & 255) == (c >> 8 & 255) && (c & 255) == (c >> 16 & 255); });
    size_t each = gray ? 1 : 3, row = size_t(b.w) * each;
    Held<CFMutableDataRef> d(CFDataCreateMutable(nullptr, 0));
    CFDataSetLength(d, CFIndex(row * size_t(b.h)));
    uint8_t *to = CFDataGetMutableBytePtr(d);
    // What is clear becomes black, as a format without alpha has it.
    for (ARGB c : p.at) { c = premultiplied(c); if (gray) *to++ = uint8_t(c); else { *to++ = uint8_t(c >> 16); *to++ = uint8_t(c >> 8); *to++ = uint8_t(c); } }
    Held<CGDataProviderRef> from(CGDataProviderCreateWithCFData(d));
    Held<CGColorSpaceRef> space(gray ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateDeviceRGB());
    Held<CGImageRef> image(CGImageCreate(size_t(b.w), size_t(b.h), 8, 8 * each, row, space, uint32_t(kCGImageAlphaNone), from, nullptr, false, kCGRenderingIntentDefault));
    Held<CFMutableDataRef> made(CFDataCreateMutable(nullptr, 0));
    Held<CGImageDestinationRef> dest(CGImageDestinationCreateWithData(made, CFSTR("public.jpeg"), 1, nullptr));
    if (!image || !dest) return {};
    double q = std::clamp(o.quality, 0, 100) / 100.0;
    Held<CFNumberRef> quality(CFNumberCreate(nullptr, kCFNumberDoubleType, &q));
    const void *k[] = { kCGImageDestinationLossyCompressionQuality }, *v[] = { quality };
    Held<CFDictionaryRef> options(CFDictionaryCreate(nullptr, k, v, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    CGImageDestinationAddImage(dest, image, options);
    if (!CGImageDestinationFinalize(dest)) return {};
    const uint8_t *s = CFDataGetBytePtr(made);
    size_t n = size_t(CFDataGetLength(made));
    // The head is written anew: JFIF with the resolution, then the image's own Exif properties.
    Bytes out{ 0xFF, 0xD8, 0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 1 };
    for (double v : { b.dpi_x, b.dpi_y }) { auto i = uint16_t(std::clamp(std::lround(v), 1l, 65535l)); out.push_back(uint8_t(i >> 8)); out.push_back(uint8_t(i)); }
    out.push_back(0); out.push_back(0);
    Bytes exif = write_exif(b);
    if (!exif.empty() && exif.size() < 65500) { size_t m = exif.size() + 8; out.insert(out.end(), { 0xFF, 0xE1, uint8_t(m >> 8), uint8_t(m), 'E', 'x', 'i', 'f', 0, 0 }); out.insert(out.end(), exif.begin(), exif.end()); }
    size_t at = 2;
    while (at + 4 <= n && s[at] == 0xFF && s[at + 1] >= 0xE0 && s[at + 1] <= 0xEF) at += 2 + size_t(s[at + 2] << 8 | s[at + 3]);
    out.insert(out.end(), s + at, s + n);
    return out;
}

Options::Options(const EncoderParameters *p) {
    if (!p) return;
    static constexpr GUID QUALITY = mbi::guid_of("1D5BE4B5-FA4A-452D-9CDD-5DB35105E7EB"), COMPRESSION = mbi::guid_of("E09D739D-CCD4-44EE-8EBA-3FBF8BE4FC58"), DEPTH = mbi::guid_of("66087055-AD66-4C7C-9A18-38A2310B8337"),
        FLAG = mbi::guid_of("292266FC-AC40-47BF-8CFC-A85B89A655DE"), TRANSFORM = mbi::guid_of("8D0EB2D1-A58E-4EA8-AA14-108074B7B6F9");
    for (UINT i = 0; i < p->count && i < 64; i++) {
        const EncoderParameter e = parameter_at(p, i);
        if (!e.value || !e.count) continue;
        auto number = [&](ULONG k) { return e.type == 1 ? static_cast<const uint8_t *>(e.value)[k] : e.type == 3 ? static_cast<const uint16_t *>(e.value)[k] : int(static_cast<const uint32_t *>(e.value)[k]); };
        if (e.what == QUALITY) quality = number(0);
        else if (e.what == COMPRESSION) compression = number(0);
        else if (e.what == DEPTH) depth = number(0);
        else if (e.what == FLAG) flag = number(0);
        else if (e.what == TRANSFORM) for (ULONG k = 0; k < e.count; k++) transforms.push_back(number(k));
    }
}
void turn(Bitmap &b, INT how);
bool encode(FileKind k, const std::vector<Encoding::Page> &pages, Bytes &out) {
    if (pages.empty()) return false;
    const Bitmap &b = *pages[0].image;
    const Options &o = pages[0].o;
    switch (k) {
        case FilePNG: return encode_png(b, out);
        case FileBMP: out = write_bmp(b); break;
        case FileGIF: out = write_gif(pages); break;
        case FileTIFF: out = write_tiff(pages); break;
        case FileJPEG:
            if (!o.transforms.empty()) {
                Bitmap copy(b.w, b.h, FormatARGB, false);
                copy.set(b.pixels());
                copy.dpi_x = b.dpi_x; copy.dpi_y = b.dpi_y; copy.properties = b.properties;
                for (int t : o.transforms) turn(copy, t == 13 ? 1 : t == 14 ? 2 : t == 15 ? 3 : t == 16 ? 4 : t == 17 ? 6 : 0);
                out = write_jpeg(copy, o);
            } else out = write_jpeg(b, o);
            break;
        default: return false;
    }
    return !out.empty();
}
Status Encoding::finish() {
    if (!open) return Ok;
    open = false;
    Bytes b;
    if (!encode(kind, pages, b)) return GenericError;
    pages.clear();
    if (stream) { Ref<IStream> s = std::move(stream); return write_stream(s.get(), b) ? Ok : GenericError; }
    return write_file(file.c_str(), b);
}
Encoding::~Encoding() { try { finish(); } catch (...) {} }
