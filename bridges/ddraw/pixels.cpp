// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// See pixels.hpp.
#include <bit>
#include "pixels.hpp"

DDPIXELFORMAT rgb_format(DWORD bits) {
    if (bits == 8) return { 32, DDPF_RGB | DDPF_INDEXED8, 0, 8, 0, 0, 0, 0 };
    if (bits == 16) return { 32, DDPF_RGB, 0, 16, 0xF800, 0x07E0, 0x001F, 0 };
    return { 32, DDPF_RGB, 0, bits, 0xFF0000, 0x00FF00, 0x0000FF, 0 };
}
bool is_blocks(const DDPIXELFORMAT &f) {
    return f.flags & DDPF_FOURCC && (f.fourcc == fourcc("DXT1") || f.fourcc == fourcc("DXT2") || f.fourcc == fourcc("DXT3") || f.fourcc == fourcc("DXT4") || f.fourcc == fourcc("DXT5"));
}
bool is_yuv(const DDPIXELFORMAT &f) { return f.flags & DDPF_FOURCC && (f.fourcc == fourcc("YUY2") || f.fourcc == fourcc("UYVY")); }
bool is_indexed(const DDPIXELFORMAT &f) { return f.flags & DDPF_INDEXED8; }
DWORD pixel_bits(const DDPIXELFORMAT &f) {
    if (is_blocks(f)) return f.fourcc == fourcc("DXT1") ? 4 : 8;
    if (is_yuv(f)) return 16;
    if (f.flags & DDPF_FOURCC) return 0;
    if (f.flags & DDPF_INDEXED8) return 8;
    if (f.flags & DDPF_INDEXED4) return 4;
    if (f.flags & DDPF_INDEXED2) return 2;
    if (f.flags & DDPF_INDEXED1) return 1;
    return f.bits == 8 || f.bits == 16 || f.bits == 24 || f.bits == 32 ? f.bits : 0;
}
bool same_format(const DDPIXELFORMAT &a, const DDPIXELFORMAT &b) {
    if ((a.flags | b.flags) & DDPF_FOURCC) return a.flags & b.flags & DDPF_FOURCC && a.fourcc == b.fourcc;
    if (pixel_bits(a) != pixel_bits(b) || (a.flags ^ b.flags) & (DDPF_ZBUFFER | DDPF_INDEXED1 | DDPF_INDEXED2 | DDPF_INDEXED4 | DDPF_INDEXED8)) return false;
    if (is_indexed(a) || a.flags & DDPF_ZBUFFER) return true;
    // One without alpha takes the other's as it is, and the other way.
    return a.r == b.r && a.g == b.g && a.b == b.b;
}
size_t row_bytes(const DDPIXELFORMAT &f, DWORD width) {
    if (is_blocks(f)) return size_t(std::max<DWORD>(1, (width + 3) / 4)) * (f.fourcc == fourcc("DXT1") ? 8 : 16);
    return ((size_t(width) * pixel_bits(f) + 7) / 8 + 7) & ~size_t(7);
}
size_t picture_bytes(const DDPIXELFORMAT &f, size_t pitch, DWORD height) { return pitch * (is_blocks(f) ? std::max<DWORD>(1, (height + 3) / 4) : height); }

