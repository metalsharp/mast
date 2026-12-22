// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Matrices, paths with their iterators, and regions.
#include "test.h"

static void matrices() {
    GpMatrix *m = nullptr, *n = nullptr;
    REAL e[6];
    BOOL b;
#define ELEMENTS(m, ...) do { OK(GdipGetMatrixElements(m, e)); const double w_[] = { __VA_ARGS__ }; for (int i_ = 0; i_ < 6; i_++) if (std::fabs(e[i_] - w_[i_]) > 1e-4) { printf("  line %d: element %d is %g, not %g\n", __LINE__, i_, e[i_], w_[i_]); failures++; } } while (0)
    OK(GdipCreateMatrix(&m)); OK(GdipIsMatrixIdentity(m, &b)); CHECK(b);
    OK(GdipTranslateMatrix(m, 1, 2, MatrixOrderAppend)); OK(GdipScaleMatrix(m, 3, 4, MatrixOrderAppend)); ELEMENTS(m, 3, 0, 0, 4, 3, 8);
    OK(GdipShearMatrix(m, 1, 0, MatrixOrderPrepend)); ELEMENTS(m, 3, 0, 3, 4, 3, 8);
    OK(GdipCloneMatrix(m, &n)); OK(GdipIsMatrixEqual(m, n, &b)); CHECK(b);
    OK(GdipInvertMatrix(n)); OK(GdipMultiplyMatrix(n, m, MatrixOrderAppend)); ELEMENTS(n, 1, 0, 0, 1, 0, 0);
    OK(GdipIsMatrixEqual(m, n, &b)); CHECK(!b);
    OK(GdipSetMatrixElements(n, 1, 2, 2, 4, 0, 0)); OK(GdipIsMatrixInvertible(n, &b)); CHECK(!b); IS(GdipInvertMatrix(n), InvalidParameter);
    PointF p(1, 1); OK(GdipTransformMatrixPoints(m, &p, 1)); CLOSE(p.X, 9, 1e-4); CLOSE(p.Y, 12, 1e-4);
    p = PointF(1, 1); OK(GdipVectorTransformMatrixPoints(m, &p, 1)); CLOSE(p.X, 6, 1e-4); CLOSE(p.Y, 4, 1e-4);
    Point i(1, 1); OK(GdipTransformMatrixPointsI(m, &i, 1)); CHECK(i.X == 9 && i.Y == 12); i = Point(1, 1); OK(GdipVectorTransformMatrixPointsI(m, &i, 1)); CHECK(i.X == 6 && i.Y == 4);
    GdipDeleteMatrix(n);
    RectF r(0, 0, 2, 2); PointF to[3] = { PointF(10, 10), PointF(14, 10), PointF(10, 16) };
    OK(GdipCreateMatrix3(&r, to, &n)); ELEMENTS(n, 2, 0, 0, 3, 10, 10); GdipDeleteMatrix(n);
    Rect ri(0, 0, 2, 2); Point toi[3] = { Point(10, 10), Point(14, 10), Point(10, 16) };
    OK(GdipCreateMatrix3I(&ri, toi, &n)); ELEMENTS(n, 2, 0, 0, 3, 10, 10);
    OK(GdipRotateMatrix(n, 90, MatrixOrderPrepend)); ELEMENTS(n, 0, 3, -2, 0, 10, 10);
    GdipDeleteMatrix(n); GdipDeleteMatrix(m);
}
static INT points_of(GpPath *p) { INT n = -1; OK(GdipGetPointCount(p, &n)); return n; }
static void paths() {
    GpPath *p = nullptr, *q = nullptr;
    OK(GdipCreatePath(FillModeAlternate, &p));
    GpFillMode f; OK(GdipSetPathFillMode(p, FillModeWinding)); OK(GdipGetPathFillMode(p, &f)); CHECK(f == FillModeWinding); OK(GdipSetPathFillMode(p, FillModeAlternate));
    PointF last; 
    CHECK(points_of(p) == 0);
    OK(GdipAddPathLine(p, 0, 0, 10, 0)); OK(GdipAddPathLineI(p, 10, 0, 10, 10)); CHECK(points_of(p) == 3);
    OK(GdipAddPathLineI(p, 20, 20, 30, 20)); CHECK(points_of(p) == 5);
    OK(GdipClosePathFigure(p));
    OK(GdipAddPathRectangle(p, 5, 5, 10, 10)); CHECK(points_of(p) == 9);
    BYTE t[64]; PointF v[64]; Point vi[64];
    OK(GdipGetPathTypes(p, t, 9)); static const BYTE want[] = { 0, 1, 1, 1, 0x81, 0, 1, 1, 0x81 }; CHECK(!memcmp(t, want, 9));
    OK(GdipGetPathPoints(p, v, 9)); CHECK(v[4].Equals(PointF(30, 20)) && v[8].Equals(PointF(5, 15))); OK(GdipGetPathPointsI(p, vi, 9)); CHECK(vi[7].Equals(Point(15, 15)));
    IS(GdipGetPathPoints(p, v, 3), InsufficientBuffer);
    PathData d; d.Count = 9; d.Points = (PointF *)GdipAlloc(9 * sizeof(PointF)); d.Types = (BYTE *)GdipAlloc(9); OK(GdipGetPathData(p, (GpPathData *)&d)); CHECK(d.Count == 9 && d.Types[4] == 0x81);
    OK(GdipGetPathLastPoint(p, &last)); CHECK(last.Equals(PointF(5, 15)));
    RectF r; Rect ri; OK(GdipGetPathWorldBounds(p, &r, nullptr, nullptr)); CHECK(r.Equals(RectF(0, 0, 30, 20))); OK(GdipGetPathWorldBoundsI(p, &ri, nullptr, nullptr)); CHECK(ri.Equals(Rect(0, 0, 30, 20)));
    OK(GdipClonePath(p, &q)); CHECK(points_of(q) == 9); OK(GdipResetPath(q)); CHECK(points_of(q) == 0);
    // Every way to add.
    OK(GdipAddPathArc(q, 0, 0, 100, 100, 0, 90)); CHECK(points_of(q) == 4); OK(GdipGetPathPoints(q, v, 4)); CLOSE(v[0].X, 100, 1e-3); CLOSE(v[3].Y, 100, 1e-3); CLOSE(v[1].Y, 50 + 50 * 0.552285, 1e-2);
    OK(GdipAddPathArcI(q, 0, 0, 100, 100, 90, 180)); CHECK(points_of(q) == 10);
    OK(GdipResetPath(q)); OK(GdipAddPathEllipse(q, 0, 0, 20, 10)); CHECK(points_of(q) == 13); OK(GdipAddPathEllipseI(q, 0, 0, 20, 10)); CHECK(points_of(q) == 26);
    OK(GdipResetPath(q)); OK(GdipAddPathPie(q, 0, 0, 20, 20, 0, 90)); CHECK(points_of(q) == 5); OK(GdipAddPathPieI(q, 0, 0, 20, 20, 0, 90)); CHECK(points_of(q) == 10);
    OK(GdipResetPath(q)); OK(GdipAddPathBezier(q, 0, 0, 1, 1, 2, 2, 3, 3)); OK(GdipAddPathBezierI(q, 3, 3, 4, 4, 5, 5, 6, 6)); CHECK(points_of(q) == 7);
    PointF s[4] = { PointF(0, 0), PointF(10, 0), PointF(10, 10), PointF(0, 10) }; Point si[4] = { Point(0, 0), Point(10, 0), Point(10, 10), Point(0, 10) };
    OK(GdipResetPath(q)); OK(GdipAddPathBeziers(q, s, 4)); OK(GdipStartPathFigure(q)); OK(GdipAddPathBeziersI(q, si, 4)); CHECK(points_of(q) == 8); IS(GdipAddPathBeziers(q, s, 3), InvalidParameter);
    OK(GdipResetPath(q)); OK(GdipAddPathLine2(q, s, 4)); OK(GdipStartPathFigure(q)); OK(GdipAddPathLine2I(q, si, 4)); CHECK(points_of(q) == 8);
    OK(GdipResetPath(q)); OK(GdipAddPathPolygon(q, s, 4)); OK(GdipAddPathPolygonI(q, si, 4)); CHECK(points_of(q) == 8);
    OK(GdipResetPath(q)); OK(GdipAddPathCurve(q, s, 4)); CHECK(points_of(q) == 10); OK(GdipGetPathPoints(q, v, 10)); CLOSE(v[4].X, 10 + 10 / 6.0, 1e-2);
    OK(GdipResetPath(q)); OK(GdipAddPathCurveI(q, si, 4)); OK(GdipStartPathFigure(q)); OK(GdipAddPathCurve2(q, s, 4, 0)); OK(GdipStartPathFigure(q)); OK(GdipAddPathCurve2I(q, si, 4, 1)); CHECK(points_of(q) == 30);
    OK(GdipResetPath(q)); OK(GdipAddPathCurve3(q, s, 4, 1, 1, 0.5f)); CHECK(points_of(q) == 4); OK(GdipStartPathFigure(q)); OK(GdipAddPathCurve3I(q, si, 4, 0, 2, 0.5f)); CHECK(points_of(q) == 11);
    OK(GdipResetPath(q)); OK(GdipAddPathClosedCurve(q, s, 4)); CHECK(points_of(q) == 13); OK(GdipAddPathClosedCurveI(q, si, 4)); OK(GdipAddPathClosedCurve2(q, s, 4, 0.2f)); OK(GdipAddPathClosedCurve2I(q, si, 4, 0.2f)); CHECK(points_of(q) == 52);
    RectF rs[2] = { RectF(0, 0, 5, 5), RectF(10, 10, 5, 5) }; Rect rsi[2] = { Rect(0, 0, 5, 5), Rect(10, 10, 5, 5) };
    OK(GdipResetPath(q)); OK(GdipAddPathRectangles(q, rs, 2)); OK(GdipAddPathRectanglesI(q, rsi, 2)); OK(GdipAddPathRectangleI(q, 0, 0, 5, 5)); CHECK(points_of(q) == 20);
    OK(GdipResetPath(q)); OK(GdipAddPathLine(q, 0, 0, 1, 1)); OK(GdipAddPathPath(q, p, TRUE)); CHECK(points_of(q) == 11); OK(GdipGetPathTypes(q, t, 11)); CHECK(t[2] == 1);
    OK(GdipClosePathFigures(q)); OK(GdipClearPathMarkers(q)); 
    // Flat, turned round, moved.
    OK(GdipResetPath(q)); OK(GdipAddPathEllipse(q, 0, 0, 100, 100)); OK(GdipFlattenPath(q, nullptr, 0.25f)); { INT n = points_of(q); CHECK(n > 16 && n < 200); BYTE *all = new BYTE[n]; OK(GdipGetPathTypes(q, all, n)); for (INT i = 0; i < n; i++) CHECK((all[i] & 7) != 3); delete[] all; }
    OK(GdipResetPath(q)); OK(GdipAddPathLine2(q, s, 4)); OK(GdipReversePath(q)); OK(GdipGetPathPoints(q, v, 4)); CHECK(v[0].Equals(PointF(0, 10)) && v[3].Equals(PointF(0, 0)));
    GpMatrix *m = nullptr; OK(GdipCreateMatrix2(2, 0, 0, 2, 1, 1, &m)); OK(GdipTransformPath(q, m)); OK(GdipGetPathPoints(q, v, 4)); CHECK(v[0].Equals(PointF(1, 21)));
    // As wide as a pen, and its outline.
    GpPen *pen = nullptr; OK(GdipCreatePen1(0xFF000000, 10, UnitWorld, &pen));
    OK(GdipResetPath(q)); OK(GdipAddPathLine(q, 0, 0, 100, 0)); OK(GdipWidenPath(q, pen, nullptr, 0.25f)); OK(GdipGetPathWorldBounds(q, &r, nullptr, nullptr)); CLOSE(r.Y, -5, 0.01); CLOSE(r.Height, 10, 0.01); CLOSE(r.Width, 100, 0.01);
    OK(GdipResetPath(q)); OK(GdipAddPathLine(q, 0, 0, 100, 0)); OK(GdipGetPathWorldBounds(q, &r, nullptr, pen)); CHECK(r.X <= 0 && r.Y <= -5 && r.GetRight() >= 100 && r.GetBottom() >= 5);
    OK(GdipResetPath(q)); OK(GdipSetPathFillMode(q, FillModeWinding)); OK(GdipAddPathRectangle(q, 0, 0, 20, 20)); OK(GdipAddPathRectangle(q, 10, 10, 20, 20)); OK(GdipWindingModeOutline(q, nullptr, 0.25f)); CHECK(points_of(q) == 8);
    OK(GdipResetPath(q)); OK(GdipAddPathRectangle(q, 0, 0, 10, 10)); PointF warp[4] = { PointF(0, 0), PointF(20, 0), PointF(5, 10), PointF(15, 10) }; RectF box(0, 0, 10, 10);
    OK(GdipWarpPath(q, nullptr, warp, 4, 0, 0, 10, 10, WarpModePerspective, 0.25f)); OK(GdipGetPathWorldBounds(q, &r, nullptr, nullptr)); CLOSE(r.Width, 20, 0.01); CLOSE(r.Height, 10, 0.01);
    OK(GdipResetPath(q)); OK(GdipAddPathRectangle(q, 0, 0, 10, 10)); OK(GdipWarpPath(q, nullptr, warp, 3, 0, 0, 10, 10, WarpModeBilinear, 0.25f)); OK(GdipGetPathLastPoint(q, &last)); CLOSE(last.X, 5, 0.01);
    // Points inside, and on its line.
    BOOL b; Canvas c(100, 100);
    OK(GdipResetPath(q)); OK(GdipAddPathEllipse(q, 0, 0, 50, 50)); OK(GdipIsVisiblePathPoint(q, 25, 25, nullptr, &b)); CHECK(b); OK(GdipIsVisiblePathPointI(q, 1, 1, c.g, &b)); CHECK(!b);
    OK(GdipIsOutlineVisiblePathPoint(q, 2, 25, pen, nullptr, &b)); CHECK(b); OK(GdipIsOutlineVisiblePathPointI(q, 25, 25, pen, c.g, &b)); CHECK(!b);
    GpPath *e = nullptr; OK(GdipIsVisiblePathPoint(q, 100, 100, c.g, &b)); CHECK(!b);
    BYTE types[3] = { 0, 1, 0x81 }; OK(GdipCreatePath2(s, types, 3, FillModeAlternate, &e)); CHECK(points_of(e) == 3); GdipDeletePath(e); OK(GdipCreatePath2I(si, types, 3, FillModeWinding, &e)); CHECK(points_of(e) == 3); GdipDeletePath(e);
    GdipDeletePen(pen); GdipDeleteMatrix(m); GdipDeletePath(q); GdipDeletePath(p);
}
static void iterators() {
    GpPath *p = nullptr, *q = nullptr;
    OK(GdipCreatePath(FillModeAlternate, &p)); OK(GdipCreatePath(FillModeAlternate, &q));
    OK(GdipAddPathLine(p, 0, 0, 1, 1)); OK(GdipSetPathMarker(p)); OK(GdipAddPathEllipse(p, 0, 0, 10, 10)); OK(GdipSetPathMarker(p)); OK(GdipAddPathRectangle(p, 0, 0, 5, 5));
    GpPathIterator *i = nullptr; OK(GdipCreatePathIter(&i, p));
    INT n, s, e; BOOL b; BYTE t;
    OK(GdipPathIterGetCount(i, &n)); CHECK(n == 19); OK(GdipPathIterGetSubpathCount(i, &n)); CHECK(n == 3); OK(GdipPathIterHasCurve(i, &b)); CHECK(b); OK(GdipPathIterIsValid(i, &b)); CHECK(b);
    OK(GdipPathIterNextSubpath(i, &n, &s, &e, &b)); CHECK(n == 2 && s == 0 && e == 1 && !b);
    OK(GdipPathIterNextSubpath(i, &n, &s, &e, &b)); CHECK(n == 13 && s == 2 && e == 14 && b);
    OK(GdipPathIterNextPathType(i, &n, &t, &s, &e)); CHECK(n == 13 && t == 3 && s == 2 && e == 14);
    OK(GdipPathIterNextSubpathPath(i, &n, q, &b)); CHECK(n == 4 && b && points_of(q) == 4);
    OK(GdipPathIterNextSubpath(i, &n, &s, &e, &b)); CHECK(n == 0);
    OK(GdipPathIterRewind(i));
    OK(GdipPathIterNextMarker(i, &n, &s, &e)); CHECK(n == 2 && s == 0 && e == 1); OK(GdipPathIterNextMarkerPath(i, &n, q)); CHECK(n == 13 && points_of(q) == 13);
    OK(GdipPathIterRewind(i));
    PointF v[19]; BYTE ts[19]; OK(GdipPathIterEnumerate(i, &n, v, ts, 19)); CHECK(n == 19 && ts[1] == 0x21);
    OK(GdipPathIterCopyData(i, &n, v, ts, 2, 14)); CHECK(n == 13 && ts[0] == 0 && v[0].X == 10);
    GdipDeletePathIter(i); GdipDeletePath(q); GdipDeletePath(p);
}
static void regions() {
    Canvas c(100, 100);
    GpRegion *r = nullptr, *q = nullptr;
    BOOL b; RectF f; Rect fi; UINT n;
    OK(GdipCreateRegion(&r)); OK(GdipIsInfiniteRegion(r, c.g, &b)); CHECK(b); OK(GdipSetEmpty(r)); OK(GdipIsEmptyRegion(r, c.g, &b)); CHECK(b); OK(GdipSetInfinite(r)); OK(GdipIsInfiniteRegion(r, c.g, &b)); CHECK(b);
    RectF a(10, 10, 20, 20); Rect ai(20, 20, 20, 20);
    OK(GdipCombineRegionRect(r, &a, CombineModeIntersect)); OK(GdipCombineRegionRectI(r, &ai, CombineModeXor));
    GpMatrix *m = nullptr; OK(GdipCreateMatrix(&m)); OK(GdipGetRegionScansCount(r, &n, m)); CHECK(n == 4); std::vector<RectF> v(n); OK(GdipGetRegionScans(r, v.data(), (INT *)&n, m)); double area = 0; for (auto &x : v) area += x.Width * x.Height; CLOSE(area, 600, 0);
    std::vector<Rect> vi(n); OK(GdipGetRegionScansI(r, vi.data(), (INT *)&n, m));
    OK(GdipGetRegionBounds(r, c.g, &f)); CHECK(f.Equals(RectF(10, 10, 30, 30))); OK(GdipGetRegionBoundsI(r, c.g, &fi)); CHECK(fi.Equals(Rect(10, 10, 30, 30)));
    OK(GdipIsVisibleRegionPoint(r, 25, 25, c.g, &b)); CHECK(!b); OK(GdipIsVisibleRegionPointI(r, 15, 15, nullptr, &b)); CHECK(b); OK(GdipIsVisibleRegionRect(r, 21, 21, 5, 5, c.g, &b)); CHECK(!b); OK(GdipIsVisibleRegionRectI(r, 21, 21, 15, 15, c.g, &b)); CHECK(b);
    // Its data makes it again.
    UINT size = 0, got = 0; OK(GdipGetRegionDataSize(r, &size)); CHECK(size >= 12); std::vector<BYTE> data(size); OK(GdipGetRegionData(r, data.data(), size, &got)); SAME(got, size); SAME(*(UINT *)&data[0], size - 8);
    OK(GdipCreateRegionRgnData(data.data(), (INT)size, &q)); OK(GdipIsEqualRegion(r, q, c.g, &b)); CHECK(b); data[8] ^= 0x55; GpRegion *bad = nullptr; CHECK(GdipCreateRegionRgnData(data.data(), 10, &bad) != Ok);
    OK(GdipTranslateRegion(q, 1, 0)); OK(GdipIsEqualRegion(r, q, c.g, &b)); CHECK(!b); OK(GdipTranslateRegionI(q, -1, 0)); OK(GdipIsEqualRegion(r, q, c.g, &b)); CHECK(b);
    OK(GdipScaleMatrix(m, 2, 2, MatrixOrderAppend)); OK(GdipTransformRegion(q, m)); OK(GdipGetRegionBounds(q, c.g, &f)); CHECK(f.Equals(RectF(20, 20, 60, 60)));
    GdipDeleteRegion(q); OK(GdipCloneRegion(r, &q)); OK(GdipCombineRegionRegion(q, r, CombineModeExclude)); OK(GdipIsEmptyRegion(q, c.g, &b)); CHECK(b); GdipDeleteRegion(q);
    GpPath *p = nullptr; OK(GdipCreatePath(FillModeAlternate, &p)); OK(GdipAddPathEllipse(p, 0, 0, 40, 40)); OK(GdipCreateRegionPath(p, &q)); OK(GdipCombineRegionPath(q, p, CombineModeUnion));
    GpBrush *red = solid(0xFFFF0000); OK(GdipFillRegion(c.g, red, q)); CLOSE(c.count(0xFFFFFFFF), 1256, 10);
    HRGN h = nullptr; OK(GdipGetRegionHRgn(r, c.g, &h)); CHECK(h); GpRegion *z = nullptr; OK(GdipCreateRegionHrgn(h, &z)); OK(GdipIsEqualRegion(r, z, c.g, &b)); CHECK(b); GdipDeleteRegion(z); DeleteObject(h);
    OK(GdipCreateRegionRect(&a, &z)); OK(GdipCombineRegionRect(z, &a, CombineModeComplement)); OK(GdipIsEmptyRegion(z, c.g, &b)); CHECK(b); GdipDeleteRegion(z);
    GdipDeleteBrush(red); GdipDeletePath(p); GdipDeleteRegion(q); GdipDeleteRegion(r); GdipDeleteMatrix(m);
}
int main() {
    { Started s; matrices(); paths(); iterators(); regions(); }
    return done("shapes");
}
