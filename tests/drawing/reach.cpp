// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Memory that the bridge and the program show each other: more of it than 16 MB at once, files and sections by their
// handles, and what the bridge keeps for the program. In 32-bit programs all of this has to lie below 4 GB.
#include "test.hpp"
#include <wincodec.h>
#include <dwrite_3.h>
#include <d2d1_3.h>
#include <d2d1effects.h>

static const UINT WIDE = 3000, HIGH = 2500;                 // 30 MB of 32 bits for each pixel
static UINT32 color(UINT x, UINT y) { return 0xFF000000 | (x * 7 + y * 13) << 8 | ((x ^ y) & 255); }
static bool right(const BYTE *at, UINT stride) {
    for (UINT y = 0; y < HIGH; y += 7) for (UINT x = 0; x < WIDE; x += 3) if (*(const UINT32 *)(at + y * stride + x * 4) != color(x, y)) { printf("  %u, %u\n", x, y); return false; }
    return true;
}
// A picture of the program's own.
struct Mine : Own<IWICBitmapSource> {
    UINT most = 0;
    HRESULT STDMETHODCALLTYPE GetSize(UINT *w, UINT *h) override { *w = WIDE; *h = HIGH; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPixelFormat(WICPixelFormatGUID *g) override { *g = GUID_WICPixelFormat32bppBGRA; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetResolution(double *x, double *y) override { *x = *y = 96; return S_OK; }
    HRESULT STDMETHODCALLTYPE CopyPalette(IWICPalette *) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
    HRESULT STDMETHODCALLTYPE CopyPixels(const WICRect *r, UINT stride, UINT size, BYTE *to) override {
        WICRect all = { 0, 0, (INT)WIDE, (INT)HIGH };
        if (!r) r = &all;
        most = std::max(most, size);
        for (INT y = 0; y < r->Height; y++) for (INT x = 0; x < r->Width; x++) ((UINT32 *)(to + y * stride))[x] = color(r->X + x, r->Y + y);
        return S_OK;
    }
};
static IWICImagingFactory *imaging() { IWICImagingFactory *f = nullptr; HRESULT r = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void **)&f); if (FAILED(r)) fail("the factory", __LINE__, r); return f; }

