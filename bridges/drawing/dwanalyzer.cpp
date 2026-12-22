// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll's IDWriteTextAnalyzer, for programs that lay out their text themselves, and the fallback to other fonts.
#include "dwtext.hpp"
#include <algorithm>
#include <cmath>

namespace dw {

// The program's text and what it says of it.
struct SourceText {
    std::u16string text;
    std::u16string locale;
    HRESULT read(IDWriteTextAnalysisSource *s, UINT at, UINT length) {
        if (!s) return E_INVALIDARG;
        if (uint64_t(at) + length > 0xFFFFFFFF) return E_INVALIDARG;
        while (text.size() < length) {
            const WCHAR *t = nullptr;
            UINT n = 0;
            if (HRESULT r = s->GetTextAtPosition(at + UINT(text.size()), { &t }, &n); r < 0) return r;
            if (!t || !n) return E_INVALIDARG;
            text.append(t, std::min<size_t>(n, length - text.size()));
        }
        const WCHAR *l = nullptr;
        UINT n = 0;
        if (length && s->GetLocaleName(at, &n, { &l }) >= 0 && l) locale = l;
        return S_OK;
    }
};
template <class T, class F> static HRESULT runs(const std::vector<T> &v, UINT at, F give) {
    for (size_t i = 0; i < v.size();) {
        size_t e = i;
        while (e < v.size() && v[e] == v[i]) e++;
        if (HRESULT r = give(at + UINT(i), UINT(e - i), i); r < 0) return r;
        i = e;
    }
    return S_OK;
}

class Analyzer final : public Object<IDWriteTextAnalyzer2> {
    static ShapeAsk ask(FontFace *face, const WCHAR *text, UINT length, BOOL sideways, BOOL left, const WCHAR *locale, const void *const *features, const UINT *lengths, UINT ranges) {
        ShapeAsk a;
        a.face = face;
        a.text = text;
        a.count = length;
        a.left = left;
        a.sideways = sideways;
        if (locale) a.locale = locale;
        if (features && lengths) for (UINT i = 0; i < ranges; i++) {
            FeatureRange r = { lengths[i], {} };
            Given<DWRITE_TYPOGRAPHIC_FEATURES> f(const_cast<void *>(features[i]));
            if (f && f->features) r.list.assign(f->features, f->features + f->featureCount);
            a.features.push_back(std::move(r));
        }
        return a;
    }
public:
    void *other(const GUID &g) override { no_interface("IDWriteTextAnalyzer", g); return nullptr; }
    HRESULT AnalyzeScript(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) override {
        SourceText t;
        if (!sink) return E_INVALIDARG;
        if (HRESULT r = t.read(source, at, length); r < 0) return r;
        std::vector<uint32_t> v;
        auto scripts = scripts_of(t.text.data(), t.text.size());
        for (size_t i = 0; i < scripts.size(); i++) v.push_back(scripts[i] | (unseen(t.text[i]) ? 0x10000u : 0u));
        return runs(v, at, [&](UINT from, UINT n, size_t i) { DWRITE_SCRIPT_ANALYSIS a = { uint16_t(v[i]), v[i] >> 16 }; return sink->SetScriptAnalysis(from, n, &a); });
    }
    HRESULT AnalyzeBidi(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) override {
        SourceText t;
        if (!sink) return E_INVALIDARG;
        if (HRESULT r = t.read(source, at, length); r < 0) return r;
        std::vector<uint8_t> marks, levels = levels_of(t.text.data(), t.text.size(), source->GetParagraphReadingDirection() == 1, &marks);
        std::vector<uint16_t> v;
        for (size_t i = 0; i < levels.size(); i++) v.push_back(uint16_t(levels[i] | marks[i] << 8));
        return runs(v, at, [&](UINT from, UINT n, size_t i) { return sink->SetBidiLevel(from, n, uint8_t(v[i] >> 8), uint8_t(v[i])); });
    }
    HRESULT AnalyzeNumberSubstitution(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) override {
        if (!source || !sink) return E_INVALIDARG;
        for (UINT end = at + length; at < end;) {
            UINT n = 0;
            IDWriteNumberSubstitution *s = nullptr;
            if (HRESULT r = source->GetNumberSubstitution(at, &n, &s); r < 0) return r;
            Ref<IDWriteNumberSubstitution> hold(s);
            n = std::min(n ? n : end - at, end - at);
            if (s) if (HRESULT r = sink->SetNumberSubstitution(at, n, s); r < 0) return r;
            at += n;
        }
        return S_OK;
    }
    HRESULT AnalyzeLineBreakpoints(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) override {
        SourceText t;
        if (!sink) return E_INVALIDARG;
        if (HRESULT r = t.read(source, at, length); r < 0) return r;
        if (!length) return S_OK;
        auto b = breaks_of(t.text.data(), t.text.size(), t.locale);
        return sink->SetLineBreakpoints(at, length, b.data());
    }
    HRESULT GetGlyphs(const WCHAR *text, UINT length, IDWriteFontFace *face, BOOL sideways, BOOL left, const DWRITE_SCRIPT_ANALYSIS *script, const WCHAR *locale, IDWriteNumberSubstitution *numbers, mbi::in<const void *, mbi::times(11)> features, const UINT *lengths, UINT ranges,
        UINT room, uint16_t *clusters, uint16_t *text_properties, uint16_t *glyphs, uint16_t *glyph_properties, UINT *actual) override {
        if (!text || !length || !clusters || !glyphs || !actual) return E_INVALIDARG;
        *actual = 0;
        Ref<FontFace> f = own<FontFace>(face);
        if (!f) return E_INVALIDARG;
        ShapeAsk a = ask(f.get(), text, length, sideways, left, locale, features, lengths, ranges);
        if (Ref<NumberSubstitution> n = own<NumberSubstitution>(numbers)) a.digits = n->digits;
        auto s = shape(a);
        size_t m = s->glyphs.size();
        *actual = UINT(m);
        if (m > room) return DWRITE_E_INSUFFICIENT_BUFFER;
        std::copy(s->clusters.begin(), s->clusters.end(), clusters);
        std::copy(s->glyphs.begin(), s->glyphs.end(), glyphs);
        bool hidden = script && script->shapes & 1;
        for (size_t i = 0; i < length && text_properties; i++) text_properties[i] = (i == 0 || s->clusters[i] != s->clusters[i - 1]) && (i + 1 == length || s->clusters[i] != s->clusters[i + 1]);
        for (size_t i = 0; i < m && glyph_properties; i++) glyph_properties[i] = uint16_t((s->starts[i] ? 0x10 | 2 : s->advances[i] == 0 ? 0x20 : 0) | (hidden ? 0x40 : 0));
        for (size_t i = 0; i < length && glyph_properties; i++) if (text[i] == ' ' || text[i] == 0xA0) glyph_properties[s->clusters[i]] = uint16_t((glyph_properties[s->clusters[i]] & ~15) | 4);
        return S_OK;
    }
    // The places of the same glyphs, or each one's own width if the program has changed them.
    HRESULT place(const WCHAR *text, const uint16_t *clusters, UINT length, const uint16_t *glyphs, const uint16_t *glyph_properties, UINT count, IDWriteFontFace *face, BOOL sideways, BOOL left, const WCHAR *locale,
        const void *const *features, const UINT *lengths, UINT ranges, double scale, double pixel, float *advances, DWRITE_GLYPH_OFFSET *offsets) {
        if (!text || !clusters || !glyphs || !advances || !offsets) return E_INVALIDARG;
        Ref<FontFace> f = own<FontFace>(face);
        if (!f) return E_INVALIDARG;
        auto s = shape(ask(f.get(), text, length, sideways, left, locale, features, lengths, ranges));
        bool same = s->glyphs.size() == count && std::equal(s->glyphs.begin(), s->glyphs.end(), glyphs);
        if (!same && s->glyphs.size() == count) {
            // Digits of another language, whose widths aren't these: only a difference in some of the glyphs.
            same = std::equal(s->clusters.begin(), s->clusters.end(), clusters);
        }
        for (UINT i = 0; i < count; i++) {
            bool hidden = glyph_properties && glyph_properties[i] & 0x40;
            double a = hidden ? 0 : same && s->glyphs[i] == glyphs[i] ? double(s->advances[i]) : f->advance(glyphs[i], sideways);
            advances[i] = float(a * scale);
            if (pixel > 0) advances[i] = float(round(a * scale / pixel) * pixel);
            offsets[i] = same ? DWRITE_GLYPH_OFFSET{ float(double(s->offsets[i].advanceOffset) * scale), float(double(s->offsets[i].ascenderOffset) * scale) } : DWRITE_GLYPH_OFFSET{ 0, 0 };
        }
        return S_OK;
    }
    HRESULT GetGlyphPlacements(const WCHAR *text, const uint16_t *clusters, uint16_t *, UINT length, const uint16_t *glyphs, const uint16_t *glyph_properties, UINT count, IDWriteFontFace *face, float em, BOOL sideways, BOOL left, const DWRITE_SCRIPT_ANALYSIS *, const WCHAR *locale,
        mbi::in<const void *, mbi::times(16)> features, const UINT *lengths, UINT ranges, float *advances, DWRITE_GLYPH_OFFSET *offsets) override {
        Ref<FontFace> f = own<FontFace>(face);
        if (!f || !(em >= 0)) return E_INVALIDARG;
        return place(text, clusters, length, glyphs, glyph_properties, count, face, sideways, left, locale, features, lengths, ranges, double(em) / f->font->units, 0, advances, offsets);
    }
    HRESULT GetGdiCompatibleGlyphPlacements(const WCHAR *text, const uint16_t *clusters, uint16_t *, UINT length, const uint16_t *glyphs, const uint16_t *glyph_properties, UINT count, IDWriteFontFace *face, float em, float pixels, const DWRITE_MATRIX *m, BOOL, BOOL sideways, BOOL left,
        const DWRITE_SCRIPT_ANALYSIS *, const WCHAR *locale, mbi::in<const void *, mbi::times(19)> features, const UINT *lengths, UINT ranges, float *advances, DWRITE_GLYPH_OFFSET *offsets) override {
        Ref<FontFace> f = own<FontFace>(face);
        if (!f || !(em >= 0) || !(pixels > 0)) return E_INVALIDARG;
        double pixel = 1 / (double(pixels) * (m && m->m11 != 0 ? fabs(double(m->m11)) : 1));
        return place(text, clusters, length, glyphs, glyph_properties, count, face, sideways, left, locale, features, lengths, ranges, double(em) / f->font->units, pixel, advances, offsets);
    }

