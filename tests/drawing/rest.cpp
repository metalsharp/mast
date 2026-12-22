// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the other programs leave out: methods that keep and tell a value, later versions of interfaces, and those that
// answer an error because Mast hasn't got what they are about.
#include "test.hpp"
#include <d2d1_3.h>
#include <d2d1effects_2.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <shlwapi.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define PP(x) reinterpret_cast<void **>(&(x))
#define AS(from, I, to) OK((from)->QueryInterface(__uuidof(I), PP(to)))

static IDWriteFactory5 *dw;
static IDWriteFactory *dw0;                                       // the same: a later version hides what earlier ones have
static IDWriteFactory3 *dw3;
static IDWriteFactory4 *dw4;
static ID2D1Factory1 *factory;
static IWICImagingFactory2 *wic;

static void format() {
    IDWriteTextFormat *f0;
    IDWriteTextFormat2 *f;
    IDWriteFontCollection *all, *c;
    OK(dw0->GetSystemFontCollection(&all, FALSE));
    OK(dw->CreateTextFormat(L"Arial", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_ITALIC, DWRITE_FONT_STRETCH_NORMAL, 20, L"de-de", &f0));
    AS(f0, IDWriteTextFormat2, f);
    WCHAR t[40];
    CHECK(f->GetFontFamilyNameLength() == 5 && f->GetFontWeight() == DWRITE_FONT_WEIGHT_BOLD && f->GetFontStyle() == DWRITE_FONT_STYLE_ITALIC && f->GetFontStretch() == DWRITE_FONT_STRETCH_NORMAL && f->GetFontSize() == 20 && f->GetLocaleNameLength() == 5);
    OK(f->GetFontFamilyName(t, 40)); CHECK(!wcscmp(t, L"Arial"));
    OK(f->GetLocaleName(t, 40)); CHECK(!wcscmp(t, L"de-de"));
    IS(f->GetFontFamilyName(t, 5), HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER));
    OK(f->GetFontCollection(&c)); CHECK(c != NULL); c->Release();
    CHECK(f->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_LEADING && f->GetParagraphAlignment() == DWRITE_PARAGRAPH_ALIGNMENT_NEAR && f->GetReadingDirection() == DWRITE_READING_DIRECTION_LEFT_TO_RIGHT && f->GetFlowDirection() == DWRITE_FLOW_DIRECTION_TOP_TO_BOTTOM && f->GetWordWrapping() == DWRITE_WORD_WRAPPING_WRAP);
    OK(f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_JUSTIFIED)); OK(f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_FAR)); OK(f->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT));
    CHECK(f->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_JUSTIFIED && f->GetParagraphAlignment() == DWRITE_PARAGRAPH_ALIGNMENT_FAR && f->GetReadingDirection() == DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    IS(f->SetTextAlignment((DWRITE_TEXT_ALIGNMENT)9), E_INVALIDARG); IS(f->SetFlowDirection((DWRITE_FLOW_DIRECTION)9), E_INVALIDARG);
    OK(f->SetFlowDirection(DWRITE_FLOW_DIRECTION_TOP_TO_BOTTOM));
    CHECK(f->GetIncrementalTabStop() == 80);
    OK(f->SetIncrementalTabStop(33)); CHECK(f->GetIncrementalTabStop() == 33);
    IS(f->SetIncrementalTabStop(0), E_INVALIDARG);
    IDWriteInlineObject *sign, *back;
    DWRITE_TRIMMING tr = { DWRITE_TRIMMING_GRANULARITY_WORD, '/', 1 }, got = {};
    OK(dw->CreateEllipsisTrimmingSign(f, &sign)); OK(f->SetTrimming(&tr, sign)); OK(f->GetTrimming(&got, &back));
    CHECK(back == sign && got.granularity == tr.granularity && got.delimiter == '/' && got.delimiterCount == 1);
    back->Release(); OK(f->SetTrimming(&got, NULL)); GONE(sign);
    DWRITE_LINE_SPACING_METHOD m; float h, b;
    OK(f0->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, 30, 24));
    OK(f0->GetLineSpacing(&m, &h, &b)); CHECK(m == DWRITE_LINE_SPACING_METHOD_UNIFORM && h == 30 && b == 24);
    DWRITE_LINE_SPACING ls = { DWRITE_LINE_SPACING_METHOD_PROPORTIONAL, 1.5f, 1, 0.25f, DWRITE_FONT_LINE_GAP_USAGE_ENABLED }, lg = {};
    OK(f->SetLineSpacing(&ls)); OK(f->GetLineSpacing(&lg)); CHECK(lg.method == ls.method && lg.height == 1.5f && lg.leadingBefore == 0.25f && lg.fontLineGapUsage == ls.fontLineGapUsage);
    CHECK(f->GetVerticalGlyphOrientation() == DWRITE_VERTICAL_GLYPH_ORIENTATION_DEFAULT && f->GetLastLineWrapping() && f->GetOpticalAlignment() == DWRITE_OPTICAL_ALIGNMENT_NONE);
    OK(f->SetVerticalGlyphOrientation(DWRITE_VERTICAL_GLYPH_ORIENTATION_STACKED)); OK(f->SetLastLineWrapping(FALSE)); OK(f->SetOpticalAlignment(DWRITE_OPTICAL_ALIGNMENT_NO_SIDE_BEARINGS));
    CHECK(f->GetVerticalGlyphOrientation() == DWRITE_VERTICAL_GLYPH_ORIENTATION_STACKED && !f->GetLastLineWrapping() && f->GetOpticalAlignment() == DWRITE_OPTICAL_ALIGNMENT_NO_SIDE_BEARINGS);
    IDWriteFontFallback *fb, *fg;
    OK(f->GetFontFallback(&fg)); CHECK(fg == NULL);
    OK(dw->GetSystemFontFallback(&fb)); OK(f->SetFontFallback(fb)); OK(f->GetFontFallback(&fg)); CHECK(fg == fb); fg->Release(); OK(f->SetFontFallback(NULL)); fb->Release();
    IDWriteFactory6 *d6; IDWriteTextFormat3 *f3;
    AS(dw, IDWriteFactory6, d6);
    DWRITE_FONT_AXIS_VALUE ax[] = { { DWRITE_FONT_AXIS_TAG_WEIGHT, 700 }, { DWRITE_FONT_AXIS_TAG_WIDTH, 100 } }, ag[2] = {};
    OK(d6->CreateTextFormat(L"Arial", NULL, ax, 2, 12, L"", &f3));
    CHECK(f3->GetFontAxisValueCount() == 2); OK(f3->GetFontAxisValues(ag, 2)); CHECK(ag[0].axisTag == DWRITE_FONT_AXIS_TAG_WEIGHT && ag[0].value == 700);
    OK(f3->SetAutomaticFontAxes(DWRITE_AUTOMATIC_FONT_AXES_OPTICAL_SIZE)); CHECK(f3->GetAutomaticFontAxes() == DWRITE_AUTOMATIC_FONT_AXES_OPTICAL_SIZE);
    GONE(f3); d6->Release();
    f->Release(); GONE(f0); all->Release();
}

