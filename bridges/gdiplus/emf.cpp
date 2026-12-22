// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Playing the records of GDI's in EMF and WMF files: a device context's state, and what each record draws, on a Graphics.
#include "metafile.hpp"

namespace {
ARGB color_of(uint32_t c) { return 0xFF000000 | (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255); }
struct GdiPen { INT style = 0; double width = 0; ARGB color = 0xFF000000; std::vector<REAL> dashes; std::shared_ptr<Brush> brush; };
struct GdiFont { std::u16string face; double height = 0; INT weight = 400, escapement = 0, pitch = 0; bool italic = false, underline = false, strike = false; };
struct GdiObject { std::shared_ptr<GdiPen> pen; std::shared_ptr<Brush> brush; bool hollow = false; std::shared_ptr<GdiFont> font; std::shared_ptr<Region> region; bool any() const { return pen || brush || hollow || font || region; } };
struct Context {
    Xform world;
    INT map = 1, back = 2, fill = 1, rop = 13, align = 0, stretch = 1;
    double wx = 0, wy = 0, ww = 1, wh = 1, vx = 0, vy = 0, vw = 1, vh = 1;
    Pt at{};
    ARGB text = 0xFF000000, ground = 0xFFFFFFFF;
    std::shared_ptr<GdiPen> pen = std::make_shared<GdiPen>();
    std::shared_ptr<Brush> brush = std::make_shared<SolidBrush>(0xFFFFFFFF);
    std::shared_ptr<GdiFont> font;
    REAL miter = 10;
    bool clockwise = false;
    double brush_x = 0, brush_y = 0;
    Region clip;                        // in the metafile's pixels
};
// The bits of a raster operation of three operands.
ARGB raster(uint8_t rop, ARGB p, ARGB s, ARGB d) {
    ARGB o = 0;
    if (rop & 1) o |= ~p & ~s & ~d;
    if (rop & 2) o |= ~p & ~s & d;
    if (rop & 4) o |= ~p & s & ~d;
    if (rop & 8) o |= ~p & s & d;
    if (rop & 16) o |= p & ~s & ~d;
    if (rop & 32) o |= p & ~s & d;
    if (rop & 64) o |= p & s & ~d;
    if (rop & 128) o |= p & s & d;
    return o & 0xFFFFFF;
}
}

struct GdiPlayer::Impl {
    Graphics &g;
    const GdiPlayer &owner;
    State begin;
    Context c;
    std::vector<Context> saved;
    std::vector<GdiObject> objects;
    Path path;
    bool recording = false;
    double dw = 1920, dh = 1080, mx = 96 / 25.4, my = 96 / 25.4;
    Impl(Graphics &g, const GdiPlayer &o) : g(g), owner(o), begin(g.s) {}

