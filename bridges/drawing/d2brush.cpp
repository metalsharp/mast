// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D's brushes.
#include "d2.hpp"
#include <algorithm>
#include <cmath>

namespace d2 {

template <class I> class Brush : public Resource<I>, public BrushCore {
public:
    Brush(Root *r, const D2D_BRUSH_PROPERTIES *p) : Resource<I>(r) { if (p) { opacity = p->opacity; transform = p->transform; } }
    void *other(const GUID &g) override { return g == BrushCore::id ? static_cast<BrushCore *>(this) : nullptr; }
    void SetOpacity(float v) override { opacity = v; }
    void SetTransform(const D2D_MATRIX *m) override { if (m) transform = *m; }
    float GetOpacity() override { return opacity; }
    void GetTransform(D2D_MATRIX *out) override { if (out) *out = transform; }
protected:
    D2D_BRUSH_PROPERTIES same() const { return { opacity, transform }; }
    float seen() const { return std::clamp(opacity, 0.0f, 1.0f); }
};

class Solid final : public Brush<ID2D1SolidColorBrush> {
    D2D_COLOR color;
public:
    Solid(Root *r, const D2D_COLOR &c, const D2D_BRUSH_PROPERTIES *p) : Brush(r, p), color(c) {}
    void SetColor(const D2D_COLOR *c) override { if (c) color = *c; }
    D2D_COLOR *GetColor(D2D_COLOR *out) override { *out = color; return out; }
    bool solid(float4 &out) override { out = float4{ color.r, color.g, color.b, std::clamp(color.a, 0.0f, 1.0f) * seen() }; return true; }
    SamplerPtr sampler(const CGAffineTransform &, const Box &) override {
        struct One final : Sampler { float4 v; void row(int, int, size_t n, float4 *out) const override { std::fill_n(out, n, v); } };
        auto s = std::make_unique<One>();
        float4 c;
        solid(c);
        s->v = float4{ c.x * c.w, c.y * c.w, c.z * c.w, c.w };
        return s;
    }
    ID2D1Brush *copy() override { auto p = same(); return new Solid(root.get(), color, &p); }
};
ID2D1SolidColorBrush *new_solid(Root *r, const D2D_COLOR &c, const D2D_BRUSH_PROPERTIES *p) { return new Solid(r, c, p); }

// Gradients. A stop's colors are sRGB; between stops they are mixed as the program asked, and what comes out is sRGB.
class Stops final : public Resource<ID2D1GradientStopCollection1> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B10");
    std::vector<D2D_GRADIENT_STOP> list, sorted;
    std::vector<float4> colors;                         // of `sorted`, as they are mixed
    UINT gamma, extend, before, after, precision, mode;
    bool linear;
    Stops(Root *r, const D2D_GRADIENT_STOP *stops, UINT count, UINT gamma, UINT extend, UINT before, UINT after, UINT precision, UINT mode)
        : Resource(r), list(stops, stops + count), sorted(list), gamma(gamma), extend(extend), before(before), after(after), precision(precision), mode(mode), linear(before == 2) {
        std::stable_sort(sorted.begin(), sorted.end(), [](auto &a, auto &b) { return a.position < b.position; });
        for (auto &s : sorted) {
            float4 c = { s.color.r, s.color.g, s.color.b, s.color.a };
            if (linear) for (int i = 0; i < 3; i++) c[i] = wic::to_linear(c[i]);
            if (mode == 1) c = float4{ c.x * c.w, c.y * c.w, c.z * c.w, c.w };
            colors.push_back(c);
        }
    }
    void *other(const GUID &g) override { return g == id ? this : nullptr; }
    UINT GetGradientStopCount() override { return UINT(list.size()); }
    void GetGradientStops(D2D_GRADIENT_STOP *to, UINT count) override { if (to) std::copy_n(list.begin(), std::min<size_t>(count, list.size()), to); }
    UINT GetColorInterpolationGamma() override { return gamma; }
    UINT GetExtendMode() override { return extend; }
    void GetGradientStops1(D2D_GRADIENT_STOP *to, UINT count) override { GetGradientStops(to, count); }
    UINT GetPreInterpolationSpace() override { return before; }
    UINT GetPostInterpolationSpace() override { return after; }
    UINT GetBufferPrecision() override { return precision; }
    UINT GetColorInterpolationMode() override { return mode; }
    float4 at(double t) const {
        if (t != t) return {};
        if (extend == 1) t -= floor(t);
        else if (extend == 2) { t = fabs(t - 2 * floor(t / 2)); if (t > 1) t = 2 - t; }
        float f = float(std::clamp(t, 0.0, 1.0));
        size_t n = sorted.size(), i = 0;
        while (i < n && sorted[i].position <= f) i++;
        float4 c;
        if (i == 0) c = colors[0];
        else if (i == n) c = colors[n - 1];
        else { float from = sorted[i - 1].position, to = sorted[i].position, u = to > from ? (f - from) / (to - from) : 0; c = colors[i - 1] * (1 - u) + colors[i] * u; }
        if (linear) {
            if (mode == 1 && c.w > 0) c = float4{ c.x / c.w, c.y / c.w, c.z / c.w, c.w };
            for (int k = 0; k < 3; k++) c[k] = wic::to_srgb(c[k]);
            return float4{ c.x * c.w, c.y * c.w, c.z * c.w, c.w };
        }
        return mode == 1 ? c : float4{ c.x * c.w, c.y * c.w, c.z * c.w, c.w };
    }
};
HRESULT new_stops(Root *r, const D2D_GRADIENT_STOP *stops, UINT count, UINT gamma, UINT extend, UINT before, UINT after, UINT precision, UINT mode, ID2D1GradientStopCollection1 **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!stops || !count || extend > 2 || mode > 1) return E_INVALIDARG;
    *out = new Stops(r, stops, count, gamma, extend, before, after, precision, mode);
    return S_OK;
}

