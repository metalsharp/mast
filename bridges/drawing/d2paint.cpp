// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Drawing into pixels with Core Graphics. Paths are turned into the space of the pixels, y down, before anything is
// done with them. Solid colors are filled by Core Graphics; what another brush has is worked out for each pixel that a
// path touches, and drawn as a picture inside the path.
#include "d2.hpp"
#include <algorithm>
#include <cmath>

namespace d2 {

Box Box::of(CGRect r) {
    if (CGRectIsNull(r) || !(r.size.width >= 0 && r.size.height >= 0)) return {};
    auto in = [](double v) { return int(std::clamp(v, double(-FAR), double(FAR))); };
    return { in(floor(r.origin.x + 1e-5)), in(floor(r.origin.y + 1e-5)), in(ceil(CGRectGetMaxX(r) - 1e-5)), in(ceil(CGRectGetMaxY(r) - 1e-5)) };
}
std::shared_ptr<const Raster> raster_of(std::shared_ptr<const Picture> p) {
    struct Kept { Raster r; std::shared_ptr<const Picture> p; };
    auto k = std::make_shared<Kept>();
    k->p = p;
    k->r.width = UINT(p->box.width()); k->r.height = UINT(p->box.height()); k->r.format = 2; k->r.stride = size_t(p->box.width()) * 16;
    k->r.at = reinterpret_cast<uint8_t *>(const_cast<float4 *>(p->px.data()));
    return std::shared_ptr<const Raster>(k, &k->r);
}

static bool upright(const CGAffineTransform &t) { return (fabs(t.b) < 1e-9 && fabs(t.c) < 1e-9) || (fabs(t.a) < 1e-9 && fabs(t.d) < 1e-9); }
static CF<CGPathRef> path_of(CGRect r, const CGAffineTransform &by) { return CF<CGPathRef>(CGPathCreateWithRect(r, &by)); }
static bool whole(CGPathRef p, CGRect *out) {           // a rectangle at whole pixels
    if (!CGPathIsRect(p, out)) return false;
    auto even = [](double v) { return fabs(v - round(v)) < 1e-4; };
    return even(out->origin.x) && even(out->origin.y) && even(out->size.width) && even(out->size.height);
}
static CF<CGImageRef> image_of(const Raster &r, const Box &part) {
    CF<CGContextRef> c = const_cast<Raster &>(r).context();
    if (!c || r.format == 65) return {};
    size_t bits = CGBitmapContextGetBitsPerPixel(c);
    CF<CGDataProviderRef> data = CGDataProviderCreateWithData(nullptr, r.at + size_t(part.y0) * r.stride + size_t(part.x0) * bits / 8, r.stride * size_t(part.height()) - size_t(part.x0) * bits / 8, nullptr);
    return CF<CGImageRef>(CGImageCreate(size_t(part.width()), size_t(part.height()), CGBitmapContextGetBitsPerComponent(c), bits, r.stride, CGBitmapContextGetColorSpace(c), CGBitmapContextGetBitmapInfo(c), data, nullptr, false, kCGRenderingIntentDefault));
}
static void put_image(CGContextRef c, CGImageRef i, int x, int y, CGBlendMode mode) {
    CGContextSaveGState(c);
    CGContextSetBlendMode(c, mode);
    CGContextSetInterpolationQuality(c, kCGInterpolationNone);
    double w = double(CGImageGetWidth(i)), h = double(CGImageGetHeight(i));
    CGContextTranslateCTM(c, x, y + h);
    CGContextScaleCTM(c, 1, -1);
    CGContextDrawImage(c, CGRectMake(0, 0, w, h), i);
    CGContextRestoreGState(c);
}
static CGBlendMode cg_blend(UINT primitive) { return primitive == 1 ? kCGBlendModeCopy : primitive == 3 ? kCGBlendModePlusLighter : kCGBlendModeNormal; }

Painter::Level Painter::level(std::shared_ptr<Raster> r, int x, int y) {
    Level l{ r, r->context(), x, y };
    if (l.cg) {
        CGContextTranslateCTM(l.cg, 0, double(r->height));
        CGContextScaleCTM(l.cg, 1, -1);
        CGContextTranslateCTM(l.cg, -x, -y);
        CGContextSetAllowsFontSmoothing(l.cg, false);
        CGContextSetShouldSmoothFonts(l.cg, false);
        CGContextSetShouldSubpixelPositionFonts(l.cg, true);
        CGContextSetShouldSubpixelQuantizeFonts(l.cg, false);
    }
    return l;
}
Painter::Painter(std::shared_ptr<Raster> r, const CGAffineTransform &base, int x, int y) : base(base), measuring(!r) {
    if (measuring) { clip = Box::all(); edge = CGRectInfinite; return; }
    clip = { x, y, x + int(r->width), y + int(r->height) };
    edge = clip.rect();
    now = level(std::move(r), x, y);
}
Painter::~Painter() { while (!stack.empty()) stack.back().layer ? pop_layer() : pop_clip(); }
CGAffineTransform Painter::matrix() const {
    CGAffineTransform t = world;
    if (pixels) t = CGAffineTransformConcat(t, CGAffineTransformMakeScale(1 / dpi.x, 1 / dpi.y));
    return CGAffineTransformConcat(t, base);
}
Box Painter::room() const { return clip; }
bool Painter::wide() const { return now.raster && (now.raster->format == 2 || now.raster->format == 10); }
std::shared_ptr<Raster> Painter::like(const Box &b) const { return std::make_shared<Raster>(UINT(b.width()), UINT(b.height()), wide() ? 2 : 87, 1); }
bool Painter::measure(CGRect r) {
    if (!measuring) return false;
    if (!CGRectIsNull(r)) { r = CGRectIntersection(r, edge); if (!CGRectIsNull(r) && r.size.width > 0 && r.size.height > 0) seen = CGRectUnion(seen, r); }
    return true;
}
void Painter::put(const std::shared_ptr<Raster> &r, int x, int y, CGBlendMode mode) { if (CF<CGImageRef> i = image_of(*r, { 0, 0, int(r->width), int(r->height) })) put_image(now.cg, i, x, y, mode); }
// Blends that Core Graphics hasn't: of a picture whose shape is already in it. 2 the least, 4 the most, 12 a mask that inverts.
void Painter::merge(const Raster &r, int x, int y, UINT how) {
    Box b = Box{ x, y, x + int(r.width), y + int(r.height) }.with(clip);
    std::vector<float4> s(size_t(b.width())), d(s.size());
    for (int v = b.y0; v < b.y1; v++) {
        r.row(b.x0 - x, v - y, s.size(), s.data());
        now.raster->row(b.x0 - now.x, v - now.y, d.size(), d.data());
        for (size_t i = 0; i < s.size(); i++) {
            float4 a = s[i], o = d[i];
            if (how == 2) o = simd_min(a + (1 - a.w), o);
            else if (how == 4) o = simd_max(a, o);
            else { float w = o.w; o = a * (1 - o) + o * (1 - a); o.w = w; }
            d[i] = o;
        }
        now.raster->put(b.x0 - now.x, v - now.y, d.size(), d.data());
    }
}

HRESULT Painter::paint(CGPathRef path, bool even, float4 c) {
    if (!path || CGPathIsEmpty(path) || measure(CGPathGetPathBoundingBox(path)) || clip.empty()) return S_OK;
    if (primitive == 2 || primitive == 4) {
        struct One final : Sampler { float4 v; void row(int, int, size_t n, float4 *out) const override { std::fill_n(out, n, v); } } one;
        one.v = float4{ c.x * c.w, c.y * c.w, c.z * c.w, c.w };
        return paint(path, even, one, smooth);
    }
    if (!wide()) c = simd_clamp(c, float4(0.0f), float4(1.0f));
    CGFloat parts[] = { double(c.x), double(c.y), double(c.z), double(c.w) };
    CF<CGColorRef> color = CGColorCreate(color_space(wide()), parts);
    CGContextRef g = now.cg;
    if (!g) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    CGContextSaveGState(g);
    CGContextSetShouldAntialias(g, smooth);
    CGContextSetBlendMode(g, cg_blend(primitive));
    CGContextSetFillColorWithColor(g, color);
    CGContextAddPath(g, path);
    if (even) CGContextEOFillPath(g); else CGContextFillPath(g);
    CGContextRestoreGState(g);
    return S_OK;
}
HRESULT Painter::paint(CGPathRef path, bool even, const Sampler &s, bool edges) {
    if (!path || CGPathIsEmpty(path)) return S_OK;
    CGRect around = CGPathGetPathBoundingBox(path);
    if (measure(around)) return S_OK;
    Box b = Box::of(around).with(clip);
    if (b.empty()) return S_OK;
    if (!now.cg) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    auto r = like(b);
    in_parts(size_t(b.height()), 16, [&](size_t from, size_t to) {
        std::vector<float4> line(size_t(b.width()));
        for (size_t y = from; y < to; y++) { s.row(b.x0, b.y0 + int(y), line.size(), line.data()); r->put(0, int(y), line.size(), line.data()); }
    });
    CGRect plain;
    bool all = whole(path, &plain);
    bool special = primitive == 2 || primitive == 4;
    if (special && !all) {
        // The shape goes into the picture first.
        auto shaped = like(b);
        Level l = level(shaped, b.x0, b.y0);
        CGContextSetShouldAntialias(l.cg, edges);
        CGContextAddPath(l.cg, path);
        if (even) CGContextEOClip(l.cg); else CGContextClip(l.cg);
        put_image(l.cg, image_of(*r, { 0, 0, b.width(), b.height() }), b.x0, b.y0, kCGBlendModeNormal);
        r = shaped;
    }
    if (special) { merge(*r, b.x0, b.y0, primitive); return S_OK; }
    CGContextSaveGState(now.cg);
    CGContextSetShouldAntialias(now.cg, edges);
    if (!all) { CGContextAddPath(now.cg, path); if (even) CGContextEOClip(now.cg); else CGContextClip(now.cg); }
    put(r, b.x0, b.y0, cg_blend(primitive));
    CGContextRestoreGState(now.cg);
    return S_OK;
}
HRESULT Painter::paint(CGPathRef path, bool even, ID2D1Brush *brush, ID2D1Brush *opacity) {
    Held<BrushCore> b(brush), o(opacity);
    if (!b || (opacity && !o)) return D2DERR_WRONG_FACTORY;
    if (!path || CGPathIsEmpty(path)) return S_OK;
    if (measure(CGPathGetPathBoundingBox(path))) return S_OK;
    float4 c;
    if (!o && b->solid(c)) return paint(path, even, c);
    Box where = Box::of(CGPathGetPathBoundingBox(path)).with(clip);
    if (where.empty()) return S_OK;
    SamplerPtr s = b->sampler(matrix(), where);
    if (o) s = of_product(std::move(s), o->sampler(matrix(), where));
    return s ? paint(path, even, *s, smooth) : S_OK;
}

HRESULT Painter::raster(std::shared_ptr<const Raster> r, const Map &from_pixels, const Between &how, CGPathRef where, float opacity, const float4 *tint) {
    if (!r || CGPathIsEmpty(where) || !(opacity > 0)) return S_OK;
    CGRect around = CGPathGetPathBoundingBox(where);
    if (measure(around)) return S_OK;
    Box b = Box::of(around).with(clip);
    if (b.empty()) return S_OK;
    Between h = how;
    h.map = from_pixels;
    auto near = [](double v, double to) { return fabs(v - to) < 1e-6; };
    // Moved by whole pixels alone: the pixels themselves.
    if (from_pixels.plain() && near(from_pixels.a, 1) && near(from_pixels.e, 1) && near(from_pixels.b, 0) && near(from_pixels.d, 0) && fabs(from_pixels.c - round(from_pixels.c)) < 1e-4 && fabs(from_pixels.f - round(from_pixels.f)) < 1e-4
        && !tint && now.cg && (primitive < 2 || primitive == 3) && r->format != 65 && fabs(from_pixels.c) < 1e6 && fabs(from_pixels.f) < 1e6) {
        int dx = int(round(from_pixels.c)), dy = int(round(from_pixels.f));
        Box part = Box{ b.x0 + dx, b.y0 + dy, b.x1 + dx, b.y1 + dy };
        if (part.x0 >= std::max(0, int(floor(how.left + 1e-4))) && part.y0 >= std::max(0, int(floor(how.top + 1e-4))) && part.x1 <= std::min(int(r->width), int(ceil(how.right - 1e-4))) && part.y1 <= std::min(int(r->height), int(ceil(how.bottom - 1e-4)))) {
            if (CF<CGImageRef> i = image_of(*r, part)) {
                CGRect plain;
                CGContextSaveGState(now.cg);
                CGContextSetShouldAntialias(now.cg, smooth);
                if (!whole(where, &plain)) { CGContextAddPath(now.cg, where); CGContextClip(now.cg); }
                CGContextSetAlpha(now.cg, double(std::min(opacity, 1.0f)));
                put_image(now.cg, i, b.x0, b.y0, cg_blend(primitive));
                CGContextRestoreGState(now.cg);
                return S_OK;
            }
        }
    }
    SamplerPtr s = of_raster(std::move(r), h);
    if (tint || opacity < 1) s = of_tint(std::move(s), (tint ? *tint : float4(1.0f)) * std::min(opacity, 1.0f));
    return s ? paint(where, false, *s, smooth) : S_OK;
}
HRESULT Painter::picture(std::shared_ptr<const Picture> p, Scale s, UINT interpolation, const CGRect *part) {
    if (p->box.empty()) return S_OK;
    // What an effect makes can be more than a target of whole numbers holds.
    if (auto held = [](float4 c) { return simd_clamp(c, float4(0.0f), float4(1.0f)); }; !wide() && std::any_of(p->px.begin(), p->px.end(), [&](float4 c) { return simd_any(held(c) != c); })) {
        auto o = std::make_shared<Picture>(*p);
        for (auto &c : o->px) c = held(c);
        p = o;
    }
    CGAffineTransform m = matrix(), to = CGAffineTransformConcat(CGAffineTransformMakeScale(1 / s.x, 1 / s.y), m);
    if (!(fabs(to.a * to.d - to.b * to.c) > 1e-12)) return S_OK;
    CGRect r = p->box.rect();
    if (part) r = CGRectIntersection(r, CGRectMake(part->origin.x * s.x, part->origin.y * s.y, part->size.width * s.x, part->size.height * s.y));
    if (CGRectIsNull(r)) return S_OK;
    CGAffineTransform back = CGAffineTransformConcat(CGAffineTransformInvert(to), CGAffineTransformMakeTranslation(-p->box.x0, -p->box.y0));
    Between b{ {}, between(interpolation), 0, 0, 0, 0, double(p->box.width()), double(p->box.height()) };
    return raster(raster_of(p), Map::of(back), b, path_of(r, to), 1);
}

HRESULT Painter::replay(const std::function<HRESULT(Drawer &)> &list) {
    auto before = std::make_tuple(base, world, dpi, smooth, pixels, text, primitive);
    size_t deep = stack.size();
    CGAffineTransform m = matrix();
    base = m; world = CGAffineTransformIdentity;
    if (pixels) dpi = { 1, 1 };
    smooth = true; pixels = false; text = 0; primitive = 0;
    HRESULT r = list(*this);
    while (stack.size() > deep) stack.back().layer ? pop_layer() : pop_clip();
    std::tie(base, world, dpi, smooth, pixels, text, primitive) = before;
    return r;
}

HRESULT Painter::clear(const D2D_COLOR *c) {
    if (measure(edge) || clip.empty()) return S_OK;
    if (!now.cg) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    float4 v = c ? float4{ c->r, c->g, c->b, std::clamp(c->a, 0.0f, 1.0f) } : float4{};
    if (now.raster->alpha == 3) v.w = 1;
    UINT blend = std::exchange(primitive, 1);
    bool edges = std::exchange(smooth, true);
    HRESULT r = paint(path_of(clip.rect(), CGAffineTransformIdentity), false, v);
    primitive = blend; smooth = edges;
    return r;
}

HRESULT Painter::glyphs(D2D_POINT at, const DWRITE_GLYPH_RUN &run, const DWRITE_GLYPH_RUN_DESCRIPTION *, ID2D1Brush *brush, UINT) {
    auto face = dw::own<dw::FontFace>(run.fontFace);
    Held<BrushCore> b(brush);
    if (!face || !b) return D2DERR_WRONG_FACTORY;
    if (!run.glyphCount || !run.glyphIndices || !(run.fontEmSize > 0)) return S_OK;
    CGAffineTransform m = CGAffineTransformConcat(CGAffineTransformMakeTranslation(double(at.x), double(at.y)), matrix());
    if (!(fabs(m.a * m.d - m.b * m.c) > 1e-12)) return S_OK;
    float4 color;
    bool pictures = face->font->pictures, plain = b->solid(color) && !face->simulations && !run.isSideways;
    bool edges = std::exchange(smooth, text != 3);
    HRESULT result = S_OK;
    if (!measuring && now.cg && !clip.empty() && ((plain && (primitive == 0 || primitive == 3)) || pictures)) {
        std::vector<CGGlyph> glyphs;
        std::vector<CGPoint> places;
        dw::each_glyph(run, *face.get(), [&](uint16_t g, const CGAffineTransform &t) { glyphs.push_back(g); places.push_back({ t.tx, -t.ty }); });
        if (!wide()) color = simd_clamp(color, float4(0.0f), float4(1.0f));
        CGFloat parts[] = { double(color.x), double(color.y), double(color.z), double(color.w) };
        CF<CGColorRef> c = CGColorCreate(color_space(wide()), parts);
        CGContextRef g = now.cg;
        CGContextSaveGState(g);
        CGContextSetShouldAntialias(g, smooth);
        CGContextSetBlendMode(g, cg_blend(primitive));
        CGContextSetFillColorWithColor(g, c);
        if (pictures) CGContextSetAlpha(g, double(color.w));
        CGContextConcatCTM(g, m);
        CGContextSetTextMatrix(g, CGAffineTransformMakeScale(1, -1));
        CGContextSetTextDrawingMode(g, kCGTextFill);
        CTFontDrawGlyphs(face->font->sized(double(run.fontEmSize)), glyphs.data(), places.data(), glyphs.size(), g);
        CGContextRestoreGState(g);
    } else {
        CGMutablePathRef all = CGPathCreateMutable();
        CF<CGPathRef> hold(all);
        dw::each_glyph(run, *face.get(), [&](uint16_t g, const CGAffineTransform &t) {
            CGAffineTransform to = CGAffineTransformConcat(t, m);
            CGPathRef p = face->outline(g);
            if (p && !CGPathIsEmpty(p)) CGPathAddPath(all, &to, p);
            else if (measuring && pictures) measure(CGRectApplyAffineTransform(CGRectMake(0, -0.2 * face->font->units, 1.2 * face->font->units, 1.2 * face->font->units), to));
        });
        result = paint(all, false, brush, nullptr);
    }
    smooth = edges;
    return result;
}

HRESULT Painter::stroke(const Figures &f, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) {
    if (!(width > 0)) return S_OK;
    Held<Stroke> s(style);
    if (style && !s) return D2DERR_WRONG_FACTORY;
    return paint(stroked(f, double(width), s.get(), matrix()), false, brush, nullptr);
}
HRESULT Painter::line(D2D_POINT a, D2D_POINT b, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) { return stroke(d2::line(a, b), brush, width, style); }
HRESULT Painter::draw(const D2D_RECT &r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) { return stroke(rectangle(r), brush, width, style); }
HRESULT Painter::draw(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) {
    Held<GeometryCore> c(g);
    if (!c) return D2DERR_WRONG_FACTORY;
    auto *f = c->figures();
    return f ? stroke(*f, brush, width, style) : D2DERR_WRONG_STATE;
}
HRESULT Painter::fill(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) {
    Held<GeometryCore> c(g);
    if (!c) return D2DERR_WRONG_FACTORY;
    auto *f = c->figures();
    return f ? paint(f->fill(matrix()), f->even, brush, opacity) : D2DERR_WRONG_STATE;
}
// Without antialiasing, a rectangle has the pixels whose middles are in it.
void Painter::aliased(CGMutablePathRef p, CGRect r) const {
    double x0 = ceil(r.origin.x - 0.5), y0 = ceil(r.origin.y - 0.5), x1 = ceil(CGRectGetMaxX(r) - 0.5), y1 = ceil(CGRectGetMaxY(r) - 0.5);
    if (x1 > x0 && y1 > y0) CGPathAddRect(p, nullptr, CGRectMake(x0, y0, x1 - x0, y1 - y0));
}
HRESULT Painter::fill(const D2D_RECT &v, ID2D1Brush *brush) {
    CGAffineTransform m = matrix();
    CGRect r = cg(v);
    if (r.size.width < 0 || r.size.height < 0) return S_OK;
    if (smooth || !upright(m)) return paint(path_of(r, m), false, brush, nullptr);
    CGMutablePathRef p = CGPathCreateMutable();
    CF<CGPathRef> hold(p);
    aliased(p, CGRectApplyAffineTransform(r, m));
    return paint(p, false, brush, nullptr);
}

static CGRect usual(CGRect r) { return CGRectStandardize(r); }
HRESULT Painter::bitmap(ID2D1Bitmap *bitmap, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) {
    Held<BitmapCore> b(bitmap);
    if (!b) return D2DERR_WRONG_FACTORY;
    if (b->options & 2) return D2DERR_BITMAP_CANNOT_DRAW;
    if (b->target) return D2DERR_BITMAP_BOUND_AS_TARGET;
    if (HRESULT r = b->ready(); r < 0) return r;
    Scale s = b->own_scale();
    CGRect all = CGRectMake(0, 0, b->raster->width / s.x, b->raster->height / s.y), source = from ? cg(*from) : all, there = to ? cg(*to) : CGRectMake(0, 0, all.size.width, all.size.height);
    if (!(source.size.width != 0 && source.size.height != 0 && there.size.width != 0 && there.size.height != 0)) return S_OK;
    // From the bitmap's pixels to where they go.
    CGAffineTransform t = CGAffineTransformMakeTranslation(-source.origin.x * s.x, -source.origin.y * s.y);
    t = CGAffineTransformConcat(t, CGAffineTransformMakeScale(there.size.width / (source.size.width * s.x), there.size.height / (source.size.height * s.y)));
    t = CGAffineTransformConcat(t, CGAffineTransformMakeTranslation(there.origin.x, there.origin.y));
    Map map = Map::of(t), turn;
    if (perspective) {
        auto *m = perspective->m;
        turn = { double(m[0][0]), double(m[1][0]), double(m[3][0]), double(m[0][1]), double(m[1][1]), double(m[3][1]), double(m[0][3]), double(m[1][3]), double(m[3][3]) };
        map = map.then(turn);
    }
    map = map.then(Map::of(matrix()));
    Map back;
    if (!map.inverted(back)) return S_OK;
    CGRect used = usual(CGRectMake(source.origin.x * s.x, source.origin.y * s.y, source.size.width * s.x, source.size.height * s.y));
    CF<CGPathRef> where;
    CGAffineTransform m = matrix();
    if (perspective) {
        CGPoint corners[4];
        int i = 0;
        for (auto &p : { CGPointMake(there.origin.x, there.origin.y), CGPointMake(CGRectGetMaxX(there), there.origin.y), CGPointMake(CGRectGetMaxX(there), CGRectGetMaxY(there)), CGPointMake(there.origin.x, CGRectGetMaxY(there)) }) corners[i++] = CGPointApplyAffineTransform(turn(p.x, p.y), m);
        CGMutablePathRef p = CGPathCreateMutable();
        CGPathAddLines(p, nullptr, corners, 4);
        CGPathCloseSubpath(p);
        where = p;
    } else if (smooth || !upright(m)) where = path_of(usual(there), m);
    else { CGMutablePathRef p = CGPathCreateMutable(); aliased(p, CGRectApplyAffineTransform(usual(there), m)); where = p; }
    Between how{ {}, between(interpolation), 0, 0, used.origin.x, used.origin.y, CGRectGetMaxX(used), CGRectGetMaxY(used) };
    return raster(b->raster, back, how, where, opacity);
}

HRESULT Painter::image(ID2D1Image *image, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) {
    Held<ImageCore> i(image);
    if (!i) return D2DERR_WRONG_FACTORY;
    if (auto *b = i->bitmap()) { if (b->options & 2) return D2DERR_BITMAP_CANNOT_DRAW; if (b->target) return D2DERR_BITMAP_BOUND_AS_TARGET; }
    CGRect p = part ? cg(*part) : CGRectNull;
    CGPoint by = { to ? double(to->x) : 0, to ? double(to->y) : 0 };
    if (part && (!(p.size.width > 0) || !(p.size.height > 0))) return S_OK;
    // Of an endless part, there is no corner that could go anywhere.
    if (part) { if (fabs(p.origin.x) < ENDLESS / 2) by.x -= p.origin.x; if (fabs(p.origin.y) < ENDLESS / 2) by.y -= p.origin.y; }
    CGAffineTransform before = world;
    world = CGAffineTransformConcat(CGAffineTransformMakeTranslation(by.x, by.y), world);
    HRESULT r = S_OK;
    if (measuring || (composite == 0 && primitive == 0)) r = i->paint(*this, interpolation, part ? &p : nullptr);
    else if (!clip.empty() && now.cg) {
        // By itself first, over all there is room for, since most of the modes change what is around the image too.
        auto own = like(clip);
        {
            Painter alone(own, base, clip.x0, clip.y0);
            alone.world = world; alone.dpi = dpi; alone.pixels = pixels; alone.smooth = smooth; alone.text = text;
            r = i->paint(alone, interpolation, part ? &p : nullptr);
        }
        static constexpr CGBlendMode modes[] = { kCGBlendModeNormal, kCGBlendModeDestinationOver, kCGBlendModeSourceIn, kCGBlendModeDestinationIn, kCGBlendModeSourceOut, kCGBlendModeDestinationOut, kCGBlendModeSourceAtop, kCGBlendModeDestinationAtop, kCGBlendModeXOR, kCGBlendModePlusLighter, kCGBlendModeCopy, kCGBlendModeCopy };
        if (composite == 12) merge(*own, clip.x0, clip.y0, 12);
        else if (composite == 0) { if (primitive == 2 || primitive == 4) merge(*own, clip.x0, clip.y0, primitive); else put(own, clip.x0, clip.y0, cg_blend(primitive)); }
        else if (composite < 12) {
            CGContextSaveGState(now.cg);
            if (composite == 11) {
                CGRect b = i->bounds(dpi);
                if (part) b = CGRectIntersection(b, p);
                if (CGRectIsNull(b)) b = CGRectZero;
                CGContextAddPath(now.cg, path_of(CGRectIntersection(b, CGRectMake(-ENDLESS, -ENDLESS, 2 * ENDLESS, 2 * ENDLESS)), matrix()));
                CGContextClip(now.cg);
            }
            put(own, clip.x0, clip.y0, modes[composite]);
            CGContextRestoreGState(now.cg);
        } else r = E_INVALIDARG;
    }
    world = before;
    return r;
}
HRESULT Painter::mesh(ID2D1Mesh *m, ID2D1Brush *brush) {
    Held<MeshCore> c(m);
    if (!c) return D2DERR_WRONG_FACTORY;
    CGMutablePathRef p = CGPathCreateMutable();
    CF<CGPathRef> hold(p);
    CGAffineTransform t = matrix();
    for (auto &v : c->list) {
        CGPoint q[3] = { cg(v.a), cg(v.b), cg(v.c) };
        if ((q[1].x - q[0].x) * (q[2].y - q[0].y) < (q[1].y - q[0].y) * (q[2].x - q[0].x)) std::swap(q[1], q[2]);     // all turn the same way
        CGPathAddLines(p, &t, q, 3);
        CGPathCloseSubpath(p);
    }
    bool edges = std::exchange(smooth, false);
    HRESULT r = paint(p, false, brush, nullptr);
    smooth = edges;
    return r;
}
HRESULT Painter::mask(ID2D1Bitmap *mask, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) {
    Held<BitmapCore> b(mask);
    Held<BrushCore> c(brush);
    if (!b || !c) return D2DERR_WRONG_FACTORY;
    if (HRESULT r = b->ready(); r < 0) return r;
    Scale s = b->own_scale();
    CGRect source = from ? cg(*from) : CGRectMake(0, 0, b->raster->width / s.x, b->raster->height / s.y), there = to ? cg(*to) : CGRectMake(0, 0, source.size.width, source.size.height);
    if (!(source.size.width > 0 && source.size.height > 0 && there.size.width > 0 && there.size.height > 0)) return S_OK;
    CGAffineTransform m = matrix(), t = CGAffineTransformMakeTranslation(-source.origin.x * s.x, -source.origin.y * s.y);
    t = CGAffineTransformConcat(CGAffineTransformConcat(t, CGAffineTransformMakeScale(there.size.width / (source.size.width * s.x), there.size.height / (source.size.height * s.y))), CGAffineTransformMakeTranslation(there.origin.x, there.origin.y));
    t = CGAffineTransformConcat(t, m);
    if (!(fabs(t.a * t.d - t.b * t.c) > 1e-12)) return S_OK;
    CF<CGPathRef> where = path_of(there, m);
    if (measure(CGPathGetPathBoundingBox(where))) return S_OK;
    Between how{ Map::of(CGAffineTransformInvert(t)), LINEAR, 0, 0, source.origin.x * s.x, source.origin.y * s.y, CGRectGetMaxX(source) * s.x, CGRectGetMaxY(source) * s.y };
    Box box = Box::of(CGPathGetPathBoundingBox(where)).with(clip);
    if (box.empty()) return S_OK;
    SamplerPtr p = of_product(c->sampler(m, box), of_raster(b->raster, how));
    return p ? paint(where, false, *p, smooth) : S_OK;
}

HRESULT Painter::push_clip(const D2D_RECT &v, UINT antialias) {
    CGRect r = cg(v);
    r = r.size.width < 0 || r.size.height < 0 ? CGRectZero : CGRectApplyAffineTransform(r, matrix());
    if (antialias == 1) r = CGRectMake(ceil(r.origin.x - 0.5), ceil(r.origin.y - 0.5), ceil(CGRectGetMaxX(r) - 0.5) - ceil(r.origin.x - 0.5), ceil(CGRectGetMaxY(r) - 0.5) - ceil(r.origin.y - 0.5));
    Pushed p;
    p.clip = clip; p.edge = edge;
    edge = CGRectIntersection(edge, r);
    if (CGRectIsNull(edge)) edge = CGRectZero;
    clip = clip.with(Box::of(r));
    if (now.cg) {
        CGContextSaveGState(now.cg);
        CGContextSetShouldAntialias(now.cg, antialias == 0);
        CGContextAddRect(now.cg, r);
        CGContextClip(now.cg);
    }
    stack.push_back(std::move(p));
    return S_OK;
}
HRESULT Painter::pop_clip() {
    if (stack.empty()) return D2DERR_PUSH_POP_UNBALANCED;
    if (stack.back().layer) return D2DERR_POP_CALL_DID_NOT_MATCH_PUSH;
    clip = stack.back().clip; edge = stack.back().edge;
    stack.pop_back();
    if (now.cg) CGContextRestoreGState(now.cg);
    return S_OK;
}
HRESULT Painter::push_layer(const D2D_LAYER_PARAMETERS &how) {
    CGAffineTransform m = matrix();
    Pushed p;
    p.layer = true;
    p.clip = clip; p.edge = edge;
    p.opacity = std::clamp(how.opacity, 0.0f, 1.0f);
    p.brush = Ref<ID2D1Brush>::share(how.opacityBrush);
    p.brush_space = m;
    p.mask_smooth = how.maskAntialiasMode == 0;
    HRESULT result = S_OK;
    CGRect content = cg(how.contentBounds);
    if (content.size.width < 0 || content.size.height < 0) content = CGRectZero;
    if (content.size.width < ENDLESS || content.size.height < ENDLESS) {
        p.content = path_of(content, m);
        content = CGPathGetPathBoundingBox(p.content);
        edge = CGRectIntersection(edge, content);
        clip = clip.with(Box::of(content));
    }
    if (how.geometricMask) {
        Held<GeometryCore> g(how.geometricMask);
        auto *f = g ? g->figures() : nullptr;
        if (!f) { result = g ? D2DERR_WRONG_STATE : D2DERR_WRONG_FACTORY; clip = {}; }
        else {
            p.mask = f->fill(CGAffineTransformConcat(cg(how.maskTransform), m));
            p.mask_even = f->even;
            CGRect b = CGPathIsEmpty(p.mask) ? CGRectNull : CGPathGetPathBoundingBox(p.mask);
            edge = CGRectIntersection(edge, b);
            clip = clip.with(Box::of(b));
        }
    }
    if (CGRectIsNull(edge)) edge = CGRectZero;
    if (!measuring) {
        // Its own pixels, which come back with PopLayer.
        auto own = like(clip.empty() ? Box{ 0, 0, 1, 1 } : clip);
        p.whole = how.layerOptions & 1;
        if (how.layerOptions & 2) own->alpha = 1;
        if (p.whole && !clip.empty()) {
            std::vector<float4> line(size_t(clip.width()));
            for (int y = clip.y0; y < clip.y1; y++) { now.raster->row(clip.x0 - now.x, y - now.y, line.size(), line.data()); own->put(0, y - clip.y0, line.size(), line.data()); }
        }
        p.level = std::exchange(now, level(own, clip.x0, clip.y0));
    }
    stack.push_back(std::move(p));
    return result;
}
HRESULT Painter::pop_layer() {
    if (stack.empty()) return D2DERR_PUSH_POP_UNBALANCED;
    if (!stack.back().layer) return D2DERR_POP_CALL_DID_NOT_MATCH_PUSH;
    Pushed p = std::move(stack.back());
    stack.pop_back();
    Box inside = clip;
    clip = p.clip; edge = p.edge;
    if (measuring) return S_OK;
    Level top = std::exchange(now, std::move(p.level));
    top.cg = nullptr;
    if (inside.empty() || !now.cg) return S_OK;
    if (p.brush) {
        Held<BrushCore> b(p.brush.get());
        SamplerPtr s = b ? b->sampler(p.brush_space, inside) : nullptr;
        if (!s) return b ? S_OK : D2DERR_WRONG_FACTORY;
        in_parts(size_t(inside.height()), 16, [&](size_t from, size_t to) {
            std::vector<float4> a(size_t(inside.width())), c(a.size());
            for (size_t y = from; y < to; y++) {
                s->row(inside.x0, inside.y0 + int(y), a.size(), a.data());
                top.raster->row(0, int(y), c.size(), c.data());
                for (size_t i = 0; i < c.size(); i++) c[i] *= a[i].w;
                top.raster->put(0, int(y), c.size(), c.data());
            }
        });
    }
    CGContextSaveGState(now.cg);
    CGRect plain;
    if (p.content && !whole(p.content, &plain)) { CGContextSetShouldAntialias(now.cg, p.mask_smooth); CGContextAddPath(now.cg, p.content); CGContextClip(now.cg); }
    if (p.mask && !whole(p.mask, &plain)) { CGContextSetShouldAntialias(now.cg, p.mask_smooth); CGContextAddPath(now.cg, p.mask); if (p.mask_even) CGContextEOClip(now.cg); else CGContextClip(now.cg); }
    CGContextSetAlpha(now.cg, double(p.opacity));
    put(top.raster, inside.x0, inside.y0, p.whole ? kCGBlendModeCopy : kCGBlendModeNormal);
    CGContextRestoreGState(now.cg);
    return S_OK;
}

} // namespace d2
