// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Fonts, as the parts of dwrite.dll and Direct2D have them: a font is Core Text's, of the size at which a unit of its
// design is one point.
#pragma once
#include <CoreText/CoreText.h>
#include <map>
#include <mutex>
#include <optional>
#include <unordered_map>
#include "dwrite.hpp"

namespace dw {

enum { BOLD = 1, OBLIQUE = 2 };                         // simulations
constexpr double slant = 0.364;                         // 20 degrees
constexpr uint32_t tag(const char (&t)[5]) { return uint32_t(uint8_t(t[0])) << 24 | uint32_t(uint8_t(t[1])) << 16 | uint32_t(uint8_t(t[2])) << 8 | uint8_t(t[3]); }

// The bytes of a font file, where the program can read them.
struct FileData {
    const uint8_t *at = nullptr;
    size_t size = 0;
    uint64_t time = 0;                                  // when it was written, FILETIME
    Bytes own;
    bool mapped = false;
    ~FileData();
    static std::shared_ptr<FileData> open(const std::string &path);
    // What is at `from` now, which stays as it is when that changes or goes. Of a mapped file it takes no memory.
    static std::shared_ptr<FileData> of(const void *from, size_t size);
};
using FilePtr = std::shared_ptr<FileData>;

struct Table { const uint8_t *at = nullptr; size_t size = 0;
    uint16_t u16(size_t i) const { return i + 2 <= size ? uint16_t(at[i] << 8 | at[i + 1]) : 0; }
    int16_t s16(size_t i) const { return int16_t(u16(i)); }
    uint32_t u32(size_t i) const { return uint32_t(u16(i)) << 16 | u16(i + 2); }
    explicit operator bool() const { return at != nullptr; } };

using Locales = std::vector<std::pair<std::u16string, std::u16string>>;    // each a locale's name and the text

struct FontData : std::enable_shared_from_this<FontData> {
    CF<CTFontRef> font;
    FilePtr file;                                       // what the font reads from, if it isn't the system's
    UINT units = 1000, weight = 400, stretch = 5, style = 0;
    uint16_t glyphs = 0;
    DWRITE_FONT_METRICS1 metrics{};
    uint8_t panose[10] = {};
    bool symbol = false, fixed = false, layers = false, pictures = false, cff = false, varies = false;

