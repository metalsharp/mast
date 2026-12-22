// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Pixel formats: a bitmap's rows from and to 32 bits, palettes, LockBits, and changing a bitmap's format with fewer
// colours. The formats of 48 and 64 bits are linear, and 1 is 8192 in them.
#include "gdiplus.hpp"
#include <unordered_map>

bool known_format(INT f) {
    switch (f) {
        case Format1: case Format4: case Format8: case FormatGray16: case Format555: case Format565: case Format1555: case Format24: case Format32: case FormatARGB: case FormatPARGB:
        case Format48: case Format64: case FormatP64: case FormatCMYK: return true;
        default: return false;
    }
}

namespace {
struct Linear {
    std::array<uint16_t, 256> to;
    std::array<uint8_t, 8193> from;
    Linear() {
        for (int i = 0; i < 256; i++) { double v = i / 255.0; to[size_t(i)] = uint16_t(std::lround(8192 * (v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4)))); }
        for (int i = 0; i <= 8192; i++) { double v = i / 8192.0; from[size_t(i)] = uint8_t(std::lround(255 * (v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055))); }
    }
};
const Linear &linear() { static const Linear l; return l; }
uint32_t from_wide(int v) { return linear().from[size_t(std::clamp(v, 0, 8192))]; }
uint32_t luminance(ARGB c) { return ((c >> 16 & 255) * 299 + (c >> 8 & 255) * 587 + (c & 255) * 114 + 500) / 1000; }
uint16_t half(const BYTE *p) { uint16_t v; memcpy(&v, p, 2); return v; }
void half(BYTE *p, uint32_t v) { auto u = uint16_t(v); memcpy(p, &u, 2); }
ARGB wide_color(const BYTE *p, INT format) {
    int b = int16_t(half(p)), g = int16_t(half(p + 2)), r = int16_t(half(p + 4)), a = format == Format48 ? 8192 : std::clamp(int(int16_t(half(p + 6))), 0, 8192);
    if (format == FormatP64) { if (!a) return 0; b = b * 8192 / a; g = g * 8192 / a; r = r * 8192 / a; }
    return uint32_t((a * 255 + 4096) / 8192) << 24 | from_wide(r) << 16 | from_wide(g) << 8 | from_wide(b);
}
}

