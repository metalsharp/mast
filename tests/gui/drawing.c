// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// drawing.c: what tests/gui/run.sh checks of GDI by its pixels: paths, transforms, pens, masks, fonts that a program brings
// along (tests/gui/font.py), justified and mirrored text, regions, and windows with a region. The fonts lie beside the program.
// With an argument it only shows a window with a shape, for a picture of the screen.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include <stddef.h>

static int failures, checks;
static void check(int good, const char *what) { checks++; if (!good) { failures++; printf("FAIL: %s (error %lu)\n", what, GetLastError()); } }
static void same(long long is, long long want, const char *what) { checks++; if (is != want) { failures++; printf("FAIL: %s: %lld (0x%llx) for %lld (0x%llx)\n", what, is, is, want, want); } }

enum { W = 200, H = 200 };
static HDC dc;
static DWORD *bits;
static const DWORD WHITE = 0xFFFFFF, BLACK = 0;
static void clear(void) { GdiFlush(); for (int i = 0; i < W * H; i++) bits[i] = WHITE; }
static DWORD at(int x, int y) { GdiFlush(); return bits[W * y + x] & 0xFFFFFF; }
static int count(DWORD c) { int n = 0; GdiFlush(); for (int i = 0; i < W * H; i++) n += (bits[i] & 0xFFFFFF) == c; return n; }
static RECT box_of_ink(void) {
    RECT r = { W, H, 0, 0 };
    GdiFlush();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if ((bits[W * y + x] & 0xFFFFFF) != WHITE) {
        if (x < r.left) r.left = x;
        if (x >= r.right) r.right = x + 1;
        if (y < r.top) r.top = y;
        if (y >= r.bottom) r.bottom = y + 1;
    }
    return r;
}
static void is_box(int l, int t, int r, int b, int slack, const char *what) {
    RECT x = box_of_ink();
    checks++;
    if (abs(x.left - l) > slack || abs(x.top - t) > slack || abs(x.right - r) > slack || abs(x.bottom - b) > slack) {
        failures++;
        printf("FAIL: %s: %ld,%ld-%ld,%ld for %d,%d-%d,%d\n", what, x.left, x.top, x.right, x.bottom, l, t, r, b);
    }
}
#define RED RGB(255, 0, 0)
#define BLUE RGB(0, 0, 255)
#define GREEN RGB(0, 255, 0)
enum { red = 0xFF0000, blue = 0x0000FF, green = 0x00FF00 };

static void paths(void) {
    HBRUSH b = CreateSolidBrush(RED);
    HPEN pen = CreatePen(PS_SOLID, 1, BLUE);
    SaveDC(dc);
    SelectObject(dc, b);
    SelectObject(dc, pen);
    clear();
    SetLastError(0);
    check(!StrokePath(dc) && GetLastError() == ERROR_CAN_NOT_COMPLETE, "StrokePath without a path");
    check(!FillPath(dc) && !StrokeAndFillPath(dc) && !SelectClipPath(dc, RGN_COPY) && !PathToRegion(dc), "the others without a path");
    check(!EndPath(dc) && !CloseFigure(dc) && !FlattenPath(dc) && !WidenPath(dc), "EndPath without BeginPath");
    same(GetPath(dc, 0, 0, 0), -1, "GetPath without a path");
    check(BeginPath(dc), "BeginPath");
    check(!FillPath(dc) && GetLastError() == ERROR_CAN_NOT_COMPLETE, "FillPath of an open path");
    MoveToEx(dc, 20, 20, 0); LineTo(dc, 80, 20); LineTo(dc, 80, 60); LineTo(dc, 20, 60);
    CloseFigure(dc);
    same(count(WHITE), W * H, "nothing is drawn while a path is open");
    check(EndPath(dc), "EndPath");
    same(GetPath(dc, 0, 0, 0), 4, "GetPath's count");
    POINT p[64]; BYTE k[64];
    same(GetPath(dc, p, k, 2), -1, "GetPath without room");
    same(GetPath(dc, p, k, 64), 4, "GetPath");
    check(p[0].x == 20 && p[0].y == 20 && p[2].x == 80 && p[2].y == 60, "GetPath's points");
    check(k[0] == PT_MOVETO && k[1] == PT_LINETO && k[3] == (PT_LINETO | PT_CLOSEFIGURE), "GetPath's kinds");
    check(FillPath(dc), "FillPath");
    same(count(red), 60 * 40, "FillPath's pixels");
    check(at(20, 20) == red && at(79, 59) == red && at(80, 60) == WHITE, "FillPath's edges");
    check(!FillPath(dc), "the path is gone after it");
    clear();
    BeginPath(dc); Rectangle(dc, 10, 10, 50, 50); Rectangle(dc, 20, 20, 40, 40); EndPath(dc);
    SetPolyFillMode(dc, ALTERNATE);
    check(StrokeAndFillPath(dc), "StrokeAndFillPath");
    check(at(10, 10) == blue && at(15, 15) == red && at(30, 30) == WHITE && at(20, 30) == blue && at(49, 30) == blue && at(50, 30) == WHITE, "a hole in a path, and the lines around");
    clear();
    BeginPath(dc); MoveToEx(dc, 10, 100, 0); LineTo(dc, 60, 100); EndPath(dc);
    check(StrokePath(dc), "StrokePath");
    check(at(10, 100) == blue && at(59, 100) == blue && at(60, 100) == WHITE && count(blue) == 50, "StrokePath's pixels");
    // Clips.
    clear();
    BeginPath(dc); Ellipse(dc, 50, 50, 150, 150); EndPath(dc);
    check(SelectClipPath(dc, RGN_COPY), "SelectClipPath");
    PatBlt(dc, 0, 0, W, H, PATCOPY);
    check(at(100, 100) == red && at(52, 52) == WHITE && at(100, 52) == red && at(20, 100) == WHITE, "a round clip");
    BeginPath(dc); Rectangle(dc, 100, 0, 200, 200); EndPath(dc);
    check(SelectClipPath(dc, RGN_DIFF), "SelectClipPath with RGN_DIFF");
    SelectObject(dc, GetStockObject(BLACK_BRUSH));
    PatBlt(dc, 0, 0, W, H, PATCOPY);
    check(at(80, 100) == BLACK && at(120, 100) == red, "the clip less a path");
    SelectClipRgn(dc, 0);
    BeginPath(dc); Rectangle(dc, 5, 6, 26, 37); EndPath(dc);
    HRGN rgn = PathToRegion(dc);
    RECT r;
    check(rgn && GetRgnBox(rgn, &r) == SIMPLEREGION && r.left == 5 && r.top == 6 && r.right == 25 && r.bottom == 36, "PathToRegion");
    DeleteObject(rgn);
    // Curves and their lines.
    BeginPath(dc); Ellipse(dc, 0, 0, 101, 101); EndPath(dc);
    same(GetPath(dc, p, k, 64), 13, "an ellipse is four curves");
    check(k[1] == PT_BEZIERTO, "an ellipse's kinds");
    check(FlattenPath(dc), "FlattenPath");
    int n = GetPath(dc, 0, 0, 0);
    POINT *q = malloc(n * sizeof *q); BYTE *kk = malloc(n);
    GetPath(dc, q, kk, n);
    int lines = 1; for (int i = 1; i < n; i++) lines &= (kk[i] & ~1) == PT_LINETO;
    check(n > 13 && lines, "FlattenPath's lines");
    free(q); free(kk);
    SetLastError(0);
    check(!WidenPath(dc), "WidenPath with a thin pen");
    AbortPath(dc);
    check(GetPath(dc, 0, 0, 0) == -1, "AbortPath");
    HPEN wide = CreatePen(PS_SOLID, 10, 0);
    HGDIOBJ old = SelectObject(dc, wide);
    SelectObject(dc, b);
    clear();
    BeginPath(dc); MoveToEx(dc, 50, 50, 0); LineTo(dc, 100, 50); EndPath(dc);
    check(WidenPath(dc) && FillPath(dc), "WidenPath");
    is_box(45, 45, 105, 55, 1, "WidenPath's outline");
    SelectObject(dc, old);
    DeleteObject(wide);
    // Text in a path, and the state's copy.
    clear();
    HFONT f = CreateFontW(-60, 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, 0, 0, L"Arial");
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    BeginPath(dc); TextOutW(dc, 20, 20, L"H", 1); EndPath(dc);
    SaveDC(dc);
    check(FillPath(dc), "a path of text");
    n = count(red);
    check(n > 600 && n < 2500, "the glyph's pixels");
    RECT ink = box_of_ink();
    RestoreDC(dc, -1);
    clear();
    check(FillPath(dc) && count(red) == n, "RestoreDC brings the path back");
    clear();
    SetTextColor(dc, 0);
    TextOutW(dc, 20, 20, L"H", 1);
    is_box(ink.left, ink.top, ink.right, ink.bottom, 1, "the glyph's path is where its text is");
    SelectObject(dc, of);
    DeleteObject(f);
    // PolyDraw, ArcTo and AngleArc go into it too.
    POINT pd[5] = { { 10, 10 }, { 40, 10 }, { 40, 40 }, { 10, 40 } };
    BYTE kd[5] = { PT_MOVETO, PT_LINETO, PT_LINETO, PT_LINETO | PT_CLOSEFIGURE };
    clear();
    BeginPath(dc); check(PolyDraw(dc, pd, kd, 4), "PolyDraw"); EndPath(dc); FillPath(dc);
    same(count(red), 900, "PolyDraw's figure");
    kd[1] = PT_BEZIERTO; kd[2] = PT_LINETO;
    check(!PolyDraw(dc, pd, kd, 4), "PolyDraw with half a curve");
    clear();
    BeginPath(dc); MoveToEx(dc, 100, 100, 0); AngleArc(dc, 100, 100, 50, 0, 90); CloseFigure(dc); EndPath(dc); FillPath(dc);
    check(at(110, 90) == red && at(90, 90) == WHITE && at(110, 110) == WHITE && at(148, 52) == WHITE, "AngleArc's quarter");
    RestoreDC(dc, -1);
    DeleteObject(b); DeleteObject(pen);
}

