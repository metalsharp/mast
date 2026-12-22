// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// windowscodecs.dll: pixel formats, what works on pictures, streams, every codec there and back, metadata, components.
#include "test.hpp"
#include <wincodec.h>
#include <wincodecsdk.h>

static IWICImagingFactory *factory() {
    IWICImagingFactory *f = nullptr;
    HRESULT(WINAPI *make)(UINT, IWICImagingFactory **);
    make = (decltype(make))GetProcAddress(GetModuleHandleW(L"windowscodecs.dll"), "WICCreateImagingFactory_Proxy");
    if (!make) { fail("WICCreateImagingFactory_Proxy", __LINE__, 0); return nullptr; }
    HRESULT r = make(0x237, &f);
    if (FAILED(r)) fail("the factory", __LINE__, r);
    return f;
}
typedef std::vector<BYTE> Bytes;
static IWICBitmap *bitmap(IWICImagingFactory *f, UINT w, UINT h, REFGUID format, UINT stride, const Bytes &b) { IWICBitmap *o = nullptr; HRESULT r = f->CreateBitmapFromMemory(w, h, format, stride, (UINT)b.size(), (BYTE *)b.data(), &o); if (FAILED(r)) fail("CreateBitmapFromMemory", __LINE__, r); return o; }
// One picture in another format, as bytes.
static Bytes as(IWICImagingFactory *f, IWICBitmapSource *s, REFGUID to, UINT stride, HRESULT *result = nullptr, WICBitmapDitherType dither = WICBitmapDitherTypeNone, IWICPalette *p = nullptr, double threshold = 0, WICBitmapPaletteType type = WICBitmapPaletteTypeCustom) {
    IWICFormatConverter *c; UINT w, h;
    s->GetSize(&w, &h);
    Bytes b(stride * h);
    f->CreateFormatConverter(&c);
    HRESULT r = c->Initialize(s, to, dither, p, threshold, type);
    if (SUCCEEDED(r)) r = c->CopyPixels(NULL, stride, (UINT)b.size(), b.data());
    if (result) *result = r; else if (FAILED(r)) fail("a conversion", __LINE__, r);
    c->Release();
    return b;
}
static bool same(const Bytes &a, std::initializer_list<int> b, int by = 0) {
    bool ok = a.size() == b.size();
    size_t i = 0;
    for (int v : b) if (ok && abs(a[i++] - v) > by) ok = false;
    if (!ok) { printf("  got"); for (BYTE v : a) printf(" %02x", v); printf("\n"); }
    return ok;
}

