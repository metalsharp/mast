// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll's text analysis: the bidirectional algorithm from Unicode's annex 9, line breaks from Core Foundation,
// glyphs from Core Text.
#include "dwtext.hpp"
#include <algorithm>
#include <cmath>

#include "unicode.inc"

namespace dw {

template <class T, size_t N> static size_t range_of(const T (&table)[N], uint32_t c) {
    return size_t(std::upper_bound(table, table + N, c, [](uint32_t v, const T &r) { return v < r.first; }) - table) - 1;
}
enum : uint8_t { L, R, AL, EN, ES, ET, AN, CS, NSM, BN, B, S, WS, ON, LRE, LRO, RLE, RLO, PDF, LRI, RLI, FSI, PDI };
static uint8_t direction(uint32_t c) { return directions[range_of(directions, c)].kind; }

bool newline(UINT c) { return (c >= 0xA && c <= 0xD) || c == 0x85 || c == 0x2028 || c == 0x2029; }
bool white(UINT c) { return c == ' ' || (c >= 9 && c <= 0xD) || c == 0x85 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A && c != 0x2007) || c == 0x2028 || c == 0x2029 || c == 0x205F || c == 0x3000; }
bool unseen(UINT c) { return c < 0x20 || (c >= 0x7F && c < 0xA0) || c == 0x200B || (c >= 0x200E && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || c == 0xFEFF; }
bool upright(UINT c) {
    return (c >= 0x1100 && c <= 0x11FF) || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7FF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F)
        || (c >= 0xFF01 && c <= 0xFF60) || (c >= 0xFFE0 && c <= 0xFFE7) || (c >= 0x1F300 && c <= 0x1FAFF) || (c >= 0x20000 && c <= 0x3FFFD);
}

// Scripts.

const char *script_code(uint16_t script, UINT &number) {
    if (script >= std::size(script_names)) script = 0;
    number = script_names[script].number;
    return script_names[script].iso;
}
bool script_simple(uint16_t s) { return s <= 5 || s == 26 || (s >= 35 && s <= 39) || s >= 56; }
std::vector<uint16_t> scripts_of(const WCHAR *t, size_t n) {
    std::vector<uint16_t> out(n);
    uint16_t now = 0;
    size_t open = 0;                                    // from here on nothing has had a script yet
    for (size_t i = 0, units; i < n; i += units) {
        uint16_t s = script_ranges[range_of(script_ranges, code_at(t, i, n, &units))].script;
        if (s > 1) { if (!now) std::fill(out.begin() + ptrdiff_t(open), out.begin() + ptrdiff_t(i), s); now = s; }
        for (size_t k = 0; k < units; k++) out[i + k] = now;
        if (newline(t[i])) { now = 0; open = i + 1; }
    }
    return out;
}

// Directions. The rules' names are the annex's.

namespace {
struct Paragraph {
    std::vector<uint8_t> kind, first, level;            // of each character: its class as it changes, its own, its level
    std::vector<uint32_t> code;
    uint8_t base;
    static bool gone(uint8_t k) { return k == BN || (k >= LRE && k <= PDF); }

