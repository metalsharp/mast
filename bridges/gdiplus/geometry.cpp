// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Transforms, building and flattening paths, and polygons.
#include "gdiplus.hpp"

constexpr double PI = 3.14159265358979323846;

Xform turned(double degrees) {
    // Quarter turns are exact.
    double r = std::fmod(degrees, 360);
    if (r < 0) r += 360;
    double s = r == 0 || r == 180 ? 0 : r == 90 ? 1 : r == 270 ? -1 : std::sin(r * PI / 180), c = r == 90 || r == 270 ? 0 : r == 0 ? 1 : r == 180 ? -1 : std::cos(r * PI / 180);
    return { c, s, -s, c, 0, 0 };
}
std::vector<PointF> real(const PointI *p, INT n) {
    std::vector<PointF> v(size_t(n > 0 ? n : 0));
    for (size_t i = 0; i < v.size(); i++) v[i] = { REAL(p[i].X), REAL(p[i].Y) };
    return v;
}

void Path::line(PointF p) {
    if (!open) return start(p);
    points.push_back(p);
    types.push_back(PointLine);
}
void Path::bezier(PointF b, PointF c, PointF d) { for (auto p : { b, c, d }) { points.push_back(p); types.push_back(PointBezier); } }
void Path::close() { if (!types.empty()) types.back() |= PointClose; open = false; }
void Path::lines(const PointF *p, size_t n) {
    // A figure that goes on from its own last point has that once.
    for (size_t i = 0; i < n; i++) if (i || !open || !(points.back() == p[0])) line(p[i]);
}
void Path::polygon(const PointF *p, size_t n) {
    open = false;
    for (size_t i = 0; i < n; i++) line(p[i]);
    close();
}
void Path::rect(const RectF &r) {
    PointF p[] = { { r.X, r.Y }, { r.X + r.Width, r.Y }, { r.X + r.Width, r.Y + r.Height }, { r.X, r.Y + r.Height } };
    polygon(p, 4);
}
namespace {
// The Bézier curves of an arc: the angles are those of the ellipse as it is seen, not of the circle that it is made from.
std::vector<PointF> arc_points(const RectF &r, double start, double sweep) {
    double rx = r.Width / 2, ry = r.Height / 2, cx = r.X + rx, cy = r.Y + ry;
    sweep = std::clamp(sweep, -360.0, 360.0);
    auto parameter = [&](double degrees) {
        double a = degrees * PI / 180, turns = std::floor((a + PI) / (2 * PI));
        double inner = a - turns * 2 * PI;
        return std::atan2(rx * std::sin(inner), ry * std::cos(inner)) + turns * 2 * PI;
    };
    double a = parameter(start), b = std::abs(sweep) >= 360 ? a + (sweep > 0 ? 2 : -2) * PI : parameter(start + sweep);
    int n = std::max(1, as_int(std::ceil(std::abs(b - a) / (PI / 2) - 1e-6)));
    double step = (b - a) / n, k = 4.0 / 3 * std::tan(step / 4);
    std::vector<PointF> v;
    auto at = [&](double x, double y) { return PointF{ REAL(cx + rx * x), REAL(cy + ry * y) }; };
    v.push_back(at(std::cos(a), std::sin(a)));
    for (int i = 0; i < n; i++) {
        double p = a + step * i, q = p + step;
        v.push_back(at(std::cos(p) - k * std::sin(p), std::sin(p) + k * std::cos(p)));
        v.push_back(at(std::cos(q) + k * std::sin(q), std::sin(q) - k * std::cos(q)));
        v.push_back(at(std::cos(q), std::sin(q)));
    }
    return v;
}
}
void Path::ellipse(const RectF &r) {
    open = false;
    auto v = arc_points(r, 0, 360);
    v.back() = v.front();
    start(v[0]);
    for (size_t i = 1; i + 2 < v.size(); i += 3) bezier(v[i], v[i + 1], v[i + 2]);
    close();
}
void Path::arc(const RectF &r, double from, double sweep) {
    auto v = arc_points(r, from, sweep);
    if (!open || !(points.back() == v[0])) line(v[0]);
    for (size_t i = 1; i + 2 < v.size(); i += 3) bezier(v[i], v[i + 1], v[i + 2]);
}
void Path::pie(const RectF &r, double from, double sweep) {
    open = false;
    start({ r.X + r.Width / 2, r.Y + r.Height / 2 });
    arc(r, from, sweep);
    close();
}
// A cardinal spline: at each point the curve goes along the line between its neighbours.
void Path::curve(const PointF *p, size_t n, size_t from, size_t segments, double tension) {
    auto slope = [&](size_t i) { Pt a = pt(p[i ? i - 1 : 0]), b = pt(p[std::min(n - 1, i + 1)]); return (b - a) * (tension / 3); };
    if (!open || !(points.back() == p[from])) line(p[from]);
    for (size_t i = from; i < from + segments; i++) bezier(pf(pt(p[i]) + slope(i)), pf(pt(p[i + 1]) - slope(i + 1)), p[i + 1]);
}
void Path::closed_curve(const PointF *p, size_t n, double tension) {
    open = false;
    auto slope = [&](size_t i) { return (pt(p[(i + 1) % n]) - pt(p[(i + n - 1) % n])) * (tension / 3); };
    start(p[0]);
    for (size_t i = 0; i < n; i++) { size_t j = (i + 1) % n; bezier(pf(pt(p[i]) + slope(i)), pf(pt(p[j]) - slope(j)), p[j]); }
    close();
}
void Path::add(const Path &o, bool connect) {
    if (o.points.empty()) return;
    auto other = o;                     // it may be this one
    size_t at = 0;
    if (connect && open && !points.empty()) {
        if (points.back() == other.points[0]) { types.back() |= other.types[0] & (PointClose | PointMarker); at = 1; }
        else other.types[0] = BYTE((other.types[0] & ~PointKind) | PointLine);
    }
    points.insert(points.end(), other.points.begin() + long(at), other.points.end());
    types.insert(types.end(), other.types.begin() + long(at), other.types.end());
    open = !(types.back() & PointClose);
}
void Path::transform(const Xform &m) { for (auto &p : points) p = pf(m(pt(p))); }

