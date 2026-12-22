// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Bitmaps in every pixel format, LockBits, palettes, image files of every kind with their frames and properties,
// drawing images, image attributes, effects and histograms. Leaves images.png for check.py.
#include "test.h"

// The effects' numbers, from [MS-EMFPLUS]: mingw's libraries haven't got them.
namespace Gdiplus {
extern const GUID BlurEffectGuid = { 0x633C80A4, 0x1843, 0x482B, { 0x9E, 0xF2, 0xBE, 0x28, 0x34, 0xC5, 0xFD, 0xD4 } };
extern const GUID BrightnessContrastEffectGuid = { 0xD3A1DBE1, 0x8EC4, 0x4C17, { 0x9F, 0x4C, 0xEA, 0x97, 0xAD, 0x1C, 0x34, 0x3D } };
extern const GUID ColorBalanceEffectGuid = { 0x537E597D, 0x251E, 0x48DA, { 0x96, 0x64, 0x29, 0xCA, 0x49, 0x6B, 0x70, 0xF8 } };
extern const GUID ColorCurveEffectGuid = { 0xDD6A0022, 0x58E4, 0x4A67, { 0x9D, 0x9B, 0xD4, 0x8E, 0xB8, 0x81, 0xA5, 0x3D } };
extern const GUID ColorLUTEffectGuid = { 0xA7CE72A9, 0x0F7F, 0x40D7, { 0xB3, 0xCC, 0xD0, 0xC0, 0x2D, 0x5C, 0x32, 0x12 } };
extern const GUID ColorMatrixEffectGuid = { 0x718F2615, 0x7933, 0x40E3, { 0xA5, 0x11, 0x5F, 0x68, 0xFE, 0x14, 0xDD, 0x74 } };
extern const GUID HueSaturationLightnessEffectGuid = { 0x8B2DD6C3, 0xEB07, 0x4D87, { 0xA5, 0xF0, 0x71, 0x08, 0xE2, 0x6A, 0x9C, 0x5F } };
extern const GUID LevelsEffectGuid = { 0x99C354EC, 0x2A31, 0x4F3A, { 0x8C, 0x34, 0x17, 0xA8, 0x03, 0xB3, 0x3A, 0x25 } };
extern const GUID RedEyeCorrectionEffectGuid = { 0x74D29D05, 0x69A4, 0x4266, { 0x95, 0x49, 0x3C, 0xC5, 0x28, 0x36, 0xB6, 0x32 } };
extern const GUID SharpenEffectGuid = { 0x63CBF3EE, 0xC526, 0x402C, { 0x8F, 0x71, 0x62, 0xC5, 0x40, 0xBF, 0x51, 0x42 } };
extern const GUID TintEffectGuid = { 0x1077AF00, 0x2848, 0x4441, { 0x94, 0x89, 0x44, 0xAD, 0x4C, 0x2D, 0x7A, 0x2C } };
}

static UINT width(GpImage *i) { UINT n = 0; OK(GdipGetImageWidth(i, &n)); return n; }
static UINT height(GpImage *i) { UINT n = 0; OK(GdipGetImageHeight(i, &n)); return n; }
static ARGB pixel(GpImage *i, int x, int y) { ARGB c = 0; OK(GdipBitmapGetPixel((GpBitmap *)i, x, y, &c)); return c; }
static PixelFormat format(GpImage *i) { PixelFormat f = 0; OK(GdipGetImagePixelFormat(i, &f)); return f; }

