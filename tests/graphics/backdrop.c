// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A game that lays a black window over the screen behind its own, a disabled tool window, as Forza Horizon 5 does. After 4 seconds the game's
// window goes and the other stays for 4 more. See backdrop.sh, which looks at which the Mac shows.
#include <windows.h>
#include <stdio.h>

int main(void) {
    WNDCLASSW c = { .lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW(NULL), .hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH), .lpszClassName = L"backdrop" };
    RegisterClassW(&c);
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    HWND behind = CreateWindowExW(WS_EX_TOOLWINDOW, L"backdrop", L"Behind", WS_POPUP | WS_VISIBLE | WS_DISABLED, 0, 0, w, h, NULL, NULL, c.hInstance, NULL);
    HWND game = CreateWindowExW(0, L"backdrop", L"Game", WS_POPUP | WS_VISIBLE, 0, 0, w, h, NULL, NULL, c.hInstance, NULL);
    for (DWORD began = GetTickCount(); GetTickCount() - began < 8000; Sleep(10)) {
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        if (!game) continue;
        // The program isn't told, and may show it again meanwhile.
        if (!IsWindowVisible(behind)) { puts("FAILED: the program was told"); return 1; }
        SetWindowPos(behind, game, 0, 0, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (GetTickCount() - began > 4000) { DestroyWindow(game); game = NULL; }
    }
    return 0;
}