static void large() {
    IWICImagingFactory *f = imaging();
    if (!f) return;
    Mine *mine = new Mine;
    IWICBitmap *b; IWICBitmapLock *l;
    OK(f->CreateBitmapFromSource(mine, WICBitmapCacheOnLoad, &b));
    CHECK(mine->most >= WIDE * HIGH * 4);
    UINT stride, size; BYTE *at;
    OK(b->Lock(NULL, WICBitmapLockRead | WICBitmapLockWrite, &l));
    OK(l->GetStride(&stride)); OK(l->GetDataPointer(&size, &at));
    CHECK(size >= WIDE * HIGH * 4 && right(at, stride));
    // What is written there is the bitmap's.
    UINT32 *last = (UINT32 *)(at + (HIGH - 1) * stride) + WIDE - 1, was = *last;
    *last = 0x12345678;
    drop(l);
    WICRect corner = { (INT)WIDE - 1, (INT)HIGH - 1, 1, 1 };
    UINT32 one = 0;
    OK(b->CopyPixels(&corner, 4, 4, (BYTE *)&one));
    CHECK(one == 0x12345678);
    OK(b->Lock(&corner, WICBitmapLockWrite, &l)); OK(l->GetDataPointer(&size, &at)); *(UINT32 *)at = was; drop(l);
    // Into a file in the program's memory, and back out of it.
    Memory *m = new Memory;
    IWICBitmapEncoder *e; IWICBitmapFrameEncode *frame; IPropertyBag2 *bag; WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    OK(f->CreateEncoder(GUID_ContainerFormatBmp, NULL, &e)); OK(e->Initialize(m, WICBitmapEncoderNoCache)); OK(e->CreateNewFrame(&frame, &bag));
    PROPBAG2 name = {}; VARIANT v = {}; HRESULT found = E_FAIL; ULONG n;
    OK(bag->CountProperties(&n)); OK(bag->GetPropertyInfo(0, 1, &name, &n));
    CHECK(n == 1 && name.vt == VT_BOOL && name.pstrName && !wcscmp(name.pstrName, L"EnableV5Header32bppBGRA"));
    v.vt = VT_BOOL; v.boolVal = VARIANT_TRUE;
    OK(bag->Write(1, &name, &v));
    VARIANT back = {};
    OK(bag->Read(1, &name, NULL, &back, &found));
    CHECK(found == S_OK && back.vt == VT_BOOL && back.boolVal == VARIANT_TRUE);
    CoTaskMemFree(name.pstrName);
    OK(frame->Initialize(bag)); OK(frame->SetSize(WIDE, HIGH)); OK(frame->SetPixelFormat(&format)); OK(frame->WriteSource(b, NULL)); OK(frame->Commit()); OK(e->Commit());
    drop(bag); drop(frame); drop(e);
    CHECK(m->bytes.size() > WIDE * HIGH * 4);
    IWICBitmapDecoder *d; IWICBitmapFrameDecode *p;
    OK(f->CreateDecoderFromStream(m, NULL, WICDecodeMetadataCacheOnLoad, &d)); OK(d->GetFrame(0, &p));
    std::vector<BYTE> all(WIDE * HIGH * 4);
    IWICFormatConverter *c;
    OK(f->CreateFormatConverter(&c)); OK(c->Initialize(p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom));
    OK(c->CopyPixels(NULL, WIDE * 4, (UINT)all.size(), all.data()));
    CHECK(right(all.data(), WIDE * 4));
    drop(c); drop(p); drop(d);
    // The same file by its handle.
    HANDLE file = CreateFileW(L"C:\\reach.bmp", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD done = 0;
    CHECK(file != INVALID_HANDLE_VALUE && WriteFile(file, m->bytes.data(), (DWORD)m->bytes.size(), &done, NULL) && done == m->bytes.size());
    SetFilePointer(file, 0, NULL, FILE_BEGIN);
    OK(f->CreateDecoderFromFileHandle((ULONG_PTR)file, NULL, WICDecodeMetadataCacheOnDemand, &d)); OK(d->GetFrame(0, &p));
    UINT w, h;
    OK(p->GetSize(&w, &h));
    CHECK(w == WIDE && h == HIGH);
    drop(p); drop(d);
    CloseHandle(file); DeleteFileW(L"C:\\reach.bmp");
    GONE(m); GONE(b); GONE(mine);
    // A bitmap out of a section.
    HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x10000, NULL);
    UINT32 *view = (UINT32 *)MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0);
    CHECK(view != NULL);
    for (UINT i = 0; view && i < 64 * 32; i++) view[1024 + i] = color(i % 64, i / 64);
    HRESULT(WINAPI *from)(UINT, UINT, REFWICPixelFormatGUID, HANDLE, UINT, UINT, IWICBitmap **) = (decltype(from))GetProcAddress(GetModuleHandleW(L"windowscodecs.dll"), "WICCreateBitmapFromSection");
    OK(from(64, 32, GUID_WICPixelFormat32bppBGRA, section, 256, 4096, &b));
    corner = { 63, 31, 1, 1 };
    OK(b->CopyPixels(&corner, 4, 4, (BYTE *)&one));
    CHECK(one == color(63, 31));
    GONE(b);
    UnmapViewOfFile(view); CloseHandle(section);
    // GDI's bitmap of more than 16 MB.
    BITMAPINFO info = { { sizeof(BITMAPINFOHEADER), (LONG)WIDE, -(LONG)HIGH, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }, {} };
    void *bits = NULL;
    HBITMAP gdi = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    CHECK(gdi && bits);
    for (UINT y = 0; bits && y < HIGH; y++) for (UINT x = 0; x < WIDE; x++) ((UINT32 *)bits)[y * WIDE + x] = color(x, y);
    OK(f->CreateBitmapFromHBITMAP(gdi, NULL, WICBitmapUseAlpha, &b));
    OK(b->CopyPixels(NULL, WIDE * 4, (UINT)all.size(), all.data()));
    CHECK(right(all.data(), WIDE * 4));
    GONE(b); DeleteObject(gdi); GONE(f);
}

static void mapped() {
    ID2D1Factory1 *f; ID2D1DeviceContext *c = nullptr; IWICImagingFactory *w = imaging(); IWICBitmap *b; ID2D1RenderTarget *t;
    OK(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), NULL, (void **)&f));
    OK(w->CreateBitmap(16, 16, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &b));
    OK(f->CreateWicBitmapRenderTarget(b, D2D1::RenderTargetProperties(), &t));
    OK(t->QueryInterface(__uuidof(ID2D1DeviceContext), (void **)&c));
    std::vector<UINT32> all(WIDE * HIGH);
    for (UINT y = 0; y < HIGH; y++) for (UINT x = 0; x < WIDE; x++) all[y * WIDE + x] = color(x, y);
    D2D1_BITMAP_PROPERTIES1 how = { { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }, 96, 96, D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, NULL };
    ID2D1Bitmap1 *m;
    OK(c->CreateBitmap(D2D1::SizeU(WIDE, HIGH), all.data(), WIDE * 4, &how, &m));
    D2D1_MAPPED_RECT r = {};
    OK(m->Map(D2D1_MAP_OPTIONS_READ, &r));
    CHECK(r.bits && r.pitch >= WIDE * 4 && right(r.bits, r.pitch));
    OK(m->Unmap());
    // An effect's value that is an object, there and back.
    ID2D1Effect *e; IWICBitmapSource *back = NULL; IUnknown *had = NULL;
    OK(c->CreateEffect(CLSID_D2D1BitmapSource, &e));
    CHECK(e->GetValueSize(0) == sizeof(void *));
    OK(e->GetValue(0, (BYTE *)&had, sizeof had));
    CHECK(!had);
    OK(e->SetValue(0, (const BYTE *)&b, sizeof b));
    CHECK(count(b) > 1);
    OK(e->GetValue(0, (BYTE *)&back, sizeof back));
    UINT x = 0, y = 0;
    CHECK(back && SUCCEEDED(back->GetSize(&x, &y)) && x == 16 && y == 16);
    drop(back);
    IS(e->SetValue(0, (const BYTE *)&b, 2 * sizeof b), E_INVALIDARG);
    GONE(e); GONE(m); drop(c); GONE(t); GONE(b); GONE(w); GONE(f);
}

