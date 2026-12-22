// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Direct2D's geometries, stroke styles, meshes and ink. What a shape covers is worked out on Core Graphics' paths; the
// figures are kept as the program gave them, since a figure can be hollow and a segment without a stroke.
#include "d2.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace d2 {

D2D_RECT d2(CGRect r) {
    if (CGRectIsNull(r)) return { INFINITY, INFINITY, -INFINITY, -INFINITY };
    auto out = [](double v) { return v <= -ENDLESS / 2 ? -3.4028235e38f : v >= ENDLESS / 2 ? 3.4028235e38f : float(v); };
    return { out(CGRectGetMinX(r)), out(CGRectGetMinY(r)), out(CGRectGetMaxX(r)), out(CGRectGetMaxY(r)) };
}

static void append(CGMutablePathRef p, const Figure &f, const CGAffineTransform &by, bool close) {
    CGPathMoveToPoint(p, &by, f.start.x, f.start.y);
    for (auto &s : f.segments)
        if (s.kind == Segment::Line) CGPathAddLineToPoint(p, &by, s.c.x, s.c.y);
        else CGPathAddCurveToPoint(p, &by, s.a.x, s.a.y, s.b.x, s.b.y, s.c.x, s.c.y);
    if (close) CGPathCloseSubpath(p);
}
CF<CGPathRef> Figures::fill(const CGAffineTransform &by) const {
    CGMutablePathRef p = CGPathCreateMutable();
    for (auto &f : list) if (f.filled && !f.segments.empty()) append(p, f, by, true);
    return CF<CGPathRef>(p);
}
CF<CGPathRef> Figures::outline(const CGAffineTransform &by) const {
    CGMutablePathRef p = CGPathCreateMutable();
    for (auto &f : list) {
        if (std::none_of(f.segments.begin(), f.segments.end(), [](auto &s) { return s.flags & 1; })) { append(p, f, by, f.closed); continue; }
        // The parts between segments without a stroke, each open.
        Figure part{ f.start, true, false, {} };
        Figure whole = f;
        if (f.closed && !(f.segments.back().c.x == f.start.x && f.segments.back().c.y == f.start.y)) whole.segments.push_back({ Segment::Line, 0, {}, {}, f.start });
        for (auto &s : whole.segments) {
            if (!(s.flags & 1)) { part.segments.push_back(s); continue; }
            if (!part.segments.empty()) append(p, part, by, false);
            part = { s.c, true, false, {} };
        }
        if (!part.segments.empty()) append(p, part, by, false);
    }
    return CF<CGPathRef>(p);
}
Figures Figures::of(CGPathRef path, bool even) {
    Figures made;
    made.even = even;
    CGPoint at = CGPointZero;
    Figures *to = &made;
    CGPoint *from = &at;
    CGPathApplyWithBlock(path, ^(const CGPathElement *e) {
        const CGPoint *p = e->points;
        Figures &out = *to;
        CGPoint &last = *from;
        auto now = [&]() -> Figure & { if (out.list.empty() || out.list.back().closed) out.list.push_back({ last, true, false, {} }); return out.list.back(); };
        switch (e->type) {
        case kCGPathElementMoveToPoint: out.list.push_back({ p[0], true, false, {} }); last = p[0]; break;
        case kCGPathElementAddLineToPoint: now().segments.push_back({ Segment::Line, 0, {}, {}, p[0] }); last = p[0]; break;
        case kCGPathElementAddQuadCurveToPoint: {
            CGPoint a = { last.x + (p[0].x - last.x) * 2 / 3, last.y + (p[0].y - last.y) * 2 / 3 }, b = { p[1].x + (p[0].x - p[1].x) * 2 / 3, p[1].y + (p[0].y - p[1].y) * 2 / 3 };
            now().segments.push_back({ Segment::Bezier, 0, a, b, p[1] }); last = p[1];
            break;
        }
        case kCGPathElementAddCurveToPoint: now().segments.push_back({ Segment::Bezier, 0, p[0], p[1], p[2] }); last = p[2]; break;
        case kCGPathElementCloseSubpath: if (!out.list.empty()) { out.list.back().closed = true; last = out.list.back().start; } break;
        }
    });
    std::erase_if(made.list, [](const Figure &f) { return f.segments.empty() && !f.closed; });
    for (auto &f : made.list) made.segments += UINT(f.segments.size());
    return made;
}
void Figures::add(const Figures &o, const CGAffineTransform &by) {
    for (Figure f : o.list) {
        f.start = CGPointApplyAffineTransform(f.start, by);
        for (auto &s : f.segments) { s.a = CGPointApplyAffineTransform(s.a, by); s.b = CGPointApplyAffineTransform(s.b, by); s.c = CGPointApplyAffineTransform(s.c, by); }
        list.push_back(std::move(f));
    }
    segments += o.segments;
}

