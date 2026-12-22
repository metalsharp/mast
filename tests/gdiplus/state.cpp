// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Startup, memory, and what a Graphics keeps: settings, transforms, units, clips, saved states and containers.
#include "test.h"

static void starting() {
    GpSolidFill *b = nullptr;
    IS(GdipCreateSolidFill(0, &b), GdiplusNotInitialized);
    GdiplusStartupInput in;
    ULONG_PTR one = 0, two = 0;
    IS(GdiplusStartup(nullptr, &in, nullptr), InvalidParameter);
    IS(GdiplusStartup(&one, nullptr, nullptr), InvalidParameter);
    in.GdiplusVersion = 99;
    IS(GdiplusStartup(&one, &in, nullptr), UnsupportedGdiplusVersion);
    in.GdiplusVersion = 1;
    OK(GdiplusStartup(&one, &in, nullptr));
    OK(GdiplusStartup(&two, &in, nullptr));
    CHECK(one && two && one != two);
    GdiplusShutdown(one);
    OK(GdipCreateSolidFill(0, &b));
    OK(GdipDeleteBrush(b));
    GdiplusShutdown(two);
    IS(GdipCreateSolidFill(0, &b), GdiplusNotInitialized);
    // Without the background thread the program calls the hooks itself.
    in.SuppressBackgroundThread = TRUE;
    GdiplusStartupOutput out = {};
    IS(GdiplusStartup(&one, &in, nullptr), InvalidParameter);
    OK(GdiplusStartup(&one, &in, &out));
    CHECK(out.NotificationHook && out.NotificationUnhook);
    ULONG_PTR token = 0;
    OK(out.NotificationHook(&token));
    out.NotificationUnhook(token);
    GdiplusShutdown(one);
    void *p = GdipAlloc(100);
    CHECK(p);
    memset(p, 1, 100);
    GdipFree(p);
    GdipFree(nullptr);
}
static void settings(GpGraphics *g) {
#define SET(Name, Type, value, answer) do { Type v = (Type)77; OK(GdipSet##Name(g, value)); OK(GdipGet##Name(g, &v)); if (v != (answer)) { printf("  line %d: " #Name " is %d\n", __LINE__, (int)v); failures++; } } while (0)
    SmoothingMode s; OK(GdipGetSmoothingMode(g, &s)); CHECK(s == SmoothingModeNone);
    InterpolationMode i; OK(GdipGetInterpolationMode(g, &i)); CHECK(i == InterpolationModeBilinear);
    PixelOffsetMode o; OK(GdipGetPixelOffsetMode(g, &o)); CHECK(o == PixelOffsetModeDefault);
    CompositingMode m; OK(GdipGetCompositingMode(g, &m)); CHECK(m == CompositingModeSourceOver);
    TextRenderingHint t; OK(GdipGetTextRenderingHint(g, &t)); CHECK(t == TextRenderingHintSystemDefault);
    UINT c = 0; OK(GdipGetTextContrast(g, &c)); CHECK(c == 4);
    SET(SmoothingMode, SmoothingMode, SmoothingModeAntiAlias, SmoothingModeAntiAlias);
    SET(SmoothingMode, SmoothingMode, SmoothingModeHighQuality, SmoothingModeAntiAlias);
    SET(SmoothingMode, SmoothingMode, SmoothingModeHighSpeed, SmoothingModeNone);
    SET(InterpolationMode, InterpolationMode, InterpolationModeHighQuality, InterpolationModeHighQualityBicubic);
    SET(InterpolationMode, InterpolationMode, InterpolationModeNearestNeighbor, InterpolationModeNearestNeighbor);
    SET(PixelOffsetMode, PixelOffsetMode, PixelOffsetModeHalf, PixelOffsetModeHalf);
    SET(CompositingMode, CompositingMode, CompositingModeSourceCopy, CompositingModeSourceCopy);
    SET(CompositingQuality, CompositingQuality, CompositingQualityGammaCorrected, CompositingQualityGammaCorrected);
    SET(TextRenderingHint, TextRenderingHint, TextRenderingHintAntiAlias, TextRenderingHintAntiAlias);
    SET(TextContrast, UINT, 7, 7);
    IS(GdipSetTextContrast(g, 13), InvalidParameter);
    IS(GdipSetSmoothingMode(g, SmoothingModeInvalid), InvalidParameter);
    IS(GdipSetInterpolationMode(g, (InterpolationMode)8), InvalidParameter);
    INT x = 0, y = 0;
    OK(GdipSetRenderingOrigin(g, 3, 4)); OK(GdipGetRenderingOrigin(g, &x, &y)); CHECK(x == 3 && y == 4);
    REAL d = 0; OK(GdipGetDpiX(g, &d)); CLOSE(d, 96, 0.01); OK(GdipGetDpiY(g, &d)); CLOSE(d, 96, 0.01);
    ARGB near_ = 0xFF123456; OK(GdipGetNearestColor(g, &near_)); SAME(near_, 0xFF123456);
    OK(GdipFlush(g, FlushIntentionSync));
    OK(GdipComment(g, 3, (const BYTE *)"abc"));
}
static void transforms(GpGraphics *g) {
    GpMatrix *m = nullptr;
    REAL e[6];
    OK(GdipCreateMatrix(&m));
#define WORLD(a, b, c, d, x, y) do { OK(GdipGetWorldTransform(g, m)); GdipGetMatrixElements(m, e); const double w_[] = { a, b, c, d, x, y }; for (int i_ = 0; i_ < 6; i_++) if (std::fabs(e[i_] - w_[i_]) > 1e-4) { printf("  line %d: element %d is %g, not %g\n", __LINE__, i_, e[i_], w_[i_]); failures++; } } while (0)
    OK(GdipTranslateWorldTransform(g, 10, 20, MatrixOrderPrepend));
    OK(GdipScaleWorldTransform(g, 2, 3, MatrixOrderPrepend));
    WORLD(2, 0, 0, 3, 10, 20);
    OK(GdipScaleWorldTransform(g, 2, 3, MatrixOrderAppend));
    WORLD(4, 0, 0, 9, 20, 60);
    OK(GdipResetWorldTransform(g));
    OK(GdipRotateWorldTransform(g, 90, MatrixOrderPrepend));
    WORLD(0, 1, -1, 0, 0, 0);
    GpMatrix *n = nullptr;
    OK(GdipCreateMatrix2(1, 0, 0, 1, 5, 6, &n));
    OK(GdipMultiplyWorldTransform(g, n, MatrixOrderAppend));
    WORLD(0, 1, -1, 0, 5, 6);
    OK(GdipSetWorldTransform(g, n));
    WORLD(1, 0, 0, 1, 5, 6);
    IS(GdipScaleWorldTransform(g, 0, 1, MatrixOrderPrepend), InvalidParameter);
    OK(GdipDeleteMatrix(n));
    // The world to the page to the device.
    OK(GdipSetPageUnit(g, UnitInch)); OK(GdipSetPageScale(g, 2));
    Unit u; OK(GdipGetPageUnit(g, &u)); CHECK(u == UnitInch);
    REAL k; OK(GdipGetPageScale(g, &k)); CLOSE(k, 2, 0);
    PointF p[2] = { PointF(1, 1), PointF(0, 0) };
    OK(GdipTransformPoints(g, CoordinateSpaceDevice, CoordinateSpaceWorld, p, 2));
    CLOSE(p[0].X, 6 * 192, 0.01); CLOSE(p[0].Y, 7 * 192, 0.01); CLOSE(p[1].X, 5 * 192, 0.01);
    OK(GdipTransformPoints(g, CoordinateSpaceWorld, CoordinateSpaceDevice, p, 2));
    CLOSE(p[0].X, 1, 1e-4); CLOSE(p[1].Y, 0, 1e-4);
    Point q(192, 384);
    OK(GdipTransformPointsI(g, CoordinateSpacePage, CoordinateSpaceDevice, &q, 1)); CHECK(q.X == 1 && q.Y == 2);
    IS(GdipSetPageUnit(g, UnitWorld), InvalidParameter);
    IS(GdipSetPageScale(g, 0), InvalidParameter);
    OK(GdipResetPageTransform(g));
    OK(GdipGetPageUnit(g, &u)); CHECK(u == UnitDisplay);
    OK(GdipResetWorldTransform(g));
    OK(GdipDeleteMatrix(m));
}
static void clips() {
    Canvas c(100, 100);
    GpBrush *red = solid(0xFFFF0000);
    RectF r;
    BOOL b;
    OK(GdipGetVisibleClipBounds(c.g, &r)); CHECK(r.Equals(RectF(0, 0, 100, 100)));
    OK(GdipIsClipEmpty(c.g, &b)); CHECK(!b);
    OK(GdipSetClipRect(c.g, 10, 10, 20, 20, CombineModeReplace));
    OK(GdipGetClipBounds(c.g, &r)); CHECK(r.Equals(RectF(10, 10, 20, 20)));
    OK(GdipSetClipRectI(c.g, 20, 20, 90, 20, CombineModeUnion));
    OK(GdipGetClipBounds(c.g, &r)); CHECK(r.Equals(RectF(10, 10, 100, 30)));
    Rect ri;
    OK(GdipGetVisibleClipBoundsI(c.g, &ri)); CHECK(ri.Equals(Rect(10, 10, 90, 30)));
    OK(GdipGetClipBoundsI(c.g, &ri)); CHECK(ri.Equals(Rect(10, 10, 100, 30)));
    OK(GdipFillRectangleI(c.g, red, 0, 0, 100, 100));
    SAME(c.at(10, 10), 0xFFFF0000); SAME(c.at(9, 10), 0xFFFFFFFF); SAME(c.at(30, 19), 0xFFFFFFFF); SAME(c.at(30, 20), 0xFFFF0000); SAME(c.at(99, 39), 0xFFFF0000); SAME(c.at(99, 40), 0xFFFFFFFF);
    SAME(c.count(0xFFFFFFFF), 20 * 20 + 80 * 20 - 100);
    OK(GdipIsVisiblePoint(c.g, 10, 10, &b)); CHECK(b); OK(GdipIsVisiblePointI(c.g, 9, 10, &b)); CHECK(!b);
    OK(GdipIsVisibleRect(c.g, 0, 0, 11, 11, &b)); CHECK(b); OK(GdipIsVisibleRectI(c.g, 0, 0, 10, 10, &b)); CHECK(!b);
    // A move of the clip, and a clip that a transform is on.
    OK(GdipTranslateClip(c.g, 5, 0)); OK(GdipTranslateClipI(c.g, 0, 5));
    OK(GdipGetClipBounds(c.g, &r)); CHECK(r.Equals(RectF(15, 15, 100, 30)));
    OK(GdipTranslateWorldTransform(c.g, 5, 5, MatrixOrderPrepend));
    OK(GdipGetClipBounds(c.g, &r)); CHECK(r.Equals(RectF(10, 10, 100, 30)));
    OK(GdipSetClipRect(c.g, 0, 0, 10, 10, CombineModeReplace));
    OK(GdipResetWorldTransform(c.g));
    OK(GdipGetClipBounds(c.g, &r)); CHECK(r.Equals(RectF(5, 5, 10, 10)));
    // From paths, regions and another Graphics.
    GpPath *p = nullptr;
    OK(GdipCreatePath(FillModeAlternate, &p)); OK(GdipAddPathEllipse(p, 0, 0, 50, 50));
    OK(GdipResetClip(c.g)); c.clear();
    OK(GdipSetClipPath(c.g, p, CombineModeReplace));
    OK(GdipFillRectangle(c.g, red, 0, 0, 100, 100));
    CLOSE(c.count(0xFFFFFFFF), 3.14159 * 625, 25);
    GpRegion *q = nullptr, *now = nullptr;
    OK(GdipCreateRegionRectI(new Rect(0, 0, 25, 100), &q)); OK(GdipSetClipRegion(c.g, q, CombineModeExclude));
    OK(GdipCreateRegion(&now)); OK(GdipGetClip(c.g, now)); OK(GdipGetRegionBounds(now, c.g, &r)); CLOSE(r.X, 25, 0.6); CLOSE(r.Width, 25, 0.6);
    Canvas d(40, 40);
    OK(GdipSetClipGraphics(d.g, c.g, CombineModeReplace));
    OK(GdipFillRectangle(d.g, red, 0, 0, 40, 40)); SAME(d.at(24, 20), 0xFFFFFFFF); SAME(d.at(25, 20), 0xFFFF0000);
    HRGN h = CreateRectRgn(3, 3, 6, 6);
    if (h) { OK(GdipSetClipHrgn(d.g, h, CombineModeReplace)); OK(GdipGetClipBounds(d.g, &r)); CHECK(r.Equals(RectF(3, 3, 3, 3))); DeleteObject(h); }
    OK(GdipSetClipRect(d.g, 50, 50, 5, 5, CombineModeReplace)); OK(GdipIsVisibleClipEmpty(d.g, &b)); CHECK(b); OK(GdipIsClipEmpty(d.g, &b)); CHECK(!b);
    OK(GdipResetClip(d.g)); OK(GdipIsVisibleClipEmpty(d.g, &b)); CHECK(!b);
    GdipDeleteRegion(q); GdipDeleteRegion(now); GdipDeletePath(p); GdipDeleteBrush(red);
}
static void states() {
    Canvas c(100, 100);
    GraphicsState one, two;
    REAL k;
    RectF r;
    OK(GdipSetPageScale(c.g, 2)); OK(GdipSetClipRect(c.g, 0, 0, 10, 10, CombineModeReplace));
    OK(GdipSaveGraphics(c.g, &one));
    OK(GdipSetPageScale(c.g, 3)); OK(GdipSaveGraphics(c.g, &two)); CHECK(one != two);
    OK(GdipSetPageScale(c.g, 4)); OK(GdipResetClip(c.g));
    OK(GdipRestoreGraphics(c.g, one));
    OK(GdipGetPageScale(c.g, &k)); CLOSE(k, 2, 0); OK(GdipGetClipBounds(c.g, &r)); CHECK(r.Equals(RectF(0, 0, 10, 10)));
    OK(GdipRestoreGraphics(c.g, two)); OK(GdipGetPageScale(c.g, &k)); CLOSE(k, 2, 0);
    OK(GdipResetPageTransform(c.g));
    // A container starts with everything as new, inside the clip there was.
    GraphicsContainer box;
    OK(GdipSetSmoothingMode(c.g, SmoothingModeAntiAlias));
    RectF to(10, 0, 20, 20), from(0, 0, 10, 10);
    OK(GdipBeginContainer(c.g, &to, &from, UnitPixel, &box));
    SmoothingMode s; OK(GdipGetSmoothingMode(c.g, &s)); CHECK(s == SmoothingModeNone);
    OK(GdipGetClipBounds(c.g, &r)); CHECK(r.Width > 1e6);
    OK(GdipGetVisibleClipBounds(c.g, &r)); CLOSE(r.X, -5, 1e-3); CLOSE(r.Width, 10, 1e-3); CLOSE(r.Height, 10, 1e-3);
    PointF p(1, 1); OK(GdipTransformPoints(c.g, CoordinateSpaceDevice, CoordinateSpaceWorld, &p, 1)); CLOSE(p.X, 12, 1e-3); CLOSE(p.Y, 2, 1e-3);
    GraphicsContainer inner; OK(GdipBeginContainer2(c.g, &inner)); OK(GdipEndContainer(c.g, inner));
    Rect a(0, 0, 5, 5), e(0, 0, 10, 10); OK(GdipBeginContainerI(c.g, &a, &e, UnitPixel, &inner));
    p = PointF(10, 10); OK(GdipTransformPoints(c.g, CoordinateSpaceDevice, CoordinateSpaceWorld, &p, 1)); CLOSE(p.X, 20, 1e-3);
    OK(GdipEndContainer(c.g, box));
    OK(GdipGetSmoothingMode(c.g, &s)); CHECK(s == SmoothingModeAntiAlias);
    IS(GdipSaveGraphics(c.g, nullptr), InvalidParameter); IS(GdipSaveGraphics(nullptr, &one), InvalidParameter);
}
static void drawing() {
    Canvas c(64, 64);
    GpBrush *red = solid(0xFFFF0000), *half = solid(0x800000FF);
    Rect r;
    // Without smoothing a pixel is filled when its middle is inside, its middle being at the whole number.
    OK(GdipFillRectangle(c.g, red, 10, 10, 5, 5)); SAME(c.count(0xFFFFFFFF, &r), 25); CHECK(r.Equals(Rect(10, 10, 5, 5)));
    c.clear(); OK(GdipFillRectangle(c.g, red, 10.4f, 10.6f, 5, 5)); SAME(c.count(0xFFFFFFFF, &r), 25);
    c.clear(); OK(GdipSetPixelOffsetMode(c.g, PixelOffsetModeHalf)); OK(GdipFillRectangle(c.g, red, 10, 10, 5, 5)); SAME(c.count(0xFFFFFFFF, &r), 25); CHECK(r.Equals(Rect(10, 10, 5, 5)));
    // With it, a rectangle at whole numbers is over halves of pixels unless the offset is half.
    OK(GdipSetSmoothingMode(c.g, SmoothingModeAntiAlias));
    c.clear(); OK(GdipFillRectangle(c.g, red, 10, 10, 5, 5)); SAME(c.count(0xFFFFFFFF, &r), 25);
    c.clear(); OK(GdipFillRectangle(c.g, red, 10.5f, 10, 5, 5)); LIKE(c.at(10, 12), 0xFFFF8080, 3); SAME(c.at(12, 12), 0xFFFF0000); LIKE(c.at(15, 12), 0xFFFF8080, 3);
    OK(GdipSetSmoothingMode(c.g, SmoothingModeNone)); OK(GdipSetPixelOffsetMode(c.g, PixelOffsetModeDefault));
    // Blending, and copying.
    c.clear(); OK(GdipFillRectangleI(c.g, half, 0, 0, 10, 10)); LIKE(c.at(5, 5), 0xFF7F7FFF, 1);
    OK(GdipSetCompositingMode(c.g, CompositingModeSourceCopy)); OK(GdipFillRectangleI(c.g, half, 0, 0, 10, 10)); SAME(c.at(5, 5), 0x800000FF);
    GdipDeleteBrush(red); GdipDeleteBrush(half);
}
int main() {
    starting();
    { Started s; { Canvas c(100, 100); settings(c.g); OK(GdipResetWorldTransform(c.g)); transforms(c.g); } clips(); states(); drawing(); }
    return done("state");
}