template <class Place> class Gradient final : public Sampler {
    Ref<Stops> stops;
    CGAffineTransform back;
    float opacity;
    Place place;
public:
    Gradient(Ref<Stops> s, CGAffineTransform back, float opacity, Place place) : stops(std::move(s)), back(back), opacity(opacity), place(place) {}
    void row(int x, int y, size_t count, float4 *out) const override {
        for (size_t i = 0; i < count; i++) out[i] = stops->at(place(CGPointApplyAffineTransform({ double(x) + double(i) + 0.5, double(y) + 0.5 }, back))) * opacity;
    }
};
template <class Place> static SamplerPtr gradient(Stops *s, const CGAffineTransform &back, float opacity, Place place) { return std::make_unique<Gradient<Place>>(Ref<Stops>::share(s), back, opacity, place); }

class LinearBrush final : public Brush<ID2D1LinearGradientBrush> {
    D2D_LINEAR_GRADIENT g;
    Ref<Stops> stops;
public:
    LinearBrush(Root *r, const D2D_LINEAR_GRADIENT &g, const D2D_BRUSH_PROPERTIES *p, Ref<Stops> s) : Brush(r, p), g(g), stops(std::move(s)) {}
    void SetStartPoint(D2D_POINT p) override { g.startPoint = p; }
    void SetEndPoint(D2D_POINT p) override { g.endPoint = p; }
    D2D_POINT *GetStartPoint(D2D_POINT *out) override { *out = g.startPoint; return out; }
    D2D_POINT *GetEndPoint(D2D_POINT *out) override { *out = g.endPoint; return out; }
    void GetGradientStopCollection(ID2D1GradientStopCollection **out) override { if (out) *out = Ref<Stops>(stops).give(); }
    SamplerPtr sampler(const CGAffineTransform &to, const Box &) override {
        CGAffineTransform back;
        if (!inverse(to, back)) return nullptr;
        double x = double(g.startPoint.x), y = double(g.startPoint.y), dx = double(g.endPoint.x) - x, dy = double(g.endPoint.y) - y, all = dx * dx + dy * dy;
        if (all > 0) { dx /= all; dy /= all; }
        return gradient(stops.get(), back, seen(), [=](CGPoint p) { return all > 0 ? (p.x - x) * dx + (p.y - y) * dy : 1.0; });
    }
    ID2D1Brush *copy() override { auto p = same(); return new LinearBrush(root.get(), g, &p, stops); }
};
class RadialBrush final : public Brush<ID2D1RadialGradientBrush> {
    D2D_RADIAL_GRADIENT g;
    Ref<Stops> stops;
public:
    RadialBrush(Root *r, const D2D_RADIAL_GRADIENT &g, const D2D_BRUSH_PROPERTIES *p, Ref<Stops> s) : Brush(r, p), g(g), stops(std::move(s)) {}
    void SetCenter(D2D_POINT p) override { g.center = p; }
    void SetGradientOriginOffset(D2D_POINT p) override { g.gradientOriginOffset = p; }
    void SetRadiusX(float v) override { g.radiusX = v; }
    void SetRadiusY(float v) override { g.radiusY = v; }
    D2D_POINT *GetCenter(D2D_POINT *out) override { *out = g.center; return out; }
    D2D_POINT *GetGradientOriginOffset(D2D_POINT *out) override { *out = g.gradientOriginOffset; return out; }
    float GetRadiusX() override { return g.radiusX; }
    float GetRadiusY() override { return g.radiusY; }
    void GetGradientStopCollection(ID2D1GradientStopCollection **out) override { if (out) *out = Ref<Stops>(stops).give(); }
    SamplerPtr sampler(const CGAffineTransform &to, const Box &) override {
        CGAffineTransform back;
        if (!inverse(to, back)) return nullptr;
        double rx = double(g.radiusX), ry = double(g.radiusY), cx = double(g.center.x), cy = double(g.center.y);
        if (!(rx != 0) || !(ry != 0)) return gradient(stops.get(), back, seen(), [](CGPoint) { return 1.0; });
        double fx = double(g.gradientOriginOffset.x) / rx, fy = double(g.gradientOriginOffset.y) / ry, far = hypot(fx, fy);
        if (far > 0.9999) { fx *= 0.9999 / far; fy *= 0.9999 / far; }
        double rest = 1 - fx * fx - fy * fy;
        // How far on the way from the origin, through the place, to the circle around the center.
        return gradient(stops.get(), back, seen(), [=](CGPoint p) {
            double x = (p.x - cx) / rx - fx, y = (p.y - cy) / ry - fy, along = fx * x + fy * y;
            return (along + sqrt(along * along + (x * x + y * y) * rest)) / rest;
        });
    }
    ID2D1Brush *copy() override { auto p = same(); return new RadialBrush(root.get(), g, &p, stops); }
};
HRESULT new_linear(Root *r, const D2D_LINEAR_GRADIENT &g, const D2D_BRUSH_PROPERTIES *p, ID2D1GradientStopCollection *stops, ID2D1LinearGradientBrush **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    auto s = dw::own<Stops>(stops);
    if (!s) return E_INVALIDARG;
    *out = new LinearBrush(r, g, p, std::move(s));
    return S_OK;
}
HRESULT new_radial(Root *r, const D2D_RADIAL_GRADIENT &g, const D2D_BRUSH_PROPERTIES *p, ID2D1GradientStopCollection *stops, ID2D1RadialGradientBrush **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    auto s = dw::own<Stops>(stops);
    if (!s) return E_INVALIDARG;
    *out = new RadialBrush(r, g, p, std::move(s));
    return S_OK;
}

