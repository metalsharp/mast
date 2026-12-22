// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Laying out strings and drawing them. Core Text finds the glyphs, with no kerning and no ligatures as GDI+ has none;
// lines, tabs, trimming and margins are made here. All is worked out in the font's own units, along a line and across
// the lines, and brought to the world when it is drawn.
#include <unordered_map>
#include "gdiplus.hpp"

namespace {
enum : UINT { RightToLeft = 1, Vertical = 2, NoFit = 4, ShowControl = 0x20, NoFallback = 0x400, TrailingSpaces = 0x800, NoWrap = 0x1000, LineLimit = 0x2000, NoClip = 0x4000 };
constexpr char16_t ELLIPSIS = 0x2026;

struct Placed { Held<CTFontRef> font; CGGlyph glyph; double x, y; };
struct Line {
    std::vector<Placed> glyphs;
    std::vector<std::pair<double, double>> marks;       // under hotkeys, from and to
    std::map<size_t, std::pair<double, double>> places; // of each character in the string as given
    size_t from = 0, to = 0;                            // of the characters after prefixes are gone
    double width = 0, x = 0, y = 0;                     // x and y are where it begins in the box
};
struct Layout {
    const Face *face = nullptr;
    double scale = 1;                   // from the font's units to the world's
    bool vertical = false, reversed = false;
    std::vector<Line> lines;
    double u = 0, v = 0, w = 0, h = 0;  // the box of the text, along and across
    RectF rect{};
    size_t fitted = 0;
    // Where a place along (u) and across (v) is, in the world.
    Pt at(double u, double v) const { return vertical ? Pt{ rect.X + (reversed ? across() - v : v), rect.Y + u } : Pt{ rect.X + u, rect.Y + v }; }
    double across() const { return rect.Width; }
    // A glyph's units at a baseline.
    Xform glyph(const Line &l, double x, double y) const {
        double s = scale, up = face->ascent * s, u = l.x + x * s, v = l.y + up - y * s;
        if (!vertical) return { s, 0, face->slant * s, -s, rect.X + u, rect.Y + v };
        // Turned to the right, with the tops of the letters on the right.
        double x0 = reversed ? rect.X + across() - l.y - up : rect.X + l.y + face->spacing * s - up;
        return { 0, s, s, face->slant * s, x0 + y * s, rect.Y + u };
    }
};

struct Source { std::u16string text; std::vector<size_t> at; std::vector<bool> hot; size_t length = 0; };
char16_t zero_of(WORD language) {
    switch (language & 0x3FF) {
        case 0x01: return 0x660; case 0x29: case 0x20: return 0x6F0; case 0x39: case 0x4E: case 0x61: return 0x966; case 0x45: case 0x4D: return 0x9E6; case 0x46: return 0xA66; case 0x47: return 0xAE6; case 0x48: return 0xB66;
        case 0x49: return 0xBE6; case 0x4A: return 0xC66; case 0x4B: return 0xCE6; case 0x4C: return 0xD66; case 0x1E: return 0xE50; case 0x54: return 0xED0; case 0x51: return 0xF20; case 0x55: return 0x1040; case 0x53: return 0x17E0;
        default: return 0;
    }
}
Source prepared(const WCHAR *text, INT n, const StringFormat &f) {
    Source s;
    s.length = n < 0 ? std::char_traits<char16_t>::length(text) : size_t(n);
    char16_t zero = f.digits >= 2 ? zero_of(f.digit_language) : 0;
    bool hot = false;
    for (size_t i = 0; i < s.length; i++) {
        char16_t c = text[i];
        if (n >= 0 && !c) { s.length = i; break; }
        if (f.hotkey && c == '&' && !hot) { hot = true; continue; }
        if (c == '\r') { if (i + 1 < s.length && text[i + 1] == '\n') continue; continue; }
        if (zero && c >= '0' && c <= '9') c = char16_t(zero + c - '0');
        if (c < 32 && c != '\t' && c != '\n' && !(f.flags & ShowControl)) c = 0x200B;
        s.text.push_back(c);
        s.at.push_back(i);
        s.hot.push_back(hot && c != '&' && f.hotkey == 1);
        hot = false;
    }
    return s;
}

struct Shaper {
    CTFontRef font;
    bool right;
    Held<CFDictionaryRef> attributes;
    Shaper(CTFontRef font, bool right) : font(font), right(right) {
        double none = 0;
        int no = 0;
        Held<CFNumberRef> kern(CFNumberCreate(nullptr, kCFNumberDoubleType, &none)), ligature(CFNumberCreate(nullptr, kCFNumberIntType, &no));
        CTWritingDirection way = right ? kCTWritingDirectionRightToLeft : kCTWritingDirectionLeftToRight;
        CTParagraphStyleSetting setting{ kCTParagraphStyleSpecifierBaseWritingDirection, sizeof way, &way };
        Held<CTParagraphStyleRef> style(CTParagraphStyleCreate(&setting, 1));
        const void *k[] = { kCTFontAttributeName, kCTKernAttributeName, kCTLigatureAttributeName, kCTParagraphStyleAttributeName }, *v[] = { font, kern, ligature, style };
        attributes = Held<CFDictionaryRef>(CFDictionaryCreate(nullptr, k, v, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    }
    struct Glyph { CTFontRef font; CGGlyph glyph; double x, y, advance; size_t index; };
    // The glyphs of a piece of text as they show, from its left.
    Held<CTLineRef> shape(const char16_t *s, size_t n, std::vector<Glyph> &out, double &width) const {
        out.clear();
        width = 0;
        if (!n) return nullptr;
        Held<CFStringRef> text(CFStringCreateWithCharacters(nullptr, reinterpret_cast<const UniChar *>(s), CFIndex(n)));
        Held<CFAttributedStringRef> a(CFAttributedStringCreate(nullptr, text, attributes));
        Held<CTLineRef> line(CTLineCreateWithAttributedString(a));
        CFArrayRef runs = CTLineGetGlyphRuns(line);
        for (CFIndex r = 0; r < CFArrayGetCount(runs); r++) {
            auto run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, r));
            CFIndex count = CTRunGetGlyphCount(run);
            std::vector<CGGlyph> g(static_cast<size_t>(count));
            std::vector<CGPoint> p(static_cast<size_t>(count));
            std::vector<CGSize> d(static_cast<size_t>(count));
            std::vector<CFIndex> at(static_cast<size_t>(count));
            CTRunGetGlyphs(run, {}, g.data()); CTRunGetPositions(run, {}, p.data()); CTRunGetAdvances(run, {}, d.data()); CTRunGetStringIndices(run, {}, at.data());
            auto f = static_cast<CTFontRef>(CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName));
            for (size_t i = 0; i < g.size(); i++) out.push_back({ f, g[i], p[i].x, p[i].y, d[i].width, size_t(at[i]) });
        }
        width = CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr);
        return line;
    }
};
bool ideograph(char16_t c) { return (c >= 0x2E80 && c < 0xA4D0) || (c >= 0xAC00 && c < 0xD7B0) || (c >= 0xF900 && c < 0xFB00) || (c >= 0xFF00 && c < 0xFFF0) || (c >= 0xD840 && c < 0xD880); }
bool space(char16_t c) { return c == ' ' || c == '\t' || c == 0x3000 || c == 0x200B; }
// Whether a line may end before the character at `i`.
bool may_break(const std::u16string &s, size_t i) {
    if (!i || i >= s.size()) return true;
    char16_t a = s[i - 1], b = s[i];
    if (space(b)) return false;
    if (space(a)) return true;
    if (a == '-' && i > 1 && !space(s[i - 2]) && !(b >= '0' && b <= '9')) return true;
    static constexpr std::u16string_view CLOSING = u"、。，．）」』】〕！？：；ー々ぁぃぅぇぉっゃゅょァィゥェォッャュョ,.)!?:;", OPENING = u"（「『【〔([";
    if ((ideograph(a) || ideograph(b)) && !(b >= 0xDC00 && b < 0xE000)) return CLOSING.find(b) == std::u16string_view::npos && OPENING.find(a) == std::u16string_view::npos;
    return false;
}
bool inside_character(const std::u16string &s, size_t i) { return i && i < s.size() && ((s[i] >= 0xDC00 && s[i] < 0xE000) || (s[i] >= 0x300 && s[i] < 0x370) || s[i] == 0x200D || s[i] == 0xFE0F); }

