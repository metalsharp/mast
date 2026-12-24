// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/gui.c: an ordinary Win32 program with windows, the built-in controls, a menu, accelerators, a dialog
// from a template, keyboard input, the clipboard and GDI. It checks what each answers, and keeps pictures of its
// windows as BMP files beside itself, which tests/gui/run.sh makes PNGs of.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define IDM_NEW 101
#define IDM_OPEN 102
#define IDM_QUIT 103
#define IDM_WRAP 201
#define IDM_ABOUT 301
#define IDD_FORM 400
#define IDC_NAME 401
#define IDC_AGE 402
#define IDC_KIND 403
#define IDC_LIST 404
#define IDC_SURE 405
#define IDC_ONE 406
#define IDC_TWO 407

#define ID_PUSH 1001
#define ID_CHECK 1002
#define ID_RADIO1 1003
#define ID_RADIO2 1004
#define ID_GROUP 1005
#define ID_LABEL 1006
#define ID_EDIT 1007
#define ID_MEMO 1008
#define ID_LIST 1009
#define ID_DROP 1010
#define ID_PICK 1011
#define ID_BAR 1012

static int checks, failures;
static HWND main_window, edit, memo, list, drop, pick, bar, push, check, radio1, radio2;
static HINSTANCE instance;
static int commands[1000], clicked, painted;
static wchar_t dir[MAX_PATH];

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)

/// The messages waiting, handled, with accelerators of the main window and the keys of a dialog that is active,
/// as a program's own loop does while a dialog is up.
static HACCEL accelerators;
static void pump(void) {
    MSG m;
    for (int round = 0; round < 4; round++) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); return; }
            HWND active = GetActiveWindow();
            if (active && active != main_window && IsDialogMessageW(active, &m)) continue;
            if (accelerators && TranslateAcceleratorW(main_window, accelerators, &m)) continue;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        Sleep(5);
    }
}

/// A picture of a window as a 32-bit BMP beside the program.
static void snap(HWND w, const wchar_t *name) {
    RECT r;
    GetWindowRect(w, &r);
    int cx = r.right - r.left, cy = r.bottom - r.top;
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = cx;
    bi.bmiHeader.biHeight = -cy;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(dc, b);
    BOOL ok = PrintWindow(w, dc, 0);
    CHECK(ok, "PrintWindow %ls", name);
    GdiFlush();
    wchar_t path[MAX_PATH];
    swprintf(path, MAX_PATH, L"%ls%ls.bmp", dir, name);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(f != INVALID_HANDLE_VALUE, "CreateFile %ls: %lu", path, GetLastError());
    if (f != INVALID_HANDLE_VALUE) {
        BITMAPFILEHEADER fh = { 0 };
        DWORD size = (DWORD)cx * cy * 4, done;
        fh.bfType = 0x4D42;
        fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader;
        fh.bfSize = fh.bfOffBits + size;
        WriteFile(f, &fh, sizeof fh, &done, NULL);
        WriteFile(f, &bi.bmiHeader, sizeof bi.bmiHeader, &done, NULL);
        WriteFile(f, bits, size, &done, NULL);
        CloseHandle(f);
    }
    SelectObject(dc, old);
    DeleteObject(b);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
}

/// Keys as the user would type them: SendInput, then the messages they make.
static void key(WORD vk, int up) {
    INPUT in = { 0 };
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    CHECK(SendInput(1, &in, sizeof in) == 1, "SendInput %u", vk);
}
static void press(WORD vk) { key(vk, 0); key(vk, 1); pump(); }
static void chord(WORD mod, WORD vk) { key(mod, 0); key(vk, 0); key(vk, 1); key(mod, 1); pump(); }
static void type(const wchar_t *t) {
    for (; *t; t++) {
        INPUT in[2] = { 0 };
        in[0].type = in[1].type = INPUT_KEYBOARD;
        in[0].ki.wScan = in[1].ki.wScan = *t;
        in[0].ki.dwFlags = KEYEVENTF_UNICODE;
        in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof in[0]);
    }
    pump();
}
static int text_is(HWND w, const wchar_t *want) {
    wchar_t got[256];
    GetWindowTextW(w, got, 256);
    if (wcscmp(got, want)) { printf("  text: \"%ls\", not \"%ls\"\n", got, want); return 0; }
    return 1;
}

