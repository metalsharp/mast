// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Reading image files. PNG, GIF, BMP and icons are read here, so that palettes and formats come out as GDI+ has them;
// ImageIO reads JPEG and TIFF. From the PNG, GIF89a, Exif and TIFF specifications.
#include <ImageIO/ImageIO.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>
#include "codec.hpp"
__asm__(".linker_option \"-lz\"");

static uint32_t be32(const uint8_t *p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

GUID raw_format(FileKind k) {
    static constexpr uint32_t LAST[] = { 0xAB, 0xAE, 0xB0, 0xAC, 0xAD, 0xB1, 0xAF, 0xB5, 0xA9 };
    GUID g = mbi::guid_of("B96B3CA9-0728-11D3-9D7B-0000F81EF32E");
    g.a = (g.a & ~0xFFu) | LAST[k];
    return g;
}
FileKind kind_of(const Bytes &b) {
    auto starts = [&](const char *s, size_t n) { return b.size() >= n && !memcmp(b.data(), s, n); };
    if (starts("\x89PNG\r\n\x1A\n", 8)) return FilePNG;
    if (starts("GIF87a", 6) || starts("GIF89a", 6)) return FileGIF;
    if (starts("BM", 2)) return FileBMP;
    if (starts("\xFF\xD8", 2)) return FileJPEG;
    if (starts("II*\0", 4) || starts("MM\0*", 4)) return FileTIFF;
    if (starts("\0\0\1\0", 4)) return FileICO;
    if (starts("\1\0\0\0", 4) && b.size() > 44 && !memcmp(b.data() + 40, " EMF", 4)) return FileEMF;
    if (starts("\xD7\xCD\xC6\x9A", 4) || (b.size() > 18 && (b[0] == 1 || b[0] == 2) && !b[1] && b[2] == 9 && !b[3])) return FileWMF;
    return FileUnknown;
}

// Properties.
const Property *property(const Image &i, uint32_t id) { for (auto &p : i.properties) if (p.id == id) return &p; return nullptr; }
void set_property(Image &i, uint32_t id, uint16_t type, const void *value, size_t size) {
    auto *v = static_cast<const uint8_t *>(value);
    for (auto &p : i.properties) if (p.id == id) { p.type = type; p.value.assign(v, v + size); return; }
    i.properties.push_back({ id, type, { v, v + size } });
}
static void set_text(Image &i, uint32_t id, const std::string &s) { set_property(i, id, 2, s.c_str(), s.size() + 1); }

// The tags of a TIFF structure, as JPEG files have in their Exif part too.
namespace {
constexpr size_t SIZES[] = { 0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8 };
struct Tags {
    const uint8_t *p;
    size_t n;
    bool big;
    uint16_t u16(size_t at) const { return at + 2 > n ? 0 : big ? uint16_t(p[at] << 8 | p[at + 1]) : uint16_t(p[at] | p[at + 1] << 8); }
    uint32_t u32(size_t at) const { return at + 4 > n ? 0 : big ? be32(p + at) : uint32_t(u16(at)) | uint32_t(u16(at + 2)) << 16; }
    template <class F> uint32_t each(size_t at, F &&f) const {
        int count = u16(at);
        if (!at || at + 2 + size_t(count) * 12 > n) return 0;
        for (int i = 0; i < count; i++) {
            size_t e = at + 2 + size_t(i) * 12;
            uint16_t type = u16(e + 2);
            uint32_t many = u32(e + 4);
            if (type >= 13 || !SIZES[type] || many > n) continue;
            size_t size = SIZES[type] * many, from = size <= 4 ? e + 8 : u32(e + 8);
            if (from + size > n) continue;
            f(u16(e), type, many, from, size);
        }
        return u32(at + 2 + size_t(count) * 12);
    }
    Bytes value(uint16_t type, size_t from, size_t size) const {
        Bytes v(p + from, p + from + size);
        size_t unit = type == 5 || type == 10 ? 4 : SIZES[type];
        if (big && unit > 1) for (size_t i = 0; i + unit <= size; i += unit) std::reverse(v.begin() + long(i), v.begin() + long(i + unit));
        return v;
    }
};
// What a tag of the thumbnail's is called.
uint32_t of_thumbnail(uint16_t tag) {
    static constexpr std::pair<uint16_t, uint16_t> MAP[] = { { 0x100, 0x5020 }, { 0x101, 0x5021 }, { 0x102, 0x5022 }, { 0x103, 0x5023 }, { 0x106, 0x5024 }, { 0x10E, 0x5025 }, { 0x10F, 0x5026 }, { 0x110, 0x5027 },
        { 0x111, 0x5028 }, { 0x112, 0x5029 }, { 0x115, 0x502A }, { 0x116, 0x502B }, { 0x117, 0x502C }, { 0x11A, 0x502D }, { 0x11B, 0x502E }, { 0x11C, 0x502F }, { 0x128, 0x5030 }, { 0x12D, 0x5031 }, { 0x131, 0x5032 },
        { 0x132, 0x5033 }, { 0x13B, 0x5034 }, { 0x13E, 0x5035 }, { 0x13F, 0x5036 }, { 0x211, 0x5037 }, { 0x212, 0x5038 }, { 0x213, 0x5039 }, { 0x214, 0x503A }, { 0x8298, 0x503B } };
    for (auto &m : MAP) if (m.first == tag) return m.second;
    return 0;
}
}
bool read_exif(const uint8_t *p, size_t n, Image &to, size_t *directory) {
    if (n < 8) return false;
    Tags t{ p, n, p[0] == 'M' };
    auto keep = [&](uint32_t id, uint16_t type, size_t from, size_t size) { Bytes v = t.value(type, from, size); set_property(to, id, type, v.data(), v.size()); };
    uint32_t next = t.each(directory ? *directory : t.u32(4), [&](uint16_t tag, uint16_t type, uint32_t, size_t from, size_t size) {
        if (tag == 0x8769 || tag == 0x8825) t.each(t.u32(from), [&](uint16_t tag, uint16_t type, uint32_t, size_t from, size_t size) { keep(tag, type, from, size); });
        else keep(tag, type, from, size);
    });
    if (directory) { *directory = next; return true; }
    if (next) {
        uint32_t at = 0, size = 0;
        t.each(next, [&](uint16_t tag, uint16_t type, uint32_t, size_t from, size_t n) {
            if (tag == 0x201) at = t.u32(from);
            else if (tag == 0x202) size = t.u32(from);
            else if (uint32_t id = of_thumbnail(tag)) keep(id, type, from, n);
        });
        if (at && size && size_t(at) + size <= n) set_property(to, 0x501B, 1, p + at, size);
    }
    return true;
}
int exif_part(uint32_t id) { return id < 0x20 ? 2 : id >= 0x829A && id <= 0xA4FF && id != 0x8769 && id != 0x8825 && id != 0x8773 && id != 0x83BB && id != 0x8649 ? 1 : 0; }
uint32_t write_directory(Writer &w, const Image &image, int part) {
    std::vector<const Property *> v;
    for (auto &p : image.properties) if (exif_part(p.id) == part && p.type && p.type <= 12 && p.type != 6 && !p.value.empty()) v.push_back(&p);
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end(), [](auto *a, auto *b) { return a->id < b->id; });
    w.pad();
    size_t start = w.b.size(), at = start + 2;
    w.put(uint16_t(v.size()));
    w.b.resize(at + v.size() * 12 + 4);
    for (auto *p : v) {
        w.set(at, uint16_t(p->id)); w.set(at + 2, p->type); w.set(at + 4, uint32_t(p->value.size() / SIZES[p->type]));
        if (p->value.size() <= 4) memcpy(w.b.data() + at + 8, p->value.data(), p->value.size());
        else { w.set(at + 8, uint32_t(w.b.size())); w.put(p->value.data(), p->value.size()); if (w.b.size() & 1) w.b.push_back(0); }
        at += 12;
    }
    return uint32_t(start);
}
Bytes write_exif(const Image &image) {
    std::vector<const Property *> parts[3];                     // the first directory, Exif's, GPS'
    for (auto &p : image.properties) {
        if (p.id >= 0x5000 && p.id < 0x5200) continue;
        if (p.id == 0x201 || p.id == 0x202 || p.id == 0x301 || p.id == 0x302 || p.id == 0x303 || (p.id >= 0x100 && p.id <= 0x103) || p.id == 0x106 || p.id == 0x111 || (p.id >= 0x115 && p.id <= 0x11C) || p.id == 0x140) continue;
        if (!p.type || p.type > 12 || p.type == 6 || p.value.empty() || p.id > 0xFFFF) continue;
        parts[exif_part(p.id)].push_back(&p);
    }
    if (parts[0].empty() && parts[1].empty() && parts[2].empty()) return {};
    for (auto &v : parts) std::sort(v.begin(), v.end(), [](auto *a, auto *b) { return a->id < b->id; });
    Writer w;
    w.put("II*\0", 4);
    w.put(uint32_t(8));
    size_t links[2] = {};
    for (int k = 0; k < 3; k++) {
        auto &v = parts[k];
        if (k && v.empty()) continue;
        if (k) w.set(links[k - 1], uint32_t(w.b.size()));
        std::vector<std::pair<uint32_t, const Property *>> rows;
        for (auto *p : v) rows.push_back({ p->id, p });
        if (!k) { if (!parts[1].empty()) rows.push_back({ 0x8769, nullptr }); if (!parts[2].empty()) rows.push_back({ 0x8825, nullptr }); std::stable_sort(rows.begin(), rows.end(), [](auto &a, auto &b) { return a.first < b.first; }); }
        w.put(uint16_t(rows.size()));
        size_t at = w.b.size();
        w.b.resize(at + rows.size() * 12 + 4);
        for (auto &[id, p] : rows) {
            w.set(at, uint16_t(id));
            if (!p) { w.set(at + 2, uint16_t(4)); w.set(at + 4, uint32_t(1)); links[id == 0x8825] = at + 8; }
            else {
                w.set(at + 2, p->type); w.set(at + 4, uint32_t(p->value.size() / SIZES[p->type]));
                if (p->value.size() <= 4) memcpy(w.b.data() + at + 8, p->value.data(), p->value.size());
                else { w.set(at + 8, uint32_t(w.b.size())); w.put(p->value.data(), p->value.size()); if (w.b.size() & 1) w.b.push_back(0); }
            }
            at += 12;
        }
    }
    return w.b;
}

