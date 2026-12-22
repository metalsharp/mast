// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Shapes to pixels: whole ones, those whose middle is in the shape, with a left or top edge belonging to it and a right
// or bottom one not; or a mask of how much of each is covered, which Core Graphics makes.
#include "gdiplus.hpp"

Box Scans::bounds() const {
    if (bands.empty()) return {};
    Box b{ FARTHEST * 2, bands.front().t, -FARTHEST * 2, bands.back().b };
    for (auto &x : bands) { b.l = std::min(b.l, x.x.front()); b.r = std::max(b.r, x.x.back()); }
    return b;
}
std::vector<Box> Scans::boxes() const {
    std::vector<Box> v;
    for (auto &b : bands) for (size_t i = 0; i + 1 < b.x.size(); i += 2) v.push_back({ b.x[i], b.t, b.x[i + 1], b.b });
    return v;
}
void Scans::add(int t, int b, std::vector<int> x) {
    if (t >= b || x.empty()) return;
    if (!bands.empty() && bands.back().b == t && bands.back().x == x) bands.back().b = b;
    else bands.push_back({ t, b, std::move(x) });
}
const Scans::Band *Scans::at(int y) const {
    auto i = std::upper_bound(bands.begin(), bands.end(), y, [](int v, const Band &b) { return v < b.b; });
    return i != bands.end() && i->t <= y ? &*i : nullptr;
}
bool Scans::has(int x, int y) const {
    auto *b = at(y);
    if (!b) return false;
    for (size_t i = 0; i + 1 < b->x.size(); i += 2) if (x >= b->x[i] && x < b->x[i + 1]) return true;
    return false;
}
bool Scans::operator==(const Scans &o) const {
    if (bands.size() != o.bands.size()) return false;
    for (size_t i = 0; i < bands.size(); i++) if (bands[i].t != o.bands[i].t || bands[i].b != o.bands[i].b || bands[i].x != o.bands[i].x) return false;
    return true;
}

namespace {
bool wanted(bool a, bool b, INT how) {
    switch (how) {
        case CombineReplace: return b;
        case CombineIntersect: return a && b;
        case CombineUnion: return a || b;
        case CombineXor: return a != b;
        case CombineExclude: return a && !b;
        default: return b && !a;
    }
}
std::vector<int> merged(const std::vector<int> &a, const std::vector<int> &b, INT how) {
    std::vector<int> out;
    size_t i = 0, j = 0;
    bool on = false;
    while (i < a.size() || j < b.size()) {
        int x = std::min(i < a.size() ? a[i] : INT32_MAX, j < b.size() ? b[j] : INT32_MAX);
        while (i < a.size() && a[i] == x) i++;
        while (j < b.size() && b[j] == x) j++;
        bool now = wanted(i & 1, j & 1, how);
        if (now != on) { out.push_back(x); on = now; }
    }
    return out;
}
}
Scans combine(const Scans &a, const Scans &b, INT how) {
    static const std::vector<int> none;
    Scans out;
    std::vector<int> ys;
    for (auto *s : { &a, &b }) for (auto &x : s->bands) { ys.push_back(x.t); ys.push_back(x.b); }
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    size_t i = 0, j = 0;
    for (size_t k = 0; k + 1 < ys.size(); k++) {
        int y = ys[k];
        while (i < a.bands.size() && a.bands[i].b <= y) i++;
        while (j < b.bands.size() && b.bands[j].b <= y) j++;
        bool p = i < a.bands.size() && a.bands[i].t <= y, q = j < b.bands.size() && b.bands[j].t <= y;
        if (p || q) out.add(y, ys[k + 1], merged(p ? a.bands[i].x : none, q ? b.bands[j].x : none, how));
    }
    return out;
}

