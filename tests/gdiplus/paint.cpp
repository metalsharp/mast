// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Pens with their dashes, caps and joins, brushes of every kind, and every function that draws or fills with them.
// Leaves paint.png for check.py.
#include "test.h"

static void pens() {
    GpPen *p = nullptr, *q = nullptr;
    REAL r; Unit u; ARGB a; INT n;
    IS(GdipCreatePen1(0xFF000000, 1, UnitDisplay, &p), InvalidParameter);
    OK(GdipCreatePen1(0xFF112233, 3, UnitWorld, &p));
    OK(GdipGetPenWidth(p, &r)); CLOSE(r, 3, 0); OK(GdipSetPenWidth(p, 4)); OK(GdipGetPenWidth(p, &r)); CLOSE(r, 4, 0);
    OK(GdipGetPenUnit(p, &u)); CHECK(u == UnitWorld); OK(GdipSetPenUnit(p, UnitPoint)); OK(GdipGetPenUnit(p, &u)); CHECK(u == UnitPoint);
    OK(GdipGetPenColor(p, &a)); SAME(a, 0xFF112233); OK(GdipSetPenColor(p, 0x80445566)); OK(GdipGetPenColor(p, &a)); SAME(a, 0x80445566);
    GpLineCap c; GpDashCap d; GpLineJoin j; GpPenAlignment l; GpDashStyle s; GpPenType t;
    OK(GdipSetPenStartCap(p, LineCapRound)); OK(GdipGetPenStartCap(p, &c)); CHECK(c == LineCapRound); OK(GdipSetPenEndCap(p, LineCapArrowAnchor)); OK(GdipGetPenEndCap(p, &c)); CHECK(c == LineCapArrowAnchor);
    OK(GdipSetPenLineCap197819(p, LineCapSquare, LineCapTriangle, DashCapRound)); OK(GdipGetPenStartCap(p, &c)); CHECK(c == LineCapSquare); OK(GdipGetPenDashCap197819(p, &d)); CHECK(d == DashCapRound); OK(GdipSetPenDashCap197819(p, DashCapFlat)); OK(GdipGetPenDashCap197819(p, &d)); CHECK(d == DashCapFlat);
    OK(GdipGetPenLineJoin(p, &j)); CHECK(j == LineJoinMiter); OK(GdipSetPenLineJoin(p, LineJoinRound)); OK(GdipGetPenLineJoin(p, &j)); CHECK(j == LineJoinRound);
    OK(GdipGetPenMiterLimit(p, &r)); CLOSE(r, 10, 0); OK(GdipSetPenMiterLimit(p, 3)); OK(GdipGetPenMiterLimit(p, &r)); CLOSE(r, 3, 0);
    OK(GdipGetPenMode(p, &l)); CHECK(l == PenAlignmentCenter); OK(GdipSetPenMode(p, PenAlignmentInset)); OK(GdipGetPenMode(p, &l)); CHECK(l == PenAlignmentInset); OK(GdipSetPenMode(p, PenAlignmentCenter));
    OK(GdipGetPenDashStyle(p, &s)); CHECK(s == DashStyleSolid); OK(GdipSetPenDashStyle(p, DashStyleDashDot)); OK(GdipGetPenDashCount(p, &n)); CHECK(n == 4);
    REAL dash[4] = {}; OK(GdipGetPenDashArray(p, dash, 4)); CHECK(dash[0] == 3 && dash[1] == 1 && dash[2] == 1 && dash[3] == 1);
    REAL mine[2] = { 5, 2 }; OK(GdipSetPenDashArray(p, mine, 2)); OK(GdipGetPenDashStyle(p, &s)); CHECK(s == DashStyleCustom); OK(GdipGetPenDashCount(p, &n)); CHECK(n == 2);
    OK(GdipSetPenDashOffset(p, 1.5f)); OK(GdipGetPenDashOffset(p, &r)); CLOSE(r, 1.5, 0); mine[0] = 0; IS(GdipSetPenDashArray(p, mine, 2), InvalidParameter);
    REAL lines[4] = { 0, 0.25f, 0.75f, 1 }; OK(GdipSetPenCompoundArray(p, lines, 4)); OK(GdipGetPenCompoundCount(p, &n)); CHECK(n == 4); REAL back[4]; OK(GdipGetPenCompoundArray(p, back, 4)); CHECK(back[2] == 0.75f); IS(GdipSetPenCompoundArray(p, lines, 3), InvalidParameter);
    GpMatrix *m = nullptr, *w = nullptr; REAL e[6]; OK(GdipCreateMatrix(&m)); OK(GdipCreateMatrix2(2, 0, 0, 1, 0, 0, &w));
    OK(GdipSetPenTransform(p, w)); OK(GdipScalePenTransform(p, 1, 3, MatrixOrderPrepend)); OK(GdipRotatePenTransform(p, 0, MatrixOrderAppend)); OK(GdipTranslatePenTransform(p, 0, 0, MatrixOrderAppend)); OK(GdipMultiplyPenTransform(p, w, MatrixOrderAppend)); OK(GdipGetPenTransform(p, m)); GdipGetMatrixElements(m, e); CHECK(e[0] == 4 && e[3] == 3); OK(GdipResetPenTransform(p));
    OK(GdipGetPenFillType(p, &t)); CHECK(t == PenTypeSolidColor); GpBrush *h = nullptr, *x = nullptr; OK(GdipCreateHatchBrush(HatchStyleCross, 0xFFFF0000, 0xFFFFFFFF, (GpHatch **)&h)); OK(GdipSetPenBrushFill(p, h)); OK(GdipGetPenFillType(p, &t)); CHECK(t == PenTypeHatchFill); OK(GdipGetPenBrushFill(p, &x)); GpBrushType bt; OK(GdipGetBrushType(x, &bt)); CHECK(bt == BrushTypeHatchFill); GdipDeleteBrush(x);
    OK(GdipClonePen(p, &q)); OK(GdipGetPenLineJoin(q, &j)); CHECK(j == LineJoinRound); GdipDeletePen(q); OK(GdipCreatePen2(h, 2, UnitPixel, &q)); GdipDeletePen(q);
    // Caps of the program's own.
    GpPath *path = nullptr; OK(GdipCreatePath(FillModeAlternate, &path)); PointF v[3] = { PointF(-1, -1), PointF(0, 1), PointF(1, -1) }; OK(GdipAddPathPolygon(path, v, 3));
    GpCustomLineCap *cap = nullptr, *other = nullptr; OK(GdipCreateCustomLineCap(path, nullptr, LineCapFlat, 0, &cap)); CustomLineCapType ct; OK(GdipGetCustomLineCapType(cap, &ct)); CHECK(ct == CustomLineCapTypeDefault);
    OK(GdipSetCustomLineCapStrokeCaps(cap, LineCapRound, LineCapSquare)); GpLineCap c2; OK(GdipGetCustomLineCapStrokeCaps(cap, &c, &c2)); CHECK(c == LineCapRound && c2 == LineCapSquare); OK(GdipSetCustomLineCapStrokeJoin(cap, LineJoinBevel)); OK(GdipGetCustomLineCapStrokeJoin(cap, &j)); CHECK(j == LineJoinBevel);
    OK(GdipSetCustomLineCapBaseCap(cap, LineCapTriangle)); OK(GdipGetCustomLineCapBaseCap(cap, &c)); CHECK(c == LineCapTriangle); OK(GdipSetCustomLineCapBaseInset(cap, 0.5f)); OK(GdipGetCustomLineCapBaseInset(cap, &r)); CLOSE(r, 0.5, 0); OK(GdipSetCustomLineCapWidthScale(cap, 2)); OK(GdipGetCustomLineCapWidthScale(cap, &r)); CLOSE(r, 2, 0);
    OK(GdipCloneCustomLineCap(cap, &other)); OK(GdipSetPenCustomStartCap(p, cap)); OK(GdipSetPenCustomEndCap(p, other)); GpCustomLineCap *got = nullptr; OK(GdipGetPenCustomStartCap(p, &got)); CHECK(got); GdipDeleteCustomLineCap(got); OK(GdipGetPenCustomEndCap(p, &got)); GdipDeleteCustomLineCap(got); GdipDeleteCustomLineCap(other); GdipDeleteCustomLineCap(cap);
    GpAdjustableArrowCap *arrow = nullptr; BOOL f; OK(GdipCreateAdjustableArrowCap(4, 3, TRUE, &arrow)); OK(GdipGetCustomLineCapType((GpCustomLineCap *)arrow, &ct)); CHECK(ct == CustomLineCapTypeAdjustableArrow);
    OK(GdipGetAdjustableArrowCapHeight(arrow, &r)); CLOSE(r, 4, 0); OK(GdipGetAdjustableArrowCapWidth(arrow, &r)); CLOSE(r, 3, 0); OK(GdipSetAdjustableArrowCapHeight(arrow, 5)); OK(GdipSetAdjustableArrowCapWidth(arrow, 6)); OK(GdipSetAdjustableArrowCapMiddleInset(arrow, 1)); OK(GdipGetAdjustableArrowCapMiddleInset(arrow, &r)); CLOSE(r, 1, 0); OK(GdipSetAdjustableArrowCapFillState(arrow, FALSE)); OK(GdipGetAdjustableArrowCapFillState(arrow, &f)); CHECK(!f); GdipDeleteCustomLineCap((GpCustomLineCap *)arrow);
    GdipDeletePath(path); GdipDeleteBrush(h); GdipDeleteMatrix(m); GdipDeleteMatrix(w); GdipDeletePen(p);
}
static void brushes() {
    ARGB a, b; REAL r; INT n; BOOL y;
    GpSolidFill *s = nullptr; OK(GdipCreateSolidFill(0xFF010203, &s)); OK(GdipSetSolidFillColor(s, 0xFF040506)); OK(GdipGetSolidFillColor(s, &a)); SAME(a, 0xFF040506); GpBrush *c = nullptr; OK(GdipCloneBrush(s, &c)); GdipDeleteBrush(s); OK(GdipGetSolidFillColor((GpSolidFill *)c, &a)); SAME(a, 0xFF040506); GdipDeleteBrush(c);
    GpHatch *h = nullptr; GpHatchStyle hs; OK(GdipCreateHatchBrush(HatchStyleDiagonalBrick, 1, 2, &h)); OK(GdipGetHatchStyle(h, &hs)); CHECK(hs == HatchStyleDiagonalBrick); OK(GdipGetHatchForegroundColor(h, &a)); OK(GdipGetHatchBackgroundColor(h, &b)); CHECK(a == 1 && b == 2); GdipDeleteBrush(h); IS(GdipCreateHatchBrush((GpHatchStyle)53, 1, 2, &h), InvalidParameter);
    // Linear gradients.
    GpLineGradient *l = nullptr; PointF p(0, 0), q(100, 0); OK(GdipCreateLineBrush(&p, &q, 0xFFFF0000, 0xFF0000FF, WrapModeTile, &l));
    ARGB two[2]; OK(GdipGetLineColors(l, two)); CHECK(two[0] == 0xFFFF0000 && two[1] == 0xFF0000FF); RectF f; OK(GdipGetLineRect(l, &f)); CHECK(f.Width == 100); Rect fi; OK(GdipGetLineRectI(l, &fi)); CHECK(fi.Width == 100);
    Canvas x(100, 10); OK(GdipFillRectangle(x.g, l, 0, 0, 100, 10)); LIKE(x.at(50, 5), 0xFF80007F, 4); LIKE(x.at(1, 5), 0xFFFC0003, 5); LIKE(x.at(98, 5), 0xFF0500FA, 5);
    OK(GdipSetLineBlend(l, (const REAL[]){ 0, 1, 0 }, (const REAL[]){ 0, 0.5f, 1 }, 3)); OK(GdipGetLineBlendCount(l, &n)); CHECK(n == 3); REAL fs[3], ps[3]; OK(GdipGetLineBlend(l, fs, ps, 3)); CHECK(fs[1] == 1 && ps[1] == 0.5f); OK(GdipFillRectangle(x.g, l, 0, 0, 100, 10)); LIKE(x.at(50, 5), 0xFF0000FF, 4); LIKE(x.at(98, 5), 0xFFFA0005, 6);
    ARGB three[3] = { 0xFF00FF00, 0xFFFFFFFF, 0xFF000000 }; OK(GdipSetLinePresetBlend(l, three, ps, 3)); OK(GdipGetLinePresetBlendCount(l, &n)); CHECK(n == 3); ARGB t3[3]; OK(GdipGetLinePresetBlend(l, t3, ps, 3)); CHECK(t3[1] == 0xFFFFFFFF); OK(GdipFillRectangle(x.g, l, 0, 0, 100, 10)); LIKE(x.at(50, 5), 0xFFFFFFFF, 5); LIKE(x.at(25, 5), 0xFF80FF80, 4); LIKE(x.at(75, 5), 0xFF7F7F7F, 4);
    OK(GdipSetLineSigmaBlend(l, 0.5f, 1)); OK(GdipSetLineLinearBlend(l, 0.5f, 1)); OK(GdipSetLineColors(l, 1, 2)); OK(GdipSetLineGammaCorrection(l, TRUE)); OK(GdipGetLineGammaCorrection(l, &y)); CHECK(y); GpWrapMode w; OK(GdipSetLineWrapMode(l, WrapModeTileFlipX)); OK(GdipGetLineWrapMode(l, &w)); CHECK(w == WrapModeTileFlipX); IS(GdipSetLineWrapMode(l, WrapModeClamp), InvalidParameter);
    GpMatrix *m = nullptr, *k = nullptr; REAL e[6]; OK(GdipCreateMatrix(&m)); OK(GdipCreateMatrix2(1, 0, 0, 1, 7, 8, &k)); OK(GdipResetLineTransform(l)); OK(GdipSetLineTransform(l, k)); OK(GdipTranslateLineTransform(l, 1, 1, MatrixOrderAppend)); OK(GdipScaleLineTransform(l, 2, 2, MatrixOrderAppend)); OK(GdipRotateLineTransform(l, 0, MatrixOrderAppend)); OK(GdipMultiplyLineTransform(l, k, MatrixOrderAppend)); OK(GdipGetLineTransform(l, m)); GdipGetMatrixElements(m, e); CHECK(e[0] == 2 && e[4] == 23 && e[5] == 26); GdipDeleteBrush(l);
    Point pi(0, 0), qi(10, 0); Rect ri(0, 0, 10, 10); RectF rf(0, 0, 10, 10); OK(GdipCreateLineBrushI(&pi, &qi, 1, 2, WrapModeTile, &l)); GdipDeleteBrush(l); OK(GdipCreateLineBrushFromRect(&rf, 1, 2, LinearGradientModeVertical, WrapModeTile, &l)); GdipDeleteBrush(l); OK(GdipCreateLineBrushFromRectI(&ri, 1, 2, LinearGradientModeForwardDiagonal, WrapModeTile, &l)); GdipDeleteBrush(l); OK(GdipCreateLineBrushFromRectWithAngleI(&ri, 1, 2, 30, TRUE, WrapModeTile, &l)); GdipDeleteBrush(l); OK(GdipCreateLineBrushFromRectWithAngle(&rf, 0xFF000000, 0xFFFFFFFF, 90, FALSE, WrapModeTile, &l)); OK(GdipFillRectangle(x.g, l, 0, 0, 10, 10)); CHECK(channel(x.at(5, 1), 0) < channel(x.at(5, 8), 0) && x.at(1, 5) == x.at(8, 5)); GdipDeleteBrush(l); IS(GdipCreateLineBrush(&p, &p, 1, 2, WrapModeTile, &l), OutOfMemory);
    // Path gradients.
    PointF v[4] = { PointF(0, 0), PointF(20, 0), PointF(20, 20), PointF(0, 20) }; Point vi[4] = { Point(0, 0), Point(20, 0), Point(20, 20), Point(0, 20) }; GpPathGradient *g = nullptr;
    OK(GdipCreatePathGradient(v, 4, WrapModeClamp, &g)); OK(GdipSetPathGradientCenterColor(g, 0xFFFF0000)); OK(GdipGetPathGradientCenterColor(g, &a)); SAME(a, 0xFFFF0000); n = 1; ARGB blue = 0xFF0000FF; OK(GdipSetPathGradientSurroundColorsWithCount(g, &blue, &n)); OK(GdipGetPathGradientSurroundColorCount(g, &n)); CHECK(n == 4); ARGB four[4]; OK(GdipGetPathGradientSurroundColorsWithCount(g, four, &n)); CHECK(n == 1 && four[0] == blue);
    Canvas z(30, 30); OK(GdipFillRectangle(z.g, g, 0, 0, 30, 30)); LIKE(z.at(10, 10), 0xFFFF0000, 13); LIKE(z.at(0, 10), 0xFF0000FF, 13); LIKE(z.at(5, 10), 0xFF80007F, 14); SAME(z.at(25, 25), 0xFFFFFFFF);
    PointF o; Point oi; OK(GdipGetPathGradientCenterPoint(g, &o)); CLOSE(o.X, 10, 0.01); OK(GdipSetPathGradientCenterPoint(g, &v[0])); OK(GdipGetPathGradientCenterPointI(g, &oi)); CHECK(oi.X == 0); OK(GdipSetPathGradientCenterPointI(g, &vi[2])); OK(GdipGetPathGradientPointCount(g, &n)); CHECK(n == 4); OK(GdipGetPathGradientRect(g, &rf)); CHECK(rf.Width == 20); OK(GdipGetPathGradientRectI(g, &ri)); CHECK(ri.Height == 20);
    OK(GdipSetPathGradientBlend(g, (const REAL[]){ 0, 1, 0 }, (const REAL[]){ 0, 0.5f, 1 }, 3)); OK(GdipGetPathGradientBlendCount(g, &n)); CHECK(n == 3); OK(GdipGetPathGradientBlend(g, fs, ps, 3)); OK(GdipSetPathGradientPresetBlend(g, three, ps, 3)); OK(GdipGetPathGradientPresetBlendCount(g, &n)); CHECK(n == 3); OK(GdipGetPathGradientPresetBlend(g, t3, ps, 3)); OK(GdipSetPathGradientSigmaBlend(g, 0.5f, 1)); OK(GdipSetPathGradientLinearBlend(g, 0.5f, 1));
    OK(GdipSetPathGradientFocusScales(g, 0.5f, 0.25f)); REAL r2; OK(GdipGetPathGradientFocusScales(g, &r, &r2)); CHECK(r == 0.5f && r2 == 0.25f); OK(GdipSetPathGradientWrapMode(g, WrapModeTile)); OK(GdipGetPathGradientWrapMode(g, &w)); CHECK(w == WrapModeTile); OK(GdipSetPathGradientGammaCorrection(g, TRUE)); OK(GdipGetPathGradientGammaCorrection(g, &y)); CHECK(y);
    OK(GdipResetPathGradientTransform(g)); OK(GdipSetPathGradientTransform(g, k)); OK(GdipTranslatePathGradientTransform(g, 1, 1, MatrixOrderAppend)); OK(GdipScalePathGradientTransform(g, 2, 2, MatrixOrderAppend)); OK(GdipRotatePathGradientTransform(g, 0, MatrixOrderAppend)); OK(GdipMultiplyPathGradientTransform(g, k, MatrixOrderAppend)); OK(GdipGetPathGradientTransform(g, m)); GdipGetMatrixElements(m, e); CHECK(e[4] == 23);
    GpPath *path = nullptr; OK(GdipCreatePath(FillModeAlternate, &path)); Status got = (Status)GdipGetPathGradientPath(g, path); CHECK(got == Ok || got == NotImplemented); GdipAddPathPolygon(path, v, 4); got = (Status)GdipSetPathGradientPath(g, path); CHECK(got == Ok || got == NotImplemented); GdipDeleteBrush(g); OK(GdipCreatePathGradientFromPath(path, &g)); GdipDeleteBrush(g); OK(GdipCreatePathGradientI(vi, 4, WrapModeTile, &g)); GdipDeleteBrush(g); GdipDeletePath(path);
    // Textures: a picture of four pixels, repeated.
    Canvas t(2, 2, 0xFFFF0000); GdipBitmapSetPixel(t.b, 1, 0, 0xFF00FF00); GdipBitmapSetPixel(t.b, 0, 1, 0xFF0000FF); GdipBitmapSetPixel(t.b, 1, 1, 0xFFFFFFFF); GpTexture *tx = nullptr;
    OK(GdipCreateTexture(t.b, WrapModeTile, &tx)); OK(GdipFillRectangle(z.g, tx, 0, 0, 30, 30)); SAME(z.at(4, 4), 0xFFFF0000); SAME(z.at(5, 4), 0xFF00FF00); SAME(z.at(4, 5), 0xFF0000FF); OK(GdipSetTextureWrapMode(tx, WrapModeTileFlipX)); OK(GdipGetTextureWrapMode(tx, &w)); CHECK(w == WrapModeTileFlipX); OK(GdipFillRectangle(z.g, tx, 0, 0, 30, 30)); SAME(z.at(2, 0), 0xFF00FF00); SAME(z.at(3, 0), 0xFFFF0000);
    OK(GdipResetTextureTransform(tx)); OK(GdipSetTextureTransform(tx, k)); OK(GdipTranslateTextureTransform(tx, 1, 1, MatrixOrderAppend)); OK(GdipScaleTextureTransform(tx, 2, 2, MatrixOrderAppend)); OK(GdipRotateTextureTransform(tx, 0, MatrixOrderAppend)); OK(GdipMultiplyTextureTransform(tx, k, MatrixOrderAppend)); OK(GdipGetTextureTransform(tx, m)); GdipGetMatrixElements(m, e); CHECK(e[4] == 23); GpImage *im = nullptr; OK(GdipGetTextureImage(tx, &im)); UINT wide = 0; OK(GdipGetImageWidth(im, &wide)); CHECK(wide == 2); GdipDisposeImage(im); GdipDeleteBrush(tx);
    OK(GdipCreateTexture2(t.b, WrapModeTile, 1, 0, 1, 1, &tx)); OK(GdipFillRectangle(z.g, tx, 0, 0, 5, 5)); SAME(z.at(3, 3), 0xFF00FF00); GdipDeleteBrush(tx); OK(GdipCreateTexture2I(t.b, WrapModeTile, 0, 1, 1, 1, &tx)); GdipDeleteBrush(tx); OK(GdipCreateTextureIA(t.b, nullptr, 0, 0, 2, 2, &tx)); GdipDeleteBrush(tx); OK(GdipCreateTextureIAI(t.b, nullptr, 0, 0, 2, 2, &tx)); GdipDeleteBrush(tx);
    GdipDeleteMatrix(m); GdipDeleteMatrix(k);
}
// Each function that draws, on a white canvas: how many pixels it should leave.
static void figures() {
    Canvas c(100, 100);
    GpPen *p = nullptr; OK(GdipCreatePen1(0xFF000000, 1, UnitWorld, &p)); GpBrush *b = solid(0xFF000000);
    Rect r;
#define DRAWS(call, n, by) do { c.clear(); OK(call); CLOSE(c.count(0xFFFFFFFF, &r), n, by); } while (0)
    PointF s[4] = { PointF(10, 10), PointF(50, 10), PointF(50, 50), PointF(10, 50) }; Point si[4] = { Point(10, 10), Point(50, 10), Point(50, 50), Point(10, 50) };
    DRAWS(GdipDrawLine(c.g, p, 10, 10, 20, 10), 11, 0); CHECK(r.Equals(Rect(10, 10, 11, 1))); DRAWS(GdipDrawLineI(c.g, p, 10, 10, 10, 20), 11, 0); DRAWS(GdipDrawLineI(c.g, p, 10, 10, 20, 20), 11, 0);
    DRAWS(GdipDrawLines(c.g, p, s, 4), 121, 0); DRAWS(GdipDrawLinesI(c.g, p, si, 4), 121, 0);
    DRAWS(GdipDrawPolygon(c.g, p, s, 4), 160, 0); DRAWS(GdipDrawPolygonI(c.g, p, si, 4), 160, 0);
    DRAWS(GdipDrawRectangle(c.g, p, 10, 10, 30, 20), 100, 0); CHECK(r.Equals(Rect(10, 10, 31, 21))); DRAWS(GdipDrawRectangleI(c.g, p, 10, 10, 30, 20), 100, 0);
    RectF q[2] = { RectF(0, 0, 10, 10), RectF(50, 50, 10, 10) }; Rect qi[2] = { Rect(0, 0, 10, 10), Rect(50, 50, 10, 10) }; DRAWS(GdipDrawRectangles(c.g, p, q, 2), 80, 0); DRAWS(GdipDrawRectanglesI(c.g, p, qi, 2), 80, 0);
    DRAWS(GdipDrawEllipse(c.g, p, 10, 10, 40, 40), 113, 12); CHECK(r.Equals(Rect(10, 10, 41, 41))); DRAWS(GdipDrawEllipseI(c.g, p, 10, 10, 40, 40), 113, 12);
    DRAWS(GdipDrawArc(c.g, p, 10, 10, 40, 40, 0, 90), 29, 5); CHECK(r.X >= 29 && r.Y >= 29); DRAWS(GdipDrawArcI(c.g, p, 10, 10, 40, 40, 0, 90), 29, 5); DRAWS(GdipDrawPie(c.g, p, 10, 10, 40, 40, 0, 90), 69, 6); DRAWS(GdipDrawPieI(c.g, p, 10, 10, 40, 40, 0, 90), 69, 6);
    DRAWS(GdipDrawBezier(c.g, p, 10, 10, 30, 10, 30, 50, 50, 50), 41, 14); DRAWS(GdipDrawBezierI(c.g, p, 10, 10, 30, 10, 30, 50, 50, 50), 41, 14); DRAWS(GdipDrawBeziers(c.g, p, s, 4), 45, 35); DRAWS(GdipDrawBeziersI(c.g, p, si, 4), 45, 35);
    DRAWS(GdipDrawCurve(c.g, p, s, 4), 121, 15); DRAWS(GdipDrawCurveI(c.g, p, si, 4), 121, 15); DRAWS(GdipDrawCurve2(c.g, p, s, 4, 0), 121, 0); DRAWS(GdipDrawCurve2I(c.g, p, si, 4, 0), 121, 0); DRAWS(GdipDrawCurve3(c.g, p, s, 4, 1, 1, 0), 41, 0); DRAWS(GdipDrawCurve3I(c.g, p, si, 4, 1, 1, 0), 41, 0);
    DRAWS(GdipDrawClosedCurve(c.g, p, s, 4), 150, 30); DRAWS(GdipDrawClosedCurveI(c.g, p, si, 4), 150, 30); DRAWS(GdipDrawClosedCurve2(c.g, p, s, 4, 0), 160, 0); DRAWS(GdipDrawClosedCurve2I(c.g, p, si, 4, 0), 160, 0);
    DRAWS(GdipFillRectangle(c.g, b, 10, 10, 30, 20), 600, 0); DRAWS(GdipFillRectangleI(c.g, b, 10, 10, 30, 20), 600, 0); DRAWS(GdipFillRectangles(c.g, b, q, 2), 200, 0); DRAWS(GdipFillRectanglesI(c.g, b, qi, 2), 200, 0);
    DRAWS(GdipFillPolygon(c.g, b, s, 4, FillModeAlternate), 1600, 0); DRAWS(GdipFillPolygonI(c.g, b, si, 4, FillModeAlternate), 1600, 0); DRAWS(GdipFillPolygon2(c.g, b, s, 4), 1600, 0); DRAWS(GdipFillPolygon2I(c.g, b, si, 4), 1600, 0);
    DRAWS(GdipFillEllipse(c.g, b, 10, 10, 40, 40), 1256, 25); DRAWS(GdipFillEllipseI(c.g, b, 10, 10, 40, 40), 1256, 25); DRAWS(GdipFillPie(c.g, b, 10, 10, 40, 40, 0, 90), 328, 6); DRAWS(GdipFillPieI(c.g, b, 10, 10, 40, 40, 0, 90), 328, 6);
    DRAWS(GdipFillClosedCurve(c.g, b, s, 4), 2165, 12); DRAWS(GdipFillClosedCurveI(c.g, b, si, 4), 2165, 12); DRAWS(GdipFillClosedCurve2(c.g, b, s, 4, 0, FillModeAlternate), 1600, 0); DRAWS(GdipFillClosedCurve2I(c.g, b, si, 4, 0, FillModeWinding), 1600, 0);
    GpPath *h = nullptr; GdipCreatePath(FillModeAlternate, &h); GdipAddPathRectangle(h, 10, 10, 30, 30); GdipAddPathRectangle(h, 20, 20, 10, 10); DRAWS(GdipFillPath(c.g, b, h), 800, 0); DRAWS(GdipDrawPath(c.g, p, h), 160, 0); GdipSetPathFillMode(h, FillModeWinding); DRAWS(GdipFillPath(c.g, b, h), 900, 0); GdipDeletePath(h);
    // Wide ones: a line is as thick as its pen, its caps go beyond its ends.
    GdipSetPenWidth(p, 10); DRAWS(GdipDrawLine(c.g, p, 20, 50, 60, 50), 400, 10); CHECK(r.Height == 10); GdipSetPenStartCap(p, LineCapSquare); GdipSetPenEndCap(p, LineCapSquare); DRAWS(GdipDrawLine(c.g, p, 20, 50, 60, 50), 500, 10); GdipSetPenEndCap(p, LineCapRound); GdipSetPenStartCap(p, LineCapFlat); DRAWS(GdipDrawLine(c.g, p, 20, 50, 60, 50), 439, 12); GdipSetPenEndCap(p, LineCapTriangle); DRAWS(GdipDrawLine(c.g, p, 20, 50, 60, 50), 425, 12); GdipSetPenEndCap(p, LineCapFlat);
    DRAWS(GdipDrawRectangle(c.g, p, 20, 20, 40, 40), 1600, 0); CHECK(r.Equals(Rect(15, 15, 50, 50))); GdipSetPenMode(p, PenAlignmentInset); DRAWS(GdipDrawRectangle(c.g, p, 20, 20, 40, 40), 1200, 0); CHECK(r.Equals(Rect(20, 20, 40, 40))); GdipSetPenMode(p, PenAlignmentCenter);
    GdipSetPenLineJoin(p, LineJoinBevel); DRAWS(GdipDrawRectangle(c.g, p, 20, 20, 40, 40), 1550, 12); GdipSetPenLineJoin(p, LineJoinRound); DRAWS(GdipDrawRectangle(c.g, p, 20, 20, 40, 40), 1579, 12); GdipSetPenLineJoin(p, LineJoinMiter);
    GdipSetPenDashStyle(p, DashStyleDot); DRAWS(GdipDrawLine(c.g, p, 10, 50, 90, 50), 400, 10); SAME(c.at(15, 50), 0xFF000000); SAME(c.at(25, 50), 0xFFFFFFFF); GdipSetPenDashOffset(p, 1); DRAWS(GdipDrawLine(c.g, p, 10, 50, 90, 50), 400, 10); SAME(c.at(15, 50), 0xFFFFFFFF); GdipSetPenDashStyle(p, DashStyleSolid);
    REAL lines[4] = { 0, 0.2f, 0.8f, 1 }; GdipSetPenCompoundArray(p, lines, 4); DRAWS(GdipDrawLine(c.g, p, 10, 50, 90, 50), 320, 10); SAME(c.at(50, 50), 0xFFFFFFFF); SAME(c.at(50, 45), 0xFF000000);
    c.clear(); IS(GdipDrawLines(c.g, p, s, 1), InvalidParameter); IS(GdipFillPolygon(c.g, b, nullptr, 3, FillModeAlternate), InvalidParameter); IS(GdipDrawLine(c.g, nullptr, 0, 0, 1, 1), InvalidParameter);
    GdipDeletePen(p); GdipDeleteBrush(b);
}
// A picture of all of it to look at.
static void picture() {
    Canvas c(640, 480);
    OK(GdipSetSmoothingMode(c.g, SmoothingModeAntiAlias));
    for (int i = 0; i < 53; i++) { GpHatch *h = nullptr; OK(GdipCreateHatchBrush((GpHatchStyle)i, 0xFF000080, 0xFFFFFFE0, &h)); OK(GdipFillRectangleI(c.g, h, 5 + i % 18 * 35, 5 + i / 18 * 35, 30, 30)); GdipDeleteBrush(h); }
    GpPen *p = nullptr; OK(GdipCreatePen1(0xFF008000, 8, UnitWorld, &p));
    static const GpLineCap caps[] = { LineCapFlat, LineCapSquare, LineCapRound, LineCapTriangle, LineCapSquareAnchor, LineCapRoundAnchor, LineCapDiamondAnchor, LineCapArrowAnchor };
    for (int i = 0; i < 8; i++) { GdipSetPenEndCap(p, caps[i]); GdipSetPenStartCap(p, caps[7 - i]); OK(GdipDrawLine(c.g, p, 30, 125 + i * 20, 130, 125 + i * 20)); }
    GdipSetPenStartCap(p, LineCapFlat); GdipSetPenEndCap(p, LineCapFlat); GdipSetPenWidth(p, 5);
    for (int i = 0; i < 5; i++) { GdipSetPenDashStyle(p, (GpDashStyle)i); GdipSetPenDashCap197819(p, i & 1 ? DashCapRound : DashCapTriangle); OK(GdipDrawLine(c.g, p, 160, 125 + i * 12, 300, 125 + i * 12)); }
    GdipSetPenDashStyle(p, DashStyleSolid); GdipSetPenWidth(p, 14);
    static const GpLineJoin joins[] = { LineJoinMiter, LineJoinBevel, LineJoinRound, LineJoinMiterClipped };
    for (int i = 0; i < 4; i++) { PointF v[3] = { PointF(165 + i * 38.f, 255), PointF(178 + i * 38.f, 210), PointF(190 + i * 38.f, 255) }; GdipSetPenLineJoin(p, joins[i]); OK(GdipDrawLines(c.g, p, v, 3)); }
    GpAdjustableArrowCap *a = nullptr; OK(GdipCreateAdjustableArrowCap(4, 4, TRUE, &a)); GdipSetPenWidth(p, 4); GdipSetPenCustomEndCap(p, (GpCustomLineCap *)a); OK(GdipDrawBezier(c.g, p, 330, 130, 400, 100, 340, 260, 420, 230)); GdipDeleteCustomLineCap((GpCustomLineCap *)a);
    REAL lines[4] = { 0, 0.3f, 0.6f, 1 }; GdipSetPenEndCap(p, LineCapFlat); GdipSetPenWidth(p, 16); GdipSetPenCompoundArray(p, lines, 4); OK(GdipDrawEllipse(c.g, p, 450, 130, 100, 100));
    RectF r(10, 300, 120, 80); GpLineGradient *l = nullptr; OK(GdipCreateLineBrushFromRectWithAngle(&r, 0xFFFF0000, 0xFF0000FF, 45, TRUE, WrapModeTile, &l)); OK(GdipFillRectangle(c.g, l, r.X, r.Y, r.Width, r.Height)); ARGB rainbow[4] = { 0xFFFF0000, 0xFFFFFF00, 0xFF00FF00, 0xFF0000FF }; REAL at[4] = { 0, 0.33f, 0.66f, 1 }; GdipSetLinePresetBlend(l, rainbow, at, 4); OK(GdipFillEllipse(c.g, l, 10, 390, 120, 80)); GdipDeleteBrush(l);
    PointF star[10]; double x = 0, y = -1; for (int i = 0; i < 10; i++) { double k = i & 1 ? 35 : 80, u = x; star[i] = PointF(REAL(230 + k * x), REAL(385 + k * y)); x = u * 0.809017 - y * 0.587785; y = u * 0.587785 + y * 0.809017; }
    GpPathGradient *g = nullptr; OK(GdipCreatePathGradient(star, 10, WrapModeClamp, &g)); GdipSetPathGradientCenterColor(g, 0xFFFFFFFF); INT n = 4; GdipSetPathGradientSurroundColorsWithCount(g, rainbow, &n); OK(GdipFillPolygon(c.g, g, star, 10, FillModeAlternate)); GdipDeleteBrush(g);
    GpPath *e = nullptr; GdipCreatePath(FillModeAlternate, &e); GdipAddPathEllipse(e, 330, 310, 140, 140); OK(GdipCreatePathGradientFromPath(e, &g)); GdipSetPathGradientCenterColor(g, 0xFFFFFF00); ARGB dark = 0xFF400000; n = 1; GdipSetPathGradientSurroundColorsWithCount(g, &dark, &n); GdipSetPathGradientFocusScales(g, 0.4f, 0.4f); OK(GdipFillPath(c.g, g, e)); GdipDeleteBrush(g); GdipDeletePath(e);
    Canvas t(16, 16, 0xFFFFC0C0); GpBrush *b = solid(0xFF800000); GdipFillEllipse(t.g, b, 2, 2, 11, 11); GpTexture *f = nullptr; OK(GdipCreateTexture(t.b, WrapModeTileFlipXY, &f)); GdipRotateTextureTransform(f, 30, MatrixOrderAppend); GdipSetInterpolationMode(c.g, InterpolationModeHighQualityBicubic); OK(GdipFillRectangle(c.g, f, 490, 310, 140, 140)); GdipDeleteBrush(f); GdipDeleteBrush(b);
    GdipDeletePen(p);
    save(c.b, L"paint.png");
}
int main() {
    { Started s; pens(); brushes(); figures(); picture(); }
    return done("paint");
}
