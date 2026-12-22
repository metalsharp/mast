// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The flat API's drawing and filling.
#include "effect.hpp"
#include "resample.hpp"

Status draw_path(Graphics &g, const Pen &pen, const Path &p) {
    if (p.points.empty()) return Ok;
    if (g.recorder) { g.recorder->state(g); g.recorder->draw_path(g, pen, p); return Ok; }
    Box within = g.bounds();
    if (within.empty()) return Ok;
    StrokeTo to = g.stroking();
    // A pen's unit that isn't the world's is the page's.
    if (!g.smooth()) {
        Scans s;
        if (thin(p, pen, to, within, s)) { if (!s.empty()) fill_scans(g, s, *paint_of(*pen.brush, g, s.bounds()), false); return Ok; }
    }
    fill_shape(g, stroke(p, pen, to), *pen.brush, g.smooth());
    return Ok;
}
Status fill_path(Graphics &g, const Brush &b, const Path &p) {
    if (p.points.empty()) return Ok;
    if (g.recorder) { g.recorder->state(g); g.recorder->fill_path(g, b, p); return Ok; }
    fill_shape(g, shape_of(p, g.device()), b, g.smooth());
    return Ok;
}
Status fill_rects(Graphics &g, const Brush &b, const RectF *r, INT n) {
    if (g.recorder) { g.recorder->state(g); g.recorder->fill_rects(g, b, r, n); return Ok; }
    Xform m = g.device();
    Box within = g.bounds();
    if (within.empty()) return Ok;
    for (INT i = 0; i < n; i++) {
        if (!(r[i].Width > 0) || !(r[i].Height > 0)) continue;
        Pt p = m({ r[i].X, r[i].Y }), q = m({ double(r[i].X) + r[i].Width, double(r[i].Y) + r[i].Height });
        if (m.straight()) {
            auto edge = [&](double v) { return as_int(std::ceil(std::round(std::clamp(v, -2.0 * FARTHEST, 2.0 * FARTHEST) * 16) / 16 - 0.5)); };
            auto even = [](double v) { return std::abs(v - std::round(v)) < 1.0 / 256; };
            Box box{ edge(std::min(p.x, q.x)), edge(std::min(p.y, q.y)), edge(std::max(p.x, q.x)), edge(std::max(p.y, q.y)) };
            // With smoothing too, a rectangle of whole pixels is just those.
            if (!g.smooth() || (even(p.x) && even(p.y) && even(q.x) && even(q.y))) {
                box = box & within;
                if (!box.empty()) fill_scans(g, Scans::of(box), *paint_of(b, g, box), false);
                continue;
            }
        }
        Path path;
        path.rect(r[i]);
        fill_shape(g, shape_of(path, m), b, g.smooth());
    }
    return Ok;
}
Status fill_region(Graphics &g, const Brush &b, const Region &r) {
    if (g.recorder) { g.recorder->state(g); g.recorder->fill_region(g, b, r); return Ok; }
    Scans s = r.scans(g.world(), g.bounds());
    if (!s.empty()) fill_scans(g, s, *paint_of(b, g, s.bounds()), false);
    return Ok;
}
Status clear(Graphics &g, ARGB color) {
    if (g.recorder) { g.recorder->state(g); g.recorder->clear(g, color); return Ok; }
    INT mode = std::exchange(g.s.mode, 1);
    fill_scans(g, g.clip(), *solid_paint(color), false);
    g.s.mode = mode;
    return Ok;
}

