// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// EMF+: its objects, written and read, and playing its records.
#include "metafile.hpp"

static void put_sized(Writer &w, const std::function<void()> &f) { size_t at = w.b.size(); w.put(uint32_t(0)); f(); w.set(at, uint32_t(w.b.size() - at - 4)); }
static Reader sized(Reader &r) { uint32_t n = r.get<uint32_t>(); const uint8_t *p = r.take(n); return p ? Reader(p, n) : Reader(r.end, 0); }

// Brushes.
static void write_blend(Writer &w, const Blend &b) {
    if (!b.colors.empty()) { w.put(uint32_t(b.colors.size())); w.array(b.stops); w.array(b.colors); }
    else { w.put(uint32_t(b.factors.size())); w.array(b.positions); w.array(b.factors); }
}
static bool blends(const Blend &b) { return !b.colors.empty() || b.factors.size() > 1; }
static uint32_t gradient_flags(const GradientBrush &b) { return (b.m.identity() ? 0u : 2u) | (!b.blend.colors.empty() ? 4u : b.blend.factors.size() > 1 ? 8u : 0u) | (b.gamma ? 0x80u : 0u); }
void write_brush(Writer &w, const Brush &b) {
    static constexpr uint32_t KIND[] = { 0, 1, 2, 3, 4 };
    w.put(GRAPHICS_VERSION);
    w.put(KIND[b.kind]);
    switch (b.kind) {
        case BrushSolid: w.put(static_cast<const SolidBrush &>(b).color); break;
        case BrushHatch: { auto &h = static_cast<const HatchBrush &>(b); w.put(h.style); w.put(h.fore); w.put(h.back); break; }
        case BrushTexture: { auto &t = static_cast<const TextureBrush &>(b); w.put(uint32_t(t.m.identity() ? 0 : 2)); w.put(t.wrap); if (!t.m.identity()) write_matrix(w, t.m); write_image(w, *t.image, nullptr); break; }
        case BrushLinearGradient: {
            auto &l = static_cast<const LineBrush &>(b);
            // The colours go across the rectangle from left to right, and the transform turns that.
            Xform rect{ l.rect.Width, 0, 0, l.rect.Height, l.rect.X, l.rect.Y }, m = then(rect.inverse(), then(l.start, l.m));
            w.put((gradient_flags(l) & ~2u) | 2u); w.put(l.wrap); w.put(l.rect); w.put(l.from); w.put(l.to); w.put(l.from); w.put(l.to);
            write_matrix(w, m);
            if (blends(l.blend)) write_blend(w, l.blend);
            break;
        }
        case BrushPathGradient: {
            auto &p = static_cast<const PathBrush &>(b);
            bool focus = p.focus_x != 0 || p.focus_y != 0;
            w.put(gradient_flags(p) | 1u | (focus ? 0x40u : 0u)); w.put(p.wrap); w.put(p.middle); w.put(p.center); w.put(uint32_t(p.around.size())); w.array(p.around);
            put_sized(w, [&] { write_path(w, p.path); });
            if (!p.m.identity()) write_matrix(w, p.m);
            if (blends(p.blend)) write_blend(w, p.blend);
            if (focus) { w.put(uint32_t(2)); w.put(p.focus_x); w.put(p.focus_y); }
            break;
        }
    }
}
static void read_blend(Reader &r, uint32_t flags, Blend &b) {
    if (!(flags & 0x1C)) return;
    uint32_t n = r.get<uint32_t>();
    if (flags & 4) { r.array(b.stops, n); r.array(b.colors, n); if (b.colors.size() < 2) { b.colors.clear(); b.stops.clear(); } }
    else { r.array(b.positions, n); r.array(b.factors, n); if (b.factors.empty()) { b.factors = { 1 }; b.positions = { 0 }; } }
}
std::shared_ptr<Brush> read_brush(Reader &r) {
    r.get<uint32_t>();
    switch (r.get<uint32_t>()) {
        case 0: return std::make_shared<SolidBrush>(r.get<ARGB>());
        case 1: { INT s = r.get<INT>(); ARGB f = r.get<ARGB>(), b = r.get<ARGB>(); return std::make_shared<HatchBrush>(s, f, b); }
        case 2: {
            auto t = std::make_shared<TextureBrush>();
            uint32_t flags = r.get<uint32_t>();
            t->wrap = r.get<INT>();
            if (flags & 2) t->m = read_matrix(r);
            auto i = read_image(r);
            auto *b = bitmap_of(i.get());
            if (!b) return nullptr;
            t->image = std::static_pointer_cast<Bitmap>(i);
            t->pixels = std::make_shared<Pixels>(b->pixels());
            return t;
        }
        case 3: {
            auto p = std::make_shared<PathBrush>();
            uint32_t flags = r.get<uint32_t>();
            p->wrap = r.get<INT>(); p->middle = r.get<ARGB>(); p->center = r.get<PointF>();
            r.array(p->around, r.get<uint32_t>());
            if (p->around.empty()) p->around = { 0xFFFFFFFF };
            if (flags & 1) { Reader q = sized(r); if (!read_path(q, p->path)) return nullptr; }
            else { std::vector<PointF> v; r.array(v, r.get<uint32_t>()); p->path.polygon(v.data(), v.size()); }
            if (flags & 2) p->m = read_matrix(r);
            read_blend(r, flags, p->blend);
            if (flags & 0x40) { r.get<uint32_t>(); p->focus_x = r.get<REAL>(); p->focus_y = r.get<REAL>(); }
            p->gamma = flags & 0x80;
            return r.ok && p->path.points.size() > 1 ? p : nullptr;
        }
        case 4: {
            auto l = std::make_shared<LineBrush>();
            uint32_t flags = r.get<uint32_t>();
            l->wrap = r.get<INT>(); l->rect = r.get<RectF>(); l->from = r.get<ARGB>(); l->to = r.get<ARGB>();
            r.get<uint64_t>();
            if (flags & 2) l->m = read_matrix(r);
            read_blend(r, flags, l->blend);
            l->gamma = flags & 0x80;
            l->start = { l->rect.Width, 0, 0, l->rect.Height, l->rect.X, l->rect.Y };
            return l;
        }
        default: return nullptr;
    }
}

