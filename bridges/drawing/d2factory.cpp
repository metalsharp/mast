// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D's factory and device, d2d1.dll's functions, and WIC's encoder for Direct2D's images.
#include <cmath>
#include "d2.hpp"

namespace d2 {

class Root final : public Object<ID2D1Factory5, ID2D1Multithread> {
    std::recursive_mutex lock;
    bool many;
public:
    explicit Root(bool many) : many(many) {}
    void *other(const GUID &g) override { no_interface("ID2D1Factory", g); return nullptr; }
    void enter() { if (many) lock.lock(); }
    void leave() { if (many) lock.unlock(); }
    BOOL GetMultithreadProtected() override { return many; }
    void Enter() override { enter(); }
    void Leave() override { leave(); }

    HRESULT ReloadSystemMetrics() override { return S_OK; }
    void GetDesktopDpi(float *x, float *y) override { desktop_dpi(x, y); }
    template <class T> static HRESULT made(T *o, T **out) { *out = o; return S_OK; }
    HRESULT CreateRectangleGeometry(const D2D_RECT *r, ID2D1RectangleGeometry **out) override { if (!r || !out) return E_INVALIDARG; return made(new_rectangle(this, *r), out); }
    HRESULT CreateRoundedRectangleGeometry(const D2D_ROUNDED_RECT *r, ID2D1RoundedRectangleGeometry **out) override { if (!r || !out) return E_INVALIDARG; return made(new_rounded(this, *r), out); }
    HRESULT CreateEllipseGeometry(const D2D_ELLIPSE *e, ID2D1EllipseGeometry **out) override { if (!e || !out) return E_INVALIDARG; return made(new_ellipse(this, *e), out); }
    HRESULT CreateGeometryGroup(UINT mode, mbi::in<ID2D1Geometry *, mbi::times(3)> list, UINT count, ID2D1GeometryGroup **out) override { return new_group(this, mode, list, count, out); }
    HRESULT CreateTransformedGeometry(ID2D1Geometry *g, const D2D_MATRIX *by, ID2D1TransformedGeometry **out) override { if (!by) return E_INVALIDARG; return new_transformed(this, g, *by, out); }
    HRESULT CreatePathGeometry(ID2D1PathGeometry **out) override { if (!out) return E_INVALIDARG; *out = new_path(this); return S_OK; }
    HRESULT CreatePathGeometry_1(ID2D1PathGeometry1 **out) override { if (!out) return E_INVALIDARG; *out = new_path(this); return S_OK; }
    HRESULT CreateStrokeStyle(const D2D_STROKE_STYLE_PROPERTIES *how, const float *dashes, UINT count, ID2D1StrokeStyle **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!how) return E_INVALIDARG;
        ID2D1StrokeStyle1 *s = nullptr;
        HRESULT r = new_stroke(this, { *how, 0 }, dashes, count, &s);
        *out = s;
        return r;
    }
    HRESULT CreateStrokeStyle_1(const D2D_STROKE_STYLE_PROPERTIES1 *how, const float *dashes, UINT count, ID2D1StrokeStyle1 **out) override { if (!how) return E_INVALIDARG; return new_stroke(this, *how, dashes, count, out); }
    HRESULT CreateDrawingStateBlock(const D2D_DRAWING_STATE *d, IDWriteRenderingParams *p, ID2D1DrawingStateBlock **out) override {
        if (!out) return E_INVALIDARG;
        D2D_DRAWING_STATE1 s = first_state();
        if (d) static_cast<D2D_DRAWING_STATE &>(s) = *d;
        *out = new_state(this, &s, p);
        return S_OK;
    }
    HRESULT CreateDrawingStateBlock_1(const D2D_DRAWING_STATE1 *d, IDWriteRenderingParams *p, ID2D1DrawingStateBlock1 **out) override { if (!out) return E_INVALIDARG; return made(new_state(this, d, p), out); }
    HRESULT CreateWicBitmapRenderTarget(IWICBitmap *b, const D2D_RENDER_TARGET_PROPERTIES *how, ID2D1RenderTarget **out) override { if (!how) return E_INVALIDARG; return new_wic_target(this, b, *how, out); }
    HRESULT CreateHwndRenderTarget(const D2D_RENDER_TARGET_PROPERTIES *how, const D2D_HWND_PROPERTIES *window, ID2D1HwndRenderTarget **out) override { if (!how || !window) return E_INVALIDARG; return new_hwnd_target(this, *how, *window, out); }
    HRESULT CreateDxgiSurfaceRenderTarget(IDXGISurface *s, const D2D_RENDER_TARGET_PROPERTIES *how, ID2D1RenderTarget **out) override { if (!how) return E_INVALIDARG; return new_surface_target(this, s, *how, out); }
    HRESULT CreateDCRenderTarget(const D2D_RENDER_TARGET_PROPERTIES *how, ID2D1DCRenderTarget **out) override { if (!how) return E_INVALIDARG; return new_dc_target(this, *how, out); }
    template <class T> HRESULT device(IDXGIDevice *d, T **out) { if (!out) return E_INVALIDARG; *out = nullptr; if (!d) return E_INVALIDARG; *out = new_device(this, d); return S_OK; }
    HRESULT CreateDevice(IDXGIDevice *d, ID2D1Device **out) override { return device(d, out); }
    HRESULT CreateDevice_1(IDXGIDevice *d, ID2D1Device1 **out) override { return device(d, out); }
    HRESULT CreateDevice_2(IDXGIDevice *d, ID2D1Device2 **out) override { return device(d, out); }
    HRESULT CreateDevice_3(IDXGIDevice *d, ID2D1Device3 **out) override { return device(d, out); }
    HRESULT CreateDevice_4(IDXGIDevice *d, ID2D1Device4 **out) override { return device(d, out); }
    HRESULT CreateGdiMetafile(IStream *, ID2D1GdiMetafile **out) override { if (out) *out = nullptr; MISSING("ID2D1Factory1::CreateGdiMetafile"); return E_NOTIMPL; }
    // An effect of the program's own is shaders for Direct3D, which nothing here runs.
    HRESULT RegisterEffectFromStream(const GUID &, IStream *, const void *, UINT, const void *) override { MISSING("ID2D1Factory1::RegisterEffectFromStream"); return E_NOTIMPL; }
    HRESULT RegisterEffectFromString(const GUID &, const WCHAR *, const void *, UINT, const void *) override { MISSING("ID2D1Factory1::RegisterEffectFromString"); return E_NOTIMPL; }
    HRESULT UnregisterEffect(const GUID &) override { return D2DERR_EFFECT_IS_NOT_REGISTERED; }
    HRESULT GetRegisteredEffects(GUID *to, UINT room, UINT *given, UINT *there) override {
        auto ids = effect_ids();
        UINT n = to ? std::min(room, UINT(ids.size())) : 0;
        std::copy_n(ids.begin(), n, to);
        if (given) *given = n;
        if (there) *there = UINT(ids.size());
        return to && room < ids.size() ? D2DERR_INSUFFICIENT_BUFFER : S_OK;
    }
    HRESULT GetEffectProperties(const GUID &id, ID2D1Properties **out) override {
        if (!out) return E_INVALIDARG;
        ID2D1Effect *e = nullptr;
        HRESULT r = new_effect(this, id, &e);
        *out = e;
        return r;
    }
};
void root_hold(Root *r) { r->AddRef(); }
void root_drop(Root *r) { r->Release(); }
void root_lock(Root *r) { r->enter(); }
void root_unlock(Root *r) { r->leave(); }
ID2D1Factory *root_face(Root *r) { return r; }

