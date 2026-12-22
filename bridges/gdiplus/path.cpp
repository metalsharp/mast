// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The flat API's matrices, paths and path iterators.
#include "gdiplus.hpp"

GDIP(GdipCreateMatrix, mbi::out<Matrix *> out) { NEED(out); *out = new Matrix; return Ok; }
GDIP(GdipCreateMatrix2, REAL a, REAL b, REAL c, REAL d, REAL e, REAL f, mbi::out<Matrix *> out) { NEED(out); *out = new Matrix; (*out)->m = { a, b, c, d, e, f }; return Ok; }
static Status matrix_to(const RectF &r, const PointF *p, Matrix **out) {
    NEED(p && out && r.Width != 0 && r.Height != 0);
    double a = (double(p[1].X) - p[0].X) / r.Width, b = (double(p[1].Y) - p[0].Y) / r.Width, c = (double(p[2].X) - p[0].X) / r.Height, d = (double(p[2].Y) - p[0].Y) / r.Height;
    *out = new Matrix;
    (*out)->m = { a, b, c, d, p[0].X - a * r.X - c * r.Y, p[0].Y - b * r.X - d * r.Y };
    return Ok;
}
GDIP(GdipCreateMatrix3, const RectF *r, const PointF *p, mbi::out<Matrix *> out) { NEED(r); return matrix_to(*r, p, out); }
GDIP(GdipCreateMatrix3I, const RectI *r, const PointI *p, mbi::out<Matrix *> out) { NEED(r && p); return matrix_to(real(*r), real(p, 3).data(), out); }
GDIP(GdipCloneMatrix, Matrix *m, mbi::out<Matrix *> out) { NEED(good(m) && out); *out = new Matrix(*m); return Ok; }
GDIP(GdipDeleteMatrix, Matrix *m) { NEED(good(m)); m->tag = 0; delete m; return Ok; }
GDIP(GdipSetMatrixElements, Matrix *m, REAL a, REAL b, REAL c, REAL d, REAL e, REAL f) { NEED(good(m)); m->m = { a, b, c, d, e, f }; return Ok; }
GDIP(GdipMultiplyMatrix, Matrix *m, Matrix *o, INT order) { NEED(good(m) && good(o)); put(m->m, Xform(o->m), order); return Ok; }
GDIP(GdipTranslateMatrix, Matrix *m, REAL x, REAL y, INT order) { NEED(good(m)); put(m->m, moved(x, y), order); return Ok; }
GDIP(GdipScaleMatrix, Matrix *m, REAL x, REAL y, INT order) { NEED(good(m)); put(m->m, scaled(x, y), order); return Ok; }
GDIP(GdipRotateMatrix, Matrix *m, REAL angle, INT order) { NEED(good(m)); put(m->m, turned(angle), order); return Ok; }
GDIP(GdipShearMatrix, Matrix *m, REAL x, REAL y, INT order) { NEED(good(m)); put(m->m, { 1, y, x, 1, 0, 0 }, order); return Ok; }
GDIP(GdipInvertMatrix, Matrix *m) { NEED(good(m) && m->m.invertible()); m->m = m->m.inverse(); return Ok; }
static Status transform(Matrix *m, PointF *p, INT n, bool vectors) {
    NEED(good(m) && p && n > 0);
    for (INT i = 0; i < n; i++) p[i] = pf(vectors ? m->m.vector(pt(p[i])) : m->m(pt(p[i])));
    return Ok;
}
static Status transform(Matrix *m, PointI *p, INT n, bool vectors) {
    NEED(good(m) && p && n > 0);
    for (INT i = 0; i < n; i++) { Pt q{ double(p[i].X), double(p[i].Y) }; auto r = pf(vectors ? m->m.vector(q) : m->m(q)); p[i] = { whole(r.X), whole(r.Y) }; }
    return Ok;
}
GDIP(GdipTransformMatrixPoints, Matrix *m, PointF *p, INT n) { return transform(m, p, n, false); }
GDIP(GdipTransformMatrixPointsI, Matrix *m, PointI *p, INT n) { return transform(m, p, n, false); }
GDIP(GdipVectorTransformMatrixPoints, Matrix *m, PointF *p, INT n) { return transform(m, p, n, true); }
GDIP(GdipVectorTransformMatrixPointsI, Matrix *m, PointI *p, INT n) { return transform(m, p, n, true); }
GDIP(GdipGetMatrixElements, Matrix *m, REAL *out) { NEED(good(m) && out); int i = 0; for (double v : { m->m.a, m->m.b, m->m.c, m->m.d, m->m.e, m->m.f }) out[i++] = REAL(v); return Ok; }
GDIP(GdipIsMatrixInvertible, Matrix *m, BOOL *out) { NEED(good(m) && out); *out = m->m.invertible(); return Ok; }
static bool same(const Xform &a, const Xform &b) { return REAL(a.a) == REAL(b.a) && REAL(a.b) == REAL(b.b) && REAL(a.c) == REAL(b.c) && REAL(a.d) == REAL(b.d) && REAL(a.e) == REAL(b.e) && REAL(a.f) == REAL(b.f); }
GDIP(GdipIsMatrixIdentity, Matrix *m, BOOL *out) { NEED(good(m) && out); *out = same(m->m, {}); return Ok; }
GDIP(GdipIsMatrixEqual, Matrix *m, Matrix *o, BOOL *out) { NEED(good(m) && good(o) && out); *out = same(m->m, o->m); return Ok; }