// Line caps and pens.
static void write_cap(Writer &w, const CustomCap &c) {
    w.put(GRAPHICS_VERSION);
    w.put(uint32_t(c.arrow));
    if (c.arrow) {
        w.put(c.width); w.put(c.height); w.put(c.middle); w.put(uint32_t(c.filled)); w.put(c.start); w.put(c.end); w.put(c.join); w.put(c.miter); w.put(c.scale); w.put(PointF{}); w.put(PointF{});
        return;
    }
    w.put(uint32_t((c.fill ? 1 : 0) | (c.line ? 2 : 0)));
    w.put(c.base); w.put(c.inset); w.put(c.start); w.put(c.end); w.put(c.join); w.put(c.miter); w.put(c.scale); w.put(PointF{}); w.put(PointF{});
    if (c.fill) put_sized(w, [&] { write_path(w, *c.fill); });
    if (c.line) put_sized(w, [&] { write_path(w, *c.line); });
}
static std::shared_ptr<CustomCap> read_cap(Reader r) {
    auto c = std::make_shared<CustomCap>();
    r.get<uint32_t>();
    if (r.get<uint32_t>()) {
        c->arrow = true;
        c->width = r.get<REAL>(); c->height = r.get<REAL>(); c->middle = r.get<REAL>(); c->filled = r.get<uint32_t>(); c->start = r.get<INT>(); c->end = r.get<INT>(); c->join = r.get<INT>(); c->miter = r.get<REAL>(); c->scale = r.get<REAL>();
        c->shape();
        return r.ok ? c : nullptr;
    }
    uint32_t flags = r.get<uint32_t>();
    c->base = r.get<INT>(); c->inset = r.get<REAL>(); c->start = r.get<INT>(); c->end = r.get<INT>(); c->join = r.get<INT>(); c->miter = r.get<REAL>(); c->scale = r.get<REAL>();
    r.get<PointF>(); r.get<PointF>();
    if (flags & 1) { Reader q = sized(r); Path p; if (read_path(q, p)) c->fill = p; }
    if (flags & 2) { Reader q = sized(r); Path p; if (read_path(q, p)) c->line = p; }
    return r.ok ? c : nullptr;
}
void write_pen(Writer &w, const Pen &p) {
    uint32_t flags = (p.m.identity() ? 0 : 1) | (p.start ? 2 : 0) | (p.end ? 4 : 0) | (p.join ? 8 : 0) | (p.miter != 10 ? 0x10 : 0) | (p.dash ? 0x20 : 0) | (p.dash_cap ? 0x40 : 0) | (p.offset != 0 ? 0x80 : 0)
        | (p.dash == DashCustom ? 0x100 : 0) | (p.align ? 0x200 : 0) | (!p.compound.empty() ? 0x400 : 0) | (p.custom_start ? 0x800 : 0) | (p.custom_end ? 0x1000 : 0);
    w.put(GRAPHICS_VERSION); w.put(uint32_t(0)); w.put(flags); w.put(p.unit); w.put(p.width);
    if (flags & 1) write_matrix(w, p.m);
    if (flags & 2) w.put(p.start);
    if (flags & 4) w.put(p.end);
    if (flags & 8) w.put(p.join);
    if (flags & 0x10) w.put(p.miter);
    if (flags & 0x20) w.put(p.dash);
    if (flags & 0x40) w.put(p.dash_cap);
    if (flags & 0x80) w.put(p.offset);
    if (flags & 0x100) { w.put(uint32_t(p.dashes.size())); w.array(p.dashes); }
    if (flags & 0x200) w.put(p.align);
    if (flags & 0x400) { w.put(uint32_t(p.compound.size())); w.array(p.compound); }
    if (flags & 0x800) put_sized(w, [&] { write_cap(w, *p.custom_start); });
    if (flags & 0x1000) put_sized(w, [&] { write_cap(w, *p.custom_end); });
    write_brush(w, *p.brush);
}
static std::shared_ptr<Pen> read_pen(Reader &r) {
    auto p = std::make_shared<Pen>();
    r.get<uint64_t>();
    uint32_t flags = r.get<uint32_t>();
    p->unit = r.get<INT>(); p->width = r.get<REAL>();
    if (flags & 1) p->m = read_matrix(r);
    if (flags & 2) p->start = r.get<INT>();
    if (flags & 4) p->end = r.get<INT>();
    if (flags & 8) p->join = r.get<INT>();
    if (flags & 0x10) p->miter = r.get<REAL>();
    if (flags & 0x20) p->dash = r.get<INT>();
    if (flags & 0x40) p->dash_cap = r.get<INT>();
    if (flags & 0x80) p->offset = r.get<REAL>();
    if (flags & 0x100) { r.array(p->dashes, r.get<uint32_t>()); p->dash = p->dashes.empty() ? INT(DashSolid) : INT(DashCustom); }
    if (flags & 0x200) p->align = r.get<INT>();
    if (flags & 0x400) r.array(p->compound, r.get<uint32_t>());
    if (flags & 0x800) p->custom_start = read_cap(sized(r));
    if (flags & 0x1000) p->custom_end = read_cap(sized(r));
    if (p->start == CapCustom && !p->custom_start) p->start = CapFlat;
    if (p->end == CapCustom && !p->custom_end) p->end = CapFlat;
    p->brush = read_brush(r);
    return p->brush && r.ok ? p : nullptr;
}