static void layout() {
    IDWriteTextFormat *f;
    IDWriteTextLayout *l0;
    IDWriteTextLayout3 *l;
    OK(dw->CreateTextFormat(L"Arial", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 20, L"en-us", &f));
    OK(dw->CreateTextLayout(L"some words of text", 18, f, 300, 100, &l0));
    AS(l0, IDWriteTextLayout3, l);
    CHECK(l->GetMaxWidth() == 300 && l->GetMaxHeight() == 100);
    OK(l->SetMaxWidth(60)); OK(l->SetMaxHeight(200)); CHECK(l->GetMaxWidth() == 60 && l->GetMaxHeight() == 200); IS(l->SetMaxWidth(-1), E_INVALIDARG);
    DWRITE_TEXT_METRICS tm; OK(l0->GetMetrics(&tm)); CHECK(tm.lineCount > 2);
    OK(l->SetMaxWidth(400));
    DWRITE_TEXT_RANGE r = { 5, 5 }, g;
    WCHAR t[60]; UINT32 n; float v; BOOL on; DWRITE_FONT_STYLE st; DWRITE_FONT_STRETCH sr; IDWriteFontCollection *c, *all;
    OK(dw0->GetSystemFontCollection(&all, FALSE));
    OK(l->SetFontCollection(all, r)); OK(l->GetFontCollection(6, &c, &g)); CHECK(c == all); c->Release();
    OK(l->SetFontFamilyName(L"Courier New", r)); OK(l->GetFontFamilyNameLength(6, &n, &g)); CHECK(n == 11 && g.startPosition == 5 && g.length == 5); OK(l->GetFontFamilyName(6, t, 60)); CHECK(!wcscmp(t, L"Courier New")); OK(l->GetFontFamilyName(1, t, 60)); CHECK(!wcscmp(t, L"Arial"));
    OK(l->SetFontStyle(DWRITE_FONT_STYLE_ITALIC, r)); OK(l->GetFontStyle(9, &st, NULL)); CHECK(st == DWRITE_FONT_STYLE_ITALIC); OK(l->GetFontStyle(10, &st, NULL)); CHECK(st == DWRITE_FONT_STYLE_NORMAL);
    OK(l->SetFontStretch(DWRITE_FONT_STRETCH_CONDENSED, r)); OK(l->GetFontStretch(5, &sr, &g)); CHECK(sr == DWRITE_FONT_STRETCH_CONDENSED);
    OK(l->SetFontSize(40, r)); OK(l->GetFontSize(5, &v, &g)); CHECK(v == 40); IS(l->SetFontSize(0, r), E_INVALIDARG);
    OK(l->SetUnderline(TRUE, r)); OK(l->GetUnderline(5, &on, &g)); CHECK(on); OK(l->GetUnderline(0, &on, &g)); CHECK(!on && g.length == 5);
    OK(l->SetStrikethrough(TRUE, r)); OK(l->GetStrikethrough(5, &on, &g)); CHECK(on);
    OK(l->SetLocaleName(L"fr-fr", r)); OK(l->GetLocaleNameLength(5, &n, &g)); CHECK(n == 5); OK(l->GetLocaleName(5, t, 60, NULL)); CHECK(!wcscmp(t, L"fr-fr"));
    IDWriteTypography *ty, *tg; DWRITE_FONT_FEATURE ff = { DWRITE_FONT_FEATURE_TAG_SMALL_CAPITALS, 1 }, fg;
    OK(dw->CreateTypography(&ty)); OK(ty->AddFontFeature(ff)); CHECK(ty->GetFontFeatureCount() == 1); OK(ty->GetFontFeature(0, &fg)); CHECK(fg.nameTag == ff.nameTag && fg.parameter == 1); IS(ty->GetFontFeature(1, &fg), E_INVALIDARG);
    OK(l->SetTypography(ty, r)); OK(l->GetTypography(5, &tg, &g)); CHECK(tg == ty && g.startPosition == 5); tg->Release(); OK(l->GetTypography(0, &tg, &g)); CHECK(tg == NULL);
    IDWriteInlineObject *io; OK(l->GetInlineObject(0, &io, &g)); CHECK(io == NULL);
    OK(l->SetPairKerning(TRUE, r)); OK(l->GetPairKerning(5, &on, &g)); CHECK(on);
    float a, b, w; DWRITE_TEXT_METRICS wide;
    OK(l0->GetMetrics(&tm)); OK(l->SetCharacterSpacing(2, 3, 0, r)); OK(l->GetCharacterSpacing(5, &a, &b, &w, &g)); CHECK(a == 2 && b == 3 && w == 0); OK(l0->GetMetrics(&wide)); NEAR(wide.width - tm.width, 25, 0.5);
    OK(l->InvalidateLayout());
    DWRITE_LINE_SPACING ls = { DWRITE_LINE_SPACING_METHOD_UNIFORM, 50, 40, 0, DWRITE_FONT_LINE_GAP_USAGE_DEFAULT }, lg; OK(l->SetLineSpacing(&ls)); OK(l->GetLineSpacing(&lg)); CHECK(lg.height == 50); OK(l0->GetMetrics(&tm)); NEAR(tm.height, 50, 0.01);
    ty->Release();
    l->Release(); GONE(l0);
    OK(dw->CreateGdiCompatibleTextLayout(L"some words", 10, f, 300, 100, 1, NULL, FALSE, &l0)); OK(l0->GetMetrics(&tm)); CHECK(tm.width > 50 && fabsf(tm.height - roundf(tm.height)) < 0.01f); GONE(l0);
    GONE(f); all->Release();
}

