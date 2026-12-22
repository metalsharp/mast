// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What a pen covers. The work is done in the pen's own space, where its tip is a circle: the line's points are taken
// there, a polygon is made for each segment, join and cap, and those go to the device. All turn the same way, so filled
// together, by winding, they are the stroke.
#include "gdiplus.hpp"

std::vector<REAL> Pen::pattern() const {
    switch (dash) {
        case DashDash: return { 3, 1 };
        case DashDot: return { 1, 1 };
        case DashDashDot: return { 3, 1, 1, 1 };
        case DashDashDotDot: return { 3, 1, 1, 1, 1, 1 };
        case DashCustom: return dashes;
        default: return {};
    }
}
void CustomCap::shape() {
    if (!arrow) return;
    fill.reset(); line.reset();
    Path p;
    if (filled) {
        PointF v[] = { { 0, 0 }, { -width / 2, -height }, { 0, middle - height }, { width / 2, -height } };
        p.fill = FillWinding;
        p.polygon(v, 4);
        fill = p;
        inset = std::max(0.f, height - middle);
    } else {
        PointF v[] = { { -width / 2, -height }, { 0, 0 }, { width / 2, -height } };
        p.lines(v, 3);
        line = p;
        inset = 0;
    }
}

namespace {
constexpr double PI = 3.14159265358979323846;
Pt normal(Pt d) { return { -d.y, d.x }; }

struct Space { Xform to; double width = 1; double device = 1; };      // the pen's space to the device's directions, the pen's width there and on the device
Space space_of(const Pen &pen, const StrokeTo &to) {
    Space s;
    Xform m = to.m;
    m.e = m.f = 0;
    if (pen.unit != UnitWorld) {
        double k = pen.unit == UnitPoint ? 1 / 72.0 : pen.unit == UnitInch ? 1 : pen.unit == UnitDocument ? 1 / 300.0 : pen.unit == UnitMillimeter ? 1 / 25.4 : 0;
        m = k ? scaled(to.dpi_x * k, to.dpi_y * k) : Xform{};
    }
    Xform own = pen.m;
    own.e = own.f = 0;
    s.to = then(own, m);
    s.width = std::abs(double(pen.width));
    double k = std::sqrt(std::abs(s.to.det()));
    s.device = s.width * k;
    if (!s.to.invertible()) { s.to = {}; s.width = s.device = 1; }
    else if (to.least && s.device < 1) { s.width = 1 / k; s.device = 1; }
    return s;
}

class Stroker {
    const Pen &pen;
    Shape &out;
    Space space;
    double r;
    int steps;
public:
    Stroker(const Pen &pen, const Space &space, Shape &out) : pen(pen), out(out), space(space), r(space.width / 2) {
        steps = std::clamp(as_int(std::ceil(PI / std::acos(1 - std::min(0.9, 0.1 / std::max(0.2, space.device / 2))))), 4, 256);
    }
    void add(std::vector<Pt> p) {
        double area = 0;
        for (auto &q : p) q = space.to.vector(q);
        for (size_t i = 0; i < p.size(); i++) area += cross(p[i], p[(i + 1) % p.size()]);
        if (area < 0) std::reverse(p.begin(), p.end());
        if (area != 0) out.add(std::move(p));
    }
    // From one direction to another about a point, the short way.
    void fan(Pt at, Pt from, Pt to, double radius) {
        double a = std::atan2(from.y, from.x), b = std::atan2(to.y, to.x), turn = b - a;
        if (turn > PI + 1e-9) turn -= 2 * PI;
        if (turn < -PI - 1e-9) turn += 2 * PI;
        int n = std::max(1, as_int(std::ceil(std::abs(turn) / PI * steps)));
        std::vector<Pt> p{ at };
        for (int i = 0; i <= n; i++) { double t = a + turn * i / n; p.push_back(at + Pt{ std::cos(t), std::sin(t) } * radius); }
        add(std::move(p));
    }
    void circle(Pt at, double radius) {
        std::vector<Pt> p;
        for (int i = 0; i < 2 * steps; i++) p.push_back(at + Pt{ std::cos(PI * i / steps), std::sin(PI * i / steps) } * radius);
        add(std::move(p));
    }
    void join(Pt v, Pt d0, Pt d1) {
        double turn = cross(d0, d1), along = dot(d0, d1);
        if (std::abs(turn) < 1e-9 && along > 0) return;
        double side = turn > 0 ? -1 : 1;
        Pt n0 = normal(d0) * side, n1 = normal(d1) * side, a = v + n0 * r, b = v + n1 * r;
        if (pen.join == JoinRound) { if (along < -1 + 1e-12) fan(v, n0, d0, r), fan(v, d0, n1, r); else fan(v, n0, n1, r); return; }
        double limit = std::max(1.0, double(pen.miter)), ratio = 1 / std::sqrt(std::max(1e-12, (1 + along) / 2));
        if (pen.join == JoinBevel || (pen.join == JoinMiterClipped && ratio > limit)) { add({ v, a, b }); return; }
        if (ratio <= limit) { add({ v, a, v + (n0 + n1) * (r / (1 + along)), b }); return; }
        // A corner that is cut off where the miter's limit is.
        if (ratio > 1e4) { add({ v, a, a + d0 * (limit * r), b + d0 * (limit * r), b }); return; }
        Pt tip = v + (n0 + n1) * (r / (1 + along)), u = (tip - v) * (1 / length(tip - v));
        double p = dot(a - v, u), t = std::clamp((limit * r - p) / (length(tip - v) - p), 0.0, 1.0);
        add({ v, a, a + (tip - a) * t, b + (tip - b) * t, b });
    }
    void cap(INT kind, const CustomCap *custom, Pt e, Pt d) {
        Pt n = normal(d) * r;
        double w = 2 * r;
        switch (kind) {
            case CapSquare: add({ e + n, e + n + d * r, e - n + d * r, e - n }); break;
            case CapRound: fan(e, normal(d), d, r); fan(e, d, normal(d) * -1, r); break;
            case CapTriangle: add({ e + n, e + d * r, e - n }); break;
            case CapSquareAnchor: { Pt a = d * (w * std::sqrt(0.5)), b = normal(a); add({ e + a + b, e + a - b, e - a - b, e - a + b }); break; }
            case CapRoundAnchor: circle(e, w); break;
            case CapDiamondAnchor: add({ e + d * w, e + n * 2, e - d * w, e - n * 2 }); break;
            case CapArrowAnchor: { Pt base = e - d * (w * std::sqrt(3.0)); add({ e, base + n * 2, base - n * 2 }); break; }
            case CapCustom: if (custom) {
                double k = w * custom->scale;
                Pt x = normal(d) * -k, y = d * k;
                Xform to{ x.x, x.y, y.x, y.y, e.x, e.y };
                if (custom->fill) for (auto &f : flatten(*custom->fill, to, 0.05 * space.width / std::max(1.0, space.device))) if (f.points.size() > 2) add(std::move(f.points));
                if (custom->line) {
                    Pen own;
                    own.start = custom->start; own.end = custom->end; own.join = custom->join; own.miter = custom->miter;
                    Xform linear = then(to, space.to);
                    Shape s = stroke(*custom->line, own, { linear, 96, 96, 1, true });
                    for (auto &p : s.polygons) out.add(std::move(p));
                }
            } break;
            default: break;
        }
    }
    // How much of the line's end its cap takes the place of.
    double shorter(INT kind, const CustomCap *custom) const {
        double w = 2 * r;
        if (kind == CapArrowAnchor) return w * std::sqrt(3.0) * 0.5;
        if (kind == CapCustom && custom) return custom->inset * custom->scale * w;
        return 0;
    }
    static double total(const std::vector<Pt> &p) { double n = 0; for (size_t i = 1; i < p.size(); i++) n += length(p[i] - p[i - 1]); return n; }
    static std::vector<Pt> part(const std::vector<Pt> &p, double from, double to) {
        std::vector<Pt> out;
        double at = 0;
        for (size_t i = 1; i < p.size(); i++) {
            double n = length(p[i] - p[i - 1]);
            if (n <= 0) continue;
            double a = std::max(from, at), b = std::min(to, at + n);
            if (a < b || (a == b && out.empty() && from == to)) {
                if (out.empty()) out.push_back(p[i - 1] + (p[i] - p[i - 1]) * ((a - at) / n));
                out.push_back(b == at + n ? p[i] : p[i - 1] + (p[i] - p[i - 1]) * ((b - at) / n));
            }
            at += n;
        }
        return out;
    }
    // A band beside the line: from `lo` to `hi` of its middle, its corners mitered.
    void ribbon(const std::vector<Pt> &p, bool closed, double lo, double hi) {
        size_t n = p.size(), segments = closed ? n : n - 1;
        std::vector<Pt> d(segments);
        for (size_t i = 0; i < segments; i++) { Pt v = p[(i + 1) % n] - p[i]; d[i] = v * (1 / length(v)); }
        auto corner = [&](size_t i, size_t segment) {
            bool two = closed || (i > 0 && i < n - 1);
            Pt n1 = normal(d[segment]);
            if (!two) return n1;
            Pt n0 = normal(d[(i + segments - 1) % segments]);
            Pt n2 = normal(d[i % segments]);
            double k = 1 + dot(n0, n2);
            return k > 0.02 ? (n0 + n2) * (1 / k) : n1;
        };
        for (size_t i = 0; i < segments; i++) {
            size_t j = (i + 1) % n;
            Pt a = corner(i, i), b = corner(closed ? j : i + 1, i);
            add({ p[i] + a * lo, p[i] + a * hi, p[j] + b * hi, p[j] + b * lo });
        }
    }
    void line(const std::vector<Pt> &p, bool closed, INT start, const CustomCap *custom_start, INT end, const CustomCap *custom_end) {
        size_t n = p.size();
        if (n < 2) {
            if (n == 1 && (start == CapRound || end == CapRound)) circle(p[0], r);
            return;
        }
        double lo = -r, hi = r;
        if (pen.align == 1 && closed) {
            double area = 0;
            for (size_t i = 0; i < n; i++) area += cross(p[i], p[(i + 1) % n]);
            lo = area > 0 ? 0 : -2 * r;
            hi = lo + 2 * r;
        }
        if (pen.compound.size() > 1) {
            for (size_t i = 0; i + 1 < pen.compound.size(); i += 2) ribbon(p, closed, lo + 2 * r * pen.compound[i], lo + 2 * r * pen.compound[i + 1]);
        } else if (lo != -r) ribbon(p, closed, lo, hi);
        else {
            size_t segments = closed ? n : n - 1;
            Pt before{};
            for (size_t i = 0; i < segments; i++) {
                Pt a = p[i], b = p[(i + 1) % n], v = b - a, d = v * (1 / length(v)), m = normal(d) * r;
                add({ a + m, b + m, b - m, a - m });
                if (i) join(a, before, d);
                before = d;
            }
            if (closed) { Pt v = p[1] - p[0]; join(p[0], before, v * (1 / length(v))); }
        }
        if (closed) return;
        auto way = [](Pt from, Pt to) { Pt v = to - from; return v * (1 / length(v)); };
        cap(start, custom_start, p[0], way(p[1], p[0]));
        cap(end, custom_end, p[n - 1], way(p[n - 2], p[n - 1]));
    }
    // The line's dashes: where each begins and ends, and whether the line itself does there.
    static void dashes(const std::vector<REAL> &pattern, double unit, double offset, double whole, const std::function<void(double, double)> &each) {
        double sum = 0;
        for (auto v : pattern) sum += v;
        if (pattern.size() & 1) sum *= 2;
        if (!(sum > 0) || whole / (sum * unit) > 200000) { each(0, whole); return; }
        double at = std::fmod(offset, sum);
        if (at < 0) at += sum;
        size_t i = 0;
        while (at >= pattern[i % pattern.size()]) { at -= pattern[i % pattern.size()]; i++; }
        double from = -at * unit;
        while (from < whole) {
            double to = from + pattern[i % pattern.size()] * unit;
            if (!(i & 1) && to > 0) each(std::max(0.0, from), std::min(whole, to));
            from = to;
            i++;
        }
    }
    void figure(std::vector<Pt> p, bool closed) {
        auto pattern = pen.pattern();
        const CustomCap *cs = pen.custom_start.get(), *ce = pen.custom_end.get();
        INT start = pen.start, end = pen.end;
        if (!closed && p.size() > 1) {
            // The caps that stand on the line's very ends are drawn there, and the line ends before them.
            double a = shorter(start, cs), b = shorter(end, ce), whole = total(p);
            if (a > 0 || b > 0) {
                auto way = [](Pt from, Pt to) { Pt v = to - from; return v * (1 / length(v)); };
                size_t n = p.size();
                if (a > 0) { cap(start, cs, p[0], way(p[1], p[0])); start = start == CapCustom ? cs->base : CapFlat; }
                if (b > 0) { cap(end, ce, p[n - 1], way(p[n - 2], p[n - 1])); end = end == CapCustom ? ce->base : CapFlat; }
                if (a + b >= whole) return;
                p = part(p, a, whole - b);
            }
        }
        if (pattern.empty() || p.size() < 2) { line(p, closed, start, cs, end, ce); return; }
        if (closed) p.push_back(p[0]);
        double whole = total(p), unit = 2 * r;
        INT dash = pen.dash_cap;
        double inset = dash == CapRound || dash == CapTriangle ? r : 0;
        dashes(pattern, unit, pen.offset, whole, [&](double from, double to) {
            bool first = !closed && from <= 0, last = !closed && to >= whole;
            double a = first ? from : from + inset, b = last ? to : to - inset;
            if (a >= b) {
                double middle = (from + to) / 2;
                if (dash == CapRound) { auto q = part(p, middle, middle); if (!q.empty()) circle(q[0], r); return; }
                a = b = middle;
                if (dash != CapTriangle) return;
                a -= 1e-3 * r; b += 1e-3 * r;
            }
            auto q = part(p, a, b);
            if (q.size() > 1) line(q, false, first ? start : dash, first ? cs : nullptr, last ? end : dash, last ? ce : nullptr);
        });
    }
};
std::vector<Pt> without_repeats(const std::vector<Pt> &p, bool closed) {
    // Points are floats, so two that should be one differ by what a float of their size can't hold.
    std::vector<Pt> out;
    double least = 1e-6;
    for (auto q : p) least = std::max(least, 5e-7 * std::max(std::abs(q.x), std::abs(q.y)));
    for (auto q : p) if (out.empty() || length(q - out.back()) > least) out.push_back(q);
    if (closed) while (out.size() > 1 && length(out.back() - out[0]) <= least) out.pop_back();
    return out;
}
}