Layout lay_out(const WCHAR *text, INT n, const Face *face, double em, const RectF &rect, const StringFormat &f, double tab_scale = 1) {
    Layout o;
    o.face = face;
    o.scale = em / face->em;
    o.rect = rect;
    o.vertical = f.flags & Vertical;
    o.reversed = f.flags & Vertical && f.flags & RightToLeft;
    bool right = f.flags & RightToLeft && !o.vertical;
    Source s = prepared(text, n, f);
    if (s.text.empty()) return o;
    const double k = o.scale, track = f.tracking > 0 ? double(f.tracking) : 1, line = face->spacing * k, extra = f.leading > 0 ? em / 8 : 0;
    double wide = o.vertical ? rect.Height : rect.Width, high = o.vertical ? rect.Width : rect.Height;
    const double lead = f.leading * em, trail = f.trailing * em;
    bool endless = !(wide > 0);
    double limit = endless ? INFINITY : wide - lead - trail + 1e-3;
    Shaper shaper(face->font, right);
    std::vector<Shaper::Glyph> glyphs;
    double width;

    // How far each character goes along the line.
    std::vector<double> along(s.text.size(), 0);
    for (size_t i = 0; i < s.text.size();) {
        if (s.text[i] == '\n') { i++; continue; }
        size_t e = i;
        while (e < s.text.size() && s.text[e] != '\n' && s.text[e] != '\t') e++;
        shaper.shape(s.text.data() + i, e - i, glyphs, width);
        for (auto &g : glyphs) if (i + g.index < e) along[i + g.index] += g.advance * k * track;
        i = std::max(e, i + 1);
    }
    auto next_tab = [&](double x) {
        double stop = f.first_tab * tab_scale;
        if (f.tabs.empty()) { double step = 4 * em; return stop + (std::floor((x - stop) / step + 1e-6) + 1) * step; }
        for (REAL t : f.tabs) { stop += t * tab_scale; if (stop > x + 1e-6) return stop; }
        double step = f.tabs.back() * tab_scale;
        return step > 0 ? stop + (std::floor((x - stop) / step + 1e-6) + 1) * step : x;
    };
    auto measure = [&](size_t from, size_t to) { double x = 0; for (size_t i = from; i < to; i++) x = s.text[i] == '\t' ? next_tab(x) : x + along[i]; return x; };
    auto trimmed = [&](size_t from, size_t to) { while (to > from && space(s.text[to - 1])) to--; return to; };

    // Lines.
    struct Cut { size_t from, to, next; bool more; };
    std::vector<Cut> cuts;
    size_t most = SIZE_MAX;
    if (high > 0) most = f.flags & LineLimit ? size_t(std::max(0.0, std::floor((high + 1e-3) / line))) : size_t(std::ceil((high - 1e-3) / line));
    for (size_t at = 0; at < s.text.size() && cuts.size() < most;) {
        size_t end = s.text.find(u'\n', at);
        bool newline = end != std::u16string::npos;
        if (!newline) end = s.text.size();
        size_t cut = end;
        bool last = cuts.size() + 1 == most;
        if (!(f.flags & NoWrap)) {
            double x = 0;
            size_t good = at;
            for (size_t i = at; i < end; i++) {
                if (i > at && may_break(s.text, i)) good = i;
                x = s.text[i] == '\t' ? next_tab(x) : x + along[i];
                if (x > limit && !space(s.text[i])) {
                    // A word that is longer than the line is cut where it must be.
                    if (good == at) { good = i > at ? i : i + 1; while (inside_character(s.text, good)) good++; }
                    cut = std::min(good, end);
                    break;
                }
            }
        }
        bool more = cut < end || (newline && cut == end && end + 1 < s.text.size());
        cuts.push_back({ at, cut, cut < end ? cut : end + (newline ? 1 : 0), more && last });
        // On the last line that fits, trimming goes by its own rule.
        if (cut < end && last && f.trimming) cuts.back().to = end;
        at = cuts.back().next;
    }

    for (size_t c = 0; c < cuts.size(); c++) {
        Cut &q = cuts[c];
        Line l;
        l.from = q.from; l.to = q.to;
        size_t shown = f.flags & TrailingSpaces ? q.to : trimmed(q.from, q.to);
        bool over = !endless && measure(q.from, shown) > limit;
        std::u16string piece;
        std::vector<size_t> index;      // into s.text, or beyond it for the ellipsis
        auto take = [&](size_t from, size_t to) { for (size_t i = from; i < to; i++) { piece.push_back(s.text[i]); index.push_back(i); } };
        if (over && f.trimming) {
            double dots = f.trimming >= 3 ? [&] { char16_t e = ELLIPSIS; double w; std::vector<Shaper::Glyph> g; shaper.shape(&e, 1, g, w); return w * k * track; }() : 0;
            auto fits = [&](size_t from, size_t to, double room, bool words) {
                size_t e = from;
                double x = 0;
                for (size_t i = from; i < to; i++) { x = s.text[i] == '\t' ? next_tab(x) : x + along[i]; if (x > room) break; if (!inside_character(s.text, i + 1) && (!words || may_break(s.text, i + 1) || (i + 1 < s.text.size() && space(s.text[i + 1])))) e = i + 1; }
                return e;
            };
            bool words = f.trimming == 2 || f.trimming == 4;
            if (f.trimming == 5) {
                // The path's last part stays, and what is before it is cut.
                size_t slash = s.text.find_last_of(u"\\/", shown ? shown - 1 : 0);
                if (slash == std::u16string::npos || slash <= q.from || measure(slash, shown) + dots > limit) { size_t e = fits(q.from, shown, limit - dots, false); take(q.from, e); piece.push_back(ELLIPSIS); index.push_back(SIZE_MAX); l.to = e; }
                else { size_t e = fits(q.from, slash, limit - dots - measure(slash, shown), false); take(q.from, e); piece.push_back(ELLIPSIS); index.push_back(SIZE_MAX); take(slash, shown); }
            } else {
                size_t e = fits(q.from, shown, limit - dots, words);
                if (e == q.from) e = fits(q.from, shown, limit - dots, false);
                e = trimmed(q.from, e);
                take(q.from, e);
                if (dots > 0) { piece.push_back(ELLIPSIS); index.push_back(SIZE_MAX); }
                l.to = e;
            }
        } else {
            take(q.from, q.to);
            if (q.more && f.trimming >= 3) { while (!piece.empty() && space(piece.back())) { piece.pop_back(); index.pop_back(); } piece.push_back(ELLIPSIS); index.push_back(SIZE_MAX); }
        }
        // The pieces between tabs, each from its own place on.
        double x = 0;
        size_t visible = piece.size();
        if (!(f.flags & TrailingSpaces)) while (visible && space(piece[visible - 1])) visible--;
        double end = 0;
        for (size_t i = 0; i <= piece.size();) {
            size_t e = piece.find(u'\t', i);
            if (e == std::u16string::npos) e = piece.size();
            auto line = shaper.shape(piece.data() + i, e - i, glyphs, width);       // has the glyphs' fonts
            std::map<size_t, std::pair<double, double>> places;
            double shift = 0;
            // Of text that goes to the left, the spaces at its end are on its left, and take no room.
            if (right && e == piece.size() && visible < e) for (auto &g : glyphs) if (i + g.index >= visible) shift += g.advance;
            for (auto &g : glyphs) {
                double from = x + (g.x - shift) * k * track, to = from + g.advance * k * track;
                CFRetain(g.font);
                l.glyphs.push_back({ Held<CTFontRef>(g.font), g.glyph, from / k, g.y });
                auto [p, fresh] = places.try_emplace(g.index, from, to);
                if (!fresh) p->second = { std::min(p->second.first, from), std::max(p->second.second, to) };
                if (i + g.index < visible) end = std::max(end, to);
            }
            for (auto &p : places) {
                size_t at = i + p.first < index.size() ? index[i + p.first] : SIZE_MAX;
                if (at == SIZE_MAX) continue;
                l.places[s.at[at]] = p.second;
                if (s.hot[at]) l.marks.push_back({ p.second.first / k, p.second.second / k });
            }
            x += width * k * track;
            if (e == piece.size()) break;
            double stop = next_tab(x);
            if (index[e] != SIZE_MAX) l.places[s.at[index[e]]] = { x, stop };
            x = stop;
            if (e < visible) end = x;
            i = e + 1;
        }
        l.width = end;
        o.lines.push_back(std::move(l));
        size_t last = cuts[c].to < cuts[c].next || c + 1 < cuts.size() ? cuts[c].next : o.lines.back().to;
        if (over && f.trimming && c + 1 == cuts.size()) last = o.lines.back().to;
        o.fitted = last >= s.at.size() ? s.length : s.at[last];
    }

    // The box, and each line in it.
    double widest = 0;
    for (auto &l : o.lines) widest = std::max(widest, l.width);
    o.w = widest + lead + trail;
    if (!endless && !(f.flags & (NoWrap | NoClip))) o.w = std::min(o.w, wide);
    o.h = double(o.lines.size()) * line + extra;
    if (high > 0 && !(f.flags & NoClip)) o.h = std::min(o.h, high);
    INT align = right ? 2 - f.align : f.align;
    auto placed = [](INT how, double room, double size) { return how == 1 ? (room - size) / 2 : how == 2 ? room - size : 0; };
    o.u = placed(align, endless ? 0 : wide, o.w);
    double block = double(o.lines.size()) * line;
    o.v = placed(f.line_align, high > 0 ? high : 0, high > 0 ? std::max(block, 0.0) : block);
    double y = o.v;
    for (auto &l : o.lines) {
        double all = l.width + lead + trail;
        l.x = placed(align, endless ? 0 : wide, all) + lead;
        l.y = y;
        y += line;
    }
    return o;
}