class BitmapBrush final : public Brush<ID2D1BitmapBrush1> {
    Ref<ID2D1Bitmap> bitmap;
    D2D_BITMAP_BRUSH_PROPERTIES how;
public:
    BitmapBrush(Root *r, ID2D1Bitmap *b, const D2D_BITMAP_BRUSH_PROPERTIES &how, const D2D_BRUSH_PROPERTIES *p) : Brush(r, p), bitmap(Ref<ID2D1Bitmap>::share(b)), how(how) {}
    void SetExtendModeX(UINT v) override { how.extendModeX = v; }
    void SetExtendModeY(UINT v) override { how.extendModeY = v; }
    void SetInterpolationMode(UINT v) override { how.interpolationMode = v; }
    void SetBitmap(ID2D1Bitmap *b) override { bitmap = Ref<ID2D1Bitmap>::share(b); }
    UINT GetExtendModeX() override { return how.extendModeX; }
    UINT GetExtendModeY() override { return how.extendModeY; }
    UINT GetInterpolationMode() override { return how.interpolationMode ? 1 : 0; }
    void GetBitmap(ID2D1Bitmap **out) override { if (out) *out = Ref<ID2D1Bitmap>(bitmap).give(); }
    void SetInterpolationMode1(UINT v) override { how.interpolationMode = v; }
    UINT GetInterpolationMode1() override { return how.interpolationMode; }
    SamplerPtr sampler(const CGAffineTransform &to, const Box &) override {
        Held<BitmapCore> b(bitmap.get());
        CGAffineTransform back;
        if (!b || b->ready() < 0 || !inverse(to, back)) return nullptr;
        Scale s = b->own_scale();
        Between how_{ Map::of(CGAffineTransformConcat(back, CGAffineTransformMakeScale(s.x, s.y))), between(how.interpolationMode), how.extendModeX, how.extendModeY, 0, 0, double(b->raster->width), double(b->raster->height) };
        SamplerPtr p = of_raster(b->raster, how_);
        return seen() < 1 ? of_tint(std::move(p), float4(seen())) : std::move(p);
    }
    ID2D1Brush *copy() override { auto p = same(); return new BitmapBrush(root.get(), bitmap.get(), how, &p); }
};
ID2D1BitmapBrush1 *new_bitmap_brush(Root *r, ID2D1Bitmap *b, const D2D_BITMAP_BRUSH_PROPERTIES *how, const D2D_BRUSH_PROPERTIES *p) { return new BitmapBrush(r, b, how ? *how : D2D_BITMAP_BRUSH_PROPERTIES{ 0, 0, 1 }, p); }