static Figures polygon(std::initializer_list<CGPoint> p) {
    Figures f;
    f.list.push_back({ *p.begin(), true, true, {} });
    for (auto i = p.begin() + 1; i != p.end(); ++i) f.list[0].segments.push_back({ Segment::Line, 0, {}, {}, *i });
    f.segments = UINT(p.size());
    return f;
}
Figures rectangle(const D2D_RECT &v) { CGRect r = cg(v); double x0 = r.origin.x, y0 = r.origin.y, x1 = x0 + r.size.width, y1 = y0 + r.size.height; return polygon({ { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } }); }
Figures line(D2D_POINT a, D2D_POINT b) { Figures f; f.list.push_back({ cg(a), false, false, { { Segment::Line, 0, {}, {}, cg(b) } } }); f.segments = 1; return f; }
constexpr double ROUND = 0.5522847498307936;            // where a quarter of a circle has its control points
Figures rounded(const D2D_ROUNDED_RECT &v) {
    CGRect r = cg(v.rect);
    if (r.size.width < 0) { r.origin.x += r.size.width; r.size.width = -r.size.width; }
    if (r.size.height < 0) { r.origin.y += r.size.height; r.size.height = -r.size.height; }
    double rx = std::min(double(fabsf(v.radiusX)), r.size.width / 2), ry = std::min(double(fabsf(v.radiusY)), r.size.height / 2), x0 = r.origin.x, y0 = r.origin.y, x1 = x0 + r.size.width, y1 = y0 + r.size.height, kx = rx * (1 - ROUND), ky = ry * (1 - ROUND);
    if (!(rx > 0) || !(ry > 0)) return rectangle(v.rect);
    Figures f;
    f.segments = 8;
    f.list.push_back({ { x0 + rx, y0 }, true, true, {
        { Segment::Line, 0, {}, {}, { x1 - rx, y0 } }, { Segment::Bezier, 0, { x1 - kx, y0 }, { x1, y0 + ky }, { x1, y0 + ry } },
        { Segment::Line, 0, {}, {}, { x1, y1 - ry } }, { Segment::Bezier, 0, { x1, y1 - ky }, { x1 - kx, y1 }, { x1 - rx, y1 } },
        { Segment::Line, 0, {}, {}, { x0 + rx, y1 } }, { Segment::Bezier, 0, { x0 + kx, y1 }, { x0, y1 - ky }, { x0, y1 - ry } },
        { Segment::Line, 0, {}, {}, { x0, y0 + ry } }, { Segment::Bezier, 0, { x0, y0 + ky }, { x0 + kx, y0 }, { x0 + rx, y0 } } } });
    return f;
}
Figures ellipse(const D2D_ELLIPSE &e) {
    double x = double(e.point.x), y = double(e.point.y), rx = double(e.radiusX), ry = double(e.radiusY), kx = rx * ROUND, ky = ry * ROUND;
    Figures f;
    f.even = false;
    f.segments = 4;
    f.list.push_back({ { x + rx, y }, true, true, { { Segment::Bezier, 0, { x + rx, y + ky }, { x + kx, y + ry }, { x, y + ry } }, { Segment::Bezier, 0, { x - kx, y + ry }, { x - rx, y + ky }, { x - rx, y } },
        { Segment::Bezier, 0, { x - rx, y - ky }, { x - kx, y - ry }, { x, y - ry } }, { Segment::Bezier, 0, { x + kx, y - ry }, { x + rx, y - ky }, { x + rx, y } } } });
    return f;
}

// Strokes. Core Graphics has one kind of cap for all ends; where a style has several, or a triangle, the lines are made
// without caps and get theirs here.
static void cap(CGMutablePathRef p, UINT kind, CGPoint at, CGPoint way, double half) {
    // `way` is where the line goes on to, of length 1.
    CGPoint side = { -way.y * half, way.x * half }, out = { way.x * half, way.y * half };
    CGPoint a = { at.x + side.x, at.y + side.y }, b = { at.x - side.x, at.y - side.y };
    // It begins a little inside, so that there is no seam.
    double in = half * 0.02;
    CGPoint a0 = { a.x - way.x * in, a.y - way.y * in }, b0 = { b.x - way.x * in, b.y - way.y * in };
    CGPathMoveToPoint(p, nullptr, a0.x, a0.y);
    CGPathAddLineToPoint(p, nullptr, a.x, a.y);
    if (kind == 1) { CGPathAddLineToPoint(p, nullptr, a.x + out.x, a.y + out.y); CGPathAddLineToPoint(p, nullptr, b.x + out.x, b.y + out.y); }
    else if (kind == 2) {
        CGPoint tip = { at.x + out.x, at.y + out.y };
        CGPathAddCurveToPoint(p, nullptr, a.x + out.x * ROUND, a.y + out.y * ROUND, tip.x + side.x * ROUND, tip.y + side.y * ROUND, tip.x, tip.y);
        CGPathAddCurveToPoint(p, nullptr, tip.x - side.x * ROUND, tip.y - side.y * ROUND, b.x + out.x * ROUND, b.y + out.y * ROUND, b.x, b.y);
    } else CGPathAddLineToPoint(p, nullptr, at.x + out.x, at.y + out.y);
    CGPathAddLineToPoint(p, nullptr, b.x, b.y);
    CGPathAddLineToPoint(p, nullptr, b0.x, b0.y);
    CGPathCloseSubpath(p);
}
static CGPoint unit(CGPoint from, CGPoint to) { double x = to.x - from.x, y = to.y - from.y, l = hypot(x, y); return l > 1e-12 ? CGPointMake(x / l, y / l) : CGPointZero; }
static bool none(CGPoint p) { return p.x == 0 && p.y == 0; }
// Where a figure goes to from its first point, and to its last.
static CGPoint leaving(const Figure &f) {
    for (auto &s : f.segments) for (CGPoint p : { s.kind == Segment::Bezier ? s.a : s.c, s.kind == Segment::Bezier ? s.b : s.c, s.c }) if (CGPoint u = unit(f.start, p); !none(u)) return u;
    return { 1, 0 };
}
static CGPoint arriving(const Figure &f) {
    CGPoint end = f.segments.empty() ? f.start : f.segments.back().c;
    for (size_t i = f.segments.size(); i--;) {
        auto &s = f.segments[i];
        CGPoint before = i ? f.segments[i - 1].c : f.start;
        for (CGPoint p : { s.kind == Segment::Bezier ? s.b : s.c, s.kind == Segment::Bezier ? s.a : before, before }) if (CGPoint u = unit(p, end); !none(u)) return u;
    }
    return { 1, 0 };
}

