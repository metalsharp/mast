// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// WM_GETMINMAXINFO: when a window is asked, what it is asked with, and that its answer holds as it is made, sized, maximized and
// dragged by an edge; WM_SIZING and WM_MOVING.
#include <windows.h>
#include <stdio.h>

static int bad, asked, order, mode, sizing, moving;
static MINMAXINFO usual;
static RECT work;

static void is(const char *what, long a, long b) {
    if (a == b) return;
    bad++;
    printf("%s: %ld, not %ld\n", what, a, b);
}
static void size_is(const char *what, HWND h, int w, int t) {
    RECT r;
    GetWindowRect(h, &r);
    if (r.right - r.left == w && r.bottom - r.top == t) return;
    bad++;
    printf("%s: %ld x %ld, not %d x %d\n", what, r.right - r.left, r.bottom - r.top, w, t);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) order = order ? order : 2;
    if (m == WM_GETMINMAXINFO) {
        MINMAXINFO *i = (MINMAXINFO *)l;
        order = order ? order : 1;
        asked++;
        usual = *i;
        if (mode == 1) {
            i->ptMinTrackSize.x = 300; i->ptMinTrackSize.y = 200;
            i->ptMaxTrackSize.x = 600; i->ptMaxTrackSize.y = 500;
        }
        // As browsers and launchers that draw their own frame do, to leave the taskbar free.
        if (mode == 2) {
            i->ptMaxPosition.x = 40; i->ptMaxPosition.y = 50;
            i->ptMaxSize.x = 700; i->ptMaxSize.y = 510;
        }
        return 0;
    }
    if (m == WM_WINDOWPOSCHANGING && mode == 3) return 0;
    if (m == WM_SIZING) { sizing = (int)w; if (mode == 4) ((RECT *)l)->bottom = ((RECT *)l)->top + 333; return TRUE; }
    if (m == WM_MOVING) { moving++; return TRUE; }
    return DefWindowProcW(h, m, w, l);
}

static HWND make(DWORD style, int w, int h) {
    asked = order = 0;
    return CreateWindowExW(0, L"limits", L"Limits", style, 100, 100, w, h, 0, 0, GetModuleHandleW(0), 0);
}
// The mouse takes an edge, goes there, and lets go: the messages wait until the window follows it.
static void drag(HWND h, int part, int x, int y, int dx, int dy) {
    SetCursorPos(x, y);
    PostMessageW(h, WM_APP, x + dx, y + dy);
    PostMessageW(h, WM_MOUSEMOVE, 0, 0);
    PostMessageW(h, WM_LBUTTONUP, 0, 0);
    SendMessageW(h, WM_SYSCOMMAND, part, 0);
}
static WNDPROC before;
static LRESULT CALLBACK moves(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_APP) { SetCursorPos((int)w, (int)l); return 0; }
    return CallWindowProcW(before, h, m, w, l);
}

int main(void) {
    WNDCLASSW c = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"limits"};
    RECT r;
    RegisterClassW(&c);
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);

    // Asked first of all, with what GetSystemMetrics says.
    HWND h = make(WS_OVERLAPPEDWINDOW, 400, 300);
    is("asked before WM_NCCREATE", order, 1);
    is("SM_CXMINTRACK", usual.ptMinTrackSize.x, GetSystemMetrics(SM_CXMINTRACK));
    is("SM_CYMINTRACK", usual.ptMinTrackSize.y, GetSystemMetrics(SM_CYMINTRACK));
    is("SM_CXMAXTRACK", usual.ptMaxTrackSize.x, GetSystemMetrics(SM_CXMAXTRACK));
    is("SM_CYMAXTRACK", usual.ptMaxTrackSize.y, GetSystemMetrics(SM_CYMAXTRACK));
    size_is("made", h, 400, 300);
    asked = 0;
    SetWindowPos(h, 0, 5, 5, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    is("asked for a move", asked, 0);
    SetWindowPos(h, 0, 0, 0, 10, 10, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    is("asked for a size", asked > 0, 1);
    size_is("the usual smallest", h, GetSystemMetrics(SM_CXMINTRACK), GetSystemMetrics(SM_CYMINTRACK));
    mode = 1;
    SetWindowPos(h, 0, 0, 0, 10, 10, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    size_is("its smallest", h, 300, 200);
    MoveWindow(h, 100, 100, 900, 700, TRUE);
    size_is("its largest", h, 600, 500);
    // A program that keeps the message to itself has any size.
    mode = 3;
    MoveWindow(h, 100, 100, 50, 20, TRUE);
    size_is("without DefWindowProc", h, 50, 20);
    mode = 2;
    MoveWindow(h, 100, 100, 400, 300, TRUE);
    ShowWindow(h, SW_MAXIMIZE);
    GetWindowRect(h, &r);
    is("maximized left", r.left, 40); is("maximized top", r.top, 50);
    size_is("maximized where it said", h, 700, 510);
    ShowWindow(h, SW_RESTORE);
    size_is("restored", h, 400, 300);
    mode = 0;
    ShowWindow(h, SW_MAXIMIZE);
    size_is("maximized as usual", h, work.right - work.left, work.bottom - work.top);
    DestroyWindow(h);

    // One that is too small as it is made; popups without an edge aren't asked; one without a caption may be tiny.
    mode = 1;
    h = make(WS_OVERLAPPEDWINDOW, 20, 20);
    size_is("made too small", h, 300, 200);
    DestroyWindow(h);
    h = make(WS_POPUP, 20, 20);
    MoveWindow(h, 0, 0, 7, 8, FALSE);
    is("a popup is asked", asked, 0);
    size_is("a popup", h, 7, 8);
    DestroyWindow(h);
    mode = 0;
    h = make(WS_POPUP | WS_THICKFRAME, 20, 20);
    is("a popup with an edge is asked", asked > 0, 1);
    size_is("a popup with an edge", h, 20, 20);
    ShowWindow(h, SW_MAXIMIZE);
    size_is("without a caption", h, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    DestroyWindow(h);

    // By an edge: the other stays where it is.
    mode = 1;
    h = make(WS_POPUP | WS_THICKFRAME | WS_VISIBLE, 400, 300);
    before = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)moves);
    drag(h, SC_SIZE | WMSZ_LEFT, 100, 200, 350, 0);
    GetWindowRect(h, &r);
    is("WM_SIZING", sizing, WMSZ_LEFT);
    is("dragged right edge", r.right, 500); is("dragged left edge", r.left, 200);
    drag(h, SC_SIZE | WMSZ_BOTTOMRIGHT, 500, 400, 700, 700);
    GetWindowRect(h, &r);
    is("dragged corner x", r.right, 800); is("dragged corner y", r.bottom, 600);
    mode = 4;
    drag(h, SC_SIZE | WMSZ_BOTTOM, 500, 600, 0, -100);
    size_is("as WM_SIZING changed it", h, 600, 333);
    drag(h, SC_MOVE | 2, 300, 110, 30, 40);
    GetWindowRect(h, &r);
    is("WM_MOVING", moving > 0, 1); is("moved x", r.left, 230); is("moved y", r.top, 140);
    size_is("moved", h, 600, 333);
    DestroyWindow(h);
    printf("%d bits: a window's limits: %d wrong\n", (int)sizeof(void *) * 8, bad);
    return bad;
}