static LRESULT CALLBACK window_proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        struct { const wchar_t *cls, *text; DWORD style; int x, y, cx, cy, id; HWND *out; } c[] = {
            { L"BUTTON", L"&Push", BS_PUSHBUTTON | WS_TABSTOP, 10, 10, 90, 26, ID_PUSH, &push },
            { L"BUTTON", L"&Check", BS_AUTOCHECKBOX | WS_TABSTOP, 110, 14, 90, 20, ID_CHECK, &check },
            { L"BUTTON", L"Group", BS_GROUPBOX, 210, 4, 160, 70, ID_GROUP, NULL },
            { L"BUTTON", L"One", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 220, 22, 80, 20, ID_RADIO1, &radio1 },
            { L"BUTTON", L"Two", BS_AUTORADIOBUTTON, 220, 46, 80, 20, ID_RADIO2, &radio2 },
            { L"STATIC", L"A label:", SS_LEFT, 10, 48, 90, 18, ID_LABEL, NULL },
            { L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 10, 80, 190, 24, ID_EDIT, &edit },
            { L"EDIT", L"First line\r\nSecond line\r\nThird", ES_MULTILINE | ES_WANTRETURN | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
              10, 112, 190, 90, ID_MEMO, &memo },
            { L"LISTBOX", NULL, LBS_NOTIFY | LBS_SORT | WS_VSCROLL | WS_BORDER | WS_TABSTOP, 210, 80, 160, 122, ID_LIST, &list },
            { L"COMBOBOX", NULL, CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL | WS_TABSTOP, 380, 10, 160, 200, ID_DROP, &drop },
            { L"COMBOBOX", NULL, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 380, 46, 160, 200, ID_PICK, &pick },
            { L"SCROLLBAR", NULL, SBS_HORZ, 380, 90, 160, 18, ID_BAR, &bar },
        };
        for (unsigned i = 0; i < sizeof c / sizeof c[0]; i++) {
            HWND w = CreateWindowExW(i == 6 || i == 7 ? WS_EX_CLIENTEDGE : 0, c[i].cls, c[i].text, WS_CHILD | WS_VISIBLE | c[i].style,
                                     c[i].x, c[i].y, c[i].cx, c[i].cy, h, (HMENU)(INT_PTR)c[i].id, instance, NULL);
            CHECK(w != NULL, "CreateWindowEx %ls: %lu", c[i].cls, GetLastError());
            SendMessageW(w, WM_SETFONT, (WPARAM)font, 0);
            if (c[i].out) *c[i].out = w;
        }
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) < 1000 && HIWORD(wp) <= 1) commands[LOWORD(wp)]++;
        if (LOWORD(wp) == ID_PUSH && HIWORD(wp) == BN_CLICKED) clicked++;
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        HBRUSH b = CreateSolidBrush(RGB(30, 120, 220));
        HGDIOBJ ob = SelectObject(dc, b);
        HPEN p = CreatePen(PS_SOLID, 2, RGB(200, 40, 40));
        HGDIOBJ op = SelectObject(dc, p);
        Rectangle(dc, 380, 120, 440, 170);
        Ellipse(dc, 450, 120, 540, 170);
        POINT bz[4] = { { 380, 230 }, { 420, 180 }, { 500, 280 }, { 540, 230 } };
        PolyBezier(dc, bz, 4);
        MoveToEx(dc, 560, 200, NULL);
        AngleArc(dc, 590, 200, 25, 0.0f, 270.0f);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(20, 20, 20));
        TextOutW(dc, 10, 215, L"Painted by GDI", 14);
        SelectObject(dc, op); SelectObject(dc, ob);
        DeleteObject(p); DeleteObject(b);
        EndPaint(h, &ps);
        painted++;
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(7);
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