void load_row(INT format, const BYTE *row, const std::vector<ARGB> &palette, int x, int n, ARGB *to) {
    auto color = [&](size_t i) { return i < palette.size() ? palette[i] : 0xFF000000; };
    switch (format) {
        case Format1: for (int i = 0; i < n; i++) to[i] = color(row[(x + i) >> 3] >> (7 - ((x + i) & 7)) & 1); break;
        case Format4: for (int i = 0; i < n; i++) to[i] = color(row[(x + i) >> 1] >> ((x + i) & 1 ? 0 : 4) & 15); break;
        case Format8: for (int i = 0; i < n; i++) to[i] = color(row[x + i]); break;
        case FormatGray16: for (int i = 0; i < n; i++) to[i] = 0xFF000000 | uint32_t(half(row + 2 * (x + i)) >> 8) * 0x10101; break;
        case Format555: case Format1555:
            for (int i = 0; i < n; i++) {
                uint32_t v = half(row + 2 * (x + i)), r = v >> 10 & 31, g = v >> 5 & 31, b = v & 31;
                to[i] = (format == Format555 || v & 0x8000 ? 0xFF000000 : 0) | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
            }
            break;
        case Format565:
            for (int i = 0; i < n; i++) { uint32_t v = half(row + 2 * (x + i)), r = v >> 11, g = v >> 5 & 63, b = v & 31; to[i] = 0xFF000000 | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); }
            break;
        case Format24: { const BYTE *p = row + 3 * x; for (int i = 0; i < n; i++, p += 3) to[i] = 0xFF000000 | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0]; break; }
        case Format32: { auto *p = reinterpret_cast<const ARGB *>(row) + x; for (int i = 0; i < n; i++) to[i] = p[i] | 0xFF000000; break; }
        case FormatARGB: memcpy(to, row + 4 * x, size_t(n) * 4); break;
        case FormatPARGB: { auto *p = reinterpret_cast<const ARGB *>(row) + x; for (int i = 0; i < n; i++) to[i] = plain(p[i]); break; }
        case Format48: for (int i = 0; i < n; i++) to[i] = wide_color(row + 6 * (x + i), format); break;
        case Format64: case FormatP64: for (int i = 0; i < n; i++) to[i] = wide_color(row + 8 * (x + i), format); break;
        case FormatCMYK:
            for (int i = 0; i < n; i++) { const BYTE *p = row + 4 * (x + i); uint32_t k = 255u - p[3]; to[i] = 0xFF000000 | over255((255u - p[0]) * k) << 16 | over255((255u - p[1]) * k) << 8 | over255((255u - p[2]) * k); }
            break;
        default: std::fill_n(to, n, 0); break;
    }
}
UINT nearest(const std::vector<ARGB> &palette, ARGB c) {
    UINT best = 0;
    int least = INT32_MAX;
    // What can't be seen goes to an entry that can't be either, if there is one.
    bool gone = (c >> 24) < 128;
    for (UINT i = 0; i < palette.size(); i++) {
        ARGB p = palette[i];
        int r = int(p >> 16 & 255) - int(c >> 16 & 255), g = int(p >> 8 & 255) - int(c >> 8 & 255), b = int(p & 255) - int(c & 255), a = (int(p >> 24) - int(c >> 24)) * 3;
        int d = gone && (p >> 24) < 128 ? 0 : r * r + g * g + b * b + a * a;
        if (d < least) { least = d; best = i; if (!d) break; }
    }
    return best;
}
void store_row(INT format, BYTE *row, const std::vector<ARGB> &palette, int x, int n, const ARGB *from) {
    auto index = [&, last = ARGB(0), was = UINT(0), any = false](ARGB c) mutable { if (!any || c != last) { was = nearest(palette, c); last = c; any = true; } return was; };
    switch (format) {
        case Format1: for (int i = 0; i < n; i++) { int k = x + i; BYTE bit = BYTE(0x80 >> (k & 7)); if (index(from[i])) row[k >> 3] |= bit; else row[k >> 3] &= BYTE(~bit); } break;
        case Format4: for (int i = 0; i < n; i++) { int k = x + i; UINT v = index(from[i]) & 15; BYTE &b = row[k >> 1]; b = k & 1 ? BYTE((b & 0xF0) | v) : BYTE((b & 0x0F) | v << 4); } break;
        case Format8: for (int i = 0; i < n; i++) row[x + i] = BYTE(index(from[i])); break;
        case FormatGray16: for (int i = 0; i < n; i++) half(row + 2 * (x + i), luminance(from[i]) * 257); break;
        case Format555: case Format1555:
            for (int i = 0; i < n; i++) { ARGB c = from[i]; half(row + 2 * (x + i), (format == Format1555 && c >> 31 ? 0x8000 : 0) | (c >> 9 & 0x7C00) | (c >> 6 & 0x3E0) | (c >> 3 & 31)); }
            break;
        case Format565: for (int i = 0; i < n; i++) { ARGB c = from[i]; half(row + 2 * (x + i), (c >> 8 & 0xF800) | (c >> 5 & 0x7E0) | (c >> 3 & 31)); } break;
        case Format24: { BYTE *p = row + 3 * x; for (int i = 0; i < n; i++, p += 3) { ARGB c = from[i]; p[0] = BYTE(c); p[1] = BYTE(c >> 8); p[2] = BYTE(c >> 16); } break; }
        case Format32: { auto *p = reinterpret_cast<ARGB *>(row) + x; for (int i = 0; i < n; i++) p[i] = from[i] | 0xFF000000; break; }
        case FormatARGB: memcpy(row + 4 * x, from, size_t(n) * 4); break;
        case FormatPARGB: { auto *p = reinterpret_cast<ARGB *>(row) + x; for (int i = 0; i < n; i++) p[i] = premultiplied(from[i]); break; }
        case Format48: case Format64: case FormatP64: {
            int each = format == Format48 ? 6 : 8;
            for (int i = 0; i < n; i++) {
                ARGB c = from[i];
                BYTE *p = row + each * (x + i);
                uint32_t a = ((c >> 24) * 8192 + 127) / 255;
                for (int k = 0; k < 3; k++) { uint32_t v = linear().to[c >> 8 * k & 255]; half(p + 2 * k, format == FormatP64 ? v * a / 8192 : v); }
                if (each == 8) half(p + 6, a);
            }
            break;
        }
        case FormatCMYK:
            for (int i = 0; i < n; i++) {
                ARGB c = from[i]; BYTE *p = row + 4 * (x + i);
                uint32_t r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, m = std::max({ r, g, b });
                p[3] = BYTE(255 - m);
                p[0] = m ? BYTE((m - r) * 255 / m) : 0; p[1] = m ? BYTE((m - g) * 255 / m) : 0; p[2] = m ? BYTE((m - b) * 255 / m) : 0;
            }
            break;
        default: break;
    }
}