CF<CGPathRef> stroked(const Figures &f, double width, const Stroke *style, const CGAffineTransform &by) {
    CF<CGPathRef> nothing(CGPathCreateMutable());
    D2D_STROKE_STYLE_PROPERTIES1 how = { { 0, 0, 0, 0, 10, 0, 0 }, 0 };
    std::vector<double> dashes;
    if (style) {
        how = style->how;
        static const std::vector<double> known[] = { {}, { 2, 2 }, { 0, 2 }, { 2, 2, 0, 2 }, { 2, 2, 0, 2, 0, 2 } };
        if (how.dashStyle < 5) dashes = known[how.dashStyle];
        else dashes.assign(style->dashes.begin(), style->dashes.end());
    }
    CGAffineTransform before = CGAffineTransformIdentity, after = by;
    if (how.transformType) { std::swap(before, after); if (how.transformType == 2) width = 1; }      // the line keeps its width
    if (!(width > 0)) return nothing;
    CF<CGPathRef> path = f.outline(before);
    if (CGPathIsEmpty(path)) return nothing;
    CGLineJoin join = how.lineJoin == 1 ? kCGLineJoinBevel : how.lineJoin == 2 ? kCGLineJoinRound : kCGLineJoinMiter;
    double limit = std::max(1.0, double(how.miterLimit)), half = width / 2;
    static constexpr CGLineCap caps[] = { kCGLineCapButt, kCGLineCapSquare, kCGLineCapRound, kCGLineCapButt };
    bool dashed = !dashes.empty() && std::accumulate(dashes.begin(), dashes.end(), 0.0) > 0;
    bool simple = how.startCap == how.endCap && how.startCap < 3 && (!dashed || (how.dashCap == how.startCap && how.startCap != 3));
    CF<CGPathRef> cut = path;
    if (dashed) {
        if (dashes.size() & 1) { auto once = dashes; dashes.insert(dashes.end(), once.begin(), once.end()); }
        std::vector<CGFloat> lengths;
        for (double d : dashes) lengths.push_back(std::max(d * width, 1e-4 * width));
        cut = CGPathCreateCopyByDashingPath(path, nullptr, double(how.dashOffset) * width, lengths.data(), lengths.size());
        if (!cut) return nothing;
    }
    CF<CGPathRef> body = CGPathCreateCopyByStrokingPath(cut, nullptr, width, simple ? caps[how.startCap & 3] : kCGLineCapButt, join, limit);
    if (!body) return nothing;
    if (!simple) {
        Figures lines = Figures::of(cut, false), whole = Figures::of(path, false);
        CGMutablePathRef ends = CGPathCreateMutable();
        auto is = [&](CGPoint p, bool first) {              // whether that is an end of the line itself, not of a dash
            for (auto &o : whole.list) if (!o.closed) { CGPoint q = first ? o.start : o.segments.empty() ? o.start : o.segments.back().c; if (hypot(p.x - q.x, p.y - q.y) < 1e-6 * (1 + width)) return true; }
            return false;
        };
        for (auto &o : lines.list) {
            if (o.closed) continue;
            CGPoint end = o.segments.empty() ? o.start : o.segments.back().c, a = leaving(o), b = arriving(o);
            UINT first = is(o.start, true) ? how.startCap : how.dashCap, last = is(end, false) ? how.endCap : how.dashCap;
            if (first) cap(ends, first, o.start, { -a.x, -a.y }, half);
            if (last) cap(ends, last, end, b, half);
        }
        CF<CGPathRef> hold(ends);
        if (!CGPathIsEmpty(ends)) body = CGPathCreateCopyByUnioningPath(body, ends, false);
    }
    if (CGAffineTransformIsIdentity(after)) return body;
    return CF<CGPathRef>(CGPathCreateCopyByTransformingPath(body, &after));
}

class StrokeStyle final : public Resource<ID2D1StrokeStyle1>, public Stroke {
public:
    using Resource::Resource;
    void *other(const GUID &g) override { return g == Stroke::id ? static_cast<Stroke *>(this) : nullptr; }
    UINT GetStartCap() override { return how.startCap; }
    UINT GetEndCap() override { return how.endCap; }
    UINT GetDashCap() override { return how.dashCap; }
    float GetMiterLimit() override { return how.miterLimit; }
    UINT GetLineJoin() override { return how.lineJoin; }
    float GetDashOffset() override { return how.dashOffset; }
    UINT GetDashStyle() override { return how.dashStyle; }
    UINT GetDashesCount() override { return UINT(dashes.size()); }
    void GetDashes(float *to, UINT n) override { for (UINT i = 0; to && i < n; i++) to[i] = i < dashes.size() ? dashes[i] : 0; }
    UINT GetStrokeTransformType() override { return how.transformType; }
};
HRESULT new_stroke(Root *r, const D2D_STROKE_STYLE_PROPERTIES1 &how, const float *dashes, UINT count, ID2D1StrokeStyle1 **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (how.startCap > 3 || how.endCap > 3 || how.dashCap > 3 || how.lineJoin > 3 || how.dashStyle > 5 || how.transformType > 2 || (how.dashStyle == 5) != (count > 0) || (count && !dashes)) return E_INVALIDARG;
    for (UINT i = 0; i < count; i++) if (!(dashes[i] >= 0)) return E_INVALIDARG;
    auto *s = new StrokeStyle(r);
    s->how = how;
    s->dashes.assign(dashes, dashes + count);
    *out = s;
    return S_OK;
}

// What all geometries do, on their figures.

static double tolerant(float t) { return t > 0 ? std::max(double(t), 1e-4) : 0.25; }
static CF<CGPathRef> flat(CGPathRef p, double tolerance) { return CGPathCreateCopyByFlattening(p, tolerance); }
static double cross(CGPoint a, CGPoint b) { return a.x * b.y - a.y * b.x; }
static double area(CGPathRef path, bool even, double tolerance) {
    CF<CGPathRef> n = CGPathCreateCopyByNormalizing(path, even), l = n ? flat(n, tolerance) : nullptr;
    if (!l) return 0;
    double sum = 0;
    for (auto &f : Figures::of(l, false).list) { CGPoint last = f.start; for (auto &s : f.segments) { sum += cross(last, s.c); last = s.c; } sum += cross(last, f.start); }
    return fabs(sum) / 2;
}
static void give(const Figures &f, ID2D1SimplifiedGeometrySink *sink) {
    sink->SetFillMode(f.even ? 0 : 1);
    UINT flags = 0;
    for (auto &o : f.list) {
        sink->BeginFigure(d2(o.start), o.filled ? 0 : 1);
        for (size_t i = 0; i < o.segments.size();) {
            size_t e = i;
            while (e < o.segments.size() && o.segments[e].kind == o.segments[i].kind && o.segments[e].flags == o.segments[i].flags) e++;
            if (o.segments[i].flags != flags) sink->SetSegmentFlags(flags = o.segments[i].flags);
            if (o.segments[i].kind == Segment::Line) { std::vector<D2D_POINT> p; for (; i < e; i++) p.push_back(d2(o.segments[i].c)); sink->AddLines(p.data(), UINT(p.size())); }
            else { std::vector<D2D_BEZIER> p; for (; i < e; i++) p.push_back({ d2(o.segments[i].a), d2(o.segments[i].b), d2(o.segments[i].c) }); sink->AddBeziers(p.data(), UINT(p.size())); }
        }
        sink->EndFigure(o.closed ? 1 : 0);
    }
}
static void give(CGPathRef p, ID2D1SimplifiedGeometrySink *sink) { Figures f = Figures::of(p, false); for (auto &o : f.list) o.closed = true; give(f, sink); }