class Device final : public Resource<ID2D1Device4> {
    Ref<IUnknown> dxgi;
    uint64_t memory = 512ull << 20, glyphs = 16ull << 20;
    UINT priority = 0;
public:
    Device(Root *r, IUnknown *d) : Resource(r), dxgi(Ref<IUnknown>::share(d)) {}
    template <class T> HRESULT context(UINT options, T **out) { if (!out) return E_INVALIDARG; ID2D1DeviceContext4 *c = nullptr; HRESULT r = new_context(root.get(), this, options, &c); *out = c; return r; }
    HRESULT CreateDeviceContext(UINT options, ID2D1DeviceContext **out) override { return context(options, out); }
    HRESULT CreateDeviceContext_1(UINT options, ID2D1DeviceContext1 **out) override { return context(options, out); }
    HRESULT CreateDeviceContext_2(UINT options, ID2D1DeviceContext2 **out) override { return context(options, out); }
    HRESULT CreateDeviceContext_3(UINT options, ID2D1DeviceContext3 **out) override { return context(options, out); }
    HRESULT CreateDeviceContext_4(UINT options, ID2D1DeviceContext4 **out) override { return context(options, out); }
    HRESULT CreatePrintControl(IWICImagingFactory *, IUnknown *, const void *, ID2D1PrintControl **out) override { if (out) *out = nullptr; MISSING("ID2D1Device::CreatePrintControl"); return E_NOTIMPL; }
    void SetMaximumTextureMemory(uint64_t v) override { memory = v; }
    uint64_t GetMaximumTextureMemory() override { return memory; }
    void ClearResources(UINT) override {}
    UINT GetRenderingPriority() override { return priority; }
    void SetRenderingPriority(UINT v) override { priority = v; }
    void FlushDeviceContexts(ID2D1Bitmap *) override {}
    HRESULT GetDxgiDevice(mbi::out<IUnknown *> out) override { if (!out) return E_INVALIDARG; *out = nullptr; return dxgi ? dxgi->QueryInterface(mbi::iid<IDXGIDevice>, { reinterpret_cast<void **>(out.to) }) : S_OK; }
    void SetMaximumColorGlyphCacheMemory(uint64_t v) override { glyphs = v; }
    uint64_t GetMaximumColorGlyphCacheMemory() override { return glyphs; }
};
ID2D1Device4 *new_device(Root *r, IUnknown *d) { return new Device(r, d); }

