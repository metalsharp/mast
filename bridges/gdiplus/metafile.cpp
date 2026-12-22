// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Metafiles: their headers, playing one, and the flat API's functions for them.
#include "metafile.hpp"

template <class T> static T at(const Bytes &b, size_t i) { T v{}; if (i + sizeof(T) <= b.size()) memcpy(&v, &b[i], sizeof(T)); return v; }
constexpr uint32_t PLACEABLE = 0x9AC6CDD7;
#pragma pack(push, 1)
struct PlaceableHeader { uint32_t key; int16_t file, l, t, r, b, inch; uint32_t reserved; int16_t sum; };
#pragma pack(pop)
static_assert(sizeof(PlaceableHeader) == 22 && sizeof(MetafileHeader) == 140 && sizeof(WmfHeader) == 18);

static bool wmf_header(const Bytes &b, const PlaceableHeader *p, MetafileHeader &h) {
    h = {};
    if (b.size() < 18 || at<uint16_t>(b, 2) != 9) return false;
    memcpy(&h.wmf, b.data(), 18);
    h.Version = h.wmf.version;
    h.Size = UINT(b.size());
    if (p) { h.Type = TypePlaceable; h.X = p->l; h.Y = p->t; h.Width = p->r - p->l; h.Height = p->b - p->t; h.DpiX = h.DpiY = p->inch > 0 ? p->inch : 1440; return h.Width && h.Height; }
    // Its window's size is as large as it is, in units that nothing says.
    h.Type = TypeWmf;
    h.DpiX = h.DpiY = 96;
    for (size_t i = 18; i + 6 <= b.size();) {
        uint32_t n = at<uint32_t>(b, i);
        uint16_t f = at<uint16_t>(b, i + 4);
        if (n < 3 || !f) break;
        if (f == 0x020B && !h.X && !h.Y) { h.Y = at<int16_t>(b, i + 6); h.X = at<int16_t>(b, i + 8); }
        if (f == 0x020C && !h.Width) { h.Height = at<int16_t>(b, i + 6); h.Width = at<int16_t>(b, i + 8); }
        i += size_t(n) * 2;
    }
    if (!h.Width || !h.Height) h.Width = h.Height = 1000;
    return true;
}
bool read_header(const Bytes &b, MetafileHeader &h) {
    h = {};
    if (b.size() < 88 || at<uint32_t>(b, 0) != 1 || at<uint32_t>(b, 40) != 0x464D4520) return false;
    memcpy(&h.emf, b.data(), 88);
    h.Type = TypeEmf; h.Version = h.emf.version; h.Size = h.emf.bytes;
    double mx = h.emf.millimeters[0], my = h.emf.millimeters[1];
    if (h.emf.size >= 108 && at<int32_t>(b, 100) > 0 && at<int32_t>(b, 104) > 0) { mx = at<int32_t>(b, 100) / 1000.0; my = at<int32_t>(b, 104) / 1000.0; }
    h.DpiX = mx > 0 ? REAL(h.emf.device[0] * 25.4 / mx) : 96; h.DpiY = my > 0 ? REAL(h.emf.device[1] * 25.4 / my) : 96;
    auto side = [](double v) { return as_int(std::lround(v)); };
    h.X = side(h.emf.frame[0] * h.DpiX / 2540); h.Y = side(h.emf.frame[1] * h.DpiY / 2540);
    h.Width = side((double(h.emf.frame[2]) - h.emf.frame[0]) * h.DpiX / 2540); h.Height = side((double(h.emf.frame[3]) - h.emf.frame[1]) * h.DpiY / 2540);
    // EMF+ says so in its first comment.
    for (size_t i = h.emf.size, k = 0; i + 8 <= b.size() && k < 8; k++) {
        uint32_t type = at<uint32_t>(b, i), size = at<uint32_t>(b, i + 4);
        if (size < 8) break;
        if (type == EmfComment && at<uint32_t>(b, i + 12) == PlusMark && at<uint16_t>(b, i + 16) == 0x4001) {
            h.Type = at<uint16_t>(b, i + 18) & 1 ? TypeDual : TypePlusOnly;
            h.EmfPlusHeaderSize = INT(at<uint32_t>(b, i + 20));
            h.Version = at<uint32_t>(b, i + 28); h.EmfPlusFlags = at<uint32_t>(b, i + 32); h.LogicalDpiX = at<INT>(b, i + 36); h.LogicalDpiY = at<INT>(b, i + 40);
            break;
        }
        i += size;
    }
    return true;
}
static Metafile *made(Bytes b, const MetafileHeader &h) {
    auto *f = new Metafile;
    f->header = h;
    f->wmf = h.Type == TypeWmf || h.Type == TypePlaceable;
    f->raw = mbi::guid_of(f->wmf ? "B96B3CAD-0728-11D3-9D7B-0000F81EF32E" : "B96B3CAC-0728-11D3-9D7B-0000F81EF32E");
    f->dpi_x = h.DpiX; f->dpi_y = h.DpiY;
    f->bounds = { REAL(h.X), REAL(h.Y), REAL(h.Width), REAL(h.Height) };
    f->flags = 0x50003;                 // it scales, has alpha, and can't be changed
    if (!f->wmf) {
        auto side = [](double v, double dpi) { return REAL(v * dpi / 2540); };
        f->bounds = { side(h.emf.frame[0], h.DpiX), side(h.emf.frame[1], h.DpiY), side(double(h.emf.frame[2]) - h.emf.frame[0], h.DpiX), side(double(h.emf.frame[3]) - h.emf.frame[1], h.DpiY) };
        if (!(f->bounds.Width > 0) || !(f->bounds.Height > 0)) f->bounds = { REAL(h.emf.bounds[0]), REAL(h.emf.bounds[1]), REAL(std::max(1.0, double(h.emf.bounds[2]) - h.emf.bounds[0] + 1)), REAL(std::max(1.0, double(h.emf.bounds[3]) - h.emf.bounds[1] + 1)) };
    }
    f->bytes = std::move(b);
    return f;
}
Metafile *metafile_from(Bytes b) {
    MetafileHeader h;
    if (at<uint32_t>(b, 0) == PLACEABLE && b.size() > 40) {
        auto p = at<PlaceableHeader>(b, 0);
        b.erase(b.begin(), b.begin() + 22);
        return wmf_header(b, &p, h) ? made(std::move(b), h) : nullptr;
    }
    if (read_header(b, h)) return made(std::move(b), h);
    return wmf_header(b, nullptr, h) ? made(std::move(b), h) : nullptr;
}