    void embed(std::vector<uint8_t> *asked) {
        struct Entry { uint8_t level, override; bool isolate; };
        std::vector<Entry> stack{ { base, ON, false } };
        int over_isolates = 0, over_embeddings = 0, isolates = 0;
        auto next = [](uint8_t l, bool right) { return uint8_t(right ? (l + 1) | 1 : (l + 2) & ~1); };
        for (size_t i = 0; i < kind.size(); i++) {
            uint8_t k = kind[i];
            Entry &top = stack.back();
            if (k == FSI) {
                int depth = 0;
                bool right = false;
                for (size_t j = i + 1; j < kind.size(); j++) {
                    uint8_t o = first[j];
                    if (o == LRI || o == RLI || o == FSI) depth++;
                    else if (o == PDI && depth-- == 0) break;
                    else if (!depth && (o == L || o == R || o == AL)) { right = o != L; break; }
                }
                k = right ? RLI : LRI;
            }
            switch (k) {
            case RLE: case LRE: case RLO: case LRO: {
                level[i] = top.level;
                uint8_t l = next(top.level, k == RLE || k == RLO);
                if (l <= 125 && !over_isolates && !over_embeddings) stack.push_back({ l, k == RLO ? R : k == LRO ? L : ON, false });
                else if (!over_isolates) over_embeddings++;
                break;
            }
            case RLI: case LRI: {
                level[i] = top.level;
                if (top.override != ON) kind[i] = top.override;
                uint8_t l = next(top.level, k == RLI);
                if (l <= 125 && !over_isolates && !over_embeddings) { isolates++; stack.push_back({ l, ON, true }); }
                else over_isolates++;
                break;
            }
            case PDI:
                if (over_isolates) over_isolates--;
                else if (isolates) {
                    over_embeddings = 0;
                    while (!stack.back().isolate) stack.pop_back();
                    stack.pop_back();
                    isolates--;
                }
                level[i] = stack.back().level;
                if (stack.back().override != ON) kind[i] = stack.back().override;
                break;
            case PDF:
                level[i] = top.level;
                if (over_isolates) {}
                else if (over_embeddings) over_embeddings--;
                else if (!top.isolate && stack.size() >= 2) stack.pop_back();
                break;
            case B: level[i] = base; break;
            case BN: level[i] = top.level; break;
            default:
                level[i] = top.level;
                if (top.override != ON) kind[i] = top.override;
            }
        }
        if (asked) *asked = level;
    }

    void sequence(const std::vector<size_t> &at, uint8_t before, uint8_t after) {
        size_t n = at.size();
        uint8_t l = level[at[0]], own = l & 1 ? R : L;
        auto k = [&](size_t i) -> uint8_t & { return kind[at[i]]; };
        // W1 to W7.
        for (size_t i = 0; i < n; i++) if (k(i) == NSM) { uint8_t p = i ? k(i - 1) : before; uint8_t f = i ? first[at[i - 1]] : ON; k(i) = i && (f == LRI || f == RLI || f == FSI || f == PDI) ? uint8_t(ON) : p; }
        uint8_t strong = before;
        for (size_t i = 0; i < n; i++) { uint8_t c = k(i); if (c == L || c == R || c == AL) strong = c; else if (c == EN && strong == AL) k(i) = AN; }
        for (size_t i = 0; i < n; i++) if (k(i) == AL) k(i) = R;
        for (size_t i = 1; i + 1 < n; i++) {
            if (k(i) == ES && k(i - 1) == EN && k(i + 1) == EN) k(i) = EN;
            else if (k(i) == CS && k(i - 1) == k(i + 1) && (k(i - 1) == EN || k(i - 1) == AN)) k(i) = k(i - 1);
        }
        for (size_t i = 0; i < n; i++) if (k(i) == ET) {
            size_t e = i;
            while (e < n && k(e) == ET) e++;
            if ((i && k(i - 1) == EN) || (e < n && k(e) == EN)) for (size_t j = i; j < e; j++) k(j) = EN;
            i = e - 1;
        }
        for (size_t i = 0; i < n; i++) if (k(i) == ES || k(i) == ET || k(i) == CS) k(i) = ON;
        strong = before;
        for (size_t i = 0; i < n; i++) { uint8_t c = k(i); if (c == L || c == R) strong = c; else if (c == EN && strong == L) k(i) = L; }
        // N0: brackets that belong together.
        struct Pair { size_t open, close; };
        std::vector<Pair> pairs;
        std::vector<std::pair<uint32_t, size_t>> open;
        for (size_t i = 0; i < n && open.size() < 63; i++) {
            if (k(i) != ON) continue;
            uint32_t c = code[at[i]];
            if (c == 0x2329) c = 0x3008;
            if (c == 0x232A) c = 0x3009;
            for (auto &b : bracket_pairs) {
                if (b.open == c) { open.push_back({ b.close, i }); break; }
                if (b.close != c) continue;
                for (size_t j = open.size(); j-- > 0;) if (open[j].first == c) { pairs.push_back({ open[j].second, i }); open.resize(j); break; }
                break;
            }
        }
        std::sort(pairs.begin(), pairs.end(), [](const Pair &a, const Pair &b) { return a.open < b.open; });
        auto strength = [&](uint8_t c) -> uint8_t { return c == EN || c == AN || c == R ? R : c == L ? L : ON; };
        for (auto &p : pairs) {
            bool same = false, against = false;
            for (size_t i = p.open + 1; i < p.close; i++) { uint8_t s = strength(k(i)); if (s == own) same = true; else if (s != ON) against = true; }
            uint8_t set = ON;
            if (same) set = own;
            else if (against) {
                uint8_t context = before;
                for (size_t i = p.open; i-- > 0;) if (uint8_t s = strength(k(i)); s != ON) { context = s; break; }
                set = context != own ? context : own;
            }
            if (set == ON) continue;
            for (size_t i : { p.open, p.close }) { k(i) = set; for (size_t j = i + 1; j < n && first[at[j]] == NSM; j++) k(j) = set; }
        }
        // N1 and N2.
        auto neutral = [](uint8_t c) { return c == B || c == S || c == WS || c == ON || c == LRI || c == RLI || c == FSI || c == PDI; };
        for (size_t i = 0; i < n; i++) if (neutral(k(i))) {
            size_t e = i;
            while (e < n && neutral(k(e))) e++;
            uint8_t a = i ? strength(k(i - 1)) : before, b = e < n ? strength(k(e)) : after;
            for (size_t j = i; j < e; j++) k(j) = a == b ? a : own;
            i = e - 1;
        }
        for (size_t i = 0; i < n; i++) {
            uint8_t c = k(i);
            if (l & 1) { if (c == L || c == EN || c == AN) level[at[i]] = uint8_t(l + 1); }
            else if (c == R) level[at[i]] = uint8_t(l + 1);
            else if (c == EN || c == AN) level[at[i]] = uint8_t(l + 2);
        }
    }

