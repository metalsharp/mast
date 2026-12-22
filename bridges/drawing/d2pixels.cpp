// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Pixels as Direct2D's bitmaps have them, and colors read from between them.
#include "d2.hpp"
#include <cmath>

namespace d2 {

namespace {
enum class Way { None, Bgra8, Rgba8, Alpha8, Red8, Rgba16, Half, Float, Ten, Blocks };
struct Known { UINT format; Way way; uint8_t bytes; bool solid; };      // solid: a fourth channel that means nothing
constexpr Known known[] = {
    { 87, Way::Bgra8, 4, false }, { 91, Way::Bgra8, 4, false }, { 88, Way::Bgra8, 4, true }, { 93, Way::Bgra8, 4, true }, { 28, Way::Rgba8, 4, false }, { 29, Way::Rgba8, 4, false },
    { 65, Way::Alpha8, 1, false }, { 61, Way::Red8, 1, true }, { 11, Way::Rgba16, 8, false }, { 10, Way::Half, 8, false }, { 2, Way::Float, 16, false }, { 24, Way::Ten, 4, false },
    { 71, Way::Blocks, 8, false }, { 72, Way::Blocks, 8, false }, { 74, Way::Blocks, 16, false }, { 75, Way::Blocks, 16, false }, { 77, Way::Blocks, 16, false }, { 78, Way::Blocks, 16, false },
};
const Known &about(UINT format) { static constexpr Known none = { 0, Way::None, 0, false }; for (auto &k : known) if (k.format == format) return k; return none; }
}
size_t row_bytes(UINT format, UINT width) { auto &k = about(format); return k.way == Way::Blocks ? (size_t(width) + 3) / 4 * k.bytes : size_t(width) * k.bytes; }
size_t row_count(UINT format, UINT height) { return about(format).way == Way::Blocks ? (size_t(height) + 3) / 4 : height; }
bool drawable(UINT format) { switch (about(format).way) { case Way::Bgra8: case Way::Rgba8: case Way::Alpha8: case Way::Rgba16: case Way::Half: case Way::Float: return true; default: return false; } }
bool loadable(UINT format) { return about(format).way != Way::None; }
CGColorSpaceRef color_space(bool wide) {
    static CGColorSpaceRef plain = CGColorSpaceCreateWithName(kCGColorSpaceSRGB), far = CGColorSpaceCreateWithName(kCGColorSpaceExtendedSRGB);
    return wide ? far : plain;
}

Raster::Raster(UINT w, UINT h, UINT format, UINT alpha) : width(w), height(h), format(format), alpha(alpha), stride((row_bytes(format, w) + 15) & ~size_t(15)), own(stride * h) { at = own.data(); }

void Raster::row(int x, int y, size_t count, float4 *out) const {
    auto &k = about(format);
    const uint8_t *p = at + size_t(y) * stride + size_t(x) * k.bytes;
    constexpr float b = 1.0f / 255, s = 1.0f / 65535;
    switch (k.way) {
    case Way::Bgra8: for (size_t i = 0; i < count; i++, p += 4) { simd_uchar4 v; memcpy(&v, p, 4); out[i] = simd_float(v.zyxw) * b; } break;
    case Way::Rgba8: for (size_t i = 0; i < count; i++, p += 4) { simd_uchar4 v; memcpy(&v, p, 4); out[i] = simd_float(v) * b; } break;
    case Way::Alpha8: for (size_t i = 0; i < count; i++) out[i] = float4{ 0, 0, 0, float(p[i]) * b }; return;
    case Way::Red8: for (size_t i = 0; i < count; i++) out[i] = float4{ float(p[i]) * b, 0, 0, 1 }; return;
    case Way::Rgba16: for (size_t i = 0; i < count; i++, p += 8) { simd_ushort4 v; memcpy(&v, p, 8); out[i] = simd_float(v) * s; } break;
    case Way::Half: for (size_t i = 0; i < count; i++, p += 8) { __fp16 v[4]; memcpy(v, p, 8); out[i] = float4{ v[0], v[1], v[2], v[3] }; } break;
    case Way::Float: memcpy(out, p, count * 16); break;
    case Way::Ten: for (size_t i = 0; i < count; i++, p += 4) { uint32_t v; memcpy(&v, p, 4); out[i] = float4{ float(v & 1023) / 1023, float(v >> 10 & 1023) / 1023, float(v >> 20 & 1023) / 1023, float(v >> 30) / 3 }; } break;
    default: std::fill_n(out, count, float4{}); return;
    }
    if (k.solid || alpha == 3) for (size_t i = 0; i < count; i++) out[i].w = 1;
}
float4 Raster::texel(int x, int y) const { float4 v; row(x, y, 1, &v); return v; }
void Raster::put(int x, int y, size_t count, const float4 *in) {
    auto &k = about(format);
    uint8_t *p = at + size_t(y) * stride + size_t(x) * k.bytes;
    bool solid = k.solid || alpha == 3;
    auto held = [&](float4 v) { if (solid) v.w = 1; return simd_clamp(v, float4(0.0f), float4(1.0f)); };
    switch (k.way) {
    case Way::Bgra8: for (size_t i = 0; i < count; i++, p += 4) { simd_uchar4 v = simd_uchar(held(in[i]) * 255.0f + 0.5f); v = v.zyxw; memcpy(p, &v, 4); } break;
    case Way::Rgba8: for (size_t i = 0; i < count; i++, p += 4) { simd_uchar4 v = simd_uchar(held(in[i]) * 255.0f + 0.5f); memcpy(p, &v, 4); } break;
    case Way::Alpha8: for (size_t i = 0; i < count; i++) p[i] = uint8_t(std::clamp(in[i].w, 0.0f, 1.0f) * 255 + 0.5f); break;
    case Way::Red8: for (size_t i = 0; i < count; i++) p[i] = uint8_t(std::clamp(in[i].x, 0.0f, 1.0f) * 255 + 0.5f); break;
    case Way::Rgba16: for (size_t i = 0; i < count; i++, p += 8) { simd_ushort4 v = simd_ushort(held(in[i]) * 65535.0f + 0.5f); memcpy(p, &v, 8); } break;
    case Way::Half: for (size_t i = 0; i < count; i++, p += 8) { float4 o = in[i]; if (solid) o.w = 1; __fp16 v[4] = { __fp16(o.x), __fp16(o.y), __fp16(o.z), __fp16(o.w) }; memcpy(p, v, 8); } break;
    case Way::Float: memcpy(p, in, count * 16); if (solid) for (size_t i = 0; i < count; i++) reinterpret_cast<float *>(p)[i * 4 + 3] = 1; break;
    case Way::Ten: for (size_t i = 0; i < count; i++, p += 4) { float4 o = held(in[i]); uint32_t v = uint32_t(o.x * 1023 + 0.5f) | uint32_t(o.y * 1023 + 0.5f) << 10 | uint32_t(o.z * 1023 + 0.5f) << 20 | uint32_t(o.w * 3 + 0.5f) << 30; memcpy(p, &v, 4); } break;
    default: break;
    }
}
CF<CGContextRef> Raster::context() {
    auto &k = about(format);
    bool solid = k.solid || alpha == 3;
    CGBitmapInfo first = solid ? CGBitmapInfo(kCGImageAlphaNoneSkipFirst) : CGBitmapInfo(kCGImageAlphaPremultipliedFirst), last = solid ? CGBitmapInfo(kCGImageAlphaNoneSkipLast) : CGBitmapInfo(kCGImageAlphaPremultipliedLast);
    size_t bits = 8;
    CGBitmapInfo info = 0;
    bool wide = false;
    switch (k.way) {
    case Way::Bgra8: info = first | kCGBitmapByteOrder32Little; break;
    case Way::Rgba8: info = last; break;
    case Way::Alpha8: return CF<CGContextRef>(CGBitmapContextCreate(at, width, height, 8, stride, nullptr, CGBitmapInfo(kCGImageAlphaOnly)));
    case Way::Rgba16: bits = 16; info = last | kCGBitmapByteOrder16Little; break;
    case Way::Half: bits = 16; info = last | kCGBitmapByteOrder16Little | kCGBitmapFloatComponents; wide = true; break;
    case Way::Float: bits = 32; info = last | kCGBitmapByteOrder32Little | kCGBitmapFloatComponents; wide = true; break;
    default: return {};
    }
    return CF<CGContextRef>(CGBitmapContextCreate(at, width, height, bits, stride, color_space(wide), info));
}

bool Map::inverted(Map &o) const {
    double x = e * i - f * h, y = f * g - d * i, z = d * h - e * g, all = a * x + b * y + c * z;
    if (!(fabs(all) > 1e-18)) return false;
    o = { x / all, (c * h - b * i) / all, (b * f - c * e) / all, y / all, (a * i - c * g) / all, (c * d - a * f) / all, z / all, (b * g - a * h) / all, (a * e - b * d) / all };
    if (plain()) { o.g = o.h = 0; o.i = 1; }
    return true;
}
Map Map::then(const Map &o) const {
    return { o.a * a + o.b * d + o.c * g, o.a * b + o.b * e + o.c * h, o.a * c + o.b * f + o.c * i, o.d * a + o.e * d + o.f * g, o.d * b + o.e * e + o.f * h, o.d * c + o.e * f + o.f * i,
        o.g * a + o.h * d + o.i * g, o.g * b + o.h * e + o.i * h, o.g * c + o.h * f + o.i * i };
}

UINT between(UINT i) { static constexpr UINT how[] = { NEAREST, LINEAR, CUBIC, SMOOTH, SMOOTH, SMOOTH + CUBIC }; return i < 6 ? how[i] : LINEAR; }

namespace {
class RasterSampler final : public Sampler {
    std::shared_ptr<const Raster> r;
    Between b;
    int x0, y0, x1, y1, nx = 1, ny = 1;
    bool whole;                                         // whether it is a move by whole pixels
    static int place(int v, int from, int to, UINT extend) {
        int n = to - from;
        if (v >= from && v < to) return v;
        if (extend == 0) return v < from ? from : to - 1;
        int m = (v - from) % (extend == 1 ? n : 2 * n);
        if (m < 0) m += extend == 1 ? n : 2 * n;
        return from + (m < n ? m : 2 * n - 1 - m);
    }
    float4 at(int x, int y) const { return r->texel(place(x, x0, x1, b.extend_x), place(y, y0, y1, b.extend_y)); }
    static float4 weights(float t) {                    // Catmull and Rom's
        float u = t * t, v = u * t;
        return float4{ -0.5f * v + u - 0.5f * t, 1.5f * v - 2.5f * u + 1, -1.5f * v + 2 * u + 0.5f * t, 0.5f * v - 0.5f * u };
    }
    float4 look(double x, double y, UINT how) const {
        // A program can lead them anywhere.
        if (!(fabs(x) < 1e8 && fabs(y) < 1e8)) return {};
        if (how == NEAREST) return at(int(floor(x)), int(floor(y)));
        x -= 0.5; y -= 0.5;
        double fx = floor(x), fy = floor(y);
        int ix = int(fx), iy = int(fy);
        float tx = float(x - fx), ty = float(y - fy);
        // Rounding of the way there shouldn't mix two pixels.
        if (tx < 1e-4f) tx = 0; else if (tx > 0.9999f) { tx = 0; ix++; }
        if (ty < 1e-4f) ty = 0; else if (ty > 0.9999f) { ty = 0; iy++; }
        if (tx == 0 && ty == 0) return at(ix, iy);
        if (how == LINEAR) {
            float4 top = at(ix, iy) * (1 - tx) + at(ix + 1, iy) * tx, low = ty == 0 ? float4{} : at(ix, iy + 1) * (1 - tx) + at(ix + 1, iy + 1) * tx;
            return top * (1 - ty) + low * ty;
        }
        float4 wx = weights(tx), wy = weights(ty), sum = {};
        for (int j = 0; j < 4; j++) { float4 line = {}; for (int i = 0; i < 4; i++) line += at(ix + i - 1, iy + j - 1) * wx[i]; sum += line * wy[j]; }
        sum.w = std::clamp(sum.w, 0.0f, 1.0f);
        if (r->format != 10 && r->format != 2) sum = simd_clamp(sum, float4(0.0f), float4(sum.w));
        return sum;
    }
public:
    RasterSampler(std::shared_ptr<const Raster> raster, const Between &how) : r(std::move(raster)), b(how) {
        x0 = std::max(0, int(floor(b.left + 1e-4))); y0 = std::max(0, int(floor(b.top + 1e-4)));
        x1 = std::min(int(r->width), int(ceil(b.right - 1e-4))); y1 = std::min(int(r->height), int(ceil(b.bottom - 1e-4)));
        x1 = std::max(x1, x0 + 1); y1 = std::max(y1, y0 + 1);
        if (x1 > int(r->width)) { x1 = int(r->width); x0 = std::max(0, x1 - 1); }
        if (y1 > int(r->height)) { y1 = int(r->height); y0 = std::max(0, y1 - 1); }
        auto near = [](double v, double to) { return fabs(v - to) < 1e-6; };
        whole = b.map.plain() && near(b.map.a, 1) && near(b.map.e, 1) && near(b.map.b, 0) && near(b.map.d, 0) && fabs(b.map.c - round(b.map.c)) < 1e-4 && fabs(b.map.f - round(b.map.f)) < 1e-4 && fabs(b.map.c) < 1e8 && fabs(b.map.f) < 1e8;
        if (b.how >= SMOOTH) {
            double sx = hypot(b.map.a, b.map.d), sy = hypot(b.map.b, b.map.e);
            if (b.map.plain() && (sx > 1.01 || sy > 1.01)) { nx = int(std::clamp(ceil(sx), 1.0, 64.0)); ny = int(std::clamp(ceil(sy), 1.0, 64.0)); b.how = LINEAR; }
            else b.how = b.how > SMOOTH ? CUBIC : LINEAR;
        }
    }
    void row(int x, int y, size_t count, float4 *out) const override {
        if (whole) {
            int sx = x + int(round(b.map.c)), sy = place(y + int(round(b.map.f)), y0, y1, b.extend_y);
            if (sx >= x0 && sx + int64_t(count) <= x1) r->row(sx, sy, count, out);
            else for (size_t i = 0; i < count; i++) out[i] = r->texel(place(sx + int(i), x0, x1, b.extend_x), sy);
            return;
        }
        for (size_t i = 0; i < count; i++) {
            if (nx == 1 && ny == 1) { CGPoint p = b.map(double(x) + double(i) + 0.5, double(y) + 0.5); out[i] = look(p.x, p.y, b.how); continue; }
            float4 sum = {};
            for (int v = 0; v < ny; v++) for (int u = 0; u < nx; u++) { CGPoint p = b.map(double(x) + double(i) + (u + 0.5) / nx, double(y) + (v + 0.5) / ny); sum += look(p.x, p.y, LINEAR); }
            out[i] = sum / float(nx * ny);
        }
    }
};
class Product final : public Sampler {
    SamplerPtr color, alpha;
public:
    Product(SamplerPtr c, SamplerPtr a) : color(std::move(c)), alpha(std::move(a)) {}
    void row(int x, int y, size_t count, float4 *out) const override {
        std::vector<float4> a(count);
        color->row(x, y, count, out);
        alpha->row(x, y, count, a.data());
        for (size_t i = 0; i < count; i++) out[i] *= a[i].w;
    }
};
class Tint final : public Sampler {
    SamplerPtr color;
    float4 by;
public:
    Tint(SamplerPtr c, float4 by) : color(std::move(c)), by(by) {}
    void row(int x, int y, size_t count, float4 *out) const override { color->row(x, y, count, out); for (size_t i = 0; i < count; i++) out[i] *= by; }
};
}
SamplerPtr of_raster(std::shared_ptr<const Raster> r, const Between &b) { return r && r->width && r->height ? std::make_unique<RasterSampler>(std::move(r), b) : nullptr; }
SamplerPtr of_product(SamplerPtr c, SamplerPtr a) { return c && a ? std::make_unique<Product>(std::move(c), std::move(a)) : nullptr; }
SamplerPtr of_tint(SamplerPtr c, float4 by) { return c ? std::make_unique<Tint>(std::move(c), by) : nullptr; }

} // namespace d2