static void transforms(void) {
    XFORM x = { 0 }, y;
    HBRUSH b = CreateSolidBrush(RED);
    SaveDC(dc);
    SelectObject(dc, b);
    SelectObject(dc, GetStockObject(NULL_PEN));
    x.eM11 = 2; x.eM22 = 2; x.eDx = 10; x.eDy = 20;
    check(!SetWorldTransform(dc, &x), "SetWorldTransform in the compatible mode");
    SetGraphicsMode(dc, GM_ADVANCED);
    check(SetWorldTransform(dc, &x), "SetWorldTransform");
    check(!SetGraphicsMode(dc, GM_COMPATIBLE), "no way back with a transform");
    check(GetWorldTransform(dc, &y) && !memcmp(&x, &y, sizeof x), "GetWorldTransform");
    POINT p = { 5, 6 };
    LPtoDP(dc, &p, 1);
    check(p.x == 20 && p.y == 32, "LPtoDP");
    DPtoLP(dc, &p, 1);
    check(p.x == 5 && p.y == 6, "DPtoLP");
    XFORM m = { 1, 0, 0, 1, 3, 4 };
    check(ModifyWorldTransform(dc, &m, MWT_LEFTMULTIPLY) && GetWorldTransform(dc, &y) && y.eDx == 16 && y.eDy == 28, "MWT_LEFTMULTIPLY");
    SetWorldTransform(dc, &x);
    check(ModifyWorldTransform(dc, &m, MWT_RIGHTMULTIPLY) && GetWorldTransform(dc, &y) && y.eDx == 13 && y.eDy == 24, "MWT_RIGHTMULTIPLY");
    XFORM flat = { 0 };
    check(!SetWorldTransform(dc, &flat), "a transform that makes everything flat");
    SetWorldTransform(dc, &x);
    clear();
    PatBlt(dc, 0, 0, 10, 5, PATCOPY);
    is_box(10, 20, 30, 30, 0, "PatBlt enlarged");
    check(ModifyWorldTransform(dc, 0, MWT_IDENTITY) && GetWorldTransform(dc, &y) && y.eM11 == 1 && y.eDx == 0, "MWT_IDENTITY");
    // A quarter turn clockwise as seen around (100, 100).
    XFORM quarter = { 0, 1, -1, 0, 200, 0 };
    SetWorldTransform(dc, &quarter);
    clear();
    PatBlt(dc, 10, 20, 50, 10, PATCOPY);
    is_box(170, 10, 180, 60, 1, "PatBlt turned");
    clear();
    RECT r = { 10, 20, 60, 30 };
    FillRect(dc, &r, b);
    is_box(170, 10, 180, 60, 1, "FillRect turned");
    clear();
    Rectangle(dc, 10, 20, 60, 30);
    is_box(170, 10, 180, 60, 1, "Rectangle turned");
    clear();
    HPEN pen = CreatePen(PS_SOLID, 1, BLUE);
    HGDIOBJ old = SelectObject(dc, pen);
    MoveToEx(dc, 10, 50, 0); LineTo(dc, 90, 50);
    is_box(150, 10, 151, 90, 1, "LineTo turned");
    SelectObject(dc, old);
    DeleteObject(pen);
    // An eighth: a square stands on its corner.
    float c = (float)sqrt(0.5);
    XFORM eighth = { c, c, -c, c, 100, 20 };
    SetWorldTransform(dc, &eighth);
    clear();
    PatBlt(dc, 0, 0, 100, 100, PATCOPY);
    is_box(29, 20, 171, 162, 2, "a square on its corner");
    check(at(100, 90) == red && at(40, 40) == WHITE && abs(count(red) - 10000) < 150, "its pixels");
    // A clip rectangle turns along.
    clear();
    IntersectClipRect(dc, 0, 0, 50, 50);
    PatBlt(dc, 0, 0, 100, 100, PATCOPY);
    check(abs(count(red) - 2500) < 80, "a turned clip rectangle");
    check(RectVisible(dc, &(RECT){ 10, 10, 20, 20 }) && !RectVisible(dc, &(RECT){ 60, 60, 70, 70 }), "RectVisible turned");
    SelectClipRgn(dc, 0);
    // Pictures.
    HDC from = CreateCompatibleDC(dc);
    HBITMAP bm = CreateCompatibleBitmap(dc, 20, 20);
    HGDIOBJ ob = SelectObject(from, bm);
    RECT half = { 0, 0, 10, 20 }, other = { 10, 0, 20, 20 };
    FillRect(from, &half, b);
    HBRUSH bb = CreateSolidBrush(BLUE);
    FillRect(from, &other, bb);
    SetWorldTransform(dc, &quarter);
    clear();
    check(BitBlt(dc, 50, 50, 20, 20, from, 0, 0, SRCCOPY), "BitBlt turned");
    is_box(130, 50, 150, 70, 0, "the picture turned");
    check(at(140, 55) == red && at(140, 65) == blue && count(red) == 200 && count(blue) == 200, "its halves are above each other");
    // Text.
    SetTextColor(dc, 0);
    SetBkMode(dc, TRANSPARENT);
    HFONT f = CreateFontW(-20, 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, 0, 0, L"Arial");
    SelectObject(dc, f);
    clear();
    TextOutW(dc, 50, 50, L"HHHHHH", 6);
    r = box_of_ink();
    check(r.bottom - r.top > 60 && r.right - r.left < 25 && r.top >= 50 && r.right <= 150, "text turned");
    SIZE sz, big;
    GetTextExtentPoint32W(dc, L"HHHHHH", 6, &sz);
    XFORM twice = { 2, 0, 0, 2, 0, 0 };
    SetWorldTransform(dc, &twice);
    GetTextExtentPoint32W(dc, L"HHHHHH", 6, &big);
    check(abs(big.cx - sz.cx) <= 3 && abs(big.cy - sz.cy) <= 1, "a text's size stays the same in logical units");
    clear();
    TextOutW(dc, 10, 10, L"HHH", 3);
    r = box_of_ink();
    check(r.left >= 20 && r.left <= 26 && abs(r.right - r.left - sz.cx) <= 6 && r.bottom - r.top >= 26, "text enlarged");
    // A metafile whose records turn.
    SetWorldTransform(dc, &(XFORM){ 1, 0, 0, 1, 0, 0 });
    SetGraphicsMode(dc, GM_COMPATIBLE);
    struct { DWORD type, size, v[25]; } head = { 1, 108 };
    DWORD emf[256], n = 0;
    memset(emf, 0, sizeof emf);
    emf[0] = 1; emf[1] = 108; emf[4] = emf[5] = 199; emf[8] = emf[9] = 20000; emf[10] = 0x464D4520; emf[11] = 0x10000; ((WORD *)emf)[28] = 2;
    emf[18] = emf[19] = 200; emf[20] = emf[21] = 200; emf[25] = emf[26] = 200000;
    n = 27;
    emf[n] = 39; emf[n + 1] = 24; emf[n + 2] = 1; emf[n + 4] = RED; n += 6;
    emf[n] = 37; emf[n + 1] = 12; emf[n + 2] = 1; n += 3;
    emf[n] = 37; emf[n + 1] = 12; emf[n + 2] = 0x80000008; n += 3;
    emf[n] = 35; emf[n + 1] = 32; memcpy(emf + n + 2, &quarter, 24); n += 8;
    emf[n] = 59; emf[n + 1] = 8; n += 2;
    emf[n] = 43; emf[n + 1] = 24; emf[n + 2] = 10; emf[n + 3] = 20; emf[n + 4] = 60; emf[n + 5] = 30; n += 6;
    emf[n] = 60; emf[n + 1] = 8; n += 2;
    emf[n] = 62; emf[n + 1] = 24; n += 6;
    emf[n] = 14; emf[n + 1] = 20; emf[n + 3] = 16; emf[n + 4] = 20; n += 5;
    emf[12] = 4 * n; emf[13] = 9;
    (void)head;
    HENHMETAFILE mf = SetEnhMetaFileBits(4 * n, (BYTE *)emf);
    check(mf != 0, "SetEnhMetaFileBits");
    clear();
    check(PlayEnhMetaFile(dc, mf, &(RECT){ 0, 0, 200, 200 }), "PlayEnhMetaFile");
    is_box(170, 10, 180, 60, 1, "a metafile that turns, with a path");
    clear();
    PlayEnhMetaFile(dc, mf, &(RECT){ 0, 0, 100, 100 });
    is_box(85, 5, 90, 30, 1, "the same at half the size");
    DeleteEnhMetaFile(mf);
    SelectObject(from, ob); DeleteDC(from); DeleteObject(bm); DeleteObject(bb);
    RestoreDC(dc, -1);
    DeleteObject(f); DeleteObject(b);
}