namespace { struct FromImage : Paint { Sampler s; void row(int x, int y, int n, ARGB *to) override { s.row(x, y, n, to); } }; }
Status draw_image(Graphics &g, Image &image, const PointF (&to)[3], const RectF &from, INT unit, const ImageAttributes *a, Effect *effect, Abort abort, void *context) {
    if (abort && abort(context)) return Aborted;
    if (from.Width == 0 || from.Height == 0) return Ok;
    if (g.recorder) { g.recorder->state(g); g.recorder->image(g, image, to, from, unit, a); return Ok; }
    if (auto *f = metafile_of(&image)) return play(g, *f, to, from, unit, a, nullptr, nullptr);
    auto &b = *bitmap_of(&image);
    std::lock_guard l(b.lock);
    if (b.busy) return WrongState;
    auto pixels_of = [&](double dpi) { return unit == UnitPoint ? dpi / 72 : unit == UnitInch ? dpi : unit == UnitDocument ? dpi / 300 : unit == UnitMillimeter ? dpi / 25.4 : 1; };
    double kx = pixels_of(b.dpi_x), ky = pixels_of(b.dpi_y), x = from.X * kx, y = from.Y * ky, w = from.Width * kx, h = from.Height * ky;
    Pt o = pt(to[0]), u = (pt(to[1]) - o) * (1 / w), v = (pt(to[2]) - o) * (1 / h);
    Xform m = then(then(moved(-x, -y), Xform{ u.x, u.y, v.x, v.y, o.x, o.y }), g.device());
    if (!m.invertible()) return Ok;
    Shape s;
    s.add({ m({ x, y }), m({ x + w, y }), m({ x + w, y + h }), m({ x, y + h }) });
    Scans on = scan(s, g.bounds());
    if (on.empty()) return Ok;
    auto p = std::make_unique<FromImage>();
    p->s.to = m.inverse();
    p->s.mode = g.s.interpolation; p->s.half = g.shift() == 0;
    if (a) { p->s.wrap = a->wrap; p->s.outside = a->outside; }
    // Only the pixels that show, and those about them, are looked at.
    Box part{ 0, 0, b.w, b.h };
    if (p->s.wrap == WrapClamp && !effect) {
        Box box = on.bounds();
        double l = INFINITY, t = INFINITY, r = -INFINITY, e = -INFINITY;
        for (Pt c : { Pt{ double(box.l), double(box.t) }, Pt{ double(box.r), double(box.t) }, Pt{ double(box.l), double(box.b) }, Pt{ double(box.r), double(box.b) } }) { Pt q = p->s.to(c); l = std::min(l, q.x); r = std::max(r, q.x); t = std::min(t, q.y); e = std::max(e, q.y); }
        double mx = 4 + 4 * std::hypot(p->s.to.a, p->s.to.c), my = 4 + 4 * std::hypot(p->s.to.b, p->s.to.d);
        auto near = [](double v) { return as_int(std::clamp(std::floor(v), -1e8, 1e8)); };
        part = part & Box{ near(l - mx), near(t - my), near(r + mx) + 1, near(e + my) + 1 };
        if (part.empty()) return Ok;
    }
    auto pixels = std::make_shared<Pixels>(b.pixels(part));
    if (effect) if (Status r = effect->apply(*pixels, { 0, 0, pixels->w, pixels->h })) return r;
    if (a && a->changes(1)) { a->apply(1, pixels->at.data(), pixels->at.size()); pixels->opaque = false; }
    p->s.image = pixels;
    p->s.to.e -= part.l; p->s.to.f -= part.t;
    p->s.prepare();
    p->opaque = pixels->opaque && p->s.exact() && x >= 0 && y >= 0 && x + w <= b.w && y + h <= b.h;
    // Pixels go to pixels, so there is nothing to smooth.
    fill_scans(g, on, *p, false);
    return Ok;
}

#define DRAWS(g, what) NEED(good(g) && (what)); if (g->busy) return ObjectBusy
static Status line_path(Graphics *g, Pen *pen, const std::function<void(Path &)> &make) { DRAWS(g, good(pen)); Path p; make(p); return draw_path(*g, *pen, p); }
static Status full_path(Graphics *g, Brush *b, const std::function<void(Path &)> &make) { DRAWS(g, good(b)); Path p; make(p); return fill_path(*g, *b, p); }
#define POINTS(p, n, least) NEED(p && n >= least)
static RectF rect_of(REAL x, REAL y, REAL w, REAL h) { return { x, y, w, h }; }
static RectF rect_of(INT x, INT y, INT w, INT h) { return { REAL(x), REAL(y), REAL(w), REAL(h) }; }
static bool room(const RectF &r) { return r.Width >= 0 && r.Height >= 0; }
static PointF point_of(REAL x, REAL y) { return { x, y }; }
static PointF point_of(INT x, INT y) { return { REAL(x), REAL(y) }; }
static std::vector<PointF> points_of(const PointF *p, INT n) { return { p, p + n }; }
static std::vector<PointF> points_of(const PointI *p, INT n) { return real(p, n); }
static RectF rect_of(const RectF &r) { return r; }
static RectF rect_of(const RectI &r) { return real(r); }