    HRESULT ApplyCharacterSpacing(float leading, float trailing, float least, UINT length, UINT count, const uint16_t *clusters, const float *advances, const DWRITE_GLYPH_OFFSET *offsets, const uint16_t *, float *new_advances, DWRITE_GLYPH_OFFSET *new_offsets) override {
        if (!clusters || !advances || !offsets || !new_advances || !new_offsets || least < 0) return E_INVALIDARG;
        if (new_advances != advances) std::copy_n(advances, count, new_advances);
        if (new_offsets != offsets) std::copy_n(offsets, count, new_offsets);
        for (UINT i = 0; i < length;) {
            UINT e = i + 1;
            while (e < length && clusters[e] == clusters[i]) e++;
            UINT from = clusters[i], to = e < length ? clusters[e] : count;
            if (from >= to || to > count) { i = e; continue; }
            double sum = 0;
            for (UINT g = from; g < to; g++) sum += double(new_advances[g]);
            double before = double(leading), after = double(trailing);
            if (sum + before + after < double(least)) { double short_of = double(least) - (sum + before + after); if (leading < 0 && trailing < 0) { before += short_of / 2; after += short_of / 2; } else if (leading < 0) before += short_of; else after += short_of; }
            for (UINT g = from; g < to; g++) new_offsets[g].advanceOffset += g == from ? float(before) : 0;
            new_advances[from] += float(before);
            for (UINT g = from + 1; g < to; g++) if (new_advances[g] == 0 && offsets[g].advanceOffset != 0) new_offsets[g].advanceOffset += 0;
            new_advances[to - 1] += float(after);
            i = e;
        }
        return S_OK;
    }
    HRESULT GetBaseline(IDWriteFontFace *face, UINT baseline, BOOL vertical, BOOL simulate, DWRITE_SCRIPT_ANALYSIS, const WCHAR *, int32_t *at, BOOL *exists) override {
        if (!face || !at || !exists || baseline > 8) return E_INVALIDARG;
        DWRITE_FONT_METRICS m{};
        face->GetMetrics(&m);
        *exists = baseline <= 1 || simulate;
        int up = m.ascent, down = m.descent, em = m.designUnitsPerEm, middle = (up - down) / 2;
        int values[] = { vertical ? middle : 0, 0, middle, m.xHeight / 2, m.capHeight, middle - em / 2, middle + em / 2, -down, up };
        *at = *exists ? values[baseline] : 0;
        return S_OK;
    }
    HRESULT AnalyzeVerticalGlyphOrientation(IDWriteTextAnalysisSource1 *source, UINT at, UINT length, IDWriteTextAnalysisSink1 *sink) override {
        SourceText t;
        if (!sink) return E_INVALIDARG;
        if (HRESULT r = t.read(source, at, length); r < 0) return r;
        auto levels = levels_of(t.text.data(), t.text.size(), source->GetParagraphReadingDirection() == 1);
        std::vector<uint32_t> v;
        for (size_t i = 0; i < t.text.size(); i++) {
            UINT n = 0, how = 0;
            uint8_t l = 0;
            if (HRESULT r = source->GetVerticalGlyphOrientation(at + UINT(i), &n, &how, &l); r < 0) return r;
            for (size_t e = std::min(t.text.size(), i + std::max(n, 1u)), units; i < e; i += units) {
                bool up = upright(code_at(t.text.data(), i, t.text.size(), &units)) || how == 1;
                for (size_t k = 0; k < units; k++) v.push_back(levels[i] | (up ? 0x100u : 0u));
            }
            i--;
        }
        return runs(v, at, [&](UINT from, UINT n, size_t i) { return sink->SetGlyphOrientation(from, n, v[i] & 0x100 ? 0 : 1, uint8_t(v[i]), v[i] & 0x100 ? 1 : 0, v[i] & 1); });
    }
    static DWRITE_MATRIX turned(UINT angle, bool sideways) {
        static const DWRITE_MATRIX quarters[] = { { 1, 0, 0, 1, 0, 0 }, { 0, 1, -1, 0, 0, 0 }, { -1, 0, 0, -1, 0, 0 }, { 0, -1, 1, 0, 0, 0 } };
        return quarters[(angle + (sideways ? 1 : 0)) & 3];
    }
    HRESULT GetGlyphOrientationTransform(UINT angle, BOOL sideways, DWRITE_MATRIX *out) override {
        if (!out || angle > 3) return E_INVALIDARG;
        *out = turned(angle, sideways);
        return S_OK;
    }
    HRESULT GetGlyphOrientationTransform_1(UINT angle, BOOL sideways, float x, float y, DWRITE_MATRIX *out) override {
        if (!out || angle > 3) return E_INVALIDARG;
        DWRITE_MATRIX m = turned(angle, sideways);
        m.dx = x - (x * m.m11 + y * m.m21);
        m.dy = y - (x * m.m12 + y * m.m22);
        *out = m;
        return S_OK;
    }
    HRESULT GetScriptProperties(DWRITE_SCRIPT_ANALYSIS script, DWRITE_SCRIPT_PROPERTIES *out) override {
        if (!out) return E_INVALIDARG;
        *out = {};
        const char *iso = script_code(script.script, out->isoScriptNumber);
        out->isoScriptCode = UINT(uint8_t(iso[0])) | UINT(uint8_t(iso[1])) << 8 | UINT(uint8_t(iso[2])) << 16 | UINT(uint8_t(iso[3])) << 24;
        UINT n = out->isoScriptNumber;
        out->clusterLookahead = 1;
        bool simple = script_simple(script.script), arabic = n == 160 || n == 135, han = n == 500 || n == 410 || n == 411 || n == 285 || n == 460;
        out->justificationCharacter = arabic ? 0x640 : ' ';
        // isCursiveWriting, isBlockWriting, isDiscreteWriting, isConnectedWriting and what comes before them.
        out->flags = (n == 352 || n == 356 || n == 355 || n == 350 || han ? 1u : 0u) | (!arabic && !simple ? 2u : 0u) | (han ? 4u : 0u) | (simple || han ? 8u : 0u) | (arabic ? 0x10u : 0u) | (han ? 0x20u : 0u) | (!arabic ? 0x40u : 0u) | (n >= 310 && n <= 330 ? 0x80u : 0u);
        return S_OK;
    }
    HRESULT GetTextComplexity(const WCHAR *text, UINT length, IDWriteFontFace *face, BOOL *simple, UINT *read, uint16_t *glyphs) override {
        if (!simple || !read || !face || (length && !text)) return E_INVALIDARG;
        *simple = 0;
        *read = 0;
        if (!length) return S_OK;
        auto scripts = scripts_of(text, length);
        auto easy = [&](UINT i) { return text[i] < 0x300 ? !unseen(text[i]) || white(text[i]) : script_simple(scripts[i]) && text[i] < 0xD800 && !unseen(text[i]) && !(text[i] < 0x370) && !(text[i] >= 0x483 && text[i] <= 0x489) && !(text[i] >= 0x3099 && text[i] <= 0x309C); };
        bool first = easy(0);
        UINT e = 1;
        while (e < length && easy(e) == first) e++;
        // A character goes with the marks that follow it.
        if (first && e < length && e > 1 && scripts_of(text + e, 1)[0] == 0 && !white(text[e])) e--;
        *simple = first;
        *read = e;
        if (glyphs && first) {
            std::vector<UINT> codes(text, text + e);
            if (HRESULT r = face->GetGlyphIndices(codes.data(), e, glyphs); r < 0) return r;
            // Where the font joins letters by itself, their glyphs aren't those of the letters.
            if (Ref<FontFace> f = own<FontFace>(face)) {
                auto s = shape(ask(f.get(), text, e, false, false, nullptr, nullptr, nullptr, 0));
                if (s->glyphs.size() != e || !std::equal(s->glyphs.begin(), s->glyphs.end(), glyphs)) *simple = 0;
            }
        }
        return S_OK;
    }
    HRESULT GetJustificationOpportunities(IDWriteFontFace *, float em, DWRITE_SCRIPT_ANALYSIS script, UINT length, UINT count, const WCHAR *text, const uint16_t *clusters, const uint16_t *, DWRITE_JUSTIFICATION_OPPORTUNITY *out) override {
        if (!text || !clusters || !out) return E_INVALIDARG;
        std::fill_n(out, count, DWRITE_JUSTIFICATION_OPPORTUNITY{ 0, 0, 0, 0 });
        UINT n;
        script_code(script.script, n);
        bool block = n == 500 || n == 410 || n == 411 || n == 285;
        for (UINT i = 0; i < length; i++) {
            if (clusters[i] >= count || (i && clusters[i] == clusters[i - 1])) continue;
            UINT end = i + 1;
            while (end < length && clusters[end] == clusters[i]) end++;
            UINT last = (end < length ? clusters[end] : count) - 1;
            // Wide between words first, then between letters.
            if (white(text[i])) out[last] = { 0, INFINITY, em / 6, 2u | 2u << 8 | 1u << 16 | 1u << 17 | 1u << 19 };
            else out[last] = { 0, block ? INFINITY : em / 4, 0, (block ? 2u : 1u) | 1u << 8 | (block ? 1u << 16 : 0u) | 1u << 19 };
        }
        return S_OK;
    }
    HRESULT JustifyGlyphAdvances(float width, UINT count, const DWRITE_JUSTIFICATION_OPPORTUNITY *o, const float *advances, const DWRITE_GLYPH_OFFSET *offsets, float *new_advances, DWRITE_GLYPH_OFFSET *new_offsets) override {
        if (!o || !advances || !offsets || !new_advances || !new_offsets) return E_INVALIDARG;
        if (new_advances != advances) std::copy_n(advances, count, new_advances);
        if (new_offsets != offsets) std::copy_n(offsets, count, new_offsets);
        double sum = 0;
        for (UINT i = 0; i < count; i++) sum += double(advances[i]);
        double left = double(width) - sum;
        bool wider = left > 0;
        for (UINT priority = 255; priority > 0 && fabs(left) > 1e-3; priority--) {
            auto fits = [&](UINT i) { return (wider ? o[i].flags & 255 : o[i].flags >> 8 & 255) == priority; };
            std::vector<UINT> who;
            for (UINT i = 0; i < count; i++) if (fits(i) && (wider ? o[i].expansionMaximum : o[i].compressionMaximum) > 0) who.push_back(i);
            while (!who.empty() && fabs(left) > 1e-3) {
                double each = left / double(who.size());
                std::vector<UINT> more;
                for (UINT i : who) {
                    double done = double(new_advances[i]) - double(advances[i]), most = wider ? double(o[i].expansionMaximum) : -double(o[i].compressionMaximum);
                    double by = wider ? std::min(each, most - done) : std::max(each, most - done);
                    new_advances[i] += float(by);
                    left -= by;
                    if (fabs(by - each) < 1e-6) more.push_back(i);
                }
                if (more.size() == who.size()) break;
                who = more;
            }
        }
        return S_OK;
    }
    HRESULT GetJustifiedGlyphs(IDWriteFontFace *, float, DWRITE_SCRIPT_ANALYSIS, UINT length, UINT count, UINT room, const uint16_t *clusters, const uint16_t *glyphs, const float *, const float *new_advances, const DWRITE_GLYPH_OFFSET *new_offsets, const uint16_t *, UINT *actual,
        uint16_t *out_clusters, uint16_t *out_glyphs, float *out_advances, DWRITE_GLYPH_OFFSET *out_offsets) override {
        if (!actual || !glyphs || !new_advances || !new_offsets || !out_glyphs || !out_advances || !out_offsets) return E_INVALIDARG;
        *actual = count;
        if (room < count) return DWRITE_E_INSUFFICIENT_BUFFER;
        if (clusters && out_clusters) std::copy_n(clusters, length, out_clusters);
        std::copy_n(glyphs, count, out_glyphs);
        std::copy_n(new_advances, count, out_advances);
        std::copy_n(new_offsets, count, out_offsets);
        return S_OK;
    }
    HRESULT GetTypographicFeatures(IDWriteFontFace *face, DWRITE_SCRIPT_ANALYSIS, const WCHAR *, UINT room, UINT *actual, UINT *tags) override {
        Ref<FontFace> f = own<FontFace>(face);
        if (!f || !actual || (room && !tags)) return E_INVALIDARG;
        auto all = features_of(*f->font);
        *actual = UINT(all.size());
        if (room < all.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        std::copy(all.begin(), all.end(), tags);
        return S_OK;
    }
    HRESULT CheckTypographicFeature(IDWriteFontFace *face, DWRITE_SCRIPT_ANALYSIS, const WCHAR *, UINT feature, UINT count, const uint16_t *glyphs, uint8_t *applies) override {
        Ref<FontFace> f = own<FontFace>(face);
        if (!f || (count && (!glyphs || !applies))) return E_INVALIDARG;
        for (UINT i = 0; i < count; i++) applies[i] = substitute(*f->font, CFSwapInt32(feature), glyphs[i]) != glyphs[i];
        return S_OK;
    }
};
IDWriteTextAnalyzer2 *new_analyzer() { return new Analyzer; }

// Fallback.

static EntryPtr entry_for(CTFontRef f) {
    FontPtr p = FontData::of(f);
    if (!p) return nullptr;
    auto e = std::make_shared<Entry>();
    e->descriptor = CTFontCopyFontDescriptor(p->font);
    return e;
}
// The Mac's choice of a font for a character that another font hasn't.
static EntryPtr other_font(FontPtr base, const WCHAR *text, size_t units, UINT code, const std::u16string &locale) {
    static std::mutex lock;
    static std::map<std::tuple<FontData *, UINT, std::u16string>, std::pair<FontPtr, EntryPtr>> known;
    std::lock_guard hold(lock);
    if (known.size() > 0x10000) known.clear();
    auto &place = known[{ base.get(), code, locale }];
    if (place.first) return place.second;
    CF<CTFontRef> f = CTFontCreateForStringWithLanguage(base->font, cf_text(text, units), CFRangeMake(0, CFIndex(units)), locale.empty() ? nullptr : cf_text(locale).get());
    place.first = base;
    if (!f) return nullptr;
    CF<CFStringRef> name = CTFontCopyPostScriptName(f);
    if (text_of(name).find(u"LastResort") != std::u16string::npos) return nullptr;
    EntryPtr e = entry_for(f);
    if (e && e->font() && e->font()->has(code)) place.second = e;
    return place.second;
}
// Whether a font can take a character that goes with the one before it.
static bool follows(UINT c) { return unseen(c) || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x1F3FB && c <= 0x1F3FF) || (c >= 0x300 && c <= 0x36F) || (c >= 0xE0100 && c <= 0xE01EF) || (c >= 0xE0020 && c <= 0xE007F); }
struct FallbackRule { std::vector<DWRITE_UNICODE_RANGE> ranges; std::vector<std::u16string> families; FamiliesPtr collection; std::u16string locale, base; float scale; };
static Mapped map_with(const std::vector<FallbackRule> *rules, bool system, const WCHAR *text, size_t count, const std::u16string &locale, FamiliesPtr families, const WCHAR *family, UINT weight, UINT stretch, UINT style) {
    FamilyPtr first;
    if (family && *family) first = families ? families->find(family) : nullptr;
    if (!first && family && *family && families == Families::system()) first = system_family(family);
    EntryPtr base = first ? first->match(weight, stretch, style) : nullptr;
    FamilyPtr usual = usual_family();
    EntryPtr plain = base ? base : usual ? usual->match(weight, stretch, style) : nullptr;
    struct Choice { EntryPtr e; float scale; };
    auto choose = [&](size_t i, UINT code, size_t units) -> Choice {
        if (base && base->font()->has(code)) return { base, 1 };
        if (rules) for (auto &r : *rules) {
            if (std::none_of(r.ranges.begin(), r.ranges.end(), [&](auto &x) { return code >= x.first && code <= x.last; })) continue;
            if (!r.locale.empty() && !locale.starts_with(r.locale)) continue;
            if (!r.base.empty() && !(family && same_text(family, r.base.c_str()))) continue;
            for (auto &n : r.families) {
                FamilyPtr f = r.collection ? r.collection->find(n.c_str()) : families ? families->find(n.c_str()) : nullptr;
                if (!f) f = system_family(n.c_str());
                EntryPtr e = f ? f->match(weight, stretch, style) : nullptr;
                if (e && e->font()->has(code)) return { e, r.scale };
            }
        }
        if (!system || !plain) return { nullptr, 1 };
        if (plain->font()->has(code)) return { plain, 1 };
        return { other_font(plain->font(), text + i, units, code, locale), 1 };
    };
    Mapped out = { 0, nullptr, 1 };
    bool any = false;
    for (size_t i = 0, units; i < count; i += units) {
        UINT c = code_at(text, i, count, &units);
        bool goes = follows(c) || white(c);
        if (goes && (any || i + units < count)) {
            // Emoji's marks say which of two looks a character has.
            if (c == 0xFE0F || !any || goes) { out.count = i + units; continue; }
        }
        // A variation mark after a character asks for its picture.
        size_t after = i + units;
        Choice now;
        if (after < count && text[after] == 0xFE0F && system) { FamilyPtr f = Families::system()->find(u"Apple Color Emoji"); EntryPtr e = f ? f->match(400, 5, 0) : nullptr; now = e && e->font()->has(c) ? Choice{ e, 1 } : choose(i, c, units); }
        else now = choose(i, c, units);
        if (!any) { out.entry = now.e; out.scale = now.scale; any = true; }
        else if (!(now.e == out.entry || (now.e && out.entry && now.e->same(*out.entry)))) break;
        out.count = after;
    }
    if (!any) out.entry = plain;
    return out;
}
class Fallback final : public Object<IDWriteFontFallback1> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A08");
    std::vector<FallbackRule> rules;
    bool system;
    Fallback(std::vector<FallbackRule> r, bool system) : rules(std::move(r)), system(system) {}
    void *other(const GUID &g) override { return g == id ? this : nullptr; }
    HRESULT map(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteFontCollection *base, const WCHAR *family, UINT weight, UINT stretch, UINT style, Mapped &m) {
        SourceText t;
        if (HRESULT r = t.read(source, at, length); r < 0) return r;
        FamiliesPtr f = families_of(base);
        m = map_with(&rules, system, t.text.data(), t.text.size(), t.locale, f, family, weight, stretch, style);
        if (!m.count) m.count = length;
        return S_OK;
    }
    HRESULT MapCharacters(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteFontCollection *base, const WCHAR *family, UINT weight, UINT style, UINT stretch, UINT *mapped, IDWriteFont **out, float *scale) override {
        if (!source || !mapped || !out || !scale) return E_INVALIDARG;
        *mapped = 0;
        *out = nullptr;
        *scale = 1;
        if (!length) return S_OK;
        Mapped m;
        if (HRESULT r = map(source, at, length, base, family, weight, stretch, style, m); r < 0) return r;
        *mapped = UINT(m.count);
        *scale = m.scale;
        if (!m.entry) return S_OK;
        FamiliesPtr all = Families::system();
        Locales names = m.entry->family_names();
        FamilyPtr f = names.empty() ? nullptr : all->find(names[0].second.c_str());
        if (!f) { all = Families::of({ m.entry }); f = all->list.empty() ? usual_family() : all->list[0]; }
        return new_font(m.entry, all, f, out);
    }
    HRESULT MapCharacters_1(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteFontCollection *base, const WCHAR *family, const DWRITE_FONT_AXIS_VALUE *axes, UINT count, UINT *mapped, float *scale, IDWriteFontFace5 **out) override {
        if (!source || !mapped || !out || !scale || (count && !axes)) return E_INVALIDARG;
        *mapped = 0;
        *out = nullptr;
        *scale = 1;
        UINT weight = 400, style = 0;
        for (UINT i = 0; i < count; i++) {
            if (axes[i].axisTag == CFSwapInt32(tag("wght"))) weight = UINT(std::clamp(axes[i].value, 1.f, 999.f));
            if (axes[i].axisTag == CFSwapInt32(tag("ital")) && axes[i].value > 0) style = 2;
            if (axes[i].axisTag == CFSwapInt32(tag("slnt")) && axes[i].value != 0 && !style) style = 1;
        }
        if (!length) return S_OK;
        Mapped m;
        if (HRESULT r = map(source, at, length, base, family, weight, 5, style, m); r < 0) return r;
        *mapped = UINT(m.count);
        *scale = m.scale;
        if (m.entry && m.entry->font()) *out = new FontFace(m.entry);
        return S_OK;
    }
};
Mapped map_text(IDWriteFontFallback *by, const WCHAR *text, size_t count, const std::u16string &locale, FamiliesPtr families, const WCHAR *family, UINT weight, UINT stretch, UINT style) {
    Ref<Fallback> f = own<Fallback>(by);
    if (by && !f) MISSING("IDWriteTextFormat1::SetFontFallback with an object of the program's own");
    return map_with(f ? &f->rules : nullptr, !f || f->system, text, count, locale, families, family, weight, stretch, style);
}
IDWriteFontFallback1 *system_fallback() { return new Fallback({}, true); }