// The dialog: filled in at WM_INITDIALOG, then typed into by a timer's keys, as the user would.
static wchar_t form_name[64];
static int form_age, form_kind, form_sure, form_two, form_step, form_focus_after_tab, form_label_jump;
static void CALLBACK form_timer(HWND d, UINT m, UINT_PTR id, DWORD t) {
    (void)m; (void)t;
    // The keys pump messages, and a WM_TIMER among them would run the next step inside this one.
    static int busy;
    if (busy) return;
    busy = 1;
    switch (form_step++) {
    case 0:
        // The name has the focus: type, then Tab to the age.
        type(L"Ada");
        press(VK_TAB);
        form_focus_after_tab = GetDlgCtrlID(GetFocus());
        type(L"36");
        break;
    case 1:
        // Alt+N goes to the edit after its label; Space checks the box once it has the focus.
        chord(VK_MENU, 'N');
        form_label_jump = GetDlgCtrlID(GetFocus());
        SetFocus(GetDlgItem(d, IDC_SURE));
        press(VK_SPACE);
        SetFocus(GetDlgItem(d, IDC_ONE));
        press(VK_DOWN);
        break;
    case 2:
        snap(d, L"dialog");
        break;
    default:
        KillTimer(d, id);
        press(VK_RETURN);
    }
    busy = 0;
}
static INT_PTR CALLBACK form_proc(HWND d, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_INITDIALOG: {
        CHECK(lp == 1234, "WM_INITDIALOG lParam %lld", (long long)lp);
        HWND kind = GetDlgItem(d, IDC_KIND), lst = GetDlgItem(d, IDC_LIST);
        CHECK(kind && lst, "GetDlgItem");
        SendMessageW(kind, CB_ADDSTRING, 0, (LPARAM)L"Person");
        SendMessageW(kind, CB_ADDSTRING, 0, (LPARAM)L"Robot");
        SendMessageW(kind, CB_SETCURSEL, 1, 0);
        for (int i = 0; i < 12; i++) { wchar_t t[16]; swprintf(t, 16, L"Item %d", i); SendMessageW(lst, LB_ADDSTRING, 0, (LPARAM)t); }
        CheckRadioButton(d, IDC_ONE, IDC_TWO, IDC_ONE);
        SetTimer(d, 1, 30, form_timer);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            GetDlgItemTextW(d, IDC_NAME, form_name, 64);
            BOOL ok;
            form_age = GetDlgItemInt(d, IDC_AGE, &ok, FALSE);
            if (!ok) form_age = -1;
            form_kind = (int)SendDlgItemMessageW(d, IDC_KIND, CB_GETCURSEL, 0, 0);
            form_sure = IsDlgButtonChecked(d, IDC_SURE);
            form_two = IsDlgButtonChecked(d, IDC_TWO);
            EndDialog(d, LOWORD(wp));
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

static void test_basics(void) {
    wchar_t s[64];
    CHECK(LoadStringW(instance, 1, s, 64) == 13 && !wcscmp(s, L"Mast GUI test"), "LoadString: %ls", s);
    // With no room it gives the place of the text, and writes nothing beside that.
    struct { const wchar_t *at; void *next; } place = { NULL, (void *)1 };
    CHECK(LoadStringW(instance, 1, (LPWSTR)&place.at, 0) == 13 && place.at && !wcsncmp(place.at, L"Mast GUI test", 13) && place.next == (void *)1, "LoadString's place");
    RECT r = { 0, 0, 100, 50 }, q;
    CHECK(InflateRect(&r, 5, 5) && r.left == -5 && r.bottom == 55, "InflateRect");
    SetRect(&q, 0, 0, 10, 10);
    RECT u;
    CHECK(IntersectRect(&u, &r, &q) && u.right == 10, "IntersectRect");
    CHECK(GetSystemMetrics(SM_CXSCREEN) > 0 && GetSystemMetrics(SM_CYCAPTION) > 0, "GetSystemMetrics");
    CHECK(GetSysColor(COLOR_WINDOW) == RGB(255, 255, 255), "COLOR_WINDOW %06lx", (unsigned long)GetSysColor(COLOR_WINDOW));
}

static void test_gdi(void) {
    // Drawing into a bitmap, then reading the pixels back.
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP b = CreateCompatibleBitmap(screen, 64, 64);
    HGDIOBJ old = SelectObject(dc, b);
    RECT all = { 0, 0, 64, 64 };
    FillRect(dc, &all, (HBRUSH)GetStockObject(WHITE_BRUSH));
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    RECT box = { 8, 8, 24, 24 };
    FillRect(dc, &box, red);
    CHECK(GetPixel(dc, 10, 10) == RGB(255, 0, 0), "FillRect then GetPixel %06lx", (unsigned long)GetPixel(dc, 10, 10));
    CHECK(GetPixel(dc, 30, 30) == RGB(255, 255, 255), "white %06lx", (unsigned long)GetPixel(dc, 30, 30));
    SetPixel(dc, 40, 40, RGB(0, 0, 255));
    CHECK(GetPixel(dc, 40, 40) == RGB(0, 0, 255), "SetPixel");
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(0, 128, 0));
    SelectObject(dc, pen);
    MoveToEx(dc, 0, 50, NULL);
    LineTo(dc, 63, 50);
    CHECK(GetPixel(dc, 32, 50) == RGB(0, 128, 0), "LineTo %06lx", (unsigned long)GetPixel(dc, 32, 50));
    POINT cur;
    GetCurrentPositionEx(dc, &cur);
    CHECK(cur.x == 63 && cur.y == 50, "current position %ld,%ld", cur.x, cur.y);
    // A Bezier from (0,60) to (63,60) bowed up: its middle is above the line.
    POINT bz[4] = { { 0, 60 }, { 20, 40 }, { 43, 40 }, { 63, 60 } };
    PolyBezier(dc, bz, 4);
    CHECK(GetPixel(dc, 31, 45) == RGB(0, 128, 0) || GetPixel(dc, 32, 45) == RGB(0, 128, 0), "PolyBezier's middle");
    // Text: its extent, and pixels under it.
    SIZE size;
    HGDIOBJ of = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    CHECK(GetTextExtentPoint32W(dc, L"Hello", 5, &size) && size.cx > 15 && size.cy > 8, "GetTextExtentPoint32 %ldx%ld", size.cx, size.cy);
    TEXTMETRICW tm;
    CHECK(GetTextMetricsW(dc, &tm) && tm.tmHeight > 8 && tm.tmAveCharWidth > 3, "GetTextMetrics");
    SelectObject(dc, of);
    // Characters drawn upright in their cell: ink between the cell's top and the baseline, none outside the cell.
    for (int bottom_up = 0; bottom_up < 2; bottom_up++) {
        BITMAPINFO di = { 0 };
        di.bmiHeader.biSize = sizeof di.bmiHeader;
        di.bmiHeader.biWidth = 80; di.bmiHeader.biHeight = bottom_up ? 40 : -40; di.bmiHeader.biPlanes = 1; di.bmiHeader.biBitCount = 32;
        void *bits = NULL;
        HBITMAP section = CreateDIBSection(dc, &di, DIB_RGB_COLORS, &bits, NULL, 0);
        HDC tdc = CreateCompatibleDC(screen);
        HGDIOBJ was = SelectObject(tdc, bottom_up ? (HGDIOBJ)section : (HGDIOBJ)CreateCompatibleBitmap(screen, 80, 40));
        RECT cell = { 0, 0, 80, 40 };
        FillRect(tdc, &cell, (HBRUSH)GetStockObject(WHITE_BRUSH));
        SelectObject(tdc, GetStockObject(DEFAULT_GUI_FONT));
        GetTextMetricsW(tdc, &tm);
        TextOutW(tdc, 4, 10, L"HMH", 3);
        int above = 0, below = 0, outside = 0;
        for (int y = 0; y < 40; y++) for (int x = 0; x < 80; x++) {
            if (GetRValue(GetPixel(tdc, x, y)) >= 128) continue;
            if (y < 10 || y >= 10 + tm.tmHeight) outside++;
            else if (y < 10 + tm.tmAscent) above++; else below++;
        }
        CHECK(above > 20 && below == 0 && outside == 0, "TextOut's ink, %s: %d above the baseline, %d below, %d outside", bottom_up ? "bottom-up DIB" : "bitmap", above, below, outside);
        DeleteObject(SelectObject(tdc, was));
        DeleteDC(tdc);
        DeleteObject(section);
    }
    // GetDIBits of the bitmap.
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = 64; bi.bmiHeader.biHeight = -64; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    static DWORD px[64 * 64];
    SelectObject(dc, old);
    CHECK(GetDIBits(dc, b, 0, 64, px, &bi, DIB_RGB_COLORS) == 64, "GetDIBits");
    CHECK((px[10 * 64 + 10] & 0xFFFFFF) == 0xFF0000, "GetDIBits pixel %08lx", (unsigned long)px[10 * 64 + 10]);
    // Regions.
    HRGN a = CreateRectRgn(0, 0, 10, 10), c = CreateRectRgn(5, 5, 20, 20), both = CreateRectRgn(0, 0, 0, 0);
    CHECK(CombineRgn(both, a, c, RGN_OR) == COMPLEXREGION, "CombineRgn");
    CHECK(PtInRegion(both, 15, 15) && !PtInRegion(both, 15, 2), "PtInRegion");
    DeleteObject(a); DeleteObject(c); DeleteObject(both);
    DeleteObject(pen); DeleteObject(red);
    DeleteObject(b);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
}

static void test_controls(void) {
    // Edits.
    CHECK(SetWindowTextW(edit, L"hello") && text_is(edit, L"hello"), "edit text");
    SendMessageW(edit, EM_SETSEL, 0, -1);
    SendMessageW(edit, EM_REPLACESEL, TRUE, (LPARAM)L"world");
    CHECK(text_is(edit, L"world"), "EM_REPLACESEL");
    CHECK(SendMessageW(edit, EM_CANUNDO, 0, 0), "EM_CANUNDO");
    SendMessageW(edit, EM_UNDO, 0, 0);
    CHECK(text_is(edit, L"hello"), "EM_UNDO");
    CHECK(SendMessageW(memo, EM_GETLINECOUNT, 0, 0) == 3, "EM_GETLINECOUNT %lld", (long long)SendMessageW(memo, EM_GETLINECOUNT, 0, 0));
    CHECK(SendMessageW(memo, EM_LINEINDEX, 1, 0) == 12, "EM_LINEINDEX");
    CHECK(SendMessageW(memo, EM_LINELENGTH, 12, 0) == 11, "EM_LINELENGTH");
    wchar_t line[32] = { 32 };
    *(WORD *)line = 32;
    LRESULT n = SendMessageW(memo, EM_GETLINE, 2, (LPARAM)line);
    CHECK(n == 5 && !wcsncmp(line, L"Third", 5), "EM_GETLINE %lld", (long long)n);
    // Keys into the edit.
    SetFocus(edit);
    SetWindowTextW(edit, L"");
    type(L"Hi there");
    CHECK(text_is(edit, L"Hi there"), "typed text");
    press(VK_HOME);
    press(VK_DELETE);
    CHECK(text_is(edit, L"i there"), "Home, Delete");
    chord(VK_CONTROL, 'A');
    type(L"X");
    CHECK(text_is(edit, L"X"), "Ctrl+A then typing");
    press(VK_BACK);
    CHECK(text_is(edit, L""), "Backspace");
    // Buttons.
    clicked = 0;
    SendMessageW(push, BM_CLICK, 0, 0);
    pump();
    CHECK(clicked == 1, "BM_CLICK: %d", clicked);
    SendMessageW(check, BM_CLICK, 0, 0);
    CHECK(SendMessageW(check, BM_GETCHECK, 0, 0) == BST_CHECKED, "auto check box");
    SendMessageW(radio2, BM_CLICK, 0, 0);
    CHECK(SendMessageW(radio2, BM_GETCHECK, 0, 0) == BST_CHECKED && SendMessageW(radio1, BM_GETCHECK, 0, 0) == BST_UNCHECKED, "auto radio");
    // The list box, sorted.
    const wchar_t *items[] = { L"pear", L"apple", L"fig", L"banana" };
    for (int i = 0; i < 4; i++) SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)items[i]);
    CHECK(SendMessageW(list, LB_GETCOUNT, 0, 0) == 4, "LB_GETCOUNT");
    wchar_t t[32];
    SendMessageW(list, LB_GETTEXT, 0, (LPARAM)t);
    CHECK(!wcscmp(t, L"apple"), "LBS_SORT first: %ls", t);
    CHECK(SendMessageW(list, LB_FINDSTRING, -1, (LPARAM)L"fi") == 2, "LB_FINDSTRING");
    SendMessageW(list, LB_SETCURSEL, 3, 0);
    CHECK(SendMessageW(list, LB_GETCURSEL, 0, 0) == 3, "LB_SETCURSEL");
    SetFocus(list);
    press(VK_UP);
    CHECK(SendMessageW(list, LB_GETCURSEL, 0, 0) == 2, "list Up");
    // Combo boxes.
    for (int i = 0; i < 4; i++) { SendMessageW(drop, CB_ADDSTRING, 0, (LPARAM)items[i]); SendMessageW(pick, CB_ADDSTRING, 0, (LPARAM)items[i]); }
    SendMessageW(pick, CB_SETCURSEL, 2, 0);
    CHECK(text_is(pick, L"fig"), "drop-down list text");
    SetWindowTextW(drop, L"typed");
    CHECK(text_is(drop, L"typed"), "drop-down edit text");
    SendMessageW(drop, CB_SHOWDROPDOWN, TRUE, 0);
    pump();
    CHECK(SendMessageW(drop, CB_GETDROPPEDSTATE, 0, 0), "CB_SHOWDROPDOWN");
    snap(main_window, L"dropped");
    SendMessageW(drop, CB_SHOWDROPDOWN, FALSE, 0);
    pump();
    CHECK(!SendMessageW(drop, CB_GETDROPPEDSTATE, 0, 0), "closed");
    SetFocus(pick);
    press(VK_DOWN);
    CHECK(SendMessageW(pick, CB_GETCURSEL, 0, 0) == 3, "pick Down");
    // The scroll bar.
    SCROLLINFO si = { sizeof si, SIF_ALL, 0, 100, 10, 40, 0 };
    SetScrollInfo(bar, SB_CTL, &si, TRUE);
    SCROLLINFO got = { sizeof got, SIF_ALL };
    CHECK(GetScrollInfo(bar, SB_CTL, &got) && got.nPos == 40 && got.nPage == 10 && got.nMax == 100, "scroll info");
    CHECK(SetScrollPos(bar, SB_CTL, 95, TRUE) == 40 && GetScrollPos(bar, SB_CTL) == 91, "SetScrollPos stops at max - page + 1: %d", GetScrollPos(bar, SB_CTL));
}