// PNG.
std::unique_ptr<Bitmap> read_png(const Bytes &b) {
    uint32_t w = 0, h = 0;
    int depth = 0, color = 0, laced = 0;
    std::vector<ARGB> palette;
    Bytes packed, clear;
    double dx = 0, dy = 0;
    Image kept(ImageUnknown);
    for (size_t at = 8; at + 12 <= b.size();) {
        uint32_t n = be32(&b[at]);
        if (n > b.size() - at - 12) n = uint32_t(b.size() - at - 12);
        const uint8_t *p = &b[at + 8];
        auto is = [&](const char *t) { return !memcmp(&b[at + 4], t, 4); };
        if (is("IHDR") && n >= 13) { w = be32(p); h = be32(p + 4); depth = p[8]; color = p[9]; laced = p[12]; }
        else if (is("PLTE")) for (uint32_t i = 0; i + 2 < n; i += 3) palette.push_back(0xFF000000 | uint32_t(p[i]) << 16 | uint32_t(p[i + 1]) << 8 | p[i + 2]);
        else if (is("tRNS")) clear.assign(p, p + n);
        else if (is("IDAT")) packed.insert(packed.end(), p, p + n);
        else if (is("pHYs") && n >= 9) {
            uint32_t x = be32(p), y = be32(p + 4);
            uint8_t unit = p[8];
            if (unit == 1) { dx = x * 0.0254; dy = y * 0.0254; }
            set_property(kept, 0x5110, 1, &unit, 1); set_property(kept, 0x5111, 4, &x, 4); set_property(kept, 0x5112, 4, &y, 4);
        }
        else if (is("gAMA") && n >= 4) { uint32_t v[2] = { be32(p), 100000 }; set_property(kept, 0x301, 5, v, 8); }
        else if (is("cHRM") && n >= 32) { uint32_t v[16]; for (int i = 0; i < 8; i++) { v[2 * i] = be32(p + 4 * i); v[2 * i + 1] = 100000; } set_property(kept, 0x13E, 5, v, 16); set_property(kept, 0x13F, 5, v + 4, 48); }
        else if (is("tIME") && n >= 7) { char t[24]; snprintf(t, sizeof t, "%04d:%02d:%02d %02d:%02d:%02d", p[0] << 8 | p[1], p[2] % 100, p[3] % 100, p[4] % 100, p[5] % 100, p[6] % 100); set_text(kept, 0x132, t); }
        else if (is("tEXt")) {
            std::string all(reinterpret_cast<const char *>(p), n);
            size_t cut = all.find('\0');
            if (cut != std::string::npos) {
                static const std::map<std::string, uint32_t> NAMES = { { "Title", 0x320 }, { "Author", 0x13B }, { "Description", 0x10E }, { "Copyright", 0x8298 }, { "Software", 0x131 }, { "Source", 0x110 }, { "Comment", 0x9286 } };
                auto i = NAMES.find(all.substr(0, cut));
                if (i != NAMES.end()) set_text(kept, i->second, all.substr(cut + 1));
            }
        }
        else if (is("IEND")) break;
        at += size_t(n) + 12;
    }
    int samples = color == 0 || color == 3 ? 1 : color == 2 ? 3 : color == 4 ? 2 : color == 6 ? 4 : 0;
    if (!w || !h || w > 65535 || h > 65535 || !samples || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16) || (depth < 8 && samples > 1) || (color == 3 && (palette.empty() || depth > 8)) || laced > 1) return nullptr;
    size_t bpp = size_t(samples * depth);
    struct Pass { uint32_t x, y, dx, dy; };
    static constexpr Pass LACED[7] = { { 0, 0, 8, 8 }, { 4, 0, 8, 8 }, { 0, 4, 4, 8 }, { 2, 0, 4, 4 }, { 0, 2, 2, 4 }, { 1, 0, 2, 2 }, { 0, 1, 1, 2 } }, WHOLE[1] = { { 0, 0, 1, 1 } };
    const Pass *passes = laced ? LACED : WHOLE;
    int count = laced ? 7 : 1;
    size_t size = 0;
    auto across = [&](const Pass &q) { return w > q.x ? (w - q.x + q.dx - 1) / q.dx : 0; };
    auto down = [&](const Pass &q) { return h > q.y ? (h - q.y + q.dy - 1) / q.dy : 0; };
    for (int k = 0; k < count; k++) if (across(passes[k])) size += (size_t(across(passes[k])) * bpp + 7) / 8 * down(passes[k]) + down(passes[k]);
    Bytes raw(size);
    z_stream z{};
    if (inflateInit(&z) != Z_OK) return nullptr;
    z.next_in = packed.data(); z.avail_in = uInt(packed.size()); z.next_out = raw.data(); z.avail_out = uInt(raw.size());
    int result = inflate(&z, Z_FINISH);
    size_t got = raw.size() - z.avail_out;
    inflateEnd(&z);
    if (!got || (result != Z_STREAM_END && result != Z_OK && result != Z_BUF_ERROR && result != Z_DATA_ERROR)) return nullptr;
    bool indexed = (color == 3 && clear.empty()) || (color == 0 && depth < 8 && clear.empty());
    INT format = indexed ? depth == 1 ? Format1 : depth <= 4 ? Format4 : Format8 : color == 2 && clear.empty() ? INT(Format24) : INT(FormatARGB);
    auto out = std::make_unique<Bitmap>(int(w), int(h), format);
    out->properties = std::move(kept.properties);
    if (indexed) {
        out->palette_flags = 0;
        if (color == 0) { palette.clear(); for (uint32_t i = 0; i < 1u << depth; i++) palette.push_back(0xFF000000 | (i * 255 / ((1u << depth) - 1)) * 0x10101); out->palette_flags = 2; }
        out->palette = palette;
        out->palette.resize(std::min<size_t>(palette.size(), size_t(1) << bits_of(format)));
    }
    if (dx > 0 && dy > 0) { out->dpi_x = dx; out->dpi_y = dy; out->flags |= 0x1000; }
    out->flags |= 0x12000 | (color == 0 || color == 4 ? 0x40 : 0x10);
    if (color == 0 || color == 4) out->flags &= ~0x10u;
    uint8_t *line = raw.data();
    size_t step = std::max<size_t>(1, bpp / 8);
    std::vector<ARGB> row(w);
    std::vector<uint8_t> index(w);
    uint32_t key[3] = { ~0u, ~0u, ~0u };
    if (color == 0 && clear.size() >= 2) key[0] = uint32_t(clear[0] << 8 | clear[1]);
    if (color == 2 && clear.size() >= 6) for (int i = 0; i < 3; i++) key[i] = uint32_t(clear[size_t(2 * i)] << 8 | clear[size_t(2 * i + 1)]);
    for (int k = 0; k < count; k++) {
        const Pass &q = passes[k];
        uint32_t pw = across(q), ph = down(q);
        if (!pw) continue;
        size_t bytes = (size_t(pw) * bpp + 7) / 8;
        const uint8_t *above = nullptr;
        for (uint32_t y = 0; y < ph; y++, line += bytes + 1) {
            uint8_t *p = line + 1;
            for (size_t i = 0; i < bytes; i++) {
                int left = i >= step ? p[i - step] : 0, up = above ? above[i] : 0, corner = above && i >= step ? above[i - step] : 0, add = 0;
                switch (line[0]) {
                    case 1: add = left; break;
                    case 2: add = up; break;
                    case 3: add = (left + up) / 2; break;
                    case 4: { int v = left + up - corner, l = std::abs(v - left), u = std::abs(v - up), c = std::abs(v - corner); add = l <= u && l <= c ? left : u <= c ? up : corner; break; }
                    default: break;
                }
                p[i] = uint8_t(p[i] + add);
            }
            above = p;
            int ty = int(q.y + y * q.dy);
            auto sample = [&](size_t i) -> uint32_t { return depth == 16 ? uint32_t(p[2 * i] << 8 | p[2 * i + 1]) : depth == 8 ? p[i] : uint32_t(p[i * size_t(depth) / 8] >> (8 - depth - int(i * size_t(depth) % 8))) & ((1u << depth) - 1); };
            if (indexed) {
                BYTE *to = out->row(ty);
                for (uint32_t i = 0; i < pw; i++) {
                    uint32_t x = q.x + i * q.dx, v = sample(i);
                    if (format == Format8) to[x] = BYTE(v);
                    else if (format == Format4) to[x >> 1] |= BYTE(v << (x & 1 ? 0 : 4));
                    else to[x >> 3] |= BYTE(v << (7 - (x & 7)));
                }
                continue;
            }
            for (uint32_t i = 0; i < pw; i++) {
                auto eight = [&](uint32_t v) { return depth == 16 ? v >> 8 : depth == 8 ? v : v * 255 / ((1u << depth) - 1); };
                ARGB c = 0;
                size_t s = size_t(i) * size_t(samples);
                if (color == 3) { uint32_t v = sample(i); c = v < palette.size() ? palette[v] : 0xFF000000; if (v < clear.size()) c = (c & 0xFFFFFF) | uint32_t(clear[v]) << 24; }
                else if (color == 0) { uint32_t v = sample(i); c = v == key[0] ? 0 : 0xFF000000 | eight(v) * 0x10101; }
                else if (color == 4) c = eight(sample(s + 1)) << 24 | eight(sample(s)) * 0x10101;
                else {
                    uint32_t r = sample(s), g = sample(s + 1), l = sample(s + 2), a = color == 6 ? eight(sample(s + 3)) : r == key[0] && g == key[1] && l == key[2] ? 0 : 255;
                    c = a << 24 | eight(r) << 16 | eight(g) << 8 | eight(l);
                }
                if (q.dx == 1) row[q.x + i] = c; else out->store(ty, int(q.x + i * q.dx), 1, &c);
            }
            if (q.dx == 1) out->store(ty, int(q.x), int(pw), row.data() + q.x);
        }
    }
    return out;
}