    Xform page() const {
        double sx = 1, sy = 1;
        switch (c.map) {
            case 2: sx = mx * 0.1; sy = -my * 0.1; break;
            case 3: sx = mx * 0.01; sy = -my * 0.01; break;
            case 4: sx = mx * 0.254; sy = -my * 0.254; break;
            case 5: sx = mx * 0.0254; sy = -my * 0.0254; break;
            case 6: sx = mx * 25.4 / 1440; sy = -my * 25.4 / 1440; break;
            case 7: case 8: {
                sx = c.vw / (c.ww ? c.ww : 1); sy = c.vh / (c.wh ? c.wh : 1);
                if (c.map == 7) { double k = std::min(std::abs(sx), std::abs(sy)); sx = std::copysign(k, sx); sy = std::copysign(k, sy); }
                break;
            }
            default: break;
        }
        return then(then(moved(-c.wx, -c.wy), scaled(sx, sy)), moved(c.vx, c.vy));
    }
    Xform logical() const { return then(c.world, page()); }
    // Sets the Graphics so that what is drawn is in the record's coordinates.
    void ready() {
        g.s.world = logical();
        if (!g.s.world.invertible()) g.s.world = {};
        g.s.page = {};
        g.s.clip = c.clip;
        if (!c.clip.everywhere()) g.s.clip.transform(begin.base);
        g.s.origin_x = INT(c.brush_x); g.s.origin_y = INT(c.brush_y);
        g.clip_changed();
    }
    void change(ARGB &color, INT which) const { if (owner.change && owner.change->changes(which)) owner.change->apply(which, &color, 1); }
    std::shared_ptr<Pen> pen() const {
        if (!c.pen || (c.pen->style & 15) == 5) return nullptr;
        auto p = std::make_shared<Pen>();
        ARGB color = c.pen->color;
        if (c.rop == 1) color = 0xFF000000; else if (c.rop == 16) color = 0xFFFFFFFF;
        change(color, 3);
        p->brush = c.pen->brush ? c.pen->brush : std::make_shared<SolidBrush>(color);
        bool geometric = c.pen->style & 0xF0000;
        p->width = REAL(c.pen->width);
        INT style = c.pen->style & 15, cap = c.pen->style >> 8 & 15, join = c.pen->style >> 12 & 15;
        p->start = p->end = cap == 0 ? CapRound : cap == 1 ? CapSquare : CapFlat;
        p->dash_cap = cap == 0 && geometric ? CapRound : CapFlat;
        p->join = join == 0 ? JoinRound : join == 1 ? JoinBevel : JoinMiter;
        p->miter = c.miter;
        if (style >= 1 && style <= 4) p->dash = style;
        if (style == 7 && !c.pen->dashes.empty()) { p->dash = DashCustom; double w = geometric ? std::max(1.0, c.pen->width) : 1; for (REAL v : c.pen->dashes) p->dashes.push_back(REAL(v / w)); if (p->dashes.size() & 1) { auto n = p->dashes; p->dashes.insert(p->dashes.end(), n.begin(), n.end()); } }
        if (style == 6) p->align = 1;
        return p;
    }
    // Draws with the brush, the pen or both, or keeps the outline while a path is made.
    void shape(Path &p, bool fill, bool line = true) {
        if (recording) { path.add(p, false); return; }
        if (c.rop == 11) return;
        ready();
        p.fill = c.fill == 2 ? FillWinding : FillAlternate;
        if (fill && c.brush) fill_path(g, *c.brush, p);
        if (line) if (auto q = pen()) draw_path(g, *q, p);
    }
    void line_to(const std::vector<PointF> &v, bool curves) {
        if (v.empty()) return;
        Path p;
        if (recording && path.open && !path.points.empty()) { for (size_t i = 0; i < v.size();) if (curves) { if (i + 2 >= v.size()) break; path.bezier(v[i], v[i + 1], v[i + 2]); i += 3; } else path.line(v[i++]); }
        else {
            p.start(pf(c.at));
            for (size_t i = 0; i < v.size();) if (curves) { if (i + 2 >= v.size()) break; p.bezier(v[i], v[i + 1], v[i + 2]); i += 3; } else p.line(v[i++]);
            if (recording) { path.add(p, false); path.open = true; } else shape(p, false);
        }
        c.at = pt(v.back());
    }
    // An arc of an ellipse, from one line from its middle to another.
    void arc(double l, double t, double r, double b, Pt from, Pt to, int kind) {
        if (l > r) std::swap(l, r);
        if (t > b) std::swap(t, b);
        double w = r - l, h = b - t;
        if (!(w > 0) || !(h > 0)) return;
        Pt m{ (l + r) / 2, (t + b) / 2 };
        auto angle = [&](Pt p) { double a = std::atan2((p.y - m.y) * w, (p.x - m.x) * h) * 180 / M_PI; return a < 0 ? a + 360 : a; };
        double a = angle(from), e = angle(to), sweep = c.clockwise ? e - a : a - e;
        if (sweep <= 0) sweep += 360;
        // The angles are of the circle that the ellipse is made of.
        auto place = [&](double d) { return Pt{ m.x + w / 2 * std::cos(d * M_PI / 180), m.y + h / 2 * std::sin(d * M_PI / 180) }; };
        double turn = c.clockwise ? sweep : -sweep;
        int parts = std::max(1, int(std::ceil(std::abs(turn) / 90)));
        double step = turn / parts, k = 4 / 3.0 * std::tan(step * M_PI / 720);
        std::vector<PointF> v;
        for (int i = 0; i < parts; i++) {
            double u = a + step * i, n = u + step;
            auto away = [&](double d, double s) { Pt q = place(d); return Pt{ q.x - s * w / 2 * std::sin(d * M_PI / 180), q.y + s * h / 2 * std::cos(d * M_PI / 180) }; };
            v.push_back(pf(away(u, k))); v.push_back(pf(away(n, -k))); v.push_back(pf(place(n)));
        }
        if (kind == 3) { line_to({ pf(place(a)) }, false); line_to(v, true); return; }
        Path p;
        if (kind == 2) { p.start(pf(m)); p.line(pf(place(a))); } else p.start(pf(place(a)));
        for (size_t i = 0; i < v.size(); i += 3) p.bezier(v[i], v[i + 1], v[i + 2]);
        if (kind) p.close();
        shape(p, kind != 0);
    }
    void round_rect(RectF r, double w, double h) {
        w = std::min<double>(std::abs(w), r.Width); h = std::min<double>(std::abs(h), r.Height);
        Path p;
        if (w <= 0 || h <= 0) p.rect(r);
        else {
            p.arc({ r.X, r.Y, REAL(w), REAL(h) }, 180, 90); p.arc({ REAL(r.right() - w), r.Y, REAL(w), REAL(h) }, 270, 90);
            p.arc({ REAL(r.right() - w), REAL(r.bottom() - h), REAL(w), REAL(h) }, 0, 90); p.arc({ r.X, REAL(r.bottom() - h), REAL(w), REAL(h) }, 90, 90);
            p.close();
        }
        shape(p, true);
    }
    void clip(NodeRef n, INT how, bool logical_too) {
        Region r;
        r.root = std::move(n);
        if (logical_too) r.transform(logical());
        c.clip.combine(r.root, how);
    }
    void select(uint32_t id) {
        if (id & 0x80000000) {
            switch (id & 0xFF) {
                case 0: c.brush = std::make_shared<SolidBrush>(0xFFFFFFFF); break;
                case 1: c.brush = std::make_shared<SolidBrush>(0xFFC0C0C0); break;
                case 2: c.brush = std::make_shared<SolidBrush>(0xFF808080); break;
                case 3: c.brush = std::make_shared<SolidBrush>(0xFF404040); break;
                case 4: case 18: c.brush = std::make_shared<SolidBrush>(0xFF000000); break;
                case 5: c.brush = nullptr; break;
                case 6: c.pen = std::make_shared<GdiPen>(); c.pen->color = 0xFFFFFFFF; break;
                case 7: case 19: c.pen = std::make_shared<GdiPen>(); break;
                case 8: c.pen = nullptr; break;
                case 10: case 11: case 12: case 13: case 14: case 16: case 17: c.font = nullptr; break;
                default: break;
            }
            return;
        }
        if (id >= objects.size()) return;
        auto &o = objects[id];
        if (o.pen) c.pen = o.pen; else if (o.brush) c.brush = o.brush; else if (o.hollow) c.brush = nullptr; else if (o.font) c.font = o.font;
        else if (o.region) c.clip.root = o.region->root;
    }
    void keep(uint32_t id, GdiObject o) { if (id < 65536) { if (id >= objects.size()) objects.resize(id + 1); objects[id] = std::move(o); } }
    void keep_next(GdiObject o) { for (auto &q : objects) if (!q.any()) { q = std::move(o); return; } objects.push_back(std::move(o)); }
    GdiObject make_brush(uint32_t style, uint32_t color, uint32_t hatch) const {
        GdiObject o;
        ARGB a = color_of(color), back = c.back == 2 ? c.ground : 0;
        change(a, 2);
        static constexpr INT HATCHES[] = { 0, 1, 2, 3, 4, 5 };
        if (style == 1) o.hollow = true;
        else if (style == 2) o.brush = std::make_shared<HatchBrush>(HATCHES[std::min(hatch, 5u)], a, back);
        else o.brush = std::make_shared<SolidBrush>(a);
        return o;
    }
    GdiObject make_pattern(Bitmap *b) const {
        GdiObject o;
        if (!b) { o.hollow = true; return o; }
        auto t = std::make_shared<TextureBrush>();
        t->image = std::shared_ptr<Bitmap>(b);
        t->pixels = std::make_shared<Pixels>(b->pixels());
        if (b->format == Format1) for (auto &p : t->pixels->at) p = p == 0xFF000000 ? c.text : c.ground;
        o.brush = t;
        return o;
    }
    // A picture to a rectangle by a raster operation. Only a copy can go anywhere: the others need what is there.
    void blit(Bitmap *source, double x, double y, double w, double h, double sx, double sy, double sw, double sh, uint32_t rop, const ImageAttributes *a = nullptr) {
        std::unique_ptr<Bitmap> hold(source);
        ready();
        uint8_t code = uint8_t(rop >> 16);
        PointF to[3] = { { REAL(x), REAL(y) }, { REAL(x + w), REAL(y) }, { REAL(x), REAL(y + h) } };
        if (source && (code == 0xCC || g.recorder)) { draw_image(g, *source, to, { REAL(sx), REAL(sy), REAL(sw), REAL(sh) }, UnitPixel, a ? a : owner.change, nullptr, nullptr, nullptr); return; }
        RectF r{ REAL(std::min(x, x + w)), REAL(std::min(y, y + h)), REAL(std::abs(w)), REAL(std::abs(h)) };
        if (code == 0xF0 && c.brush) { fill_rects(g, *c.brush, &r, 1); return; }
        if (code == 0x00 || code == 0xFF) { SolidBrush b(code ? 0xFFFFFFFF : 0xFF000000); fill_rects(g, b, &r, 1); return; }
        if (code == 0xAA || g.recorder) return;
        // The picture is drawn by itself, and then each pixel is made of the three.
        Region area;
        area.root = Region::of(r);
        Scans on = area.scans(g.world(), g.bounds());
        if (on.empty()) return;
        Box box = on.bounds();
        Pixels image, there;
        image.w = there.w = box.w(); image.h = there.h = box.h();
        image.at.resize(size_t(box.w()) * size_t(box.h()));
        there.at = image.at;
        if (source) {
            Bitmap made(box.w(), box.h(), FormatARGB);
            Graphics q;
            q.bitmap = &made; q.size = { 0, 0, made.w, made.h };
            q.s = g.s; q.s.clip = {}; q.s.outer = {};
            q.s.base = then(q.s.base, moved(-box.l, -box.t));
            q.s.interpolation = 5;
            draw_image(q, *source, to, { REAL(sx), REAL(sy), REAL(sw), REAL(sh) }, UnitPixel, nullptr, nullptr, nullptr, nullptr);
            image = made.pixels();
        }
        with_target(g, box, true, [&](Target &t) { for (int y = std::max(box.t, t.box.t); y < std::min(box.b, t.box.b); y++) { int l = std::max(box.l, t.box.l), n = std::min(box.r, t.box.r) - l; if (n > 0) load_row(t.format, t.row(y), t.palette ? *t.palette : std::vector<ARGB>{}, l - t.box.l, n, there.row(y - box.t) + l - box.l); } });
        struct Mixed : Paint {
            const Pixels &s, &d;
            Box box;
            uint8_t code;
            std::unique_ptr<Paint> p;
            Mixed(const Pixels &s, const Pixels &d) : s(s), d(d) {}
            void row(int x, int y, int n, ARGB *to) override {
                std::vector<ARGB> pattern(size_t(n), 0);
                if (p) p->row(x, y, n, pattern.data());
                for (int i = 0; i < n; i++) to[i] = 0xFF000000 | raster(code, p && p->solid ? *p->solid : pattern[size_t(i)], s.row(y - box.t)[x - box.l + i], d.row(y - box.t)[x - box.l + i]);
            }
        } m(image, there);
        m.box = box; m.code = code;
        if (c.brush) m.p = paint_of(*c.brush, g, box);
        fill_scans(g, on, m, false);
    }
    void text(const char16_t *s, size_t n, Pt at, uint32_t options, const RectF *box, const std::vector<double> &dx) {
        ready();
        if (box && options & 2) { SolidBrush b(c.ground); fill_rects(g, b, box, 1); }
        if (!n) return;
        Font f;
        f.unit = UnitWorld;
        const GdiFont plain, &from = c.font ? *c.font : plain;
        if (!from.face.empty()) f.family = family_named(from.face, nullptr);
        if (!f.family) f.family = generic((from.pitch & 3) == 1 ? 2 : 1);
        f.style = (from.weight >= 600 ? StyleBold : 0) | (from.italic ? StyleItalic : 0);
        auto *face = f.face();
        double height = from.height ? from.height : 12;
        f.size = REAL(height < 0 ? -height : height * face->em / (face->ascent + face->descent));
        double k = f.size / face->em, up = face->ascent * k, down = face->descent * k;
        // Glyph after glyph along the line, as far as the record says or the font does.
        std::vector<CGGlyph> glyphs(n);
        CTFontGetGlyphsForCharacters(face->font, reinterpret_cast<const UniChar *>(s), glyphs.data(), CFIndex(n));
        std::vector<CGSize> size(n);
        CTFontGetAdvancesForGlyphs(face->font, kCTFontOrientationHorizontal, glyphs.data(), size.data(), CFIndex(n));
        std::vector<double> x(n + 1);
        for (size_t i = 0; i < n; i++) x[i + 1] = x[i] + (i < dx.size() ? dx[i] : size[i].width * k);
        if (c.align & 1) at = c.at;
        INT across = c.align & 6, along = c.align & 24;
        // A map whose y goes up turns letters over, which GDI's fonts don't do.
        Xform l = logical();
        double flip = l.d < 0 && l.a > 0 ? -1 : 1, angle = -from.escapement / 10.0 * flip;
        Xform turn = then(scaled(1, flip), turned(angle));
        double left = across == 6 ? -x[n] / 2 : across == 2 ? -x[n] : 0, base = along == 24 ? 0 : along == 8 ? -down : up;
        if (c.back == 2 && !box) { Path p; RectF r{ REAL(left), REAL(base - up), REAL(x[n]), REAL(up + down) }; p.rect(r); p.transform(then(turn, moved(at.x, at.y))); SolidBrush b(c.ground); fill_path(g, b, p); }
        std::vector<PointF> places(n);
        for (size_t i = 0; i < n; i++) places[i] = { REAL(left + x[i]), REAL(base) };
        ARGB color = c.text;
        change(color, 4);
        SolidBrush b(color);
        State keep = g.s;
        if (box && options & 4) { Region r; r.root = Region::of(*box); r.transform(g.world()); g.s.clip.combine(r.root, CombineIntersect); g.clip_changed(); }
        g.s.world = then(then(turn, moved(at.x, at.y)), g.s.world);
        draw_driver_string(g, reinterpret_cast<const uint16_t *>(s), INT(n), f, b, places.data(), options & 0x10 ? 0 : 1, nullptr);
        double thick = std::max(1.0, face->thickness * k);
        if (from.underline) { RectF r{ REAL(left), REAL(base - face->underline * k), REAL(x[n]), REAL(thick) }; fill_rects(g, b, &r, 1); }
        if (from.strike) { RectF r{ REAL(left), REAL(base - up * 0.3), REAL(x[n]), REAL(thick) }; fill_rects(g, b, &r, 1); }
        g.s = keep;
        g.clip_changed();
        if (c.align & 1) c.at.x += across == 0 ? x[n] : across == 2 ? -x[n] : 0;
    }
};

