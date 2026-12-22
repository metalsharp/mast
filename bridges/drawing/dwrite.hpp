// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectWrite's interfaces and structures, from Microsoft's documentation of dwrite.h and its successors to dwrite_3.h.
//
// Several methods of one name, which C++ on Windows has, are told apart here by a number at the end of their names. In
// a vtable such a group is in the opposite order of its declarations, as Microsoft's compiler puts it.
#pragma once
#include "drawing.hpp"

struct D2D_POINT { float x, y; };
struct DWRITE_TEXT_RANGE { UINT startPosition, length; };
struct DWRITE_FONT_FEATURE { UINT nameTag, parameter; };
struct DWRITE_SCRIPT_ANALYSIS { uint16_t script; UINT shapes; };
template <> inline constexpr int mbi::reals<D2D_POINT> = 2;

struct DWRITE_FONT_METRICS { uint16_t designUnitsPerEm, ascent, descent; int16_t lineGap; uint16_t capHeight, xHeight; int16_t underlinePosition; uint16_t underlineThickness; int16_t strikethroughPosition; uint16_t strikethroughThickness; };
struct DWRITE_FONT_METRICS1 : DWRITE_FONT_METRICS { int16_t glyphBoxLeft, glyphBoxTop, glyphBoxRight, glyphBoxBottom, subscriptPositionX, subscriptPositionY, subscriptSizeX, subscriptSizeY, superscriptPositionX, superscriptPositionY, superscriptSizeX, superscriptSizeY; BOOL hasTypographicMetrics; };
struct DWRITE_CARET_METRICS { int16_t slopeRise, slopeRun, offset; };
struct DWRITE_UNICODE_RANGE { UINT first, last; };
struct DWRITE_GLYPH_METRICS { int32_t leftSideBearing; UINT advanceWidth; int32_t rightSideBearing, topSideBearing; UINT advanceHeight; int32_t bottomSideBearing, verticalOriginY; };
struct DWRITE_GLYPH_OFFSET { float advanceOffset, ascenderOffset; };
struct DWRITE_MATRIX { float m11, m12, m21, m22, dx, dy; };
struct IDWriteFontFace;
struct DWRITE_GLYPH_RUN { IDWriteFontFace *fontFace; float fontEmSize; UINT glyphCount; const uint16_t *glyphIndices; const float *glyphAdvances; const DWRITE_GLYPH_OFFSET *glyphOffsets; BOOL isSideways; UINT bidiLevel; };
MBI_STRUCTURE(DWRITE_GLYPH_RUN, "face:object:IDWriteFontFace em:f32 count:u32 glyphs:ptr advances:ptr offsets:ptr sideways:i32 level:u32")
struct DWRITE_GLYPH_RUN_DESCRIPTION { const WCHAR *localeName, *string; UINT stringLength; const uint16_t *clusterMap; UINT textPosition; };
MBI_STRUCTURE(DWRITE_GLYPH_RUN_DESCRIPTION, "locale:ptr string:ptr length:u32 clusters:ptr position:u32")
struct DWRITE_UNDERLINE { float width, thickness, offset, runHeight; UINT readingDirection, flowDirection; const WCHAR *localeName; UINT measuringMode; };
MBI_STRUCTURE(DWRITE_UNDERLINE, "numbers:f32*4 reading:u32 flow:u32 locale:ptr mode:u32")
struct DWRITE_STRIKETHROUGH { float width, thickness, offset; UINT readingDirection, flowDirection; const WCHAR *localeName; UINT measuringMode; };
MBI_STRUCTURE(DWRITE_STRIKETHROUGH, "numbers:f32*3 reading:u32 flow:u32 locale:ptr mode:u32")
struct DWRITE_LINE_METRICS { UINT length, trailingWhitespaceLength, newlineLength; float height, baseline; BOOL isTrimmed; };
struct DWRITE_LINE_METRICS1 : DWRITE_LINE_METRICS { float leadingBefore, leadingAfter; };
struct DWRITE_CLUSTER_METRICS { float width; uint16_t length, flags; };        // 1 wrap after, 2 white space, 4 new line, 8 soft hyphen, 16 right to left
struct DWRITE_TEXT_METRICS { float left, top, width, widthIncludingTrailingWhitespace, height, layoutWidth, layoutHeight; UINT maxBidiReorderingDepth, lineCount; };
struct DWRITE_TEXT_METRICS1 : DWRITE_TEXT_METRICS { float heightIncludingTrailingWhitespace; };
struct DWRITE_INLINE_OBJECT_METRICS { float width, height, baseline; BOOL supportsSideways; };
struct DWRITE_OVERHANG_METRICS { float left, top, right, bottom; };
struct DWRITE_HIT_TEST_METRICS { UINT textPosition, length; float left, top, width, height; UINT bidiLevel; BOOL isText, isTrimmed; };
struct DWRITE_TRIMMING { UINT granularity, delimiter, delimiterCount; };
struct DWRITE_LINE_SPACING { UINT method; float height, baseline, leadingBefore; UINT fontLineGapUsage; };
struct DWRITE_TYPOGRAPHIC_FEATURES { DWRITE_FONT_FEATURE *features; UINT featureCount; };
MBI_STRUCTURE(DWRITE_TYPOGRAPHIC_FEATURES, "features:ptr count:u32")
struct DWRITE_SCRIPT_PROPERTIES { UINT isoScriptCode, isoScriptNumber, clusterLookahead, justificationCharacter, flags; };
struct DWRITE_JUSTIFICATION_OPPORTUNITY { float expansionMinimum, expansionMaximum, compressionMaximum; UINT flags; };
struct DWRITE_COLOR { float r, g, b, a; };
struct DWRITE_COLOR_GLYPH_RUN { DWRITE_GLYPH_RUN glyphRun; DWRITE_GLYPH_RUN_DESCRIPTION *glyphRunDescription; float baselineOriginX, baselineOriginY; DWRITE_COLOR runColor; uint16_t paletteIndex; };
MBI_STRUCTURE(DWRITE_COLOR_GLYPH_RUN, "run:DWRITE_GLYPH_RUN description:ptr>DWRITE_GLYPH_RUN_DESCRIPTION x:f32 y:f32 color:f32*4 palette:u16")
struct DWRITE_COLOR_GLYPH_RUN1 : DWRITE_COLOR_GLYPH_RUN { UINT glyphImageFormat, measuringMode; };
MBI_STRUCTURE(DWRITE_COLOR_GLYPH_RUN1, "base:DWRITE_COLOR_GLYPH_RUN format:u32 measuring:u32")
struct DWRITE_FONT_PROPERTY { UINT propertyId; const WCHAR *propertyValue, *localeName; };
MBI_STRUCTURE(DWRITE_FONT_PROPERTY, "id:u32 value:ptr locale:ptr")
struct DWRITE_FONT_AXIS_VALUE { UINT axisTag; float value; };
struct DWRITE_FONT_AXIS_RANGE { UINT axisTag; float minValue, maxValue; };
struct DWRITE_GLYPH_IMAGE_DATA { const void *imageData; UINT imageDataSize, uniqueDataId, pixelsPerEm, width, height; int32_t left[2], right[2], top[2], bottom[2]; };
MBI_STRUCTURE(DWRITE_GLYPH_IMAGE_DATA, "data:ptr numbers:u32*5 places:i32*8")
struct RECT { int32_t left, top, right, bottom; };
struct SIZE { int32_t cx, cy; };
struct LOGFONTW { int32_t lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight; uint8_t lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily; WCHAR lfFaceName[32]; };
struct FONTSIGNATURE { DWORD fsUsb[4], fsCsb[2]; };
static_assert(sizeof(DWRITE_FONT_METRICS) == 20 && sizeof(DWRITE_FONT_METRICS1) == 48 && sizeof(DWRITE_GLYPH_RUN) == 48 && sizeof(DWRITE_GLYPH_RUN_DESCRIPTION) == 40 && sizeof(DWRITE_COLOR_GLYPH_RUN) == 88 && sizeof(DWRITE_CLUSTER_METRICS) == 8 && sizeof(LOGFONTW) == 92 && sizeof(DWRITE_UNDERLINE) == 40 && sizeof(DWRITE_SCRIPT_PROPERTIES) == 20);

constexpr HRESULT DWRITE_E_FILEFORMAT = hr(0x88985000), DWRITE_E_UNEXPECTED = hr(0x88985001), DWRITE_E_NOFONT = hr(0x88985002), DWRITE_E_FILENOTFOUND = hr(0x88985003), DWRITE_E_FILEACCESS = hr(0x88985004),
    DWRITE_E_ALREADYREGISTERED = hr(0x88985006), DWRITE_E_CACHEFORMAT = hr(0x88985007), DWRITE_E_UNSUPPORTEDOPERATION = hr(0x88985009), DWRITE_E_TEXTRENDERERINCOMPATIBLE = hr(0x8898500A), DWRITE_E_NOCOLOR = hr(0x8898500C),
    DWRITE_E_INSUFFICIENT_BUFFER = hr(0x8007007A);

MBI_FORWARD(IDWriteFontFileLoader) MBI_FORWARD(IDWriteLocalFontFileLoader) MBI_FORWARD(IDWriteFontFileStream) MBI_FORWARD(IDWriteFontFile) MBI_FORWARD(IDWriteRenderingParams) MBI_FORWARD(IDWriteRenderingParams1)
MBI_FORWARD(IDWriteRenderingParams2) MBI_FORWARD(IDWriteRenderingParams3) MBI_FORWARD(IDWriteFontFace) MBI_FORWARD(IDWriteFontFace1) MBI_FORWARD(IDWriteFontFace2) MBI_FORWARD(IDWriteFontFace3) MBI_FORWARD(IDWriteFontFace4)
MBI_FORWARD(IDWriteFontFace5) MBI_FORWARD(IDWriteFontCollectionLoader) MBI_FORWARD(IDWriteFontFileEnumerator) MBI_FORWARD(IDWriteLocalizedStrings) MBI_FORWARD(IDWriteFontCollection) MBI_FORWARD(IDWriteFontCollection1)
MBI_FORWARD(IDWriteFontCollection2) MBI_FORWARD(IDWriteFontCollection3) MBI_FORWARD(IDWriteFontList) MBI_FORWARD(IDWriteFontList1) MBI_FORWARD(IDWriteFontList2) MBI_FORWARD(IDWriteFontFamily) MBI_FORWARD(IDWriteFontFamily1)
MBI_FORWARD(IDWriteFontFamily2) MBI_FORWARD(IDWriteFont) MBI_FORWARD(IDWriteFont1) MBI_FORWARD(IDWriteFont2) MBI_FORWARD(IDWriteFont3) MBI_FORWARD(IDWriteTextFormat) MBI_FORWARD(IDWriteTextFormat1) MBI_FORWARD(IDWriteTextFormat2)
MBI_FORWARD(IDWriteTextFormat3) MBI_FORWARD(IDWriteTypography) MBI_FORWARD(IDWriteNumberSubstitution) MBI_FORWARD(IDWriteTextAnalysisSource) MBI_FORWARD(IDWriteTextAnalysisSource1) MBI_FORWARD(IDWriteTextAnalysisSink)
MBI_FORWARD(IDWriteTextAnalysisSink1) MBI_FORWARD(IDWriteTextAnalyzer) MBI_FORWARD(IDWriteTextAnalyzer1) MBI_FORWARD(IDWriteTextAnalyzer2) MBI_FORWARD(IDWriteInlineObject) MBI_FORWARD(IDWritePixelSnapping) MBI_FORWARD(IDWriteTextRenderer)
MBI_FORWARD(IDWriteTextRenderer1) MBI_FORWARD(IDWriteTextLayout) MBI_FORWARD(IDWriteTextLayout1) MBI_FORWARD(IDWriteTextLayout2) MBI_FORWARD(IDWriteTextLayout3) MBI_FORWARD(IDWriteTextLayout4) MBI_FORWARD(IDWriteBitmapRenderTarget)
MBI_FORWARD(IDWriteBitmapRenderTarget1) MBI_FORWARD(IDWriteGdiInterop) MBI_FORWARD(IDWriteGdiInterop1) MBI_FORWARD(IDWriteGlyphRunAnalysis) MBI_FORWARD(IDWriteFactory) MBI_FORWARD(IDWriteFactory1) MBI_FORWARD(IDWriteFactory2)
MBI_FORWARD(IDWriteFactory3) MBI_FORWARD(IDWriteFactory4) MBI_FORWARD(IDWriteFactory5) MBI_FORWARD(IDWriteFactory6) MBI_FORWARD(IDWriteFactory7) MBI_FORWARD(IDWriteFontFallback) MBI_FORWARD(IDWriteFontFallback1)
MBI_FORWARD(IDWriteFontFallbackBuilder) MBI_FORWARD(IDWriteColorGlyphRunEnumerator) MBI_FORWARD(IDWriteColorGlyphRunEnumerator1) MBI_FORWARD(IDWriteFontFaceReference) MBI_FORWARD(IDWriteFontFaceReference1) MBI_FORWARD(IDWriteFontSet)
MBI_FORWARD(IDWriteFontSet1) MBI_FORWARD(IDWriteFontSet2) MBI_FORWARD(IDWriteFontSet3) MBI_FORWARD(IDWriteFontSetBuilder) MBI_FORWARD(IDWriteFontSetBuilder1) MBI_FORWARD(IDWriteFontSetBuilder2) MBI_FORWARD(IDWriteStringList)
MBI_FORWARD(IDWriteFontDownloadQueue) MBI_FORWARD(IDWriteFontDownloadListener) MBI_FORWARD(IDWriteInMemoryFontFileLoader) MBI_FORWARD(IDWriteFontResource) MBI_FORWARD(ID2D1SimplifiedGeometrySink)