// GIF. One frame keeps its palette; more are put together as they show, in 32 bits.
namespace {
struct Gif : Picture {
    struct Frame { size_t data; int l, t, w, h, delay = 0, left = 0, clear = -1; bool laced; std::vector<ARGB> colors; };
    int w = 0, h = 0, loops = 0, background = 0;
    bool looping = false;
    std::vector<ARGB> colors;
    std::vector<Frame> all;
    std::string comment;
    std::vector<ARGB> canvas, kept;     // what shows after `shown` frames
    UINT shown = 0;
    using Picture::Picture;
    bool parse() {
        const Bytes &b = bytes;
        if (b.size() < 13) return false;
        size_t at = 13;
        w = b[6] | b[7] << 8; h = b[8] | b[9] << 8;
        background = b[11];
        auto table = [&](int bits) { std::vector<ARGB> v; for (int i = 0; i < 2 << bits && at + 3 <= b.size(); i++, at += 3) v.push_back(0xFF000000 | uint32_t(b[at]) << 16 | uint32_t(b[at + 1]) << 8 | b[at + 2]); return v; };
        auto skip = [&](Bytes *to) { while (at < b.size() && b[at]) { size_t n = std::min<size_t>(b[at], b.size() - at - 1); if (to) to->insert(to->end(), &b[at] + 1, &b[at] + 1 + n); at += n + 1; } at++; };
        if (b[10] & 0x80) colors = table(b[10] & 7);
        int delay = 0, left = 0, clear = -1;
        while (at < b.size()) {
            uint8_t kind = b[at++];
            if (kind == 0x3B) break;
            if (kind == 0x21 && at < b.size()) {
                uint8_t label = b[at++];
                Bytes v;
                skip(&v);
                if (label == 0xF9 && v.size() >= 4) { left = v[0] >> 2 & 7; delay = v[1] | v[2] << 8; clear = v[0] & 1 ? v[3] : -1; }
                else if (label == 0xFF && v.size() >= 14 && (!memcmp(v.data(), "NETSCAPE2.0", 11) || !memcmp(v.data(), "ANIMEXTS1.0", 11)) && v[11] == 1) { loops = v[12] | v[13] << 8; looping = true; }
                else if (label == 0xFE) comment.append(v.begin(), v.end());
            } else if (kind == 0x2C && at + 9 < b.size()) {
                Frame f;
                f.l = b[at] | b[at + 1] << 8; f.t = b[at + 2] | b[at + 3] << 8; f.w = b[at + 4] | b[at + 5] << 8; f.h = b[at + 6] | b[at + 7] << 8;
                uint8_t bits = b[at + 8];
                at += 9;
                f.laced = bits & 0x40;
                f.colors = bits & 0x80 ? table(bits & 7) : colors;
                f.data = at++;
                f.delay = delay; f.left = left; f.clear = clear;
                skip(nullptr);
                all.push_back(std::move(f));
                delay = left = 0; clear = -1;
            } else break;
        }
        if (!w || !h) { if (all.empty()) return false; w = all[0].w; h = all[0].h; }
        frames = UINT(all.size());
        dimension = DIMENSION_TIME;
        return !all.empty() && w && h;
    }
    Bytes unpack(const Frame &f) const {
        Bytes out;
        out.reserve(size_t(f.w) * size_t(f.h));
        size_t want = size_t(f.w) * size_t(f.h), at = f.data;
        if (at >= bytes.size()) return Bytes(want);
        int least = std::clamp<int>(bytes[at++], 1, 11);
        std::vector<uint16_t> before(4096);
        std::vector<uint8_t> last(4096), first(4096), run;
        int clear = 1 << least, next = clear + 2, width = least + 1, old = -1;
        for (int i = 0; i < clear; i++) last[size_t(i)] = first[size_t(i)] = uint8_t(i);
        uint32_t held = 0;
        int have = 0;
        size_t block = 0;
        while (out.size() < want) {
            while (have < width) {
                if (!block) { if (at >= bytes.size() || !(block = bytes[at++])) goto done; }
                if (at >= bytes.size()) goto done;
                held |= uint32_t(bytes[at++]) << have; have += 8; block--;
            }
            {
                int code = int(held & ((1u << width) - 1));
                held >>= width; have -= width;
                if (code == clear) { next = clear + 2; width = least + 1; old = -1; continue; }
                if (code == clear + 1) break;
                if (code > next || (code == next && old < 0)) break;
                run.clear();
                int c = code;
                if (code == next) { run.push_back(first[size_t(old)]); c = old; }
                while (c >= clear + 2) { run.push_back(last[size_t(c)]); c = before[size_t(c)]; }
                run.push_back(uint8_t(c));
                out.insert(out.end(), run.rbegin(), run.rend());
                if (old >= 0 && next < 4096) { before[size_t(next)] = uint16_t(old); last[size_t(next)] = run.back(); first[size_t(next)] = first[size_t(old)]; next++; if (next == 1 << width && width < 12) width++; }
                old = code;
            }
        }
    done:
        out.resize(want);
        if (!f.laced) return out;
        Bytes v(want);
        size_t from = 0;
        static constexpr int START[] = { 0, 4, 2, 1 }, STEP[] = { 8, 8, 4, 2 };
        for (int k = 0; k < 4; k++) for (int y = START[k]; y < f.h; y += STEP[k]) { memcpy(&v[size_t(y) * size_t(f.w)], &out[from], size_t(f.w)); from += size_t(f.w); }
        return v;
    }
    void advance() {
        size_t n = size_t(w) * size_t(h);
        if (!shown) { canvas.assign(n, 0); kept = canvas; }
        else {
            const Frame &f = all[shown - 1];
            if (f.left == 2) { for (int y = std::max(0, f.t); y < std::min(h, f.t + f.h); y++) for (int x = f.l; x < std::min(w, f.l + f.w); x++) canvas[size_t(y) * size_t(w) + size_t(x)] = 0; }
            else if (f.left == 3) canvas = kept;
        }
        const Frame &f = all[shown];
        if (f.left == 3) kept = canvas;
        Bytes v = unpack(f);
        for (int y = 0; y < f.h && f.t + y < h; y++) for (int x = 0; x < f.w && f.l + x < w; x++) {
            int i = v[size_t(y) * size_t(f.w) + size_t(x)];
            if (i != f.clear && size_t(i) < f.colors.size()) canvas[size_t(f.t + y) * size_t(w) + size_t(f.l + x)] = f.colors[size_t(i)];
        }
        shown++;
    }
    std::unique_ptr<Bitmap> load(UINT frame) override {
        std::unique_ptr<Bitmap> b;
        const Frame &f = all[frame];
        if (frames == 1) {
            b = std::make_unique<Bitmap>(w, h, Format8);
            b->palette = f.colors;
            b->palette_flags = 0;
            int fill = f.clear;
            bool whole = f.l == 0 && f.t == 0 && f.w >= w && f.h >= h;
            if (fill < 0 && !whole) { if (b->palette.size() < 256) { fill = int(b->palette.size()); b->palette.push_back(0); } else fill = background; }
            if (fill >= 0) { memset(b->bits, fill, size_t(b->stride) * size_t(h)); }
            Bytes v = unpack(f);
            for (int y = 0; y < f.h && f.t + y < h; y++) memcpy(b->row(f.t + y) + std::min(f.l, w), &v[size_t(y) * size_t(f.w)], size_t(std::clamp(w - f.l, 0, f.w)));
            if (f.clear >= 0 && size_t(f.clear) < b->palette.size()) { b->palette[size_t(f.clear)] = 0; b->palette_flags = 1; }
        } else {
            if (shown > frame + 1) shown = 0;
            while (shown < frame + 1) advance();
            b = std::make_unique<Bitmap>(w, h, FormatARGB, false);
            memcpy(b->bits, canvas.data(), canvas.size() * 4);
        }
        std::vector<uint32_t> delays;
        for (auto &f : all) delays.push_back(uint32_t(f.delay));
        if (frames > 1 || f.delay) set_property(*b, 0x5100, 4, delays.data(), delays.size() * 4);
        if (looping) { uint16_t n = uint16_t(loops); set_property(*b, 0x5101, 3, &n, 2); }
        if (!colors.empty()) { Bytes p; for (ARGB c : colors) { p.push_back(uint8_t(c >> 16)); p.push_back(uint8_t(c >> 8)); p.push_back(uint8_t(c)); } set_property(*b, 0x5102, 1, p.data(), p.size()); uint8_t i = uint8_t(background); set_property(*b, 0x5103, 1, &i, 1); }
        if (f.clear >= 0) { uint8_t i = uint8_t(f.clear); set_property(*b, 0x5104, 1, &i, 1); }
        if (!comment.empty()) set_text(*b, 0x9286, comment);
        b->flags |= 0x12010;
        if (f.clear >= 0) b->flags |= 2;
        return b;
    }
};

// What ImageIO reads.
struct Native : Picture {
    Held<CGImageSourceRef> source;
    using Picture::Picture;
    static std::unique_ptr<Bitmap> convert(CGImageRef i, FileKind kind) {
        int w = int(CGImageGetWidth(i)), h = int(CGImageGetHeight(i));
        if (w <= 0 || h <= 0 || w > 65535 || h > 65535) return nullptr;
        size_t bpc = CGImageGetBitsPerComponent(i), bpp = CGImageGetBitsPerPixel(i), row = CGImageGetBytesPerRow(i);
        CGColorSpaceRef space = CGImageGetColorSpace(i);
        CGColorSpaceModel model = space ? CGColorSpaceGetModel(space) : kCGColorSpaceModelMonochrome;
        CGBitmapInfo info = CGImageGetBitmapInfo(i);
        auto alpha = CGImageAlphaInfo(info & kCGBitmapAlphaInfoMask);
        auto order = info & kCGBitmapByteOrderMask;
        bool none = alpha == kCGImageAlphaNone || alpha == kCGImageAlphaNoneSkipFirst || alpha == kCGImageAlphaNoneSkipLast;
        std::unique_ptr<Bitmap> b;
        auto data = [&] { return Held<CFDataRef>(CGDataProviderCopyData(CGImageGetDataProvider(i))); };
        if (bpc <= 8 && bpc == bpp && none && (model == kCGColorSpaceModelMonochrome || model == kCGColorSpaceModelIndexed)) {
            auto d = data();
            if (d && size_t(CFDataGetLength(d)) >= row * size_t(h)) {
                INT format = bpc == 1 ? INT(Format1) : bpc <= 4 ? INT(Format4) : INT(Format8);
                b = std::make_unique<Bitmap>(w, h, format);
                size_t n = size_t(1) << bpc;
                b->palette.clear();
                if (model == kCGColorSpaceModelIndexed) {
                    size_t have = CGColorSpaceGetColorTableCount(space);
                    std::vector<uint8_t> t(have * 4 + 4);
                    if (CGColorSpaceGetNumberOfComponents(CGColorSpaceGetBaseColorSpace(space)) == 3) { CGColorSpaceGetColorTable(space, t.data()); for (size_t k = 0; k < std::min(have, n); k++) b->palette.push_back(0xFF000000 | uint32_t(t[3 * k]) << 16 | uint32_t(t[3 * k + 1]) << 8 | t[3 * k + 2]); }
                }
                bool turned = false;
                if (const CGFloat *decode = CGImageGetDecode(i)) turned = decode[0] > decode[1];
                if (b->palette.empty()) for (size_t k = 0; k < n; k++) { auto v = uint32_t(k * 255 / (n - 1)); b->palette.push_back(0xFF000000 | (turned ? 255 - v : v) * 0x10101); }
                b->palette_flags = model == kCGColorSpaceModelMonochrome ? 2 : 0;
                const uint8_t *p = CFDataGetBytePtr(d);
                for (int y = 0; y < h; y++, p += row) {
                    if (bpc != 2) memcpy(b->row(y), p, std::min(row, size_t(b->stride)));
                    else for (int x = 0; x < w; x++) b->row(y)[x >> 1] |= BYTE((p[x >> 2] >> (6 - 2 * (x & 3)) & 3) << (x & 1 ? 0 : 4));
                }
                return b;
            }
        }
        if (bpc == 8 && model == kCGColorSpaceModelRGB && (bpp == 24 || bpp == 32) && !(info & kCGBitmapFloatComponents)) {
            auto d = data();
            if (d && size_t(CFDataGetLength(d)) >= row * size_t(h - 1) + size_t(w) * bpp / 8) {
                b = std::make_unique<Bitmap>(w, h, none ? kind == FileTIFF && bpp == 32 ? INT(Format24) : INT(Format24) : INT(FormatARGB));
                std::vector<ARGB> line(static_cast<size_t>(w));
                bool little = order == kCGBitmapByteOrder32Little, first = alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaNoneSkipFirst;
                bool pre = alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaPremultipliedLast;
                const uint8_t *p = CFDataGetBytePtr(d);
                for (int y = 0; y < h; y++, p += row) {
                    for (int x = 0; x < w; x++) {
                        if (bpp == 24) { const uint8_t *q = p + 3 * x; line[size_t(x)] = 0xFF000000 | uint32_t(q[0]) << 16 | uint32_t(q[1]) << 8 | q[2]; continue; }
                        const uint8_t *q = p + 4 * x;
                        uint32_t v = little ? uint32_t(q[3]) << 24 | uint32_t(q[2]) << 16 | uint32_t(q[1]) << 8 | q[0] : be32(q);
                        ARGB c = first ? v : v >> 8 | v << 24;
                        if (none) c |= 0xFF000000;
                        line[size_t(x)] = pre ? plain(c) : c;
                    }
                    b->store(y, 0, w, line.data());
                }
                return b;
            }
        }
        // Anything else is drawn.
        b = std::make_unique<Bitmap>(w, h, none ? INT(Format32) : INT(FormatPARGB));
        Held<CGContextRef> c(CGBitmapContextCreate(b->bits, size_t(w), size_t(h), 8, size_t(b->stride), srgb(), uint32_t(none ? kCGImageAlphaNoneSkipFirst : kCGImageAlphaPremultipliedFirst) | uint32_t(kCGBitmapByteOrder32Little)));
        if (!c) return nullptr;
        CGContextDrawImage(c, CGRectMake(0, 0, w, h), i);
        c = nullptr;
        auto last = std::make_unique<Bitmap>(w, h, none ? INT(Format24) : INT(FormatARGB), false);
        last->set(b->pixels());
        return last;
    }
    std::unique_ptr<Bitmap> load(UINT frame) override {
        Held<CGImageRef> i(CGImageSourceCreateImageAtIndex(source, frame, nullptr));
        if (!i) return nullptr;
        auto b = convert(i, kind);
        if (!b) return nullptr;
        Held<CFDictionaryRef> all(CGImageSourceCopyPropertiesAtIndex(source, frame, nullptr));
        double x = 0, y = 0;
        auto number = [&](CFDictionaryRef d, CFStringRef k, double &to) { auto v = d ? static_cast<CFNumberRef>(CFDictionaryGetValue(d, k)) : nullptr; if (v) CFNumberGetValue(v, kCFNumberDoubleType, &to); };
        number(all, kCGImagePropertyDPIWidth, x); number(all, kCGImagePropertyDPIHeight, y);
        if (x > 0 && y > 0) { b->dpi_x = x; b->dpi_y = y; b->flags |= 0x1000; }
        bool gray = false;
        if (kind == FileTIFF) {
            size_t at = 0;
            Tags t{ bytes.data(), bytes.size(), bytes[0] == 'M' };
            at = t.u32(4);
            for (UINT k = 0; k < frame && at; k++) at = t.each(at, [](uint16_t, uint16_t, uint32_t, size_t, size_t) {});
            if (at) read_exif(bytes.data(), bytes.size(), *b, &at);
            if (auto *p = property(*b, 0x106); p && p->value.size() >= 2) gray = p->value[0] < 2;
        } else if (kind == FileJPEG) {
            for (size_t at = 2; at + 4 <= bytes.size() && bytes[at] == 0xFF;) {
                uint8_t m = bytes[at + 1];
                size_t n = size_t(bytes[at + 2] << 8 | bytes[at + 3]);
                if (m == 0xDA || at + 2 + n > bytes.size() || n < 2) break;
                const uint8_t *p = &bytes[at + 4];
                if (m == 0xE1 && n > 16 && !memcmp(p, "Exif\0", 6)) read_exif(p + 6, n - 8, *b);
                else if (m == 0xE2 && n > 16 && !memcmp(p, "ICC_PROFILE", 12) && p[13] == 1) set_property(*b, 0x8773, 1, p + 14, n - 16);
                else if (m == 0xFE) set_text(*b, 0x9286, std::string(reinterpret_cast<const char *>(p), n - 2));
                else if (m == 0xDB) {
                    static constexpr uint8_t ZIGZAG[64] = { 0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 };
                    for (const uint8_t *q = p, *end = p + n - 2; q < end;) {
                        int which = q[0] & 15, two = q[0] >> 4;
                        q++;
                        if (q + (two ? 128 : 64) > end) break;
                        uint16_t v[64];
                        for (int i = 0; i < 64; i++) v[ZIGZAG[i]] = two ? uint16_t(q[2 * i] << 8 | q[2 * i + 1]) : q[i];
                        q += two ? 128 : 64;
                        if (which < 2) set_property(*b, 0x5090 + uint32_t(which), 3, v, 128);
                    }
                }
                else if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC && n > 7) gray = p[5] == 1;
                at += 2 + n;
            }
        }
        b->flags |= 0x12000 | (gray ? 0x40 : 0x10);
        return b;
    }
};
struct Single : Picture {
    using Picture::Picture;
    std::unique_ptr<Bitmap> load(UINT) override {
        std::unique_ptr<Bitmap> b;
        if (kind == FilePNG) return read_png(bytes);
        if (kind == FileBMP) {
            if (bytes.size() < 26) return nullptr;
            uint32_t bits;
            memcpy(&bits, &bytes[10], 4);
            // Rows that the header puts elsewhere than right after the colours are read from there.
            if (bits >= bytes.size() || bits < 26) bits = 0;
            Bytes rows;
            size_t info = bytes.size() - 14;
            if (bits) { rows.assign(bytes.begin() + bits, bytes.end()); rows.resize(rows.size() + 16); }
            int w, h = 0;
            uint16_t depth = 0;
            uint32_t size, kind = 0;
            memcpy(&size, &bytes[14], 4); memcpy(&w, &bytes[18], 4);
            if (size == 12) { w = bytes[18] | bytes[19] << 8; h = int16_t(bytes[20] | bytes[21] << 8); depth = bytes[24]; }
            else if (bytes.size() >= 54) { memcpy(&h, &bytes[22], 4); memcpy(&depth, &bytes[28], 2); memcpy(&kind, &bytes[30], 4); }
            // Short of rows, the rest is black.
            if (bits && w > 0 && w < 65536 && std::abs(h) < 65536 && (kind == 0 || kind == 3)) rows.resize(std::max(rows.size(), size_t((int64_t(w) * depth + 31) / 32 * 4 * std::abs(h))));
            else if (bits) rows.resize(rows.size() + 65536);
            b.reset(bitmap_from_dib(&bytes[14], bits ? rows.data() : nullptr, info));
            if (b && b->format == FormatARGB) {
                // A fourth byte that is 0 everywhere isn't alpha.
                bool any = false;
                for (int y = 0; y < b->h && !any; y++) for (int x = 0; x < b->w; x++) any |= b->row(y)[4 * x + 3] != 0;
                if (!any) { b->format = Format32; b->flags &= ~2u; }
            }
            if (b) b->flags |= 0x12010;
            return b;
        }
        // An icon's largest picture, of those the one with the most colours.
        if (bytes.size() < 22) return nullptr;
        int count = bytes[4] | bytes[5] << 8;
        size_t best = 0;
        int64_t score = -1;
        for (int i = 0; i < count && 22 + size_t(i) * 16 <= bytes.size(); i++) {
            const uint8_t *e = &bytes[6 + size_t(i) * 16];
            int64_t s = int64_t(e[0] ? e[0] : 256) * 65536 + (e[6] | e[7] << 8);
            if (s > score) { score = s; best = 6 + size_t(i) * 16; }
        }
        if (!best) return nullptr;
        uint32_t size, at;
        memcpy(&size, &bytes[best + 8], 4); memcpy(&at, &bytes[best + 12], 4);
        if (at >= bytes.size()) return nullptr;
        size = uint32_t(std::min<size_t>(size, bytes.size() - at));
        Bytes one(bytes.begin() + at, bytes.begin() + at + size);
        if (kind_of(one) == FilePNG) b = read_png(one);
        else if (size > 40) {
            int32_t w, h;
            uint16_t depth;
            uint32_t used;
            memcpy(&w, &one[4], 4); memcpy(&h, &one[8], 4); memcpy(&depth, &one[14], 2); memcpy(&used, &one[32], 4);
            h /= 2;
            memcpy(&one[8], &h, 4);
            if (w <= 0 || h <= 0 || w > 1024 || h > 1024) return nullptr;
            std::unique_ptr<Bitmap> plainly(bitmap_from_dib(one.data(), nullptr, one.size()));
            if (!plainly) return nullptr;
            b = std::make_unique<Bitmap>(w, h, FormatARGB, false);
            size_t colors = depth <= 8 ? (used ? used : 1u << depth) : 0, mask = 40 + colors * 4 + size_t(stride_of(w, depth << 8)) * size_t(h), stride = size_t(stride_of(w, Format1));
            bool alpha = false;
            if (depth == 32) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) alpha |= plainly->row(y)[4 * x + 3] != 0;
            if (alpha) memcpy(b->bits, plainly->bits, size_t(b->stride) * size_t(h));
            else {
                b->set(plainly->pixels());
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { size_t p = mask + size_t(h - 1 - y) * stride + size_t(x / 8); if (p < one.size() && one[p] & 0x80 >> (x & 7)) reinterpret_cast<ARGB *>(b->row(y))[x] = 0; }
            }
        }
        if (b) b->flags |= 0x12012;
        return b;
    }
};
}
std::shared_ptr<Picture> open_gif(Bytes b) { auto g = std::make_shared<Gif>(FileGIF, std::move(b)); return g->parse() ? g : nullptr; }
std::shared_ptr<Picture> open_with_mac(FileKind k, Bytes b) {
    auto n = std::make_shared<Native>(k, std::move(b));
    Held<CFDataRef> d(CFDataCreateWithBytesNoCopy(nullptr, n->bytes.data(), CFIndex(n->bytes.size()), kCFAllocatorNull));
    n->source = Held<CGImageSourceRef>(CGImageSourceCreateWithData(d, nullptr));
    if (!n->source) return nullptr;
    n->frames = UINT(CGImageSourceGetCount(n->source));
    if (k == FileJPEG) n->frames = std::min(n->frames, 1u);
    return n->frames ? n : nullptr;
}