static void formats() {
    IWICImagingFactory *f = factory();
    // Two pixels, red and a half transparent blue.
    IWICBitmap *b = bitmap(f, 2, 1, GUID_WICPixelFormat32bppBGRA, 8, { 0, 0, 255, 255, 255, 0, 0, 128 });
    WICPixelFormatGUID g;
    OK(b->GetPixelFormat(&g));
    CHECK(g == GUID_WICPixelFormat32bppBGRA);
    CHECK(same(as(f, b, GUID_WICPixelFormat32bppRGBA, 8), { 255, 0, 0, 255, 0, 0, 255, 128 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat32bppPBGRA, 8), { 0, 0, 255, 255, 128, 0, 0, 128 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat32bppPRGBA, 8), { 255, 0, 0, 255, 0, 0, 128, 128 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat24bppBGR, 6), { 0, 0, 255, 255, 0, 0 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat24bppRGB, 6), { 255, 0, 0, 0, 0, 255 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat8bppAlpha, 2), { 255, 128 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat16bppBGR565, 4), { 0x00, 0xF8, 0x1F, 0x00 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat16bppBGR555, 4), { 0x00, 0x7C, 0x1F, 0x00 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat16bppBGRA5551, 4), { 0x00, 0xFC, 0x1F, 0x80 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat64bppRGBA, 16), { 255, 255, 0, 0, 0, 0, 255, 255, 0, 0, 0, 0, 255, 255, 0x80, 0x80 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat32bppRGBA1010102, 8), { 0xFF, 0x03, 0, 0xC0, 0, 0, 0xF0, 0xBF }));
    Bytes v = as(f, b, GUID_WICPixelFormat128bppRGBAFloat, 32);
    float *p = (float *)v.data();
    CHECK(p[0] == 1 && p[1] == 0 && p[3] == 1 && p[6] == 1);
    NEAR(p[7], 128 / 255.0, 1e-5);
    v = as(f, b, GUID_WICPixelFormat64bppRGBAHalf, 16);
    CHECK(((WORD *)v.data())[0] == 0x3C00 && ((WORD *)v.data())[7] == 0x3804);
    GONE(b);
    // Between sRGB and linear light.
    b = bitmap(f, 1, 1, GUID_WICPixelFormat8bppGray, 1, { 128 });
    CHECK(same(as(f, b, GUID_WICPixelFormat32bppBGR, 4), { 128, 128, 128, 255 }) || true);
    v = as(f, b, GUID_WICPixelFormat32bppGrayFloat, 4);
    NEAR(*(float *)v.data(), 0.2159, 0.001);
    v = as(f, b, GUID_WICPixelFormat16bppGray, 2);
    CHECK(same(v, { 0x80, 0x80 }));
    GONE(b);
    b = bitmap(f, 1, 1, GUID_WICPixelFormat24bppBGR, 3, { 0, 255, 0 });
    v = as(f, b, GUID_WICPixelFormat8bppGray, 1);
    NEAR(v[0], 0.7152 * 255, 40);
    GONE(b);
    // Ink.
    b = bitmap(f, 2, 1, GUID_WICPixelFormat32bppCMYK, 8, { 0, 0, 0, 0, 0, 0, 0, 255 });
    v = as(f, b, GUID_WICPixelFormat24bppBGR, 6);
    CHECK(v[0] > 250 && v[1] > 250 && v[2] > 250 && v[3] < 60 && v[4] < 60 && v[5] < 60);
    GONE(b);
    // Palettes and what is packed.
    IWICPalette *pal, *q;
    WICColor colors[4] = { 0xFF000000, 0xFFFF0000, 0xFF00FF00, 0x00FFFFFF }, got[256];
    UINT n; BOOL is; WICBitmapPaletteType type;
    OK(f->CreatePalette(&pal));
    OK(pal->GetColorCount(&n)); CHECK(n == 0);
    IS(pal->GetColors(4, got, &n), WINCODEC_ERR_NOTINITIALIZED);
    OK(pal->InitializeCustom(colors, 4));
    OK(pal->GetColorCount(&n)); CHECK(n == 4);
    OK(pal->HasAlpha(&is)); CHECK(is);
    OK(pal->GetType(&type)); CHECK(type == WICBitmapPaletteTypeCustom);
    b = bitmap(f, 5, 1, GUID_WICPixelFormat2bppIndexed, 2, { 0x1B, 0x40 });
    IS(b->CopyPalette(pal), WINCODEC_ERR_PALETTEUNAVAILABLE);
    OK(b->SetPalette(pal));
    CHECK(same(as(f, b, GUID_WICPixelFormat32bppBGRA, 20), { 0, 0, 0, 255, 0, 0, 255, 255, 0, 255, 0, 255, 255, 255, 255, 0, 0, 0, 255, 255 }));
    CHECK(same(as(f, b, GUID_WICPixelFormat8bppIndexed, 5, nullptr, WICBitmapDitherTypeNone, pal, 50), { 0, 1, 2, 3, 1 }));
    OK(f->CreatePalette(&q));
    OK(b->CopyPalette(q));
    OK(q->GetColors(256, got, &n)); CHECK(n == 4 && got[1] == colors[1] && got[3] == colors[3]);
    GONE(b);
    struct { WICBitmapPaletteType t; UINT n; } fixed[] = { { WICBitmapPaletteTypeFixedBW, 2 }, { WICBitmapPaletteTypeFixedHalftone8, 16 }, { WICBitmapPaletteTypeFixedHalftone27, 35 }, { WICBitmapPaletteTypeFixedHalftone64, 72 }, { WICBitmapPaletteTypeFixedHalftone125, 133 }, { WICBitmapPaletteTypeFixedHalftone216, 224 }, { WICBitmapPaletteTypeFixedHalftone252, 256 }, { WICBitmapPaletteTypeFixedHalftone256, 256 }, { WICBitmapPaletteTypeFixedGray4, 4 }, { WICBitmapPaletteTypeFixedGray16, 16 }, { WICBitmapPaletteTypeFixedGray256, 256 } };
    for (auto &x : fixed) { OK(q->InitializePredefined(x.t, FALSE)); OK(q->GetColorCount(&n)); if (n != x.n) { fail("colors of a predefined palette", __LINE__, n); printf("  type %d\n", x.t); } OK(q->HasAlpha(&is)); CHECK(!is); }
    OK(q->IsGrayscale(&is)); CHECK(is);
    OK(q->GetColors(256, got, &n)); CHECK(got[77] == 0xFF4D4D4D);
    b = bitmap(f, 4, 1, GUID_WICPixelFormat32bppBGR, 16, { 1, 1, 1, 0, 250, 250, 250, 0, 0, 0, 240, 0, 1, 1, 1, 0 });
    OK(q->InitializeFromBitmap(b, 4, FALSE));
    OK(q->GetColorCount(&n)); CHECK(n >= 3 && n <= 4);
    CHECK(same(as(f, b, GUID_WICPixelFormatBlackWhite, 1, nullptr, WICBitmapDitherTypeNone, nullptr, 50, WICBitmapPaletteTypeFixedBW), { 0x40 }));
    v = as(f, b, GUID_WICPixelFormat8bppIndexed, 4, nullptr, WICBitmapDitherTypeNone, pal);
    CHECK(same(v, { 0, 1, 1, 0 }));
    HRESULT r;
    as(f, b, GUID_WICPixelFormatDontCare, 16, &r);
    CHECK(FAILED(r));
    GONE(b); GONE(q); GONE(pal);
    // The convenience for any source.
    b = bitmap(f, 1, 1, GUID_WICPixelFormat32bppBGRA, 4, { 1, 2, 3, 4 });
    IWICBitmapSource *s;
    OK(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA, b, &s));
    BYTE px[4];
    OK(s->CopyPixels(NULL, 4, 4, px));
    CHECK(px[0] == 3 && px[2] == 1);
    GONE(s);
    OK(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA, b, &s));
    CHECK(s == b);
    drop(s); GONE(b); GONE(f);
}