// Outlines.
struct Outline { Held<CTFontRef> font; CGGlyph glyph; bool operator==(const Outline &o) const { return glyph == o.glyph && CFEqual(font, o.font); } };
struct OutlineHash { size_t operator()(const Outline &o) const { return CFHash(o.font) * 31 + o.glyph; } };
std::shared_ptr<const Path> glyph_path(CTFontRef font, CGGlyph glyph) {
    static std::mutex lock;
    static std::unordered_map<Outline, std::shared_ptr<const Path>, OutlineHash> known;
    CFRetain(font);
    Outline key{ Held<CTFontRef>(font), glyph };
    std::lock_guard g(lock);
    auto i = known.find(key);
    if (i != known.end()) return i->second;
    auto p = std::make_shared<Path>();
    p->fill = FillWinding;
    Held<CGPathRef> c(CTFontCreatePathForGlyph(font, glyph, nullptr));
    if (c) CGPathApplyWithBlock(c, ^(const CGPathElement *e) {
        auto at = [&](int k) { return PointF{ REAL(e->points[k].x), REAL(e->points[k].y) }; };
        switch (e->type) {
            case kCGPathElementMoveToPoint: p->start(at(0)); break;
            case kCGPathElementAddLineToPoint: p->line(at(0)); break;
            case kCGPathElementAddQuadCurveToPoint: {
                Pt a = pt(p->points.back()), b = pt(at(0)), d = pt(at(1));
                p->bezier(pf(a + (b - a) * (2 / 3.0)), pf(d + (b - d) * (2 / 3.0)), at(1));
                break;
            }
            case kCGPathElementAddCurveToPoint: p->bezier(at(0), at(1), at(2)); break;
            case kCGPathElementCloseSubpath: p->close(); break;
        }
    });
    if (known.size() > 4096) known.clear();
    return known.emplace(std::move(key), p).first->second;
}
void add_shape(Shape &to, const Face &face, CTFontRef font, CGGlyph glyph, const Xform &m) {
    auto p = glyph_path(font, glyph);
    if (p->points.empty()) return;
    // A face of another em, one that stands in for a character that the font hasn't got, is as large as the font.
    Shape s = shape_of(*p, m);
    if (face.embolden) { Pt by = m.vector({ face.em / 30.0, 0 }); size_t n = s.polygons.size(); for (size_t i = 0; i < n; i++) { auto q = s.polygons[i]; for (auto &v : q) v = v + by; s.polygons.push_back(std::move(q)); } }
    to.polygons.insert(to.polygons.end(), std::make_move_iterator(s.polygons.begin()), std::make_move_iterator(s.polygons.end()));
}