Status open_bitmap(Bytes bytes, Bitmap *&out) {
    FileKind k = kind_of(bytes);
    std::shared_ptr<Picture> p;
    if (k == FileGIF) p = open_gif(std::move(bytes));
    else if (k == FileJPEG || k == FileTIFF) p = open_with_mac(k, std::move(bytes));
    else if (k == FilePNG || k == FileBMP || k == FileICO) p = std::make_shared<Single>(k, std::move(bytes));
    auto b = p ? p->load(0) : nullptr;
    if (!b) return UnknownImageFormat;
    b->raw = raw_format(k);
    b->picture = p;
    out = b.release();
    return Ok;
}
Status open_image(Bytes bytes, Image *&out) {
    FileKind k = kind_of(bytes);
    if (k == FileEMF || k == FileWMF) { out = metafile_from(std::move(bytes)); return out ? Ok : UnknownImageFormat; }
    Bitmap *b = nullptr;
    Status s = open_bitmap(std::move(bytes), b);
    out = b;
    return s;
}
void reload(Bitmap &b, UINT frame) {
    auto picture = b.picture;
    std::unique_lock g(picture->lock);
    auto n = picture->load(frame);
    g.unlock();
    if (!n) return;
    b.replace(*n);
    b.dpi_x = n->dpi_x; b.dpi_y = n->dpi_y;
    b.flags = n->flags;
    b.properties = std::move(n->properties);
    b.frame = frame;
}

