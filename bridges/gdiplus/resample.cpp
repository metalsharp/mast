// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#include "resample.hpp"

namespace {
int wrapped(int i, int n, bool flip) {
    int k = i % n;
    if (k < 0) k += n;
    if (flip && ((i - k) / n & 1)) k = n - 1 - k;
    return k;
}
double cubic(double x) {
    x = std::abs(x);
    return x < 1 ? (1.5 * x - 2.5) * x * x + 1 : x < 2 ? ((-0.5 * x + 2.5) * x - 4) * x + 2 : 0;
}
// Each new pixel's share of the old ones, along one direction. Outside of the image there is nothing.
struct Shares { int from; std::vector<float> at; };
std::vector<Shares> shares(int n, int m, bool smooth) {
    std::vector<Shares> v(static_cast<size_t>(m));
    double k = double(n) / m, wide = std::max(1.0, k), reach = (smooth ? 2 : 1) * wide;
    for (int i = 0; i < m; i++) {
        double middle = (i + 0.5) * k - 0.5;
        int a = std::max(0, as_int(std::ceil(middle - reach))), b = std::min(n - 1, as_int(std::floor(middle + reach)));
        Shares &s = v[size_t(i)];
        s.from = a;
        double sum = 0;
        for (int j = a; j <= b; j++) { double x = (j - middle) / wide, w = smooth ? cubic(x) : std::max(0.0, 1 - std::abs(x)); s.at.push_back(float(w)); sum += w; }
        for (auto &w : s.at) w = float(w / (sum ? sum : 1));
    }
    return v;
}
Pixels filtered(const Pixels &p, int w, int h, bool smooth) {
    Pixels out;
    out.w = w; out.h = h; out.opaque = p.opaque;
    out.at.resize(size_t(w) * size_t(h));
    auto across = shares(p.w, w, smooth), down = shares(p.h, h, smooth);
    std::vector<float> rows(size_t(w) * size_t(p.h) * 4), line(size_t(p.w) * 4);
    for (int y = 0; y < p.h; y++) {
        const ARGB *s = p.row(y);
        for (int x = 0; x < p.w; x++) { ARGB c = s[x]; float a = float(c >> 24) / 255; float *f = &line[size_t(x) * 4]; f[0] = float(c & 255) * a; f[1] = float(c >> 8 & 255) * a; f[2] = float(c >> 16 & 255) * a; f[3] = float(c >> 24); }
        float *d = &rows[size_t(y) * size_t(w) * 4];
        for (int x = 0; x < w; x++, d += 4) {
            auto &k = across[size_t(x)];
            float v[4] = {};
            const float *f = &line[size_t(k.from) * 4];
            for (float t : k.at) { for (int c = 0; c < 4; c++) v[c] += t * f[c]; f += 4; }
            memcpy(d, v, 16);
        }
    }
    std::vector<float> sum(size_t(w) * 4);
    for (int y = 0; y < h; y++) {
        std::fill(sum.begin(), sum.end(), 0.f);
        auto &k = down[size_t(y)];
        for (size_t j = 0; j < k.at.size(); j++) { const float *f = &rows[(size_t(k.from) + j) * size_t(w) * 4]; float t = k.at[j]; for (size_t x = 0; x < sum.size(); x++) sum[x] += t * f[x]; }
        ARGB *d = out.row(y);
        for (int x = 0; x < w; x++) {
            float *f = &sum[size_t(x) * 4];
            double a = f[3];
            if (a < 0.5) { d[x] = 0; continue; }
            double u = 255 / a;
            d[x] = uint32_t(byte(a)) << 24 | uint32_t(byte(f[2] * u)) << 16 | uint32_t(byte(f[1] * u)) << 8 | byte(f[0] * u);
        }
    }
    return out;
}
}
Pixels resized(const Pixels &p, int w, int h) { return p.w == w && p.h == h ? p : filtered(p, w, h, true); }

