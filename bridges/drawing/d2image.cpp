// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D's bitmaps: with pixels of their own, or with those of a WIC bitmap or of a surface that another bridge has.
#include "d2.hpp"
#include <algorithm>
#include <cmath>

namespace d2 {

HRESULT render_painted(ImageCore &i, const Box &want, Scale s, Picture &out) {
    out = Picture(want);
    if (want.empty()) return S_OK;
    auto r = std::make_shared<Raster>();
    r->width = UINT(want.width()); r->height = UINT(want.height()); r->format = 2; r->stride = size_t(want.width()) * 16;
    r->at = reinterpret_cast<uint8_t *>(out.px.data());
    Painter p(r, CGAffineTransformMakeScale(s.x, s.y), want.x0, want.y0);
    p.dpi = s;
    return i.paint(p, 1, nullptr);
}
HRESULT ImageCore::paint(Painter &p, UINT interpolation, const CGRect *part) {
    Scale s = p.dpi;
    CGAffineTransform m = p.matrix();
    if (!(fabs(m.a * m.d - m.b * m.c) > 1e-12)) return S_OK;
    CGRect b = bounds(s);
    if (part) b = CGRectIntersection(b, *part);
    if (CGRectIsNull(b) || CGRectIsEmpty(b)) return S_OK;
    CGRect far = CGRectMake(-ENDLESS, -ENDLESS, 2 * ENDLESS, 2 * ENDLESS);
    CGRect room = CGRectIntersection(CGRectApplyAffineTransform(p.room().rect(), CGAffineTransformInvert(m)), far);
    b = CGRectIntersection(b, CGRectInset(room, -2 / s.x, -2 / s.y));
    if (CGRectIsNull(b)) return S_OK;
    Box want = Box::of(CGRectMake(b.origin.x * s.x, b.origin.y * s.y, b.size.width * s.x, b.size.height * s.y));
    if (want.empty() || double(want.width()) * double(want.height()) > 2e8) return S_OK;
    auto picture = std::make_shared<Picture>();
    if (HRESULT r = render(want, s, *picture); r < 0) return r;
    return p.picture(picture, s, interpolation, part);
}

std::atomic<uint64_t> BitmapCore::epoch{ 1 };
CGRect BitmapCore::bounds(Scale) { Scale o = own_scale(); return CGRectMake(0, 0, raster->width / o.x, raster->height / o.y); }
HRESULT BitmapCore::render(const Box &want, Scale s, Picture &out) {
    if (HRESULT r = ready(); r < 0) return r;
    out = Picture(want);
    Scale o = own_scale();
    double x = o.x / s.x, y = o.y / s.y;
    Box all = Box::of(CGRectMake(0, 0, raster->width / x, raster->height / y)).with(want);
    if (all.empty()) return S_OK;
    SamplerPtr p = of_raster(raster, { Map{ x, 0, 0, 0, y, 0, 0, 0, 1 }, LINEAR, 0, 0, 0, 0, double(raster->width), double(raster->height) });
    if (p) in_parts(size_t(all.height()), 16, [&](size_t from, size_t to) { for (size_t i = from; i < to; i++) p->row(all.x0, all.y0 + int(i), size_t(all.width()), out.row(all.y0 + int(i)) + (all.x0 - want.x0)); });
    return S_OK;
}
HRESULT BitmapCore::paint(Painter &p, UINT interpolation, const CGRect *part) {
    if (HRESULT r = ready(); r < 0) return r;
    Scale o = own_scale();
    CGRect r = bounds(o);
    if (part) r = CGRectIntersection(r, *part);
    CGAffineTransform m = p.matrix(), t = CGAffineTransformConcat(CGAffineTransformMakeScale(1 / o.x, 1 / o.y), m);
    if (CGRectIsNull(r) || CGRectIsEmpty(r) || !(fabs(t.a * t.d - t.b * t.c) > 1e-12)) return S_OK;
    return p.raster(raster, Map::of(CGAffineTransformInvert(t)), { {}, between(interpolation), 0, 0, 0, 0, double(raster->width), double(raster->height) }, CF<CGPathRef>(CGPathCreateWithRect(r, &m)), 1);
}

class ColorContext final : public Resource<ID2D1ColorContext> {
    UINT space;
    Bytes profile;
public:
    ColorContext(Root *r, UINT space, const BYTE *p, UINT size) : Resource(r), space(space), profile(p, p + size) {
        if (space == 1 || space == 2) if (CF<CFDataRef> d = CGColorSpaceCopyICCData(color_space(space == 2))) profile.assign(CFDataGetBytePtr(d), CFDataGetBytePtr(d) + CFDataGetLength(d));
    }
    UINT GetColorSpace() override { return space; }
    UINT GetProfileSize() override { return UINT(profile.size()); }
    HRESULT GetProfile(BYTE *to, UINT size) override { if (!to) return E_INVALIDARG; if (size < profile.size()) return D2DERR_INSUFFICIENT_BUFFER; std::copy(profile.begin(), profile.end(), to); return S_OK; }
};
ID2D1ColorContext *new_color_context(Root *r, UINT space, const BYTE *p, UINT size) { return new ColorContext(r, space, p, p ? size : 0); }

class Bitmap final : public Resource<ID2D1Bitmap1>, public BitmapCore {
    Ref<ID2D1ColorContext> color;
    std::atomic<bool> mapped{ false };
public:
    Bitmap(Root *r, std::shared_ptr<Raster> pixels, const Properties &how, std::unique_ptr<Backing> from) : Resource(r), color(how.color) {
        raster = std::move(pixels);
        options = how.options;
        // Neither given is 96, and one alone is for both.
        dpi_x = how.dpi_x > 0 ? how.dpi_x : how.dpi_y > 0 ? how.dpi_y : 96;
        dpi_y = how.dpi_y > 0 ? how.dpi_y : dpi_x;
        backing = std::move(from);
    }
    void *other(const GUID &g) override { return g == BitmapCore::id ? static_cast<void *>(static_cast<BitmapCore *>(this)) : g == ImageCore::id ? static_cast<ImageCore *>(this) : nullptr; }
    D2D_SIZE_F *GetSize(D2D_SIZE_F *out) override { *out = { float(raster->width) * 96 / dpi_x, float(raster->height) * 96 / dpi_y }; return out; }
    D2D_SIZE_U *GetPixelSize(D2D_SIZE_U *out) override { *out = { raster->width, raster->height }; return out; }
    D2D_PIXEL_FORMAT *GetPixelFormat(D2D_PIXEL_FORMAT *out) override { *out = { shown ? shown : raster->format, raster->alpha }; return out; }
    void GetDpi(float *x, float *y) override { if (x) *x = dpi_x; if (y) *y = dpi_y; }

