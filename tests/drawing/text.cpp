// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// dwrite.dll: fonts of the system and of the program, layouts and their numbers, the analyzer, and glyphs as pixels.
#include "test.hpp"
#include <dwrite_3.h>
#include <d2d1.h>

static IDWriteFactory *factory() { IDWriteFactory *f = nullptr; HRESULT r = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&f); if (FAILED(r)) fail("DWriteCreateFactory", __LINE__, r); return f; }
template <class T> static T *newer(IDWriteFactory *f) { T *t = nullptr; HRESULT r = f->QueryInterface(__uuidof(T), (void **)&t); if (FAILED(r)) fail("a newer factory", __LINE__, r); return t; }
static IDWriteFontFace *face_of(IDWriteFactory *f, const wchar_t *name, DWRITE_FONT_WEIGHT w = DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE s = DWRITE_FONT_STYLE_NORMAL) {
    IDWriteFontCollection *c = nullptr; IDWriteFontFamily *family = nullptr; IDWriteFont *font = nullptr; IDWriteFontFace *face = nullptr;
    UINT32 i; BOOL there = FALSE;
    f->GetSystemFontCollection(&c, FALSE);
    c->FindFamilyName(name, &i, &there);
    if (there) { c->GetFontFamily(i, &family); family->GetFirstMatchingFont(w, DWRITE_FONT_STRETCH_NORMAL, s, &font); if (font) font->CreateFontFace(&face); }
    drop(font); drop(family); drop(c);
    return face;
}
static std::wstring string_of(IDWriteLocalizedStrings *s, const wchar_t *locale = L"en-us") {
    UINT32 i = 0, n = 0; BOOL there = FALSE;
    if (!s) return L"";
    s->FindLocaleName(locale, &i, &there);
    if (!there) i = 0;
    if (FAILED(s->GetStringLength(i, &n))) return L"";
    std::wstring t(n + 1, 0);
    s->GetString(i, &t[0], n + 1);
    t.resize(n);
    return t;
}

static void collection() {
    IDWriteFactory *f = factory(), *again = factory();
    CHECK(f == again);                                  // the shared one is one
    CHECK(count(f) == 2);
    drop(again);
    IDWriteFontCollection *c, *c2;
    OK(f->GetSystemFontCollection(&c, FALSE));
    OK(f->GetSystemFontCollection(&c2, TRUE));
    CHECK(c == c2);
    drop(c2);
    UINT32 n = c->GetFontFamilyCount(), i = 7;
    CHECK(n > 50);
    BOOL there = TRUE;
    OK(c->FindFamilyName(L"No Such Family", &i, &there));
    CHECK(!there && i == UINT_MAX);
    IDWriteFontFamily *family;
    CHECK(FAILED(c->GetFontFamily(n, &family)));
    // The families of Windows are there by their names, whatever draws them.
    for (const wchar_t *name : { L"Arial", L"Segoe UI", L"segoe ui", L"Calibri", L"Consolas", L"Times New Roman", L"Courier New", L"Tahoma", L"Verdana", L"Cambria", L"MS Gothic", L"Segoe UI Emoji" }) {
        OK(c->FindFamilyName(name, &i, &there));
        if (!there) { fail("a family isn't there", __LINE__, 0); printf("  %ls\n", name); continue; }
        IDWriteLocalizedStrings *s;
        OK(c->GetFontFamily(i, &family));
        OK(family->GetFamilyNames(&s));
        CHECK(!_wcsicmp(string_of(s).c_str(), name));
        GONE(s);
        CHECK(family->GetFontCount() > 0);
        GONE(family);
    }
    OK(c->FindFamilyName(L"Arial", &i, &there));
    OK(c->GetFontFamily(i, &family));
    struct { DWRITE_FONT_WEIGHT w; DWRITE_FONT_STYLE s; const wchar_t *face, *full; } want[] = { { DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, L"Regular", L"Arial" }, { DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, L"Bold", L"Arial Bold" }, { DWRITE_FONT_WEIGHT_BLACK, DWRITE_FONT_STYLE_ITALIC, L"Bold Italic", L"Arial Bold Italic" } };
    for (auto &w : want) {
        IDWriteFont *font; IDWriteLocalizedStrings *s;
        OK(family->GetFirstMatchingFont(w.w, DWRITE_FONT_STRETCH_NORMAL, w.s, &font));
        CHECK(font->GetStyle() == w.s && font->GetSimulations() == 0 && !font->IsSymbolFont());
        CHECK(font->GetWeight() == (w.w == 900 ? 700 : w.w));
        OK(font->GetFaceNames(&s));
        CHECK(string_of(s) == w.face);
        GONE(s);
        there = FALSE;
        OK(font->GetInformationalStrings(DWRITE_INFORMATIONAL_STRING_FULL_NAME, &s, &there));
        CHECK(there && string_of(s) == w.full);
        GONE(s);
        BOOL has;
        OK(font->HasCharacter('A', &has));
        CHECK(has);
        OK(font->HasCharacter(0x10FFFD, &has));
        CHECK(!has);
        IDWriteFontFace *face; IDWriteFont *back;
        OK(font->CreateFontFace(&face));
        OK(c->GetFontFromFontFace(face, &back));
        CHECK(back->GetWeight() == font->GetWeight() && back->GetStyle() == font->GetStyle());
        GONE(back); GONE(face); GONE(font);
    }
    GONE(family);
    // A family without a bold or a slanted font gets them made.
    OK(c->FindFamilyName(L"Impact", &i, &there));
    if (there) {
        IDWriteFont *font;
        OK(c->GetFontFamily(i, &family));
        OK(family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_ITALIC, &font));
        CHECK(font->GetSimulations() == DWRITE_FONT_SIMULATIONS_OBLIQUE && font->GetStyle() == DWRITE_FONT_STYLE_OBLIQUE);
        GONE(font); GONE(family);
    }
    // Sets.
    IDWriteFactory3 *f3 = newer<IDWriteFactory3>(f);
    IDWriteFontSet *set, *some; IDWriteFontCollection1 *c1;
    OK(f3->GetSystemFontSet(&set));
    CHECK(set->GetFontCount() > n);
    DWRITE_FONT_PROPERTY p[] = { { DWRITE_FONT_PROPERTY_ID_FAMILY_NAME, L"Arial", L"" }, { DWRITE_FONT_PROPERTY_ID_WEIGHT, L"700", L"" } };
    UINT32 many;
    OK(set->GetPropertyOccurrenceCount(p, &many));
    CHECK(many == 4);
    OK(set->GetMatchingFonts(p, 2, &some));
    CHECK(some->GetFontCount() == 2);
    OK(f3->CreateFontCollectionFromFontSet(some, &c1));
    CHECK(c1->GetFontFamilyCount() == 1);
    IDWriteFontFaceReference *ref; IDWriteFontFace3 *face3;
    OK(some->GetFontFaceReference(0, &ref));
    CHECK(ref->GetLocality() == DWRITE_LOCALITY_LOCAL && ref->GetFileSize() > 1000);
    OK(ref->CreateFontFace(&face3));
    CHECK(face3->GetWeight() == 700 && face3->HasCharacter('x'));
    GONE(face3); GONE(ref); GONE(c1); GONE(some); GONE(set);
    f3->Release();
    drop(c);
    GONE(f);
}

