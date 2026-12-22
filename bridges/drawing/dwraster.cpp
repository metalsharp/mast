// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll's glyphs as pixels: the alpha textures from which engines fill their atlases, runs of colors, and the
// drawing into a bitmap of GDI's. The outlines are filled by Core Graphics.
#include "dwraster.hpp"
#include <algorithm>
#include <cmath>

namespace dw {

Mask glyph_mask(const DWRITE_GLYPH_RUN &run, FontFace &face, const CGAffineTransform &to, Edges edges) {
    Mask m;
    struct One { uint16_t glyph; CGAffineTransform at; };
    std::vector<One> list;
    CGRect box = CGRectNull;
    bool pictures = false;
    each_glyph(run, face, [&](uint16_t g, const CGAffineTransform &t) {
        CGAffineTransform at = CGAffineTransformConcat(t, to);
        CGPathRef p = face.outline(g);
        CGRect b;
        if (!CGPathIsEmpty(p)) b = CGPathGetPathBoundingBox(p);
        else if (face.font->pictures && g < face.font->glyphs) {
            CGGlyph one = g;
            CTFontGetBoundingRectsForGlyphs(face.font->font, kCTFontOrientationHorizontal, &one, &b, 1);
            if (CGRectIsEmpty(b)) return;
            pictures = true;
        } else return;
        box = CGRectUnion(box, CGRectApplyAffineTransform(b, at));
        list.push_back({ g, at });
    });
    if (list.empty() || CGRectIsNull(box) || !(fabs(box.origin.x) < 1e6) || !(fabs(box.origin.y) < 1e6) || box.size.width > 32768 || box.size.height > 32768) return m;
    double spread = edges == Edges::Third ? 2.0 / 3 : 0;
    m.left = int32_t(floor(CGRectGetMinX(box) - spread));
    m.top = int32_t(floor(CGRectGetMinY(box)));
    m.width = size_t(std::max(1.0, ceil(CGRectGetMaxX(box) + spread) - m.left));
    m.height = size_t(std::max(1.0, ceil(CGRectGetMaxY(box)) - m.top));
    m.step = edges == Edges::Third ? 3 : 1;
    size_t row = m.width * m.step;
    Bytes thin(row * m.height);
    CF<CGContextRef> c = CGBitmapContextCreate(thin.data(), row, m.height, 8, row, nullptr, uint32_t(kCGImageAlphaOnly));
    if (!c) return {};
    CGContextSetShouldAntialias(c, edges != Edges::Hard);
    CGAffineTransform place = CGAffineTransformMake(double(m.step), 0, 0, -1, -m.left * double(m.step), double(m.height) + m.top);
    for (auto &g : list) {
        CGPathRef p = face.outline(g.glyph);
        if (CGPathIsEmpty(p)) continue;
        CGAffineTransform all = CGAffineTransformConcat(g.at, place);
        CF<CGPathRef> moved = CGPathCreateCopyByTransformingPath(p, &all);
        CGContextAddPath(c, moved);
        CGContextFillPath(c);
    }
    if (pictures) {
        // A picture gives how much it covers.
        Bytes raw(row * m.height * 4);
        CF<CGColorSpaceRef> space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CF<CGContextRef> k = CGBitmapContextCreate(raw.data(), row, m.height, 8, row * 4, space, uint32_t(kCGImageAlphaPremultipliedLast));
        for (auto &g : list) if (CGPathIsEmpty(face.outline(g.glyph))) {
            CGContextSaveGState(k);
            CGContextConcatCTM(k, CGAffineTransformConcat(g.at, place));
            CGPoint zero = CGPointZero;
            CGGlyph one = g.glyph;
            CTFontDrawGlyphs(face.font->font, &one, &zero, 1, k);
            CGContextRestoreGState(k);
        }
        for (size_t i = 0; i < thin.size(); i++) thin[i] = std::max(thin[i], raw[4 * i + 3]);
    }
    if (edges != Edges::Third) {
        if (edges == Edges::Hard) for (auto &b : thin) b = b >= 128 ? 255 : 0;
        m.bytes = std::move(thin);
        return m;
    }
    // Each third takes some of its neighbors, so that the edges of letters have less color.
    m.bytes.resize(thin.size());
    for (size_t y = 0; y < m.height; y++) {
        const uint8_t *from = &thin[y * row];
        uint8_t *at = &m.bytes[y * row];
        for (size_t x = 0; x < row; x++) {
            auto v = [&](ptrdiff_t d) { ptrdiff_t k = ptrdiff_t(x) + d; return k < 0 || k >= ptrdiff_t(row) ? 0u : UINT(from[k]); };
            at[x] = uint8_t((v(-2) + 2 * v(-1) + 3 * v(0) + 2 * v(1) + v(2) + 4) / 9);
        }
    }
    return m;
}

// Parameters.

class RenderingParams final : public Object<IDWriteRenderingParams3> {
    Params p;
public:
    explicit RenderingParams(const Params &p) : p(p) {}
    float GetGamma() override { return p.gamma; }
    float GetEnhancedContrast() override { return p.contrast; }
    float GetClearTypeLevel() override { return p.level; }
    UINT GetPixelGeometry() override { return p.geometry; }
    UINT GetRenderingMode() override { return p.mode == 7 ? 5 : p.mode; }       // the older one has no downsampled mode
    float GetGrayscaleEnhancedContrast() override { return p.gray_contrast; }
    UINT GetGridFitMode() override { return p.fit; }
    UINT GetRenderingMode1() override { return p.mode; }
};
IDWriteRenderingParams3 *new_params(const Params &p) { return new RenderingParams(p); }

// The analysis of a run: what it covers of each pixel.

class Analysis final : public Object<IDWriteGlyphRunAnalysis> {
    Ref<FontFace> face;
    std::vector<uint16_t> glyphs;
    std::vector<float> advances;
    std::vector<DWRITE_GLYPH_OFFSET> offsets;
    DWRITE_GLYPH_RUN run;
    CGAffineTransform to;
    Edges edges;
    std::once_flag once;
    Mask mask;
    const Mask &made() { std::call_once(once, [this] { mask = glyph_mask(run, *face.get(), to, edges); }); return mask; }
    bool fits(UINT type) const { return (type == 1) == (edges == Edges::Third); }
public:
    Analysis(Ref<FontFace> f, const DWRITE_GLYPH_RUN &r, const CGAffineTransform &to, Edges e) : face(std::move(f)), glyphs(r.glyphIndices, r.glyphIndices + r.glyphCount), run(r), to(to), edges(e) {
        run.glyphIndices = glyphs.data();
        if (r.glyphAdvances) { advances.assign(r.glyphAdvances, r.glyphAdvances + r.glyphCount); run.glyphAdvances = advances.data(); }
        if (r.glyphOffsets) { offsets.assign(r.glyphOffsets, r.glyphOffsets + r.glyphCount); run.glyphOffsets = offsets.data(); }
    }
    HRESULT GetAlphaTextureBounds(UINT type, RECT *out) override {
        if (!out) return E_INVALIDARG;
        *out = {};
        if (type > 1) return E_INVALIDARG;
        if (!fits(type)) return S_OK;
        const Mask &m = made();
        if (m.width) *out = { m.left, m.top, m.left + int32_t(m.width), m.top + int32_t(m.height) };
        return S_OK;
    }
    HRESULT CreateAlphaTexture(UINT type, const RECT *box, BYTE *at, UINT size) override {
        if (!box || !at || type > 1 || box->right < box->left || box->bottom < box->top) return E_INVALIDARG;
        size_t w = size_t(int64_t(box->right) - box->left), h = size_t(int64_t(box->bottom) - box->top), step = type == 1 ? 3 : 1;
        if (w * h * step > size) return DWRITE_E_INSUFFICIENT_BUFFER;
        if (!fits(type)) return DWRITE_E_UNSUPPORTEDOPERATION;
        memset(at, 0, w * h * step);
        const Mask &m = made();
        int64_t x0 = std::max(box->left, m.left), x1 = std::min<int64_t>(box->right, m.left + int64_t(m.width)), y0 = std::max(box->top, m.top), y1 = std::min<int64_t>(box->bottom, m.top + int64_t(m.height));
        if (x1 > x0) for (int64_t y = y0; y < y1; y++) memcpy(at + (size_t(y - box->top) * w + size_t(x0 - box->left)) * step, &m.bytes[(size_t(y - m.top) * m.width + size_t(x0 - m.left)) * step], size_t(x1 - x0) * step);
        return S_OK;
    }
    HRESULT GetAlphaBlendParams(IDWriteRenderingParams *p, float *gamma, float *contrast, float *level) override {
        if (!p || !gamma || !contrast || !level) return E_INVALIDARG;
        *gamma = p->GetGamma();
        *contrast = p->GetEnhancedContrast();
        *level = edges == Edges::Third ? p->GetClearTypeLevel() : 0;
        return S_OK;
    }
};
HRESULT new_analysis(const DWRITE_GLYPH_RUN *run, const CGAffineTransform &to, UINT mode, UINT measuring, UINT antialias, IDWriteGlyphRunAnalysis **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!run || (run->glyphCount && !run->glyphIndices) || !mode || mode == 6 || mode > 7 || measuring > 2 || antialias > 1) return E_INVALIDARG;
    Ref<FontFace> f = own<FontFace>(run->fontFace);
    if (!f) return E_INVALIDARG;
    *out = new Analysis(f, *run, to, mode == 1 ? Edges::Hard : antialias == 1 ? Edges::Gray : Edges::Third);
    return S_OK;
}