constexpr ARGB SIXTEEN[16] = { 0xFF000000, 0xFF800000, 0xFF008000, 0xFF808000, 0xFF000080, 0xFF800080, 0xFF008080, 0xFF808080, 0xFFC0C0C0, 0xFFFF0000, 0xFF00FF00, 0xFFFFFF00, 0xFF0000FF, 0xFFFF00FF, 0xFF00FFFF, 0xFFFFFFFF };
static std::vector<ARGB> halftone() {
    std::vector<ARGB> p(SIXTEEN, SIXTEEN + 16);
    p.resize(40, 0);
    for (uint32_t r = 0; r < 6; r++) for (uint32_t g = 0; g < 6; g++) for (uint32_t b = 0; b < 6; b++) p.push_back(0xFF000000 | r * 51 << 16 | g * 51 << 8 | b * 51);
    return p;
}
std::vector<ARGB> default_palette(INT format, UINT *flags) {
    if (flags) *flags = format == Format1 ? 2 : format == Format8 ? 4 : 0;
    switch (format) {
        case Format1: return { 0xFF000000, 0xFFFFFFFF };
        case Format4: return { SIXTEEN, SIXTEEN + 16 };
        case Format8: return halftone();
        default: return {};
    }
}

Bitmap::Bitmap(int w, int h, INT format, bool clear) : Image(ImageBitmap), w(w), h(h), format(format), stride(stride_of(w, format)) {
    raw = mbi::guid_of("B96B3CAA-0728-11D3-9D7B-0000F81EF32E");
    size_t size = size_t(stride) * size_t(h);
    bits = static_cast<BYTE *>(clear ? calloc(size + 16, 1) : malloc(size + 16));
    if (!bits) throw std::bad_alloc();
    palette = default_palette(format, &palette_flags);
    if (format & FormatAlpha) flags = 2;
}
Bitmap::Bitmap(int w, int h, INT format, int stride, BYTE *bits) : Image(ImageBitmap), w(w), h(h), format(format), stride(stride), bits(bits), own(false) {
    raw = mbi::guid_of("B96B3CAA-0728-11D3-9D7B-0000F81EF32E");
    palette = default_palette(format, &palette_flags);
    if (format & FormatAlpha) flags = 2;
}
Bitmap::~Bitmap() { if (own) free(bits); }
void Bitmap::load(int y, int x, int n, ARGB *to) const { load_row(format, row(y), palette, x, n, to); }
void Bitmap::store(int y, int x, int n, const ARGB *from) { store_row(format, row(y), palette, x, n, from); }
bool Bitmap::alpha() const { return format & FormatAlpha || (format & FormatIndexed && std::any_of(palette.begin(), palette.end(), [](ARGB c) { return c >> 24 != 255; })); }
Pixels Bitmap::pixels(const Box &part) const {
    Pixels p;
    p.w = part.w(); p.h = part.h();
    p.at.resize(size_t(p.w) * size_t(p.h));
    for (int y = 0; y < p.h; y++) load(part.t + y, part.l, p.w, p.row(y));
    p.opaque = !alpha() || std::all_of(p.at.begin(), p.at.end(), [](ARGB c) { return c >> 24 == 255; });
    return p;
}
void Bitmap::set(const Pixels &p) { for (int y = 0; y < std::min(h, p.h); y++) store(y, 0, std::min(w, p.w), p.row(y)); }
void Bitmap::replace(Bitmap &o) {
    std::swap(w, o.w); std::swap(h, o.h); std::swap(format, o.format); std::swap(stride, o.stride); std::swap(bits, o.bits); std::swap(own, o.own);
    std::swap(palette, o.palette); std::swap(palette_flags, o.palette_flags);
}