static void faces() {
    IDWriteFactory *f = factory();
    IDWriteFontFace *a = face_of(f, L"Arial");
    CHECK(a);
    if (!a) return;
    DWRITE_FONT_METRICS m;
    a->GetMetrics(&m);
    CHECK(m.designUnitsPerEm == 2048 && m.ascent == 1854 && m.descent == 434 && m.lineGap == 67);
    CHECK(m.capHeight == 1467 && m.xHeight == 1062 && m.underlinePosition == -217 && m.underlineThickness == 150 && m.strikethroughPosition == 530 && m.strikethroughThickness == 102);
    UINT32 codes[] = { 'A', 'W', ' ', 'i', 0x20AC, 0x10FFFD };
    UINT16 g[6];
    OK(a->GetGlyphIndices(codes, 6, g));
    CHECK(g[0] == 36 && g[1] == 58 && g[2] == 3 && g[3] == 76 && g[4] && !g[5]);
    DWRITE_GLYPH_METRICS gm[4];
    OK(a->GetDesignGlyphMetrics(g, 4, gm, FALSE));
    CHECK(gm[0].advanceWidth == 1366 && gm[1].advanceWidth == 1933 && gm[2].advanceWidth == 569 && gm[3].advanceWidth == 455);
    CHECK(gm[0].leftSideBearing == -3 && gm[0].rightSideBearing == -3);
    CHECK(gm[0].verticalOriginY - gm[0].topSideBearing == 1466);     // the top of an A
    UINT16 wild = 0xFFFE;
    IS(a->GetDesignGlyphMetrics(&wild, 1, gm, FALSE), E_INVALIDARG);
    CHECK(a->GetType() == DWRITE_FONT_FACE_TYPE_TRUETYPE && a->GetSimulations() == 0 && a->GetIndex() == 0 && a->GetGlyphCount() > 1000);
    const void *table; UINT32 size; void *context; BOOL there;
    OK(a->TryGetFontTable(DWRITE_MAKE_OPENTYPE_TAG('h', 'e', 'a', 'd'), &table, &size, &context, &there));
    CHECK(there && size == 54 && ((const BYTE *)table)[12] == 0x5F);
    a->ReleaseFontTable(context);
    OK(a->TryGetFontTable(DWRITE_MAKE_OPENTYPE_TAG('n', 'o', 'n', 'e'), &table, &size, &context, &there));
    CHECK(!there);
    // Its file, through its loader.
    UINT32 files = 0;
    OK(a->GetFiles(&files, nullptr));
    CHECK(files == 1);
    IDWriteFontFile *file; IDWriteFontFileLoader *loader; IDWriteLocalFontFileLoader *local; IDWriteFontFileStream *stream;
    OK(a->GetFiles(&files, &file));
    const void *key; UINT32 key_size;
    OK(file->GetReferenceKey(&key, &key_size));
    OK(file->GetLoader(&loader));
    OK(loader->QueryInterface(__uuidof(IDWriteLocalFontFileLoader), (void **)&local));
    UINT32 length; wchar_t path[MAX_PATH];
    OK(local->GetFilePathLengthFromKey(key, key_size, &length));
    OK(local->GetFilePathFromKey(key, key_size, path, MAX_PATH));
    CHECK(wcslen(path) == length && wcsstr(path, L".ttf"));
    OK(loader->CreateStreamFromKey(key, key_size, &stream));
    UINT64 whole;
    OK(stream->GetFileSize(&whole));
    OK(stream->ReadFileFragment(&table, 0, whole, &context));
    CHECK(((const BYTE *)table)[1] == 1);
    std::vector<BYTE> bytes((const BYTE *)table, (const BYTE *)table + whole);
    stream->ReleaseFileFragment(context);
    CHECK(FAILED(stream->ReadFileFragment(&table, whole, 1, &context)));
    GONE(stream); drop(local); drop(loader);
    BOOL supported; DWRITE_FONT_FILE_TYPE type; DWRITE_FONT_FACE_TYPE kind; UINT32 n;
    OK(file->Analyze(&supported, &type, &kind, &n));
    CHECK(supported && type == DWRITE_FONT_FILE_TYPE_TRUETYPE && kind == DWRITE_FONT_FACE_TYPE_TRUETYPE && n == 1);
    IDWriteFontFace *b;
    OK(f->CreateFontFace(kind, 1, &file, 0, DWRITE_FONT_SIMULATIONS_BOLD, &b));
    CHECK(b->GetGlyphCount() == a->GetGlyphCount() && b->GetSimulations() == DWRITE_FONT_SIMULATIONS_BOLD);
    GONE(b);
    CHECK(file->Release() == 1);                        // the first face has it too
    // By the name that the file has on Windows.
    OK(f->CreateFontFileReference(L"C:\\Windows\\Fonts\\arial.ttf", nullptr, &file));
    OK(file->Analyze(&supported, &type, &kind, &n));
    CHECK(supported);
    GONE(file);
    OK(f->CreateFontFileReference(L"C:\\nothing\\here.ttf", nullptr, &file));
    IS(file->Analyze(&supported, &type, &kind, &n), 0x88985003);         // DWRITE_E_FILENOTFOUND
    GONE(file);
    // Later interfaces.
    IDWriteFontFace3 *a3;
    OK(a->QueryInterface(__uuidof(IDWriteFontFace3), (void **)&a3));
    DWRITE_FONT_METRICS1 m1;
    a3->GetMetrics(&m1);
    CHECK(m1.ascent == 1854 && m1.glyphBoxTop > 1500 && m1.glyphBoxBottom < 0);
    UINT32 ranges;
    CHECK(a3->GetUnicodeRanges(0, nullptr, &ranges) == E_NOT_SUFFICIENT_BUFFER && ranges > 20);
    std::vector<DWRITE_UNICODE_RANGE> r(ranges);
    OK(a3->GetUnicodeRanges(ranges, r.data(), &ranges));
    CHECK(std::any_of(r.begin(), r.end(), [](auto &x) { return x.first <= 0x20 && x.last >= 0x7E; }));
    CHECK(!a3->IsMonospacedFont() && a3->GetWeight() == 400 && a3->HasKerningPairs() && !a3->IsColorFont());
    UINT16 pair[] = { g[0], 57 };                       // A V
    INT32 kern[2];
    OK(a3->GetKerningPairAdjustments(2, pair, kern));
    CHECK(kern[0] == -152 && !kern[1]);
    drop(a3);
    GONE(a);
    a = face_of(f, L"Consolas");
    OK(a->QueryInterface(__uuidof(IDWriteFontFace3), (void **)&a3));
    CHECK(a3->IsMonospacedFont());
    IDWriteLocalizedStrings *s;
    OK(a3->GetFamilyNames(&s));
    CHECK(string_of(s) == L"Consolas");
    GONE(s); drop(a3); GONE(a);

    // The program's font in memory, by each of the ways.
    IDWriteFactory5 *f5 = newer<IDWriteFactory5>(f);
    IDWriteInMemoryFontFileLoader *memory;
    OK(f5->CreateInMemoryFontFileLoader(&memory));
    CHECK(FAILED(memory->CreateInMemoryFontFileReference(f, bytes.data(), (UINT32)bytes.size(), nullptr, &file)));      // before it is registered
    OK(f->RegisterFontFileLoader(memory));
    IS(f->RegisterFontFileLoader(memory), 0x88985006);
    OK(memory->CreateInMemoryFontFileReference(f, bytes.data(), (UINT32)bytes.size(), nullptr, &file));
    CHECK(memory->GetFileCount() == 2 || memory->GetFileCount() == 1);
    IDWriteFontSetBuilder1 *builder; IDWriteFontSet *set; IDWriteFontCollection1 *own;
    OK(f5->CreateFontSetBuilder(&builder));
    OK(builder->AddFontFile(file));
    OK(builder->CreateFontSet(&set));
    CHECK(set->GetFontCount() == 1);
    OK(f5->CreateFontCollectionFromFontSet(set, &own));
    OK(own->FindFamilyName(L"Arial", &n, &there));
    CHECK(there && own->GetFontFamilyCount() == 1);
    GONE(own); GONE(set); GONE(builder); GONE(file);
    OK(f->UnregisterFontFileLoader(memory));
    GONE(memory);
    drop(f5);

    struct Stream : Own<IDWriteFontFileStream> {
        std::vector<BYTE> &b; int open = 0;
        Stream(std::vector<BYTE> &b) : b(b) {}
        HRESULT STDMETHODCALLTYPE ReadFileFragment(const void **at, UINT64 from, UINT64 size, void **context) override { if (from + size > b.size()) return E_FAIL; *at = b.data() + from; *context = this; open++; return S_OK; }
        void STDMETHODCALLTYPE ReleaseFileFragment(void *) override { open--; }
        HRESULT STDMETHODCALLTYPE GetFileSize(UINT64 *n) override { *n = b.size(); return S_OK; }
        HRESULT STDMETHODCALLTYPE GetLastWriteTime(UINT64 *t) override { *t = 0; return E_NOTIMPL; }
    };
    struct Loader : Own<IDWriteFontFileLoader> {
        std::vector<BYTE> &b;
        Loader(std::vector<BYTE> &b) : b(b) {}
        HRESULT STDMETHODCALLTYPE CreateStreamFromKey(const void *key, UINT32 size, IDWriteFontFileStream **out) override { if (size != 4 || *(const UINT32 *)key != 42) return E_INVALIDARG; *out = new Stream(b); return S_OK; }
    } *files_of = new Loader(bytes);
    struct Files : Own<IDWriteFontFileEnumerator> {
        IDWriteFactory *f; IDWriteFontFileLoader *l; int at = -1;
        HRESULT STDMETHODCALLTYPE MoveNext(BOOL *has) override { *has = ++at < 1; return S_OK; }
        HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile **out) override { UINT32 key = 42; return f->CreateCustomFontFileReference(&key, 4, l, out); }
    };
    struct Collection : Own<IDWriteFontCollectionLoader> {
        IDWriteFontFileLoader *l;
        HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(IDWriteFactory *f, const void *key, UINT32 size, IDWriteFontFileEnumerator **out) override { if (size != 3 || memcmp(key, "key", 3)) return E_INVALIDARG; auto *e = new Files; e->f = f; e->l = l; *out = e; return S_OK; }
    } *collections = new Collection;
    collections->l = files_of;
    IDWriteFontCollection *c;
    IS(f->CreateCustomFontCollection(collections, "key", 3, &c), E_INVALIDARG);
    OK(f->RegisterFontFileLoader(files_of));
    OK(f->RegisterFontCollectionLoader(collections));
    OK(f->CreateCustomFontCollection(collections, "key", 3, &c));
    CHECK(c->GetFontFamilyCount() == 1);
    IDWriteTextFormat *format; IDWriteTextLayout *layout; DWRITE_TEXT_METRICS tm;
    OK(f->CreateTextFormat(L"Arial", c, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 2048, L"", &format));
    OK(f->CreateTextLayout(L"HW", 2, format, 1e6, 1e6, &layout));
    OK(layout->GetMetrics(&tm));
    NEAR(tm.width, 1479 + 1933, 0.5);
    GONE(layout); GONE(format); GONE(c);
    OK(f->UnregisterFontCollectionLoader(collections));
    OK(f->UnregisterFontFileLoader(files_of));
    IS(f->UnregisterFontFileLoader(files_of), E_INVALIDARG);
    CHECK(collections->Release() == 0);
    CHECK(count(files_of) == 1);
    files_of->Release();
    GONE(f);
}