// The way that Unreal's games draw their splash screen: a picture without a width and a height.
static void states(void) {
    const COLORREF red = 0xFF0000, blue = 0x0000FF;
    HDC from = CreateCompatibleDC(dc);
    HBITMAP picture = CreateCompatibleBitmap(dc, 40, 30);
    HGDIOBJ old = SelectObject(from, picture);
    HBRUSH brush = CreateSolidBrush(RGB(255, 0, 0));
    FillRect(from, &(RECT){ 0, 0, 40, 30 }, brush);
    SetPixel(from, 39, 29, RGB(0, 0, 255));
    SelectObject(from, old);
    clear();
    check(DrawStateW(dc, 0, 0, (LPARAM)picture, 0, 10, 20, 0, 0, DST_BITMAP | DSS_NORMAL), "DrawState of a picture without a size");
    check(at(10, 20) == red && at(49, 49) == blue && at(50, 49) == WHITE && at(9, 20) == WHITE && count(red) == 1199, "all of the picture");
    clear();
    check(DrawStateW(dc, 0, 0, (LPARAM)picture, 0, 0, 0, 10, 0, DST_BITMAP) && count(red) == 300, "DrawState with a width alone");
    check(!DrawStateW(dc, 0, 0, 0x1234, 0, 0, 0, 0, 0, DST_BITMAP), "DrawState of no picture");
    DeleteObject(picture); DeleteObject(brush); DeleteDC(from);
    // A picture's file, 2 x 2 in 24 bits, from the bottom: red and blue, then white and red.
    static const BYTE file[] = { 'B', 'M', 70, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0, 0, 0, 0, 0, 16, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 0, 0, 0, 0, 255, 255, 255, 0, 0, 255, 0, 0 };
    wchar_t path[MAX_PATH]; DWORD n; DIBSECTION d; BITMAP m;
    GetTempPathW(MAX_PATH, path); wcscat(path, L"states.bmp");
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    WriteFile(f, file, sizeof file, &n, 0); CloseHandle(f);
    HANDLE section = LoadImageW(0, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    check(GetObjectW(section, sizeof d, &d) == sizeof d && d.dsBm.bmBits && d.dsBm.bmBitsPixel == 24 && d.dsBmih.biHeight == 2, "LR_CREATEDIBSECTION's bitmap");
    check(d.dsBm.bmBits && !memcmp(d.dsBm.bmBits, file + 54, 16), "its pixels");
    HANDLE copy = CopyImage(section, IMAGE_BITMAP, 4, 4, LR_CREATEDIBSECTION);
    check(GetObjectW(copy, sizeof d, &d) == sizeof d && d.dsBm.bmBits && d.dsBm.bmWidth == 4 && d.dsBm.bmBitsPixel == 24, "CopyImage's with LR_CREATEDIBSECTION");
    HANDLE plain = LoadImageW(0, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
    check(GetObjectW(plain, sizeof m, &m) == sizeof m && !m.bmBits && m.bmBitsPixel == 32, "a bitmap without it");
    DeleteObject(section); DeleteObject(copy); DeleteObject(plain); DeleteFileW(path);
}

static void pens(void) {
    LOGBRUSH lb = { BS_SOLID, BLUE, 0 };
    SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    struct { DWORD style; int l, t, r, b; const char *what; } ends[] = {
        { PS_ENDCAP_FLAT, 50, 45, 100, 55, "flat ends" }, { PS_ENDCAP_SQUARE, 45, 45, 105, 55, "square ends" }, { PS_ENDCAP_ROUND, 45, 45, 105, 55, "round ends" },
    };
    for (int i = 0; i < 3; i++) {
        HPEN p = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | ends[i].style, 10, &lb, 0, 0);
        check(p != 0, "ExtCreatePen");
        HGDIOBJ old = SelectObject(dc, p);
        clear();
        MoveToEx(dc, 50, 50, 0); LineTo(dc, 100, 50);
        is_box(ends[i].l, ends[i].t, ends[i].r, ends[i].b, 1, ends[i].what);
        if (i) check((at(46, 46) == blue) == (i == 1), "the corner of the end");
        SelectObject(dc, old);
        DeleteObject(p);
    }
    POINT corner[3] = { { 40, 150 }, { 100, 150 }, { 100, 90 } };
    DWORD joins[3] = { PS_JOIN_MITER, PS_JOIN_BEVEL, PS_JOIN_ROUND };
    int filled[3];
    for (int i = 0; i < 3; i++) {
        HPEN p = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT | joins[i], 20, &lb, 0, 0);
        HGDIOBJ old = SelectObject(dc, p);
        clear();
        Polyline(dc, corner, 3);
        filled[i] = count(blue);
        check((at(108, 158) == blue) == (i == 0), "the join's corner");
        SelectObject(dc, old);
        DeleteObject(p);
    }
    check(filled[0] > filled[2] && filled[2] > filled[1], "a miter is more than a round join, and that more than a bevel");
    // A miter limit of 1 cuts it.
    HPEN p = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT | PS_JOIN_MITER, 20, &lb, 0, 0);
    HGDIOBJ old = SelectObject(dc, p);
    FLOAT before = 0;
    check(SetMiterLimit(dc, 1, &before) && before == 10, "SetMiterLimit");
    clear(); Polyline(dc, corner, 3);
    check(at(108, 158) != blue, "the limit cuts the corner");
    SetMiterLimit(dc, 10, 0);
    EXTLOGPEN lp;
    check(GetObjectW(p, sizeof lp, &lp) >= (int)sizeof lp - 4 && lp.elpWidth == 20 && lp.elpColor == BLUE && lp.elpPenStyle == (PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT | PS_JOIN_MITER), "GetObject of the pen");
    same(GetObjectType(p), OBJ_EXTPEN, "its type");
    SelectObject(dc, old); DeleteObject(p);
    // Dashes of the program's own.
    DWORD dashes[2] = { 20, 10 };
    p = ExtCreatePen(PS_GEOMETRIC | PS_USERSTYLE | PS_ENDCAP_FLAT, 6, &lb, 2, dashes);
    old = SelectObject(dc, p);
    clear();
    MoveToEx(dc, 10, 50, 0); LineTo(dc, 130, 50);
    check(at(15, 50) == blue && at(35, 50) == WHITE && at(45, 50) == blue && at(65, 50) == WHITE, "PS_USERSTYLE");
    BYTE room[128]; EXTLOGPEN *e = (EXTLOGPEN *)room;
    same(GetObjectW(p, sizeof room, room), offsetof(EXTLOGPEN, elpStyleEntry) + 8, "the size of a pen with dashes");
    check(e->elpNumEntries == 2 && e->elpStyleEntry[0] == 20 && e->elpStyleEntry[1] == 10, "its dashes");
    SelectObject(dc, old); DeleteObject(p);
    p = ExtCreatePen(PS_COSMETIC | PS_ALTERNATE, 1, &lb, 0, 0);
    check(p != 0, "PS_ALTERNATE");
    old = SelectObject(dc, p);
    clear();
    MoveToEx(dc, 10, 50, 0); LineTo(dc, 110, 50);
    same(count(blue), 50, "every other pixel");
    SelectObject(dc, old); DeleteObject(p);
    check(!ExtCreatePen(PS_COSMETIC, 5, &lb, 0, 0), "no wide cosmetic pen");
    // A pattern.
    WORD rows[8] = { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 };
    HBITMAP bm = CreateBitmap(8, 8, 1, 1, rows);
    LOGBRUSH pattern = { BS_PATTERN, 0, (ULONG_PTR)bm }, hatched = { BS_HATCHED, RED, HS_HORIZONTAL };
    p = ExtCreatePen(PS_GEOMETRIC | PS_ENDCAP_FLAT, 20, &pattern, 0, 0);
    SetTextColor(dc, BLUE);
    old = SelectObject(dc, p);
    clear();
    MoveToEx(dc, 20, 50, 0); LineTo(dc, 120, 50);
    check(abs(count(blue) - 1000) < 60, "a pen of a pattern");
    SelectObject(dc, old); DeleteObject(p); DeleteObject(bm);
    p = ExtCreatePen(PS_GEOMETRIC | PS_ENDCAP_FLAT, 16, &hatched, 0, 0);
    old = SelectObject(dc, p);
    clear();
    MoveToEx(dc, 20, 50, 0); LineTo(dc, 120, 50);
    same(count(red), 200, "a hatched pen");
    SelectObject(dc, old); DeleteObject(p);
    // PS_INSIDEFRAME stays in the box.
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    p = CreatePen(PS_INSIDEFRAME, 10, BLUE);
    old = SelectObject(dc, p);
    clear();
    Rectangle(dc, 50, 50, 150, 150);
    is_box(50, 50, 150, 150, 1, "PS_INSIDEFRAME");
    SelectObject(dc, old); DeleteObject(p);
    p = CreatePen(PS_SOLID, 10, BLUE);
    old = SelectObject(dc, p);
    clear();
    Rectangle(dc, 50, 50, 150, 150);
    is_box(45, 45, 154, 154, 1, "a wide frame");
    SelectObject(dc, old); DeleteObject(p);
    p = CreatePen(PS_DASH, 1, BLUE);
    old = SelectObject(dc, p);
    clear();
    MoveToEx(dc, 0, 5, 0); LineTo(dc, 48, 5);
    check(at(0, 5) == blue && at(17, 5) == blue && at(18, 5) == WHITE && at(23, 5) == WHITE && at(24, 5) == blue, "PS_DASH");
    SelectObject(dc, old); DeleteObject(p);
    RestoreDC(dc, -1);
}