static void runs() {
    IDWriteFactory4 *f; IDWriteFontCollection *all; IDWriteFontFamily *family; IDWriteFont *font; IDWriteFontFace *face;
    OK(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory4), (IUnknown **)&f));
    IDWriteFactory *first = f;
    OK(first->GetSystemFontCollection(&all, FALSE));
    UINT32 at; BOOL there;
    OK(all->FindFamilyName(L"Segoe UI Emoji", &at, &there));
    if (!there) OK(all->FindFamilyName(L"Apple Color Emoji", &at, &there));
    CHECK(there);
    OK(all->GetFontFamily(at, &family)); OK(family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font)); OK(font->CreateFontFace(&face));
    UINT32 codes[] = { 0x1F600, 0x1F601 }; UINT16 g[2];
    OK(face->GetGlyphIndices(codes, 2, g));
    FLOAT advances[] = { 40, 40 };
    DWRITE_GLYPH_RUN run = { face, 32, 2, g, advances, NULL, FALSE, 0 };
    IDWriteColorGlyphRunEnumerator1 *e;
    OK(f->TranslateColorGlyphRun(D2D1::Point2F(5, 50), &run, NULL, DWRITE_GLYPH_IMAGE_FORMATS_PNG, DWRITE_MEASURING_MODE_NATURAL, NULL, 0, &e));
    int n = 0;
    BOOL more;
    while (SUCCEEDED(e->MoveNext(&more)) && more) {
        const DWRITE_COLOR_GLYPH_RUN *one = NULL; const DWRITE_COLOR_GLYPH_RUN1 *new_one = NULL;
        IDWriteColorGlyphRunEnumerator *old = e;
        OK(old->GetCurrentRun(&one)); OK(e->GetCurrentRun(&new_one));
        CHECK(one && one->glyphRun.fontFace == face && one->glyphRun.glyphCount == 1 && one->glyphRun.glyphIndices[0] == g[n] && one->glyphRun.fontEmSize == 32);
        CHECK(one->baselineOriginX == 5 + 40 * n && one->baselineOriginY == 50 && one->paletteIndex == 0xFFFF);
        CHECK(new_one && new_one->glyphImageFormat == DWRITE_GLYPH_IMAGE_FORMATS_PNG && new_one->measuringMode == DWRITE_MEASURING_MODE_NATURAL && new_one->glyphRun.glyphIndices[0] == g[n]);
        CHECK(one->glyphRun.fontFace->GetGlyphCount() == face->GetGlyphCount());
        n++;
    }
    CHECK(n == 2);
    GONE(e);
    // The whole of a font's file, of which the emoji's has far more than 16 MB, and a table of it.
    IDWriteFontFile *file = NULL; IDWriteFontFileLoader *loader; IDWriteFontFileStream *stream; UINT32 one = 1, size; const void *key;
    OK(face->GetFiles(&one, &file)); OK(file->GetReferenceKey(&key, &size)); OK(file->GetLoader(&loader)); OK(loader->CreateStreamFromKey(key, size, &stream));
    UINT64 whole = 0; const void *start; void *context;
    OK(stream->GetFileSize(&whole));
    OK(stream->ReadFileFragment(&start, 0, whole, &context));
    UINT32 sum = 0;
    for (UINT64 i = 0; i < whole; i += 4096) sum += ((const BYTE *)start)[i];
    printf("  a font's file of %u bytes, %u\n", (UINT)whole, sum ? 1 : 0);
    CHECK(whole > 1000 && sum);
    BYTE tail = ((const BYTE *)start)[whole - 1];
    stream->ReleaseFileFragment(context);
    OK(stream->ReadFileFragment(&start, whole - 1, 1, &context));
    CHECK(*(const BYTE *)start == tail);
    stream->ReleaseFileFragment(context);
    const void *table; BOOL exists = FALSE;
    OK(face->TryGetFontTable(DWRITE_MAKE_OPENTYPE_TAG('s', 'b', 'i', 'x'), &table, &size, &context, &exists));
    CHECK(exists && size > 1000);
    sum = 0;
    for (UINT32 i = 0; exists && i < size; i += 4096) sum += ((const BYTE *)table)[i];
    CHECK(sum);
    if (exists) face->ReleaseFontTable(context);
    drop(stream); drop(loader); drop(file); drop(font); drop(family); drop(all); GONE(face); GONE(f);
}

int main(int argc, char **argv) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    static const Named list[] = { { "large", large }, { "mapped", mapped }, { "runs", runs } };
    return run_named(list, argc, argv);
}