// What a layout draws, one line of text for each call.
struct Recorder : Own<IDWriteTextRenderer> {
    struct Run { float x, y, width; std::wstring text; UINT32 glyphs, level; IUnknown *effect; float em; std::vector<UINT16> map; };
    std::vector<Run> runs;
    struct Bar { float x, y, width, thick, offset; bool strike; };
    std::vector<Bar> bars;
    struct Box { float x, y; IDWriteInlineObject *o; };
    std::vector<Box> boxes;
    BOOL loose = TRUE;
    HRESULT stop = S_OK;
    bool also(REFIID i) override { return i == __uuidof(IDWritePixelSnapping); }
    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void *c, BOOL *d) override { if (c != this) fail("the context", __LINE__, 0); *d = loose; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void *, DWRITE_MATRIX *m) override { *m = { 1, 0, 0, 1, 0, 0 }; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void *, FLOAT *p) override { *p = 1; return S_OK; }
    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void *, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN *r, const DWRITE_GLYPH_RUN_DESCRIPTION *d, IUnknown *e) override {
        Run n{ x, y, 0, std::wstring(d->string, d->stringLength), r->glyphCount, r->bidiLevel, e, r->fontEmSize, { d->clusterMap, d->clusterMap + d->stringLength } };
        for (UINT32 i = 0; i < r->glyphCount; i++) n.width += r->glyphAdvances[i];
        runs.push_back(n);
        return stop;
    }
    HRESULT STDMETHODCALLTYPE DrawUnderline(void *, FLOAT x, FLOAT y, const DWRITE_UNDERLINE *u, IUnknown *) override { bars.push_back({ x, y, u->width, u->thickness, u->offset, false }); return S_OK; }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void *, FLOAT x, FLOAT y, const DWRITE_STRIKETHROUGH *u, IUnknown *) override { bars.push_back({ x, y, u->width, u->thickness, u->offset, true }); return S_OK; }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void *c, FLOAT x, FLOAT y, IDWriteInlineObject *o, BOOL s, BOOL l, IUnknown *e) override { boxes.push_back({ x, y, o }); return o->Draw(c, this, x, y, s, l, e); }
};
struct Object : Own<IDWriteInlineObject> {
    int drawn = 0;
    HRESULT STDMETHODCALLTYPE Draw(void *, IDWriteTextRenderer *, FLOAT, FLOAT, BOOL, BOOL, IUnknown *) override { drawn++; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetMetrics(DWRITE_INLINE_OBJECT_METRICS *m) override { *m = { 50, 40, 30, FALSE }; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetOverhangMetrics(DWRITE_OVERHANG_METRICS *m) override { *m = {}; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetBreakConditions(DWRITE_BREAK_CONDITION *a, DWRITE_BREAK_CONDITION *b) override { *a = *b = DWRITE_BREAK_CONDITION_NEUTRAL; return S_OK; }
};

static void layouts() {
    IDWriteFactory *f = factory();
    IDWriteTextFormat *format;
    IS(f->CreateTextFormat(L"Arial", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 0, L"en-us", &format), E_INVALIDARG);
    OK(f->CreateTextFormat(L"Arial", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 20.48f, L"en-US", &format));
    CHECK(format->GetFontSize() == 20.48f && format->GetFontFamilyNameLength() == 5 && format->GetWordWrapping() == DWRITE_WORD_WRAPPING_WRAP);
    NEAR(format->GetIncrementalTabStop(), 4 * 20.48, 0.01);
    // A unit of Arial is a hundredth of a DIP at this size.
    IDWriteTextLayout *l; DWRITE_TEXT_METRICS m; UINT32 n;
    OK(f->CreateTextLayout(L"HW i ", 5, format, 1000, 500, &l));
    OK(l->GetMetrics(&m));
    NEAR(m.width, 14.79 + 19.33 + 5.69 + 4.55, 0.02);
    NEAR(m.widthIncludingTrailingWhitespace, m.width + 5.69, 0.02);
    NEAR(m.height, 23.55, 0.01);
    CHECK(m.lineCount == 1 && m.left == 0 && m.top == 0 && m.layoutWidth == 1000 && m.maxBidiReorderingDepth == 1);
    DWRITE_LINE_METRICS lines[8]; DWRITE_CLUSTER_METRICS k[64];
    OK(l->GetLineMetrics(lines, 8, &n));
    CHECK(n == 1 && lines[0].length == 5 && lines[0].trailingWhitespaceLength == 1 && !lines[0].newlineLength && !lines[0].isTrimmed);
    NEAR(lines[0].baseline, 18.54, 0.01);
    OK(l->GetClusterMetrics(k, 64, &n));
    CHECK(n == 5 && k[2].isWhitespace && k[2].canWrapLineAfter && !k[0].canWrapLineAfter && k[0].length == 1);
    IS(l->GetClusterMetrics(k, 2, &n), E_NOT_SUFFICIENT_BUFFER);
    CHECK(n == 5);
    // Hits.
    BOOL trailing, inside; DWRITE_HIT_TEST_METRICS h; float x, y;
    OK(l->HitTestPoint(20, 5, &trailing, &inside, &h));
    CHECK(h.textPosition == 1 && h.length == 1 && !trailing && inside && h.isText);
    NEAR(h.left, 14.79, 0.01); NEAR(h.width, 19.33, 0.01); NEAR(h.height, 23.55, 0.01);
    OK(l->HitTestPoint(30, 5, &trailing, &inside, &h));
    CHECK(h.textPosition == 1 && trailing);
    OK(l->HitTestPoint(900, 400, &trailing, &inside, &h));
    CHECK(h.textPosition == 4 && trailing && !inside);
    OK(l->HitTestTextPosition(1, FALSE, &x, &y, &h));
    NEAR(x, 14.79, 0.01);
    OK(l->HitTestTextPosition(1, TRUE, &x, &y, &h));
    NEAR(x, 34.12, 0.01);
    OK(l->HitTestTextPosition(5, FALSE, &x, &y, &h));
    NEAR(x, m.widthIncludingTrailingWhitespace, 0.01);
    CHECK(h.textPosition == 5 && h.length == 0);
    DWRITE_HIT_TEST_METRICS range[4];
    OK(l->HitTestTextRange(1, 3, 100, 10, range, 4, &n));
    CHECK(n == 1 && range[0].textPosition == 1 && range[0].length == 3);
    NEAR(range[0].left, 114.79, 0.01); NEAR(range[0].top, 10, 0.01);
    // Alignment.
    OK(l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING));
    OK(l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_FAR));
    OK(l->GetMetrics(&m));
    NEAR(m.left, 1000 - m.width, 0.01); NEAR(m.top, 500 - m.height, 0.01);
    OK(l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER));
    OK(l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
    OK(l->GetMetrics(&m));
    NEAR(m.left, 500 - m.width / 2, 0.01); NEAR(m.top, 250 - m.height / 2, 0.01);
    GONE(l);

    // Lines.
    const wchar_t *words = L"The quick brown fox jumps\r\nover the lazy dog\n";
    UINT32 length = (UINT32)wcslen(words);
    OK(f->CreateTextLayout(words, length, format, 120, 500, &l));
    OK(l->GetMetrics(&m));
    OK(l->GetLineMetrics(lines, 8, &n));
    CHECK(m.lineCount == n && n == 6);
    UINT32 sum = 0;
    for (UINT32 i = 0; i < n; i++) sum += lines[i].length;
    CHECK(sum == length && m.width <= 120);
    CHECK(lines[0].length == 10 && lines[0].trailingWhitespaceLength == 1);          // The quick
    CHECK(lines[2].newlineLength == 2 && lines[2].trailingWhitespaceLength == 2);
    CHECK(lines[5].length == 0);                        // the empty one after the last end of a line
    NEAR(m.height, 6 * 23.55, 0.05);
    float least;
    OK(l->DetermineMinWidth(&least));
    CHECK(least > 40 && least < 70);
    OK(l->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
    OK(l->GetMetrics(&m));
    CHECK(m.lineCount == 3 && m.width > 200);
    OK(l->HitTestTextPosition(27, FALSE, &x, &y, &h));
    NEAR(x, 0, 0.01); NEAR(y, 23.55, 0.01);
    OK(l->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, 40, 32));
    OK(l->GetLineMetrics(lines, 8, &n));
    CHECK(lines[1].height == 40 && lines[1].baseline == 32);
    GONE(l);
    OK(f->CreateTextLayout(L"", 0, format, 100, 100, &l));
    OK(l->GetMetrics(&m));
    CHECK(m.lineCount == 1 && m.width == 0);
    NEAR(m.height, 23.55, 0.01);
    GONE(l);
    OK(f->CreateTextLayout(L"WWWWWWWW", 8, format, 50, 100, &l));     // a word that is too long is cut
    OK(l->GetMetrics(&m));
    CHECK(m.lineCount == 4);
    OK(l->SetWordWrapping(DWRITE_WORD_WRAPPING_WHOLE_WORD));
    OK(l->GetMetrics(&m));
    CHECK(m.lineCount == 1);
    GONE(l);
    OK(f->CreateTextLayout(L"a\tb", 3, format, 500, 100, &l));
    OK(l->HitTestTextPosition(2, FALSE, &x, &y, &h));
    NEAR(x, 81.92, 0.02);
    GONE(l);

    // Ranges, and what is drawn.
    OK(f->CreateTextLayout(L"one two three", 13, format, 1000, 100, &l));
    OK(l->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, { 4, 3 }));
    OK(l->SetUnderline(TRUE, { 0, 3 }));
    OK(l->SetStrikethrough(TRUE, { 8, 5 }));
    IUnknown *mark = new Own<IUnknown>;
    OK(l->SetDrawingEffect(mark, { 8, 100 }));
    CHECK(count(mark) > 1);
    DWRITE_TEXT_RANGE r; DWRITE_FONT_WEIGHT weight;
    OK(l->GetFontWeight(5, &weight, &r));
    CHECK(weight == DWRITE_FONT_WEIGHT_BOLD && r.startPosition == 4 && r.length == 3);
    OK(l->GetFontWeight(8, &weight, &r));
    CHECK(weight == DWRITE_FONT_WEIGHT_NORMAL && r.startPosition == 7);
    IUnknown *effect;
    OK(l->GetDrawingEffect(9, &effect, &r));
    CHECK(effect == mark && r.startPosition == 8);
    effect->Release();
    auto *pen = new Recorder;
    OK(l->Draw(pen, pen, 10, 20));
    std::wstring all;
    for (auto &one : pen->runs) all += one.text;
    CHECK(all == L"one two three" && pen->runs.size() >= 3);
    NEAR(pen->runs[0].x, 10, 0.001); NEAR(pen->runs[0].y, 20 + 18.54, 0.01);
    CHECK(pen->runs.back().effect == mark && !pen->runs[0].effect);
    CHECK(pen->bars.size() == 2 && !pen->bars[0].strike && pen->bars[1].strike);
    if (pen->bars.size() == 2) { NEAR(pen->bars[0].offset, 2.17, 0.01); NEAR(pen->bars[0].thick, 1.5, 0.01); NEAR(pen->bars[1].offset, -5.3, 0.01); }
    pen->runs.clear();
    pen->loose = FALSE;                                 // to whole pixels
    OK(l->Draw(pen, pen, 10, 20));
    NEAR(pen->runs[0].y, 39, 0.001);
    pen->stop = E_ABORT;
    IS(l->Draw(pen, pen, 10, 20), E_ABORT);
    pen->stop = S_OK;
    GONE(l);
    CHECK(count(mark) == 1);
    GONE(mark);

