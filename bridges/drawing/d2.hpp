// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the files of d2d1.dll have for each other. All drawing becomes calls of a Drawer: a Painter (d2paint.cpp), which
// fills pixels with Core Graphics, or a Recorder (d2list.cpp), which keeps them for a command list. A renderer on Metal
// would be another Drawer.
#pragma once
#include <simd/simd.h>
#include "d2d.hpp"
#include "dwraster.hpp"

namespace d2 {

using float4 = simd_float4;                             // red, green, blue, alpha, most often times the alpha

class Root;                                             // the factory, see d2factory.cpp
void root_hold(Root *r);
void root_drop(Root *r);
void root_lock(Root *r);                                // does nothing for a factory of one thread
void root_unlock(Root *r);
ID2D1Factory *root_face(Root *r);
class RootRef {
    Root *r;
public:
    explicit RootRef(Root *r) : r(r) { root_hold(r); }
    RootRef(const RootRef &) = delete;
    ~RootRef() { root_drop(r); }
    Root *get() const { return r; }
};
struct Hold { Root *r; explicit Hold(Root *r) : r(r) { root_lock(r); } ~Hold() { root_unlock(r); } Hold(const Hold &) = delete; };

template <class... I> class Resource : public Object<I...> {
public:
    RootRef root;
    explicit Resource(Root *r) : root(r) {}
    void GetFactory(ID2D1Factory **out) override { if (out) { *out = root_face(root.get()); (*out)->AddRef(); } }
};

// What an object of this DLL's is inside, asked for as an interface of an IID that only this file has. An object of
// the program's own has none.
template <class T> class Held {
    IUnknown *object = nullptr;
    T *inside = nullptr;
public:
    Held() = default;
    Held(IUnknown *o) { void *p = nullptr; if (o && o->QueryInterface(T::id, { &p }) >= 0) { object = o; inside = static_cast<T *>(p); } }
    Held(const Held &o) : object(o.object), inside(o.inside) { if (object) object->AddRef(); }
    Held(Held &&o) noexcept : object(std::exchange(o.object, nullptr)), inside(std::exchange(o.inside, nullptr)) {}
    ~Held() { if (object) object->Release(); }
    Held &operator=(Held o) { std::swap(object, o.object); std::swap(inside, o.inside); return *this; }
    T *operator->() const { return inside; }
    T *get() const { return inside; }
    IUnknown *face() const { return object; }
    explicit operator bool() const { return inside != nullptr; }
};

inline CGAffineTransform cg(const D2D_MATRIX &m) { return CGAffineTransformMake(double(m.m11), double(m.m12), double(m.m21), double(m.m22), double(m.dx), double(m.dy)); }
inline CGAffineTransform cg(const D2D_MATRIX *m) { return m ? cg(*m) : CGAffineTransformIdentity; }
inline D2D_MATRIX d2(const CGAffineTransform &t) { return { float(t.a), float(t.b), float(t.c), float(t.d), float(t.tx), float(t.ty) }; }
inline CGPoint cg(D2D_POINT p) { return { double(p.x), double(p.y) }; }
inline D2D_POINT d2(CGPoint p) { return { float(p.x), float(p.y) }; }
constexpr double ENDLESS = 1e7;                         // what stands for infinite, which Core Graphics hasn't
inline CGRect cg(const D2D_RECT &r) { auto in = [](float v) { return v != v ? 0.0 : std::clamp(double(v), -ENDLESS, ENDLESS); }; return CGRectMake(in(r.left), in(r.top), in(r.right) - in(r.left), in(r.bottom) - in(r.top)); }
D2D_RECT d2(CGRect r);
constexpr D2D_MATRIX IDENTITY = { 1, 0, 0, 1, 0, 0 };

// Geometry, d2geometry.cpp.

struct Segment { enum Kind : uint8_t { Line, Bezier } kind; uint8_t flags; CGPoint a, b, c; };      // to `c`; flags: 1 not stroked, 2 a round join
struct Figure { CGPoint start; bool filled = true, closed = false; std::vector<Segment> segments; };
struct Figures {
    std::vector<Figure> list;
    bool even = true;                                   // the alternate mode, or winding
    UINT segments = 0;                                  // as the program added them
    CF<CGPathRef> fill(const CGAffineTransform &by = CGAffineTransformIdentity) const;
    CF<CGPathRef> outline(const CGAffineTransform &by = CGAffineTransformIdentity) const;     // of all figures, for strokes
    static Figures of(CGPathRef p, bool even);
    void add(const Figures &o, const CGAffineTransform &by);
};
struct Stroke {                                         // of an ID2D1StrokeStyle
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B01");
    D2D_STROKE_STYLE_PROPERTIES1 how{};
    std::vector<float> dashes;
};
// What a line of that width covers, by nonzero winding, already turned by `by`.
CF<CGPathRef> stroked(const Figures &f, double width, const Stroke *style, const CGAffineTransform &by);
struct GeometryCore {
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B02");
    virtual const Figures *figures() = 0;               // nothing for a path that isn't finished
protected:
    ~GeometryCore() = default;
};
Figures rectangle(const D2D_RECT &r);
Figures rounded(const D2D_ROUNDED_RECT &r);
Figures ellipse(const D2D_ELLIPSE &e);
Figures line(D2D_POINT a, D2D_POINT b);
struct MeshCore { static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B03"); std::vector<D2D_TRIANGLE> list; };
ID2D1RectangleGeometry *new_rectangle(Root *r, const D2D_RECT &v);
ID2D1RoundedRectangleGeometry *new_rounded(Root *r, const D2D_ROUNDED_RECT &v);
ID2D1EllipseGeometry *new_ellipse(Root *r, const D2D_ELLIPSE &v);
HRESULT new_group(Root *r, UINT mode, ID2D1Geometry *const *list, UINT count, ID2D1GeometryGroup **out);
HRESULT new_transformed(Root *r, ID2D1Geometry *g, const D2D_MATRIX &by, ID2D1TransformedGeometry **out);
ID2D1PathGeometry1 *new_path(Root *r);
HRESULT new_stroke(Root *r, const D2D_STROKE_STYLE_PROPERTIES1 &how, const float *dashes, UINT count, ID2D1StrokeStyle1 **out);
ID2D1Mesh *new_mesh(Root *r);
struct InkCore { static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B04"); D2D_INK_POINT start{}; std::vector<D2D_INK_SEGMENT> list; CF<CGPathRef> path(ID2D1InkStyle *style, const CGAffineTransform &by) const; };
ID2D1Ink *new_ink(Root *r, const D2D_INK_POINT &start);
ID2D1InkStyle *new_ink_style(Root *r, const D2D_INK_STYLE *how);

// Pixels, d2pixels.cpp.

struct Raster {
    UINT width = 0, height = 0, format = 87, alpha = 1; // a DXGI_FORMAT and a D2D1_ALPHA_MODE
    size_t stride = 0;
    uint8_t *at = nullptr;
    Bytes own;
    Raster() = default;
    Raster(UINT w, UINT h, UINT format, UINT alpha);
    Raster(const Raster &) = delete;
    float4 texel(int x, int y) const;                   // times its alpha
    void row(int x, int y, size_t count, float4 *out) const;
    void put(int x, int y, size_t count, const float4 *in);
    CF<CGContextRef> context();                         // nothing for a format that can't be drawn in
};
size_t row_bytes(UINT format, UINT width);              // 0 for a format that isn't known
size_t row_count(UINT format, UINT height);
bool drawable(UINT format);
bool loadable(UINT format);
CGColorSpaceRef color_space(bool wide);

// From where pixels are to where something has its colors: also with a perspective.
struct Map { double a = 1, b = 0, c = 0, d = 0, e = 1, f = 0, g = 0, h = 0, i = 1;     // x' = (ax + by + c) / w ...
    static Map of(const CGAffineTransform &t) { return { t.a, t.c, t.tx, t.b, t.d, t.ty, 0, 0, 1 }; }
    bool plain() const { return g == 0 && h == 0 && i == 1; }
    CGPoint operator()(double x, double y) const { double w = g * x + h * y + i; return { (a * x + b * y + c) / w, (d * x + e * y + f) / w }; }
    bool inverted(Map &out) const;
    Map then(const Map &o) const; };

// Something that has a color at each place.
struct Sampler {
    virtual ~Sampler() = default;
    virtual void row(int x, int y, size_t count, float4 *out) const = 0;       // at the middles of the pixels from there
};
using SamplerPtr = std::unique_ptr<Sampler>;
enum { NEAREST = 0, LINEAR = 1, CUBIC = 2, SMOOTH = 3 };                        // ways to read between pixels: SMOOTH for much smaller ones
struct Between { Map map; UINT how = LINEAR, extend_x = 0, extend_y = 0; double left = 0, top = 0, right = 0, bottom = 0; };
SamplerPtr of_raster(std::shared_ptr<const Raster> r, const Between &b);       // `map` leads to its pixels, of which that part is used
SamplerPtr of_product(SamplerPtr color, SamplerPtr alpha);
SamplerPtr of_tint(SamplerPtr color, float4 by);
UINT between(UINT interpolation);                       // of a D2D1_INTERPOLATION_MODE

struct Picture;
std::shared_ptr<const Raster> raster_of(std::shared_ptr<const Picture> p);

// Images, d2image.cpp.

struct Box { int x0 = 0, y0 = 0, x1 = 0, y1 = 0;       // whole pixels
    bool empty() const { return x1 <= x0 || y1 <= y0; }
    int width() const { return std::max(0, x1 - x0); }
    int height() const { return std::max(0, y1 - y0); }
    Box with(const Box &o) const { Box b{ std::max(x0, o.x0), std::max(y0, o.y0), std::min(x1, o.x1), std::min(y1, o.y1) }; return b.empty() ? Box{} : b; }
    Box around(const Box &o) const { return empty() ? o : o.empty() ? *this : Box{ std::min(x0, o.x0), std::min(y0, o.y0), std::max(x1, o.x1), std::max(y1, o.y1) }; }
    Box more(int x, int y) const { return empty() ? *this : Box{ x0 - x, y0 - y, x1 + x, y1 + y }; }
    static Box of(CGRect r);                            // that has all of it
    static constexpr int FAR = 1 << 22;
    static Box all() { return { -FAR, -FAR, FAR, FAR }; }
    bool endless() const { return x1 - x0 >= FAR || y1 - y0 >= FAR; }
    CGRect rect() const { return CGRectMake(x0, y0, width(), height()); }
};
struct Picture {                                        // pixels of an effect's
    Box box;
    std::vector<float4> px;
    Picture() = default;
    explicit Picture(Box b) : box(b), px(size_t(b.width()) * size_t(b.height())) {}
    float4 *row(int y) { return &px[size_t(y - box.y0) * size_t(box.width())]; }
    const float4 *row(int y) const { return &px[size_t(y - box.y0) * size_t(box.width())]; }
    float4 at(int x, int y) const { return x < box.x0 || y < box.y0 || x >= box.x1 || y >= box.y1 ? float4{} : row(y)[x - box.x0]; }
};
struct Scale { double x = 1, y = 1; };                  // pixels to a DIP
class Painter;
struct ImageCore {
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B05");
    virtual CGRect bounds(Scale s) = 0;                 // in DIPs
    virtual HRESULT render(const Box &want, Scale s, Picture &out) = 0;        // a part of it, in pixels of that scale
    // Draws it where the painter's matrix has it. The picture is all that is needed for this.
    virtual HRESULT paint(Painter &p, UINT interpolation, const CGRect *part);
    virtual struct BitmapCore *bitmap() { return nullptr; }
protected:
    ~ImageCore() = default;
};
// Where a bitmap's pixels come from and go to, if they aren't its own.
struct Backing {
    virtual ~Backing() = default;
    virtual HRESULT load(Raster &r) = 0;
    virtual HRESULT store(Raster &r) = 0;
    virtual bool shows() { return false; }              // whether what is stored is seen, so that it is only done at EndDraw
    virtual IDXGISurface *surface() { return nullptr; }
};
struct BitmapCore : ImageCore {
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B06");
    std::shared_ptr<Raster> raster;
    float dpi_x = 96, dpi_y = 96;
    UINT shown = 0;                                     // the format that the program gave, if the pixels aren't kept so
    UINT options = 0;                                   // 1 target, 2 can't be drawn, 4 for the CPU, 8 for GDI
    std::unique_ptr<Backing> backing;
    bool target = false;                                // whether a context draws in it now
    uint64_t seen = 0;                                  // when its pixels were read, by `epoch`
    static std::atomic<uint64_t> epoch;                 // goes on with each BeginDraw and Flush: others may have drawn since
    HRESULT ready() { if (backing && seen != epoch) { HRESULT r = backing->load(*raster); if (r < 0) return r; seen = epoch; } return S_OK; }
    HRESULT store() { seen = epoch; return backing ? backing->store(*raster) : S_OK; }
    Scale own_scale() const { return { double(dpi_x) / 96, double(dpi_y) / 96 }; }
    CGRect bounds(Scale s) override;
    HRESULT render(const Box &want, Scale s, Picture &out) override;
    HRESULT paint(Painter &p, UINT interpolation, const CGRect *part) override;
    BitmapCore *bitmap() override { return this; }
protected:
    ~BitmapCore() = default;
};
struct Properties { UINT format = 0, alpha = 0; float dpi_x = 0, dpi_y = 0; UINT options = 0; Ref<ID2D1ColorContext> color; };
// For one that paints more easily than it gives its pixels.
HRESULT render_painted(ImageCore &i, const Box &want, Scale s, Picture &out);
ID2D1Bitmap1 *new_bitmap(Root *r, std::shared_ptr<Raster> raster, const Properties &how, std::unique_ptr<Backing> backing = nullptr);
HRESULT bitmap_of(Root *r, D2D_SIZE_U size, const void *from, UINT pitch, const Properties &how, ID2D1Bitmap1 **out);
HRESULT bitmap_of_wic(Root *r, IWICBitmapSource *source, const Properties &how, ID2D1Bitmap1 **out);
HRESULT bitmap_of_surface(Root *r, IDXGISurface *surface, const Properties &how, ID2D1Bitmap1 **out);
UINT surface_options(IDXGISurface *surface);           // what it is good for by its own making
HRESULT bitmap_of_lock(Root *r, IWICBitmap *b, const Properties &how, ID2D1Bitmap1 **out);
HRESULT shared_bitmap(Root *r, const GUID &iid, IUnknown *data, const Properties *how, ID2D1Bitmap **out);
ID2D1ColorContext *new_color_context(Root *r, UINT space, const BYTE *profile, UINT size);
HRESULT new_image_source(Root *r, IWICBitmapSource *source, UINT alpha, ID2D1ImageSourceFromWic **out);
HRESULT new_transformed_source(Root *r, ID2D1ImageSource *s, const D2D_TRANSFORMED_IMAGE_SOURCE &how, ID2D1TransformedImageSource **out);

// Brushes, d2brush.cpp.

struct BrushCore {
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B07");
    float opacity = 1;
    D2D_MATRIX transform = IDENTITY;
    virtual bool solid(float4 &) { return false; }      // not times its alpha, but with the opacity
    // Its colors for pixels, which `to_pixels` leads to from its own space; nothing if there are none.
    virtual SamplerPtr sampler(const CGAffineTransform &to_pixels, const Box &where) = 0;
    virtual ID2D1Brush *copy() = 0;
    bool inverse(const CGAffineTransform &to_pixels, CGAffineTransform &out) const {
        CGAffineTransform t = CGAffineTransformConcat(cg(transform), to_pixels);
        if (!(fabs(t.a * t.d - t.b * t.c) > 1e-12)) return false;
        out = CGAffineTransformInvert(t);
        return true;
    }
protected:
    ~BrushCore() = default;
};
ID2D1SolidColorBrush *new_solid(Root *r, const D2D_COLOR &c, const D2D_BRUSH_PROPERTIES *p);
HRESULT new_stops(Root *r, const D2D_GRADIENT_STOP *stops, UINT count, UINT gamma, UINT extend, UINT before, UINT after, UINT precision, UINT mode, ID2D1GradientStopCollection1 **out);
HRESULT new_linear(Root *r, const D2D_LINEAR_GRADIENT &g, const D2D_BRUSH_PROPERTIES *p, ID2D1GradientStopCollection *stops, ID2D1LinearGradientBrush **out);
HRESULT new_radial(Root *r, const D2D_RADIAL_GRADIENT &g, const D2D_BRUSH_PROPERTIES *p, ID2D1GradientStopCollection *stops, ID2D1RadialGradientBrush **out);
ID2D1BitmapBrush1 *new_bitmap_brush(Root *r, ID2D1Bitmap *b, const D2D_BITMAP_BRUSH_PROPERTIES *how, const D2D_BRUSH_PROPERTIES *p);
ID2D1ImageBrush *new_image_brush(Root *r, ID2D1Image *i, const D2D_IMAGE_BRUSH_PROPERTIES &how, const D2D_BRUSH_PROPERTIES *p);

// Drawing.

struct Drawer {
    virtual ~Drawer() = default;
    virtual HRESULT antialias(UINT v) = 0;
    virtual HRESULT text_antialias(UINT v) = 0;
    virtual HRESULT text_params(IDWriteRenderingParams *p) = 0;
    virtual HRESULT tags(uint64_t a, uint64_t b) = 0;
    virtual HRESULT transform(const D2D_MATRIX &m) = 0;
    virtual HRESULT blend(UINT v) = 0;
    virtual HRESULT units(UINT v) = 0;
    virtual HRESULT clear(const D2D_COLOR *c) = 0;
    virtual HRESULT glyphs(D2D_POINT at, const DWRITE_GLYPH_RUN &run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, ID2D1Brush *brush, UINT measuring) = 0;
    virtual HRESULT line(D2D_POINT a, D2D_POINT b, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual HRESULT draw(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual HRESULT draw(const D2D_RECT &r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) = 0;
    virtual HRESULT bitmap(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) = 0;
    virtual HRESULT image(ID2D1Image *i, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) = 0;
    virtual HRESULT mesh(ID2D1Mesh *m, ID2D1Brush *brush) = 0;
    virtual HRESULT mask(ID2D1Bitmap *m, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) = 0;
    virtual HRESULT fill(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) = 0;
    virtual HRESULT fill(const D2D_RECT &r, ID2D1Brush *brush) = 0;
    virtual HRESULT push_clip(const D2D_RECT &r, UINT antialias) = 0;
    virtual HRESULT push_layer(const D2D_LAYER_PARAMETERS &how) = 0;
    virtual HRESULT pop_clip() = 0;
    virtual HRESULT pop_layer() = 0;
};

class Painter final : public Drawer {
public:
    // Onto a raster whose first pixel is at x, y of the space that `base` leads to from DIPs. With none it only measures.
    Painter(std::shared_ptr<Raster> raster, const CGAffineTransform &base, int x = 0, int y = 0);
    ~Painter() override;
    CGAffineTransform matrix() const;                   // from the units of the calls to pixels
    CGRect seen = CGRectNull;                           // what a measuring one was given, in pixels
    Scale dpi;                                          // of `base`, for the units of pixels and for effects
    Box room() const;                                   // where something can be drawn now
    // Fills what a path has, which is in pixels already.
    HRESULT paint(CGPathRef path, bool even, ID2D1Brush *brush, ID2D1Brush *opacity);
    HRESULT paint(CGPathRef path, bool even, const Sampler &s, bool smooth);
    HRESULT paint(CGPathRef path, bool even, float4 color);
    // At its place in pixels of that scale, and only that part of the image, in DIPs.
    HRESULT picture(std::shared_ptr<const Picture> p, Scale s, UINT interpolation, const CGRect *part);
    HRESULT replay(const std::function<HRESULT(Drawer &)> &list);      // a list's calls in the space that there is now
    HRESULT raster(std::shared_ptr<const Raster> r, const Map &from_pixels, const Between &b, CGPathRef where, float opacity, const float4 *tint = nullptr);

    HRESULT antialias(UINT v) override { smooth = v == 0; return S_OK; }
    HRESULT text_antialias(UINT v) override { text = v; return S_OK; }
    HRESULT text_params(IDWriteRenderingParams *) override { return S_OK; }
    HRESULT tags(uint64_t, uint64_t) override { return S_OK; }
    HRESULT transform(const D2D_MATRIX &m) override { world = cg(m); return S_OK; }
    HRESULT blend(UINT v) override { primitive = v; return S_OK; }
    HRESULT units(UINT v) override { pixels = v == 1; return S_OK; }
    HRESULT clear(const D2D_COLOR *c) override;
    HRESULT glyphs(D2D_POINT at, const DWRITE_GLYPH_RUN &run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, ID2D1Brush *brush, UINT measuring) override;
    HRESULT line(D2D_POINT a, D2D_POINT b, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override;
    HRESULT draw(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override;
    HRESULT draw(const D2D_RECT &r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override;
    HRESULT bitmap(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) override;
    HRESULT image(ID2D1Image *i, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) override;
    HRESULT mesh(ID2D1Mesh *m, ID2D1Brush *brush) override;
    HRESULT mask(ID2D1Bitmap *m, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) override;
    HRESULT fill(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) override;
    HRESULT fill(const D2D_RECT &r, ID2D1Brush *brush) override;
    HRESULT push_clip(const D2D_RECT &r, UINT antialias) override;
    HRESULT push_layer(const D2D_LAYER_PARAMETERS &how) override;
    HRESULT pop_clip() override;
    HRESULT pop_layer() override;
    size_t depth() const { return stack.size(); }
    bool top_is_layer() const { return !stack.empty() && stack.back().layer; }
private:
    struct Level { std::shared_ptr<Raster> raster; CF<CGContextRef> cg; int x = 0, y = 0; };
    struct Pushed { bool layer = false; Box clip; CGRect edge; Level level; CF<CGPathRef> content, mask; bool mask_even = false, mask_smooth = true, whole = false; float opacity = 1; Ref<ID2D1Brush> brush; CGAffineTransform brush_space; };
    std::vector<Pushed> stack;
    Level now;
    Box clip;
    CGRect edge = CGRectNull;                           // the same as `clip`, but exactly
    CGAffineTransform base, world = CGAffineTransformIdentity;
    bool smooth = true, pixels = false, measuring = false;
    UINT text = 0, primitive = 0;
    static Level level(std::shared_ptr<Raster> r, int x, int y);
    bool measure(CGRect r);
    std::shared_ptr<Raster> like(const Box &b) const;
    void aliased(CGMutablePathRef p, CGRect r) const;
    void merge(const Raster &r, int x, int y, UINT how);
    HRESULT stroke(const Figures &f, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style);
    void put(const std::shared_ptr<Raster> &r, int x, int y, CGBlendMode mode);
    bool wide() const;
};
struct TargetCore;

// Command lists, d2list.cpp.

struct ListCore : ImageCore {
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B08");
    std::vector<std::function<HRESULT(Drawer &)>> calls;
    bool closed = false, target = false, plain = true;  // plain: nothing in it looks at what is below
    HRESULT play(Drawer &d);
    CGRect bounds(Scale s) override;
    HRESULT render(const Box &want, Scale s, Picture &out) override;
    HRESULT paint(Painter &p, UINT interpolation, const CGRect *part) override;
protected:
    ~ListCore() = default;
};
ID2D1CommandList *new_list(Root *r);
std::unique_ptr<Drawer> new_recorder(Held<ListCore> list);

// Effects, d2effects.cpp.

HRESULT new_effect(Root *r, const GUID &id, ID2D1Effect **out);
std::vector<GUID> effect_ids();
CGRect effect_input_bounds(ID2D1Effect *e, UINT input, Scale s);

// Contexts and targets, d2target.cpp.

struct TargetCore {
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B09");
    virtual std::shared_ptr<Raster> look() = 0;         // its pixels now
protected:
    ~TargetCore() = default;
};
class Device;
ID2D1Device4 *new_device(Root *r, IUnknown *dxgi);
HRESULT new_wic_target(Root *r, IWICBitmap *b, const D2D_RENDER_TARGET_PROPERTIES &how, ID2D1RenderTarget **out);
HRESULT new_hwnd_target(Root *r, const D2D_RENDER_TARGET_PROPERTIES &how, const D2D_HWND_PROPERTIES &window, ID2D1HwndRenderTarget **out);
HRESULT new_surface_target(Root *r, IDXGISurface *s, const D2D_RENDER_TARGET_PROPERTIES &how, ID2D1RenderTarget **out);
HRESULT new_dc_target(Root *r, const D2D_RENDER_TARGET_PROPERTIES &how, ID2D1DCRenderTarget **out);
HRESULT new_context(Root *r, ID2D1Device4 *device, UINT options, ID2D1DeviceContext4 **out);
struct StateCore {
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B0A");
    D2D_DRAWING_STATE1 state{};
    Ref<IDWriteRenderingParams> params;
};
ID2D1DrawingStateBlock1 *new_state(Root *r, const D2D_DRAWING_STATE1 *d, IDWriteRenderingParams *p);
D2D_DRAWING_STATE1 first_state();
void desktop_dpi(float *x, float *y);

} // namespace d2