// The functions.

static HRESULT create_factory(UINT type, const GUID &iid, const D2D_FACTORY_OPTIONS *, mbi::any out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (type > 1) return E_INVALIDARG;
    return answer(new Root(type == 1), iid, out);
}
static HRESULT create_device(IDXGIDevice *d, const D2D_CREATION_PROPERTIES *how, ID2D1Device **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!d) return E_INVALIDARG;
    Root *r = new Root(how && how->threadingMode == 1);
    *out = new_device(r, d);
    r->Release();
    return S_OK;
}
static HRESULT create_context(IDXGISurface *s, const D2D_CREATION_PROPERTIES *how, ID2D1DeviceContext **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!s) return E_INVALIDARG;
    IDXGIDevice *d = nullptr;
    if (HRESULT r = s->GetDevice(mbi::iid<IDXGIDevice>, { reinterpret_cast<void **>(&d) }); r < 0) return r;
    Ref<IDXGIDevice> hold(d);
    Root *root = new Root(how && how->threadingMode == 1);
    Ref<Root> hold_root(root);
    Ref<ID2D1Device4> device(new_device(root, d));
    ID2D1DeviceContext4 *c = nullptr;
    if (HRESULT r = new_context(root, device.get(), how ? how->options : 0, &c); r < 0) return r;
    Ref<ID2D1DeviceContext4> context(c);
    Properties p;
    p.options = 3; p.dpi_x = p.dpi_y = 96;
    ID2D1Bitmap1 *b = nullptr;
    if (HRESULT r = bitmap_of_surface(root, s, p, &b); r < 0) return r;
    c->SetTarget(b);
    b->Release();
    *out = context.give();
    return S_OK;
}
static void rotate(float angle, D2D_POINT center, D2D_MATRIX *out) {
    double a = double(angle) * M_PI / 180, s = sin(a), c = cos(a), x = double(center.x), y = double(center.y);
    // Quarters exactly.
    if (fmod(double(angle), 90) == 0) { s = round(s); c = round(c); }
    if (out) *out = { float(c), float(s), float(-s), float(c), float(x - x * c + y * s), float(y - x * s - y * c) };
}
static void skew(float ax, float ay, D2D_POINT center, D2D_MATRIX *out) {
    double x = tan(double(ax) * M_PI / 180), y = tan(double(ay) * M_PI / 180);
    if (out) *out = { 1, float(y), float(x), 1, float(-double(center.y) * x), float(-double(center.x) * y) };
}
static double determinant(const D2D_MATRIX &m) { return double(m.m11) * double(m.m22) - double(m.m12) * double(m.m21); }
static BOOL invertible(const D2D_MATRIX *m) { return m && determinant(*m) != 0; }
static BOOL invert(D2D_MATRIX *m) {
    if (!invertible(m)) return 0;
    double d = determinant(*m), a = double(m->m11), b = double(m->m12), c = double(m->m21), e = double(m->m22), x = double(m->dx), y = double(m->dy);
    *m = { float(e / d), float(-b / d), float(-c / d), float(a / d), float((c * y - e * x) / d), float((b * x - a * y) / d) };
    return 1;
}
static D2D_COLOR *convert_color(D2D_COLOR *out, UINT from, UINT to, const D2D_COLOR *c) {
    *out = *c;
    if (from == to || from < 1 || from > 2 || to < 1 || to > 2) return out;
    auto turn = from == 1 ? wic::to_linear : wic::to_srgb;
    *out = { turn(c->r), turn(c->g), turn(c->b), c->a };
    return out;
}
static void sine_cosine(float a, float *s, float *c) { if (s) *s = sinf(a); if (c) *c = cosf(a); }
static float tangent(float a) { return tanf(a); }
static float length3(float x, float y, float z) { return sqrtf(x * x + y * y + z * z); }
static float largest_scale(const D2D_MATRIX *m) {
    if (!m) return 0;
    double a = double(m->m11), b = double(m->m12), c = double(m->m21), d = double(m->m22), s = a * a + b * b + c * c + d * d, t = a * d - b * c;
    return float(sqrt((s + sqrt(std::max(0.0, s * s - 4 * t * t))) / 2));
}
static void coons(const D2D_POINT *p00, const D2D_POINT *p01, const D2D_POINT *p02, const D2D_POINT *p03, const D2D_POINT *p10, const D2D_POINT *p13, const D2D_POINT *p20, const D2D_POINT *p23, const D2D_POINT *p30, const D2D_POINT *p31, const D2D_POINT *p32, const D2D_POINT *p33,
    D2D_POINT *p11, D2D_POINT *p12, D2D_POINT *p21, D2D_POINT *p22) {
    // The corner it is next to, that corner's two neighbors, the corners beside it, their neighbors across, and the one opposite.
    auto inner = [](const D2D_POINT *a, const D2D_POINT *b, const D2D_POINT *c, const D2D_POINT *d, const D2D_POINT *e, const D2D_POINT *f, const D2D_POINT *g, const D2D_POINT *h, D2D_POINT *out) {
        auto one = [](float a, float b, float c, float d, float e, float f, float g, float h) { return (-4 * a + 6 * (b + c) - 2 * (d + e) + 3 * (f + g) - h) / 9; };
        *out = { one(a->x, b->x, c->x, d->x, e->x, f->x, g->x, h->x), one(a->y, b->y, c->y, d->y, e->y, f->y, g->y, h->y) };
    };
    inner(p00, p01, p10, p03, p30, p31, p13, p33, p11);
    inner(p03, p02, p13, p00, p33, p32, p10, p30, p12);
    inner(p30, p31, p20, p33, p00, p01, p23, p03, p21);
    inner(p33, p32, p23, p30, p03, p02, p20, p00, p22);
}