// Glyphs that are pictures.
struct FromPicture : Paint {
    Box box;
    std::vector<ARGB> at;
    void row(int x, int y, int n, ARGB *to) override { for (int i = 0; i < n; i++) { int u = x + i - box.l, v = y - box.t; to[i] = u >= 0 && v >= 0 && u < box.w() && v < box.h() ? plain(at[size_t(v) * size_t(box.w()) + size_t(u)]) : 0; } }
};
bool colored(CTFontRef f) { return CTFontGetSymbolicTraits(f) & kCTFontColorGlyphsTrait; }
void draw_picture(Graphics &g, CTFontRef font, CGGlyph glyph, const Xform &m) {
    CGRect r = CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationDefault, &glyph, nullptr, 1);
    Shape s;
    s.add({ m({ r.origin.x, r.origin.y }), m({ CGRectGetMaxX(r), r.origin.y }), m({ CGRectGetMaxX(r), CGRectGetMaxY(r) }), m({ r.origin.x, CGRectGetMaxY(r) }) });
    Box b = bounds_of(s);
    FromPicture p;
    p.box = Box{ b.l - 1, b.t - 1, b.r + 1, b.b + 1 } & g.bounds();
    if (p.box.empty()) return;
    p.at.resize(size_t(p.box.w()) * size_t(p.box.h()));
    Held<CGContextRef> c(CGBitmapContextCreate(p.at.data(), size_t(p.box.w()), size_t(p.box.h()), 8, size_t(p.box.w()) * 4, srgb(), uint32_t(kCGImageAlphaPremultipliedFirst) | uint32_t(kCGBitmapByteOrder32Little)));
    CGContextTranslateCTM(c, -p.box.l, p.box.b);
    CGContextScaleCTM(c, 1, -1);
    CGContextConcatCTM(c, m.cg());
    CGPoint zero{};
    CTFontDrawGlyphs(font, &glyph, &zero, 1, c);
    fill_scans(g, Scans::of(p.box), p, false);
}

