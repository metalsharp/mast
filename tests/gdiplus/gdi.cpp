// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// GDI+ and GDI on the same pixels: a Graphics on a DC's bitmaps of several depths, a DC from a Graphics, HBITMAPs,
// icons, DIBs and resources.
#include "test.h"

struct Section {
    HDC dc; HBITMAP b; HGDIOBJ old; void *bits = nullptr; int w, h, depth;
    Section(int w, int h, int depth) : w(w), h(h), depth(depth) {
        BITMAPINFO i = {}; i.bmiHeader.biSize = sizeof i.bmiHeader; i.bmiHeader.biWidth = w; i.bmiHeader.biHeight = -h; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = WORD(depth);
        dc = CreateCompatibleDC(nullptr); b = CreateDIBSection(dc, &i, DIB_RGB_COLORS, &bits, nullptr, 0); old = SelectObject(dc, b); RECT r = { 0, 0, w, h }; FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH)); GdiFlush();
    }
    ~Section() { SelectObject(dc, old); DeleteObject(b); DeleteDC(dc); }
};
static void on_a_dc() {
    static const int depths[] = { 32, 24, 16 };
    for (int depth : depths) {
        Section s(60, 40, depth); GpGraphics *g = nullptr; OK(GdipCreateFromHDC(s.dc, &g)); GpBrush *red = solid(0xFFFF0000), *half = solid(0x8000FF00);
        OK(GdipFillRectangle(g, red, 10, 10, 10, 10)); CHECK(GetPixel(s.dc, 10, 10) == RGB(255, 0, 0) && GetPixel(s.dc, 19, 19) == RGB(255, 0, 0) && GetPixel(s.dc, 20, 20) == RGB(255, 255, 255) && GetPixel(s.dc, 9, 10) == RGB(255, 255, 255));
        // What GDI drew is under what GDI+ draws.
        RECT r = { 30, 0, 40, 10 }; HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255)); FillRect(s.dc, &r, blue); DeleteObject(blue); OK(GdipFillRectangle(g, half, 30, 0, 10, 10)); COLORREF c = GetPixel(s.dc, 35, 5); if (abs(GetGValue(c) - 128) > 8 || abs(GetBValue(c) - 127) > 8 || GetRValue(c) > 8) { printf("  depth %d: blended %06lx\n", depth, (unsigned long)c); failures++; }
        // The DC's clip counts, and a DC goes in and out of the Graphics.
        HRGN clip = CreateRectRgn(0, 30, 5, 40); SelectClipRgn(s.dc, clip); GpGraphics *q = nullptr; OK(GdipCreateFromHDC2(s.dc, nullptr, &q)); OK(GdipFillRectangle(q, red, 0, 25, 20, 15)); GdipDeleteGraphics(q); SelectClipRgn(s.dc, nullptr); DeleteObject(clip); CHECK(GetPixel(s.dc, 2, 32) == RGB(255, 0, 0) && GetPixel(s.dc, 7, 32) == RGB(255, 255, 255) && GetPixel(s.dc, 2, 27) == RGB(255, 255, 255));
        HDC again = nullptr; OK(GdipGetDC(g, &again)); CHECK(again); IS(GdipFillRectangle(g, red, 0, 0, 1, 1), ObjectBusy); IS(GdipSetPageScale(g, 2), ObjectBusy); SetPixel(again, 50, 5, RGB(0, 255, 0)); OK(GdipReleaseDC(g, again)); CHECK(GetPixel(s.dc, 50, 5) == RGB(0, 255, 0)); GdipDeleteBrush(red); GdipDeleteBrush(half); GdipDeleteGraphics(g);
    }
    // The DC's origin moves a Graphics made of it.
    Section s(30, 30, 32); SetViewportOrgEx(s.dc, 5, 6, nullptr); GpGraphics *g = nullptr; OK(GdipCreateFromHDC(s.dc, &g)); GpBrush *k = solid(0xFF000000); OK(GdipFillRectangle(g, k, 0, 0, 2, 2)); GdipDeleteGraphics(g); SetViewportOrgEx(s.dc, 0, 0, nullptr); CHECK(GetPixel(s.dc, 5, 6) == 0 && GetPixel(s.dc, 4, 6) == RGB(255, 255, 255)); GdipDeleteBrush(k); IS(GdipCreateFromHDC(nullptr, &g), OutOfMemory);
}
static void dc_of_a_bitmap() {
    static const PixelFormat kinds[] = { PixelFormat32bppARGB, PixelFormat32bppRGB, PixelFormat24bppRGB };
    for (auto f : kinds) { Canvas c(40, 30, 0xFF336699, f); HDC dc = nullptr; OK(GdipGetDC(c.g, &dc)); CHECK(dc && GetPixel(dc, 5, 5) == RGB(0x33, 0x66, 0x99)); RECT r = { 10, 10, 20, 20 }; HBRUSH b = CreateSolidBrush(RGB(1, 2, 3)); FillRect(dc, &r, b); DeleteObject(b); OK(GdipReleaseDC(c.g, dc)); LIKE(c.at(15, 15) | 0xFF000000, 0xFF010203, 0); SAME(c.at(5, 5), 0xFF336699); IS(GdipReleaseDC(c.g, dc), InvalidParameter); }
}
static void bitmaps() {
    Canvas c(20, 10, 0x80FF0000); HBITMAP h = nullptr; OK(GdipCreateHBITMAPFromBitmap(c.b, &h, 0xFFFFFFFF)); BITMAP i = {}; CHECK(GetObjectW(h, sizeof i, &i) == sizeof i && i.bmWidth == 20 && i.bmHeight == 10 && i.bmBitsPixel == 32); HDC dc = CreateCompatibleDC(nullptr); HGDIOBJ old = SelectObject(dc, h); COLORREF p = GetPixel(dc, 3, 3); CHECK(GetRValue(p) == 255 && abs(GetGValue(p) - 127) < 3); SelectObject(dc, old); GpBitmap *b = nullptr; OK(GdipCreateBitmapFromHBITMAP(h, nullptr, &b)); ARGB a; OK(GdipBitmapGetPixel(b, 3, 3, &a)); LIKE(a, 0xFFFF7F7F, 1); GdipDisposeImage(b); DeleteObject(h);
    HICON icon = nullptr; Canvas k(16, 16, 0); GpBrush *g = solid(0xFF00FF00); GdipFillRectangle(k.g, g, 4, 4, 8, 8); OK(GdipCreateHICONFromBitmap(k.b, &icon)); CHECK(icon); OK(GdipCreateBitmapFromHICON(icon, &b)); UINT w = 0; GdipGetImageWidth(b, &w); CHECK(w == 16); GdipBitmapGetPixel(b, 8, 8, &a); SAME(a, 0xFF00FF00); GdipBitmapGetPixel(b, 1, 1, &a); SAME(a >> 24, 0); GdipDisposeImage(b); DestroyIcon(icon); GdipDeleteBrush(g); DeleteDC(dc);
    struct { BITMAPINFOHEADER h; RGBQUAD c[2]; } info = {}; info.h.biSize = sizeof info.h; info.h.biWidth = 8; info.h.biHeight = 2; info.h.biPlanes = 1; info.h.biBitCount = 1; info.c[1].rgbRed = 200; BYTE bits[8] = { 0x01, 0, 0, 0, 0x80, 0, 0, 0 }; OK(GdipCreateBitmapFromGdiDib((BITMAPINFO *)&info, bits, &b)); GdipBitmapGetPixel(b, 0, 0, &a); SAME(a, 0xFFC80000); GdipBitmapGetPixel(b, 7, 1, &a); SAME(a, 0xFFC80000); GdipBitmapGetPixel(b, 7, 0, &a); SAME(a, 0xFF000000); GdipDisposeImage(b);
    int st = GdipCreateBitmapFromResource(GetModuleHandleW(nullptr), L"PICTURE", &b); OK(st); if (!st) { GdipBitmapGetPixel(b, 0, 0, &a); SAME(a, 0xFFFF0000); GdipDisposeImage(b); }
    HPALETTE pal = nullptr; pal = GdipCreateHalftonePalette(); CHECK(pal); if (pal) DeleteObject(pal);
}
int main() {
    { Started s; on_a_dc(); dc_of_a_bitmap(); bitmaps(); }
    return done("gdi");
}
