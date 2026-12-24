// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll's families, collections, sets and references of fonts: the Mac's, and those that programs bring.
#include "dwfont.hpp"
#include "../../host/fonts.h"
#include <algorithm>
#include <cmath>

namespace dw {

// Families of Windows that the Mac lacks, and what stands in for them: the same that GDI's text has, see host/draw.c.
// Those marked are GDI's names alone, which no collection lists.
static const struct { const char *asked, *mac; bool gdi; } substitutes[] = {
    { "MS Shell Dlg", "Helvetica", true }, { "MS Shell Dlg 2", "Helvetica", true }, { "Segoe UI", "Selawik", false }, { "MS Sans Serif", "Helvetica", true }, { "System", "Helvetica", true },
    { "Calibri", "Carlito", false }, { "Consolas", "Inconsolata", false }, { "Lucida Console", "Menlo", false }, { "Courier", "Courier New", true }, { "Fixedsys", "Menlo", true }, { "Terminal", "Menlo", true },
    { "Cambria", "Caladea", false }, { "Segoe UI Symbol", "Apple Symbols", false }, { "MS Gothic", "Hiragino Sans", false }, { "MS UI Gothic", "Hiragino Sans", false }, { "Meiryo", "Hiragino Sans", false },
    { "MS Mincho", "Hiragino Mincho ProN", false }, { "SimSun", "STSong", false }, { "Microsoft YaHei", "PingFang SC", false }, { "Malgun Gothic", "Apple SD Gothic Neo", false }, { "Gulim", "Apple SD Gothic Neo", false },
    // GDI has no other choice for these; here the glyphs that programs want them for would be missing.
    { "Segoe UI Emoji", "Apple Color Emoji", false }, { "Microsoft JhengHei", "PingFang TC", false }, { "Yu Gothic", "Hiragino Sans", false },
};

static std::u16string small(std::u16string t) {
    CF<CFMutableStringRef> m = CFStringCreateMutableCopy(nullptr, 0, cf_text(t));
    CFStringLowercase(m, nullptr);
    return text_of(m);
}

// Fonts of a family.

FontPtr Entry::font() {
    std::lock_guard hold(lock);
    if (opened) return data;
    opened = true;
    CF<CTFontRef> f = CTFontCreateWithFontDescriptor(descriptor, 100, nullptr);
    return data = f ? FontData::of(f) : nullptr;
}
Ref<FontFile> Entry::file(UINT *at) {
    FontPtr f = font();
    std::lock_guard hold(lock);
    if (!from && f) {
        CF<CFTypeRef> url = CTFontCopyAttribute(f->font, kCTFontURLAttribute);
        char path[4096];
        if (url && CFURLGetFileSystemRepresentation(static_cast<CFURLRef>(url.get()), true, reinterpret_cast<UInt8 *>(path), sizeof path)) {
            from = file_of_mac(path);
            // Of a file with several fonts, the one whose name is the same.
            FilePtr d;
            if (from->load(d) >= 0 && d->size > 12 && !memcmp(d->at, "ttcf", 4)) {
                Table t = { d->at, d->size };
                std::u16string want = f->postscript();
                for (UINT i = 0; i < t.u32(8); i++) {
                    size_t dir = t.u32(12 + 4 * size_t(i)), names = 0;
                    for (UINT k = 0; k < t.u16(dir + 4); k++) if (t.u32(dir + 12 + 16 * size_t(k)) == tag("name")) names = t.u32(dir + 20 + 16 * size_t(k));
                    std::u16string name;
                    for (UINT k = 0; names && k < t.u16(names + 2) && name.empty(); k++) {
                        size_t r = names + 6 + 12 * size_t(k), text = names + t.u16(names + 4) + t.u16(r + 10);
                        if (t.u16(r + 6) != 6) continue;
                        if (t.u16(r) == 1) for (UINT c = 0; c < t.u16(r + 8); c++) name += WCHAR(t.u16(text + c) >> 8);
                        else for (UINT c = 0; c + 1 < t.u16(r + 8); c += 2) name += WCHAR(t.u16(text + c));
                    }
                    if (name == want) { index = i; break; }
                }
            }
        }
    }
    if (at) *at = index;
    return from;
}
Locales Entry::family_names() {
    if (!asked.empty()) return { { u"en-us", asked } };
    for (auto &g : given) if (g.first == 1 || g.first == 2) return g.second;
    FontPtr f = font();
    if (!f) return {};
    Locales l = f->names(21);
    if (l.empty()) l = f->names(16);
    if (l.empty()) l = f->names(1);
    if (l.empty() || l[0].second[0] == '.') { CF<CFStringRef> n = CTFontCopyFamilyName(f->font); l = { { u"en-us", text_of(n) } }; }
    return l;
}
Locales Entry::face_names() {
    for (auto &g : given) if (g.first == 3 || g.first == 13) return g.second;
    FontPtr f = font();
    if (!f) return {};
    Locales l;
    if (f->varies && !f->file) { CF<CFTypeRef> n = CTFontCopyAttribute(f->font, kCTFontStyleNameAttribute); if (n) l = { { u"en-us", text_of(static_cast<CFStringRef>(n.get())) } }; }
    if (l.empty()) l = f->names(22);
    if (l.empty()) l = f->names(17);
    if (l.empty()) l = f->names(2);
    if (l.empty()) l = { { u"en-us", u"Regular" } };
    if (simulations) {
        std::u16string t = simulations & BOLD ? u"Bold" : u"";
        if (simulations & OBLIQUE) t += t.empty() ? u"Oblique" : u" Oblique";
        std::u16string was = l[0].second;
        if (small(was) != u"regular" && small(was) != u"normal" && small(was) != u"book" && small(was) != u"roman") t = was + u" " + t;
        l = { { u"en-us", t } };
    }
    return l;
}
Locales Entry::informational(UINT id) {
    static const int numbers[] = { -1, 0, 5, 7, 8, 9, 12, 10, 11, 13, 14, 1, 2, 16, 17, 19, 4, 6, 20, 21, -1, -1 };
    FontPtr f = font();
    if (!f || id > 21) return {};
    if (id == 19) return family_names();                // the family's name as DirectWrite has it
    if (!asked.empty() && (id == 11 || id == 13)) return family_names();
    if (id == 16) { if (!asked.empty()) { auto face = face_names(); return { { u"en-us", small(face[0].second) == u"regular" ? asked : asked + u" " + face[0].second } }; } if (f->varies && !f->file) { CF<CFStringRef> n = CTFontCopyFullName(f->font); return { { u"en-us", text_of(n) } }; } }
    if (id == 17) { std::u16string n = f->postscript(); return n.empty() ? Locales() : Locales{ { u"en-us", n } }; }
    if (id >= 20) {                                     // the lists of languages in the meta table
        Table t = f->table(tag("meta"));
        Locales out;
        for (UINT i = 0; i < t.u32(12); i++) {
            size_t r = 16 + 12 * size_t(i), at = t.u32(r + 4), size = t.u32(r + 8);
            if (t.u32(r) != (id == 20 ? tag("dlng") : tag("slng")) || at + size > t.size) continue;
            std::string all(reinterpret_cast<const char *>(t.at + at), size);
            for (size_t p = 0; p < all.size();) {
                size_t e = std::min(all.find(',', p), all.size());
                std::string one = all.substr(p, e - p);
                while (!one.empty() && one[0] == ' ') one.erase(0, 1);
                if (!one.empty()) out.emplace_back(u"", widen(one));
                p = e + 1;
            }
        }
        return out;
    }
    return numbers[id] < 0 ? Locales() : f->names(numbers[id]);
}
Locales Entry::property(UINT id) {
    for (auto &g : given) if (g.first == id) return g.second;
    switch (id) {
    case 1: case 2: return family_names();
    case 3: case 13: return face_names();
    case 4: return informational(16);
    case 5: return informational(11);
    case 6: return informational(17);
    case 7: return informational(20);
    case 8: return informational(21);
    case 10: return { { u"", widen(std::to_string(weight())) } };
    case 11: return { { u"", widen(std::to_string(stretch())) } };
    case 12: return { { u"", widen(std::to_string(style())) } };
    default: return {};
    }
}
EntryPtr Entry::with(UINT s) {
    if (s == simulations) return shared_from_this();
    FontPtr f = font();
    UINT i = 0;
    Ref<FontFile> r = file(&i);
    auto e = std::make_shared<Entry>(f, r, i, s);
    e->descriptor = descriptor;
    e->asked = asked;
    e->given = given;
    e->axes = axes;
    return e;
}
// The same font, or the same place in the same file, though one of them came through the file. A font that varies has
// several in one place, which their names tell apart.
bool Entry::same(Entry &o) {
    if (this == &o) return true;
    FontPtr f = font(), g = o.font();
    if (simulations != o.simulations || !f || !g) return false;
    if (f == g) return true;
    UINT i = 0, j = 0;
    Ref<FontFile> a = file(&i), b = o.file(&j);
    return a && b && i == j && a->loader.get() == b->loader.get() && a->key == b->key && f->postscript() == g->postscript();
}

const std::vector<EntryPtr> &Family::fonts() {
    std::call_once(once, [this] {
        if (!system) return;
        const void *keys[] = { kCTFontFamilyNameAttribute }, *values[] = { system.get() };
        CF<CFDictionaryRef> d = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CF<CTFontDescriptorRef> want = CTFontDescriptorCreateWithAttributes(d);
        CF<CFArrayRef> all = CTFontDescriptorCreateMatchingFontDescriptors(want, nullptr);
        for (CFIndex i = 0; all && i < CFArrayGetCount(all); i++) {
            auto e = std::make_shared<Entry>();
            e->descriptor = CF<CTFontDescriptorRef>::share(static_cast<CTFontDescriptorRef>(CFArrayGetValueAtIndex(all, i)));
            e->asked = asked;
            if (e->font()) list.push_back(e);
        }
        auto key = [](EntryPtr &e) { return e->stretch() * 100000 + e->weight() * 10 + e->style(); };
        std::stable_sort(list.begin(), list.end(), [&](auto a, auto b) { return key(a) < key(b); });
    });
    return list;
}
// How far a font is from what is asked: the width counts most, then the slant, then the weight, of which the documented
// order looks first to the lighter ones for a light weight and to the heavier ones for a bold weight.
static UINT distance(Entry &e, UINT weight, UINT stretch, UINT style) {
    UINT s = e.stretch(), w = e.weight(), t = e.style();
    UINT wide = s == stretch ? 0 : (stretch <= 5) == (s < stretch) ? 2 * (s > stretch ? s - stretch : stretch - s) : 2 * (s > stretch ? s - stretch : stretch - s) + 1;
    UINT slanted = t == style ? 0 : t && style ? 1 : style ? 3 : 2;
    UINT heavy = w > weight ? w - weight : weight - w;
    if (heavy) {
        bool lighter = w < weight, right = weight < 400 ? lighter : weight > 500 ? !lighter : weight == 400 && w == 500 ? true : lighter;
        if (!right) heavy += 1000;
    }
    return wide * 100000 + slanted * 10000 + heavy;
}
std::vector<EntryPtr> Family::matches(UINT weight, UINT stretch, UINT style) {
    std::vector<EntryPtr> out = fonts();
    std::stable_sort(out.begin(), out.end(), [&](auto &a, auto &b) { return distance(*a, weight, stretch, style) < distance(*b, weight, stretch, style); });
    return out;
}
EntryPtr Family::match(UINT weight, UINT stretch, UINT style) {
    EntryPtr best;
    UINT far = ~0u;
    for (auto &e : fonts()) if (UINT d = distance(*e, weight, stretch, style); d < far) { far = d; best = e; }
    if (!best) return nullptr;
    UINT simulate = (weight >= 600 && best->weight() < 550 ? UINT(BOLD) : 0) | (style && !best->style() ? UINT(OBLIQUE) : 0);
    FontPtr f = best->font();
    if (!simulate || (f->pictures && !f->layers)) return best;
    return best->with(best->simulations | simulate);
}

void Families::add(FamilyPtr f) {
    places.emplace(small(f->name), UINT(list.size()));
    list.push_back(std::move(f));
}
FamilyPtr Families::find(const WCHAR *name, UINT *index) {
    auto at = places.find(small(name));
    if (index) *index = at == places.end() ? ~0u : at->second;
    return at == places.end() ? nullptr : list[at->second];
}
FamiliesPtr Families::system() {
    static std::mutex lock;
    static FamiliesPtr one;
    static unsigned long made;
    unsigned long now = mast_fonts_version();
    std::lock_guard held(lock);
    if (one && made == now) return one;
    made = now;
    one = [] {
        auto all = std::make_shared<Families>();
        all->mac = true;
        std::map<std::u16string, FamilyPtr> sorted;
        CF<CFArrayRef> names = CTFontManagerCopyAvailableFontFamilyNames();
        for (CFIndex i = 0; names && i < CFArrayGetCount(names); i++) {
            auto n = static_cast<CFStringRef>(CFArrayGetValueAtIndex(names, i));
            auto f = std::make_shared<Family>();
            f->name = text_of(n);
            if (f->name.empty() || f->name[0] == '.') continue;
            f->system = CF<CFStringRef>::share(n);
            sorted.emplace(small(f->name), f);
        }
        for (auto &s : substitutes) {
            std::u16string name = widen(s.asked);
            if (s.gdi || sorted.count(small(name)) || !sorted.count(small(widen(s.mac)))) continue;
            auto f = std::make_shared<Family>();
            f->name = f->asked = name;
            f->system = cf_text(s.mac);
            sorted.emplace(small(name), f);
        }
        for (auto &f : sorted) all->add(f.second);
        return all;
    }();
    return one;
}
FamiliesPtr Families::of(const std::vector<EntryPtr> &fonts) {
    auto all = std::make_shared<Families>();
    for (auto &e : fonts) {
        Locales names = e->family_names();
        if (names.empty()) continue;
        FamilyPtr f = all->find(names[0].second.c_str());
        if (!f) {
            f = std::make_shared<Family>();
            f->name = names[0].second;
            all->add(f);
            for (auto &n : names) all->places.emplace(small(n.second), UINT(all->list.size() - 1));
        }
        f->list.push_back(e);
    }
    return all;
}
FamilyPtr system_family(const WCHAR *name) {
    auto all = Families::system();
    if (FamilyPtr f = all->find(name)) return f;
    for (auto &s : substitutes) if (same_text(name, widen(s.asked).c_str())) return all->find(widen(s.mac).c_str());
    // A name in another language, or one that the Mac doesn't list.
    CF<CFStringRef> n = cf_text(name);
    CF<CTFontRef> f = CTFontCreateWithName(n, 12, nullptr);
    CF<CFTypeRef> local = f ? CTFontCopyLocalizedName(f, kCTFontFamilyNameKey, nullptr) : nullptr;
    CF<CFStringRef> family = f ? CTFontCopyFamilyName(f) : nullptr;
    if (local && family && CFStringCompare(static_cast<CFStringRef>(local.get()), n, kCFCompareCaseInsensitive) == kCFCompareEqualTo) return all->find(text_of(family).c_str());
    return nullptr;
}
FamilyPtr usual_family() { return Families::system()->find(u"Helvetica"); }

HRESULT entries_of_file(Ref<FontFile> file, std::vector<EntryPtr> &out) {
    FilePtr d;
    if (HRESULT r = file->load(d); r < 0) return r;
    UINT type, kind, count = faces_of(*d, type, kind);
    if (!count) return DWRITE_E_FILEFORMAT;
    for (UINT i = 0; i < count; i++) if (FontPtr f = open_font(d, i)) out.push_back(std::make_shared<Entry>(f, file, i));
    return S_OK;
}

// Names.

HRESULT Strings::FindLocaleName(const WCHAR *locale, UINT *index, BOOL *exists) {
    if (!locale || !index || !exists) return E_INVALIDARG;
    *index = ~0u;
    *exists = 0;
    for (size_t i = 0; i < list.size(); i++) if (same_text(list[i].first.c_str(), locale)) { *index = UINT(i); *exists = 1; break; }
    return S_OK;
}
static HRESULT put_text(const std::u16string &t, WCHAR *to, UINT room) {
    if (!to) return E_INVALIDARG;
    if (room <= t.size()) { if (room) *to = 0; return DWRITE_E_INSUFFICIENT_BUFFER; }
    memcpy(to, t.c_str(), 2 * (t.size() + 1));
    return S_OK;
}
HRESULT Strings::GetLocaleNameLength(UINT i, UINT *n) { if (!n) return E_INVALIDARG; if (i >= list.size()) { *n = ~0u; return E_FAIL; } *n = UINT(list[i].first.size()); return S_OK; }
HRESULT Strings::GetLocaleName(UINT i, WCHAR *to, UINT room) { return i < list.size() ? put_text(list[i].first, to, room) : E_FAIL; }
HRESULT Strings::GetStringLength(UINT i, UINT *n) { if (!n) return E_INVALIDARG; if (i >= list.size()) { *n = ~0u; return E_FAIL; } *n = UINT(list[i].second.size()); return S_OK; }
HRESULT Strings::GetString(UINT i, WCHAR *to, UINT room) { return i < list.size() ? put_text(list[i].second, to, room) : E_FAIL; }

class StringList final : public Object<IDWriteStringList> {
    Locales list;
public:
    explicit StringList(Locales l) : list(std::move(l)) {}
    UINT GetCount() override { return UINT(list.size()); }
    HRESULT GetLocaleNameLength(UINT i, UINT *n) override { if (!n) return E_INVALIDARG; if (i >= list.size()) return E_FAIL; *n = UINT(list[i].first.size()); return S_OK; }
    HRESULT GetLocaleName(UINT i, WCHAR *to, UINT room) override { return i < list.size() ? put_text(list[i].first, to, room) : E_FAIL; }
    HRESULT GetStringLength(UINT i, UINT *n) override { if (!n) return E_INVALIDARG; if (i >= list.size()) return E_FAIL; *n = UINT(list[i].second.size()); return S_OK; }
    HRESULT GetString(UINT i, WCHAR *to, UINT room) override { return i < list.size() ? put_text(list[i].second, to, room) : E_FAIL; }
};

// A font of a collection.

class Font final : public Object<IDWriteFont3> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A03");
    EntryPtr e;
    FontPtr f;
    FamiliesPtr families;
    FamilyPtr family;
    Font(EntryPtr e, FamiliesPtr all, FamilyPtr family) : e(e), f(e->font()), families(std::move(all)), family(std::move(family)) {}
    void *other(const GUID &g) override { if (g == id) return this; no_interface("IDWriteFont", g); return nullptr; }
    HRESULT GetFontFamily(IDWriteFontFamily **out) override;
    UINT GetWeight() override { return e->weight(); }
    UINT GetStretch() override { return e->stretch(); }
    UINT GetStyle() override { return e->style(); }
    BOOL IsSymbolFont() override { return f->symbol; }
    HRESULT GetFaceNames(IDWriteLocalizedStrings **out) override { if (!out) return E_INVALIDARG; *out = new Strings(e->face_names()); return S_OK; }
    HRESULT GetInformationalStrings(UINT which, IDWriteLocalizedStrings **out, BOOL *exists) override { return Ref<FontFace>(new FontFace(e))->GetInformationalStrings(which, out, exists); }
    UINT GetSimulations() override { return e->simulations; }
    void GetMetrics(DWRITE_FONT_METRICS *out) override { if (out) *out = f->metrics; }
    HRESULT HasCharacter(UINT code, BOOL *has) override { if (!has) return E_INVALIDARG; *has = f->has(code); return S_OK; }
    HRESULT CreateFontFace(IDWriteFontFace **out) override { if (!out) return E_INVALIDARG; *out = new FontFace(e); return S_OK; }
    void GetMetrics_1(DWRITE_FONT_METRICS1 *out) override { if (out) *out = f->metrics; }
    void GetPanose(uint8_t *out) override { if (out) memcpy(out, f->panose, 10); }
    HRESULT GetUnicodeRanges(UINT room, DWRITE_UNICODE_RANGE *ranges, UINT *actual) override { return Ref<FontFace>(new FontFace(e))->GetUnicodeRanges(room, ranges, actual); }
    BOOL IsMonospacedFont() override { return f->fixed; }
    BOOL IsColorFont() override { return f->layers || f->pictures; }
    HRESULT CreateFontFace_1(IDWriteFontFace3 **out) override { if (!out) return E_INVALIDARG; *out = new FontFace(e); return S_OK; }
    BOOL Equals(IDWriteFont *o) override { EntryPtr other = entry_of(o); return other && e->same(*other); }
    HRESULT GetFontFaceReference(IDWriteFontFaceReference **out) override { return Ref<FontFace>(new FontFace(e))->GetFontFaceReference(out); }
    BOOL HasCharacter_1(UINT code) override { return f->has(code); }
    UINT GetLocality() override { return 2; }           // DWRITE_LOCALITY_LOCAL
};
EntryPtr entry_of(IDWriteFont *font) { Ref<Font> f = own<Font>(font); return f ? f->e : nullptr; }
HRESULT new_font(EntryPtr e, FamiliesPtr all, FamilyPtr family, IDWriteFont **out) {
    *out = nullptr;
    if (!e || !e->font()) return DWRITE_E_NOFONT;
    *out = new Font(std::move(e), std::move(all), std::move(family));
    return S_OK;
}