// Images.
void write_image(Writer &w, Image &i, const ImageAttributes *a) {
    w.put(GRAPHICS_VERSION);
    if (auto *f = metafile_of(&i)) {
        w.put(uint32_t(2)); w.put(f->header.Type); w.put(uint32_t(f->bytes.size())); w.array(f->bytes); w.pad();
        return;
    }
    auto *b = bitmap_of(&i);
    Bytes png;
    if (a && a->changes(1)) {
        Bitmap n(b->w, b->h, FormatARGB, false);
        Pixels p = b->pixels();
        a->apply(1, p.at.data(), p.at.size());
        n.set(p);
        n.dpi_x = b->dpi_x; n.dpi_y = b->dpi_y;
        encode_png(n, png);
    } else encode_png(*b, png);
    w.put(uint32_t(1)); w.put(uint32_t(0)); w.put(uint32_t(0)); w.put(uint32_t(0)); w.put(uint32_t(0)); w.put(uint32_t(1)); w.array(png); w.pad();
}
std::shared_ptr<Image> read_image(Reader &r) {
    r.get<uint32_t>();
    uint32_t kind = r.get<uint32_t>();
    if (kind == 1) {
        INT w = r.get<INT>(), h = r.get<INT>(), stride = r.get<INT>(), format = r.get<INT>();
        uint32_t packed = r.get<uint32_t>();
        if (packed) { Bitmap *b = nullptr; Bytes v(r.p, r.end); r.p = r.end; return open_bitmap(std::move(v), b) == Ok ? std::shared_ptr<Image>(b) : nullptr; }
        if (!known_format(format) || w <= 0 || h <= 0 || w > 65535 || h > 65535 || std::abs(stride) < (int64_t(w) * bits_of(format) + 7) / 8) return nullptr;
        auto b = std::make_shared<Bitmap>(w, h, format);
        if (format & FormatIndexed) { b->palette_flags = r.get<uint32_t>(); r.array(b->palette, std::min(256u, r.get<uint32_t>())); }
        if (r.left() < size_t(std::abs(stride)) * size_t(h)) return nullptr;
        for (int y = 0; y < h; y++) memcpy(b->row(y), r.p + size_t(std::abs(stride)) * size_t(y), size_t(std::min(b->stride, std::abs(stride))));
        r.take(size_t(std::abs(stride)) * size_t(h));
        return b;
    }
    if (kind == 2) {
        r.get<uint32_t>();
        uint32_t n = r.get<uint32_t>();
        const uint8_t *p = r.take(std::min<size_t>(n, r.left()));
        return p ? std::shared_ptr<Image>(metafile_from(Bytes(p, r.p))) : nullptr;
    }
    return nullptr;
}

