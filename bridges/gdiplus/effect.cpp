// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The effects of GDI+ 1.1 and the histogram. The documentation gives each parameter's range and meaning; how strongly a
// step of it works is Mast's own choice where nothing says.
#include "effect.hpp"

namespace {
enum Kind { Blur, Sharpen, ByMatrix, ByTable, Brightness, Hue, Levels, Tint, Balance, RedEye, Curve, KINDS };
constexpr struct { const char *id; UINT size; } EFFECTS[KINDS] = {
    { "633C80A4-1843-482B-9EF2-BE2834C5FDD4", 8 }, { "63CBF3EE-C526-402C-8F71-62C540BF5142", 8 }, { "718F2615-7933-40E3-A511-5F68FE14DD74", 100 }, { "A7CE72A9-0F7F-40D7-B3CC-D0C02D5C3212", 1024 },
    { "D3A1DBE1-8EC4-4C17-9F4C-EA97AD1C343D", 8 }, { "8B2DD6C3-EB07-4D87-A5F0-7108E26A9C5F", 12 }, { "99C354EC-2A31-4F3A-8C34-17A803B33A25", 12 }, { "1077AF00-2848-4441-9489-44AD4C2D7A2C", 8 },
    { "537E597D-251E-48DA-9664-29CA496B70F8", 12 }, { "74D29D05-69A4-4266-9549-3CC52836B632", 16 }, { "DD6A0022-58E4-4A67-9D9B-D48EB881A53D", 12 } };
struct Areas { UINT count, pad; const Box *at; };
// RedEyeCorrectionParams has its pointer at 4 in a 32-bit program, and 8 bytes in all.
size_t parameters_size(int kind) { return kind == RedEye && host->narrow ? 8 : EFFECTS[kind].size; }
Areas areas_at(const void *p) {
    Areas a{};
    memcpy(&a.count, p, 4);
    memcpy(&a.at, static_cast<const uint8_t *>(p) + (host->narrow ? 4 : 8), host->narrow ? 4 : 8);
    return a;
}
void put_areas(const Areas &a, void *to) {
    memcpy(to, &a.count, 4);
    memcpy(static_cast<uint8_t *>(to) + (host->narrow ? 4 : 8), &a.at, host->narrow ? 4 : 8);
}

// A blur of premultiplied colours, along rows and then columns. Past an edge the edge goes on.
void blur(Pixels &p, double radius) {
    int reach = as_int(std::ceil(radius));
    if (reach < 1) return;
    std::vector<float> k(size_t(2 * reach + 1));
    double sum = 0, deviation = std::max(0.3, radius / 2);
    for (int i = -reach; i <= reach; i++) sum += k[size_t(i + reach)] = float(std::exp(-i * i / (2 * deviation * deviation)));
    for (auto &v : k) v /= float(sum);
    std::vector<float> a(p.at.size() * 4), b(p.at.size() * 4);
    for (size_t i = 0; i < p.at.size(); i++) { ARGB c = p.at[i]; float t = float(c >> 24) / 255; for (int j = 0; j < 3; j++) a[4 * i + size_t(j)] = float(c >> 8 * j & 255) * t; a[4 * i + 3] = float(c >> 24); }
    auto pass = [&](const std::vector<float> &from, std::vector<float> &to, int n, int lines, size_t step, size_t next) {
        for (int y = 0; y < lines; y++) for (int x = 0; x < n; x++) {
            float v[4] = {};
            for (int i = -reach; i <= reach; i++) { const float *f = &from[(size_t(std::clamp(x + i, 0, n - 1)) * step + size_t(y) * next) * 4]; float w = k[size_t(i + reach)]; for (int j = 0; j < 4; j++) v[j] += f[j] * w; }
            memcpy(&to[(size_t(x) * step + size_t(y) * next) * 4], v, 16);
        }
    };
    pass(a, b, p.w, p.h, 1, size_t(p.w));
    pass(b, a, p.h, p.w, size_t(p.w), 1);
    for (size_t i = 0; i < p.at.size(); i++) {
        float *f = &a[4 * i];
        double u = f[3] > 0.5f ? 255.0 / double(f[3]) : 0;
        p.at[i] = f[3] < 0.5f ? 0 : uint32_t(byte(f[3])) << 24 | uint32_t(byte(f[2] * u)) << 16 | uint32_t(byte(f[1] * u)) << 8 | byte(f[0] * u);
    }
    p.opaque = false;
}
template <class F> void each(Pixels &p, const Box &area, F f) { for (int y = area.t; y < area.b; y++) { ARGB *c = p.row(y); for (int x = area.l; x < area.r; x++) c[x] = f(c[x]); } }
using Table = std::array<uint8_t, 256>;
template <class F> Table table(F f) { Table t; for (size_t i = 0; i < 256; i++) t[i] = byte(f(double(i) / 255) * 255); return t; }
void by_tables(Pixels &p, const Box &area, const Table &r, const Table &g, const Table &b) { each(p, area, [&](ARGB c) { return (c & 0xFF000000) | uint32_t(r[c >> 16 & 255]) << 16 | uint32_t(g[c >> 8 & 255]) << 8 | b[c & 255]; }); }
double luminance(ARGB c) { return 0.299 * (c >> 16 & 255) + 0.587 * (c >> 8 & 255) + 0.114 * (c & 255); }
struct Hsl { double h, s, l; };
Hsl to_hsl(ARGB c) {
    double r = (c >> 16 & 255) / 255.0, g = (c >> 8 & 255) / 255.0, b = (c & 255) / 255.0, hi = std::max({ r, g, b }), lo = std::min({ r, g, b }), l = (hi + lo) / 2, d = hi - lo;
    if (d <= 0) return { 0, 0, l };
    double h = hi == r ? std::fmod((g - b) / d + 6, 6) : hi == g ? (b - r) / d + 2 : (r - g) / d + 4;
    return { h * 60, d / (1 - std::abs(2 * l - 1)), l };
}
ARGB from_hsl(Hsl v, ARGB alpha) {
    double c = (1 - std::abs(2 * v.l - 1)) * v.s, h = std::fmod(v.h + 720, 360) / 60, x = c * (1 - std::abs(std::fmod(h, 2) - 1)), m = v.l - c / 2, r = 0, g = 0, b = 0;
    if (h < 1) { r = c; g = x; } else if (h < 2) { r = x; g = c; } else if (h < 3) { g = c; b = x; } else if (h < 4) { g = x; b = c; } else if (h < 5) { r = x; b = c; } else { r = c; b = x; }
    return (alpha & 0xFF000000) | uint32_t(byte((r + m) * 255)) << 16 | uint32_t(byte((g + m) * 255)) << 8 | byte((b + m) * 255);
}
}

