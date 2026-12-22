// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Text before it is in lines: directions, scripts, places for line breaks, and the glyphs of a run.
#pragma once
#include "dwfont.hpp"

namespace dw {

// Of each unit of the text, its level by the bidirectional algorithm; `asked` gets the levels of explicit marks alone.
std::vector<uint8_t> levels_of(const WCHAR *text, size_t count, uint8_t base, std::vector<uint8_t> *asked = nullptr);
// Of each unit, its script's place in unicode.inc; those without one of their own have their neighbors'.
std::vector<uint16_t> scripts_of(const WCHAR *text, size_t count);
const char *script_code(uint16_t script, UINT &number);
bool script_simple(uint16_t script);
// DWRITE_LINE_BREAKPOINT of each unit.
std::vector<uint8_t> breaks_of(const WCHAR *text, size_t count, const std::u16string &locale);
enum : uint8_t { CAN_BREAK = 1, MAY_NOT_BREAK = 2, MUST_BREAK = 3 };
inline UINT break_before(uint8_t b) { return b & 3; }
inline UINT break_after(uint8_t b) { return b >> 2 & 3; }
constexpr uint8_t BREAK_WHITE = 16, BREAK_HYPHEN = 32;
bool white(UINT c);
bool newline(UINT c);
bool unseen(UINT c);                                    // a control character, which has no glyph
bool upright(UINT c);                                   // stands upright in vertical lines
inline UINT code_at(const WCHAR *t, size_t i, size_t count, size_t *units = nullptr) {
    bool pair = t[i] >= 0xD800 && t[i] < 0xDC00 && i + 1 < count && t[i + 1] >= 0xDC00 && t[i + 1] < 0xE000;
    if (units) *units = pair ? 2 : 1;
    return pair ? 0x10000 + ((UINT(t[i]) - 0xD800) << 10) + (UINT(t[i + 1]) - 0xDC00) : UINT(t[i]);
}

struct Digits { WCHAR zero = 0, point = 0, group = 0, percent = 0; bool contextual = false; };     // of a number substitution
struct FeatureRange { size_t count; std::vector<DWRITE_FONT_FEATURE> list; };
struct ShapeAsk {
    FontFace *face = nullptr;
    const WCHAR *text = nullptr;
    size_t count = 0;
    bool left = false, sideways = false, kerning = true;
    std::u16string locale;
    std::vector<FeatureRange> features;
    Digits digits;
};
// The glyphs of a run in the order of its text, in units of the font's design.
struct Shape {
    std::vector<uint16_t> clusters, glyphs;
    std::vector<float> advances;
    std::vector<DWRITE_GLYPH_OFFSET> offsets;
    size_t cluster_end(size_t glyph) const { size_t e = glyph + 1; while (e < glyphs.size() && !starts[e]) e++; return e; }
    std::vector<uint8_t> starts;                        // whether a glyph begins a cluster
};
std::shared_ptr<const Shape> shape(const ShapeAsk &ask);
// Numbers of a run with the digits that are asked for.
std::u16string with_digits(const WCHAR *text, size_t count, const Digits &d);

class NumberSubstitution final : public Object<IDWriteNumberSubstitution> {
public:
    static constexpr GUID id = mbi::guid_of("6B0B2C1E-83B0-4C0E-9D0A-3F9A6F1D7A07");
    Digits digits;
    explicit NumberSubstitution(Digits d) : digits(d) {}
    void *other(const GUID &g) override { return g == id ? this : nullptr; }
};
Digits digits_of(UINT method, const WCHAR *locale, bool ignore);

class Typography final : public Object<IDWriteTypography> {
public:
    std::vector<DWRITE_FONT_FEATURE> list;
    HRESULT AddFontFeature(DWRITE_FONT_FEATURE f) override { list.push_back(f); return S_OK; }
    UINT GetFontFeatureCount() override { return UINT(list.size()); }
    HRESULT GetFontFeature(UINT i, DWRITE_FONT_FEATURE *out) override { if (!out || i >= list.size()) return E_INVALIDARG; *out = list[i]; return S_OK; }
};

IDWriteTextAnalyzer2 *new_analyzer();
// Fallback: which font has some text, and how much of it.
struct Mapped { size_t count; EntryPtr entry; float scale; };
Mapped map_text(IDWriteFontFallback *by, const WCHAR *text, size_t count, const std::u16string &locale, FamiliesPtr families, const WCHAR *family, UINT weight, UINT stretch, UINT style);
// Layouts.
struct FormatData {
    Ref<IDWriteFontCollection> collection;
    std::u16string family, locale;
    UINT weight = 400, style = 0, stretch = 5;
    float size = 12;
    UINT text = 0, paragraph = 0, wrapping = 0, reading = 0, flow = 0;
    float tab = 0;
    DWRITE_TRIMMING trimming{};
    Ref<IDWriteInlineObject> sign;
    DWRITE_LINE_SPACING spacing{ 0, 0, 0, 0, 0 };
    UINT orientation = 0, optical = 0, automatic = 0;
    BOOL last_wrapping = 1;
    Ref<IDWriteFontFallback> fallback;
    std::vector<DWRITE_FONT_AXIS_VALUE> axes;
};
IDWriteTextFormat3 *new_format(FormatData d);
bool format_data(IDWriteTextFormat *format, FormatData &out);
struct GdiLike { bool on = false, natural = false; double pixel = 1; };
HRESULT new_layout(const WCHAR *text, UINT count, IDWriteTextFormat *format, float width, float height, GdiLike gdi, IDWriteTextLayout **out);
HRESULT new_ellipsis(IDWriteTextFormat *format, IDWriteInlineObject **out);
IDWriteFontFallback1 *system_fallback();
IDWriteFontFallbackBuilder *new_fallback_builder();

} // namespace dw