// LockBits.
static bool wide_format(INT f) { return f == Format48 || f == Format64 || f == FormatP64; }
static void widen_row(INT from, const BYTE *p, INT to, BYTE *q, int n) {
    for (int i = 0; i < n; i++, p += from == Format48 ? 6 : 8, q += to == Format48 ? 6 : 8) {
        uint32_t a = from == Format48 ? 8192 : half(p + 6);
        for (int k = 0; k < 3; k++) {
            uint32_t v = half(p + 2 * k);
            if (from == FormatP64 && to != FormatP64) v = a ? std::min(65535u, v * 8192 / a) : 0;
            if (to == FormatP64 && from != FormatP64) v = v * a / 8192;
            half(q + 2 * k, v);
        }
        if (to != Format48) half(q + 6, a);
    }
}
static void copy_row(const Bitmap &b, INT from, const BYTE *p, int px, INT to, BYTE *q, int qx, int n) {
    int bits = bits_of(from);
    if (from == to && !(px * bits & 7) && !(qx * bits & 7) && !(n * bits & 7)) { memcpy(q + qx * bits / 8, p + px * bits / 8, size_t(n * bits / 8)); return; }
    if (wide_format(from) && wide_format(to)) { widen_row(from, p + px * bits / 8, to, q + qx * bits_of(to) / 8, n); return; }
    std::vector<ARGB> t(static_cast<size_t>(n));
    load_row(from, p, b.palette, px, n, t.data());
    // A palette's own pixels stay when its colours are alike, and other formats' go to the bitmap's.
    if (from == to && from & FormatIndexed) {
        for (int i = 0; i < n; i++) {
            int k = px + i, j = qx + i;
            if (from == Format1) { int v = p[k >> 3] >> (7 - (k & 7)) & 1; BYTE bit = BYTE(0x80 >> (j & 7)); q[j >> 3] = v ? q[j >> 3] | bit : q[j >> 3] & BYTE(~bit); }
            else if (from == Format4) { int v = p[k >> 1] >> (k & 1 ? 0 : 4) & 15; q[j >> 1] = BYTE(j & 1 ? (q[j >> 1] & 0xF0) | v : (q[j >> 1] & 0x0F) | v << 4); }
        }
        return;
    }
    store_row(to, q, b.palette.empty() && to & FormatIndexed ? default_palette(to) : b.palette, qx, n, t.data());
}
GDIP(GdipBitmapLockBits, Bitmap *b, const RectI *rect, UINT mode, INT format, mbi::io<BitmapData> d) {
    NEED(bitmap_of(b) && d);
    std::lock_guard g(b->lock);
    if (b->busy) return WrongState;
    RectI r = rect ? *rect : RectI{ 0, 0, b->w, b->h };
    if (!format) format = b->format;
    NEED(known_format(format) && r.X >= 0 && r.Y >= 0 && r.Width > 0 && r.Height > 0 && r.Width <= b->w - r.X && r.Height <= b->h - r.Y && mode & 7 && mode < 8);
    BYTE *made = nullptr;
    bool buffer = mode & 4, direct = !buffer && format == b->format && !(r.X * bits_of(format) & 7);
    if (buffer) NEED(d->Scan0);
    d->Width = UINT(r.Width); d->Height = UINT(r.Height); d->PixelFormat = format;
    if (direct) { d->Stride = b->stride; d->Scan0 = b->row(r.Y) + r.X * bits_of(format) / 8;
        if (host->narrow) {
            // The bitmap's pixels once more, where the program reaches them. With a stride below 0 they are the program's own.
            d->Scan0 = static_cast<BYTE *>(host->low(d->Scan0, b->stride > 0 ? size_t(b->stride) * size_t(r.Height - 1) + size_t((r.Width * bits_of(format) + 7) / 8) : 1));
            if (!d->Scan0) return OutOfMemory;
        }
    }
    else {
        if (!buffer) {
            d->Stride = stride_of(r.Width, format);
            size_t size = size_t(d->Stride) * size_t(r.Height) + 16;
            void *low = nullptr;
            if (host->narrow) host->allocate(size, &low); else low = calloc(size, 1);
            d->Scan0 = made = static_cast<BYTE *>(low);
            if (!d->Scan0) return OutOfMemory;
        }
        if (mode & 1) for (int y = 0; y < r.Height; y++) copy_row(*b, b->format, b->row(r.Y + y), r.X, format, d->Scan0 + int64_t(d->Stride) * y, 0, r.Width);
    }
    b->busy = true;
    b->locked = { r, mode, format, direct, buffer, made };
    return Ok;
}
GDIP(GdipBitmapUnlockBits, Bitmap *b, mbi::io<BitmapData> d) {
    NEED(bitmap_of(b) && d);
    std::lock_guard g(b->lock);
    if (!b->busy || !b->locked.mode) return WrongState;
    auto l = b->locked;
    if (!l.direct) {
        if (l.mode & 2) for (int y = 0; y < l.r.Height; y++) copy_row(*b, l.format, d->Scan0 + int64_t(d->Stride) * y, 0, b->format, b->row(l.r.Y + y), l.r.X, l.r.Width);
        if (!l.buffer) { if (host->narrow) host->release(l.made); else free(l.made); d->Scan0 = nullptr; }
    }
    b->busy = false;
    b->locked = {};
    return Ok;
}