Status Effect::apply(Pixels &p, const Box &area) const {
    if (parameters.empty()) return WrongState;
    auto number = [&](size_t i) { INT v; memcpy(&v, parameters.data() + 4 * i, 4); return v; };
    auto real = [&](size_t i) { REAL v; memcpy(&v, parameters.data() + 4 * i, 4); return double(v); };
    auto part = [&] { Pixels q; q.w = p.w; q.h = p.h; q.at = p.at; return q; };
    switch (kind) {
        case Blur: {
            if (area.l == 0 && area.t == 0 && area.r == p.w && area.b == p.h) { blur(p, real(0)); break; }
            Pixels q = part();
            blur(q, real(0));
            for (int y = area.t; y < area.b; y++) std::copy(q.row(y) + area.l, q.row(y) + area.r, p.row(y) + area.l);
            break;
        }
        case Sharpen: {
            Pixels q = part();
            blur(q, real(0));
            double k = real(1) / 50;
            for (int y = area.t; y < area.b; y++) for (int x = area.l; x < area.r; x++) {
                ARGB c = p.row(y)[x], s = q.row(y)[x], o = c & 0xFF000000;
                for (int j = 0; j < 24; j += 8) { double v = c >> j & 255; o |= uint32_t(byte(v + (v - (s >> j & 255)) * k)) << j; }
                p.row(y)[x] = o;
            }
            break;
        }
        case ByMatrix: {
            ImageAttributes a;
            a.parts[0].color.emplace();
            memcpy(&*a.parts[0].color, parameters.data(), 100);
            for (int y = area.t; y < area.b; y++) a.apply(0, p.row(y) + area.l, size_t(area.w()));
            p.opaque = false;
            break;
        }
        case ByTable: { auto *t = parameters.data(); each(p, area, [&](ARGB c) { return uint32_t(t[768 + (c >> 24)]) << 24 | uint32_t(t[512 + (c >> 16 & 255)]) << 16 | uint32_t(t[256 + (c >> 8 & 255)]) << 8 | t[c & 255]; }); p.opaque = false; break; }
        case Brightness: {
            double add = number(0) / 255.0, c = number(1) / 100.0, k = c >= 0 ? 1 / std::max(0.01, 1 - c) : 1 + c;
            Table t = table([&](double v) { return (v - 0.5) * k + 0.5 + add; });
            by_tables(p, area, t, t, t);
            break;
        }
        case Hue: {
            double h = number(0), s = number(1) / 100.0, l = number(2) / 100.0;
            if (!number(0) && !number(1) && !number(2)) break;
            each(p, area, [&](ARGB c) { Hsl v = to_hsl(c); v.h += h; v.s = std::clamp(s < 0 ? v.s * (1 + s) : v.s + (1 - v.s) * s * v.s, 0.0, 1.0); v.l = std::clamp(l < 0 ? v.l * (1 + l) : v.l + (1 - v.l) * l, 0.0, 1.0); return from_hsl(v, c); });
            break;
        }
        case Levels: {
            // What is lighter than `highlight` per cent becomes white, and what is darker than `shadow` black.
            double hi = number(0) / 100.0, lo = number(2) / 100.0, gamma = std::pow(2, -number(1) / 50.0);
            Table t = table([&](double v) { return hi <= lo ? (v >= hi ? 1.0 : 0.0) : std::pow(std::clamp((v - lo) / (hi - lo), 0.0, 1.0), gamma); });
            by_tables(p, area, t, t, t);
            break;
        }
        case Tint: {
            double amount = number(1) / 100.0;
            if (!number(1)) break;
            ARGB tint = from_hsl({ double(number(0)), 1, 0.5 }, 0);
            each(p, area, [&](ARGB c) {
                ARGB o = c & 0xFF000000;
                double l = luminance(c) / 255, much = 4 * l * (1 - l) * std::abs(amount);    // the middle tones most
                for (int j = 0; j < 24; j += 8) { double to = amount > 0 ? tint >> j & 255 : 255 - (tint >> j & 255), v = c >> j & 255; o |= uint32_t(byte(v + (to - v) * much)) << j; }
                return o;
            });
            break;
        }
        case Balance: {
            auto t = [&](size_t i) { double a = number(i) / 100.0; return table([&](double v) { return v + a * 0.5 * (1 - std::abs(2 * v - 1)); }); };
            by_tables(p, area, t(0), t(1), t(2));
            break;
        }
        case RedEye: {
            auto *boxes = reinterpret_cast<const Box *>(parameters.data());
            for (size_t i = 0; i < parameters.size() / sizeof(Box); i++) {
                Box b = boxes[i] & area;
                if (!b.empty()) each(p, b, [&](ARGB c) { uint32_t r = c >> 16 & 255, g = c >> 8 & 255, l = c & 255, m = std::max(g, l); return r > 50 && r > m + m / 2 ? (c & 0xFF00FFFF) | (g + l) / 2 << 16 : c; });
            }
            break;
        }
        case Curve: {
            double v = number(2);
            Table t = table([&](double x) {
                switch (number(0)) {
                    case 0: return x * std::pow(2, v / 255 * 2);                                    // exposure
                    case 1: return std::pow(x, std::pow(2, -v / 255 * 2));                          // density
                    case 2: { double c = v / 100, k = c >= 0 ? 1 / std::max(0.01, 1 - c) : 1 + c; return (x - 0.5) * k + 0.5; }
                    case 3: return x + v / 100 * 0.5 * x * x * (1 - x) * 4;                         // highlights
                    case 4: return x + v / 100 * 0.5 * (1 - x) * (1 - x) * x * 4;                   // shadows
                    case 5: return std::pow(x, std::pow(2, -v / 100));                              // the middle
                    case 6: return v <= 0 ? 1.0 : x * 255 / v;                                      // from here on white
                    default: return v >= 255 ? 0.0 : (x * 255 - v) / (255 - v);                     // up to here black
                }
            });
            static const Table same = table([](double x) { return x; });
            INT channel = number(1);
            by_tables(p, area, channel == 0 || channel == 1 ? t : same, channel == 0 || channel == 2 ? t : same, channel == 0 || channel == 3 ? t : same);
            break;
        }
        default: return NotImplemented;
    }
    return Ok;
}