template <class I> class ListOf : public Object<I> {
public:
    FamiliesPtr families;
    FamilyPtr family;
    std::vector<EntryPtr> list;
    ListOf(FamiliesPtr all, FamilyPtr f, std::vector<EntryPtr> l) : families(std::move(all)), family(std::move(f)), list(std::move(l)) {}
    HRESULT GetFontCollection(IDWriteFontCollection **out) override { if (!out) return E_INVALIDARG; void *p = nullptr; HRESULT r = new_collection(families, mbi::iid<IDWriteFontCollection>, { &p }); *out = static_cast<IDWriteFontCollection *>(p); return r; }
    UINT GetFontCount() override { return UINT(list.size()); }
    HRESULT GetFont(UINT i, IDWriteFont **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (i >= list.size()) return E_INVALIDARG;
        return new_font(list[i], families, family, out);
    }
    UINT GetFontLocality(UINT) override { return 2; }
    HRESULT GetFont_1(UINT i, IDWriteFont3 **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (i >= list.size()) return E_INVALIDARG;
        *out = new Font(list[i], families, family);
        return S_OK;
    }
    HRESULT GetFontFaceReference(UINT i, IDWriteFontFaceReference **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (i >= list.size()) return E_INVALIDARG;
        void *p = nullptr;
        HRESULT r = new_reference(list[i], mbi::iid<IDWriteFontFaceReference>, { &p });
        *out = static_cast<IDWriteFontFaceReference *>(p);
        return r;
    }
    HRESULT GetFontSet(IDWriteFontSet1 **out) override {
        if (!out) return E_INVALIDARG;
        void *p = nullptr;
        HRESULT r = new_set(list, mbi::iid<IDWriteFontSet1>, { &p });
        *out = static_cast<IDWriteFontSet1 *>(p);
        return r;
    }
};
class FontList final : public ListOf<IDWriteFontList2> { public: using ListOf::ListOf; };