    static std::shared_ptr<FontData> make(CTFontRef any_size, FilePtr file);
    static std::shared_ptr<FontData> of(CTFontRef f);   // the one there is for a font of the system's
    Table table(uint32_t tag);                          // stays as long as the font
    CGPathRef outline(uint16_t glyph);                  // in design units, y up; stays as long as the font
    CF<CTFontRef> sized(double em);
    double advance(uint16_t glyph);
    double advance_down(uint16_t glyph);
    void glyphs_of(const UINT *codes, size_t count, uint16_t *out);
    uint16_t glyph_of(UINT code) { uint16_t g = 0; glyphs_of(&code, 1, &g); return g; }
    const std::vector<DWRITE_UNICODE_RANGE> &ranges();
    bool has(UINT code);
    Locales names(int id);                              // of the name table
    std::u16string postscript();
    ~FontData();
private:
    std::mutex lock;
    std::map<uint32_t, Table> tables;
    std::vector<FilePtr> kept;                          // what those tables lie in that are not in the file
    std::unordered_map<uint16_t, CF<CGPathRef>> outlines;
    std::unordered_map<uint16_t, float> advances;
    std::map<double, CF<CTFontRef>> sizes;
    std::vector<DWRITE_UNICODE_RANGE> covered;
    bool ranged = false;
    void read();
};
using FontPtr = std::shared_ptr<FontData>;
FontPtr open_font(const FilePtr &file, UINT index, const std::vector<DWRITE_FONT_AXIS_VALUE> &axes = {});
// How many fonts a file has, 0 if it is none, and its DWRITE_FONT_FILE_TYPE and DWRITE_FONT_FACE_TYPE.
UINT faces_of(const FileData &file, UINT &type, UINT &face_type);

class FontFile final : public Object<IDWriteFontFile> {
    std::mutex lock;
    FilePtr data;
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A01");
    Ref<IDWriteFontFileLoader> loader;
    Bytes key;
    FontFile(Ref<IDWriteFontFileLoader> loader, Bytes key) : loader(std::move(loader)), key(std::move(key)) {}
    void *other(const GUID &g) override { return g == id ? this : nullptr; }
    HRESULT load(FilePtr &out);
    HRESULT GetReferenceKey(mbi::out<const void *> key, UINT *size) override;
    HRESULT GetLoader(IDWriteFontFileLoader **out) override;
    HRESULT Analyze(BOOL *supported, UINT *type, UINT *face_type, UINT *faces) override;
};
Ref<FontFile> file_of_mac(const std::string &path);             // a file of the system's
HRESULT file_of_windows(const WCHAR *path, const uint64_t *time, IDWriteFontFile **out);
IDWriteLocalFontFileLoader *local_loader();
// An object of this DLL's behind an interface, or nothing for one of the program's.
template <class T> Ref<T> own(IUnknown *o) {
    void *p = nullptr;
    if (!o || o->QueryInterface(T::id, { &p }) < 0) return {};
    return Ref<T>(static_cast<T *>(p));
}
Ref<FontFile> own_file(IDWriteFontFile *file);                  // also for one that isn't, by its loader and its key

// One font of a family: known by its descriptor until something needs more of it.
struct Entry : std::enable_shared_from_this<Entry> {
    CF<CTFontDescriptorRef> descriptor;
    std::u16string asked;                               // the family's name on Windows, if another font stands in
    std::vector<std::pair<UINT, Locales>> given;        // properties that a program gave it
    std::vector<DWRITE_FONT_AXIS_VALUE> axes;
    UINT simulations = 0;
    FontPtr font();
    Ref<FontFile> file(UINT *index);                    // and which font of the file it is
    Entry() = default;
    Entry(FontPtr f, Ref<FontFile> file, UINT index, UINT simulations = 0) : simulations(simulations), data(std::move(f)), from(std::move(file)), index(index), opened(true) {}
    UINT weight() { FontPtr f = font(); return f ? (simulations & BOLD && f->weight < 700 ? 700 : f->weight) : 400; }
    UINT stretch() { FontPtr f = font(); return f ? f->stretch : 5; }
    UINT style() { FontPtr f = font(); return f ? (simulations & OBLIQUE && !f->style ? 1 : f->style) : 0; }
    Locales family_names(), face_names(), informational(UINT id), property(UINT id);
    std::shared_ptr<Entry> with(UINT simulations);
    bool same(Entry &o);
private:
    std::mutex lock;
    FontPtr data;
    Ref<FontFile> from;
    UINT index = 0;
    bool opened = false;
};
using EntryPtr = std::shared_ptr<Entry>;

struct Family {
    std::u16string name, asked;
    CF<CFStringRef> system;                             // the Mac's name of it
    std::once_flag once;
    std::vector<EntryPtr> list;
    const std::vector<EntryPtr> &fonts();
    EntryPtr match(UINT weight, UINT stretch, UINT style);
    std::vector<EntryPtr> matches(UINT weight, UINT stretch, UINT style);
};
using FamilyPtr = std::shared_ptr<Family>;

struct Families {
    std::vector<FamilyPtr> list;
    std::map<std::u16string, UINT> places;              // by the name in small letters
    void add(FamilyPtr f);
    FamilyPtr find(const WCHAR *name, UINT *index = nullptr);
    bool mac = false;                                   // all of the Mac's, as `system` gives them
    static std::shared_ptr<Families> system();          // made anew when the program adds fonts
    static std::shared_ptr<Families> of(const std::vector<EntryPtr> &fonts);
};
using FamiliesPtr = std::shared_ptr<Families>;
FamilyPtr system_family(const WCHAR *name);             // also by the names that only GDI has, such as MS Shell Dlg
FamilyPtr usual_family();                               // for a name that nothing has

class Strings final : public Object<IDWriteLocalizedStrings> {
public:
    Locales list;
    explicit Strings(Locales l) : list(std::move(l)) {}
    UINT GetCount() override { return UINT(list.size()); }
    HRESULT FindLocaleName(const WCHAR *locale, UINT *index, BOOL *exists) override;
    HRESULT GetLocaleNameLength(UINT index, UINT *length) override;
    HRESULT GetLocaleName(UINT index, WCHAR *to, UINT room) override;
    HRESULT GetStringLength(UINT index, UINT *length) override;
    HRESULT GetString(UINT index, WCHAR *to, UINT room) override;
};

class FontFace final : public Object<IDWriteFontFace5> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A02");
    EntryPtr entry;
    FontPtr font;
    UINT simulations;
    explicit FontFace(EntryPtr e) : entry(std::move(e)), font(entry->font()), simulations(entry->simulations) {}
    void *other(const GUID &g) override { if (g == id) return this; if (!(g == mbi::iid<IDWriteFontFace5>)) no_interface("IDWriteFontFace", g); return nullptr; }
    // A glyph's box and advance in design units, with what the simulations change.
    void measure(const uint16_t *glyphs, UINT count, DWRITE_GLYPH_METRICS *out, bool sideways);
    double advance(uint16_t glyph, bool sideways);
    CGPathRef outline(uint16_t glyph);                  // as FontData's, with the simulations
    std::mutex lock;
    std::unordered_map<uint16_t, CF<CGPathRef>> changed;