    void resolve(std::vector<uint8_t> *asked) {
        level.assign(kind.size(), base);
        first = kind;
        embed(asked);
        std::vector<uint8_t> given = level;
        // X10: the runs of one level, joined over what is isolated.
        std::vector<size_t> kept;
        for (size_t i = 0; i < kind.size(); i++) if (!gone(first[i])) kept.push_back(i);
        std::vector<std::vector<size_t>> runs;
        for (size_t i = 0; i < kept.size(); i++) {
            if (!i || given[kept[i]] != given[kept[i - 1]]) runs.emplace_back();
            runs.back().push_back(kept[i]);
        }
        auto opens = [&](size_t i) { return first[i] == LRI || first[i] == RLI || first[i] == FSI; };
        std::vector<int> waiting;                       // sequences whose isolate is open
        std::vector<std::vector<size_t>> sequences;
        for (auto &r : runs) {
            size_t to;
            if (first[r[0]] == PDI && !waiting.empty()) { to = size_t(waiting.back()); waiting.pop_back(); sequences[to].insert(sequences[to].end(), r.begin(), r.end()); }
            else { to = sequences.size(); sequences.push_back(r); }
            if (opens(r.back())) waiting.push_back(int(to));
        }
        std::vector<size_t> place(kind.size());
        for (size_t i = 0; i < kept.size(); i++) place[kept[i]] = i;
        for (auto &s : sequences) {
            size_t a = place[s[0]], b = place[s.back()];
            uint8_t l = given[s[0]];
            uint8_t before = a ? given[kept[a - 1]] : base, after = opens(s.back()) || b + 1 >= kept.size() ? base : given[kept[b + 1]];
            sequence(s, std::max(l, before) & 1 ? R : L, std::max(l, after) & 1 ? R : L);
        }
        // Those that are gone go with what is before them; L1: separators and the white space before them don't turn.
        for (size_t i = 0; i < kind.size(); i++) if (gone(first[i])) level[i] = i ? level[i - 1] : base;
        for (size_t i = 0; i < kind.size(); i++) if (first[i] == B || first[i] == S) {
            level[i] = base;
            for (size_t j = i; j-- > 0 && (first[j] == WS || gone(first[j]) || (first[j] >= LRI && first[j] <= PDI));) level[j] = base;
        }
    }
};
}
std::vector<uint8_t> levels_of(const WCHAR *t, size_t n, uint8_t base, std::vector<uint8_t> *asked) {
    std::vector<uint8_t> out(n, base);
    if (asked) asked->assign(n, base);
    bool plain = !(base & 1);
    for (size_t i = 0; i < n && plain; i++) plain = t[i] < 0x590;
    if (plain) return out;
    for (size_t from = 0; from < n;) {
        Paragraph p;
        p.base = base;
        std::vector<size_t> place;
        size_t i = from;
        for (size_t units; i < n; i += units) {
            uint32_t c = code_at(t, i, n, &units);
            uint8_t k = direction(c);
            p.code.push_back(c);
            p.kind.push_back(k);
            place.push_back(i);
            if (k == B) { i += units; if (c == 0xD && i < n && t[i] == 0xA) { p.code.push_back(0xA); p.kind.push_back(BN); place.push_back(i++); } break; }
        }
        std::vector<uint8_t> marks;
        p.resolve(asked ? &marks : nullptr);
        for (size_t k = 0; k < place.size(); k++) for (size_t j = place[k]; j < (k + 1 < place.size() ? place[k + 1] : i); j++) { out[j] = p.level[k]; if (asked) (*asked)[j] = marks[k]; }
        from = i;
    }
    return out;
}