class FontFamily final : public ListOf<IDWriteFontFamily2> {
public:
    FontFamily(FamiliesPtr all, FamilyPtr f) : ListOf(std::move(all), f, f->fonts()) {}
    HRESULT GetFamilyNames(IDWriteLocalizedStrings **out) override {
        if (!out) return E_INVALIDARG;
        Locales l = !family->asked.empty() || list.empty() ? Locales{ { u"en-us", family->name } } : list[0]->family_names();
        // The name by which the collection finds it is always there.
        if (std::none_of(l.begin(), l.end(), [&](auto &n) { return n.second == family->name; })) l = { { u"en-us", family->name } };
        *out = new Strings(std::move(l));
        return S_OK;
    }
    HRESULT GetFirstMatchingFont(UINT weight, UINT stretch, UINT style, IDWriteFont **out) override {
        if (!out) return E_INVALIDARG;
        return new_font(family->match(weight, stretch, style), families, family, out);
    }
    HRESULT GetMatchingFonts(UINT weight, UINT stretch, UINT style, IDWriteFontList **out) override {
        if (!out) return E_INVALIDARG;
        *out = new FontList(families, family, family->matches(weight, stretch, style));
        return S_OK;
    }
    HRESULT GetMatchingFonts_1(const DWRITE_FONT_AXIS_VALUE *axes, UINT count, IDWriteFontList2 **out) override;
};
HRESULT Font::GetFontFamily(IDWriteFontFamily **out) {
    if (!out) return E_INVALIDARG;
    *out = new FontFamily(families, family);
    return S_OK;
}
// Weight, width and slant from the values of axes.
static void face_of_axes(const DWRITE_FONT_AXIS_VALUE *axes, UINT count, UINT &weight, UINT &stretch, UINT &style) {
    weight = 400;
    stretch = 5;
    style = 0;
    for (UINT i = 0; i < count; i++) {
        uint32_t t = CFSwapInt32(axes[i].axisTag);
        float v = axes[i].value;
        if (t == tag("wght")) weight = UINT(std::clamp(v, 1.f, 999.f));
        if (t == tag("wdth")) stretch = v <= 56 ? 1 : v <= 69 ? 2 : v <= 81 ? 3 : v <= 94 ? 4 : v <= 106 ? 5 : v <= 119 ? 6 : v <= 137 ? 7 : v <= 175 ? 8 : 9;
        if (t == tag("ital") && v > 0) style = 2;
        if (t == tag("slnt") && v != 0 && !style) style = 1;
    }
}
HRESULT FontFamily::GetMatchingFonts_1(const DWRITE_FONT_AXIS_VALUE *axes, UINT count, IDWriteFontList2 **out) {
    if (!out || (count && !axes)) return E_INVALIDARG;
    UINT w, s, t;
    face_of_axes(axes, count, w, s, t);
    *out = new FontList(families, family, family->matches(w, s, t));
    return S_OK;
}

