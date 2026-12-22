// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Metafiles: recorded and played in all three kinds, records one by one, and EMF and WMF files that are written here
// byte by byte. Leaves metafiles.png for check.py.
#include "test.h"
#include <map>

// How often each record came.
static std::map<int, int> seen;
static BOOL CALLBACK count_and_play(EmfPlusRecordType t, UINT flags, UINT size, const BYTE *data, VOID *f) { seen[int(t)]++; OK(GdipPlayMetafileRecord((GpMetafile *)f, t, flags, size, data)); return TRUE; }
static BOOL CALLBACK count(EmfPlusRecordType t, UINT, UINT, const BYTE *, VOID *) { seen[int(t)]++; return TRUE; }
static BOOL CALLBACK stop(EmfPlusRecordType, UINT, UINT, const BYTE *, VOID *) { return FALSE; }

static void scene(GpGraphics *g) {
    GpBrush *red = solid(0xFFFF0000), *half = solid(0x800000FF); GpPen *p = nullptr; GdipCreatePen1(0xFF008000, 4, UnitWorld, &p);
    OK(GdipFillRectangle(g, red, 10, 10, 30, 30)); OK(GdipDrawEllipse(g, p, 50, 10, 30, 30)); OK(GdipFillRectangle(g, half, 30, 30, 40, 40));
    GpHatch *h = nullptr; GdipCreateHatchBrush(HatchStyleCross, 0xFF000000, 0xFFFFFF00, &h); OK(GdipFillEllipse(g, h, 10, 50, 40, 40)); GdipDeleteBrush(h);
    PointF a(60, 60), b(100, 100); GpLineGradient *l = nullptr; GdipCreateLineBrush(&a, &b, 0xFFFFFFFF, 0xFF800080, WrapModeTile, &l); OK(GdipFillRectangle(g, l, 61, 61, 30, 30)); GdipDeleteBrush(l);
    GraphicsState s; OK(GdipSaveGraphics(g, &s)); OK(GdipSetClipRect(g, 80, 0, 10, 100, CombineModeReplace)); OK(GdipFillRectangle(g, red, 70, 40, 30, 10)); OK(GdipRestoreGraphics(g, s));
    GpFontFamily *f = nullptr; GpFont *t = nullptr; GdipCreateFontFamilyFromName(L"Arial", nullptr, &f); GdipCreateFont(f, 12, FontStyleBold, UnitPixel, &t); RectF at(2, -3, 0, 0); GpBrush *k = solid(0xFF000000); OK(GdipDrawString(g, L"Recorded", -1, t, &at, nullptr, k)); PointF q[2] = { PointF(70, 8), PointF(82, 8) }; OK(GdipDrawDriverString(g, (const UINT16 *)L"XY", 2, t, k, q, DriverStringOptionsCmapLookup, nullptr));
    Canvas i(4, 4, 0xFF00FFFF); OK(GdipDrawImageRectI(g, i.b, 85, 85, 10, 10)); GpRegion *r = nullptr; Rect ri(0, 92, 8, 8); GdipCreateRegionRectI(&ri, &r); OK(GdipFillRegion(g, red, r)); GdipDeleteRegion(r); PointF tri[3] = { PointF(90, 2), PointF(98, 2), PointF(98, 10) }; OK(GdipFillPolygon(g, red, tri, 3, FillModeAlternate)); OK(GdipDrawLines(g, p, tri, 2));
    OK(GdipComment(g, 5, (const BYTE *)"hello")); GdipDeleteBrush(k); GdipDeleteFont(t); GdipDeleteFontFamily(f); GdipDeletePen(p); GdipDeleteBrush(red); GdipDeleteBrush(half);
}
static int apart(const Canvas &a, const Canvas &b, int by) { int n = 0; for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) n += !like(a.at(x, y), b.at(x, y), by); return n; }
static void recorded(Canvas &sheet) {
    HDC dc = CreateCompatibleDC(nullptr); Canvas want(100, 100); scene(want.g); OK(GdipDrawImageI(sheet.g, want.b, 0, 0)); RectF frame(0, 0, 100, 100); Rect framei(0, 0, 100, 100);
    static const EmfType kinds[] = { EmfTypeEmfOnly, EmfTypeEmfPlusOnly, EmfTypeEmfPlusDual }; static const MetafileType types[] = { MetafileTypeEmf, MetafileTypeEmfPlusOnly, MetafileTypeEmfPlusDual };
    for (int k = 0; k < 3; k++) {
        GpMetafile *m = nullptr; WCHAR name[] = L"made0.emf"; name[4] = WCHAR('0' + k); Memory *s = new Memory;
        if (k == 0) OK(GdipRecordMetafileFileName(name, dc, kinds[k], &frame, MetafileFrameUnitPixel, L"A picture", &m)); else if (k == 1) OK(GdipRecordMetafileFileNameI(name, dc, kinds[k], &framei, MetafileFrameUnitPixel, nullptr, &m)); else OK(GdipRecordMetafileStream(s, dc, kinds[k], &frame, MetafileFrameUnitPixel, nullptr, &m));
        GpGraphics *g = nullptr; OK(GdipGetImageGraphicsContext(m, &g)); UINT limit = 0; OK(GdipSetMetafileDownLevelRasterizationLimit(m, 200)); OK(GdipGetMetafileDownLevelRasterizationLimit(m, &limit)); CHECK(limit == 200); MetafileHeader early; IS(GdipGetMetafileHeaderFromMetafile(m, &early), ObjectBusy); scene(g); OK(GdipDeleteGraphics(g));
        MetafileHeader h; OK(GdipGetMetafileHeaderFromMetafile(m, &h)); CHECK(h.GetType() == types[k]); Rect r; h.GetBounds(&r); if (abs(r.Width - 100) > 1 || abs(r.Height - 100) > 1) { printf("  kind %d is %d by %d\n", k, (int)r.Width, (int)r.Height); failures++; }
        Canvas c(100, 100); OK(GdipDrawImageRectI(c.g, m, 0, 0, 100, 100)); int wrong = apart(c, want, 40); if (wrong > (k ? 90 : 500)) { printf("  kind %d: %d pixels are different\n", k, wrong); failures++; } OK(GdipDrawImageRectI(sheet.g, m, 110 + k * 110, 0, 100, 100)); GdipDisposeImage(m);
        // The file it left, by both ways to open it.
        GpImage *i = nullptr; if (k < 2) { OK(GdipLoadImageFromFile(name, &i)); OK(GdipGetMetafileHeaderFromFile(name, &h)); } else { LARGE_INTEGER z = {}; s->Seek(z, 0, nullptr); OK(GdipLoadImageFromStream(s, &i)); s->Seek(z, 0, nullptr); OK(GdipGetMetafileHeaderFromStream(s, &h)); s->Seek(z, 0, nullptr); GpMetafile *o = nullptr; OK(GdipCreateMetafileFromStream(s, &o)); GdipDisposeImage(o); } CHECK(h.GetType() == types[k]); GpImageType t; OK(GdipGetImageType(i, &t)); CHECK(t == ImageTypeMetafile); GUID raw; OK(GdipGetImageRawFormat(i, &raw)); CHECK(raw == ImageFormatEMF); OK(GdipDrawImageRectI(sheet.g, i, 110 + k * 110, 110, 100, 100)); GdipDisposeImage(i); if (k == 2) { FILE *f = fopen("made2.emf", "wb"); fwrite(s->data.data(), 1, s->data.size(), f); fclose(f); } s->Release();
    }
    // Without a frame it is as large as what is drawn; saved as a PNG it is a picture.
    GpMetafile *m = nullptr; OK(GdipRecordMetafile(dc, EmfTypeEmfPlusOnly, nullptr, MetafileFrameUnitGdi, nullptr, &m)); GpGraphics *g = nullptr; OK(GdipGetImageGraphicsContext(m, &g)); GpBrush *b = solid(0xFF123456); OK(GdipFillRectangle(g, b, 20, 30, 50, 60)); GdipDeleteGraphics(g); UINT w = 0, h = 0; OK(GdipGetImageWidth(m, &w)); OK(GdipGetImageHeight(m, &h)); if (w < 49 || w > 52 || h < 59 || h > 62) { printf("  it is %u by %u\n", w, h); failures++; } save(m, L"from.png"); GpBitmap *p = nullptr; OK(GdipCreateBitmapFromFile(L"from.png", &p)); ARGB a = 0; GdipBitmapGetPixel(p, 10, 10, &a); LIKE(a, 0xFF123456, 1); GdipDisposeImage(p); GdipDisposeImage(m); GdipDeleteBrush(b);
    OK(GdipRecordMetafileI(dc, EmfTypeEmfOnly, &framei, MetafileFrameUnitPixel, nullptr, &m)); OK(GdipDisposeImage(m)); Memory *s = new Memory; OK(GdipRecordMetafileStreamI(s, dc, EmfTypeEmfOnly, &framei, MetafileFrameUnitPixel, nullptr, &m)); OK(GdipGetImageGraphicsContext(m, &g)); OK(GdipDisposeImage(m)); OK(GdipDeleteGraphics(g)); s->Release(); DeleteDC(dc);
}
static void enumerated() {
    GpMetafile *m = nullptr; OK(GdipCreateMetafileFromFile(L"made1.emf", &m)); Canvas c(100, 100), want(100, 100); OK(GdipDrawImageRectI(want.g, m, 0, 0, 100, 100)); RectF all(0, 0, 100, 100); Rect alli(0, 0, 100, 100); PointF p(0, 0), three[3] = { PointF(0, 0), PointF(100, 0), PointF(0, 100) }; Point pi(0, 0), threei[3] = { Point(0, 0), Point(100, 0), Point(0, 100) };
    seen.clear(); OK(GdipEnumerateMetafileDestRect(c.g, m, all, count_and_play, m, nullptr)); CHECK(seen[0x4001] == 1 && seen[0x4002] == 1 && seen[0x4003] == 1 && seen[0x401C] == 1); SAME(apart(c, want, 0), 0); IS(GdipPlayMetafileRecord(m, EmfPlusRecordTypeClear, 0, 0, nullptr), WrongState);
#define EACH(call) do { seen.clear(); OK(call); CHECK(seen.size() > 5); } while (0)
    EACH(GdipEnumerateMetafileDestRectI(c.g, m, alli, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileDestPoint(c.g, m, p, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileDestPointI(c.g, m, pi, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileDestPoints(c.g, m, three, 3, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileDestPointsI(c.g, m, threei, 3, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileSrcRectDestPoint(c.g, m, p, all, UnitPixel, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileSrcRectDestPointI(c.g, m, pi, alli, UnitPixel, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileSrcRectDestRect(c.g, m, all, all, UnitPixel, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileSrcRectDestRectI(c.g, m, alli, alli, UnitPixel, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileSrcRectDestPoints(c.g, m, three, 3, all, UnitPixel, count, nullptr, nullptr)); EACH(GdipEnumerateMetafileSrcRectDestPointsI(c.g, m, threei, 3, alli, UnitPixel, count, nullptr, nullptr));
    IS(GdipEnumerateMetafileDestRect(c.g, m, all, stop, nullptr, nullptr), Aborted); GdipDisposeImage(m);
    // GDI's records as EMF+.
    OK(GdipCreateMetafileFromFile(L"made0.emf", &m)); BOOL done = FALSE; GpMetafile *n = nullptr; OK(GdipConvertToEmfPlus(c.g, m, &done, EmfTypeEmfPlusOnly, nullptr, &n)); CHECK(done); if (n) { MetafileHeader h; OK(GdipGetMetafileHeaderFromMetafile(n, &h)); CHECK(h.GetType() == MetafileTypeEmfPlusOnly); c.clear(); OK(GdipDrawImageRectI(c.g, n, 0, 0, 100, 100)); int wrong = apart(c, want, 60); if (wrong > 700) { printf("  converted: %d pixels are different\n", wrong); failures++; } GdipDisposeImage(n); } OK(GdipConvertToEmfPlusToFile(c.g, m, &done, L"plus.emf", EmfTypeEmfPlusDual, nullptr, &n)); GdipDisposeImage(n); Memory *s = new Memory; OK(GdipConvertToEmfPlusToStream(c.g, m, &done, s, EmfTypeEmfPlusOnly, nullptr, &n)); GdipDisposeImage(n); CHECK(s->data.size() > 200); s->Release(); GdipDisposeImage(m);
}
// A metafile of gdi32's from one of GDI+'s, and back, where gdi32 has them.
static void handles() {
    HMODULE gdi = GetModuleHandleW(L"gdi32.dll"); auto size = (UINT(WINAPI *)(HENHMETAFILE, UINT, BYTE *))(void *)GetProcAddress(gdi, "GetEnhMetaFileBits"); auto drop = (BOOL(WINAPI *)(HENHMETAFILE))(void *)GetProcAddress(gdi, "DeleteEnhMetaFile"); if (!size || !drop || !GetProcAddress(gdi, "SetEnhMetaFileBits")) { printf("  gdi32 has no enhanced metafiles\n"); return; }
    GpMetafile *m = nullptr; OK(GdipCreateMetafileFromFile(L"made2.emf", &m)); if (!m) return; HENHMETAFILE h = nullptr; OK(GdipGetHemfFromMetafile(m, &h)); CHECK(h && size(h, 0, nullptr) > 100); GdipDisposeImage(m); if (!h) return; MetafileHeader head; OK(GdipGetMetafileHeaderFromEmf(h, &head)); CHECK(head.GetType() == MetafileTypeEmfPlusDual); GpMetafile *n = nullptr; OK(GdipCreateMetafileFromEmf(h, FALSE, &n)); Canvas c(100, 100); OK(GdipDrawImageRectI(c.g, n, 0, 0, 100, 100)); SAME(c.at(15, 18), 0xFFFF0000); GdipDisposeImage(n); CHECK(drop(h));
}
// Files of GDI's own.
struct Words { std::vector<BYTE> b; template <class T> Words &operator<<(T v) { auto *p = (const BYTE *)&v; b.insert(b.end(), p, p + sizeof v); return *this; } };
static void emf_file(Canvas &sheet) {
    Words w; INT records = 0; auto put = [&](UINT type, std::vector<INT> v) { w << type << UINT(8 + 4 * v.size()); for (INT x : v) w << x; records++; };
    // Device 1000 by 1000 pixels of 250 by 250 mm, that is 101.6 to an inch; the frame 100 by 100 of them.
    ENHMETAHEADER h = {}; h.iType = 1; h.nSize = 88; h.rclBounds = { 0, 0, 99, 99 }; h.rclFrame = { 0, 0, 2500, 2500 }; h.dSignature = ENHMETA_SIGNATURE; h.nVersion = 0x10000; h.szlDevice = { 1000, 1000 }; h.szlMillimeters = { 250, 250 }; w.b.insert(w.b.end(), (BYTE *)&h, (BYTE *)&h + 88); records++;
    put(17, { 8 }); put(9, { 1000, 1000 }); put(11, { 100, 100 });
    put(39, { 1, 0, RGB(255, 0, 0), 0 }); put(37, { 1 }); put(37, { INT(0x80000008) }); put(43, { 100, 100, 400, 400 });                                            // a red rectangle
    put(38, { 2, 0, 40, 0, RGB(0, 0, 255) }); put(37, { 2 }); put(37, { INT(0x80000005) }); put(42, { 500, 100, 900, 400 });                                    // a blue ellipse
    put(27, { 100, 500 }); put(54, { 400, 500 }); put(54, { 400, 900 });                                                                                                 // lines
    put(59, {}); put(27, { 500, 500 }); put(54, { 900, 500 }); put(54, { 700, 900 }); put(61, {}); put(60, {}); put(39, { 3, 0, RGB(0, 128, 0), 0 }); put(37, { 3 }); put(63, { 0, 0, 0, 0 });  // a path, filled and drawn
    put(33, {}); put(30, { 100, 600, 300, 800 }); put(76, { 0, 0, 0, 0, 0, 500, 1000, 500, INT(0x00F00021), 0, 0, 0x3F800000, 0, 0, 0x3F800000, 0, 0, 0, 0, 0, 0, 0, 0 }); put(34, { -1 });  // a pattern in a clip
    put(82, { 4, -120, 0, 0, 0, 700, 0, 0, 0x00720041, 0x00610069, 0x0000006C, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }); put(37, { 4 }); put(18, { 1 }); put(24, { RGB(128, 0, 128) }); put(84, { 0, 0, 0, 0, 1, 0, 0, 100, 10, 2, 76, 0, 0, 0, 0, 0, 0, 0x00620041 });    // text
    put(14, { 0, 16, 20 }); auto *t = (ENHMETAHEADER *)w.b.data(); t->nBytes = UINT(w.b.size()); t->nRecords = records; t->nHandles = 5; FILE *f = fopen("gdi.emf", "wb"); fwrite(w.b.data(), 1, w.b.size(), f); fclose(f);
    GpImage *i = nullptr; OK(GdipLoadImageFromFile(L"gdi.emf", &i)); if (!i) return; UINT n = 0; GdipGetImageWidth(i, &n); CHECK(n == 100); REAL d; GdipGetImageHorizontalResolution(i, &d); CLOSE(d, 101.6, 0.01); Canvas c(100, 100); OK(GdipDrawImageRectI(c.g, i, 0, 0, 100, 100));
    SAME(c.at(20, 20), 0xFFFF0000); SAME(c.at(70, 25), 0xFFFFFFFF); LIKE(c.at(70, 10), 0xFF0000FF, 0); LIKE(c.at(30, 50), 0xFF0000FF, 0); LIKE(c.at(40, 70), 0xFF0000FF, 0); LIKE(c.at(70, 60), 0xFF008000, 0); LIKE(c.at(20, 70), 0xFF008000, 0); SAME(c.at(33, 70), 0xFFFFFFFF); int ink = 0; for (int y = 0; y < 10; y++) for (int x = 8; x < 30; x++) ink += c.at(x, y) == 0xFF800080; CHECK(ink > 10); OK(GdipDrawImageRectI(sheet.g, i, 0, 220, 100, 100)); GdipDisposeImage(i);
}
static void wmf_file(Canvas &sheet) {
    Words w; w << UINT(0x9AC6CDD7) << WORD(0) << short(0) << short(0) << short(1000) << short(1000) << WORD(960) << UINT(0) << WORD(0); WORD sum = 0; for (int i = 0; i < 10; i++) sum ^= ((WORD *)w.b.data())[i]; ((WORD *)w.b.data())[10] = sum;
    size_t start = w.b.size(); w << WORD(1) << WORD(9) << WORD(0x300) << UINT(0) << WORD(4) << UINT(20) << WORD(0); auto put = [&](WORD f, std::vector<WORD> v) { w << UINT(3 + v.size()) << f; for (WORD x : v) w << x; };
    put(0x020B, { 0, 0 }); put(0x020C, { 1000, 1000 }); put(0x02FC, { 0, WORD(RGB(255, 0, 0)), 0, 0 }); put(0x012D, { 0 }); put(0x041B, { 400, 400, 100, 100 }); put(0x02FA, { 0, 30, 0, 0, 0xFF }); put(0x012D, { 1 }); put(0x0214, { 500, 100 }); put(0x0213, { 900, 500 }); put(0x0324, { 3, 600, 600, 900, 600, 600, 900 }); put(0x0418, { 400, 900, 100, 600 }); put(0, {});
    *(UINT *)&w.b[start + 6] = UINT((w.b.size() - start) / 2); FILE *f = fopen("gdi.wmf", "wb"); fwrite(w.b.data(), 1, w.b.size(), f); fclose(f); GpImage *i = nullptr; OK(GdipLoadImageFromFile(L"gdi.wmf", &i)); if (!i) return; GUID raw; GdipGetImageRawFormat(i, &raw); CHECK(raw == ImageFormatWMF); MetafileHeader h; OK(GdipGetMetafileHeaderFromMetafile((GpMetafile *)i, &h)); CHECK(h.GetType() == MetafileTypeWmfPlaceable); CLOSE(h.GetDpiX(), 960, 0); Canvas c(100, 100); OK(GdipDrawImageRectI(c.g, i, 0, 0, 100, 100)); SAME(c.at(20, 20), 0xFFFF0000); SAME(c.at(65, 65), 0xFFFF0000); SAME(c.at(75, 25), 0xFFFF0000); LIKE(c.at(30, 70), 0xFF0000FF, 0); SAME(c.at(50, 50), 0xFFFFFFFF); OK(GdipDrawImageRectI(sheet.g, i, 110, 220, 100, 100)); GdipDisposeImage(i);
    WmfPlaceableFileHeader p; memcpy(&p, w.b.data(), 22); GpMetafile *m = nullptr; OK(GdipCreateMetafileFromWmfFile(L"gdi.wmf", &p, &m)); GdipDisposeImage(m);
}
int main() {
    { Started s; Canvas sheet(440, 330); recorded(sheet); enumerated(); handles(); emf_file(sheet); wmf_file(sheet); save(sheet.b, L"metafiles.png"); }
    return done("metafiles");
}
