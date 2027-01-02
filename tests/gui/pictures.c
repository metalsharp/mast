// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/pictures.c: a window that gives its picture by UpdateLayeredWindow in WM_PAINT, as installers with a look of their own do,
// gets WM_PAINT again when it calls InvalidateRect, and nothing but the next picture changes what it shows. And all 32 bits of a bitmap's
// pixels, which may be something else than colors. The exit code is how many checks failed.

#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>

#define RED 0xFFFF0000
#define GREEN 0xFF00FF00
#define BLUE 0xFF0000FF

static int failed, paints, erases, gives = 1;
static DWORD color = RED;
static RECT asked;
static HWND w;
#define CHECK(x) ((x) ? (void)0 : (void)(printf("FAIL line %d: %s\n", __LINE__, #x), failed++))

static void picture(HWND h) {
    RECT r;
    GetWindowRect(h, &r);
    int cx = r.right - r.left, cy = r.bottom - r.top;
    BITMAPINFO i = {{sizeof i.bmiHeader, cx, -cy, 1, 32}};
    DWORD *px;
    HDC d = CreateCompatibleDC(NULL);
    HBITMAP b = CreateDIBSection(d, &i, DIB_RGB_COLORS, (void **)&px, NULL, 0);
    HGDIOBJ old = SelectObject(d, b);
    for (int n = 0; n < cx * cy; n++) px[n] = color;
    POINT from = {0, 0};
    SIZE size = {cx, cy};
    BLENDFUNCTION f = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    CHECK(UpdateLayeredWindow(h, NULL, NULL, &size, d, &from, 0, &f, ULW_ALPHA));
    SelectObject(d, old), DeleteObject(b), DeleteDC(d);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_ERASEBKGND) erases++;
    if (m == WM_PAINT) {
        paints++;
        if (!gives) return DefWindowProcW(h, m, a, b);
        PAINTSTRUCT p;
        BeginPaint(h, &p), asked = p.rcPaint, picture(h), EndPaint(h, &p);
        return 0;
    }
    return DefWindowProcW(h, m, a, b);
}
static int painted(void) {
    MSG m;
    paints = erases = 0;
    // One that came again and again would keep this here.
    for (int n = 0; n < 100 && PeekMessageW(&m, NULL, 0, 0, PM_REMOVE); n++) DispatchMessageW(&m);
    return paints;
}
// Whether the window has one color, at its corner, where a frame would be, and in the middle.
static BOOL is(DWORD c) {
    HDC d = GetWindowDC(w);
    COLORREF want = RGB(c >> 16 & 255, c >> 8 & 255, c & 255), corner = GetPixel(d, 0, 0), middle = GetPixel(d, 60, 40);
    ReleaseDC(w, d);
    if (corner == want && middle == want) return TRUE;
    printf("  has %06lx at its corner and %06lx in the middle, not %06lx\n", corner, middle, want);
    return FALSE;
}

// dgVoodoo keeps code in bitmaps, puts it there with SetDIBits and makes it readable with BitBlt.
static void whole(void) {
    for (int down = 0; down < 2; down++) {
        BITMAPINFO i = {{sizeof i.bmiHeader, 4, down ? -4 : 4, 1, 32}};
        DWORD *at, *key, given[8];
        HDC d = CreateCompatibleDC(NULL), k = CreateCompatibleDC(NULL);
        HBITMAP b = CreateDIBSection(d, &i, DIB_RGB_COLORS, (void **)&at, NULL, 0), c = CreateDIBSection(k, &i, DIB_RGB_COLORS, (void **)&key, NULL, 0);
        HGDIOBJ was = SelectObject(d, b), had = SelectObject(k, c);
        for (int n = 0; n < 8; n++) given[n] = 0x81020300u + (DWORD)n;
        for (int n = 0; n < 16; n++) at[n] = 0xEEEEEEEE, key[n] = 0xFF00FF00u ^ (DWORD)n;
        // Two lines from line 0 on, which is the lowest: the first of a bitmap that goes up, and the last of one that goes down.
        SelectObject(d, was);
        CHECK(SetDIBits(d, b, 0, 2, given, &i, DIB_RGB_COLORS) == 2);
        SelectObject(d, b), GdiFlush();
        DWORD *set = at + (down ? 8 : 0), *rest = at + (down ? 0 : 8);
        CHECK(!memcmp(set, given, sizeof given)), CHECK(rest[0] == 0xEEEEEEEE && rest[7] == 0xEEEEEEEE);
        // The fourth byte takes part, in each operation.
        CHECK(BitBlt(d, 0, 0, 4, 4, k, 0, 0, SRCINVERT)), GdiFlush();
        CHECK(set[1] == (given[1] ^ key[set + 1 - at])), CHECK(rest[2] == (0xEEEEEEEE ^ key[rest + 2 - at]));
        CHECK(BitBlt(d, 0, 0, 4, 4, k, 0, 0, SRCCOPY)), GdiFlush(), CHECK(!memcmp(at, key, 64));
        CHECK(BitBlt(d, 0, 0, 4, 4, k, 0, 0, NOTSRCCOPY)), GdiFlush(), CHECK(at[5] == ~key[5]);
        SelectObject(d, was), SelectObject(k, had), DeleteDC(d), DeleteDC(k), DeleteObject(b), DeleteObject(c);
    }
}
int main(void) {
    whole();
    WNDCLASSW c = {.lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"Pictures", .hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH)};
    RECT part = {10, 10, 30, 20}, r;
    RegisterClassW(&c);
    w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Pictures", L"", WS_POPUP | WS_DLGFRAME, 40, 40, 120, 80, NULL, NULL, c.hInstance, NULL);
    CHECK(w), ShowWindow(w, SW_SHOWNA);
    CHECK(painted() == 1), CHECK(is(RED));

    // The next picture, for the whole window and for a part of it, by each function that asks for it.
    color = GREEN, CHECK(InvalidateRect(w, NULL, FALSE)), CHECK(painted() == 1), CHECK(is(GREEN)), CHECK(erases == 0);
    color = BLUE, CHECK(InvalidateRect(w, &part, TRUE)), CHECK(GetUpdateRect(w, &r, FALSE) && EqualRect(&r, &part));
    CHECK(painted() == 1), CHECK(is(BLUE)), CHECK(EqualRect(&asked, &part)), CHECK(erases == 1);
    color = RED, CHECK(InvalidateRgn(w, NULL, FALSE)), paints = 0, CHECK(UpdateWindow(w)), CHECK(paints == 1), CHECK(is(RED));
    color = GREEN, paints = 0, CHECK(RedrawWindow(w, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_UPDATENOW)), CHECK(paints == 1), CHECK(is(GREEN));
    CHECK(painted() == 0);

    // One that leaves WM_PAINT to DefWindowProc keeps its picture: neither the class's background nor a frame is drawn over it.
    gives = 0;
    CHECK(InvalidateRect(w, NULL, TRUE)), CHECK(painted() == 1), CHECK(erases == 1), CHECK(is(GREEN));
    CHECK(RedrawWindow(w, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_UPDATENOW)), CHECK(is(GREEN));

    // Nobody asked for a picture when a window is hidden and shown.
    painted(), ShowWindow(w, SW_HIDE), ShowWindow(w, SW_SHOWNA), CHECK(painted() == 0), CHECK(is(GREEN));
    DestroyWindow(w);
    printf("windows with pictures: %d failed\n", failed);
    return failed;
}