// WIC's encoder for these images: they are drawn first, and then written as any bitmap is.
class ImageEncoder final : public Object<IWICImageEncoder> {
    Ref<IUnknown> device;
    static HRESULT drawn(IUnknown *o, const WICImageParameters *how, IWICBitmap **out) {
        Held<ImageCore> i(o);
        if (!i) return E_INVALIDARG;
        WICImageParameters p{};
        if (how) p = *how;
        auto *b = i->bitmap();
        if (!(p.DpiX > 0)) p.DpiX = b ? b->dpi_x : 96;
        if (!(p.DpiY > 0)) p.DpiY = b ? b->dpi_y : 96;
        Scale s = { double(p.DpiX) / 96, double(p.DpiY) / 96 };
        CGRect r = i->bounds(s);
        if (!p.PixelWidth || !p.PixelHeight) {
            if (CGRectIsNull(r) || r.size.width > 16384 || r.size.height > 16384) return E_INVALIDARG;
            p.PixelWidth = UINT(ceil((CGRectGetMaxX(r) - double(p.Left)) * s.x - 1e-4)); p.PixelHeight = UINT(ceil((CGRectGetMaxY(r) - double(p.Top)) * s.y - 1e-4));
        }
        if (!p.PixelWidth || !p.PixelHeight || p.PixelWidth > 16384 || p.PixelHeight > 16384) return E_INVALIDARG;
        int x = int(floor(double(p.Left) * s.x)), y = int(floor(double(p.Top) * s.y));
        Picture picture;
        if (HRESULT e = i->render({ x, y, x + int(p.PixelWidth), y + int(p.PixelHeight) }, s, picture); e < 0) return e;
        UINT format = p.PixelFormat[0] ? p.PixelFormat[0] : b ? b->raster->format : 87;
        bool half = format == 10, full = format == 2, solid = p.PixelFormat[1] == 3 || (!p.PixelFormat[1] && b && b->raster->alpha == 3);
        auto *f = wic::format_of(full ? "128bppPRGBAFloat" : half ? "64bppPRGBAHalf" : solid ? "32bppBGR" : "32bppPBGRA");
        Ref<IWICBitmap> made(wic::new_bitmap(p.PixelWidth, p.PixelHeight, *f, double(p.DpiX), double(p.DpiY)));
        IWICBitmapLock *l = nullptr;
        if (HRESULT e = made->Lock(nullptr, 2, &l); e < 0) return e;
        Ref<IWICBitmapLock> hold(l);
        Raster to;
        UINT stride = 0, size = 0;
        BYTE *at = nullptr;
        l->GetStride(&stride);
        l->GetDataPointer(&size, { &at });
        to.width = p.PixelWidth; to.height = p.PixelHeight; to.format = full ? 2 : half ? 10 : 87; to.alpha = solid ? 3 : 1; to.stride = stride; to.at = at;
        for (UINT v = 0; v < p.PixelHeight; v++) to.put(0, int(v), p.PixelWidth, picture.row(y + int(v)));
        *out = made.give();
        return S_OK;
    }
    template <class F> static HRESULT with(IUnknown *o, const WICImageParameters *how, F work) {
        IWICBitmap *b = nullptr;
        if (HRESULT r = drawn(o, how, &b); r < 0) return r;
        Ref<IWICBitmap> hold(b);
        return work(b);
    }
public:
    explicit ImageEncoder(IUnknown *d) : device(Ref<IUnknown>::share(d)) {}
    HRESULT WriteFrame(IUnknown *o, IWICBitmapFrameEncode *f, const WICImageParameters *how) override { return f ? with(o, how, [&](IWICBitmap *b) { return f->WriteSource(b, nullptr); }) : E_INVALIDARG; }
    HRESULT WriteFrameThumbnail(IUnknown *o, IWICBitmapFrameEncode *f, const WICImageParameters *how) override { return f ? with(o, how, [&](IWICBitmap *b) { return f->SetThumbnail(b); }) : E_INVALIDARG; }
    HRESULT WriteThumbnail(IUnknown *o, IWICBitmapEncoder *e, const WICImageParameters *how) override { return e ? with(o, how, [&](IWICBitmap *b) { return e->SetThumbnail(b); }) : E_INVALIDARG; }
};

} // namespace d2