    HRESULT copy(const D2D_POINT_U *to, const Raster &from, const D2D_RECT_U *part) {
        D2D_RECT_U p = part ? *part : D2D_RECT_U{ 0, 0, from.width, from.height };
        D2D_POINT_U at = to ? *to : D2D_POINT_U{ 0, 0 };
        if (p.right > from.width || p.bottom > from.height || p.left > p.right || p.top > p.bottom || at.x + uint64_t(p.right - p.left) > raster->width || at.y + uint64_t(p.bottom - p.top) > raster->height) return E_INVALIDARG;
        if (from.format != raster->format) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
        if (HRESULT r = ready(); r < 0) return r;
        size_t bytes = row_bytes(from.format, p.right - p.left);
        // From the end if it is the same bitmap and goes down.
        bool down = from.at == raster->at && at.y > p.top;
        for (UINT i = 0, n = p.bottom - p.top; i < n; i++) { UINT y = down ? n - 1 - i : i; memmove(raster->at + size_t(at.y + y) * raster->stride + row_bytes(from.format, at.x), from.at + size_t(p.top + y) * from.stride + row_bytes(from.format, p.left), bytes); }
        return store();
    }
    HRESULT CopyFromBitmap(const D2D_POINT_U *to, ID2D1Bitmap *from, const D2D_RECT_U *part) override {
        Held<BitmapCore> b(from);
        if (!b) return E_INVALIDARG;
        Hold hold(root.get());
        if (HRESULT r = b->ready(); r < 0) return r;
        return copy(to, *b->raster, part);
    }
    HRESULT CopyFromRenderTarget(const D2D_POINT_U *to, ID2D1RenderTarget *from, const D2D_RECT_U *part) override {
        Held<TargetCore> t(from);
        if (!t) return E_INVALIDARG;
        Hold hold(root.get());
        auto r = t->look();
        return r ? copy(to, *r, part) : D2DERR_WRONG_STATE;
    }
    HRESULT CopyFromMemory(const D2D_RECT_U *to, const void *from, UINT pitch) override {
        if (!from) return E_INVALIDARG;
        D2D_RECT_U p = to ? *to : D2D_RECT_U{ 0, 0, raster->width, raster->height };
        if (p.right > raster->width || p.bottom > raster->height || p.left > p.right || p.top > p.bottom) return E_INVALIDARG;
        Hold hold(root.get());
        if (HRESULT r = ready(); r < 0) return r;
        if (shown) return blocks(p, from, pitch);
        size_t bytes = row_bytes(raster->format, p.right - p.left);
        for (UINT y = p.top; y < p.bottom; y++) memcpy(raster->at + size_t(y) * raster->stride + row_bytes(raster->format, p.left), static_cast<const uint8_t *>(from) + size_t(y - p.top) * pitch, bytes);
        return store();
    }
    // A block of BC1, BC2 or BC3 is sixteen pixels.
    HRESULT blocks(const D2D_RECT_U &p, const void *from, UINT pitch) {
        if (p.left % 4 || p.top % 4) return E_INVALIDARG;
        bool alpha = shown >= 74, ramps = shown >= 77;
        for (UINT y = p.top; y < p.bottom; y += 4) {
            const uint8_t *b = static_cast<const uint8_t *>(from) + size_t(y - p.top) / 4 * pitch;
            for (UINT x = p.left; x < p.right; x += 4, b += alpha ? 16 : 8) {
                const uint8_t *c = alpha ? b + 8 : b;
                UINT one = c[0] | c[1] << 8, two = c[2] | c[3] << 8, picks = c[4] | c[5] << 8 | c[6] << 16 | UINT(c[7]) << 24;
                auto wide = [](UINT v) { return simd_int4{ int((v & 31) * 255 / 31), int((v >> 5 & 63) * 255 / 63), int((v >> 11) * 255 / 31), 255 }; };
                simd_int4 k[4] = { wide(one), wide(two) };
                if (one > two || alpha) { k[2] = (2 * k[0] + k[1]) / 3; k[3] = (k[0] + 2 * k[1]) / 3; }
                else { k[2] = (k[0] + k[1]) / 2; k[3] = simd_int4{}; }
                int steps[8] = { b[0], b[1] };
                uint64_t places = 0;
                if (ramps) {
                    for (int i = 0; i < 6; i++) places |= uint64_t(b[2 + i]) << (8 * i);
                    for (int i = 1; i < 7; i++) steps[i + 1] = b[0] > b[1] ? ((7 - i) * b[0] + i * b[1]) / 7 : i < 5 ? ((5 - i) * b[0] + i * b[1]) / 5 : i == 5 ? 0 : 255;
                }
                for (UINT i = 0; i < 16; i++) {
                    UINT px = x + i % 4, py = y + i / 4;
                    if (px >= raster->width || py >= raster->height) continue;
                    simd_int4 v = k[picks >> (2 * i) & 3];
                    if (alpha) v.w = ramps ? steps[places >> (3 * i) & 7] : (b[i / 2] >> (i % 2 * 4) & 15) * 17;
                    for (int n = 0; n < 4; n++) raster->at[size_t(py) * raster->stride + px * 4 + size_t(n)] = uint8_t(v[n]);
                }
            }
        }
        return S_OK;
    }
    void GetColorContext(ID2D1ColorContext **out) override { if (out) *out = Ref<ID2D1ColorContext>(color).give(); }
    UINT GetOptions() override { return options; }
    HRESULT GetSurface(mbi::out<IUnknown *> out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (IDXGISurface *s = backing ? backing->surface() : nullptr) { s->AddRef(); *out = s; return S_OK; }
        MISSING("ID2D1Bitmap1::GetSurface of a bitmap that wasn't made from one");
        return D2DERR_UNSUPPORTED_OPERATION;
    }
    HRESULT Map(UINT how, mbi::out<D2D_MAPPED_RECT> out) override {
        if (!out || !how || how & ~7u) return E_INVALIDARG;
        *out = { 0, nullptr };
        if (!(options & 4)) return E_INVALIDARG;
        if (mapped.exchange(true)) return D2DERR_WRONG_STATE;
        Hold hold(root.get());
        if (HRESULT r = ready(); r < 0) { mapped = false; return r; }
        *out = { UINT(raster->stride), ::shown(raster->at, raster->stride * row_count(raster->format, raster->height)) };
        return S_OK;
    }
    HRESULT Unmap() override { if (!mapped.exchange(false)) return D2DERR_WRONG_STATE; return store(); }
};
ID2D1Bitmap1 *new_bitmap(Root *r, std::shared_ptr<Raster> raster, const Properties &how, std::unique_ptr<Backing> backing) { return new Bitmap(r, std::move(raster), how, std::move(backing)); }

static bool fits(UINT format, UINT alpha) {             // which alpha a format can have
    if (format == 65) return alpha < 3;                 // where straight and premultiplied are the same
    if (alpha > 3 || alpha == 2) return false;
    switch (format) {
    case 88: case 93: case 61: return alpha != 1;
    default: return true;
    }
}
static UINT settled(UINT format, UINT alpha) { return format == 88 || format == 93 || format == 61 ? 3 : alpha ? alpha : 1; }
HRESULT bitmap_of(Root *r, D2D_SIZE_U size, const void *from, UINT pitch, const Properties &how, ID2D1Bitmap1 **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!loadable(how.format) || !how.alpha || !fits(how.format, how.alpha)) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    if ((how.options & 1) && !drawable(how.format)) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    if ((how.options & 4) && (how.options & 7) != 6) return E_INVALIDARG;
    if (size.width > 16384 || size.height > 16384) return D2DERR_EXCEEDS_MAX_BITMAP_SIZE;
    if (from && size.height > 1 && pitch < row_bytes(how.format, size.width)) return E_INVALIDARG;
    bool blocks = how.format >= 71 && how.format <= 78;
    if (blocks && (size.width % 4 || size.height % 4)) return E_INVALIDARG;
    auto *b = new Bitmap(r, std::make_shared<Raster>(size.width, size.height, blocks ? 87 : how.format, settled(how.format, how.alpha)), how, nullptr);
    if (blocks) b->shown = how.format;
    if (from && size.width && size.height) if (HRESULT e = b->CopyFromMemory(nullptr, from, pitch); e < 0) { b->Release(); return e; }
    *out = b;
    return S_OK;
}

