// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Regions: kept as the rectangles and paths that they were made of, and turned to pixels for a transform. Their bytes
// are an EmfPlusRegion, after its size and its CRC-32.
#include "bytes.hpp"

NodeRef Region::infinite() { static const NodeRef n = [] { auto x = std::make_shared<Node>(); x->kind = Node::Infinite; return x; }(); return n; }
NodeRef Region::nothing() { static const NodeRef n = [] { auto x = std::make_shared<Node>(); x->kind = Node::Empty; return x; }(); return n; }
NodeRef Region::of(const RectF &r) {
    auto n = std::make_shared<Node>();
    n->kind = Node::Rect;
    n->rect = r;
    if (r.Width < 0) { n->rect.X += r.Width; n->rect.Width = -r.Width; }
    if (r.Height < 0) { n->rect.Y += r.Height; n->rect.Height = -r.Height; }
    return n;
}
NodeRef Region::of(const Path &p) { auto n = std::make_shared<Node>(); n->kind = Node::OfPath; n->path = p; return n; }

static NodeRef both(Node::Kind kind, NodeRef a, NodeRef b) { auto n = std::make_shared<Node>(); n->kind = kind; n->a = std::move(a); n->b = std::move(b); return n; }
void Region::combine(NodeRef o, INT how) {
    bool all = root->kind == Node::Infinite, none = root->kind == Node::Empty, other_all = o->kind == Node::Infinite, other_none = o->kind == Node::Empty;
    switch (how) {
        case CombineReplace: root = o; break;
        case CombineIntersect:
            if (all || other_none) root = o;
            else if (none || other_all) break;
            else if (root->kind == Node::Rect && o->kind == Node::Rect) {
                auto &a = root->rect, &b = o->rect;
                REAL l = std::max(a.X, b.X), t = std::max(a.Y, b.Y), r = std::min(a.right(), b.right()), z = std::min(a.bottom(), b.bottom());
                root = l < r && t < z ? of(RectF{ l, t, r - l, z - t }) : nothing();
            } else root = both(Node::And, root, o);
            break;
        case CombineUnion: if (none || other_all) root = o; else if (!all && !other_none) root = both(Node::Or, root, o); break;
        case CombineXor: if (none) root = o; else if (!other_none) root = both(Node::Xor, root, o); break;
        case CombineExclude: if (other_all) root = nothing(); else if (!none && !other_none) root = both(Node::Exclude, root, o); break;
        case CombineComplement: if (none || other_none) root = o; else if (all) root = nothing(); else root = both(Node::Complement, root, o); break;
        default: break;
    }
}
static NodeRef changed(const NodeRef &n, const Xform &m) {
    switch (n->kind) {
        case Node::Empty: case Node::Infinite: return n;
        case Node::Rect: {
            if (m.straight()) {
                Pt a = m({ n->rect.X, n->rect.Y }), b = m({ n->rect.right(), n->rect.bottom() });
                return Region::of(RectF{ REAL(std::min(a.x, b.x)), REAL(std::min(a.y, b.y)), REAL(std::abs(b.x - a.x)), REAL(std::abs(b.y - a.y)) });
            }
            Path p;
            p.rect(n->rect);
            p.transform(m);
            return Region::of(p);
        }
        case Node::OfPath: { Path p = n->path; p.transform(m); return Region::of(p); }
        default: return both(n->kind, changed(n->a, m), changed(n->b, m));
    }
}
void Region::transform(const Xform &m) { if (!m.identity()) root = changed(root, m); }

static INT combining(Node::Kind k) { return k == Node::And ? CombineIntersect : k == Node::Or ? CombineUnion : k == Node::Xor ? CombineXor : k == Node::Exclude ? CombineExclude : CombineComplement; }
static Scans scans_of(const NodeRef &n, const Xform &m, const Box &within) {
    switch (n->kind) {
        case Node::Empty: return {};
        case Node::Infinite: return Scans::of(within);
        case Node::Rect: case Node::OfPath: {
            Path rect;
            if (n->kind == Node::Rect) rect.rect(n->rect);
            Xform at = m;
            at.e += 0.5; at.f += 0.5;
            return scan(shape_of(n->kind == Node::Rect ? rect : n->path, at), within);
        }
        default: return combine(scans_of(n->a, m, within), scans_of(n->b, m, within), combining(n->kind));
    }
}
Scans Region::scans(const Xform &m, const Box &within) const { return scans_of(root, m, within); }