static void faces() {
    IDWriteFontCollection3 *c; IDWriteFontCollection *c0, *cb; IDWriteFontFamily *f0; IDWriteFontFamily2 *f; IDWriteFont *n0; IDWriteFont3 *n; IDWriteFontFace3 *x; IDWriteFontFace5 *x5; IDWriteFontFace *x0; UINT32 at; BOOL there;
    OK(dw0->GetSystemFontCollection(&c0, FALSE)); AS(c0, IDWriteFontCollection3, c);
    IDWriteFontSet *fs; IDWriteFontSet1 *fs1; IDWriteFontSet3 *fs3;
    OK(((IDWriteFontCollection1 *)c)->GetFontSet(&fs)); CHECK(fs->GetFontCount() > 50); AS(fs, IDWriteFontSet3, fs3); CHECK(c->GetFontFamilyModel() == DWRITE_FONT_FAMILY_MODEL_WEIGHT_STRETCH_STYLE);
    c->GetExpirationEvent(); fs3->GetExpirationEvent();
    OK(c0->FindFamilyName(L"Arial", &at, &there)); CHECK(there); OK(c0->GetFontFamily(at, &f0)); AS(f0, IDWriteFontFamily2, f);
    OK(f->GetFontCollection(&cb)); CHECK(cb == c0); cb->Release(); CHECK(f->GetFontLocality(0) == DWRITE_LOCALITY_LOCAL); OK(f->GetFontSet(&fs1)); CHECK(fs1->GetFontCount() >= 4);
    OK(f0->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &n0)); AS(n0, IDWriteFont3, n); CHECK(n->GetStretch() == DWRITE_FONT_STRETCH_NORMAL && n->Equals(n0));
    DWRITE_PANOSE pa; n->GetPanose(&pa); CHECK(pa.familyKind == DWRITE_PANOSE_FAMILY_TEXT_DISPLAY);
    OK(n->CreateFontFace(&x)); AS(x, IDWriteFontFace5, x5); OK(x->QueryInterface(__uuidof(IDWriteFontFace), PP(x0)));
    x->GetPanose(&pa); CHECK(pa.familyKind == DWRITE_PANOSE_FAMILY_TEXT_DISPLAY && x->GetStretch() == DWRITE_FONT_STRETCH_NORMAL);
    IDWriteRenderingParams *rp; IDWriteRenderingParams3 *rp3; DWRITE_RENDERING_MODE rm; DWRITE_RENDERING_MODE1 rm1; DWRITE_GRID_FIT_MODE gf;
    OK(dw->CreateRenderingParams(&rp)); AS(rp, IDWriteRenderingParams3, rp3); CHECK(rp3->GetGrayscaleEnhancedContrast() >= 0 && rp3->GetGridFitMode() == DWRITE_GRID_FIT_MODE_DEFAULT && rp3->GetRenderingMode1() == DWRITE_RENDERING_MODE1_DEFAULT);
    OK(x0->GetRecommendedRenderingMode(16, 1, DWRITE_MEASURING_MODE_NATURAL, rp, &rm)); CHECK(rm != DWRITE_RENDERING_MODE_DEFAULT); OK(x0->GetRecommendedRenderingMode(2000, 1, DWRITE_MEASURING_MODE_NATURAL, rp, &rm)); CHECK(rm == DWRITE_RENDERING_MODE_OUTLINE);
    OK(x->GetRecommendedRenderingMode(16, 96, 96, NULL, FALSE, DWRITE_OUTLINE_THRESHOLD_ANTIALIASED, DWRITE_MEASURING_MODE_NATURAL, rp, &rm1, &gf)); CHECK(rm1 != DWRITE_RENDERING_MODE1_DEFAULT && gf != DWRITE_GRID_FIT_MODE_DEFAULT);
    IDWriteRenderingParams *mp; OK(dw->CreateMonitorRenderingParams(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &mp)); CHECK(mp->GetGamma() > 1); GONE(mp);
    DWRITE_FONT_METRICS fm, gm; DWRITE_FONT_METRICS1 gm1; x0->GetMetrics(&fm); OK(x0->GetGdiCompatibleMetrics(16, 1, NULL, &gm)); CHECK(gm.designUnitsPerEm == fm.designUnitsPerEm); double px = gm.ascent * 16. / gm.designUnitsPerEm; NEAR(px, round(px), 0.01);
    OK(x->GetGdiCompatibleMetrics(16, 1, NULL, &gm1)); CHECK(gm1.ascent == gm.ascent && gm1.glyphBoxRight > gm1.glyphBoxLeft);
    UINT32 cp[] = { 'A', 'V', 'i' }; UINT16 id[3]; OK(x0->GetGlyphIndices(cp, 3, id));
    DWRITE_GLYPH_METRICS gl[3], gc[3]; INT32 adv[3], gadv[3]; OK(x0->GetDesignGlyphMetrics(id, 3, gl)); OK(x->GetDesignGlyphAdvances(3, id, adv)); CHECK(adv[0] == (INT32)gl[0].advanceWidth && adv[2] == (INT32)gl[2].advanceWidth);
    OK(x0->GetGdiCompatibleGlyphMetrics(16, 1, NULL, FALSE, id, 3, gc)); px = gc[0].advanceWidth * 16. / fm.designUnitsPerEm; NEAR(px, round(px), 0.02); OK(x->GetGdiCompatibleGlyphAdvances(16, 1, NULL, FALSE, FALSE, 3, id, gadv)); CHECK(gadv[0] == (INT32)gc[0].advanceWidth);
    DWRITE_CARET_METRICS cm; x->GetCaretMetrics(&cm); CHECK(cm.slopeRise > 0 && cm.slopeRun == 0);
    UINT16 vg[3]; OK(x->GetVerticalGlyphVariants(3, id, vg)); CHECK(vg[0] == id[0]); x->HasVerticalGlyphVariants();
    CHECK(x->GetColorPaletteCount() == 0 && x->GetPaletteEntryCount() == 0 && !x->IsColorFont()); DWRITE_COLOR_F pe; IS(x->GetPaletteEntries(0, 0, 1, &pe), DWRITE_E_NOCOLOR);
    CHECK(x->IsCharacterLocal('A') && x->IsGlyphLocal(id[0])); BOOL lo; OK(x->AreCharactersLocal(L"AB", 2, FALSE, &lo)); CHECK(lo); OK(x->AreGlyphsLocal(id, 3, FALSE, &lo)); CHECK(lo);
    CHECK(x5->GetGlyphImageFormats() & (DWRITE_GLYPH_IMAGE_FORMATS_TRUETYPE | DWRITE_GLYPH_IMAGE_FORMATS_CFF)); DWRITE_GLYPH_IMAGE_FORMATS gi; OK(((IDWriteFontFace4 *)x5)->GetGlyphImageFormats_(id[0], 0, 1000, &gi)); CHECK(gi != 0);
    IDWriteFontResource *re; CHECK(!x5->HasVariations() && x5->Equals(x0)); x5->GetFontAxisValueCount(); OK(x5->GetFontResource(&re));
    IDWriteFontFile *ff; OK(re->GetFontFile(&ff)); ff->Release(); CHECK(re->GetFontFaceIndex() == x0->GetIndex() && !re->HasVariations()); UINT32 na = re->GetFontAxisCount(); std::vector<DWRITE_FONT_AXIS_VALUE> av(na + 1); std::vector<DWRITE_FONT_AXIS_RANGE> ar(na + 1); OK(re->GetDefaultFontAxisValues(av.data(), na)); OK(re->GetFontAxisRanges(ar.data(), na)); if (na) re->GetFontAxisAttributes(0);
    IDWriteFontFaceReference1 *r1; OK(re->CreateFontFaceReference(DWRITE_FONT_SIMULATIONS_NONE, av.data(), na, &r1)); CHECK(r1->GetFontAxisValueCount() == na); GONE(r1); GONE(re);
    IDWriteFontFaceReference *fr, *f2; IDWriteFontFace3 *b; OK(x->GetFontFaceReference(&fr)); OK(n->GetFontFaceReference(&f2)); CHECK(fr->Equals(f2) && fr->GetFontFaceIndex() == x0->GetIndex() && fr->GetSimulations() == DWRITE_FONT_SIMULATIONS_NONE); OK(fr->GetFontFile(&ff)); CHECK(fr->GetFileSize() > 1000 && fr->GetLocalFileSize() == fr->GetFileSize());
    FILETIME when; OK(fr->GetFileTime(&when)); OK(fr->EnqueueFontDownloadRequest()); OK(fr->EnqueueCharacterDownloadRequest(L"A", 1)); OK(fr->EnqueueGlyphDownloadRequest(id, 1)); OK(fr->EnqueueFileFragmentDownloadRequest(0, 10));
    OK(fr->CreateFontFaceWithSimulations(DWRITE_FONT_SIMULATIONS_BOLD, &b)); CHECK(b->GetSimulations() == DWRITE_FONT_SIMULATIONS_BOLD); GONE(b);
    IDWriteFontFaceReference *made; OK(dw3->CreateFontFaceReference_(ff, x0->GetIndex(), DWRITE_FONT_SIMULATIONS_NONE, &made)); CHECK(made->Equals(fr)); 
    BOOL ex; UINT32 k; OK(fs->FindFontFaceReference(fr, &k, &ex)); CHECK(ex); OK(fs->FindFontFace(x, &k, &ex)); CHECK(ex);
    IDWriteLocalizedStrings *ls; IDWriteStringList *sl; OK(fs->GetPropertyValues(k, DWRITE_FONT_PROPERTY_ID_FAMILY_NAME, &ex, &ls)); CHECK(ex && ls->GetCount() > 0); UINT32 len; WCHAR s[80]; OK(ls->GetStringLength(0, &len)); OK(ls->GetString(0, s, 80)); CHECK(!wcscmp(s, L"Arial")); OK(ls->GetLocaleNameLength(0, &len)); CHECK(len >= 2); GONE(ls);
    OK(fs->GetPropertyValues__(DWRITE_FONT_PROPERTY_ID_FAMILY_NAME, &sl)); CHECK(sl->GetCount() > 30); GONE(sl); OK(fs->GetPropertyValues_(DWRITE_FONT_PROPERTY_ID_FAMILY_NAME, L"en-us", &sl)); CHECK(sl->GetCount() > 30); GONE(sl);
    DWRITE_FONT_PROPERTY want = { DWRITE_FONT_PROPERTY_ID_FAMILY_NAME, L"Arial", L"" }; IDWriteFontSet1 *part; OK(fs3->GetFilteredFonts(&want, 1, TRUE, &part)); CHECK(part->GetFontCount() >= 4); GONE(part);
    UINT32 idx[100], got; OK(fs3->GetFilteredFontIndices(&want, 1, TRUE, idx, 100, &got)); CHECK(got >= 4); DWRITE_FONT_AXIS_RANGE heavy = { DWRITE_FONT_AXIS_TAG_WEIGHT, 700, 700 }; OK(fs3->GetFilteredFonts_(&heavy, 1, FALSE, &part)); CHECK(part->GetFontCount() > 3 && part->GetFontCount() < fs3->GetFontCount()); GONE(part); OK(fs3->GetFilteredFonts__(idx, 2, &part)); CHECK(part->GetFontCount() == 2); GONE(part); OK(fs3->GetFirstFontResources(&part)); CHECK(part->GetFontCount() > 30); GONE(part);
    DWRITE_FONT_AXIS_RANGE rg[8]; UINT32 rn; HRESULT rr = fs3->GetFontAxisRanges_(k, rg, 8, &rn); CHECK(SUCCEEDED(rr) || rr == E_NOT_SUFFICIENT_BUFFER); OK(fs3->CreateFontResource(k, &re)); GONE(re); CHECK(fs3->GetFontLocality(k) == DWRITE_LOCALITY_LOCAL); fs3->GetFontSourceType(k); fs3->GetFontSourceNameLength(k);
    IDWriteFontSetBuilder *sb; IDWriteFontSet *mine; OK(dw3->CreateFontSetBuilder(&sb)); OK(sb->AddFontFaceReference(fr)); DWRITE_FONT_PROPERTY as = { DWRITE_FONT_PROPERTY_ID_FAMILY_NAME, L"Renamed", L"en-us" }; OK(sb->AddFontFaceReference_(f2, &as, 1)); OK(sb->CreateFontSet(&mine)); CHECK(mine->GetFontCount() == 2); IDWriteFontSetBuilder *sb2; IDWriteFontSet *twice; OK(dw3->CreateFontSetBuilder(&sb2)); OK(sb2->AddFontSet(mine)); OK(sb2->CreateFontSet(&twice)); CHECK(twice->GetFontCount() == 2); GONE(twice); GONE(sb2); GONE(mine); GONE(sb);
    IDWriteFontDownloadQueue *q; OK(dw->GetFontDownloadQueue(&q)); CHECK(q->IsEmpty()); OK(q->BeginDownload(NULL)); OK(q->CancelDownload()); q->GetGenerationCount(); q->Release();
    DWRITE_CONTAINER_TYPE ct = dw->AnalyzeContainerType("wOFF0123", 8); CHECK(ct == DWRITE_CONTAINER_TYPE_WOFF); CHECK(dw->AnalyzeContainerType("\0\1\0\0abcd", 8) == DWRITE_CONTAINER_TYPE_UNKNOWN);
    IDWriteFontCollection *eu = NULL; HRESULT eh = dw->GetEudcFontCollection(&eu, FALSE); CHECK(SUCCEEDED(eh)); if (eu) eu->Release();
    IDWriteGdiInterop *gi0; IDWriteGdiInterop1 *gi1; LOGFONTW lf; FONTSIGNATURE sg; OK(dw->GetGdiInterop(&gi0)); OK(gi0->ConvertFontFaceToLOGFONT(x0, &lf)); CHECK(!wcscmp(lf.lfFaceName, L"Arial")); AS(gi0, IDWriteGdiInterop1, gi1); OK(gi1->GetFontSignature_(x0, &sg)); CHECK(sg.fsCsb[0] & 1); IDWriteFontSet *mf; OK(gi1->GetMatchingFontsByLOGFONT(&lf, fs, &mf)); CHECK(mf->GetFontCount() >= 1); GONE(mf); gi1->Release(); gi0->Release();
    // Drawing into a bitmap for GDI, turned and in another scale.
    IDWriteBitmapRenderTarget *bt; OK(dw->GetGdiInterop(&gi0)); OK(gi0->CreateBitmapRenderTarget(NULL, 50, 50, &bt)); OK(bt->SetPixelsPerDip(2)); CHECK(bt->GetPixelsPerDip() == 2); DWRITE_MATRIX tm = { 0, 1, -1, 0, 5, 6 }, tg; OK(bt->SetCurrentTransform(&tm)); OK(bt->GetCurrentTransform(&tg)); CHECK(tg.m12 == 1 && tg.dy == 6); GONE(bt); gi0->Release();
    // Colored glyphs, of which there are none in this font.
    float one = 10; DWRITE_GLYPH_RUN run = { x0, 20, 1, id, &one, NULL, FALSE, 0 }; IDWriteColorGlyphRunEnumerator *ce; IDWriteColorGlyphRunEnumerator1 *ce1; IS(((IDWriteFactory2 *)dw)->TranslateColorGlyphRun(0, 0, &run, NULL, DWRITE_MEASURING_MODE_NATURAL, NULL, 0, &ce), DWRITE_E_NOCOLOR); IS(dw4->TranslateColorGlyphRun(D2D1_POINT_2F{ 0, 0 }, &run, NULL, DWRITE_GLYPH_IMAGE_FORMATS_COLR, DWRITE_MEASURING_MODE_NATURAL, NULL, 0, &ce1), DWRITE_E_NOCOLOR);
    D2D1_POINT_2F og[1]; OK(dw4->ComputeGlyphOrigins_(&run, D2D1_POINT_2F{ 3, 4 }, og)); CHECK(og[0].x == 3 && og[0].y == 4);
    rp3->Release(); GONE(rp); made->Release(); ff->Release(); fr->Release(); f2->Release(); x0->Release(); x5->Release(); GONE(x); n->Release(); GONE(n0); GONE(fs1); f->Release(); GONE(f0); fs3->Release(); fs->Release(); c->Release(); c0->Release();
}