namespace {
void flatten_curve(Pt a, Pt b, Pt c, Pt d, double flatness, std::vector<Pt> &out) {
    // How many equal steps keep the chords within the flatness: from the curve's second differences.
    double far = std::max(length(a - b * 2 + c), length(b - c * 2 + d));
    int n = std::isfinite(far) ? int(std::min(512.0, std::ceil(std::sqrt(0.75 * far / std::max(flatness, 1e-3))))) : 1;
    n = std::clamp(n, 1, 512);
    for (int i = 1; i <= n; i++) {
        double t = double(i) / n, u = 1 - t;
        out.push_back(i == n ? d : a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t));
    }
}
}
std::vector<Figure> flatten(const Path &p, const Xform &m, double flatness) {
    std::vector<Figure> out;
    for (size_t i = 0; i < p.points.size(); i++) {
        BYTE type = p.types[i], kind = type & PointKind;
        if (kind == PointStart || out.empty()) { out.push_back({ { m(pt(p.points[i])) }, false }); }
        else if (kind == PointBezier && i + 2 < p.points.size()) {
            flatten_curve(out.back().points.back(), m(pt(p.points[i])), m(pt(p.points[i + 1])), m(pt(p.points[i + 2])), flatness, out.back().points);
            i += 2;
            type = p.types[i];
        } else out.back().points.push_back(m(pt(p.points[i])));
        if (type & PointClose) out.back().closed = true;
        // What follows a closed figure without a start begins where that one ended.
        if (type & PointClose && i + 1 < p.points.size() && (p.types[i + 1] & PointKind) != PointStart) out.push_back({ { out.back().points.back() }, false });
    }
    return out;
}
Shape shape_of(const Path &p, const Xform &m, double flatness) {
    Shape s;
    s.winding = p.fill == FillWinding;
    for (auto &f : flatten(p, m, flatness)) s.add(std::move(f.points));
    return s;
}
Path path_of(const Shape &s) {
    Path p;
    p.fill = s.winding ? FillWinding : FillAlternate;
    for (auto &poly : s.polygons) { std::vector<PointF> v; for (auto q : poly) v.push_back(pf(q)); p.polygon(v.data(), v.size()); }
    return p;
}
// The outer edge of a shape's polygons, without what is inside: Core Graphics finds it.
Path outline_of(const Shape &s) {
    Held<CGMutablePathRef> path = CGPathCreateMutable();
    for (auto &poly : s.polygons) {
        CGPathMoveToPoint(path, nullptr, poly[0].x, poly[0].y);
        for (size_t i = 1; i < poly.size(); i++) CGPathAddLineToPoint(path, nullptr, poly[i].x, poly[i].y);
        CGPathCloseSubpath(path);
    }
    Held<CGPathRef> clean = CGPathCreateCopyByNormalizing(path, !s.winding);
    __block Path out;
    out.fill = FillWinding;
    CGPathApplyWithBlock(clean ? CGPathRef(clean) : CGPathRef(path), ^(const CGPathElement *e) {
        auto at = [&](int i) { return PointF{ REAL(e->points[i].x), REAL(e->points[i].y) }; };
        switch (e->type) {
            case kCGPathElementMoveToPoint: out.start(at(0)); break;
            case kCGPathElementAddLineToPoint: out.line(at(0)); break;
            case kCGPathElementAddQuadCurveToPoint: { PointF a = out.points.back(), q = at(0), d = at(1); out.bezier({ a.X + (q.X - a.X) * 2 / 3, a.Y + (q.Y - a.Y) * 2 / 3 }, { d.X + (q.X - d.X) * 2 / 3, d.Y + (q.Y - d.Y) * 2 / 3 }, d); break; }
            case kCGPathElementAddCurveToPoint: out.bezier(at(0), at(1), at(2)); break;
            case kCGPathElementCloseSubpath:
                // The first point isn't there again at the end.
                if (out.points.size() > 1) {
                    size_t first = out.points.size() - 1;
                    while (first && (out.types[first] & PointKind) != PointStart) first--;
                    if (out.points.back() == out.points[first] && (out.types.back() & PointKind) == PointLine) { out.points.pop_back(); out.types.pop_back(); }
                }
                out.close();
                break;
        }
    });
    return out;
}
RectF bounds_of(const Path &p, const Xform &m) {
    if (p.points.empty()) return {};
    double l = INFINITY, t = INFINITY, r = -INFINITY, b = -INFINITY;
    for (auto q : p.points) { Pt x = m(pt(q)); l = std::min(l, x.x); t = std::min(t, x.y); r = std::max(r, x.x); b = std::max(b, x.y); }
    return { REAL(l), REAL(t), REAL(r - l), REAL(b - t) };
}
bool inside(const Shape &s, Pt p) {
    int turns = 0;
    for (auto &poly : s.polygons)
        for (size_t i = 0; i < poly.size(); i++) {
            Pt a = poly[i], b = poly[(i + 1) % poly.size()];
            if ((a.y <= p.y) == (b.y <= p.y)) continue;
            if (a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y) <= p.x) turns += a.y < b.y ? 1 : -1;
        }
    return s.winding ? turns != 0 : turns & 1;
}
Box bounds_of(const Shape &s) {
    double l = INFINITY, t = INFINITY, r = -INFINITY, b = -INFINITY;
    for (auto &poly : s.polygons) for (auto p : poly) { l = std::min(l, p.x); t = std::min(t, p.y); r = std::max(r, p.x); b = std::max(b, p.y); }
    if (!(l <= r) || !(t <= b)) return {};
    auto cut = [](double v) { return as_int(std::clamp(v, double(-FARTHEST), double(FARTHEST))); };
    return { cut(std::floor(l)), cut(std::floor(t)), cut(std::ceil(r)), cut(std::ceil(b)) };
}