Shape stroke(const Path &path, const Pen &pen, const StrokeTo &to) {
    Shape out;
    out.winding = true;
    Space space = space_of(pen, to);
    Xform back = space.to.inverse();
    Stroker s(pen, space, out);
    for (auto &f : flatten(path, to.m, to.least ? 0.1 : 0.02)) {
        auto p = without_repeats(f.points, f.closed);
        for (auto &q : p) q = back.vector(q);
        bool closed = f.closed && f.points.size() > 2 && p.size() > 1;
        s.figure(std::move(p), closed);
    }
    return out;
}

bool thin(const Path &path, const Pen &pen, const StrokeTo &to, const Box &within, Scans &out) {
    Space space = space_of(pen, to);
    if (space.device > 1.0001 || pen.compound.size() > 1 || (pen.start & CapNoAnchor && pen.start != CapNoAnchor) || (pen.end & CapNoAnchor && pen.end != CapNoAnchor)) return false;
    std::vector<std::pair<int, int>> pixels;    // y, x
    auto floor = [](double v) { return as_int(std::floor(std::clamp(v + 1e-6, double(-FARTHEST), double(FARTHEST)))); };
    auto line = [&](Pt a, Pt b, bool last) {
        int ax = floor(a.x), ay = floor(a.y), bx = floor(b.x), by = floor(b.y);
        double dx = b.x - a.x, dy = b.y - a.y;
        bool flat = std::abs(dx) >= std::abs(dy);
        int from = flat ? ax : ay, until = flat ? bx : by, step = until >= from ? 1 : -1;
        int least = flat ? within.l : within.t, most = (flat ? within.r : within.b) - 1;
        int lo = std::min(flat ? ay : ax, flat ? by : bx), hi = std::max(flat ? ay : ax, flat ? by : bx);
        int end = until;
        if (!last && end != from) end -= step;
        if (step > 0) { from = std::max(from, least); end = std::min(end, most); } else { from = std::min(from, most); end = std::max(end, least); }
        for (int i = from; step > 0 ? i <= end : i >= end; i += step) {
            double v = flat ? (dx ? a.y + (i + 0.5 - a.x) * dy / dx : a.y) : a.x + (i + 0.5 - a.y) * dx / dy;
            int j = std::clamp(floor(v), lo, hi);
            if (flat) { if (j >= within.t && j < within.b) pixels.push_back({ j, i }); }
            else if (j >= within.l && j < within.r) pixels.push_back({ i, j });
        }
    };
    auto pattern = pen.pattern();
    for (auto &f : flatten(path, to.m, 0.25)) {
        auto p = without_repeats(f.points, false);
        if (f.closed && p.size() > 1 && length(p.back() - p[0]) > 1e-6) p.push_back(p[0]);
        if (p.size() < 2) continue;
        if (pattern.empty()) { for (size_t i = 1; i < p.size(); i++) line(p[i - 1], p[i], true); continue; }
        double whole = Stroker::total(p);
        Stroker::dashes(pattern, 1, pen.offset, whole, [&](double from, double until) {
            auto q = Stroker::part(p, from, until);
            for (size_t i = 1; i < q.size(); i++) line(q[i - 1], q[i], i + 1 < q.size() || until >= whole);
        });
    }
    std::sort(pixels.begin(), pixels.end());
    pixels.erase(std::unique(pixels.begin(), pixels.end()), pixels.end());
    for (size_t i = 0; i < pixels.size();) {
        int y = pixels[i].first;
        std::vector<int> x;
        for (; i < pixels.size() && pixels[i].first == y; i++) {
            if (!x.empty() && x.back() == pixels[i].second) x.back()++;
            else { x.push_back(pixels[i].second); x.push_back(pixels[i].second + 1); }
        }
        out.add(y, y + 1, std::move(x));
    }
    return true;
}
