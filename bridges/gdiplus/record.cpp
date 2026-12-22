// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Recording metafiles: EMF+ records in comments of an EMF, and, for programs that know only GDI, records of GDI's that
// draw the same. In those a shape is polygons in sixteenths of a pixel, and what has no plain colour is a picture.
#include "metafile.hpp"

namespace {
struct FileRecorder final : Recorder {
    Metafile *f;
    INT type;
    double dpi_x, dpi_y;
    INT device[2], micrometers[2];
    std::optional<RectF> frame;
    std::u16string description;
    Writer emf, plus;
    uint32_t records = 0;
    bool done = false;
    // Objects of EMF+ stay in their places: one that is there already isn't written again.
    std::array<Bytes, 64> slots;
    uint32_t next = 0;
    struct Written { Xform world; INT smoothing = -1, interpolation = -1, offset = -1, mode = -1, quality = -1, hint = -1, x = 0, y = 0; UINT contrast = ~0u; NodeRef clip, outer; bool any = false; } last;
    NodeRef gdi_clip;
    Box drawn{ INT_MAX, INT_MAX, INT_MIN, INT_MIN };

    bool newer() const { return type != TypeEmf; }
    bool older() const { return type != TypePlusOnly; }

    void record(uint32_t kind, const Writer &w) { emf.put(kind); emf.put(uint32_t(8 + w.b.size())); emf.array(w.b); records++; }
    template <class... T> void record(uint32_t kind, T... v) { Writer w; (w.put(v), ...); record(kind, w); }
    void put(uint16_t kind, uint16_t flags, Writer &w) { w.pad(); plus.put(kind); plus.put(flags); plus.put(uint32_t(12 + w.b.size())); plus.put(uint32_t(w.b.size())); plus.array(w.b); }
    void put(uint16_t kind, uint16_t flags = 0) { Writer w; put(kind, flags, w); }
    // EMF+ comes before what draws the same with GDI.
    void flush() {
        if (plus.b.empty()) return;
        Writer w;
        w.put(uint32_t(plus.b.size() + 4)); w.put(uint32_t(PlusMark)); w.array(plus.b);
        w.pad();
        record(EmfComment, w);
        plus.b.clear();
    }
    uint32_t object(uint16_t kind, Writer &w) {
        w.pad();
        Bytes key = w.b;
        key.push_back(uint8_t(kind));
        for (uint32_t i = 0; i < slots.size(); i++) if (slots[i] == key) return i;
        uint32_t id = next++ % 64;
        slots[id] = std::move(key);
        put(0x4008, uint16_t(kind << 8 | id), w);
        return id;
    }
    // A brush by its number, or a colour itself.
    std::pair<uint16_t, uint32_t> brush(const Brush &b) {
        if (b.kind == BrushSolid) return { 0x8000, static_cast<const SolidBrush &>(b).color };
        Writer w;
        write_brush(w, b);
        return { 0, object(1, w) };
    }
    uint32_t font(Graphics &g, const Font &from) {
        // Its size in the world's units: the page's are not in the file.
        Font f = from;
        f.size = REAL(from.pixels(g.dpi_y, g.s.page.d)); f.unit = UnitWorld;
        Writer w;
        write_font(w, f);
        return object(6, w);
    }