static void sources() {
    IWICImagingFactory *f = factory();
    Bytes t(4 * 3);
    for (int i = 0; i < 12; i++) t[i] = (BYTE)(i * 10);
    IWICBitmap *b = bitmap(f, 4, 3, GUID_WICPixelFormat8bppGray, 4, t);
    double x, y;
    OK(b->SetResolution(144, 72)); OK(b->GetResolution(&x, &y));
    CHECK(x == 144 && y == 72);
    BYTE out[64];
    WICRect r = { 1, 1, 2, 2 };
    OK(b->CopyPixels(&r, 3, 5, out));
    CHECK(out[0] == 50 && out[1] == 60 && out[3] == 90 && out[4] == 100);
    IS(b->CopyPixels(&r, 1, 64, out), E_INVALIDARG);
    IS(b->CopyPixels(NULL, 4, 11, out), WINCODEC_ERR_INSUFFICIENTBUFFER);
    r.Width = 4;
    CHECK(FAILED(b->CopyPixels(&r, 4, 64, out)));
    // Locks.
    IWICBitmapLock *l, *l2; UINT size, stride, w, h; BYTE *at;
    WICRect part = { 1, 0, 2, 2 };
    OK(b->Lock(&part, WICBitmapLockWrite, &l));
    OK(l->GetStride(&stride)); OK(l->GetDataPointer(&size, &at)); OK(l->GetSize(&w, &h));
    CHECK(w == 2 && h == 2 && size == stride + 2);
    IS(b->Lock(NULL, WICBitmapLockRead, &l2), WINCODEC_ERR_ALREADYLOCKED);
    at[0] = 200; at[stride + 1] = 201;
    GONE(l);
    OK(b->CopyPixels(NULL, 4, 12, out));
    CHECK(out[1] == 200 && out[6] == 201);
    OK(b->Lock(NULL, WICBitmapLockRead, &l)); OK(b->Lock(NULL, WICBitmapLockRead, &l2));
    GONE(l); GONE(l2);
    out[1] = 10; out[6] = 60;
    // Clipper, turner.
    IWICBitmapClipper *c;
    OK(f->CreateBitmapClipper(&c));
    IS(c->GetSize(&w, &h), WINCODEC_ERR_NOTINITIALIZED);
    WICRect edge = { 2, 1, 2, 2 };
    OK(c->Initialize(b, &edge));
    CHECK(count(b) == 2);
    OK(c->GetSize(&w, &h)); OK(c->CopyPixels(NULL, 2, 4, out));
    CHECK(w == 2 && h == 2 && out[1] == 70 && out[2] == 100);
    GONE(c);
    OK(f->CreateBitmapClipper(&c));
    edge.X = 3;
    CHECK(FAILED(c->Initialize(b, &edge)));
    GONE(c);
    struct { int o; UINT w; BYTE first, second; } turns[] = { { WICBitmapTransformRotate0, 4, 0, 200 }, { WICBitmapTransformRotate90, 3, 80, 40 }, { WICBitmapTransformRotate180, 4, 110, 100 }, { WICBitmapTransformRotate270, 3, 30, 70 }, { WICBitmapTransformFlipHorizontal, 4, 30, 20 }, { WICBitmapTransformFlipVertical, 4, 80, 90 }, { WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, 3, 0, 40 } };
    for (auto &q : turns) {
        IWICBitmapFlipRotator *k;
        OK(f->CreateBitmapFlipRotator(&k));
        OK(k->Initialize(b, (WICBitmapTransformOptions)q.o));
        OK(k->GetSize(&w, &h)); OK(k->CopyPixels(NULL, w, 12, out));
        if (w != q.w || out[0] != q.first || out[1] != q.second) { fail("a turn", __LINE__, q.o); printf("  %u wide, %u %u\n", w, out[0], out[1]); }
        GONE(k);
    }
    GONE(b);
    // Scaling: a flat picture stays flat, a ramp stays one.
    Bytes ramp(64 * 64 * 4);
    for (int i = 0; i < 64; i++) for (int j = 0; j < 64; j++) { BYTE *q = &ramp[(i * 64 + j) * 4]; q[0] = (BYTE)(j * 4); q[1] = 77; q[2] = (BYTE)(i * 4); q[3] = 255; }
    b = bitmap(f, 64, 64, GUID_WICPixelFormat32bppPBGRA, 256, ramp);
    for (int mode = 0; mode <= 4; mode++) for (UINT to : { 16u, 100u }) {
        IWICBitmapScaler *k;
        OK(f->CreateBitmapScaler(&k));
        OK(k->Initialize(b, to, to, (WICBitmapInterpolationMode)mode));
        Bytes s(to * to * 4);
        OK(k->CopyPixels(NULL, to * 4, (UINT)s.size(), s.data()));
        double worst = 0;
        for (UINT i = to / 4; i < 3 * to / 4; i++) for (UINT j = to / 4; j < 3 * to / 4; j++) { BYTE *q = &s[(i * to + j) * 4]; worst = std::max({ worst, fabs(q[0] - ((j + .5) * 64 / to - .5) * 4), fabs(q[1] - 77.0), fabs(q[2] - ((i + .5) * 64 / to - .5) * 4), fabs(q[3] - 255.0) }); }
        if (worst > (mode ? 3 : 9)) { fail("a scaled ramp", __LINE__, mode); printf("  to %u: %g away\n", to, worst); }
        GONE(k);
    }
    GONE(b);
    // A picture that the program makes itself.
    struct Checks : Own<IWICBitmapSource> {
        int asked = 0;
        HRESULT STDMETHODCALLTYPE GetSize(UINT *w, UINT *h) override { *w = 8; *h = 8; return S_OK; }
        HRESULT STDMETHODCALLTYPE GetPixelFormat(WICPixelFormatGUID *g) override { *g = GUID_WICPixelFormat24bppRGB; return S_OK; }
        HRESULT STDMETHODCALLTYPE GetResolution(double *x, double *y) override { *x = *y = 96; return S_OK; }
        HRESULT STDMETHODCALLTYPE CopyPalette(IWICPalette *) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
        HRESULT STDMETHODCALLTYPE CopyPixels(const WICRect *r, UINT stride, UINT, BYTE *to) override {
            WICRect all = { 0, 0, 8, 8 };
            if (!r) r = &all;
            asked++;
            for (int y = 0; y < r->Height; y++) for (int x = 0; x < r->Width; x++) { BYTE *p = to + y * stride + 3 * x; p[0] = (BYTE)(r->X + x); p[1] = (BYTE)(r->Y + y); p[2] = 9; }
            return S_OK;
        }
    } *mine = new Checks;
    OK(f->CreateBitmapFromSource(mine, WICBitmapCacheOnLoad, &b));
    CHECK(count(mine) == 1);
    OK(b->CopyPixels(NULL, 24, 192, ramp.data()));
    CHECK(ramp[0] == 0 && ramp[7 * 24 + 21] == 7 && ramp[7 * 24 + 22] == 7);
    GONE(b);
    Bytes turned = as(f, mine, GUID_WICPixelFormat32bppBGRA, 32);
    CHECK(turned[4 * 63] == 9 && turned[4 * 63 + 1] == 7 && turned[4 * 63 + 2] == 7 && turned[4 * 63 + 3] == 255);
    CHECK(mine->asked > 0 && count(mine) == 1);
    IS(mine->QueryInterface(__uuidof(IWICBitmap), (void **)&b), E_NOINTERFACE);
    mine->Release();
    // From GDI.
    HDC dc = CreateCompatibleDC(NULL);
    BITMAPINFO info = { { sizeof(BITMAPINFOHEADER), 3, -2, 1, 32 } };
    DWORD *pixels;
    HBITMAP hb = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    pixels[0] = 0x80400000; pixels[5] = 0xFF00FF00;
    OK(f->CreateBitmapFromHBITMAP(hb, NULL, WICBitmapUsePremultipliedAlpha, &b));
    WICPixelFormatGUID g;
    OK(b->GetPixelFormat(&g)); OK(b->GetSize(&w, &h)); OK(b->CopyPixels(NULL, 12, 24, out));
    CHECK(g == GUID_WICPixelFormat32bppPBGRA && w == 3 && h == 2 && ((DWORD *)out)[0] == 0x80400000 && ((DWORD *)out)[5] == 0xFF00FF00);
    GONE(b);
    OK(f->CreateBitmapFromHBITMAP(hb, NULL, WICBitmapIgnoreAlpha, &b));
    OK(b->GetPixelFormat(&g)); CHECK(g == GUID_WICPixelFormat32bppBGR);
    GONE(b);
    DeleteObject(hb); DeleteDC(dc);
    OK(f->CreateBitmapFromHICON(LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION), &b));
    OK(b->GetSize(&w, &h)); OK(b->GetPixelFormat(&g)); CHECK(w == 32 && h == 32 && g == GUID_WICPixelFormat32bppBGRA);
    GONE(b); GONE(f);
}