// A collection.

class Collection final : public Object<IDWriteFontCollection3> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A04");
    FamiliesPtr all;
    explicit Collection(FamiliesPtr f) : all(std::move(f)) {}
    void *other(const GUID &g) override { if (g == id) return this; no_interface("IDWriteFontCollection", g); return nullptr; }
    template <class T> HRESULT family(UINT i, T **out) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (i >= all->list.size()) return E_FAIL;
        *out = new FontFamily(all, all->list[i]);
        return S_OK;
    }
    UINT GetFontFamilyCount() override { return UINT(all->list.size()); }
    HRESULT GetFontFamily(UINT i, IDWriteFontFamily **out) override { return family(i, out); }
    HRESULT FindFamilyName(const WCHAR *name, UINT *index, BOOL *exists) override {
        if (!name || !index || !exists) return E_INVALIDARG;
        *exists = all->find(name, index) != nullptr;
        if (!*exists && all->mac) {
            // By a name in another language.
            bool plain = true;
            for (const WCHAR *c = name; *c; c++) plain &= *c < 0x80;
            FamilyPtr f = plain ? nullptr : system_family(name);
            if (f) *exists = all->find(f->name.c_str(), index) != nullptr;
        }
        return S_OK;
    }
    HRESULT GetFontFromFontFace(IDWriteFontFace *face, IDWriteFont **out) override {
        if (!out || !face) return E_INVALIDARG;
        *out = nullptr;
        Ref<FontFace> f = own<FontFace>(face);
        if (!f) return DWRITE_E_NOFONT;
        for (auto &n : f->entry->family_names()) if (FamilyPtr family = all->find(n.second.c_str()))
            for (auto &e : family->fonts()) if (e->font() == f->font || (e->font()->file && e->font()->file == f->font->file && e->font()->postscript() == f->font->postscript()))
                return new_font(e->with(f->simulations), all, family, out);
        for (auto &family : all->list) if (!all->mac) for (auto &e : family->fonts()) if (e->font() == f->font) return new_font(e->with(f->simulations), all, family, out);
        return DWRITE_E_NOFONT;
    }
    std::vector<EntryPtr> everything() { std::vector<EntryPtr> out; for (auto &f : all->list) out.insert(out.end(), f->fonts().begin(), f->fonts().end()); return out; }
    template <class T> HRESULT set(T **out) {
        if (!out) return E_INVALIDARG;
        void *p = nullptr;
        HRESULT r = new_set(everything(), mbi::iid<T>, { &p });
        *out = static_cast<T *>(p);
        return r;
    }
    HRESULT GetFontSet(IDWriteFontSet **out) override { return set(out); }
    HRESULT GetFontFamily_1(UINT i, IDWriteFontFamily1 **out) override { return family(i, out); }
    HRESULT GetFontFamily_2(UINT i, IDWriteFontFamily2 **out) override { return family(i, out); }
    HRESULT GetMatchingFonts(const WCHAR *name, const DWRITE_FONT_AXIS_VALUE *axes, UINT count, IDWriteFontList2 **out) override {
        if (!name || !out || (count && !axes)) return E_INVALIDARG;
        *out = nullptr;
        FamilyPtr f = all->find(name);
        UINT w, s, t;
        face_of_axes(axes, count, w, s, t);
        *out = new FontList(all, f, f ? f->matches(w, s, t) : std::vector<EntryPtr>());
        return S_OK;
    }
    UINT GetFontFamilyModel() override { return 1; }    // DWRITE_FONT_FAMILY_MODEL_WEIGHT_STRETCH_STYLE
    HRESULT GetFontSet_1(IDWriteFontSet1 **out) override { return set(out); }
    HANDLE GetExpirationEvent() override { return 0; }
};
HRESULT new_collection(FamiliesPtr f, const GUID &iid, mbi::any out) {
    if (f->mac) return system_collection()->QueryInterface(iid, out);
    return answer(new Collection(std::move(f)), iid, out);
}
Ref<IDWriteFontCollection3> system_collection() {
    // One for all, which never goes; another once the program has added fonts.
    static std::mutex lock;
    static FamiliesPtr of;
    static Collection *one;
    FamiliesPtr now = Families::system();
    std::lock_guard held(lock);
    if (of != now) { of = now; one = new Collection(now); }
    return Ref<IDWriteFontCollection3>::share(one);
}
FamiliesPtr families_of(IDWriteFontCollection *c) {
    if (!c) return Families::system();
    Ref<Collection> mine = own<Collection>(c);
    return mine ? mine->all : nullptr;
}

