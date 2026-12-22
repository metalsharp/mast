// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The flat API's Graphics: what one is for, its state, transforms and containers.
#include "gdiplus.hpp"

Graphics::~Graphics() { if (busy) release_dc(*this); tag = 0; }
double Graphics::to_pixels(INT unit, bool vertical) const {
    double dpi = vertical ? dpi_y : dpi_x;
    switch (unit) {
        case UnitPoint: return dpi / 72;
        case UnitInch: return dpi;
        case UnitDocument: return dpi / 300;
        case UnitMillimeter: return dpi / 25.4;
        default: return 1;
    }
}
void Graphics::unit(INT unit, REAL scale) { s.unit = unit; s.scale = scale; s.page = scaled(to_pixels(unit) * scale, to_pixels(unit, true) * scale); }
const Scans &Graphics::clip() {
    if (known) return cached;
    Box whole = dc ? dc->visible() : size;
    cached = Scans::of(whole);
    if (!s.outer.everywhere()) cached = combine(cached, s.outer.scans({}, whole), CombineIntersect);
    if (!s.clip.everywhere()) cached = combine(cached, s.clip.scans({}, whole), CombineIntersect);
    known = true;
    return cached;
}
Box Graphics::bounds() { return clip().bounds(); }

GDIP(GdipCreateFromHDC, HANDLE hdc, mbi::out<Graphics *> out) { NEED(out); *out = nullptr; if (!hdc) return OutOfMemory; *out = graphics_of_dc(hdc).release(); return *out ? Ok : OutOfMemory; }
GDIP(GdipCreateFromHDC2, HANDLE hdc, HANDLE, mbi::out<Graphics *> out) { NEED(out); *out = nullptr; if (!hdc) return OutOfMemory; *out = graphics_of_dc(hdc).release(); return *out ? Ok : OutOfMemory; }
GDIP(GdipCreateFromHWND, HWND w, mbi::out<Graphics *> out) { NEED(out); *out = graphics_of_window(w).release(); return *out ? Ok : OutOfMemory; }
GDIP(GdipCreateFromHWNDICM, HWND w, mbi::out<Graphics *> out) { NEED(out); *out = graphics_of_window(w).release(); return *out ? Ok : OutOfMemory; }
std::shared_ptr<Recorder> recording(Metafile &f, Graphics &g);
GDIP(GdipGetImageGraphicsContext, Image *i, mbi::out<Graphics *> out) {
    NEED(good(i) && out);
    *out = nullptr;
    auto g = std::make_unique<Graphics>();
    if (auto *b = bitmap_of(i)) {
        if (b->format & FormatIndexed || b->format == FormatGray16 || b->format == Format1555 || b->format == FormatCMYK) return OutOfMemory;
        g->bitmap = b;
        g->dpi_x = b->dpi_x; g->dpi_y = b->dpi_y;
        g->size = { 0, 0, b->w, b->h };
    } else {
        g->recorder = recording(*metafile_of(i), *g);
        if (!g->recorder) return OutOfMemory;
    }
    *out = g.release();
    return Ok;
}
GDIP(GdipDeleteGraphics, Graphics *g) {
    NEED(good(g));
    if (g->busy) return ObjectBusy;
    if (g->recorder) g->recorder->finish();
    delete g;
    return Ok;
}
GDIP(GdipGetDC, Graphics *g, mbi::out<HANDLE> out) { NEED(good(g) && out); if (g->busy) return ObjectBusy; *out = get_dc(*g); return *out ? Ok : Win32Error; }
GDIP(GdipReleaseDC, Graphics *g, HANDLE hdc) { NEED(good(g) && g->busy && hdc == g->given); release_dc(*g); g->clip_changed(); return Ok; }
GDIP(GdipFlush, Graphics *g, INT) { NEED(good(g)); if (g->busy) return ObjectBusy; if (g->dc) program("gdi32.dll", "GdiFlush", "i", 0); return Ok; }
GDIP(GdipGetDpiX, Graphics *g, REAL *out) { NEED(good(g) && out); if (g->busy) return ObjectBusy; *out = REAL(g->dpi_x); return Ok; }
GDIP(GdipGetDpiY, Graphics *g, REAL *out) { NEED(good(g) && out); if (g->busy) return ObjectBusy; *out = REAL(g->dpi_y); return Ok; }
GDIP(GdipGraphicsSetAbort, Graphics *g, void *) { NEED(good(g)); return Ok; }
GDIP(GdipImageSetAbort, Image *i, void *) { NEED(good(i)); return Ok; }
GDIP(GdipGetNearestColor, Graphics *g, ARGB *c) {
    NEED(good(g) && c);
    if (g->busy) return ObjectBusy;
    if (g->bitmap && bits_of(g->bitmap->format) == 16) { BYTE two[16] = {}; store_row(g->bitmap->format, two, {}, 0, 1, c); load_row(g->bitmap->format, two, {}, 0, 1, c); }
    return Ok;
}
GDIP(GdipComment, Graphics *g, UINT n, const BYTE *data) { NEED(good(g) && (data || !n)); if (g->busy) return ObjectBusy; if (g->recorder) g->recorder->comment(data, n); return Ok; }
GDIP(GdipTestControl, INT what, void *value) { if (what == 2) { NEED(value); *static_cast<DWORD *>(value) = 19041; } return what >= 0 && what <= 2 ? Ok : InvalidParameter; }