// Runs of one color each.

class ColorRuns final : public Object<IDWriteColorGlyphRunEnumerator1> {
    struct One {
        std::vector<uint16_t> glyphs;
        std::vector<float> advances;
        DWRITE_COLOR_GLYPH_RUN1 run{};
    };
    std::vector<std::unique_ptr<One>> list;
    Ref<FontFace> face;
    size_t next = 0;
    Reachable copy;                                     // the present one as a 32-bit program has it, until the next
    const DWRITE_COLOR_GLYPH_RUN1 *given() {
        const DWRITE_COLOR_GLYPH_RUN1 *run = now();
        if (!host->narrow || !run) return run;
        if (!copy.resize(sizeof *run) || host->structures_to_program(mbi::structure_name<DWRITE_COLOR_GLYPH_RUN1>, run, reinterpret_cast<mbi_addr>(copy.data()), 1) != MBI_OK) return nullptr;
        return reinterpret_cast<const DWRITE_COLOR_GLYPH_RUN1 *>(copy.data());
    }
public:
    ColorRuns(Ref<FontFace> f, float x, float y, const DWRITE_GLYPH_RUN &run, UINT formats, UINT measuring, UINT palette) : face(std::move(f)) {
        UINT plain = face->font->cff ? 2 : 1;
        each_glyph(run, *face.get(), [&](uint16_t g, const CGAffineTransform &at) {
            auto add = [&](uint16_t glyph, DWRITE_COLOR c, uint16_t index, UINT format) {
                auto o = std::make_unique<One>();
                o->glyphs = { glyph };
                o->advances = { 0 };
                o->run.glyphRun = { face.get(), run.fontEmSize, 1, o->glyphs.data(), o->advances.data(), nullptr, run.isSideways, 0 };
                o->run.baselineOriginX = x + float(at.tx);
                o->run.baselineOriginY = y + float(at.ty);
                o->run.runColor = c;
                o->run.paletteIndex = index;
                o->run.glyphImageFormat = format;
                o->run.measuringMode = measuring;
                list.push_back(std::move(o));
            };
            auto layers = formats & 4 ? layers_of(*face->font, g) : std::vector<Layer>();
            for (auto &l : layers) {
                DWRITE_COLOR c = { 0, 0, 0, 0 };
                if (l.color != 0xFFFF && !palette_color(*face->font, palette, l.color, c)) palette_color(*face->font, 0, l.color, c);
                add(l.glyph, c, l.color, plain);
            }
            if (layers.empty()) add(g, { 0, 0, 0, 0 }, 0xFFFF, face->font->pictures && CGPathIsEmpty(face->outline(g)) ? 0x10 : plain);
        });
    }
    HRESULT MoveNext(BOOL *has) override { if (!has) return E_INVALIDARG; *has = next < list.size(); if (*has) next++; return S_OK; }
    // For the bridge itself.
    const DWRITE_COLOR_GLYPH_RUN1 *now() const { return next ? &list[next - 1]->run : nullptr; }
    HRESULT GetCurrentRun(mbi::out<const DWRITE_COLOR_GLYPH_RUN *> out) override { if (!out) return E_INVALIDARG; *out = given(); return next ? S_OK : E_FAIL; }
    HRESULT GetCurrentRun_1(mbi::out<const DWRITE_COLOR_GLYPH_RUN1 *> out) override { if (!out) return E_INVALIDARG; *out = given(); return next ? S_OK : E_FAIL; }
};
const DWRITE_COLOR_GLYPH_RUN1 *color_run(IDWriteColorGlyphRunEnumerator1 *runs) { return static_cast<ColorRuns *>(runs)->now(); }
HRESULT new_color_runs(float x, float y, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *, UINT formats, UINT measuring, UINT palette, IDWriteColorGlyphRunEnumerator1 **out) {
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    if (!run || (run->glyphCount && !run->glyphIndices)) return E_INVALIDARG;
    Ref<FontFace> f = own<FontFace>(run->fontFace);
    if (!f) return E_INVALIDARG;
    bool any = false;
    for (UINT i = 0; i < run->glyphCount && !any; i++) {
        any = formats & 4 && !layers_of(*f->font, run->glyphIndices[i]).empty();
        any |= formats & 0xF0 && f->font->pictures && run->glyphIndices[i] < f->font->glyphs && CGPathIsEmpty(f->outline(run->glyphIndices[i])) && f->font->advance(run->glyphIndices[i]) > 0;
    }
    if (!any) return DWRITE_E_NOCOLOR;
    *out = new ColorRuns(f, x, y, *run, formats, measuring, palette);
    return S_OK;
}

