// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D's targets and device contexts. All are one class, which draws into a bitmap or a command list; what makes a
// window's target different is where its bitmap's pixels go at EndDraw.
#include <CoreFoundation/CoreFoundation.h>
#include <cmath>
#include "d2.hpp"
#include "d2present.hpp"
#include "dwtext.hpp"

namespace d2 {

void desktop_dpi(float *x, float *y) {
    uint64_t v = user("GetDpiForSystem", "I");
    if (v < 24 || v > 1000) v = 96;
    if (x) *x = float(v);
    if (y) *y = float(v);
}
D2D_DRAWING_STATE1 first_state() { D2D_DRAWING_STATE1 s{}; s.transform = IDENTITY; return s; }

class StateBlock final : public Resource<ID2D1DrawingStateBlock1>, public StateCore {
public:
    using Resource::Resource;
    void *other(const GUID &g) override { return g == StateCore::id ? static_cast<StateCore *>(this) : nullptr; }
    void GetDescription(D2D_DRAWING_STATE *out) override { if (out) *out = state; }
    void SetDescription(const D2D_DRAWING_STATE *d) override { if (d) static_cast<D2D_DRAWING_STATE &>(state) = *d; }
    void SetTextRenderingParams(IDWriteRenderingParams *p) override { params = Ref<IDWriteRenderingParams>::share(p); }
    void GetTextRenderingParams(IDWriteRenderingParams **out) override { if (out) *out = Ref<IDWriteRenderingParams>(params).give(); }
    void GetDescription_1(D2D_DRAWING_STATE1 *out) override { if (out) *out = state; }
    void SetDescription_1(const D2D_DRAWING_STATE1 *d) override { if (d) state = *d; }
};
ID2D1DrawingStateBlock1 *new_state(Root *r, const D2D_DRAWING_STATE1 *d, IDWriteRenderingParams *p) {
    auto *b = new StateBlock(r);
    b->state = d ? *d : first_state();
    b->params = Ref<IDWriteRenderingParams>::share(p);
    return b;
}

namespace {
// Of a window: its pixels are kept here, and shown.
class WindowBacking final : public Backing {
    HWND hwnd;
    CF<CFTypeRef> layer;
    UINT width = 0, height = 0;
    bool at_once;
public:
    WindowBacking(HWND h, bool at_once) : hwnd(h), at_once(at_once) {}
    bool shows() override { return true; }
    HRESULT load(Raster &) override { return S_OK; }
    HRESULT store(Raster &r) override {
        if (!r.width || !r.height) return S_OK;
        if (!layer) layer = static_cast<CFTypeRef>(host->window_layer(hwnd));
        if (!layer) return D2DERR_RECREATE_TARGET;      // the window is gone
        if (width != r.width || height != r.height) {
            mbi_layer_config c{};
            c.size = sizeof c;
            c.drawable_width = r.width; c.drawable_height = r.height;
            c.pixel_format = r.format == 28 ? D2_RGBA : D2_BGRA;
            c.color_space = MBI_COLOR_SRGB;
            c.tearing = at_once;
            c.drawable_count = 3;
            c.opaque = 1;
            if (host->layer_configure(hwnd, &c) != MBI_OK) return D2DERR_RECREATE_TARGET;
            width = r.width; height = r.height;
        }
        mbi_window w{};
        w.size = sizeof w;
        if (host->window_info(hwnd, &w) == MBI_OK && !w.visible) return S_OK;
        if (!d2_present(const_cast<void *>(layer.get()), r.at, r.stride, r.width, r.height)) say(MBI_LOG_INFO, "a window's layer had nothing to draw in");
        return S_OK;
    }
};
// Of a DC: what is there comes before drawing, and all goes back after it.
class DcBacking final : public Backing {
    uint64_t dc;
    RECT box;
    GdiPicture picture;
    bool blit(bool in) {
        int w = box.right - box.left, h = box.bottom - box.top;
        if (!picture.pixels && !picture.make(w, h)) return false;
        bool done = in ? gdi("BitBlt", "ikiiiikiiI", picture.dc, 0, 0, w, h, dc, box.left, box.top, 0x00CC0020) : gdi("BitBlt", "ikiiiikiiI", dc, box.left, box.top, w, h, picture.dc, 0, 0, 0x00CC0020);
        gdi("GdiFlush", "i");
        return done;
    }
public:
    DcBacking(uint64_t dc, const RECT &box) : dc(dc), box(box) {}
    bool shows() override { return true; }
    HRESULT load(Raster &r) override {
        if (!blit(true)) return S_OK;                   // one that can't be read
        for (UINT y = 0; y < r.height; y++) memcpy(r.at + size_t(y) * r.stride, picture.pixels + size_t(y) * size_t(picture.width) * 4, size_t(r.width) * 4);
        return S_OK;
    }
    HRESULT store(Raster &r) override {
        if (!picture.pixels && !picture.make(int(r.width), int(r.height))) return E_OUTOFMEMORY;
        for (UINT y = 0; y < r.height; y++) memcpy(picture.pixels + size_t(y) * size_t(picture.width) * 4, r.at + size_t(y) * r.stride, size_t(r.width) * 4);
        return blit(false) ? S_OK : D2DERR_WIN32_ERROR;
    }
};

class Realization final : public Resource<ID2D1GeometryRealization> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B20");
    Ref<ID2D1Geometry> geometry;
    Ref<ID2D1StrokeStyle> style;
    float width = -1;                                   // of the stroke, if it is one
    using Resource::Resource;
    void *other(const GUID &g) override { return g == id ? this : nullptr; }
};
class Layer final : public Resource<ID2D1Layer> {
    D2D_SIZE_F size;
public:
    Layer(Root *r, D2D_SIZE_F s) : Resource(r), size(s) {}
    D2D_SIZE_F *GetSize(D2D_SIZE_F *out) override { *out = size; return out; }
};
class SvgStyle final : public Resource<ID2D1SvgGlyphStyle> {
    Ref<ID2D1Brush> fill, stroke;
    float width = 1, offset = 0;
    std::vector<float> dashes;
public:
    using Resource::Resource;
    HRESULT SetFill(ID2D1Brush *b) override { fill = Ref<ID2D1Brush>::share(b); return S_OK; }
    void GetFill(ID2D1Brush **out) override { if (out) *out = Ref<ID2D1Brush>(fill).give(); }
    HRESULT SetStroke(ID2D1Brush *b, float w, const float *d, UINT n, float o) override { if (n && !d) return E_INVALIDARG; stroke = Ref<ID2D1Brush>::share(b); width = w; offset = o; dashes.assign(d, d + n); return S_OK; }
    UINT GetStrokeDashesCount() override { return UINT(dashes.size()); }
    void GetStroke(ID2D1Brush **out, float *w, float *d, UINT n, float *o) override { if (out) *out = Ref<ID2D1Brush>(stroke).give(); if (w) *w = width; if (o) *o = offset; for (UINT i = 0; d && i < n; i++) d[i] = i < dashes.size() ? dashes[i] : 0; }
};
class Sprites final : public Resource<ID2D1SpriteBatch> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7B21");
    struct Sprite { D2D_RECT to; D2D_RECT_U from; D2D_COLOR color; D2D_MATRIX by; };
    std::vector<Sprite> list;
    using Resource::Resource;
    void *other(const GUID &g) override { return g == id ? this : nullptr; }
    template <class T> static const T *next(const T *p, UINT i, UINT stride) { return reinterpret_cast<const T *>(reinterpret_cast<const uint8_t *>(p) + size_t(i) * stride); }
    HRESULT AddSprites(UINT count, const D2D_RECT *to, const D2D_RECT_U *from, const D2D_COLOR *colors, const D2D_MATRIX *by, UINT ts, UINT fs, UINT cs, UINT bs) override {
        if (!to && count) return E_INVALIDARG;
        size_t first = list.size();
        list.resize(first + count, { {}, { 0, 0, ~0u, ~0u }, { 1, 1, 1, 1 }, IDENTITY });
        return SetSprites(UINT(first), count, to, from, colors, by, ts, fs, cs, bs);
    }
    HRESULT SetSprites(UINT first, UINT count, const D2D_RECT *to, const D2D_RECT_U *from, const D2D_COLOR *colors, const D2D_MATRIX *by, UINT ts, UINT fs, UINT cs, UINT bs) override {
        if (first + uint64_t(count) > list.size()) return E_INVALIDARG;
        for (UINT i = 0; i < count; i++) {
            auto &s = list[first + i];
            if (to) s.to = *next(to, i, ts);
            if (from) s.from = *next(from, i, fs);
            if (colors) s.color = *next(colors, i, cs);
            if (by) s.by = *next(by, i, bs);
        }
        return S_OK;
    }
    HRESULT GetSprites(UINT first, UINT count, D2D_RECT *to, D2D_RECT_U *from, D2D_COLOR *colors, D2D_MATRIX *by) override {
        if (first + uint64_t(count) > list.size()) return E_INVALIDARG;
        for (UINT i = 0; i < count; i++) { auto &s = list[first + i]; if (to) to[i] = s.to; if (from) from[i] = s.from; if (colors) colors[i] = s.color; if (by) by[i] = s.by; }
        return S_OK;
    }
    UINT GetSpriteCount() override { return UINT(list.size()); }
    void Clear() override { list.clear(); }
};