GDIP(GdipCreatePath, INT mode, mbi::out<Path *> out) { NEED(out && (mode == 0 || mode == 1)); *out = new Path; (*out)->fill = mode; return Ok; }
static Status path_from(const PointF *p, const BYTE *types, INT n, INT mode, Path **out) {
    NEED(p && types && out && n >= 0 && (mode == 0 || mode == 1));
    auto made = std::make_unique<Path>();
    made->fill = mode;
    made->points.assign(p, p + n);
    made->types.assign(types, types + n);
    if (n) made->types[0] = BYTE(made->types[0] & ~PointKind);
    // Curves have their points by threes.
    for (INT i = 0, run = 0; i < n; i++) {
        BYTE k = types[i] & PointKind;
        if (k != PointStart && k != PointLine && k != PointBezier) return InvalidParameter;
        run = k == PointBezier ? run + 1 : 0;
        if (k == PointBezier && run % 3 == 1 && (i + 2 >= n || (types[i + 1] & PointKind) != PointBezier || (types[i + 2] & PointKind) != PointBezier)) return InvalidParameter;
    }
    made->open = n && !(types[n - 1] & PointClose);
    *out = made.release();
    return Ok;
}
GDIP(GdipCreatePath2, const PointF *p, const BYTE *types, INT n, INT mode, mbi::out<Path *> out) { return path_from(p, types, n, mode, out); }
GDIP(GdipCreatePath2I, const PointI *p, const BYTE *types, INT n, INT mode, mbi::out<Path *> out) { NEED(p); return path_from(real(p, n).data(), types, n, mode, out); }
GDIP(GdipClonePath, Path *p, mbi::out<Path *> out) { NEED(good(p) && out); *out = new Path(*p); return Ok; }
GDIP(GdipDeletePath, Path *p) { NEED(good(p)); p->tag = 0; delete p; return Ok; }
GDIP(GdipResetPath, Path *p) { NEED(good(p)); *p = Path{}; return Ok; }
GDIP(GdipGetPointCount, Path *p, INT *out) { NEED(good(p) && out); *out = INT(p->points.size()); return Ok; }
GDIP(GdipGetPathTypes, Path *p, BYTE *to, INT n) { NEED(good(p) && to && n > 0); if (size_t(n) < p->types.size()) return InsufficientBuffer; std::copy(p->types.begin(), p->types.end(), to); return Ok; }
GDIP(GdipGetPathPoints, Path *p, PointF *to, INT n) { NEED(good(p) && to && n > 0); if (size_t(n) < p->points.size()) return InsufficientBuffer; std::copy(p->points.begin(), p->points.end(), to); return Ok; }
GDIP(GdipGetPathPointsI, Path *p, PointI *to, INT n) { NEED(good(p) && to && n > 0); if (size_t(n) < p->points.size()) return InsufficientBuffer; for (auto q : p->points) *to++ = { whole(q.X), whole(q.Y) }; return Ok; }
GDIP(GdipGetPathData, Path *p, mbi::io<PathData> d) {
    NEED(good(p) && d && d->Points && d->Types);
    if (size_t(d->Count) < p->points.size()) return InsufficientBuffer;
    std::copy(p->points.begin(), p->points.end(), d->Points);
    std::copy(p->types.begin(), p->types.end(), d->Types);
    d->Count = INT(p->points.size());
    return Ok;
}
GDIP(GdipGetPathFillMode, Path *p, INT *out) { NEED(good(p) && out); *out = p->fill; return Ok; }
GDIP(GdipSetPathFillMode, Path *p, INT mode) { NEED(good(p) && (mode == 0 || mode == 1)); p->fill = mode; return Ok; }
GDIP(GdipStartPathFigure, Path *p) { NEED(good(p)); p->open = false; return Ok; }
GDIP(GdipClosePathFigure, Path *p) { NEED(good(p)); if (p->open) p->close(); return Ok; }
GDIP(GdipClosePathFigures, Path *p) {
    NEED(good(p));
    for (size_t i = 0; i < p->types.size(); i++) if (i + 1 == p->types.size() || (p->types[i + 1] & PointKind) == PointStart) if (i && (p->types[i] & PointKind) != PointStart) p->types[i] |= PointClose;
    p->open = false;
    return Ok;
}
GDIP(GdipSetPathMarker, Path *p) { NEED(good(p)); if (!p->types.empty()) p->types.back() |= PointMarker; return Ok; }
GDIP(GdipClearPathMarkers, Path *p) { NEED(good(p)); for (auto &t : p->types) t &= ~PointMarker; return Ok; }
GDIP(GdipReversePath, Path *p) {
    NEED(good(p));
    Path out;
    out.fill = p->fill;
    for (size_t end = p->points.size(); end;) {
        size_t first = end - 1;
        while (first && (p->types[first] & PointKind) != PointStart) first--;
        for (size_t i = end; i-- > first;) {
            out.points.push_back(p->points[i]);
            BYTE marker = i > first ? p->types[i - 1] & PointMarker : first ? p->types[first - 1] & PointMarker : 0;
            out.types.push_back(BYTE((i == end - 1 ? BYTE(PointStart) : BYTE(p->types[i + 1] & (PointKind | PointDash))) | marker | (i == first && p->types[end - 1] & PointClose ? PointClose : 0)));
        }
        end = first;
    }
    out.open = !out.types.empty() && !(out.types.back() & PointClose);
    *p = out;
    return Ok;
}
GDIP(GdipGetPathLastPoint, Path *p, PointF *out) { NEED(good(p) && out && !p->points.empty()); *out = p->points.back(); return Ok; }