namespace {

DWORD load(const uint8_t *at, size_t bytes) {
    switch (bytes) {
    case 1: return *at;
    case 2: { uint16_t v; memcpy(&v, at, 2); return v; }
    case 3: return DWORD(at[0] | at[1] << 8 | at[2] << 16);
    default: { DWORD v; memcpy(&v, at, 4); return v; }
    }
}
void store(uint8_t *at, size_t bytes, DWORD v) {
    switch (bytes) {
    case 1: *at = uint8_t(v); break;
    case 2: { auto w = uint16_t(v); memcpy(at, &w, 2); break; }
    case 3: at[0] = uint8_t(v); at[1] = uint8_t(v >> 8); at[2] = uint8_t(v >> 16); break;
    default: memcpy(at, &v, 4);
    }
}
template <size_t bytes> void load_row(const uint8_t *row, const LONG *columns, size_t n, DWORD *to) { for (size_t i = 0; i < n; i++) to[i] = load(row + size_t(columns[i]) * bytes, bytes); }
template <size_t bytes> void store_row(uint8_t *row, size_t n, const DWORD *from) { for (size_t i = 0; i < n; i++) store(row + i * bytes, bytes, from[i]); }

DWORD limit(int v) { return DWORD(std::clamp(v, 0, 255)); }
// A row of YUY2 or UYVY as 8888, by BT.601.
void load_yuv(const uint8_t *row, bool y_first, LONG width, const LONG *columns, size_t n, DWORD *to) {
    for (size_t i = 0; i < n; i++) {
        LONG x = columns[i], even = x & ~1;
        const uint8_t *p = row + size_t(even) * 2;
        int y = p[size_t((x & 1) * 2 + (y_first ? 0 : 1))], u = p[y_first ? 1 : 0], v = p[y_first ? 3 : 2];
        int c = 298 * (y - 16) + 128, d = u - 128, e = v - 128;
        to[i] = 0xFF000000 | limit((c + 409 * e) >> 8) << 16 | limit((c - 100 * d - 208 * e) >> 8) << 8 | limit((c + 516 * d) >> 8);
    }
}

// What each value of a channel is in the other format.
struct Channel {
    DWORD mask = 0;
    int shift = 0;
    DWORD to[256]{};
    void set(DWORD from, DWORD dest, const uint8_t *ramp, bool alpha) {
        mask = from;
        shift = from ? std::countr_zero(from) : 0;
        DWORD most = from >> shift, target = dest ? dest >> std::countr_zero(dest) : 0;
        for (DWORD i = 0; i < 256; i++) {
            DWORD v = !from ? (alpha ? 255 : 0) : i > most ? 255 : (i * 255 + most / 2) / most;
            if (ramp) v = ramp[v];
            // Fewer bits: the upper ones. That gives back what a value of as many bits was before.
            to[i] = !dest ? 0 : (target >= 255 ? v * (target / 255) : v * (target + 1) >> 8) << std::countr_zero(dest);
        }
    }
};
struct Converter {
    bool lut = false;
    Channel r, g, b, a;
    void set(const DDPIXELFORMAT &from, const PALETTEENTRY *palette, const DDPIXELFORMAT &to, const Ramp *ramp) {
        DWORD alpha = to.flags & DDPF_ALPHAPIXELS ? to.a : 0;
        if (is_indexed(from)) {
            static constexpr DDPIXELFORMAT full = { 32, DDPF_RGB, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0 };
            Converter c;
            c.set(full, nullptr, to, ramp);
            lut = true;
            for (DWORD i = 0; i < 256; i++) r.to[i] = c.one(palette ? DWORD(palette[i].red << 16 | palette[i].green << 8 | palette[i].blue) : i * 0x010101);
            return;
        }
        r.set(from.r, to.r, ramp ? ramp->red : nullptr, false);
        g.set(from.g, to.g, ramp ? ramp->green : nullptr, false);
        b.set(from.b, to.b, ramp ? ramp->blue : nullptr, false);
        a.set(from.flags & DDPF_ALPHAPIXELS ? from.a : 0, alpha, nullptr, true);
    }
    DWORD one(DWORD v) const {
        if (lut) return r.to[v & 0xFF];
        return r.to[(v & r.mask) >> r.shift & 0xFF] | g.to[(v & g.mask) >> g.shift & 0xFF] | b.to[(v & b.mask) >> b.shift & 0xFF] | a.to[(v & a.mask) >> a.shift & 0xFF];
    }
    void row(DWORD *v, size_t n) const { for (size_t i = 0; i < n; i++) v[i] = one(v[i]); }
};
bool colors(const DDPIXELFORMAT &f) { return is_indexed(f) || (f.flags & DDPF_RGB && f.r && f.g && f.b && pixel_bits(f) >= 8); }
DWORD key_mask(const DDPIXELFORMAT &f) { return is_indexed(f) ? 0xFF : f.flags & DDPF_RGB ? f.r | f.g | f.b : 0xFFFFFFFF; }
// The operation on every bit, which has the number's bit for the source and what is there.
DWORD operate(int rop, DWORD s, DWORD d) {
    DWORD out = 0;
    if (rop & 8) out |= s & d;
    if (rop & 4) out |= s & ~d;
    if (rop & 2) out |= ~s & d;
    if (rop & 1) out |= ~s & ~d;
    return out;
}

} // namespace

