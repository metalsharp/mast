// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Some games minimize their window and restore it at once as they start, and then let it cover the screen. The Mac takes a while to
// put a window into the Dock: the window stayed a minimized one, for the program too, and never got full screen.
#include <windows.h>
#include <stdio.h>
static int wrong, sizes;
#define CHECK(x) do { if (!(x)) { printf("again.c:%d: %s\n", __LINE__, #x); wrong++; } } while (0)
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_SIZE && a == SIZE_MINIMIZED) sizes++; return DefWindowProcW(w, m, a, b); }
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } }
int main(void) {
    WNDCLASSW c = { 0, proc, 0, 0, GetModuleHandleW(NULL), NULL, NULL, (HBRUSH)GetStockObject(BLACK_BRUSH), NULL, L"again" };
    RegisterClassW(&c);
    int width = GetSystemMetrics(SM_CXSCREEN), height = GetSystemMetrics(SM_CYSCREEN);
    HWND w = CreateWindowExW(WS_EX_APPWINDOW, L"again", L"Mast again test", 0xCF0000, 2, 2, 800, 500, NULL, NULL, c.hInstance, NULL);
    pump(100);
    ShowWindow(w, SW_MINIMIZE);
    CHECK(IsIconic(w) && sizes == 1);
    ShowWindow(w, SW_RESTORE);
    pump(50);
    CHECK(!IsIconic(w));
    SetWindowLongW(w, GWL_STYLE, GetWindowLongW(w, GWL_STYLE) & ~WS_OVERLAPPEDWINDOW);
    SetWindowPos(w, NULL, 0, 0, width, height, SWP_NOZORDER | SWP_FRAMECHANGED);
    ShowWindow(w, SW_SHOWNORMAL);
    pump(2500);
    RECT r;
    GetWindowRect(w, &r);
    CHECK(!IsIconic(w) && !(GetWindowLongW(w, GWL_STYLE) & WS_MINIMIZE) && sizes == 1);
    CHECK(r.left == 0 && r.top == 0 && r.right == width && r.bottom == height);
    // SW_SHOWNORMAL restores as well, and one that stays minimized is in the Dock.
    SetWindowLongW(w, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    SetWindowPos(w, NULL, 50, 60, 400, 300, SWP_NOZORDER | SWP_FRAMECHANGED);
    pump(1500);
    ShowWindow(w, SW_MINIMIZE);
    pump(1200);
    CHECK(IsIconic(w));
    ShowWindow(w, SW_SHOWNORMAL);
    pump(1000);
    GetWindowRect(w, &r);
    CHECK(!IsIconic(w) && r.left == 50 && r.top == 60 && r.right == 450);
    printf("again: %d wrong\n", wrong);
    return wrong != 0;
}