IWICImageEncoder *wic::new_image_encoder(IUnknown *device) { return new d2::ImageEncoder(device); }

std::vector<mbi_module> d2d_modules() {
    // Programs import the first five by number.
    static const mbi_export exports[] = {
        mbi::row("D2D1CreateFactory", d2::create_factory, 1), mbi::row("D2D1CreateDevice", d2::create_device), mbi::row("D2D1CreateDeviceContext", d2::create_context),
        mbi::row("D2D1MakeRotateMatrix", d2::rotate, 2), mbi::row("D2D1MakeSkewMatrix", d2::skew, 3), mbi::row("D2D1IsMatrixInvertible", d2::invertible, 4), mbi::row("D2D1InvertMatrix", d2::invert, 5),
        mbi::row("D2D1ConvertColorSpace", d2::convert_color), mbi::row("D2D1SinCos", d2::sine_cosine), mbi::row("D2D1Tan", d2::tangent), mbi::row("D2D1Vec3Length", d2::length3),
        mbi::row("D2D1ComputeMaximumScaleFactor", d2::largest_scale), mbi::row("D2D1GetGradientMeshInteriorPointsFromCoonsPatch", d2::coons),
    };
    return { { "d2d1.dll", exports, std::size(exports), "10.0.19041.1" } };
}
// Without DXGI's, whose objects are another bridge's: the first description of an IID is the one that counts, and that
// bridge knows them whole.
std::vector<mbi_interface> d2d_interfaces() {
    using mbi::interface;
    return {
        interface<ID2D1Resource>,
        interface<ID2D1Image>, interface<ID2D1Bitmap>, interface<ID2D1Bitmap1>, interface<ID2D1GradientStopCollection>,
        interface<ID2D1GradientStopCollection1>, interface<ID2D1Brush>, interface<ID2D1BitmapBrush>, interface<ID2D1BitmapBrush1>,
        interface<ID2D1ImageBrush>, interface<ID2D1SolidColorBrush>, interface<ID2D1LinearGradientBrush>, interface<ID2D1RadialGradientBrush>,
        interface<ID2D1StrokeStyle>, interface<ID2D1StrokeStyle1>, interface<ID2D1Geometry>, interface<ID2D1RectangleGeometry>,
        interface<ID2D1RoundedRectangleGeometry>, interface<ID2D1EllipseGeometry>, interface<ID2D1GeometryGroup>, interface<ID2D1TransformedGeometry>,
        interface<ID2D1GeometrySink>, interface<ID2D1TessellationSink>, interface<ID2D1PathGeometry>, interface<ID2D1PathGeometry1>,
        interface<ID2D1Mesh>, interface<ID2D1Layer>, interface<ID2D1DrawingStateBlock>, interface<ID2D1DrawingStateBlock1>,
        interface<ID2D1RenderTarget>, interface<ID2D1BitmapRenderTarget>, interface<ID2D1HwndRenderTarget>, interface<ID2D1GdiInteropRenderTarget>,
        interface<ID2D1DCRenderTarget>, interface<ID2D1DeviceContext>, interface<ID2D1GeometryRealization>, interface<ID2D1DeviceContext1>,
        interface<ID2D1InkStyle>, interface<ID2D1Ink>, interface<ID2D1GradientMesh>, interface<ID2D1ImageSource>, interface<ID2D1ImageSourceFromWic>,
        interface<ID2D1TransformedImageSource>, interface<ID2D1LookupTable3D>, interface<ID2D1DeviceContext2>, interface<ID2D1SpriteBatch>,
        interface<ID2D1DeviceContext3>, interface<ID2D1SvgGlyphStyle>, interface<ID2D1DeviceContext4>, interface<ID2D1ColorContext>,
        interface<ID2D1Properties>, interface<ID2D1Effect>, interface<ID2D1CommandSink>, interface<ID2D1CommandSink1>, interface<ID2D1CommandList>,
        interface<ID2D1GdiMetafileSink>, interface<ID2D1GdiMetafile>, interface<ID2D1PrintControl>, interface<ID2D1Multithread>,
        interface<ID2D1Device>, interface<ID2D1Device1>, interface<ID2D1Device2>, interface<ID2D1Device3>, interface<ID2D1Device4>,
        interface<ID2D1Factory>, interface<ID2D1Factory1>, interface<ID2D1Factory2>, interface<ID2D1Factory3>, interface<ID2D1Factory4>,
        interface<ID2D1Factory5>,
    };
}
