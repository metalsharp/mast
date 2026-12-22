// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Brushes, and the colours that each gives to pixels. The hatches are Mast's own drawings of what the documentation
// names and describes.
#include "resample.hpp"

double Blend::at(double t) const {
    size_t n = std::min(factors.size(), positions.size());
    if (n < 2) return n && factors[0] != 1 ? t * factors[0] : t;
    if (t <= positions[0]) return factors[0];
    for (size_t i = 1; i < n; i++) if (t <= positions[i]) {
        double w = double(positions[i]) - positions[i - 1];
        return w > 0 ? factors[i - 1] + (double(factors[i]) - factors[i - 1]) * (t - positions[i - 1]) / w : factors[i];
    }
    return factors[n - 1];
}
static ARGB between(ARGB a, ARGB b, double t, bool gamma) {
    ARGB out = 0;
    for (int k = 0; k < 32; k += 8) {
        double x = a >> k & 255, y = b >> k & 255;
        double v = gamma && k < 24 ? 255 * std::pow(std::pow(x / 255, 2.2) * (1 - t) + std::pow(y / 255, 2.2) * t, 1 / 2.2) : x + (y - x) * t;
        out |= uint32_t(byte(v)) << k;
    }
    return out;
}
ARGB GradientBrush::color(double t, ARGB from, ARGB to) const {
    if (blend.colors.empty()) return between(from, to, blend.at(t), gamma);
    auto &c = blend.colors;
    auto &p = blend.stops;
    if (t <= p[0]) return c[0];
    for (size_t i = 1; i < c.size(); i++) if (t < p[i]) { double w = double(p[i]) - p[i - 1]; return between(c[i - 1], c[i], w > 0 ? (t - p[i - 1]) / w : 1, gamma); }
    return c.back();
}