void each_record(const Metafile &f, const std::function<bool(const Record &)> &visit) {
    const Bytes &b = f.bytes;
    if (f.wmf) {
        for (size_t i = 18; i + 6 <= b.size();) {
            uint32_t n = at<uint32_t>(b, i);
            uint16_t what = at<uint16_t>(b, i + 4);
            if (n < 3 || size_t(n) * 2 > b.size() - i) n = uint32_t((b.size() - i) / 2);
            if (!visit({ 0x10000 | what, 0, b.data() + i + 6, UINT(n * 2 - 6) }) || !what) break;
            i += size_t(n) * 2;
        }
        return;
    }
    bool newer = f.header.Type == TypePlusOnly || f.header.Type == TypeDual, gdi = !newer;
    for (size_t i = 0; i + 8 <= b.size();) {
        uint32_t type = at<uint32_t>(b, i), size = at<uint32_t>(b, i + 4);
        if (size < 8 || size > b.size() - i) break;
        const BYTE *p = b.data() + i + 8;
        if (type == EmfComment && size >= 16 && at<uint32_t>(b, i + 12) == PlusMark) {
            if (newer) {
                gdi = false;
                size_t room = std::min<size_t>(at<uint32_t>(b, i + 8), size - 12);
                for (size_t k = i + 16, end = i + 12 + room; k + 12 <= end;) {
                    uint32_t whole = at<uint32_t>(b, k + 4), data = at<uint32_t>(b, k + 8);
                    if (whole < 12 || whole > end - k || data > whole - 12) break;
                    uint16_t what = at<uint16_t>(b, k);
                    if (!visit({ what, at<uint16_t>(b, k + 2), b.data() + k + 12, data })) return;
                    gdi = what == 0x4004;
                    if (what == 0x4002) return;
                    k += whole;
                }
            }
        } else if (gdi || !newer) { if (!visit({ INT(type), 0, p, size - 8 })) return; }
        if (type == 14) break;
        i += size;
    }
}