// Palettes for fewer colours.
static std::vector<ARGB> cube(uint32_t r, uint32_t g, uint32_t b) {
    std::vector<ARGB> p;
    auto level = [](uint32_t i, uint32_t n) { return (i * 255 + (n - 1) / 2) / (n - 1); };
    for (uint32_t i = 0; i < r; i++) for (uint32_t j = 0; j < g; j++) for (uint32_t k = 0; k < b; k++) p.push_back(0xFF000000 | level(i, r) << 16 | level(j, g) << 8 | level(k, b));
    return p;
}
// The colours that serve a picture best: its colours' box is halved, and the largest part again, until there are enough.
static std::vector<ARGB> optimal(const Bitmap &b, size_t count, bool transparent) {
    std::unordered_map<ARGB, uint32_t> seen;
    Pixels p = b.pixels();
    size_t step = std::max<size_t>(1, p.at.size() / 262144);
    for (size_t i = 0; i < p.at.size(); i += step) if (p.at[i] >> 24 >= 128) seen[p.at[i] | 0xFF000000]++;
    std::vector<std::pair<ARGB, uint32_t>> all(seen.begin(), seen.end());
    if (transparent && count) count--;
    std::vector<ARGB> out;
    if (all.size() <= count) for (auto &c : all) out.push_back(c.first);
    else if (count) {
        struct Part { size_t from, to; int channel; double weight; };
        auto measure = [&](size_t from, size_t to) {
            uint32_t lo[3] = { 255, 255, 255 }, hi[3] = { 0, 0, 0 };
            double n = 0;
            for (size_t i = from; i < to; i++) { n += all[i].second; for (int k = 0; k < 3; k++) { uint32_t v = all[i].first >> 8 * k & 255; lo[k] = std::min(lo[k], v); hi[k] = std::max(hi[k], v); } }
            int c = 0;
            for (int k = 1; k < 3; k++) if (hi[k] - lo[k] > hi[c] - lo[c]) c = k;
            double range = hi[c] - lo[c];
            return Part{ from, to, c, to - from > 1 ? range * range * std::sqrt(n) : 0 };
        };
        std::vector<Part> parts{ measure(0, all.size()) };
        while (parts.size() < count) {
            auto big = std::max_element(parts.begin(), parts.end(), [](const Part &a, const Part &b) { return a.weight < b.weight; });
            if (big->weight <= 0) break;
            Part q = *big;
            auto at = [&](size_t i) { return all.begin() + long(i); };
            std::sort(at(q.from), at(q.to), [&](auto &a, auto &b) { return (a.first >> 8 * q.channel & 255) < (b.first >> 8 * q.channel & 255); });
            uint64_t sum = 0, half = 0;
            for (size_t i = q.from; i < q.to; i++) sum += all[i].second;
            size_t cut = q.from;
            while (cut < q.to - 1 && half * 2 < sum) half += all[cut++].second;
            cut = std::clamp(cut, q.from + 1, q.to - 1);
            *big = measure(q.from, cut);
            parts.push_back(measure(cut, q.to));
        }
        for (auto &q : parts) {
            uint64_t s[3] = {}, n = 0;
            for (size_t i = q.from; i < q.to; i++) { n += all[i].second; for (int k = 0; k < 3; k++) s[k] += uint64_t(all[i].first >> 8 * k & 255) * all[i].second; }
            out.push_back(0xFF000000 | uint32_t((s[2] + n / 2) / n) << 16 | uint32_t((s[1] + n / 2) / n) << 8 | uint32_t((s[0] + n / 2) / n));
        }
    }
    std::sort(out.begin(), out.end());
    if (transparent) out.push_back(0);
    return out;
}
// PaletteType: optimal 1, black and white 2, then the halftones' cubes of 8, 27, 64, 125, 216, 252 and 256 colours.
static std::vector<ARGB> fixed_palette(INT type, bool transparent) {
    std::vector<ARGB> p;
    switch (type) {
        case 2: p = { 0xFF000000, 0xFFFFFFFF }; break;
        case 3: p = cube(2, 2, 2); p.insert(p.end(), SIXTEEN + 1, SIXTEEN + 9); break;
        case 4: p = cube(3, 3, 3); break;
        case 5: p = cube(4, 4, 4); break;
        case 6: p = cube(5, 5, 5); break;
        case 7: p = cube(6, 6, 6); break;
        case 8: p = cube(6, 7, 6); break;
        case 9: p = cube(8, 8, 4); break;
        default: return p;
    }
    if (transparent && type != 2) { if (p.size() < 256) p.push_back(0); else p.back() = 0; }
    return p;
}
GDIP(GdipInitializePalette, ColorPalette *p, INT type, INT count, BOOL transparent, Bitmap *b) {
    NEED(p && type >= 0 && type <= 9);
    if (type == 0) return Ok;
    if (type == 1) NEED(bitmap_of(b) && count > 0 && count <= 256);
    auto v = type == 1 ? optimal(*b, size_t(count), transparent) : fixed_palette(type, transparent);
    std::copy(v.begin(), v.end(), p->Entries);
    p->Count = UINT(v.size());
    p->Flags = (transparent && type != 2 ? 1 : 0) | (type == 2 ? 2 : type > 2 ? 4 : 0);
    return Ok;
}
void spread(Pixels &p, const std::vector<ARGB> &palette, INT dither, REAL threshold) {
    if (threshold > 0) for (auto &c : p.at) c = (c >> 24) * 100 < threshold * 255 ? 0 : c | 0xFF000000;
    if (palette.empty() || dither <= 1) return;
    if (dither == 9) {
        // What a pixel's colour is off goes to its neighbours, by Floyd and Steinberg's shares.
        std::vector<std::array<int, 3>> now(size_t(p.w) + 2), next(size_t(p.w) + 2);
        std::unordered_map<ARGB, ARGB> known;
        for (int y = 0; y < p.h; y++) {
            std::swap(now, next);
            std::fill(next.begin(), next.end(), std::array<int, 3>{});
            for (int x = 0; x < p.w; x++) {
                ARGB &c = p.row(y)[x];
                if (c >> 24 < 128) continue;
                int v[3];
                ARGB want = c & 0xFF000000;
                for (int k = 0; k < 3; k++) { v[k] = std::clamp(int(c >> 8 * k & 255) + now[size_t(x) + 1][size_t(k)] / 16, 0, 255); want |= uint32_t(v[k]) << 8 * k; }
                auto [i, fresh] = known.try_emplace(want, 0);
                if (fresh) i->second = palette[nearest(palette, want)];
                c = i->second;
                for (int k = 0; k < 3; k++) {
                    int off = v[k] - int(c >> 8 * k & 255);
                    now[size_t(x) + 2][size_t(k)] += off * 7; next[size_t(x)][size_t(k)] += off * 3; next[size_t(x) + 1][size_t(k)] += off * 5; next[size_t(x) + 2][size_t(k)] += off;
                }
            }
        }
        return;
    }
    // An ordered pattern: 4, 8 or 16 on a side, the spirals as the ordered ones of their size.
    int side = dither == 3 || dither == 6 || dither == 8 ? 8 : dither == 4 ? 16 : 4;
    double step = 255.0 / std::max(1.0, std::cbrt(double(palette.size())) - 1);
    auto rank = [&](int x, int y) { int v = 0; for (int bit = side >> 1, k = 0; bit; bit >>= 1, k += 2) v |= (((x ^ y) & bit ? 1 : 0) << 1 | (y & bit ? 1 : 0)) << k; return v; };
    int bits = 0;
    while (1 << bits < side) bits++;
    std::vector<double> off(size_t(side) * size_t(side));
    for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) off[size_t(y * side + x)] = ((rank(x, y) + 0.5) / (side * side) - 0.5) * step;
    for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) {
        ARGB &c = p.row(y)[x];
        if (c >> 24 < 128) continue;
        double o = off[size_t((y % side) * side + x % side)];
        c = 0xFF000000 | uint32_t(byte((c >> 16 & 255) + o)) << 16 | uint32_t(byte((c >> 8 & 255) + o)) << 8 | byte((c & 255) + o);
    }
}
GDIP(GdipBitmapConvertFormat, Bitmap *b, INT format, INT dither, INT type, ColorPalette *palette, REAL threshold) {
    NEED(bitmap_of(b) && known_format(format) && dither >= 0 && dither <= 10 && type >= 0 && type <= 9);
    if (b->busy) return ObjectBusy;
    if (dither == 10) dither = 9;       // which some compilers' headers have for error diffusion
    Pixels p = b->pixels();
    Bitmap to(b->w, b->h, format);
    std::vector<ARGB> colors;
    if (palette && palette->Count) colors.assign(palette->Entries, palette->Entries + std::min(palette->Count, 256u));
    else if (type > 1) colors = fixed_palette(type, false);
    else if (format & FormatIndexed) colors = type == 1 ? optimal(*b, size_t(1) << bits_of(format), false) : default_palette(format);
    if (format & FormatIndexed) {
        if (colors.size() > size_t(1) << bits_of(format)) colors.resize(size_t(1) << bits_of(format));
        to.palette = colors;
        to.palette_flags = palette ? palette->Flags : 0;
        spread(p, colors, dither, threshold);
    } else spread(p, dither > 1 && bits_of(format) == 16 ? cube(32, 2, 2) : std::vector<ARGB>{}, dither == 9 ? 2 : dither, format & FormatAlpha && bits_of(format) == 16 ? threshold : 0);
    to.set(p);
    b->replace(to);
    b->flags = b->alpha() ? b->flags | 2 : b->flags & ~2u;
    return Ok;
}
