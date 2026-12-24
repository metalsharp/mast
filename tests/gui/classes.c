// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/classes.c: a program that uses comctl32's classes without loading comctl32, as one does whose manifest
// names Common Controls 6 (7-Zip's installer, whose dialog has a progress bar): the class is found, and comctl32
// is loaded for it; and tooltips whose text their owners give. The exit code is the number of checks that failed.
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

static int failed;
#define CHECK(c, ...) do { if (!(c)) { failed++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* A tooltip whose text comes from TTN_GETDISPINFO, which the tool's window is asked for when it shows: Notepad++'s
   tab bar has one. */
static int asked, asked_id;
static LRESULT CALLBACK owner(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NOTIFY && ((NMHDR *)l)->code == LVN_GETDISPINFOW) {
        LVITEMW *it = &((NMLVDISPINFOW *)l)->item;
        static wchar_t text[32];
        if (it->mask & LVIF_TEXT) { wsprintfW(text, L"item %d column %d", it->iItem, it->iSubItem); it->pszText = text; }
        return 0;
    }
    if (m == WM_NOTIFY && ((NMHDR *)l)->code == TTN_GETDISPINFOW) {
        NMTTDISPINFOW *d = (NMTTDISPINFOW *)l;
        asked++; asked_id = (int)d->hdr.idFrom;
        d->lpszText = L"from the owner";
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void tooltips(void) {
    WNDCLASSW c = { 0 }; c.lpfnWndProc = owner; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"owner";
    RegisterClassW(&c);
    HWND parent = CreateWindowExW(0, L"owner", L"owner", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, c.hInstance, NULL);
    HWND child = CreateWindowExW(0, L"owner", L"", WS_CHILD | WS_VISIBLE, 10, 10, 50, 20, parent, NULL, c.hInstance, NULL);
    HWND tip = CreateWindowExW(WS_EX_TOPMOST, L"tooltips_class32", NULL, WS_POPUP | TTS_ALWAYSTIP, 0, 0, 0, 0, parent, NULL, c.hInstance, NULL);
    CHECK(tip != NULL, "a tooltip: %lu", GetLastError());
    if (!tip) return;
    /* The child is the tool: its parent is asked. */
    TOOLINFOW ti = { sizeof ti };
    ti.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
    ti.hwnd = parent; ti.uId = (UINT_PTR)child; ti.hinst = c.hInstance; ti.lpszText = LPSTR_TEXTCALLBACKW;
    CHECK(SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&ti), "TTM_ADDTOOLW of a window");
    SendMessageW(tip, TTM_TRACKPOSITION, 0, MAKELPARAM(40, 40));
    SendMessageW(tip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);
    CHECK(asked >= 1 && asked_id == (int)(INT_PTR)child, "TTN_GETDISPINFO to the parent of a window's tool: %d %x", asked, asked_id);
    CHECK(IsWindowVisible(tip), "the tooltip shown");
    SendMessageW(tip, TTM_TRACKACTIVATE, FALSE, (LPARAM)&ti);
    /* A tool by number: its hwnd is asked. */
    asked = 0;
    TOOLINFOW t2 = { sizeof t2 };
    t2.uFlags = TTF_TRACK | TTF_ABSOLUTE; t2.hwnd = parent; t2.uId = 7; t2.hinst = c.hInstance; t2.lpszText = LPSTR_TEXTCALLBACKW;
    SetRect(&t2.rect, 0, 0, 20, 20);
    CHECK(SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&t2), "TTM_ADDTOOLW of a number");
    SendMessageW(tip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&t2);
    CHECK(asked >= 1 && asked_id == 7, "TTN_GETDISPINFO to the tool's window: %d %d", asked, asked_id);
    SendMessageW(tip, TTM_TRACKACTIVATE, FALSE, (LPARAM)&t2);
    DestroyWindow(tip);
    DestroyWindow(parent);
}

/* Owner-drawn tabs: TCM_SETITEMSIZE gives their height, and their width only with TCS_FIXEDWIDTH; without it they are
   as wide as their labels and padding, as Notepad++'s, which leaves room for its close button that way. */
