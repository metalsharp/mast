// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window that another process draws in, as Chromium's does: each of its pictures has one color, and whoever reads the window,
// as the Mac's screen does, has to find one color too, and not the upper half of one picture and the lower half of the next.
// With `own` the window has a caption's style and draws its frame itself, as Steam's: the other process has to know that no title bar
// is above the picture, or it draws too far up, and what was there before stays at the bottom.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define W 900
#define H 700
static DWORD bits[W * H], got[W * H];
static BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB}};

static int draws(HWND h, HANDLE stop) {
    DWORD color = 0;
    // One picture more after the word to stop, so that the last is of a window that has its last size.
    for (int n = 0, last = 0; !last; n++) {
        last = WaitForSingleObject(stop, 0) == WAIT_OBJECT_0;
        color = (n % 250 + 1) * 0x10101;
        MSG m;
        for (int i = 0; i < W * H; i++) bits[i] = color;
        HDC dc = GetDC(h);
        SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, bits, &info, DIB_RGB_COLORS);
        ReleaseDC(h, dc);
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
    return color & 0xFF;
}

static LRESULT CALLBACK own_frame(HWND h, UINT m, WPARAM w, LPARAM l) { return m == WM_NCCALCSIZE && w ? 0 : DefWindowProcW(h, m, w, l); }

int main(int count, char **arguments) {
    SECURITY_ATTRIBUTES handed = {sizeof handed, 0, TRUE};
    if (count > 2) return draws((HWND)(ULONG_PTR)strtoull(arguments[1], 0, 16), (HANDLE)(ULONG_PTR)strtoull(arguments[2], 0, 16));
    int own = count == 2;
    WNDCLASSW c = {0, own ? own_frame : DefWindowProcW, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"shared"};
    RegisterClassW(&c);
    // Beside the screen and without the keyboard, so that whoever sits at the Mac isn't disturbed.
    HWND h = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"shared", L"Shared", own ? WS_OVERLAPPEDWINDOW : WS_POPUP | WS_VISIBLE, -5000, 60, W, H, 0, 0, c.hInstance, 0);
    if (own) SetWindowPos(h, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE);
    HANDLE stop = CreateEventW(&handed, TRUE, FALSE, 0);
    char line[2 * MAX_PATH], self[MAX_PATH];
    GetModuleFileNameA(0, self, sizeof self);
    snprintf(line, sizeof line, "\"%s\" %llx %llx", self, (unsigned long long)(ULONG_PTR)h, (unsigned long long)(ULONG_PTR)stop);
    STARTUPINFOA start = {sizeof start};
    PROCESS_INFORMATION p;
    if (!CreateProcessA(0, line, 0, 0, TRUE, 0, 0, 0, &start, &p)) return printf("no process: %lu\n", GetLastError()), 1;
    HDC memory = CreateCompatibleDC(0);
    void *at;
    HBITMAP b = CreateDIBSection(0, &info, DIB_RGB_COLORS, &at, 0, 0);
    SelectObject(memory, b);
    int read = 0, torn = 0, changed = 0;
    DWORD last = 0, end = GetTickCount() + 2500;
    while (GetTickCount() < end) {
        MSG m;
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        HDC dc = GetDC(h);
        BitBlt(memory, 0, 0, W, H, dc, 0, 0, SRCCOPY);
        ReleaseDC(h, dc);
        GdiFlush();
        memcpy(got, at, sizeof got);
        DWORD first = got[0] & 0xFFFFFF;
        int same = 1;
        for (int i = 0; i < W * H && same; i++) same = (got[i] & 0xFFFFFF) == first;
        read++;
        torn += !same;
        changed += first != last;
        last = first;
    }
    // The window gets another surface with each size, while the other process goes on drawing.
    for (int i = 0; i < 300; i++) {
        MSG m;
        SetWindowPos(h, 0, 0, 0, i % 2 ? W : W - 100 - i, i % 2 ? H : H / 2 + i, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
    SetEvent(stop);
    DWORD code = 0, wrong = 0;
    for (int i = 0; i < 1000 && WaitForSingleObject(p.hProcess, 10) == WAIT_TIMEOUT; i++) {
        MSG m;
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
    GetExitCodeProcess(p.hProcess, &code);
    HDC dc = GetDC(h);
    BitBlt(memory, 0, 0, W, H, dc, 0, 0, SRCCOPY);
    ReleaseDC(h, dc);
    GdiFlush();
    memcpy(got, at, sizeof got);
    for (int i = 0; i < W * H; i++) wrong += (got[i] & 0xFFFFFF) != code * 0x10101;
    if (wrong) printf("after its sizes %lu pixels aren't of the last picture, %lx\n", wrong, code);
    int bad = torn > 0 || changed < 20 || wrong > 0;
    printf("%d bits: a window that another process draws in%s: %d of %d pictures torn, %d different%s\n", (int)sizeof(void *) * 8, own ? ", with a frame of its own" : "", torn, read, changed, bad ? ", FAIL" : "");
    return bad;
}