class FallbackBuilder final : public Object<IDWriteFontFallbackBuilder> {
    std::vector<FallbackRule> rules;
    bool system = false;
public:
    HRESULT AddMapping(const DWRITE_UNICODE_RANGE *ranges, UINT range_count, mbi::in<const WCHAR *, mbi::times(4)> families, UINT family_count, IDWriteFontCollection *collection, const WCHAR *locale, const WCHAR *base, float scale) override {
        if (!ranges || !range_count || !families || !family_count) return E_INVALIDARG;
        FallbackRule r;
        r.ranges.assign(ranges, ranges + range_count);
        for (UINT i = 0; i < family_count; i++) if (families[i]) r.families.push_back(families[i]);
        if (collection) r.collection = families_of(collection);
        if (locale) r.locale = locale;
        if (base) r.base = base;
        r.scale = scale;
        rules.push_back(std::move(r));
        return S_OK;
    }
    HRESULT AddMappings(IDWriteFontFallback *o) override {
        Ref<Fallback> f = own<Fallback>(o);
        if (!f) return E_INVALIDARG;
        rules.insert(rules.end(), f->rules.begin(), f->rules.end());
        system |= f->system;
        return S_OK;
    }
    HRESULT CreateFontFallback(IDWriteFontFallback **out) override {
        if (!out) return E_INVALIDARG;
        *out = new Fallback(rules, system);
        return S_OK;
    }
};
IDWriteFontFallbackBuilder *new_fallback_builder() { return new FallbackBuilder; }

} // namespace dw