static void owner_drawn_tabs(void) {
    HWND parent = CreateWindowExW(0, L"owner", L"tabs", WS_OVERLAPPEDWINDOW, 0, 0, 600, 200, NULL, NULL, GetModuleHandleW(NULL), NULL);
    for (int fixed = 0; fixed < 2; fixed++) {
        HWND tab = CreateWindowExW(0, L"SysTabControl32", NULL, WS_CHILD | WS_VISIBLE | TCS_OWNERDRAWFIXED | (fixed ? TCS_FIXEDWIDTH : 0),
            0, 0, 580, 100, parent, NULL, GetModuleHandleW(NULL), NULL);
        SendMessageW(tab, TCM_SETITEMSIZE, 0, MAKELPARAM(60, 22));
        SendMessageW(tab, TCM_SETPADDING, 0, MAKELPARAM(16, 0));
        TCITEMW item = { TCIF_TEXT };
        item.pszText = L"a much longer label than the others";
        SendMessageW(tab, TCM_INSERTITEMW, 0, (LPARAM)&item);
        item.pszText = L"x";
        SendMessageW(tab, TCM_INSERTITEMW, 1, (LPARAM)&item);
        RECT a, b;
        SendMessageW(tab, TCM_GETITEMRECT, 0, (LPARAM)&a);
        SendMessageW(tab, TCM_GETITEMRECT, 1, (LPARAM)&b);
        if (fixed) CHECK(a.right - a.left == 60 && b.right - b.left == 60, "fixed-width owner-drawn tabs 60 wide: %ld %ld", a.right - a.left, b.right - b.left);
        else CHECK(a.right - a.left > 100 && b.right - b.left >= 32 && b.right - b.left < 80, "owner-drawn tabs as wide as their labels: %ld %ld", a.right - a.left, b.right - b.left);
        CHECK(a.bottom - a.top == 22, "owner-drawn tabs 22 high: %ld", a.bottom - a.top);
        DestroyWindow(tab);
    }
    DestroyWindow(parent);
}

/* The rectangle styles of statics, in the colours Microsoft Learn gives them. */
static void rectangles(void) {
    HWND parent = CreateWindowExW(0, L"owner", L"rects", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL, GetModuleHandleW(NULL), NULL);
    struct { DWORD style; int color; const char *name; } k[] = {
        { SS_BLACKRECT, COLOR_WINDOWFRAME, "SS_BLACKRECT" }, { SS_GRAYRECT, COLOR_BACKGROUND, "SS_GRAYRECT" }, { SS_WHITERECT, COLOR_WINDOW, "SS_WHITERECT" } };
    for (int i = 0; i < 3; i++) {
        HWND r = CreateWindowExW(0, L"Static", NULL, WS_CHILD | WS_VISIBLE | k[i].style, 10 + 70 * i, 10, 60, 30, parent, NULL, GetModuleHandleW(NULL), NULL);
        RedrawWindow(r, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
        HDC dc = GetDC(r); COLORREF c = GetPixel(dc, 30, 15); ReleaseDC(r, dc);
        CHECK(c == GetSysColor(k[i].color), "%s: %06lx, not %06lx", k[i].name, (unsigned long)c, (unsigned long)GetSysColor(k[i].color));
    }
    DestroyWindow(parent);
}

/* A group box made after what it groups, as PuTTY's: it draws its frame and caption, not over its inside. */
static void group_box(void) {
    HWND parent = CreateWindowExW(0, L"owner", L"group", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL, GetModuleHandleW(NULL), NULL);
    HWND black = CreateWindowExW(0, L"Static", NULL, WS_CHILD | WS_VISIBLE | SS_BLACKRECT, 40, 50, 60, 30, parent, NULL, GetModuleHandleW(NULL), NULL);
    CreateWindowExW(0, L"Button", L"A group", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 10, 10, 250, 120, parent, NULL, GetModuleHandleW(NULL), NULL);
    RedrawWindow(parent, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    HDC dc = GetDC(black);
    COLORREF c = GetPixel(dc, 30, 15);
    ReleaseDC(black, dc);
    /* SS_BLACKRECT is filled with the window frame's colour. */
    CHECK(c == GetSysColor(COLOR_WINDOWFRAME), "a control inside a later group box still shows: %06lx, not %06lx", (unsigned long)c, (unsigned long)GetSysColor(COLOR_WINDOWFRAME));
    DestroyWindow(parent);
}

/* A dialog of the program's own that lays out its controls at WM_SIZE, and makes them after CreateWindowEx: an overlapped window's
   first WM_SIZE comes as it is shown. A popup's and a child's come as they are made. */
static HWND late_child;
static int first_sizes;
static LRESULT CALLBACK first_size_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_SIZE) { first_sizes++; MoveWindow(late_child, 10, 10, LOWORD(l) - 20, HIWORD(l) - 20, TRUE); }
    return DefWindowProcW(h, m, w, l);
}
static void first_size(void) {
    WNDCLASSW c = {.lpfnWndProc = first_size_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"FirstSize"};
    RegisterClassW(&c);
    HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_DLGMODALFRAME, L"FirstSize", L"First size", WS_THICKFRAME, 60, 60, 640, 250, NULL, NULL, c.hInstance, NULL);
    int made = first_sizes;
    late_child = CreateWindowExW(0, L"EDIT", L"text", WS_CHILD, 0, 0, 0, 0, h, NULL, c.hInstance, NULL);
    MoveWindow(h, 100, 100, 640, 250, TRUE);
    ShowWindow(late_child, SW_SHOW);
    ShowWindow(h, SW_SHOW);
    RECT all, r;
    GetClientRect(h, &all); GetClientRect(late_child, &r);
    CHECK(made == 0 && first_sizes == 1 && r.right > 500 && r.right >= all.right - 24, "a first WM_SIZE: %d as it was made, %d after it was shown, the child %ld of %ld", made, first_sizes, r.right, all.right);
    ShowWindow(h, SW_HIDE); ShowWindow(h, SW_SHOW);
    CHECK(first_sizes == 1, "shown again, %d WM_SIZE", first_sizes);
    DestroyWindow(h);
    late_child = NULL; first_sizes = 0;
    h = CreateWindowExW(0, L"FirstSize", L"", WS_POPUP, 0, 0, 100, 100, NULL, NULL, c.hInstance, NULL);
    CHECK(first_sizes == 1, "a popup's WM_SIZE as it is made: %d", first_sizes);
    DestroyWindow(h);
}