static CGPoint on(CGPoint p, const Segment &s, double t) {
    double u = 1 - t;
    if (s.kind == Segment::Line) return { p.x * u + s.c.x * t, p.y * u + s.c.y * t };
    double a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
    return { a * p.x + b * s.a.x + c * s.b.x + d * s.c.x, a * p.y + b * s.a.y + c * s.b.y + d * s.c.y };
}
struct Walk { CGPoint point, way; UINT segment, figure; double before; bool found; double length; };
// Along all figures, as far as `length`, segment by segment of the program's own.
static Walk walk(const Figures &f, const CGAffineTransform &by, double length, double tolerance, UINT first = 0) {
    Walk w = { {}, { 1, 0 }, 0, 0, 0, false, 0 };
    Figures all;
    all.add(f, by);
    UINT number = 0, figure = 0;
    double done = 0;
    bool any = false;
    for (auto &o : all.list) {
        if (o.closed && !o.segments.empty() && hypot(o.segments.back().c.x - o.start.x, o.segments.back().c.y - o.start.y) > 0) o.segments.push_back({ Segment::Line, 0, {}, {}, o.start });
        CGPoint last = o.start;
        for (auto &s : o.segments) {
            if (number++ < first) { last = s.c; continue; }
            double around = hypot(s.a.x - last.x, s.a.y - last.y) + hypot(s.b.x - s.a.x, s.b.y - s.a.y) + hypot(s.c.x - s.b.x, s.c.y - s.b.y);
            int parts = s.kind == Segment::Line ? 1 : int(std::clamp(ceil(sqrt(around / std::max(tolerance, 1e-6)) * 2), 8.0, 1000.0));
            CGPoint p = last;
            w.before = done;
            for (int i = 1; i <= parts; i++) {
                CGPoint q = on(last, s, double(i) / parts);
                double l = hypot(q.x - p.x, q.y - p.y);
                if (l > 0) {
                    any = true;
                    w.way = { (q.x - p.x) / l, (q.y - p.y) / l };
                    w.segment = number - 1; w.figure = figure;
                    if (done + l >= length && length >= 0) { double t = std::max(0.0, length - done) / l; w.point = { p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t }; w.found = true; w.length = length; return w; }
                    w.point = q;
                }
                done += l;
                p = q;
            }
            last = s.c;
        }
        figure++;
    }
    w.length = done;
    w.found = any;
    return w;
}

// The triangles of what a path covers: between each two heights at which a corner is, the sides don't cross.
static void triangles(CGPathRef path, bool even, double tolerance, std::vector<D2D_TRIANGLE> &out) {
    CF<CGPathRef> n = CGPathCreateCopyByNormalizing(path, even), l = n ? flat(n, tolerance) : nullptr;
    if (!l) return;
    struct Side { CGPoint a, b; };
    std::vector<Side> sides;
    std::vector<double> heights;
    auto side = [&](CGPoint a, CGPoint b) { heights.push_back(a.y); if (a.y != b.y) sides.push_back(a.y < b.y ? Side{ a, b } : Side{ b, a }); };
    for (auto &f : Figures::of(l, false).list) { CGPoint last = f.start; for (auto &s : f.segments) { side(last, s.c); last = s.c; } side(last, f.start); }
    std::sort(heights.begin(), heights.end());
    heights.erase(std::unique(heights.begin(), heights.end(), [](double a, double b) { return b - a < 1e-7; }), heights.end());
    std::sort(sides.begin(), sides.end(), [](auto &a, auto &b) { return a.a.y < b.a.y; });
    std::vector<const Side *> open;
    size_t next = 0;
    for (size_t i = 0; i + 1 < heights.size(); i++) {
        double y0 = heights[i], y1 = heights[i + 1], middle = (y0 + y1) / 2;
        while (next < sides.size() && sides[next].a.y < middle) open.push_back(&sides[next++]);
        std::erase_if(open, [&](auto *s) { return s->b.y < middle; });
        auto x = [](const Side &s, double y) { return s.a.x + (s.b.x - s.a.x) * std::clamp((y - s.a.y) / (s.b.y - s.a.y), 0.0, 1.0); };
        std::sort(open.begin(), open.end(), [&](auto *a, auto *b) { return x(*a, middle) < x(*b, middle); });
        for (size_t k = 0; k + 1 < open.size(); k += 2) {
            D2D_POINT a = { float(x(*open[k], y0)), float(y0) }, b = { float(x(*open[k + 1], y0)), float(y0) }, c = { float(x(*open[k + 1], y1)), float(y1) }, d = { float(x(*open[k], y1)), float(y1) };
            if (a.x != b.x) out.push_back({ a, b, c });
            if (c.x != d.x) out.push_back({ a, c, d });
        }
    }
}