// Files and streams.
static std::string mac_path(const WCHAR *path) {
    char at[4096] = "";
    size_t n = host->mac_path(reinterpret_cast<const uint16_t *>(path), at, sizeof at);
    return n && n < sizeof at ? at : "";
}
Status read_file(const WCHAR *path, Bytes &out) {
    std::string p = mac_path(path);
    int f = p.empty() ? -1 : open(p.c_str(), O_RDONLY | O_CLOEXEC);
    if (f < 0) return errno == EACCES ? AccessDenied : FileNotFound;
    struct stat s{};
    fstat(f, &s);
    if (S_ISDIR(s.st_mode)) { close(f); return FileNotFound; }
    out.resize(size_t(std::max<off_t>(0, s.st_size)));
    size_t n = 0;
    while (n < out.size()) { ssize_t k = read(f, out.data() + n, out.size() - n); if (k <= 0) break; n += size_t(k); }
    close(f);
    out.resize(n);
    return Ok;
}
Status write_file(const WCHAR *path, const Bytes &b) {
    std::string p = mac_path(path);
    int f = p.empty() ? -1 : open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    if (f < 0) return GenericError;
    size_t n = 0;
    while (n < b.size()) { ssize_t k = write(f, b.data() + n, b.size() - n); if (k <= 0) break; n += size_t(k); }
    close(f);
    return n == b.size() ? Ok : GenericError;
}
bool read_rest(IStream *s, Bytes &out) {
    out.clear();
    if (host->narrow) {
        // The program's stream writes where the program reaches.
        Reachable part(1 << 18);
        if (part.empty()) return false;
        for (;;) {
            ULONG n = 0;
            HRESULT r = s->Read(part.data(), ULONG(part.size()), { &n });
            if (r < 0) return false;
            if (!n) return true;
            out.insert(out.end(), part.data(), part.data() + std::min<size_t>(n, part.size()));
        }
    }
    for (size_t step = 65536;; step = std::min<size_t>(step * 2, 1 << 24)) {
        size_t at = out.size();
        out.resize(at + step);
        ULONG n = 0;
        HRESULT r = s->Read(out.data() + at, ULONG(step), { &n });
        out.resize(at + std::min<size_t>(n, step));
        if (r < 0) return false;
        if (!n) return true;
    }
}
// A program that has just written the picture into the stream leaves it at its end. The picture is read all the same.
bool read_stream(IStream *s, Bytes &out) {
    if (!read_rest(s, out)) return false;
    if (!out.empty()) return true;
    uint64_t place = 0;
    return s->Seek(0, 0, { &place }) < 0 || read_rest(s, out);
}
bool write_stream(IStream *s, const Bytes &b) {
    for (size_t at = 0; at < b.size();) {
        ULONG n = 0, want = ULONG(std::min<size_t>(b.size() - at, host->narrow ? 1 << 20 : 1 << 24));
        Shown part(b.data() + at, want);
        if (s->Write(part.at, want, { &n }) < 0 || !n) return false;
        at += n;
    }
    return true;
}