// Line breaks.

std::vector<uint8_t> breaks_of(const WCHAR *t, size_t n, const std::u16string &locale) {
    std::vector<uint8_t> after(n, MAY_NOT_BREAK), out(n);
    if (!n) return out;
    CF<CFStringRef> text = CFStringCreateWithCharactersNoCopy(nullptr, reinterpret_cast<const UniChar *>(t), CFIndex(n), kCFAllocatorNull);
    CF<CFLocaleRef> l = locale.empty() ? nullptr : CFLocaleCreate(nullptr, cf_text(locale));
    CF<CFStringTokenizerRef> k = CFStringTokenizerCreate(nullptr, text, CFRangeMake(0, CFIndex(n)), kCFStringTokenizerUnitLineBreak, l);
    while (k && CFStringTokenizerAdvanceToNextToken(k)) {
        CFRange r = CFStringTokenizerGetCurrentTokenRange(k);
        if (r.location + r.length > 0 && size_t(r.location + r.length) <= n) after[size_t(r.location + r.length) - 1] = CAN_BREAK;
    }
    for (size_t i = 0; i < n; i++) {
        if (newline(t[i])) after[i] = t[i] == 0xD && i + 1 < n && t[i + 1] == 0xA ? MAY_NOT_BREAK : MUST_BREAK;
        else if (i + 1 < n && (white(t[i + 1]) || (t[i + 1] >= 0xDC00 && t[i + 1] < 0xE000))) after[i] = MAY_NOT_BREAK;
        else if (white(t[i]) && i + 1 < n) after[i] = CAN_BREAK;
    }
    if (after[n - 1] != MUST_BREAK) after[n - 1] = CAN_BREAK;
    for (size_t i = 0; i < n; i++) out[i] = uint8_t((i ? after[i - 1] : 0) | after[i] << 2 | (white(t[i]) ? BREAK_WHITE : 0) | (t[i] == 0xAD ? BREAK_HYPHEN : 0));
    return out;
}

// Numbers.

