// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/embedded.c: a program for MAST_WINDOWS_EMBED, see embed.m. Its main window is painted a colour that the
// size it gets chooses, so the caller can see the size arrived: green at 320 by 200, otherwise red. The keys typed
// to it go to a file named by its argument, with a line for each WM_SIZE and WM_ACTIVATE, and Escape ends it.

#include <windows.h>
#include <stdio.h>

static FILE *out;

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_SIZE:
        fprintf(out, "size %d %d\n", LOWORD(lp), HIWORD(lp));
        fflush(out);
        InvalidateRect(w, NULL, TRUE);
        return 0;
    case WM_ACTIVATE:
        fprintf(out, "activate %d\n", LOWORD(wp) != WA_INACTIVE);
        fflush(out);
        return 0;
    case WM_CHAR:
        if (wp == 27) { DestroyWindow(w); return 0; }
        fprintf(out, "char %c\n", (char)wp);
        fflush(out);
        return 0;
    case WM_LBUTTONDOWN:
        fprintf(out, "click %d %d\n", (short)LOWORD(lp), (short)HIWORD(lp));
        fflush(out);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT r;
        GetClientRect(w, &r);
        HBRUSH b = CreateSolidBrush(r.right == 320 && r.bottom == 200 ? RGB(0, 255, 0) : RGB(255, 0, 0));
        FillRect(dc, &r, b);
        DeleteObject(b);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_DESTROY:
        fprintf(out, "destroyed\n");
        fflush(out);
        PostQuitMessage(7);
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

int wmain(int argc, wchar_t **argv) {
    if (argc < 2) return 1;
    out = _wfopen(argv[1], L"w");
    if (!out) return 2;
    WNDCLASSW c = {0};
    c.lpfnWndProc = proc;
    c.hInstance = GetModuleHandleW(NULL);
    c.lpszClassName = L"Embedded";
    c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&c);
    HWND w = CreateWindowW(L"Embedded", L"Embedded", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 500, 400, NULL, NULL,
        c.hInstance, NULL);
    ShowWindow(w, SW_SHOW);
    UpdateWindow(w);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    fclose(out);
    return (int)msg.wParam;
}