// Each function has a twin whose coordinates are whole numbers, with an I at its name's end.
#define BOTH(F) F(, REAL, PointF, RectF) F(I, INT, PointI, RectI)
#define LINES(I, T, P, R) \
    GDIP(GdipDrawLine##I, Graphics *g, Pen *pen, T a, T b, T c, T d) { return line_path(g, pen, [&](Path &p) { PointF q[2] = { point_of(a, b), point_of(c, d) }; p.lines(q, 2); }); } \
    GDIP(GdipDrawLines##I, Graphics *g, Pen *pen, const P *v, INT n) { POINTS(v, n, 2); return line_path(g, pen, [&](Path &p) { p.lines(points_of(v, n).data(), size_t(n)); }); } \
    GDIP(GdipDrawArc##I, Graphics *g, Pen *pen, T x, T y, T w, T h, REAL start, REAL sweep) { NEED(w > 0 && h > 0); return line_path(g, pen, [&](Path &p) { p.arc(rect_of(x, y, w, h), start, sweep); }); } \
    GDIP(GdipDrawBezier##I, Graphics *g, Pen *pen, T a, T b, T c, T d, T e, T f, T h, T i) { return line_path(g, pen, [&](Path &p) { p.start(point_of(a, b)); p.bezier(point_of(c, d), point_of(e, f), point_of(h, i)); }); } \
    GDIP(GdipDrawBeziers##I, Graphics *g, Pen *pen, const P *v, INT n) { POINTS(v, n, 4); NEED(n % 3 == 1); return line_path(g, pen, [&](Path &p) { auto q = points_of(v, n); p.start(q[0]); for (size_t i = 1; i + 2 < q.size(); i += 3) p.bezier(q[i], q[i + 1], q[i + 2]); }); } \
    GDIP(GdipDrawRectangle##I, Graphics *g, Pen *pen, T x, T y, T w, T h) { return line_path(g, pen, [&](Path &p) { RectF r = rect_of(x, y, w, h); if (room(r)) p.rect(r); }); } \
    GDIP(GdipDrawRectangles##I, Graphics *g, Pen *pen, const R *v, INT n) { POINTS(v, n, 1); DRAWS(g, good(pen)); for (INT i = 0; i < n; i++) { RectF r = rect_of(v[i]); if (!room(r)) continue; Path p; p.rect(r); if (Status s = draw_path(*g, *pen, p)) return s; } return Ok; } \
    GDIP(GdipDrawEllipse##I, Graphics *g, Pen *pen, T x, T y, T w, T h) { return line_path(g, pen, [&](Path &p) { RectF r = rect_of(x, y, w, h); if (room(r)) p.ellipse(r); }); } \
    GDIP(GdipDrawPie##I, Graphics *g, Pen *pen, T x, T y, T w, T h, REAL start, REAL sweep) { NEED(w > 0 && h > 0); return line_path(g, pen, [&](Path &p) { p.pie(rect_of(x, y, w, h), start, sweep); }); } \
    GDIP(GdipDrawPolygon##I, Graphics *g, Pen *pen, const P *v, INT n) { POINTS(v, n, 2); return line_path(g, pen, [&](Path &p) { p.polygon(points_of(v, n).data(), size_t(n)); }); } \
    GDIP(GdipDrawCurve##I, Graphics *g, Pen *pen, const P *v, INT n) { POINTS(v, n, 2); return line_path(g, pen, [&](Path &p) { p.curve(points_of(v, n).data(), size_t(n), 0, size_t(n - 1), 0.5); }); } \
    GDIP(GdipDrawCurve2##I, Graphics *g, Pen *pen, const P *v, INT n, REAL tension) { POINTS(v, n, 2); return line_path(g, pen, [&](Path &p) { p.curve(points_of(v, n).data(), size_t(n), 0, size_t(n - 1), tension); }); } \
    GDIP(GdipDrawCurve3##I, Graphics *g, Pen *pen, const P *v, INT n, INT from, INT segments, REAL tension) { POINTS(v, n, 2); NEED(from >= 0 && segments > 0 && from < n && segments <= n - 1 - from); return line_path(g, pen, [&](Path &p) { p.curve(points_of(v, n).data(), size_t(n), size_t(from), size_t(segments), tension); }); } \
    GDIP(GdipDrawClosedCurve##I, Graphics *g, Pen *pen, const P *v, INT n) { POINTS(v, n, 3); return line_path(g, pen, [&](Path &p) { p.closed_curve(points_of(v, n).data(), size_t(n), 0.5); }); } \
    GDIP(GdipDrawClosedCurve2##I, Graphics *g, Pen *pen, const P *v, INT n, REAL tension) { POINTS(v, n, 3); return line_path(g, pen, [&](Path &p) { p.closed_curve(points_of(v, n).data(), size_t(n), tension); }); }
BOTH(LINES)
GDIP(GdipDrawPath, Graphics *g, Pen *pen, Path *p) { DRAWS(g, good(pen) && good(p)); return draw_path(*g, *pen, *p); }

#define FILLS(I, T, P, R) \
    GDIP(GdipFillRectangle##I, Graphics *g, Brush *b, T x, T y, T w, T h) { DRAWS(g, good(b)); RectF r = rect_of(x, y, w, h); return fill_rects(*g, *b, &r, 1); } \
    GDIP(GdipFillRectangles##I, Graphics *g, Brush *b, const R *v, INT n) { POINTS(v, n, 1); DRAWS(g, good(b)); std::vector<RectF> r; for (INT i = 0; i < n; i++) r.push_back(rect_of(v[i])); return fill_rects(*g, *b, r.data(), n); } \
    GDIP(GdipFillPolygon##I, Graphics *g, Brush *b, const P *v, INT n, INT mode) { POINTS(v, n, 2); return full_path(g, b, [&](Path &p) { p.fill = mode; p.polygon(points_of(v, n).data(), size_t(n)); }); } \
    GDIP(GdipFillPolygon2##I, Graphics *g, Brush *b, const P *v, INT n) { POINTS(v, n, 2); return full_path(g, b, [&](Path &p) { p.polygon(points_of(v, n).data(), size_t(n)); }); } \
    GDIP(GdipFillEllipse##I, Graphics *g, Brush *b, T x, T y, T w, T h) { return full_path(g, b, [&](Path &p) { RectF r = rect_of(x, y, w, h); if (r.Width > 0 && r.Height > 0) p.ellipse(r); }); } \
    GDIP(GdipFillPie##I, Graphics *g, Brush *b, T x, T y, T w, T h, REAL start, REAL sweep) { NEED(w > 0 && h > 0); return full_path(g, b, [&](Path &p) { p.pie(rect_of(x, y, w, h), start, sweep); }); } \
    GDIP(GdipFillClosedCurve##I, Graphics *g, Brush *b, const P *v, INT n) { POINTS(v, n, 3); return full_path(g, b, [&](Path &p) { p.closed_curve(points_of(v, n).data(), size_t(n), 0.5); }); } \
    GDIP(GdipFillClosedCurve2##I, Graphics *g, Brush *b, const P *v, INT n, REAL tension, INT mode) { POINTS(v, n, 3); return full_path(g, b, [&](Path &p) { p.fill = mode; p.closed_curve(points_of(v, n).data(), size_t(n), tension); }); }
BOTH(FILLS)
GDIP(GdipFillPath, Graphics *g, Brush *b, Path *p) { DRAWS(g, good(b) && good(p)); return fill_path(*g, *b, *p); }
GDIP(GdipFillRegion, Graphics *g, Brush *b, Region *r) { DRAWS(g, good(b) && good(r)); return fill_region(*g, *b, *r); }
GDIP(GdipGraphicsClear, Graphics *g, ARGB color) { DRAWS(g, true); return clear(*g, color); }

// Images.
static RectF whole_of(Image *i) { if (auto *b = bitmap_of(i)) return { 0, 0, REAL(b->w), REAL(b->h) }; return metafile_of(i)->bounds; }
static Status image_to(Graphics *g, Image *i, const RectF &r, const RectF &from, INT unit, const ImageAttributes *a = nullptr, Abort abort = nullptr, void *context = nullptr) {
    DRAWS(g, good(i) && (!a || good(a)));
    PointF to[3] = { { r.X, r.Y }, { r.X + r.Width, r.Y }, { r.X, r.Y + r.Height } };
    return draw_image(*g, *i, to, from, unit, a, nullptr, abort, context);
}
// Its own size: as long on the page as its resolution makes it.
static Status image_at(Graphics *g, Image *i, PointF at, const RectF &from, INT unit) {
    DRAWS(g, good(i));
    auto inches = [&](double v, double dpi) { return unit == UnitPoint ? v / 72 : unit == UnitInch ? v : unit == UnitDocument ? v / 300 : unit == UnitMillimeter ? v / 25.4 : v / dpi; };
    double w = inches(from.Width, i->dpi_x) * g->dpi_x / g->s.page.a, h = inches(from.Height, i->dpi_y) * g->dpi_y / g->s.page.d;
    return image_to(g, i, { at.X, at.Y, REAL(w), REAL(h) }, from, unit);
}
static Status image_points(Graphics *g, Image *i, const std::vector<PointF> &p, const RectF &from, INT unit, const ImageAttributes *a = nullptr, Abort abort = nullptr, void *context = nullptr) {
    DRAWS(g, good(i) && (!a || good(a)));
    if (p.size() == 4) return NotImplemented;
    NEED(p.size() == 3);
    PointF to[3] = { p[0], p[1], p[2] };
    return draw_image(*g, *i, to, from, unit, a, nullptr, abort, context);
}
#define IMAGES(I, T, P, R) \
    GDIP(GdipDrawImage##I, Graphics *g, Image *i, T x, T y) { NEED(good(g) && good(i)); return image_at(g, i, point_of(x, y), whole_of(i), UnitPixel); } \
    GDIP(GdipDrawImageRect##I, Graphics *g, Image *i, T x, T y, T w, T h) { NEED(good(i)); return image_to(g, i, rect_of(x, y, w, h), whole_of(i), UnitPixel); } \
    GDIP(GdipDrawImagePoints##I, Graphics *g, Image *i, const P *p, INT n) { NEED(good(i) && p && n >= 3 && n < 5); return image_points(g, i, points_of(p, n), whole_of(i), UnitPixel); } \
    GDIP(GdipDrawImagePointRect##I, Graphics *g, Image *i, T x, T y, T sx, T sy, T sw, T sh, INT unit) { return image_at(g, i, point_of(x, y), rect_of(sx, sy, sw, sh), unit); } \
    GDIP(GdipDrawImageRectRect##I, Graphics *g, Image *i, T x, T y, T w, T h, T sx, T sy, T sw, T sh, INT unit, const ImageAttributes *a, Abort abort, void *context) { return image_to(g, i, rect_of(x, y, w, h), rect_of(sx, sy, sw, sh), unit, a, abort, context); } \
    GDIP(GdipDrawImagePointsRect##I, Graphics *g, Image *i, const P *p, INT n, T sx, T sy, T sw, T sh, INT unit, const ImageAttributes *a, Abort abort, void *context) { NEED(p && n >= 3 && n < 5); return image_points(g, i, points_of(p, n), rect_of(sx, sy, sw, sh), unit, a, abort, context); }
BOTH(IMAGES)
GDIP(GdipDrawImageFX, Graphics *g, Image *i, RectF *from, Matrix *m, Effect *e, ImageAttributes *a, INT unit) {
    DRAWS(g, bitmap_of(i) && (!m || good(m)) && (!e || good(e)) && (!a || good(a)));
    RectF r = from ? *from : whole_of(i);
    Xform x = m ? m->m : Xform{};
    PointF to[3] = { pf(x({ r.X, r.Y })), pf(x({ r.right(), r.Y })), pf(x({ r.X, r.bottom() })) };
    return draw_image(*g, *i, to, r, from ? unit : INT(UnitPixel), a, e, nullptr, nullptr);
}