namespace {
struct Solid : Paint { explicit Solid(ARGB c) { solid = c; opaque = c >> 24 == 255; } void row(int, int, int n, ARGB *to) override { std::fill_n(to, n, *solid); } };

// Rows of hatches that no short rule makes, the leftmost pixel in the highest bit.
constexpr uint64_t DRAWN[] = {
    0x8008022010044001, // small confetti
    0xB13003D8D80C8C1B, // large confetti
    0x8142241881422418, // zigzag
    0x001825C0001825C0, // wave
    0x0102040818244281, // diagonal brick
    0xFF808080FF080808, // horizontal brick
    0x8854224588142251, // weave
    0xAA55AA55F0F0F0F0, // plaid
    0x0010081000800180, // divot
    0xAA00800080008000, // dotted grid
    0x8000220008002200, // dotted diamond
    0x0384483006020181, // shingle
    0xFF66FF99FF66FF99, // trellis
    0x778998F87789F8F8, // sphere
};
bool hatched(INT style, int x, int y) {
    x &= 7; y &= 7;
    auto percent = [&](int n) {
        int v = 0;
        for (int bit = 4, k = 0; bit; bit >>= 1, k += 2) v |= (((x ^ y) & bit ? 1 : 0) << 1 | (y & bit ? 1 : 0)) << k;
        return v * 100 < n * 64;
    };
    int down = (x - y) & 7, up = (x + y + 1) & 7;
    switch (style) {
        case 0: return y == 0;
        case 1: return x == 0;
        case 2: return down == 0;
        case 3: return up == 0;
        case 4: return x == 0 || y == 0;
        case 5: return down == 0 || up == 0;
        case 6: return percent(4);
        case 7: return percent(10);
        case 8: return percent(19);
        case 9: return percent(25);
        case 10: return percent(32);
        case 11: return percent(41);
        case 12: return percent(50);
        case 13: return percent(60);
        case 14: return percent(70);
        case 15: return percent(75);
        case 16: return percent(82);
        case 17: return percent(91);
        case 18: return (down & 3) == 0;
        case 19: return (up & 3) == 0;
        case 20: return (down & 3) < 2;
        case 21: return (up & 3) < 2;
        case 22: return down < 2 || down == 7;
        case 23: return up < 2 || up == 7;
        case 24: return (x & 3) == 0;
        case 25: return (y & 3) == 0;
        case 26: return x & 1;
        case 27: return y & 1;
        case 28: return (x & 3) < 2;
        case 29: return (y & 3) < 2;
        case 30: return y >= 2 && y < 6 && ((x - y) & 3) == 2;
        case 31: return y >= 2 && y < 6 && ((x + y) & 3) == 1;
        case 32: return y == 0 ? x < 4 : y == 4 && x >= 4;
        case 33: return x == 0 ? y < 4 : x == 4 && y >= 4;
        case 48: return (x & 3) == 0 || (y & 3) == 0;
        case 49: return ((x >> 1) + (y >> 1)) & 1;
        case 50: return !((x >> 2 ^ y >> 2) & 1);
        case 51: return x == y || x + y == 8 || (x == 0 && y == 0);
        case 52: return std::abs(x - 3) + std::abs(y - 3) <= 3;
        default: return style >= 34 && style < 48 && DRAWN[style - 34] >> (63 - 8 * y - x) & 1;
    }
}
struct Hatch : Paint {
    ARGB colors[8][8];
    int ox, oy;
    Hatch(const HatchBrush &b, int ox, int oy) : ox(ox), oy(oy) {
        opaque = b.fore >> 24 == 255 && b.back >> 24 == 255;
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) colors[y][x] = hatched(b.style, x, y) ? b.fore : b.back;
    }
    void row(int x, int y, int n, ARGB *to) override { auto *c = colors[(y - oy) & 7]; for (int i = 0; i < n; i++) to[i] = c[(x + i - ox) & 7]; }
};
struct Texture : Paint {
    Sampler s;
    void row(int x, int y, int n, ARGB *to) override { s.row(x, y, n, to); }
};
struct Line : Paint {
    std::vector<ARGB> colors;
    Xform to;
    bool flip;
    Line(const LineBrush &b, const Xform &m) : colors(1025), to(m.inverse()), flip(b.wrap & 1) {
        opaque = true;
        for (size_t i = 0; i < colors.size(); i++) { colors[i] = b.color(double(i) / 1024, b.from, b.to); opaque &= colors[i] >> 24 == 255; }
    }
    void row(int x, int y, int n, ARGB *out) override {
        double t = to.a * (x + 0.5) + to.c * (y + 0.5) + to.e;
        for (int i = 0; i < n; i++) {
            double v = t + to.a * i + 1e-9, k = std::floor(v);
            v -= k;
            if (flip && std::fmod(std::abs(k), 2) == 1) v = 1 - v;
            out[i] = colors[size_t(v * 1024 + 0.5)];
        }
    }
};
struct FromPath : Paint {
    const PathBrush &b;
    struct Side { Pt a, b; double area; std::array<double, 4> from, to; };
    std::vector<Side> sides;
    Xform back;
    Pt middle;
    RectF box;
    double reach;                       // how far a pixel reaches in the brush's space
    std::vector<ARGB> centre;           // by place, where the colours of the edge don't matter
    bool one = true;                    // whether each place has one side
    size_t last = 0;
    FromPath(const PathBrush &b, const Xform &m) : b(b), back(m.inverse()), middle(pt(b.center)), box(bounds_of(b.path, {})) {
        reach = std::sqrt(std::abs(back.det()));
        auto color = [&](size_t i) { ARGB c = b.around[std::min(i, b.around.size() - 1)]; std::array<double, 4> v; for (size_t k = 0; k < 4; k++) v[k] = c >> 8 * k & 255; return v; };
        auto side = [&](Pt p, Pt q, const std::array<double, 4> &c, const std::array<double, 4> &d) { Pt u = p - middle, v = q - middle; double area = cross(u, v); if (std::abs(area) > 1e-12) sides.push_back({ u, v, area, c, d }); };
        auto &p = b.path.points;
        auto &t = b.path.types;
        for (size_t i = 0; i < p.size();) {
            size_t first = i, e = i + 1;
            while (e < p.size() && (t[e] & PointKind) != PointStart) e++;
            for (i = first + 1; i < e;) {
                if ((t[i] & PointKind) == PointBezier && i + 2 < e) {
                    auto c = color(i - 1), d = color(i + 2);
                    Pt v[4] = { pt(p[i - 1]), pt(p[i]), pt(p[i + 1]), pt(p[i + 2]) }, from = v[0];
                    auto was = c;
                    for (int k = 1; k <= 24; k++) {
                        double s = k / 24.0, u = 1 - s;
                        Pt q = v[0] * (u * u * u) + v[1] * (3 * u * u * s) + v[2] * (3 * u * s * s) + v[3] * (s * s * s);
                        auto now = c;
                        for (size_t j = 0; j < 4; j++) now[j] += (d[j] - c[j]) * s;
                        side(from, q, was, now);
                        from = q; was = now;
                    }
                    i += 3;
                } else { side(pt(p[i - 1]), pt(p[i]), color(i - 1), color(i)); i++; }
            }
            if (!(p[e - 1] == p[first])) side(pt(p[e - 1]), pt(p[first]), color(e - 1), color(first));
            i = e;
        }
        for (auto &s : sides) one &= (s.area > 0) == (sides[0].area > 0);
        double turned = 0;
        for (auto &s : sides) turned += std::atan2(cross(s.a, s.b), dot(s.a, s.b));
        one &= std::abs(turned) < 6.4;
        if (!b.blend.colors.empty()) { centre.resize(1025); for (size_t i = 0; i < 1025; i++) centre[i] = b.color(double(i) / 1024, 0, 0); }
    }
    static bool on(const Side &s, Pt p, double &alpha, double &beta) { alpha = cross(p, s.b) / s.area; beta = cross(s.a, p) / s.area; return alpha >= -1e-9 && beta >= -1e-9; }
    ARGB at(Pt q) {
        if (b.wrap != WrapClamp && box.Width > 0 && box.Height > 0) {
            double x = (q.x - box.X) / box.Width, y = (q.y - box.Y) / box.Height, i = std::floor(x), j = std::floor(y);
            x -= i; y -= j;
            if (b.wrap & 1 && std::fmod(std::abs(i), 2) == 1) x = 1 - x;
            if (b.wrap & 2 && std::fmod(std::abs(j), 2) == 1) y = 1 - y;
            q = { box.X + x * box.Width, box.Y + y * box.Height };
        }
        Pt p = q - middle;
        double alpha = 0, beta = 0;
        const Side *s = nullptr;
        if (one) {
            if (last < sides.size() && on(sides[last], p, alpha, beta)) s = &sides[last];
            else for (size_t i = 0; i < sides.size(); i++) if (on(sides[i], p, alpha, beta)) { s = &sides[last = i]; break; }
        } else {
            double u = 0, v = 0;
            for (auto &x : sides) if (on(x, p, u, v) && (!s || u + v <= 1 || u + v < alpha + beta)) { s = &x; alpha = u; beta = v; }
        }
        if (!s) return 0;
        double far = alpha + beta;
        if (far > 1) { if (length(p) * (1 - 1 / far) > reach * 1.5) return 0; }
        double place = std::clamp(1 - far, 0.0, 1.0);
        if (b.focus_x > 0 || b.focus_y > 0) {
            double n = length(p), f = 0;
            if (n > 0 && b.focus_x > 0 && b.focus_y > 0) f = n / std::hypot(p.x / b.focus_x, p.y / b.focus_y);
            place = f >= 1 ? 1 : std::min(1.0, place / (1 - f));
        }
        if (!centre.empty()) return centre[size_t(place * 1024 + 0.5)];
        double r = far > 1e-12 ? std::clamp(beta / far, 0.0, 1.0) : 0;
        ARGB edge = 0;
        for (size_t k = 0; k < 4; k++) edge |= uint32_t(byte(s->from[k] + (s->to[k] - s->from[k]) * r)) << 8 * k;
        return b.color(place, edge, b.middle);
    }
    void row(int x, int y, int n, ARGB *to) override { for (int i = 0; i < n; i++) to[i] = at(back({ x + i + 0.5, y + 0.5 })); }
};
}
std::unique_ptr<Paint> solid_paint(ARGB c) { return std::make_unique<Solid>(c); }
std::unique_ptr<Paint> paint_of(const Brush &b, const Graphics &g, const Box &) {
    switch (b.kind) {
        case BrushSolid: return solid_paint(static_cast<const SolidBrush &>(b).color);
        case BrushHatch: return std::make_unique<Hatch>(static_cast<const HatchBrush &>(b), g.s.origin_x, g.s.origin_y);
        case BrushTexture: {
            auto &t = static_cast<const TextureBrush &>(b);
            Xform m = then(t.m, g.device());
            if (!t.pixels || !m.invertible()) break;
            auto p = std::make_unique<Texture>();
            p->s.image = t.pixels; p->s.wrap = t.wrap; p->s.mode = g.s.interpolation; p->s.half = g.shift() == 0;
            p->s.to = m.inverse();
            p->s.prepare();
            p->opaque = t.pixels->opaque && t.wrap != WrapClamp;
            return p;
        }
        case BrushLinearGradient: {
            auto &l = static_cast<const LineBrush &>(b);
            Xform m = then(then(l.start, l.m), g.device());
            if (!m.invertible()) break;
            return std::make_unique<Line>(l, m);
        }
        case BrushPathGradient: {
            auto &l = static_cast<const PathBrush &>(b);
            Xform m = then(l.m, g.device());
            if (!m.invertible()) break;
            return std::make_unique<FromPath>(l, m);
        }
    }
    return solid_paint(0);
}