template <class I> class Geometry : public Resource<I>, public GeometryCore {
protected:
    Figures shape;
    CF<CGPathRef> path(const D2D_MATRIX *by, const Figures &f) { return f.fill(cg(by)); }
public:
    using Resource<I>::Resource;
    void *other(const GUID &g) override { return g == GeometryCore::id ? static_cast<GeometryCore *>(this) : nullptr; }
    const Figures *figures() override { return &shape; }

    HRESULT GetBounds(const D2D_MATRIX *by, D2D_RECT *out) override {
        if (!out) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        CGMutablePathRef p = CGPathCreateMutable();
        CF<CGPathRef> hold(p);
        CGAffineTransform t = cg(by);
        for (auto &o : f->list) append(p, o, t, o.closed);
        *out = d2(CGPathIsEmpty(p) ? CGRectNull : CGPathGetPathBoundingBox(p));
        return S_OK;
    }
    HRESULT GetWidenedBounds(float width, ID2D1StrokeStyle *style, const D2D_MATRIX *by, float, D2D_RECT *out) override {
        if (!out || !(width >= 0)) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        CF<CGPathRef> p = stroked(*f, double(width), Held<Stroke>(style).get(), cg(by));
        if (CGPathIsEmpty(p)) return GetBounds(by, out);
        *out = d2(CGPathGetPathBoundingBox(p));
        return S_OK;
    }
    HRESULT StrokeContainsPoint(D2D_POINT at, float width, ID2D1StrokeStyle *style, const D2D_MATRIX *by, float, BOOL *does) override {
        if (!does) return E_INVALIDARG;
        *does = 0;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        *does = CGPathContainsPoint(stroked(*f, double(width), Held<Stroke>(style).get(), cg(by)), nullptr, cg(at), false);
        return S_OK;
    }
    HRESULT FillContainsPoint(D2D_POINT at, const D2D_MATRIX *by, float, BOOL *does) override {
        if (!does) return E_INVALIDARG;
        *does = 0;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        *does = CGPathContainsPoint(path(by, *f), nullptr, cg(at), f->even);
        return S_OK;
    }
    HRESULT CompareWithGeometry(ID2D1Geometry *other, const D2D_MATRIX *by, float tolerance, UINT *relation) override {
        if (!relation || !other) return E_INVALIDARG;
        *relation = 0;
        Held<GeometryCore> o(other);
        auto *f = figures(), *g = o ? o->figures() : nullptr;
        if (!f || !g) return D2DERR_WRONG_STATE;
        double t = tolerant(tolerance);
        CF<CGPathRef> a = CGPathCreateCopyByNormalizing(f->fill(), f->even), b = CGPathCreateCopyByNormalizing(g->fill(cg(by)), g->even), both = CGPathCreateCopyByIntersectingPath(a, b, false);
        double x = area(a, false, t), y = area(b, false, t), z = area(both, false, t), least = 1e-3 * std::min(x, y);
        *relation = !(z > least) ? 1 : x - z <= 1e-3 * x ? 2 : y - z <= 1e-3 * y ? 3 : 4;
        return S_OK;
    }
    HRESULT Simplify(UINT option, const D2D_MATRIX *by, float tolerance, ID2D1SimplifiedGeometrySink *sink) override {
        if (!sink || option > 1) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        Figures all;
        all.even = f->even;
        all.add(*f, cg(by));
        if (option) for (auto &o : all.list) {
            // Lines alone: each figure by itself, to keep what it is.
            CGMutablePathRef p = CGPathCreateMutable();
            CF<CGPathRef> hold(p);
            append(p, o, CGAffineTransformIdentity, false);
            Figures l = Figures::of(flat(p, tolerant(tolerance)), false);
            if (!l.list.empty()) o.segments = l.list[0].segments;
        }
        give(all, sink);
        return S_OK;
    }
    HRESULT Tessellate(const D2D_MATRIX *by, float tolerance, ID2D1TessellationSink *sink) override {
        if (!sink) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        std::vector<D2D_TRIANGLE> list;
        triangles(path(by, *f), f->even, tolerant(tolerance), list);
        if (!list.empty()) sink->AddTriangles(list.data(), UINT(list.size()));
        return S_OK;
    }
    HRESULT CombineWithGeometry(ID2D1Geometry *other, UINT mode, const D2D_MATRIX *by, float, ID2D1SimplifiedGeometrySink *sink) override {
        if (!other || !sink || mode > 3) return E_INVALIDARG;
        Held<GeometryCore> o(other);
        auto *f = figures(), *g = o ? o->figures() : nullptr;
        if (!f || !g) return D2DERR_WRONG_STATE;
        CF<CGPathRef> a = CGPathCreateCopyByNormalizing(f->fill(), f->even), b = CGPathCreateCopyByNormalizing(g->fill(cg(by)), g->even), c;
        switch (mode) {
        case 0: c = CGPathCreateCopyByUnioningPath(a, b, false); break;
        case 1: c = CGPathCreateCopyByIntersectingPath(a, b, false); break;
        case 2: c = CGPathCreateCopyBySymmetricDifferenceOfPath(a, b, false); break;
        case 3: c = CGPathCreateCopyBySubtractingPath(a, b, false); break;
        }
        if (!c) return E_OUTOFMEMORY;
        give(c, sink);
        return S_OK;
    }
    HRESULT Outline(const D2D_MATRIX *by, float, ID2D1SimplifiedGeometrySink *sink) override {
        if (!sink) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        CF<CGPathRef> p = CGPathCreateCopyByNormalizing(path(by, *f), f->even);
        give(p, sink);
        return S_OK;
    }
    HRESULT ComputeArea(const D2D_MATRIX *by, float tolerance, float *out) override {
        if (!out) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        *out = float(area(path(by, *f), f->even, tolerant(tolerance) / 10));
        return S_OK;
    }
    HRESULT ComputeLength(const D2D_MATRIX *by, float tolerance, float *out) override {
        if (!out) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        *out = float(walk(*f, cg(by), -1, tolerant(tolerance) / 100).length);
        return S_OK;
    }
    HRESULT ComputePointAtLength(float length, const D2D_MATRIX *by, float tolerance, D2D_POINT *point, D2D_POINT *tangent) override {
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        Walk w = walk(*f, cg(by), std::max(0.0, double(length)), tolerant(tolerance) / 100);
        if (point) *point = w.found ? d2(w.point) : D2D_POINT{ NAN, NAN };
        if (tangent) *tangent = w.found ? d2(w.way) : D2D_POINT{ NAN, NAN };
        return S_OK;
    }
    HRESULT Widen(float width, ID2D1StrokeStyle *style, const D2D_MATRIX *by, float, ID2D1SimplifiedGeometrySink *sink) override {
        if (!sink || !(width >= 0)) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        CF<CGPathRef> p = CGPathCreateCopyByNormalizing(stroked(*f, double(width), Held<Stroke>(style).get(), cg(by)), false);
        give(p, sink);
        return S_OK;
    }
};

class Rectangle final : public Geometry<ID2D1RectangleGeometry> { D2D_RECT v;
public:
    Rectangle(Root *r, const D2D_RECT &v) : Geometry(r), v(v) { shape = rectangle(v); }
    void GetRect(D2D_RECT *out) override { if (out) *out = v; } };