struct Words : Own<IDWriteTextAnalysisSource1> {
    const WCHAR *t; UINT32 n;
    Words(const WCHAR *t) : t(t), n((UINT32)wcslen(t)) {}
    bool also(REFIID i) override { return i == __uuidof(IDWriteTextAnalysisSource); }
    STDMETHOD(GetTextAtPosition)(UINT32 p, const WCHAR **o, UINT32 *k) override { *o = p < n ? t + p : NULL; *k = p < n ? n - p : 0; return S_OK; }
    STDMETHOD(GetTextBeforePosition)(UINT32 p, const WCHAR **o, UINT32 *k) override { *o = p && p <= n ? t : NULL; *k = p && p <= n ? p : 0; return S_OK; }
    STDMETHOD_(DWRITE_READING_DIRECTION, GetParagraphReadingDirection)() override { return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT; }
    STDMETHOD(GetLocaleName)(UINT32 p, UINT32 *k, const WCHAR **o) override { *o = L"en-us"; *k = n - p; return S_OK; }
    STDMETHOD(GetNumberSubstitution)(UINT32 p, UINT32 *k, IDWriteNumberSubstitution **o) override { *o = NULL; *k = n - p; return S_OK; }
    STDMETHOD(GetVerticalGlyphOrientation)(UINT32 p, UINT32 *k, DWRITE_VERTICAL_GLYPH_ORIENTATION *o, UINT8 *b) override { *k = n - p; *o = DWRITE_VERTICAL_GLYPH_ORIENTATION_DEFAULT; *b = 0; return S_OK; }
};
struct Turns : Own<IDWriteTextAnalysisSink1> {
    std::vector<int> angles; int numbers = 0;
    bool also(REFIID i) override { return i == __uuidof(IDWriteTextAnalysisSink); }
    STDMETHOD(SetScriptAnalysis)(UINT32, UINT32, const DWRITE_SCRIPT_ANALYSIS *) override { return S_OK; }
    STDMETHOD(SetLineBreakpoints)(UINT32, UINT32, const DWRITE_LINE_BREAKPOINT *) override { return S_OK; }
    STDMETHOD(SetBidiLevel)(UINT32, UINT32, UINT8, UINT8) override { return S_OK; }
    STDMETHOD(SetNumberSubstitution)(UINT32, UINT32, IDWriteNumberSubstitution *) override { numbers++; return S_OK; }
    STDMETHOD(SetGlyphOrientation)(UINT32 p, UINT32 k, DWRITE_GLYPH_ORIENTATION_ANGLE a, UINT8, BOOL, BOOL) override { angles.resize(std::max<size_t>(angles.size(), p + k)); for (UINT32 i = p; i < p + k; i++) angles[i] = a; return S_OK; }
};
static void analyzer() {
    IDWriteTextAnalyzer *a0; IDWriteTextAnalyzer2 *a;
    OK(dw->CreateTextAnalyzer(&a0)); AS(a0, IDWriteTextAnalyzer2, a);
    Words *w = new Words(L"a\x6f22 b"); Turns *t = new Turns;
    OK(a->AnalyzeVerticalGlyphOrientation(w, 0, w->n, t)); CHECK(t->angles.size() == 4 && t->angles[0] == DWRITE_GLYPH_ORIENTATION_ANGLE_90_DEGREES && t->angles[1] == DWRITE_GLYPH_ORIENTATION_ANGLE_0_DEGREES);
    OK(a0->AnalyzeNumberSubstitution(w, 0, w->n, t));
    GONE(w); GONE(t);
    DWRITE_MATRIX m; OK(((IDWriteTextAnalyzer1 *)a)->GetGlyphOrientationTransform(DWRITE_GLYPH_ORIENTATION_ANGLE_90_DEGREES, FALSE, &m)); CHECK(fabsf(m.m11) < 1e-6f && fabsf(fabsf(m.m12) - 1) < 1e-6f);
    OK(a->GetGlyphOrientationTransform(DWRITE_GLYPH_ORIENTATION_ANGLE_0_DEGREES, FALSE, 3, 4, &m)); CHECK(m.m11 == 1 && m.dx == 0);
    IDWriteFontCollection *c; IDWriteFontFamily *f; IDWriteFont *n; IDWriteFontFace *x; UINT32 at; BOOL there;
    OK(dw0->GetSystemFontCollection(&c, FALSE)); OK(c->FindFamilyName(L"Arial", &at, &there)); OK(c->GetFontFamily(at, &f)); OK(f->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &n)); OK(n->CreateFontFace(&x));
    const WCHAR *s = L"to be"; UINT16 cm[5], g[20]; DWRITE_SHAPING_TEXT_PROPERTIES tp[5]; DWRITE_SHAPING_GLYPH_PROPERTIES gp[20]; UINT32 k; DWRITE_SCRIPT_ANALYSIS sa = {}; float adv[20], gd[20], out[20]; DWRITE_GLYPH_OFFSET of[20], oo[20];
    OK(a->GetGlyphs(s, 5, x, FALSE, FALSE, &sa, L"en-us", NULL, NULL, NULL, 0, 20, cm, tp, g, gp, &k)); CHECK(k == 5);
    OK(a->GetGlyphPlacements(s, cm, tp, 5, g, gp, k, x, 16, FALSE, FALSE, &sa, L"en-us", NULL, NULL, 0, adv, of));
    OK(a->GetGdiCompatibleGlyphPlacements(s, cm, tp, 5, g, gp, k, x, 16, 1, NULL, FALSE, FALSE, FALSE, &sa, L"en-us", NULL, NULL, 0, gd, of)); for (UINT32 i = 0; i < k; i++) { NEAR(gd[i], round(gd[i]), 0.01); NEAR(gd[i], adv[i], 1.01); }
    OK(a->ApplyCharacterSpacing(1, 2, 0, 5, k, cm, adv, of, gp, out, oo)); NEAR(out[0], adv[0] + 3, 0.01); NEAR(oo[0].advanceOffset, 1, 0.01);
    DWRITE_JUSTIFICATION_OPPORTUNITY jo[20]; float sum = 0; OK(a->GetJustificationOpportunities(x, 16, sa, 5, k, s, cm, gp, jo)); OK(a->JustifyGlyphAdvances(100, k, jo, adv, of, out, oo)); for (UINT32 i = 0; i < k; i++) sum += out[i]; NEAR(sum, 100, 0.1); CHECK(out[2] > adv[2] + 10);
    UINT32 k2; UINT16 cm2[5], g2[20]; float a2[20]; DWRITE_GLYPH_OFFSET o2[20]; OK(a->GetJustifiedGlyphs(x, 16, sa, 5, k, 20, cm, g, adv, out, oo, gp, &k2, cm2, g2, a2, o2)); CHECK(k2 >= k);
    INT32 bl; BOOL ex; OK(a->GetBaseline(x, DWRITE_BASELINE_ROMAN, FALSE, TRUE, sa, L"en-us", &bl, &ex)); CHECK(bl == 0);
    DWRITE_FONT_FEATURE_TAG tags[100]; UINT32 tn; OK(a->GetTypographicFeatures(x, sa, L"en-us", 100, &tn, tags)); UINT8 ok[20]; OK(a->CheckTypographicFeature(x, sa, L"en-us", DWRITE_FONT_FEATURE_TAG_KERNING, k, g, ok));
    GONE(x); GONE(n); GONE(f); c->Release(); a->Release(); GONE(a0);
}