constexpr RectF ALL{ -REAL(FARTHEST), -REAL(FARTHEST), 2.f * FARTHEST, 2.f * FARTHEST };
RectF Region::bounds(const Xform &m) const {
    std::function<RectF(const NodeRef &)> of = [&](const NodeRef &n) -> RectF {
        switch (n->kind) {
            case Node::Empty: return {};
            case Node::Infinite: return ALL;
            case Node::Rect: { Path p; p.rect(n->rect); return bounds_of(p, m); }
            case Node::OfPath: return bounds_of(n->path, m);
            case Node::Or: {
                RectF a = of(n->a), b = of(n->b);
                if (a.Width <= 0 || a.Height <= 0) return b;
                if (b.Width <= 0 || b.Height <= 0) return a;
                REAL l = std::min(a.X, b.X), t = std::min(a.Y, b.Y);
                return { l, t, std::max(a.right(), b.right()) - l, std::max(a.bottom(), b.bottom()) - t };
            }
            default: { Box b = scans_of(n, m, EVERYWHERE).bounds(); return { REAL(b.l), REAL(b.t), REAL(b.w()), REAL(b.h()) }; }
        }
    };
    return of(root);
}
NodeRef region_from_scans(const Scans &s) {
    auto boxes = s.boxes();
    if (boxes.empty()) return Region::nothing();
    auto rect = [](const Box &b) { return RectF{ REAL(b.l), REAL(b.t), REAL(b.w()), REAL(b.h()) }; };
    if (boxes.size() == 1) return Region::of(rect(boxes[0]));
    Path p;
    for (auto &b : boxes) p.rect(rect(b));
    p.fill = FillWinding;
    return Region::of(p);
}
static bool has(const NodeRef &n, Pt p) {
    switch (n->kind) {
        case Node::Empty: return false;
        case Node::Infinite: return true;
        case Node::Rect: return p.x >= n->rect.X && p.x < n->rect.right() && p.y >= n->rect.Y && p.y < n->rect.bottom();
        case Node::OfPath: return inside(shape_of(n->path, {}), p);
        case Node::And: return has(n->a, p) && has(n->b, p);
        case Node::Or: return has(n->a, p) || has(n->b, p);
        case Node::Xor: return has(n->a, p) != has(n->b, p);
        case Node::Exclude: return has(n->a, p) && !has(n->b, p);
        default: return has(n->b, p) && !has(n->a, p);
    }
}

