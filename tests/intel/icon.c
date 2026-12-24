// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/intel/icon.c: a small window for four seconds, so that the program has a tile in the Dock. It doesn't ask for the keyboard.
#include <windows.h>
int WINAPI WinMain(HINSTANCE me, HINSTANCE x, LPSTR line, int show) {
    HWND w = CreateWindowExA(WS_EX_NOACTIVATE, "STATIC", "icon", WS_OVERLAPPED | WS_CAPTION, 40, 40, 200, 80, NULL, NULL, me, NULL);
    if (!w) return 1;
    ShowWindow(w, SW_SHOWNOACTIVATE);
    MSG m;
    for (DWORD end = GetTickCount() + 4000; (int)(end - GetTickCount()) > 0; ) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        Sleep(10);
    }
    return 0;
}
