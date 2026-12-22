// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Bitmaps whose bits are the program's: DIB sections in a file mapping, and D3DKMTCreateDCFromMemory.
#include <windows.h>

static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
typedef struct { void *pMemory; UINT Format, Width, Height, Pitch; HDC hDeviceDc; PALETTEENTRY *pColorTable; HDC hDc; HANDLE hBitmap; } FromMemory;
typedef struct { HDC hDc; HANDLE hBitmap; } Destroy;
typedef LONG (WINAPI *Create)(FromMemory *);
typedef LONG (WINAPI *Gone)(const Destroy *);
static DWORD pixels[16 * 16];

static void fill(HDC dc, int l, int t, int r, int b, COLORREF c) {
    RECT at = { l, t, r, b };
    HBRUSH brush = CreateSolidBrush(c);
    FillRect(dc, &at, brush);
    DeleteObject(brush);
    GdiFlush();
}
void start(void) {
    HANDLE m = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x30000, NULL);
    DWORD *seen = MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, 0), *bits = NULL;
    BITMAPINFO info = { { sizeof(BITMAPINFOHEADER), 8, -4, 1, 32, BI_RGB } };
    HBITMAP b = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&bits, m, 0x10010);
    HDC dc = CreateCompatibleDC(NULL);
    HGDIOBJ old = SelectObject(dc, b);
    fill(dc, 0, 0, 2, 1, RGB(1, 2, 3));
    say("section %d, bits %d, before %x, first %x, third %x\n", b != NULL, bits != NULL && bits != seen + 0x4004, seen[0x4003], seen[0x4004] & 0xFFFFFF, seen[0x4006] & 0xFFFFFF);
    seen[0x4006] = 0x0A0B0C;
    say("other view's %x\n", GetPixel(dc, 2, 0));
    DIBSECTION d;
    int n = GetObjectA(b, sizeof d, &d);
    say("object %d, section %d, offset %x\n", n == sizeof d, d.dshSection == m, d.dsOffset);
    SelectObject(dc, old);
    say("gone %d, still %x\n", DeleteObject(b), seen[0x4004] & 0xFFFFFF);
    SetLastError(0);
    b = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&bits, m, 2);
    say("odd %d, error %d\n", b != NULL, GetLastError());

    HMODULE gdi = GetModuleHandleA("gdi32.dll");
    Create create = (Create)GetProcAddress(gdi, "D3DKMTCreateDCFromMemory");
    Gone gone = (Gone)GetProcAddress(gdi, "D3DKMTDestroyDCFromMemory");
    say("functions %d %d\n", create != NULL, gone != NULL);
    // X8R8G8B8, with a pitch that is wider than the picture.
    FromMemory f = { pixels, 22, 8, 8, 64, dc, NULL, NULL, NULL };
    LONG r = create(&f);
    fill(f.hDc, 1, 1, 3, 2, RGB(255, 0, 0));
    say("made %x, corner %x, second row %x %x %x, past %x\n", r, pixels[0], pixels[17] & 0xFFFFFF, pixels[18] & 0xFFFFFF, pixels[19], pixels[25]);
    Destroy g = { f.hDc, f.hBitmap };
    r = gone(&g);
    say("destroyed %x, again %d\n", r, gone(&g) != 0);
    // R5G6B5.
    WORD *small = (WORD *)pixels;
    f = (FromMemory){ pixels, 23, 5, 4, 12, dc, NULL, NULL, NULL };
    r = create(&f);
    fill(f.hDc, 0, 1, 1, 2, RGB(0, 255, 0));
    say("made %x, second row %x %x\n", r, small[6], small[7]);
    g = (Destroy){ f.hDc, f.hBitmap };
    r = gone(&g);
    f = (FromMemory){ pixels, 22, 8, 8, 16, dc, NULL, NULL, NULL };
    LONG narrow = create(&f);
    f.Pitch = 64; f.hDeviceDc = NULL;
    say("destroyed %x, narrow pitch %x, no device %x\n", r, narrow, create(&f));
    ExitProcess(0);
}