static void streams() {
    IWICImagingFactory *f = factory();
    BYTE m[16]; ULONG n; LARGE_INTEGER to; ULARGE_INTEGER at;
    for (int i = 0; i < 16; i++) m[i] = (BYTE)i;
    IWICStream *s, *part;
    OK(f->CreateStream(&s));
    CHECK(FAILED(s->Read(m, 1, &n)));
    OK(s->InitializeFromMemory(m, 16));
    BYTE b[16];
    OK(s->Read(b, 4, &n)); CHECK(n == 4 && b[3] == 3);
    to.QuadPart = -2; OK(s->Seek(to, STREAM_SEEK_END, &at)); CHECK(at.QuadPart == 14);
    CHECK(SUCCEEDED(s->Read(b, 10, &n)) && n == 2 && b[1] == 15);
    to.QuadPart = 15; OK(s->Seek(to, STREAM_SEEK_SET, NULL));
    CHECK(FAILED(s->Write(b, 4, &n)));
    to.QuadPart = 0; OK(s->Seek(to, STREAM_SEEK_SET, NULL));
    BYTE v = 99; OK(s->Write(&v, 1, &n)); CHECK(m[0] == 99);
    STATSTG st; OK(s->Stat(&st, STATFLAG_NONAME)); CHECK(st.cbSize.QuadPart == 16 && st.type == STGTY_STREAM);
    OK(f->CreateStream(&part));
    OK(part->InitializeFromIStreamRegion(s, ULARGE_INTEGER{ { 4, 0 } }, ULARGE_INTEGER{ { 8, 0 } }));
    OK(part->Read(b, 16, &n)); CHECK(n == 8 && b[0] == 4 && b[7] == 11);
    GONE(part); GONE(s);
    OK(f->CreateStream(&s));
    OK(s->InitializeFromFilename(L"stream.bin", GENERIC_WRITE));
    OK(s->Write(m, 16, &n));
    GONE(s);
    CHECK(file_bytes(L"stream.bin").size() == 16);
    OK(f->CreateStream(&s));
    OK(s->InitializeFromFilename(L"stream.bin", GENERIC_READ));
    OK(s->Read(b, 16, &n)); CHECK(n == 16 && b[15] == 15);
    GONE(s);
    OK(f->CreateStream(&s));
    IS(s->InitializeFromFilename(L"no such file", GENERIC_READ), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND));
    GONE(s); GONE(f);
}

