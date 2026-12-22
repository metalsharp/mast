// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window that GDI and GDI+ paint together: in WM_PAINT on its DC, and later by a Graphics of the window itself. run.sh
// takes a picture of it as the Mac shows it, for check.py.
#include "test.h"

static void paint(HDC dc) {
    RECT r = { 0, 0, 400, 300 }; FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH)); RECT blue = { 20, 20, 120, 120 }; HBRUSH b = CreateSolidBrush(RGB(0, 0, 255)); FillRect(dc, &blue, b); DeleteObject(b);
    Graphics g(dc); OK(g.GetLastStatus()); g.SetSmoothingMode(SmoothingModeAntiAlias); SolidBrush red(Color(128, 255, 0, 0)), green(Color(255, 0, 160, 0)); OK(g.FillRectangle(&red, 70, 70, 100, 100)); OK(g.FillEllipse(&green, 200, 20, 100, 100)); Font f(L"Arial", 28, FontStyleBold, UnitPixel); SolidBrush k(Color::Black); OK(g.DrawString(L"GDI+ in a window", -1, &f, PointF(20, 190), &k));
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_PAINT) { PAINTSTRUCT p; HDC dc = BeginPaint(w, &p); paint(dc); EndPaint(w, &p); return 0; }
    if (m == WM_TIMER && a == 1) { KillTimer(w, 1); Graphics g(w); OK(g.GetLastStatus()); LinearGradientBrush l(Rect(320, 20, 60, 150), Color(255, 255, 255, 0), Color(255, 255, 0, 255), LinearGradientModeVertical); OK(g.FillRectangle(&l, 320, 20, 60, 150)); return 0; }
    if (m == WM_TIMER) { DestroyWindow(w); return 0; }
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(w, m, a, b);
}
int main() {
    {
        Started s; WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"GdiplusWindow"; c.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&c); RECT r = { 0, 0, 400, 300 }; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); HWND w = CreateWindowW(L"GdiplusWindow", L"Mast GDI+", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, r.right - r.left, r.bottom - r.top, nullptr, nullptr, c.hInstance, nullptr); CHECK(w); GpGraphics *g = nullptr; OK(GdipCreateFromHWNDICM(w, &g)); GdipDeleteGraphics(g); SetTimer(w, 1, 500, nullptr); SetTimer(w, 2, 6000, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    return done("window");
}
