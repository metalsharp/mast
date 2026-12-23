// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// fontlists.cpp: a font that a program adds with AddFontResourceEx is in DirectWrite's system collection and in GDI+'s
// installed one, also when those were asked for before, and is gone from them when it is taken away.
#include <windows.h>
#include <dwrite.h>
#include <gdiplus.h>
#include <stdio.h>

static int failures;
static void check(bool good, const char *what) { if (!good) { failures++; printf("FAIL: %s\n", what); } }

static IDWriteFactory *factory;
static bool in_dwrite() {
    IDWriteFontCollection *all = nullptr;
    UINT32 index = 0; BOOL there = 0;
    if (FAILED(factory->GetSystemFontCollection(&all, TRUE))) return false;
    all->FindFamilyName(L"Mast Boxes", &index, &there);
    if (there) {
        IDWriteFontFamily *family; IDWriteFont *font; IDWriteFontFace *face;
        check(SUCCEEDED(all->GetFontFamily(index, &family)) && SUCCEEDED(family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font)) && SUCCEEDED(font->CreateFontFace(&face)), "DirectWrite's face");
        DWRITE_FONT_METRICS m; face->GetMetrics(&m);
        check(m.designUnitsPerEm == 1000 && face->GetGlyphCount() == 4, "it is the added font");
        face->Release(); font->Release(); family->Release();
    }
    all->Release();
    return there;
}
static bool in_gdiplus() {
    Gdiplus::FontFamily f(L"Mast Boxes");
    Gdiplus::InstalledFontCollection all;
    int n = all.GetFamilyCount(), found = 0, listed = 0;
    auto *families = new Gdiplus::FontFamily[n];
    all.GetFamilies(n, families, &found);
    for (int i = 0; i < found; i++) { WCHAR name[LF_FACESIZE]; families[i].GetFamilyName(name); listed += !lstrcmpW(name, L"Mast Boxes"); }
    delete[] families;
    check(f.IsAvailable() == (listed == 1), "GDI+'s list and its families agree");
    if (f.IsAvailable()) {
        // An A is a square of the whole em.
        Gdiplus::Bitmap b(100, 100, PixelFormat32bppARGB);
        Gdiplus::Graphics g(&b);
        Gdiplus::Font font(&f, 40, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush red(Gdiplus::Color(255, 255, 0, 0));
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintSingleBitPerPixelGridFit);
        g.DrawString(L"A", 1, &font, Gdiplus::PointF(10, 10), Gdiplus::StringFormat::GenericTypographic(), &red);
        int n = 0;
        for (int y = 0; y < 100; y++) for (int x = 0; x < 100; x++) { Gdiplus::Color c; b.GetPixel(x, y, &c); n += c.GetA() > 128; }
        check(n >= 1500 && n <= 1700, "GDI+ draws with it");
    }
    return f.IsAvailable();
}
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    ULONG_PTR token; Gdiplus::GdiplusStartupInput in;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(&factory));
    WCHAR path[MAX_PATH]; GetModuleFileNameW(nullptr, path, MAX_PATH);
    lstrcpyW(wcsrchr(path, L'\\') + 1, L"boxes.ttf");
    check(!in_dwrite() && !in_gdiplus(), "the font isn't there yet");
    check(AddFontResourceExW(path, FR_PRIVATE, nullptr) == 1, "AddFontResourceEx");
    check(in_dwrite(), "DirectWrite has it");
    check(in_gdiplus(), "GDI+ has it");
    check(RemoveFontResourceExW(path, FR_PRIVATE, nullptr), "RemoveFontResourceEx");
    check(!in_dwrite(), "DirectWrite hasn't got it any more");
    check(!in_gdiplus(), "GDI+ hasn't got it any more");
    printf("fontlists (%d bits): %s\n", int(sizeof(void *) * 8), failures ? "failed" : "passed");
    return failures != 0;
}