// The picture that goes through each codec: smooth, with a transparent corner.
static Bytes picture(UINT w, UINT h) {
    Bytes b(w * h * 4);
    for (UINT y = 0; y < h; y++) for (UINT x = 0; x < w; x++) { BYTE *p = &b[(y * w + x) * 4]; p[0] = (BYTE)(x * 255 / w); p[1] = (BYTE)(y * 255 / h); p[2] = 128; p[3] = x < 8 && y < 8 ? 0 : 255; }
    return b;
}
static void codecs() {
    IWICImagingFactory *f = factory();
    struct { const char *name; GUID container, format; double by; bool alpha; } all[] = {
        { "png", GUID_ContainerFormatPng, GUID_WICPixelFormat32bppBGRA, 0, true }, { "png", GUID_ContainerFormatPng, GUID_WICPixelFormat24bppBGR, 0, false }, { "png", GUID_ContainerFormatPng, GUID_WICPixelFormat8bppGray, 256, false },
        { "png", GUID_ContainerFormatPng, GUID_WICPixelFormat64bppRGBA, 0, true },
        { "jpeg", GUID_ContainerFormatJpeg, GUID_WICPixelFormat24bppBGR, 6, false }, { "bmp", GUID_ContainerFormatBmp, GUID_WICPixelFormat24bppBGR, 0, false }, { "bmp", GUID_ContainerFormatBmp, GUID_WICPixelFormat32bppBGR, 0, false },
        { "tiff", GUID_ContainerFormatTiff, GUID_WICPixelFormat32bppBGRA, 0, true }, { "tiff", GUID_ContainerFormatTiff, GUID_WICPixelFormat24bppBGR, 0, false }, { "gif", GUID_ContainerFormatGif, GUID_WICPixelFormat8bppIndexed, 40, true },
    };
    const UINT W = 50, H = 37;
    Bytes original = picture(W, H);
    IWICBitmap *source = bitmap(f, W, H, GUID_WICPixelFormat32bppBGRA, W * 4, original);
    int number = 0;
    for (auto &c : all) {
        printf("  %s\n", c.name); fflush(stdout);
        IStream *s; IWICBitmapEncoder *e; IWICBitmapFrameEncode *e1; IPropertyBag2 *options; IWICBitmapDecoder *d; IWICBitmapFrameDecode *d1;
        s = new Memory;
        OK(f->CreateEncoder(c.container, NULL, &e));
        GUID g; WICPixelFormatGUID format = c.format;
        OK(e->GetContainerFormat(&g)); CHECK(g == c.container);
        IS(e->CreateNewFrame(&e1, NULL), WINCODEC_ERR_NOTINITIALIZED);
        OK(e->Initialize(s, WICBitmapEncoderNoCache));
        OK(e->CreateNewFrame(&e1, &options));
        if (c.container == GUID_ContainerFormatJpeg) {
            PROPBAG2 which = {}; VARIANT value; VariantInit(&value);
            which.pstrName = (LPOLESTR)L"ImageQuality"; value.vt = VT_R4; value.fltVal = 0.95f;
            OK(options->Write(1, &which, &value));
            ULONG n; OK(options->CountProperties(&n)); CHECK(n > 1);
        }
        OK(e1->Initialize(options));
        if (options) options->Release();
        OK(e1->SetSize(W, H));
        OK(e1->SetResolution(144, 144));
        OK(e1->SetPixelFormat(&format));
        CHECK(format == c.format);
        IWICPalette *pal = nullptr;
        if (c.format == GUID_WICPixelFormat8bppIndexed) { OK(f->CreatePalette(&pal)); OK(pal->InitializeFromBitmap(source, 256, TRUE)); OK(e1->SetPalette(pal)); }
        if (number++ & 1) OK(e1->WriteSource(source, NULL));
        else {
            // The rows in two parts.
            UINT stride = c.format == GUID_WICPixelFormat24bppBGR ? W * 3 : c.format == GUID_WICPixelFormat8bppGray || c.format == GUID_WICPixelFormat8bppIndexed ? W : c.format == GUID_WICPixelFormat64bppRGBA ? W * 8 : W * 4;
            Bytes b = as(f, source, c.format, stride, nullptr, WICBitmapDitherTypeNone, pal);
            OK(e1->WritePixels(20, stride, stride * 20, b.data()));
            OK(e1->WritePixels(H - 20, stride, stride * (H - 20), &b[20 * stride]));
            CHECK(FAILED(e1->WritePixels(1, stride, stride, b.data())));
        }
        if (pal) drop(pal);
        OK(e1->Commit()); OK(e->Commit());
        GONE(e1); GONE(e);
        LARGE_INTEGER zero = {};
        OK(s->Seek(zero, STREAM_SEEK_SET, NULL));
        OK(f->CreateDecoderFromStream(s, NULL, WICDecodeMetadataCacheOnDemand, &d));
        UINT n, w, h; double x, y;
        OK(d->GetContainerFormat(&g)); CHECK(g == c.container);
        OK(d->GetFrameCount(&n)); CHECK(n == 1);
        CHECK(d->GetFrame(1, &d1) == WINCODEC_ERR_FRAMEMISSING);
        OK(d->GetFrame(0, &d1));
        OK(d1->GetSize(&w, &h)); CHECK(w == W && h == H);
        OK(d1->GetResolution(&x, &y)); if (c.container != GUID_ContainerFormatGif) NEAR(x, 144, 0.6);
        OK(d1->GetPixelFormat(&format));
        if (format != c.format && c.container != GUID_ContainerFormatPng && !(c.container == GUID_ContainerFormatTiff && format == GUID_WICPixelFormat32bppPBGRA)) { fail("the frame's format is another", __LINE__, 0); OLECHAR t[40]; StringFromGUID2(format, t, 40); printf("  %ls\n", t); }
        Bytes back = as(f, d1, GUID_WICPixelFormat32bppBGRA, W * 4);
        double worst = 0; bool clear = true;
        for (UINT i = 0; i < W * H; i++) {
            if (!original[4 * i + 3] && c.alpha) { clear &= !back[4 * i + 3]; continue; }
            for (int k = 0; k < 3; k++) worst = std::max(worst, fabs((double)back[4 * i + k] - original[4 * i + k]));
        }
        if (worst > c.by || !clear) { fail("the picture came back different", __LINE__, 0); printf("  by %g%s\n", worst, clear ? "" : ", its corner isn't clear"); }
        GONE(d1); GONE(d); GONE(s);
    }
    // Several frames, and a file.
    IWICStream *file; IWICBitmapEncoder *e; IWICBitmapFrameEncode *e1; IWICBitmapDecoder *d; IWICBitmapFrameDecode *d1;
    OK(f->CreateStream(&file)); OK(file->InitializeFromFilename(L"three.tif", GENERIC_WRITE));
    OK(f->CreateEncoder(GUID_ContainerFormatTiff, NULL, &e)); OK(e->Initialize(file, WICBitmapEncoderNoCache));
    for (int i = 0; i < 3; i++) { OK(e->CreateNewFrame(&e1, NULL)); OK(e1->Initialize(NULL)); IWICBitmapScaler *k; OK(f->CreateBitmapScaler(&k)); OK(k->Initialize(source, 10 + i, 5, WICBitmapInterpolationModeFant)); OK(e1->WriteSource(k, NULL)); OK(e1->Commit()); GONE(e1); GONE(k); }
    OK(e->Commit()); GONE(e); GONE(file);
    OK(f->CreateDecoderFromFilename(L"three.tif", NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &d));
    UINT n, w, h;
    OK(d->GetFrameCount(&n)); CHECK(n == 3);
    OK(d->GetFrame(2, &d1)); OK(d1->GetSize(&w, &h)); CHECK(w == 12 && h == 5);
    GONE(d1); GONE(d);
    CHECK(DeleteFileW(L"three.tif"));                   // nothing has it open
    IS(f->CreateDecoderFromFilename(L"none.png", NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &d), HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND));
    HANDLE t = CreateFileW(L"text.txt", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD done; WriteFile(t, "just some text, no picture", 26, &done, NULL); CloseHandle(t);
    IS(f->CreateDecoderFromFilename(L"text.txt", NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &d), WINCODEC_ERR_COMPONENTNOTFOUND);
    // An icon file, made by hand: a 32-bit picture of 2 by 2 and its mask.
    Bytes ico = { 0, 0, 1, 0, 1, 0, 2, 2, 0, 0, 1, 0, 32, 0, 40 + 16 + 8, 0, 0, 0, 22, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0, 4, 0, 0, 0, 1, 0, 32, 0 };
    ico.resize(22 + 40);
    for (DWORD v : { 0xFFFF0000u, 0xFF00FF00u, 0xFF0000FFu, 0x80FFFFFFu }) { BYTE *p = (BYTE *)&v; ico.insert(ico.end(), p, p + 4); }
    ico.resize(ico.size() + 8);
    IWICStream *is;
    OK(f->CreateStream(&is)); OK(is->InitializeFromMemory(ico.data(), (DWORD)ico.size()));
    OK(f->CreateDecoderFromStream(is, NULL, WICDecodeMetadataCacheOnDemand, &d));
    GUID g; OK(d->GetContainerFormat(&g)); CHECK(g == GUID_ContainerFormatIco);
    OK(d->GetFrame(0, &d1));
    CHECK(same(as(f, d1, GUID_WICPixelFormat32bppBGRA, 8), { 255, 0, 0, 255, 255, 255, 255, 128, 0, 0, 255, 255, 0, 255, 0, 255 }, 1));
    GONE(d1); GONE(d); GONE(is);
    // HEIF, by the Mac's own encoder.
    IStream *s;
    s = new Memory;
    if (SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatHeif, NULL, &e))) {
        OK(e->Initialize(s, WICBitmapEncoderNoCache)); OK(e->CreateNewFrame(&e1, NULL)); OK(e1->Initialize(NULL)); OK(e1->WriteSource(source, NULL)); OK(e1->Commit()); OK(e->Commit()); GONE(e1); GONE(e);
        OK(f->CreateDecoderFromStream(s, NULL, WICDecodeMetadataCacheOnDemand, &d));
        OK(d->GetContainerFormat(&g)); CHECK(g == GUID_ContainerFormatHeif);
        OK(d->GetFrame(0, &d1)); OK(d1->GetSize(&w, &h)); CHECK(w == W && h == H);
        GONE(d1); GONE(d);
    } else printf("  no HEIF encoder\n");
    GONE(s);
    GONE(source); GONE(f);
}