// Letters to draw: each is a mask that is kept for the next time, at an eighth of a pixel, or a shape if it is large.
struct Letters {
    struct Key {
        Outline of;
        std::array<float, 4> m;
        uint8_t x, y, bold;
        bool operator==(const Key &o) const { return m == o.m && x == o.x && y == o.y && bold == o.bold && of == o.of; }
    };
    struct KeyHash { size_t operator()(const Key &k) const { size_t h = OutlineHash()(k.of) * 31 + k.x * 8u + k.y; for (float v : k.m) h = h * 31 + std::hash<float>()(v); return h; } };
    struct One { std::shared_ptr<const Mask> mask; int x, y; };
    std::vector<One> all;
    Shape rest;
    Letters() { rest.winding = true; }
    void add(const Face &face, CTFontRef font, CGGlyph glyph, const Xform &m) {
        double size = CTFontGetSize(font) * std::max(length({ m.a, m.b }), length({ m.c, m.d }));
        if (!(size < 200) || !(std::abs(m.e) < 1e7) || !(std::abs(m.f) < 1e7)) { add_shape(rest, face, font, glyph, m); return; }
        double e = std::floor(m.e * 8 + 0.5) / 8, f = std::floor(m.f * 8 + 0.5) / 8, x = std::floor(e), y = std::floor(f);
        static std::mutex lock;
        static std::unordered_map<Key, std::shared_ptr<const Mask>, KeyHash> known;
        CFRetain(font);
        Key key{ { Held<CTFontRef>(font), glyph }, { float(m.a), float(m.b), float(m.c), float(m.d) }, uint8_t((e - x) * 8), uint8_t((f - y) * 8), uint8_t(face.embolden) };
        {
            std::lock_guard g(lock);
            if (auto i = known.find(key); i != known.end()) { if (!i->second->box.empty()) all.push_back({ i->second, int(x), int(y) }); return; }
        }
        Shape s;
        s.winding = true;
        add_shape(s, face, font, glyph, { m.a, m.b, m.c, m.d, e - x, f - y });
        auto mask = std::make_shared<const Mask>(s.polygons.empty() ? Mask{} : cover(s, { -4096, -4096, 4096, 4096 }));
        if (!mask->box.empty()) all.push_back({ mask, int(x), int(y) });
        std::lock_guard g(lock);
        if (known.size() > 8192) known.clear();
        known.emplace(std::move(key), std::move(mask));
    }
    Mask mask(const Box &within) const {
        Mask m = rest.polygons.empty() ? Mask{} : cover(rest, within);
        Box whole = m.box;
        for (auto &o : all) {
            Box b = Box{ o.mask->box.l + o.x, o.mask->box.t + o.y, o.mask->box.r + o.x, o.mask->box.b + o.y } & within;
            if (b.empty()) continue;
            whole = whole.empty() ? b : Box{ std::min(whole.l, b.l), std::min(whole.t, b.t), std::max(whole.r, b.r), std::max(whole.b, b.b) };
        }
        if (whole.empty()) return {};
        Mask out;
        out.box = whole;
        out.a.assign(size_t(whole.w()) * size_t(whole.h()), 0);
        auto put = [&](const Mask &from, int x, int y) {
            Box b = Box{ from.box.l + x, from.box.t + y, from.box.r + x, from.box.b + y } & whole;
            for (int v = b.t; v < b.b; v++) {
                const uint8_t *s = from.row(v - y) + (b.l - x - from.box.l);
                uint8_t *d = &out.a[size_t(v - whole.t) * size_t(whole.w()) + size_t(b.l - whole.l)];
                for (int i = 0; i < b.r - b.l; i++) d[i] = uint8_t(s[i] + d[i] - over255(uint32_t(s[i]) * d[i]));
            }
        };
        if (!m.box.empty()) put(m, 0, 0);
        for (auto &o : all) put(*o.mask, o.x, o.y);
        return out;
    }
};