// Their bytes.
void write_matrix(Writer &w, const Xform &m) { for (double v : { m.a, m.b, m.c, m.d, m.e, m.f }) w.put(REAL(v)); }
Xform read_matrix(Reader &r) { double v[6]; for (auto &x : v) x = r.get<REAL>(); return { v[0], v[1], v[2], v[3], v[4], v[5] }; }
void write_path(Writer &w, const Path &p) {
    bool small = std::all_of(p.points.begin(), p.points.end(), [](PointF q) { return q.X == std::floor(q.X) && q.Y == std::floor(q.Y) && std::abs(q.X) < 32768 && std::abs(q.Y) < 32768; });
    w.put(GRAPHICS_VERSION);
    w.put(uint32_t(p.points.size()));
    w.put(uint32_t((small ? 0x4000 : 0) | (p.fill == FillWinding ? 0x2000 : 0)));
    for (auto q : p.points) { if (small) { w.put(int16_t(q.X)); w.put(int16_t(q.Y)); } else w.put(q); }
    w.array(p.types);
    w.pad();
}
// A coordinate of 7 or 15 bits, whose top bit says which.
int relative(Reader &r) {
    int a = r.get<uint8_t>();
    if (!(a & 0x80)) return a & 0x40 ? a - 0x80 : a;
    int v = (a & 0x7F) << 8 | r.get<uint8_t>();
    return v & 0x4000 ? v - 0x8000 : v;
}
bool read_path(Reader &r, Path &p) {
    const uint8_t *from = r.p;
    r.get<uint32_t>();
    uint32_t n = r.get<uint32_t>(), flags = r.get<uint32_t>();
    if (!r.ok || n > r.left()) return false;
    p = {};
    p.fill = flags & 0x2000 ? FillWinding : FillAlternate;
    PointF at{};
    for (uint32_t i = 0; i < n; i++) {
        if (flags & 0x800) { int x = relative(r), y = relative(r); at = { at.X + REAL(x), at.Y + REAL(y) }; }
        else if (flags & 0x4000) { REAL x = r.get<int16_t>(); at = { x, REAL(r.get<int16_t>()) }; }
        else at = r.get<PointF>();
        p.points.push_back(at);
    }
    while (p.types.size() < n && r.ok) {
        if (flags & 0x1000) { uint8_t run = r.get<uint8_t>(), type = r.get<uint8_t>(); int k = run & 0x3F; if (!k) return false; while (k-- && p.types.size() < n) p.types.push_back(run & 0x80 ? BYTE((type & ~PointKind) | PointBezier) : type); }
        else p.types.push_back(r.get<uint8_t>());
    }
    while ((r.p - from) & 3 && r.p < r.end) r.p++;
    if (!r.ok || p.types.size() != n) { p = {}; return false; }
    p.open = n && !(p.types.back() & PointClose);
    return true;
}
static uint32_t nodes(const NodeRef &n) { return n->a ? 1 + nodes(n->a) + nodes(n->b) : 1; }
static void write_node(Writer &w, const NodeRef &n) {
    w.put(uint32_t(n->kind));
    if (n->kind == Node::Rect) w.put(n->rect);
    else if (n->kind == Node::OfPath) { size_t at = w.b.size(); w.put(uint32_t(0)); write_path(w, n->path); w.set(at, uint32_t(w.b.size() - at - 4)); }
    else if (n->a) { write_node(w, n->a); write_node(w, n->b); }
}
static bool read_node(Reader &r, NodeRef &out, int depth) {
    uint32_t kind = r.get<uint32_t>();
    if (!r.ok || depth > 256) return false;
    switch (kind) {
        case Node::Rect: out = Region::of(r.get<RectF>()); return r.ok;
        case Node::OfPath: {
            uint32_t n = r.get<uint32_t>();
            auto *q = r.take(n);
            if (!q) return false;
            Reader inner(q, n);
            Path p;
            if (!read_path(inner, p)) return false;
            out = Region::of(p);
            return true;
        }
        case Node::Empty: out = Region::nothing(); return true;
        case Node::Infinite: out = Region::infinite(); return true;
        case Node::And: case Node::Or: case Node::Xor: case Node::Exclude: case Node::Complement: {
            NodeRef a, b;
            if (!read_node(r, a, depth + 1) || !read_node(r, b, depth + 1)) return false;
            out = both(Node::Kind(kind), a, b);
            return true;
        }
        default: return false;
    }
}
void write_region(Writer &w, const Region &r) { w.put(GRAPHICS_VERSION); w.put(nodes(r.root) - 1); write_node(w, r.root); }
bool read_region(Reader &r, Region &out) { uint32_t v = r.get<uint32_t>(); r.get<uint32_t>(); return v >> 12 == 0xDBC01 && read_node(r, out.root, 0); }
static uint32_t crc(const uint8_t *p, size_t n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0); } return ~c; }
std::vector<uint8_t> Region::data() const {
    Writer w;
    w.put(uint64_t(0));
    write_region(w, *this);
    w.set(0, uint32_t(w.b.size() - 8));
    w.set(4, crc(w.b.data() + 8, w.b.size() - 8));
    return w.b;
}