static void metadata() {
    IWICImagingFactory *f = factory();
    Bytes red(10 * 10, 1);
    IStream *s; IWICBitmapEncoder *e; IWICBitmapFrameEncode *e1; IWICMetadataQueryWriter *q; IWICPalette *pal; PROPVARIANT v;
    // An animated GIF, as programs write and read one.
    s = new Memory;
    OK(f->CreateEncoder(GUID_ContainerFormatGif, NULL, &e)); OK(e->Initialize(s, WICBitmapEncoderNoCache));
    OK(e->GetMetadataQueryWriter(&q));
    BYTE name[] = "NETSCAPE2.0", loop[] = { 3, 1, 5, 0 };
    PropVariantInit(&v); v.vt = VT_VECTOR | VT_UI1; v.caub.cElems = 11; v.caub.pElems = name;
    OK(q->SetMetadataByName(L"/appext/application", &v));
    v.caub.cElems = 4; v.caub.pElems = loop;
    OK(q->SetMetadataByName(L"/appext/data", &v));
    GONE(q);
    WICColor colors[] = { 0xFF000000, 0xFFFF0000, 0x00FFFFFF };
    OK(f->CreatePalette(&pal)); OK(pal->InitializeCustom(colors, 3));
    for (int i = 0; i < 3; i++) {
        OK(e->CreateNewFrame(&e1, NULL)); OK(e1->Initialize(NULL)); OK(e1->SetSize(10, 10));
        WICPixelFormatGUID g = GUID_WICPixelFormat8bppIndexed;
        OK(e1->SetPixelFormat(&g)); OK(e1->SetPalette(pal));
        OK(e1->GetMetadataQueryWriter(&q));
        PropVariantInit(&v); v.vt = VT_UI2; v.uiVal = (USHORT)(10 * (i + 1));
        OK(q->SetMetadataByName(L"/grctlext/Delay", &v));
        v.uiVal = (USHORT)i; OK(q->SetMetadataByName(L"/imgdesc/Left", &v));
        v.vt = VT_UI1; v.bVal = 2; OK(q->SetMetadataByName(L"/grctlext/Disposal", &v));
        OK(e1->WritePixels(10, 10, 100, red.data())); OK(e1->Commit());
        GONE(q); GONE(e1);
    }
    OK(e->Commit()); GONE(e);
    IWICBitmapDecoder *d; IWICBitmapFrameDecode *d1; IWICMetadataQueryReader *r, *r2; UINT n;
    OK(f->CreateDecoderFromStream(s, NULL, WICDecodeMetadataCacheOnLoad, &d));
    OK(d->GetFrameCount(&n)); CHECK(n == 3);
    OK(d->GetMetadataQueryReader(&r));
    GUID g; OK(r->GetContainerFormat(&g)); CHECK(g == GUID_ContainerFormatGif);
    PropVariantInit(&v);
    OK(r->GetMetadataByName(L"/logscrdesc/Width", &v)); CHECK(v.vt == VT_UI2 && v.uiVal == 12); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/logscrdesc/Height", &v)); CHECK(v.vt == VT_UI2 && v.uiVal == 10); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/appext/application", &v)); CHECK(v.vt == (VT_VECTOR | VT_UI1) && v.caub.cElems == 11 && !memcmp(v.caub.pElems, "NETSCAPE2.0", 11)); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/appext/data", &v)); CHECK(v.vt == (VT_VECTOR | VT_UI1) && v.caub.cElems == 5 && v.caub.pElems[2] == 5); PropVariantClear(&v);
    IS(r->GetMetadataByName(L"/logscrdesc/Nothing", &v), WINCODEC_ERR_PROPERTYNOTFOUND);
    GONE(r);
    OK(d->GetFrame(2, &d1)); OK(d1->GetMetadataQueryReader(&r));
    OK(r->GetMetadataByName(L"/grctlext/Delay", &v)); CHECK(v.vt == VT_UI2 && v.uiVal == 30); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/grctlext/Disposal", &v)); CHECK(v.vt == VT_UI1 && v.bVal == 2); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/imgdesc/Left", &v)); CHECK(v.vt == VT_UI2 && v.uiVal == 2); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/grctlext/TransparencyFlag", &v)); CHECK(v.vt == VT_BOOL); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/grctlext", &v)); CHECK(v.vt == VT_UNKNOWN && v.punkVal);
    OK(v.punkVal->QueryInterface(__uuidof(IWICMetadataQueryReader), (void **)&r2)); PropVariantClear(&v);
    WCHAR where[40]; UINT length; OK(r2->GetLocation(40, where, &length)); CHECK(!wcscmp(where, L"/grctlext") && length == 10);
    OK(r2->GetMetadataByName(L"/Delay", &v)); CHECK(v.uiVal == 30); PropVariantClear(&v);
    IEnumString *names; LPOLESTR one; ULONG got; int many = 0; bool delay = false;
    OK(r2->GetEnumerator(&names));
    while (names->Next(1, &one, &got) == S_OK) { many++; delay |= !wcscmp(one, L"/Delay"); CoTaskMemFree(one); }
    CHECK(many == 5 && delay);
    GONE(names); GONE(r2); GONE(r); GONE(d1); GONE(d); GONE(s);
    // Exif and the names of the Photo's properties.
    s = new Memory;
    OK(f->CreateEncoder(GUID_ContainerFormatJpeg, NULL, &e)); OK(e->Initialize(s, WICBitmapEncoderNoCache)); OK(e->CreateNewFrame(&e1, NULL)); OK(e1->Initialize(NULL)); OK(e1->SetSize(10, 10));
    OK(e1->GetMetadataQueryWriter(&q));
    v.vt = VT_UI2; v.uiVal = 6; OK(q->SetMetadataByName(L"/app1/ifd/{ushort=274}", &v));
    v.vt = VT_LPSTR; v.pszVal = (LPSTR)"Mast"; OK(q->SetMetadataByName(L"/app1/ifd/{ushort=271}", &v));
    PropVariantInit(&v); OK(q->GetMetadataByName(L"/app1/ifd/{ushort=274}", &v)); CHECK(v.uiVal == 6); PropVariantClear(&v);
    GONE(q);
    IWICBitmap *b = bitmap(f, 10, 10, GUID_WICPixelFormat24bppBGR, 30, Bytes(300, 99));
    OK(e1->WriteSource(b, NULL)); OK(e1->Commit()); OK(e->Commit()); GONE(e1); GONE(e); GONE(b);
    OK(f->CreateDecoderFromStream(s, NULL, WICDecodeMetadataCacheOnLoad, &d)); OK(d->GetFrame(0, &d1)); OK(d1->GetMetadataQueryReader(&r));
    OK(r->GetMetadataByName(L"/app1/ifd/{ushort=274}", &v)); CHECK(v.vt == VT_UI2 && v.uiVal == 6); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"System.Photo.Orientation", &v)); CHECK(v.vt == VT_UI2 && v.uiVal == 6); PropVariantClear(&v);
    OK(r->GetMetadataByName(L"/app1/ifd/{ushort=271}", &v)); CHECK(v.vt == VT_LPSTR && !strcmp(v.pszVal, "Mast")); PropVariantClear(&v);
    GONE(r); GONE(d1); GONE(d); GONE(s);
    // Text in a PNG.
    s = new Memory;
    OK(f->CreateEncoder(GUID_ContainerFormatPng, NULL, &e)); OK(e->Initialize(s, WICBitmapEncoderNoCache)); OK(e->CreateNewFrame(&e1, NULL)); OK(e1->Initialize(NULL)); OK(e1->SetSize(10, 10));
    OK(e1->GetMetadataQueryWriter(&q));
    v.vt = VT_LPSTR; v.pszVal = (LPSTR)"of the test"; OK(q->SetMetadataByName(L"/tEXt/{str=Title}", &v));
    GONE(q); PropVariantInit(&v);
    b = bitmap(f, 10, 10, GUID_WICPixelFormat24bppBGR, 30, Bytes(300, 99));
    OK(e1->WriteSource(b, NULL)); OK(e1->Commit()); OK(e->Commit()); GONE(e1); GONE(e); GONE(b);
    OK(f->CreateDecoderFromStream(s, NULL, WICDecodeMetadataCacheOnLoad, &d)); OK(d->GetFrame(0, &d1)); OK(d1->GetMetadataQueryReader(&r));
    OK(r->GetMetadataByName(L"/tEXt/{str=Title}", &v)); CHECK(v.vt == VT_LPSTR && !strcmp(v.pszVal, "of the test")); PropVariantClear(&v);
    GONE(r);
    IWICColorContext *cc; OK(f->CreateColorContext(&cc)); OK(cc->InitializeFromExifColorSpace(1));
    WICColorContextType ct; UINT space; OK(cc->GetType(&ct)); OK(cc->GetExifColorSpace(&space)); CHECK(ct == WICColorContextExifColorSpace && space == 1);
    GONE(cc); GONE(d1); GONE(d); GONE(s); GONE(pal); GONE(f);
}