// Letters in a brush, as the rendering hint says.
void ink(Graphics &g, const Letters &s, const Brush &b) {
    Mask m = s.mask(g.bounds());
    if (m.box.empty()) return;
    if (g.s.hint == 1 || g.s.hint == 2) for (auto &a : m.a) a = a > 112 ? 255 : 0;
    else {
        // Contrast: darker letters stay as they are, and light ones on dark get no heavier.
        static const auto curve = [] { std::array<std::array<uint8_t, 256>, 13> t; for (size_t c = 0; c < 13; c++) for (size_t i = 0; i < 256; i++) t[c][i] = byte(255 * std::pow(double(i) / 255, 1 / (1 + double(c) * 0.04))); return t; }();
        auto &t = curve[std::min(g.s.contrast, 12u)];
        for (auto &a : m.a) a = t[a];
    }
    fill_mask(g, m, *paint_of(b, g, m.box));
}
// Letters that stand upright have their line on whole pixels, and without gray each letter too.
Xform fitted(const Graphics &g, Xform m) {
    if (g.s.hint == 2 || g.s.hint == 4) return m;
    if (std::abs(m.b) < 1e-9 && m.d < 0) { m.f = std::round(m.f); if (g.s.hint == 1) m.e = std::round(m.e); }
    else if (std::abs(m.a) < 1e-9) { m.e = std::round(m.e); if (g.s.hint == 1) m.f = std::round(m.f); }
    return m;
}
void add_bar(Shape &to, const Xform &m, double from, double end, double y, double thick) { to.add({ m({ from, y }), m({ end, y }), m({ end, y - thick }), m({ from, y - thick }) }); }
double least_bar(const Xform &m, double thick) { double k = std::sqrt(std::abs(m.det())); return k > 0 ? std::max(thick, 1 / k) : thick; }
Xform upright(Xform m, const Face &f) { if (f.slant) { m.c -= f.slant * m.a; m.d -= f.slant * m.b; } return m; }
const StringFormat PLAIN{};
}

Shape glyph_shape(const Font &font, CGGlyph g) { Shape s; s.winding = true; add_shape(s, *font.face(), font.face()->font, g, {}); return s; }