// Fonts and formats.
void write_font(Writer &w, const Font &f) { w.put(GRAPHICS_VERSION); w.put(f.size); w.put(f.unit); w.put(f.style); w.put(uint32_t(0)); w.put(uint32_t(f.family->name.size())); w.put(f.family->name.data(), f.family->name.size() * 2); w.pad(); }
static std::shared_ptr<Font> read_font(Reader &r) {
    auto f = std::make_shared<Font>();
    r.get<uint32_t>();
    f->size = r.get<REAL>(); f->unit = r.get<INT>(); f->style = r.get<INT>();
    r.get<uint32_t>();
    std::vector<char16_t> name;
    if (!r.array(name, r.get<uint32_t>())) return nullptr;
    f->family = family_named(std::u16string(name.begin(), name.end()), nullptr);
    if (!f->family) f->family = generic(1);
    return f->size > 0 ? f : nullptr;
}
void write_format(Writer &w, const StringFormat &f) {
    w.put(GRAPHICS_VERSION); w.put(f.flags); w.put(uint32_t(f.language)); w.put(f.align); w.put(f.line_align); w.put(f.digits); w.put(uint32_t(f.digit_language)); w.put(f.first_tab); w.put(f.hotkey);
    w.put(f.leading); w.put(f.trailing); w.put(f.tracking); w.put(f.trimming); w.put(uint32_t(f.tabs.size())); w.put(uint32_t(f.ranges.size())); w.array(f.tabs); w.array(f.ranges);
}
static std::shared_ptr<StringFormat> read_format(Reader &r) {
    auto f = std::make_shared<StringFormat>();
    r.get<uint32_t>();
    f->flags = r.get<UINT>(); f->language = WORD(r.get<uint32_t>()); f->align = r.get<INT>(); f->line_align = r.get<INT>(); f->digits = r.get<INT>(); f->digit_language = WORD(r.get<uint32_t>()); f->first_tab = r.get<REAL>(); f->hotkey = r.get<INT>();
    f->leading = r.get<REAL>(); f->trailing = r.get<REAL>(); f->tracking = r.get<REAL>(); f->trimming = r.get<INT>();
    uint32_t tabs = r.get<uint32_t>(), ranges = r.get<uint32_t>();
    r.array(f->tabs, tabs); r.array(f->ranges, ranges);
    return r.ok ? f : nullptr;
}