    // An object in the text, and the sign at the end of a line that is cut.
    auto *box = new Object;
    OK(f->CreateTextLayout(L"ab#cd", 5, format, 1000, 100, &l));
    OK(l->SetInlineObject(box, { 2, 1 }));
    OK(l->GetLineMetrics(lines, 8, &n));
    NEAR(lines[0].baseline, 30, 0.01); NEAR(lines[0].height, 40, 0.01);
    OK(l->GetClusterMetrics(k, 64, &n));
    CHECK(n == 5 && k[2].width == 50);
    pen->runs.clear(); pen->boxes.clear(); pen->loose = TRUE;
    OK(l->Draw(pen, pen, 0, 0));
    CHECK(pen->boxes.size() == 1 && box->drawn == 1);
    NEAR(pen->boxes[0].x, 22.78, 0.01); NEAR(pen->boxes[0].y, 0, 0.01);
    GONE(l);
    CHECK(count(box) == 1);
    box->Release();
    IDWriteInlineObject *sign; DWRITE_INLINE_OBJECT_METRICS im;
    OK(f->CreateEllipsisTrimmingSign(format, &sign));
    OK(sign->GetMetrics(&im));
    NEAR(im.width, 20.48, 0.01);
    OK(f->CreateTextLayout(L"abcdefghijklmnopqrstuvwxyz", 26, format, 100, 100, &l));
    OK(l->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
    DWRITE_TRIMMING trim = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    OK(l->SetTrimming(&trim, sign));
    OK(l->GetMetrics(&m));
    CHECK(m.width <= 100 && m.width > 85);
    OK(l->GetLineMetrics(lines, 8, &n));
    CHECK(lines[0].isTrimmed && lines[0].length == 26);
    pen->runs.clear(); pen->boxes.clear();
    OK(l->Draw(pen, pen, 0, 0));
    CHECK(pen->boxes.size() == 1 && pen->runs.back().text == L"\x2026");
    GONE(l); GONE(sign);

    // Kerning, a ligature's cluster, spaces between letters.
    OK(f->CreateTextLayout(L"AVAV", 4, format, 1000, 100, &l));
    OK(l->GetMetrics(&m));
    IDWriteTextLayout1 *l1;
    OK(l->QueryInterface(__uuidof(IDWriteTextLayout1), (void **)&l1));
    float kerned = m.width;
    OK(l1->SetPairKerning(FALSE, { 0, 4 }));
    OK(l->GetMetrics(&m));
    NEAR(m.width, 4 * 13.66, 0.02);
    CHECK(m.width - kerned > 3);
    OK(l1->SetCharacterSpacing(1, 2, 0, { 0, 4 }));
    OK(l->GetMetrics(&m));
    NEAR(m.width, 4 * 16.66, 0.02);
    drop(l1); GONE(l);

    // Right to left: the first letter is at the right.
    OK(f->CreateTextLayout(L"abc \x05D0\x05D1\x05D2 def", 11, format, 1000, 100, &l));
    float first, last;
    OK(l->HitTestTextPosition(4, FALSE, &first, &y, &h));
    CHECK(h.bidiLevel == 1);
    OK(l->HitTestTextPosition(6, FALSE, &last, &y, &h));
    CHECK(first > last);
    OK(l->GetMetrics(&m));
    CHECK(m.maxBidiReorderingDepth == 2);
    OK(l->HitTestTextRange(2, 4, 0, 0, range, 4, &n));
    CHECK(n == 2);
    pen->runs.clear();
    OK(l->Draw(pen, pen, 0, 0));
    for (auto &one : pen->runs) if (one.level & 1) { NEAR(one.x, first, 0.01); CHECK(one.text == L"\x05D0\x05D1\x05D2" && one.map[0] == 0 && one.map[2] == 2); }
    OK(l->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT));
    OK(l->GetMetrics(&m));
    NEAR(m.left + m.width, 1000, 0.01);
    GONE(l);
    // Another font where the first hasn't the character.
    OK(f->CreateTextLayout(L"a\x6F22\xD83D\xDE00", 4, format, 1000, 100, &l));
    OK(l->GetClusterMetrics(k, 64, &n));
    CHECK(n == 3 && k[2].length == 2);
    NEAR(k[1].width, 20.48, 0.6);
    pen->runs.clear();
    OK(l->Draw(pen, pen, 0, 0));
    CHECK(pen->runs.size() == 3);
    GONE(l);
    CHECK(count(pen) == 1);
    pen->Release();
    GONE(format);
    GONE(f);
}