void Sampler::prepare() {
    int w = image->w, h = image->h;
    if (mode == 6 || mode == 7) {
        double kx = std::hypot(to.a, to.c), ky = std::hypot(to.b, to.d);
        int nw = kx > 1.0001 ? std::max(1, as_int(std::lround(w / kx))) : w, nh = ky > 1.0001 ? std::max(1, as_int(std::lround(h / ky))) : h;
        if (nw != w || nh != h) {
            image = std::make_shared<Pixels>(filtered(*image, nw, nh, mode == 7));
            to = then(to, scaled(double(nw) / w, double(nh) / h));
        }
    }
    // From here on a pixel of the image's is at a whole number.
    if (half) { to.e -= 0.5; to.f -= 0.5; }
    double x = to.a * 0.5 + to.c * 0.5 + to.e, y = to.b * 0.5 + to.d * 0.5 + to.f;       // the first pixel's
    plain_move = std::abs(to.a - 1) < 1e-7 && std::abs(to.d - 1) < 1e-7 && std::abs(to.b) < 1e-7 && std::abs(to.c) < 1e-7 && std::abs(x - std::round(x)) < 1e-4 && std::abs(y - std::round(y)) < 1e-4;
    dx = as_int(std::lround(std::clamp(x, -1e9, 1e9))); dy = as_int(std::lround(std::clamp(y, -1e9, 1e9)));
}
ARGB Sampler::texel(int x, int y) const {
    int w = image->w, h = image->h;
    if (uint32_t(x) >= uint32_t(w) || uint32_t(y) >= uint32_t(h)) {
        if (wrap == WrapClamp) return outside;
        x = wrapped(x, w, wrap & 1); y = wrapped(y, h, wrap & 2);
    }
    return image->row(y)[x];
}
void Sampler::row(int x, int y, int n, ARGB *out) const {
    int w = image->w, h = image->h;
    if (plain_move) {
        int v = y + dy;
        for (int i = 0; i < n;) {
            int u = x + i + dx;
            if (uint32_t(v) < uint32_t(h) && uint32_t(u) < uint32_t(w)) { int k = std::min(n - i, w - u); memcpy(out + i, image->row(v) + u, size_t(k) * 4); i += k; }
            else { out[i] = texel(u, v); i++; }
        }
        return;
    }
    double u = to.a * (x + 0.5) + to.c * (y + 0.5) + to.e, v = to.b * (x + 0.5) + to.d * (y + 0.5) + to.f;
    if (mode == 5) {
        for (int i = 0; i < n; i++) {
            double p = std::clamp(u + to.a * i, -1e9, 1e9), q = std::clamp(v + to.b * i, -1e9, 1e9);
            int px = as_int(std::floor(p + 0.5 + 1e-6)), py = as_int(std::floor(q + 0.5 + 1e-6));
            // The half pixel that this mode moves an image by leaves its last ones wider, not a gap.
            if (wrap == WrapClamp) { px -= px == w; py -= py == h; }
            out[i] = texel(px, py);
        }
        return;
    }
    bool smooth = mode == 4 || mode == 7;
    for (int i = 0; i < n; i++) {
        double p = std::clamp(u + to.a * i, -1e9, 1e9), q = std::clamp(v + to.b * i, -1e9, 1e9);
        int px = as_int(std::floor(p + 1e-6)), py = as_int(std::floor(q + 1e-6));
        double fx = std::max(0.0, p - px), fy = std::max(0.0, q - py);
        if (!smooth) {
            uint32_t kx = uint32_t(fx * 256 + 0.5), ky = uint32_t(fy * 256 + 0.5);
            if (!(kx | ky)) { out[i] = texel(px, py); continue; }
            ARGB c[4] = { texel(px, py), texel(px + 1, py), texel(px, py + 1), texel(px + 1, py + 1) };
            uint32_t k[4] = { (256 - kx) * (256 - ky), kx * (256 - ky), (256 - kx) * ky, kx * ky };
            uint64_t a = 0, s[3] = {};
            for (int j = 0; j < 4; j++) { uint64_t t = uint64_t(c[j] >> 24) * k[j]; a += t; for (int b = 0; b < 3; b++) s[b] += t * (c[j] >> 8 * b & 255); }
            if (!a) { out[i] = 0; continue; }
            out[i] = uint32_t((a + 32768) >> 16) << 24 | uint32_t((s[2] + a / 2) / a) << 16 | uint32_t((s[1] + a / 2) / a) << 8 | uint32_t((s[0] + a / 2) / a);
        } else {
            double a = 0, s[3] = {};
            for (int j = -1; j < 3; j++) {
                double ky = cubic(j - fy);
                if (ky == 0) continue;
                for (int k = -1; k < 3; k++) { ARGB c = texel(px + k, py + j); double t = ky * cubic(k - fx) * (c >> 24); a += t; for (int b = 0; b < 3; b++) s[b] += t * (c >> 8 * b & 255); }
            }
            if (a < 0.5) { out[i] = 0; continue; }
            out[i] = uint32_t(byte(a)) << 24 | uint32_t(byte(s[2] / a)) << 16 | uint32_t(byte(s[1] / a)) << 8 | byte(s[0] / a);
        }
    }
}