Scans scan(const Shape &s, const Box &within) {
    struct Edge { double x, top, bottom, slope; int way; };
    std::vector<Edge> edges;
    // Points are at sixteenths of a pixel, so that what is meant to be at an edge is there.
    auto near = [](double v) { return v != v ? 0 : std::floor(std::clamp(v, -1e8, 1e8) * 16 + 0.5) / 16; };
    double top = INFINITY, bottom = -INFINITY;
    for (auto &poly : s.polygons) {
        Pt a{ near(poly.back().x), near(poly.back().y) };
        for (auto &q : poly) {
            Pt b{ near(q.x), near(q.y) };
            if (a.y != b.y) {
                bool down = a.y < b.y;
                Pt u = down ? a : b, v = down ? b : a;
                edges.push_back({ u.x, u.y, v.y, (v.x - u.x) / (v.y - u.y), down ? 1 : -1 });
                top = std::min(top, u.y);
                bottom = std::max(bottom, v.y);
            }
            a = b;
        }
    }
    Scans out;
    if (edges.empty()) return out;
    std::sort(edges.begin(), edges.end(), [](const Edge &a, const Edge &b) { return a.top < b.top; });
    auto first = [](double v) { return as_int(std::ceil(std::clamp(v, double(-FARTHEST), double(FARTHEST)) - 0.5)); };
    int y0 = std::max(within.t, first(top)), y1 = std::min(within.b, first(bottom));
    size_t next = 0;
    std::vector<const Edge *> on;
    std::vector<std::pair<double, int>> hits;
    for (int y = y0; y < y1; y++) {
        double at = y + 0.5;
        while (next < edges.size() && edges[next].top <= at) on.push_back(&edges[next++]);
        std::erase_if(on, [&](const Edge *e) { return e->bottom <= at; });
        // With only upright edges the rows are alike until one begins or ends.
        bool upright = true;
        hits.clear();
        for (auto *e : on) { hits.push_back({ e->x + (at - e->top) * e->slope, e->way }); upright &= e->slope == 0; }
        std::sort(hits.begin(), hits.end());
        std::vector<int> x;
        int turns = 0;
        for (size_t i = 0; i + 1 < hits.size(); i++) {
            turns += hits[i].second;
            if (!(s.winding ? turns != 0 : (i & 1) == 0)) continue;
            int l = std::max(within.l, first(hits[i].first)), r = std::min(within.r, first(hits[i + 1].first));
            if (l >= r) continue;
            if (!x.empty() && x.back() >= l) x.back() = std::max(x.back(), r);
            else { x.push_back(l); x.push_back(r); }
        }
        int until = y + 1;
        if (upright) {
            double end = y1 + 0.5;
            for (auto *e : on) end = std::min(end, e->bottom);
            if (next < edges.size()) end = std::min(end, edges[next].top);
            until = std::clamp(first(end), y + 1, y1);
        }
        out.add(y, until, std::move(x));
        y = until - 1;
    }
    return out;
}

Mask cover(const Shape &s, const Box &within) {
    Mask m;
    m.box = bounds_of(s) & within;
    if (m.box.empty()) { m.box = {}; return m; }
    int w = m.box.w(), h = m.box.h();
    m.a.assign(size_t(w) * size_t(h), 0);
    Held<CGContextRef> c = CGBitmapContextCreate(m.a.data(), size_t(w), size_t(h), 8, size_t(w), nullptr, kCGImageAlphaOnly);
    if (!c) return m;
    CGContextTranslateCTM(c, -m.box.l, m.box.b);
    CGContextScaleCTM(c, 1, -1);
    CGContextBeginPath(c);
    for (auto &poly : s.polygons) {
        CGContextMoveToPoint(c, poly[0].x, poly[0].y);
        for (size_t i = 1; i < poly.size(); i++) CGContextAddLineToPoint(c, poly[i].x, poly[i].y);
        CGContextClosePath(c);
    }
    CGContextSetGrayFillColor(c, 0, 1);
    if (s.winding) CGContextFillPath(c); else CGContextEOFillPath(c);
    return m;
}
