// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Font families, collections and fonts, from Core Text. A family of Windows' that the Mac hasn't got is one of the Mac's
// under the name that was asked for: the same ones as host/draw.c takes for GDI.
#include "bytes.hpp"
#include "../../host/fonts.h"

std::u16string text_of(CFStringRef s) { std::u16string t(s ? size_t(CFStringGetLength(s)) : 0, 0); if (s) CFStringGetCharacters(s, CFRangeMake(0, CFIndex(t.size())), reinterpret_cast<UniChar *>(t.data())); return t; }
static std::u16string lower(const std::u16string &s) { Held<CFStringRef> c = cf(s); Held<CFMutableStringRef> m(CFStringCreateMutableCopy(nullptr, 0, c)); CFStringLowercase(m, nullptr); return text_of(m); }

static constexpr const char *SUBSTITUTES[][2] = {
    { "MS Shell Dlg", "Helvetica" }, { "MS Shell Dlg 2", "Helvetica" }, { "Segoe UI", "Selawik" }, { "MS Sans Serif", "Helvetica" }, { "System", "Helvetica" }, { "Calibri", "Carlito" },
    { "Consolas", "Inconsolata" }, { "Lucida Console", "Menlo" }, { "Courier", "Courier New" }, { "Fixedsys", "Menlo" }, { "Terminal", "Menlo" }, { "Cambria", "Caladea" }, { "Segoe UI Symbol", "Apple Symbols" },
    { "MS Gothic", "Hiragino Sans" }, { "MS UI Gothic", "Hiragino Sans" }, { "Meiryo", "Hiragino Sans" }, { "MS Mincho", "Hiragino Mincho ProN" }, { "SimSun", "STSong" }, { "Microsoft YaHei", "PingFang SC" },
    { "Malgun Gothic", "Apple SD Gothic Neo" }, { "Gulim", "Apple SD Gothic Neo" } };
// More that every Windows has, by what each is like.
static constexpr const char *RELATED[][2] = {
    { "Segoe UI Light", "Selawik" }, { "Segoe UI Semibold", "Selawik" }, { "Segoe UI Semilight", "Selawik" }, { "Segoe UI Black", "Selawik" }, { "Segoe UI Variable", "Selawik" },
    { "Candara", "Helvetica Neue" }, { "Corbel", "Helvetica Neue" }, { "Bahnschrift", "Helvetica Neue" }, { "Constantia", "Georgia" }, { "Cambria Math", "Caladea" }, { "Palatino Linotype", "Palatino" }, { "Book Antiqua", "Palatino" },
    { "Franklin Gothic Medium", "Helvetica" }, { "Lucida Sans Unicode", "Lucida Grande" }, { "Microsoft Sans Serif", "Helvetica" }, { "Cascadia Mono", "Menlo" }, { "Cascadia Code", "Menlo" }, { "Segoe UI Emoji", "Apple Color Emoji" },
    { "MS PGothic", "Hiragino Sans" }, { "MS PMincho", "Hiragino Mincho ProN" }, { "Meiryo UI", "Hiragino Sans" }, { "Yu Gothic", "Hiragino Sans" }, { "Yu Gothic UI", "Hiragino Sans" }, { "NSimSun", "STSong" }, { "SimHei", "PingFang SC" },
    { "Microsoft YaHei UI", "PingFang SC" }, { "Microsoft JhengHei", "PingFang TC" }, { "PMingLiU", "PingFang TC" }, { "MingLiU", "PingFang TC" }, { "Dotum", "Apple SD Gothic Neo" }, { "Batang", "AppleMyungjo" }, { "Arial Unicode MS", "Arial Unicode MS" } };