// What is being played, for the callbacks that play records one by one.
namespace {
struct Playing { const Metafile *f; PlusPlayer plus; GdiPlayer gdi; explicit Playing(const Metafile &f, Graphics &g) : f(&f), plus(g), gdi(g) {} };
std::mutex playing_lock;
std::vector<Playing *> playing;
void play_record(Playing &p, INT type, UINT flags, const BYTE *data, UINT size) {
    if (type >= 0x10000) p.gdi.wmf(uint16_t(type), data, size);
    else if (type >= 0x4000) p.plus.play(uint16_t(type), uint16_t(flags), data, size);
    else p.gdi.emf(uint32_t(type), data, size);
}
}
Status play(Graphics &g, Metafile &f, const PointF (&to)[3], const RectF &from, INT unit, const ImageAttributes *a, EachRecord each, void *context) {
    if (f.recorder) return ObjectBusy;
    auto dots = [&](double dpi) { return unit == UnitPoint ? dpi / 72 : unit == UnitInch ? dpi : unit == UnitDocument ? dpi / 300 : unit == UnitMillimeter ? dpi / 25.4 : 1; };
    double kx = dots(f.dpi_x), ky = dots(f.dpi_y), x = from.X * kx, y = from.Y * ky, w = from.Width * kx, h = from.Height * ky;
    if (w == 0 || h == 0) return Ok;
    Pt o = pt(to[0]), u = (pt(to[1]) - o) * (1 / w), v = (pt(to[2]) - o) * (1 / h);
    State keep = g.s, n = g.s;
    auto saved = std::move(g.saved);
    g.saved.clear();
    double dx = g.dpi_x, dy = g.dpi_y;
    n.base = then(then(moved(-x, -y), Xform{ u.x, u.y, v.x, v.y, o.x, o.y }), g.world());
    n.world = {}; n.page = {}; n.unit = UnitPixel; n.scale = 1;
    n.outer.combine(n.clip.root, CombineIntersect);
    n.clip = {};
    // Of a part of the picture, no more than the part shows.
    if (from.X > f.bounds.X || from.Y > f.bounds.Y || from.right() < f.bounds.right() || from.bottom() < f.bounds.bottom()) {
        Region part;
        part.root = Region::of(RectF{ REAL(x), REAL(y), REAL(w), REAL(h) });
        part.transform(n.base);
        n.outer.combine(part.root, CombineIntersect);
    }
    g.s = n;
    if (f.header.LogicalDpiX > 0 && f.header.LogicalDpiY > 0) { g.dpi_x = f.header.LogicalDpiX; g.dpi_y = f.header.LogicalDpiY; } else { g.dpi_x = f.dpi_x; g.dpi_y = f.dpi_y; }
    g.clip_changed();
    Status s = Ok;
    {
        Playing p(f, g);
        p.plus.change = p.gdi.change = a;
        if (f.wmf) p.gdi.window(f.bounds);
        else p.gdi.device(f.header.emf.device[0], f.header.emf.device[1], f.dpi_x / 25.4, f.dpi_y / 25.4);
        { std::lock_guard l(playing_lock); playing.push_back(&p); }
        Reachable low;
        each_record(f, [&](const Record &r) {
            if (!each) { play_record(p, r.type, r.flags, r.data, r.size); return true; }
            // The program gets the record's bytes where it reaches them.
            if (host->narrow && r.size) { if (!low.resize(r.size)) throw std::bad_alloc(); memcpy(low.data(), r.data, r.size); }
            if (each(r.type, r.flags, r.size, !r.size ? nullptr : host->narrow ? low.data() : r.data, context)) return true;
            s = Aborted;
            return false;
        });
        std::lock_guard l(playing_lock);
        playing.erase(std::find(playing.begin(), playing.end(), &p));
    }
    g.s = keep;
    g.saved = std::move(saved);
    g.dpi_x = dx; g.dpi_y = dy;
    g.clip_changed();
    return s;
}
Pixels rendered(Metafile &f, int w, int h) {
    Bitmap b(w, h, FormatARGB);
    Graphics g;
    g.bitmap = &b;
    g.size = { 0, 0, w, h };
    g.s.smoothing = 4;
    PointF to[3] = { { 0, 0 }, { REAL(w), 0 }, { 0, REAL(h) } };
    play(g, f, to, f.bounds, UnitPixel, nullptr, nullptr, nullptr);
    return b.pixels();
}
GDIP(GdipPlayMetafileRecord, const Metafile *f, INT type, UINT flags, UINT size, const BYTE *data) {
    NEED(good(f) && f->kind == ImageMetafile && (data || !size));
    Playing *p = nullptr;
    { std::lock_guard l(playing_lock); for (auto *q : playing) if (q->f == f) p = q; }
    if (!p) return WrongState;
    play_record(*p, type, flags, data, size);
    return Ok;
}