struct D2D_BEZIER { D2D_POINT a, b, c; };
struct ID2D1SimplifiedGeometrySink : IUnknown {
    virtual void SetFillMode(UINT mode) = 0;
    virtual void SetSegmentFlags(UINT flags) = 0;
    virtual void BeginFigure(D2D_POINT start, UINT begin) = 0;
    virtual void AddLines(const D2D_POINT *points, UINT count) = 0;
    virtual void AddBeziers(const D2D_BEZIER *beziers, UINT count) = 0;
    virtual void EndFigure(UINT end) = 0;
    virtual HRESULT Close() = 0;
};
MBI_INTERFACE(ID2D1SimplifiedGeometrySink, IUnknown, "2CD9069E-12E2-11DC-9FED-001143A055F9", SetFillMode, SetSegmentFlags, BeginFigure, AddLines, AddBeziers, EndFigure, Close)

// Files and faces.
struct IDWriteFontFileLoader : IUnknown { virtual HRESULT CreateStreamFromKey(const void *key, UINT size, IDWriteFontFileStream **out) = 0; };
struct IDWriteLocalFontFileLoader : IDWriteFontFileLoader {
    virtual HRESULT GetFilePathLengthFromKey(const void *key, UINT size, UINT *length) = 0;
    virtual HRESULT GetFilePathFromKey(const void *key, UINT size, WCHAR *path, UINT room) = 0;
    virtual HRESULT GetLastWriteTimeFromKey(const void *key, UINT size, uint64_t *time) = 0;
};
struct IDWriteInMemoryFontFileLoader : IDWriteFontFileLoader {
    virtual HRESULT CreateInMemoryFontFileReference(IDWriteFactory *factory, const void *data, UINT size, IUnknown *owner, IDWriteFontFile **out) = 0;
    virtual UINT GetFileCount() = 0;
};
struct IDWriteFontFileStream : IUnknown {
    virtual HRESULT ReadFileFragment(mbi::out<const void *> start, uint64_t offset, uint64_t size, mbi::out<void *> context) = 0;
    virtual void ReleaseFileFragment(void *context) = 0;
    virtual HRESULT GetFileSize(uint64_t *size) = 0;
    virtual HRESULT GetLastWriteTime(uint64_t *time) = 0;
};
struct IDWriteFontFile : IUnknown {
    virtual HRESULT GetReferenceKey(mbi::out<const void *> key, UINT *size) = 0;
    virtual HRESULT GetLoader(IDWriteFontFileLoader **out) = 0;
    virtual HRESULT Analyze(BOOL *supported, UINT *type, UINT *face_type, UINT *faces) = 0;
};
struct IDWriteRenderingParams : IUnknown {
    virtual float GetGamma() = 0;
    virtual float GetEnhancedContrast() = 0;
    virtual float GetClearTypeLevel() = 0;
    virtual UINT GetPixelGeometry() = 0;
    virtual UINT GetRenderingMode() = 0;
};
struct IDWriteRenderingParams1 : IDWriteRenderingParams { virtual float GetGrayscaleEnhancedContrast() = 0; };
struct IDWriteRenderingParams2 : IDWriteRenderingParams1 { virtual UINT GetGridFitMode() = 0; };
struct IDWriteRenderingParams3 : IDWriteRenderingParams2 { virtual UINT GetRenderingMode1() = 0; };
struct IDWriteFontFace : IUnknown {
    virtual UINT GetType() = 0;
    virtual HRESULT GetFiles(UINT *count, mbi::out<IDWriteFontFile *, mbi::at(1)> files) = 0;
    virtual UINT GetIndex() = 0;
    virtual UINT GetSimulations() = 0;
    virtual BOOL IsSymbolFont() = 0;
    virtual void GetMetrics(DWRITE_FONT_METRICS *out) = 0;
    virtual uint16_t GetGlyphCount() = 0;
    virtual HRESULT GetDesignGlyphMetrics(const uint16_t *glyphs, UINT count, DWRITE_GLYPH_METRICS *out, BOOL sideways) = 0;
    virtual HRESULT GetGlyphIndices(const UINT *codes, UINT count, uint16_t *glyphs) = 0;
    virtual HRESULT TryGetFontTable(UINT tag, mbi::out<const void *> data, UINT *size, mbi::out<void *> context, BOOL *exists) = 0;
    virtual void ReleaseFontTable(void *context) = 0;
    virtual HRESULT GetGlyphRunOutline(float em, const uint16_t *glyphs, const float *advances, const DWRITE_GLYPH_OFFSET *offsets, UINT count, BOOL sideways, BOOL right_to_left, ID2D1SimplifiedGeometrySink *sink) = 0;
    virtual HRESULT GetRecommendedRenderingMode(float em, float pixels, UINT measuring, IDWriteRenderingParams *params, UINT *mode) = 0;
    virtual HRESULT GetGdiCompatibleMetrics(float em, float pixels, const DWRITE_MATRIX *transform, DWRITE_FONT_METRICS *out) = 0;
    virtual HRESULT GetGdiCompatibleGlyphMetrics(float em, float pixels, const DWRITE_MATRIX *transform, BOOL natural, const uint16_t *glyphs, UINT count, DWRITE_GLYPH_METRICS *out, BOOL sideways) = 0;
};
struct IDWriteFontFace1 : IDWriteFontFace {
    virtual void GetMetrics_1(DWRITE_FONT_METRICS1 *out) = 0;
    virtual HRESULT GetGdiCompatibleMetrics_1(float em, float pixels, const DWRITE_MATRIX *transform, DWRITE_FONT_METRICS1 *out) = 0;
    virtual void GetCaretMetrics(DWRITE_CARET_METRICS *out) = 0;
    virtual HRESULT GetUnicodeRanges(UINT room, DWRITE_UNICODE_RANGE *ranges, UINT *actual) = 0;
    virtual BOOL IsMonospacedFont() = 0;
    virtual HRESULT GetDesignGlyphAdvances(UINT count, const uint16_t *glyphs, int32_t *advances, BOOL sideways) = 0;
    virtual HRESULT GetGdiCompatibleGlyphAdvances(float em, float pixels, const DWRITE_MATRIX *transform, BOOL natural, BOOL sideways, UINT count, const uint16_t *glyphs, int32_t *advances) = 0;
    virtual HRESULT GetKerningPairAdjustments(UINT count, const uint16_t *glyphs, int32_t *adjustments) = 0;
    virtual BOOL HasKerningPairs() = 0;
    virtual HRESULT GetRecommendedRenderingMode_1(float em, float x, float y, const DWRITE_MATRIX *transform, BOOL sideways, UINT outline, UINT measuring, UINT *mode) = 0;
    virtual HRESULT GetVerticalGlyphVariants(UINT count, const uint16_t *nominal, uint16_t *vertical) = 0;
    virtual BOOL HasVerticalGlyphVariants() = 0;
};
struct IDWriteFontFace2 : IDWriteFontFace1 {
    virtual BOOL IsColorFont() = 0;
    virtual UINT GetColorPaletteCount() = 0;
    virtual UINT GetPaletteEntryCount() = 0;
    virtual HRESULT GetPaletteEntries(UINT palette, UINT first, UINT count, DWRITE_COLOR *out) = 0;
    virtual HRESULT GetRecommendedRenderingMode_2(float em, float x, float y, const DWRITE_MATRIX *transform, BOOL sideways, UINT outline, UINT measuring, IDWriteRenderingParams *params, UINT *mode, UINT *fit) = 0;
};
struct IDWriteFontFace3 : IDWriteFontFace2 {
    virtual HRESULT GetFontFaceReference(IDWriteFontFaceReference **out) = 0;
    virtual void GetPanose(uint8_t *out) = 0;
    virtual UINT GetWeight() = 0;
    virtual UINT GetStretch() = 0;
    virtual UINT GetStyle() = 0;
    virtual HRESULT GetFamilyNames(IDWriteLocalizedStrings **out) = 0;
    virtual HRESULT GetFaceNames(IDWriteLocalizedStrings **out) = 0;
    virtual HRESULT GetInformationalStrings(UINT id, IDWriteLocalizedStrings **out, BOOL *exists) = 0;
    virtual BOOL HasCharacter(UINT code) = 0;
    virtual HRESULT GetRecommendedRenderingMode_3(float em, float x, float y, const DWRITE_MATRIX *transform, BOOL sideways, UINT outline, UINT measuring, IDWriteRenderingParams *params, UINT *mode, UINT *fit) = 0;
    virtual BOOL IsCharacterLocal(UINT code) = 0;
    virtual BOOL IsGlyphLocal(uint16_t glyph) = 0;
    virtual HRESULT AreCharactersLocal(const WCHAR *text, UINT count, BOOL enqueue, BOOL *are) = 0;
    virtual HRESULT AreGlyphsLocal(const uint16_t *glyphs, UINT count, BOOL enqueue, BOOL *are) = 0;
};
struct IDWriteFontFace4 : IDWriteFontFace3 {
    virtual HRESULT GetGlyphImageFormats_1(uint16_t glyph, UINT first, UINT last, UINT *formats) = 0;
    virtual UINT GetGlyphImageFormats() = 0;
    virtual HRESULT GetGlyphImageData(uint16_t glyph, UINT pixels, UINT format, mbi::out<DWRITE_GLYPH_IMAGE_DATA> out, mbi::out<HANDLE> context) = 0;
    virtual void ReleaseGlyphImageData(HANDLE context) = 0;
};
struct IDWriteFontFace5 : IDWriteFontFace4 {
    virtual UINT GetFontAxisValueCount() = 0;
    virtual HRESULT GetFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) = 0;
    virtual BOOL HasVariations() = 0;
    virtual HRESULT GetFontResource(IDWriteFontResource **out) = 0;
    virtual BOOL Equals(IDWriteFontFace *other) = 0;
};