static Status add_lines(Path *p, const PointF *v, INT n) { NEED(good(p) && v && n > 0); p->lines(v, size_t(n)); return Ok; }
GDIP(GdipAddPathLine, Path *p, REAL a, REAL b, REAL c, REAL d) { PointF v[] = { { a, b }, { c, d } }; return add_lines(p, v, 2); }
GDIP(GdipAddPathLineI, Path *p, INT a, INT b, INT c, INT d) { PointF v[] = { { REAL(a), REAL(b) }, { REAL(c), REAL(d) } }; return add_lines(p, v, 2); }
GDIP(GdipAddPathLine2, Path *p, const PointF *v, INT n) { return add_lines(p, v, n); }
GDIP(GdipAddPathLine2I, Path *p, const PointI *v, INT n) { NEED(v); return add_lines(p, real(v, n).data(), n); }
GDIP(GdipAddPathArc, Path *p, REAL x, REAL y, REAL w, REAL h, REAL start, REAL sweep) { NEED(good(p) && w > 0 && h > 0); p->arc({ x, y, w, h }, start, sweep); return Ok; }
GDIP(GdipAddPathArcI, Path *p, INT x, INT y, INT w, INT h, REAL start, REAL sweep) { NEED(good(p) && w > 0 && h > 0); p->arc({ REAL(x), REAL(y), REAL(w), REAL(h) }, start, sweep); return Ok; }
static Status add_beziers(Path *p, const PointF *v, INT n) {
    NEED(good(p) && v && n >= 4 && n % 3 == 1);
    if (!p->open || !(p->points.back() == v[0])) p->line(v[0]);
    for (INT i = 1; i + 2 < n; i += 3) p->bezier(v[i], v[i + 1], v[i + 2]);
    return Ok;
}
GDIP(GdipAddPathBezier, Path *p, REAL a, REAL b, REAL c, REAL d, REAL e, REAL f, REAL g, REAL h) { PointF v[] = { { a, b }, { c, d }, { e, f }, { g, h } }; return add_beziers(p, v, 4); }
GDIP(GdipAddPathBezierI, Path *p, INT a, INT b, INT c, INT d, INT e, INT f, INT g, INT h) { PointI v[] = { { a, b }, { c, d }, { e, f }, { g, h } }; return add_beziers(p, real(v, 4).data(), 4); }
GDIP(GdipAddPathBeziers, Path *p, const PointF *v, INT n) { return add_beziers(p, v, n); }
GDIP(GdipAddPathBeziersI, Path *p, const PointI *v, INT n) { NEED(v); return add_beziers(p, real(v, n).data(), n); }
static Status add_curve(Path *p, const PointF *v, INT n, INT from, INT segments, REAL tension) {
    NEED(good(p) && v && n > 1 && from >= 0 && segments > 0 && segments < n - from);
    p->curve(v, size_t(n), size_t(from), size_t(segments), tension);
    return Ok;
}
GDIP(GdipAddPathCurve, Path *p, const PointF *v, INT n) { return add_curve(p, v, n, 0, n - 1, 0.5f); }
GDIP(GdipAddPathCurveI, Path *p, const PointI *v, INT n) { NEED(v); return add_curve(p, real(v, n).data(), n, 0, n - 1, 0.5f); }
GDIP(GdipAddPathCurve2, Path *p, const PointF *v, INT n, REAL tension) { return add_curve(p, v, n, 0, n - 1, tension); }
GDIP(GdipAddPathCurve2I, Path *p, const PointI *v, INT n, REAL tension) { NEED(v); return add_curve(p, real(v, n).data(), n, 0, n - 1, tension); }
GDIP(GdipAddPathCurve3, Path *p, const PointF *v, INT n, INT from, INT segments, REAL tension) { return add_curve(p, v, n, from, segments, tension); }
GDIP(GdipAddPathCurve3I, Path *p, const PointI *v, INT n, INT from, INT segments, REAL tension) { NEED(v); return add_curve(p, real(v, n).data(), n, from, segments, tension); }
static Status add_closed(Path *p, const PointF *v, INT n, REAL tension) { NEED(good(p) && v && n > 2); p->closed_curve(v, size_t(n), tension); return Ok; }
GDIP(GdipAddPathClosedCurve, Path *p, const PointF *v, INT n) { return add_closed(p, v, n, 0.5f); }
GDIP(GdipAddPathClosedCurveI, Path *p, const PointI *v, INT n) { NEED(v); return add_closed(p, real(v, n).data(), n, 0.5f); }
GDIP(GdipAddPathClosedCurve2, Path *p, const PointF *v, INT n, REAL tension) { return add_closed(p, v, n, tension); }
GDIP(GdipAddPathClosedCurve2I, Path *p, const PointI *v, INT n, REAL tension) { NEED(v); return add_closed(p, real(v, n).data(), n, tension); }
GDIP(GdipAddPathRectangle, Path *p, REAL x, REAL y, REAL w, REAL h) { NEED(good(p)); p->rect({ x, y, w, h }); return Ok; }
GDIP(GdipAddPathRectangleI, Path *p, INT x, INT y, INT w, INT h) { NEED(good(p)); p->rect({ REAL(x), REAL(y), REAL(w), REAL(h) }); return Ok; }
GDIP(GdipAddPathRectangles, Path *p, const RectF *r, INT n) { NEED(good(p) && r && n > 0); for (INT i = 0; i < n; i++) p->rect(r[i]); return Ok; }
GDIP(GdipAddPathRectanglesI, Path *p, const RectI *r, INT n) { NEED(good(p) && r && n > 0); for (INT i = 0; i < n; i++) p->rect(real(r[i])); return Ok; }
GDIP(GdipAddPathEllipse, Path *p, REAL x, REAL y, REAL w, REAL h) { NEED(good(p)); p->ellipse({ x, y, w, h }); return Ok; }
GDIP(GdipAddPathEllipseI, Path *p, INT x, INT y, INT w, INT h) { NEED(good(p)); p->ellipse({ REAL(x), REAL(y), REAL(w), REAL(h) }); return Ok; }
GDIP(GdipAddPathPie, Path *p, REAL x, REAL y, REAL w, REAL h, REAL start, REAL sweep) { NEED(good(p) && w > 0 && h > 0); p->pie({ x, y, w, h }, start, sweep); return Ok; }
GDIP(GdipAddPathPieI, Path *p, INT x, INT y, INT w, INT h, REAL start, REAL sweep) { NEED(good(p) && w > 0 && h > 0); p->pie({ REAL(x), REAL(y), REAL(w), REAL(h) }, start, sweep); return Ok; }
GDIP(GdipAddPathPolygon, Path *p, const PointF *v, INT n) { NEED(good(p) && v && n > 2); p->polygon(v, size_t(n)); return Ok; }
GDIP(GdipAddPathPolygonI, Path *p, const PointI *v, INT n) { NEED(good(p) && v && n > 2); p->polygon(real(v, n).data(), size_t(n)); return Ok; }
GDIP(GdipAddPathPath, Path *p, const Path *o, BOOL connect) { NEED(good(p) && good(o)); p->add(*o, connect); return Ok; }
GDIP(GdipAddPathString, Path *p, const WCHAR *text, INT n, FamilyHandle *family, INT style, REAL em, const RectF *layout, StringFormat *format) { NEED(good(p) && text && good(family) && layout && (!format || good(format))); return add_string(*p, text, n, *family->family, style, em, *layout, format, 96); }
GDIP(GdipAddPathStringI, Path *p, const WCHAR *text, INT n, FamilyHandle *family, INT style, REAL em, const RectI *layout, StringFormat *format) { NEED(good(p) && text && good(family) && layout && (!format || good(format))); return add_string(*p, text, n, *family->family, style, em, real(*layout), format, 96); }