// Enumerating.
static Status enumerate(Graphics *g, const Metafile *f, const PointF (&to)[3], const RectF *from, INT unit, EachRecord each, void *context, const ImageAttributes *a) {
    NEED(good(g) && good(f) && f->kind == ImageMetafile && each && (!a || good(a)));
    if (g->busy) return ObjectBusy;
    return play(*g, const_cast<Metafile &>(*f), to, from ? *from : f->bounds, from ? unit : INT(UnitPixel), a, each, context);
}
static Status to_point(Graphics *g, const Metafile *f, PointF p, const RectF *from, INT unit, EachRecord each, void *context, const ImageAttributes *a) {
    NEED(good(g) && good(f) && f->kind == ImageMetafile);
    RectF r = from ? *from : f->bounds;
    double w = r.Width / f->dpi_x * g->dpi_x / g->s.page.a, h = r.Height / f->dpi_y * g->dpi_y / g->s.page.d;
    PointF to[3] = { p, { REAL(p.X + w), p.Y }, { p.X, REAL(p.Y + h) } };
    return enumerate(g, f, to, from, unit, each, context, a);
}
static Status to_rect(Graphics *g, const Metafile *f, RectF r, const RectF *from, INT unit, EachRecord each, void *context, const ImageAttributes *a) { PointF to[3] = { { r.X, r.Y }, { r.right(), r.Y }, { r.X, r.bottom() } }; return enumerate(g, f, to, from, unit, each, context, a); }
static Status to_points(Graphics *g, const Metafile *f, const std::vector<PointF> &p, const RectF *from, INT unit, EachRecord each, void *context, const ImageAttributes *a) { if (p.size() == 4) return NotImplemented; NEED(p.size() == 3); PointF to[3] = { p[0], p[1], p[2] }; return enumerate(g, f, to, from, unit, each, context, a); }
static PointF f_of(const PointF &p) { return p; }
static PointF f_of(const PointI &p) { return { REAL(p.X), REAL(p.Y) }; }
static RectF f_of(const RectF &r) { return r; }
static RectF f_of(const RectI &r) { return real(r); }
static std::vector<PointF> f_of(const PointF *p, INT n) { return { p, p + n }; }
static std::vector<PointF> f_of(const PointI *p, INT n) { return real(p, n); }
#define ENUMERATE(I, P, R) \
    GDIP(GdipEnumerateMetafileDestPoint##I, Graphics *g, const Metafile *f, const P *p, EachRecord each, void *c, const ImageAttributes *a) { NEED(p); return to_point(g, f, f_of(*p), nullptr, 0, each, c, a); } \
    GDIP(GdipEnumerateMetafileDestRect##I, Graphics *g, const Metafile *f, const R *r, EachRecord each, void *c, const ImageAttributes *a) { NEED(r); return to_rect(g, f, f_of(*r), nullptr, 0, each, c, a); } \
    GDIP(GdipEnumerateMetafileDestPoints##I, Graphics *g, const Metafile *f, const P *p, INT n, EachRecord each, void *c, const ImageAttributes *a) { NEED(p && n >= 3 && n < 5); return to_points(g, f, f_of(p, n), nullptr, 0, each, c, a); } \
    GDIP(GdipEnumerateMetafileSrcRectDestPoint##I, Graphics *g, const Metafile *f, const P *p, const R *s, INT unit, EachRecord each, void *c, const ImageAttributes *a) { NEED(p && s); RectF q = f_of(*s); return to_point(g, f, f_of(*p), &q, unit, each, c, a); } \
    GDIP(GdipEnumerateMetafileSrcRectDestRect##I, Graphics *g, const Metafile *f, const R *r, const R *s, INT unit, EachRecord each, void *c, const ImageAttributes *a) { NEED(r && s); RectF q = f_of(*s); return to_rect(g, f, f_of(*r), &q, unit, each, c, a); } \
    GDIP(GdipEnumerateMetafileSrcRectDestPoints##I, Graphics *g, const Metafile *f, const P *p, INT n, const R *s, INT unit, EachRecord each, void *c, const ImageAttributes *a) { NEED(p && s && n >= 3 && n < 5); RectF q = f_of(*s); return to_points(g, f, f_of(p, n), &q, unit, each, c, a); }
ENUMERATE(, PointF, RectF)
ENUMERATE(I, PointI, RectI)

// Opening. gdi32's own metafiles are asked for their bits.
static bool gdi_bits(const char *function, uint64_t handle, Bytes &out) {
    if (!found_function("gdi32.dll", function)) return false;
    UINT n = program<UINT>("gdi32.dll", function, "IkIp", handle, 0, 0);
    Reachable b(n);
    if (!n || b.empty() || program<UINT>("gdi32.dll", function, "IkIp", handle, n, b.data()) != n) return false;
    out.assign(b.data(), b.data() + n);
    return true;
}
static Status open(Bytes b, const PlaceableHeader *p, Metafile **out, Status bad) {
    MetafileHeader h;
    Metafile *f = p && at<uint32_t>(b, 0) != PLACEABLE && wmf_header(b, p, h) ? made(std::move(b), h) : metafile_from(std::move(b));
    if (!f) return bad;
    *out = f;
    return Ok;
}
GDIP(GdipCreateMetafileFromFile, const WCHAR *file, mbi::out<Metafile *> out) { NEED(file && out); *out = nullptr; Bytes b; if (read_file(file, b)) return GenericError; return open(std::move(b), nullptr, out, GenericError); }
GDIP(GdipCreateMetafileFromWmfFile, const WCHAR *file, const PlaceableHeader *p, mbi::out<Metafile *> out) { NEED(file && out); *out = nullptr; Bytes b; if (read_file(file, b)) return GenericError; return open(std::move(b), p, out, GenericError); }
GDIP(GdipCreateMetafileFromStream, IStream *s, mbi::out<Metafile *> out) { NEED(s && out); *out = nullptr; Bytes b; if (!read_stream(s, b)) return GenericError; return open(std::move(b), nullptr, out, GenericError); }
GDIP(GdipCreateMetafileFromEmf, HANDLE emf, BOOL own, mbi::out<Metafile *> out) {
    NEED(emf && out);
    *out = nullptr;
    Bytes b;
    if (!gdi_bits("GetEnhMetaFileBits", emf, b)) return found_function("gdi32.dll", "GetEnhMetaFileBits") ? GenericError : not_done("GdipCreateMetafileFromEmf without gdi32's GetEnhMetaFileBits");
    Status s = open(std::move(b), nullptr, out, GenericError);
    if (!s && own) program("gdi32.dll", "DeleteEnhMetaFile", "ik", emf);
    return s;
}
GDIP(GdipCreateMetafileFromWmf, HANDLE wmf, BOOL own, const PlaceableHeader *p, mbi::out<Metafile *> out) {
    NEED(wmf && out);
    *out = nullptr;
    Bytes b;
    if (!gdi_bits("GetMetaFileBitsEx", wmf, b)) return found_function("gdi32.dll", "GetMetaFileBitsEx") ? GenericError : not_done("GdipCreateMetafileFromWmf without gdi32's GetMetaFileBitsEx");
    Status s = open(std::move(b), p, out, GenericError);
    if (!s && own) program("gdi32.dll", "DeleteMetaFile", "ik", wmf);
    return s;
}
GDIP(GdipGetHemfFromMetafile, Metafile *f, mbi::out<HANDLE> out) {
    NEED(metafile_of(f) && out);
    *out = 0;
    if (f->recorder) return ObjectBusy;
    if (f->wmf || f->bytes.empty()) return InvalidParameter;
    if (!found_function("gdi32.dll", "SetEnhMetaFileBits")) return not_done("GdipGetHemfFromMetafile without gdi32's SetEnhMetaFileBits");
    *out = program("gdi32.dll", "SetEnhMetaFileBits", "kIp", UINT(f->bytes.size()), Shown(f->bytes.data(), f->bytes.size()).at);
    if (!*out) return Win32Error;
    // The metafile is the caller's from now on, and this one has nothing left.
    f->bytes.clear();
    return Ok;
}

// Headers.
static Status header_of(Bytes b, const PlaceableHeader *p, MetafileHeader *out) { Metafile *f = nullptr; if (Status s = open(std::move(b), p, &f, GenericError)) return s; *out = f->header; delete f; return Ok; }
GDIP(GdipGetMetafileHeaderFromMetafile, Metafile *f, MetafileHeader *out) {
    NEED(metafile_of(f) && out);
    if (f->recorder) return ObjectBusy;
    *out = f->header;
    return Ok;
}
GDIP(GdipGetMetafileHeaderFromFile, const WCHAR *file, MetafileHeader *out) { NEED(file && out); Bytes b; if (read_file(file, b)) return GenericError; return header_of(std::move(b), nullptr, out); }
GDIP(GdipGetMetafileHeaderFromStream, IStream *s, MetafileHeader *out) { NEED(s && out); Bytes b; if (!read_stream(s, b)) return GenericError; return header_of(std::move(b), nullptr, out); }
GDIP(GdipGetMetafileHeaderFromEmf, HANDLE emf, MetafileHeader *out) { NEED(emf && out); Bytes b; if (!gdi_bits("GetEnhMetaFileBits", emf, b)) return found_function("gdi32.dll", "GetEnhMetaFileBits") ? GenericError : not_done("GdipGetMetafileHeaderFromEmf without gdi32's GetEnhMetaFileBits"); return header_of(std::move(b), nullptr, out); }
GDIP(GdipGetMetafileHeaderFromWmf, HANDLE wmf, const PlaceableHeader *p, MetafileHeader *out) { NEED(wmf && p && out); Bytes b; if (!gdi_bits("GetMetaFileBitsEx", wmf, b)) return found_function("gdi32.dll", "GetMetaFileBitsEx") ? GenericError : not_done("GdipGetMetafileHeaderFromWmf without gdi32's GetMetaFileBitsEx"); return header_of(std::move(b), p, out); }
GDIP(GdipSetMetafileDownLevelRasterizationLimit, Metafile *f, UINT dpi) { NEED(metafile_of(f) && (!dpi || dpi >= 10)); if (!f->recorder) return WrongState; f->limit = dpi ? dpi : 96; return Ok; }
GDIP(GdipGetMetafileDownLevelRasterizationLimit, const Metafile *f, UINT *out) { NEED(good(f) && f->kind == ImageMetafile && out); if (!f->recorder) return WrongState; *out = f->limit; return Ok; }

// Recording.
static Metafile *begin(INT type, double dpi_x, double dpi_y, const INT (&device)[2], const INT (&micrometers)[2], std::optional<RectF> frame, const WCHAR *description) {
    auto *f = new Metafile;
    f->raw = mbi::guid_of("B96B3CAC-0728-11D3-9D7B-0000F81EF32E");
    f->flags = 0x50003;
    f->dpi_x = dpi_x; f->dpi_y = dpi_y;
    f->header.Type = type; f->header.DpiX = REAL(dpi_x); f->header.DpiY = REAL(dpi_y);
    if (frame) f->bounds = { REAL(frame->X * dpi_x / 2540), REAL(frame->Y * dpi_y / 2540), REAL(frame->Width * dpi_x / 2540), REAL(frame->Height * dpi_y / 2540) };
    f->recorder = new_recorder(*f, type, dpi_x, dpi_y, device, micrometers, frame, description ? description : u"");
    return f;
}
static Status record(uint64_t hdc, INT type, const RectF *frame, INT unit, const WCHAR *description, Metafile **out) {
    NEED(hdc && out && type >= TypeEmf && type <= TypeDual && unit >= UnitPixel && unit <= 7);
    auto cap = [&](INT k) { return INT(program("gdi32.dll", "GetDeviceCaps", "iki", hdc, k)); };
    double x = cap(88), y = cap(90);
    if (x <= 0 || y <= 0) x = y = 96;
    INT device[2] = { std::max(1, cap(8)), std::max(1, cap(10)) }, micrometers[2] = { as_int(std::lround(device[0] * 25400 / x)), as_int(std::lround(device[1] * 25400 / y)) };
    std::optional<RectF> r;
    if (frame) {
        // In hundredths of a millimeter.
        auto k = [&](double dpi) { return unit == UnitPixel ? 2540 / dpi : unit == UnitPoint ? 2540 / 72.0 : unit == UnitInch ? 2540 : unit == UnitDocument ? 2540 / 300.0 : unit == UnitMillimeter ? 100 : 1; };
        r = RectF{ REAL(frame->X * k(x)), REAL(frame->Y * k(y)), REAL(frame->Width * k(x)), REAL(frame->Height * k(y)) };
        NEED(r->Width > 0 && r->Height > 0);
    }
    *out = begin(type, x, y, device, micrometers, r, description);
    return Ok;
}
static Status with_file(Metafile *f, const WCHAR *file) { f->file = file; return Ok; }
#define RECORD(I, R) \
    GDIP(GdipRecordMetafile##I, HANDLE hdc, INT type, const R *frame, INT unit, const WCHAR *d, mbi::out<Metafile *> out) { RectF r; if (frame) r = f_of(*frame); return record(hdc, type, frame ? &r : nullptr, unit, d, out); } \
    GDIP(GdipRecordMetafileFileName##I, const WCHAR *file, HANDLE hdc, INT type, const R *frame, INT unit, const WCHAR *d, mbi::out<Metafile *> out) { NEED(file); RectF r; if (frame) r = f_of(*frame); Status s = record(hdc, type, frame ? &r : nullptr, unit, d, out); return s ? s : with_file(*out, file); } \
    GDIP(GdipRecordMetafileStream##I, IStream *stream, HANDLE hdc, INT type, const R *frame, INT unit, const WCHAR *d, mbi::out<Metafile *> out) { NEED(stream); RectF r; if (frame) r = f_of(*frame); Status s = record(hdc, type, frame ? &r : nullptr, unit, d, out); if (!s) (*out)->stream = Ref<IStream>::share(stream); return s; }
RECORD(, RectF)
RECORD(I, RectI)

// To EMF+: the picture is played on a new recording.
static Status convert(const Graphics *ref, Metafile *f, BOOL *converted, INT type, const WCHAR *description, const WCHAR *file, IStream *stream, Metafile **out) {
    NEED(good(ref) && metafile_of(f) && out && type >= TypeEmf && type <= TypeDual);
    if (converted) *converted = 0;
    if (f->recorder) return ObjectBusy;
    if (f->header.Type == TypePlusOnly || f->header.Type == TypeDual) return InvalidParameter;
    double x = ref->dpi_x, y = ref->dpi_y, w = f->bounds.Width / f->dpi_x, h = f->bounds.Height / f->dpi_y;
    INT device[2] = { 1920, 1080 }, micrometers[2] = { as_int(std::lround(1920 * 25400 / x)), as_int(std::lround(1080 * 25400 / y)) };
    RectF frame{ REAL(f->bounds.X / f->dpi_x * 2540), REAL(f->bounds.Y / f->dpi_y * 2540), REAL(w * 2540), REAL(h * 2540) };
    std::unique_ptr<Metafile> n(begin(type, x, y, device, micrometers, frame, description));
    if (file) n->file = file;
    if (stream) n->stream = Ref<IStream>::share(stream);
    Graphics g;
    g.dpi_x = x; g.dpi_y = y;
    g.size = { 0, 0, device[0], device[1] };
    g.recorder = n->recorder;
    REAL l = REAL(f->bounds.X / f->dpi_x * x), t = REAL(f->bounds.Y / f->dpi_y * y);
    PointF to[3] = { { l, t }, { REAL(l + w * x), t }, { l, REAL(t + h * y) } };
    Status s = play(g, *f, to, f->bounds, UnitPixel, nullptr, nullptr, nullptr);
    g.recorder->finish();
    if (s) return s;
    if (converted) *converted = 1;
    *out = n.release();
    return Ok;
}
GDIP(GdipConvertToEmfPlus, const Graphics *g, Metafile *f, BOOL *done, INT type, const WCHAR *d, mbi::out<Metafile *> out) { return convert(g, f, done, type, d, nullptr, nullptr, out); }
GDIP(GdipConvertToEmfPlusToFile, const Graphics *g, Metafile *f, BOOL *done, const WCHAR *file, INT type, const WCHAR *d, mbi::out<Metafile *> out) { NEED(file); return convert(g, f, done, type, d, file, nullptr, out); }
GDIP(GdipConvertToEmfPlusToStream, const Graphics *g, Metafile *f, BOOL *done, IStream *stream, INT type, const WCHAR *d, mbi::out<Metafile *> out) { NEED(stream); return convert(g, f, done, type, d, nullptr, stream, out); }
static UINT to_wmf(HANDLE emf, UINT size, BYTE *data, INT map, INT) {
    // gdi32 makes the same of it.
    if (!found_function("gdi32.dll", "GetWinMetaFileBits")) { not_done("GdipEmfToWmfBits without gdi32's GetWinMetaFileBits"); return 0; }
    uint64_t dc = program("user32.dll", "GetDC", "kk", 0);
    UINT n = program<UINT>("gdi32.dll", "GetWinMetaFileBits", "IkIpik", emf, size, data, map, dc);
    program("user32.dll", "ReleaseDC", "ikk", 0, dc);
    return n;
}
static const Exported to_wmf_row(mbi::row("GdipEmfToWmfBits", &to_wmf));