// Playing. The attributes that the whole picture is drawn with change plain colours as they are read.
static void recolor(Brush *b, const ImageAttributes *a, INT which) { if (b && a && b->kind == BrushSolid && a->changes(which)) a->apply(which, &static_cast<SolidBrush *>(b)->color, 1); }
void PlusPlayer::object(uint16_t flags, Reader &r) {
    Slot &s = slots[flags & 0xFF];
    switch (flags >> 8 & 0x7F) {
        case 1: s.brush = read_brush(r); recolor(s.brush.get(), change, 2); break;
        case 2: s.pen = read_pen(r); if (s.pen) recolor(s.pen->brush.get(), change, 3); break;
        case 3: { auto p = std::make_shared<Path>(); if (read_path(r, *p)) s.path = p; break; }
        case 4: { auto p = std::make_shared<Region>(); if (read_region(r, *p)) s.region = p; break; }
        case 5: s.image = read_image(r); break;
        case 6: s.font = read_font(r); break;
        case 7: s.format = read_format(r); break;
        case 8: { auto a = std::make_shared<ImageAttributes>(); r.get<uint64_t>(); a->wrap = r.get<INT>(); a->outside = r.get<ARGB>(); a->clamp = r.get<INT>(); if (r.ok && a->wrap >= 0 && a->wrap <= 4) s.attributes = a; break; }
        default: break;
    }
}
std::shared_ptr<Brush> PlusPlayer::brush(uint16_t flags, uint32_t v) const {
    if (!(flags & 0x8000)) return slots[v & 0xFF].brush;
    auto b = std::make_shared<SolidBrush>(v);
    recolor(b.get(), change, 2);
    return b;
}
static RectF read_rect(Reader &r, bool small) { if (!small) return r.get<RectF>(); REAL v[4]; for (auto &x : v) x = r.get<int16_t>(); return { v[0], v[1], v[2], v[3] }; }
static std::vector<PointF> read_points(Reader &r, uint16_t flags, uint32_t n) {
    std::vector<PointF> v;
    if (n > r.left()) { r.ok = false; return v; }
    PointF at{};
    for (uint32_t i = 0; i < n; i++) {
        if (flags & 0x800) { int x = relative(r), y = relative(r); at = { at.X + REAL(x), at.Y + REAL(y) }; }
        else if (flags & 0x4000) { REAL x = r.get<int16_t>(); at = { x, REAL(r.get<int16_t>()) }; }
        else at = r.get<PointF>();
        v.push_back(at);
    }
    return v;
}
void PlusPlayer::play(uint16_t type, uint16_t flags, const uint8_t *data, size_t size) {
    Reader r(data, size);
    if (type == 0x4008) {
        if (flags & 0x8000) { r.get<uint32_t>(); joined.insert(joined.end(), r.p, r.end); return; }
        if (!joined.empty()) { joined.insert(joined.end(), data, data + size); Bytes all = std::move(joined); joined.clear(); Reader q(all.data(), all.size()); object(flags, q); return; }
        object(flags, r);
        return;
    }
    gdi = false;
    Slot &s = slots[flags & 0xFF];
    bool small = flags & 0x4000;
    INT order = flags & 0x2000 ? 1 : 0;
    auto multiply = [&](const Xform &m) { put(g.s.world, m, order); };
    auto clip = [&](NodeRef n) { Region x; x.root = std::move(n); x.transform(g.world()); g.s.clip.combine(x.root, flags >> 8 & 15); g.clip_changed(); };
    auto fill = [&](const std::shared_ptr<Brush> &b, const Path &p) { if (b && r.ok) fill_path(g, *b, p); };
    auto draw = [&](const Path &p) { if (s.pen && r.ok) draw_path(g, *s.pen, p); };
    Path p;
    switch (type) {
        case 0x4004: gdi = true; break;
        case 0x4009: clear(g, r.get<ARGB>()); break;
        case 0x400A: {
            auto b = brush(flags, r.get<uint32_t>());
            uint32_t n = r.get<uint32_t>();
            std::vector<RectF> v;
            for (uint32_t i = 0; i < n && r.ok; i++) v.push_back(read_rect(r, small));
            if (b && r.ok) fill_rects(g, *b, v.data(), INT(v.size()));
            break;
        }
        case 0x400B: { uint32_t n = r.get<uint32_t>(); for (uint32_t i = 0; i < n && r.ok; i++) { Path q; q.rect(read_rect(r, small)); draw(q); } break; }
        case 0x400C: { auto b = brush(flags, r.get<uint32_t>()); auto v = read_points(r, flags, r.get<uint32_t>()); p.polygon(v.data(), v.size()); fill(b, p); break; }
        case 0x400D: { auto v = read_points(r, flags, r.get<uint32_t>()); if (flags & 0x2000) p.polygon(v.data(), v.size()); else p.lines(v.data(), v.size()); draw(p); break; }
        case 0x400E: { auto b = brush(flags, r.get<uint32_t>()); p.ellipse(read_rect(r, small)); fill(b, p); break; }
        case 0x400F: p.ellipse(read_rect(r, small)); draw(p); break;
        case 0x4010: { auto b = brush(flags, r.get<uint32_t>()); REAL a = r.get<REAL>(), w = r.get<REAL>(); p.pie(read_rect(r, small), a, w); fill(b, p); break; }
        case 0x4011: { REAL a = r.get<REAL>(), w = r.get<REAL>(); p.pie(read_rect(r, small), a, w); draw(p); break; }
        case 0x4012: { REAL a = r.get<REAL>(), w = r.get<REAL>(); p.arc(read_rect(r, small), a, w); draw(p); break; }
        case 0x4013: { auto b = brush(flags, r.get<uint32_t>()); if (b && s.region) fill_region(g, *b, *s.region); break; }
        case 0x4014: { auto b = brush(flags, r.get<uint32_t>()); if (s.path) fill(b, *s.path); break; }
        case 0x4015: { auto &pen = slots[r.get<uint32_t>() & 0xFF].pen; if (pen && s.path) draw_path(g, *pen, *s.path); break; }
        case 0x4016: { auto b = brush(flags, r.get<uint32_t>()); REAL t = r.get<REAL>(); auto v = read_points(r, flags, r.get<uint32_t>()); p.fill = flags & 0x2000 ? FillWinding : FillAlternate; if (v.size() > 2) p.closed_curve(v.data(), v.size(), t); fill(b, p); break; }
        case 0x4017: { REAL t = r.get<REAL>(); auto v = read_points(r, flags, r.get<uint32_t>()); if (v.size() > 2) p.closed_curve(v.data(), v.size(), t); draw(p); break; }
        case 0x4018: {
            REAL t = r.get<REAL>();
            uint32_t from = r.get<uint32_t>(), n = r.get<uint32_t>();
            auto v = read_points(r, flags, r.get<uint32_t>());
            if (v.size() > 1 && from < v.size() && n <= v.size() - 1 - from) p.curve(v.data(), v.size(), from, n, t);
            draw(p);
            break;
        }
        case 0x4019: { auto v = read_points(r, flags, r.get<uint32_t>()); if (!v.empty()) p.start(v[0]); for (size_t i = 1; i + 2 < v.size(); i += 3) p.bezier(v[i], v[i + 1], v[i + 2]); draw(p); break; }
        case 0x401A: case 0x401B: {
            uint32_t a = r.get<uint32_t>();
            INT unit = r.get<INT>();
            RectF from = r.get<RectF>();
            PointF to[3];
            if (type == 0x401A) { RectF q = read_rect(r, small); to[0] = { q.X, q.Y }; to[1] = { q.right(), q.Y }; to[2] = { q.X, q.bottom() }; }
            else { auto v = read_points(r, flags, r.get<uint32_t>()); if (v.size() < 3) break; std::copy_n(v.begin(), 3, to); }
            if (!r.ok || !s.image) break;
            const ImageAttributes *with = change ? change : a < 256 ? slots[a].attributes.get() : nullptr;
            draw_image(g, *s.image, to, from, unit, with, nullptr, nullptr, nullptr);
            break;
        }
        case 0x401C: {
            auto b = brush(flags, r.get<uint32_t>());
            uint32_t format = r.get<uint32_t>(), n = r.get<uint32_t>();
            RectF box = r.get<RectF>();
            std::vector<char16_t> text;
            if (r.array(text, n) && n && b && s.font) draw_string(g, text.data(), INT(n), *s.font, box, format < 256 ? slots[format].format.get() : nullptr, b.get());
            break;
        }
        case 0x401D: g.s.origin_x = r.get<INT>(); g.s.origin_y = r.get<INT>(); break;
        case 0x401E: { INT v = flags >> 1 & 0x7F; g.s.smoothing = v == 2 || v == 4 || v == 5 ? (v == 2 ? 4 : v) : flags & 1 && v > 5 ? 4 : 3; break; }
        case 0x401F: g.s.hint = std::min(flags & 0xFF, 5); break;
        case 0x4020: { UINT v = flags & 0xFFF; g.s.contrast = v > 12 ? std::min(12u, (std::max(v, 1000u) - 1000) / 100) : v; break; }
        case 0x4021: { INT v = flags & 0xFF; g.s.interpolation = v < 2 ? 3 : v == 2 ? 7 : std::min(v, 7); break; }
        case 0x4022: g.s.offset = std::min(flags & 0xFF, 4); break;
        case 0x4023: g.s.mode = (flags & 0xFF) == 1; break;
        case 0x4024: g.s.quality = std::min(flags & 0xFF, 4); break;
        case 0x4025: { UINT id = g.next_id++; kept[r.get<uint32_t>()] = id; g.saved.push_back({ id, g.s }); break; }
        case 0x4026: case 0x4029: { auto i = kept.find(r.get<uint32_t>()); if (i != kept.end()) { restore(&g, i->second); kept.erase(i); } break; }
        case 0x4027: { RectF to = r.get<RectF>(), from = r.get<RectF>(); UINT id = 0; uint32_t n = r.get<uint32_t>(); if (container(&g, &to, &from, flags & 0xFF, &id) == Ok) kept[n] = id; break; }
        case 0x4028: { UINT id = 0; uint32_t n = r.get<uint32_t>(); if (container(&g, nullptr, nullptr, 0, &id) == Ok) kept[n] = id; break; }
        case 0x402A: { Xform m = read_matrix(r); if (r.ok) g.s.world = m; break; }
        case 0x402B: g.s.world = {}; break;
        case 0x402C: { Xform m = read_matrix(r); if (r.ok) multiply(m); break; }
        case 0x402D: { REAL x = r.get<REAL>(); multiply(moved(x, r.get<REAL>())); break; }
        case 0x402E: { REAL x = r.get<REAL>(); multiply(scaled(x, r.get<REAL>())); break; }
        case 0x402F: multiply(turned(r.get<REAL>())); break;
        case 0x4030: { REAL scale = r.get<REAL>(); INT unit = flags & 0xFF; if (r.ok && scale > 0 && unit <= UnitMillimeter) g.unit(unit, scale); break; }
        case 0x4031: g.s.clip.root = Region::infinite(); g.clip_changed(); break;
        case 0x4032: { RectF q = r.get<RectF>(); if (r.ok) clip(Region::of(q)); break; }
        case 0x4033: if (s.path) clip(Region::of(*s.path)); break;
        case 0x4034: if (s.region) clip(s.region->root); break;
        case 0x4035: { REAL x = r.get<REAL>(); Pt v = g.world().vector({ x, r.get<REAL>() }); g.s.clip.transform(moved(v.x, v.y)); g.clip_changed(); break; }
        case 0x4036: {
            auto b = brush(flags, r.get<uint32_t>());
            uint32_t how = r.get<uint32_t>(), has = r.get<uint32_t>(), n = r.get<uint32_t>();
            std::vector<uint16_t> text;
            std::vector<PointF> at;
            if (!r.array(text, n)) break;
            if (n & 1) r.get<uint16_t>();
            if (!r.array(at, n) || !n) break;
            Xform m;
            if (has) m = read_matrix(r);
            if (r.ok && b && s.font) draw_driver_string(g, text.data(), INT(n), *s.font, *b, at.data(), INT(how), has ? &m : nullptr);
            break;
        }
        default: break;             // the header, the end, comments and what terminal servers use
    }
}