// The flat API.
template <class T> static T *as(Brush *b, INT kind) { return good(b) && b->kind == kind ? static_cast<T *>(b) : nullptr; }
#define TAKE(type, kind) auto *b = as<type>(brush, kind); NEED(b)
GDIP(GdipCloneBrush, Brush *b, mbi::out<Brush *> out) { NEED(good(b) && out); *out = b->clone(); return Ok; }
GDIP(GdipDeleteBrush, Brush *b) { NEED(good(b)); delete b; return Ok; }
GDIP(GdipGetBrushType, Brush *b, INT *out) { NEED(good(b) && out); *out = b->kind; return Ok; }
GDIP(GdipCreateSolidFill, ARGB color, mbi::out<Brush *> out) { NEED(out); *out = new SolidBrush(color); return Ok; }
GDIP(GdipSetSolidFillColor, Brush *brush, ARGB color) { TAKE(SolidBrush, BrushSolid); b->color = color; return Ok; }
GDIP(GdipGetSolidFillColor, Brush *brush, ARGB *out) { TAKE(SolidBrush, BrushSolid); NEED(out); *out = b->color; return Ok; }
GDIP(GdipCreateHatchBrush, INT style, ARGB fore, ARGB back, mbi::out<Brush *> out) { NEED(out && style >= 0 && style < 53); *out = new HatchBrush(style, fore, back); return Ok; }
GDIP(GdipGetHatchStyle, Brush *brush, INT *out) { TAKE(HatchBrush, BrushHatch); NEED(out); *out = b->style; return Ok; }
GDIP(GdipGetHatchForegroundColor, Brush *brush, ARGB *out) { TAKE(HatchBrush, BrushHatch); NEED(out); *out = b->fore; return Ok; }
GDIP(GdipGetHatchBackgroundColor, Brush *brush, ARGB *out) { TAKE(HatchBrush, BrushHatch); NEED(out); *out = b->back; return Ok; }