// GDI.

class BitmapTarget final : public Object<IDWriteBitmapRenderTarget1> {
    GdiPicture picture;
    float dots = 1;
    DWRITE_MATRIX matrix = { 1, 0, 0, 1, 0, 0 };
    UINT antialias = 0;
public:
    bool make(UINT w, UINT h) { return picture.make(int(std::max(w, 1u)), int(std::max(h, 1u))); }
    HRESULT DrawGlyphRun(float x, float y, UINT measuring, const DWRITE_GLYPH_RUN *run, IDWriteRenderingParams *params, UINT color, RECT *box) override {
        if (box) *box = {};
        if (!run || !params || (run->glyphCount && !run->glyphIndices)) return E_INVALIDARG;
        Ref<FontFace> f = own<FontFace>(run->fontFace);
        if (!f) return E_INVALIDARG;
        double s = double(dots);
        CGAffineTransform to = CGAffineTransformConcat(CGAffineTransformMakeTranslation(double(x), double(y)), CGAffineTransformMake(double(matrix.m11) * s, double(matrix.m12) * s, double(matrix.m21) * s, double(matrix.m22) * s, double(matrix.dx) * s, double(matrix.dy) * s));
        UINT mode = rendering_mode(double(run->fontEmSize * dots), measuring, params);
        Edges e = mode == 1 ? Edges::Hard : antialias == 1 || params->GetPixelGeometry() == 0 || params->GetClearTypeLevel() == 0 ? Edges::Gray : Edges::Third;
        Mask m = glyph_mask(*run, *f.get(), to, e);
        if (!m.width) return S_OK;
        gdi("GdiFlush", "i");
        int64_t x0 = std::max(0, m.left), x1 = std::min<int64_t>(picture.width, m.left + int64_t(m.width)), y0 = std::max(0, m.top), y1 = std::min<int64_t>(picture.height, m.top + int64_t(m.height));
        UINT ink[3] = { color >> 16 & 255, color >> 8 & 255, color & 255 };     // as in memory: blue first
        bool bgr = params->GetPixelGeometry() == 2;
        for (int64_t row = y0; row < y1; row++) for (int64_t col = x0; col < x1; col++) {
            const uint8_t *a = &m.bytes[(size_t(row - m.top) * m.width + size_t(col - m.left)) * m.step];
            uint8_t *p = picture.pixels + 4 * (row * picture.width + col);
            for (UINT k = 0; k < 3; k++) { UINT v = m.step == 1 ? a[0] : a[bgr ? k : 2 - k]; p[k] = uint8_t((p[k] * (255 - v) + ink[k] * v + 127) / 255); }
        }
        if (box) *box = { m.left, m.top, m.left + int32_t(m.width), m.top + int32_t(m.height) };
        return S_OK;
    }
    HANDLE GetMemoryDC() override { return picture.dc; }
    float GetPixelsPerDip() override { return dots; }
    HRESULT SetPixelsPerDip(float v) override { if (!(v > 0)) return E_INVALIDARG; dots = v; return S_OK; }
    HRESULT GetCurrentTransform(DWRITE_MATRIX *out) override { if (!out) return E_INVALIDARG; *out = matrix; return S_OK; }
    HRESULT SetCurrentTransform(const DWRITE_MATRIX *m) override { matrix = m ? *m : DWRITE_MATRIX{ 1, 0, 0, 1, 0, 0 }; return S_OK; }
    HRESULT GetSize(SIZE *out) override { if (!out) return E_INVALIDARG; *out = { picture.width, picture.height }; return S_OK; }
    HRESULT Resize(UINT w, UINT h) override { return make(w, h) ? S_OK : E_OUTOFMEMORY; }
    UINT GetTextAntialiasMode() override { return antialias; }
    HRESULT SetTextAntialiasMode(UINT v) override { if (v > 1) return E_INVALIDARG; antialias = v; return S_OK; }
};