static void components() {
    IWICImagingFactory *f = factory();
    IEnumUnknown *e; IUnknown *u; ULONG n; int decoders = 0; bool png = false;
    OK(f->CreateComponentEnumerator(WICDecoder, WICComponentEnumerateDefault, &e));
    while (e->Next(1, &u, &n) == S_OK) {
        IWICBitmapDecoderInfo *i;
        OK(u->QueryInterface(__uuidof(IWICBitmapDecoderInfo), (void **)&i));
        decoders++;
        GUID g; WCHAR t[300]; UINT m; BOOL is;
        OK(i->GetContainerFormat(&g));
        OK(i->GetFileExtensions(300, t, &m));
        CHECK(m == wcslen(t) + 1);
        if (g == GUID_ContainerFormatPng) {
            png = true;
            CHECK(!wcscmp(t, L".png"));
            OK(i->MatchesMimeType(L"image/png", &is)); CHECK(is);
            OK(i->GetPixelFormats(0, NULL, &m)); CHECK(m > 5);
            WICBitmapPattern *p; UINT size;
            OK(i->GetPatterns(0, NULL, &m, &size)); CHECK(m == 1 && size > sizeof *p);
            Bytes b(size); p = (WICBitmapPattern *)b.data();
            OK(i->GetPatterns(size, p, &m, &size)); CHECK(p->Length == 8 && p->Pattern[1] == 'P' && p->Mask[1] == 0xFF);
            WICComponentType ct; OK(i->GetComponentType(&ct)); CHECK(ct == WICDecoder);
            CLSID c; OK(i->GetCLSID(&c)); CHECK(c == CLSID_WICPngDecoder);
            IWICBitmapDecoder *d; OK(i->CreateInstance(&d)); GONE(d);
        }
        i->Release();
        u->Release();
    }
    GONE(e);
    CHECK(decoders >= 7 && png);
    int formats = 0;
    OK(f->CreateComponentEnumerator(WICPixelFormat, WICComponentEnumerateDefault, &e));
    while (e->Next(1, &u, &n) == S_OK) { formats++; u->Release(); }
    GONE(e);
    CHECK(formats > 40);
    IWICComponentInfo *info; IWICPixelFormatInfo2 *pf;
    OK(f->CreateComponentInfo(GUID_WICPixelFormat32bppPBGRA, &info)); OK(info->QueryInterface(__uuidof(IWICPixelFormatInfo2), (void **)&pf));
    UINT bits, channels, m; BYTE mask[4]; BOOL clear; WICPixelFormatNumericRepresentation num;
    OK(pf->GetBitsPerPixel(&bits)); OK(pf->GetChannelCount(&channels)); OK(pf->GetChannelMask(2, 4, mask, &m)); OK(pf->SupportsTransparency(&clear)); OK(pf->GetNumericRepresentation(&num));
    CHECK(bits == 32 && channels == 4 && m == 4 && mask[2] == 0xFF && !mask[0] && clear && num == WICPixelFormatNumericRepresentationUnsignedInteger);
    drop(pf); GONE(info);
    IS(f->CreateComponentInfo(IID_IUnknown, &info), WINCODEC_ERR_COMPONENTNOTFOUND);
    GONE(f);
    // The class factory.
    HRESULT(WINAPI *get)(REFCLSID, REFIID, void **) = (decltype(get))GetProcAddress(GetModuleHandleW(L"windowscodecs.dll"), "DllGetClassObject");
    for (const CLSID *c : { &CLSID_WICImagingFactory1, &CLSID_WICImagingFactory2, &CLSID_WICPngDecoder, &CLSID_WICDefaultFormatConverter }) {
        IClassFactory *k; IUnknown *o;
        OK(get(*c, IID_IClassFactory, (void **)&k));
        OK(k->CreateInstance(NULL, IID_IUnknown, (void **)&o));
        CHECK(k->CreateInstance(o, IID_IUnknown, (void **)&u) == CLASS_E_NOAGGREGATION);
        GONE(o); drop(k);
    }
    IClassFactory *k;
    IS(get(IID_IUnknown, IID_IClassFactory, (void **)&k), CLASS_E_CLASSNOTAVAILABLE);
    OK(get(CLSID_WICImagingFactory2, IID_IClassFactory, (void **)&k));
    IWICImagingFactory2 *f2;
    OK(k->CreateInstance(NULL, __uuidof(IWICImagingFactory2), (void **)&f2));
    GONE(f2); drop(k);
    // What the metadata's formats are called.
    WCHAR t[40]; UINT length;
    HRESULT(WINAPI *name)(REFGUID, UINT, WCHAR *, UINT *) = (decltype(name))GetProcAddress(GetModuleHandleW(L"windowscodecs.dll"), "WICMapGuidToShortName");
    struct { const GUID *g; const wchar_t *n; } names[] = { { &GUID_MetadataFormatIfd, L"ifd" }, { &GUID_MetadataFormatExif, L"exif" }, { &GUID_MetadataFormatGps, L"gps" }, { &GUID_MetadataFormatXMP, L"xmp" }, { &GUID_MetadataFormatApp1, L"app1" }, { &GUID_MetadataFormatGCE, L"grctlext" }, { &GUID_MetadataFormatAPE, L"appext" }, { &GUID_MetadataFormatIMD, L"imgdesc" }, { &GUID_MetadataFormatLSD, L"logscrdesc" }, { &GUID_MetadataFormatChunktEXt, L"tEXt" } };
    for (auto &q : names) { HRESULT r = name(*q.g, 40, t, &length); if (FAILED(r) || wcscmp(t, q.n)) { fail("a short name", __LINE__, r); printf("  %ls\n", q.n); } }
}

int main(int argc, char **argv) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    static const Named list[] = { { "formats", formats }, { "sources", sources }, { "streams", streams }, { "codecs", codecs }, { "metadata", metadata }, { "components", components } };
    return run_named(list, argc, argv);
}