// gdi32's regions.
static NodeRef from_hrgn(uint64_t h, bool &found) {
    uint32_t size = program<uint32_t>("gdi32.dll", "GetRegionData", "IkIp", h, 0, 0);
    found = size >= 32;
    if (!found) return Region::nothing();
    Reachable b(size);
    if (b.empty()) throw std::bad_alloc();
    program("gdi32.dll", "GetRegionData", "IkIp", h, size, b.data());
    auto *u = reinterpret_cast<const uint32_t *>(b.data());
    Scans s;
    for (uint32_t i = 0; i < u[2] && 48 + 16 * i <= size; i++) { INT r[4]; memcpy(r, b.data() + 32 + 16 * i, 16); s = combine(s, Scans::of({ r[0], r[1], r[2], r[3] }), CombineUnion); }
    return region_from_scans(s);
}
static uint64_t to_hrgn(const Scans &s) {
    auto boxes = s.boxes();
    Box all = s.bounds();
    Writer w;
    for (uint32_t v : { 32u, 1u, uint32_t(boxes.size()), uint32_t(16 * boxes.size()) }) w.put(v);
    w.put(all);
    for (auto &b : boxes) w.put(b);
    return program("gdi32.dll", "ExtCreateRegion", "kpIp", 0, w.b.size(), Shown(w.b.data(), w.b.size()).at);
}