    void begin() {
        emf.b.resize(108);
        for (char16_t c : description) emf.put(c);
        if (!description.empty()) { emf.put(char16_t(0)); emf.put(char16_t(0)); }
        emf.pad();
        records = 1;
        if (newer()) {
            Writer w;
            w.put(GRAPHICS_VERSION); w.put(uint32_t(1)); w.put(uint32_t(std::lround(dpi_x))); w.put(uint32_t(std::lround(dpi_y)));
            put(0x4001, type == TypeDual ? 1 : 0, w);
            Writer p;
            p.put(REAL(1));
            put(0x4030, UnitPixel, p);
            flush();
        }
        if (older()) {
            record(17, uint32_t(8));
            record(9, device[0] * 16, device[1] * 16);
            record(11, device[0], device[1]);
            record(18, uint32_t(1));
            record(37, uint32_t(0x80000008));
        }
    }
    void finish() override {
        if (done) return;
        done = true;
        if (newer()) { put(0x4002); flush(); }
        record(14, uint32_t(0), uint32_t(16), uint32_t(20));
        if (!f) return;
        if (drawn.l > drawn.r) drawn = {};
        EnhHeader h{};
        h.type = 1;
        h.size = 108;
        Box b = drawn;
        h.bounds[0] = b.l; h.bounds[1] = b.t; h.bounds[2] = std::max(b.l, b.r - 1); h.bounds[3] = std::max(b.t, b.b - 1);
        RectF r = frame ? *frame : RectF{ REAL(b.l * 2540 / dpi_x), REAL(b.t * 2540 / dpi_y), REAL(b.w() * 2540 / dpi_x), REAL(b.h() * 2540 / dpi_y) };
        h.frame[0] = as_int(std::lround(r.X)); h.frame[1] = as_int(std::lround(r.Y)); h.frame[2] = as_int(std::lround(r.right())); h.frame[3] = as_int(std::lround(r.bottom()));
        h.signature = 0x464D4520; h.version = 0x10000; h.handles = 2;
        h.description = description.empty() ? 0 : DWORD(description.size() + 2); h.description_at = description.empty() ? 0 : 108;
        h.size = DWORD(description.empty() ? 108 : (108 + 2 * (description.size() + 2) + 3) & ~size_t(3));
        h.device[0] = device[0]; h.device[1] = device[1];
        h.millimeters[0] = (micrometers[0] + 500) / 1000; h.millimeters[1] = (micrometers[1] + 500) / 1000;
        h.bytes = DWORD(emf.b.size()); h.records = records;
        static_assert(sizeof(EnhHeader) == 88);
        memcpy(emf.b.data(), &h, 88);
        emf.set(100, micrometers[0]); emf.set(104, micrometers[1]);
        f->bytes = std::move(emf.b);
        read_header(f->bytes, f->header);
        f->bounds = { REAL(f->header.X), REAL(f->header.Y), REAL(f->header.Width), REAL(f->header.Height) };
        if (frame) f->bounds = { REAL(r.X * dpi_x / 2540), REAL(r.Y * dpi_y / 2540), REAL(r.Width * dpi_x / 2540), REAL(r.Height * dpi_y / 2540) };
        if (!f->file.empty()) write_file(f->file.c_str(), f->bytes);
        if (f->stream) { write_stream(f->stream.get(), f->bytes); f->stream = {}; }
        auto keep = std::exchange(f->recorder, nullptr);        // may be the last to hold this
        f = nullptr;
    }

    void state(Graphics &g) override {
        auto &s = g.s;
        if (older() && gdi_clip != s.clip.root) {
            Region all = s.outer;
            all.combine(s.clip.root, CombineIntersect);
            if (all.everywhere()) { if (gdi_clip) record(75, uint32_t(0), uint32_t(5)); }
            else {
                auto v = all.scans({}, { -32768, -32768, 32767, 32767 }).boxes();
                Box b{ 0, 0, 0, 0 };
                if (!v.empty()) { b = v[0]; for (auto &q : v) b = { std::min(b.l, q.l), std::min(b.t, q.t), std::max(b.r, q.r), std::max(b.b, q.b) }; }
                Writer w;
                w.put(uint32_t(32 + 16 * v.size())); w.put(uint32_t(5)); w.put(uint32_t(32)); w.put(uint32_t(1)); w.put(uint32_t(v.size())); w.put(uint32_t(16 * v.size())); w.put(b); w.array(v);
                record(75, w);
            }
        }
        gdi_clip = s.clip.root;
        if (!newer()) return;
        if (s.clip.root != last.clip || s.outer.root != last.outer) {
            Region all = s.outer;
            all.combine(s.clip.root, CombineIntersect);
            if (all.everywhere()) { if (last.any) put(0x4031); }
            else {
                // The region is in the device's space, so the world's transform is out of the way for it.
                Writer w;
                write_region(w, all);
                uint32_t id = object(4, w);
                put(0x402B);
                last.world = {};
                put(0x4034, uint16_t(id));
            }
            last.clip = s.clip.root; last.outer = s.outer.root;
        }
        Xform m = g.world();
        if (memcmp(&m, &last.world, sizeof m)) { Writer w; write_matrix(w, m); put(0x402A, 0, w); last.world = m; }
        auto set = [&](INT &was, INT now, uint16_t kind, uint16_t flags) { if (was != now) { put(kind, flags); was = now; } };
        set(last.smoothing, s.smoothing, 0x401E, uint16_t(s.smoothing << 1 | (s.smoothing >= 4)));
        set(last.interpolation, s.interpolation, 0x4021, uint16_t(s.interpolation));
        set(last.offset, s.offset, 0x4022, uint16_t(s.offset));
        set(last.mode, s.mode, 0x4023, uint16_t(s.mode));
        set(last.quality, s.quality, 0x4024, uint16_t(s.quality));
        set(last.hint, s.hint, 0x401F, uint16_t(s.hint));
        if (last.contrast != s.contrast) { put(0x4020, uint16_t(1000 + 100 * s.contrast)); last.contrast = s.contrast; }
        if (last.x != s.origin_x || last.y != s.origin_y) { Writer w; w.put(s.origin_x); w.put(s.origin_y); put(0x401D, 0, w); last.x = s.origin_x; last.y = s.origin_y; }
        last.any = true;
    }