static void test_menus(void) {
    HMENU m = GetMenu(main_window);
    CHECK(m && GetMenuItemCount(m) == 3, "menu bar");
    HMENU view = GetSubMenu(m, 1);
    CHECK(view && GetMenuState(view, IDM_WRAP, MF_BYCOMMAND) & MF_CHECKED, "checked item");
    CheckMenuItem(view, IDM_WRAP, MF_BYCOMMAND | MF_UNCHECKED);
    CHECK(!(GetMenuState(view, IDM_WRAP, MF_BYCOMMAND) & MF_CHECKED), "CheckMenuItem");
    wchar_t s[64];
    GetMenuStringW(m, 0, s, 64, MF_BYPOSITION);
    CHECK(!wcscmp(s, L"&File"), "GetMenuString %ls", s);
    HMENU zoom = GetSubMenu(view, 1);
    CHECK(zoom && (GetMenuState(zoom, 212, MF_BYCOMMAND) & MF_GRAYED), "grayed submenu item");
    MENUITEMINFOW mi = { sizeof mi, MIIM_STRING | MIIM_ID };
    wchar_t buf[32];
    mi.dwTypeData = buf; mi.cch = 32;
    CHECK(GetMenuItemInfoW(m, 2, TRUE, &mi) && !wcscmp(buf, L"&Help"), "GetMenuItemInfo");
    // Accelerators through the message loop.
    commands[IDM_NEW] = 0;
    SetFocus(main_window);
    chord(VK_CONTROL, 'N');
    CHECK(commands[IDM_NEW] == 1, "Ctrl+N accelerator: %d", commands[IDM_NEW]);
    press(VK_F1);
    CHECK(commands[IDM_ABOUT] == 1, "F1 accelerator");
    // A popup menu, chosen by its keys.
    HMENU popup = CreatePopupMenu();
    AppendMenuW(popup, MF_STRING, 501, L"&Alpha");
    AppendMenuW(popup, MF_STRING, 502, L"&Beta");
    PostMessageW(main_window, WM_KEYDOWN, VK_DOWN, 0);
    key(VK_DOWN, 0); key(VK_DOWN, 1); key(VK_RETURN, 0); key(VK_RETURN, 1);
    int chosen = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_NONOTIFY, 100, 100, 0, main_window, NULL);
    CHECK(chosen == 502, "TrackPopupMenu by keys: %d", chosen);
    DestroyMenu(popup);
    pump();
}