static void d2d() {
    ID2D1Device *d; ID2D1DeviceContext *c1; ID2D1DeviceContext4 *c; IWICBitmap *w; ID2D1RenderTarget *t;
    OK(wic->CreateBitmap(50, 50, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &w)); OK(factory->CreateWicBitmapRenderTarget(w, D2D1::RenderTargetProperties(), &t)); AS(t, ID2D1DeviceContext, c1); AS(t, ID2D1DeviceContext4, c);
    FLOAT x, y; OK(factory->ReloadSystemMetrics()); factory->GetDesktopDpi(&x, &y); CHECK(x >= 96 && x == y); t->GetDpi(&x, &y); CHECK(x == 96);
    CHECK(t->GetMaximumBitmapSize() >= 4096 && t->IsSupported(D2D1::RenderTargetProperties())); CHECK(c->IsDxgiFormatSupported(DXGI_FORMAT_B8G8R8A8_UNORM) && !c->IsDxgiFormatSupported(DXGI_FORMAT_D32_FLOAT) && c->IsBufferPrecisionSupported(D2D1_BUFFER_PRECISION_8BPC_UNORM));
    t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); CHECK(t->GetTextAntialiasMode() == D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); IDWriteRenderingParams *rp, *rg; OK(dw->CreateRenderingParams(&rp)); t->SetTextRenderingParams(rp); t->GetTextRenderingParams(&rg); CHECK(rg == rp); rg->Release(); t->SetTextRenderingParams(NULL);
    D2D1_RENDERING_CONTROLS rc = { D2D1_BUFFER_PRECISION_16BPC_FLOAT, { 256, 256 } }, rb; c->SetRenderingControls(rc); c->GetRenderingControls(&rb); CHECK(rb.bufferPrecision == rc.bufferPrecision && rb.tileSize.width == 256); c->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY); CHECK(c->GetPrimitiveBlend() == D2D1_PRIMITIVE_BLEND_COPY); c->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    ID2D1Image *im; c->GetTarget(&im); CHECK(im != NULL); if (im) im->Release();
    // Brushes keep what they are told.
    ID2D1GradientStopCollection *s; ID2D1GradientStopCollection1 *s1; D2D1_GRADIENT_STOP st[] = { { 0.25f, D2D1::ColorF(1, 0, 0) }, { 0.75f, D2D1::ColorF(0, 1, 0, 0.5f) } }, sg[2]; OK(t->CreateGradientStopCollection(st, 2, D2D1_GAMMA_1_0, D2D1_EXTEND_MODE_MIRROR, &s)); s->GetGradientStops(sg, 2); CHECK(sg[1].position == 0.75f && sg[1].color.a == 0.5f && s->GetColorInterpolationGamma() == D2D1_GAMMA_1_0);
    OK(c->CreateGradientStopCollection(st, 2, D2D1_COLOR_SPACE_SRGB, D2D1_COLOR_SPACE_SCRGB, D2D1_BUFFER_PRECISION_16BPC_FLOAT, D2D1_EXTEND_MODE_CLAMP, D2D1_COLOR_INTERPOLATION_MODE_STRAIGHT, &s1)); s1->GetGradientStops1(sg, 2); CHECK(sg[0].color.r == 1 && s1->GetPreInterpolationSpace() == D2D1_COLOR_SPACE_SRGB && s1->GetPostInterpolationSpace() == D2D1_COLOR_SPACE_SCRGB && s1->GetBufferPrecision() == D2D1_BUFFER_PRECISION_16BPC_FLOAT && s1->GetColorInterpolationMode() == D2D1_COLOR_INTERPOLATION_MODE_STRAIGHT);
    ID2D1LinearGradientBrush *l; ID2D1RadialGradientBrush *r; ID2D1GradientStopCollection *back; OK(t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ 0, 0 }, { 1, 1 }), s, &l)); l->SetStartPoint({ 5, 6 }); l->SetEndPoint({ 7, 8 }); CHECK(l->GetStartPoint().y == 6 && l->GetEndPoint().x == 7); l->GetGradientStopCollection(&back); CHECK(back == s); back->Release(); l->SetOpacity(0.3f); CHECK(l->GetOpacity() == 0.3f); D2D1_MATRIX_3X2_F m; l->SetTransform(D2D1::Matrix3x2F::Scale(2, 3)); l->GetTransform(&m); CHECK(m._22 == 3);
    OK(t->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ 0, 0 }, { 0, 0 }, 1, 1), s, &r)); r->SetCenter({ 1, 2 }); r->SetGradientOriginOffset({ 3, 4 }); r->SetRadiusX(5); r->SetRadiusY(6); CHECK(r->GetCenter().y == 2 && r->GetGradientOriginOffset().x == 3 && r->GetRadiusX() == 5 && r->GetRadiusY() == 6); r->GetGradientStopCollection(&back); CHECK(back == s); back->Release();
    UINT32 px[4] = { 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff }; ID2D1Bitmap *b, *bg, *b2; ID2D1BitmapBrush *bb; ID2D1BitmapBrush1 *b1; OK(t->CreateBitmap({ 2, 2 }, px, 8, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 48, 192), &b)); b->GetDpi(&x, &y); CHECK(x == 48 && y == 192 && b->GetSize().width == 4 && b->GetSize().height == 1);
    OK(t->CreateBitmap({ 1, 1 }, px, 4, D2D1::BitmapProperties(b->GetPixelFormat()), &b2)); OK(t->CreateBitmapBrush(b, &bb)); bb->SetExtendModeX(D2D1_EXTEND_MODE_WRAP); bb->SetExtendModeY(D2D1_EXTEND_MODE_MIRROR); bb->SetInterpolationMode(D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR); CHECK(bb->GetExtendModeX() == D2D1_EXTEND_MODE_WRAP && bb->GetExtendModeY() == D2D1_EXTEND_MODE_MIRROR && bb->GetInterpolationMode() == D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR); bb->SetBitmap(b2); bb->GetBitmap(&bg); CHECK(bg == b2); bg->Release(); AS(bb, ID2D1BitmapBrush1, b1); b1->SetInterpolationMode1(D2D1_INTERPOLATION_MODE_CUBIC); CHECK(b1->GetInterpolationMode1() == D2D1_INTERPOLATION_MODE_CUBIC); b1->Release();
    ID2D1ImageBrush *ib; D2D1_RECT_F sr; OK(c->CreateImageBrush(b, D2D1::ImageBrushProperties(D2D1::RectF(0, 0, 1, 1)), &ib)); ib->SetImage(b2); ib->GetImage(&im); CHECK(im == b2); im->Release(); ib->SetExtendModeY(D2D1_EXTEND_MODE_WRAP); ib->SetInterpolationMode(D2D1_INTERPOLATION_MODE_CUBIC); D2D1_RECT_F ns = { 1, 2, 3, 4 }; ib->SetSourceRectangle(&ns); ib->GetSourceRectangle(&sr); CHECK(sr.bottom == 4 && ib->GetExtendModeX() == D2D1_EXTEND_MODE_CLAMP && ib->GetExtendModeY() == D2D1_EXTEND_MODE_WRAP && ib->GetInterpolationMode() == D2D1_INTERPOLATION_MODE_CUBIC);
    ID2D1ColorContext *cc; OK(c->CreateColorContext(D2D1_COLOR_SPACE_SCRGB, NULL, 0, &cc)); CHECK(cc->GetColorSpace() == D2D1_COLOR_SPACE_SCRGB); { std::vector<BYTE> cp(cc->GetProfileSize()); if (!cp.empty()) { OK(cc->GetProfile(cp.data(), (UINT32)cp.size())); CHECK(!memcmp(&cp[36], "acsp", 4)); } } GONE(cc); IWICColorContext *wc; OK(wic->CreateColorContext(&wc)); OK(wc->InitializeFromExifColorSpace(1)); OK(c->CreateColorContextFromWicColorContext(wc, &cc)); CHECK(cc->GetColorSpace() == D2D1_COLOR_SPACE_SRGB); GONE(cc); GONE(wc);
    // Shapes tell what they were made of.
    ID2D1RoundedRectangleGeometry *rr; ID2D1EllipseGeometry *e; ID2D1TransformedGeometry *tg; D2D1_ROUNDED_RECT rv; D2D1_ELLIPSE ev; ID2D1Geometry *src; OK(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect({ 1, 2, 30, 40 }, 5, 6), &rr)); rr->GetRoundedRect(&rv); CHECK(rv.rect.right == 30 && rv.radiusY == 6); OK(factory->CreateEllipseGeometry(D2D1::Ellipse({ 10, 11 }, 5, 6), &e)); e->GetEllipse(&ev); CHECK(ev.point.y == 11 && ev.radiusX == 5); OK(factory->CreateTransformedGeometry(e, D2D1::Matrix3x2F::Scale(2, 2), &tg)); tg->GetSourceGeometry(&src); CHECK(src == e); src->Release(); tg->GetTransform(&m); CHECK(m._11 == 2);
    ID2D1PathGeometry *p; ID2D1GeometrySink *k; float v; D2D1_QUADRATIC_BEZIER_SEGMENT qs[2] = { { { 50, 100 }, { 100, 0 } }, { { 50, -100 }, { 0, 0 } } }; OK(factory->CreatePathGeometry(&p)); OK(p->Open(&k)); k->BeginFigure({ 0, 0 }, D2D1_FIGURE_BEGIN_FILLED); k->AddQuadraticBeziers(qs, 2); k->EndFigure(D2D1_FIGURE_END_CLOSED); k->BeginFigure({ 200, 0 }, D2D1_FIGURE_BEGIN_FILLED); k->AddBezier(D2D1::BezierSegment({ 200, 100 }, { 300, 100 }, { 300, 0 })); k->EndFigure(D2D1_FIGURE_END_CLOSED); OK(k->Close()); k->Release(); OK(p->ComputeArea(NULL, 0.01f, &v)); NEAR(v, 2 * 100 * 100 / 3. + 6000, 20);
    ID2D1DrawingStateBlock1 *sb; D2D1_DRAWING_STATE_DESCRIPTION1 sd = {}, sq; OK(factory->CreateDrawingStateBlock(&sb)); sd.tag1 = 9; sd.unitMode = D2D1_UNIT_MODE_PIXELS; sd.transform = D2D1::Matrix3x2F::Identity(); sb->SetDescription(&sd); sb->GetDescription(&sq); CHECK(sq.tag1 == 9 && sq.unitMode == D2D1_UNIT_MODE_PIXELS); sb->SetTextRenderingParams(rp); sb->GetTextRenderingParams(&rg); CHECK(rg == rp); rg->Release(); GONE(sb);
    // Ink, sprites and image sources.
    ID2D1Ink *ink; ID2D1InkStyle *is; D2D1_INK_POINT ip = { 5, 5, 2 }, in = { 6, 6, 3 }; D2D1_INK_BEZIER_SEGMENT se[2] = { { { 10, 5, 2 }, { 20, 5, 2 }, { 30, 5, 2 } }, { { 30, 10, 2 }, { 30, 20, 2 }, { 30, 30, 2 } } }, sx[2]; OK(c->CreateInk(&ip, &ink)); ink->SetStartPoint(&in); CHECK(ink->GetStartPoint().radius == 3); OK(ink->AddSegments(se, 2)); OK(ink->GetSegments(0, sx, 2)); CHECK(sx[1].point3.y == 30); OK(ink->SetSegmentAtEnd(&se[0])); OK(ink->SetSegments(0, &se[1], 1)); OK(ink->RemoveSegmentsAtEnd(1)); CHECK(ink->GetSegmentCount() == 1); IS(ink->RemoveSegmentsAtEnd(5), E_INVALIDARG);
    D2D1_INK_STYLE_PROPERTIES iv = { D2D1_INK_NIB_SHAPE_SQUARE, D2D1::Matrix3x2F::Scale(2, 1) }; OK(c->CreateInkStyle(&iv, &is)); CHECK(is->GetNibShape() == D2D1_INK_NIB_SHAPE_SQUARE); is->SetNibShape(D2D1_INK_NIB_SHAPE_ROUND); is->SetNibTransform(D2D1::Matrix3x2F::Scale(1, 4)); is->GetNibTransform(&m); CHECK(m._22 == 4 && is->GetNibShape() == D2D1_INK_NIB_SHAPE_ROUND); ID2D1PathGeometry *io; OK(factory->CreatePathGeometry(&io)); OK(io->Open(&k)); OK(ink->StreamAsGeometry(is, NULL, 0.1f, k)); OK(k->Close()); k->Release(); OK(io->ComputeArea(NULL, &v)); CHECK(v > 50); GONE(io); GONE(is); GONE(ink);
    ID2D1SpriteBatch *bt; D2D1_RECT_F to = { 0, 0, 5, 5 }, tb; D2D1_RECT_U fb; D2D1_COLOR_F co; D2D1_MATRIX_3X2_F mt; OK(c->CreateSpriteBatch(&bt)); OK(bt->AddSprites(1, &to)); to.right = 9; OK(bt->SetSprites(0, 1, &to)); OK(bt->GetSprites(0, 1, &tb, &fb, &co, &mt)); CHECK(tb.right == 9 && co.a == 1 && mt._11 == 1); bt->Clear(); CHECK(bt->GetSpriteCount() == 0); GONE(bt);
    ID2D1ImageSourceFromWic *si; IWICBitmapSource *sw; D2D1_RECT_U all = { 0, 0, 10, 10 }; OK(c->CreateImageSourceFromWic(w, &si)); OK(si->EnsureCached(&all)); OK(si->TrimCache(&all)); si->GetSource(&sw); CHECK(sw != NULL); sw->Release(); OK(si->OfferResources()); BOOL lost; OK(si->TryReclaimResources(&lost)); GONE(si);
    ID2D1Effect *ef; D2D1_RECT_F wb; ID2D1Image *in0; OK(c->CreateEffect(CLSID_D2D1GaussianBlur, &ef)); ef->SetInput(0, b); ef->GetInput(0, &in0); CHECK(in0 == b); in0->Release(); OK(c->InvalidateEffectInputRectangle(ef, 0, &to)); UINT32 ir; OK(c->GetEffectInvalidRectangleCount(ef, &ir)); std::vector<D2D1_RECT_F> iw(ir + 1); OK(c->GetEffectInvalidRectangles(ef, iw.data(), ir)); D2D1_EFFECT_INPUT_DESCRIPTION id = { ef, 0, { 0, 0, 10, 10 } }; D2D1_RECT_F rq; OK(c->GetEffectRequiredInputRectangles(ef, NULL, &id, &rq, 1)); GONE(ef);
    c->SetTransform(D2D1::Matrix3x2F::Scale(3, 3)); OK(c->GetImageWorldBounds(b, &wb)); NEAR(wb.right, 12, 0.1); c->SetTransform(D2D1::Matrix3x2F::Identity());
    ID2D1Properties *ep; UINT32 mi; OK(factory->GetEffectProperties(CLSID_D2D1Composite, &ep)); OK(ep->GetValue(D2D1_PROPERTY_MIN_INPUTS, &mi)); CHECK(mi == 1); GONE(ep);
    // Drawing, with a flush in the middle.
    t->BeginDraw(); t->Clear(D2D1::ColorF(1, 1, 1)); ID2D1SolidColorBrush *so; OK(t->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0), &so)); t->DrawEllipse(D2D1::Ellipse({ 25, 25 }, 20, 20), so, 4); OK(t->Flush()); t->DrawGeometry(e, so); OK(t->EndDraw()); std::vector<UINT32> o(2500); OK(w->CopyPixels(NULL, 200, 10000, (BYTE *)o.data())); CHECK(o[25 * 50 + 5] == 0xff000000 && o[25 * 50 + 25] == 0xffffffff);
    // What isn't there says so.
    ID2D1GdiMetafile *mf; IS(factory->CreateGdiMetafile(NULL, &mf), E_NOTIMPL); IS(factory->RegisterEffectFromString(IID_IUnknown, L"<x/>", NULL, 0, NULL), E_NOTIMPL); ID2D1LookupTable3D *lt; UINT32 ex[3] = { 2, 2, 2 }, sd3[2] = { 8, 16 }; BYTE cube[32] = {}; CHECK(FAILED(c->CreateLookupTable3D(D2D1_BUFFER_PRECISION_8BPC_UNORM, ex, cube, 32, sd3, &lt))); ID2D1SvgGlyphStyle *gs; OK(c->CreateSvgGlyphStyle(&gs)); OK(gs->SetFill(so)); ID2D1Brush *gb; gs->GetFill(&gb); CHECK(gb == so); gb->Release(); float da[2] = { 1, 2 }; OK(gs->SetStroke(so, 3, da, 2, 0.5f)); CHECK(gs->GetStrokeDashesCount() == 2); float sw1, off, dg[2]; gs->GetStroke(&gb, &sw1, dg, 2, &off); CHECK(gb == so && sw1 == 3 && dg[1] == 2 && off == 0.5f); gb->Release(); GONE(gs);
    ID2D1Device2 *d2; ID2D1Device4 *d4; c1->GetDevice(&d); AS(d, ID2D1Device2, d2); AS(d, ID2D1Device4, d4); d->SetMaximumTextureMemory(123456789); CHECK(d->GetMaximumTextureMemory() == 123456789); d->ClearResources(); d2->SetRenderingPriority(D2D1_RENDERING_PRIORITY_LOW); CHECK(d2->GetRenderingPriority() == D2D1_RENDERING_PRIORITY_LOW); d2->FlushDeviceContexts(b); d4->SetMaximumColorGlyphCacheMemory(77); CHECK(d4->GetMaximumColorGlyphCacheMemory() == 77); ID2D1PrintControl *pc; IS(d->CreatePrintControl(wic, NULL, NULL, &pc), E_NOTIMPL); d4->Release(); d2->Release(); d->Release();
    GONE(so); GONE(p); GONE(tg); GONE(e); GONE(rr); GONE(ib); GONE(bb); GONE(b2); GONE(b); GONE(r); GONE(l); GONE(s1); GONE(s); GONE(rp); c1->Release(); c->Release(); GONE(t); GONE(w);
}