static Status texture(Image *image, INT wrap, const RectF *part, const ImageAttributes *a, Brush **out) {
    NEED(good(image) && out && wrap >= 0 && wrap <= 4 && (!a || good(a)));
    auto made = std::make_unique<TextureBrush>();
    auto p = std::make_shared<Pixels>();
    if (auto *b = bitmap_of(image)) {
        Box box{ 0, 0, b->w, b->h };
        if (part) {
            Box q{ int(part->X), int(part->Y), int(part->X) + int(part->Width), int(part->Y) + int(part->Height) };
            if (q.empty() || q.l < 0 || q.t < 0 || q.r > b->w || q.b > b->h) return OutOfMemory;
            box = q;
        }
        std::lock_guard g(b->lock);
        *p = b->pixels(box);
        made->image = std::make_shared<Bitmap>(box.w(), box.h(), b->format & FormatIndexed ? INT(FormatPARGB) : b->format, false);
        made->image->dpi_x = b->dpi_x; made->image->dpi_y = b->dpi_y;
        made->image->set(*p);
    } else {
        auto *f = metafile_of(image);
        int w = std::clamp(int(std::ceil(f->bounds.Width)), 1, 4096), h = std::clamp(int(std::ceil(f->bounds.Height)), 1, 4096);
        *p = rendered(*f, w, h);
        made->image = std::make_shared<Bitmap>(w, h, FormatPARGB, false);
        made->image->set(*p);
    }
    if (a && a->changes(2)) { a->apply(2, p->at.data(), p->at.size()); p->opaque = false; }
    made->pixels = p;
    made->wrap = wrap;
    *out = made.release();
    return Ok;
}
GDIP(GdipCreateTexture, Image *i, INT wrap, mbi::out<Brush *> out) { return texture(i, wrap, nullptr, nullptr, out); }
GDIP(GdipCreateTexture2, Image *i, INT wrap, REAL x, REAL y, REAL w, REAL h, mbi::out<Brush *> out) { RectF r{ x, y, w, h }; return texture(i, wrap, &r, nullptr, out); }
GDIP(GdipCreateTexture2I, Image *i, INT wrap, INT x, INT y, INT w, INT h, mbi::out<Brush *> out) { RectF r{ REAL(x), REAL(y), REAL(w), REAL(h) }; return texture(i, wrap, &r, nullptr, out); }
GDIP(GdipCreateTextureIA, Image *i, const ImageAttributes *a, REAL x, REAL y, REAL w, REAL h, mbi::out<Brush *> out) { NEED(!a || good(a)); RectF r{ x, y, w, h }; return texture(i, a ? a->wrap : INT(WrapTile), &r, a, out); }
GDIP(GdipCreateTextureIAI, Image *i, const ImageAttributes *a, INT x, INT y, INT w, INT h, mbi::out<Brush *> out) { NEED(!a || good(a)); RectF r{ REAL(x), REAL(y), REAL(w), REAL(h) }; return texture(i, a ? a->wrap : INT(WrapTile), &r, a, out); }
GDIP(GdipSetTextureWrapMode, Brush *brush, INT wrap) { TAKE(TextureBrush, BrushTexture); NEED(wrap >= 0 && wrap <= 4); b->wrap = wrap; return Ok; }
GDIP(GdipGetTextureWrapMode, Brush *brush, INT *out) { TAKE(TextureBrush, BrushTexture); NEED(out); *out = b->wrap; return Ok; }
GDIP(GdipGetTextureImage, Brush *brush, mbi::out<Image *> out) {
    TAKE(TextureBrush, BrushTexture); NEED(out);
    auto *copy = new Bitmap(b->image->w, b->image->h, b->image->format, false);
    copy->dpi_x = b->image->dpi_x; copy->dpi_y = b->image->dpi_y;
    memcpy(copy->bits, b->image->bits, size_t(copy->stride) * size_t(copy->h));
    *out = copy;
    return Ok;
}