static void masks(void) {
    HDC from = CreateCompatibleDC(dc);
    HBITMAP bm = CreateCompatibleBitmap(dc, 40, 40);
    HGDIOBJ ob = SelectObject(from, bm);
    HBRUSH b = CreateSolidBrush(RED), g = CreateSolidBrush(GREEN);
    FillRect(from, &(RECT){ 0, 0, 40, 40 }, b);
    // The left half of the mask is 1.
    BYTE rows[40 * 6];
    for (int y = 0; y < 40; y++) { BYTE *r = rows + 6 * y; r[0] = r[1] = 0xFF; r[2] = 0xF0; r[3] = r[4] = r[5] = 0; }
    HBITMAP mask = CreateBitmap(40, 40, 1, 1, rows);
    clear();
    SaveDC(dc);
    SelectObject(dc, g);
    check(MaskBlt(dc, 10, 10, 40, 40, from, 0, 0, mask, 0, 0, MAKEROP4(SRCCOPY, PATCOPY)), "MaskBlt");
    check(count(red) == 800 && count(green) == 800 && at(10, 10) == red && at(30, 10) == green, "MaskBlt's halves");
    clear();
    MaskBlt(dc, 10, 10, 40, 40, from, 0, 0, mask, 0, 0, MAKEROP4(SRCCOPY, 0xAA0029));
    check(count(red) == 800 && count(WHITE) == W * H - 800, "MaskBlt that leaves the rest");
    clear();
    check(MaskBlt(dc, 10, 10, 40, 40, from, 0, 0, 0, 0, 0, SRCCOPY) && count(red) == 1600, "MaskBlt without a mask");
    check(!MaskBlt(dc, 10, 10, 50, 50, from, 0, 0, mask, 0, 0, MAKEROP4(SRCCOPY, PATCOPY)), "a mask that is too small");
    clear();
    POINT p[3] = { { 100, 10 }, { 140, 50 }, { 60, 50 } };
    check(PlgBlt(dc, p, from, 0, 0, 40, 40, 0, 0, 0), "PlgBlt");
    check(abs(count(red) - 3200) < 120 && at(100, 50) == red && at(65, 15) == WHITE, "PlgBlt's diamond");
    clear();
    POINT up[3] = { { 10, 10 }, { 90, 10 }, { 10, 90 } };
    check(PlgBlt(dc, up, from, 0, 0, 40, 40, mask, 0, 0), "PlgBlt with a mask");
    check(count(red) == 3200 && at(49, 50) == red && at(50, 50) == WHITE, "PlgBlt's half");
    // From right to left.
    FillRect(from, &(RECT){ 0, 0, 10, 40 }, g);
    clear();
    StretchBlt(dc, 10, 10, 40, 40, from, 39, 0, -40, 40, SRCCOPY);
    check(at(10, 20) == red && at(49, 20) == green && at(40, 20) == green && at(39, 20) == red, "a mirrored StretchBlt");
    RestoreDC(dc, -1);
    SelectObject(from, ob); DeleteDC(from); DeleteObject(bm); DeleteObject(mask); DeleteObject(b); DeleteObject(g);
}