bool copy_pixels(const Picture &dest, const RECT &to, const RECT &clip_, const Picture &source, const RECT &from, const How &how) {
    const auto &sf = *source.format, &df = *dest.format;
    RECT clip = meet(meet(clip_, to), { 0, 0, dest.width, dest.height });
    LONG tw = to.right - to.left, th = to.bottom - to.top, fw = from.right - from.left, fh = from.bottom - from.top;
    if (empty(clip) || fw <= 0 || fh <= 0) return true;
    bool same = same_format(sf, df) && !how.ramp && !(is_indexed(sf) && how.ramp), plain = tw == fw && th == fh && !how.mirror_x && !how.mirror_y;
    if (is_blocks(sf) || is_blocks(df) || pixel_bits(df) < 8 || pixel_bits(sf) < 8 || (is_yuv(df) && same)) {
        // Whole blocks, and whole pictures or parts that begin at a block.
        LONG unit = is_blocks(sf) ? 4 : is_yuv(sf) ? 2 : LONG(8 / pixel_bits(sf));
        if (!same || !plain || (from.left | to.left) % unit || (is_blocks(sf) && (from.top | to.top) % 4)) return false;
        size_t bytes = is_blocks(sf) ? size_t((clip.right - clip.left + 3) / 4) * (sf.fourcc == fourcc("DXT1") ? 8 : 16) : (size_t(clip.right - clip.left) * pixel_bits(sf) + 7) / 8;
        auto left = [&](LONG x) { return is_blocks(sf) ? size_t(x / 4) * (sf.fourcc == fourcc("DXT1") ? 8 : 16) : size_t(x) * pixel_bits(sf) / 8; };
        LONG high = is_blocks(sf) ? 4 : 1;
        for (LONG y = clip.top; y < clip.bottom; y += high)
            memmove(dest.at + size_t(y / high) * dest.pitch + left(clip.left), source.at + size_t((y - to.top + from.top) / high) * source.pitch + left(clip.left - to.left + from.left), bytes);
        return true;
    }
    size_t sb = pixel_bits(sf) / 8, db = pixel_bits(df) / 8, n = size_t(clip.right - clip.left);
    int rop = how.rop & 15;
    bool copies = rop == 12 && !how.source_key && !how.dest_key;
    // From a picture to itself, rows that are still needed must be read before they are written.
    bool itself = source.at < dest.at + dest.pitch * size_t(dest.height) && dest.at < source.at + source.pitch * size_t(source.height);
    if (same && plain && copies) {
        bool up = itself && dest.at + size_t(to.top) * dest.pitch > source.at + size_t(from.top) * source.pitch;
        for (LONG i = 0; i < clip.bottom - clip.top; i++) {
            LONG y = up ? clip.bottom - 1 - i : clip.top + i;
            memmove(dest.at + size_t(y) * dest.pitch + size_t(clip.left) * db, source.at + size_t(y - to.top + from.top) * source.pitch + size_t(clip.left - to.left + from.left) * sb, n * db);
        }
        return true;
    }
    if (!same && !(colors(df) && (colors(sf) || is_yuv(sf)))) return false;
    if (!same && is_indexed(df)) return false;
    static thread_local std::vector<uint8_t> before;
    const uint8_t *pixels = source.at;
    if (itself) {
        before.assign(source.at + size_t(from.top) * source.pitch, source.at + size_t(from.bottom) * source.pitch);
        pixels = before.data() - size_t(from.top) * source.pitch;
    }
    static thread_local std::vector<LONG> columns;
    static thread_local std::vector<DWORD> line;
    static thread_local std::vector<uint8_t> keep;
    columns.resize(n);
    line.resize(n);
    auto place = [](LONG i, LONG of, LONG into, bool mirror) { LONG k = LONG((int64_t(2 * i + 1) * of) / (2 * int64_t(into))); return mirror ? of - 1 - k : k; };
    for (size_t i = 0; i < n; i++) columns[i] = from.left + place(clip.left - to.left + LONG(i), fw, tw, how.mirror_x);
    Converter convert;
    static constexpr DDPIXELFORMAT full = { 32, DDPF_RGB, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0 };
    if (!same) convert.set(is_yuv(sf) ? full : sf, source.palette, df, how.ramp);
    DWORD sm = is_yuv(sf) ? 0xFFFFFF : key_mask(sf), dm = key_mask(df);
    LONG last = -1;
    for (LONG y = clip.top; y < clip.bottom; y++) {
        LONG sy = from.top + place(y - to.top, fh, th, how.mirror_y);
        uint8_t *out = dest.at + size_t(y) * dest.pitch + size_t(clip.left) * db;
        if (sy == last && copies) { memcpy(out, out - dest.pitch, n * db); continue; }  // the row above is the same one
        const uint8_t *in = pixels + size_t(sy) * source.pitch;
        if (sy != last) {
            if (is_yuv(sf)) load_yuv(in, sf.fourcc == fourcc("YUY2"), source.width, columns.data(), n, line.data());
            else switch (sb) {
            case 1: load_row<1>(in, columns.data(), n, line.data()); break;
            case 2: load_row<2>(in, columns.data(), n, line.data()); break;
            case 3: load_row<3>(in, columns.data(), n, line.data()); break;
            default: load_row<4>(in, columns.data(), n, line.data());
            }
            if (how.source_key) {
                keep.resize(n);
                DWORD low = how.source.low & sm, high = how.source.high & sm;
                for (size_t i = 0; i < n; i++) { DWORD v = line[i] & sm; keep[i] = !(v >= low && v <= high); }
            }
            if (!same) convert.row(line.data(), n);
            last = sy;
        }
        if (copies) switch (db) {
        case 1: store_row<1>(out, n, line.data()); break;
        case 2: store_row<2>(out, n, line.data()); break;
        case 3: store_row<3>(out, n, line.data()); break;
        default: store_row<4>(out, n, line.data());
        }
        else for (size_t i = 0; i < n; i++, out += db) {
            if (how.source_key && !keep[i]) continue;
            if (rop == 12 && !how.dest_key) { store(out, db, line[i]); continue; }
            DWORD d = load(out, db);
            if (how.dest_key && !((d & dm) >= (how.dest.low & dm) && (d & dm) <= (how.dest.high & dm))) continue;
            store(out, db, operate(rop, line[i], d));
        }
    }
    return true;
}

void fill_pixels(const Picture &dest, const RECT &box_, DWORD value) {
    RECT box = meet(box_, { 0, 0, dest.width, dest.height });
    if (empty(box) || is_blocks(*dest.format) || pixel_bits(*dest.format) < 8) return;
    size_t bytes = pixel_bits(*dest.format) / 8, n = size_t(box.right - box.left);
    uint8_t *first = dest.at + size_t(box.top) * dest.pitch + size_t(box.left) * bytes;
    for (size_t i = 0; i < n; i++) store(first + i * bytes, bytes, value);
    for (LONG y = box.top + 1; y < box.bottom; y++) memcpy(first + size_t(y - box.top) * dest.pitch, first, n * bytes);
}