static const struct { const char *wic; UINT format, alpha; } pairs[] = {
    { "32bppPBGRA", 87, 1 }, { "32bppBGR", 87, 3 }, { "32bppPRGBA", 28, 1 }, { "32bppRGB", 28, 3 }, { "64bppPRGBA", 11, 1 }, { "64bppRGB", 11, 3 }, { "64bppPRGBAHalf", 10, 1 }, { "64bppRGBHalf", 10, 3 },
    { "128bppPRGBAFloat", 2, 1 }, { "128bppRGBFloat", 2, 3 }, { "8bppAlpha", 65, 1 }, { "32bppBGR", 88, 3 }, { "8bppGray", 61, 3 }, { "32bppBGRA", 87, 3 }, { "32bppRGBA", 28, 3 },
};
static HRESULT format_from(IWICBitmapSource *source, Properties &how) {
    GUID g;
    if (HRESULT r = source->GetPixelFormat(&g); r < 0) return r;
    for (auto &p : pairs) {
        auto *f = wic::format_of(p.wic);
        if (!f || !(f->id == g) || (how.format && how.format != p.format && how.format != p.format + (p.format == 28 ? 1 : p.format == 87 ? 4 : 0)) || (how.alpha && how.alpha != p.alpha && !(how.alpha == 3))) continue;
        if (!how.format && !how.alpha && (!strcmp(p.wic, "32bppBGRA") || !strcmp(p.wic, "32bppRGBA"))) continue;
        if (!how.format) how.format = p.format;
        if (!how.alpha) how.alpha = p.alpha;
        return S_OK;
    }
    return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
}
HRESULT bitmap_of_wic(Root *r, IWICBitmapSource *source, const Properties &asked, ID2D1Bitmap1 **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!source) return E_INVALIDARG;
    Properties how = asked;
    if (HRESULT e = format_from(source, how); e < 0) return e;
    UINT w = 0, h = 0;
    if (HRESULT e = source->GetSize(&w, &h); e < 0) return e;
    if (w > 16384 || h > 16384) return D2DERR_EXCEEDS_MAX_BITMAP_SIZE;
    auto pixels = std::make_shared<Raster>(w, h, how.format, settled(how.format, how.alpha));
    if (HRESULT e = source->CopyPixels(nullptr, UINT(pixels->stride), UINT(pixels->stride * h), { pixels->at }); e < 0) return e;
    *out = new Bitmap(r, pixels, how, nullptr);
    return S_OK;
}