GdiPlayer::GdiPlayer(Graphics &g) : i(new Impl(g, *this)) {}
GdiPlayer::~GdiPlayer() = default;
void GdiPlayer::device(double x, double y, double mx, double my) { i->dw = x; i->dh = y; i->mx = mx; i->my = my; }

void GdiPlayer::window(const RectF &r) { auto &c = i->c; c.map = 8; c.wx = c.vx = r.X; c.wy = c.vy = r.Y; c.ww = c.vw = r.Width; c.wh = c.vh = r.Height; }

void GdiPlayer::emf(uint32_t type, const uint8_t *data, size_t size) {
    Impl &m = *i;
    Context &c = m.c;
    Reader r(data, size);
    auto n32 = [&] { return r.get<int32_t>(); };
    auto u32 = [&] { return r.get<uint32_t>(); };
    auto point = [&](bool small) { if (small) { REAL x = r.get<int16_t>(); return PointF{ x, REAL(r.get<int16_t>()) }; } REAL x = REAL(n32()); return PointF{ x, REAL(n32()) }; };
    auto points = [&](uint32_t n, bool small) { std::vector<PointF> v; for (uint32_t k = 0; k < n && r.ok && r.left(); k++) v.push_back(point(small)); return v; };
    // A record's rectangle has its right and bottom edges in it, unless the graphics mode is the advanced one.
    auto rect = [&] { double l = n32(), t = n32(), e = n32(), b = n32(); return RectF{ REAL(std::min(l, e)), REAL(std::min(t, b)), REAL(std::abs(e - l)), REAL(std::abs(b - t)) }; };
    // A DIB that a record has at places counted from the record's start.
    auto dib = [&](uint32_t info, uint32_t info_size, uint32_t bits, uint32_t bits_size) -> Bitmap * {
        if (!info || info < 8 || !info_size || size_t(info) - 8 + info_size > size || size_t(bits) + bits_size < 8 || size_t(bits) - 8 + bits_size > size || !bits_size) return nullptr;
        Bytes room(data + bits - 8, data + bits - 8 + bits_size);
        int32_t h = 0, w = 0;
        uint16_t depth = 0;
        if (info_size >= 40) { memcpy(&w, data + info - 8 + 4, 4); memcpy(&h, data + info - 8 + 8, 4); memcpy(&depth, data + info - 8 + 14, 2); }
        if (w > 0 && w < 65536 && std::abs(h) < 65536) room.resize(std::max<size_t>(room.size(), size_t((int64_t(w) * depth + 31) / 32 * 4 * std::abs(h))));
        return bitmap_from_dib(data + info - 8, room.data(), info_size);
    };
    auto polys = [&](bool small, bool closed) {
        r.take(16);
        uint32_t n = u32();
        u32();
        std::vector<uint32_t> counts;
        if (!r.array(counts, n)) return;
        Path p;
        for (uint32_t k : counts) { auto v = points(k, small); if (closed) p.polygon(v.data(), v.size()); else { p.open = false; p.lines(v.data(), v.size()); p.open = false; } }
        m.shape(p, closed);
    };
    auto region = [&](uint32_t bytes) {
        NodeRef n = Region::nothing();
        Region all;
        all.root = n;
        if (bytes < 32) return all;
        u32(); u32();
        uint32_t count = u32();
        r.take(20);
        Scans s;
        for (uint32_t k = 0; k < count && r.left() >= 16; k++) s = combine(s, Scans::of(r.get<Box>()), CombineUnion);
        all.root = region_from_scans(s);
        return all;
    };
    bool small = type >= 85 && type <= 92;
    switch (type) {
        case 2: case 85: { r.take(16); auto v = points(u32(), small); Path p; if (!v.empty()) p.start(v[0]); for (size_t k = 1; k + 2 < v.size(); k += 3) p.bezier(v[k], v[k + 1], v[k + 2]); m.shape(p, false); break; }
        case 3: case 86: { r.take(16); auto v = points(u32(), small); Path p; p.polygon(v.data(), v.size()); m.shape(p, true); break; }
        case 4: case 87: { r.take(16); auto v = points(u32(), small); Path p; p.lines(v.data(), v.size()); m.shape(p, false); break; }
        case 5: case 88: { r.take(16); m.line_to(points(u32(), small), true); break; }
        case 6: case 89: { r.take(16); m.line_to(points(u32(), small), false); break; }
        case 7: case 90: polys(small, false); break;
        case 8: case 91: polys(small, true); break;
        case 56: case 92: {
            r.take(16);
            auto v = points(u32(), small);
            for (size_t k = 0; k < v.size() && r.left();) {
                uint8_t t = r.get<uint8_t>();
                if ((t & 6) == 6) { if (m.recording) { m.path.open = false; m.path.start(v[k]); } c.at = pt(v[k++]); }
                else if ((t & 6) == 4) { if (k + 2 >= v.size()) break; r.get<uint8_t>(); t = r.get<uint8_t>(); m.line_to({ v[k], v[k + 1], v[k + 2] }, true); k += 3; if (t & 1 && m.recording) m.path.close(); }
                else { m.line_to({ v[k] }, false); k++; if (t & 1 && m.recording) m.path.close(); }
            }
            break;
        }
        case 9: c.ww = n32(); c.wh = n32(); break;
        case 10: c.wx = n32(); c.wy = n32(); break;
        case 11: c.vw = n32(); c.vh = n32(); break;
        case 12: c.vx = n32(); c.vy = n32(); break;
        case 13: c.brush_x = n32(); c.brush_y = n32(); break;
        case 15: { PointF p = point(false); SolidBrush b(color_of(u32())); m.ready(); RectF q{ p.X, p.Y, 1, 1 }; fill_rects(m.g, b, &q, 1); break; }
        case 17:
            c.map = n32();
            if (c.map == 7) { c.ww = m.dw / m.mx * 10; c.wh = m.dh / m.my * 10; c.vw = m.dw; c.vh = -m.dh; }
            break;
        case 18: c.back = n32(); break;
        case 19: c.fill = n32(); break;
        case 20: c.rop = n32(); break;
        case 21: c.stretch = n32(); break;
        case 22: c.align = n32(); break;
        case 24: c.text = color_of(u32()); break;
        case 25: c.ground = color_of(u32()); break;
        case 26: { PointF p = point(false); Pt v = m.logical().vector(pt(p)); c.clip.transform(moved(v.x, v.y)); break; }
        case 27: { PointF p = point(false); c.at = pt(p); if (m.recording) m.path.open = false; break; }
        case 29: m.clip(Region::of(rect()), CombineExclude, true); break;
        case 30: m.clip(Region::of(rect()), CombineIntersect, true); break;
        case 31: { double a = n32(), b = n32(), d = n32(), e = n32(); if (b && e) { c.vw = c.vw * a / b; c.vh = c.vh * d / e; } break; }
        case 32: { double a = n32(), b = n32(), d = n32(), e = n32(); if (b && e) { c.ww = c.ww * a / b; c.wh = c.wh * d / e; } break; }
        case 33: m.saved.push_back(c); break;
        case 34: { int n = n32(); size_t at = n < 0 ? m.saved.size() - std::min(m.saved.size(), size_t(-int64_t(n))) : size_t(std::max(0, n - 1)); if (at < m.saved.size()) { c = m.saved[at]; m.saved.resize(at); } break; }
        case 35: c.world = read_matrix(r); break;
        case 36: { Xform x = read_matrix(r); switch (u32()) { case 1: c.world = {}; break; case 2: c.world = then(x, c.world); break; case 3: c.world = then(c.world, x); break; default: c.world = x; break; } break; }
        case 37: m.select(u32()); break;
        case 38: { uint32_t id = u32(); auto p = std::make_shared<GdiPen>(); p->style = n32(); p->width = n32(); n32(); p->color = color_of(u32()); if (p->width > 1) p->style |= 0x10000; GdiObject o; o.pen = p; m.keep(id, o); break; }
        case 39: { uint32_t id = u32(), style = u32(), color = u32(); m.keep(id, m.make_brush(style, color, u32())); break; }
        case 40: { uint32_t id = u32(); if (id < m.objects.size()) m.objects[id] = {}; break; }
        case 41: { PointF p = point(false); double radius = u32(), a = r.get<REAL>(), sweep = r.get<REAL>(); auto at = [&](double d) { return Pt{ p.X + radius * std::cos(d * M_PI / 180), p.Y - radius * std::sin(d * M_PI / 180) }; }; bool was = std::exchange(c.clockwise, sweep < 0); m.arc(p.X - radius, p.Y - radius, p.X + radius, p.Y + radius, at(a), at(a + sweep), 3); c.clockwise = was; break; }
        case 42: { Path p; p.ellipse(rect()); m.shape(p, true); break; }
        case 43: { Path p; p.rect(rect()); m.shape(p, true); break; }
        case 44: { RectF q = rect(); double w = n32(); m.round_rect(q, w, n32()); break; }
        case 45: case 46: case 47: case 55: { double l = n32(), t = n32(), e = n32(), b = n32(); Pt from = pt(point(false)), to = pt(point(false)); m.arc(l, t, e, b, from, to, type == 45 ? 0 : type == 46 ? 1 : type == 47 ? 2 : 3); break; }
        case 54: m.line_to({ point(false) }, false); break;
        case 57: c.clockwise = n32() == 2; break;
        case 58: c.miter = REAL(u32()); break;
        case 59: m.path = {}; m.recording = true; break;
        case 60: m.recording = false; break;
        case 61: m.path.close(); break;
        case 62: case 63: case 64: { Path p = std::move(m.path); m.path = {}; m.recording = false; m.shape(p, type != 64, type != 62); break; }
        case 65: { Shape s; Path p; p.fill = m.path.fill; for (auto &f : flatten(m.path, {}, 0.25)) { std::vector<PointF> v; for (Pt q : f.points) v.push_back(pf(q)); if (f.closed) p.polygon(v.data(), v.size()); else { p.open = false; p.lines(v.data(), v.size()); } } m.path = p; break; }
        case 66: if (auto q = m.pen()) m.path = path_of(stroke(m.path, *q, { {}, 96, 96, 1, true })); break;
        case 67: { INT how = n32(); static constexpr INT HOW[] = { 0, 1, 2, 3, 4, 0 }; m.path.fill = c.fill == 2 ? FillWinding : FillAlternate; m.clip(Region::of(m.path), HOW[std::clamp(how, 0, 5)], true); m.path = {}; break; }
        case 68: m.path = {}; m.recording = false; break;
        case 71: case 74: case 72: case 73: {
            r.take(16);
            uint32_t bytes = u32(), id = type == 71 || type == 72 ? u32() : 0;
            if (type == 72) r.take(8);
            Region q = region(bytes);
            std::shared_ptr<Brush> b = type == 74 ? c.brush : id & 0x80000000 ? c.brush : id < m.objects.size() ? m.objects[id].brush : nullptr;
            if (type != 71 && type != 74) break;
            m.ready();
            if (b) fill_region(m.g, *b, q);
            break;
        }
        case 75: { uint32_t bytes = u32(); INT how = n32(); if (!bytes) { c.clip.root = Region::infinite(); break; } static constexpr INT HOW[] = { 0, 1, 2, 3, 4, 0 }; m.clip(region(bytes).root, HOW[std::clamp(how, 0, 5)], false); break; }
        case 76: case 77: case 78: {
            r.take(16);
            double x = n32(), y = n32(), w = n32(), h = n32();
            uint32_t rop = u32();
            double sx = n32(), sy = n32();
            r.take(24 + 4 + 4);
            uint32_t a = u32(), b = u32(), d = u32(), e = u32();
            double sw = w, sh = h;
            if (type == 77) { sw = n32(); sh = n32(); }
            m.blit(dib(a, b, d, e), x, y, w, h, sx, sy, sw, sh, type == 78 ? 0xCC0020 : rop);
            break;
        }
        case 80: case 81: {
            r.take(16);
            double x = n32(), y = n32(), sx = n32(), sy = n32(), sw = n32(), sh = n32();
            uint32_t a = u32(), b = u32(), d = u32(), e = u32();
            u32();
            double w = sw, h = sh;
            uint32_t rop = 0xCC0020;
            if (type == 81) { rop = u32(); w = n32(); h = n32(); }
            auto *image = dib(a, b, d, e);
            // These records count a DIB's rows from the bottom.
            if (image) { double top = image->h - sy - sh; m.blit(image, x, y, w, h, sx, top, sw, sh, rop); }
            break;
        }
        case 82: {
            uint32_t id = u32();
            auto f = std::make_shared<GdiFont>();
            f->height = n32(); n32(); f->escapement = n32(); n32(); f->weight = n32();
            f->italic = r.get<uint8_t>(); f->underline = r.get<uint8_t>(); f->strike = r.get<uint8_t>(); r.take(4); f->pitch = r.get<uint8_t>();
            for (int k = 0; k < 32; k++) { char16_t q = r.get<char16_t>(); if (!q) break; f->face.push_back(q); }
            GdiObject o; o.font = f; m.keep(id, o);
            break;
        }
        case 83: case 84: {
            r.take(16); u32(); r.take(8);
            Pt at = pt(point(false));
            uint32_t n = u32(), from = u32(), options = u32();
            RectF box = rect();
            uint32_t gaps = u32();
            size_t each = type == 84 ? 2 : 1;
            if (from < 8 || size_t(from) - 8 + size_t(n) * each > size) { if (options & 2) m.text(nullptr, 0, at, options, &box, {}); break; }
            std::u16string s;
            for (uint32_t k = 0; k < n; k++) { const uint8_t *q = data + from - 8 + k * each; s.push_back(char16_t(each == 2 ? q[0] | q[1] << 8 : q[0])); }
            std::vector<double> dx;
            size_t wide = options & 0x2000 ? 8 : 4;
            if (gaps >= 8 && size_t(gaps) - 8 + n * wide <= size) for (uint32_t k = 0; k < n; k++) { int32_t v; memcpy(&v, data + gaps - 8 + k * wide, 4); dx.push_back(v); }
            m.text(s.data(), s.size(), at, options, options & 6 ? &box : nullptr, dx);
            break;
        }
        case 108: {
            Pt at = pt(point(false));
            uint32_t n = u32(), options = u32();
            u32(); r.take(8);
            RectF box{};
            if (!(options & 0x100)) box = rect();
            std::u16string s;
            for (uint32_t k = 0; k < n && r.left(); k++) s.push_back(options & 0x200 ? char16_t(r.get<uint8_t>()) : r.get<char16_t>());
            m.text(s.data(), s.size(), at, options, !(options & 0x100) && options & 6 ? &box : nullptr, {});
            break;
        }
        case 93: case 94: { uint32_t id = u32(); u32(); uint32_t a = u32(), b = u32(), d = u32(); m.keep(id, m.make_pattern(dib(a, b, d, u32()))); break; }
        case 95: {
            uint32_t id = u32();
            r.take(16);
            auto p = std::make_shared<GdiPen>();
            p->style = n32(); p->width = u32();
            uint32_t style = u32(), color = u32(), hatch = u32(), n = u32();
            p->color = color_of(color);
            if (!(p->style & 0x10000)) p->width = 0;
            if (style == 2) p->brush = m.make_brush(2, color, hatch).brush;
            for (uint32_t k = 0; k < n && k < 16 && r.left(); k++) p->dashes.push_back(REAL(u32()));
            GdiObject o; o.pen = p; m.keep(id, o);
            break;
        }
        case 114: case 116: {
            r.take(16);
            double x = n32(), y = n32(), w = n32(), h = n32();
            uint32_t blend = u32();
            double sx = n32(), sy = n32();
            r.take(24 + 4 + 4);
            uint32_t a = u32(), b = u32(), d = u32(), e = u32();
            double sw = n32(), sh = n32();
            Bitmap *image = dib(a, b, d, e);
            if (!image) break;
            // Colours come premultiplied when the record says that they have alpha.
            bool clear = type == 114 && blend >> 24 & 1 && image->format == Format32;
            if (clear) image->format = FormatPARGB;
            Bitmap *made = new Bitmap(image->w, image->h, FormatARGB, false);
            Pixels p = image->pixels();
            uint32_t constant = blend >> 16 & 255;
            for (auto &q : p.at) {
                if (type == 116) { if ((q & 0xFFFFFF) == (color_of(blend) & 0xFFFFFF)) q = 0; else q |= 0xFF000000; continue; }
                if (!clear) q |= 0xFF000000;
                q = (q & 0xFFFFFF) | over255((q >> 24) * constant) << 24;
            }
            made->set(p);
            delete image;
            m.blit(made, x, y, w, h, sx, sy, sw, sh, 0xCC0020);
            break;
        }
        case 118: {
            r.take(16);
            uint32_t vertices = u32(), n = u32(), mode = u32();
            struct Vertex { INT x, y; uint16_t c[4]; };
            std::vector<Vertex> v;
            if (!r.array(v, vertices)) break;
            m.ready();
            auto color = [](const Vertex &q) { return 0xFF000000 | uint32_t(q.c[0] >> 8) << 16 | uint32_t(q.c[1] >> 8) << 8 | uint32_t(q.c[2] >> 8); };
            for (uint32_t k = 0; k < n && r.left(); k++) {
                uint32_t a = u32(), b = u32(), d = mode == 2 ? u32() : 0;
                if (a >= v.size() || b >= v.size() || d >= v.size()) continue;
                if (mode != 2) {
                    LineBrush l;
                    RectF q{ REAL(std::min(v[a].x, v[b].x)), REAL(std::min(v[a].y, v[b].y)), REAL(std::abs(double(v[a].x) - v[b].x)), REAL(std::abs(double(v[a].y) - v[b].y)) };
                    if (!(q.Width > 0) || !(q.Height > 0)) continue;
                    bool turned = mode ? v[a].y > v[b].y : v[a].x > v[b].x;
                    l.rect = q; l.from = color(turned ? v[b] : v[a]); l.to = color(turned ? v[a] : v[b]);
                    l.start = mode ? Xform{ 0, q.Height, q.Width, 0, q.X, q.Y } : Xform{ q.Width, 0, 0, q.Height, q.X, q.Y };
                    fill_rects(m.g, l, &q, 1);
                } else {
                    PathBrush t;
                    PointF q[3] = { { REAL(v[a].x), REAL(v[a].y) }, { REAL(v[b].x), REAL(v[b].y) }, { REAL(v[d].x), REAL(v[d].y) } };
                    t.path.polygon(q, 3);
                    t.around = { color(v[a]), color(v[b]), color(v[d]) };
                    t.center = { (q[0].X + q[1].X + q[2].X) / 3, (q[0].Y + q[1].Y + q[2].Y) / 3 };
                    ARGB mid = 0xFF000000;
                    for (int s = 0; s < 24; s += 8) mid |= ((t.around[0] >> s & 255) + (t.around[1] >> s & 255) + (t.around[2] >> s & 255)) / 3 << s;
                    t.middle = mid;
                    fill_path(m.g, t, t.path);
                }
            }
            break;
        }
        default: break;
    }
}

