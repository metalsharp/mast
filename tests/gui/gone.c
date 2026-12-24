// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Windows that their program destroys while they are being created, and owned ones that take each other along.
#include <windows.h>
#include <stdio.h>
static int mode; static HWND kid;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (mode == 1 && m == WM_CREATE) { DestroyWindow(h); return -1; }
    if (mode == 2 && m == WM_NCCREATE) { DestroyWindow(h); return 0; }
    if (mode == 3 && m == WM_CREATE) { DestroyWindow(h); return 0; }
    if (mode == 4 && m == WM_CREATE) return -1;
    // One owned window's end takes the other with it.
    if (mode == 5 && m == WM_DESTROY && kid && h != kid) { HWND k = kid; kid = 0; DestroyWindow(k); }
    return DefWindowProcW(h, m, w, l);
}
int main(void) {
    WNDCLASSW c = { .lpfnWndProc = proc, .lpszClassName = L"gone", .hInstance = GetModuleHandleW(0) }; RegisterClassW(&c);
    int bad = 0;
    for (int round = 0; round < 50; round++) for (mode = 1; mode <= 4; mode++) for (int child = 0; child < 2; child++) {
        int keep = mode; mode = 0; HWND p = CreateWindowExW(0, L"gone", L"p", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0, 0, 0, 0); mode = keep;
        HWND h = CreateWindowExW(0, L"gone", L"x", child ? WS_CHILD : WS_OVERLAPPEDWINDOW, 0, 0, 50, 50, p, 0, 0, 0);
        if (h && mode != 3) bad++;
        if (h && IsWindow(h)) bad++;
        keep = mode; mode = 0; if (!DestroyWindow(p)) bad++; mode = keep;
    }
    for (int i = 0; i < 50; i++) {
        mode = 0; HWND p = CreateWindowExW(0, L"gone", L"p", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0, 0, 0, 0);
        HWND a = CreateWindowExW(0, L"gone", L"a", WS_POPUP, 0, 0, 9, 9, p, 0, 0, 0), b = CreateWindowExW(0, L"gone", L"b", WS_POPUP, 0, 0, 9, 9, p, 0, 0, 0);
        mode = 5; kid = i & 1 ? a : b; DestroyWindow(p); if (IsWindow(a) || IsWindow(b) || IsWindow(p)) bad++;
    }
    printf("windows that end while they begin: %d wrong\n", bad); return bad != 0;
}