// A WIC bitmap's pixels, for a target.
class WicBacking final : public Backing {
    Ref<IWICBitmap> b;
public:
    explicit WicBacking(IWICBitmap *b) : b(Ref<IWICBitmap>::share(b)) {}
    HRESULT load(Raster &r) override { return b->CopyPixels(nullptr, UINT(r.stride), UINT(r.stride * r.height), { r.at }); }
    HRESULT store(Raster &r) override {
        IWICBitmapLock *l = nullptr;
        if (HRESULT e = b->Lock(nullptr, 2, &l); e < 0) return e;
        Ref<IWICBitmapLock> hold(l);
        UINT stride = 0, size = 0;
        BYTE *at = nullptr;
        if (HRESULT e = l->GetStride(&stride); e < 0) return e;
        if (HRESULT e = l->GetDataPointer(&size, { &at }); e < 0) return e;
        for (UINT y = 0; y < r.height; y++) memcpy(at + size_t(y) * stride, r.at + size_t(y) * r.stride, row_bytes(r.format, r.width));
        return S_OK;
    }
};
HRESULT bitmap_of_lock(Root *r, IWICBitmap *b, const Properties &asked, ID2D1Bitmap1 **out) {
    *out = nullptr;
    if (!b) return E_INVALIDARG;
    Properties how = asked;
    if (HRESULT e = format_from(b, how); e < 0) return e;
    if (!drawable(how.format)) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    UINT w = 0, h = 0;
    if (HRESULT e = b->GetSize(&w, &h); e < 0) return e;
    *out = new Bitmap(r, std::make_shared<Raster>(w, h, how.format, settled(how.format, how.alpha)), how, std::make_unique<WicBacking>(b));
    return S_OK;
}