static WCHAR folder[MAX_PATH];
static const WCHAR *beside(const WCHAR *name) { static WCHAR p[4][MAX_PATH]; static int i; WCHAR *q = p[i++ & 3]; lstrcpyW(q, folder); lstrcatW(q, name); return q; }
static int listed, listed_bold; static WCHAR last_style[LF_FACESIZE];
static int CALLBACK one_font(const LOGFONTW *lf, const TEXTMETRICW *tm, DWORD type, LPARAM l) {
    const ENUMLOGFONTEXW *e = (const void *)lf;
    if (!lstrcmpiW(lf->lfFaceName, (WCHAR *)l)) { listed++; listed_bold += lf->lfWeight >= 700; lstrcpynW(last_style, e->elfStyle, LF_FACESIZE); }
    return type == TRUETYPE_FONTTYPE && tm->tmHeight > 0;
}
static int CALLBACK one_font_a(const LOGFONTA *lf, const TEXTMETRICA *tm, DWORD type, LPARAM l) { (void)tm; (void)type; if (!lstrcmpiA(lf->lfFaceName, (char *)l)) listed++; return 1; }
static int list(const WCHAR *family, const WCHAR *find) {
    LOGFONTW lf = { 0 };
    lf.lfCharSet = DEFAULT_CHARSET;
    if (family) lstrcpyW(lf.lfFaceName, family);
    listed = listed_bold = 0;
    EnumFontFamiliesExW(dc, &lf, one_font, (LPARAM)find, 0);
    return listed;
}
// How many pixels an A of 50 pixels has: 2500 in the test's font.
static int boxed(const WCHAR *family, int weight) {
    HFONT f = CreateFontW(-50, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, family);
    SaveDC(dc);
    SelectObject(dc, f);
    SetTextColor(dc, 0); SetBkMode(dc, TRANSPARENT);
    clear();
    TextOutW(dc, 20, 20, L"A", 1);
    RestoreDC(dc, -1);
    DeleteObject(f);
    return count(BLACK);
}
static void fonts(void) {
    int none = boxed(L"Mast Boxes", 400);
    check(none != 2500, "the font isn't there yet");
    same(list(0, L"Mast Boxes"), 0, "nor in the list");
    SetLastError(0);
    same(AddFontResourceExW(beside(L"broken.ttf"), FR_PRIVATE, 0), 0, "a broken font");
    same(AddFontResourceExW(beside(L"nothing.ttf"), FR_PRIVATE, 0), 0, "a font that isn't there");
    same(AddFontResourceExW(beside(L"boxes.ttf"), FR_PRIVATE, 0), 1, "AddFontResourceEx");
    same(boxed(L"Mast Boxes", 400), 2500, "text in the font");
    same(boxed(L"mast boxes", 400), 2500, "its name in small letters");
    same(list(0, L"Mast Boxes"), 1, "EnumFontFamiliesEx lists it");
    same(AddFontResourceW(beside(L"boxes-bold.ttf")), 1, "AddFontResource");
    same(boxed(L"Mast Boxes", 700), 1250, "its bold face");
    same(boxed(L"Mast Boxes", 400), 2500, "and still the regular one");
    same(list(0, L"Mast Boxes"), 1, "a family is listed once");
    same(list(L"Mast Boxes", L"Mast Boxes"), 2, "and has two faces");
    same(listed_bold, 1, "one of them bold");
    LOGFONTA la = { 0 }; la.lfCharSet = DEFAULT_CHARSET; lstrcpyA(la.lfFaceName, "Mast Boxes"); listed = 0;
    EnumFontFamiliesExA(dc, &la, one_font_a, (LPARAM)"Mast Boxes", 0);
    same(listed, 2, "EnumFontFamiliesExA");
    // OUTLINETEXTMETRIC.
    HFONT f = CreateFontW(-50, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Mast Boxes");
    HGDIOBJ old = SelectObject(dc, f);
    WCHAR face[64]; GetTextFaceW(dc, 64, face);
    check(!lstrcmpW(face, L"Mast Boxes"), "GetTextFace");
    BYTE room[2048]; OUTLINETEXTMETRICW *o = (void *)room; OUTLINETEXTMETRICA *a = (void *)room;
    UINT need = GetOutlineTextMetricsW(dc, 0, 0);
    check(need > sizeof *o && need < sizeof room, "the size of OUTLINETEXTMETRIC");
    same(GetOutlineTextMetricsW(dc, sizeof room, o), need, "GetOutlineTextMetrics");
    same(o->otmSize, need, "otmSize");
    check(!lstrcmpW((WCHAR *)(room + (size_t)o->otmpFamilyName), L"Mast Boxes"), "the family's name");
    check(!lstrcmpW((WCHAR *)(room + (size_t)o->otmpStyleName), L"Regular"), "the style's name");
    same(o->otmEMSquare, 1000, "the em"); same(o->otmAscent, 50, "the ascent"); same(o->otmDescent, -10, "the descent");
    same(o->otmsCapEmHeight, 50, "the capitals' height"); same(o->otmPanoseNumber.bFamilyType, 2, "PANOSE");
    same(o->otmfsSelection, 0x40, "fsSelection"); same(o->otmrcFontBox.right, 50, "the box's right"); same(o->otmsStrikeoutPosition, 13, "the strike-out's place");
    same(o->otmsUnderscorePosition, -5, "the underscore's place"); same(o->otmTextMetrics.tmHeight, 60, "its TEXTMETRIC");
    need = GetOutlineTextMetricsA(dc, sizeof room, a);
    check(need && !lstrcmpA((char *)room + (size_t)a->otmpFamilyName, "Mast Boxes") && a->otmEMSquare == 1000 && a->otmsUnderscorePosition == -5, "GetOutlineTextMetricsA");
    // Its tables, and a file of them that works as a font.
    BYTE head[54];
    check(GetFontData(dc, 0x64616568, 0, 0, 0) == 54 && GetFontData(dc, 0x64616568, 0, head, 54) == 54 && head[18] == 1000 / 256 && head[19] == 1000 % 256, "GetFontData of a table");
    check(GetFontData(dc, 0x20202020, 0, 0, 0) == GDI_ERROR, "GetFontData of a table that isn't there");
    DWORD whole = GetFontData(dc, 0, 0, 0, 0), one = 0;
    BYTE *file = malloc(whole);
    check(whole > 500 && whole < 2000 && GetFontData(dc, 0, 0, file, whole) == whole, "GetFontData of the file");
    HANDLE again = AddFontMemResourceEx(file, whole, 0, &one);
    check(again && one == 1 && RemoveFontMemResourceEx(again), "which is a font");
    free(file);
    SelectObject(dc, old); DeleteObject(f);
    check(!RemoveFontResourceExW(beside(L"boxes.ttf"), 0, 0), "RemoveFontResourceEx with other flags");
    check(RemoveFontResourceExW(beside(L"boxes.ttf"), FR_PRIVATE, 0), "RemoveFontResourceEx");
    check(RemoveFontResourceW(beside(L"boxes-bold.ttf")), "RemoveFontResource");
    check(!RemoveFontResourceW(beside(L"boxes-bold.ttf")), "but once");
    same(boxed(L"Mast Boxes", 400), none, "the substitute is back");
    same(list(0, L"Mast Boxes"), 0, "and the list without it");
    // A collection, not listed.
    same(AddFontResourceExW(beside(L"pair.ttc"), FR_PRIVATE | FR_NOT_ENUM, 0), 2, "a collection's two fonts");
    same(boxed(L"Mast Pair", 400), 2500, "text in the collection's font"); same(boxed(L"Mast Pair", 700), 1250, "and in its bold one");
    same(list(0, L"Mast Pair"), 0, "FR_NOT_ENUM");
    check(RemoveFontResourceExW(beside(L"pair.ttc"), FR_PRIVATE | FR_NOT_ENUM, 0), "the collection taken away");
    char narrow[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, beside(L"boxes.ttf"), -1, narrow, sizeof narrow, 0, 0);
    check(AddFontResourceExA(narrow, FR_PRIVATE, 0) == 1 && RemoveFontResourceExA(narrow, FR_PRIVATE, 0), "the A forms");
    // From memory.
    HANDLE h = CreateFileW(beside(L"boxes.ttf"), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    DWORD size = GetFileSize(h, 0), got, n = 0;
    BYTE *mem = malloc(size);
    ReadFile(h, mem, size, &got, 0); CloseHandle(h);
    HANDLE added = AddFontMemResourceEx(mem, size, 0, &n);
    check(added && n == 1, "AddFontMemResourceEx");
    memset(mem, 0, size);
    same(boxed(L"Mast Boxes", 400), 2500, "text in a font from memory");
    same(list(0, L"Mast Boxes"), 0, "which isn't listed");
    check(RemoveFontMemResourceEx(added) && !RemoveFontMemResourceEx(added), "RemoveFontMemResourceEx");
    n = 7;
    check(!AddFontMemResourceEx(mem, size, 0, &n) && n == 0, "AddFontMemResourceEx of nothing");
    free(mem);
    check(list(0, L"Arial") == 1 && list(L"Arial", L"Arial") >= 4, "Arial and its faces");
}

static void texts(void) {
    SaveDC(dc);
    HFONT f = CreateFontW(-20, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, L"Arial");
    SelectObject(dc, f);
    SetTextColor(dc, 0); SetBkMode(dc, TRANSPARENT);
    SIZE a, b;
    GetTextExtentPoint32W(dc, L"H H H", 5, &a);
    check(SetTextJustification(dc, 30, 2), "SetTextJustification");
    GetTextExtentPoint32W(dc, L"H H H", 5, &b);
    same(b.cx, a.cx + 30, "the width of justified text");
    clear(); TextOutW(dc, 10, 10, L"H H H", 5);
    RECT wide = box_of_ink();
    SetTextJustification(dc, 0, 0);
    clear(); TextOutW(dc, 10, 10, L"H H H", 5);
    RECT thin = box_of_ink();
    same(wide.right - thin.right, 30, "justified text");
    // The mirror.
    HBRUSH red_brush = CreateSolidBrush(RED);
    check(SetLayout(dc, LAYOUT_RTL) == 0 && GetLayout(dc) == LAYOUT_RTL, "SetLayout");
    clear();
    FillRect(dc, &(RECT){ 10, 20, 40, 30 }, red_brush);
    is_box(W - 40, 20, W - 10, 30, 0, "FillRect mirrored");
    clear();
    TextOutW(dc, 10, 10, L"H H H", 5);
    is_box(W - thin.right, thin.top, W - thin.left, thin.bottom, 2, "text begins on the right");
    POINT p = { 0, 5 };
    LPtoDP(dc, &p, 1);
    check(p.x == W - 1 && p.y == 5, "LPtoDP mirrored");
    HDC from = CreateCompatibleDC(dc);
    HBITMAP bm = CreateCompatibleBitmap(dc, 20, 20);
    HGDIOBJ ob = SelectObject(from, bm);
    SetLayout(from, 0);
    PatBlt(from, 0, 0, 20, 20, WHITENESS);
    FillRect(from, &(RECT){ 0, 0, 5, 20 }, red_brush);
    clear();
    BitBlt(dc, 10, 10, 20, 20, from, 0, 0, SRCCOPY);
    is_box(W - 15, 10, W - 10, 30, 0, "BitBlt mirrored");
    clear();
    BitBlt(dc, 10, 10, 20, 20, from, 0, 0, SRCCOPY | NOMIRRORBITMAP);
    is_box(W - 30, 10, W - 25, 30, 0, "NOMIRRORBITMAP");
    SelectObject(from, ob); DeleteDC(from); DeleteObject(bm);
    SetLayout(dc, 0);
    // Regions.
    HRGN rgn = CreateRectRgn(10, 10, 20, 20);
    DWORD n = GetRegionData(rgn, 0, 0);
    RGNDATA *d = malloc(n);
    GetRegionData(rgn, n, d);
    XFORM x = { 2, 0, 0, 3, 5, 1 };
    HRGN made = ExtCreateRegion(&x, n, d);
    RECT r;
    check(made && GetRgnBox(made, &r) == SIMPLEREGION && r.left == 25 && r.top == 31 && r.right == 45 && r.bottom == 61, "ExtCreateRegion with a transform");
    DeleteObject(made);
    float c = (float)sqrt(0.5);
    XFORM eighth = { c, c, -c, c, 0, 0 };
    made = ExtCreateRegion(&eighth, n, d);
    check(made && GetRgnBox(made, &r) == COMPLEXREGION && PtInRegion(made, 0, 21) && !PtInRegion(made, 6, 15), "and with a turn");
    DeleteObject(made);
    free(d);
    SelectClipRgn(dc, rgn);
    same(SetMetaRgn(dc), SIMPLEREGION, "SetMetaRgn");
    HRGN g = CreateRectRgn(0, 0, 0, 0);
    check(GetClipRgn(dc, g) == 0 && GetMetaRgn(dc, g) == 1 && EqualRgn(g, rgn), "GetMetaRgn");
    clear();
    FillRect(dc, &(RECT){ 0, 0, 100, 100 }, red_brush);
    same(count(red), 100, "the meta region clips");
    RestoreDC(dc, -1);
    clear();
    FillRect(dc, &(RECT){ 0, 0, 100, 100 }, red_brush);
    same(count(red), 10000, "RestoreDC takes it away");
    DeleteObject(g); DeleteObject(rgn); DeleteObject(red_brush); DeleteObject(f);
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) {
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC d = BeginPaint(w, &ps); RECT r; GetClientRect(w, &r);
        HBRUSH b = CreateSolidBrush((COLORREF)GetWindowLongPtrW(w, GWLP_USERDATA)); FillRect(d, &r, b); DeleteObject(b); EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_DESTROY && !GetParent(w)) PostQuitMessage(0);
    return DefWindowProcW(w, m, a, l);
}
static void pump(int ms) { DWORD end = GetTickCount() + ms; MSG m; do { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(5); } while (GetTickCount() < end); }
static HWND window(HWND parent, int x, int y, int w, int h, COLORREF c) {
    HWND n = CreateWindowExW(0, L"MastShape", L"Mast Shape", parent ? WS_CHILD : WS_POPUP, x, y, w, h, parent, 0, GetModuleHandleW(0), 0);
    SetWindowLongPtrW(n, GWLP_USERDATA, c);
    return n;
}
static void windows_(void) {
    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = proc; wc.lpszClassName = L"MastShape"; wc.hInstance = GetModuleHandleW(0); wc.hCursor = LoadCursor(0, IDC_ARROW);
    RegisterClassW(&wc);
    HWND top = window(0, 100, 100, 300, 300, RED), kid = window(top, 100, 100, 100, 100, BLUE);
    HRGN g = CreateRectRgn(0, 0, 0, 0);
    same(GetWindowRgn(top, g), ERROR, "GetWindowRgn of a window without one");
    RECT r;
    same(GetWindowRgnBox(top, &r), ERROR, "GetWindowRgnBox of one");
    check(SetWindowRgn(top, CreateEllipticRgn(0, 0, 300, 300), TRUE), "SetWindowRgn");
    same(GetWindowRgn(top, g), COMPLEXREGION, "GetWindowRgn");
    check(GetWindowRgnBox(top, &r) == COMPLEXREGION && r.left == 0 && r.right == 300 && r.bottom == 300, "GetWindowRgnBox");
    check(SetWindowRgn(kid, CreateRectRgn(0, 0, 50, 100), TRUE), "a child's region");
    ShowWindow(kid, SW_SHOW); ShowWindow(top, SW_SHOWNA); UpdateWindow(top); UpdateWindow(kid);
    pump(100);
    HDC d = GetDC(top);
    same(GetPixel(d, 50, 150), RED, "the window's pixel"); same(GetPixel(d, 120, 150), BLUE, "the child's part"); same(GetPixel(d, 170, 150), RED, "the parent shows beside it");
    same(GetPixel(d, 2, 2), CLR_INVALID, "no pixel outside of the region");
    HRGN sys = CreateRectRgn(0, 0, 0, 0);
    check(GetRandomRgn(d, sys, SYSRGN) == 1 && PtInRegion(sys, 250, 250) && !PtInRegion(sys, 102, 102), "GetRandomRgn with SYSRGN");
    ReleaseDC(top, d);
    check(WindowFromPoint((POINT){ 250, 130 }) == top, "WindowFromPoint inside");
    check(WindowFromPoint((POINT){ 102, 102 }) != top, "WindowFromPoint outside");
    check(WindowFromPoint((POINT){ 220, 250 }) == kid && WindowFromPoint((POINT){ 270, 250 }) == top, "WindowFromPoint by a child's region");
    // LockWindowUpdate.
    HWND other = window(0, 450, 100, 100, 100, GREEN);
    ShowWindow(other, SW_SHOWNA); UpdateWindow(other); pump(50);
    check(LockWindowUpdate(other) && !LockWindowUpdate(top), "LockWindowUpdate, one at a time");
    SetWindowLongPtrW(other, GWLP_USERDATA, BLUE);
    d = GetDC(other); HBRUSH b = CreateSolidBrush(RED); FillRect(d, &(RECT){ 0, 0, 100, 100 }, b); DeleteObject(b); ReleaseDC(other, d);
    HDC dcx = GetDCEx(other, 0, DCX_CACHE | DCX_LOCKWINDOWUPDATE);
    same(GetPixel(dcx, 50, 50), GREEN, "a locked window isn't drawn on"); ReleaseDC(other, dcx);
    check(LockWindowUpdate(0), "unlocked"); pump(100);
    d = GetDC(other); same(GetPixel(d, 50, 50), BLUE, "what was drawn on is painted then"); ReleaseDC(other, d);
    check(SetWindowRgn(top, 0, TRUE) && GetWindowRgn(top, g) == ERROR, "the region taken away");
    check(WindowFromPoint((POINT){ 102, 102 }) == top, "and the corner is back");
    DestroyWindow(other); DestroyWindow(top); DeleteObject(g); DeleteObject(sys);
}

// A green window behind a red one that is the upper left half of its square, and one with a caption that has round corners.
static void show(void) {
    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = proc; wc.lpszClassName = L"MastShape"; wc.hInstance = GetModuleHandleW(0);
    RegisterClassW(&wc);
    HWND behind = window(0, 100, 100, 400, 400, GREEN), front = window(0, 150, 150, 300, 300, RED);
    HWND framed = CreateWindowExW(0, L"MastShape", L"Shape framed", WS_OVERLAPPEDWINDOW, 520, 100, 300, 200, 0, 0, wc.hInstance, 0);
    SetWindowLongPtrW(framed, GWLP_USERDATA, BLUE);
    SetWindowTextW(behind, L"Shape behind"); SetWindowTextW(front, L"Shape front");
    SetWindowRgn(front, CreatePolygonRgn((POINT[]){ { 0, 0 }, { 300, 0 }, { 0, 300 } }, 3, WINDING), TRUE);
    SetWindowRgn(framed, CreateRoundRectRgn(0, 0, 300, 200, 60, 60), TRUE);
    ShowWindow(behind, SW_SHOWNA); ShowWindow(framed, SW_SHOWNA); ShowWindow(front, SW_SHOWNA);
    SetWindowPos(front, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    pump(4000);
}

// A splash screen: drawn once, by a program that then loads for long and asks for no message.
static LRESULT CALLBACK splash(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m != WM_PAINT) return DefWindowProcW(w, m, a, b);
    PAINTSTRUCT ps;
    HDC to = BeginPaint(w, &ps);
    HBRUSH brush = CreateSolidBrush(RGB(0, 0, 255));
    FillRect(to, &(RECT){ 0, 0, 300, 100 }, brush);
    EndPaint(w, &ps);
    DeleteObject(brush);
    return 0;
}
static void busy(void) {
    WNDCLASSW c = { .lpfnWndProc = splash, .hInstance = GetModuleHandleW(0), .lpszClassName = L"Busy", .hbrBackground = GetStockObject(WHITE_BRUSH) };
    RegisterClassW(&c);
    HWND w = CreateWindowExW(WS_EX_TOOLWINDOW, L"Busy", L"Busy", WS_POPUP, 100, 100, 300, 200, 0, 0, c.hInstance, 0);
    ShowWindow(w, SW_SHOW);
    UpdateWindow(w);
    Sleep(300);
    // And without WM_PAINT.
    HDC to = GetDC(w);
    HBRUSH brush = CreateSolidBrush(RGB(255, 0, 0));
    FillRect(to, &(RECT){ 0, 100, 300, 200 }, brush);
    ReleaseDC(w, to);
    Sleep(4000);
}
int main(int argc, char **argv) {
    setvbuf(stdout, 0, _IONBF, 0);
    GetModuleFileNameW(0, folder, MAX_PATH);
    WCHAR *e = folder + lstrlenW(folder); while (e > folder && e[-1] != '\\') e--; *e = 0;
    if (argc > 1) { if (!strcmp(argv[1], "busy")) busy(); else show(); return 0; }
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB } };
    dc = CreateCompatibleDC(0);
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, 0, 0);
    SelectObject(dc, bm);
    paths(); transforms(); pens(); states(); masks(); fonts(); texts(); windows_();
    printf("drawing (%d bits): %d of %d checks passed\n", (int)sizeof(void *) * 8, checks - failures, checks);
    return failures != 0;
}