    // GDI's part.
    Box visible(Graphics &g) const {
        Box all{ -4096, -4096, 16384, 16384 };
        Region r = g.s.outer;
        r.combine(g.s.clip.root, CombineIntersect);
        return r.everywhere() ? all : r.scans({}, all).bounds();
    }
    void see(Box b) { if (b.empty()) return; drawn = { std::min(drawn.l, b.l), std::min(drawn.t, b.t), std::max(drawn.r, b.r), std::max(drawn.b, b.b) }; }
    void picture(Graphics &g, Box b, const std::function<void(Graphics &)> &draw) {
        if (b.empty()) return;
        b.r = std::min(b.r, b.l + 4096); b.b = std::min(b.b, b.t + 4096);
        Bitmap made(b.w(), b.h(), FormatPARGB);
        Graphics q;
        q.bitmap = &made;
        q.size = { 0, 0, b.w(), b.h() };
        q.dpi_x = g.dpi_x; q.dpi_y = g.dpi_y;
        q.s = g.s;
        q.s.clip = {}; q.s.outer = {};
        q.s.base = then(q.s.base, moved(-b.l, -b.t));
        q.s.origin_x -= b.l; q.s.origin_y -= b.t;
        draw(q);
        uint32_t bits = uint32_t(b.w() * b.h() * 4);
        Writer w;
        Box in{ b.l, b.t, b.r - 1, b.b - 1 };
        w.put(in); w.put(b.l * 16); w.put(b.t * 16); w.put(b.w() * 16); w.put(b.h() * 16); w.put(uint32_t(0x01FF0000)); w.put(0); w.put(0); write_matrix(w, {}); w.put(uint32_t(0)); w.put(uint32_t(0));
        w.put(uint32_t(108)); w.put(uint32_t(40)); w.put(uint32_t(148)); w.put(bits); w.put(b.w()); w.put(b.h());
        w.put(uint32_t(40)); w.put(b.w()); w.put(b.h()); w.put(uint16_t(1)); w.put(uint16_t(32)); w.put(uint32_t(0)); w.put(bits); w.put(uint64_t(0)); w.put(uint64_t(0));
        for (int y = b.h() - 1; y >= 0; y--) w.put(made.row(y), size_t(b.w()) * 4);
        record(114, w);
    }
    void polygons(Graphics &g, const Shape &s, const Brush &b, const std::function<void(Graphics &)> &draw) {
        if (s.polygons.empty()) return;
        Box box = bounds_of(s) & visible(g);
        if (box.empty()) return;
        see(box);
        if (!older()) return;
        if (b.kind != BrushSolid || static_cast<const SolidBrush &>(b).color >> 24 != 255) { picture(g, { box.l - 1, box.t - 1, box.r + 1, box.b + 1 }, draw); return; }
        ARGB c = static_cast<const SolidBrush &>(b).color;
        record(19, uint32_t(s.winding ? 2 : 1));
        record(39, uint32_t(1), uint32_t(0), uint32_t((c >> 16 & 255) | (c & 0xFF00) | (c & 255) << 16), uint32_t(0));
        record(37, uint32_t(1));
        double off = g.shift();
        Writer w;
        w.put(Box{ box.l, box.t, box.r - 1, box.b - 1 });
        size_t n = 0;
        for (auto &p : s.polygons) n += p.size();
        w.put(uint32_t(s.polygons.size())); w.put(uint32_t(n));
        for (auto &p : s.polygons) w.put(uint32_t(p.size()));
        for (auto &p : s.polygons) for (Pt q : p) { w.put(as_int(std::lround((q.x - off) * 16))); w.put(as_int(std::lround((q.y - off) * 16))); }
        record(8, w);
        record(37, uint32_t(0x80000005));
        record(40, uint32_t(1));
    }