GDIP(GdipCreateRegion, mbi::out<Region *> out) { NEED(out); *out = new Region; return Ok; }
GDIP(GdipCreateRegionRect, const RectF *r, mbi::out<Region *> out) { NEED(r && out); auto *n = new Region; n->root = Region::of(*r); *out = n; return Ok; }
GDIP(GdipCreateRegionRectI, const RectI *r, mbi::out<Region *> out) { NEED(r && out); auto *n = new Region; n->root = Region::of(real(*r)); *out = n; return Ok; }
GDIP(GdipCreateRegionPath, Path *p, mbi::out<Region *> out) { NEED(good(p) && out); auto *n = new Region; n->root = Region::of(*p); *out = n; return Ok; }
GDIP(GdipCreateRegionRgnData, const BYTE *data, INT size, mbi::out<Region *> out) {
    NEED(data && out && size >= 16);
    uint32_t n;
    memcpy(&n, data, 4);
    if (n > uint32_t(size) - 8) return InvalidParameter;
    Reader r(data + 8, n);
    auto made = std::make_unique<Region>();
    if (!read_region(r, *made)) return GenericError;
    *out = made.release();
    return Ok;
}
GDIP(GdipCreateRegionHrgn, HANDLE h, mbi::out<Region *> out) {
    NEED(h && out);
    bool found;
    auto n = from_hrgn(h, found);
    NEED(found);
    auto *made = new Region;
    made->root = n;
    *out = made;
    return Ok;
}
GDIP(GdipCloneRegion, Region *r, mbi::out<Region *> out) { NEED(good(r) && out); *out = new Region(*r); return Ok; }
GDIP(GdipDeleteRegion, Region *r) { NEED(good(r)); r->tag = 0; delete r; return Ok; }
GDIP(GdipSetInfinite, Region *r) { NEED(good(r)); r->root = Region::infinite(); return Ok; }
GDIP(GdipSetEmpty, Region *r) { NEED(good(r)); r->root = Region::nothing(); return Ok; }
GDIP(GdipCombineRegionRect, Region *r, const RectF *rect, INT how) { NEED(good(r) && rect && how >= 0 && how <= 5); r->combine(Region::of(*rect), how); return Ok; }
GDIP(GdipCombineRegionRectI, Region *r, const RectI *rect, INT how) { NEED(good(r) && rect && how >= 0 && how <= 5); r->combine(Region::of(real(*rect)), how); return Ok; }
GDIP(GdipCombineRegionPath, Region *r, Path *p, INT how) { NEED(good(r) && good(p) && how >= 0 && how <= 5); r->combine(Region::of(*p), how); return Ok; }
GDIP(GdipCombineRegionRegion, Region *r, Region *o, INT how) { NEED(good(r) && good(o) && how >= 0 && how <= 5); r->combine(o->root, how); return Ok; }
GDIP(GdipTranslateRegion, Region *r, REAL x, REAL y) { NEED(good(r)); r->transform(moved(x, y)); return Ok; }
GDIP(GdipTranslateRegionI, Region *r, INT x, INT y) { NEED(good(r)); r->transform(moved(x, y)); return Ok; }
GDIP(GdipTransformRegion, Region *r, Matrix *m) { NEED(good(r) && good(m)); r->transform(m->m); return Ok; }
static Scans under(const Region &r, const Graphics &g) { return r.scans(g.world(), EVERYWHERE); }
GDIP(GdipGetRegionBounds, Region *r, Graphics *g, RectF *out) {
    NEED(good(r) && good(g) && out);
    if (g->busy) return ObjectBusy;
    *out = r->bounds({});
    return Ok;
}
GDIP(GdipGetRegionBoundsI, Region *r, Graphics *g, RectI *out) {
    NEED(good(r) && good(g) && out);
    if (g->busy) return ObjectBusy;
    RectF b = r->bounds({});
    INT l = as_int(std::floor(b.X)), t = as_int(std::floor(b.Y));
    *out = { l, t, as_int(std::ceil(b.right())) - l, as_int(std::ceil(b.bottom())) - t };
    return Ok;
}
GDIP(GdipGetRegionHRgn, Region *r, Graphics *g, mbi::out<HANDLE> out) {
    NEED(good(r) && out && (!g || good(g)));
    // An infinite region is no region of gdi32's.
    if (r->everywhere()) { *out = 0; return Ok; }
    *out = to_hrgn(r->scans(g ? g->world() : Xform{}, EVERYWHERE));
    return *out ? Ok : Win32Error;
}
GDIP(GdipIsEmptyRegion, Region *r, Graphics *g, BOOL *out) { NEED(good(r) && good(g) && out); *out = r->root->kind == Node::Empty || (!r->everywhere() && under(*r, *g).empty()); return Ok; }
GDIP(GdipIsInfiniteRegion, Region *r, Graphics *g, BOOL *out) { NEED(good(r) && good(g) && out); *out = r->everywhere() || (r->root->a && under(*r, *g) == Scans::of(EVERYWHERE)); return Ok; }
GDIP(GdipIsEqualRegion, Region *r, Region *o, Graphics *g, BOOL *out) { NEED(good(r) && good(o) && good(g) && out); *out = r->root == o->root || under(*r, *g) == under(*o, *g); return Ok; }
GDIP(GdipGetRegionDataSize, Region *r, UINT *out) { NEED(good(r) && out); *out = UINT(r->data().size()); return Ok; }
GDIP(GdipGetRegionData, Region *r, BYTE *to, UINT size, UINT *filled) {
    NEED(good(r) && to && size);
    auto d = r->data();
    if (size < d.size()) return InsufficientBuffer;
    memcpy(to, d.data(), d.size());
    if (filled) *filled = UINT(d.size());
    return Ok;
}
static Status visible(Region *r, RectF rect, bool point, Graphics *g, BOOL *out) {
    NEED(good(r) && out && (!g || good(g)));
    if (point) { *out = has(r->root, { rect.X, rect.Y }); return Ok; }
    if (rect.Width <= 0 || rect.Height <= 0) { *out = false; return Ok; }
    Region both = *r;
    both.combine(Region::of(rect), CombineIntersect);
    *out = !both.scans(g ? g->world() : Xform{}, EVERYWHERE).empty();
    return Ok;
}
GDIP(GdipIsVisibleRegionPoint, Region *r, REAL x, REAL y, Graphics *g, BOOL *out) { return visible(r, { x, y, 0, 0 }, true, g, out); }
GDIP(GdipIsVisibleRegionPointI, Region *r, INT x, INT y, Graphics *g, BOOL *out) { return visible(r, { REAL(x), REAL(y), 0, 0 }, true, g, out); }
GDIP(GdipIsVisibleRegionRect, Region *r, REAL x, REAL y, REAL w, REAL h, Graphics *g, BOOL *out) { return visible(r, { x, y, w, h }, false, g, out); }
GDIP(GdipIsVisibleRegionRectI, Region *r, INT x, INT y, INT w, INT h, Graphics *g, BOOL *out) { return visible(r, { REAL(x), REAL(y), REAL(w), REAL(h) }, false, g, out); }
GDIP(GdipGetRegionScansCount, Region *r, UINT *out, Matrix *m) { NEED(good(r) && out && good(m)); *out = UINT(r->scans(m->m, EVERYWHERE).boxes().size()); return Ok; }
GDIP(GdipGetRegionScans, Region *r, RectF *to, INT *count, Matrix *m) {
    NEED(good(r) && count && good(m));
    auto v = r->scans(m->m, EVERYWHERE).boxes();
    if (to) for (size_t i = 0; i < v.size(); i++) to[i] = { REAL(v[i].l), REAL(v[i].t), REAL(v[i].w()), REAL(v[i].h()) };
    *count = INT(v.size());
    return Ok;
}
GDIP(GdipGetRegionScansI, Region *r, RectI *to, INT *count, Matrix *m) {
    NEED(good(r) && count && good(m));
    auto v = r->scans(m->m, EVERYWHERE).boxes();
    if (to) for (size_t i = 0; i < v.size(); i++) to[i] = { v[i].l, v[i].t, v[i].w(), v[i].h() };
    *count = INT(v.size());
    return Ok;
}