struct Text : Own<IDWriteTextAnalysisSource> {
    std::wstring t; const wchar_t *locale = L"en-us"; DWRITE_READING_DIRECTION way = DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
    HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 at, const WCHAR **s, UINT32 *n) override { *s = at < t.size() ? &t[at] : nullptr; *n = at < t.size() ? std::min<UINT32>(5, (UINT32)t.size() - at) : 0; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 at, const WCHAR **s, UINT32 *n) override { *s = at ? &t[0] : nullptr; *n = at; return S_OK; }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override { return way; }
    HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32 at, UINT32 *n, const WCHAR **l) override { *n = (UINT32)t.size() - at; *l = locale; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32 at, UINT32 *n, IDWriteNumberSubstitution **s) override { *n = (UINT32)t.size() - at; *s = nullptr; return S_OK; }
};
struct Findings : Own<IDWriteTextAnalysisSink> {
    std::vector<DWRITE_SCRIPT_ANALYSIS> scripts; std::vector<int> levels; std::vector<DWRITE_LINE_BREAKPOINT> breaks;
    Findings(size_t n) : scripts(n), levels(n, -1), breaks(n) {}
    HRESULT STDMETHODCALLTYPE SetScriptAnalysis(UINT32 at, UINT32 n, const DWRITE_SCRIPT_ANALYSIS *a) override { while (n--) scripts[at++] = *a; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetLineBreakpoints(UINT32 at, UINT32 n, const DWRITE_LINE_BREAKPOINT *b) override { while (n--) breaks[at++] = *b++; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetBidiLevel(UINT32 at, UINT32 n, UINT8, UINT8 l) override { while (n--) levels[at++] = l; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetNumberSubstitution(UINT32, UINT32, IDWriteNumberSubstitution *) override { return S_OK; }
};
static std::string levels_of(IDWriteTextAnalyzer *a, const wchar_t *t, bool left = false) {
    Text *s = new Text; s->t = t; if (left) s->way = DWRITE_READING_DIRECTION_RIGHT_TO_LEFT;
    Findings *r = new Findings(s->t.size());
    a->AnalyzeBidi(s, 0, (UINT32)s->t.size(), r);
    std::string out;
    for (int l : r->levels) out += (char)('0' + l);
    s->Release(); r->Release();
    return out;
}

static void analyzer() {
    IDWriteFactory *f = factory();
    IDWriteTextAnalyzer *a;
    OK(f->CreateTextAnalyzer(&a));
    Text *s = new Text; s->t = L"Hello, \x043C\x0438\x0440! \x05D0\x05D1 \x6F22\x5B57";
    UINT32 n = (UINT32)s->t.size();
    Findings *r = new Findings(n);
    OK(a->AnalyzeScript(s, 0, n, r));
    IDWriteTextAnalyzer1 *a1;
    OK(a->QueryInterface(__uuidof(IDWriteTextAnalyzer1), (void **)&a1));
    auto script = [&](UINT32 i) { DWRITE_SCRIPT_PROPERTIES p = {}; a1->GetScriptProperties(r->scripts[i], &p); return std::string((const char *)&p.isoScriptCode, 4); };
    CHECK(script(0) == "Latn" && script(5) == "Latn" && script(7) == "Cyrl" && script(12) == "Hebr" && script(15) == "Hani");
    OK(a->AnalyzeLineBreakpoints(s, 0, n, r));
    CHECK(r->breaks[6].breakConditionAfter == DWRITE_BREAK_CONDITION_CAN_BREAK && r->breaks[6].isWhitespace && r->breaks[7].breakConditionBefore == DWRITE_BREAK_CONDITION_CAN_BREAK);
    CHECK(r->breaks[0].breakConditionAfter == DWRITE_BREAK_CONDITION_MAY_NOT_BREAK && r->breaks[15].breakConditionAfter == DWRITE_BREAK_CONDITION_CAN_BREAK);
    s->Release(); r->Release();
    // The bidirectional algorithm: numbers, brackets and explicit marks.
    CHECK(levels_of(a, L"abc") == "000");
    CHECK(levels_of(a, L"abc", true) == "222");
    CHECK(levels_of(a, L"a \x05D0 1 \x05D1 b") == "001121100");
    CHECK(levels_of(a, L"\x05D0 1", true) == "112");
    CHECK(levels_of(a, L"\x0627" L"12,3") == "12222");
    CHECK(levels_of(a, L"\x05D0(b)\x05D1", true) == "11211");
    CHECK(levels_of(a, L"a\x202E" L"bc\x202C" L"d") == "001110" || levels_of(a, L"a\x202E" L"bc\x202C" L"d") == "011110");
    CHECK(levels_of(a, L"a\x2067\x05D0 b\x2069" L"c") == "0011200");
    CHECK(levels_of(a, L"\x05D0\n1") == "100");
    CHECK(levels_of(a, L"\x05D0  \t") == "1000");

    IDWriteFontFace *face = face_of(f, L"Arial");
    const wchar_t *t = L"AVe\x0301 fi";
    UINT32 length = (UINT32)wcslen(t), got;
    UINT16 map[32], glyphs[32]; DWRITE_SHAPING_TEXT_PROPERTIES tp[32]; DWRITE_SHAPING_GLYPH_PROPERTIES gp[32]; float advances[32]; DWRITE_GLYPH_OFFSET offsets[32];
    DWRITE_SCRIPT_ANALYSIS latin = { 2, DWRITE_SCRIPT_SHAPES_DEFAULT };
    IS(a->GetGlyphs(t, length, face, FALSE, FALSE, &latin, L"en-us", nullptr, nullptr, nullptr, 0, 2, map, tp, glyphs, gp, &got), E_NOT_SUFFICIENT_BUFFER);
    OK(a->GetGlyphs(t, length, face, FALSE, FALSE, &latin, L"en-us", nullptr, nullptr, nullptr, 0, 32, map, tp, glyphs, gp, &got));
    CHECK(got >= 6 && got <= 7 && glyphs[0] == 36 && map[0] == 0 && map[1] == 1 && map[2] == 2 && map[3] == 2 && gp[0].isClusterStart);
    OK(a->GetGlyphPlacements(t, map, tp, length, glyphs, gp, got, face, 2048, FALSE, FALSE, &latin, L"en-us", nullptr, nullptr, 0, advances, offsets));
    NEAR(advances[0], 1366 - 152, 1);
    NEAR(advances[1], 1366, 120);
    // Without kerning.
    DWRITE_FONT_FEATURE none = { DWRITE_FONT_FEATURE_TAG_KERNING, 0 };
    DWRITE_TYPOGRAPHIC_FEATURES set = { &none, 1 };
    const DWRITE_TYPOGRAPHIC_FEATURES *sets[] = { &set };
    OK(a->GetGlyphPlacements(t, map, tp, length, glyphs, gp, got, face, 2048, FALSE, FALSE, &latin, L"en-us", sets, &length, 1, advances, offsets));
    NEAR(advances[0], 1366, 1);
    // Arabic letters join, and go to the left in the order of the text.
    t = L"\x0633\x0644\x0627\x0645";
    length = 4;
    OK(a->GetGlyphs(t, length, face, FALSE, TRUE, &latin, L"ar", nullptr, nullptr, nullptr, 0, 32, map, tp, glyphs, gp, &got));
    CHECK(got == 3 && map[0] == 0 && map[1] == 1 && map[2] == 1 && map[3] == 2);
    UINT32 codes[] = { 0x633, 0x645 };
    UINT16 plain[2];
    OK(face->GetGlyphIndices(codes, 2, plain));
    CHECK(glyphs[0] != plain[0]);
    // What the font hasn't is its box.
    OK(a->GetGlyphs(L"\x6F22", 1, face, FALSE, FALSE, &latin, L"en-us", nullptr, nullptr, nullptr, 0, 32, map, tp, glyphs, gp, &got));
    CHECK(got == 1 && glyphs[0] == 0);
    IDWriteNumberSubstitution *digits;
    OK(f->CreateNumberSubstitution(DWRITE_NUMBER_SUBSTITUTION_METHOD_NATIONAL, L"ar-EG", TRUE, &digits));
    OK(a->GetGlyphs(L"5", 1, face, FALSE, FALSE, &latin, L"ar-eg", digits, nullptr, nullptr, 0, 32, map, tp, glyphs, gp, &got));
    codes[0] = 0x665;
    OK(face->GetGlyphIndices(codes, 1, plain));
    CHECK(glyphs[0] == plain[0]);
    GONE(digits);
    BOOL simple; UINT32 read;
    OK(a1->GetTextComplexity(L"abc \x0633", 5, face, &simple, &read, glyphs));
    CHECK(simple && read == 4 && glyphs[0] == 68);
    drop(a1);

    // Fallback.
    IDWriteFactory2 *f2 = newer<IDWriteFactory2>(f);
    IDWriteFontFallback *fallback; IDWriteFont *font; float scale; UINT32 mapped;
    OK(f2->GetSystemFontFallback(&fallback));
    s = new Text; s->t = L"ab\x6F22\x5B57 c";
    OK(fallback->MapCharacters(s, 0, 6, nullptr, L"Arial", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, &mapped, &font, &scale));
    CHECK(mapped == 2 && font && scale == 1);
    IDWriteFontFamily *family; IDWriteLocalizedStrings *names;
    OK(font->GetFontFamily(&family)); OK(family->GetFamilyNames(&names));
    CHECK(string_of(names) == L"Arial");
    GONE(names); GONE(family); GONE(font);
    OK(fallback->MapCharacters(s, 2, 4, nullptr, L"Arial", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, &mapped, &font, &scale));
    BOOL has = FALSE;
    if (font) font->HasCharacter(0x6F22, &has);
    CHECK((mapped == 2 || mapped == 3) && has);
    GONE(font); GONE(fallback);
    IDWriteFontFallbackBuilder *builder;
    OK(f2->CreateFontFallbackBuilder(&builder));
    DWRITE_UNICODE_RANGE cjk = { 0x4E00, 0x9FFF };
    const wchar_t *with = L"MS Mincho";
    OK(builder->AddMapping(&cjk, 1, &with, 1, nullptr, nullptr, nullptr, 0.5f));
    OK(builder->CreateFontFallback(&fallback));
    OK(fallback->MapCharacters(s, 2, 2, nullptr, L"Arial", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, &mapped, &font, &scale));
    CHECK(mapped == 2 && scale == 0.5f && font);
    drop(font); GONE(fallback); GONE(builder);
    s->Release();
    f2->Release();
    GONE(face); GONE(a); GONE(f);
}

static void pixels() {
    IDWriteFactory *f = factory();
    IDWriteFontFace *face = face_of(f, L"Arial");
    UINT32 code = 'I';
    UINT16 g; FLOAT advance = 0; DWRITE_GLYPH_OFFSET offset = {};
    OK(face->GetGlyphIndices(&code, 1, &g));
    DWRITE_GLYPH_RUN run = { face, 100, 1, &g, &advance, &offset, FALSE, 0 };
    IDWriteGlyphRunAnalysis *a; RECT r;
    IS(f->CreateGlyphRunAnalysis(&run, 1, nullptr, DWRITE_RENDERING_MODE_OUTLINE, DWRITE_MEASURING_MODE_NATURAL, 0, 0, &a), E_INVALIDARG);
    // The bar of an I: from 191 to 385 of 2048 units, and 1466 high.
    OK(f->CreateGlyphRunAnalysis(&run, 1, nullptr, DWRITE_RENDERING_MODE_ALIASED, DWRITE_MEASURING_MODE_NATURAL, 0, 0, &a));
    OK(a->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &r));
    CHECK(r.left >= 8 && r.left <= 10 && r.right >= 18 && r.right <= 20 && r.top >= -73 && r.top <= -71 && r.bottom == 0);
    std::vector<BYTE> b((r.right - r.left) * (r.bottom - r.top));
    OK(a->CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1, &r, b.data(), (UINT32)b.size()));
    size_t on = std::count(b.begin(), b.end(), 255), off = std::count(b.begin(), b.end(), 0);
    CHECK(on + off == b.size());
    NEAR((double)on, 194.0 / 20.48 * 1466 / 20.48, 60);
    IS(a->CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1, &r, b.data(), 5), E_NOT_SUFFICIENT_BUFFER);
    OK(a->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &r));
    CHECK(IsRectEmpty(&r));
    GONE(a);
    DWRITE_MATRIX twice = { 2, 0, 0, 2, 0, 0 };
    OK(f->CreateGlyphRunAnalysis(&run, 1, &twice, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL, 5, 7, &a));
    OK(a->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &r));
    CHECK(r.left >= 27 && r.left <= 28 && r.top >= -131 && r.top <= -129 && r.bottom == 14);
    b.assign((r.right - r.left) * (r.bottom - r.top) * 3, 1);
    OK(a->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &r, b.data(), (UINT32)b.size()));
    double sum = 0;
    for (BYTE v : b) sum += v / 765.0;
    NEAR(sum, 4 * 194 / 20.48 * 1466 / 20.48, 20);
    GONE(a);
    IDWriteFactory2 *f2 = newer<IDWriteFactory2>(f);
    OK(f2->CreateGlyphRunAnalysis(&run, nullptr, DWRITE_RENDERING_MODE_NATURAL, DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DEFAULT, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, 0.5f, 0, &a));
    OK(a->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &r));
    CHECK(!IsRectEmpty(&r));
    IDWriteRenderingParams *p; float gamma, contrast, level;
    OK(f->CreateRenderingParams(&p));
    OK(a->GetAlphaBlendParams(p, &gamma, &contrast, &level));
    CHECK(gamma > 1 && gamma < 3);
    GONE(p); GONE(a);
    IS(f->CreateCustomRenderingParams(0, 0, 0, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE_DEFAULT, &p), E_INVALIDARG);
    OK(f->CreateCustomRenderingParams(2.2f, 0.25f, 0.5f, DWRITE_PIXEL_GEOMETRY_BGR, DWRITE_RENDERING_MODE_ALIASED, &p));
    CHECK(p->GetGamma() == 2.2f && p->GetEnhancedContrast() == 0.25f && p->GetClearTypeLevel() == 0.5f && p->GetPixelGeometry() == DWRITE_PIXEL_GEOMETRY_BGR && p->GetRenderingMode() == DWRITE_RENDERING_MODE_ALIASED);
    // Into a bitmap of GDI's.
    IDWriteGdiInterop *interop; IDWriteBitmapRenderTarget *target;
    OK(f->GetGdiInterop(&interop));
    HDC screen = GetDC(NULL);
    OK(interop->CreateBitmapRenderTarget(screen, 60, 100, &target));
    HDC dc = target->GetMemoryDC();
    RECT whole = { 0, 0, 60, 100 };
    FillRect(dc, &whole, (HBRUSH)GetStockObject(WHITE_BRUSH));
    OK(target->DrawGlyphRun(10, 90, DWRITE_MEASURING_MODE_NATURAL, &run, p, RGB(200, 0, 0), &r));
    CHECK(GetPixel(dc, 24, 50) == RGB(200, 0, 0) && GetPixel(dc, 40, 50) == RGB(255, 255, 255));
    GONE(target); GONE(p);
    LOGFONTW lf = {}; IDWriteFont *font; BOOL system;
    wcscpy(lf.lfFaceName, L"Segoe UI"); lf.lfWeight = 700; lf.lfItalic = TRUE;
    OK(interop->CreateFontFromLOGFONT(&lf, &font));
    CHECK(font->GetWeight() == 700 && font->GetStyle() != DWRITE_FONT_STYLE_NORMAL);
    LOGFONTW back;
    OK(interop->ConvertFontToLOGFONT(font, &back, &system));
    CHECK(!wcscmp(back.lfFaceName, L"Segoe UI") && back.lfWeight == 700 && back.lfItalic && system);
    GONE(font);
    wcscpy(lf.lfFaceName, L"No Such Family");
    IS(interop->CreateFontFromLOGFONT(&lf, &font), DWRITE_E_NOFONT);
    HFONT hf = CreateFontW(-20, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 0, 0, L"Arial");
    HGDIOBJ old = SelectObject(screen, hf);
    IDWriteFontFace *from;
    OK(interop->CreateFontFaceFromHdc(screen, &from));
    CHECK(from->GetGlyphCount() > 1000);
    GONE(from);
    SelectObject(screen, old); DeleteObject(hf); ReleaseDC(NULL, screen);
    GONE(interop);
    // Outlines.
    struct Sink : Own<ID2D1SimplifiedGeometrySink> {
        int figures = 0, points = 0; float left = 1e9, top = 1e9, right = -1e9, bottom = -1e9;
        void at(D2D1_POINT_2F p) { points++; left = std::min(left, p.x); right = std::max(right, p.x); top = std::min(top, p.y); bottom = std::max(bottom, p.y); }
        void STDMETHODCALLTYPE SetFillMode(D2D1_FILL_MODE) override {}
        void STDMETHODCALLTYPE SetSegmentFlags(D2D1_PATH_SEGMENT) override {}
        void STDMETHODCALLTYPE BeginFigure(D2D1_POINT_2F p, D2D1_FIGURE_BEGIN) override { figures++; at(p); }
        void STDMETHODCALLTYPE AddLines(const D2D1_POINT_2F *p, UINT32 n) override { while (n--) at(*p++); }
        void STDMETHODCALLTYPE AddBeziers(const D2D1_BEZIER_SEGMENT *b, UINT32 n) override { while (n--) at(b++->point3); }
        void STDMETHODCALLTYPE EndFigure(D2D1_FIGURE_END e) override { if (e != D2D1_FIGURE_END_CLOSED) fail("an open figure", __LINE__, 0); }
        HRESULT STDMETHODCALLTYPE Close() override { return S_OK; }
    } *sink = new Sink;
    OK(face->GetGlyphRunOutline(2048, &g, nullptr, nullptr, 1, FALSE, FALSE, (IDWriteGeometrySink *)sink));
    CHECK(sink->figures == 1 && sink->left == 191 && sink->right == 385 && sink->top == -1466 && sink->bottom == 0);
    sink->Release();
    // Emoji: a color font.
    IDWriteFontFace *emoji = face_of(f, L"Segoe UI Emoji"); IDWriteFontFace2 *e2;
    OK(emoji->QueryInterface(__uuidof(IDWriteFontFace2), (void **)&e2));
    CHECK(e2->IsColorFont());
    drop(e2);
    code = 0x1F600;
    OK(emoji->GetGlyphIndices(&code, 1, &g));
    CHECK(g != 0);
    run.fontFace = emoji;
    OK(f->CreateGlyphRunAnalysis(&run, 1, nullptr, DWRITE_RENDERING_MODE_NATURAL, DWRITE_MEASURING_MODE_NATURAL, 0, 0, &a));
    OK(a->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &r));
    CHECK(r.right - r.left > 60);
    GONE(a);
    IDWriteFactory4 *f4 = newer<IDWriteFactory4>(f); IDWriteFontFace4 *e4;
    OK(emoji->QueryInterface(__uuidof(IDWriteFontFace4), (void **)&e4));
    DWRITE_GLYPH_IMAGE_DATA image; void *context;
    OK(e4->GetGlyphImageData(g, 64, DWRITE_GLYPH_IMAGE_FORMATS_PNG, &image, &context));
    CHECK(image.imageDataSize > 100 && !memcmp(image.imageData, "\x89PNG", 4) && image.pixelSize.width > 20);
    e4->ReleaseGlyphImageData(context);
    drop(e4); f4->Release();
    GONE(emoji); drop(f2); GONE(face); GONE(f);
}

int main(int argc, char **argv) {
    static const Named list[] = { { "collection", collection }, { "faces", faces }, { "layouts", layouts }, { "analyzer", analyzer }, { "pixels", pixels } };
    return run_named(list, argc, argv);
}