class ImageBrush final : public Brush<ID2D1ImageBrush> {
    Ref<ID2D1Image> image;
    D2D_IMAGE_BRUSH_PROPERTIES how;
public:
    ImageBrush(Root *r, ID2D1Image *i, const D2D_IMAGE_BRUSH_PROPERTIES &how, const D2D_BRUSH_PROPERTIES *p) : Brush(r, p), image(Ref<ID2D1Image>::share(i)), how(how) {}
    void SetImage(ID2D1Image *i) override { image = Ref<ID2D1Image>::share(i); }
    void SetExtendModeX(UINT v) override { how.extendModeX = v; }
    void SetExtendModeY(UINT v) override { how.extendModeY = v; }
    void SetInterpolationMode(UINT v) override { how.interpolationMode = v; }
    void SetSourceRectangle(const D2D_RECT *r) override { if (r) how.sourceRectangle = *r; }
    void GetImage(ID2D1Image **out) override { if (out) *out = Ref<ID2D1Image>(image).give(); }
    UINT GetExtendModeX() override { return how.extendModeX; }
    UINT GetExtendModeY() override { return how.extendModeY; }
    UINT GetInterpolationMode() override { return how.interpolationMode; }
    void GetSourceRectangle(D2D_RECT *out) override { if (out) *out = how.sourceRectangle; }
    SamplerPtr sampler(const CGAffineTransform &to, const Box &where) override {
        Held<ImageCore> i(image.get());
        CGAffineTransform back;
        if (!i || !inverse(to, back)) return nullptr;
        // The brush's origin is the rectangle's corner. Its part of the image, in pixels of the size that it will have.
        CGAffineTransform t = CGAffineTransformConcat(cg(transform), to);
        Scale s = { std::clamp(hypot(t.a, t.b), 1e-3, 64.0), std::clamp(hypot(t.c, t.d), 1e-3, 64.0) };
        if (auto *b = i->bitmap()) s = b->own_scale();
        CGRect r = cg(how.sourceRectangle);
        CGRect needed = CGRectApplyAffineTransform(where.rect(), back);
        needed = CGRectOffset(needed, r.origin.x, r.origin.y);
        CGRect use = how.extendModeX || how.extendModeY ? r : CGRectIntersection(r, CGRectInset(needed, -2 / s.x, -2 / s.y));
        if (CGRectIsNull(use) || CGRectIsEmpty(use)) use = CGRectMake(r.origin.x, r.origin.y, std::min(r.size.width, 1.0), std::min(r.size.height, 1.0));
        if (use.size.width > ENDLESS / 2 || use.size.height > ENDLESS / 2) use = CGRectIntersection(use, i->bounds(s));
        if (CGRectIsNull(use) || CGRectIsEmpty(use)) return nullptr;
        CGRect pixels = CGRectMake(use.origin.x * s.x, use.origin.y * s.y, use.size.width * s.x, use.size.height * s.y);
        Box box = Box::of(pixels);
        if (double(box.width()) * double(box.height()) > 1.5e8) return nullptr;
        Picture p;
        if (i->render(box, s, p) < 0) return nullptr;
        auto raster = std::make_shared<Raster>(UINT(box.width()), UINT(box.height()), 2, 1);
        for (int y = box.y0; y < box.y1; y++) for (int x = box.x0; x < box.x1; x++) { float4 v = p.at(x, y); raster->put(x - box.x0, y - box.y0, 1, &v); }
        CGAffineTransform there = CGAffineTransformMake(s.x, 0, 0, s.y, r.origin.x * s.x - box.x0, r.origin.y * s.y - box.y0);
        Between b{ Map::of(CGAffineTransformConcat(back, there)), between(how.interpolationMode), how.extendModeX, how.extendModeY, pixels.origin.x - box.x0, pixels.origin.y - box.y0, CGRectGetMaxX(pixels) - box.x0, CGRectGetMaxY(pixels) - box.y0 };
        SamplerPtr all = of_raster(raster, b);
        return seen() < 1 ? of_tint(std::move(all), float4(seen())) : std::move(all);
    }
    ID2D1Brush *copy() override { auto p = same(); return new ImageBrush(root.get(), image.get(), how, &p); }
};
ID2D1ImageBrush *new_image_brush(Root *r, ID2D1Image *i, const D2D_IMAGE_BRUSH_PROPERTIES &how, const D2D_BRUSH_PROPERTIES *p) { return new ImageBrush(r, i, how, p); }

} // namespace d2