// Each kind's transform has the same seven functions.
#define TRANSFORMS(Name, type, kind) \
    GDIP(GdipGet##Name##Transform, Brush *brush, Matrix *m) { TAKE(type, kind); NEED(good(m)); m->m = b->m; return Ok; } \
    GDIP(GdipSet##Name##Transform, Brush *brush, const Matrix *m) { TAKE(type, kind); NEED(good(m) && m->m.invertible()); b->m = m->m; return Ok; } \
    GDIP(GdipReset##Name##Transform, Brush *brush) { TAKE(type, kind); b->m = {}; return Ok; } \
    GDIP(GdipMultiply##Name##Transform, Brush *brush, const Matrix *m, INT order) { TAKE(type, kind); if (!m) return Ok; NEED(good(m) && m->m.invertible()); put(b->m, m->m, order); return Ok; } \
    GDIP(GdipTranslate##Name##Transform, Brush *brush, REAL x, REAL y, INT order) { TAKE(type, kind); put(b->m, moved(x, y), order); return Ok; } \
    GDIP(GdipScale##Name##Transform, Brush *brush, REAL x, REAL y, INT order) { TAKE(type, kind); put(b->m, scaled(x, y), order); return Ok; } \
    GDIP(GdipRotate##Name##Transform, Brush *brush, REAL angle, INT order) { TAKE(type, kind); put(b->m, turned(angle), order); return Ok; }
TRANSFORMS(Texture, TextureBrush, BrushTexture)
TRANSFORMS(Line, LineBrush, BrushLinearGradient)
TRANSFORMS(PathGradient, PathBrush, BrushPathGradient)

static Status line_brush(PointF p, PointF q, ARGB from, ARGB to, INT wrap, Brush **out) {
    NEED(out && wrap >= 0 && wrap < WrapClamp);
    Pt a = pt(p), v = pt(q) - a;
    if (v.x == 0 && v.y == 0) return OutOfMemory;
    auto *b = new LineBrush;
    b->from = from; b->to = to; b->wrap = wrap;
    b->start = { v.x, v.y, -v.y, v.x, a.x, a.y };
    b->rect = { std::min(p.X, q.X), std::min(p.Y, q.Y), std::abs(q.X - p.X), std::abs(q.Y - p.Y) };
    // The rectangle of a line that is upright or level is a square about it.
    if (b->rect.Width == 0) { b->rect.Width = b->rect.Height; b->rect.X -= b->rect.Width / 2; }
    if (b->rect.Height == 0) { b->rect.Height = b->rect.Width; b->rect.Y -= b->rect.Height / 2; }
    *out = b;
    return Ok;
}
static Status line_brush(const RectF &r, ARGB from, ARGB to, double angle, bool scaled_too, INT wrap, Brush **out) {
    NEED(out && wrap >= 0 && wrap < WrapClamp);
    if (r.Width == 0 || r.Height == 0) return OutOfMemory;
    auto *b = new LineBrush;
    b->from = from; b->to = to; b->wrap = wrap; b->rect = r;
    // The line goes in the angle's direction between the two corners that are farthest that way. With `scaled_too`
    // the angle is that in a square, which then becomes the rectangle.
    double w = scaled_too ? 1 : r.Width, h = scaled_too ? 1 : r.Height;
    Xform t = turned(angle);
    Pt d{ t.a, t.b }, n{ -t.b, t.a };
    double lo = INFINITY, hi = -INFINITY, side = INFINITY, other = -INFINITY;
    for (Pt c : { Pt{ 0, 0 }, Pt{ w, 0 }, Pt{ 0, h }, Pt{ w, h } }) { lo = std::min(lo, dot(c, d)); hi = std::max(hi, dot(c, d)); side = std::min(side, dot(c, n)); other = std::max(other, dot(c, n)); }
    Pt o = d * lo + n * side, u = d * (hi - lo), v = n * (other - side);
    b->start = then(Xform{ u.x, u.y, v.x, v.y, o.x, o.y }, scaled_too ? Xform{ r.Width, 0, 0, r.Height, r.X, r.Y } : moved(r.X, r.Y));
    *out = b;
    return Ok;
}
static constexpr double MODES[] = { 0, 90, 45, 135 };
GDIP(GdipCreateLineBrush, const PointF *p, const PointF *q, ARGB from, ARGB to, INT wrap, mbi::out<Brush *> out) { NEED(p && q); return line_brush(*p, *q, from, to, wrap, out); }
GDIP(GdipCreateLineBrushI, const PointI *p, const PointI *q, ARGB from, ARGB to, INT wrap, mbi::out<Brush *> out) { NEED(p && q); return line_brush(PointF{ REAL(p->X), REAL(p->Y) }, PointF{ REAL(q->X), REAL(q->Y) }, from, to, wrap, out); }
GDIP(GdipCreateLineBrushFromRect, const RectF *r, ARGB from, ARGB to, INT mode, INT wrap, mbi::out<Brush *> out) { NEED(r && mode >= 0 && mode < 4); return line_brush(*r, from, to, MODES[mode], true, wrap, out); }
GDIP(GdipCreateLineBrushFromRectI, const RectI *r, ARGB from, ARGB to, INT mode, INT wrap, mbi::out<Brush *> out) { NEED(r && mode >= 0 && mode < 4); return line_brush(real(*r), from, to, MODES[mode], true, wrap, out); }
GDIP(GdipCreateLineBrushFromRectWithAngle, const RectF *r, ARGB from, ARGB to, REAL angle, BOOL scalable, INT wrap, mbi::out<Brush *> out) { NEED(r); return line_brush(*r, from, to, angle, scalable, wrap, out); }
GDIP(GdipCreateLineBrushFromRectWithAngleI, const RectI *r, ARGB from, ARGB to, REAL angle, BOOL scalable, INT wrap, mbi::out<Brush *> out) { NEED(r); return line_brush(real(*r), from, to, angle, scalable, wrap, out); }
GDIP(GdipSetLineColors, Brush *brush, ARGB from, ARGB to) { TAKE(LineBrush, BrushLinearGradient); b->from = from; b->to = to; return Ok; }
GDIP(GdipGetLineColors, Brush *brush, ARGB *out) { TAKE(LineBrush, BrushLinearGradient); NEED(out); out[0] = b->from; out[1] = b->to; return Ok; }
GDIP(GdipGetLineRect, Brush *brush, RectF *out) { TAKE(LineBrush, BrushLinearGradient); NEED(out); *out = b->rect; return Ok; }
GDIP(GdipGetLineRectI, Brush *brush, RectI *out) { TAKE(LineBrush, BrushLinearGradient); NEED(out); *out = { whole(b->rect.X), whole(b->rect.Y), whole(b->rect.Width), whole(b->rect.Height) }; return Ok; }
GDIP(GdipSetLineWrapMode, Brush *brush, INT wrap) { TAKE(LineBrush, BrushLinearGradient); NEED(wrap >= 0 && wrap < WrapClamp); b->wrap = wrap; return Ok; }

// What both gradients have: the blend, the colours in it, the gamma and the wrap mode.
static Status get_blend(const GradientBrush &b, REAL *factors, REAL *positions, INT n) {
    NEED(factors && positions && n > 0);
    if (!b.blend.colors.empty()) return WrongState;
    if (size_t(n) < b.blend.factors.size()) return InsufficientBuffer;
    std::copy(b.blend.factors.begin(), b.blend.factors.end(), factors);
    std::copy(b.blend.positions.begin(), b.blend.positions.end(), positions);
    return Ok;
}
static bool in_order(const REAL *p, INT n) { if (n > 1 && (p[0] != 0 || p[n - 1] != 1)) return false; for (INT i = 1; i < n; i++) if (p[i] < p[i - 1]) return false; return true; }
static Status set_blend(GradientBrush &b, const REAL *factors, const REAL *positions, INT n) {
    NEED(factors && positions && n > 0 && in_order(positions, n));
    b.blend = {};
    b.blend.factors.assign(factors, factors + n);
    b.blend.positions.assign(positions, positions + n);
    return Ok;
}
static Status get_preset(const GradientBrush &b, ARGB *colors, REAL *positions, INT n) {
    NEED(colors && positions && n > 1);
    if (b.blend.colors.empty()) return GenericError;
    if (size_t(n) < b.blend.colors.size()) return InsufficientBuffer;
    std::copy(b.blend.colors.begin(), b.blend.colors.end(), colors);
    std::copy(b.blend.stops.begin(), b.blend.stops.end(), positions);
    return Ok;
}
static Status set_preset(GradientBrush &b, const ARGB *colors, const REAL *positions, INT n) {
    NEED(colors && positions && n > 1 && in_order(positions, n));
    b.blend.colors.assign(colors, colors + n);
    b.blend.stops.assign(positions, positions + n);
    return Ok;
}
static Status bell(GradientBrush &b, REAL focus, REAL scale) {
    NEED(focus >= 0 && focus <= 1 && scale >= 0 && scale <= 1);
    b.blend = {};
    b.blend.factors.clear(); b.blend.positions.clear();
    // The sum of a normal curve, from two and a half deviations below its middle to as many above.
    auto part = [](double t) { constexpr double Z = 2.5; static const double lo = std::erf(-Z / std::sqrt(2.0)), hi = -lo; return (std::erf((2 * t - 1) * Z / std::sqrt(2.0)) - lo) / (hi - lo); };
    if (focus > 0) for (int i = 0; i < 256; i++) { b.blend.positions.push_back(REAL(focus * i / 255)); b.blend.factors.push_back(REAL(scale * part(i / 255.0))); }
    if (focus < 1) for (int i = focus > 0 ? 1 : 0; i < 256; i++) { b.blend.positions.push_back(REAL(focus + (1 - focus) * i / 255)); b.blend.factors.push_back(REAL(scale * part(1 - i / 255.0))); }
    return Ok;
}
static Status triangle(GradientBrush &b, REAL focus, REAL scale) {
    NEED(focus >= 0 && focus <= 1 && scale >= 0 && scale <= 1);
    b.blend = {};
    if (focus == 0) { b.blend.factors = { scale, 0 }; b.blend.positions = { 0, 1 }; }
    else if (focus == 1) { b.blend.factors = { 0, scale }; b.blend.positions = { 0, 1 }; }
    else { b.blend.factors = { 0, scale, 0 }; b.blend.positions = { 0, focus, 1 }; }
    return Ok;
}
#define GRADIENTS(Name, type, kind) \
    GDIP(GdipSet##Name##GammaCorrection, Brush *brush, BOOL on) { TAKE(type, kind); b->gamma = on; return Ok; } \
    GDIP(GdipGet##Name##GammaCorrection, Brush *brush, BOOL *out) { TAKE(type, kind); NEED(out); *out = b->gamma; return Ok; } \
    GDIP(GdipGet##Name##BlendCount, Brush *brush, INT *out) { TAKE(type, kind); NEED(out); *out = INT(b->blend.factors.size()); return Ok; } \
    GDIP(GdipGet##Name##Blend, Brush *brush, REAL *factors, REAL *positions, INT n) { TAKE(type, kind); return get_blend(*b, factors, positions, n); } \
    GDIP(GdipSet##Name##Blend, Brush *brush, const REAL *factors, const REAL *positions, INT n) { TAKE(type, kind); return set_blend(*b, factors, positions, n); } \
    GDIP(GdipGet##Name##PresetBlendCount, Brush *brush, INT *out) { TAKE(type, kind); NEED(out); *out = INT(b->blend.colors.size()); return Ok; } \
    GDIP(GdipGet##Name##PresetBlend, Brush *brush, ARGB *colors, REAL *positions, INT n) { TAKE(type, kind); return get_preset(*b, colors, positions, n); } \
    GDIP(GdipSet##Name##PresetBlend, Brush *brush, const ARGB *colors, const REAL *positions, INT n) { TAKE(type, kind); return set_preset(*b, colors, positions, n); } \
    GDIP(GdipSet##Name##SigmaBlend, Brush *brush, REAL focus, REAL scale) { TAKE(type, kind); return bell(*b, focus, scale); } \
    GDIP(GdipSet##Name##LinearBlend, Brush *brush, REAL focus, REAL scale) { TAKE(type, kind); return triangle(*b, focus, scale); } \
    GDIP(GdipGet##Name##WrapMode, Brush *brush, INT *out) { TAKE(type, kind); NEED(out); *out = b->wrap; return Ok; }
GRADIENTS(Line, LineBrush, BrushLinearGradient)
GRADIENTS(PathGradient, PathBrush, BrushPathGradient)

static Status path_brush(Path p, INT wrap, Brush **out) {
    auto b = std::make_unique<PathBrush>();
    b->wrap = wrap;
    double x = 0, y = 0, n = 0;
    // The middle is that of the points, one that closes the figure not counted twice.
    size_t count = p.points.size();
    if (count > 1 && p.points[0] == p.points[count - 1]) count--;
    for (size_t i = 0; i < count; i++) { x += p.points[i].X; y += p.points[i].Y; n++; }
    b->center = { REAL(x / n), REAL(y / n) };
    b->path = std::move(p);
    *out = b.release();
    return Ok;
}
static Status path_brush(const PointF *p, INT n, INT wrap, Brush **out) {
    NEED(p && out && wrap >= 0 && wrap <= 4);
    if (n < 2) return OutOfMemory;
    Path path;
    path.polygon(p, size_t(n));
    return path_brush(path, wrap, out);
}
GDIP(GdipCreatePathGradient, const PointF *p, INT n, INT wrap, mbi::out<Brush *> out) { return path_brush(p, n, wrap, out); }
GDIP(GdipCreatePathGradientI, const PointI *p, INT n, INT wrap, mbi::out<Brush *> out) { NEED(p); return path_brush(real(p, n).data(), n, wrap, out); }
GDIP(GdipCreatePathGradientFromPath, const Path *p, mbi::out<Brush *> out) { NEED(good(p) && out); if (p->points.size() < 2) return OutOfMemory; return path_brush(*p, WrapClamp, out); }
GDIP(GdipGetPathGradientCenterColor, Brush *brush, ARGB *out) { TAKE(PathBrush, BrushPathGradient); NEED(out); *out = b->middle; return Ok; }
GDIP(GdipSetPathGradientCenterColor, Brush *brush, ARGB color) { TAKE(PathBrush, BrushPathGradient); b->middle = color; return Ok; }
GDIP(GdipGetPathGradientSurroundColorsWithCount, Brush *brush, ARGB *out, INT *n) {
    TAKE(PathBrush, BrushPathGradient); NEED(out && n);
    if (size_t(*n) < b->path.points.size()) return InvalidParameter;
    size_t count = b->around.size();
    for (size_t i = 0; i < b->path.points.size(); i++) out[i] = b->around[std::min(i, count - 1)];
    *n = INT(count);
    return Ok;
}
GDIP(GdipSetPathGradientSurroundColorsWithCount, Brush *brush, const ARGB *colors, INT *n) {
    TAKE(PathBrush, BrushPathGradient); NEED(colors && n && *n > 0 && size_t(*n) <= b->path.points.size());
    b->around.assign(colors, colors + *n);
    if (std::all_of(b->around.begin(), b->around.end(), [&](ARGB c) { return c == b->around[0]; })) b->around.resize(1);
    return Ok;
}
GDIP(GdipGetPathGradientPath, Brush *brush, Path *out) { TAKE(PathBrush, BrushPathGradient); NEED(good(out)); *out = b->path; return Ok; }
GDIP(GdipSetPathGradientPath, Brush *brush, const Path *p) { TAKE(PathBrush, BrushPathGradient); NEED(good(p) && p->points.size() > 1); b->path = *p; return Ok; }
GDIP(GdipGetPathGradientCenterPoint, Brush *brush, PointF *out) { TAKE(PathBrush, BrushPathGradient); NEED(out); *out = b->center; return Ok; }
GDIP(GdipGetPathGradientCenterPointI, Brush *brush, PointI *out) { TAKE(PathBrush, BrushPathGradient); NEED(out); *out = { whole(b->center.X), whole(b->center.Y) }; return Ok; }
GDIP(GdipSetPathGradientCenterPoint, Brush *brush, const PointF *p) { TAKE(PathBrush, BrushPathGradient); NEED(p); b->center = *p; return Ok; }
GDIP(GdipSetPathGradientCenterPointI, Brush *brush, const PointI *p) { TAKE(PathBrush, BrushPathGradient); NEED(p); b->center = { REAL(p->X), REAL(p->Y) }; return Ok; }
GDIP(GdipGetPathGradientRect, Brush *brush, RectF *out) { TAKE(PathBrush, BrushPathGradient); NEED(out); *out = bounds_of(b->path, {}); return Ok; }
GDIP(GdipGetPathGradientRectI, Brush *brush, RectI *out) { TAKE(PathBrush, BrushPathGradient); NEED(out); RectF r = bounds_of(b->path, {}); *out = { whole(r.X), whole(r.Y), whole(r.Width), whole(r.Height) }; return Ok; }
GDIP(GdipGetPathGradientPointCount, Brush *brush, INT *out) { TAKE(PathBrush, BrushPathGradient); NEED(out); *out = INT(b->path.points.size()); return Ok; }
GDIP(GdipGetPathGradientSurroundColorCount, Brush *brush, INT *out) { TAKE(PathBrush, BrushPathGradient); NEED(out); *out = INT(b->path.points.size()); return Ok; }
GDIP(GdipSetPathGradientWrapMode, Brush *brush, INT wrap) { TAKE(PathBrush, BrushPathGradient); NEED(wrap >= 0 && wrap <= 4); b->wrap = wrap; return Ok; }
GDIP(GdipGetPathGradientFocusScales, Brush *brush, REAL *x, REAL *y) { TAKE(PathBrush, BrushPathGradient); NEED(x && y); *x = b->focus_x; *y = b->focus_y; return Ok; }
GDIP(GdipSetPathGradientFocusScales, Brush *brush, REAL x, REAL y) { TAKE(PathBrush, BrushPathGradient); b->focus_x = x; b->focus_y = y; return Ok; }