// A reference to a font, which can be made before it is needed.

class Reference final : public Object<IDWriteFontFaceReference1> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A05");
    EntryPtr e;
    explicit Reference(EntryPtr e) : e(std::move(e)) {}
    void *other(const GUID &g) override { return g == id ? this : nullptr; }
    template <class T> HRESULT face(EntryPtr of, T **out) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (!of || !of->font()) return DWRITE_E_FILEFORMAT;
        *out = new FontFace(of);
        return S_OK;
    }
    HRESULT CreateFontFace(IDWriteFontFace3 **out) override { return face(e, out); }
    HRESULT CreateFontFaceWithSimulations(UINT s, IDWriteFontFace3 **out) override { return face(e->with(s), out); }
    BOOL Equals(IDWriteFontFaceReference *o) override { Ref<Reference> r = own<Reference>(o); return r && e->same(*r->e); }
    UINT GetFontFaceIndex() override { UINT i = 0; e->file(&i); return i; }
    UINT GetSimulations() override { return e->simulations; }
    HRESULT GetFontFile(IDWriteFontFile **out) override {
        if (!out) return E_INVALIDARG;
        *out = e->file(nullptr).give();
        return *out ? S_OK : DWRITE_E_FILENOTFOUND;
    }
    uint64_t GetLocalFileSize() override { return GetFileSize(); }
    uint64_t GetFileSize() override { FilePtr d; Ref<FontFile> f = e->file(nullptr); return f && f->load(d) >= 0 ? d->size : 0; }
    HRESULT GetFileTime(uint64_t *time) override {
        if (!time) return E_INVALIDARG;
        FilePtr d;
        Ref<FontFile> f = e->file(nullptr);
        if (!f) return DWRITE_E_FILENOTFOUND;
        HRESULT r = f->load(d);
        *time = r >= 0 ? d->time : 0;
        return r;
    }
    UINT GetLocality() override { return 2; }
    HRESULT EnqueueFontDownloadRequest() override { return S_OK; }
    HRESULT EnqueueCharacterDownloadRequest(const WCHAR *, UINT) override { return S_OK; }
    HRESULT EnqueueGlyphDownloadRequest(const uint16_t *, UINT) override { return S_OK; }
    HRESULT EnqueueFileFragmentDownloadRequest(uint64_t, uint64_t) override { return S_OK; }
    HRESULT CreateFontFace_1(IDWriteFontFace5 **out) override { return face(e, out); }
    UINT GetFontAxisValueCount() override { return UINT(e->axes.size()); }
    HRESULT GetFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) override {
        if (count && !values) return E_INVALIDARG;
        if (count < e->axes.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        std::copy(e->axes.begin(), e->axes.end(), values);
        return S_OK;
    }
};
HRESULT new_reference(EntryPtr e, const GUID &iid, mbi::any out) { return answer(new Reference(std::move(e)), iid, out); }