static Path from_figures(const std::vector<Figure> &figures, INT fill) {
    Path out;
    out.fill = fill;
    for (auto &f : figures) {
        out.open = false;
        for (auto q : f.points) out.line(pf(q));
        if (f.closed) out.close();
    }
    return out;
}
GDIP(GdipFlattenPath, Path *p, Matrix *m, REAL flatness) { NEED(good(p) && (!m || good(m))); if (!p->points.empty()) *p = from_figures(flatten(*p, m ? m->m : Xform{}, flatness), p->fill); return Ok; }
GDIP(GdipWindingModeOutline, Path *p, Matrix *m, REAL flatness) { NEED(good(p) && (!m || good(m))); if (!p->points.empty()) *p = outline_of(shape_of(*p, m ? m->m : Xform{}, flatness)); return Ok; }
GDIP(GdipWidenPath, Path *p, Pen *pen, Matrix *m, REAL flatness) {
    NEED(good(p) && good(pen) && (!m || good(m)));
    if (p->points.size() < 2) return OutOfMemory;
    *p = outline_of(stroke(*p, *pen, { m ? m->m : Xform{}, 96, 96, 1, true }));
    return Ok;
}
GDIP(GdipTransformPath, Path *p, Matrix *m) { NEED(good(p) && (!m || good(m))); if (m) p->transform(m->m); return Ok; }
GDIP(GdipWarpPath, Path *p, Matrix *m, const PointF *to, INT n, REAL x, REAL y, REAL w, REAL h, INT mode, REAL flatness) {
    NEED(good(p) && (!m || good(m)) && to && (n == 3 || n == 4) && w != 0 && h != 0 && (mode == 0 || mode == 1));
    Pt a = pt(to[0]), b = pt(to[1]), c = pt(to[2]), d = n == 4 ? pt(to[3]) : b + c - a;
    // The projection that takes the unit square's corners to the four points.
    Pt s = a - b + d - c, u = b - d, v = c - d;
    double k = cross(u, v), g = 0, i = 0;
    if (mode == 0 && std::abs(k) > 1e-12) { g = cross(s, v) / k; i = cross(u, s) / k; }
    auto figures = flatten(*p, m ? m->m : Xform{}, flatness);
    for (auto &f : figures) {
        std::vector<Pt> out;
        size_t count = f.points.size();
        for (size_t j = 0; j < count; j++) {
            Pt q = f.points[j];
            // A straight line isn't one after a bilinear warp.
            int steps = mode == 1 && j ? 16 : 1;
            Pt from = j ? f.points[j - 1] : q;
            for (int t = 1; t <= steps; t++) {
                Pt r = from + (q - from) * (double(t) / steps);
                double px = (r.x - x) / w, py = (r.y - y) / h;
                if (mode == 0) { double z = g * px + i * py + 1; out.push_back({ ((b.x - a.x + g * b.x) * px + (c.x - a.x + i * c.x) * py + a.x) / z, ((b.y - a.y + g * b.y) * px + (c.y - a.y + i * c.y) * py + a.y) / z }); }
                else out.push_back(a * ((1 - px) * (1 - py)) + b * (px * (1 - py)) + c * ((1 - px) * py) + d * (px * py));
            }
        }
        f.points = std::move(out);
    }
    *p = from_figures(figures, p->fill);
    return Ok;
}
static RectF world_bounds(const Path &p, const Xform &m, const Pen *pen) {
    if (!pen || p.points.empty()) return bounds_of(p, m);
    double l = INFINITY, t = INFINITY, r = -INFINITY, b = -INFINITY;
    for (auto &poly : stroke(p, *pen, { m, 96, 96, 1, true }).polygons) for (auto q : poly) { l = std::min(l, q.x); t = std::min(t, q.y); r = std::max(r, q.x); b = std::max(b, q.y); }
    return l <= r ? RectF{ REAL(l), REAL(t), REAL(r - l), REAL(b - t) } : bounds_of(p, m);
}
GDIP(GdipGetPathWorldBounds, Path *p, RectF *out, const Matrix *m, const Pen *pen) { NEED(good(p) && out && (!m || good(m)) && (!pen || good(pen))); *out = world_bounds(*p, m ? m->m : Xform{}, pen); return Ok; }
GDIP(GdipGetPathWorldBoundsI, Path *p, RectI *out, const Matrix *m, const Pen *pen) {
    NEED(good(p) && out && (!m || good(m)) && (!pen || good(pen)));
    RectF r = world_bounds(*p, m ? m->m : Xform{}, pen);
    INT x = whole(r.X), y = whole(r.Y);
    *out = { x, y, whole(r.right()) - x, whole(r.bottom()) - y };
    return Ok;
}
static Status on_path(Path *p, REAL x, REAL y, const Pen *pen, Graphics *g, BOOL *out) {
    NEED(good(p) && out && (!g || good(g)));
    Xform m = g ? g->world() : Xform{};
    *out = inside(pen ? stroke(*p, *pen, { m, 96, 96, 1, true }) : shape_of(*p, m), m({ x, y }));
    return Ok;
}
GDIP(GdipIsVisiblePathPoint, Path *p, REAL x, REAL y, Graphics *g, BOOL *out) { return on_path(p, x, y, nullptr, g, out); }
GDIP(GdipIsVisiblePathPointI, Path *p, INT x, INT y, Graphics *g, BOOL *out) { return on_path(p, REAL(x), REAL(y), nullptr, g, out); }
GDIP(GdipIsOutlineVisiblePathPoint, Path *p, REAL x, REAL y, Pen *pen, Graphics *g, BOOL *out) { NEED(good(pen)); return on_path(p, x, y, pen, g, out); }
GDIP(GdipIsOutlineVisiblePathPointI, Path *p, INT x, INT y, Pen *pen, Graphics *g, BOOL *out) { NEED(good(pen)); return on_path(p, REAL(x), REAL(y), pen, g, out); }