/* SetWindowPlacement showing a hidden window: its WM_SIZE finds it visible, so its children measure as they are. */
static int sized, sized_visible;
static LRESULT CALLBACK placed(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_SIZE) { sized++; sized_visible = IsWindowVisible(h); }
    return DefWindowProcW(h, m, w, l);
}
static void placement(void) {
    WNDCLASSW c = { 0 }; c.lpfnWndProc = placed; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"placed";
    RegisterClassW(&c);
    HWND h = CreateWindowExW(0, L"placed", L"placed", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, c.hInstance, NULL);
    WINDOWPLACEMENT p = { sizeof p };
    GetWindowPlacement(h, &p);
    p.showCmd = SW_SHOWNORMAL;
    SetRect(&p.rcNormalPosition, 20, 30, 420, 330);
    sized = 0;
    CHECK(SetWindowPlacement(h, &p), "SetWindowPlacement");
    CHECK(sized >= 1 && sized_visible, "its WM_SIZE with the window shown: %d %d", sized, sized_visible);
    RECT r; GetWindowRect(h, &r);
    CHECK(IsWindowVisible(h) && r.right - r.left == 400 && r.bottom - r.top == 300, "shown at its size: %ldx%ld", r.right - r.left, r.bottom - r.top);
    DestroyWindow(h);
}

/* A list item whose text is LPSTR_TEXTCALLBACK, and whose other columns were never given text: they are asked for
   with LVN_GETDISPINFO too, as 7-Zip's File Manager has them. One given text keeps it. */
static void callback_columns(void) {
    HWND parent = CreateWindowExW(0, L"owner", L"owner", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, GetModuleHandleW(NULL), NULL);
    HWND list = CreateWindowExW(0, L"SysListView32", L"", WS_CHILD | WS_VISIBLE | LVS_REPORT, 0, 0, 280, 150, parent, NULL, NULL, NULL);
    LVCOLUMNW c = { LVCF_TEXT | LVCF_WIDTH }; c.cx = 80; c.pszText = L"a";
    for (int k = 0; k < 3; k++) SendMessageW(list, LVM_INSERTCOLUMNW, k, (LPARAM)&c);
    LVITEMW it = { LVIF_TEXT }; it.pszText = LPSTR_TEXTCALLBACKW;
    SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&it);
    LVITEMW plain = { LVIF_TEXT }; plain.iItem = 1; plain.pszText = L"plain";
    SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&plain);
    wchar_t got[64];
    LVITEMW get = { 0 }; get.pszText = got; get.cchTextMax = 64;
    get.iSubItem = 0; got[0] = 0; SendMessageW(list, LVM_GETITEMTEXTW, 0, (LPARAM)&get);
    CHECK(!lstrcmpW(got, L"item 0 column 0"), "the item's own text from its owner");
    get.iSubItem = 2; got[0] = 0; SendMessageW(list, LVM_GETITEMTEXTW, 0, (LPARAM)&get);
    CHECK(!lstrcmpW(got, L"item 0 column 2"), "a column never given text, from its owner");
    get.iSubItem = 1; get.pszText = L"set"; SendMessageW(list, LVM_SETITEMTEXTW, 0, (LPARAM)&get);
    get.pszText = got; got[0] = 0; SendMessageW(list, LVM_GETITEMTEXTW, 0, (LPARAM)&get);
    CHECK(!lstrcmpW(got, L"set"), "a column given text keeps it");
    get.iSubItem = 1; got[0] = 'x'; got[1] = 0; SendMessageW(list, LVM_GETITEMTEXTW, 1, (LPARAM)&get);
    CHECK(got[0] == 0, "a plain item's column, never given text, is empty");
    DestroyWindow(parent);
}