// The font of a file with all the values that its axes can have.
class Resource final : public Object<IDWriteFontResource> {
    Ref<FontFile> file;
    UINT index;
    FontPtr font;
    std::vector<DWRITE_FONT_AXIS_RANGE> axes;
public:
    Resource(Ref<FontFile> f, UINT i, FontPtr p) : file(std::move(f)), index(i), font(std::move(p)), axes(axes_of(*font)) {}
    HRESULT GetFontFile(IDWriteFontFile **out) override { if (!out) return E_INVALIDARG; *out = Ref(file).give(); return S_OK; }
    UINT GetFontFaceIndex() override { return index; }
    UINT GetFontAxisCount() override { return UINT(axes.size()); }
    HRESULT GetDefaultFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) override {
        if (count && !values) return E_INVALIDARG;
        if (count < axes.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        Table t = font->table(tag("fvar"));
        for (size_t i = 0; i < axes.size(); i++) values[i] = { axes[i].axisTag, float(int32_t(t.u32(t.u16(4) + i * t.u16(10) + 8))) / 65536 };
        return S_OK;
    }
    HRESULT GetFontAxisRanges(DWRITE_FONT_AXIS_RANGE *ranges, UINT count) override {
        if (count && !ranges) return E_INVALIDARG;
        if (count < axes.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        std::copy(axes.begin(), axes.end(), ranges);
        return S_OK;
    }
    UINT GetFontAxisAttributes(UINT i) override {
        if (i >= axes.size()) return 0;
        Table t = font->table(tag("fvar"));
        return (axes[i].minValue < axes[i].maxValue ? 1u : 0u) | (t.u16(t.u16(4) + size_t(i) * t.u16(10) + 16) & 1 ? 2u : 0u);
    }
    HRESULT GetAxisNames(UINT i, IDWriteLocalizedStrings **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (i >= axes.size()) return E_INVALIDARG;
        Table t = font->table(tag("fvar"));
        *out = new Strings(font->names(t.u16(t.u16(4) + size_t(i) * t.u16(10) + 18)));
        return S_OK;
    }
    UINT GetAxisValueNameCount(UINT) override { return 0; }
    HRESULT GetAxisValueNames(UINT, UINT, DWRITE_FONT_AXIS_RANGE *, IDWriteLocalizedStrings **out) override { if (out) *out = nullptr; return E_INVALIDARG; }
    BOOL HasVariations() override { return font->varies; }
    EntryPtr entry(UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count) {
        std::vector<DWRITE_FONT_AXIS_VALUE> v(values, values + count);
        FilePtr d;
        if (file->load(d) < 0) return nullptr;
        FontPtr f = open_font(d, index, font->varies ? v : std::vector<DWRITE_FONT_AXIS_VALUE>());
        if (!f) return nullptr;
        auto e = std::make_shared<Entry>(f, file, index, simulations);
        e->axes = v;
        return e;
    }
    HRESULT CreateFontFace(UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count, IDWriteFontFace5 **out) override {
        if (!out || (count && !values)) return E_INVALIDARG;
        EntryPtr e = entry(simulations, values, count);
        *out = e ? new FontFace(e) : nullptr;
        return e ? S_OK : DWRITE_E_FILEFORMAT;
    }
    HRESULT CreateFontFaceReference(UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count, IDWriteFontFaceReference1 **out) override {
        if (!out || (count && !values)) return E_INVALIDARG;
        EntryPtr e = entry(simulations, values, count);
        *out = e ? new Reference(e) : nullptr;
        return e ? S_OK : DWRITE_E_FILEFORMAT;
    }
};
HRESULT new_resource(Ref<FontFile> file, UINT index, IDWriteFontResource **out) {
    *out = nullptr;
    FilePtr d;
    if (!file) return E_INVALIDARG;
    if (HRESULT r = file->load(d); r < 0) return r;
    FontPtr f = open_font(d, index);
    if (!f) return DWRITE_E_FILEFORMAT;
    *out = new Resource(std::move(file), index, std::move(f));
    return S_OK;
}

// Sets.

std::vector<EntryPtr> system_fonts() {
    static std::mutex lock;
    static FamiliesPtr of;
    static std::vector<EntryPtr> all;
    FamiliesPtr now = Families::system();
    std::lock_guard held(lock);
    if (of != now) { of = now; all.clear(); for (auto &f : now->list) all.insert(all.end(), f->fonts().begin(), f->fonts().end()); }
    return all;
}

class FontSet final : public Object<IDWriteFontSet3> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A06");
    std::vector<EntryPtr> list;
    explicit FontSet(std::vector<EntryPtr> l) : list(std::move(l)) {}
    void *other(const GUID &g) override { if (g == id) return this; no_interface("IDWriteFontSet", g); return nullptr; }
    template <class T> HRESULT part(std::vector<EntryPtr> l, T **out) { *out = new FontSet(std::move(l)); return S_OK; }
    static bool fits(Entry &e, const DWRITE_FONT_PROPERTY &p) {
        for (auto &v : e.property(p.propertyId)) if (same_text(v.second.c_str(), p.propertyValue ? p.propertyValue : u"") && (!p.localeName || !*p.localeName || v.first.empty() || same_text(v.first.c_str(), p.localeName))) return true;
        return false;
    }
    static bool within(Entry &e, const DWRITE_FONT_AXIS_RANGE &r) {
        FontFace f(e.shared_from_this());
        std::vector<DWRITE_FONT_AXIS_VALUE> now(f.GetFontAxisValueCount());
        f.GetFontAxisValues(now.data(), UINT(now.size()));
        for (auto &v : now) if (v.axisTag == r.axisTag) return v.value >= r.minValue && v.value <= r.maxValue;
        return false;
    }
    template <class T> std::vector<UINT> choose(const T *want, UINT count, bool any) {
        std::vector<UINT> out;
        for (UINT i = 0; i < list.size(); i++) {
            UINT n = 0;
            for (UINT k = 0; k < count; k++) if constexpr (std::is_same_v<T, DWRITE_FONT_PROPERTY>) n += fits(*list[i], want[k]); else n += within(*list[i], want[k]);
            if (any ? n || !count : n == count) out.push_back(i);
        }
        return out;
    }
    std::vector<EntryPtr> these(const std::vector<UINT> &places) { std::vector<EntryPtr> out; for (UINT i : places) out.push_back(list[i]); return out; }

    UINT GetFontCount() override { return UINT(list.size()); }
    HRESULT GetFontFaceReference(UINT i, IDWriteFontFaceReference **out) override {
        if (!out) return E_INVALIDARG;
        *out = i < list.size() ? new Reference(list[i]) : nullptr;
        return *out ? S_OK : E_INVALIDARG;
    }
    HRESULT find(Entry *e, UINT *index, BOOL *exists) {
        *index = ~0u;
        *exists = 0;
        for (UINT i = 0; e && i < list.size() && !*exists; i++) if (list[i]->same(*e)) { *index = i; *exists = 1; }
        return S_OK;
    }
    HRESULT FindFontFaceReference(IDWriteFontFaceReference *r, UINT *index, BOOL *exists) override {
        if (!r || !index || !exists) return E_INVALIDARG;
        Ref<Reference> mine = own<Reference>(r);
        return find(mine ? mine->e.get() : nullptr, index, exists);
    }
    HRESULT FindFontFace(IDWriteFontFace *f, UINT *index, BOOL *exists) override {
        if (!f || !index || !exists) return E_INVALIDARG;
        Ref<FontFace> mine = own<FontFace>(f);
        return find(mine ? mine->entry.get() : nullptr, index, exists);
    }
    HRESULT values(UINT id, const WCHAR *locales, IDWriteStringList **out) {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (id < 1 || id > 13) return E_INVALIDARG;
        Locales all;
        std::map<std::pair<std::u16string, std::u16string>, bool> seen;
        std::vector<std::u16string> wanted;
        for (std::u16string l = locales ? locales : u""; !l.empty();) { size_t e = std::min(l.find(u';'), l.size()); wanted.push_back(l.substr(0, e)); l.erase(0, e + 1); }
        for (auto &e : list) {
            Locales v = e->property(id);
            if (locales && v.size() > 1) {
                size_t best = 0;
                bool found = false;
                for (auto &w : wanted) for (size_t i = 0; i < v.size() && !found; i++) if (same_text(v[i].first.c_str(), w.c_str())) { best = i; found = true; }
                v = { v[best] };
            }
            for (auto &one : v) if (!std::exchange(seen[one], true)) all.push_back(one);
        }
        *out = new StringList(std::move(all));
        return S_OK;
    }
    HRESULT GetPropertyValues(UINT id, IDWriteStringList **out) override { return values(id, nullptr, out); }
    HRESULT GetPropertyValues_1(UINT id, const WCHAR *locales, IDWriteStringList **out) override { return values(id, locales ? locales : u"en-us", out); }
    HRESULT GetPropertyValues_2(UINT i, UINT id, BOOL *exists, IDWriteLocalizedStrings **out) override {
        if (!exists || !out) return E_INVALIDARG;
        *exists = 0;
        *out = nullptr;
        if (i >= list.size() || id < 1 || id > 13) return E_INVALIDARG;
        Locales v = list[i]->property(id);
        if (v.empty()) return S_OK;
        *exists = 1;
        *out = new Strings(std::move(v));
        return S_OK;
    }
    HRESULT GetPropertyOccurrenceCount(const DWRITE_FONT_PROPERTY *p, UINT *count) override {
        if (!p || !count) return E_INVALIDARG;
        *count = UINT(choose(p, 1, false).size());
        return S_OK;
    }
    HRESULT GetMatchingFonts_1(const WCHAR *family, UINT weight, UINT stretch, UINT style, IDWriteFontSet **out) override {
        if (!family || !out) return E_INVALIDARG;
        FamilyPtr f = Families::of(list)->find(family);
        return part(f ? f->matches(weight, stretch, style) : std::vector<EntryPtr>(), out);
    }
    HRESULT GetMatchingFonts(mbi::in<DWRITE_FONT_PROPERTY, mbi::times(2)> p, UINT count, IDWriteFontSet **out) override {
        if (!out || (count && !p)) return E_INVALIDARG;
        return part(these(choose(p.to, count, false)), out);
    }
    HRESULT GetMatchingFonts_2(const DWRITE_FONT_PROPERTY *p, const DWRITE_FONT_AXIS_VALUE *axes, UINT count, IDWriteFontSet1 **out) override {
        if (!out || (count && !axes)) return E_INVALIDARG;
        std::vector<EntryPtr> l = p ? these(choose(p, 1, false)) : list;
        UINT w, s, t;
        face_of_axes(axes, count, w, s, t);
        std::stable_sort(l.begin(), l.end(), [&](auto &a, auto &b) { return distance(*a, w, s, t) < distance(*b, w, s, t); });
        return part(std::move(l), out);
    }
    HRESULT GetFirstFontResources(IDWriteFontSet1 **out) override {
        if (!out) return E_INVALIDARG;
        std::vector<EntryPtr> l;
        std::map<std::pair<std::string, UINT>, bool> seen;
        for (auto &e : list) {
            UINT i = 0;
            Ref<FontFile> f = e->file(&i);
            std::string key = f ? std::string(f->key.begin(), f->key.end()) : std::string();
            if (!std::exchange(seen[{ key, i }], true)) l.push_back(e);
        }
        return part(std::move(l), out);
    }
    HRESULT GetFilteredFonts_2(const UINT *indices, UINT count, IDWriteFontSet1 **out) override {
        if (!out || (count && !indices)) return E_INVALIDARG;
        for (UINT i = 0; i < count; i++) if (indices[i] >= list.size()) return E_INVALIDARG;
        return part(these({ indices, indices + count }), out);
    }
    HRESULT GetFilteredFonts_1(const DWRITE_FONT_AXIS_RANGE *r, UINT count, BOOL any, IDWriteFontSet1 **out) override {
        if (!out || (count && !r)) return E_INVALIDARG;
        return part(these(choose(r, count, any)), out);
    }
    HRESULT GetFilteredFonts(mbi::in<DWRITE_FONT_PROPERTY, mbi::times(2)> p, UINT count, BOOL any, IDWriteFontSet1 **out) override {
        if (!out || (count && !p)) return E_INVALIDARG;
        return part(these(choose(p.to, count, any)), out);
    }
    template <class T> static HRESULT give(const std::vector<T> &from, T *to, UINT room, UINT *actual) {
        if (!actual || (room && !to)) return E_INVALIDARG;
        *actual = UINT(from.size());
        if (room < from.size()) return DWRITE_E_INSUFFICIENT_BUFFER;
        std::copy(from.begin(), from.end(), to);
        return S_OK;
    }
    HRESULT GetFilteredFontIndices_1(const DWRITE_FONT_AXIS_RANGE *r, UINT count, BOOL any, UINT *indices, UINT room, UINT *actual) override { return count && !r ? E_INVALIDARG : give(choose(r, count, any), indices, room, actual); }
    HRESULT GetFilteredFontIndices(mbi::in<DWRITE_FONT_PROPERTY, mbi::times(2)> p, UINT count, BOOL any, UINT *indices, UINT room, UINT *actual) override { return count && !p ? E_INVALIDARG : give(choose(p.to, count, any), indices, room, actual); }
    static std::vector<DWRITE_FONT_AXIS_RANGE> spans(EntryPtr &e) {
        if (e->font()->varies) return axes_of(*e->font());
        FontFace f(e);
        std::vector<DWRITE_FONT_AXIS_VALUE> now(f.GetFontAxisValueCount());
        f.GetFontAxisValues(now.data(), UINT(now.size()));
        std::vector<DWRITE_FONT_AXIS_RANGE> out;
        for (auto &v : now) out.push_back({ v.axisTag, v.value, v.value });
        return out;
    }
    HRESULT GetFontAxisRanges_1(UINT i, DWRITE_FONT_AXIS_RANGE *ranges, UINT room, UINT *actual) override { return i < list.size() ? give(spans(list[i]), ranges, room, actual) : E_INVALIDARG; }
    HRESULT GetFontAxisRanges(DWRITE_FONT_AXIS_RANGE *ranges, UINT room, UINT *actual) override {
        std::vector<DWRITE_FONT_AXIS_RANGE> all;
        for (auto &e : list) for (auto &r : spans(e)) {
            auto at = std::find_if(all.begin(), all.end(), [&](auto &a) { return a.axisTag == r.axisTag; });
            if (at == all.end()) all.push_back(r);
            else { at->minValue = std::min(at->minValue, r.minValue); at->maxValue = std::max(at->maxValue, r.maxValue); }
        }
        return give(all, ranges, room, actual);
    }
    HRESULT GetFontFaceReference_1(UINT i, IDWriteFontFaceReference1 **out) override {
        if (!out) return E_INVALIDARG;
        *out = i < list.size() ? new Reference(list[i]) : nullptr;
        return *out ? S_OK : E_INVALIDARG;
    }
    HRESULT CreateFontResource(UINT i, IDWriteFontResource **out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (i >= list.size()) return E_INVALIDARG;
        UINT index = 0;
        Ref<FontFile> f = list[i]->file(&index);
        return new_resource(f, index, out);
    }
    HRESULT CreateFontFace(UINT i, IDWriteFontFace5 **out) override {
        if (!out) return E_INVALIDARG;
        *out = i < list.size() && list[i]->font() ? new FontFace(list[i]) : nullptr;
        return *out ? S_OK : E_INVALIDARG;
    }
    UINT GetFontLocality(UINT) override { return 2; }
    HANDLE GetExpirationEvent() override { return 0; }
    UINT GetFontSourceType(UINT i) override { return i < list.size() ? (list[i]->font() && list[i]->font()->file ? 0 : 1) : 0; }     // PER_MACHINE for the Mac's
    std::u16string source(UINT i) {
        if (i >= list.size()) return {};
        Ref<FontFile> f = list[i]->file(nullptr);
        if (!f || f->loader.get() != local_loader()) return {};
        UINT n = 0;
        local_loader()->GetFilePathLengthFromKey(f->key.data(), UINT(f->key.size()), &n);
        std::u16string t(n + 1, 0);
        local_loader()->GetFilePathFromKey(f->key.data(), UINT(f->key.size()), t.data(), n + 1);
        t.resize(n);
        return t;
    }
    UINT GetFontSourceNameLength(UINT i) override { return UINT(source(i).size()); }
    HRESULT GetFontSourceName(UINT i, WCHAR *to, UINT room) override { return i < list.size() ? put_text(source(i), to, room) : E_INVALIDARG; }
};
std::vector<EntryPtr> entries_of(IDWriteFontSet *set) {
    if (Ref<FontSet> mine = own<FontSet>(set)) return mine->list;
    return {};
}
HRESULT new_set(std::vector<EntryPtr> list, const GUID &iid, mbi::any out) { return answer(new FontSet(std::move(list)), iid, out); }