    void draw_path(Graphics &g, const Pen &pen, const Path &p) override {
        if (newer()) {
            Writer a, b, w;
            write_path(a, p);
            uint32_t path = object(3, a);
            write_pen(b, pen);
            w.put(object(2, b));
            put(0x4015, uint16_t(path), w);
            flush();
        }
        polygons(g, stroke(p, pen, g.stroking()), *pen.brush, [&](Graphics &q) { ::draw_path(q, pen, p); });
    }
    void fill_path(Graphics &g, const Brush &b, const Path &p) override {
        if (newer()) {
            Writer a, w;
            write_path(a, p);
            uint32_t path = object(3, a);
            auto [flag, id] = brush(b);
            w.put(id);
            put(0x4014, uint16_t(flag | path), w);
            flush();
        }
        polygons(g, shape_of(p, g.device()), b, [&](Graphics &q) { ::fill_path(q, b, p); });
    }
    void fill_rects(Graphics &g, const Brush &b, const RectF *r, INT n) override {
        if (newer()) {
            Writer w;
            auto [flag, id] = brush(b);
            w.put(id); w.put(uint32_t(n)); w.put(r, size_t(n) * sizeof(RectF));
            put(0x400A, flag, w);
            flush();
        }
        Shape s;
        for (INT i = 0; i < n; i++) if (r[i].Width > 0 && r[i].Height > 0) { Path p; p.rect(r[i]); auto q = shape_of(p, g.device()); for (auto &v : q.polygons) s.polygons.push_back(std::move(v)); }
        s.winding = true;
        polygons(g, s, b, [&](Graphics &q) { ::fill_rects(q, b, r, n); });
    }
    void fill_region(Graphics &g, const Brush &b, const Region &r) override {
        if (newer()) {
            Writer a, w;
            write_region(a, r);
            uint32_t region = object(4, a);
            auto [flag, id] = brush(b);
            w.put(id);
            put(0x4013, uint16_t(flag | region), w);
            flush();
        }
        Shape s;
        for (auto &q : r.scans(g.world(), visible(g)).boxes()) s.add({ { q.l + g.shift(), q.t + g.shift() }, { q.r + g.shift(), q.t + g.shift() }, { q.r + g.shift(), q.b + g.shift() }, { q.l + g.shift(), q.b + g.shift() } });
        polygons(g, s, b, [&](Graphics &q) { ::fill_region(q, b, r); });
    }
    void clear(Graphics &g, ARGB color) override {
        if (newer()) { Writer w; w.put(color); put(0x4009, 0, w); flush(); }
        Box b = visible(g) & Box{ 0, 0, device[0], device[1] };
        if (frame) b = b & Box{ as_int(std::floor(frame->X * dpi_x / 2540)), as_int(std::floor(frame->Y * dpi_y / 2540)), as_int(std::ceil(frame->right() * dpi_x / 2540)), as_int(std::ceil(frame->bottom() * dpi_y / 2540)) };
        if (!older() || !(color >> 24)) return;
        Shape s;
        s.add({ { b.l + g.shift(), b.t + g.shift() }, { b.r + g.shift(), b.t + g.shift() }, { b.r + g.shift(), b.b + g.shift() }, { b.l + g.shift(), b.b + g.shift() } });
        // What has no colour yet takes no part in how large the picture is.
        Box keep = drawn;
        polygons(g, s, SolidBrush(color | 0xFF000000), [&](Graphics &q) { ::clear(q, color); });
        drawn = keep;
    }
    void image(Graphics &g, Image &i, const PointF (&to)[3], const RectF &from, INT unit, const ImageAttributes *a) override {
        if (newer()) {
            Writer o, w;
            write_image(o, i, a);
            uint32_t id = object(5, o), with = 0xFFFFFFFF;
            if (a) { Writer q; q.put(GRAPHICS_VERSION); q.put(uint32_t(0)); q.put(a->wrap); q.put(a->outside); q.put(uint32_t(a->clamp)); q.put(uint32_t(0)); with = object(8, q); }
            w.put(with); w.put(unit); w.put(from); w.put(uint32_t(3)); w.put(to, 24);
            put(0x401B, uint16_t(id), w);
            flush();
        }
        Xform m = g.device();
        Pt p = pt(to[0]), u = pt(to[1]), v = pt(to[2]);
        Shape s;
        s.add({ m(p), m(u), m(u + v - p), m(v) });
        Box b = bounds_of(s) & visible(g);
        see(b);
        if (older()) picture(g, b, [&](Graphics &q) { ::draw_image(q, i, to, from, unit, a, nullptr, nullptr, nullptr); });
    }
    void string(Graphics &g, const WCHAR *text, INT n, const Font &f, const RectF &layout, const StringFormat *format, const Brush &b) override {
        size_t count = n < 0 ? std::char_traits<char16_t>::length(text) : size_t(n);
        if (newer()) {
            Writer w;
            uint32_t id = font(g, f), how = 0xFFFFFFFF;
            if (format) { Writer q; write_format(q, *format); how = object(7, q); }
            auto [flag, color] = brush(b);
            w.put(color); w.put(how); w.put(uint32_t(count)); w.put(layout); w.put(text, count * 2);
            put(0x401C, uint16_t(flag | id), w);
            flush();
        }
        Path p;
        p.fill = FillWinding;
        if (add_string(p, text, INT(count), *f.family, f.style, REAL(f.pixels(g.dpi_y, g.s.page.d)), layout, format, g.dpi_y) != Ok) return;
        polygons(g, shape_of(p, g.device()), b, [&](Graphics &q) { ::draw_string(q, text, n, f, layout, format, &b); });
    }
    void driver_string(Graphics &g, const uint16_t *text, INT n, const Font &f, const Brush &b, const PointF *at, INT flags, const Xform *m) override {
        size_t count = n < 0 ? std::char_traits<char16_t>::length(reinterpret_cast<const char16_t *>(text)) : size_t(n);
        double em = f.pixels(g.dpi_y, g.s.page.d);
        const Face &face = *f.face();
        std::vector<CGGlyph> glyphs(text, text + count);
        if (flags & 1) CTFontGetGlyphsForCharacters(face.font, reinterpret_cast<const UniChar *>(text), glyphs.data(), CFIndex(count));
        std::vector<CGSize> d(count);
        CTFontGetAdvancesForGlyphs(face.font, kCTFontOrientationHorizontal, glyphs.data(), d.data(), CFIndex(count));
        std::vector<PointF> places(count);
        double x = 0, k = em / face.em;
        for (size_t i = 0; i < count; i++) { places[i] = flags & 4 ? PointF{ REAL(at[0].X + x), at[0].Y } : at[i]; x += d[i].width * k; }
        if (newer()) {
            Writer w;
            uint32_t id = font(g, f);
            auto [flag, color] = brush(b);
            w.put(color); w.put(uint32_t(flags & ~4)); w.put(uint32_t(m != nullptr)); w.put(uint32_t(count)); w.put(text, count * 2); w.pad(); w.array(places);
            if (m) write_matrix(w, *m);
            put(0x4036, uint16_t(flag | id), w);
            flush();
        }
        Shape s;
        s.winding = true;
        Xform by = m ? *m : Xform{};
        for (size_t i = 0; i < count; i++) {
            Shape one = glyph_shape(f, glyphs[i]);
            Xform t = then(then(then(Xform{ k, 0, 0, -k, 0, 0 }, Xform{ by.a, by.b, by.c, by.d, 0, 0 }), moved(places[i].X + by.e, places[i].Y + by.f)), g.device());
            for (auto &p : one.polygons) { for (auto &v : p) v = t(v); s.polygons.push_back(std::move(p)); }
        }
        polygons(g, s, b, [&](Graphics &q) { ::draw_driver_string(q, text, n, f, b, at, flags, m); });
    }
    void comment(const BYTE *data, UINT n) override {
        if (newer()) { Writer w; w.put(data, n); put(0x4003, 0, w); flush(); }
        else { Writer w; w.put(n); w.put(data, n); w.pad(); record(EmfComment, w); }
    }
};
}
void abandon(Recorder &r) { auto &f = static_cast<FileRecorder &>(r); f.finish(); f.f = nullptr; }
std::shared_ptr<Recorder> new_recorder(Metafile &f, INT type, double dpi_x, double dpi_y, const INT (&device)[2], const INT (&micrometers)[2], std::optional<RectF> frame, const std::u16string &description) {
    auto r = std::make_shared<FileRecorder>();
    r->f = &f; r->type = type; r->dpi_x = dpi_x; r->dpi_y = dpi_y; r->frame = frame; r->description = description;
    for (int i = 0; i < 2; i++) { r->device[i] = device[i]; r->micrometers[i] = micrometers[i]; }
    r->begin();
    return r;
}
std::shared_ptr<Recorder> recording(Metafile &f, Graphics &g) {
    if (!f.recorder) return nullptr;
    auto &r = static_cast<FileRecorder &>(*f.recorder);
    g.dpi_x = r.dpi_x; g.dpi_y = r.dpi_y;
    g.size = { 0, 0, r.device[0], r.device[1] };
    return f.recorder;
}