Digits digits_of(UINT method, const WCHAR *locale, bool ignore) {
    Digits d;
    if (method == 2) return d;                          // DWRITE_NUMBER_SUBSTITUTION_METHOD_NONE
    std::string l = narrow(locale);
    if (l.empty() || method == 0) if (l.empty()) { CF<CFLocaleRef> now = CFLocaleCopyCurrent(); l = narrow(text_of(CFLocaleGetIdentifier(now)).c_str()); }
    for (auto &c : l) c = c >= 'A' && c <= 'Z' ? char(c + 32) : c == '_' ? '-' : c;
    static const struct { const char *language; WCHAR zero; } national[] = {
        { "ar", 0x660 }, { "fa", 0x6F0 }, { "ur", 0x6F0 }, { "ps", 0x6F0 }, { "hi", 0x966 }, { "mr", 0x966 }, { "ne", 0x966 }, { "sa", 0x966 }, { "kok", 0x966 }, { "bn", 0x9E6 }, { "as", 0x9E6 },
        { "pa", 0xA66 }, { "gu", 0xAE6 }, { "or", 0xB66 }, { "ta", 0xBE6 }, { "te", 0xC66 }, { "kn", 0xCE6 }, { "ml", 0xD66 }, { "th", 0xE50 }, { "lo", 0xED0 }, { "bo", 0xF20 }, { "my", 0x1040 }, { "km", 0x17E0 }, { "mn-mong", 0x1810 },
    };
    std::string language = l.substr(0, l.find('-'));
    for (auto &n : national) if (language == n.language || l == n.language) d.zero = n.zero;
    if (language == "ar" && (l == "ar-dz" || l == "ar-ma" || l == "ar-tn" || l == "ar-ly") && method != 3 && method != 4) d.zero = 0;
    // From the person's settings: Windows gives most languages European digits unless a country's own ones are usual.
    if (method == 0 && d.zero != 0x660 && d.zero != 0x6F0) d.zero = 0;
    if (method == 1) { d.contextual = true; if (d.zero != 0x660 && d.zero != 0x6F0) d.zero = 0; }
    if (d.zero == 0x660 || d.zero == 0x6F0) { d.point = 0x66B; d.group = 0x66C; d.percent = 0x66A; }
    (void)ignore;                                       // no person's settings differ from their locale's here
    return d;
}
std::u16string with_digits(const WCHAR *t, size_t n, const Digits &d) {
    std::u16string out(t, n);
    if (!d.zero) return out;
    bool on = !d.contextual;
    for (size_t i = 0; i < n; i++) {
        WCHAR c = t[i];
        if (d.contextual) { uint8_t k = direction(c); if (k == L) on = false; if (k == AL) on = true; }
        if (!on) continue;
        bool between = i && i + 1 < n && t[i - 1] >= '0' && t[i - 1] <= '9' && t[i + 1] >= '0' && t[i + 1] <= '9';
        if (c >= '0' && c <= '9') out[i] = WCHAR(d.zero + (c - '0'));
        else if (c == '.' && between && d.point) out[i] = d.point;
        else if (c == ',' && between && d.group) out[i] = d.group;
        else if (c == '%' && i && t[i - 1] >= '0' && t[i - 1] <= '9' && d.percent) out[i] = d.percent;
    }
    return out;
}

// Glyphs.