/* The keyboard focus of a window whose procedure keeps WM_ACTIVATE from DefWindowProc: it has it all the same, and a child
   that had it has it again. BeamNG asks GetFocus whether it is in front. */
static LRESULT CALLBACK keeper(HWND h, UINT m, WPARAM w, LPARAM l) { return m == WM_ACTIVATE ? 0 : DefWindowProcW(h, m, w, l); }
static void focus_of_active(void) {
    WNDCLASSW c = { 0 }; c.lpfnWndProc = keeper; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"keeper";
    RegisterClassW(&c);
    HWND a = CreateWindowExW(0, L"keeper", L"a", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, c.hInstance, NULL);
    HWND b = CreateWindowExW(0, L"keeper", L"b", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, c.hInstance, NULL);
    HWND child = CreateWindowExW(0, L"keeper", L"", WS_CHILD | WS_VISIBLE, 10, 10, 50, 20, a, NULL, c.hInstance, NULL);
    SetForegroundWindow(a);
    CHECK(GetActiveWindow() == a && GetFocus() == a, "the focus of a window made active: %p, not %p", GetFocus(), a);
    SetFocus(child);
    SetForegroundWindow(b);
    CHECK(GetFocus() == b, "the focus of the next: %p, not %p", GetFocus(), b);
    SetForegroundWindow(a);
    CHECK(GetFocus() == child, "the focus goes back to the child: %p, not %p", GetFocus(), child);
    DestroyWindow(b); DestroyWindow(a);
}

/* A window made minimized that gets a style without WS_MINIMIZE is minimized no more, as Mirror's Edge's becomes before
   its full screen. */