struct PathIterator {
    uint32_t tag = 0x49746572;
    std::vector<PointF> points;
    std::vector<BYTE> types;
    size_t subpath = 0, marker = 0;     // where the next one begins
    size_t first = 0, last = 0, type = 0;       // the subpath that NextSubpath gave, and where in it NextPathType is
    bool given = false;
};
static bool good(const PathIterator *i) { return good(i, 0x49746572); }
GDIP(GdipCreatePathIter, mbi::out<PathIterator *> out, Path *p) { NEED(out && (!p || good(p))); auto *i = new PathIterator; if (p) { i->points = p->points; i->types = p->types; } *out = i; return Ok; }
GDIP(GdipDeletePathIter, PathIterator *i) { NEED(good(i)); i->tag = 0; delete i; return Ok; }
static bool next_subpath(PathIterator *i, INT &from, INT &to, bool &closed) {
    size_t n = i->types.size();
    if (i->subpath >= n) return false;
    size_t e = i->subpath;
    while (e + 1 < n && (i->types[e + 1] & PointKind) != PointStart) e++;
    from = INT(i->subpath); to = INT(e);
    closed = i->types[e] & PointClose;
    i->first = i->type = i->subpath;
    i->last = e;
    i->given = true;
    i->subpath = e + 1;
    return true;
}
static bool next_marker(PathIterator *i, INT &from, INT &to) {
    size_t n = i->types.size();
    if (i->marker >= n) return false;
    size_t e = i->marker;
    while (e + 1 < n && !(i->types[e] & PointMarker)) e++;
    from = INT(i->marker); to = INT(e);
    i->marker = e + 1;
    return true;
}
static void take(PathIterator *i, INT from, INT to, Path *p) {
    INT fill = p->fill;
    *p = Path{};
    p->fill = fill;
    p->points.assign(i->points.begin() + from, i->points.begin() + to + 1);
    p->types.assign(i->types.begin() + from, i->types.begin() + to + 1);
    p->types[0] = BYTE(p->types[0] & ~PointKind);
    p->open = !(p->types.back() & PointClose);
}
GDIP(GdipPathIterNextSubpath, PathIterator *i, INT *count, INT *from, INT *to, BOOL *closed) {
    NEED(good(i) && count && from && to && closed);
    INT a = 0, b = 0; bool c = false;
    if (!next_subpath(i, a, b, c)) { *count = *from = *to = 0; *closed = true; return Ok; }
    *count = b - a + 1; *from = a; *to = b; *closed = c;
    return Ok;
}
GDIP(GdipPathIterNextSubpathPath, PathIterator *i, INT *count, Path *p, BOOL *closed) {
    NEED(good(i) && count && closed && (!p || good(p)));
    INT a, b; bool c;
    if (!next_subpath(i, a, b, c)) { *count = 0; *closed = true; return Ok; }
    *count = b - a + 1; *closed = c;
    if (p) take(i, a, b, p);
    return Ok;
}
GDIP(GdipPathIterNextMarker, PathIterator *i, INT *count, INT *from, INT *to) { NEED(good(i) && count && from && to); INT a, b; if (!next_marker(i, a, b)) { *count = *from = *to = 0; return Ok; } *count = b - a + 1; *from = a; *to = b; return Ok; }
GDIP(GdipPathIterNextMarkerPath, PathIterator *i, INT *count, Path *p) { NEED(good(i) && count && (!p || good(p))); INT a, b; if (!next_marker(i, a, b)) { *count = 0; return Ok; } *count = b - a + 1; if (p) take(i, a, b, p); return Ok; }
GDIP(GdipPathIterNextPathType, PathIterator *i, INT *count, BYTE *type, INT *from, INT *to) {
    NEED(good(i) && count && type && from && to);
    *count = 0;
    if (!i->given || i->type >= i->last) return Ok;
    size_t a = i->type, b = a + 1;
    BYTE kind = i->types[b] & PointKind;
    while (b + 1 <= i->last && (i->types[b + 1] & PointKind) == kind) b++;
    *type = kind; *from = INT(a); *to = INT(b); *count = INT(b - a + 1);
    i->type = b;
    return Ok;
}
GDIP(GdipPathIterGetCount, PathIterator *i, INT *out) { NEED(good(i) && out); *out = INT(i->points.size()); return Ok; }
GDIP(GdipPathIterGetSubpathCount, PathIterator *i, INT *out) { NEED(good(i) && out); *out = INT(std::count_if(i->types.begin(), i->types.end(), [](BYTE t) { return (t & PointKind) == PointStart; })); return Ok; }
GDIP(GdipPathIterIsValid, PathIterator *i, BOOL *out) { NEED(out); *out = good(i); return Ok; }
GDIP(GdipPathIterHasCurve, PathIterator *i, BOOL *out) { NEED(good(i) && out); *out = std::any_of(i->types.begin(), i->types.end(), [](BYTE t) { return (t & PointKind) == PointBezier; }); return Ok; }
GDIP(GdipPathIterRewind, PathIterator *i) { NEED(good(i)); i->subpath = i->marker = i->first = i->last = i->type = 0; i->given = false; return Ok; }
GDIP(GdipPathIterEnumerate, PathIterator *i, INT *count, PointF *points, BYTE *types, INT room) {
    NEED(good(i) && count && points && types && room >= 0);
    size_t n = std::min(size_t(room), i->points.size());
    std::copy_n(i->points.begin(), n, points);
    std::copy_n(i->types.begin(), n, types);
    *count = INT(n);
    return Ok;
}
GDIP(GdipPathIterCopyData, PathIterator *i, INT *count, PointF *points, BYTE *types, INT from, INT to) {
    NEED(good(i) && count && points && types);
    *count = 0;
    if (from < 0 || to < from || size_t(to) >= i->points.size()) return Ok;
    std::copy(i->points.begin() + from, i->points.begin() + to + 1, points);
    std::copy(i->types.begin() + from, i->types.begin() + to + 1, types);
    *count = to - from + 1;
    return Ok;
}