static CF<CTFontRef> featured(FontData &f, const std::vector<DWRITE_FONT_FEATURE> &list) {
    if (list.empty()) return f.font;
    static std::mutex lock;
    static std::map<std::pair<FontData *, std::vector<uint64_t>>, std::pair<std::weak_ptr<FontData>, CF<CTFontRef>>> known;
    std::vector<uint64_t> key;
    for (auto &x : list) key.push_back(uint64_t(x.nameTag) << 32 | x.parameter);
    std::lock_guard hold(lock);
    auto &made = known[{ &f, key }];
    if (made.first.lock().get() == &f) return made.second;
    CF<CFMutableArrayRef> all = CFArrayCreateMutable(nullptr, 0, &kCFTypeArrayCallBacks);
    for (auto &x : list) {
        char name[5] = { char(x.nameTag), char(x.nameTag >> 8), char(x.nameTag >> 16), char(x.nameTag >> 24), 0 };
        CF<CFStringRef> t = cf_text(name);
        CF<CFNumberRef> v = cf_number(x.parameter);
        if (!t) continue;
        const void *keys[] = { kCTFontOpenTypeFeatureTag, kCTFontOpenTypeFeatureValue }, *values[] = { t.get(), v.get() };
        CF<CFDictionaryRef> one = CFDictionaryCreate(nullptr, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFArrayAppendValue(all, one);
    }
    const void *keys[] = { kCTFontFeatureSettingsAttribute }, *values[] = { all.get() };
    CF<CFDictionaryRef> more = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CF<CTFontDescriptorRef> d = CTFontDescriptorCreateWithAttributes(more);
    made = { f.weak_from_this(), CTFontCreateCopyWithAttributes(f.font, f.units, nullptr, d) };
    return made.second;
}

static std::shared_ptr<Shape> make_shape(const ShapeAsk &ask) {
    auto out = std::make_shared<Shape>();
    Shape &s = *out;
    size_t n = ask.count;
    s.clusters.assign(n, 0);
    if (!n) return out;
    FontData &f = *ask.face->font;
    std::u16string text = with_digits(ask.text, n, ask.digits);
    CF<CFMutableAttributedStringRef> a = CFAttributedStringCreateMutable(nullptr, 0);
    CFAttributedStringBeginEditing(a);
    CFAttributedStringReplaceString(a, CFRangeMake(0, 0), cf_text(text));
    CFRange all = CFRangeMake(0, CFIndex(n));
    std::vector<CF<CTFontRef>> used;
    auto set_font = [&](CFRange r, std::vector<DWRITE_FONT_FEATURE> list) {
        if (ask.sideways) list.push_back({ CFSwapInt32(tag("vert")), 1 });
        used.push_back(featured(f, list));
        if (!used.back()) used.back() = f.font;
        CFAttributedStringSetAttribute(a, r, kCTFontAttributeName, used.back());
    };
    set_font(all, {});
    CFIndex at = 0;
    bool kerning = ask.kerning;
    for (auto &r : ask.features) {
        CFIndex e = std::min<CFIndex>(CFIndex(n), at + CFIndex(r.count));
        if (e > at && !r.list.empty()) set_font(CFRangeMake(at, e - at), r.list);
        for (auto &x : r.list) if (x.nameTag == CFSwapInt32(tag("kern")) && !x.parameter) kerning = false;
        at = e;
    }
    if (!kerning) CFAttributedStringSetAttribute(a, all, kCTKernAttributeName, cf_number(0));
    CFAttributedStringSetAttribute(a, all, kCTTrackingAttributeName, cf_number(0));
    if (!ask.locale.empty()) CFAttributedStringSetAttribute(a, all, kCTLanguageAttributeName, cf_text(ask.locale));
    CFAttributedStringEndEditing(a);
    int level = ask.left ? 1 : 0;
    CF<CFNumberRef> forced = CFNumberCreate(nullptr, kCFNumberIntType, &level);
    const void *keys[] = { kCTTypesetterOptionForcedEmbeddingLevel }, *values[] = { forced.get() };
    CF<CFDictionaryRef> options = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CF<CTTypesetterRef> setter = CTTypesetterCreateWithAttributedStringAndOptions(a, options);
    CF<CTLineRef> line = setter ? CTTypesetterCreateLine(setter, CFRangeMake(0, 0)) : nullptr;

    struct Glyph { uint16_t id; CFIndex text; double x, y, advance; };
    std::vector<Glyph> seen;
    CFArrayRef runs = line ? CTLineGetGlyphRuns(line) : nullptr;
    for (CFIndex i = 0; runs && i < CFArrayGetCount(runs); i++) {
        auto run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, i));
        size_t count = size_t(CTRunGetGlyphCount(run));
        std::vector<CGGlyph> g(count);
        std::vector<CGPoint> p(count);
        std::vector<CGSize> v(count);
        std::vector<CFIndex> t(count);
        CTRunGetGlyphs(run, CFRangeMake(0, 0), g.data());
        CTRunGetPositions(run, CFRangeMake(0, 0), p.data());
        CTRunGetAdvances(run, CFRangeMake(0, 0), v.data());
        CTRunGetStringIndices(run, CFRangeMake(0, 0), t.data());
        auto font = static_cast<CTFontRef>(CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName));
        bool mine = false;
        for (auto &u : used) mine |= font && (font == u.get() || CFEqual(font, u.get()));
        if (!mine && font) {
            CF<CFStringRef> x = CTFontCopyPostScriptName(font), y = CTFontCopyPostScriptName(f.font);
            mine = CFEqual(x, y) && CTFontGetGlyphCount(font) == CTFontGetGlyphCount(f.font);
        }
        if (mine) { for (size_t k = 0; k < count; k++) seen.push_back({ g[k], t[k], p[k].x, p[k].y, v[k].width }); continue; }
        // What the font hasn't is another font's here, but its own box for a missing glyph on Windows.
        CFRange r = CTRunGetStringRange(run);
        double wide = f.advance(0);
        std::vector<Glyph> none;
        for (size_t k = size_t(r.location), units; k < size_t(r.location + r.length); k += units) {
            UINT c = code_at(text.data(), k, n, &units);
            uint16_t id = f.glyph_of(c);
            if (!id && unseen(c)) id = f.glyph_of(' ');
            double w = unseen(c) ? 0 : id ? f.advance(id) : wide;
            none.push_back({ id, CFIndex(k), 0, 0, w });
        }
        if (ask.left) std::reverse(none.begin(), none.end());
        double x = count ? p[0].x : 0;
        for (auto &o : none) { o.x = x; x += o.advance; seen.push_back(o); }
    }
    // From the left to the right of the line; a run to the left is given from its first character.
    if (ask.left) std::reverse(seen.begin(), seen.end());
    std::vector<Glyph> kept;
    for (auto &g : seen) if (g.id != 0xFFFF) kept.push_back(g);
    if (kept.empty()) kept.push_back({ f.glyph_of(' '), 0, 0, 0, 0 });
    size_t m = kept.size();

    // A cluster begins at a character when all that comes before it has its glyphs before the character's.
    std::vector<CFIndex> least(m + 1, CFIndex(n));
    for (size_t i = m; i-- > 0;) least[i] = std::min(least[i + 1], kept[i].text);
    s.starts.assign(m, 0);
    CFIndex most = -1;
    std::vector<std::pair<CFIndex, size_t>> begins;
    for (size_t i = 0; i < m; i++) {
        if (!i || least[i] > most) { begins.push_back({ i ? least[i] : 0, i }); s.starts[i] = 1; }
        most = std::max(most, kept[i].text);
    }
    for (size_t b = 0; b < begins.size(); b++) {
        CFIndex e = b + 1 < begins.size() ? begins[b + 1].first : CFIndex(n);
        for (CFIndex c = begins[b].first; c < e; c++) s.clusters[size_t(c)] = uint16_t(begins[b].second);
    }
    double total = 0, pen = 0;
    for (auto &g : kept) total += g.advance;
    double edge = 0;                                    // where the first glyph's side of the line is
    if (ask.left) { edge = total; }
    for (size_t i = 0; i < m; i++) {
        Glyph &g = kept[i];
        double extra = ask.face->simulations & BOLD && g.advance > 0 && !f.fixed ? f.units / 50 : 0;
        double place = ask.left ? edge - pen - g.advance - g.x : g.x - pen;
        s.glyphs.push_back(g.id);
        if (ask.sideways) {
            s.advances.push_back(float(f.advance_down(g.id)));
            s.offsets.push_back({ 0, 0 });
        } else {
            s.advances.push_back(float(g.advance + extra));
            s.offsets.push_back({ fabs(place) < 0.01 ? 0 : float(place), fabs(g.y) < 0.01 ? 0 : float(g.y) });
        }
        pen += g.advance;
    }
    return out;
}

