// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The flat API's pens and line caps, and image attributes with what they do to colours.
#include "gdiplus.hpp"

static bool a_unit(INT u) { return u >= UnitWorld && u <= UnitMillimeter && u != UnitDisplay; }
static Status pen_of(std::shared_ptr<Brush> b, REAL width, INT unit, Pen **out) {
    NEED(out && a_unit(unit));
    auto *p = new Pen;
    p->brush = std::move(b); p->width = width; p->unit = unit;
    *out = p;
    return Ok;
}
GDIP(GdipCreatePen1, ARGB color, REAL width, INT unit, mbi::out<Pen *> out) { return pen_of(std::make_shared<SolidBrush>(color), width, unit, out); }
GDIP(GdipCreatePen2, Brush *b, REAL width, INT unit, mbi::out<Pen *> out) { NEED(good(b)); return pen_of(std::shared_ptr<Brush>(b->clone()), width, unit, out); }
GDIP(GdipClonePen, Pen *p, mbi::out<Pen *> out) { NEED(good(p) && out); auto *n = new Pen(*p); n->brush.reset(p->brush->clone()); *out = n; return Ok; }
GDIP(GdipDeletePen, Pen *p) { NEED(good(p)); p->tag = 0; delete p; return Ok; }
#define PEN_VALUE(Name, type, field, valid) \
    GDIP(GdipSetPen##Name, Pen *p, type v) { NEED(good(p) && (valid)); p->field = v; return Ok; } \
    GDIP(GdipGetPen##Name, Pen *p, type *out) { NEED(good(p) && out); *out = p->field; return Ok; }
PEN_VALUE(Width, REAL, width, true)
PEN_VALUE(Unit, INT, unit, a_unit(v))
PEN_VALUE(LineJoin, INT, join, v >= 0 && v <= 3)
PEN_VALUE(MiterLimit, REAL, miter, true)
PEN_VALUE(Mode, INT, align, v >= 0 && v <= 4)
PEN_VALUE(DashOffset, REAL, offset, true)
static INT dash_cap(INT c) { return c == CapRound || c == CapTriangle ? c : INT(CapFlat); }
GDIP(GdipSetPenStartCap, Pen *p, INT c) { NEED(good(p)); p->start = c; p->custom_start.reset(); return Ok; }
GDIP(GdipSetPenEndCap, Pen *p, INT c) { NEED(good(p)); p->end = c; p->custom_end.reset(); return Ok; }
GDIP(GdipSetPenDashCap197819, Pen *p, INT c) { NEED(good(p)); p->dash_cap = dash_cap(c); return Ok; }
GDIP(GdipSetPenLineCap197819, Pen *p, INT start, INT end, INT dash) { NEED(good(p)); p->start = start; p->end = end; p->dash_cap = dash_cap(dash); p->custom_start.reset(); p->custom_end.reset(); return Ok; }
GDIP(GdipGetPenStartCap, Pen *p, INT *out) { NEED(good(p) && out); *out = p->start; return Ok; }
GDIP(GdipGetPenEndCap, Pen *p, INT *out) { NEED(good(p) && out); *out = p->end; return Ok; }
GDIP(GdipGetPenDashCap197819, Pen *p, INT *out) { NEED(good(p) && out); *out = p->dash_cap; return Ok; }
GDIP(GdipSetPenCustomStartCap, Pen *p, CustomCap *c) { NEED(good(p) && good(c)); p->custom_start = std::make_shared<CustomCap>(*c); p->start = CapCustom; return Ok; }
GDIP(GdipSetPenCustomEndCap, Pen *p, CustomCap *c) { NEED(good(p) && good(c)); p->custom_end = std::make_shared<CustomCap>(*c); p->end = CapCustom; return Ok; }
GDIP(GdipGetPenCustomStartCap, Pen *p, mbi::out<CustomCap *> out) { NEED(good(p) && out); *out = p->custom_start ? new CustomCap(*p->custom_start) : nullptr; return Ok; }
GDIP(GdipGetPenCustomEndCap, Pen *p, mbi::out<CustomCap *> out) { NEED(good(p) && out); *out = p->custom_end ? new CustomCap(*p->custom_end) : nullptr; return Ok; }
GDIP(GdipSetPenColor, Pen *p, ARGB c) { NEED(good(p)); p->brush = std::make_shared<SolidBrush>(c); return Ok; }
GDIP(GdipGetPenColor, Pen *p, ARGB *out) { NEED(good(p) && out && p->brush->kind == BrushSolid); *out = static_cast<SolidBrush &>(*p->brush).color; return Ok; }
GDIP(GdipSetPenBrushFill, Pen *p, Brush *b) { NEED(good(p) && good(b)); p->brush.reset(b->clone()); return Ok; }
GDIP(GdipGetPenBrushFill, Pen *p, mbi::out<Brush *> out) { NEED(good(p) && out); *out = p->brush->clone(); return Ok; }
GDIP(GdipGetPenFillType, Pen *p, INT *out) { NEED(good(p) && out); *out = p->brush->kind; return Ok; }
GDIP(GdipSetPenDashStyle, Pen *p, INT s) { NEED(good(p) && s >= 0 && s <= 5); p->dash = s; if (s == DashCustom && p->dashes.empty()) p->dashes = { 1 }; return Ok; }
GDIP(GdipGetPenDashStyle, Pen *p, INT *out) { NEED(good(p) && out); *out = p->dash; return Ok; }
GDIP(GdipGetPenDashCount, Pen *p, INT *out) { NEED(good(p) && out); *out = INT(p->pattern().size()); return Ok; }
GDIP(GdipGetPenDashArray, Pen *p, REAL *to, INT n) { NEED(good(p) && to); auto v = p->pattern(); NEED(n >= 0 && size_t(n) <= v.size()); std::copy_n(v.begin(), n, to); return Ok; }
GDIP(GdipSetPenDashArray, Pen *p, const REAL *v, INT n) {
    NEED(good(p) && v && n > 0);
    double sum = 0;
    for (INT i = 0; i < n; i++) { NEED(v[i] > 0); sum += v[i]; }
    NEED(sum > 0);
    p->dashes.assign(v, v + n);
    p->dash = DashCustom;
    return Ok;
}
GDIP(GdipGetPenCompoundCount, Pen *p, INT *out) { NEED(good(p) && out); *out = INT(p->compound.size()); return Ok; }
GDIP(GdipGetPenCompoundArray, Pen *p, REAL *to, INT n) { NEED(good(p) && to && n > 0); std::copy_n(p->compound.begin(), std::min(size_t(n), p->compound.size()), to); return Ok; }
GDIP(GdipSetPenCompoundArray, Pen *p, const REAL *v, INT n) {
    NEED(good(p) && v && n > 0 && !(n & 1));
    for (INT i = 0; i < n; i++) NEED(v[i] >= 0 && v[i] <= 1 && (!i || v[i] >= v[i - 1]));
    if (p->align) return NotImplemented;
    p->compound.assign(v, v + n);
    return Ok;
}
GDIP(GdipGetPenTransform, Pen *p, Matrix *m) { NEED(good(p) && good(m)); m->m = p->m; return Ok; }
GDIP(GdipSetPenTransform, Pen *p, Matrix *m) { NEED(good(p) && good(m)); p->m = m->m; return Ok; }
GDIP(GdipResetPenTransform, Pen *p) { NEED(good(p)); p->m = {}; return Ok; }
GDIP(GdipMultiplyPenTransform, Pen *p, const Matrix *m, INT order) { NEED(good(p) && good(m)); put(p->m, m->m, order); return Ok; }
GDIP(GdipTranslatePenTransform, Pen *p, REAL x, REAL y, INT order) { NEED(good(p)); put(p->m, moved(x, y), order); return Ok; }
GDIP(GdipScalePenTransform, Pen *p, REAL x, REAL y, INT order) { NEED(good(p)); put(p->m, scaled(x, y), order); return Ok; }
GDIP(GdipRotatePenTransform, Pen *p, REAL angle, INT order) { NEED(good(p)); put(p->m, turned(angle), order); return Ok; }

GDIP(GdipCreateCustomLineCap, Path *fill, Path *line, INT base, REAL inset, mbi::out<CustomCap *> out) {
    NEED(out && (good(fill) || good(line)));
    auto *c = new CustomCap;
    if (good(fill)) { c->fill = *fill; } 
    if (good(line)) { c->line = *line; }
    c->base = base >= 0 && base <= CapTriangle ? base : INT(CapFlat);
    c->inset = inset;
    *out = c;
    return Ok;
}
GDIP(GdipDeleteCustomLineCap, CustomCap *c) { NEED(good(c)); c->tag = 0; delete c; return Ok; }
GDIP(GdipCloneCustomLineCap, CustomCap *c, mbi::out<CustomCap *> out) { NEED(good(c) && out); *out = new CustomCap(*c); return Ok; }
GDIP(GdipGetCustomLineCapType, CustomCap *c, INT *out) { NEED(good(c) && out); *out = c->arrow; return Ok; }
GDIP(GdipSetCustomLineCapStrokeCaps, CustomCap *c, INT start, INT end) { NEED(good(c) && start >= 0 && start <= 3 && end >= 0 && end <= 3); c->start = start; c->end = end; return Ok; }
GDIP(GdipGetCustomLineCapStrokeCaps, CustomCap *c, INT *start, INT *end) { NEED(good(c) && start && end); *start = c->start; *end = c->end; return Ok; }
#define CAP_VALUE(Name, type, field, valid) \
    GDIP(GdipSetCustomLineCap##Name, CustomCap *c, type v) { NEED(good(c) && (valid)); c->field = v; return Ok; } \
    GDIP(GdipGetCustomLineCap##Name, CustomCap *c, type *out) { NEED(good(c) && out); *out = c->field; return Ok; }
CAP_VALUE(StrokeJoin, INT, join, v >= 0 && v <= 3)
CAP_VALUE(BaseCap, INT, base, v >= 0 && v <= 3)
CAP_VALUE(BaseInset, REAL, inset, true)
CAP_VALUE(WidthScale, REAL, scale, true)
GDIP(GdipCreateAdjustableArrowCap, REAL height, REAL width, BOOL filled, mbi::out<CustomCap *> out) {
    NEED(out);
    auto *c = new CustomCap;
    c->arrow = true; c->height = height; c->width = width; c->filled = filled;
    c->shape();
    *out = c;
    return Ok;
}
#define ARROW_VALUE(Name, type, field) \
    GDIP(GdipSetAdjustableArrowCap##Name, CustomCap *c, type v) { NEED(good(c) && c->arrow); c->field = v; c->shape(); return Ok; } \
    GDIP(GdipGetAdjustableArrowCap##Name, CustomCap *c, type *out) { NEED(good(c) && c->arrow && out); *out = c->field; return Ok; }
ARROW_VALUE(Height, REAL, height)
ARROW_VALUE(Width, REAL, width)
ARROW_VALUE(MiddleInset, REAL, middle)
ARROW_VALUE(FillState, BOOL, filled)

// Image attributes.
void ImageAttributes::apply(INT which, ARGB *pixels, size_t n) const {
    auto &p = part(which);
    if (p.none) return;
    std::array<uint8_t, 256> gamma;
    if (p.gamma) for (size_t i = 0; i < 256; i++) gamma[i] = byte(255 * std::pow(double(i) / 255, double(*p.gamma)));
    ARGB last = 0, was = 0;
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        ARGB c = pixels[i];
        if (any && c == last) { pixels[i] = was; continue; }
        last = c;
        any = true;
        for (auto &m : p.remap) if (c == m.first) { c = m.second; break; }
        if (p.keys) {
            bool in = true;
            for (int k = 0; k < 24; k += 8) in &= (c >> k & 255) >= (p.keys->first >> k & 255) && (c >> k & 255) <= (p.keys->second >> k & 255);
            if (in) { pixels[i] = was = 0; continue; }
        }
        if (p.color) {
            float r = float(c >> 16 & 255), g = float(c >> 8 & 255), b = float(c & 255), a = float(c >> 24);
            bool gray = r == g && g == b;
            const ColorMatrix *m = gray && p.flags == 1 ? nullptr : gray && p.flags == 2 && p.gray ? &*p.gray : &*p.color;
            if (m) { auto &v = m->m; auto out = [&](int k) { return uint32_t(byte(r * v[0][k] + g * v[1][k] + b * v[2][k] + a * v[3][k] + 255 * v[4][k])); }; c = out(3) << 24 | out(0) << 16 | out(1) << 8 | out(2); }
        }
        if (p.gamma) c = (c & 0xFF000000) | uint32_t(gamma[c >> 16 & 255]) << 16 | uint32_t(gamma[c >> 8 & 255]) << 8 | gamma[c & 255];
        if (p.threshold) { ARGB o = c & 0xFF000000; for (int k = 0; k < 24; k += 8) if (float(c >> k & 255) > *p.threshold * 255) o |= 255u << k; c = o; }
        if (p.channel >= 0 && p.channel < 4) {
            // One ink of cyan, magenta, yellow and black, as dark as there is of it.
            uint32_t r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, most = std::max({ r, g, b }), k = 255 - most;
            uint32_t ink = p.channel == 3 ? k : most ? (most - (p.channel == 0 ? r : p.channel == 1 ? g : b)) * 255 / most : 0;
            c = (c & 0xFF000000) | (255 - ink) * 0x10101;
        }
        pixels[i] = was = c;
    }
}
GDIP(GdipCreateImageAttributes, mbi::out<ImageAttributes *> out) { NEED(out); *out = new ImageAttributes; return Ok; }
GDIP(GdipCloneImageAttributes, const ImageAttributes *a, mbi::out<ImageAttributes *> out) { NEED(good(a) && out); *out = new ImageAttributes(*a); return Ok; }
GDIP(GdipDisposeImageAttributes, ImageAttributes *a) { NEED(good(a)); a->tag = 0; delete a; return Ok; }
#define PART(a, which) NEED(good(a) && which >= 0 && which < 5); auto &p = a->parts[which]; p.set = true
GDIP(GdipSetImageAttributesToIdentity, ImageAttributes *a, INT which) { PART(a, which); p = {}; p.set = true; return Ok; }
GDIP(GdipResetImageAttributes, ImageAttributes *a, INT which) { PART(a, which); p = {}; return Ok; }
GDIP(GdipSetImageAttributesColorMatrix, ImageAttributes *a, INT which, BOOL on, const ColorMatrix *m, const ColorMatrix *gray, INT flags) {
    PART(a, which);
    p.color.reset(); p.gray.reset(); p.flags = 0;
    if (!on) return Ok;
    NEED(m && flags >= 0 && flags <= 2 && (flags != 2 || gray));
    p.color = *m; p.flags = flags;
    if (gray) p.gray = *gray;
    return Ok;
}
GDIP(GdipSetImageAttributesThreshold, ImageAttributes *a, INT which, BOOL on, REAL v) { PART(a, which); if (on) p.threshold = v; else p.threshold.reset(); return Ok; }
GDIP(GdipSetImageAttributesGamma, ImageAttributes *a, INT which, BOOL on, REAL v) { NEED(!on || v > 0); PART(a, which); if (on) p.gamma = v; else p.gamma.reset(); return Ok; }
GDIP(GdipSetImageAttributesNoOp, ImageAttributes *a, INT which, BOOL on) { PART(a, which); p.none = on; return Ok; }
GDIP(GdipSetImageAttributesColorKeys, ImageAttributes *a, INT which, BOOL on, ARGB low, ARGB high) { PART(a, which); if (on) p.keys = { low, high }; else p.keys.reset(); return Ok; }
GDIP(GdipSetImageAttributesOutputChannel, ImageAttributes *a, INT which, BOOL on, INT channel) { NEED(!on || (channel >= 0 && channel <= 4)); PART(a, which); p.channel = on ? channel : -1; return Ok; }
GDIP(GdipSetImageAttributesOutputChannelColorProfile, ImageAttributes *a, INT which, BOOL on, const WCHAR *file) {
    // The inks are worked out without a profile.
    PART(a, which);
    (void)p;
    NEED(!on || file);
    Bytes b;
    return on ? read_file(file, b) : Ok;
}
struct ColorMap { ARGB from, to; };
GDIP(GdipSetImageAttributesRemapTable, ImageAttributes *a, INT which, BOOL on, UINT n, const ColorMap *map) {
    NEED(!on || (n && map));
    PART(a, which);
    p.remap.clear();
    if (on) for (UINT i = 0; i < n; i++) p.remap.push_back({ map[i].from, map[i].to });
    return Ok;
}
GDIP(GdipSetImageAttributesCachedBackground, ImageAttributes *a, BOOL) { NEED(good(a)); return Ok; }
GDIP(GdipSetImageAttributesWrapMode, ImageAttributes *a, INT wrap, ARGB color, BOOL clamp) { NEED(good(a) && wrap >= 0 && wrap <= 4); a->wrap = wrap; a->outside = color; a->clamp = clamp; return Ok; }
GDIP(GdipGetImageAttributesAdjustedPalette, ImageAttributes *a, ColorPalette *p, INT which) { NEED(good(a) && p && p->Count && which > 0 && which < 5); a->apply(which, p->Entries, p->Count); return Ok; }