GDIP(GdipCreateEffect, const GUID id, mbi::out<Effect *> out) {
    NEED(out);
    *out = nullptr;
    for (int k = 0; k < KINDS; k++) if (id == mbi::guid_of(EFFECTS[k].id)) { auto *e = new Effect; e->kind = k; *out = e; return Ok; }
    return Win32Error;
}
GDIP(GdipDeleteEffect, Effect *e) { NEED(good(e)); e->tag = 0; delete e; return Ok; }
GDIP(GdipGetEffectParameterSize, Effect *e, UINT *out) { NEED(good(e) && out); *out = e->kind == RedEye ? UINT(parameters_size(RedEye) + e->parameters.size()) : EFFECTS[e->kind].size; return Ok; }
GDIP(GdipSetEffectParameters, Effect *e, const void *p, UINT size) {
    NEED(good(e) && p && size >= parameters_size(e->kind));
    auto *n = static_cast<const INT *>(p);
    auto *f = static_cast<const REAL *>(p);
    auto in = [&](size_t i, INT lo, INT hi) { return n[i] >= lo && n[i] <= hi; };
    bool fine = true;
    switch (e->kind) {
        case Blur: fine = f[0] >= 0 && f[0] <= 255; break;
        case Sharpen: fine = f[0] >= 0 && f[0] <= 255 && f[1] >= 0 && f[1] <= 100; break;
        case Brightness: fine = in(0, -255, 255) && in(1, -100, 100); break;
        case Hue: fine = in(0, -180, 180) && in(1, -100, 100) && in(2, -100, 100); break;
        case Levels: fine = in(0, 0, 100) && in(1, -100, 100) && in(2, 0, 100); break;
        case Tint: fine = in(0, -180, 180) && in(1, -100, 100); break;
        case Balance: fine = in(0, -100, 100) && in(1, -100, 100) && in(2, -100, 100); break;
        case Curve: fine = in(0, 0, 7) && in(1, 0, 3) && (n[0] < 2 ? in(2, -255, 255) : n[0] < 6 ? in(2, -100, 100) : in(2, 0, 255)); break;
        case RedEye: {
            const Areas read = areas_at(p), *a = &read;
            NEED(a->count < 4096 && (a->at || !a->count));
            auto *b = reinterpret_cast<const uint8_t *>(a->at);
            e->parameters.assign(b, b + a->count * sizeof(Box));
            // No area is a setting too.
            if (e->parameters.empty()) e->parameters.resize(sizeof(Box));
            return Ok;
        }
        default: break;
    }
    NEED(fine);
    auto *b = static_cast<const uint8_t *>(p);
    e->parameters.assign(b, b + EFFECTS[e->kind].size);
    return Ok;
}
GDIP(GdipGetEffectParameters, Effect *e, UINT *size, void *out) {
    NEED(good(e) && size && out);
    if (e->kind == RedEye) {
        UINT head = UINT(parameters_size(RedEye)), need = UINT(head + e->parameters.size());
        NEED(*size >= need);
        auto *list = static_cast<uint8_t *>(out) + head;
        memcpy(list, e->parameters.data(), e->parameters.size());
        put_areas({ UINT(e->parameters.size() / sizeof(Box)), 0, reinterpret_cast<Box *>(list) }, out);
        *size = need;
        return Ok;
    }
    NEED(*size >= EFFECTS[e->kind].size);
    *size = EFFECTS[e->kind].size;
    memset(out, 0, *size);
    memcpy(out, e->parameters.data(), e->parameters.size());
    return Ok;
}
static void no_more(BOOL use, void **data, INT *size) { if (data) *data = nullptr; if (size) *size = 0; }
GDIP(GdipBitmapApplyEffect, Bitmap *b, Effect *e, Box *area, BOOL use, mbi::out<void *> more, INT *more_size) {
    NEED(bitmap_of(b) && good(e) && !(b->format & FormatIndexed));
    std::lock_guard g(b->lock);
    if (b->busy) return ObjectBusy;
    no_more(use, more, more_size);
    Box all{ 0, 0, b->w, b->h }, at = area ? *area & all : all;
    if (at.empty()) return Ok;
    Pixels p = b->pixels();
    if (Status s = e->apply(p, at)) return s;
    b->set(p);
    return Ok;
}
GDIP(GdipBitmapCreateApplyEffect, mbi::in<Bitmap *, mbi::times(1)> in, INT n, Effect *e, Box *area, Box *made, mbi::out<Bitmap *> out, BOOL use, mbi::out<void *> more, INT *more_size) {
    NEED(in && n == 1 && bitmap_of(in.to[0]) && good(e) && out);
    Bitmap *b = in.to[0];
    std::lock_guard g(b->lock);
    if (b->busy) return ObjectBusy;
    no_more(use, more, more_size);
    Box all{ 0, 0, b->w, b->h }, at = area ? *area & all : all;
    NEED(!at.empty());
    int grow = 0;
    if (e->kind == Blur && e->parameters.size() == 8) { REAL r; BOOL more; memcpy(&r, &e->parameters[0], 4); memcpy(&more, &e->parameters[4], 4); if (more) grow = as_int(std::ceil(r)); }
    Pixels p = b->pixels();
    if (grow) {
        Pixels q;
        q.w = p.w + 2 * grow; q.h = p.h + 2 * grow;
        q.at.resize(size_t(q.w) * size_t(q.h));
        for (int y = 0; y < p.h; y++) std::copy_n(p.row(y), p.w, q.row(y + grow) + grow);
        p = std::move(q);
        at = { at.l, at.t, at.r + 2 * grow, at.b + 2 * grow };
    }
    if (Status s = e->apply(p, at)) return s;
    auto r = std::make_unique<Bitmap>(at.w(), at.h(), FormatPARGB, false);
    for (int y = 0; y < r->h; y++) r->store(y, 0, r->w, p.row(at.t + y) + at.l);
    r->dpi_x = b->dpi_x; r->dpi_y = b->dpi_y;
    if (made) *made = { at.l - grow, at.t - grow, at.r - grow, at.b - grow };
    *out = r.release();
    return Ok;
}