Status draw_string(Graphics &g, const WCHAR *text, INT n, const Font &font, const RectF &layout, const StringFormat *format, const Brush *brush) {
    const StringFormat &f = format ? *format : PLAIN;
    if (g.recorder) { g.recorder->state(g); g.recorder->string(g, text, n, font, layout, format, *brush); return Ok; }
    const Face *face = font.face();
    Layout l = lay_out(text, n, face, font.pixels(g.dpi_y, g.s.page.d), layout, f);
    if (l.lines.empty()) return Ok;
    Region keep = g.s.clip;
    bool clips = !(f.flags & NoClip) && (layout.Width > 0 || layout.Height > 0);
    if (clips) {
        RectF r = layout;
        if (!(r.Width > 0)) { r.X = -FARTHEST; r.Width = 2 * FARTHEST; }
        if (!(r.Height > 0)) { r.Y = -FARTHEST; r.Height = 2 * FARTHEST; }
        Region c;
        c.root = Region::of(r);
        c.transform(g.world());
        g.s.clip.combine(c.root, CombineIntersect);
        g.clip_changed();
    }
    Xform world = g.world();
    Letters s;
    for (auto &line : l.lines) {
        for (auto &p : line.glyphs) {
            Xform m = fitted(g, then(l.glyph(line, p.x, p.y), world));
            if (colored(p.font)) draw_picture(g, p.font, p.glyph, m); else s.add(*face, p.font, p.glyph, m);
        }
        Xform m = upright(fitted(g, then(l.glyph(line, 0, 0), world)), *face);
        double thick = least_bar(m, face->thickness), end = line.width / l.scale;
        if (font.style & StyleUnderline) add_bar(s.rest, m, 0, end, face->underline + thick / 2, thick);
        if (font.style & StyleStrikeout) add_bar(s.rest, m, 0, end, face->ascent * 0.3 + thick / 2, thick);
        for (auto &h : line.marks) add_bar(s.rest, m, h.first, h.second, face->underline + thick / 2, thick);
    }
    ink(g, s, *brush);
    if (clips) { g.s.clip = keep; g.clip_changed(); }
    return Ok;
}
GDIP(GdipDrawString, Graphics *g, const WCHAR *text, INT n, const Font *font, const RectF *layout, const StringFormat *format, const Brush *brush) {
    NEED(good(g) && text && n >= -1 && good(font) && layout && good(brush) && (!format || good(format)));
    if (g->busy) return ObjectBusy;
    return n ? draw_string(*g, text, n, *font, *layout, format, brush) : Ok;
}
GDIP(GdipMeasureString, Graphics *g, const WCHAR *text, INT n, const Font *font, const RectF *layout, const StringFormat *format, RectF *out, INT *fitted, INT *lines) {
    NEED(good(g) && text && n >= -1 && good(font) && layout && out && (!format || good(format)));
    if (g->busy) return ObjectBusy;
    Layout l = lay_out(text, n, font->face(), font->pixels(g->dpi_y, g->s.page.d), *layout, format ? *format : PLAIN);
    if (fitted) *fitted = INT(l.fitted);
    if (lines) *lines = INT(l.lines.size());
    if (l.lines.empty()) { *out = { layout->X, layout->Y, 0, 0 }; return Ok; }
    if (!l.vertical) *out = { REAL(layout->X + l.u), REAL(layout->Y + l.v), REAL(l.w), REAL(l.h) };
    else *out = { REAL(l.reversed ? layout->X + layout->Width - l.v - l.h : layout->X + l.v), REAL(layout->Y + l.u), REAL(l.h), REAL(l.w) };
    return Ok;
}
GDIP(GdipMeasureCharacterRanges, Graphics *g, const WCHAR *text, INT n, const Font *font, const RectF *layout, const StringFormat *format, INT count, mbi::in<Region *, mbi::times(6)> regions) {
    Region *const *out = regions;
    NEED(good(g) && text && n >= -1 && good(font) && layout && good(format) && out && size_t(count) >= format->ranges.size());
    if (g->busy) return ObjectBusy;
    Layout l = lay_out(text, n, font->face(), font->pixels(g->dpi_y, g->s.page.d), *layout, *format);
    INT length = n < 0 ? INT(std::char_traits<char16_t>::length(text)) : n;
    double line = font->face()->spacing * l.scale;
    for (size_t i = 0; i < format->ranges.size(); i++) {
        NEED(good(out[i]));
        CharacterRange r = format->ranges[i];
        if (r.Length < 0) { r.First += r.Length; r.Length = -r.Length; }
        NEED(r.First >= 0 && r.First + r.Length <= length);
        NodeRef all = Region::nothing();
        for (auto &q : l.lines) {
            // Characters side by side make one rectangle.
            std::vector<std::pair<double, double>> parts;
            for (auto p = q.places.lower_bound(size_t(r.First)); p != q.places.end() && p->first < size_t(r.First + r.Length); ++p) if (p->second.second > p->second.first) parts.push_back(p->second);
            std::sort(parts.begin(), parts.end());
            for (size_t k = 0; k < parts.size();) {
                auto [from, to] = parts[k++];
                while (k < parts.size() && parts[k].first <= to + 0.01) to = std::max(to, parts[k++].second);
                Pt a = l.at(q.x + from, q.y), b = l.at(q.x + to, q.y + line);
                Region one;
                one.root = all;
                one.combine(Region::of(RectF{ REAL(std::min(a.x, b.x)), REAL(std::min(a.y, b.y)), REAL(std::abs(b.x - a.x)), REAL(std::abs(b.y - a.y)) }), CombineUnion);
                all = one.root;
            }
        }
        out[i]->root = all;
    }
    return Ok;
}

