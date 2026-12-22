// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the test programs share: the flat API, checks that say their line, and a few helpers. Each program says "NAME:
// done" when nothing failed.
#pragma once
#include <winsock2.h>
#include <windows.h>
#include <objbase.h>
#include <gdiplus.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using std::max;
using std::min;
using namespace Gdiplus;
using namespace Gdiplus::DllExports;

inline int failures;
inline const int unbuffered = setvbuf(stdout, nullptr, _IONBF, 0);     // what a crash leaves is there
#define CHECK(c) do { if (!(c)) { printf("  line %d: %s\n", __LINE__, #c); failures++; } } while (0)
#define OK(call) do { int s_ = (int)(call); if (s_) { printf("  line %d: %s: status %d\n", __LINE__, #call, s_); failures++; } } while (0)
#define IS(call, status) do { int s_ = (int)(call); if (s_ != (int)(status)) { printf("  line %d: %s: status %d, not %d\n", __LINE__, #call, s_, (int)(status)); failures++; } } while (0)
#define CLOSE(a, b, by) do { double a_ = (a), b_ = (b); if (!(std::fabs(a_ - b_) <= (by))) { printf("  line %d: %s is %g, not %g\n", __LINE__, #a, a_, b_); failures++; } } while (0)
#define SAME(a, b) do { unsigned long long a_ = (unsigned long long)(a), b_ = (unsigned long long)(b); if (a_ != b_) { printf("  line %d: %s is %llx, not %llx\n", __LINE__, #a, a_, b_); failures++; } } while (0)
inline int done(const char *name) { if (failures) printf("%s: %d failed\n", name, failures); else printf("%s: done\n", name); return failures != 0; }

struct Started {
    ULONG_PTR token = 0;
    Started() { GdiplusStartupInput in; OK(GdiplusStartup(&token, &in, nullptr)); }
    ~Started() { GdiplusShutdown(token); }
};
// A stream in memory, the program's own.
struct Memory : IStream {
    std::vector<BYTE> data;
    size_t at = 0;
    ULONG count = 1;
    STDMETHODIMP QueryInterface(REFIID id, void **out) override { if (id != IID_IUnknown && id != IID_ISequentialStream && id != IID_IStream) { *out = nullptr; return E_NOINTERFACE; } AddRef(); *out = this; return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return ++count; }
    STDMETHODIMP_(ULONG) Release() override { ULONG n = --count; if (!n) delete this; return n; }
    STDMETHODIMP Read(void *to, ULONG n, ULONG *done) override { ULONG k = ULONG(min<size_t>(n, at < data.size() ? data.size() - at : 0)); memcpy(to, data.data() + at, k); at += k; if (done) *done = k; return k == n ? S_OK : S_FALSE; }
    STDMETHODIMP Write(const void *from, ULONG n, ULONG *done) override { if (data.size() < at + n) data.resize(at + n); memcpy(data.data() + at, from, n); at += n; if (done) *done = n; return S_OK; }
    STDMETHODIMP Seek(LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *place) override { at = size_t((origin == STREAM_SEEK_SET ? 0 : origin == STREAM_SEEK_CUR ? at : data.size()) + move.QuadPart); if (place) place->QuadPart = at; return S_OK; }
    STDMETHODIMP SetSize(ULARGE_INTEGER n) override { data.resize(size_t(n.QuadPart)); return S_OK; }
    STDMETHODIMP CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *) override { return E_NOTIMPL; }
    STDMETHODIMP Commit(DWORD) override { return S_OK; }
    STDMETHODIMP Revert() override { return S_OK; }
    STDMETHODIMP LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return S_OK; }
    STDMETHODIMP UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return S_OK; }
    STDMETHODIMP Stat(STATSTG *s, DWORD) override { *s = {}; s->type = STGTY_STREAM; s->cbSize.QuadPart = data.size(); return S_OK; }
    STDMETHODIMP Clone(IStream **out) override { *out = nullptr; return E_NOTIMPL; }
    virtual ~Memory() = default;
};
// A bitmap to draw on, and its pixels.
struct Canvas {
    GpBitmap *b = nullptr;
    GpGraphics *g = nullptr;
    int w, h;
    Canvas(int w, int h, ARGB back = 0xFFFFFFFF, PixelFormat format = PixelFormat32bppARGB) : w(w), h(h) {
        OK(GdipCreateBitmapFromScan0(w, h, 0, format, nullptr, &b));
        OK(GdipGetImageGraphicsContext(b, &g));
        OK(GdipGraphicsClear(g, back));
    }
    ~Canvas() { if (g) GdipDeleteGraphics(g); GdipDisposeImage(b); }
    Canvas(const Canvas &) = delete;
    ARGB at(int x, int y) const { ARGB c = 0x12345678; GdipBitmapGetPixel(b, x, y, &c); return c; }
    // How many pixels aren't of a colour, and where they are.
    int count(ARGB back, Rect *where = nullptr) const {
        BitmapData d;
        Rect all(0, 0, w, h);
        if (GdipBitmapLockBits(b, &all, ImageLockModeRead, PixelFormat32bppARGB, &d)) return -1;
        int n = 0, l = w, t = h, r = 0, e = 0;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (((ARGB *)((BYTE *)d.Scan0 + y * d.Stride))[x] != back) { n++; l = min(l, x); t = min(t, y); r = max(r, x + 1); e = max(e, y + 1); }
        GdipBitmapUnlockBits(b, &d);
        if (where) *where = Rect(l, t, r - l, e - t);
        return n;
    }
    void clear(ARGB c = 0xFFFFFFFF) { GdipGraphicsClear(g, c); }
};
inline GpBrush *solid(ARGB c) { GpSolidFill *b = nullptr; OK(GdipCreateSolidFill(c, &b)); return b; }
inline const CLSID *codec(const WCHAR *mime) {
    static CLSID found;
    UINT n = 0, size = 0;
    GdipGetImageEncodersSize(&n, &size);
    std::vector<BYTE> room(size);
    auto *info = (ImageCodecInfo *)room.data();
    GdipGetImageEncoders(n, size, info);
    for (UINT i = 0; i < n; i++) if (!wcscmp(info[i].MimeType, mime)) { found = info[i].Clsid; return &found; }
    printf("  no encoder for %ls\n", mime);
    failures++;
    return nullptr;
}
inline void save(GpImage *i, const WCHAR *name) { OK(GdipSaveImageToFile(i, name, codec(L"image/png"), nullptr)); }
inline int channel(ARGB c, int shift) { return c >> shift & 255; }
// Whether two colours are alike within so many steps in each part.
inline bool like(ARGB a, ARGB b, int by) { for (int s = 0; s < 32; s += 8) if (abs(channel(a, s) - channel(b, s)) > by) return false; return true; }
#define LIKE(a, b, by) do { ARGB a_ = (a), b_ = (b); if (!like(a_, b_, by)) { printf("  line %d: %s is %08lx, not %08lx\n", __LINE__, #a, a_, b_); failures++; } } while (0)