class Rounded final : public Geometry<ID2D1RoundedRectangleGeometry> { D2D_ROUNDED_RECT v;
public:
    Rounded(Root *r, const D2D_ROUNDED_RECT &v) : Geometry(r), v(v) { shape = rounded(v); }
    void GetRoundedRect(D2D_ROUNDED_RECT *out) override { if (out) *out = v; } };
class Ellipse final : public Geometry<ID2D1EllipseGeometry> { D2D_ELLIPSE v;
public:
    Ellipse(Root *r, const D2D_ELLIPSE &v) : Geometry(r), v(v) { shape = ellipse(v); }
    void GetEllipse(D2D_ELLIPSE *out) override { if (out) *out = v; } };
class Group final : public Geometry<ID2D1GeometryGroup> {
    std::vector<Ref<ID2D1Geometry>> list;
    bool made = false;
    std::mutex lock;
public:
    Group(Root *r, bool even, std::vector<Ref<ID2D1Geometry>> l) : Geometry(r), list(std::move(l)) { shape.even = even; }
    const Figures *figures() override {
        std::lock_guard hold(lock);
        if (made) return &shape;
        for (auto &g : list) { Held<GeometryCore> o(g.get()); if (!o || !o->figures()) return nullptr; }
        for (auto &g : list) shape.add(*Held<GeometryCore>(g.get())->figures(), CGAffineTransformIdentity);
        made = true;
        return &shape;
    }
    UINT GetFillMode() override { return shape.even ? 0 : 1; }
    UINT GetSourceGeometryCount() override { return UINT(list.size()); }
    void GetSourceGeometries(mbi::out<ID2D1Geometry *, mbi::times(2)> out, UINT count) override {
        for (UINT i = 0; out && i < count; i++) {
            out.to[i] = i < list.size() ? Ref<ID2D1Geometry>(list[i]).give() : nullptr;
            if (out.to[i]) host->expose_object(out.to[i], &mbi::interface<ID2D1Geometry>);
        }
    }
};
class Transformed final : public Geometry<ID2D1TransformedGeometry> {
    Ref<ID2D1Geometry> source;
    D2D_MATRIX by;
    bool made = false;
    std::mutex lock;
public:
    Transformed(Root *r, ID2D1Geometry *g, const D2D_MATRIX &by) : Geometry(r), source(Ref<ID2D1Geometry>::share(g)), by(by) {}
    const Figures *figures() override {
        std::lock_guard hold(lock);
        if (made) return &shape;
        Held<GeometryCore> o(source.get());
        auto *f = o ? o->figures() : nullptr;
        if (!f) return nullptr;
        shape.even = f->even;
        shape.add(*f, cg(by));
        made = true;
        return &shape;
    }
    void GetSourceGeometry(ID2D1Geometry **out) override { if (out) *out = Ref<ID2D1Geometry>(source).give(); }
    void GetTransform(D2D_MATRIX *out) override { if (out) *out = by; }
};

// A part of an ellipse as curves, from where the figure is.
static void arc(Figure &f, CGPoint from, const D2D_ARC &a, uint8_t flags) {
    CGPoint to = cg(a.point);
    double rx = fabs(double(a.size.width)), ry = fabs(double(a.size.height)), turn = double(a.rotationAngle) * M_PI / 180, c = cos(turn), s = sin(turn);
    if (from.x == to.x && from.y == to.y) return;
    if (!(rx > 0) || !(ry > 0)) { f.segments.push_back({ Segment::Line, flags, {}, {}, to }); return; }
    // As SVG's notes on implementation have it: the middle of the ellipse from its two points.
    double dx = (from.x - to.x) / 2, dy = (from.y - to.y) / 2, x = c * dx + s * dy, y = -s * dx + c * dy;
    double big = x * x / (rx * rx) + y * y / (ry * ry);
    if (big > 1) { rx *= sqrt(big); ry *= sqrt(big); }
    double above = rx * rx * ry * ry - rx * rx * y * y - ry * ry * x * x, below = rx * rx * y * y + ry * ry * x * x, k = sqrt(std::max(0.0, above / below));
    if ((a.arcSize == 1) == (a.sweepDirection == 1)) k = -k;
    double mx = k * rx * y / ry, my = -k * ry * x / rx, cx = c * mx - s * my + (from.x + to.x) / 2, cy = s * mx + c * my + (from.y + to.y) / 2;
    double start = atan2((y - my) / ry, (x - mx) / rx), end = atan2((-y - my) / ry, (-x - mx) / rx), all = end - start;
    if (a.sweepDirection == 1 && all < 0) all += 2 * M_PI;
    if (a.sweepDirection == 0 && all > 0) all -= 2 * M_PI;
    int parts = std::max(1, int(ceil(fabs(all) / (M_PI / 2) - 1e-9)));
    double each = all / parts, h = 4.0 / 3 * tan(each / 4);
    auto place = [&](double px, double py) { return CGPointMake(cx + c * rx * px - s * ry * py, cy + s * rx * px + c * ry * py); };
    for (int i = 0; i < parts; i++) {
        double t = start + i * each, u = t + each;
        f.segments.push_back({ Segment::Bezier, flags, place(cos(t) - h * sin(t), sin(t) + h * cos(t)), place(cos(u) + h * sin(u), sin(u) - h * cos(u)), i == parts - 1 ? to : place(cos(u), sin(u)) });
    }
}