// The clip of a Graphics, kept in the device's space.
static Status clip_with(Graphics *g, NodeRef n, INT how, bool in_world = true) {
    if (g->busy) return ObjectBusy;
    Region r;
    r.root = std::move(n);
    if (in_world) r.transform(g->world());
    g->s.clip.combine(r.root, how);
    g->clip_changed();
    return Ok;
}
GDIP(GdipSetClipGraphics, Graphics *g, Graphics *from, INT how) { NEED(good(g) && good(from) && how >= 0 && how <= 5); return clip_with(g, from->s.clip.root, how, false); }
GDIP(GdipSetClipRect, Graphics *g, REAL x, REAL y, REAL w, REAL h, INT how) { NEED(good(g) && how >= 0 && how <= 5); return clip_with(g, Region::of(RectF{ x, y, w, h }), how); }
GDIP(GdipSetClipRectI, Graphics *g, INT x, INT y, INT w, INT h, INT how) { NEED(good(g) && how >= 0 && how <= 5); return clip_with(g, Region::of(RectF{ REAL(x), REAL(y), REAL(w), REAL(h) }), how); }
GDIP(GdipSetClipPath, Graphics *g, Path *p, INT how) { NEED(good(g) && good(p) && how >= 0 && how <= 5); return clip_with(g, Region::of(*p), how); }
GDIP(GdipSetClipRegion, Graphics *g, Region *r, INT how) { NEED(good(g) && good(r) && how >= 0 && how <= 5); return clip_with(g, r->root, how); }
GDIP(GdipSetClipHrgn, Graphics *g, HANDLE h, INT how) {
    NEED(good(g) && how >= 0 && how <= 5);
    bool found = false;
    NodeRef n = h ? from_hrgn(h, found) : Region::infinite();
    NEED(!h || found);
    return clip_with(g, n, how, false);
}
GDIP(GdipResetClip, Graphics *g) { NEED(good(g)); return clip_with(g, Region::infinite(), CombineReplace, false); }
static Status shift_clip(Graphics *g, double x, double y) {
    NEED(good(g));
    if (g->busy) return ObjectBusy;
    Pt v = g->world().vector({ x, y });
    g->s.clip.transform(moved(v.x, v.y));
    g->clip_changed();
    return Ok;
}
GDIP(GdipTranslateClip, Graphics *g, REAL x, REAL y) { return shift_clip(g, x, y); }
GDIP(GdipTranslateClipI, Graphics *g, INT x, INT y) { return shift_clip(g, x, y); }
GDIP(GdipGetClip, Graphics *g, Region *out) {
    NEED(good(g) && good(out));
    if (g->busy) return ObjectBusy;
    out->root = g->s.clip.root;
    if (g->world().invertible()) out->transform(g->world().inverse());
    return Ok;
}
static RectF in_world(const Graphics &g, const RectF &r) {
    Path p;
    p.rect(r);
    return bounds_of(p, g.world().invertible() ? g.world().inverse() : Xform{});
}
static RectI whole(const RectF &r) { INT l = as_int(std::floor(r.X)), t = as_int(std::floor(r.Y)); return { l, t, as_int(std::ceil(r.right())) - l, as_int(std::ceil(r.bottom())) - t }; }
static Status clip_bounds(Graphics *g, RectF &out) {
    if (g->busy) return ObjectBusy;
    RectF b = g->s.clip.bounds({});
    out = g->s.clip.everywhere() && g->world().identity() ? b : b.Width == 0 && b.Height == 0 ? b : in_world(*g, b);
    return Ok;
}
static Status visible_bounds(Graphics *g, RectF &out) {
    if (g->busy) return ObjectBusy;
    Box b = g->clip().bounds();
    out = b.empty() ? RectF{} : in_world(*g, { REAL(b.l), REAL(b.t), REAL(b.w()), REAL(b.h()) });
    return Ok;
}
GDIP(GdipGetClipBounds, Graphics *g, RectF *out) { NEED(good(g) && out); return clip_bounds(g, *out); }
GDIP(GdipGetClipBoundsI, Graphics *g, RectI *out) { NEED(good(g) && out); RectF r{}; auto s = clip_bounds(g, r); if (!s) *out = whole(r); return s; }
GDIP(GdipGetVisibleClipBounds, Graphics *g, RectF *out) { NEED(good(g) && out); return visible_bounds(g, *out); }
GDIP(GdipGetVisibleClipBoundsI, Graphics *g, RectI *out) { NEED(good(g) && out); RectF r{}; auto s = visible_bounds(g, r); if (!s) *out = whole(r); return s; }
GDIP(GdipIsClipEmpty, Graphics *g, BOOL *out) { NEED(good(g) && out); if (g->busy) return ObjectBusy; *out = g->s.clip.root->kind == Node::Empty || (!g->s.clip.everywhere() && g->s.clip.scans({}, EVERYWHERE).empty()); return Ok; }
GDIP(GdipIsVisibleClipEmpty, Graphics *g, BOOL *out) { NEED(good(g) && out); if (g->busy) return ObjectBusy; *out = g->clip().empty(); return Ok; }
static Status sees(Graphics *g, RectF r, bool point, BOOL *out) {
    NEED(good(g) && out);
    if (g->busy) return ObjectBusy;
    if (point) { Pt p = g->world()({ r.X, r.Y }); *out = std::isfinite(p.x) && std::isfinite(p.y) && g->clip().has(as_int(std::floor(std::clamp(p.x, -1e8, 1e8) + 0.5)), as_int(std::floor(std::clamp(p.y, -1e8, 1e8) + 0.5))); return Ok; }
    Region of;
    of.root = Region::of(r);
    *out = r.Width > 0 && r.Height > 0 && !combine(of.scans(g->world(), g->clip().bounds()), g->clip(), CombineIntersect).empty();
    return Ok;
}
GDIP(GdipIsVisiblePoint, Graphics *g, REAL x, REAL y, BOOL *out) { return sees(g, { x, y, 0, 0 }, true, out); }
GDIP(GdipIsVisiblePointI, Graphics *g, INT x, INT y, BOOL *out) { return sees(g, { REAL(x), REAL(y), 0, 0 }, true, out); }
GDIP(GdipIsVisibleRect, Graphics *g, REAL x, REAL y, REAL w, REAL h, BOOL *out) { return sees(g, { x, y, w, h }, false, out); }
GDIP(GdipIsVisibleRectI, Graphics *g, INT x, INT y, INT w, INT h, BOOL *out) { return sees(g, { REAL(x), REAL(y), REAL(w), REAL(h) }, false, out); }