// The numbers of a face from its tables, whose words are big-endian.
static std::shared_ptr<Face> face_of(CTFontRef take) {
    auto f = std::make_shared<Face>();
    f->em = std::max(16, int(CTFontGetUnitsPerEm(take)));
    f->font = CTFontCreateCopyWithAttributes(take, f->em, nullptr, nullptr);
    CFRelease(take);
    auto table = [&](CTFontTableTag tag, size_t at) {
        Held<CFDataRef> d(CTFontCopyTable(f->font, tag, kCTFontTableOptionNoOptions));
        if (!d || size_t(CFDataGetLength(d)) < at + 2) return INT_MIN;
        const uint8_t *p = CFDataGetBytePtr(d) + at;
        return int(int16_t(p[0] << 8 | p[1]));
    };
    int up = as_int(std::lround(CTFontGetAscent(f->font))), down = as_int(std::lround(CTFontGetDescent(f->font)));
    int wa = table(kCTFontTableOS2, 74), wd = table(kCTFontTableOS2, 76), ha = table(kCTFontTableHhea, 4), hd = table(kCTFontTableHhea, 6), gap = table(kCTFontTableHhea, 8);
    bool windows = wa != INT_MIN && wd != INT_MIN && (wa & 0xFFFF) + (wd & 0xFFFF) > 0;
    f->ascent = windows ? wa & 0xFFFF : up;
    f->descent = windows ? wd & 0xFFFF : down;
    int sum = f->ascent + f->descent;
    f->spacing = sum + (ha != INT_MIN && gap != INT_MIN ? std::max(0, gap - (sum - (ha - hd))) : as_int(std::lround(CTFontGetLeading(f->font))));
    f->thickness = std::max(1, as_int(std::lround(CTFontGetUnderlineThickness(f->font))));
    f->underline = as_int(std::lround(CTFontGetUnderlinePosition(f->font)));
    return f;
}
static CTFontSymbolicTraits traits_of(INT style) { return CTFontSymbolicTraits((style & StyleBold ? uint32_t(kCTFontBoldTrait) : 0u) | (style & StyleItalic ? uint32_t(kCTFontItalicTrait) : 0u)); }
static std::mutex font_lock;
const Face *Family::face(INT style) const {
    auto &all = const_cast<Family *>(this)->faces;
    size_t k = size_t(style & 3);
    std::lock_guard g(font_lock);
    if (all[k]) return all[k].get();
    if (!mac.empty()) {
        Held<CFStringRef> name(CFStringCreateWithCString(nullptr, mac.c_str(), kCFStringEncodingUTF8));
        const void *key[] = { kCTFontFamilyNameAttribute }, *value[] = { name };
        Held<CFDictionaryRef> d(CFDictionaryCreate(nullptr, key, value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
        Held<CTFontDescriptorRef> want(CTFontDescriptorCreateWithAttributes(d));
        CTFontRef base = CTFontCreateWithFontDescriptor(want, 1000, nullptr);
        CTFontSymbolicTraits both = CTFontSymbolicTraits(uint32_t(kCTFontBoldTrait) | uint32_t(kCTFontItalicTrait)), t = traits_of(style);
        if ((CTFontGetSymbolicTraits(base) & both) != t) if (CTFontRef f = CTFontCreateCopyWithSymbolicTraits(base, 1000, nullptr, t, both)) { CFRelease(base); base = f; }
        CTFontSymbolicTraits got = CTFontGetSymbolicTraits(base);
        auto f = face_of(base);
        // What the family hasn't got is made of what it has.
        if (style & StyleBold && !(got & kCTFontBoldTrait)) f->embolden = true;
        if (style & StyleItalic && !(got & kCTFontItalicTrait)) f->slant = 0.2;
        all[k] = f;
        return all[k].get();
    }
    // A private family has the faces that its files brought.
    for (size_t from : { k & 1, k & 2, size_t(0) }) if (all[from] && from != k) {
        auto &o = *all[from];
        auto f = std::make_shared<Face>();
        *f = o;
        CFRetain(f->font);
        if (k & 1 && !(from & 1)) f->embolden = true;
        if (k & 2 && !(from & 2)) f->slant = 0.2;
        all[k] = f;
        return f.get();
    }
    return nullptr;
}
bool Family::has(INT style) const { return face(style) != nullptr; }

// Made anew when the program adds fonts.
using Names = std::map<std::u16string, std::string>;
static std::shared_ptr<const Names> mac_families() {
    static std::mutex lock;
    static std::shared_ptr<const Names> all;
    static unsigned long made;
    unsigned long now = mast_fonts_version();
    std::lock_guard held(lock);
    if (all && made == now) return all;
    made = now;
    all = [] {
        Names m;
        Held<CFArrayRef> names(CTFontManagerCopyAvailableFontFamilyNames());
        for (CFIndex i = 0; names && i < CFArrayGetCount(names); i++) { auto s = text_of(static_cast<CFStringRef>(CFArrayGetValueAtIndex(names, i))); if (!s.empty() && s[0] != '.') m[lower(s)] = narrow(s.c_str()); }
        return std::make_shared<const Names>(std::move(m));
    }();
    return all;
}
FamilyRef family_named(const std::u16string &name, Collection *in) {
    if (name.empty()) return nullptr;
    std::u16string key = lower(name[0] == '@' ? name.substr(1) : name);
    if (in && !in->installed) { for (auto &f : in->families) if (lower(f->name) == key) return f; return nullptr; }
    static std::mutex lock;
    static std::map<std::u16string, FamilyRef> known;
    static std::shared_ptr<const Names> of;
    auto all = mac_families();
    std::lock_guard g(lock);
    if (of != all) { of = all; known.clear(); }
    auto i = known.find(key);
    if (i != known.end()) return i->second;
    auto &mac = *all;
    std::string found, called;
    for (auto &s : SUBSTITUTES) if (lower(widen(s[0])) == key) { called = s[0]; found = s[1]; }
    if (found.empty()) if (auto m = mac.find(key); m != mac.end()) called = found = m->second;
    if (found.empty()) for (auto &s : RELATED) if (lower(widen(s[0])) == key) { called = s[0]; found = s[1]; }
    if (found.empty()) return nullptr;
    auto f = std::make_shared<Family>();
    f->name = widen(called);
    f->mac = found;
    return known[key] = f;
}
FamilyRef generic(int which) {
    FamilyRef f = family_named(which == 0 ? u"Times New Roman" : which == 1 ? u"Microsoft Sans Serif" : u"Courier New", nullptr);
    return f;
}

static FamilyHandle *handle(FamilyRef f) { auto *h = new FamilyHandle; h->family = std::move(f); return h; }
GDIP(GdipCreateFontFamilyFromName, const WCHAR *name, Collection *in, mbi::out<FamilyHandle *> out) {
    NEED(name && out && (!in || good(in)));
    *out = nullptr;
    auto f = family_named(name, in);
    if (!f) return FontFamilyNotFound;
    *out = handle(f);
    return Ok;
}
GDIP(GdipDeleteFontFamily, FamilyHandle *f) { NEED(good(f)); if (f->shared) return Ok; f->tag = 0; delete f; return Ok; }
GDIP(GdipCloneFontFamily, FamilyHandle *f, mbi::out<FamilyHandle *> out) { NEED(good(f) && out); *out = handle(f->family); return Ok; }
GDIP(GdipGetGenericFontFamilySansSerif, mbi::out<FamilyHandle *> out) { NEED(out); *out = handle(generic(1)); return Ok; }
GDIP(GdipGetGenericFontFamilySerif, mbi::out<FamilyHandle *> out) { NEED(out); *out = handle(generic(0)); return Ok; }
GDIP(GdipGetGenericFontFamilyMonospace, mbi::out<FamilyHandle *> out) { NEED(out); *out = handle(generic(2)); return Ok; }
GDIP(GdipGetFamilyName, const FamilyHandle *f, WCHAR *to, WORD) { NEED(good(f)); if (!to) return Ok; size_t n = std::min<size_t>(31, f->family->name.size()); memcpy(to, f->family->name.data(), n * 2); to[n] = 0; return Ok; }
GDIP(GdipIsStyleAvailable, const FamilyHandle *f, INT style, BOOL *out) { NEED(good(f) && out); *out = f->family->has(style); return Ok; }
#define METRIC(Name, field) GDIP(GdipGet##Name, const FamilyHandle *f, INT style, uint16_t *out) { NEED(good(f) && out); auto *a = f->family->face(style); if (!a) return FontStyleNotFound; *out = uint16_t(a->field); return Ok; }
METRIC(EmHeight, em)
METRIC(CellAscent, ascent)
METRIC(CellDescent, descent)
METRIC(LineSpacing, spacing)

// Collections.
static Collection *installed() {
    static std::mutex lock;
    static std::shared_ptr<const Names> of;
    static Collection *all;
    auto now = mac_families();
    std::lock_guard held(lock);
    if (all && of == now) return all;
    of = now;
    // Whoever has the one before keeps it.
    all = [&] {
        auto *c = new Collection;
        c->installed = true;
        std::map<std::u16string, std::u16string> names;
        for (auto &m : *now) names[m.first] = widen(m.second);
        for (auto &s : SUBSTITUTES) { auto n = widen(s[0]); names[lower(n)] = n; }
        names[u"microsoft sans serif"] = u"Microsoft Sans Serif";
        for (auto &n : names) if (auto f = family_named(n.second, nullptr)) c->families.push_back(f);
        return c;
    }();
    return all;
}
GDIP(GdipNewInstalledFontCollection, mbi::out<Collection *> out) { NEED(out); *out = installed(); return Ok; }
GDIP(GdipNewPrivateFontCollection, mbi::out<Collection *> out) { NEED(out); *out = new Collection; return Ok; }
GDIP(GdipDeletePrivateFontCollection, mbi::io<Collection *> c) { NEED(c && good(*c)); if (!(*c)->installed) { (*c)->tag = 0; delete *c; } *c = nullptr; return Ok; }
GDIP(GdipGetFontCollectionFamilyCount, Collection *c, INT *out) { NEED(good(c) && out); *out = INT(c->families.size()); return Ok; }
GDIP(GdipGetFontCollectionFamilyList, Collection *c, INT n, mbi::out<FamilyHandle *, mbi::times(1)> to, INT *found) {
    NEED(good(c) && to && found && n >= 0);
    static std::mutex lock;
    std::lock_guard g(lock);
    // These are the collection's own: the caller clones what it keeps.
    while (c->handles.size() < c->families.size()) { std::unique_ptr<FamilyHandle> h(handle(c->families[c->handles.size()])); h->shared = true; c->handles.push_back(std::move(h)); }
    *found = std::min(n, INT(c->families.size()));
    for (INT i = 0; i < *found; i++) to.to[i] = c->handles[size_t(i)].get();
    return Ok;
}
static Status add_fonts(Collection &c, const void *data, size_t size) {
    Held<CFDataRef> d(CFDataCreate(nullptr, static_cast<const UInt8 *>(data), CFIndex(size)));
    Held<CFArrayRef> all(CTFontManagerCreateFontDescriptorsFromData(d));
    if (!all || !CFArrayGetCount(all)) return NotTrueTypeFont;
    for (CFIndex i = 0; i < CFArrayGetCount(all); i++) {
        CTFontRef font = CTFontCreateWithFontDescriptor(static_cast<CTFontDescriptorRef>(CFArrayGetValueAtIndex(all, i)), 1000, nullptr);
        if (!font) continue;
        Held<CFStringRef> name(CTFontCopyFamilyName(font));
        // The family as Windows names it has four faces at the most: the name table's first name.
        std::u16string called = text_of(name);
        Held<CFDataRef> names(CTFontCopyTable(font, kCTFontTableName, kCTFontTableOptionNoOptions));
        if (names) {
            const uint8_t *p = CFDataGetBytePtr(names);
            size_t n = size_t(CFDataGetLength(names));
            auto u16 = [&](size_t at) { return at + 2 <= n ? size_t(p[at] << 8 | p[at + 1]) : 0; };
            for (size_t k = 0; k < u16(2); k++) {
                size_t r = 6 + 12 * k, at = u16(4) + u16(r + 10), length = u16(r + 8);
                if (u16(r) != 3 || u16(r + 6) != 1 || at + length > n) continue;
                std::u16string s;
                for (size_t j = 0; j + 1 < length; j += 2) s.push_back(char16_t(p[at + j] << 8 | p[at + j + 1]));
                if (!s.empty()) called = s;
                if (u16(r + 4) == 0x409) break;
            }
        }
        CTFontSymbolicTraits t = CTFontGetSymbolicTraits(font);
        size_t k = (t & kCTFontBoldTrait ? 1u : 0u) | (t & kCTFontItalicTrait ? 2u : 0u);
        FamilyRef f;
        for (auto &o : c.families) if (lower(o->name) == lower(called)) f = o;
        if (!f) { f = std::make_shared<Family>(); f->name = called; c.families.push_back(f); }
        f->fixed = t & kCTFontMonoSpaceTrait;
        std::lock_guard g(font_lock);
        f->faces[k] = face_of(font);
    }
    return Ok;
}
GDIP(GdipPrivateAddFontFile, Collection *c, const WCHAR *file) { NEED(good(c) && !c->installed && file); Bytes b; if (Status s = read_file(file, b)) return s; return add_fonts(*c, b.data(), b.size()); }
GDIP(GdipPrivateAddMemoryFont, Collection *c, const void *data, INT size) { NEED(good(c) && !c->installed && data && size > 0); return add_fonts(*c, data, size_t(size)); }

// Fonts.
double Font::pixels(double dpi, double page) const {
    switch (unit) {
        case UnitWorld: return size;
        case UnitPoint: return size * dpi / 72 / page;
        case UnitInch: return size * dpi / page;
        case UnitDocument: return size * dpi / 300 / page;
        case UnitMillimeter: return size * dpi / 25.4 / page;
        default: return size / page;
    }
}
GDIP(GdipCreateFont, const FamilyHandle *f, REAL size, INT style, INT unit, mbi::out<Font *> out) {
    NEED(good(f) && out && size > 0 && unit >= 0 && unit <= UnitMillimeter && unit != UnitDisplay);
    if (!f->family->has(style)) return FontStyleNotFound;
    auto *n = new Font;
    n->family = f->family; n->size = size; n->style = style; n->unit = unit;
    *out = n;
    return Ok;
}
GDIP(GdipCloneFont, Font *f, mbi::out<Font *> out) { NEED(good(f) && out); *out = new Font(*f); return Ok; }
GDIP(GdipDeleteFont, Font *f) { NEED(good(f)); f->tag = 0; delete f; return Ok; }
GDIP(GdipGetFamily, Font *f, mbi::out<FamilyHandle *> out) { NEED(good(f) && out); *out = handle(f->family); return Ok; }
GDIP(GdipGetFontStyle, Font *f, INT *out) { NEED(good(f) && out); *out = f->style; return Ok; }
GDIP(GdipGetFontSize, Font *f, REAL *out) { NEED(good(f) && out); *out = f->size; return Ok; }
GDIP(GdipGetFontUnit, Font *f, INT *out) { NEED(good(f) && out); *out = f->unit; return Ok; }
GDIP(GdipGetFontHeight, const Font *f, const Graphics *g, REAL *out) {
    NEED(good(f) && out && (!g || good(g)));
    auto *a = f->face();
    *out = REAL(f->pixels(g ? g->dpi_y : 96, g ? g->s.page.d : 1) * a->spacing / a->em);
    return Ok;
}
GDIP(GdipGetFontHeightGivenDPI, const Font *f, REAL dpi, REAL *out) { NEED(good(f) && out); auto *a = f->face(); *out = REAL(f->pixels(dpi, 1) * a->spacing / a->em); return Ok; }

template <class C> struct LogFont { INT height, width, escapement, orientation, weight; BYTE italic, underline, strike, charset, out, clip, quality, pitch; C face[32]; };
static_assert(sizeof(LogFont<WCHAR>) == 92 && sizeof(LogFont<char>) == 60);
static Status from_log(const LogFont<WCHAR> &l, Font **out) {
    size_t n = 0;
    while (n < 32 && l.face[n]) n++;
    auto f = family_named(std::u16string(l.face, n), nullptr);
    if (!f) f = generic((l.pitch & 3) == 1 ? 2 : l.pitch >> 4 == 1 ? 0 : 1);
    auto *made = new Font;
    made->family = f;
    made->style = (l.weight >= 600 ? StyleBold : 0) | (l.italic ? StyleItalic : 0) | (l.underline ? StyleUnderline : 0) | (l.strike ? StyleStrikeout : 0);
    made->unit = UnitWorld;
    auto *a = made->face();
    made->size = l.height < 0 ? REAL(-l.height) : l.height > 0 ? REAL(double(l.height) * a->em / (a->ascent + a->descent)) : 16;
    *out = made;
    return Ok;
}
GDIP(GdipCreateFontFromLogfontW, HANDLE hdc, const LogFont<WCHAR> *l, mbi::out<Font *> out) { NEED(l && out && hdc); return from_log(*l, out); }
GDIP(GdipCreateFontFromLogfontA, HANDLE hdc, const LogFont<char> *l, mbi::out<Font *> out) {
    NEED(l && out && hdc);
    LogFont<WCHAR> w{};
    memcpy(&w, l, 28);
    Held<CFStringRef> s(CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8 *>(l->face), CFIndex(strnlen(l->face, 32)), kCFStringEncodingWindowsLatin1, false));
    auto t = text_of(s);
    memcpy(w.face, t.data(), std::min<size_t>(31, t.size()) * 2);
    return from_log(w, out);
}
GDIP(GdipCreateFontFromDC, HANDLE hdc, mbi::out<Font *> out) {
    NEED(hdc && out);
    LogFont<WCHAR> l{};
    uint64_t f = program("gdi32.dll", "GetCurrentObject", "kkI", hdc, 6);
    if (!f || !program("gdi32.dll", "GetObjectW", "iki{out:u8*=92}", f, 92, &l)) return GenericError;
    return from_log(l, out);
}
static Status log_font(Font *f, Graphics *g, LogFont<WCHAR> *l) {
    NEED(good(f) && good(g) && l);
    *l = {};
    // The em in the device's pixels, by the world's scale.
    double em = f->pixels(g->dpi_y, g->s.page.d);
    auto w = g->world();
    l->height = -as_int(std::lround(em * std::hypot(w.c, w.d)));
    l->weight = f->style & StyleBold ? 700 : 400;
    l->italic = f->style & StyleItalic ? 1 : 0; l->underline = f->style & StyleUnderline ? 1 : 0; l->strike = f->style & StyleStrikeout ? 1 : 0;
    l->escapement = l->orientation = as_int(std::lround(-std::atan2(w.b, w.a) * 1800 / M_PI + 3600)) % 3600;
    l->charset = 1;
    memcpy(l->face, f->family->name.data(), std::min<size_t>(31, f->family->name.size()) * 2);
    return Ok;
}
GDIP(GdipGetLogFontW, Font *f, Graphics *g, LogFont<WCHAR> *l) { return log_font(f, g, l); }
GDIP(GdipGetLogFontA, Font *f, Graphics *g, LogFont<char> *l) {
    NEED(l);
    LogFont<WCHAR> w;
    if (Status s = log_font(f, g, &w)) return s;
    memcpy(l, &w, 28);
    memset(l->face, 0, 32);
    Held<CFStringRef> s = cf(std::u16string(w.face));
    CFIndex used = 0;
    CFStringGetBytes(s, CFRangeMake(0, CFStringGetLength(s)), kCFStringEncodingWindowsLatin1, '?', false, reinterpret_cast<UInt8 *>(l->face), 31, &used);
    return Ok;
}

// String formats.
GDIP(GdipCreateStringFormat, INT flags, WORD language, mbi::out<StringFormat *> out) { NEED(out); auto *f = new StringFormat; f->flags = UINT(flags); f->language = language; *out = f; return Ok; }
static StringFormat *shared_format(bool exact) {
    static StringFormat *const both[2] = { [] { auto *f = new StringFormat; f->shared = true; return f; }(), [] { auto *f = new StringFormat; f->shared = true; f->flags = 0x6004; f->trimming = 0; f->leading = f->trailing = 0; f->tracking = 1; return f; }() };
    return both[exact];
}
GDIP(GdipStringFormatGetGenericDefault, mbi::out<StringFormat *> out) { NEED(out); *out = shared_format(false); return Ok; }
GDIP(GdipStringFormatGetGenericTypographic, mbi::out<StringFormat *> out) { NEED(out); *out = shared_format(true); return Ok; }
GDIP(GdipDeleteStringFormat, StringFormat *f) { NEED(good(f)); if (f->shared) return Ok; f->tag = 0; delete f; return Ok; }
GDIP(GdipCloneStringFormat, const StringFormat *f, mbi::out<StringFormat *> out) { NEED(good(f) && out); auto *n = new StringFormat(*f); n->shared = false; *out = n; return Ok; }
#define FORMAT_VALUE(Name, type, field, valid) \
    GDIP(GdipSetStringFormat##Name, StringFormat *f, type v) { NEED(good(f) && (valid)); f->field = v; return Ok; } \
    GDIP(GdipGetStringFormat##Name, const StringFormat *f, type *out) { NEED(good(f) && out); *out = f->field; return Ok; }
FORMAT_VALUE(Flags, UINT, flags, true)
FORMAT_VALUE(Align, INT, align, v >= 0 && v <= 2)
FORMAT_VALUE(LineAlign, INT, line_align, v >= 0 && v <= 2)
FORMAT_VALUE(HotkeyPrefix, INT, hotkey, v >= 0 && v <= 2)
FORMAT_VALUE(Trimming, INT, trimming, v >= 0 && v <= 5)
GDIP(GdipSetStringFormatTabStops, StringFormat *f, REAL first, INT n, const REAL *tabs) { NEED(good(f) && (tabs || n <= 0)); if (first < 0) return NotImplemented; for (INT i = 0; i < n; i++) if (tabs[i] < 0) return NotImplemented; f->first_tab = first; f->tabs.assign(tabs, tabs + std::max(0, n)); return Ok; }
GDIP(GdipGetStringFormatTabStopCount, const StringFormat *f, INT *out) { NEED(good(f) && out); *out = INT(f->tabs.size()); return Ok; }
GDIP(GdipGetStringFormatTabStops, const StringFormat *f, INT n, REAL *first, REAL *tabs) { NEED(good(f) && first && tabs && n >= 0); *first = f->first_tab; std::copy_n(f->tabs.begin(), std::min(size_t(n), f->tabs.size()), tabs); return Ok; }
GDIP(GdipSetStringFormatDigitSubstitution, StringFormat *f, WORD language, INT how) { NEED(good(f) && how >= 0 && how <= 3); f->digit_language = language; f->digits = how; return Ok; }
GDIP(GdipGetStringFormatDigitSubstitution, const StringFormat *f, WORD *language, INT *how) { NEED(good(f)); if (language) *language = f->digit_language; if (how) *how = f->digits; return Ok; }
GDIP(GdipSetStringFormatMeasurableCharacterRanges, StringFormat *f, INT n, const CharacterRange *r) { NEED(good(f) && r && n >= 0); if (n > 32) return ValueOverflow; f->ranges.assign(r, r + n); return Ok; }
GDIP(GdipGetStringFormatMeasurableCharacterRangeCount, const StringFormat *f, INT *out) { NEED(good(f) && out); *out = INT(f->ranges.size()); return Ok; }