class PathGeometry final : public Geometry<ID2D1PathGeometry1> {
    std::mutex lock;
    enum { Fresh, Opened, Closed, Failed } state = Fresh;
    class Sink final : public Object<ID2D1GeometrySink> {
        Ref<PathGeometry> path;
        Figures made;
        uint8_t flags = 0;
        bool in = false, wrong = false, closed = false;
        CGPoint at() { auto &f = made.list.back(); return f.segments.empty() ? f.start : f.segments.back().c; }
        bool can() { if (!in || closed) wrong = true; return in && !closed; }
        void push(Segment s) { if (!(std::isfinite(s.c.x) && std::isfinite(s.c.y))) { wrong = true; return; } made.list.back().segments.push_back(s); }
    public:
        explicit Sink(PathGeometry *p) : path(Ref<PathGeometry>::share(p)) {}
        ~Sink() override { if (!closed) path->finish(nullptr); }
        void SetFillMode(UINT m) override { if (made.list.empty() && !in) made.even = m == 0; else if (!closed) wrong = true; }
        void SetSegmentFlags(UINT f) override { flags = uint8_t(f & 3); }
        void BeginFigure(D2D_POINT p, UINT begin) override { if (in || closed) { wrong = true; return; } in = true; made.list.push_back({ cg(p), begin == 0, false, {} }); if (!(std::isfinite(p.x) && std::isfinite(p.y))) wrong = true; }
        void AddLines(const D2D_POINT *p, UINT n) override { if (!can() || (!p && n)) return; for (UINT i = 0; i < n; i++, made.segments++) push({ Segment::Line, flags, {}, {}, cg(p[i]) }); }
        void AddBeziers(const D2D_BEZIER *b, UINT n) override { if (!can() || (!b && n)) return; for (UINT i = 0; i < n; i++, made.segments++) push({ Segment::Bezier, flags, cg(b[i].a), cg(b[i].b), cg(b[i].c) }); }
        void EndFigure(UINT end) override { if (!can()) return; in = false; made.list.back().closed = end == 1; }
        void AddLine(D2D_POINT p) override { AddLines(&p, 1); }
        void AddBezier(const D2D_BEZIER *b) override { AddBeziers(b, 1); }
        void AddQuadraticBezier(const D2D_QUADRATIC *q) override { AddQuadraticBeziers(q, 1); }
        void AddQuadraticBeziers(const D2D_QUADRATIC *q, UINT n) override {
            if (!can() || (!q && n)) return;
            for (UINT i = 0; i < n; i++, made.segments++) {
                CGPoint p = at(), m = cg(q[i].a), e = cg(q[i].b);
                push({ Segment::Bezier, flags, { p.x + (m.x - p.x) * 2 / 3, p.y + (m.y - p.y) * 2 / 3 }, { e.x + (m.x - e.x) * 2 / 3, e.y + (m.y - e.y) * 2 / 3 }, e });
            }
        }
        void AddArc(const D2D_ARC *a) override { if (!can() || !a) return; made.segments++; arc(made.list.back(), at(), *a, flags); }
        HRESULT Close() override {
            if (closed) return D2DERR_WRONG_STATE;
            closed = true;
            if (in) wrong = true;
            path->finish(wrong ? nullptr : &made);
            return wrong ? D2DERR_WRONG_STATE : S_OK;
        }
    };
    void finish(Figures *f) { std::lock_guard hold(lock); state = f ? Closed : Failed; if (f) shape = std::move(*f); }
public:
    using Geometry::Geometry;
    const Figures *figures() override { std::lock_guard hold(lock); return state == Closed ? &shape : nullptr; }
    HRESULT Open(ID2D1GeometrySink **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        { std::lock_guard hold(lock); if (state != Fresh) return D2DERR_WRONG_STATE; state = Opened; }
        *out = new Sink(this);
        return S_OK;
    }
    HRESULT Stream(ID2D1GeometrySink *sink) override { if (!sink) return E_INVALIDARG; auto *f = figures(); if (!f) return D2DERR_WRONG_STATE; give(*f, sink); return S_OK; }
    HRESULT GetSegmentCount(UINT *out) override { if (!out) return E_INVALIDARG; auto *f = figures(); if (!f) return D2DERR_WRONG_STATE; *out = f->segments; return S_OK; }
    HRESULT GetFigureCount(UINT *out) override { if (!out) return E_INVALIDARG; auto *f = figures(); if (!f) return D2DERR_WRONG_STATE; *out = UINT(f->list.size()); return S_OK; }
    HRESULT ComputePointAndSegmentAtLength(float length, UINT first, const D2D_MATRIX *by, float tolerance, D2D_POINT_DESCRIPTION *out) override {
        if (!out) return E_INVALIDARG;
        auto *f = figures();
        if (!f) return D2DERR_WRONG_STATE;
        Walk w = walk(*f, cg(by), std::max(0.0, double(length)), tolerant(tolerance) / 100, first);
        if (!w.found) return E_INVALIDARG;
        *out = { d2(w.point), d2(w.way), w.segment, w.figure, float(w.before) };
        return S_OK;
    }
};

ID2D1RectangleGeometry *new_rectangle(Root *r, const D2D_RECT &v) { return new Rectangle(r, v); }
ID2D1RoundedRectangleGeometry *new_rounded(Root *r, const D2D_ROUNDED_RECT &v) { return new Rounded(r, v); }
ID2D1EllipseGeometry *new_ellipse(Root *r, const D2D_ELLIPSE &v) { return new Ellipse(r, v); }
ID2D1PathGeometry1 *new_path(Root *r) { return new PathGeometry(r); }
HRESULT new_group(Root *r, UINT mode, ID2D1Geometry *const *list, UINT count, ID2D1GeometryGroup **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (mode > 1 || (count && !list)) return E_INVALIDARG;
    std::vector<Ref<ID2D1Geometry>> all;
    for (UINT i = 0; i < count; i++) {
        auto *g = list[i];
        if (!g || !Held<GeometryCore>(g)) return E_INVALIDARG;
        all.push_back(Ref<ID2D1Geometry>::share(g));
    }
    *out = new Group(r, mode == 0, std::move(all));
    return S_OK;
}
HRESULT new_transformed(Root *r, ID2D1Geometry *g, const D2D_MATRIX &by, ID2D1TransformedGeometry **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!Held<GeometryCore>(g)) return E_INVALIDARG;
    *out = new Transformed(r, g, by);
    return S_OK;
}

class Mesh final : public Resource<ID2D1Mesh>, public MeshCore {
    bool opened = false;
    class Sink final : public Object<ID2D1TessellationSink> {
        Ref<Mesh> mesh;
        bool closed = false;
    public:
        explicit Sink(Mesh *m) : mesh(Ref<Mesh>::share(m)) {}
        void AddTriangles(const D2D_TRIANGLE *t, UINT n) override { if (!closed && t) mesh->list.insert(mesh->list.end(), t, t + n); }
        HRESULT Close() override { if (closed) return D2DERR_WRONG_STATE; closed = true; return S_OK; }
    };
public:
    using Resource::Resource;
    void *other(const GUID &g) override { return g == MeshCore::id ? static_cast<MeshCore *>(this) : nullptr; }
    HRESULT Open(ID2D1TessellationSink **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (std::exchange(opened, true)) return D2DERR_WRONG_STATE;
        *out = new Sink(this);
        return S_OK;
    }
};
ID2D1Mesh *new_mesh(Root *r) { return new Mesh(r); }