void GdiPlayer::wmf(uint16_t function, const uint8_t *data, size_t size) {
    Impl &m = *i;
    Context &c = m.c;
    // Parameters are words, those of a function's in the opposite order.
    size_t n = size / 2;
    auto s = [&](size_t k) { int16_t v = 0; if (k < n) memcpy(&v, data + 2 * k, 2); return int(v); };
    auto u = [&](size_t k) { return uint32_t(uint16_t(s(k))); };
    auto d = [&](size_t k) { return u(k) | u(k + 1) << 16; };
    auto rect = [&](size_t k) { int b = s(k), r = s(k + 1), t = s(k + 2), l = s(k + 3); return RectF{ REAL(std::min(l, r)), REAL(std::min(t, b)), REAL(std::abs(r - l)), REAL(std::abs(b - t)) }; };
    auto dib = [&](size_t word) { return word * 2 < size ? bitmap_from_dib(data + word * 2, nullptr, size - word * 2) : nullptr; };
    switch (function) {
        case 0x0201: c.ground = color_of(d(0)); break;
        case 0x0102: c.back = s(0); break;
        case 0x0103: c.map = s(0); break;
        case 0x0104: c.rop = s(0); break;
        case 0x0106: c.fill = s(0); break;
        case 0x0107: c.stretch = s(0); break;
        case 0x0209: c.text = color_of(d(0)); break;
        case 0x020B: c.wy = s(0); c.wx = s(1); break;
        case 0x020C: c.wh = s(0); c.ww = s(1); break;
        case 0x020D: c.vy = s(0); c.vx = s(1); break;
        case 0x020E: c.vh = s(0); c.vw = s(1); break;
        case 0x020F: c.wy += s(0); c.wx += s(1); break;
        case 0x0211: c.vy += s(0); c.vx += s(1); break;
        case 0x0410: if (s(0) && s(2)) { c.wh = c.wh * s(1) / s(0); c.ww = c.ww * s(3) / s(2); } break;
        case 0x0412: if (s(0) && s(2)) { c.vh = c.vh * s(1) / s(0); c.vw = c.vw * s(3) / s(2); } break;
        case 0x0213: m.line_to({ { REAL(s(1)), REAL(s(0)) } }, false); break;
        case 0x0214: c.at = { double(s(1)), double(s(0)) }; break;
        case 0x0415: m.clip(Region::of(rect(0)), CombineExclude, true); break;
        case 0x0416: m.clip(Region::of(rect(0)), CombineIntersect, true); break;
        case 0x0817: case 0x081A: case 0x0830: m.arc(s(7), s(6), s(5), s(4), { double(s(3)), double(s(2)) }, { double(s(1)), double(s(0)) }, function == 0x0817 ? 0 : function == 0x081A ? 2 : 1); break;
        case 0x0418: { Path p; p.ellipse(rect(0)); m.shape(p, true); break; }
        case 0x041B: { Path p; p.rect(rect(0)); m.shape(p, true); break; }
        case 0x061C: m.round_rect(rect(2), s(1), s(0)); break;
        case 0x061D: m.blit(nullptr, s(5), s(4), s(3), s(2), 0, 0, 0, 0, d(0)); break;
        case 0x001E: m.saved.push_back(c); break;
        case 0x0127: { int k = s(0); size_t at = k < 0 ? m.saved.size() - std::min(m.saved.size(), size_t(-k)) : size_t(std::max(0, k - 1)); if (at < m.saved.size()) { c = m.saved[at]; m.saved.resize(at); } break; }
        case 0x041F: { SolidBrush b(color_of(d(0))); m.ready(); RectF q{ REAL(s(3)), REAL(s(2)), 1, 1 }; fill_rects(m.g, b, &q, 1); break; }
        case 0x0220: { Pt v = m.logical().vector({ double(s(1)), double(s(0)) }); c.clip.transform(moved(v.x, v.y)); break; }
        case 0x0521: { size_t k = u(0), words = (k + 1) / 2; std::u16string t; for (size_t j = 0; j < k && 2 + j < size; j++) t.push_back(data[2 + j]); m.text(t.data(), t.size(), { double(s(2 + words)), double(s(1 + words)) }, 0, nullptr, {}); break; }
        case 0x0A32: {
            Pt at{ double(s(1)), double(s(0)) };
            size_t k = u(2), from = 8;
            uint32_t options = u(3);
            RectF box{};
            if (options & 6) { box = { REAL(s(4)), REAL(s(5)), REAL(s(6) - s(4)), REAL(s(7) - s(5)) }; from = 16; }
            std::u16string t;
            for (size_t j = 0; j < k && from + j < size; j++) t.push_back(data[from + j]);
            std::vector<double> dx;
            size_t gaps = (from + k + 1) / 2;
            if (gaps + k <= n) for (size_t j = 0; j < k; j++) dx.push_back(s(gaps + j));
            m.text(t.data(), t.size(), at, options, options & 6 ? &box : nullptr, dx);
            break;
        }
        case 0x0324: case 0x0325: { std::vector<PointF> v; for (size_t k = 0; k < u(0); k++) v.push_back({ REAL(s(1 + 2 * k)), REAL(s(2 + 2 * k)) }); Path p; if (function == 0x0324) p.polygon(v.data(), v.size()); else p.lines(v.data(), v.size()); m.shape(p, function == 0x0324); break; }
        case 0x0538: { size_t count = u(0), at = 1 + count; Path p; for (size_t k = 0; k < count && at < n; k++) { std::vector<PointF> v; for (size_t j = 0; j < u(1 + k) && at < n; j++, at += 2) v.push_back({ REAL(s(at)), REAL(s(at + 1)) }); p.polygon(v.data(), v.size()); } m.shape(p, true); break; }
        case 0x012D: m.select(u(0)); break;
        case 0x012C: m.select(u(0)); break;
        case 0x012B: case 0x0228: { uint32_t id = u(0); auto b = function == 0x0228 && u(1) < m.objects.size() ? m.objects[u(1)].brush : c.brush; if (id < m.objects.size() && m.objects[id].region && b) { m.ready(); fill_region(m.g, *b, *m.objects[id].region); } break; }
        case 0x012E: c.align = s(0); break;
        case 0x01F0: if (u(0) < m.objects.size()) m.objects[u(0)] = {}; break;
        case 0x02FA: { auto p = std::make_shared<GdiPen>(); p->style = s(0); p->width = s(1); p->color = color_of(d(3)); if (p->width > 1) p->style |= 0x10000; GdiObject o; o.pen = p; m.keep_next(o); break; }
        case 0x02FC: m.keep_next(m.make_brush(u(0), d(1), u(3))); break;
        case 0x02FB: {
            auto f = std::make_shared<GdiFont>();
            f->height = s(0); f->escapement = s(2); f->weight = s(4);
            if (size >= 18) { f->italic = data[10]; f->underline = data[11]; f->strike = data[12]; f->pitch = data[17]; for (size_t k = 18; k < size && data[k] && k < 50; k++) f->face.push_back(data[k]); }
            GdiObject o; o.font = f; m.keep_next(o);
            break;
        }
        case 0x00F7: case 0x01F9: { GdiObject o; o.hollow = true; if (function == 0x01F9) o = m.make_brush(0, 0x808080, 0); m.keep_next(o); break; }
        case 0x0142: m.keep_next(m.make_pattern(dib(2))); break;
        case 0x06FF: {
            // Bands of rows: the count of numbers, the top and bottom, and pairs of left and right.
            Scans all;
            size_t bands = u(5), at = 11;
            for (size_t k = 0; k < bands && at + 3 < n; k++) { size_t pairs = u(at); int t = s(at + 1), b = s(at + 2); for (size_t j = 0; j + 1 < pairs; j += 2) all = combine(all, Scans::of({ s(at + 3 + j), t, s(at + 4 + j), b }), CombineUnion); at += 4 + pairs; }
            GdiObject o; o.region = std::make_shared<Region>(); o.region->root = region_from_scans(all); m.keep_next(o);
            break;
        }
        case 0x0940: if (n > 9) { if (auto *b = dib(8)) m.blit(b, s(7), s(6), s(5), s(4), s(3), s(2), s(5), s(4), d(0)); } else m.blit(nullptr, s(8), s(7), s(6), s(5), 0, 0, 0, 0, d(0)); break;
        case 0x0B41: if (n > 11) { if (auto *b = dib(10)) m.blit(b, s(9), s(8), s(7), s(6), s(5), s(4), s(3), s(2), d(0)); } else m.blit(nullptr, s(10), s(9), s(8), s(7), 0, 0, 0, 0, d(0)); break;
        case 0x0F43: if (auto *b = dib(11)) m.blit(b, s(10), s(9), s(8), s(7), s(6), s(5), s(4), s(3), d(0)); break;
        case 0x0D33: if (auto *b = dib(9)) { double h = s(5), w = s(6), y = s(3); m.blit(b, s(8), s(7), w, h, s(4), b->h - y - h, w, h, 0xCC0020); } break;
        default: break;
    }
}