// A surface's pixels. If it is a texture of Direct3D 11, they come and go by a copy that the processor can read and by
// UpdateSubresource; any other is mapped. The other bridge's objects are used as a program would, by their tables.
constexpr GUID TEXTURE2D = mbi::guid_of("6F15AAF2-D208-4E89-9AB4-489535D34F9C");
struct TextureDesc { UINT width, height, mips, layers, format, samples, quality, usage, bind, access, flags; };
template <class R, class... A> static R by_table(void *object, size_t slot, A... a) { return reinterpret_cast<R (*)(void *, A...)>((*static_cast<void ***>(object))[slot])(object, a...); }
class SurfaceBacking final : public Backing {
    Ref<IDXGISurface> s;
    Ref<IUnknown> texture, device, context, staging;
public:
    explicit SurfaceBacking(IDXGISurface *surface) : s(Ref<IDXGISurface>::share(surface)) {
        void *p = nullptr;
        if (s->QueryInterface(TEXTURE2D, { &p }) < 0 || !p) return;
        texture = static_cast<IUnknown *>(p);
        void *d = nullptr, *c = nullptr;
        by_table<void>(texture.get(), 3, &d);                                       // ID3D11DeviceChild::GetDevice
        device = static_cast<IUnknown *>(d);
        if (d) by_table<void>(d, 40, &c);                                           // ID3D11Device::GetImmediateContext
        context = static_cast<IUnknown *>(c);
        if (!c) texture = nullptr;
    }
    IDXGISurface *surface() override { return s.get(); }
    HRESULT load(Raster &r) override {
        size_t bytes = row_bytes(r.format, r.width);
        if (texture) {
            if (!staging) {
                TextureDesc d{};
                by_table<void>(texture.get(), 10, &d);                              // ID3D11Texture2D::GetDesc
                if (d.samples > 1) { MISSING("Direct2D on a surface with several samples"); return D2DERR_UNSUPPORTED_OPERATION; }
                d.usage = 3; d.bind = 0; d.access = 0x20000; d.flags = 0;           // staging, to read
                void *t = nullptr;
                if (HRESULT e = by_table<HRESULT>(device.get(), 5, static_cast<const void *>(&d), static_cast<const void *>(nullptr), &t); e < 0) return e;
                staging = static_cast<IUnknown *>(t);
            }
            by_table<void>(context.get(), 47, static_cast<void *>(staging.get()), static_cast<void *>(texture.get()));      // CopyResource
            struct { void *at; UINT pitch, depth; } m{};
            if (HRESULT e = by_table<HRESULT>(context.get(), 14, static_cast<void *>(staging.get()), UINT(0), UINT(1), UINT(0), &m); e < 0) return e;
            for (UINT y = 0; y < r.height; y++) memcpy(r.at + size_t(y) * r.stride, static_cast<uint8_t *>(m.at) + size_t(y) * m.pitch, bytes);
            by_table<void>(context.get(), 15, static_cast<void *>(staging.get()), UINT(0));
            return S_OK;
        }
        DXGI_MAPPED_RECT m{};
        if (HRESULT e = s->Map({ &m }, 1); e < 0) return e;
        for (UINT y = 0; y < r.height; y++) memcpy(r.at + size_t(y) * r.stride, m.pBits + ptrdiff_t(y) * m.Pitch, bytes);
        return s->Unmap();
    }
    HRESULT store(Raster &r) override {
        if (texture) {
            by_table<void>(context.get(), 48, static_cast<void *>(texture.get()), UINT(0), static_cast<const void *>(nullptr), static_cast<const void *>(r.at), UINT(r.stride), UINT(0));
            return S_OK;
        }
        DXGI_MAPPED_RECT m{};
        if (HRESULT e = s->Map({ &m }, 2); e < 0) return e;
        for (UINT y = 0; y < r.height; y++) memcpy(m.pBits + ptrdiff_t(y) * m.Pitch, r.at + size_t(y) * r.stride, row_bytes(r.format, r.width));
        return s->Unmap();
    }
};
UINT surface_options(IDXGISurface *s) {
    void *t = nullptr;
    if (!s || s->QueryInterface(TEXTURE2D, { &t }) < 0 || !t) return 0;
    Ref<IUnknown> texture(static_cast<IUnknown *>(t));
    TextureDesc d{};
    by_table<void>(t, 10, &d);
    UINT o = 0;
    if (d.bind & 0x20) o |= 1;                                                      // to be drawn in
    if (!(d.bind & 8)) o |= 2;                                                      // and no shader reads it
    if (d.flags & 0x200) o |= 8;                                                    // GDI may draw there
    if (d.usage == 3 && d.access & 0x20000) o |= 4;
    return o;
}
HRESULT bitmap_of_surface(Root *r, IDXGISurface *s, const Properties &asked, ID2D1Bitmap1 **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!s) return E_INVALIDARG;
    DXGI_SURFACE_DESC d{};
    if (HRESULT e = s->GetDesc(&d); e < 0) return e;
    Properties how = asked;
    // One without a type takes that which is asked for.
    UINT base = d.Format == 90 ? 87 : d.Format == 92 ? 88 : d.Format == 27 ? 28 : d.Format;
    if (!how.format) how.format = base;
    auto plain = [](UINT f) { return f == 91 || f == 90 ? 87 : f == 93 || f == 92 ? 88 : f == 29 || f == 27 ? 28 : f; };
    if (plain(how.format) != plain(base)) return E_INVALIDARG;
    if (!how.alpha) how.alpha = plain(how.format) == 88 ? 3 : 1;
    if (!loadable(how.format) || !fits(how.format, how.alpha) || (how.options & 1 && !drawable(how.format))) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
    *out = new Bitmap(r, std::make_shared<Raster>(d.Width, d.Height, how.format, settled(how.format, how.alpha)), how, std::make_unique<SurfaceBacking>(s));
    return S_OK;
}
HRESULT shared_bitmap(Root *r, const GUID &iid, IUnknown *data, const Properties *given, ID2D1Bitmap **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!data) return E_INVALIDARG;
    Properties how = given ? *given : Properties{};
    ID2D1Bitmap1 *made = nullptr;
    HRESULT e = S_OK;
    if (iid == mbi::iid<ID2D1Bitmap> || iid == mbi::iid<ID2D1Bitmap1>) {
        Held<BitmapCore> b(data);
        if (!b) return E_INVALIDARG;
        if (HRESULT x = b->ready(); x < 0) return x;
        if (!given) { how.dpi_x = b->dpi_x; how.dpi_y = b->dpi_y; }
        if (how.format && how.format != b->raster->format) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
        // The same pixels, though perhaps with another meaning of the alpha.
        struct Shared { Raster r; std::shared_ptr<Raster> from; };
        auto s = std::make_shared<Shared>();
        s->from = b->raster;
        s->r.width = b->raster->width; s->r.height = b->raster->height; s->r.format = b->raster->format; s->r.stride = b->raster->stride; s->r.at = b->raster->at;
        s->r.alpha = how.alpha ? how.alpha : b->raster->alpha;
        auto *n = new Bitmap(r, std::shared_ptr<Raster>(s, &s->r), how, nullptr);
        n->shown = b->shown;
        made = n;
    } else if (iid == mbi::iid<IDXGISurface>) {
        void *p = nullptr;
        if ((e = data->QueryInterface(iid, { &p })) < 0) return e;
        Ref<IDXGISurface> s(static_cast<IDXGISurface *>(p));
        e = bitmap_of_surface(r, s.get(), how, &made);
    } else if (iid == mbi::iid<IWICBitmapLock>) {
        void *p = nullptr;
        if ((e = data->QueryInterface(iid, { &p })) < 0) return e;
        Ref<IWICBitmapLock> hold(static_cast<IWICBitmapLock *>(p));
        auto *l = hold.get();
        struct Shared { Raster r; Ref<IWICBitmapLock> lock; };
        auto s = std::make_shared<Shared>();
        s->lock = Ref<IWICBitmapLock>::share(l);
        GUID g;
        UINT stride = 0, size = 0;
        BYTE *at = nullptr;
        if ((e = l->GetSize(&s->r.width, &s->r.height)) < 0 || (e = l->GetStride(&stride)) < 0 || (e = l->GetDataPointer(&size, { &at })) < 0 || (e = l->GetPixelFormat(&g)) < 0) return e;
        for (auto &p : pairs) if (wic::format_of(p.wic)->id == g && (!how.format || how.format == p.format)) { if (!how.format) how.format = p.format; if (!how.alpha) how.alpha = p.alpha; break; }
        if (!loadable(how.format)) return D2DERR_UNSUPPORTED_PIXEL_FORMAT;
        s->r.format = how.format; s->r.alpha = settled(how.format, how.alpha); s->r.stride = stride; s->r.at = at;
        made = new Bitmap(r, std::shared_ptr<Raster>(s, &s->r), how, nullptr);
    } else { no_interface("ID2D1RenderTarget::CreateSharedBitmap", iid); return E_INVALIDARG; }
    *out = made;
    return e;
}