    UINT GetType() override { return font->cff ? 0 : 1; }
    HRESULT GetFiles(UINT *count, mbi::out<IDWriteFontFile *, mbi::at(1)> files) override;
    UINT GetIndex() override { UINT i = 0; entry->file(&i); return i; }
    UINT GetSimulations() override { return simulations; }
    BOOL IsSymbolFont() override { return font->symbol; }
    void GetMetrics(DWRITE_FONT_METRICS *out) override { if (out) *out = font->metrics; }
    uint16_t GetGlyphCount() override { return font->glyphs; }
    HRESULT GetDesignGlyphMetrics(const uint16_t *glyphs, UINT count, DWRITE_GLYPH_METRICS *out, BOOL sideways) override;
    HRESULT GetGlyphIndices(const UINT *codes, UINT count, uint16_t *glyphs) override;
    HRESULT TryGetFontTable(UINT tag, mbi::out<const void *> data, UINT *size, mbi::out<void *> context, BOOL *exists) override;
    void ReleaseFontTable(void *) override {}
    HRESULT GetGlyphRunOutline(float em, const uint16_t *glyphs, const float *advances, const DWRITE_GLYPH_OFFSET *offsets, UINT count, BOOL sideways, BOOL right_to_left, ID2D1SimplifiedGeometrySink *sink) override;
    HRESULT GetRecommendedRenderingMode(float em, float pixels, UINT measuring, IDWriteRenderingParams *params, UINT *mode) override;
    HRESULT GetGdiCompatibleMetrics(float em, float pixels, const DWRITE_MATRIX *transform, DWRITE_FONT_METRICS *out) override;
    HRESULT GetGdiCompatibleGlyphMetrics(float em, float pixels, const DWRITE_MATRIX *transform, BOOL natural, const uint16_t *glyphs, UINT count, DWRITE_GLYPH_METRICS *out, BOOL sideways) override;
    void GetMetrics_1(DWRITE_FONT_METRICS1 *out) override { if (out) *out = font->metrics; }
    HRESULT GetGdiCompatibleMetrics_1(float em, float pixels, const DWRITE_MATRIX *transform, DWRITE_FONT_METRICS1 *out) override;
    void GetCaretMetrics(DWRITE_CARET_METRICS *out) override;
    HRESULT GetUnicodeRanges(UINT room, DWRITE_UNICODE_RANGE *ranges, UINT *actual) override;
    BOOL IsMonospacedFont() override { return font->fixed; }
    HRESULT GetDesignGlyphAdvances(UINT count, const uint16_t *glyphs, int32_t *advances, BOOL sideways) override;
    HRESULT GetGdiCompatibleGlyphAdvances(float em, float pixels, const DWRITE_MATRIX *transform, BOOL natural, BOOL sideways, UINT count, const uint16_t *glyphs, int32_t *advances) override;
    HRESULT GetKerningPairAdjustments(UINT count, const uint16_t *glyphs, int32_t *adjustments) override;
    BOOL HasKerningPairs() override;
    HRESULT GetRecommendedRenderingMode_1(float em, float x, float y, const DWRITE_MATRIX *transform, BOOL sideways, UINT outline, UINT measuring, UINT *mode) override;
    HRESULT GetVerticalGlyphVariants(UINT count, const uint16_t *nominal, uint16_t *vertical) override;
    BOOL HasVerticalGlyphVariants() override;
    BOOL IsColorFont() override { return font->layers || font->pictures; }
    UINT GetColorPaletteCount() override;
    UINT GetPaletteEntryCount() override;
    HRESULT GetPaletteEntries(UINT palette, UINT first, UINT count, DWRITE_COLOR *out) override;
    HRESULT GetRecommendedRenderingMode_2(float em, float x, float y, const DWRITE_MATRIX *transform, BOOL sideways, UINT outline, UINT measuring, IDWriteRenderingParams *params, UINT *mode, UINT *fit) override;
    HRESULT GetFontFaceReference(IDWriteFontFaceReference **out) override;
    void GetPanose(uint8_t *out) override { if (out) memcpy(out, font->panose, 10); }
    UINT GetWeight() override { return entry->weight(); }
    UINT GetStretch() override { return entry->stretch(); }
    UINT GetStyle() override { return entry->style(); }
    HRESULT GetFamilyNames(IDWriteLocalizedStrings **out) override;
    HRESULT GetFaceNames(IDWriteLocalizedStrings **out) override;
    HRESULT GetInformationalStrings(UINT id, IDWriteLocalizedStrings **out, BOOL *exists) override;
    BOOL HasCharacter(UINT code) override { return font->has(code); }
    HRESULT GetRecommendedRenderingMode_3(float em, float x, float y, const DWRITE_MATRIX *transform, BOOL sideways, UINT outline, UINT measuring, IDWriteRenderingParams *params, UINT *mode, UINT *fit) override;
    BOOL IsCharacterLocal(UINT) override { return 1; }
    BOOL IsGlyphLocal(uint16_t) override { return 1; }
    HRESULT AreCharactersLocal(const WCHAR *, UINT, BOOL, BOOL *are) override { if (!are) return E_POINTER; *are = 1; return S_OK; }
    HRESULT AreGlyphsLocal(const uint16_t *, UINT, BOOL, BOOL *are) override { if (!are) return E_POINTER; *are = 1; return S_OK; }
    HRESULT GetGlyphImageFormats_1(uint16_t glyph, UINT first, UINT last, UINT *formats) override;
    UINT GetGlyphImageFormats() override;
    HRESULT GetGlyphImageData(uint16_t glyph, UINT pixels, UINT format, mbi::out<DWRITE_GLYPH_IMAGE_DATA> out, mbi::out<HANDLE> context) override;
    void ReleaseGlyphImageData(HANDLE context) override { delete reinterpret_cast<Bytes *>(static_cast<uint64_t>(context)); }
    UINT GetFontAxisValueCount() override;
    HRESULT GetFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) override;
    BOOL HasVariations() override { return font->varies; }
    HRESULT GetFontResource(IDWriteFontResource **out) override;
    BOOL Equals(IDWriteFontFace *other) override;
};
// Whether a glyph of a font has colors, as layers of the COLR table: each a glyph and an entry of the palette.
struct Layer { uint16_t glyph, color; };
std::vector<Layer> layers_of(FontData &font, uint16_t glyph);
bool palette_color(FontData &font, UINT palette, UINT index, DWRITE_COLOR &out);
// Each glyph of a run with where it goes: from its design units, y up, to the run's, y down, from the run's origin.
void each_glyph(const DWRITE_GLYPH_RUN &run, FontFace &face, const std::function<void(uint16_t glyph, const CGAffineTransform &to)> &work);
// A path as figures, all of them closed.
void give_path(CGPathRef path, const CGAffineTransform &by, ID2D1SimplifiedGeometrySink *sink);
UINT rendering_mode(double pixels, UINT measuring, IDWriteRenderingParams *params);
// The glyph that a feature with single substitutions puts for one, or the same.
uint16_t substitute(FontData &font, uint32_t feature, uint16_t glyph);
std::vector<uint32_t> features_of(FontData &font);

HRESULT new_font(EntryPtr e, FamiliesPtr families, FamilyPtr family, IDWriteFont **out);
HRESULT new_collection(FamiliesPtr families, const GUID &iid, mbi::any out);
HRESULT new_reference(EntryPtr e, const GUID &iid, mbi::any out);
HRESULT new_resource(Ref<FontFile> file, UINT index, IDWriteFontResource **out);
HRESULT new_set(std::vector<EntryPtr> list, const GUID &iid, mbi::any out);
HRESULT new_set_builder(const GUID &iid, mbi::any out);
Ref<IDWriteFontCollection3> system_collection();
std::vector<EntryPtr> system_fonts();
FamiliesPtr families_of(IDWriteFontCollection *c);      // the system's for NULL, and nothing for a program's own object
EntryPtr entry_of(IDWriteFont *font);
std::vector<EntryPtr> entries_of(IDWriteFontSet *set);
// The fonts of a file; what the file's loader answers if it can't be read.
HRESULT entries_of_file(Ref<FontFile> file, std::vector<EntryPtr> &out);

std::vector<DWRITE_FONT_AXIS_RANGE> axes_of(FontData &font);

} // namespace dw