// The headers haven't got this one, nor the name of the GUID.
struct Transform : IUnknown {
    STDMETHOD(CopyPixels)(const WICRect *, UINT, UINT, WICPixelFormatGUID *, WICBitmapTransformOptions, UINT, UINT, BYTE *) PURE;
    STDMETHOD(GetClosestSize)(UINT *, UINT *) PURE;
    STDMETHOD(GetClosestPixelFormat)(WICPixelFormatGUID *) PURE;
    STDMETHOD(DoesSupportTransform)(WICBitmapTransformOptions, BOOL *) PURE;
};
static const GUID transform = { 0x3b16811b, 0x6a43, 0x4ec9, { 0xb7, 0x13, 0x3d, 0x5a, 0x0c, 0x13, 0xb9, 0x40 } }, ifd = { 0x537396c6, 0x2d8a, 0x4bb6, { 0x9b, 0xf8, 0x2f, 0x0a, 0x8e, 0x2a, 0x3a, 0xdf } };
static void images() {
    IWICPalette *p, *p2; WICColor cs[] = { 0xff000000, 0xffffffff }; BOOL is;
    OK(wic->CreatePalette(&p)); OK(wic->CreatePalette(&p2)); OK(p->InitializeCustom(cs, 2)); OK(p2->InitializeFromPalette(p)); OK(p2->IsBlackWhite(&is)); CHECK(is); GONE(p2); GONE(p);
    IWICFormatConverter *f; OK(wic->CreateFormatConverter(&f)); OK(f->CanConvert(GUID_WICPixelFormat24bppBGR, GUID_WICPixelFormat32bppPBGRA, &is)); CHECK(is); GONE(f);
    std::vector<BYTE> raw(20 * 10 * 4, 0x80); IWICBitmap *b, *cut; UINT x, y; OK(wic->CreateBitmapFromMemory(20, 10, GUID_WICPixelFormat32bppBGRA, 80, 800, raw.data(), &b)); OK(wic->CreateBitmapFromSourceRect(b, 5, 5, 100, 100, &cut)); OK(cut->GetSize(&x, &y)); CHECK(x == 15 && y == 5); GONE(cut);
    IWICColorContext *cc; IWICColorTransform *ct; OK(wic->CreateColorContext(&cc)); OK(cc->InitializeFromExifColorSpace(1)); UINT n; HRESULT ph = cc->GetProfileBytes(0, NULL, &n); (void)ph; OK(wic->CreateColorTransformer(&ct)); HRESULT th = ct->Initialize(b, cc, cc, GUID_WICPixelFormat32bppBGRA); CHECK(SUCCEEDED(th)); GONE(ct);
    // Into a stream of the program's by an encoder that has a thumbnail and a profile, and back.
    Memory *m = new Memory; IWICStream *s; OK(wic->CreateStream(&s)); OK(s->InitializeFromIStream(m)); IWICBitmapEncoder *e; IWICBitmapFrameEncode *fe; IWICBitmapEncoderInfo *ei; CLSID id; OK(wic->CreateEncoder(GUID_ContainerFormatJpeg, NULL, &e)); OK(e->GetEncoderInfo(&ei)); OK(ei->GetCLSID(&id)); CHECK(id == CLSID_WICJpegEncoder); ei->Release(); OK(e->Initialize(s, WICBitmapEncoderNoCache));
    HRESULT eh = e->SetThumbnail(b); CHECK(eh == WINCODEC_ERR_UNSUPPORTEDOPERATION || SUCCEEDED(eh)); eh = e->SetPreview(b); CHECK(eh == WINCODEC_ERR_UNSUPPORTEDOPERATION || SUCCEEDED(eh)); IPropertyBag2 *bag; OK(e->CreateNewFrame(&fe, &bag)); ULONG props, given; OK(bag->CountProperties(&props)); CHECK(props > 0); PROPBAG2 pi[8] = {}; OK(bag->GetPropertyInfo(0, 1, pi, &given)); CHECK(given == 1 && pi[0].pstrName); CoTaskMemFree(pi[0].pstrName); OK(fe->Initialize(bag)); bag->Release();
    OK(fe->SetSize(20, 10)); GUID pf = GUID_WICPixelFormat24bppBGR; OK(fe->SetPixelFormat(&pf)); eh = fe->SetColorContexts(1, &cc); CHECK(SUCCEEDED(eh) || eh == WINCODEC_ERR_UNSUPPORTEDOPERATION); eh = fe->SetThumbnail(b); CHECK(SUCCEEDED(eh) || eh == WINCODEC_ERR_UNSUPPORTEDOPERATION); OK(fe->WriteSource(b, NULL)); OK(fe->Commit()); OK(e->Commit()); fe->Release(); e->Release(); s->Release(); CHECK(m->bytes.size() > 100);
    LARGE_INTEGER zero = {}; m->Seek(zero, STREAM_SEEK_SET, NULL); IWICBitmapDecoder *d; IWICBitmapDecoderInfo *di; DWORD can; OK(wic->CreateDecoder(GUID_ContainerFormatJpeg, NULL, &d)); OK(d->QueryCapability(m, &can)); CHECK(can & WICBitmapDecoderCapabilityCanDecodeAllImages); m->Seek(zero, STREAM_SEEK_SET, NULL); OK(d->Initialize(m, WICDecodeMetadataCacheOnDemand)); OK(d->GetDecoderInfo(&di));
    WCHAR t[400]; UINT len; OK(di->GetFriendlyName(400, t, &len)); CHECK(len > 3); OK(di->GetAuthor(400, t, &len)); OK(di->GetVersion(400, t, &len)); OK(di->GetSpecVersion(400, t, &len)); GUID g; OK(di->GetVendorGUID(&g)); DWORD si; OK(di->GetSigningStatus(&si)); OK(di->GetMimeTypes(400, t, &len)); CHECK(wcsstr(t, L"image/jpeg") != NULL); OK(di->DoesSupportAnimation(&is)); CHECK(!is); OK(di->DoesSupportChromaKey(&is)); OK(di->DoesSupportLossless(&is)); OK(di->DoesSupportMultiframe(&is)); CHECK(!is); m->Seek(zero, STREAM_SEEK_SET, NULL); OK(di->MatchesPattern(m, &is)); CHECK(is); di->GetColorManagementVersion(400, t, &len); di->GetDeviceManufacturer(400, t, &len); di->GetDeviceModels(400, t, &len); di->Release();
    IWICBitmapSource *pv; IS(d->GetPreview(&pv), WINCODEC_ERR_UNSUPPORTEDOPERATION); HRESULT hh = d->GetThumbnail(&pv); CHECK(hh == WINCODEC_ERR_CODECNOTHUMBNAIL); hh = d->GetColorContexts(0, NULL, &n); CHECK(SUCCEEDED(hh) || hh == WINCODEC_ERR_UNSUPPORTEDOPERATION); IWICBitmapFrameDecode *fd; OK(d->GetFrame(0, &fd)); OK(fd->GetColorContexts(0, NULL, &n)); hh = fd->GetThumbnail(&pv); CHECK(hh == WINCODEC_ERR_CODECNOTHUMBNAIL || SUCCEEDED(hh)); if (SUCCEEDED(hh)) pv->Release();
    Transform *bt; OK(fd->QueryInterface(transform, PP(bt))); { UINT cw = 10, ch = 5; OK(bt->GetClosestSize(&cw, &ch)); CHECK(cw >= 10 && cw <= 20); GUID cf = GUID_WICPixelFormat32bppPBGRA; OK(bt->GetClosestPixelFormat(&cf)); OK(bt->DoesSupportTransform(WICBitmapTransformRotate0, &is)); CHECK(is); std::vector<BYTE> o(cw * ch * 4); UINT bpp = cf == GUID_WICPixelFormat24bppBGR ? 3 : 4; OK(bt->CopyPixels(NULL, cw, ch, &cf, WICBitmapTransformRotate0, cw * bpp, cw * bpp * ch, o.data())); bt->Release(); }
    fd->Release(); d->Release();
    IWICMetadataQueryWriter *qw; OK(wic->CreateQueryWriter(ifd, NULL, &qw)); PROPVARIANT pw; PropVariantInit(&pw); pw.vt = VT_LPSTR; pw.pszVal = (char *)"hello"; OK(qw->SetMetadataByName(L"/{ushort=315}", &pw)); PROPVARIANT pr; PropVariantInit(&pr); OK(qw->GetMetadataByName(L"/{ushort=315}", &pr)); CHECK(pr.vt == VT_LPSTR && !strcmp(pr.pszVal, "hello")); PropVariantClear(&pr); OK(qw->RemoveMetadataByName(L"/{ushort=315}")); IS(qw->GetMetadataByName(L"/{ushort=315}", &pr), WINCODEC_ERR_PROPERTYNOTFOUND); GONE(qw);
    IWICComponentInfo *ci; IWICPixelFormatInfo2 *fi; IWICColorContext *fc = NULL; OK(wic->CreateComponentInfo(GUID_WICPixelFormat32bppPBGRA, &ci)); AS(ci, IWICPixelFormatInfo2, fi); OK(fi->GetFormatGUID(&g)); CHECK(g == GUID_WICPixelFormat32bppPBGRA); fi->GetColorContext(&fc); if (fc) fc->Release(); fi->Release(); ci->Release();
    m->Release(); GONE(cc); GONE(b);
}