// Image sources: a WIC source's pixels, read when they are needed, and one that is turned or in another size.
class ImageSource final : public Resource<ID2D1ImageSourceFromWic>, public ImageCore {
    Ref<IWICBitmapSource> source;
    UINT alpha;
    Ref<ID2D1Bitmap1> made;
    std::mutex lock;
    Held<BitmapCore> pixels() {
        std::lock_guard hold(lock);
        if (!made) {
            IWICBitmapSource *same = nullptr;
            ID2D1Bitmap1 *b = nullptr;
            if (wic::converted(source.get(), wic::format_of(alpha == 3 ? "32bppBGR" : "32bppPBGRA")->id, &same) < 0) return {};
            Ref<IWICBitmapSource> hold_same(same);
            if (bitmap_of_wic(root.get(), same, { 87, alpha == 3 ? 3u : 1u, 96, 96, 0, {} }, &b) < 0) return {};
            made = b;
        }
        return Held<BitmapCore>(made.get());
    }
public:
    ImageSource(Root *r, IWICBitmapSource *s, UINT alpha) : Resource(r), source(Ref<IWICBitmapSource>::share(s)), alpha(alpha) {}
    void *other(const GUID &g) override { return g == ImageCore::id ? static_cast<ImageCore *>(this) : nullptr; }
    CGRect bounds(Scale) override { UINT w = 0, h = 0; source->GetSize(&w, &h); return CGRectMake(0, 0, w, h); }
    HRESULT render(const Box &want, Scale s, Picture &out) override { auto b = pixels(); return b ? b->render(want, s, out) : E_FAIL; }
    HRESULT paint(Painter &p, UINT i, const CGRect *part) override { auto b = pixels(); return b ? b->paint(p, i, part) : E_FAIL; }
    HRESULT OfferResources() override { std::lock_guard hold(lock); made = {}; return S_OK; }
    HRESULT TryReclaimResources(BOOL *discarded) override { std::lock_guard hold(lock); if (discarded) *discarded = !made; return S_OK; }
    HRESULT EnsureCached(const D2D_RECT_U *) override { return pixels() ? S_OK : E_FAIL; }
    HRESULT TrimCache(const D2D_RECT_U *) override { std::lock_guard hold(lock); made = {}; return S_OK; }
    void GetSource(IWICBitmapSource **out) override { if (out) *out = Ref<IWICBitmapSource>(source).give(); }
};
HRESULT new_image_source(Root *r, IWICBitmapSource *s, UINT alpha, ID2D1ImageSourceFromWic **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!s) return E_INVALIDARG;
    *out = new ImageSource(r, s, alpha);
    return S_OK;
}
class TransformedSource final : public Resource<ID2D1TransformedImageSource>, public ImageCore {
    Ref<ID2D1ImageSource> source;
    D2D_TRANSFORMED_IMAGE_SOURCE how;
    CGAffineTransform turn(Scale s, CGRect &out) {      // orientations are numbered as Exif has them
        Held<ImageCore> i(source.get());
        CGRect r = i ? i->bounds(s) : CGRectZero;
        double w = r.size.width, h = r.size.height;
        static constexpr double turns[9][4] = { { 1, 0, 0, 1 }, { 1, 0, 0, 1 }, { -1, 0, 0, 1 }, { -1, 0, 0, -1 }, { 1, 0, 0, -1 }, { 0, 1, 1, 0 }, { 0, 1, -1, 0 }, { 0, -1, -1, 0 }, { 0, -1, 1, 0 } };
        auto &t = turns[how.orientation < 9 ? how.orientation : 1];
        CGAffineTransform m = CGAffineTransformConcat(CGAffineTransformMake(t[0], t[1], t[2], t[3], 0, 0), CGAffineTransformMakeScale(double(how.scaleX), double(how.scaleY)));
        out = CGRectApplyAffineTransform(CGRectMake(0, 0, w, h), m);
        m = CGAffineTransformConcat(m, CGAffineTransformMakeTranslation(-out.origin.x, -out.origin.y));
        out.origin = CGPointZero;
        return m;
    }
public:
    TransformedSource(Root *r, ID2D1ImageSource *s, const D2D_TRANSFORMED_IMAGE_SOURCE &how) : Resource(r), source(Ref<ID2D1ImageSource>::share(s)), how(how) {}
    void *other(const GUID &g) override { return g == ImageCore::id ? static_cast<ImageCore *>(this) : nullptr; }
    CGRect bounds(Scale s) override { CGRect r; turn(s, r); return r; }
    HRESULT render(const Box &want, Scale s, Picture &out) override { return render_painted(*this, want, s, out); }
    HRESULT paint(Painter &p, UINT, const CGRect *part) override {
        CGRect r;
        D2D_MATRIX m = d2(turn(p.dpi, r));
        if (part) r = CGRectIntersection(r, *part);
        return p.replay([&](Drawer &d) {
            d.push_clip(d2(CGRectIsNull(r) ? CGRectZero : r), 0);
            d.transform(m);
            HRESULT e = d.image(source.get(), nullptr, nullptr, how.interpolationMode, 0);
            d.pop_clip();
            return e;
        });
    }
    void GetSource(ID2D1ImageSource **out) override { if (out) *out = Ref<ID2D1ImageSource>(source).give(); }
    void GetProperties(D2D_TRANSFORMED_IMAGE_SOURCE *out) override { if (out) *out = how; }
};
HRESULT new_transformed_source(Root *r, ID2D1ImageSource *s, const D2D_TRANSFORMED_IMAGE_SOURCE &how, ID2D1TransformedImageSource **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!Held<ImageCore>(s)) return E_INVALIDARG;
    *out = new TransformedSource(r, s, how);
    return S_OK;
}

} // namespace d2