enum Kind { Context_, Plain_, Bitmap_, Window_, Dc_ };
class Target;
// What a text layout draws with.
class TextDrawer final : public Object<IDWriteTextRenderer1> {
    Target &t;
    ID2D1Brush *usual;
    UINT options, palette;
    ID2D1Brush *brush_of(IUnknown *effect, Ref<ID2D1Brush> &hold) {
        ID2D1Brush *b = nullptr;
        if (!effect || effect->QueryInterface(mbi::iid<ID2D1Brush>, { reinterpret_cast<void **>(&b) }) < 0) return usual;
        hold = b;
        return b;
    }
    template <class F> HRESULT turned(float x, float y, UINT angle, F work);
    HRESULT bar(float x, float y, float width, float thickness, IUnknown *effect);
public:
    TextDrawer(Target &t, ID2D1Brush *b, UINT options, UINT palette) : t(t), usual(b), options(options), palette(palette) {}
    HRESULT IsPixelSnappingDisabled(void *, BOOL *out) override { *out = options & 1; return S_OK; }
    HRESULT GetCurrentTransform(void *, DWRITE_MATRIX *out) override;
    HRESULT GetPixelsPerDip(void *, float *out) override;
    HRESULT DrawGlyphRun(void *, float x, float y, UINT measuring, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, IUnknown *effect) override;
    HRESULT DrawUnderline(void *, float x, float y, const DWRITE_UNDERLINE *u, IUnknown *effect) override { return bar(x, y + u->offset, u->width, u->thickness, effect); }
    HRESULT DrawStrikethrough(void *, float x, float y, const DWRITE_STRIKETHROUGH *s, IUnknown *effect) override { return bar(x, y + s->offset, s->width, s->thickness, effect); }
    HRESULT DrawInlineObject(void *context, float x, float y, IDWriteInlineObject *o, BOOL sideways, BOOL left, IUnknown *effect) override { return o->Draw(context, this, x, y, sideways, left, effect); }
    HRESULT DrawGlyphRun_1(void *c, float x, float y, UINT angle, UINT measuring, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, IUnknown *effect) override { return turned(x, y, angle, [&] { return DrawGlyphRun(c, x, y, measuring, run, about, effect); }); }
    HRESULT DrawUnderline_1(void *c, float x, float y, UINT angle, const DWRITE_UNDERLINE *u, IUnknown *effect) override { return turned(x, y, angle, [&] { return DrawUnderline(c, x, y, u, effect); }); }
    HRESULT DrawStrikethrough_1(void *c, float x, float y, UINT angle, const DWRITE_STRIKETHROUGH *s, IUnknown *effect) override { return turned(x, y, angle, [&] { return DrawStrikethrough(c, x, y, s, effect); }); }
    HRESULT DrawInlineObject_1(void *c, float x, float y, UINT angle, IDWriteInlineObject *o, BOOL sideways, BOOL left, IUnknown *effect) override { return turned(x, y, angle, [&] { return DrawInlineObject(c, x, y, o, sideways, left, effect); }); }
};

class Target final : public Resource<ID2D1DeviceContext4, ID2D1HwndRenderTarget, ID2D1BitmapRenderTarget, ID2D1DCRenderTarget, ID2D1GdiInteropRenderTarget>, public TargetCore {
    using Self = Resource<ID2D1DeviceContext4, ID2D1HwndRenderTarget, ID2D1BitmapRenderTarget, ID2D1DCRenderTarget, ID2D1GdiInteropRenderTarget>;
public:
    Kind kind;
    Ref<ID2D1Device4> device;
    Ref<ID2D1Image> image;                              // what is drawn into
    Held<BitmapCore> bitmap;
    Held<ListCore> list;
    D2D_RENDER_TARGET_PROPERTIES how{};
    HWND hwnd = 0;
    UINT present = 0;
    D2D_DRAWING_STATE1 state = first_state();
    Ref<IDWriteRenderingParams> params;
    D2D_RENDERING_CONTROLS controls{ 1, { 0, 0 } };
    float dpi_x = 96, dpi_y = 96;
    bool drawing = false, fresh = false;                // fresh: nothing was drawn yet, and what was there isn't read
    HRESULT error = S_OK;
    uint64_t error_tag1 = 0, error_tag2 = 0;
    std::unique_ptr<Painter> painter;
    std::unique_ptr<Drawer> recorder;
    std::vector<bool> pushed;                           // whether each was a layer
    std::unique_ptr<GdiPicture> lent;                   // while the program has a DC

