// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll's text formats and layouts. A layout has its text in items, each of one font and one direction, and those
// in clusters, which are the least that a line can end after. Lines are made of clusters. All of it is done along the
// line (u) and across the lines (v); for vertical text those are turned at the end.
#include "dwtext.hpp"
#include <algorithm>
#include <cmath>

namespace dw {

constexpr HRESULT DWRITE_E_FLOWDIRECTIONCONFLICTS = hr(0x8898500B);

template <class Base> class FormatOf : public Object<Base> {
public:
    FormatData d;
    virtual void changed(bool text) = 0;                // whether the text itself must be looked at again
    template <class T> HRESULT set(T &to, T v, bool ok, bool text = false) { if (!ok) return E_INVALIDARG; if (!(to == v)) { to = v; changed(text); } return S_OK; }
    HRESULT SetTextAlignment(UINT v) override { return set(d.text, v, v <= 3); }
    HRESULT SetParagraphAlignment(UINT v) override { return set(d.paragraph, v, v <= 2); }
    HRESULT SetWordWrapping(UINT v) override { return set(d.wrapping, v, v <= 4); }
    HRESULT SetReadingDirection(UINT v) override { return set(d.reading, v, v <= 3, true); }
    HRESULT SetFlowDirection(UINT v) override { return set(d.flow, v, v <= 3, true); }
    HRESULT SetIncrementalTabStop(float v) override { return set(d.tab, v, v > 0); }
    HRESULT SetTrimming(const DWRITE_TRIMMING *how, IDWriteInlineObject *sign) override {
        if (!how || how->granularity > 2) return E_INVALIDARG;
        d.trimming = *how;
        d.sign = Ref<IDWriteInlineObject>::share(sign);
        changed(false);
        return S_OK;
    }
    HRESULT SetLineSpacing(UINT method, float spacing, float baseline) override {
        if (method > 2 || !(spacing >= 0)) return E_INVALIDARG;
        d.spacing.method = method;
        d.spacing.height = spacing;
        d.spacing.baseline = baseline;
        changed(false);
        return S_OK;
    }
    HRESULT set_spacing(const DWRITE_LINE_SPACING *s) {
        if (!s || s->method > 2 || !(s->height >= 0) || !(s->leadingBefore >= 0 && s->leadingBefore <= 1) || s->fontLineGapUsage > 2) return E_INVALIDARG;
        d.spacing = *s;
        changed(false);
        return S_OK;
    }
    UINT GetTextAlignment() override { return d.text; }
    UINT GetParagraphAlignment() override { return d.paragraph; }
    UINT GetWordWrapping() override { return d.wrapping; }
    UINT GetReadingDirection() override { return d.reading; }
    UINT GetFlowDirection() override { return d.flow; }
    float GetIncrementalTabStop() override { return d.tab; }
    HRESULT GetTrimming(DWRITE_TRIMMING *how, IDWriteInlineObject **sign) override {
        if (!how || !sign) return E_INVALIDARG;
        *how = d.trimming;
        *sign = Ref(d.sign).give();
        return S_OK;
    }
    HRESULT GetLineSpacing(UINT *method, float *spacing, float *baseline) override {
        if (!method || !spacing || !baseline) return E_INVALIDARG;
        *method = d.spacing.method;
        *spacing = d.spacing.height;
        *baseline = d.spacing.baseline;
        return S_OK;
    }
    HRESULT GetFontCollection(IDWriteFontCollection **out) override {
        if (!out) return E_INVALIDARG;
        *out = Ref(d.collection).give();
        return S_OK;
    }
    static HRESULT put(const std::u16string &t, WCHAR *to, UINT room) {
        if (!to) return E_INVALIDARG;
        if (room <= t.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        memcpy(to, t.c_str(), 2 * (t.size() + 1));
        return S_OK;
    }
    UINT GetFontFamilyNameLength() override { return UINT(d.family.size()); }
    HRESULT GetFontFamilyName(WCHAR *to, UINT room) override { return put(d.family, to, room); }
    UINT GetFontWeight() override { return d.weight; }
    UINT GetFontStyle() override { return d.style; }
    UINT GetFontStretch() override { return d.stretch; }
    float GetFontSize() override { return d.size; }
    UINT GetLocaleNameLength() override { return UINT(d.locale.size()); }
    HRESULT GetLocaleName(WCHAR *to, UINT room) override { return put(d.locale, to, room); }
    // Of the later formats and layouts, which have them under the same names.
    HRESULT orientation(UINT v) { return set(d.orientation, v, v <= 1, true); }
    HRESULT fallback(IDWriteFontFallback *f) { d.fallback = Ref<IDWriteFontFallback>::share(f); changed(true); return S_OK; }
};

class TextFormat final : public FormatOf<IDWriteTextFormat3> {
public:
    explicit TextFormat(FormatData data) { d = std::move(data); if (!(d.tab > 0)) d.tab = 4 * d.size; }
    void *other(const GUID &g) override { no_interface("IDWriteTextFormat", g); return nullptr; }
    void changed(bool) override {}
    HRESULT SetVerticalGlyphOrientation(UINT v) override { return orientation(v); }
    UINT GetVerticalGlyphOrientation() override { return d.orientation; }
    HRESULT SetLastLineWrapping(BOOL v) override { d.last_wrapping = v != 0; return S_OK; }
    BOOL GetLastLineWrapping() override { return d.last_wrapping; }
    HRESULT SetOpticalAlignment(UINT v) override { return set(d.optical, v, v <= 1); }
    UINT GetOpticalAlignment() override { return d.optical; }
    HRESULT SetFontFallback(IDWriteFontFallback *f) override { return fallback(f); }
    HRESULT GetFontFallback(IDWriteFontFallback **out) override { if (!out) return E_INVALIDARG; *out = Ref(d.fallback).give(); return S_OK; }
    HRESULT SetLineSpacing_1(const DWRITE_LINE_SPACING *s) override { return set_spacing(s); }
    HRESULT GetLineSpacing_1(DWRITE_LINE_SPACING *s) override { if (!s) return E_INVALIDARG; *s = d.spacing; return S_OK; }
    HRESULT SetFontAxisValues(const DWRITE_FONT_AXIS_VALUE *v, UINT n) override { if (n && !v) return E_INVALIDARG; d.axes.assign(v, v + n); return S_OK; }
    UINT GetFontAxisValueCount() override { return UINT(d.axes.size()); }
    HRESULT GetFontAxisValues(DWRITE_FONT_AXIS_VALUE *v, UINT n) override { if (n && !v) return E_INVALIDARG; if (n < d.axes.size()) return DWRITE_E_INSUFFICIENT_BUFFER; std::copy(d.axes.begin(), d.axes.end(), v); return S_OK; }
    UINT GetAutomaticFontAxes() override { return d.automatic; }
    HRESULT SetAutomaticFontAxes(UINT v) override { if (v > 1) return E_INVALIDARG; d.automatic = v; return S_OK; }
};
IDWriteTextFormat3 *new_format(FormatData d) { return new TextFormat(std::move(d)); }

// What a format says, asked through its interface, as it can be a layout or a program's own.
bool format_data(IDWriteTextFormat *f, FormatData &d) {
    if (!f) return false;
    IDWriteFontCollection *c = nullptr;
    if (f->GetFontCollection(&c) >= 0) d.collection = Ref<IDWriteFontCollection>(c);
    d.family.resize(f->GetFontFamilyNameLength() + 1);
    f->GetFontFamilyName(d.family.data(), UINT(d.family.size()));
    d.family.pop_back();
    d.locale.resize(f->GetLocaleNameLength() + 1);
    f->GetLocaleName(d.locale.data(), UINT(d.locale.size()));
    d.locale.pop_back();
    d.weight = f->GetFontWeight();
    d.style = f->GetFontStyle();
    d.stretch = f->GetFontStretch();
    d.size = f->GetFontSize();
    d.text = f->GetTextAlignment();
    d.paragraph = f->GetParagraphAlignment();
    d.wrapping = f->GetWordWrapping();
    d.reading = f->GetReadingDirection();
    d.flow = f->GetFlowDirection();
    d.tab = f->GetIncrementalTabStop();
    IDWriteInlineObject *sign = nullptr;
    if (f->GetTrimming(&d.trimming, &sign) >= 0) d.sign = Ref<IDWriteInlineObject>(sign);
    f->GetLineSpacing(&d.spacing.method, &d.spacing.height, &d.spacing.baseline);
    void *p = nullptr;
    if (f->QueryInterface(mbi::iid<IDWriteTextFormat1>, { &p }) >= 0 && p) {
        Ref<IDWriteTextFormat1> one(static_cast<IDWriteTextFormat1 *>(p));
        d.orientation = one->GetVerticalGlyphOrientation();
        d.last_wrapping = one->GetLastLineWrapping();
        d.optical = one->GetOpticalAlignment();
        IDWriteFontFallback *b = nullptr;
        if (one->GetFontFallback(&b) >= 0) d.fallback = Ref<IDWriteFontFallback>(b);
    }
    p = nullptr;
    if (f->QueryInterface(mbi::iid<IDWriteTextFormat3>, { &p }) >= 0 && p) {
        Ref<IDWriteTextFormat3> three(static_cast<IDWriteTextFormat3 *>(p));
        three->GetLineSpacing_1(&d.spacing);
        d.axes.resize(three->GetFontAxisValueCount());
        three->GetFontAxisValues(d.axes.data(), UINT(d.axes.size()));
        d.automatic = three->GetAutomaticFontAxes();
    }
    return true;
}

// What a range of the text is like.
struct Look {
    Ref<IDWriteFontCollection> collection;
    std::u16string family, locale;
    UINT weight = 400, style = 0, stretch = 5;
    float size = 12;
    BOOL underline = 0, strike = 0, kerning = 1;
    Ref<IUnknown> effect;
    Ref<IDWriteInlineObject> object;
    Ref<IDWriteTypography> typography;
    float lead = 0, trail = 0, least = 0;
    std::vector<DWRITE_FONT_AXIS_VALUE> axes;
};
static bool alike(const std::vector<DWRITE_FONT_AXIS_VALUE> &a, const std::vector<DWRITE_FONT_AXIS_VALUE> &b) { return a.size() == b.size() && !memcmp(a.data(), b.data(), a.size() * sizeof(DWRITE_FONT_AXIS_VALUE)); }

class TextLayout final : public FormatOf<IDWriteTextLayout4> {
    std::u16string text;
    float width, height;
    GdiLike gdi;
    std::map<UINT, Look> looks;                         // by where each begins; the last goes on without an end
    bool stale_text = true, stale_lines = true;

    struct Item {
        UINT at, count;
        const Look *look;
        uint8_t level;
        enum Kind { Text, Object, Newline, Tab, Hidden } kind;
        EntryPtr entry;
        Ref<FontFace> face;
        double size = 0, scale = 0;                     // of the font, and from its units
        bool sideways = false;
        std::shared_ptr<const Shape> glyphs;
        DWRITE_INLINE_OBJECT_METRICS box{};
    };
    struct Cluster { UINT at, count, item, glyph, glyph_end; double width; bool white, newline, hyphen, can_break, must_break; double lead = 0, trail = 0; };
    struct Piece { enum Kind { Run, Object, Sign } kind; UINT item, from, to; double u, width; uint8_t level; };
    struct Line { UINT from, to; double width, full, height, baseline, u, v; bool trimmed; double sign_at; std::vector<Piece> pieces; UINT white, newline, text_at, text_count; uint8_t depth; };
    struct Place { double u, width; UINT line; bool trimmed; };
    std::vector<Item> items;
    std::vector<Cluster> clusters;
    std::vector<Line> lines;
    std::vector<Place> places;
    DWRITE_TEXT_METRICS1 metrics{};
    double sign_width = 0, sign_baseline = 0;

    bool vertical() const { return d.reading >= 2; }
    bool leftward() const { return d.reading == 1 || d.reading == 3; }
    double along() const { return double(vertical() ? height : width); }
    double across() const { return double(vertical() ? width : height); }

    void changed(bool t) override { stale_lines = true; stale_text |= t; }

    // Ranges.
    template <class F> HRESULT alter(DWRITE_TEXT_RANGE r, F change, bool t = true) {
        if (!r.length) return S_OK;
        uint64_t end = std::min<uint64_t>(uint64_t(r.startPosition) + r.length, ~0u);
        auto split = [&](UINT at) { auto i = std::prev(looks.upper_bound(at)); if (i->first != at) looks.emplace(at, i->second); };
        split(r.startPosition);
        if (end < ~0u) split(UINT(end));
        for (auto i = looks.find(r.startPosition); i != looks.end() && i->first < end; ++i) change(i->second);
        changed(t);
        return S_OK;
    }
    // The look at a position, and how far what `same` compares goes on in both directions.
    template <class F> const Look &look(UINT at, DWRITE_TEXT_RANGE *range, F same) const {
        auto i = std::prev(looks.upper_bound(at));
        if (range) {
            auto a = i, b = std::next(i);
            while (a != looks.begin() && same(std::prev(a)->second, i->second)) --a;
            while (b != looks.end() && same(b->second, i->second)) ++b;
            range->startPosition = a->first;
            range->length = (b == looks.end() ? ~0u : b->first) - a->first;
        }
        return i->second;
    }

    EntryPtr font_of(const Look &l) const {
        FamiliesPtr all = families_of(l.collection.get());
        FamilyPtr f = all ? all->find(l.family.c_str()) : nullptr;
        if (!f) f = system_family(l.family.c_str());
        if (!f) f = usual_family();
        return f ? f->match(l.weight, l.stretch, l.style) : nullptr;
    }

    void analyze() {
        if (!stale_text) return;
        stale_text = false;
        stale_lines = true;
        items.clear();
        clusters.clear();
        size_t n = text.size();
        const WCHAR *t = text.data();
        auto levels = levels_of(t, n, leftward());
        auto scripts = scripts_of(t, n);
        auto breaks = breaks_of(t, n, d.locale);
        for (size_t i = 0; i < n;) {
            auto at = std::prev(looks.upper_bound(UINT(i)));
            const Look &l = at->second;
            size_t end = std::next(at) == looks.end() ? n : std::min<size_t>(n, std::next(at)->first);
            Item item{ UINT(i), 0, &l, levels[i], Item::Text, nullptr, {}, double(l.size), 0, false, nullptr, {} };
            if (l.object) {
                // The whole of the range is the object, also where it goes over several looks.
                for (auto next = std::next(at); end < n && next != looks.end() && next->second.object.get() == l.object.get(); ++next) end = std::next(next) == looks.end() ? n : std::min<size_t>(n, std::next(next)->first);
                item.kind = Item::Object;
                item.count = UINT(end - i);
                l.object->GetMetrics(&item.box);
                UINT before = 0, after = 0;
                l.object->GetBreakConditions(&before, &after);
                auto joined = [](UINT a, UINT b) { return a == MUST_BREAK || b == MUST_BREAK ? MUST_BREAK : a == MAY_NOT_BREAK || b == MAY_NOT_BREAK ? MAY_NOT_BREAK : CAN_BREAK; };
                if (!clusters.empty()) { Cluster &p = clusters.back(); UINT how = joined(p.must_break ? MUST_BREAK : 0, before); p.can_break = how != MAY_NOT_BREAK; p.must_break = how == MUST_BREAK; }
                Cluster c{ UINT(i), item.count, UINT(items.size()), 0, 0, double(vertical() ? item.box.height : item.box.width), false, false, false, after != MAY_NOT_BREAK, after == MUST_BREAK };
                if (vertical()) c.width = double(item.box.width);
                if (end < n && (white(t[end]) || newline(t[end]))) c.can_break = false;
                item.entry = font_of(l);
                items.push_back(std::move(item));
                clusters.push_back(c);
                i = end;
                continue;
            }
            auto special = [&](size_t k) { return newline(t[k]) || unseen(t[k]) || t[k] == 0xAD; };
            if (special(i)) {
                bool line = newline(t[i]), tab = t[i] == '\t';
                item.count = line && t[i] == 0xD && i + 1 < n && t[i + 1] == 0xA ? 2 : 1;
                item.kind = line ? Item::Newline : tab ? Item::Tab : Item::Hidden;
                item.entry = font_of(l);
                uint8_t b = breaks[i + item.count - 1];
                clusters.push_back({ UINT(i), item.count, UINT(items.size()), 0, 0, 0, line || tab || white(t[i]), line, t[i] == 0xAD, break_after(b) == CAN_BREAK || line || t[i] == 0xAD || t[i] == 0x200B, line });
                i += item.count;
                items.push_back(std::move(item));
                continue;
            }
            bool turned = vertical();
            size_t e = i, units;
            bool up = turned && d.orientation == 0 && upright(code_at(t, i, n));
            for (; e < end; e += units) {
                UINT c = code_at(t, e, end, &units);
                if (levels[e] != levels[i] || scripts[e] != scripts[i] || special(e)) break;
                if (turned && d.orientation == 0 && !white(c) && upright(c) != up) break;
            }
            while (i < e) {
                Mapped m = map_text(d.fallback.get(), t + i, e - i, l.locale, families_of(l.collection.get()), l.family.c_str(), l.weight, l.stretch, l.style);
                size_t count = m.count ? std::min(m.count, e - i) : e - i;
                Item one = item;
                one.at = UINT(i);
                one.count = UINT(count);
                one.entry = m.entry ? m.entry : font_of(l);
                one.sideways = up;
                if (!one.entry || !one.entry->font()) { i += count; continue; }
                one.face = Ref<FontFace>(new FontFace(one.entry));
                one.size = double(l.size) * double(m.scale);
                one.scale = one.size / one.face->font->units;
                ShapeAsk ask;
                ask.face = one.face.get();
                ask.text = t + i;
                ask.count = count;
                ask.left = levels[i] & 1;
                ask.sideways = up;
                ask.kerning = l.kerning;
                ask.locale = l.locale;
                if (l.typography) {
                    FeatureRange r = { count, {} };
                    for (UINT k = 0; k < l.typography->GetFontFeatureCount(); k++) { DWRITE_FONT_FEATURE f; if (l.typography->GetFontFeature(k, &f) >= 0) r.list.push_back(f); }
                    ask.features.push_back(std::move(r));
                }
                if (l.lead != 0 || l.trail != 0) ask.features.insert(ask.features.begin(), FeatureRange{ count, { { CFSwapInt32(tag("liga")), 0 }, { CFSwapInt32(tag("clig")), 0 } } });
                one.glyphs = shape(ask);
                const Shape &s = *one.glyphs;
                for (size_t k = 0; k < count;) {
                    size_t last = k + 1;
                    while (last < count && s.clusters[last] == s.clusters[k]) last++;
                    UINT g = s.clusters[k], g_end = last < count ? s.clusters[last] : UINT(s.glyphs.size());
                    double w = 0;
                    for (UINT x = g; x < g_end; x++) w += pixels(double(s.advances[x]) * one.scale);
                    uint8_t b = breaks[i + last - 1];
                    Cluster c{ UINT(i + k), UINT(last - k), UINT(items.size()), g, g_end, w, last - k == 1 && white(t[i + k]), false, false, break_after(b) == CAN_BREAK, false };
                    if (l.lead != 0 || l.trail != 0 || l.least > 0) {
                        c.lead = double(l.lead);
                        c.trail = double(l.trail);
                        if (double short_of = double(l.least) - (w + c.lead + c.trail); short_of > 0) c.trail += short_of;
                        c.width = w + c.lead + c.trail;
                    }
                    clusters.push_back(c);
                    k = last;
                }
                items.push_back(std::move(one));
                i += count;
            }
        }
    }
    double pixels(double v) const { return gdi.on ? round(v / gdi.pixel) * gdi.pixel : v; }

    struct Extent { double up = 0, down = 0, gap = 0; };
    void take(Extent &e, EntryPtr f, double size) const {
        if (!f || !f->font()) return;
        const DWRITE_FONT_METRICS1 &m = f->font()->metrics;
        double s = size / m.designUnitsPerEm;
        double up = m.ascent * s, down = m.descent * s, gap = d.spacing.fontLineGapUsage == 1 ? 0 : m.lineGap * s;
        if (vertical()) { double all = up + down; up = down = all / 2; }
        if (gdi.on) { up = pixels(up); down = pixels(down); gap = pixels(gap); }
        e.up = std::max(e.up, up);
        e.down = std::max(e.down, down + gap);
    }
    void finish(Line &l, UINT look_at) {
        Extent e;
        if (l.from == l.to) { const Look &k = std::prev(looks.upper_bound(look_at))->second; take(e, font_of(k), double(k.size)); }
        UINT before = ~0u;
        for (UINT c = l.from; c < l.to; c++) {
            if (clusters[c].item == before) continue;
            const Item &i = items[before = clusters[c].item];
            if (i.kind == Item::Object) { e.up = std::max(e.up, double(i.box.baseline)); e.down = std::max(e.down, double(i.box.height) - double(i.box.baseline)); }
            else take(e, i.entry, i.size);
        }
        l.height = e.up + e.down;
        l.baseline = e.up;
        const DWRITE_LINE_SPACING &s = d.spacing;
        if (s.method == 1) { l.height = double(s.height); l.baseline = double(s.baseline); }
        if (s.method == 2) { l.height *= double(s.height); l.baseline *= double(s.baseline); }
    }

    void arrange() {
        analyze();
        if (!stale_lines) return;
        stale_lines = false;
        lines.clear();
        places.assign(clusters.size(), {});
        double room = along(), tab = d.tab > 0 ? double(d.tab) : 4 * double(d.size);
        bool wraps = d.wrapping != 1;
        sign_width = sign_baseline = 0;
        if (d.trimming.granularity && d.sign) {
            DWRITE_INLINE_OBJECT_METRICS m{};
            if (d.sign->GetMetrics(&m) >= 0) { sign_width = double(m.width); sign_baseline = double(m.baseline); }
        }
        UINT n = UINT(clusters.size());
        double v = 0;
        for (UINT from = 0; from < n || lines.empty() || clusters[n - 1].newline;) {
            Line l{};
            l.from = from;
            double x = 0;
            UINT to = from, breakable = from;
            for (; to < n; to++) {
                Cluster &c = clusters[to];
                if (items[c.item].kind == Item::Tab) c.width = (floor(x / tab + 1e-6) + 1) * tab - x;
                if (wraps && !c.white && !c.newline && to > from && x + c.width > room + 1e-3 * std::max(1.0, fabs(room) * 1e-3)) {
                    if (d.wrapping == 4) break;
                    if (breakable > from) { to = breakable; break; }
                    if (d.wrapping != 3) break;
                }
                x += c.width;
                if (c.newline || c.must_break) { to++; break; }
                if (c.can_break) breakable = to + 1;
            }
            l.to = to;
            finish(l, from < n ? clusters[from].at : UINT(text.size()));
            l.v = v;
            v += l.height;
            settle(l, room);
            lines.push_back(std::move(l));
            if (to >= n && (n == 0 || !clusters[n - 1].newline || from >= n)) break;
            from = to;
        }
        measure(v, room);
    }

    // Where everything of a line is along it.
    void settle(Line &l, double room) {
        l.text_at = l.from < clusters.size() ? clusters[l.from].at : UINT(text.size());
        l.text_count = 0;
        for (UINT c = l.from; c < l.to; c++) { l.full += clusters[c].width; l.text_count += clusters[c].count; }
        UINT end = l.to;                                // of what isn't white space
        l.width = l.full;
        while (end > l.from && clusters[end - 1].white) { l.width -= clusters[end - 1].width; l.white += clusters[end - 1].count; if (clusters[end - 1].newline) l.newline += clusters[end - 1].count; end--; }
        // What is shown: all of it, or a beginning, the sign and an end.
        UINT head = l.to, tail = l.to;
        if (d.trimming.granularity && l.width > room + 0.01) {
            l.trimmed = true;
            double left = room - sign_width, tail_width = 0;
            tail = end;
            if (d.trimming.delimiter && d.trimming.delimiterCount) {
                UINT count = d.trimming.delimiterCount;
                for (UINT c = end; c-- > l.from;) if (code_at(text.data(), clusters[c].at, text.size()) == d.trimming.delimiter && --count == 0) {
                    double w = 0;
                    for (UINT k = c; k < end; k++) w += clusters[k].width;
                    if (w <= left) { tail = c; tail_width = w; }
                    break;
                }
            }
            left -= tail_width;
            double x = 0;
            UINT word = l.from;
            head = l.from;
            while (head < tail && x + clusters[head].width <= left) { x += clusters[head].width; head++; if (clusters[head - 1].can_break) word = head; }
            if (d.trimming.granularity == 2 && head < tail && word > l.from) while (head > word) x -= clusters[--head].width;
            while (head > l.from && clusters[head - 1].white) x -= clusters[--head].width;
            if (d.trimming.delimiter && tail == end) tail = l.to;
            l.width = l.full = x + sign_width + tail_width;
            if (tail == end) tail = l.to;
        }
        double extra = 0;
        UINT gaps = 0;
        bool last = l.to >= clusters.size() || (l.to > l.from && clusters[l.to - 1].newline);
        if (d.text == 3 && !last && !l.trimmed) {
            for (UINT c = l.from; c < end; c++) if (clusters[c].white) gaps++;
            if (gaps && room > l.width) { extra = (room - l.width) / gaps; l.full += room - l.width; l.width = room; }
        }

        // Pieces in the text's order: of one item and one direction. White space at the end has the paragraph's.
        std::vector<Piece> all;
        uint8_t base = leftward() ? 1 : 0;
        auto add = [&](UINT from, UINT to) {
            for (UINT c = from; c < to; c++) {
                const Cluster &k = clusters[c];
                uint8_t level = c >= end ? base : items[k.item].level;
                double w = k.width + (extra != 0 && c < end && k.white ? extra : 0);
                if (!all.empty() && all.back().kind == Piece::Run && all.back().item == k.item && all.back().to == c && all.back().level == level && items[k.item].kind != Item::Object) { all.back().to++; all.back().width += w; }
                else all.push_back({ items[k.item].kind == Item::Object ? Piece::Object : Piece::Run, k.item, c, c + 1, 0, w, level });
            }
        };
        add(l.from, head);
        if (l.trimmed) all.push_back({ Piece::Sign, head ? clusters[head - (head > l.from ? 1 : 0)].item : 0, head, head, 0, sign_width, base });
        if (tail < l.to) add(tail, l.to);
        uint8_t most = base;
        for (auto &p : all) most = std::max(most, p.level);
        l.depth = uint8_t(most + 1);
        for (int level = most; level > 0; level--)
            for (size_t i = 0; i < all.size(); i++) if (all[i].level >= level) {
                size_t e = i;
                while (e < all.size() && all[e].level >= level) e++;
                std::reverse(all.begin() + ptrdiff_t(i), all.begin() + ptrdiff_t(e));
                i = e;
            }
        double slack = room - l.width, hanging = l.full - l.width;
        if (leftward()) l.u = d.text == 1 ? -hanging : d.text == 2 ? slack / 2 - hanging : slack - hanging;
        else l.u = d.text == 1 ? slack : d.text == 2 ? slack / 2 : 0;
        double u = l.u;
        UINT number = UINT(lines.size());
        for (auto &p : all) {
            p.u = u;
            double x = p.level & 1 ? u + p.width : u;
            for (UINT c = p.from; c < p.to; c++) {
                double w = clusters[c].width + (extra != 0 && c < end && clusters[c].white ? extra : 0);
                if (p.level & 1) x -= w;
                places[c] = { x, w, number, false };
                if (!(p.level & 1)) x += w;
            }
            if (p.kind == Piece::Sign) for (UINT c = head; c < tail; c++) places[c] = { u, 0, number, true };
            u += p.width;
        }
        l.pieces = std::move(all);
    }

    void measure(double total, double room) {
        metrics = {};
        double most = 0, whole = 0, first = 1e30;
        UINT depth = 1;
        for (auto &l : lines) {
            most = std::max(most, l.width);
            whole = std::max(whole, l.full);
            first = std::min(first, l.u + (leftward() ? l.full - l.width : 0));
            depth = std::max<UINT>(depth, l.depth);
        }
        double high = across(), top = d.paragraph == 1 ? high - total : d.paragraph == 2 ? (high - total) / 2 : 0;
        for (auto &l : lines) l.v += top;
        (void)room;
        metrics.left = float(vertical() ? 0 : first);
        metrics.top = float(vertical() ? first : d.flow == 1 ? high - top - total : top);
        metrics.width = float(vertical() ? total : most);
        metrics.widthIncludingTrailingWhitespace = float(vertical() ? total : whole);
        metrics.height = float(vertical() ? most : total);
        metrics.heightIncludingTrailingWhitespace = float(vertical() ? whole : total);
        if (vertical()) metrics.left = float(d.flow == 3 ? high - top - total : top);
        metrics.layoutWidth = width;
        metrics.layoutHeight = height;
        metrics.maxBidiReorderingDepth = depth;
        metrics.lineCount = UINT(lines.size());
    }
    HRESULT ready() {
        if (vertical() != (d.flow >= 2)) return DWRITE_E_FLOWDIRECTIONCONFLICTS;
        arrange();
        return S_OK;
    }
    // From along and across to the program's.
    struct Rect { double left, top, width, height; };
    Rect outer(double u, double v, double du, double dv) const {
        if (vertical()) { double y = d.reading == 3 ? double(height) - u - du : u; return { d.flow == 3 ? double(width) - v - dv : v, y, dv, du }; }
        return { u, d.flow == 1 ? double(height) - v - dv : v, du, dv };
    }

    // The glyphs of a piece as a renderer gets them.
    struct Run {
        std::vector<float> advances;
        std::vector<DWRITE_GLYPH_OFFSET> offsets;
        std::vector<uint16_t> map;
        DWRITE_GLYPH_RUN run{};
        DWRITE_GLYPH_RUN_DESCRIPTION about{};
    };
    bool run_of(const Piece &p, Run &r) const {
        const Item &i = items[p.item];
        if (i.kind != Item::Text || p.from >= p.to) return false;
        const Shape &s = *i.glyphs;
        UINT g = clusters[p.from].glyph, g_end = clusters[p.to - 1].glyph_end, at = clusters[p.from].at, end = clusters[p.to - 1].at + clusters[p.to - 1].count;
        for (UINT k = g; k < g_end; k++) {
            r.advances.push_back(float(pixels(double(s.advances[k]) * i.scale)));
            r.offsets.push_back({ float(double(s.offsets[k].advanceOffset) * i.scale), float(double(s.offsets[k].ascenderOffset) * i.scale) });
        }
        for (UINT c = p.from; c < p.to; c++) {
            const Cluster &k = clusters[c];
            if (k.glyph >= k.glyph_end) continue;
            if (k.lead != 0) { r.advances[k.glyph - g] += float(k.lead); for (UINT x = k.glyph; x < k.glyph_end && x == k.glyph; x++) r.offsets[x - g].advanceOffset += float(k.lead); }
            r.advances[k.glyph_end - 1 - g] += float(k.trail + (places[c].width - k.width));
        }
        for (UINT k = at; k < end; k++) r.map.push_back(uint16_t(s.clusters[k - i.at] - g));
        r.run = { i.face.get(), float(i.size), g_end - g, s.glyphs.data() + g, r.advances.data(), r.offsets.data(), i.sideways, p.level };
        if ((p.level & 1) != (i.level & 1)) r.run.bidiLevel = p.level;
        r.about = { i.look->locale.c_str(), text.data() + at, end - at, r.map.data(), at };
        return true;
    }

    DWRITE_HIT_TEST_METRICS hit(UINT c) const {
        const Cluster &k = clusters[c];
        const Place &p = places[c];
        const Line &l = lines[p.line];
        Rect r = outer(p.u, l.v, p.width, l.height);
        return { k.at, k.count, float(r.left), float(r.top), float(r.width), float(r.height), items[k.item].level, items[k.item].kind != Item::Object, p.trimmed };
    }
    UINT cluster_of(UINT at) const { return UINT(std::upper_bound(clusters.begin(), clusters.end(), at, [](UINT v, const Cluster &c) { return v < c.at; }) - clusters.begin()) - 1; }

public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A09");
    TextLayout(const WCHAR *t, UINT n, FormatData f, float w, float h, GdiLike g) : text(t ? t : u"", t ? n : 0), width(w), height(h), gdi(g) {
        d = std::move(f);
        if (!(d.tab > 0)) d.tab = 4 * d.size;
        Look l;
        l.collection = d.collection;
        l.family = d.family;
        l.locale = d.locale;
        l.weight = d.weight;
        l.style = d.style;
        l.stretch = d.stretch ? d.stretch : 5;
        l.size = d.size;
        l.axes = d.axes;
        looks.emplace(0, std::move(l));
    }
    void *other(const GUID &g) override { if (g == id) return this; no_interface("IDWriteTextLayout", g); return nullptr; }

    HRESULT SetMaxWidth(float v) override { return set(width, v, v >= 0); }
    HRESULT SetMaxHeight(float v) override { return set(height, v, v >= 0); }
    HRESULT SetFontCollection(IDWriteFontCollection *v, DWRITE_TEXT_RANGE r) override { return alter(r, [&](Look &l) { l.collection = Ref<IDWriteFontCollection>::share(v); }); }
    HRESULT SetFontFamilyName(const WCHAR *v, DWRITE_TEXT_RANGE r) override { return !v ? E_INVALIDARG : alter(r, [&](Look &l) { l.family = v; }); }
    HRESULT SetFontWeight(UINT v, DWRITE_TEXT_RANGE r) override { return v > 999 ? E_INVALIDARG : alter(r, [&](Look &l) { l.weight = v; }); }
    HRESULT SetFontStyle(UINT v, DWRITE_TEXT_RANGE r) override { return v > 2 ? E_INVALIDARG : alter(r, [&](Look &l) { l.style = v; }); }
    HRESULT SetFontStretch(UINT v, DWRITE_TEXT_RANGE r) override { return v > 9 ? E_INVALIDARG : alter(r, [&](Look &l) { l.stretch = v ? v : 5; }); }
    HRESULT SetFontSize(float v, DWRITE_TEXT_RANGE r) override { return !(v > 0) ? E_INVALIDARG : alter(r, [&](Look &l) { l.size = v; }); }
    HRESULT SetUnderline(BOOL v, DWRITE_TEXT_RANGE r) override { return alter(r, [&](Look &l) { l.underline = v != 0; }); }
    HRESULT SetStrikethrough(BOOL v, DWRITE_TEXT_RANGE r) override { return alter(r, [&](Look &l) { l.strike = v != 0; }); }
    HRESULT SetDrawingEffect(IUnknown *v, DWRITE_TEXT_RANGE r) override { return alter(r, [&](Look &l) { l.effect = Ref<IUnknown>::share(v); }); }
    HRESULT SetInlineObject(IDWriteInlineObject *v, DWRITE_TEXT_RANGE r) override { return alter(r, [&](Look &l) { l.object = Ref<IDWriteInlineObject>::share(v); }); }
    HRESULT SetTypography(IDWriteTypography *v, DWRITE_TEXT_RANGE r) override { return alter(r, [&](Look &l) { l.typography = Ref<IDWriteTypography>::share(v); }); }
    HRESULT SetLocaleName(const WCHAR *v, DWRITE_TEXT_RANGE r) override { return !v || std::u16string_view(v).size() >= 85 ? E_INVALIDARG : alter(r, [&](Look &l) { l.locale = v; }); }
    float GetMaxWidth() override { return width; }
    float GetMaxHeight() override { return height; }

    HRESULT GetFontCollection_1(UINT at, IDWriteFontCollection **out, DWRITE_TEXT_RANGE *r) override { if (!out) return E_INVALIDARG; *out = Ref(look(at, r, [](auto &a, auto &b) { return a.collection.get() == b.collection.get(); }).collection).give(); return S_OK; }
    HRESULT GetFontFamilyNameLength_1(UINT at, UINT *length, DWRITE_TEXT_RANGE *r) override { if (!length) return E_INVALIDARG; *length = UINT(look(at, r, [](auto &a, auto &b) { return a.family == b.family; }).family.size()); return S_OK; }
    HRESULT GetFontFamilyName_1(UINT at, WCHAR *to, UINT room, DWRITE_TEXT_RANGE *r) override { return put(look(at, r, [](auto &a, auto &b) { return a.family == b.family; }).family, to, room); }
    HRESULT GetFontWeight_1(UINT at, UINT *v, DWRITE_TEXT_RANGE *r) override { if (!v) return E_INVALIDARG; *v = look(at, r, [](auto &a, auto &b) { return a.weight == b.weight; }).weight; return S_OK; }
    HRESULT GetFontStyle_1(UINT at, UINT *v, DWRITE_TEXT_RANGE *r) override { if (!v) return E_INVALIDARG; *v = look(at, r, [](auto &a, auto &b) { return a.style == b.style; }).style; return S_OK; }
    HRESULT GetFontStretch_1(UINT at, UINT *v, DWRITE_TEXT_RANGE *r) override { if (!v) return E_INVALIDARG; *v = look(at, r, [](auto &a, auto &b) { return a.stretch == b.stretch; }).stretch; return S_OK; }
    HRESULT GetFontSize_1(UINT at, float *v, DWRITE_TEXT_RANGE *r) override { if (!v) return E_INVALIDARG; *v = look(at, r, [](auto &a, auto &b) { return a.size == b.size; }).size; return S_OK; }
    HRESULT GetUnderline(UINT at, BOOL *v, DWRITE_TEXT_RANGE *r) override { if (!v) return E_INVALIDARG; *v = look(at, r, [](auto &a, auto &b) { return a.underline == b.underline; }).underline; return S_OK; }
    HRESULT GetStrikethrough(UINT at, BOOL *v, DWRITE_TEXT_RANGE *r) override { if (!v) return E_INVALIDARG; *v = look(at, r, [](auto &a, auto &b) { return a.strike == b.strike; }).strike; return S_OK; }
    HRESULT GetDrawingEffect(UINT at, IUnknown **out, DWRITE_TEXT_RANGE *r) override { if (!out) return E_INVALIDARG; *out = Ref(look(at, r, [](auto &a, auto &b) { return a.effect.get() == b.effect.get(); }).effect).give(); return S_OK; }
    HRESULT GetInlineObject(UINT at, IDWriteInlineObject **out, DWRITE_TEXT_RANGE *r) override { if (!out) return E_INVALIDARG; *out = Ref(look(at, r, [](auto &a, auto &b) { return a.object.get() == b.object.get(); }).object).give(); return S_OK; }
    HRESULT GetTypography(UINT at, IDWriteTypography **out, DWRITE_TEXT_RANGE *r) override { if (!out) return E_INVALIDARG; *out = Ref(look(at, r, [](auto &a, auto &b) { return a.typography.get() == b.typography.get(); }).typography).give(); return S_OK; }
    HRESULT GetLocaleNameLength_1(UINT at, UINT *length, DWRITE_TEXT_RANGE *r) override { if (!length) return E_INVALIDARG; *length = UINT(look(at, r, [](auto &a, auto &b) { return a.locale == b.locale; }).locale.size()); return S_OK; }
    HRESULT GetLocaleName_1(UINT at, WCHAR *to, UINT room, DWRITE_TEXT_RANGE *r) override { return put(look(at, r, [](auto &a, auto &b) { return a.locale == b.locale; }).locale, to, room); }

    HRESULT Draw(void *context, IDWriteTextRenderer *renderer, float x, float y) override;
    HRESULT GetLineMetrics(DWRITE_LINE_METRICS *out, UINT room, UINT *actual) override { return line_metrics(out, room, actual); }
    template <class T> HRESULT line_metrics(T *out, UINT room, UINT *actual) {
        if (!actual || (room && !out)) return E_INVALIDARG;
        if (HRESULT r = ready(); r < 0) return r;
        *actual = UINT(lines.size());
        for (UINT i = 0; i < std::min<size_t>(room, lines.size()); i++) {
            const Line &l = lines[i];
            out[i] = {};
            out[i].length = l.text_count;
            out[i].trailingWhitespaceLength = l.white;
            out[i].newlineLength = l.newline;
            out[i].height = float(l.height);
            out[i].baseline = float(l.baseline);
            out[i].isTrimmed = l.trimmed;
        }
        return room < lines.size() ? DWRITE_E_INSUFFICIENT_BUFFER : S_OK;
    }
    HRESULT GetMetrics(DWRITE_TEXT_METRICS *out) override {
        if (!out) return E_INVALIDARG;
        if (HRESULT r = ready(); r < 0) return r;
        *out = metrics;
        return S_OK;
    }
    HRESULT GetOverhangMetrics(DWRITE_OVERHANG_METRICS *out) override {
        if (!out) return E_INVALIDARG;
        *out = {};
        if (HRESULT r = ready(); r < 0) return r;
        CGRect ink = CGRectNull;
        for (auto &l : lines) for (auto &p : l.pieces) {
            Rect at = outer(p.u, l.v, p.width, l.height);
            double line = vertical() ? at.left + l.height - l.baseline : at.top + l.baseline;
            if (p.kind == Piece::Run) {
                Run r;
                if (!run_of(p, r)) continue;
                double start = (p.level & 1 ? p.u + p.width : p.u);
                each_glyph(r.run, *items[p.item].face.get(), [&](uint16_t g, const CGAffineTransform &to) {
                    CGPathRef o = items[p.item].face->outline(g);
                    if (CGPathIsEmpty(o)) return;
                    CGRect b = CGRectApplyAffineTransform(CGPathGetPathBoundingBox(o), to);
                    CGAffineTransform turn = vertical() ? CGAffineTransformMake(0, 1, -1, 0, line, start) : CGAffineTransformMakeTranslation(start, line);
                    ink = CGRectUnion(ink, CGRectApplyAffineTransform(b, turn));
                });
            } else {
                IDWriteInlineObject *o = p.kind == Piece::Sign ? d.sign.get() : items[p.item].look->object.get();
                DWRITE_INLINE_OBJECT_METRICS m{};
                DWRITE_OVERHANG_METRICS over{};
                if (!o || o->GetMetrics(&m) < 0) continue;
                o->GetOverhangMetrics(&over);
                double top = line - double(m.baseline);
                ink = CGRectUnion(ink, CGRectMake(at.left - double(over.left), top - double(over.top), double(m.width + over.left + over.right), double(m.height + over.top + over.bottom)));
            }
        }
        if (CGRectIsNull(ink)) { *out = { -metrics.left, -metrics.top, metrics.left - width, metrics.top - height }; return S_OK; }
        *out = { float(-CGRectGetMinX(ink)), float(-CGRectGetMinY(ink)), float(CGRectGetMaxX(ink) - double(width)), float(CGRectGetMaxY(ink) - double(height)) };
        return S_OK;
    }
    HRESULT GetClusterMetrics(DWRITE_CLUSTER_METRICS *out, UINT room, UINT *actual) override {
        if (!actual || (room && !out)) return E_INVALIDARG;
        if (HRESULT r = ready(); r < 0) return r;
        *actual = UINT(clusters.size());
        for (UINT i = 0; i < std::min<size_t>(room, clusters.size()); i++) {
            const Cluster &c = clusters[i];
            out[i] = { float(c.width), uint16_t(c.count), uint16_t((c.can_break || c.must_break ? 1 : 0) | (c.white ? 2 : 0) | (c.newline ? 4 : 0) | (c.hyphen ? 8 : 0) | (items[c.item].level & 1 ? 16 : 0)) };
        }
        return room < clusters.size() ? DWRITE_E_INSUFFICIENT_BUFFER : S_OK;
    }
    HRESULT DetermineMinWidth(float *out) override {
        if (!out) return E_INVALIDARG;
        analyze();
        double most = 0, now = 0;
        for (auto &c : clusters) {
            if (!c.white) { now += c.width; most = std::max(most, now); }
            if (c.can_break || c.must_break) now = 0;
            else if (c.white) now += c.width;
        }
        *out = float(most);
        return S_OK;
    }
    HRESULT HitTestPoint(float x, float y, BOOL *trailing, BOOL *inside, DWRITE_HIT_TEST_METRICS *out) override {
        if (!trailing || !inside || !out) return E_INVALIDARG;
        *trailing = *inside = 0;
        *out = {};
        if (HRESULT r = ready(); r < 0) return r;
        double u = double(vertical() ? y : x), v = double(vertical() ? x : y);
        if (vertical() ? d.flow == 3 : d.flow == 1) v = across() - v;
        if (d.reading == 3) u = along() - u;
        const Line *l = &lines[0];
        for (auto &k : lines) if (v >= k.v) l = &k;
        bool in = v >= lines[0].v && v < lines.back().v + lines.back().height && u >= l->u && u < l->u + l->full;
        UINT best = ~0u;
        double far = 1e30;
        for (UINT c = l->from; c < l->to; c++) {
            if (clusters[c].newline && l->to - l->from > 1 && c > l->from) continue;
            const Place &p = places[c];
            if (p.trimmed && p.width == 0 && u >= p.u && u < p.u + sign_width) { if (best == ~0u || far > 0) { best = c; far = 0; } continue; }
            double away = u < p.u ? p.u - u : u >= p.u + p.width ? u - (p.u + p.width) + 1e-9 : 0;
            if (away < far) { far = away; best = c; }
        }
        if (best == ~0u) {                              // a line without text
            Rect r = outer(l->u, l->v, 0, l->height);
            *out = { l->text_at, 0, float(r.left), float(r.top), float(r.width), float(r.height), UINT(leftward()), 1, 0 };
            return S_OK;
        }
        *out = hit(best);
        const Place &p = places[best];
        bool after = u >= p.u + p.width / 2;
        if (items[clusters[best].item].level & 1) after = u < p.u + p.width / 2;
        if (clusters[best].newline) after = false;
        *trailing = after;
        *inside = in && far == 0;
        return S_OK;
    }
    HRESULT HitTestTextPosition(UINT at, BOOL trailing, float *x, float *y, DWRITE_HIT_TEST_METRICS *out) override {
        if (!x || !y || !out) return E_INVALIDARG;
        *x = *y = 0;
        *out = {};
        if (HRESULT r = ready(); r < 0) return r;
        if (at >= text.size()) {
            // After the end, which is beside the last cluster or in an empty line.
            const Line &l = lines.back();
            double u = l.u + (leftward() ? 0 : l.full);
            if (l.to > l.from) { UINT c = l.to - 1; bool left = items[clusters[c].item].level & 1; if (left == leftward()) u = left ? places[c].u : places[c].u + places[c].width; }
            Rect r = outer(u, l.v, 0, l.height);
            *out = { UINT(text.size()), 0, float(r.left), float(r.top), float(r.width), float(r.height), UINT(leftward()), 1, 0 };
            *x = out->left;
            *y = out->top;
            return S_OK;
        }
        UINT c = cluster_of(at);
        *out = hit(c);
        bool left = items[clusters[c].item].level & 1, far = (trailing != 0) != left;
        const Place &p = places[c];
        Rect r = outer(p.u + (far ? p.width : 0), lines[p.line].v, 0, lines[p.line].height);
        *x = float(r.left);
        *y = float(r.top);
        return S_OK;
    }
    HRESULT HitTestTextRange(UINT at, UINT length, float x, float y, DWRITE_HIT_TEST_METRICS *out, UINT room, UINT *actual) override {
        if (!actual || (room && !out)) return E_INVALIDARG;
        *actual = 0;
        if (HRESULT r = ready(); r < 0) return r;
        std::vector<DWRITE_HIT_TEST_METRICS> all;
        uint64_t end = std::min<uint64_t>(uint64_t(at) + length, text.size());
        for (auto &l : lines) {
            // From one side to the other, joining what is beside each other.
            struct Part { double u, width; UINT from, to; uint8_t level; bool text, trimmed; };
            std::vector<Part> parts;
            for (auto &p : l.pieces) {
                if (p.kind == Piece::Sign) continue;
                std::vector<UINT> order;
                for (UINT c = p.from; c < p.to; c++) order.push_back(c);
                if (p.level & 1) std::reverse(order.begin(), order.end());
                for (UINT c : order) {
                    const Cluster &k = clusters[c];
                    if (k.at + k.count <= at || k.at >= end) continue;
                    bool is_text = items[k.item].kind != Item::Object;
                    if (!parts.empty() && parts.back().level == p.level && parts.back().text == is_text && fabs(parts.back().u + parts.back().width - places[c].u) < 1e-3) { parts.back().width += places[c].width; parts.back().from = std::min(parts.back().from, k.at); parts.back().to = std::max(parts.back().to, k.at + k.count); }
                    else parts.push_back({ places[c].u, places[c].width, k.at, k.at + k.count, p.level, is_text, places[c].trimmed });
                }
            }
            for (auto &p : parts) { Rect r = outer(p.u, l.v, p.width, l.height); all.push_back({ p.from, p.to - p.from, float(r.left) + x, float(r.top) + y, float(r.width), float(r.height), p.level, p.text, p.trimmed }); }
        }
        if (all.empty() && at <= text.size()) {         // nothing: where the caret would be
            float cx, cy;
            DWRITE_HIT_TEST_METRICS m;
            HitTestTextPosition(at, 0, &cx, &cy, &m);
            all.push_back({ at, 0, cx + x, cy + y, vertical() ? m.width : 0, vertical() ? 0 : m.height, m.bidiLevel, 1, 0 });
        }
        *actual = UINT(all.size());
        if (room < all.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        std::copy(all.begin(), all.end(), out);
        return S_OK;
    }

    HRESULT SetPairKerning(BOOL v, DWRITE_TEXT_RANGE r) override { return alter(r, [&](Look &l) { l.kerning = v != 0; }); }
    HRESULT GetPairKerning(UINT at, BOOL *v, DWRITE_TEXT_RANGE *r) override { if (!v) return E_INVALIDARG; *v = look(at, r, [](auto &a, auto &b) { return a.kerning == b.kerning; }).kerning; return S_OK; }
    HRESULT SetCharacterSpacing(float leading, float trailing, float least, DWRITE_TEXT_RANGE r) override { return !(least >= 0) ? E_INVALIDARG : alter(r, [&](Look &l) { l.lead = leading; l.trail = trailing; l.least = least; }); }
    HRESULT GetCharacterSpacing(UINT at, float *leading, float *trailing, float *least, DWRITE_TEXT_RANGE *r) override {
        if (!leading || !trailing || !least) return E_INVALIDARG;
        const Look &l = look(at, r, [](auto &a, auto &b) { return a.lead == b.lead && a.trail == b.trail && a.least == b.least; });
        *leading = l.lead;
        *trailing = l.trail;
        *least = l.least;
        return S_OK;
    }
    HRESULT GetMetrics_1(DWRITE_TEXT_METRICS1 *out) override { if (!out) return E_INVALIDARG; if (HRESULT r = ready(); r < 0) return r; *out = metrics; return S_OK; }
    HRESULT SetVerticalGlyphOrientation(UINT v) override { return orientation(v); }
    UINT GetVerticalGlyphOrientation() override { return d.orientation; }
    HRESULT SetLastLineWrapping(BOOL v) override { d.last_wrapping = v != 0; return S_OK; }
    BOOL GetLastLineWrapping() override { return d.last_wrapping; }
    HRESULT SetOpticalAlignment(UINT v) override { return set(d.optical, v, v <= 1); }
    UINT GetOpticalAlignment() override { return d.optical; }
    HRESULT SetFontFallback(IDWriteFontFallback *f) override { return fallback(f); }
    HRESULT GetFontFallback(IDWriteFontFallback **out) override { if (!out) return E_INVALIDARG; *out = Ref(d.fallback).give(); return S_OK; }
    HRESULT InvalidateLayout() override { changed(true); return S_OK; }
    HRESULT SetLineSpacing_1(const DWRITE_LINE_SPACING *s) override { return set_spacing(s); }
    HRESULT GetLineSpacing_1(DWRITE_LINE_SPACING *s) override { if (!s) return E_INVALIDARG; *s = d.spacing; return S_OK; }
    HRESULT GetLineMetrics_1(DWRITE_LINE_METRICS1 *out, UINT room, UINT *actual) override { return line_metrics(out, room, actual); }
    HRESULT SetFontAxisValues(const DWRITE_FONT_AXIS_VALUE *v, UINT n, DWRITE_TEXT_RANGE r) override {
        if (n && !v) return E_INVALIDARG;
        return alter(r, [&](Look &l) {
            l.axes.assign(v, v + n);
            for (UINT i = 0; i < n; i++) {              // those that choose among the fonts of a family
                if (v[i].axisTag == CFSwapInt32(tag("wght"))) l.weight = UINT(std::clamp(v[i].value, 1.f, 999.f));
                if (v[i].axisTag == CFSwapInt32(tag("ital"))) l.style = v[i].value > 0 ? 2 : 0;
            }
        });
    }
    static bool same_axes(const Look &a, const Look &b) { return alike(a.axes, b.axes); }
    UINT GetFontAxisValueCount(UINT at) override { return UINT(look(at, nullptr, same_axes).axes.size()); }
    HRESULT GetFontAxisValues(UINT at, DWRITE_FONT_AXIS_VALUE *v, UINT n, DWRITE_TEXT_RANGE *r) override {
        const Look &l = look(at, r, same_axes);
        if (n && !v) return E_INVALIDARG;
        if (n < l.axes.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        std::copy(l.axes.begin(), l.axes.end(), v);
        return S_OK;
    }
    UINT GetAutomaticFontAxes() override { return d.automatic; }
    HRESULT SetAutomaticFontAxes(UINT v) override { if (v > 1) return E_INVALIDARG; d.automatic = v; return S_OK; }
};

HRESULT TextLayout::Draw(void *context, IDWriteTextRenderer *renderer, float x0, float y0) {
    if (!renderer) return E_INVALIDARG;
    if (HRESULT r = ready(); r < 0) return r;
    Ref<TextLayout> stay = Ref<TextLayout>::share(this);        // the program's renderer may let go of it
    Ref<IDWriteTextRenderer1> turning;
    if (vertical()) {
        void *p = nullptr;
        if (renderer->QueryInterface(mbi::iid<IDWriteTextRenderer1>, { &p }) < 0 || !p) return DWRITE_E_TEXTRENDERERINCOMPATIBLE;
        turning = Ref<IDWriteTextRenderer1>(static_cast<IDWriteTextRenderer1 *>(p));
    }
    BOOL loose = 1;
    if (HRESULT r = renderer->IsPixelSnappingDisabled(context, &loose); r < 0) return r;
    DWRITE_MATRIX m = { 1, 0, 0, 1, 0, 0 };
    float dots = 1;
    if (!loose) {
        if (HRESULT r = renderer->GetCurrentTransform(context, &m); r < 0) return r;
        if (HRESULT r = renderer->GetPixelsPerDip(context, &dots); r < 0) return r;
    }
    // Baselines go to whole pixels unless the text is turned.
    auto snap = [&](double v) {
        if (loose || dots <= 0) return v;
        if (m.m12 == 0 && m.m21 == 0 && m.m22 != 0 && !vertical()) { double s = double(m.m22) * double(dots), o = double(m.dy) * double(dots); return (round(v * s + o) - o) / s; }
        if (m.m12 == 0 && m.m21 == 0 && m.m11 != 0 && vertical()) { double s = double(m.m11) * double(dots), o = double(m.dx) * double(dots); return (round(v * s + o) - o) / s; }
        return v;
    };
    UINT mode = gdi.on ? (gdi.natural ? 2 : 1) : 0;
    HRESULT answer = S_OK;
    for (size_t number = 0; number < lines.size(); number++) {
        const Line &l = lines[number];
        for (auto &p : l.pieces) {
            Rect at = outer(p.u, l.v, p.width, l.height);
            double line = snap(vertical() ? double(x0) + at.left + l.height - l.baseline : double(y0) + at.top + l.baseline);
            double start = p.level & 1 ? p.u + p.width : p.u;
            IUnknown *effect = items.empty() || p.item >= items.size() ? nullptr : items[p.item].look->effect.get();
            HRESULT r = S_OK;
            if (p.kind == Piece::Run) {
                Run run;
                if (!run_of(p, run)) continue;
                if (vertical()) r = turning->DrawGlyphRun_1(context, float(line), float(double(y0) + start), 1, mode, &run.run, &run.about, effect);
                else r = renderer->DrawGlyphRun(context, float(double(x0) + start), float(line), mode, &run.run, &run.about, effect);
            } else {
                Ref<IDWriteInlineObject> o = p.kind == Piece::Sign ? d.sign : items[p.item].look->object;
                if (!o) continue;
                double base = p.kind == Piece::Sign ? sign_baseline : double(items[p.item].box.baseline);
                if (vertical()) r = turning->DrawInlineObject_1(context, float(line + base), float(double(y0) + p.u), 1, o.get(), 0, p.level & 1, effect);
                else r = renderer->DrawInlineObject(context, float(double(x0) + p.u), float(line - base), o.get(), 0, p.level & 1, effect);
            }
            if (r < 0 && answer >= 0) answer = r;
            if (r < 0) return answer;
        }
        for (auto &p : l.pieces) {
            if (p.kind == Piece::Sign || p.item >= items.size()) continue;
            const Item &i = items[p.item];
            if (!(i.look->underline || i.look->strike) || !i.entry || !i.entry->font() || i.kind == Item::Newline || p.width <= 0) continue;
            const DWRITE_FONT_METRICS1 &f = i.entry->font()->metrics;
            double s = i.size / f.designUnitsPerEm;
            Rect at = outer(p.u, l.v, p.width, l.height);
            double line = snap(vertical() ? double(x0) + at.left + l.height - l.baseline : double(y0) + at.top + l.baseline);
            HRESULT r = S_OK;
            if (i.look->underline) {
                DWRITE_UNDERLINE u = { float(p.width), float(f.underlineThickness * s), float(-f.underlinePosition * s), float((f.ascent + f.descent) * s), d.reading, d.flow, i.look->locale.c_str(), mode };
                r = vertical() ? turning->DrawUnderline_1(context, float(line), float(double(y0) + p.u), 1, &u, i.look->effect.get()) : renderer->DrawUnderline(context, float(double(x0) + p.u), float(line), &u, i.look->effect.get());
            }
            if (r >= 0 && i.look->strike) {
                DWRITE_STRIKETHROUGH u = { float(p.width), float(f.strikethroughThickness * s), float(-f.strikethroughPosition * s), d.reading, d.flow, i.look->locale.c_str(), mode };
                r = vertical() ? turning->DrawStrikethrough_1(context, float(line), float(double(y0) + p.u), 1, &u, i.look->effect.get()) : renderer->DrawStrikethrough(context, float(double(x0) + p.u), float(line), &u, i.look->effect.get());
            }
            if (r < 0) return r;
        }
    }
    return answer;
}

HRESULT new_layout(const WCHAR *text, UINT count, IDWriteTextFormat *format, float width, float height, GdiLike gdi, IDWriteTextLayout **out) {
    *out = nullptr;
    FormatData d;
    if ((count && !text) || !(width >= 0) || !(height >= 0) || !format_data(format, d)) return E_INVALIDARG;
    *out = new TextLayout(text, count, std::move(d), width, height, gdi);
    return S_OK;
}

// The three points at the end of a line that is cut.
class Ellipsis final : public Object<IDWriteInlineObject> {
    Ref<IDWriteTextLayout> dots;
public:
    explicit Ellipsis(Ref<IDWriteTextLayout> l) : dots(std::move(l)) {}
    HRESULT Draw(void *context, IDWriteTextRenderer *renderer, float x, float y, BOOL, BOOL, IUnknown *effect) override {
        dots->SetDrawingEffect(effect, { 0, ~0u });
        return dots->Draw(context, renderer, x, y);
    }
    HRESULT GetMetrics(DWRITE_INLINE_OBJECT_METRICS *out) override {
        if (!out) return E_INVALIDARG;
        DWRITE_TEXT_METRICS m{};
        DWRITE_LINE_METRICS l{};
        UINT n = 0;
        if (HRESULT r = dots->GetMetrics(&m); r < 0) return r;
        dots->GetLineMetrics(&l, 1, &n);
        *out = { m.width, m.height, l.baseline, 0 };
        return S_OK;
    }
    HRESULT GetOverhangMetrics(DWRITE_OVERHANG_METRICS *out) override {
        if (!out) return E_INVALIDARG;
        DWRITE_TEXT_METRICS m{};
        HRESULT r = dots->GetMetrics(&m);
        if (r >= 0) r = dots->GetOverhangMetrics(out);
        // The layout has no size of its own: its box is that of its text.
        out->right -= m.width;
        out->bottom -= m.height;
        return r;
    }
    HRESULT GetBreakConditions(UINT *before, UINT *after) override { if (!before || !after) return E_INVALIDARG; *before = *after = 0; return S_OK; }
};
HRESULT new_ellipsis(IDWriteTextFormat *format, IDWriteInlineObject **out) {
    *out = nullptr;
    FormatData d;
    if (!format_data(format, d)) return E_INVALIDARG;
    d.text = d.paragraph = 0;
    d.wrapping = 1;
    d.trimming = {};
    d.sign = {};
    if (d.reading == 1) d.reading = 0;
    *out = new Ellipsis(Ref<IDWriteTextLayout>(new TextLayout(u"\u2026", 1, std::move(d), 0, 0, {})));
    return S_OK;
}

} // namespace dw