// Settings.
#define SETTING(Name, field, valid, kept) \
    GDIP(GdipSet##Name, Graphics *g, INT v) { NEED(good(g) && (valid)); if (g->busy) return ObjectBusy; g->s.field = kept; return Ok; } \
    GDIP(GdipGet##Name, Graphics *g, INT *out) { NEED(good(g) && out); if (g->busy) return ObjectBusy; *out = g->s.field; return Ok; }
SETTING(SmoothingMode, smoothing, v >= 0 && v <= 5, v < 2 ? 3 : v == 2 ? 4 : v)
SETTING(InterpolationMode, interpolation, v >= 0 && v <= 7, v < 2 ? 3 : v == 2 ? 7 : v)
SETTING(PixelOffsetMode, offset, v >= 0 && v <= 4, v)
SETTING(CompositingMode, mode, v == 0 || v == 1, v)
SETTING(CompositingQuality, quality, v >= 0 && v <= 4, v)
SETTING(TextRenderingHint, hint, v >= 0 && v <= 5, v)
GDIP(GdipSetTextContrast, Graphics *g, UINT v) { NEED(good(g) && v <= 12); if (g->busy) return ObjectBusy; g->s.contrast = v; return Ok; }
GDIP(GdipGetTextContrast, Graphics *g, UINT *out) { NEED(good(g) && out); if (g->busy) return ObjectBusy; *out = g->s.contrast; return Ok; }
GDIP(GdipSetRenderingOrigin, Graphics *g, INT x, INT y) { NEED(good(g)); if (g->busy) return ObjectBusy; g->s.origin_x = x; g->s.origin_y = y; return Ok; }
GDIP(GdipGetRenderingOrigin, Graphics *g, INT *x, INT *y) { NEED(good(g) && x && y); if (g->busy) return ObjectBusy; *x = g->s.origin_x; *y = g->s.origin_y; return Ok; }

// Transforms.
#define FREE(g) NEED(good(g)); if (g->busy) return ObjectBusy
GDIP(GdipSetWorldTransform, Graphics *g, Matrix *m) { FREE(g); NEED(good(m) && m->m.invertible()); g->s.world = m->m; return Ok; }
GDIP(GdipGetWorldTransform, Graphics *g, Matrix *m) { FREE(g); NEED(good(m)); m->m = g->s.world; return Ok; }
GDIP(GdipResetWorldTransform, Graphics *g) { FREE(g); g->s.world = {}; return Ok; }
static Status multiply(Graphics *g, const Xform &m, INT order) { FREE(g); NEED(order == 0 || order == 1); Xform w = g->s.world; put(w, m, order); if (!w.invertible()) return InvalidParameter; g->s.world = w; return Ok; }
GDIP(GdipMultiplyWorldTransform, Graphics *g, const Matrix *m, INT order) { NEED(good(m) && m->m.invertible()); return multiply(g, m->m, order); }
GDIP(GdipTranslateWorldTransform, Graphics *g, REAL x, REAL y, INT order) { return multiply(g, moved(x, y), order); }
GDIP(GdipScaleWorldTransform, Graphics *g, REAL x, REAL y, INT order) { return multiply(g, scaled(x, y), order); }
GDIP(GdipRotateWorldTransform, Graphics *g, REAL angle, INT order) { return multiply(g, turned(angle), order); }
GDIP(GdipSetPageUnit, Graphics *g, INT unit) { FREE(g); NEED(unit > UnitWorld && unit <= UnitMillimeter); g->unit(unit, g->s.scale); return Ok; }
GDIP(GdipGetPageUnit, Graphics *g, INT *out) { FREE(g); NEED(out); *out = g->s.unit; return Ok; }
GDIP(GdipSetPageScale, Graphics *g, REAL scale) { FREE(g); NEED(scale > 0 && scale <= 1e9f); g->unit(g->s.unit, scale); return Ok; }
GDIP(GdipGetPageScale, Graphics *g, REAL *out) { FREE(g); NEED(out); *out = g->s.scale; return Ok; }
GDIP(GdipResetPageTransform, Graphics *g) { FREE(g); g->unit(UnitDisplay, 1); return Ok; }
static Status between(Graphics *g, INT to, INT from, Xform &m) {
    FREE(g);
    NEED(to >= 0 && to <= 2 && from >= 0 && from <= 2);
    // World 0, page 1, device 2: down to the device, and back up from there.
    auto down = [&](INT space) { return space == 0 ? g->world() : space == 1 ? then(g->s.page, g->s.base) : Xform{}; };
    Xform back = down(to);
    if (!back.invertible()) return GenericError;
    m = to == from ? Xform{} : then(down(from), back.inverse());
    return Ok;
}
GDIP(GdipTransformPoints, Graphics *g, INT to, INT from, PointF *p, INT n) { NEED(p && n > 0); Xform m; if (auto s = between(g, to, from, m)) return s; for (INT i = 0; i < n; i++) p[i] = pf(m(pt(p[i]))); return Ok; }
GDIP(GdipTransformPointsI, Graphics *g, INT to, INT from, PointI *p, INT n) { NEED(p && n > 0); Xform m; if (auto s = between(g, to, from, m)) return s; for (INT i = 0; i < n; i++) { PointF q = pf(m({ double(p[i].X), double(p[i].Y) })); p[i] = { whole(q.X), whole(q.Y) }; } return Ok; }

// States and containers.
GDIP(GdipSaveGraphics, Graphics *g, UINT *out) { FREE(g); NEED(out); *out = g->next_id++; g->saved.push_back({ *out, g->s }); return Ok; }
Status restore(Graphics *g, UINT id) {
    FREE(g);
    // States saved after it go with it. One that is gone changes nothing.
    for (size_t i = g->saved.size(); i--;) if (g->saved[i].id == id) { g->s = std::move(g->saved[i].s); g->saved.resize(i); g->clip_changed(); break; }
    return Ok;
}
GDIP(GdipRestoreGraphics, Graphics *g, UINT id) { return restore(g, id); }
GDIP(GdipEndContainer, Graphics *g, UINT id) { return restore(g, id); }
Status container(Graphics *g, const RectF *to, const RectF *from, INT unit, UINT *out) {
    FREE(g);
    NEED(out);
    Xform m;
    if (to) {
        NEED(from && unit > UnitDisplay && unit <= UnitMillimeter && from->Width != 0 && from->Height != 0);
        double x = g->to_pixels(unit), y = g->to_pixels(unit, true);
        m = then(then(moved(-from->X * x, -from->Y * y), scaled(to->Width / (from->Width * x), to->Height / (from->Height * y))), moved(to->X, to->Y));
    }
    *out = g->next_id++;
    g->saved.push_back({ *out, g->s });
    State n;
    n.base = then(m, g->world());
    n.outer = g->s.outer;
    n.outer.combine(g->s.clip.root, CombineIntersect);
    g->s = n;
    g->clip_changed();
    return Ok;
}
GDIP(GdipBeginContainer, Graphics *g, const RectF *to, const RectF *from, INT unit, UINT *out) { NEED(to && from); return container(g, to, from, unit, out); }
GDIP(GdipBeginContainerI, Graphics *g, const RectI *to, const RectI *from, INT unit, UINT *out) { NEED(to && from); RectF a = real(*to), b = real(*from); return container(g, &a, &b, unit, out); }
GDIP(GdipBeginContainer2, Graphics *g, UINT *out) { return container(g, nullptr, nullptr, 0, out); }