Status add_string(Path &p, const WCHAR *text, INT n, const Family &family, INT style, REAL em, const RectF &layout, const StringFormat *format, double) {
    const Face *face = family.face(style);
    if (!face) return FontStyleNotFound;
    Layout l = lay_out(text, n, face, em, layout, format ? *format : PLAIN);
    auto bar = [&](const Xform &m, double from, double to, double y, double thick) { PointF q[4] = { pf(m({ from, y })), pf(m({ to, y })), pf(m({ to, y - thick })), pf(m({ from, y - thick })) }; p.polygon(q, 4); };
    for (auto &line : l.lines) {
        for (auto &q : line.glyphs) {
            Path o = *glyph_path(q.font, q.glyph);
            if (o.points.empty()) continue;
            o.transform(l.glyph(line, q.x, q.y));
            p.add(o, false);
        }
        Xform m = upright(l.glyph(line, 0, 0), *face);
        double end = line.width / l.scale, thick = face->thickness;
        if (style & StyleUnderline) bar(m, 0, end, face->underline + thick / 2, thick);
        if (style & StyleStrikeout) bar(m, 0, end, face->ascent * 0.3 + thick / 2, thick);
        for (auto &h : line.marks) bar(m, h.first, h.second, face->underline + thick / 2, thick);
    }
    p.open = false;
    return Ok;
}

// Driver strings: glyphs or characters, each where the program says.
namespace { struct Driven { std::vector<Placed> all; double width = 0; }; }
static Driven driven(const uint16_t *text, INT n, const Face &face, double k, const PointF *at, INT flags) {
    size_t count = n < 0 ? std::char_traits<char16_t>::length(reinterpret_cast<const char16_t *>(text)) : size_t(n);
    std::vector<CGGlyph> g(text, text + count);
    if (flags & 1) CTFontGetGlyphsForCharacters(face.font, reinterpret_cast<const UniChar *>(text), g.data(), CFIndex(count));
    std::vector<CGSize> d(count);
    CTFontGetAdvancesForGlyphs(face.font, flags & 2 ? kCTFontOrientationVertical : kCTFontOrientationHorizontal, g.data(), d.data(), CFIndex(count));
    Driven o;
    double x = 0, y = 0;
    for (size_t i = 0; i < count; i++) {
        if (flags & 1 && text[i] >= 0xDC00 && text[i] < 0xE000) continue;
        PointF p = flags & 4 ? at[0] : at[i];
        CFRetain(face.font);
        o.all.push_back({ Held<CTFontRef>(face.font), g[i], p.X + x, p.Y + y });
        if (flags & 4) { if (flags & 2) y += (d[i].height ? std::abs(d[i].height) : d[i].width) * k; else x += d[i].width * k; }
        o.width = d[i].width * k;
    }
    return o;
}
Status draw_driver_string(Graphics &g, const uint16_t *text, INT n, const Font &font, const Brush &brush, const PointF *at, INT flags, const Xform *m) {
    if (g.recorder) { g.recorder->state(g); g.recorder->driver_string(g, text, n, font, brush, at, flags, m); return Ok; }
    const Face &face = *font.face();
    double k = font.pixels(g.dpi_y, g.s.page.d) / face.em;
    Letters s;
    Xform by = m ? *m : Xform{};
    for (auto &p : driven(text, n, face, k, at, flags).all) {
        Xform x = then(then(then(Xform{ k, 0, face.slant * k, -k, 0, 0 }, Xform{ by.a, by.b, by.c, by.d, 0, 0 }), moved(p.x + by.e, p.y + by.f)), g.world());
        x = fitted(g, x);
        if (colored(p.font)) draw_picture(g, p.font, p.glyph, x); else s.add(face, p.font, p.glyph, x);
    }
    ink(g, s, brush);
    return Ok;
}
GDIP(GdipDrawDriverString, Graphics *g, const uint16_t *text, INT n, const Font *font, const Brush *brush, const PointF *at, INT flags, const Matrix *m) {
    NEED(good(g) && text && n >= -1 && good(font) && good(brush) && at && (!m || good(m)));
    if (g->busy) return ObjectBusy;
    return n ? draw_driver_string(*g, text, n, *font, *brush, at, flags, m ? &m->m : nullptr) : Ok;
}
GDIP(GdipMeasureDriverString, Graphics *g, const uint16_t *text, INT n, const Font *font, const PointF *at, INT flags, const Matrix *m, RectF *out) {
    NEED(good(g) && text && n >= -1 && good(font) && at && out && (!m || good(m)));
    const Face &face = *font->face();
    double k = font->pixels(g->dpi_y, g->s.page.d) / face.em, l = INFINITY, t = INFINITY, r = -INFINITY, b = -INFINITY;
    Xform by = m ? m->m : Xform{};
    for (auto &p : driven(text, n, face, k, at, flags).all) {
        CGSize d;
        CTFontGetAdvancesForGlyphs(p.font, kCTFontOrientationHorizontal, &p.glyph, &d, 1);
        double up = -face.ascent * k, down = up + face.spacing * k;
        for (Pt c : { Pt{ 0, up }, Pt{ d.width * k, up }, Pt{ 0, down }, Pt{ d.width * k, down } }) { Pt q = by.vector(c) + Pt{ p.x + by.e, p.y + by.f }; l = std::min(l, q.x); r = std::max(r, q.x); t = std::min(t, q.y); b = std::max(b, q.y); }
    }
    *out = l > r ? RectF{} : RectF{ REAL(l), REAL(t), REAL(r - l), REAL(b - t) };
    return Ok;
}