static void raised_by_style(void) {
    HWND a = CreateWindowExW(0, L"STATIC", L"a", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, GetModuleHandleW(NULL), NULL);
    ShowWindow(a, SW_SHOWMINIMIZED);
    CHECK(IsIconic(a), "a window shown minimized");
    SetWindowLongW(a, GWL_STYLE, WS_POPUP | WS_SYSMENU);
    CHECK(!IsIconic(a), "a style without WS_MINIMIZE");
    SetWindowPos(a, HWND_TOP, 0, 0, 400, 300, SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    WINDOWPLACEMENT p = { sizeof p };
    RECT r;
    GetWindowPlacement(a, &p);
    GetWindowRect(a, &r);
    CHECK(p.showCmd == SW_SHOWNORMAL && r.right - r.left == 400 && r.bottom - r.top == 300, "its placement: %u, %ld x %ld", p.showCmd, r.right - r.left, r.bottom - r.top);
    DestroyWindow(a);
}

/* An animated cursor in memory, which is how SDL 3 makes a program's cursors, and the same in a file. */
static DWORD put(BYTE *to, DWORD at, const void *from, DWORD n) { memcpy(to + at, from, n); return at + n; }
static void animated_cursor(void) {
    enum { SIDE = 32, PIXELS = SIDE * SIDE * 4, MASK = SIDE * 4 };
    static BYTE file[3 * (PIXELS + MASK + 200)];
    DWORD at = put(file, 0, "RIFF\0\0\0\0ACONanih", 16), n = 36;
    DWORD head[9] = { 36, 2, 2, 0, 0, 0, 0, 6, 1 };
    at = put(file, at, &n, 4); at = put(file, at, head, 36);
    DWORD rates[2] = { 6, 12 };
    n = 8; at = put(file, at, "rate", 4); at = put(file, at, &n, 4); at = put(file, at, rates, 8);
    DWORD image = 22 + 40 + PIXELS + MASK;
    n = 4 + 2 * (8 + image); at = put(file, at, "LIST", 4); at = put(file, at, &n, 4); at = put(file, at, "fram", 4);
    for (int k = 0; k < 2; k++) {
        at = put(file, at, "icon", 4); at = put(file, at, &image, 4);
        WORD dir[3] = { 0, 2, 1 }, hot[2] = { 3 + k, 5 };
        BYTE size[4] = { SIDE, SIDE, 0, 0 };
        DWORD where[2] = { 40 + PIXELS + MASK, 22 };
        at = put(file, at, dir, 6); at = put(file, at, size, 4); at = put(file, at, hot, 4); at = put(file, at, where, 8);
        BITMAPINFOHEADER b = { 40, SIDE, 2 * SIDE, 1, 32, 0, PIXELS + MASK };
        at = put(file, at, &b, 40);
        for (int i = 0; i < SIDE * SIDE; i++) { DWORD c = k ? 0xFF00FF00 : 0xFFFF0000; at = put(file, at, &c, 4); }
        at += MASK;
    }
    n = at - 8; memcpy(file + 4, &n, 4);
    HCURSOR c = (HCURSOR)CreateIconFromResourceEx(file, at, FALSE, 0x30000, SIDE, SIDE, 0);
    ICONINFO info;
    CHECK(c && GetIconInfo((HICON)c, &info) && !info.fIcon && info.xHotspot == 3 && info.yHotspot == 5, "an animated cursor in memory: %p, %lu", c, GetLastError());
    HDC dc = GetDC(NULL), m = CreateCompatibleDC(dc);
    SelectObject(m, CreateCompatibleBitmap(dc, SIDE, SIDE));
    CHECK(DrawIconEx(m, 0, 0, (HICON)c, 0, 0, 0, NULL, DI_NORMAL) && GetPixel(m, 9, 9) == RGB(255, 0, 0), "its first step: %06lx", GetPixel(m, 9, 9));
    CHECK(DrawIconEx(m, 0, 0, (HICON)c, 0, 0, 1, NULL, DI_NORMAL) && GetPixel(m, 9, 9) == RGB(0, 255, 0), "its second step: %06lx", GetPixel(m, 9, 9));
    CHECK(!DrawIconEx(m, 0, 0, (HICON)c, 0, 0, 2, NULL, DI_NORMAL), "a step that it doesn't have");
    HCURSOR before = SetCursor(c);
    CHECK(GetCursor() == c, "set");
    Sleep(300);
    SetCursor(before);
    HCURSOR copy = (HCURSOR)CopyIcon((HICON)c);
    CHECK(DestroyCursor(c) && copy && DrawIconEx(m, 0, 0, (HICON)copy, 0, 0, 1, NULL, DI_NORMAL) && GetPixel(m, 9, 9) == RGB(0, 255, 0), "a copy");
    DestroyCursor(copy);
    WCHAR path[MAX_PATH];
    GetTempPathW(MAX_PATH, path); lstrcatW(path, L"mast-test.ani");
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(f, file, at, &n, NULL); CloseHandle(f);
    c = LoadCursorFromFileW(path);
    CHECK(c && GetIconInfo((HICON)c, &info) && info.xHotspot == 3, "an animated cursor of a file: %lu", GetLastError());
    DeleteFileW(path);
    for (DWORD cut = 0; cut < at; cut += 37) { c = (HCURSOR)CreateIconFromResourceEx(file, cut, FALSE, 0x30000, 0, 0, 0); if (c) DestroyCursor(c); }
    DeleteDC(m); ReleaseDC(NULL, dc);
}

int main(void) {
    CHECK(GetModuleHandleW(L"comctl32.dll") == NULL, "comctl32 before a class of its");
    HWND bar = CreateWindowExW(0, L"msctls_progress32", L"", WS_POPUP, 0, 0, 100, 10, NULL, NULL, GetModuleHandleW(NULL), NULL);
    CHECK(bar != NULL, "a progress bar without comctl32 loaded: %lu", GetLastError());
    CHECK(GetModuleHandleW(L"comctl32.dll") != NULL, "comctl32 loaded for it");
    if (bar) {
        SendMessageW(bar, WM_USER + 1, 0, MAKELPARAM(0, 50)); // PBM_SETRANGE
        SendMessageW(bar, WM_USER + 2, 20, 0); // PBM_SETPOS
        CHECK(SendMessageW(bar, WM_USER + 8, 0, 0) == 20, "its position"); // PBM_GETPOS
        DestroyWindow(bar);
    }
    WNDCLASSW info;
    CHECK(GetClassInfoW(NULL, L"SysListView32", &info), "the other classes registered with it");
    CHECK(CreateWindowExW(0, L"NoSuchClass32", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, NULL, NULL) == NULL && GetLastError() == ERROR_CANNOT_FIND_WND_CLASS,
          "a class no one has: %lu", GetLastError());
    tooltips();
    owner_drawn_tabs();
    first_size();
    placement();
    rectangles();
    group_box();
    callback_columns();
    focus_of_active();
    raised_by_style();
    animated_cursor();
    printf("classes: %d failed\n", failed);
    return failed;
}