// Four threads with one factory, each with a target of its own and one geometry and one format for all.
static ID2D1Factory *many; static ID2D1EllipseGeometry *shared; static IDWriteTextFormat *words; static LONG wrong;
static DWORD WINAPI draws(void *) {
    IWICBitmap *w = NULL; ID2D1RenderTarget *t = NULL; ID2D1SolidColorBrush *b = NULL; HRESULT r = wic->CreateBitmap(100, 100, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &w);
    if (SUCCEEDED(r)) r = many->CreateWicBitmapRenderTarget(w, D2D1::RenderTargetProperties(), &t);
    if (SUCCEEDED(r)) r = t->CreateSolidColorBrush(D2D1::ColorF(1, 0, 0), &b);
    for (int i = 0; SUCCEEDED(r) && i < 100; i++) { t->BeginDraw(); t->Clear(D2D1::ColorF(1, 1, 1)); t->FillGeometry(shared, b); t->DrawText(L"Text", 4, words, D2D1::RectF(0, 0, 100, 40), b); r = t->EndDraw(); UINT32 p = 0; WICRect one = { 50, 50, 1, 1 }; w->CopyPixels(&one, 4, 4, (BYTE *)&p); if (p != 0xffff0000) InterlockedIncrement(&wrong); }
    if (FAILED(r)) InterlockedIncrement(&wrong);
    if (b) b->Release();
    if (t) t->Release();
    if (w) w->Release();
    return 0;
}
static void threads() {
    OK(D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory), NULL, PP(many)));
    OK(many->CreateEllipseGeometry(D2D1::Ellipse({ 50, 50 }, 30, 30), &shared)); OK(dw->CreateTextFormat(L"Arial", NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 20, L"", &words));
    HANDLE h[4]; for (auto &x : h) x = CreateThread(NULL, 0, draws, NULL, 0, NULL);
    CHECK(WaitForMultipleObjects(4, h, TRUE, 60000) == WAIT_OBJECT_0 && wrong == 0); for (auto &x : h) CloseHandle(x);
    GONE(words); GONE(shared); GONE(many);
}

int main(int argc, char **argv) {
    LoadLibraryW(L"windowscodecs.dll");
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    auto make = (HRESULT(WINAPI *)(UINT, IWICImagingFactory2 **))(void *)GetProcAddress(GetModuleHandleW(L"windowscodecs.dll"), "WICCreateImagingFactory_Proxy");
    HRESULT r = make ? make(0x237, &wic) : E_FAIL;
    if (SUCCEEDED(r)) r = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), NULL, PP(factory));
    if (SUCCEEDED(r)) r = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), (IUnknown **)&dw);
    dw0 = dw; dw3 = dw; dw4 = dw;
    if (FAILED(r)) { printf("the factories: 0x%08lx\n", (unsigned long)r); return 1; }
    static const Named tests[] = { { "format", format }, { "layout", layout }, { "faces", faces }, { "analyzer", analyzer }, { "d2d", d2d }, { "images", images }, { "threads", threads } };
    int result = run_named(tests, argc, argv);
    if (ULONG n = factory->Release()) { printf("the factory has %lu references left\n", n); result = 1; }
    return result;
}