static void test_dialog(void) {
    INT_PTR r = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_FORM), main_window, form_proc, 1234);
    CHECK(r == IDOK, "DialogBoxParam: %lld, %lu", (long long)r, GetLastError());
    CHECK(form_focus_after_tab == IDC_AGE, "Tab to the age: %d", form_focus_after_tab);
    CHECK(!wcscmp(form_name, L"Ada"), "typed name: %ls", form_name);
    CHECK(form_age == 36, "typed age: %d", form_age);
    CHECK(form_label_jump == IDC_NAME, "Alt+N: %d", form_label_jump);
    CHECK(form_kind == 1, "combo kept: %d", form_kind);
    CHECK(form_sure, "Space checked the box");
    CHECK(form_two, "Down moved the radio");
    CHECK(IsWindowEnabled(main_window), "owner enabled again");
}

static void test_clipboard(void) {
    // Only with a private pasteboard: the user's own one isn't touched by tests.
    if (!GetEnvironmentVariableW(L"MAST_PASTEBOARD", NULL, 0)) { printf("clipboard: skipped without MAST_PASTEBOARD\n"); return; }
    CHECK(OpenClipboard(main_window), "OpenClipboard");
    CHECK(EmptyClipboard(), "EmptyClipboard");
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, 32);
    memcpy(GlobalLock(g), L"copy me\r\nline", 28);
    GlobalUnlock(g);
    CHECK(SetClipboardData(CF_UNICODETEXT, g) == g, "SetClipboardData");
    CHECK(CloseClipboard(), "CloseClipboard");
    CHECK(IsClipboardFormatAvailable(CF_TEXT), "CF_TEXT made from CF_UNICODETEXT");
    OpenClipboard(NULL);
    char *a = GlobalLock(GetClipboardData(CF_TEXT));
    CHECK(a && !strcmp(a, "copy me\r\nline"), "CF_TEXT: %s", a ? a : "(none)");
    CloseClipboard();
    SetWindowTextW(edit, L"");
    SendMessageW(edit, WM_PASTE, 0, 0);
    CHECK(text_is(edit, L"copy me"), "WM_PASTE stops at a single line's end");
    SetWindowTextW(edit, L"cut this");
    SendMessageW(edit, EM_SETSEL, 0, 3);
    SendMessageW(edit, WM_CUT, 0, 0);
    CHECK(text_is(edit, L" this"), "WM_CUT");
    OpenClipboard(NULL);
    wchar_t *w = GlobalLock(GetClipboardData(CF_UNICODETEXT));
    CHECK(w && !wcscmp(w, L"cut"), "cut text: %ls", w ? w : L"(none)");
    CloseClipboard();
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    instance = inst;
    setvbuf(stdout, NULL, _IONBF, 0);
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    wchar_t *slash = wcsrchr(dir, L'\\');
    if (slash) slash[1] = 0;
    test_basics();
    test_gdi();
    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = window_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszMenuName = MAKEINTRESOURCEW(1);
    wc.lpszClassName = L"MastGuiTest";
    CHECK(RegisterClassExW(&wc), "RegisterClassEx");
    main_window = CreateWindowExW(0, L"MastGuiTest", L"Mast GUI test", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 640, 330,
                                  NULL, NULL, inst, NULL);
    CHECK(main_window != NULL, "main window");
    accelerators = LoadAcceleratorsW(inst, MAKEINTRESOURCEW(1));
    CHECK(accelerators != NULL, "LoadAccelerators");
    ShowWindow(main_window, SW_SHOW);
    UpdateWindow(main_window);
    pump();
    CHECK(painted > 0, "WM_PAINT");
    snap(main_window, L"window");
    test_controls();
    test_menus();
    test_dialog();
    test_clipboard();
    snap(main_window, L"after");
    DestroyWindow(main_window);
    MSG m;
    int code = -1;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    code = (int)m.wParam;
    CHECK(code == 7, "WM_QUIT code %d", code);
    printf("gui: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