    Target(Root *r, Kind k) : Resource(r), kind(k) {}
    ~Target() override { if (bitmap) bitmap->target = false; }
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        bool no = (iid == mbi::iid<ID2D1HwndRenderTarget> && kind != Window_) || (iid == mbi::iid<ID2D1BitmapRenderTarget> && kind != Bitmap_) || (iid == mbi::iid<ID2D1DCRenderTarget> && kind != Dc_);
        if (!no) return Self::QueryInterface(iid, out);
        if (!out) return E_POINTER;
        *out = nullptr;
        return E_NOINTERFACE;
    }
    void *other(const GUID &g) override { if (g == TargetCore::id) return static_cast<TargetCore *>(this); no_interface("ID2D1RenderTarget", g); return nullptr; }
    ID2D1RenderTarget *face() { return static_cast<ID2D1DeviceContext4 *>(this); }

    // Errors are kept until EndDraw, with the tags of the call that had the first.
    void fail(HRESULT r) { if (r < 0 && error >= 0) { error = r; error_tag1 = state.tag1; error_tag2 = state.tag2; } }
    Drawer *go(bool clears = false) {
        if (!drawing) { fail(D2DERR_WRONG_STATE); return nullptr; }
        if (error < 0) return nullptr;
        if (list) return recorder.get();
        if (!painter) { fail(image ? D2DERR_WRONG_STATE : D2DERR_INVALID_TARGET); return nullptr; }
        if (fresh) {
            fresh = false;
            if (clears && pushed.empty()) bitmap->seen = BitmapCore::epoch;
            else if (HRESULT r = bitmap->ready(); r < 0) { fail(r); return nullptr; }
        }
        return painter.get();
    }
    bool ours(ID2D1Resource *o) {
        if (!o) { fail(E_INVALIDARG); return false; }
        ID2D1Factory *f = nullptr;
        o->GetFactory(&f);
        bool same = f == root_face(root.get());
        if (f) f->Release();
        if (!same) fail(D2DERR_WRONG_FACTORY);
        return same;
    }
    bool may(ID2D1Resource *o) { return !o || ours(o); }
    template <class F> void draw(F f) { if (Drawer *d = go()) fail(f(*d)); }
    void set(const D2D_DRAWING_STATE1 &s, bool all = false) {
        Drawer *d = drawing ? list ? recorder.get() : static_cast<Drawer *>(painter.get()) : nullptr;
        D2D_DRAWING_STATE1 before = std::exchange(state, s);
        if (!d) return;
        if (all || before.unitMode != s.unitMode) d->units(s.unitMode);
        if (all || before.antialiasMode != s.antialiasMode) d->antialias(s.antialiasMode);
        if (all || before.textAntialiasMode != s.textAntialiasMode) d->text_antialias(s.textAntialiasMode);
        if (all || before.tag1 != s.tag1 || before.tag2 != s.tag2) d->tags(s.tag1, s.tag2);
        if (all || memcmp(&before.transform, &s.transform, sizeof s.transform)) d->transform(s.transform);
        if (all || before.primitiveBlend != s.primitiveBlend) d->blend(s.primitiveBlend);
    }
    void open() {                                       // a drawer for the image that there is
        painter = nullptr; recorder = nullptr;
        if (list) { recorder = new_recorder(list); D2D_DRAWING_STATE1 now = state; state = first_state(); set(now, !list->calls.empty()); if (params) recorder->text_params(params.get()); }
        else if (bitmap) {
            bitmap->target = true;
            fresh = bitmap->backing != nullptr;
            painter = std::make_unique<Painter>(bitmap->raster, CGAffineTransformMakeScale(double(dpi_x) / 96, double(dpi_y) / 96));
            painter->dpi = { double(dpi_x) / 96, double(dpi_y) / 96 };
            set(state, true);
        }
    }
    void shut(bool end) {
        if (!pushed.empty()) { fail(D2DERR_PUSH_POP_UNBALANCED); while (!pushed.empty()) { Drawer *d = list ? recorder.get() : static_cast<Drawer *>(painter.get()); if (d) { if (pushed.back()) d->pop_layer(); else d->pop_clip(); } pushed.pop_back(); } }
        bool drew = painter && !fresh;
        painter = nullptr; recorder = nullptr;
        if (!bitmap) return;
        bitmap->target = false;
        if (bitmap->backing && drew && (end || !bitmap->backing->shows())) fail(bitmap->store());
    }
    void use(ID2D1Image *i) {
        image = Ref<ID2D1Image>::share(i);
        bitmap = Held<BitmapCore>(i);
        list = Held<ListCore>(i);
    }
    std::shared_ptr<Raster> look() override { Hold hold(root.get()); if (!bitmap) return nullptr; if (!drawing || fresh) { if (bitmap->ready() < 0) return nullptr; fresh = false; } return bitmap->raster; }
    Scale scale() const { return { double(dpi_x) / 96, double(dpi_y) / 96 }; }

    // Resources.
    static Properties from(const D2D_BITMAP_PROPERTIES *p) { Properties h; if (p) { h.format = p->pixelFormat.format; h.alpha = p->pixelFormat.alphaMode; h.dpi_x = p->dpiX; h.dpi_y = p->dpiY; } return h; }
    static Properties from(const D2D_BITMAP_PROPERTIES1 *p) {
        Properties h = from(reinterpret_cast<const D2D_BITMAP_PROPERTIES *>(p));
        if (p) { h.options = p->bitmapOptions; h.color = Ref<ID2D1ColorContext>::share(p->colorContext); }
        return h;
    }
    template <class T> static HRESULT as(HRESULT r, ID2D1Bitmap1 *b, T **out) { *out = b; return r; }
    HRESULT CreateBitmap(D2D_SIZE_U size, const void *from_, UINT pitch, const D2D_BITMAP_PROPERTIES *p, ID2D1Bitmap **out) override {
        if (!out) return E_INVALIDARG;
        ID2D1Bitmap1 *b = nullptr;
        return as(bitmap_of(root.get(), size, from_, pitch, from(p), &b), b, out);
    }
    HRESULT CreateBitmapFromWicBitmap(IWICBitmapSource *s, const D2D_BITMAP_PROPERTIES *p, ID2D1Bitmap **out) override { if (!out) return E_INVALIDARG; ID2D1Bitmap1 *b = nullptr; return as(bitmap_of_wic(root.get(), s, from(p), &b), b, out); }
    HRESULT CreateSharedBitmap(const GUID &iid, IUnknown *data, const D2D_BITMAP_PROPERTIES *p, ID2D1Bitmap **out) override { Properties h = from(p); return shared_bitmap(root.get(), iid, data, p ? &h : nullptr, out); }
    HRESULT CreateBitmapBrush(ID2D1Bitmap *b, const D2D_BITMAP_BRUSH_PROPERTIES *p, const D2D_BRUSH_PROPERTIES *q, ID2D1BitmapBrush **out) override { if (!out) return E_INVALIDARG; *out = new_bitmap_brush(root.get(), b, p, q); return S_OK; }
    HRESULT CreateSolidColorBrush(const D2D_COLOR *c, const D2D_BRUSH_PROPERTIES *p, ID2D1SolidColorBrush **out) override { if (!out) return E_INVALIDARG; *out = nullptr; if (!c) return E_INVALIDARG; *out = new_solid(root.get(), *c, p); return S_OK; }
    HRESULT CreateGradientStopCollection(const D2D_GRADIENT_STOP *s, UINT n, UINT gamma, UINT extend, ID2D1GradientStopCollection **out) override {
        if (!out) return E_INVALIDARG;
        ID2D1GradientStopCollection1 *c = nullptr;
        HRESULT r = new_stops(root.get(), s, n, gamma, extend, gamma == 1 ? 2 : 1, 1, 1, 0, &c);
        *out = c;
        return r;
    }
    HRESULT CreateLinearGradientBrush(const D2D_LINEAR_GRADIENT *g, const D2D_BRUSH_PROPERTIES *p, ID2D1GradientStopCollection *s, ID2D1LinearGradientBrush **out) override { if (!g) return E_INVALIDARG; return new_linear(root.get(), *g, p, s, out); }
    HRESULT CreateRadialGradientBrush(const D2D_RADIAL_GRADIENT *g, const D2D_BRUSH_PROPERTIES *p, ID2D1GradientStopCollection *s, ID2D1RadialGradientBrush **out) override { if (!g) return E_INVALIDARG; return new_radial(root.get(), *g, p, s, out); }
    HRESULT CreateCompatibleRenderTarget(const D2D_SIZE_F *size, const D2D_SIZE_U *pixels, const D2D_PIXEL_FORMAT *format, UINT options, ID2D1BitmapRenderTarget **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        D2D_SIZE_F own;
        GetSize(&own);
        D2D_SIZE_U px;
        float x = dpi_x, y = dpi_y;
        if (pixels) { px = *pixels; if (size && size->width > 0 && size->height > 0) { x = float(px.width) * 96 / size->width; y = float(px.height) * 96 / size->height; } }
        else {
            D2D_SIZE_F s = size ? *size : own;
            if (!(s.width >= 0) || !(s.height >= 0)) return E_INVALIDARG;
            px = { UINT(ceil(double(s.width) * double(x) / 96 - 1e-4)), UINT(ceil(double(s.height) * double(y) / 96 - 1e-4)) };
            if (s.width > 0 && s.height > 0) { x = float(px.width) * 96 / s.width; y = float(px.height) * 96 / s.height; }
        }
        D2D_PIXEL_FORMAT f = format ? *format : D2D_PIXEL_FORMAT{ 0, 0 }, mine;
        GetPixelFormat(&mine);
        Properties p;
        p.format = f.format ? f.format : mine.format ? mine.format : 87;
        p.alpha = f.alphaMode ? f.alphaMode : 1;
        p.dpi_x = x; p.dpi_y = y; p.options = 1 | (options & 1 ? 8 : 0);
        ID2D1Bitmap1 *b = nullptr;
        if (HRESULT r = bitmap_of(root.get(), px, nullptr, 0, p, &b); r < 0) return r;
        auto *t = new Target(root.get(), Bitmap_);
        t->how.usage = options & 1 ? 2 : 0;
        t->dpi_x = x; t->dpi_y = y;
        t->use(b);
        b->Release();
        *out = t;
        return S_OK;
    }
    HRESULT CreateLayer(const D2D_SIZE_F *size, ID2D1Layer **out) override { if (!out) return E_INVALIDARG; *out = new Layer(root.get(), size ? *size : D2D_SIZE_F{ 0, 0 }); return S_OK; }
    HRESULT CreateMesh(ID2D1Mesh **out) override { if (!out) return E_INVALIDARG; *out = new_mesh(root.get()); return S_OK; }
    HRESULT GetBitmap(ID2D1Bitmap **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        return image ? image->QueryInterface(mbi::iid<ID2D1Bitmap>, { reinterpret_cast<void **>(out) }) : E_FAIL;
    }

    // Drawing.
    void DrawLine(D2D_POINT a, D2D_POINT b, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { Hold h(root.get()); if (ours(brush) && may(style)) draw([&](Drawer &d) { return d.line(a, b, brush, width, style); }); }
    void DrawRectangle(const D2D_RECT *r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { Hold h(root.get()); if (r && ours(brush) && may(style)) draw([&](Drawer &d) { return d.draw(*r, brush, width, style); }); }
    void FillRectangle(const D2D_RECT *r, ID2D1Brush *brush) override { Hold h(root.get()); if (r && ours(brush)) draw([&](Drawer &d) { return d.fill(*r, brush); }); }
    template <class G> void shape(G *made, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) {
        Ref<G> g(made);
        if (ours(brush) && may(style)) draw([&](Drawer &d) { return width < 0 ? d.fill(g.get(), brush, nullptr) : d.draw(g.get(), brush, width, style); });
    }
    void DrawRoundedRectangle(const D2D_ROUNDED_RECT *r, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { Hold h(root.get()); if (r) shape(new_rounded(root.get(), *r), brush, std::max(0.0f, width), style); }
    void FillRoundedRectangle(const D2D_ROUNDED_RECT *r, ID2D1Brush *brush) override { Hold h(root.get()); if (r) shape(new_rounded(root.get(), *r), brush, -1, nullptr); }
    void DrawEllipse(const D2D_ELLIPSE *e, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { Hold h(root.get()); if (e) shape(new_ellipse(root.get(), *e), brush, std::max(0.0f, width), style); }
    void FillEllipse(const D2D_ELLIPSE *e, ID2D1Brush *brush) override { Hold h(root.get()); if (e) shape(new_ellipse(root.get(), *e), brush, -1, nullptr); }
    void DrawGeometry(ID2D1Geometry *g, ID2D1Brush *brush, float width, ID2D1StrokeStyle *style) override { Hold h(root.get()); if (ours(g) && ours(brush) && may(style)) draw([&](Drawer &d) { return d.draw(g, brush, width, style); }); }
    void FillGeometry(ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity) override {
        Hold h(root.get());
        if (!ours(g) || !ours(brush) || !may(opacity)) return;
        if (opacity) {                                  // only a bitmap brush can have one
            ID2D1BitmapBrush *b = nullptr;
            if (brush->QueryInterface(mbi::iid<ID2D1BitmapBrush>, { reinterpret_cast<void **>(&b) }) < 0) { fail(D2DERR_INCOMPATIBLE_BRUSH_TYPES); return; }
            b->Release();
        }
        draw([&](Drawer &d) { return d.fill(g, brush, opacity); });
    }
    void FillMesh(ID2D1Mesh *m, ID2D1Brush *brush) override { Hold h(root.get()); if (ours(m) && ours(brush)) draw([&](Drawer &d) { return state.antialiasMode == 1 ? d.mesh(m, brush) : D2DERR_WRONG_STATE; }); }
    void FillOpacityMask(ID2D1Bitmap *m, ID2D1Brush *brush, UINT, const D2D_RECT *to, const D2D_RECT *from) override { FillOpacityMask_1(m, brush, to, from); }
    void FillOpacityMask_1(ID2D1Bitmap *m, ID2D1Brush *brush, const D2D_RECT *to, const D2D_RECT *from) override { Hold h(root.get()); if (ours(m) && ours(brush)) draw([&](Drawer &d) { return state.antialiasMode == 1 ? d.mask(m, brush, to, from) : D2DERR_WRONG_STATE; }); }
    void DrawBitmap(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from) override { DrawBitmap_1(b, to, opacity, interpolation, from, nullptr); }
    void DrawBitmap_1(ID2D1Bitmap *b, const D2D_RECT *to, float opacity, UINT interpolation, const D2D_RECT *from, const D2D_MATRIX4 *perspective) override { Hold h(root.get()); if (ours(b)) draw([&](Drawer &d) { return d.bitmap(b, to, opacity, interpolation, from, perspective); }); }
    void DrawImage(ID2D1Image *i, const D2D_POINT *to, const D2D_RECT *part, UINT interpolation, UINT composite) override { Hold h(root.get()); if (ours(i)) draw([&](Drawer &d) { return d.image(i, to, part, interpolation, composite); }); }
    void DrawText(const WCHAR *text, UINT count, IDWriteTextFormat *format, const D2D_RECT *box, ID2D1Brush *brush, UINT options, UINT measuring) override { DrawText_1(text, count, format, box, brush, nullptr, 0, options, measuring); }
    void DrawText_1(const WCHAR *text, UINT count, IDWriteTextFormat *format, const D2D_RECT *box, ID2D1Brush *brush, ID2D1SvgGlyphStyle *style, UINT palette, UINT options, UINT measuring) override {
        if (!text || !format || !box) { fail(E_INVALIDARG); return; }
        dw::GdiLike g;
        g.on = measuring != 0; g.natural = measuring == 2; g.pixel = 96 / double(dpi_y);
        IDWriteTextLayout *l = nullptr;
        HRESULT r = dw::new_layout(text, count, format, std::max(0.0f, box->right - box->left), std::max(0.0f, box->bottom - box->top), g, &l);
        if (r < 0) { fail(r); return; }
        Ref<IDWriteTextLayout> hold(l);
        DrawTextLayout_1({ box->left, box->top }, l, brush, style, palette, options);
    }
    void DrawTextLayout(D2D_POINT at, IDWriteTextLayout *l, ID2D1Brush *brush, UINT options) override { DrawTextLayout_1(at, l, brush, nullptr, 0, options); }
    void DrawTextLayout_1(D2D_POINT at, IDWriteTextLayout *l, ID2D1Brush *brush, ID2D1SvgGlyphStyle *, UINT palette, UINT options) override {
        Hold h(root.get());
        if (!l) { fail(E_INVALIDARG); return; }
        if (!ours(brush) || !go()) return;
        D2D_RECT box = { at.x, at.y, at.x + l->GetMaxWidth(), at.y + l->GetMaxHeight() };
        if (options & 2) PushAxisAlignedClip(&box, 0);
        Ref<TextDrawer> d(new TextDrawer(*this, brush, options, palette));
        fail(l->Draw(nullptr, d.get(), at.x, at.y));
        if (options & 2) PopAxisAlignedClip();
    }
    void DrawGlyphRun(D2D_POINT at, const DWRITE_GLYPH_RUN *run, ID2D1Brush *brush, UINT measuring) override { DrawGlyphRun_1(at, run, nullptr, brush, measuring); }
    void DrawGlyphRun_1(D2D_POINT at, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, ID2D1Brush *brush, UINT measuring) override { Hold h(root.get()); if (!run) fail(E_INVALIDARG); else if (ours(brush)) draw([&](Drawer &d) { return d.glyphs(at, *run, about, brush, measuring); }); }

    // State.
    void SetTransform(const D2D_MATRIX *m) override { Hold h(root.get()); auto s = state; s.transform = m ? *m : IDENTITY; set(s); }
    void GetTransform(D2D_MATRIX *out) override { if (out) *out = state.transform; }
    void SetAntialiasMode(UINT v) override { if (v > 1) return; Hold h(root.get()); auto s = state; s.antialiasMode = v; set(s); }
    UINT GetAntialiasMode() override { return state.antialiasMode; }
    void SetTextAntialiasMode(UINT v) override { if (v > 3) return; Hold h(root.get()); auto s = state; s.textAntialiasMode = v; set(s); }
    UINT GetTextAntialiasMode() override { return state.textAntialiasMode; }
    void SetTextRenderingParams(IDWriteRenderingParams *p) override { Hold h(root.get()); params = Ref<IDWriteRenderingParams>::share(p); if (drawing && recorder) recorder->text_params(p); }
    void GetTextRenderingParams(IDWriteRenderingParams **out) override { if (out) *out = Ref<IDWriteRenderingParams>(params).give(); }
    void SetTags(uint64_t a, uint64_t b) override { Hold h(root.get()); auto s = state; s.tag1 = a; s.tag2 = b; set(s); }
    void GetTags(uint64_t *a, uint64_t *b) override { if (a) *a = state.tag1; if (b) *b = state.tag2; }
    void PushLayer(const D2D_LAYER_PARAMETERS *p, ID2D1Layer *layer) override { if (!p) return; D2D_LAYER_PARAMETERS l = *p; l.layerOptions = 0; PushLayer_1(&l, layer); }
    void PushLayer_1(const D2D_LAYER_PARAMETERS *p, ID2D1Layer *layer) override {
        Hold h(root.get());
        if (!p || !may(layer) || !may(p->geometricMask) || !may(p->opacityBrush)) return;
        if (Drawer *d = go()) { fail(d->push_layer(*p)); pushed.push_back(true); }
    }
    void pop(bool layer) {
        Hold h(root.get());
        Drawer *d = go();
        if (!d) return;
        if (pushed.empty() || pushed.back() != layer) { fail(D2DERR_POP_CALL_DID_NOT_MATCH_PUSH); return; }
        pushed.pop_back();
        fail(layer ? d->pop_layer() : d->pop_clip());
    }
    void PopLayer() override { pop(true); }
    void PushAxisAlignedClip(const D2D_RECT *r, UINT antialias) override { Hold h(root.get()); if (!r) return; if (Drawer *d = go()) { fail(d->push_clip(*r, antialias)); pushed.push_back(false); } }
    void PopAxisAlignedClip() override { pop(false); }
    HRESULT Flush(uint64_t *a, uint64_t *b) override {
        Hold h(root.get());
        if (a) *a = error_tag1;
        if (b) *b = error_tag2;
        if (error >= 0 && drawing && painter && !fresh && bitmap && bitmap->backing && !bitmap->backing->shows()) fail(bitmap->store());
        return error;
    }
    void SaveDrawingState(ID2D1DrawingStateBlock *b) override { Held<StateCore> s(b); if (!s) return; s->state = state; s->params = params; }
    void RestoreDrawingState(ID2D1DrawingStateBlock *b) override { Hold h(root.get()); Held<StateCore> s(b); if (!s) return; set(s->state); SetTextRenderingParams(s->params.get()); }
    void Clear(const D2D_COLOR *c) override { Hold h(root.get()); if (Drawer *d = go(true)) fail(d->clear(c)); }
    void BeginDraw() override {
        Hold h(root.get());
        if (drawing) { fail(D2DERR_WRONG_STATE); return; }
        BitmapCore::epoch++;
        drawing = true;
        if (list && list->closed) fail(D2DERR_WRONG_STATE);
        open();
    }
    HRESULT EndDraw(uint64_t *a, uint64_t *b) override {
        Hold h(root.get());
        if (!drawing) { if (error >= 0) fail(D2DERR_WRONG_STATE); }
        else {
            if (kind == Dc_ && !image) fail(D2DERR_WRONG_STATE);
            shut(true);
            drawing = false;
        }
        if (a) *a = error < 0 ? error_tag1 : 0;
        if (b) *b = error < 0 ? error_tag2 : 0;
        HRESULT r = error;
        error = S_OK; error_tag1 = error_tag2 = 0;
        return r;
    }
    D2D_PIXEL_FORMAT *GetPixelFormat(D2D_PIXEL_FORMAT *out) override { *out = bitmap ? D2D_PIXEL_FORMAT{ bitmap->raster->format, bitmap->raster->alpha } : kind == Dc_ ? how.pixelFormat : D2D_PIXEL_FORMAT{ 0, 0 }; return out; }
    void SetDpi(float x, float y) override {
        Hold h(root.get());
        if (x == 0 && y == 0) { x = y = 96; if (kind != Context_) desktop_dpi(&x, &y); }
        if (!(x > 0) || !(y > 0)) return;
        dpi_x = x; dpi_y = y;
        if (painter) {
            // What was pushed stays as it is.
            if (pushed.empty()) { bool was = fresh; open(); fresh = was; }
        }
    }
    void GetDpi(float *x, float *y) override { if (x) *x = dpi_x; if (y) *y = dpi_y; }
    D2D_SIZE_F *GetSize(D2D_SIZE_F *out) override { D2D_SIZE_U p; GetPixelSize(&p); *out = { float(p.width) * 96 / dpi_x, float(p.height) * 96 / dpi_y }; return out; }
    D2D_SIZE_U *GetPixelSize(D2D_SIZE_U *out) override { *out = bitmap ? D2D_SIZE_U{ bitmap->raster->width, bitmap->raster->height } : D2D_SIZE_U{ 0, 0 }; return out; }
    UINT GetMaximumBitmapSize() override { return 16384; }
    BOOL IsSupported(const D2D_RENDER_TARGET_PROPERTIES *p) override {
        if (!p || p->type > 2) return 0;
        D2D_PIXEL_FORMAT m;
        GetPixelFormat(&m);
        return (!p->pixelFormat.format || p->pixelFormat.format == m.format) && (!p->pixelFormat.alphaMode || p->pixelFormat.alphaMode == m.alphaMode) && (!(p->usage & 2) || how.usage & 2);
    }

    // A window's.
    UINT CheckWindowState() override { mbi_window w{}; w.size = sizeof w; return host->window_info(hwnd, &w) == MBI_OK && w.occluded ? 1 : 0; }
    HRESULT Resize(const D2D_SIZE_U *size) override {
        if (!size) return E_INVALIDARG;
        Hold h(root.get());
        if (drawing) return D2DERR_WRONG_STATE;
        if (size->width > 16384 || size->height > 16384) return D2DERR_MAX_TEXTURE_SIZE_EXCEEDED;
        return room(*size);
    }
    HRESULT room(D2D_SIZE_U size) {
        Properties p;
        p.format = how.pixelFormat.format; p.alpha = how.pixelFormat.alphaMode; p.dpi_x = dpi_x; p.dpi_y = dpi_y; p.options = 3;
        std::unique_ptr<Backing> back = bitmap ? std::move(bitmap->backing) : std::make_unique<WindowBacking>(hwnd, present & 2);
        Ref<ID2D1Bitmap1> b(new_bitmap(root.get(), std::make_shared<Raster>(size.width, size.height, p.format, p.alpha), p, std::move(back)));
        use(b.get());
        return S_OK;
    }
    HWND GetHwnd() override { return hwnd; }
    HRESULT BindDC(HANDLE dc, const RECT *box) override {
        if (!dc || !box || box->right < box->left || box->bottom < box->top) return E_INVALIDARG;
        Hold h(root.get());
        if (drawing) return D2DERR_WRONG_STATE;
        Properties p;
        p.format = how.pixelFormat.format; p.alpha = how.pixelFormat.alphaMode; p.dpi_x = dpi_x; p.dpi_y = dpi_y; p.options = 3;
        Ref<ID2D1Bitmap1> b(new_bitmap(root.get(), std::make_shared<Raster>(UINT(box->right - box->left), UINT(box->bottom - box->top), p.format, p.alpha), p, std::make_unique<DcBacking>(dc, *box)));
        use(b.get());
        return S_OK;
    }

    // A DC for GDI, between BeginDraw and EndDraw.
    HRESULT GetDC(UINT mode, mbi::out<HANDLE> out) override {
        if (!out || mode > 1) return E_INVALIDARG;
        *out = 0;
        Hold h(root.get());
        if (!drawing || lent) return D2DERR_WRONG_STATE;
        if (!pushed.empty()) { fail(D2DERR_RENDER_TARGET_HAS_LAYER_OR_CLIPRECT); return D2DERR_RENDER_TARGET_HAS_LAYER_OR_CLIPRECT; }
        if (!bitmap || !(how.usage & 2 || bitmap->options & 8) || (bitmap->raster->format != 87 && bitmap->raster->format != 88)) return D2DERR_TARGET_NOT_GDI_COMPATIBLE;
        if (!go()) return error;
        auto p = std::make_unique<GdiPicture>();
        auto &r = *bitmap->raster;
        if (!r.width || !r.height || !p->make(int(r.width), int(r.height))) return E_OUTOFMEMORY;
        for (UINT y = 0; y < r.height; y++) { uint8_t *to = p->pixels + size_t(y) * r.width * 4; if (mode) memset(to, 0, size_t(r.width) * 4); else memcpy(to, r.at + size_t(y) * r.stride, size_t(r.width) * 4); }
        lent = std::move(p);
        *out = lent->dc;
        return S_OK;
    }
    HRESULT ReleaseDC(const RECT *changed) override {
        Hold h(root.get());
        if (!lent) return D2DERR_WRONG_STATE;
        gdi("GdiFlush", "i");
        auto &r = *bitmap->raster;
        int w = int(r.width), height = int(r.height);
        RECT c = changed ? RECT{ std::clamp(changed->left, 0, w), std::clamp(changed->top, 0, height), std::clamp(changed->right, 0, w), std::clamp(changed->bottom, 0, height) } : RECT{ 0, 0, w, height };
        for (int y = c.top; y < c.bottom && c.right > c.left; y++) memcpy(r.at + size_t(y) * r.stride + size_t(c.left) * 4, lent->pixels + (size_t(y) * r.width + size_t(c.left)) * 4, size_t(c.right - c.left) * 4);
        lent = nullptr;
        return S_OK;
    }

    // The device context's own.
    HRESULT CreateBitmap_1(D2D_SIZE_U size, const void *from_, UINT pitch, const D2D_BITMAP_PROPERTIES1 *p, ID2D1Bitmap1 **out) override { return bitmap_of(root.get(), size, from_, pitch, from(p), out); }
    HRESULT CreateBitmapFromWicBitmap_1(IWICBitmapSource *s, const D2D_BITMAP_PROPERTIES1 *p, ID2D1Bitmap1 **out) override { return bitmap_of_wic(root.get(), s, from(p), out); }
    HRESULT CreateColorContext(UINT space, const BYTE *profile, UINT size, ID2D1ColorContext **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (space > 2 || (space == 0) != (profile && size)) return E_INVALIDARG;
        *out = new_color_context(root.get(), space, profile, size);
        return S_OK;
    }
    HRESULT CreateColorContextFromFilename(const WCHAR *path, ID2D1ColorContext **out) override {
        if (!out || !path) return E_INVALIDARG;
        *out = nullptr;
        Ref<IWICColorContext> c(wic::new_color_context());
        if (HRESULT r = c->InitializeFromFilename(path); r < 0) return r;
        return CreateColorContextFromWicColorContext(c.get(), out);
    }
    HRESULT CreateColorContextFromWicColorContext(IWICColorContext *c, ID2D1ColorContext **out) override {
        if (!out || !c) return E_INVALIDARG;
        *out = nullptr;
        UINT type = 0, n = 0;
        if (HRESULT r = c->GetType(&type); r < 0) return r;
        if (type == 2) { UINT v = 0; c->GetExifColorSpace(&v); *out = new_color_context(root.get(), 1, nullptr, 0); return S_OK; }
        if (HRESULT r = c->GetProfileBytes(0, nullptr, &n); r < 0) return r;
        Bytes b(n);
        if (HRESULT r = c->GetProfileBytes(n, b.data(), &n); r < 0) return r;
        *out = new_color_context(root.get(), 0, b.data(), n);
        return S_OK;
    }
    HRESULT CreateBitmapFromDxgiSurface(IDXGISurface *s, const D2D_BITMAP_PROPERTIES1 *p, ID2D1Bitmap1 **out) override { Properties how = from(p); if (!p) how.options = surface_options(s); return bitmap_of_surface(root.get(), s, how, out); }
    HRESULT CreateEffect(const GUID &id, ID2D1Effect **out) override { return new_effect(root.get(), id, out); }
    HRESULT CreateGradientStopCollection_1(const D2D_GRADIENT_STOP *s, UINT n, UINT before, UINT after, UINT precision, UINT extend, UINT mode, ID2D1GradientStopCollection1 **out) override { return new_stops(root.get(), s, n, before == 2 ? 1 : 0, extend, before, after, precision, mode, out); }
    HRESULT CreateImageBrush(ID2D1Image *i, const D2D_IMAGE_BRUSH_PROPERTIES *p, const D2D_BRUSH_PROPERTIES *q, ID2D1ImageBrush **out) override { if (!out) return E_INVALIDARG; *out = nullptr; if (!p) return E_INVALIDARG; *out = new_image_brush(root.get(), i, *p, q); return S_OK; }
    HRESULT CreateBitmapBrush_1(ID2D1Bitmap *b, const D2D_BITMAP_BRUSH_PROPERTIES *p, const D2D_BRUSH_PROPERTIES *q, ID2D1BitmapBrush1 **out) override { if (!out) return E_INVALIDARG; *out = new_bitmap_brush(root.get(), b, p, q); return S_OK; }
    HRESULT CreateCommandList(ID2D1CommandList **out) override { if (!out) return E_INVALIDARG; *out = new_list(root.get()); return S_OK; }
    BOOL IsDxgiFormatSupported(UINT f) override { return loadable(f); }
    BOOL IsBufferPrecisionSupported(UINT p) override { return p >= 1 && p <= 5; }
    HRESULT GetImageLocalBounds(ID2D1Image *i, D2D_RECT *out) override { Hold h(root.get()); Held<ImageCore> c(i); if (!c || !out) return E_INVALIDARG; *out = d2(c->bounds(scale())); return S_OK; }
    HRESULT GetImageWorldBounds(ID2D1Image *i, D2D_RECT *out) override { Hold h(root.get()); Held<ImageCore> c(i); if (!c || !out) return E_INVALIDARG; CGRect r = c->bounds(scale()); *out = d2(CGRectIsNull(r) ? r : CGRectApplyAffineTransform(r, cg(state.transform))); return S_OK; }
    HRESULT GetGlyphRunWorldBounds(D2D_POINT at, const DWRITE_GLYPH_RUN *run, UINT measuring, D2D_RECT *out) override {
        if (!run || !out) return E_INVALIDARG;
        Painter p(nullptr, CGAffineTransformIdentity);
        p.transform(state.transform);
        D2D_COLOR black = { 0, 0, 0, 1 };
        Ref<ID2D1SolidColorBrush> b(new_solid(root.get(), black, nullptr));
        HRESULT r = p.glyphs(at, *run, nullptr, b.get(), measuring);
        *out = d2(p.seen);
        return r;
    }
    void GetDevice(ID2D1Device **out) override { if (!out) return; Hold h(root.get()); if (!device) device = new_device(root.get(), nullptr); *out = Ref<ID2D1Device4>(device).give(); }
    void SetTarget(ID2D1Image *i) override {
        Hold h(root.get());
        if (kind != Context_) { fail(D2DERR_WRONG_STATE); return; }
        Held<BitmapCore> b(i);
        Held<ListCore> l(i);
        if (i) {
            if (!ours(i)) return;
            if ((!b && !l) || (b && !(b->options & 1))) { fail(D2DERR_INVALID_TARGET); return; }
            if (l && (l->closed || l->target)) { fail(l->closed ? D2DERR_WRONG_STATE : D2DERR_INVALID_TARGET); return; }
        }
        if (drawing) shut(false);
        use(i);
        if (drawing) open();
    }
    void GetTarget(ID2D1Image **out) override { if (out) *out = Ref<ID2D1Image>(image).give(); }
    void SetRenderingControls(const D2D_RENDERING_CONTROLS *c) override { if (c) controls = *c; }
    void GetRenderingControls(D2D_RENDERING_CONTROLS *out) override { if (out) *out = controls; }
    void SetPrimitiveBlend(UINT v) override { if (v > 4) return; Hold h(root.get()); auto s = state; s.primitiveBlend = v; set(s); }
    UINT GetPrimitiveBlend() override { return state.primitiveBlend; }
    void SetUnitMode(UINT v) override { if (v > 1) return; Hold h(root.get()); auto s = state; s.unitMode = v; set(s); }
    UINT GetUnitMode() override { return state.unitMode; }
    void DrawGdiMetafile(ID2D1GdiMetafile *, const D2D_POINT *) override { MISSING("ID2D1DeviceContext::DrawGdiMetafile"); fail(E_NOTIMPL); }
    void DrawGdiMetafile_1(ID2D1GdiMetafile *, const D2D_RECT *, const D2D_RECT *) override { MISSING("ID2D1DeviceContext2::DrawGdiMetafile"); fail(E_NOTIMPL); }
    // Every effect is worked out anew each time, so none of it is ever out of date.
    HRESULT InvalidateEffectInputRectangle(ID2D1Effect *e, UINT input, const D2D_RECT *r) override { return e && r && input < e->GetInputCount() ? S_OK : E_INVALIDARG; }
    HRESULT GetEffectInvalidRectangleCount(ID2D1Effect *e, UINT *n) override { if (!e || !n) return E_INVALIDARG; *n = 0; return S_OK; }
    HRESULT GetEffectInvalidRectangles(ID2D1Effect *e, D2D_RECT *out, UINT n) override { if (!e || (n && !out)) return E_INVALIDARG; for (UINT i = 0; i < n; i++) out[i] = {}; return S_OK; }
    HRESULT GetEffectRequiredInputRectangles(ID2D1Effect *e, const D2D_RECT *of, mbi::in<D2D_EFFECT_INPUT, mbi::times(5)> inputs, D2D_RECT *out, UINT n) override {
        if (!e || !inputs || !out) return E_INVALIDARG;            // `of` nothing is the whole of it
        for (UINT i = 0; i < n; i++) out[i] = d2(inputs[i].effect ? effect_input_bounds(inputs[i].effect, inputs[i].inputIndex, scale()) : CGRectNull);
        return S_OK;
    }
    HRESULT CreateFilledGeometryRealization(ID2D1Geometry *g, float, ID2D1GeometryRealization **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!Held<GeometryCore>(g)) return E_INVALIDARG;
        auto *r = new Realization(root.get());
        r->geometry = Ref<ID2D1Geometry>::share(g);
        *out = r;
        return S_OK;
    }
    HRESULT CreateStrokedGeometryRealization(ID2D1Geometry *g, float t, float width, ID2D1StrokeStyle *style, ID2D1GeometryRealization **out) override {
        if (!(width >= 0)) return E_INVALIDARG;
        HRESULT r = CreateFilledGeometryRealization(g, t, out);
        if (r >= 0) { auto *made = static_cast<Realization *>(*out); made->width = width; made->style = Ref<ID2D1StrokeStyle>::share(style); }
        return r;
    }
    void DrawGeometryRealization(ID2D1GeometryRealization *r, ID2D1Brush *brush) override {
        auto o = dw::own<Realization>(r);
        if (!o) { fail(E_INVALIDARG); return; }
        if (o->width < 0) FillGeometry(o->geometry.get(), brush, nullptr);
        else DrawGeometry(o->geometry.get(), brush, o->width, o->style.get());
    }
    HRESULT CreateInk(const D2D_INK_POINT *p, ID2D1Ink **out) override { if (!out || !p) return E_INVALIDARG; *out = new_ink(root.get(), *p); return S_OK; }
    HRESULT CreateInkStyle(const D2D_INK_STYLE *s, ID2D1InkStyle **out) override { if (!out) return E_INVALIDARG; *out = new_ink_style(root.get(), s); return S_OK; }
    HRESULT CreateGradientMesh(const void *, UINT, ID2D1GradientMesh **out) override { if (out) *out = nullptr; MISSING("ID2D1DeviceContext2::CreateGradientMesh"); return E_NOTIMPL; }
    HRESULT CreateImageSourceFromWic(IWICBitmapSource *s, UINT, UINT alpha, ID2D1ImageSourceFromWic **out) override { return new_image_source(root.get(), s, alpha, out); }
    HRESULT CreateLookupTable3D(UINT, const UINT *, const BYTE *, UINT, const UINT *, ID2D1LookupTable3D **out) override { if (out) *out = nullptr; MISSING("ID2D1DeviceContext2::CreateLookupTable3D"); return E_NOTIMPL; }
    HRESULT CreateImageSourceFromDxgi(mbi::in<IUnknown *, mbi::times(2)> , UINT, UINT, UINT, ID2D1ImageSource **out) override { if (out) *out = nullptr; MISSING("ID2D1DeviceContext2::CreateImageSourceFromDxgi"); return E_NOTIMPL; }
    HRESULT GetGradientMeshWorldBounds(ID2D1GradientMesh *, D2D_RECT *out) override { if (out) *out = {}; return E_INVALIDARG; }
    void DrawInk(ID2D1Ink *ink, ID2D1Brush *brush, ID2D1InkStyle *style) override {
        Hold h(root.get());
        Held<InkCore> i(ink);
        if (!i) { fail(E_INVALIDARG); return; }
        Ref<ID2D1PathGeometry1> g(new_path(root.get()));
        ID2D1GeometrySink *s = nullptr;
        if (g->Open(&s) < 0) return;
        Ref<ID2D1GeometrySink> sink(s);
        s->SetFillMode(1);
        dw::give_path(i->path(style, CGAffineTransformIdentity), CGAffineTransformIdentity, s);
        s->Close();
        FillGeometry(g.get(), brush, nullptr);
    }
    void DrawGradientMesh(ID2D1GradientMesh *) override { fail(E_INVALIDARG); }
    HRESULT CreateTransformedImageSource(ID2D1ImageSource *s, const D2D_TRANSFORMED_IMAGE_SOURCE *p, ID2D1TransformedImageSource **out) override { if (!p) return E_INVALIDARG; return new_transformed_source(root.get(), s, *p, out); }
    HRESULT CreateSpriteBatch(ID2D1SpriteBatch **out) override { if (!out) return E_INVALIDARG; *out = new Sprites(root.get()); return S_OK; }
    void DrawSpriteBatch(ID2D1SpriteBatch *batch, UINT first, UINT count, ID2D1Bitmap *b, UINT interpolation, UINT) override {
        Hold h(root.get());
        auto s = dw::own<Sprites>(batch);
        Held<BitmapCore> c(b);
        if (!s || !c) { fail(E_INVALIDARG); return; }
        if (state.antialiasMode != 1) { fail(D2DERR_WRONG_STATE); return; }
        D2D_DRAWING_STATE1 before = state;
        Scale o = c->own_scale();
        for (size_t i = first; i < std::min<size_t>(s->list.size(), size_t(first) + count); i++) {
            auto &p = s->list[i];
            D2D_RECT_U u = { p.from.left, p.from.top, std::min(p.from.right, c->raster->width), std::min(p.from.bottom, c->raster->height) };
            D2D_RECT from = { float(u.left / o.x), float(u.top / o.y), float(u.right / o.x), float(u.bottom / o.y) };
            D2D_DRAWING_STATE1 now = before;
            now.transform = d2(CGAffineTransformConcat(cg(p.by), cg(before.transform)));
            set(now);
            bool plain = p.color.r == 1 && p.color.g == 1 && p.color.b == 1;
            if (plain) { draw([&](Drawer &d) { return d.bitmap(b, &p.to, p.color.a, interpolation, &from, nullptr); }); continue; }
            // Another color: as an effect does it.
            ID2D1Effect *e = nullptr;
            if (new_effect(root.get(), mbi::guid_of("36312B17-F7DD-4014-915D-FFCA768CF211"), &e) < 0) break;
            Ref<ID2D1Effect> tint(e);
            e->SetInput(0, b, 0);
            e->SetValue(0, 0, reinterpret_cast<const BYTE *>(&p.color), sizeof p.color);
            ID2D1Image *out = nullptr;
            e->GetOutput(&out);
            Ref<ID2D1Image> image_(out);
            CGRect f = cg(from), t = cg(p.to);
            if (!(f.size.width > 0 && f.size.height > 0)) continue;
            CGAffineTransform m = CGAffineTransformMake(t.size.width / f.size.width, 0, 0, t.size.height / f.size.height, t.origin.x, t.origin.y);
            now.transform = d2(CGAffineTransformConcat(m, cg(now.transform)));
            set(now);
            draw([&](Drawer &d) { return d.image(out, nullptr, &from, interpolation, 0); });
        }
        set(before);
    }
    HRESULT CreateSvgGlyphStyle(ID2D1SvgGlyphStyle **out) override { if (!out) return E_INVALIDARG; *out = new SvgStyle(root.get()); return S_OK; }
    void DrawColorBitmapGlyphRun(UINT, D2D_POINT at, const DWRITE_GLYPH_RUN *run, UINT measuring, UINT) override { D2D_COLOR black = { 0, 0, 0, 1 }; Ref<ID2D1SolidColorBrush> b(new_solid(root.get(), black, nullptr)); DrawGlyphRun_1(at, run, nullptr, b.get(), measuring); }
    void DrawSvgGlyphRun(D2D_POINT, const DWRITE_GLYPH_RUN *, ID2D1Brush *, ID2D1SvgGlyphStyle *, UINT, UINT) override { MISSING("ID2D1DeviceContext4::DrawSvgGlyphRun"); fail(E_NOTIMPL); }
    HRESULT GetColorBitmapGlyphImage(UINT, D2D_POINT, IDWriteFontFace *, float, uint16_t, BOOL, const D2D_MATRIX *, float, float, D2D_MATRIX *, ID2D1Image **out) override { if (out) *out = nullptr; MISSING("ID2D1DeviceContext4::GetColorBitmapGlyphImage"); return E_NOTIMPL; }
    HRESULT GetSvgGlyphImage(D2D_POINT, IDWriteFontFace *, float, uint16_t, BOOL, const D2D_MATRIX *, ID2D1Brush *, ID2D1SvgGlyphStyle *, UINT, D2D_MATRIX *, ID2D1CommandList **out) override { if (out) *out = nullptr; MISSING("ID2D1DeviceContext4::GetSvgGlyphImage"); return E_NOTIMPL; }
};

template <class F> HRESULT TextDrawer::turned(float x, float y, UINT angle, F work) {
    if (!(angle & 3)) return work();
    static constexpr double turns[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
    auto *t_ = turns[angle & 3];
    D2D_MATRIX before = t.state.transform;
    CGAffineTransform m = CGAffineTransformMake(t_[0], t_[1], -t_[1], t_[0], 0, 0);
    m = CGAffineTransformConcat(CGAffineTransformConcat(CGAffineTransformMakeTranslation(-double(x), -double(y)), m), CGAffineTransformMakeTranslation(double(x), double(y)));
    D2D_MATRIX now = d2(CGAffineTransformConcat(m, cg(before)));
    t.SetTransform(&now);
    HRESULT r = work();
    t.SetTransform(&before);
    return r;
}
HRESULT TextDrawer::GetCurrentTransform(void *, DWRITE_MATRIX *out) { *out = t.state.transform; return S_OK; }
HRESULT TextDrawer::GetPixelsPerDip(void *, float *out) { *out = t.state.unitMode ? 1 : t.dpi_y / 96; return S_OK; }
HRESULT TextDrawer::bar(float x, float y, float width, float thickness, IUnknown *effect) {
    Ref<ID2D1Brush> hold;
    D2D_RECT r = { x, y, x + width, y + thickness };
    t.FillRectangle(&r, brush_of(effect, hold));
    return S_OK;
}
HRESULT TextDrawer::DrawGlyphRun(void *, float x, float y, UINT measuring, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, IUnknown *effect) {
    Ref<ID2D1Brush> hold;
    ID2D1Brush *b = brush_of(effect, hold);
    IDWriteColorGlyphRunEnumerator1 *e = nullptr;
    if (options & 4 && dw::new_color_runs(x, y, run, about, 7, measuring, palette, &e) >= 0 && e) {
        Ref<IDWriteColorGlyphRunEnumerator1> hold_e(e);
        BOOL more = 0;
        while (e->MoveNext(&more) >= 0 && more) {
            const DWRITE_COLOR_GLYPH_RUN1 *c = dw::color_run(e);
            if (!c) break;
            Ref<ID2D1SolidColorBrush> own;
            if (c->paletteIndex != 0xFFFF) own = new_solid(t.root.get(), c->runColor, nullptr);
            t.DrawGlyphRun_1({ c->baselineOriginX, c->baselineOriginY }, &c->glyphRun, nullptr, own ? own.get() : b, measuring);
        }
        return S_OK;
    }
    t.DrawGlyphRun_1({ x, y }, run, about, b, measuring);
    return S_OK;
}

HRESULT settle(D2D_RENDER_TARGET_PROPERTIES &how, UINT usual_alpha) {
    if (how.type > 2) return E_INVALIDARG;
    if (!how.pixelFormat.format) how.pixelFormat.format = 87;
    if (!how.pixelFormat.alphaMode) how.pixelFormat.alphaMode = usual_alpha;
    if (how.pixelFormat.alphaMode == 2 || how.pixelFormat.alphaMode > 3 || !drawable(how.pixelFormat.format)) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    if ((how.dpiX == 0) != (how.dpiY == 0) || how.dpiX < 0 || how.dpiY < 0) return E_INVALIDARG;
    return S_OK;
}
}

HRESULT new_wic_target(Root *r, IWICBitmap *b, const D2D_RENDER_TARGET_PROPERTIES &asked, ID2D1RenderTarget **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!b) return E_INVALIDARG;
    D2D_RENDER_TARGET_PROPERTIES how = asked;
    if (how.type == 2) return D2DERR_UNSUPPORTED_OPERATION;         // hardware can't draw there
    if (how.pixelFormat.alphaMode == 2) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    Properties p;
    p.format = how.pixelFormat.format; p.alpha = how.pixelFormat.alphaMode; p.options = 1;
    p.dpi_x = how.dpiX > 0 ? how.dpiX : 96; p.dpi_y = how.dpiY > 0 ? how.dpiY : 96;
    ID2D1Bitmap1 *bitmap = nullptr;
    if (HRESULT e = bitmap_of_lock(r, b, p, &bitmap); e < 0) return e;
    auto *t = new Target(r, Plain_);
    t->how = how;
    t->dpi_x = p.dpi_x; t->dpi_y = p.dpi_y;
    t->use(bitmap);
    bitmap->Release();
    *out = t->face();
    return S_OK;
}
HRESULT new_surface_target(Root *r, IDXGISurface *s, const D2D_RENDER_TARGET_PROPERTIES &how, ID2D1RenderTarget **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    Properties p;
    p.format = how.pixelFormat.format; p.alpha = how.pixelFormat.alphaMode; p.options = 1 | (how.usage & 2 ? 8 : 0);
    float x = how.dpiX, y = how.dpiY;
    if (!(x > 0) || !(y > 0)) desktop_dpi(&x, &y);
    p.dpi_x = x; p.dpi_y = y;
    if (p.alpha == 2) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    ID2D1Bitmap1 *bitmap = nullptr;
    if (HRESULT e = bitmap_of_surface(r, s, p, &bitmap); e < 0) return e;
    auto *t = new Target(r, Plain_);
    t->how = how;
    t->dpi_x = x; t->dpi_y = y;
    t->use(bitmap);
    bitmap->Release();
    *out = t->face();
    return S_OK;
}
HRESULT new_hwnd_target(Root *r, const D2D_RENDER_TARGET_PROPERTIES &asked, const D2D_HWND_PROPERTIES &window, ID2D1HwndRenderTarget **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    D2D_RENDER_TARGET_PROPERTIES how = asked;
    if (HRESULT e = settle(how, 3); e < 0) return e;
    if (how.pixelFormat.format != 87 && how.pixelFormat.format != 28) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    mbi_window w{};
    w.size = sizeof w;
    if (host->window_info(window.hwnd, &w) != MBI_OK) return E_INVALIDARG;
    D2D_SIZE_U size = window.pixelSize;
    if (!size.width && !size.height) size = { UINT(std::max(w.width, 0)), UINT(std::max(w.height, 0)) };
    if (size.width > 16384 || size.height > 16384) return D2DERR_MAX_TEXTURE_SIZE_EXCEEDED;
    auto *t = new Target(r, Window_);
    t->how = how;
    t->hwnd = window.hwnd;
    t->present = window.presentOptions;
    if (how.dpiX > 0) { t->dpi_x = how.dpiX; t->dpi_y = how.dpiY; } else desktop_dpi(&t->dpi_x, &t->dpi_y);
    t->room(size);
    *out = t;
    return S_OK;
}
HRESULT new_dc_target(Root *r, const D2D_RENDER_TARGET_PROPERTIES &asked, ID2D1DCRenderTarget **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    // This one doesn't pick a format.
    if (asked.pixelFormat.format != 87 || (asked.pixelFormat.alphaMode != 1 && asked.pixelFormat.alphaMode != 3)) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    D2D_RENDER_TARGET_PROPERTIES how = asked;
    if (HRESULT e = settle(how, 3); e < 0) return e;
    auto *t = new Target(r, Dc_);
    t->how = how;
    if (how.dpiX > 0) { t->dpi_x = how.dpiX; t->dpi_y = how.dpiY; } else desktop_dpi(&t->dpi_x, &t->dpi_y);
    *out = t;
    return S_OK;
}
HRESULT new_context(Root *r, ID2D1Device4 *device, UINT options, ID2D1DeviceContext4 **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (options > 1) return E_INVALIDARG;
    auto *t = new Target(r, Context_);
    t->device = Ref<ID2D1Device4>::share(device);
    *out = t;
    return S_OK;
}

} // namespace d2