// Ink: a pen whose tip changes its size on the way.

class InkStyle final : public Resource<ID2D1InkStyle> {
public:
    D2D_INK_STYLE how;
    InkStyle(Root *r, const D2D_INK_STYLE &how) : Resource(r), how(how) {}
    void SetNibTransform(const D2D_MATRIX *m) override { if (m) how.nibTransform = *m; }
    void GetNibTransform(D2D_MATRIX *out) override { if (out) *out = how.nibTransform; }
    void SetNibShape(UINT v) override { how.nibShape = v; }
    UINT GetNibShape() override { return how.nibShape; }
};
ID2D1InkStyle *new_ink_style(Root *r, const D2D_INK_STYLE *how) { return new InkStyle(r, how ? *how : D2D_INK_STYLE{ 0, IDENTITY }); }

CF<CGPathRef> InkCore::path(ID2D1InkStyle *style, const CGAffineTransform &by) const {
    D2D_INK_STYLE how = { 0, IDENTITY };
    if (style) { style->GetNibTransform(&how.nibTransform); how.nibShape = style->GetNibShape(); }
    CGAffineTransform nib = cg(how.nibTransform);
    nib.tx = nib.ty = 0;
    std::vector<CGPoint> corners;
    int many = how.nibShape ? 4 : 32;
    for (int i = 0; i < many; i++) { double t = 2 * M_PI * i / many; corners.push_back(CGPointApplyAffineTransform(how.nibShape ? CGPointMake(i == 0 || i == 3 ? 1 : -1, i < 2 ? 1 : -1) : CGPointMake(cos(t), sin(t)), nib)); }
    CGMutablePathRef p = CGPathCreateMutable();
    struct At { double x, y, r; };
    At last = { double(start.x), double(start.y), double(start.radius) };
    // What the tip covers between two places: the hull of both, all of them turning the same way.
    auto between = [&](const At &a, const At &b) {
        std::vector<CGPoint> all;
        for (auto &c : corners) { all.push_back({ a.x + c.x * a.r, a.y + c.y * a.r }); all.push_back({ b.x + c.x * b.r, b.y + c.y * b.r }); }
        std::sort(all.begin(), all.end(), [](CGPoint u, CGPoint v) { return u.x < v.x || (u.x == v.x && u.y < v.y); });
        std::vector<CGPoint> hull;
        for (int side = 0; side < 2; side++) {
            size_t from = hull.size();
            for (auto &c : all) {
                while (hull.size() >= from + 2 && cross({ hull.back().x - hull[hull.size() - 2].x, hull.back().y - hull[hull.size() - 2].y }, { c.x - hull.back().x, c.y - hull.back().y }) <= 0) hull.pop_back();
                hull.push_back(c);
            }
            hull.pop_back();
            std::reverse(all.begin(), all.end());
        }
        if (hull.size() > 2) { CGPathAddLines(p, &by, hull.data(), hull.size()); CGPathCloseSubpath(p); }
    };
    if (list.empty()) between(last, last);
    for (auto &s : list) {
        At first = last;
        for (int i = 1; i <= 24; i++) {
            double t = i / 24.0, u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
            At next = { a * first.x + b * double(s.a.x) + c * double(s.b.x) + d * double(s.c.x), a * first.y + b * double(s.a.y) + c * double(s.b.y) + d * double(s.c.y), a * first.r + b * double(s.a.radius) + c * double(s.b.radius) + d * double(s.c.radius) };
            between(last, next);
            last = next;
        }
    }
    return CF<CGPathRef>(p);
}
class Ink final : public Resource<ID2D1Ink>, public InkCore {
public:
    using Resource::Resource;
    void *other(const GUID &g) override { return g == InkCore::id ? static_cast<InkCore *>(this) : nullptr; }
    void SetStartPoint(const D2D_INK_POINT *p) override { if (p) start = *p; }
    D2D_INK_POINT *GetStartPoint(D2D_INK_POINT *out) override { *out = start; return out; }
    HRESULT AddSegments(const D2D_INK_SEGMENT *s, UINT n) override { if (!s && n) return E_INVALIDARG; list.insert(list.end(), s, s + n); return S_OK; }
    HRESULT RemoveSegmentsAtEnd(UINT n) override { if (n > list.size()) return E_INVALIDARG; list.resize(list.size() - n); return S_OK; }
    HRESULT SetSegments(UINT from, const D2D_INK_SEGMENT *s, UINT n) override { if (from > list.size() || (!s && n)) return E_INVALIDARG; if (from + size_t(n) > list.size()) list.resize(from + size_t(n)); std::copy(s, s + n, list.begin() + from); return S_OK; }
    HRESULT SetSegmentAtEnd(const D2D_INK_SEGMENT *s) override { if (!s || list.empty()) return E_INVALIDARG; list.back() = *s; return S_OK; }
    UINT GetSegmentCount() override { return UINT(list.size()); }
    HRESULT GetSegments(UINT from, D2D_INK_SEGMENT *to, UINT n) override { if (!to || from + size_t(n) > list.size()) return E_INVALIDARG; std::copy_n(list.begin() + from, n, to); return S_OK; }
    HRESULT StreamAsGeometry(ID2D1InkStyle *style, const D2D_MATRIX *by, float, ID2D1SimplifiedGeometrySink *sink) override { if (!sink) return E_INVALIDARG; CF<CGPathRef> p = CGPathCreateCopyByNormalizing(path(style, cg(by)), false); give(p, sink); return S_OK; }
    HRESULT GetBounds(ID2D1InkStyle *style, const D2D_MATRIX *by, D2D_RECT *out) override { if (!out) return E_INVALIDARG; *out = d2(CGPathGetPathBoundingBox(path(style, cg(by)))); return S_OK; }
};
ID2D1Ink *new_ink(Root *r, const D2D_INK_POINT &start) { auto *i = new Ink(r); i->start = start; return i; }

} // namespace d2
