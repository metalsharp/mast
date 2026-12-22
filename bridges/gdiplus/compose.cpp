// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Puts colours on a target: over what is there or in its place, wholly or by a mask, in each pixel format. With the
// compositing qualities that are gamma-corrected the mixing is done with linear light.
#include "gdiplus.hpp"

namespace {
struct Gamma {
    std::array<uint16_t, 256> to;
    std::array<uint8_t, 4096> from;
    Gamma() {
        for (size_t i = 0; i < 256; i++) { double v = double(i) / 255; to[i] = uint16_t(std::lround(4095 * (v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4)))); }
        for (size_t i = 0; i < 4096; i++) { double v = double(i) / 4095; from[i] = uint8_t(std::lround(255 * (v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055))); }
    }
};
const Gamma &light() { static const Gamma g; return g; }

// A colour over another, neither premultiplied, with `a` for its alpha.
inline ARGB over(ARGB d, ARGB s, uint32_t a) {
    if (a == 255) return s | 0xFF000000;
    if (!a) return d;
    uint32_t da = d >> 24;
    if (da == 255) {
        auto mix = [&](int k) { return over255((s >> k & 255) * a + (d >> k & 255) * (255 - a)) << k; };
        return 0xFF000000 | mix(16) | mix(8) | mix(0);
    }
    uint32_t rest = da * (255 - a), whole = a * 255 + rest;      // of 255 * 255
    auto mix = [&](int k) { return std::min(255u, ((s >> k & 255) * a * 255 + (d >> k & 255) * rest + whole / 2) / whole) << k; };
    return over255(whole) << 24 | mix(16) | mix(8) | mix(0);
}
inline ARGB over_linear(ARGB d, ARGB s, uint32_t a) {
    if (a == 255) return s | 0xFF000000;
    if (!a) return d;
    auto &g = light();
    uint32_t da = d >> 24, rest = da * (255 - a), whole = a * 255 + rest;
    auto mix = [&](int k) { return uint32_t(g.from[std::min(4095u, uint32_t((uint64_t(g.to[s >> k & 255]) * a * 255 + uint64_t(g.to[d >> k & 255]) * rest + whole / 2) / whole))]) << k; };
    return over255(whole) << 24 | mix(16) | mix(8) | mix(0);
}
// Part of a pixel takes the new colour, and the rest keeps the old.
inline ARGB partly(ARGB d, ARGB s, uint32_t c) {
    if (c == 255) return s;
    if (!c) return d;
    ARGB p = premultiplied(d), q = premultiplied(s), out = 0;
    for (int k = 0; k < 32; k += 8) out |= over255((q >> k & 255) * c + (p >> k & 255) * (255 - c)) << k;
    return plain(out);
}

struct How { bool copy, linear; };
void put_row(const Target &t, int y, int x, int n, const ARGB *s, const uint8_t *c, How how) {
    int at = x - t.box.l;
    BYTE *row = t.row(y);
    if (t.format == FormatPARGB && !how.linear) {
        auto *d = reinterpret_cast<ARGB *>(row) + at;
        for (int i = 0; i < n; i++) {
            uint32_t k = c ? c[i] : 255;
            if (!k) continue;
            ARGB p = premultiplied(s[i]);
            if (how.copy) {
                if (k == 255) { d[i] = p; continue; }
                ARGB out = 0;
                for (int b = 0; b < 32; b += 8) out |= over255((p >> b & 255) * k + (d[i] >> b & 255) * (255 - k)) << b;
                d[i] = out;
                continue;
            }
            uint32_t a = over255((p >> 24) * k);
            if (a == 255) { d[i] = p; continue; }
            if (!a) continue;
            ARGB out = 0;
            for (int b = 0; b < 32; b += 8) out |= std::min(255u, over255(over255((p >> b & 255) * k) * 255 + (d[i] >> b & 255) * (255 - a))) << b;
            d[i] = out;
        }
        return;
    }
    auto pixels = [&](ARGB *d, bool rgb) {
        for (int i = 0; i < n; i++) {
            uint32_t k = c ? c[i] : 255;
            if (!k) continue;
            ARGB old = rgb ? d[i] | 0xFF000000 : d[i];
            if (how.copy) d[i] = partly(old, s[i], k);
            else { uint32_t a = over255((s[i] >> 24) * k); d[i] = how.linear ? over_linear(old, s[i], a) : over(old, s[i], a); }
            // What has no alpha shows what is left of the colour on black.
            if (rgb) d[i] = premultiplied(d[i]) | 0xFF000000;
        }
    };
    if (t.format == FormatARGB) return pixels(reinterpret_cast<ARGB *>(row) + at, false);
    if (t.format == Format32) return pixels(reinterpret_cast<ARGB *>(row) + at, true);
    static const std::vector<ARGB> none;
    std::vector<ARGB> d(static_cast<size_t>(n));
    auto &palette = t.palette ? *t.palette : none;
    load_row(t.format, row, palette, at, n, d.data());
    pixels(d.data(), !(t.format & FormatAlpha));
    // Only what changes is written: other formats lose something by it.
    for (int i = 0; i < n;) {
        if (c && !c[i]) { i++; continue; }
        int j = i;
        while (j < n && !(c && !c[j])) j++;
        store_row(t.format, row, palette, at + i, j - i, d.data() + i);
        i = j;
    }
}
}