class GdiInterop final : public Object<IDWriteGdiInterop1> {
    static EntryPtr find(const LOGFONTW &l, FamiliesPtr in, FamiliesPtr &all, FamilyPtr &f) {
        WCHAR name[33] = {};
        memcpy(name, l.lfFaceName, 64);
        const WCHAR *face = name[0] == '@' ? name + 1 : name;
        all = in;
        f = in ? in->find(face) : nullptr;
        if (!f && in == Families::system()) f = *face ? system_family(face) : usual_family();
        return f ? f->match(l.lfWeight ? UINT(std::clamp(l.lfWeight, 1, 999)) : 400, 5, l.lfItalic ? 2 : 0) : nullptr;
    }
    static void describe(EntryPtr e, LOGFONTW *out) {
        *out = {};
        Locales names = e->family_names();
        if (!names.empty()) for (size_t i = 0; i < std::min<size_t>(31, names[0].second.size()); i++) out->lfFaceName[i] = names[0].second[i];
        out->lfWeight = int32_t(e->weight());
        out->lfItalic = e->style() != 0;
        out->lfCharSet = e->font() && e->font()->symbol ? 2 : 1;
        out->lfOutPrecision = 0;
        out->lfQuality = 0;
        out->lfPitchAndFamily = e->font() && e->font()->fixed ? 1 : 0;
    }
    static HRESULT signature(EntryPtr e, FONTSIGNATURE *out) {
        if (!out) return E_INVALIDARG;
        *out = {};
        if (!e || !e->font()) return E_INVALIDARG;
        Table t = e->font()->table(tag("OS/2"));
        for (size_t i = 0; i < 4; i++) out->fsUsb[i] = t.u32(42 + 4 * i);
        for (size_t i = 0; i < 2; i++) out->fsCsb[i] = t.u32(78 + 4 * i);
        return S_OK;
    }
public:
    HRESULT CreateFontFromLOGFONT(const LOGFONTW *l, IDWriteFont **out) override { return CreateFontFromLOGFONT_1(l, nullptr, out); }
    HRESULT CreateFontFromLOGFONT_1(const LOGFONTW *l, IDWriteFontCollection *c, IDWriteFont **out) override {
        if (!l || !out) return E_INVALIDARG;
        *out = nullptr;
        FamiliesPtr all;
        FamilyPtr f;
        EntryPtr e = find(*l, families_of(c), all, f);
        return e ? new_font(e, all, f, out) : DWRITE_E_NOFONT;
    }
    HRESULT ConvertFontToLOGFONT(IDWriteFont *font, LOGFONTW *out, BOOL *system) override {
        if (!out || !system) return E_INVALIDARG;
        *out = {};
        *system = 0;
        EntryPtr e = entry_of(font);
        if (!e) return E_INVALIDARG;
        describe(e, out);
        *system = e->font() && !e->font()->file;
        return S_OK;
    }
    HRESULT ConvertFontFaceToLOGFONT(IDWriteFontFace *face, LOGFONTW *out) override {
        if (!out) return E_INVALIDARG;
        *out = {};
        Ref<FontFace> f = own<FontFace>(face);
        if (!f) return E_INVALIDARG;
        describe(f->entry, out);
        return S_OK;
    }
    HRESULT CreateFontFaceFromHdc(HANDLE dc, IDWriteFontFace **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        LOGFONTW l{};
        uint64_t font = dc ? gdi("GetCurrentObject", "kkI", dc, 6) : 0;        // OBJ_FONT
        if (!font || !(gdi("GetObjectW", "iki{out:u32*=23}", font, sizeof l, &l) & 0xFFFFFFFF)) return E_INVALIDARG;
        FamiliesPtr all;
        FamilyPtr f;
        EntryPtr e = find(l, Families::system(), all, f);
        if (!e) e = usual_family()->match(l.lfWeight ? UINT(std::clamp(l.lfWeight, 1, 999)) : 400, 5, l.lfItalic ? 2 : 0);
        if (!e) return DWRITE_E_NOFONT;
        *out = new FontFace(e);
        return S_OK;
    }
    HRESULT CreateBitmapRenderTarget(HANDLE, UINT width, UINT height, IDWriteBitmapRenderTarget **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        auto *t = new BitmapTarget;
        if (!t->make(width, height)) { t->Release(); return E_OUTOFMEMORY; }
        *out = t;
        return S_OK;
    }
    HRESULT GetFontSignature_1(IDWriteFontFace *face, FONTSIGNATURE *out) override { Ref<FontFace> f = own<FontFace>(face); return signature(f ? f->entry : nullptr, out); }
    HRESULT GetFontSignature(IDWriteFont *font, FONTSIGNATURE *out) override { return signature(entry_of(font), out); }
    HRESULT GetMatchingFontsByLOGFONT(const LOGFONTW *l, IDWriteFontSet *set, IDWriteFontSet **out) override {
        if (!l || !set || !out) return E_INVALIDARG;
        FamiliesPtr all;
        FamilyPtr f;
        find(*l, Families::of(entries_of(set)), all, f);
        void *p = nullptr;
        HRESULT r = new_set(f ? f->matches(l->lfWeight ? UINT(l->lfWeight) : 400, 5, l->lfItalic ? 2 : 0) : std::vector<EntryPtr>(), mbi::iid<IDWriteFontSet>, { &p });
        *out = static_cast<IDWriteFontSet *>(p);
        return r;
    }
};
IDWriteGdiInterop1 *new_interop(IDWriteFactory *) { return new GdiInterop; }

} // namespace dw
