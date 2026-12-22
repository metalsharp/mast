// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window with controls, a dialog from a template, common controls and their notifications, for both kinds of processes.
// It prints what came, and leaves by itself.
#include <windows.h>
#include <commctrl.h>

static HANDLE out;
static void say(const char *format, ...) {
    char text[512];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
static int created, sized, painted, notified, drawn, measured, asked;
static HWND list, edit, button;

static LRESULT CALLBACK procedure(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_NCCREATE: {
        CREATESTRUCTW *c = (CREATESTRUCTW *)l;
        say("create %ls %ls %d %d %d\r\n", c->lpszClass, c->lpszName, c->cx, c->cy, (int)(INT_PTR)c->lpCreateParams);
        break;
    }
    case WM_CREATE: created++; break;
    case WM_WINDOWPOSCHANGED: { WINDOWPOS *p = (WINDOWPOS *)l; if (p->hwnd == h) sized++; break; }
    case WM_GETMINMAXINFO: { MINMAXINFO *i = (MINMAXINFO *)l; i->ptMinTrackSize.x = 200; asked++; break; }
    case WM_MEASUREITEM: { MEASUREITEMSTRUCT *i = (MEASUREITEMSTRUCT *)l; measured++; i->itemHeight = 20; return TRUE; }
    case WM_DRAWITEM: { DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l; drawn++; FillRect(d->hDC, &d->rcItem, (HBRUSH)(COLOR_HIGHLIGHT + 1)); return TRUE; }
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR *)l;
        if (n->code == LVN_GETDISPINFOW) {
            NMLVDISPINFOW *i = (NMLVDISPINFOW *)l;
            if (i->item.mask & LVIF_TEXT) wsprintfW(i->item.pszText, L"row %d", i->item.iItem);
            notified++;
        }
        break;
    }
    case WM_PAINT: {
        PAINTSTRUCT p;
        HDC dc = BeginPaint(h, &p);
        TextOutW(dc, 10, 200, L"A 32-bit window", 15);
        EndPaint(h, &p);
        painted++;
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(7); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static INT_PTR CALLBACK dialog(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) {
        wchar_t text[32];
        GetDlgItemTextW(h, 5, text, 32);
        say("dialog %d %ls\r\n", (int)l, text);
        SetDlgItemInt(h, 6, 321, FALSE);
        SetTimer(h, 1, 300, NULL);
        return TRUE;
    }
    if (m == WM_TIMER) { BOOL ok; EndDialog(h, GetDlgItemInt(h, 6, &ok, FALSE)); return TRUE; }
    return FALSE;
}
static BOOL CALLBACK count(HWND h, LPARAM l) { (void)h; ++*(int *)l; return TRUE; }

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    INITCOMMONCONTROLSEX all = {sizeof all, ICC_WIN95_CLASSES};
    InitCommonControlsEx(&all);
    WNDCLASSEXW c = {sizeof c};
    c.lpfnWndProc = procedure;
    c.hInstance = GetModuleHandleW(NULL);
    c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"NarrowWindow";
    say("class %d\r\n", RegisterClassExW(&c) != 0);
    HWND h = CreateWindowExW(0, L"NarrowWindow", L"Narrow", WS_OVERLAPPEDWINDOW, 100, 100, 420, 340, NULL, NULL, c.hInstance, (void *)55);
    edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"words", WS_CHILD | WS_VISIBLE, 10, 10, 180, 24, h, (HMENU)1, c.hInstance, NULL);
    button = CreateWindowExW(0, L"BUTTON", L"Drawn", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 200, 10, 80, 24, h, (HMENU)2, c.hInstance, NULL);
    list = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT, 10, 45, 280, 140, h, (HMENU)3, c.hInstance, NULL);
    LVCOLUMNW column = {LVCF_TEXT | LVCF_WIDTH, 0, 120, L"Name"};
    SendMessageW(list, LVM_INSERTCOLUMNW, 0, (LPARAM)&column);
    for (int i = 0; i < 3; i++) {
        LVITEMW item = {LVIF_TEXT, i, 0};
        item.pszText = i == 1 ? LPSTR_TEXTCALLBACKW : L"fixed";
        SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&item);
    }
    wchar_t text[64] = L"";
    LVITEMW item = {LVIF_TEXT, 1, 0};
    item.pszText = text;
    item.cchTextMax = 64;
    int n = (int)SendMessageW(list, LVM_GETITEMTEXTW, 1, (LPARAM)&item);
    say("list %d %d %ls\r\n", (int)SendMessageW(list, LVM_GETITEMCOUNT, 0, 0), n, item.pszText);
    GetWindowTextW(edit, text, 64);
    SendMessageW(edit, EM_REPLACESEL, 0, (LPARAM)L"more ");
    wchar_t now[64];
    GetWindowTextW(edit, now, 64);
    say("edit %ls %ls %d\r\n", text, now, (int)SendMessageW(edit, WM_GETTEXTLENGTH, 0, 0));
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);
    int children = 0;
    EnumChildWindows(h, count, (LPARAM)&children);
    RECT r;
    GetClientRect(list, &r);
    say("children %d, list %d x %d\r\n", children, (int)r.right, (int)r.bottom);
    // A dialog's template in memory: a text and an edit control.
    static WORD words[256];
    WORD *p = words;
    DLGTEMPLATE t = {WS_POPUP | WS_CAPTION | WS_VISIBLE | DS_MODALFRAME, 0, 2, 20, 20, 120, 60};
#define PUT(value) do { *(__typeof__(value) *)p = (value); p += sizeof(value) / 2; } while (0)
#define TEXT_OF(s) do { const wchar_t *q = s; do *p++ = *q; while (*q++); } while (0)
#define ALIGN() do { while ((UINT_PTR)p & 3) *p++ = 0; } while (0)
    PUT(t); *p++ = 0; *p++ = 0; TEXT_OF(L"A dialog");
    ALIGN(); DLGITEMTEMPLATE a = {WS_CHILD | WS_VISIBLE, 0, 5, 5, 80, 10, 5}; PUT(a); *p++ = 0xFFFF; *p++ = 0x82; TEXT_OF(L"a label"); *p++ = 0;
    ALIGN(); DLGITEMTEMPLATE b = {WS_CHILD | WS_VISIBLE | WS_BORDER, 0, 5, 20, 80, 12, 6}; PUT(b); *p++ = 0xFFFF; *p++ = 0x81; TEXT_OF(L""); *p++ = 0;
    say("ended %d\r\n", (int)DialogBoxIndirectParamW(c.hInstance, (DLGTEMPLATE *)words, h, dialog, 99));
    SetTimer(h, 9, 1500, NULL);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_TIMER && m.hwnd == h) DestroyWindow(h);
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    say("counts %d %d %d %d %d, quit %d\r\n", created, sized > 0, painted > 0, drawn > 0, notified > 0, (int)m.wParam);
    ExitProcess(m.wParam);
}