void fill_scans(Graphics &g, const Scans &shape, Paint &p, bool) {
    Scans s = combine(shape, g.clip(), CombineIntersect);
    if (s.empty()) return;
    How how{ g.s.mode == 1, g.s.quality == 2 || g.s.quality == 3 };
    bool whole = s.bands.size() == 1 && s.bands[0].x.size() == 2 && (how.copy || p.opaque);
    with_target(g, s.bounds(), !whole, [&](Target &t) {
        const Scans &on = t.clipped ? (s = combine(s, t.clip, CombineIntersect)) : s;
        std::vector<ARGB> row(static_cast<size_t>(std::max(0, t.box.w())));
        if (p.solid) std::fill(row.begin(), row.end(), *p.solid);
        // One colour that nothing shows through is only written.
        bool plainly = p.solid && (how.copy || *p.solid >> 24 == 255) && (t.format == FormatARGB || t.format == FormatPARGB || t.format == Format32);
        ARGB value = plainly && t.format != FormatARGB ? premultiplied(*p.solid) | (t.format == Format32 ? 0xFF000000 : 0) : p.solid.value_or(0);
        for (auto &b : on.bands) for (int y = std::max(b.t, t.box.t); y < std::min(b.b, t.box.b); y++)
            for (size_t i = 0; i + 1 < b.x.size(); i += 2) {
                int l = std::max(b.x[i], t.box.l), n = std::min(b.x[i + 1], t.box.r) - l;
                if (n <= 0) continue;
                if (plainly) { std::fill_n(reinterpret_cast<ARGB *>(t.row(y)) + l - t.box.l, n, value); continue; }
                if (!p.solid) p.row(l, y, n, row.data());
                put_row(t, y, l, n, row.data(), nullptr, how);
            }
    });
}
void fill_mask(Graphics &g, const Mask &m, Paint &p) {
    if (m.box.empty()) return;
    Scans s = combine(Scans::of(m.box), g.clip(), CombineIntersect);
    if (s.empty()) return;
    How how{ g.s.mode == 1, g.s.quality == 2 || g.s.quality == 3 };
    with_target(g, s.bounds(), true, [&](Target &t) {
        const Scans &on = t.clipped ? (s = combine(s, t.clip, CombineIntersect)) : s;
        std::vector<ARGB> row(static_cast<size_t>(std::max(0, t.box.w())));
        if (p.solid) std::fill(row.begin(), row.end(), *p.solid);
        for (auto &b : on.bands) for (int y = std::max(b.t, t.box.t); y < std::min(b.b, t.box.b); y++)
            for (size_t i = 0; i + 1 < b.x.size(); i += 2) {
                int l = std::max(b.x[i], t.box.l), r = std::min(b.x[i + 1], t.box.r);
                const uint8_t *c = m.row(y) - m.box.l;
                while (l < r && !c[l]) l++;
                while (r > l && !c[r - 1]) r--;
                if (l >= r) continue;
                if (!p.solid) p.row(l, y, r - l, row.data());
                put_row(t, y, l, r - l, row.data(), c + l, how);
            }
    });
}
void fill_shape(Graphics &g, const Shape &s, const Brush &b, bool smooth) {
    if (s.polygons.empty()) return;
    Box within = g.clip().bounds();
    if (within.empty()) return;
    if (smooth) {
        Mask m = cover(s, within);
        if (!m.box.empty()) fill_mask(g, m, *paint_of(b, g, m.box));
    } else {
        Scans on = scan(s, within);
        if (!on.empty()) fill_scans(g, on, *paint_of(b, g, on.bounds()), false);
    }
}