// Collections, families, fonts and sets.
struct IDWriteFontCollectionLoader : IUnknown { virtual HRESULT CreateEnumeratorFromKey(IDWriteFactory *factory, const void *key, UINT size, IDWriteFontFileEnumerator **out) = 0; };
struct IDWriteFontFileEnumerator : IUnknown {
    virtual HRESULT MoveNext(BOOL *has) = 0;
    virtual HRESULT GetCurrentFontFile(IDWriteFontFile **out) = 0;
};
struct IDWriteLocalizedStrings : IUnknown {
    virtual UINT GetCount() = 0;
    virtual HRESULT FindLocaleName(const WCHAR *locale, UINT *index, BOOL *exists) = 0;
    virtual HRESULT GetLocaleNameLength(UINT index, UINT *length) = 0;
    virtual HRESULT GetLocaleName(UINT index, WCHAR *to, UINT room) = 0;
    virtual HRESULT GetStringLength(UINT index, UINT *length) = 0;
    virtual HRESULT GetString(UINT index, WCHAR *to, UINT room) = 0;
};
struct IDWriteStringList : IUnknown {
    virtual UINT GetCount() = 0;
    virtual HRESULT GetLocaleNameLength(UINT index, UINT *length) = 0;
    virtual HRESULT GetLocaleName(UINT index, WCHAR *to, UINT room) = 0;
    virtual HRESULT GetStringLength(UINT index, UINT *length) = 0;
    virtual HRESULT GetString(UINT index, WCHAR *to, UINT room) = 0;
};
struct IDWriteFontCollection : IUnknown {
    virtual UINT GetFontFamilyCount() = 0;
    virtual HRESULT GetFontFamily(UINT index, IDWriteFontFamily **out) = 0;
    virtual HRESULT FindFamilyName(const WCHAR *name, UINT *index, BOOL *exists) = 0;
    virtual HRESULT GetFontFromFontFace(IDWriteFontFace *face, IDWriteFont **out) = 0;
};
struct IDWriteFontCollection1 : IDWriteFontCollection {
    virtual HRESULT GetFontSet(IDWriteFontSet **out) = 0;
    virtual HRESULT GetFontFamily_1(UINT index, IDWriteFontFamily1 **out) = 0;
};
struct IDWriteFontCollection2 : IDWriteFontCollection1 {
    virtual HRESULT GetFontFamily_2(UINT index, IDWriteFontFamily2 **out) = 0;
    virtual HRESULT GetMatchingFonts(const WCHAR *family, const DWRITE_FONT_AXIS_VALUE *axes, UINT count, IDWriteFontList2 **out) = 0;
    virtual UINT GetFontFamilyModel() = 0;
    virtual HRESULT GetFontSet_1(IDWriteFontSet1 **out) = 0;
};
struct IDWriteFontCollection3 : IDWriteFontCollection2 { virtual HANDLE GetExpirationEvent() = 0; };
struct IDWriteFontList : IUnknown {
    virtual HRESULT GetFontCollection(IDWriteFontCollection **out) = 0;
    virtual UINT GetFontCount() = 0;
    virtual HRESULT GetFont(UINT index, IDWriteFont **out) = 0;
};
struct IDWriteFontList1 : IDWriteFontList {
    virtual UINT GetFontLocality(UINT index) = 0;
    virtual HRESULT GetFont_1(UINT index, IDWriteFont3 **out) = 0;
    virtual HRESULT GetFontFaceReference(UINT index, IDWriteFontFaceReference **out) = 0;
};
struct IDWriteFontList2 : IDWriteFontList1 { virtual HRESULT GetFontSet(IDWriteFontSet1 **out) = 0; };
struct IDWriteFontFamily : IDWriteFontList {
    virtual HRESULT GetFamilyNames(IDWriteLocalizedStrings **out) = 0;
    virtual HRESULT GetFirstMatchingFont(UINT weight, UINT stretch, UINT style, IDWriteFont **out) = 0;
    virtual HRESULT GetMatchingFonts(UINT weight, UINT stretch, UINT style, IDWriteFontList **out) = 0;
};
struct IDWriteFontFamily1 : IDWriteFontFamily {
    virtual UINT GetFontLocality(UINT index) = 0;
    virtual HRESULT GetFont_1(UINT index, IDWriteFont3 **out) = 0;
    virtual HRESULT GetFontFaceReference(UINT index, IDWriteFontFaceReference **out) = 0;
};
struct IDWriteFontFamily2 : IDWriteFontFamily1 {
    virtual HRESULT GetMatchingFonts_1(const DWRITE_FONT_AXIS_VALUE *axes, UINT count, IDWriteFontList2 **out) = 0;
    virtual HRESULT GetFontSet(IDWriteFontSet1 **out) = 0;
};
struct IDWriteFont : IUnknown {
    virtual HRESULT GetFontFamily(IDWriteFontFamily **out) = 0;
    virtual UINT GetWeight() = 0;
    virtual UINT GetStretch() = 0;
    virtual UINT GetStyle() = 0;
    virtual BOOL IsSymbolFont() = 0;
    virtual HRESULT GetFaceNames(IDWriteLocalizedStrings **out) = 0;
    virtual HRESULT GetInformationalStrings(UINT id, IDWriteLocalizedStrings **out, BOOL *exists) = 0;
    virtual UINT GetSimulations() = 0;
    virtual void GetMetrics(DWRITE_FONT_METRICS *out) = 0;
    virtual HRESULT HasCharacter(UINT code, BOOL *has) = 0;
    virtual HRESULT CreateFontFace(IDWriteFontFace **out) = 0;
};
struct IDWriteFont1 : IDWriteFont {
    virtual void GetMetrics_1(DWRITE_FONT_METRICS1 *out) = 0;
    virtual void GetPanose(uint8_t *out) = 0;
    virtual HRESULT GetUnicodeRanges(UINT room, DWRITE_UNICODE_RANGE *ranges, UINT *actual) = 0;
    virtual BOOL IsMonospacedFont() = 0;
};
struct IDWriteFont2 : IDWriteFont1 { virtual BOOL IsColorFont() = 0; };
struct IDWriteFont3 : IDWriteFont2 {
    virtual HRESULT CreateFontFace_1(IDWriteFontFace3 **out) = 0;
    virtual BOOL Equals(IDWriteFont *other) = 0;
    virtual HRESULT GetFontFaceReference(IDWriteFontFaceReference **out) = 0;
    virtual BOOL HasCharacter_1(UINT code) = 0;
    virtual UINT GetLocality() = 0;
};
struct IDWriteFontFaceReference : IUnknown {
    virtual HRESULT CreateFontFace(IDWriteFontFace3 **out) = 0;
    virtual HRESULT CreateFontFaceWithSimulations(UINT simulations, IDWriteFontFace3 **out) = 0;
    virtual BOOL Equals(IDWriteFontFaceReference *other) = 0;
    virtual UINT GetFontFaceIndex() = 0;
    virtual UINT GetSimulations() = 0;
    virtual HRESULT GetFontFile(IDWriteFontFile **out) = 0;
    virtual uint64_t GetLocalFileSize() = 0;
    virtual uint64_t GetFileSize() = 0;
    virtual HRESULT GetFileTime(uint64_t *time) = 0;
    virtual UINT GetLocality() = 0;
    virtual HRESULT EnqueueFontDownloadRequest() = 0;
    virtual HRESULT EnqueueCharacterDownloadRequest(const WCHAR *text, UINT count) = 0;
    virtual HRESULT EnqueueGlyphDownloadRequest(const uint16_t *glyphs, UINT count) = 0;
    virtual HRESULT EnqueueFileFragmentDownloadRequest(uint64_t offset, uint64_t size) = 0;
};
struct IDWriteFontFaceReference1 : IDWriteFontFaceReference {
    virtual HRESULT CreateFontFace_1(IDWriteFontFace5 **out) = 0;
    virtual UINT GetFontAxisValueCount() = 0;
    virtual HRESULT GetFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) = 0;
};
struct IDWriteFontResource : IUnknown {
    virtual HRESULT GetFontFile(IDWriteFontFile **out) = 0;
    virtual UINT GetFontFaceIndex() = 0;
    virtual UINT GetFontAxisCount() = 0;
    virtual HRESULT GetDefaultFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) = 0;
    virtual HRESULT GetFontAxisRanges(DWRITE_FONT_AXIS_RANGE *ranges, UINT count) = 0;
    virtual UINT GetFontAxisAttributes(UINT axis) = 0;
    virtual HRESULT GetAxisNames(UINT axis, IDWriteLocalizedStrings **out) = 0;
    virtual UINT GetAxisValueNameCount(UINT axis) = 0;
    virtual HRESULT GetAxisValueNames(UINT axis, UINT value, DWRITE_FONT_AXIS_RANGE *range, IDWriteLocalizedStrings **out) = 0;
    virtual BOOL HasVariations() = 0;
    virtual HRESULT CreateFontFace(UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count, IDWriteFontFace5 **out) = 0;
    virtual HRESULT CreateFontFaceReference(UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count, IDWriteFontFaceReference1 **out) = 0;
};
struct IDWriteFontSet : IUnknown {
    virtual UINT GetFontCount() = 0;
    virtual HRESULT GetFontFaceReference(UINT index, IDWriteFontFaceReference **out) = 0;
    virtual HRESULT FindFontFaceReference(IDWriteFontFaceReference *reference, UINT *index, BOOL *exists) = 0;
    virtual HRESULT FindFontFace(IDWriteFontFace *face, UINT *index, BOOL *exists) = 0;
    virtual HRESULT GetPropertyValues(UINT id, IDWriteStringList **out) = 0;
    virtual HRESULT GetPropertyValues_1(UINT id, const WCHAR *locales, IDWriteStringList **out) = 0;
    virtual HRESULT GetPropertyValues_2(UINT index, UINT id, BOOL *exists, IDWriteLocalizedStrings **out) = 0;
    virtual HRESULT GetPropertyOccurrenceCount(const DWRITE_FONT_PROPERTY *property, UINT *count) = 0;
    virtual HRESULT GetMatchingFonts_1(const WCHAR *family, UINT weight, UINT stretch, UINT style, IDWriteFontSet **out) = 0;
    virtual HRESULT GetMatchingFonts(mbi::in<DWRITE_FONT_PROPERTY, mbi::times(2)> properties, UINT count, IDWriteFontSet **out) = 0;
};
struct IDWriteFontSet1 : IDWriteFontSet {
    virtual HRESULT GetMatchingFonts_2(const DWRITE_FONT_PROPERTY *property, const DWRITE_FONT_AXIS_VALUE *axes, UINT count, IDWriteFontSet1 **out) = 0;
    virtual HRESULT GetFirstFontResources(IDWriteFontSet1 **out) = 0;
    virtual HRESULT GetFilteredFonts_2(const UINT *indices, UINT count, IDWriteFontSet1 **out) = 0;
    virtual HRESULT GetFilteredFonts_1(const DWRITE_FONT_AXIS_RANGE *ranges, UINT count, BOOL any, IDWriteFontSet1 **out) = 0;
    virtual HRESULT GetFilteredFonts(mbi::in<DWRITE_FONT_PROPERTY, mbi::times(2)> properties, UINT count, BOOL any, IDWriteFontSet1 **out) = 0;
    virtual HRESULT GetFilteredFontIndices_1(const DWRITE_FONT_AXIS_RANGE *ranges, UINT count, BOOL any, UINT *indices, UINT room, UINT *actual) = 0;
    virtual HRESULT GetFilteredFontIndices(mbi::in<DWRITE_FONT_PROPERTY, mbi::times(2)> properties, UINT count, BOOL any, UINT *indices, UINT room, UINT *actual) = 0;
    virtual HRESULT GetFontAxisRanges_1(UINT index, DWRITE_FONT_AXIS_RANGE *ranges, UINT room, UINT *actual) = 0;
    virtual HRESULT GetFontAxisRanges(DWRITE_FONT_AXIS_RANGE *ranges, UINT room, UINT *actual) = 0;
    virtual HRESULT GetFontFaceReference_1(UINT index, IDWriteFontFaceReference1 **out) = 0;
    virtual HRESULT CreateFontResource(UINT index, IDWriteFontResource **out) = 0;
    virtual HRESULT CreateFontFace(UINT index, IDWriteFontFace5 **out) = 0;
    virtual UINT GetFontLocality(UINT index) = 0;
};
struct IDWriteFontSet2 : IDWriteFontSet1 { virtual HANDLE GetExpirationEvent() = 0; };
struct IDWriteFontSet3 : IDWriteFontSet2 {
    virtual UINT GetFontSourceType(UINT index) = 0;
    virtual UINT GetFontSourceNameLength(UINT index) = 0;
    virtual HRESULT GetFontSourceName(UINT index, WCHAR *to, UINT room) = 0;
};
struct IDWriteFontSetBuilder : IUnknown {
    virtual HRESULT AddFontFaceReference_1(IDWriteFontFaceReference *reference, mbi::in<DWRITE_FONT_PROPERTY, mbi::times(3)> properties, UINT count) = 0;
    virtual HRESULT AddFontFaceReference(IDWriteFontFaceReference *reference) = 0;
    virtual HRESULT AddFontSet(IDWriteFontSet *set) = 0;
    virtual HRESULT CreateFontSet(IDWriteFontSet **out) = 0;
};
struct IDWriteFontSetBuilder1 : IDWriteFontSetBuilder { virtual HRESULT AddFontFile(IDWriteFontFile *file) = 0; };
struct IDWriteFontSetBuilder2 : IDWriteFontSetBuilder1 {
    virtual HRESULT AddFont(IDWriteFontFile *file, UINT index, UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT value_count, const DWRITE_FONT_AXIS_RANGE *ranges, UINT range_count, mbi::in<DWRITE_FONT_PROPERTY, mbi::times(9)> properties, UINT property_count) = 0;
    virtual HRESULT AddFontFile_1(const WCHAR *path) = 0;
};
struct IDWriteFontDownloadListener : IUnknown { virtual void DownloadCompleted(IDWriteFontDownloadQueue *queue, IUnknown *context, HRESULT result) = 0; };
struct IDWriteFontDownloadQueue : IUnknown {
    virtual HRESULT AddListener(IDWriteFontDownloadListener *listener, UINT *token) = 0;
    virtual HRESULT RemoveListener(UINT token) = 0;
    virtual BOOL IsEmpty() = 0;
    virtual HRESULT BeginDownload(IUnknown *context) = 0;
    virtual HRESULT CancelDownload() = 0;
    virtual uint64_t GetGenerationCount() = 0;
};