std::shared_ptr<const Shape> shape(const ShapeAsk &ask) {
    // A program asks for the glyphs and then for their places, and a layout for the same words again.
    struct Kept { std::string key; FontPtr font; std::shared_ptr<const Shape> made; };
    static std::mutex lock;
    static Kept kept[256];
    std::string key;
    auto add = [&](const void *p, size_t size) { key.append(static_cast<const char *>(p), size); };
    void *font = ask.face->font.get();
    uint32_t flags = ask.left | ask.sideways << 1 | ask.kerning << 2 | ask.digits.contextual << 3 | ask.face->simulations << 4 | uint32_t(ask.digits.zero) << 8;
    add(&font, sizeof font);
    add(&flags, sizeof flags);
    for (auto &r : ask.features) { add(&r.count, sizeof r.count); add(r.list.data(), r.list.size() * sizeof r.list[0]); }
    add(ask.locale.data(), 2 * ask.locale.size() + 0);
    key += '|';
    add(ask.text, 2 * ask.count);
    Kept &place = kept[std::hash<std::string>{}(key) % 256];
    {
        std::lock_guard hold(lock);
        if (place.made && place.key == key) return place.made;
    }
    auto made = make_shape(ask);
    std::lock_guard hold(lock);
    place = { std::move(key), ask.face->font, made };
    return made;
}

} // namespace dw