// Histograms: 256 counts for each of a format's channels.
GDIP(GdipBitmapGetHistogramSize, INT format, UINT *out) { NEED(out && format >= 0 && format <= 7); *out = 256; return Ok; }
GDIP(GdipBitmapGetHistogram, Bitmap *b, INT format, UINT n, UINT *c0, UINT *c1, UINT *c2, UINT *c3) {
    NEED(bitmap_of(b) && format >= 0 && format <= 7 && n == 256 && c0);
    UINT *to[4] = { c0, c1, c2, c3 };
    int channels = format < 2 ? 4 : format == 2 ? 3 : 1;
    for (int k = 0; k < 4; k++) { NEED(k < channels ? to[k] != nullptr : to[k] == nullptr); if (to[k]) memset(to[k], 0, 1024); }
    std::lock_guard g(b->lock);
    if (b->busy) return ObjectBusy;
    Pixels p = b->pixels();
    for (ARGB c : p.at) {
        if (format == 1) c = premultiplied(c);
        uint32_t a = c >> 24, r = c >> 16 & 255, v = c >> 8 & 255, l = c & 255;
        switch (format) {
            case 0: case 1: to[0][a]++; to[1][r]++; to[2][v]++; to[3][l]++; break;
            case 2: to[0][r]++; to[1][v]++; to[2][l]++; break;
            case 3: to[0][byte(luminance(c))]++; break;
            case 4: to[0][l]++; break;
            case 5: to[0][v]++; break;
            case 6: to[0][r]++; break;
            default: to[0][a]++; break;
        }
    }
    return Ok;
}