// Text.
struct IDWriteTypography : IUnknown {
    virtual HRESULT AddFontFeature(DWRITE_FONT_FEATURE feature) = 0;
    virtual UINT GetFontFeatureCount() = 0;
    virtual HRESULT GetFontFeature(UINT index, DWRITE_FONT_FEATURE *out) = 0;
};
struct IDWriteNumberSubstitution : IUnknown {};
struct IDWriteTextAnalysisSource : IUnknown {
    virtual HRESULT GetTextAtPosition(UINT at, mbi::out<const WCHAR *> text, UINT *length) = 0;
    virtual HRESULT GetTextBeforePosition(UINT at, mbi::out<const WCHAR *> text, UINT *length) = 0;
    virtual UINT GetParagraphReadingDirection() = 0;
    virtual HRESULT GetLocaleName(UINT at, UINT *length, mbi::out<const WCHAR *> locale) = 0;
    virtual HRESULT GetNumberSubstitution(UINT at, UINT *length, IDWriteNumberSubstitution **out) = 0;
};
struct IDWriteTextAnalysisSource1 : IDWriteTextAnalysisSource { virtual HRESULT GetVerticalGlyphOrientation(UINT at, UINT *length, UINT *orientation, uint8_t *level) = 0; };
struct IDWriteTextAnalysisSink : IUnknown {
    virtual HRESULT SetScriptAnalysis(UINT at, UINT length, const DWRITE_SCRIPT_ANALYSIS *analysis) = 0;
    virtual HRESULT SetLineBreakpoints(UINT at, UINT length, const uint8_t *breaks) = 0;
    virtual HRESULT SetBidiLevel(UINT at, UINT length, uint8_t explicit_level, uint8_t level) = 0;
    virtual HRESULT SetNumberSubstitution(UINT at, UINT length, IDWriteNumberSubstitution *substitution) = 0;
};
struct IDWriteTextAnalysisSink1 : IDWriteTextAnalysisSink { virtual HRESULT SetGlyphOrientation(UINT at, UINT length, UINT angle, uint8_t level, BOOL sideways, BOOL right_to_left) = 0; };
struct IDWriteTextAnalyzer : IUnknown {
    virtual HRESULT AnalyzeScript(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) = 0;
    virtual HRESULT AnalyzeBidi(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) = 0;
    virtual HRESULT AnalyzeNumberSubstitution(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) = 0;
    virtual HRESULT AnalyzeLineBreakpoints(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteTextAnalysisSink *sink) = 0;
    virtual HRESULT GetGlyphs(const WCHAR *text, UINT length, IDWriteFontFace *face, BOOL sideways, BOOL right_to_left, const DWRITE_SCRIPT_ANALYSIS *script, const WCHAR *locale, IDWriteNumberSubstitution *numbers, mbi::in<const void *, mbi::times(11)> features, const UINT *feature_lengths, UINT feature_ranges, UINT room, uint16_t *clusters, uint16_t *text_properties, uint16_t *glyphs, uint16_t *glyph_properties, UINT *actual) = 0;
    virtual HRESULT GetGlyphPlacements(const WCHAR *text, const uint16_t *clusters, uint16_t *text_properties, UINT length, const uint16_t *glyphs, const uint16_t *glyph_properties, UINT count, IDWriteFontFace *face, float em, BOOL sideways, BOOL right_to_left, const DWRITE_SCRIPT_ANALYSIS *script, const WCHAR *locale, mbi::in<const void *, mbi::times(16)> features, const UINT *feature_lengths, UINT feature_ranges, float *advances, DWRITE_GLYPH_OFFSET *offsets) = 0;
    virtual HRESULT GetGdiCompatibleGlyphPlacements(const WCHAR *text, const uint16_t *clusters, uint16_t *text_properties, UINT length, const uint16_t *glyphs, const uint16_t *glyph_properties, UINT count, IDWriteFontFace *face, float em, float pixels, const DWRITE_MATRIX *transform, BOOL natural, BOOL sideways, BOOL right_to_left, const DWRITE_SCRIPT_ANALYSIS *script, const WCHAR *locale, mbi::in<const void *, mbi::times(19)> features, const UINT *feature_lengths, UINT feature_ranges, float *advances, DWRITE_GLYPH_OFFSET *offsets) = 0;
};
struct IDWriteTextAnalyzer1 : IDWriteTextAnalyzer {
    virtual HRESULT ApplyCharacterSpacing(float leading, float trailing, float least, UINT length, UINT count, const uint16_t *clusters, const float *advances, const DWRITE_GLYPH_OFFSET *offsets, const uint16_t *glyph_properties, float *new_advances, DWRITE_GLYPH_OFFSET *new_offsets) = 0;
    virtual HRESULT GetBaseline(IDWriteFontFace *face, UINT baseline, BOOL vertical, BOOL simulate, DWRITE_SCRIPT_ANALYSIS script, const WCHAR *locale, int32_t *at, BOOL *exists) = 0;
    virtual HRESULT AnalyzeVerticalGlyphOrientation(IDWriteTextAnalysisSource1 *source, UINT at, UINT length, IDWriteTextAnalysisSink1 *sink) = 0;
    virtual HRESULT GetGlyphOrientationTransform(UINT angle, BOOL sideways, DWRITE_MATRIX *out) = 0;
    virtual HRESULT GetScriptProperties(DWRITE_SCRIPT_ANALYSIS script, DWRITE_SCRIPT_PROPERTIES *out) = 0;
    virtual HRESULT GetTextComplexity(const WCHAR *text, UINT length, IDWriteFontFace *face, BOOL *simple, UINT *read, uint16_t *glyphs) = 0;
    virtual HRESULT GetJustificationOpportunities(IDWriteFontFace *face, float em, DWRITE_SCRIPT_ANALYSIS script, UINT length, UINT count, const WCHAR *text, const uint16_t *clusters, const uint16_t *glyph_properties, DWRITE_JUSTIFICATION_OPPORTUNITY *out) = 0;
    virtual HRESULT JustifyGlyphAdvances(float width, UINT count, const DWRITE_JUSTIFICATION_OPPORTUNITY *opportunities, const float *advances, const DWRITE_GLYPH_OFFSET *offsets, float *new_advances, DWRITE_GLYPH_OFFSET *new_offsets) = 0;
    virtual HRESULT GetJustifiedGlyphs(IDWriteFontFace *face, float em, DWRITE_SCRIPT_ANALYSIS script, UINT length, UINT count, UINT room, const uint16_t *clusters, const uint16_t *glyphs, const float *advances, const float *new_advances, const DWRITE_GLYPH_OFFSET *new_offsets, const uint16_t *glyph_properties, UINT *actual, uint16_t *out_clusters, uint16_t *out_glyphs, float *out_advances, DWRITE_GLYPH_OFFSET *out_offsets) = 0;
};
struct IDWriteTextAnalyzer2 : IDWriteTextAnalyzer1 {
    virtual HRESULT GetGlyphOrientationTransform_1(UINT angle, BOOL sideways, float x, float y, DWRITE_MATRIX *out) = 0;
    virtual HRESULT GetTypographicFeatures(IDWriteFontFace *face, DWRITE_SCRIPT_ANALYSIS script, const WCHAR *locale, UINT room, UINT *actual, UINT *tags) = 0;
    virtual HRESULT CheckTypographicFeature(IDWriteFontFace *face, DWRITE_SCRIPT_ANALYSIS script, const WCHAR *locale, UINT tag, UINT count, const uint16_t *glyphs, uint8_t *applies) = 0;
};
struct IDWriteInlineObject : IUnknown {
    virtual HRESULT Draw(void *context, IDWriteTextRenderer *renderer, float x, float y, BOOL sideways, BOOL right_to_left, IUnknown *effect) = 0;
    virtual HRESULT GetMetrics(DWRITE_INLINE_OBJECT_METRICS *out) = 0;
    virtual HRESULT GetOverhangMetrics(DWRITE_OVERHANG_METRICS *out) = 0;
    virtual HRESULT GetBreakConditions(UINT *before, UINT *after) = 0;
};
struct IDWritePixelSnapping : IUnknown {
    virtual HRESULT IsPixelSnappingDisabled(void *context, BOOL *disabled) = 0;
    virtual HRESULT GetCurrentTransform(void *context, DWRITE_MATRIX *out) = 0;
    virtual HRESULT GetPixelsPerDip(void *context, float *out) = 0;
};
struct IDWriteTextRenderer : IDWritePixelSnapping {
    virtual HRESULT DrawGlyphRun(void *context, float x, float y, UINT measuring, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *description, IUnknown *effect) = 0;
    virtual HRESULT DrawUnderline(void *context, float x, float y, const DWRITE_UNDERLINE *underline, IUnknown *effect) = 0;
    virtual HRESULT DrawStrikethrough(void *context, float x, float y, const DWRITE_STRIKETHROUGH *strike, IUnknown *effect) = 0;
    virtual HRESULT DrawInlineObject(void *context, float x, float y, IDWriteInlineObject *object, BOOL sideways, BOOL right_to_left, IUnknown *effect) = 0;
};
struct IDWriteTextRenderer1 : IDWriteTextRenderer {
    virtual HRESULT DrawGlyphRun_1(void *context, float x, float y, UINT angle, UINT measuring, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *description, IUnknown *effect) = 0;
    virtual HRESULT DrawUnderline_1(void *context, float x, float y, UINT angle, const DWRITE_UNDERLINE *underline, IUnknown *effect) = 0;
    virtual HRESULT DrawStrikethrough_1(void *context, float x, float y, UINT angle, const DWRITE_STRIKETHROUGH *strike, IUnknown *effect) = 0;
    virtual HRESULT DrawInlineObject_1(void *context, float x, float y, UINT angle, IDWriteInlineObject *object, BOOL sideways, BOOL right_to_left, IUnknown *effect) = 0;
};
struct IDWriteTextFormat : IUnknown {
    virtual HRESULT SetTextAlignment(UINT v) = 0;
    virtual HRESULT SetParagraphAlignment(UINT v) = 0;
    virtual HRESULT SetWordWrapping(UINT v) = 0;
    virtual HRESULT SetReadingDirection(UINT v) = 0;
    virtual HRESULT SetFlowDirection(UINT v) = 0;
    virtual HRESULT SetIncrementalTabStop(float v) = 0;
    virtual HRESULT SetTrimming(const DWRITE_TRIMMING *how, IDWriteInlineObject *sign) = 0;
    virtual HRESULT SetLineSpacing(UINT method, float spacing, float baseline) = 0;
    virtual UINT GetTextAlignment() = 0;
    virtual UINT GetParagraphAlignment() = 0;
    virtual UINT GetWordWrapping() = 0;
    virtual UINT GetReadingDirection() = 0;
    virtual UINT GetFlowDirection() = 0;
    virtual float GetIncrementalTabStop() = 0;
    virtual HRESULT GetTrimming(DWRITE_TRIMMING *how, IDWriteInlineObject **sign) = 0;
    virtual HRESULT GetLineSpacing(UINT *method, float *spacing, float *baseline) = 0;
    virtual HRESULT GetFontCollection(IDWriteFontCollection **out) = 0;
    virtual UINT GetFontFamilyNameLength() = 0;
    virtual HRESULT GetFontFamilyName(WCHAR *to, UINT room) = 0;
    virtual UINT GetFontWeight() = 0;
    virtual UINT GetFontStyle() = 0;
    virtual UINT GetFontStretch() = 0;
    virtual float GetFontSize() = 0;
    virtual UINT GetLocaleNameLength() = 0;
    virtual HRESULT GetLocaleName(WCHAR *to, UINT room) = 0;
};
struct IDWriteTextFormat1 : IDWriteTextFormat {
    virtual HRESULT SetVerticalGlyphOrientation(UINT v) = 0;
    virtual UINT GetVerticalGlyphOrientation() = 0;
    virtual HRESULT SetLastLineWrapping(BOOL v) = 0;
    virtual BOOL GetLastLineWrapping() = 0;
    virtual HRESULT SetOpticalAlignment(UINT v) = 0;
    virtual UINT GetOpticalAlignment() = 0;
    virtual HRESULT SetFontFallback(IDWriteFontFallback *fallback) = 0;
    virtual HRESULT GetFontFallback(IDWriteFontFallback **out) = 0;
};
struct IDWriteTextFormat2 : IDWriteTextFormat1 {
    virtual HRESULT SetLineSpacing_1(const DWRITE_LINE_SPACING *spacing) = 0;
    virtual HRESULT GetLineSpacing_1(DWRITE_LINE_SPACING *spacing) = 0;
};
struct IDWriteTextFormat3 : IDWriteTextFormat2 {
    virtual HRESULT SetFontAxisValues(const DWRITE_FONT_AXIS_VALUE *values, UINT count) = 0;
    virtual UINT GetFontAxisValueCount() = 0;
    virtual HRESULT GetFontAxisValues(DWRITE_FONT_AXIS_VALUE *values, UINT count) = 0;
    virtual UINT GetAutomaticFontAxes() = 0;
    virtual HRESULT SetAutomaticFontAxes(UINT axes) = 0;
};
struct IDWriteTextLayout : IDWriteTextFormat {
    virtual HRESULT SetMaxWidth(float v) = 0;
    virtual HRESULT SetMaxHeight(float v) = 0;
    virtual HRESULT SetFontCollection(IDWriteFontCollection *v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetFontFamilyName(const WCHAR *v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetFontWeight(UINT v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetFontStyle(UINT v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetFontStretch(UINT v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetFontSize(float v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetUnderline(BOOL v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetStrikethrough(BOOL v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetDrawingEffect(IUnknown *v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetInlineObject(IDWriteInlineObject *v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetTypography(IDWriteTypography *v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT SetLocaleName(const WCHAR *v, DWRITE_TEXT_RANGE range) = 0;
    virtual float GetMaxWidth() = 0;
    virtual float GetMaxHeight() = 0;
    virtual HRESULT GetFontCollection_1(UINT at, IDWriteFontCollection **out, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetFontFamilyNameLength_1(UINT at, UINT *length, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetFontFamilyName_1(UINT at, WCHAR *to, UINT room, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetFontWeight_1(UINT at, UINT *v, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetFontStyle_1(UINT at, UINT *v, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetFontStretch_1(UINT at, UINT *v, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetFontSize_1(UINT at, float *v, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetUnderline(UINT at, BOOL *v, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetStrikethrough(UINT at, BOOL *v, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetDrawingEffect(UINT at, IUnknown **out, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetInlineObject(UINT at, IDWriteInlineObject **out, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetTypography(UINT at, IDWriteTypography **out, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetLocaleNameLength_1(UINT at, UINT *length, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT GetLocaleName_1(UINT at, WCHAR *to, UINT room, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT Draw(void *context, IDWriteTextRenderer *renderer, float x, float y) = 0;
    virtual HRESULT GetLineMetrics(DWRITE_LINE_METRICS *out, UINT room, UINT *actual) = 0;
    virtual HRESULT GetMetrics(DWRITE_TEXT_METRICS *out) = 0;
    virtual HRESULT GetOverhangMetrics(DWRITE_OVERHANG_METRICS *out) = 0;
    virtual HRESULT GetClusterMetrics(DWRITE_CLUSTER_METRICS *out, UINT room, UINT *actual) = 0;
    virtual HRESULT DetermineMinWidth(float *out) = 0;
    virtual HRESULT HitTestPoint(float x, float y, BOOL *trailing, BOOL *inside, DWRITE_HIT_TEST_METRICS *out) = 0;
    virtual HRESULT HitTestTextPosition(UINT at, BOOL trailing, float *x, float *y, DWRITE_HIT_TEST_METRICS *out) = 0;
    virtual HRESULT HitTestTextRange(UINT at, UINT length, float x, float y, DWRITE_HIT_TEST_METRICS *out, UINT room, UINT *actual) = 0;
};
struct IDWriteTextLayout1 : IDWriteTextLayout {
    virtual HRESULT SetPairKerning(BOOL v, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT GetPairKerning(UINT at, BOOL *v, DWRITE_TEXT_RANGE *range) = 0;
    virtual HRESULT SetCharacterSpacing(float leading, float trailing, float least, DWRITE_TEXT_RANGE range) = 0;
    virtual HRESULT GetCharacterSpacing(UINT at, float *leading, float *trailing, float *least, DWRITE_TEXT_RANGE *range) = 0;
};
struct IDWriteTextLayout2 : IDWriteTextLayout1 {
    virtual HRESULT GetMetrics_1(DWRITE_TEXT_METRICS1 *out) = 0;
    virtual HRESULT SetVerticalGlyphOrientation(UINT v) = 0;
    virtual UINT GetVerticalGlyphOrientation() = 0;
    virtual HRESULT SetLastLineWrapping(BOOL v) = 0;
    virtual BOOL GetLastLineWrapping() = 0;
    virtual HRESULT SetOpticalAlignment(UINT v) = 0;
    virtual UINT GetOpticalAlignment() = 0;
    virtual HRESULT SetFontFallback(IDWriteFontFallback *fallback) = 0;
    virtual HRESULT GetFontFallback(IDWriteFontFallback **out) = 0;
};
struct IDWriteTextLayout3 : IDWriteTextLayout2 {
    virtual HRESULT InvalidateLayout() = 0;
    virtual HRESULT SetLineSpacing_1(const DWRITE_LINE_SPACING *spacing) = 0;
    virtual HRESULT GetLineSpacing_1(DWRITE_LINE_SPACING *spacing) = 0;
    virtual HRESULT GetLineMetrics_1(DWRITE_LINE_METRICS1 *out, UINT room, UINT *actual) = 0;
};
struct IDWriteTextLayout4 : IDWriteTextLayout3 {
    virtual HRESULT SetFontAxisValues(const DWRITE_FONT_AXIS_VALUE *values, UINT count, DWRITE_TEXT_RANGE range) = 0;
    virtual UINT GetFontAxisValueCount(UINT at) = 0;
    virtual HRESULT GetFontAxisValues(UINT at, DWRITE_FONT_AXIS_VALUE *values, UINT count, DWRITE_TEXT_RANGE *range) = 0;
    virtual UINT GetAutomaticFontAxes() = 0;
    virtual HRESULT SetAutomaticFontAxes(UINT axes) = 0;
};
struct IDWriteFontFallback : IUnknown { virtual HRESULT MapCharacters(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteFontCollection *base, const WCHAR *family, UINT weight, UINT style, UINT stretch, UINT *mapped, IDWriteFont **out, float *scale) = 0; };
struct IDWriteFontFallback1 : IDWriteFontFallback { virtual HRESULT MapCharacters_1(IDWriteTextAnalysisSource *source, UINT at, UINT length, IDWriteFontCollection *base, const WCHAR *family, const DWRITE_FONT_AXIS_VALUE *axes, UINT count, UINT *mapped, float *scale, IDWriteFontFace5 **out) = 0; };
struct IDWriteFontFallbackBuilder : IUnknown {
    virtual HRESULT AddMapping(const DWRITE_UNICODE_RANGE *ranges, UINT range_count, mbi::in<const WCHAR *, mbi::times(4)> families, UINT family_count, IDWriteFontCollection *collection, const WCHAR *locale, const WCHAR *base, float scale) = 0;
    virtual HRESULT AddMappings(IDWriteFontFallback *other) = 0;
    virtual HRESULT CreateFontFallback(IDWriteFontFallback **out) = 0;
};

// Pixels.
struct IDWriteBitmapRenderTarget : IUnknown {
    virtual HRESULT DrawGlyphRun(float x, float y, UINT measuring, const DWRITE_GLYPH_RUN *run, IDWriteRenderingParams *params, UINT color, RECT *box) = 0;
    virtual HANDLE GetMemoryDC() = 0;
    virtual float GetPixelsPerDip() = 0;
    virtual HRESULT SetPixelsPerDip(float v) = 0;
    virtual HRESULT GetCurrentTransform(DWRITE_MATRIX *out) = 0;
    virtual HRESULT SetCurrentTransform(const DWRITE_MATRIX *transform) = 0;
    virtual HRESULT GetSize(SIZE *out) = 0;
    virtual HRESULT Resize(UINT width, UINT height) = 0;
};
struct IDWriteBitmapRenderTarget1 : IDWriteBitmapRenderTarget {
    virtual UINT GetTextAntialiasMode() = 0;
    virtual HRESULT SetTextAntialiasMode(UINT mode) = 0;
};
struct IDWriteGdiInterop : IUnknown {
    virtual HRESULT CreateFontFromLOGFONT(const LOGFONTW *font, IDWriteFont **out) = 0;
    virtual HRESULT ConvertFontToLOGFONT(IDWriteFont *font, LOGFONTW *out, BOOL *system) = 0;
    virtual HRESULT ConvertFontFaceToLOGFONT(IDWriteFontFace *face, LOGFONTW *out) = 0;
    virtual HRESULT CreateFontFaceFromHdc(HANDLE dc, IDWriteFontFace **out) = 0;
    virtual HRESULT CreateBitmapRenderTarget(HANDLE dc, UINT width, UINT height, IDWriteBitmapRenderTarget **out) = 0;
};
struct IDWriteGdiInterop1 : IDWriteGdiInterop {
    virtual HRESULT CreateFontFromLOGFONT_1(const LOGFONTW *font, IDWriteFontCollection *collection, IDWriteFont **out) = 0;
    virtual HRESULT GetFontSignature_1(IDWriteFontFace *face, FONTSIGNATURE *out) = 0;
    virtual HRESULT GetFontSignature(IDWriteFont *font, FONTSIGNATURE *out) = 0;
    virtual HRESULT GetMatchingFontsByLOGFONT(const LOGFONTW *font, IDWriteFontSet *set, IDWriteFontSet **out) = 0;
};
struct IDWriteGlyphRunAnalysis : IUnknown {
    virtual HRESULT GetAlphaTextureBounds(UINT type, RECT *out) = 0;
    virtual HRESULT CreateAlphaTexture(UINT type, const RECT *bounds, BYTE *to, UINT size) = 0;
    virtual HRESULT GetAlphaBlendParams(IDWriteRenderingParams *params, float *gamma, float *contrast, float *level) = 0;
};
struct IDWriteColorGlyphRunEnumerator : IUnknown {
    virtual HRESULT MoveNext(BOOL *has) = 0;
    virtual HRESULT GetCurrentRun(mbi::out<const DWRITE_COLOR_GLYPH_RUN *> out) = 0;
};
struct IDWriteColorGlyphRunEnumerator1 : IDWriteColorGlyphRunEnumerator { virtual HRESULT GetCurrentRun_1(mbi::out<const DWRITE_COLOR_GLYPH_RUN1 *> out) = 0; };

struct IDWriteFactory : IUnknown {
    virtual HRESULT GetSystemFontCollection(IDWriteFontCollection **out, BOOL check) = 0;
    virtual HRESULT CreateCustomFontCollection(IDWriteFontCollectionLoader *loader, const void *key, UINT size, IDWriteFontCollection **out) = 0;
    virtual HRESULT RegisterFontCollectionLoader(IDWriteFontCollectionLoader *loader) = 0;
    virtual HRESULT UnregisterFontCollectionLoader(IDWriteFontCollectionLoader *loader) = 0;
    virtual HRESULT CreateFontFileReference(const WCHAR *path, const uint64_t *time, IDWriteFontFile **out) = 0;
    virtual HRESULT CreateCustomFontFileReference(const void *key, UINT size, IDWriteFontFileLoader *loader, IDWriteFontFile **out) = 0;
    virtual HRESULT CreateFontFace(UINT type, UINT count, mbi::in<IDWriteFontFile *, mbi::times(2)> files, UINT index, UINT simulations, IDWriteFontFace **out) = 0;
    virtual HRESULT CreateRenderingParams(IDWriteRenderingParams **out) = 0;
    virtual HRESULT CreateMonitorRenderingParams(HANDLE monitor, IDWriteRenderingParams **out) = 0;
    virtual HRESULT CreateCustomRenderingParams(float gamma, float contrast, float level, UINT geometry, UINT mode, IDWriteRenderingParams **out) = 0;
    virtual HRESULT RegisterFontFileLoader(IDWriteFontFileLoader *loader) = 0;
    virtual HRESULT UnregisterFontFileLoader(IDWriteFontFileLoader *loader) = 0;
    virtual HRESULT CreateTextFormat(const WCHAR *family, IDWriteFontCollection *collection, UINT weight, UINT style, UINT stretch, float size, const WCHAR *locale, IDWriteTextFormat **out) = 0;
    virtual HRESULT CreateTypography(IDWriteTypography **out) = 0;
    virtual HRESULT GetGdiInterop(IDWriteGdiInterop **out) = 0;
    virtual HRESULT CreateTextLayout(const WCHAR *text, UINT length, IDWriteTextFormat *format, float width, float height, IDWriteTextLayout **out) = 0;
    virtual HRESULT CreateGdiCompatibleTextLayout(const WCHAR *text, UINT length, IDWriteTextFormat *format, float width, float height, float pixels, const DWRITE_MATRIX *transform, BOOL natural, IDWriteTextLayout **out) = 0;
    virtual HRESULT CreateEllipsisTrimmingSign(IDWriteTextFormat *format, IDWriteInlineObject **out) = 0;
    virtual HRESULT CreateTextAnalyzer(IDWriteTextAnalyzer **out) = 0;
    virtual HRESULT CreateNumberSubstitution(UINT method, const WCHAR *locale, BOOL ignore, IDWriteNumberSubstitution **out) = 0;
    virtual HRESULT CreateGlyphRunAnalysis(const DWRITE_GLYPH_RUN *run, float pixels, const DWRITE_MATRIX *transform, UINT mode, UINT measuring, float x, float y, IDWriteGlyphRunAnalysis **out) = 0;
};
struct IDWriteFactory1 : IDWriteFactory {
    virtual HRESULT GetEudcFontCollection(IDWriteFontCollection **out, BOOL check) = 0;
    virtual HRESULT CreateCustomRenderingParams_1(float gamma, float contrast, float gray_contrast, float level, UINT geometry, UINT mode, IDWriteRenderingParams1 **out) = 0;
};
struct IDWriteFactory2 : IDWriteFactory1 {
    virtual HRESULT GetSystemFontFallback(IDWriteFontFallback **out) = 0;
    virtual HRESULT CreateFontFallbackBuilder(IDWriteFontFallbackBuilder **out) = 0;
    virtual HRESULT TranslateColorGlyphRun(float x, float y, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *description, UINT measuring, const DWRITE_MATRIX *transform, UINT palette, IDWriteColorGlyphRunEnumerator **out) = 0;
    virtual HRESULT CreateCustomRenderingParams_2(float gamma, float contrast, float gray_contrast, float level, UINT geometry, UINT mode, UINT fit, IDWriteRenderingParams2 **out) = 0;
    virtual HRESULT CreateGlyphRunAnalysis_1(const DWRITE_GLYPH_RUN *run, const DWRITE_MATRIX *transform, UINT mode, UINT measuring, UINT fit, UINT antialias, float x, float y, IDWriteGlyphRunAnalysis **out) = 0;
};
struct IDWriteFactory3 : IDWriteFactory2 {
    virtual HRESULT CreateGlyphRunAnalysis_2(const DWRITE_GLYPH_RUN *run, const DWRITE_MATRIX *transform, UINT mode, UINT measuring, UINT fit, UINT antialias, float x, float y, IDWriteGlyphRunAnalysis **out) = 0;
    virtual HRESULT CreateCustomRenderingParams_3(float gamma, float contrast, float gray_contrast, float level, UINT geometry, UINT mode, UINT fit, IDWriteRenderingParams3 **out) = 0;
    virtual HRESULT CreateFontFaceReference_1(IDWriteFontFile *file, UINT index, UINT simulations, IDWriteFontFaceReference **out) = 0;
    virtual HRESULT CreateFontFaceReference(const WCHAR *path, const uint64_t *time, UINT index, UINT simulations, IDWriteFontFaceReference **out) = 0;
    virtual HRESULT GetSystemFontSet(IDWriteFontSet **out) = 0;
    virtual HRESULT CreateFontSetBuilder(IDWriteFontSetBuilder **out) = 0;
    virtual HRESULT CreateFontCollectionFromFontSet(IDWriteFontSet *set, IDWriteFontCollection1 **out) = 0;
    virtual HRESULT GetSystemFontCollection_1(BOOL downloadable, IDWriteFontCollection1 **out, BOOL check) = 0;
    virtual HRESULT GetFontDownloadQueue(IDWriteFontDownloadQueue **out) = 0;
};
struct IDWriteFactory4 : IDWriteFactory3 {
    virtual HRESULT TranslateColorGlyphRun_1(D2D_POINT origin, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *description, UINT formats, UINT measuring, const DWRITE_MATRIX *transform, UINT palette, IDWriteColorGlyphRunEnumerator1 **out) = 0;
    virtual HRESULT ComputeGlyphOrigins_1(const DWRITE_GLYPH_RUN *run, D2D_POINT origin, D2D_POINT *out) = 0;
    virtual HRESULT ComputeGlyphOrigins(const DWRITE_GLYPH_RUN *run, UINT measuring, D2D_POINT origin, const DWRITE_MATRIX *transform, D2D_POINT *out) = 0;
};
struct IDWriteFactory5 : IDWriteFactory4 {
    virtual HRESULT CreateFontSetBuilder_1(IDWriteFontSetBuilder1 **out) = 0;
    virtual HRESULT CreateInMemoryFontFileLoader(IDWriteInMemoryFontFileLoader **out) = 0;
    virtual HRESULT CreateHttpFontFileLoader(const WCHAR *referrer, const WCHAR *headers, mbi::out<void *> out) = 0;
    virtual UINT AnalyzeContainerType(const void *data, UINT size) = 0;
    virtual HRESULT UnpackFontFile(UINT type, const void *data, UINT size, IDWriteFontFileStream **out) = 0;
};
struct IDWriteFactory6 : IDWriteFactory5 {
    virtual HRESULT CreateFontFaceReference_2(IDWriteFontFile *file, UINT index, UINT simulations, const DWRITE_FONT_AXIS_VALUE *values, UINT count, IDWriteFontFaceReference1 **out) = 0;
    virtual HRESULT CreateFontResource(IDWriteFontFile *file, UINT index, IDWriteFontResource **out) = 0;
    virtual HRESULT GetSystemFontSet_1(BOOL downloadable, IDWriteFontSet1 **out) = 0;
    virtual HRESULT GetSystemFontCollection_2(BOOL downloadable, UINT model, IDWriteFontCollection2 **out) = 0;
    virtual HRESULT CreateFontCollectionFromFontSet_1(IDWriteFontSet *set, UINT model, IDWriteFontCollection2 **out) = 0;
    virtual HRESULT CreateFontSetBuilder_2(IDWriteFontSetBuilder2 **out) = 0;
    virtual HRESULT CreateTextFormat_1(const WCHAR *family, IDWriteFontCollection *collection, const DWRITE_FONT_AXIS_VALUE *values, UINT count, float size, const WCHAR *locale, IDWriteTextFormat3 **out) = 0;
};
struct IDWriteFactory7 : IDWriteFactory6 {
    virtual HRESULT GetSystemFontSet_2(BOOL downloadable, IDWriteFontSet2 **out) = 0;
    virtual HRESULT GetSystemFontCollection_3(BOOL downloadable, UINT model, IDWriteFontCollection3 **out) = 0;
};

MBI_INTERFACE(IDWriteFontFileLoader, IUnknown, "727CAD4E-D6AF-4C9E-8A08-D695B11CAA49", CreateStreamFromKey)
MBI_INTERFACE(IDWriteLocalFontFileLoader, IDWriteFontFileLoader, "B2D9F3EC-C9FE-4A11-A2EC-D86208F7C0A2", GetFilePathLengthFromKey, GetFilePathFromKey, GetLastWriteTimeFromKey)
MBI_INTERFACE(IDWriteInMemoryFontFileLoader, IDWriteFontFileLoader, "DC102F47-A12D-4B1C-822D-9E117E33043F", CreateInMemoryFontFileReference, GetFileCount)
MBI_INTERFACE(IDWriteFontFileStream, IUnknown, "6D4865FE-0AB8-4D91-8F62-5DD6BE34A3E0", ReadFileFragment, ReleaseFileFragment, GetFileSize, GetLastWriteTime)
MBI_INTERFACE(IDWriteFontFile, IUnknown, "739D886A-CEF5-47DC-8769-1A8B41BEBBB0", GetReferenceKey, GetLoader, Analyze)
MBI_INTERFACE(IDWriteRenderingParams, IUnknown, "2F0DA53A-2ADD-47CD-82EE-D9EC34688E75", GetGamma, GetEnhancedContrast, GetClearTypeLevel, GetPixelGeometry, GetRenderingMode)
MBI_INTERFACE(IDWriteRenderingParams1, IDWriteRenderingParams, "94413CF4-A6FC-4248-8B50-6674348FCAD3", GetGrayscaleEnhancedContrast)
MBI_INTERFACE(IDWriteRenderingParams2, IDWriteRenderingParams1, "F9D711C3-9777-40AE-87E8-3E5AF9BF0948", GetGridFitMode)
MBI_INTERFACE(IDWriteRenderingParams3, IDWriteRenderingParams2, "B7924BAA-391B-412A-8C5C-E44CC2D867DC", GetRenderingMode1)
MBI_INTERFACE(IDWriteFontFace, IUnknown, "5F49804D-7024-4D43-BFA9-D25984F53849", GetType, GetFiles, GetIndex, GetSimulations, IsSymbolFont, GetMetrics, GetGlyphCount, GetDesignGlyphMetrics, GetGlyphIndices, TryGetFontTable, ReleaseFontTable, GetGlyphRunOutline, GetRecommendedRenderingMode, GetGdiCompatibleMetrics, GetGdiCompatibleGlyphMetrics)
MBI_INTERFACE(IDWriteFontFace1, IDWriteFontFace, "A71EFDB4-9FDB-4838-AD90-CFC3BE8C3DAF", GetMetrics_1, GetGdiCompatibleMetrics_1, GetCaretMetrics, GetUnicodeRanges, IsMonospacedFont, GetDesignGlyphAdvances, GetGdiCompatibleGlyphAdvances, GetKerningPairAdjustments, HasKerningPairs, GetRecommendedRenderingMode_1, GetVerticalGlyphVariants, HasVerticalGlyphVariants)
MBI_INTERFACE(IDWriteFontFace2, IDWriteFontFace1, "D8B768FF-64BC-4E66-982B-EC8E87F693F7", IsColorFont, GetColorPaletteCount, GetPaletteEntryCount, GetPaletteEntries, GetRecommendedRenderingMode_2)
MBI_INTERFACE(IDWriteFontFace3, IDWriteFontFace2, "D37D7598-09BE-4222-A236-2081341CC1F2", GetFontFaceReference, GetPanose, GetWeight, GetStretch, GetStyle, GetFamilyNames, GetFaceNames, GetInformationalStrings, HasCharacter, GetRecommendedRenderingMode_3, IsCharacterLocal, IsGlyphLocal, AreCharactersLocal, AreGlyphsLocal)
MBI_INTERFACE(IDWriteFontFace4, IDWriteFontFace3, "27F2A904-4EB8-441D-9678-0563F53E3E2F", GetGlyphImageFormats_1, GetGlyphImageFormats, GetGlyphImageData, ReleaseGlyphImageData)
MBI_INTERFACE(IDWriteFontFace5, IDWriteFontFace4, "98EFF3A5-B667-479A-B145-E2FA5B9FDC29", GetFontAxisValueCount, GetFontAxisValues, HasVariations, GetFontResource, Equals)
MBI_INTERFACE(IDWriteFontCollectionLoader, IUnknown, "CCA920E4-52F0-492B-BFA8-29C72EE0A468", CreateEnumeratorFromKey)
MBI_INTERFACE(IDWriteFontFileEnumerator, IUnknown, "72755049-5FF7-435D-8348-4BE97CFA6C7C", MoveNext, GetCurrentFontFile)
MBI_INTERFACE(IDWriteLocalizedStrings, IUnknown, "08256209-099A-4B34-B86D-C22B110E7771", GetCount, FindLocaleName, GetLocaleNameLength, GetLocaleName, GetStringLength, GetString)
MBI_INTERFACE(IDWriteStringList, IUnknown, "CFEE3140-1157-47CA-8B85-31BFCF3F2D0E", GetCount, GetLocaleNameLength, GetLocaleName, GetStringLength, GetString)
MBI_INTERFACE(IDWriteFontCollection, IUnknown, "A84CEE02-3EEA-4EEE-A827-87C1A02A0FCC", GetFontFamilyCount, GetFontFamily, FindFamilyName, GetFontFromFontFace)
MBI_INTERFACE(IDWriteFontCollection1, IDWriteFontCollection, "53585141-D9F8-4095-8321-D73CF6BD116C", GetFontSet, GetFontFamily_1)
MBI_INTERFACE(IDWriteFontCollection2, IDWriteFontCollection1, "514039C6-4617-4064-BF8B-92EA83E506E0", GetFontFamily_2, GetMatchingFonts, GetFontFamilyModel, GetFontSet_1)
MBI_INTERFACE(IDWriteFontCollection3, IDWriteFontCollection2, "A4D055A6-F9E3-4E25-93B7-9E309F3AF8E9", GetExpirationEvent)
MBI_INTERFACE(IDWriteFontList, IUnknown, "1A0D8438-1D97-4EC1-AEF9-A2FB86ED6ACB", GetFontCollection, GetFontCount, GetFont)
MBI_INTERFACE(IDWriteFontList1, IDWriteFontList, "DA20D8EF-812A-4C43-9802-62EC4ABD7ADE", GetFontLocality, GetFont_1, GetFontFaceReference)
MBI_INTERFACE(IDWriteFontList2, IDWriteFontList1, "C0763A34-77AF-445A-B735-08C37B0A5BF5", GetFontSet)
MBI_INTERFACE(IDWriteFontFamily, IDWriteFontList, "DA20D8EF-812A-4C43-9802-62EC4ABD7ADD", GetFamilyNames, GetFirstMatchingFont, GetMatchingFonts)
MBI_INTERFACE(IDWriteFontFamily1, IDWriteFontFamily, "DA20D8EF-812A-4C43-9802-62EC4ABD7ADF", GetFontLocality, GetFont_1, GetFontFaceReference)
MBI_INTERFACE(IDWriteFontFamily2, IDWriteFontFamily1, "3ED49E77-A398-4261-B9CF-C126C2131EF3", GetMatchingFonts_1, GetFontSet)
MBI_INTERFACE(IDWriteFont, IUnknown, "ACD16696-8C14-4F5D-877E-FE3FC1D32737", GetFontFamily, GetWeight, GetStretch, GetStyle, IsSymbolFont, GetFaceNames, GetInformationalStrings, GetSimulations, GetMetrics, HasCharacter, CreateFontFace)
MBI_INTERFACE(IDWriteFont1, IDWriteFont, "ACD16696-8C14-4F5D-877E-FE3FC1D32738", GetMetrics_1, GetPanose, GetUnicodeRanges, IsMonospacedFont)
MBI_INTERFACE(IDWriteFont2, IDWriteFont1, "29748ED6-8C9C-4A6A-BE0B-D912E8538944", IsColorFont)
MBI_INTERFACE(IDWriteFont3, IDWriteFont2, "29748ED6-8C9C-4A6A-BE0B-D912E8538944", CreateFontFace_1, Equals, GetFontFaceReference, HasCharacter_1, GetLocality)
MBI_INTERFACE(IDWriteFontFaceReference, IUnknown, "5E7FA7CA-DDE3-424C-89F0-9FCD6FED58CD", CreateFontFace, CreateFontFaceWithSimulations, Equals, GetFontFaceIndex, GetSimulations, GetFontFile, GetLocalFileSize, GetFileSize, GetFileTime, GetLocality, EnqueueFontDownloadRequest, EnqueueCharacterDownloadRequest, EnqueueGlyphDownloadRequest, EnqueueFileFragmentDownloadRequest)
MBI_INTERFACE(IDWriteFontFaceReference1, IDWriteFontFaceReference, "C081FE77-2FD1-41AC-A5A3-34983C4BA61A", CreateFontFace_1, GetFontAxisValueCount, GetFontAxisValues)
MBI_INTERFACE(IDWriteFontResource, IUnknown, "1F803A76-6871-48E8-987F-B975551C50F2", GetFontFile, GetFontFaceIndex, GetFontAxisCount, GetDefaultFontAxisValues, GetFontAxisRanges, GetFontAxisAttributes, GetAxisNames, GetAxisValueNameCount, GetAxisValueNames, HasVariations, CreateFontFace, CreateFontFaceReference)
MBI_INTERFACE(IDWriteFontSet, IUnknown, "53585141-D9F8-4095-8321-D73CF6BD116B", GetFontCount, GetFontFaceReference, FindFontFaceReference, FindFontFace, GetPropertyValues, GetPropertyValues_1, GetPropertyValues_2, GetPropertyOccurrenceCount, GetMatchingFonts_1, GetMatchingFonts)
MBI_INTERFACE(IDWriteFontSet1, IDWriteFontSet, "7E9FDA85-6C92-4053-BC47-7AE3530DB4D3", GetMatchingFonts_2, GetFirstFontResources, GetFilteredFonts_2, GetFilteredFonts_1, GetFilteredFonts, GetFilteredFontIndices_1, GetFilteredFontIndices, GetFontAxisRanges_1, GetFontAxisRanges, GetFontFaceReference_1, CreateFontResource, CreateFontFace, GetFontLocality)
MBI_INTERFACE(IDWriteFontSet2, IDWriteFontSet1, "DC7EAD19-E54C-43AF-B2DA-4E2B79BA3F7F", GetExpirationEvent)
MBI_INTERFACE(IDWriteFontSet3, IDWriteFontSet2, "7C073EF2-A7F4-4045-8C32-8AB8AE640F90", GetFontSourceType, GetFontSourceNameLength, GetFontSourceName)
MBI_INTERFACE(IDWriteFontSetBuilder, IUnknown, "2F642AFE-9C68-4F40-B8BE-457401AFCB3D", AddFontFaceReference_1, AddFontFaceReference, AddFontSet, CreateFontSet)
MBI_INTERFACE(IDWriteFontSetBuilder1, IDWriteFontSetBuilder, "3FF7715F-3CDC-4DC6-9B72-EC5621DCCAFD", AddFontFile)
MBI_INTERFACE(IDWriteFontSetBuilder2, IDWriteFontSetBuilder1, "EE5BA612-B131-463C-8F4F-3189B9401E45", AddFont, AddFontFile_1)
MBI_INTERFACE(IDWriteFontDownloadListener, IUnknown, "B06FE5B9-43EC-4393-881B-DBE4DC72FDA7", DownloadCompleted)
MBI_INTERFACE(IDWriteFontDownloadQueue, IUnknown, "B71E6052-5AEA-4FA3-832E-F60D431F7E91", AddListener, RemoveListener, IsEmpty, BeginDownload, CancelDownload, GetGenerationCount)
MBI_INTERFACE(IDWriteTypography, IUnknown, "55F1112B-1DC2-4B3C-9541-F46894ED85B6", AddFontFeature, GetFontFeatureCount, GetFontFeature)
MBI_INTERFACE(IDWriteNumberSubstitution, IUnknown, "14885CC9-BAB0-4F90-B6ED-5C366A2CD03D")
MBI_INTERFACE(IDWriteTextAnalysisSource, IUnknown, "688E1A58-5094-47C8-ADC8-FBCEA60AE92B", GetTextAtPosition, GetTextBeforePosition, GetParagraphReadingDirection, GetLocaleName, GetNumberSubstitution)
MBI_INTERFACE(IDWriteTextAnalysisSource1, IDWriteTextAnalysisSource, "639CFAD8-0FB4-4B21-A58A-067920120009", GetVerticalGlyphOrientation)
MBI_INTERFACE(IDWriteTextAnalysisSink, IUnknown, "5810CD44-0CA0-4701-B3FA-BEC5182AE4F6", SetScriptAnalysis, SetLineBreakpoints, SetBidiLevel, SetNumberSubstitution)
MBI_INTERFACE(IDWriteTextAnalysisSink1, IDWriteTextAnalysisSink, "B0D941A0-85E7-4D8B-9FD3-5CED9934482A", SetGlyphOrientation)
MBI_INTERFACE(IDWriteTextAnalyzer, IUnknown, "B7E6163E-7F46-43B4-84B3-E4E6249C365D", AnalyzeScript, AnalyzeBidi, AnalyzeNumberSubstitution, AnalyzeLineBreakpoints, GetGlyphs, GetGlyphPlacements, GetGdiCompatibleGlyphPlacements)
MBI_INTERFACE(IDWriteTextAnalyzer1, IDWriteTextAnalyzer, "80DAD800-E21F-4E83-96CE-BFCCE500DB7C", ApplyCharacterSpacing, GetBaseline, AnalyzeVerticalGlyphOrientation, GetGlyphOrientationTransform, GetScriptProperties, GetTextComplexity, GetJustificationOpportunities, JustifyGlyphAdvances, GetJustifiedGlyphs)
MBI_INTERFACE(IDWriteTextAnalyzer2, IDWriteTextAnalyzer1, "553A9FF3-5693-4DF7-B52B-74806F7F2EB9", GetGlyphOrientationTransform_1, GetTypographicFeatures, CheckTypographicFeature)
MBI_INTERFACE(IDWriteInlineObject, IUnknown, "8339FDE3-106F-47AB-8373-1C6295EB10B3", Draw, GetMetrics, GetOverhangMetrics, GetBreakConditions)
MBI_INTERFACE(IDWritePixelSnapping, IUnknown, "EAF3A2DA-ECF4-4D24-B644-B34F6842024B", IsPixelSnappingDisabled, GetCurrentTransform, GetPixelsPerDip)
MBI_INTERFACE(IDWriteTextRenderer, IDWritePixelSnapping, "EF8A8135-5CC6-45FE-8825-C5A0724EB819", DrawGlyphRun, DrawUnderline, DrawStrikethrough, DrawInlineObject)
MBI_INTERFACE(IDWriteTextRenderer1, IDWriteTextRenderer, "D3E0E934-22A0-427E-AAE4-7D9574B59DB1", DrawGlyphRun_1, DrawUnderline_1, DrawStrikethrough_1, DrawInlineObject_1)
MBI_INTERFACE(IDWriteTextFormat, IUnknown, "9C906818-31D7-4FD3-A151-7C5E225DB55A", SetTextAlignment, SetParagraphAlignment, SetWordWrapping, SetReadingDirection, SetFlowDirection, SetIncrementalTabStop, SetTrimming, SetLineSpacing, GetTextAlignment, GetParagraphAlignment, GetWordWrapping, GetReadingDirection, GetFlowDirection, GetIncrementalTabStop, GetTrimming, GetLineSpacing, GetFontCollection, GetFontFamilyNameLength, GetFontFamilyName, GetFontWeight, GetFontStyle, GetFontStretch, GetFontSize, GetLocaleNameLength, GetLocaleName)
MBI_INTERFACE(IDWriteTextFormat1, IDWriteTextFormat, "5F174B49-0D8B-4CFB-8BCA-F1CCE9D06C67", SetVerticalGlyphOrientation, GetVerticalGlyphOrientation, SetLastLineWrapping, GetLastLineWrapping, SetOpticalAlignment, GetOpticalAlignment, SetFontFallback, GetFontFallback)
MBI_INTERFACE(IDWriteTextFormat2, IDWriteTextFormat1, "F67E0EDD-9E3D-4ECC-8C32-4183253DFE70", SetLineSpacing_1, GetLineSpacing_1)
MBI_INTERFACE(IDWriteTextFormat3, IDWriteTextFormat2, "6D3B5641-E550-430D-A85B-B7BF48A93427", SetFontAxisValues, GetFontAxisValueCount, GetFontAxisValues, GetAutomaticFontAxes, SetAutomaticFontAxes)
MBI_INTERFACE(IDWriteTextLayout, IDWriteTextFormat, "53737037-6D14-410B-9BFE-0B182BB70961", SetMaxWidth, SetMaxHeight, SetFontCollection, SetFontFamilyName, SetFontWeight, SetFontStyle, SetFontStretch, SetFontSize, SetUnderline, SetStrikethrough, SetDrawingEffect, SetInlineObject, SetTypography, SetLocaleName, GetMaxWidth, GetMaxHeight, GetFontCollection_1, GetFontFamilyNameLength_1, GetFontFamilyName_1, GetFontWeight_1, GetFontStyle_1, GetFontStretch_1, GetFontSize_1, GetUnderline, GetStrikethrough, GetDrawingEffect, GetInlineObject, GetTypography, GetLocaleNameLength_1, GetLocaleName_1, Draw, GetLineMetrics, GetMetrics, GetOverhangMetrics, GetClusterMetrics, DetermineMinWidth, HitTestPoint, HitTestTextPosition, HitTestTextRange)
MBI_INTERFACE(IDWriteTextLayout1, IDWriteTextLayout, "9064D822-80A7-465C-A986-DF65F78B8FEB", SetPairKerning, GetPairKerning, SetCharacterSpacing, GetCharacterSpacing)
MBI_INTERFACE(IDWriteTextLayout2, IDWriteTextLayout1, "1093C18F-8D5E-43F0-B064-0917311B525E", GetMetrics_1, SetVerticalGlyphOrientation, GetVerticalGlyphOrientation, SetLastLineWrapping, GetLastLineWrapping, SetOpticalAlignment, GetOpticalAlignment, SetFontFallback, GetFontFallback)
MBI_INTERFACE(IDWriteTextLayout3, IDWriteTextLayout2, "07DDCD52-020E-4DE8-AC33-6C953D83F92D", InvalidateLayout, SetLineSpacing_1, GetLineSpacing_1, GetLineMetrics_1)
MBI_INTERFACE(IDWriteTextLayout4, IDWriteTextLayout3, "05A9BF42-223F-4441-B5FB-8263685F55E9", SetFontAxisValues, GetFontAxisValueCount, GetFontAxisValues, GetAutomaticFontAxes, SetAutomaticFontAxes)
MBI_INTERFACE(IDWriteFontFallback, IUnknown, "EFA008F9-F7A1-48BF-B05C-F224713CC0FF", MapCharacters)
MBI_INTERFACE(IDWriteFontFallback1, IDWriteFontFallback, "2397599D-DD0D-4681-BD6A-F4F31EAADE77", MapCharacters_1)
MBI_INTERFACE(IDWriteFontFallbackBuilder, IUnknown, "FD882D06-8ABA-4FB8-B849-8BE8B73E14DE", AddMapping, AddMappings, CreateFontFallback)
MBI_INTERFACE(IDWriteBitmapRenderTarget, IUnknown, "5E5A32A3-8DFF-4773-9FF6-0696EAB77267", DrawGlyphRun, GetMemoryDC, GetPixelsPerDip, SetPixelsPerDip, GetCurrentTransform, SetCurrentTransform, GetSize, Resize)
MBI_INTERFACE(IDWriteBitmapRenderTarget1, IDWriteBitmapRenderTarget, "791E8298-3EF3-4230-9880-C9BDECC42064", GetTextAntialiasMode, SetTextAntialiasMode)
MBI_INTERFACE(IDWriteGdiInterop, IUnknown, "1EDD9491-9853-4299-898F-6432983B6F3A", CreateFontFromLOGFONT, ConvertFontToLOGFONT, ConvertFontFaceToLOGFONT, CreateFontFaceFromHdc, CreateBitmapRenderTarget)
MBI_INTERFACE(IDWriteGdiInterop1, IDWriteGdiInterop, "4556BE70-3ABD-4F70-90BE-421780A6F515", CreateFontFromLOGFONT_1, GetFontSignature_1, GetFontSignature, GetMatchingFontsByLOGFONT)
MBI_INTERFACE(IDWriteGlyphRunAnalysis, IUnknown, "7D97DBF7-E085-42D4-81E3-6A883BDED118", GetAlphaTextureBounds, CreateAlphaTexture, GetAlphaBlendParams)
MBI_INTERFACE(IDWriteColorGlyphRunEnumerator, IUnknown, "D31FBE17-F157-41A2-8D24-CB779E0560E8", MoveNext, GetCurrentRun)
MBI_INTERFACE(IDWriteColorGlyphRunEnumerator1, IDWriteColorGlyphRunEnumerator, "7C5F86DA-C7A1-4F05-B8E1-55A179FE5A35", GetCurrentRun_1)
MBI_INTERFACE(IDWriteFactory, IUnknown, "B859EE5A-D838-4B5B-A2E8-1ADC7D93DB48", GetSystemFontCollection, CreateCustomFontCollection, RegisterFontCollectionLoader, UnregisterFontCollectionLoader, CreateFontFileReference, CreateCustomFontFileReference, CreateFontFace, CreateRenderingParams, CreateMonitorRenderingParams, CreateCustomRenderingParams, RegisterFontFileLoader, UnregisterFontFileLoader, CreateTextFormat, CreateTypography, GetGdiInterop, CreateTextLayout, CreateGdiCompatibleTextLayout, CreateEllipsisTrimmingSign, CreateTextAnalyzer, CreateNumberSubstitution, CreateGlyphRunAnalysis)
MBI_INTERFACE(IDWriteFactory1, IDWriteFactory, "30572F99-DAC6-41DB-A16E-0486307E606A", GetEudcFontCollection, CreateCustomRenderingParams_1)
MBI_INTERFACE(IDWriteFactory2, IDWriteFactory1, "0439FC60-CA44-4994-8DEE-3A9AF7B732EC", GetSystemFontFallback, CreateFontFallbackBuilder, TranslateColorGlyphRun, CreateCustomRenderingParams_2, CreateGlyphRunAnalysis_1)
MBI_INTERFACE(IDWriteFactory3, IDWriteFactory2, "9A1B41C3-D3BB-466A-87FC-FE67556A3B65", CreateGlyphRunAnalysis_2, CreateCustomRenderingParams_3, CreateFontFaceReference_1, CreateFontFaceReference, GetSystemFontSet, CreateFontSetBuilder, CreateFontCollectionFromFontSet, GetSystemFontCollection_1, GetFontDownloadQueue)
MBI_INTERFACE(IDWriteFactory4, IDWriteFactory3, "4B0B5BD3-0797-4549-8AC5-FE915CC53856", TranslateColorGlyphRun_1, ComputeGlyphOrigins_1, ComputeGlyphOrigins)
MBI_INTERFACE(IDWriteFactory5, IDWriteFactory4, "958DB99A-BE2A-4F09-AF7D-65189803D1D3", CreateFontSetBuilder_1, CreateInMemoryFontFileLoader, CreateHttpFontFileLoader, AnalyzeContainerType, UnpackFontFile)
MBI_INTERFACE(IDWriteFactory6, IDWriteFactory5, "F3744D80-21F7-42EB-B35D-995BC72FC223", CreateFontFaceReference_2, CreateFontResource, GetSystemFontSet_1, GetSystemFontCollection_2, CreateFontCollectionFromFontSet_1, CreateFontSetBuilder_2, CreateTextFormat_1)
MBI_INTERFACE(IDWriteFactory7, IDWriteFactory6, "35D0E0B3-9076-4D2E-A016-A91B568A06B4", GetSystemFontSet_2, GetSystemFontCollection_3)