static void formats() {
    static const struct { PixelFormat f; ARGB set, get; } kinds[] = {
        { PixelFormat16bppRGB555, 0xFFFF8000, 0xFFFF8400 }, { PixelFormat16bppRGB565, 0xFFFF8000, 0xFFFF8200 }, { PixelFormat24bppRGB, 0xFF123456, 0xFF123456 }, { PixelFormat32bppRGB, 0xFF123456, 0xFF123456 },
        { PixelFormat32bppARGB, 0x80123456, 0x80123456 }, { PixelFormat32bppPARGB, 0x80FF0080, 0x80FF0080 }, { PixelFormat48bppRGB, 0xFF808080, 0xFF808080 }, { PixelFormat64bppARGB, 0x80FFFFFF, 0x80FFFFFF }, { PixelFormat64bppPARGB, 0x80FFFFFF, 0x80FFFFFF } };
    for (auto &k : kinds) {
        GpBitmap *b = nullptr; OK(GdipCreateBitmapFromScan0(5, 3, 0, k.f, nullptr, &b)); CHECK(format(b) == k.f);
        OK(GdipBitmapSetPixel(b, 2, 1, k.set)); ARGB c = pixel(b, 2, 1);
        if (!like(c, k.get, 6)) { printf("  format %x: %08lx, not %08lx\n", (int)k.f, c, k.get); failures++; }
        // As 32 bits and back.
        BitmapData d; Rect all(1, 1, 3, 1); OK(GdipBitmapLockBits(b, &all, ImageLockModeRead | ImageLockModeWrite, PixelFormat32bppARGB, &d)); CHECK(d.Width == 3 && d.Height == 1 && d.PixelFormat == PixelFormat32bppARGB); LIKE(((ARGB *)d.Scan0)[1], k.get, 6); ((ARGB *)d.Scan0)[2] = 0xFFFFFFFF; IS(GdipBitmapGetPixel(b, 0, 0, &c), WrongState); OK(GdipBitmapUnlockBits(b, &d)); SAME(pixel(b, 3, 1), 0xFFFFFFFF); IS(GdipBitmapUnlockBits(b, &d), WrongState);
        // In its own format the bits themselves.
        OK(GdipBitmapLockBits(b, nullptr, ImageLockModeRead, k.f, &d)); CHECK(d.Stride == int(((5 * GetPixelFormatSize(k.f) + 31) / 32) * 4)); OK(GdipBitmapUnlockBits(b, &d));
        GpGraphics *g = nullptr; OK(GdipGetImageGraphicsContext(b, &g)); OK(GdipGraphicsClear(g, 0xFFFFFFFF)); GpBrush *s = solid(0xFFFF0000); OK(GdipFillRectangle(g, s, 0, 0, 2, 2)); SAME(pixel(b, 1, 1), 0xFFFF0000); SAME(pixel(b, 2, 1), 0xFFFFFFFF); GdipDeleteBrush(s); GdipDeleteGraphics(g);
        GdipDisposeImage(b);
    }
    // With palettes.
    static const PixelFormat small[] = { PixelFormat1bppIndexed, PixelFormat4bppIndexed, PixelFormat8bppIndexed };
    for (auto f : small) {
        GpBitmap *b = nullptr; OK(GdipCreateBitmapFromScan0(9, 2, 0, f, nullptr, &b)); INT size = 0; OK(GdipGetImagePaletteSize(b, &size)); std::vector<BYTE> room(size); auto *p = (ColorPalette *)room.data(); OK(GdipGetImagePalette(b, p, size)); SAME(p->Count, 1u << GetPixelFormatSize(f)); SAME(p->Entries[0], 0xFF000000);
        IS(GdipBitmapSetPixel(b, 0, 0, 0), InvalidParameter); GpGraphics *g = nullptr; IS(GdipGetImageGraphicsContext(b, &g), OutOfMemory);
        p->Entries[1] = 0xFF13579B; OK(GdipSetImagePalette(b, p)); BitmapData d; Rect all(0, 0, 9, 2); OK(GdipBitmapLockBits(b, &all, ImageLockModeWrite, f, &d)); memset(d.Scan0, f == PixelFormat8bppIndexed ? 1 : f == PixelFormat4bppIndexed ? 0x11 : 0xFF, d.Stride); OK(GdipBitmapUnlockBits(b, &d)); SAME(pixel(b, 8, 0), 0xFF13579B); SAME(pixel(b, 8, 1), 0xFF000000); GdipDisposeImage(b);
    }
    // On the program's own bits, bottom row first too.
    ARGB own[6] = { 1, 2, 3, 4, 5, 0xFF000006 }; GpBitmap *b = nullptr; OK(GdipCreateBitmapFromScan0(3, 2, 12, PixelFormat32bppARGB, (BYTE *)own, &b)); SAME(pixel(b, 2, 1), 0xFF000006); OK(GdipBitmapSetPixel(b, 0, 0, 0xFFABCDEF)); SAME(own[0], 0xFFABCDEF);
    ARGB mine[4]; BitmapData d = { 2, 2, 8, PixelFormat32bppARGB, mine, 0 }; Rect part(1, 0, 2, 2); OK(GdipBitmapLockBits(b, &part, ImageLockModeRead | ImageLockModeUserInputBuf, PixelFormat32bppARGB, &d)); CHECK(d.Scan0 == mine && mine[3] == 0xFF000006); OK(GdipBitmapUnlockBits(b, &d)); GdipDisposeImage(b); OK(GdipCreateBitmapFromScan0(3, 2, -12, PixelFormat32bppARGB, (BYTE *)(own + 3), &b)); SAME(pixel(b, 0, 1), 0xFFABCDEF); GdipDisposeImage(b);
    IS(GdipCreateBitmapFromScan0(0, 5, 0, PixelFormat32bppARGB, nullptr, &b), InvalidParameter); IS(GdipCreateBitmapFromScan0(5, 5, 0, 0x1234, nullptr, &b), InvalidParameter);
}
static void converting() {
    Canvas c(64, 64); GpPath *p = nullptr; (void)p; PointF a(0, 0), e(64, 0); GpLineGradient *l = nullptr; GdipCreateLineBrush(&a, &e, 0xFF000000, 0xFFFFFFFF, WrapModeTile, &l); GdipFillRectangle(c.g, l, 0, 0, 64, 64); GdipDeleteBrush(l);
    BYTE room[sizeof(ColorPalette) + 256 * 4]; auto *pal = (ColorPalette *)room; pal->Count = 256;
    static const PaletteType types[] = { PaletteTypeFixedBW, PaletteTypeFixedHalftone8, PaletteTypeFixedHalftone27, PaletteTypeFixedHalftone64, PaletteTypeFixedHalftone125, PaletteTypeFixedHalftone216, PaletteTypeFixedHalftone252, PaletteTypeFixedHalftone256 }; static const UINT counts[] = { 2, 16, 36, 73, 134, 225, 253, 256 };
    for (int i = 0; i < 8; i++) { pal->Count = 256; OK(GdipInitializePalette(pal, types[i], 0, FALSE, nullptr)); if (pal->Count > 256 || pal->Count < 2) { printf("  palette %d has %u, perhaps %u\n", i, pal->Count, counts[i]); failures++; } }
    pal->Count = 256; OK(GdipInitializePalette(pal, PaletteTypeOptimal, 16, FALSE, c.b)); CHECK(pal->Count <= 256);
    static const DitherType ways[] = { DitherTypeNone, DitherTypeSolid, DitherTypeOrdered4x4, DitherTypeOrdered8x8, DitherTypeOrdered16x16, DitherTypeSpiral4x4, DitherTypeSpiral8x8, DitherTypeDualSpiral4x4, DitherTypeDualSpiral8x8, DitherTypeErrorDiffusion };
    for (auto w : ways) { GpBitmap *b = nullptr; OK(GdipCloneBitmapAreaI(0, 0, 64, 64, PixelFormat32bppARGB, c.b, &b)); pal->Count = 256; OK(GdipInitializePalette(pal, PaletteTypeFixedBW, 0, FALSE, nullptr)); OK(GdipBitmapConvertFormat(b, PixelFormat1bppIndexed, w, PaletteTypeFixedBW, pal, 0)); CHECK(format(b) == PixelFormat1bppIndexed); int white = 0; for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) white += pixel(b, x, y) == 0xFFFFFFFF; if (abs(white - 2048) > 260) { printf("  dither %d: %d white\n", (int)w, white); failures++; } GdipDisposeImage(b); }
    GpBitmap *b = nullptr; OK(GdipCloneBitmapArea(8, 8, 16, 16, PixelFormat24bppRGB, c.b, &b)); CHECK(width(b) == 16 && format(b) == PixelFormat24bppRGB); SAME(pixel(b, 0, 0), c.at(8, 8)); GpImage *n = nullptr; OK(GdipCloneImage(b, &n)); SAME(pixel(n, 3, 3), c.at(11, 11)); GdipDisposeImage(n); GdipDisposeImage(b); IS(GdipCloneBitmapAreaI(60, 60, 10, 10, PixelFormat24bppRGB, c.b, &b), OutOfMemory);
}
static GpImage *through(GpImage *from, const WCHAR *mime, const EncoderParameters *p = nullptr, UINT *size = nullptr) {
    IStream *s = new Memory;
    OK(GdipSaveImageToStream(from, s, codec(mime), p)); LARGE_INTEGER zero = {}; ULARGE_INTEGER at = {}; s->Seek(zero, STREAM_SEEK_CUR, &at); if (size) *size = at.LowPart; s->Seek(zero, STREAM_SEEK_SET, nullptr);
    GpImage *i = nullptr; OK(GdipLoadImageFromStream(s, &i)); s->Release(); return i;
}
static EncoderParameters one(const GUID &g, LONG *v) { EncoderParameters p; p.Count = 1; p.Parameter[0].Guid = g; p.Parameter[0].NumberOfValues = 1; p.Parameter[0].Type = EncoderParameterValueTypeLong; p.Parameter[0].Value = v; return p; }
static void files() {
    Canvas c(40, 30, 0xFFFFFFFF); GpBrush *r = solid(0xFFFF0000), *b = solid(0xFF0000FF); GdipFillRectangle(c.g, r, 0, 0, 20, 30); GdipFillRectangle(c.g, b, 20, 15, 20, 15);
    OK(GdipBitmapSetResolution(c.b, 144, 72));
    static const struct { const WCHAR *mime; const GUID *raw; int by; } kinds[] = { { L"image/png", &ImageFormatPNG, 0 }, { L"image/bmp", &ImageFormatBMP, 0 }, { L"image/gif", &ImageFormatGIF, 0 }, { L"image/tiff", &ImageFormatTIFF, 0 }, { L"image/jpeg", &ImageFormatJPEG, 6 } };
    for (auto &k : kinds) {
        GpImage *i = through(c.b, k.mime); if (!i) continue; GUID raw; OK(GdipGetImageRawFormat(i, &raw)); if (raw != *k.raw) { printf("  %ls comes back as another\n", k.mime); failures++; }
        if (width(i) != 40 || height(i) != 30) { printf("  %ls: %u by %u\n", k.mime, width(i), height(i)); failures++; }
        LIKE(pixel(i, 5, 5), 0xFFFF0000, k.by); LIKE(pixel(i, 30, 5), 0xFFFFFFFF, k.by); LIKE(pixel(i, 30, 25), 0xFF0000FF, k.by);
        REAL x = 0, y = 0; OK(GdipGetImageHorizontalResolution(i, &x)); OK(GdipGetImageVerticalResolution(i, &y)); if (raw != ImageFormatGIF) { CLOSE(x, 144, 0.1); CLOSE(y, 72, 0.1); }
        GpImageType t; OK(GdipGetImageType(i, &t)); CHECK(t == ImageTypeBitmap); UINT f; OK(GdipGetImageFlags(i, &f)); OK(GdipImageForceValidation(i)); RectF q; Unit u; OK(GdipGetImageBounds(i, &q, &u)); CHECK(q.Width == 40 && u == UnitPixel); REAL w, h; OK(GdipGetImageDimension(i, &w, &h)); CHECK(w == 40 && h == 30); OK(GdipDisposeImage(i));
    }
    // JPEG's quality, and TIFF's ways to pack.
    UINT big = 0, little = 0; LONG v = 100; auto p = one(EncoderQuality, &v); GdipDisposeImage(through(c.b, L"image/jpeg", &p, &big)); v = 5; GdipDisposeImage(through(c.b, L"image/jpeg", &p, &little)); CHECK(little < big);
    static const LONG packs[] = { EncoderValueCompressionNone, EncoderValueCompressionLZW, EncoderValueCompressionRle, EncoderValueCompressionCCITT3, EncoderValueCompressionCCITT4 };
    for (LONG k : packs) { v = k; p = one(EncoderCompression, &v); GpBitmap *m = nullptr; OK(GdipCloneBitmapAreaI(0, 0, 40, 30, k != EncoderValueCompressionNone && k != EncoderValueCompressionLZW ? PixelFormat1bppIndexed : PixelFormat24bppRGB, c.b, &m)); UINT n; GpImage *i = through(m, L"image/tiff", &p, &n); int wrong = 0; if (i) for (int y = 0; y < 30; y++) for (int x = 0; x < 40; x++) wrong += pixel(i, x, y) != pixel(m, x, y); if (!i || wrong) { printf("  TIFF packed by %ld: %d wrong\n", k, wrong); failures++; } GdipDisposeImage(i); GdipDisposeImage(m); }
    { LONG depth = 24; p = one(EncoderColorDepth, &depth); GpImage *i = through(c.b, L"image/tiff", &p); CHECK(i && format(i) == PixelFormat24bppRGB); GdipDisposeImage(i); }
    // To files and back.
    OK(GdipSaveImageToFile(c.b, L"one.bmp", codec(L"image/bmp"), nullptr)); GpImage *i = nullptr; OK(GdipLoadImageFromFile(L"one.bmp", &i)); GdipDisposeImage(i); OK(GdipLoadImageFromFileICM(L"one.bmp", &i)); GdipDisposeImage(i); GpBitmap *m = nullptr; OK(GdipCreateBitmapFromFile(L"one.bmp", &m)); GdipDisposeImage(m); OK(GdipCreateBitmapFromFileICM(L"one.bmp", &m)); GdipDisposeImage(m);
    IS(GdipLoadImageFromFile(L"none.bmp", &i), FileNotFound); FILE *f = fopen("bad.bmp", "wb"); fputs("this is no picture at all, only text", f); fclose(f); IS(GdipLoadImageFromFile(L"bad.bmp", &i), OutOfMemory); IS(GdipCreateBitmapFromFile(L"bad.bmp", &m), InvalidParameter);
    IStream *s = new Memory; LARGE_INTEGER zero = {}; OK(GdipSaveImageToStream(c.b, s, codec(L"image/png"), nullptr)); s->Seek(zero, STREAM_SEEK_SET, nullptr); OK(GdipCreateBitmapFromStream(s, &m)); GdipDisposeImage(m); s->Seek(zero, STREAM_SEEK_SET, nullptr); OK(GdipCreateBitmapFromStreamICM(s, &m)); GdipDisposeImage(m); s->Seek(zero, STREAM_SEEK_SET, nullptr); OK(GdipLoadImageFromStreamICM(s, &i)); GdipDisposeImage(i); s->Release();
    // A stream of GDI+'s own on a file, both ways.
    OK(GdipCreateStreamOnFile(L"stream.png", GENERIC_WRITE, &s)); OK(GdipSaveImageToStream(c.b, s, codec(L"image/png"), nullptr)); s->Release(); OK(GdipCreateStreamOnFile(L"stream.png", GENERIC_READ, &s)); STATSTG about = {}; CHECK(s->Stat(&about, STATFLAG_NONAME) == S_OK && about.cbSize.QuadPart > 60); BYTE head[8]; ULONG got = 0; CHECK(s->Read(head, 8, &got) == S_OK && got == 8 && head[1] == 'P'); s->Seek(zero, STREAM_SEEK_SET, nullptr); OK(GdipLoadImageFromStream(s, &i)); SAME(pixel(i, 5, 5), 0xFFFF0000); OK(GdipImageSetAbort(i, nullptr)); GdipDisposeImage(i); s->Release(); OK(GdipGraphicsSetAbort(c.g, nullptr));
    // Alpha goes with PNG.
    Canvas a(4, 4, 0x40FF8000); i = through(a.b, L"image/png"); SAME(pixel(i, 1, 1), 0x40FF8000); GdipDisposeImage(i);
    GdipDeleteBrush(r); GdipDeleteBrush(b);
    // The lists.
    UINT n = 0, size = 0; OK(GdipGetImageDecodersSize(&n, &size)); CHECK(n == 8); std::vector<BYTE> room(size); auto *info = (ImageCodecInfo *)room.data(); OK(GdipGetImageDecoders(n, size, info)); bool ico = false; for (UINT k = 0; k < n; k++) { CHECK(info[k].CodecName && info[k].FormatDescription && info[k].FilenameExtension && info[k].SigCount); ico |= !wcscmp(info[k].MimeType, L"image/x-icon"); } CHECK(ico); OK(GdipGetImageEncodersSize(&n, &size)); CHECK(n == 5);
    OK(GdipGetEncoderParameterListSize(c.b, codec(L"image/jpeg"), &size)); room.resize(size); auto *list = (EncoderParameters *)room.data(); OK(GdipGetEncoderParameterList(c.b, codec(L"image/jpeg"), size, list)); CHECK(list->Count >= 1); bool quality = false; for (UINT k = 0; k < list->Count; k++) quality |= list->Parameter[k].Guid == EncoderQuality; CHECK(quality);
}
static void frames() {
    // A TIFF of three pages.
    Canvas a(10, 10, 0xFFFF0000), b(12, 12, 0xFF00FF00), c(14, 14, 0xFF0000FF); LONG v = EncoderValueMultiFrame; auto p = one(EncoderSaveFlag, &v);
    OK(GdipSaveImageToFile(a.b, L"three.tif", codec(L"image/tiff"), &p)); v = EncoderValueFrameDimensionPage; OK(GdipSaveAddImage(a.b, b.b, &p)); OK(GdipSaveAddImage(a.b, c.b, &p)); v = EncoderValueFlush; OK(GdipSaveAdd(a.b, &p));
    GpImage *i = nullptr; OK(GdipLoadImageFromFile(L"three.tif", &i)); UINT n = 0; GUID d; OK(GdipImageGetFrameDimensionsCount(i, &n)); CHECK(n == 1); OK(GdipImageGetFrameDimensionsList(i, &d, 1)); CHECK(d == FrameDimensionPage); OK(GdipImageGetFrameCount(i, &d, &n)); CHECK(n == 3); SAME(pixel(i, 1, 1), 0xFFFF0000); OK(GdipImageSelectActiveFrame(i, &d, 2)); CHECK(width(i) == 14); SAME(pixel(i, 1, 1), 0xFF0000FF); OK(GdipImageSelectActiveFrame(i, &d, 1)); SAME(pixel(i, 1, 1), 0xFF00FF00); CHECK(GdipImageSelectActiveFrame(i, &d, 3) != Ok); GdipDisposeImage(i);
    // An animated GIF, written here byte by byte: two frames of 2 by 2, the second only a corner, with times and a loop.
    static const BYTE gif[] = { 'G', 'I', 'F', '8', '9', 'a', 2, 0, 2, 0, 0x80, 0, 0, 0xFF, 0, 0, 0, 0, 0xFF, 0x21, 0xFF, 11, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0', 3, 1, 5, 0, 0,
        0x21, 0xF9, 4, 4, 10, 0, 0, 0, 0x2C, 0, 0, 0, 0, 2, 0, 2, 0, 0, 2, 2, 0x84, 0x51, 0, 0x21, 0xF9, 4, 4, 20, 0, 0, 0, 0x2C, 1, 0, 1, 0, 1, 0, 1, 0, 0, 2, 2, 0x4C, 0x01, 0, 0x3B };
    FILE *f = fopen("two.gif", "wb"); fwrite(gif, 1, sizeof gif, f); fclose(f);
    OK(GdipLoadImageFromFile(L"two.gif", &i)); if (i) { OK(GdipImageGetFrameDimensionsList(i, &d, 1)); CHECK(d == FrameDimensionTime); OK(GdipImageGetFrameCount(i, &d, &n)); CHECK(n == 2); SAME(pixel(i, 0, 0), 0xFFFF0000); OK(GdipImageSelectActiveFrame(i, &d, 1)); SAME(pixel(i, 0, 0), 0xFFFF0000); SAME(pixel(i, 1, 1), 0xFF0000FF);
        UINT size = 0; OK(GdipGetPropertyItemSize(i, PropertyTagFrameDelay, &size)); std::vector<BYTE> room(size); auto *t = (PropertyItem *)room.data(); OK(GdipGetPropertyItem(i, PropertyTagFrameDelay, size, t)); CHECK(t->type == PropertyTagTypeLong && t->length == 8 && ((UINT *)t->value)[0] == 10 && ((UINT *)t->value)[1] == 20); OK(GdipGetPropertyItemSize(i, PropertyTagLoopCount, &size)); room.resize(size); t = (PropertyItem *)room.data(); OK(GdipGetPropertyItem(i, PropertyTagLoopCount, size, t)); CHECK(*(USHORT *)t->value == 5); GdipDisposeImage(i); }
}
static void properties() {
    Canvas c(8, 8); UINT n = 9; OK(GdipGetPropertyCount(c.b, &n)); CHECK(n == 0); char text[] = "A picture"; PropertyItem p = { PropertyTagImageDescription, sizeof text, PropertyTagTypeASCII, text }; OK(GdipSetPropertyItem(c.b, &p)); ULONG ratio[2] = { 1, 125 }; PropertyItem q = { PropertyTagExifExposureTime, 8, PropertyTagTypeRational, ratio }; OK(GdipSetPropertyItem(c.b, &q)); OK(GdipGetPropertyCount(c.b, &n)); CHECK(n == 2); PROPID ids[2]; OK(GdipGetPropertyIdList(c.b, 2, ids)); CHECK(ids[0] == PropertyTagImageDescription);
    UINT size = 0; OK(GdipGetPropertySize(c.b, &size, &n)); std::vector<BYTE> room(size); auto *all = (PropertyItem *)room.data(); OK(GdipGetAllPropertyItems(c.b, size, n, all)); CHECK(!strcmp((char *)all[0].value, text) && ((ULONG *)all[1].value)[1] == 125);
    static const WCHAR *mimes[] = { L"image/jpeg", L"image/tiff" }; for (auto *m : mimes) { GpImage *i = through(c.b, m); UINT s = 0; if ((int)GdipGetPropertyItemSize(i, PropertyTagImageDescription, &s)) { printf("  %ls lost its description\n", m); failures++; } else { std::vector<BYTE> r(s); auto *t = (PropertyItem *)r.data(); OK(GdipGetPropertyItem(i, PropertyTagImageDescription, s, t)); CHECK(!strcmp((char *)t->value, text)); } OK(GdipGetPropertyItemSize(i, PropertyTagExifExposureTime, &s)); GdipDisposeImage(i); }
    OK(GdipRemovePropertyItem(c.b, PropertyTagImageDescription)); IS(GdipRemovePropertyItem(c.b, PropertyTagImageDescription), PropertyNotFound); IS(GdipGetPropertyItemSize(c.b, PropertyTagImageDescription, &size), PropertyNotFound);
}
static void drawn() {
    Canvas s(4, 4, 0xFFFF0000); GdipBitmapSetPixel(s.b, 0, 0, 0xFF00FF00); GdipBitmapSetPixel(s.b, 3, 3, 0xFF0000FF); Canvas c(40, 40); Rect r;
    OK(GdipDrawImage(c.g, s.b, 10, 10)); SAME(c.count(0xFFFFFFFF, &r), 16); CHECK(r.Equals(Rect(10, 10, 4, 4))); SAME(c.at(10, 10), 0xFF00FF00); SAME(c.at(13, 13), 0xFF0000FF); c.clear(); OK(GdipDrawImageI(c.g, s.b, 10, 10)); SAME(c.count(0xFFFFFFFF), 16);
    // At another resolution an image is drawn as large as it says it is.
    GdipBitmapSetResolution(s.b, 48, 48); c.clear(); OK(GdipDrawImageI(c.g, s.b, 0, 0)); SAME(c.count(0xFFFFFFFF), 64); GdipBitmapSetResolution(s.b, 96, 96);
    GdipSetInterpolationMode(c.g, InterpolationModeNearestNeighbor); GdipSetPixelOffsetMode(c.g, PixelOffsetModeHalf); c.clear(); OK(GdipDrawImageRect(c.g, s.b, 0, 0, 16, 16)); SAME(c.at(3, 3), 0xFF00FF00); SAME(c.at(4, 4), 0xFFFF0000); SAME(c.at(12, 12), 0xFF0000FF); SAME(c.count(0xFFFFFFFF), 256); c.clear(); OK(GdipDrawImageRectI(c.g, s.b, 0, 0, 16, 16)); SAME(c.count(0xFFFFFFFF), 256);
    c.clear(); OK(GdipDrawImageRectRect(c.g, s.b, 0, 0, 10, 10, 0, 0, 1, 1, UnitPixel, nullptr, nullptr, nullptr)); SAME(c.at(9, 9), 0xFF00FF00); SAME(c.count(0xFFFFFFFF), 100); c.clear(); OK(GdipDrawImageRectRectI(c.g, s.b, 0, 0, 10, 10, 3, 3, 1, 1, UnitPixel, nullptr, nullptr, nullptr)); SAME(c.at(5, 5), 0xFF0000FF);
    PointF p[3] = { PointF(20, 0), PointF(20, 16), PointF(4, 0) }; Point pi[3] = { Point(20, 0), Point(20, 16), Point(4, 0) }; c.clear(); OK(GdipDrawImagePoints(c.g, s.b, p, 3)); SAME(c.at(18, 1), 0xFF00FF00); SAME(c.at(5, 14), 0xFF0000FF); c.clear(); OK(GdipDrawImagePointsI(c.g, s.b, pi, 3)); SAME(c.count(0xFFFFFFFF), 256); c.clear(); OK(GdipDrawImagePointsRect(c.g, s.b, p, 3, 0, 0, 4, 4, UnitPixel, nullptr, nullptr, nullptr)); SAME(c.count(0xFFFFFFFF), 256); c.clear(); OK(GdipDrawImagePointsRectI(c.g, s.b, pi, 3, 0, 0, 1, 1, UnitPixel, nullptr, nullptr, nullptr)); SAME(c.at(10, 10), 0xFF00FF00); IS(GdipDrawImagePoints(c.g, s.b, p, 2), InvalidParameter);
    c.clear(); OK(GdipDrawImagePointRect(c.g, s.b, 5, 5, 0, 0, 2, 2, UnitPixel)); SAME(c.count(0xFFFFFFFF), 4); c.clear(); OK(GdipDrawImagePointRectI(c.g, s.b, 5, 5, 0, 0, 2, 2, UnitPixel)); SAME(c.at(5, 5), 0xFF00FF00);
    // Turned and mirrored; a thumbnail.
    static const struct { RotateFlipType t; int x, y; } turns[] = { { Rotate90FlipNone, 3, 0 }, { Rotate180FlipNone, 3, 3 }, { Rotate270FlipNone, 0, 3 }, { RotateNoneFlipX, 3, 0 }, { Rotate90FlipX, 0, 0 }, { RotateNoneFlipY, 0, 3 }, { Rotate90FlipY, 3, 3 } }; for (auto &t : turns) { GpBitmap *b = nullptr; GdipCloneBitmapAreaI(0, 0, 4, 4, PixelFormat32bppARGB, s.b, &b); OK(GdipImageRotateFlip(b, t.t)); if (pixel(b, t.x, t.y) != 0xFF00FF00) { printf("  turn %d puts it elsewhere\n", t.t); failures++; } GdipDisposeImage(b); }
    GpImage *th = nullptr; Canvas big(200, 100, 0xFF336699); OK(GdipGetImageThumbnail(big.b, 50, 25, &th, nullptr, nullptr)); CHECK(width(th) == 50 && height(th) == 25); LIKE(pixel(th, 25, 12), 0xFF336699, 1); GdipDisposeImage(th);
    GpCachedBitmap *k = nullptr; OK(GdipCreateCachedBitmap(s.b, c.g, &k)); c.clear(); OK(GdipDrawCachedBitmap(c.g, k, 7, 7)); SAME(c.at(7, 7), 0xFF00FF00); SAME(c.count(0xFFFFFFFF), 16); OK(GdipDeleteCachedBitmap(k)); GpBitmap *of = nullptr; OK(GdipCreateBitmapFromGraphics(9, 9, c.g, &of)); CHECK(format(of) == PixelFormat32bppPARGB); GdipDisposeImage(of);
}
static void attributes() {
    Canvas s(1, 1, 0xFF804020), c(4, 4); GdipSetInterpolationMode(c.g, InterpolationModeNearestNeighbor); GpImageAttributes *a = nullptr, *b = nullptr; OK(GdipCreateImageAttributes(&a));
#define SHOWS(want, by) do { c.clear(); OK(GdipDrawImageRectRectI(c.g, s.b, 0, 0, 4, 4, 0, 0, 1, 1, UnitPixel, a, nullptr, nullptr)); LIKE(c.at(1, 1), want, by); } while (0)
    ColorMatrix swap = { { { 0, 0, 1, 0, 0 }, { 0, 1, 0, 0, 0 }, { 1, 0, 0, 0, 0 }, { 0, 0, 0, 1, 0 }, { 0, 0.25f, 0, 0, 1 } } }; OK(GdipSetImageAttributesColorMatrix(a, ColorAdjustTypeDefault, TRUE, &swap, nullptr, ColorMatrixFlagsDefault)); SHOWS(0xFF208080, 1); OK(GdipSetImageAttributesColorMatrix(a, ColorAdjustTypeDefault, FALSE, nullptr, nullptr, ColorMatrixFlagsDefault)); SHOWS(0xFF804020, 0);
    OK(GdipSetImageAttributesGamma(a, ColorAdjustTypeBitmap, TRUE, 2)); SHOWS(0xFF401004, 1); OK(GdipCloneImageAttributes(a, &b)); OK(GdipDisposeImageAttributes(b)); OK(GdipResetImageAttributes(a, ColorAdjustTypeBitmap)); SHOWS(0xFF804020, 0);
    OK(GdipSetImageAttributesThreshold(a, ColorAdjustTypeBitmap, TRUE, 0.4f)); SHOWS(0xFFFF0000, 0); OK(GdipSetImageAttributesNoOp(a, ColorAdjustTypeBitmap, TRUE)); SHOWS(0xFF804020, 0); OK(GdipSetImageAttributesNoOp(a, ColorAdjustTypeBitmap, FALSE)); OK(GdipSetImageAttributesThreshold(a, ColorAdjustTypeBitmap, FALSE, 0));
    OK(GdipSetImageAttributesColorKeys(a, ColorAdjustTypeBitmap, TRUE, 0xFF703010, 0xFF905030)); SHOWS(0xFFFFFFFF, 0); OK(GdipSetImageAttributesColorKeys(a, ColorAdjustTypeBitmap, FALSE, 0, 0)); ColorMap map; map.oldColor = Color(0xFF804020); map.newColor = Color(0xFF123456); OK(GdipSetImageAttributesRemapTable(a, ColorAdjustTypeBitmap, TRUE, 1, &map)); SHOWS(0xFF123456, 0); OK(GdipSetImageAttributesToIdentity(a, ColorAdjustTypeBitmap)); SHOWS(0xFF804020, 0);
    OK(GdipSetImageAttributesOutputChannel(a, ColorAdjustTypeBitmap, TRUE, ColorChannelFlagsC)); SHOWS(0xFFFFFFFF, 0); OK(GdipSetImageAttributesOutputChannel(a, ColorAdjustTypeBitmap, TRUE, ColorChannelFlagsK)); SHOWS(0xFF808080, 1); int st = GdipSetImageAttributesOutputChannelColorProfile(a, ColorAdjustTypeBitmap, TRUE, L"none.icm"); CHECK(st != Ok); OK(GdipSetImageAttributesCachedBackground(a, TRUE)); OK(GdipResetImageAttributes(a, ColorAdjustTypeBitmap));
    // Outside of the picture is what the wrap mode says.
    OK(GdipSetImageAttributesWrapMode(a, WrapModeClamp, 0xFF00FFFF, FALSE)); c.clear(); OK(GdipDrawImageRectRectI(c.g, s.b, 0, 0, 4, 4, 0, 0, 2, 2, UnitPixel, a, nullptr, nullptr)); SAME(c.at(0, 0), 0xFF804020); SAME(c.at(3, 3), 0xFF00FFFF); OK(GdipSetImageAttributesWrapMode(a, WrapModeTile, 0, FALSE)); c.clear(); OK(GdipDrawImageRectRectI(c.g, s.b, 0, 0, 4, 4, 0, 0, 2, 2, UnitPixel, a, nullptr, nullptr)); SAME(c.at(3, 3), 0xFF804020);
    BYTE room[sizeof(ColorPalette) + 4]; auto *p = (ColorPalette *)room; p->Count = 2; p->Entries[0] = 0xFF804020; p->Entries[1] = 0xFFFFFFFF; OK(GdipSetImageAttributesGamma(a, ColorAdjustTypeBitmap, TRUE, 2)); OK(GdipGetImageAttributesAdjustedPalette(a, p, ColorAdjustTypeBitmap)); LIKE(p->Entries[0], 0xFF401004, 1); OK(GdipDisposeImageAttributes(a));
}
static CGpEffect *effect(const GUID &g, const void *p, UINT n) { CGpEffect *e = nullptr; OK(GdipCreateEffect(g, &e)); if (e) { UINT size = 0; OK(GdipGetEffectParameterSize(e, &size)); if (size != n) { printf("  an effect's parameters are %u bytes, not %u\n", size, n); failures++; } OK(GdipSetEffectParameters(e, p, n)); std::vector<BYTE> back(n); size = n; OK(GdipGetEffectParameters(e, &size, back.data())); CHECK(!memcmp(back.data(), p, n)); } return e; }
static void effects() {
    Canvas s(64, 64, 0xFF000000); GpBrush *w = solid(0xFFFFFFFF); GdipFillRectangle(s.g, w, 16, 16, 32, 32); Canvas sheet(560, 170);
    BlurParams blur = { 5, FALSE }; SharpenParams sharpen = { 3, 80 }; BrightnessContrastParams bright = { 50, 0 }; HueSaturationLightnessParams hue = { 0, 0, 50 }; LevelsParams levels = { 50, 0, 0 }; TintParams tint = { 0, 50 }; ColorBalanceParams balance = { 50, 0, -50 }; ColorCurveParams curve = { AdjustExposure, CurveChannelAll, 100 }; ColorMatrix gray = { { { 0.3f, 0.3f, 0.3f, 0, 0 }, { 0.6f, 0.6f, 0.6f, 0, 0 }, { 0.1f, 0.1f, 0.1f, 0, 0 }, { 0, 0, 0, 1, 0 }, { 0, 0, 0, 0, 1 } } }; ColorLUTParams lut; for (int i = 0; i < 256; i++) { lut.lutB[i] = BYTE(255 - i); lut.lutG[i] = BYTE(255 - i); lut.lutR[i] = BYTE(255 - i); lut.lutA[i] = BYTE(i); }
    const struct { const GUID *g; const void *p; UINT n; } all[] = { { &BlurEffectGuid, &blur, sizeof blur }, { &SharpenEffectGuid, &sharpen, sizeof sharpen }, { &BrightnessContrastEffectGuid, &bright, sizeof bright }, { &HueSaturationLightnessEffectGuid, &hue, sizeof hue }, { &LevelsEffectGuid, &levels, sizeof levels }, { &TintEffectGuid, &tint, sizeof tint }, { &ColorBalanceEffectGuid, &balance, sizeof balance }, { &ColorCurveEffectGuid, &curve, sizeof curve }, { &ColorMatrixEffectGuid, &gray, sizeof gray }, { &ColorLUTEffectGuid, &lut, sizeof lut } };
    PointF a(0, 0), e(64, 64); GpLineGradient *l = nullptr; GdipCreateLineBrush(&a, &e, 0xFFC04020, 0xFF2080C0, WrapModeTile, &l); Canvas photo(64, 64); GdipFillRectangle(photo.g, l, 0, 0, 64, 64); GdipFillEllipse(photo.g, w, 20, 20, 24, 24); GdipDeleteBrush(l); OK(GdipDrawImageI(sheet.g, photo.b, 5, 5)); int at = 1;
    for (auto &k : all) {
        CGpEffect *f = effect(*k.g, k.p, k.n); if (!f) continue; GpBitmap *b = nullptr; GdipCloneBitmapAreaI(0, 0, 64, 64, PixelFormat32bppARGB, photo.b, &b); OK(GdipBitmapApplyEffect(b, f, nullptr, FALSE, nullptr, nullptr)); int changed = 0; for (int i = 0; i < 64; i++) changed += pixel(b, i, i) != photo.at(i, i); if (!changed) { printf("  effect %d changes nothing\n", int(&k - all)); failures++; } OK(GdipDrawImageI(sheet.g, b, 5 + at % 8 * 69, 5 + at / 8 * 69)); at++; GdipDisposeImage(b);
        GpBitmap *in = photo.b, *out = nullptr; RECT made; OK(GdipBitmapCreateApplyEffect(&in, 1, f, nullptr, &made, &out, FALSE, nullptr, nullptr)); GdipDisposeImage(out); GpMatrix *m = nullptr; GdipCreateMatrix2(1, 0, 0, 1, 1, 1, &m); RectF r(0, 0, 64, 64); Canvas d(70, 70); OK(GdipDrawImageFX(d.g, photo.b, &r, m, f, nullptr, UnitPixel)); GdipDeleteMatrix(m); OK(GdipDeleteEffect(f));
    }
    { CGpEffect *f = effect(BlurEffectGuid, &blur, sizeof blur); RECT r = { 0, 0, 64, 64 }; OK(GdipBitmapApplyEffect(s.b, f, &r, FALSE, nullptr, nullptr)); int edge = channel(s.at(16, 32), 0); CHECK(edge > 60 && edge < 200); LIKE(s.at(32, 32), 0xFFFFFFFF, 1); SAME(s.at(1, 1), 0xFF000000); GdipDeleteEffect(f); }
    { BYTE room[sizeof(UINT) * 2 + sizeof(void *) + 64]; RECT area = { 20, 20, 44, 44 }; RedEyeCorrectionParams red; red.numberOfAreas = 1; red.areas = &area; (void)room; Canvas eye(64, 64, 0xFFE0B090); GpBrush *r = solid(0xFFE01010); GdipFillEllipse(eye.g, r, 26, 26, 12, 12); GdipDeleteBrush(r); CGpEffect *f = nullptr; OK(GdipCreateEffect(RedEyeCorrectionEffectGuid, &f)); OK(GdipSetEffectParameters(f, &red, sizeof red + sizeof area)); OK(GdipBitmapApplyEffect(eye.b, f, nullptr, FALSE, nullptr, nullptr)); ARGB c = eye.at(32, 32); CHECK(channel(c, 16) < 128); SAME(eye.at(5, 5), 0xFFE0B090); OK(GdipDeleteEffect(f)); }
    UINT n = 0; OK(GdipBitmapGetHistogramSize(HistogramFormatARGB, &n)); CHECK(n == 256); UINT h[4][256]; Canvas q(10, 10, 0xFF102030); OK(GdipBitmapGetHistogram(q.b, HistogramFormatARGB, 256, h[0], h[1], h[2], h[3])); CHECK(h[0][255] == 100 && h[1][0x10] == 100 && h[2][0x20] == 100 && h[3][0x30] == 100); OK(GdipBitmapGetHistogram(q.b, HistogramFormatGray, 256, h[0], nullptr, nullptr, nullptr)); UINT sum = 0; for (UINT v : h[0]) sum += v; CHECK(sum == 100);
    // The picture for check.py has the ways to interpolate too.
    Canvas tiny(6, 6, 0xFFFFFF00); GdipFillRectangle(tiny.g, w, 0, 0, 3, 3); GpBrush *k = solid(0xFF004080); GdipFillRectangle(tiny.g, k, 3, 3, 3, 3); GdipDeleteBrush(k); static const InterpolationMode ways[] = { InterpolationModeNearestNeighbor, InterpolationModeBilinear, InterpolationModeBicubic, InterpolationModeHighQualityBilinear, InterpolationModeHighQualityBicubic }; for (int i = 0; i < 5; i++) { GdipSetInterpolationMode(sheet.g, ways[i]); OK(GdipDrawImageRectI(sheet.g, tiny.b, 5 + (3 + i) * 69, 74, 64, 64)); } save(sheet.b, L"images.png"); GdipDeleteBrush(w);
}
// Large bitmaps one after the other: a 32-bit program reaches the last pixel too, and what was locked goes away again.
static void large() {
    for (int i = 0; i < 40; i++) {
        GpBitmap *b = nullptr; OK(GdipCreateBitmapFromScan0(4096, 2304, 0, PixelFormat32bppARGB, nullptr, &b)); if (!b) return;
        for (PixelFormat f : { PixelFormat32bppARGB, PixelFormat24bppRGB }) {
            BitmapData d = {}; OK(GdipBitmapLockBits(b, nullptr, ImageLockModeRead | ImageLockModeWrite, f, &d)); if (!d.Scan0) { GdipDisposeImage(b); return; }
            BYTE *last = (BYTE *)d.Scan0 + 2303 * d.Stride + 4095 * (f == PixelFormat32bppARGB ? 4 : 3); last[0] = BYTE(i); last[1] = 2; last[2] = 3; if (f == PixelFormat32bppARGB) last[3] = 255;
            OK(GdipBitmapUnlockBits(b, &d)); ARGB c = 0; OK(GdipBitmapGetPixel(b, 4095, 2303, &c)); SAME(c, 0xFF030200u | ARGB(i));
        }
        GdipDisposeImage(b);
    }
}
int main() {
    { Started s; large(); formats(); converting(); files(); frames(); properties(); drawn(); attributes(); effects(); }
    return done("images");
}