class SetBuilder final : public Object<IDWriteFontSetBuilder2> {
    std::vector<EntryPtr> list;
    static void give(Entry &e, const DWRITE_FONT_PROPERTY *p, UINT count) {
        for (UINT i = 0; i < count; i++) {
            std::pair<std::u16string, std::u16string> v = { p[i].localeName ? p[i].localeName : u"", p[i].propertyValue ? p[i].propertyValue : u"" };
            auto at = std::find_if(e.given.begin(), e.given.end(), [&](auto &g) { return g.first == p[i].propertyId; });
            if (at == e.given.end()) e.given.push_back({ p[i].propertyId, { v } });
            else at->second.push_back(v);
        }
    }
    HRESULT add(EntryPtr e, const DWRITE_FONT_PROPERTY *p, UINT count) {
        if (count && !p) return E_INVALIDARG;
        if (count) {
            UINT i = 0;
            Ref<FontFile> f = e->file(&i);
            auto n = std::make_shared<Entry>(e->font(), f, i, e->simulations);
            n->descriptor = e->descriptor;
            n->axes = e->axes;
            give(*n, p, count);
            e = n;
        }
        list.push_back(std::move(e));
        return S_OK;
    }
public:
    HRESULT AddFontFaceReference_1(IDWriteFontFaceReference *r, mbi::in<DWRITE_FONT_PROPERTY, mbi::times(3)> p, UINT count) override {
        Ref<Reference> mine = own<Reference>(r);
        return mine ? add(mine->e, p, count) : E_INVALIDARG;
    }
    HRESULT AddFontFaceReference(IDWriteFontFaceReference *r) override { return AddFontFaceReference_1(r, { nullptr }, 0); }
    HRESULT AddFontSet(IDWriteFontSet *s) override {
        Ref<FontSet> mine = own<FontSet>(s);
        if (!mine) return E_INVALIDARG;
        list.insert(list.end(), mine->list.begin(), mine->list.end());
        return S_OK;
    }
    HRESULT CreateFontSet(IDWriteFontSet **out) override { if (!out) return E_INVALIDARG; *out = new FontSet(list); return S_OK; }
    HRESULT AddFontFile(IDWriteFontFile *f) override {
        Ref<FontFile> mine = own_file(f);
        return mine ? entries_of_file(mine, list) : E_INVALIDARG;
    }
    HRESULT AddFont(IDWriteFontFile *f, UINT index, UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count, const DWRITE_FONT_AXIS_RANGE *, UINT, mbi::in<DWRITE_FONT_PROPERTY, mbi::times(9)> p, UINT properties) override {
        Ref<FontFile> mine = own_file(f);
        if (!mine || (count && !values)) return E_INVALIDARG;
        FilePtr d;
        if (HRESULT r = mine->load(d); r < 0) return r;
        std::vector<DWRITE_FONT_AXIS_VALUE> v(values, values + count);
        FontPtr font = open_font(d, index, v);
        if (!font) return DWRITE_E_FILEFORMAT;
        auto e = std::make_shared<Entry>(font, mine, index, simulations);
        e->axes = v;
        return add(e, p, properties);
    }
    HRESULT AddFontFile_1(const WCHAR *path) override {
        IDWriteFontFile *f = nullptr;
        if (HRESULT r = file_of_windows(path, nullptr, &f); r < 0) return r;
        Ref<IDWriteFontFile> hold(f);
        return AddFontFile(f);
    }
};
HRESULT new_set_builder(const GUID &iid, mbi::any out) { return answer(new SetBuilder, iid, out); }

} // namespace dw
