// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/comctl.c: an ordinary Win32 program with comctl32's controls: toolbar, status bar, list view, tree view,
// tabs, ComboBoxEx, rebar, IP address, SysLink, month calendar, date and time picker, animation, property sheets,
// wizards and task dialogs. It checks what each answers, drives some by the keyboard and the mouse, and keeps a
// picture of its window as comctl.bmp beside itself.
#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <prsht.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#ifndef LM_GETIDEALSIZE
#define LM_GETIDEALSIZE LM_GETIDEALHEIGHT
#endif

static int checks, failures;
static HWND main_window;
static HINSTANCE instance;
static wchar_t dir[MAX_PATH];
static int commands[0x10000];
static UINT last_notify[64];
static int notify_count;

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)

static void pump(void) {
    MSG m;
    for (int round = 0; round < 4; round++) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); return; }
            HWND active = GetActiveWindow();
            if (active && active != main_window && IsDialogMessageW(active, &m)) continue;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        Sleep(5);
    }
}
static void key(WORD vk, int up) {
    INPUT in = { 0 };
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    SendInput(1, &in, sizeof in);
}
static void press(WORD vk) { key(vk, 0); key(vk, 1); pump(); }
/// A click at a point of a window's client area, as the user's mouse makes it.
static void click(HWND w, int x, int y) {
    POINT p = { x, y };
    ClientToScreen(w, &p);
    int sx = GetSystemMetrics(SM_CXVIRTUALSCREEN), sy = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    int ox = GetSystemMetrics(SM_XVIRTUALSCREEN), oy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    INPUT in[3] = { 0 };
    for (int i = 0; i < 3; i++) {
        in[i].type = INPUT_MOUSE;
        in[i].mi.dx = (LONG)(((p.x - ox) * 65536LL + sx / 2) / sx);
        in[i].mi.dy = (LONG)(((p.y - oy) * 65536LL + sy / 2) / sy);
        in[i].mi.dwFlags = MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    }
    in[0].mi.dwFlags |= MOUSEEVENTF_MOVE;
    in[1].mi.dwFlags |= MOUSEEVENTF_LEFTDOWN;
    in[2].mi.dwFlags |= MOUSEEVENTF_LEFTUP;
    SendInput(3, in, sizeof in[0]);
    pump();
}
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
    CHECK(PrintWindow(w, dc, 0), "PrintWindow %ls", name);
    GdiFlush();
    wchar_t path[MAX_PATH];
    swprintf(path, MAX_PATH, L"%ls%ls.bmp", dir, name);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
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

static LRESULT CALLBACK window_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_COMMAND: commands[LOWORD(wp)]++; return 0;
    case WM_NOTIFY: {
        NMHDR *h = (NMHDR *)lp;
        if (notify_count < 64) last_notify[notify_count++] = h->code;
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(7); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
static int notified(UINT code) { for (int i = 0; i < notify_count; i++) if (last_notify[i] == code) return 1; return 0; }
static HWND make(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int cx, int cy, int id) {
    HWND h = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, cx, cy, main_window, (HMENU)(INT_PTR)id, instance, NULL);
    CHECK(h != NULL, "create %ls: %lu", cls, GetLastError());
    return h;
}

static void test_bars(void) {
    // A toolbar of three buttons, one of them a check button.
    HWND tb = make(TOOLBARCLASSNAMEW, L"", TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_TOP, 0, 0, 0, 0, 2001);
    SendMessageW(tb, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    TBADDBITMAP ab = { HINST_COMMCTRL, IDB_STD_SMALL_COLOR };
    SendMessageW(tb, TB_ADDBITMAP, 0, (LPARAM)&ab);
    TBBUTTON b[3] = {
        { STD_FILENEW, 3001, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, (INT_PTR)L"New" },
        { STD_FILEOPEN, 3002, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, (INT_PTR)L"Open" },
        { STD_FILESAVE, 3003, TBSTATE_ENABLED, BTNS_CHECK, { 0 }, 0, (INT_PTR)L"Save" },
    };
    CHECK(SendMessageW(tb, TB_ADDBUTTONSW, 3, (LPARAM)b), "TB_ADDBUTTONS");
    SendMessageW(tb, TB_AUTOSIZE, 0, 0);
    CHECK(SendMessageW(tb, TB_BUTTONCOUNT, 0, 0) == 3, "TB_BUTTONCOUNT");
    SendMessageW(tb, TB_CHECKBUTTON, 3003, TRUE);
    CHECK(SendMessageW(tb, TB_ISBUTTONCHECKED, 3003, 0), "TB_ISBUTTONCHECKED");
    SendMessageW(tb, TB_ENABLEBUTTON, 3002, FALSE);
    CHECK(!SendMessageW(tb, TB_ISBUTTONENABLED, 3002, 0), "TB_ENABLEBUTTON");
    SendMessageW(tb, TB_ENABLEBUTTON, 3002, TRUE);
    RECT r;
    CHECK(SendMessageW(tb, TB_GETITEMRECT, 0, (LPARAM)&r) && r.right > r.left && r.bottom > r.top, "TB_GETITEMRECT");
    click(tb, (r.left + r.right) / 2, (r.top + r.bottom) / 2);
    CHECK(commands[3001] == 1, "toolbar click: %d", commands[3001]);
    // A status bar of three parts.
    HWND sb = make(STATUSCLASSNAMEW, L"", SBARS_SIZEGRIP, 0, 0, 0, 0, 2002);
    int parts[3] = { 120, 240, -1 };
    CHECK(SendMessageW(sb, SB_SETPARTS, 3, (LPARAM)parts), "SB_SETPARTS");
    SendMessageW(sb, SB_SETTEXTW, 1, (LPARAM)L"Ready");
    wchar_t t[32] = { 0 };
    LRESULT got = SendMessageW(sb, SB_GETTEXTW, 1, (LPARAM)t);
    CHECK(LOWORD(got) == 5 && !wcscmp(t, L"Ready"), "SB_GETTEXT %ls", t);
    CHECK(SendMessageW(sb, SB_GETPARTS, 0, 0) == 3, "SB_GETPARTS");
    // A rebar band holding a ComboBoxEx.
    HWND rb = make(REBARCLASSNAMEW, L"", RBS_VARHEIGHT | CCS_NODIVIDER | CCS_NOPARENTALIGN, 0, 40, 400, 32, 2003);
    HWND cx = CreateWindowExW(0, WC_COMBOBOXEXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWN, 0, 0, 200, 150, rb, (HMENU)2004, instance, NULL);
    CHECK(cx != NULL, "ComboBoxEx");
    COMBOBOXEXITEMW ci = { CBEIF_TEXT };
    for (int i = 0; i < 3; i++) { wchar_t s[16]; swprintf(s, 16, L"Path %d", i); ci.iItem = i; ci.pszText = s; SendMessageW(cx, CBEM_INSERTITEMW, 0, (LPARAM)&ci); }
    CHECK(SendMessageW(cx, CB_GETCOUNT, 0, 0) == 3, "CBEM_INSERTITEM count");
    wchar_t s2[32] = { 0 };
    COMBOBOXEXITEMW gi = { CBEIF_TEXT, 1 };
    gi.pszText = s2; gi.cchTextMax = 32;
    CHECK(SendMessageW(cx, CBEM_GETITEMW, 0, (LPARAM)&gi) && !wcscmp(s2, L"Path 1"), "CBEM_GETITEM %ls", s2);
    REBARBANDINFOW band = { sizeof band };
    band.fMask = RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_SIZE | RBBIM_STYLE | RBBIM_TEXT;
    band.fStyle = RBBS_GRIPPERALWAYS;
    band.lpText = L"Address";
    band.hwndChild = cx;
    band.cxMinChild = 100; band.cyMinChild = 22; band.cx = 300;
    CHECK(SendMessageW(rb, RB_INSERTBANDW, (WPARAM)-1, (LPARAM)&band), "RB_INSERTBAND");
    CHECK(SendMessageW(rb, RB_GETBANDCOUNT, 0, 0) == 1, "RB_GETBANDCOUNT");
    CHECK(GetParent(cx) == rb && IsWindowVisible(cx), "band child");
}

static int CALLBACK by_text(LPARAM a, LPARAM b, LPARAM extra) { (void)extra; return (int)(b - a); }
static void test_views(void) {
    // A list view in report view, sorted by its lParam.
    HWND lv = make(WC_LISTVIEWW, L"", LVS_REPORT | WS_BORDER, 0, 80, 300, 120, 2010);
    LVCOLUMNW col = { LVCF_TEXT | LVCF_WIDTH, 0, 120, (LPWSTR)L"Name" };
    CHECK(SendMessageW(lv, LVM_INSERTCOLUMNW, 0, (LPARAM)&col) == 0, "LVM_INSERTCOLUMN");
    col.pszText = (LPWSTR)L"Size";
    SendMessageW(lv, LVM_INSERTCOLUMNW, 1, (LPARAM)&col);
    for (int i = 0; i < 5; i++) {
        wchar_t s[16]; swprintf(s, 16, L"File %d", i);
        LVITEMW it = { LVIF_TEXT | LVIF_PARAM, i, 0 };
        it.pszText = s; it.lParam = i;
        CHECK(SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it) == i, "LVM_INSERTITEM %d", i);
        LVITEMW sub = { 0, i, 1 }; sub.pszText = (LPWSTR)L"1 KB";
        SendMessageW(lv, LVM_SETITEMTEXTW, i, (LPARAM)&sub);
    }
    CHECK(SendMessageW(lv, LVM_GETITEMCOUNT, 0, 0) == 5, "LVM_GETITEMCOUNT");
    SendMessageW(lv, LVM_SORTITEMS, 0, (LPARAM)by_text);
    wchar_t s[32] = { 0 };
    LVITEMW gt = { 0, 0, 0 }; gt.pszText = s; gt.cchTextMax = 32;
    SendMessageW(lv, LVM_GETITEMTEXTW, 0, (LPARAM)&gt);
    CHECK(!wcscmp(s, L"File 4"), "LVM_SORTITEMS first: %ls", s);
    LVFINDINFOW fi = { LVFI_STRING, L"File 2" };
    CHECK(SendMessageW(lv, LVM_FINDITEMW, (WPARAM)-1, (LPARAM)&fi) == 2, "LVM_FINDITEM");
    // A click selects; LVN_ITEMCHANGED goes to the parent.
    RECT r = { LVIR_BOUNDS };
    SendMessageW(lv, LVM_GETITEMRECT, 1, (LPARAM)&r);
    notify_count = 0;
    click(lv, r.left + 10, (r.top + r.bottom) / 2);
    CHECK(SendMessageW(lv, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED) == 1, "list view click selects");
    CHECK(notified(LVN_ITEMCHANGED), "LVN_ITEMCHANGED");
    // A tree of a root and two children.
    HWND tv = make(WC_TREEVIEWW, L"", TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | WS_BORDER, 310, 80, 200, 120, 2011);
    TVINSERTSTRUCTW ins = { TVI_ROOT, TVI_LAST };
    ins.item.mask = TVIF_TEXT; ins.item.pszText = (LPWSTR)L"Root";
    HTREEITEM root = (HTREEITEM)SendMessageW(tv, TVM_INSERTITEMW, 0, (LPARAM)&ins);
    CHECK(root != NULL, "TVM_INSERTITEM root");
    ins.hParent = root; ins.item.pszText = (LPWSTR)L"One";
    HTREEITEM one = (HTREEITEM)SendMessageW(tv, TVM_INSERTITEMW, 0, (LPARAM)&ins);
    ins.item.pszText = (LPWSTR)L"Two";
    SendMessageW(tv, TVM_INSERTITEMW, 0, (LPARAM)&ins);
    CHECK(SendMessageW(tv, TVM_GETCOUNT, 0, 0) == 3, "TVM_GETCOUNT");
    CHECK((HTREEITEM)SendMessageW(tv, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)root) == one, "TVGN_CHILD");
    CHECK(SendMessageW(tv, TVM_EXPAND, TVE_EXPAND, (LPARAM)root), "TVM_EXPAND");
    CHECK(SendMessageW(tv, TVM_SELECTITEM, TVGN_CARET, (LPARAM)one), "TVM_SELECTITEM");
    CHECK((HTREEITEM)SendMessageW(tv, TVM_GETNEXTITEM, TVGN_CARET, 0) == one, "TVGN_CARET");
    SetFocus(tv);
    press(VK_DOWN);
    wchar_t ts[16] = { 0 };
    TVITEMW ti = { TVIF_TEXT, (HTREEITEM)SendMessageW(tv, TVM_GETNEXTITEM, TVGN_CARET, 0) };
    ti.pszText = ts; ti.cchTextMax = 16;
    SendMessageW(tv, TVM_GETITEMW, 0, (LPARAM)&ti);
    CHECK(!wcscmp(ts, L"Two"), "tree Down: %ls", ts);
    // Tabs.
    HWND tab = make(WC_TABCONTROLW, L"", 0, 520, 80, 200, 60, 2012);
    TCITEMW tc = { TCIF_TEXT };
    tc.pszText = (LPWSTR)L"General"; SendMessageW(tab, TCM_INSERTITEMW, 0, (LPARAM)&tc);
    tc.pszText = (LPWSTR)L"Advanced"; SendMessageW(tab, TCM_INSERTITEMW, 1, (LPARAM)&tc);
    CHECK(SendMessageW(tab, TCM_GETITEMCOUNT, 0, 0) == 2, "TCM_GETITEMCOUNT");
    RECT tr;
    SendMessageW(tab, TCM_GETITEMRECT, 1, (LPARAM)&tr);
    click(tab, (tr.left + tr.right) / 2, (tr.top + tr.bottom) / 2);
    CHECK(SendMessageW(tab, TCM_GETCURSEL, 0, 0) == 1, "tab click: %d", (int)SendMessageW(tab, TCM_GETCURSEL, 0, 0));
}

static void test_fields(void) {
    // The IP address control.
    HWND ip = make(WC_IPADDRESSW, L"", 0, 0, 210, 150, 24, 2020);
    SendMessageW(ip, IPM_SETADDRESS, 0, MAKEIPADDRESS(192, 168, 1, 20));
    DWORD a = 0;
    CHECK(SendMessageW(ip, IPM_GETADDRESS, 0, (LPARAM)&a) == 4 && a == MAKEIPADDRESS(192, 168, 1, 20), "IPM_GETADDRESS %08lx", a);
    SendMessageW(ip, IPM_CLEARADDRESS, 0, 0);
    CHECK(SendMessageW(ip, IPM_ISBLANK, 0, 0), "IPM_ISBLANK");
    // SysLink.
    HWND link = make(WC_LINK, L"See <a href=\"https://example.com/\" id=\"home\">the page</a> or <a>this</a>.", 0, 160, 210, 260, 24, 2021);
    LITEM li = { LIF_ITEMINDEX | LIF_URL | LIF_ITEMID };
    li.iLink = 0;
    CHECK(SendMessageW(link, LM_GETITEM, 0, (LPARAM)&li) && !wcscmp(li.szUrl, L"https://example.com/") && !wcscmp(li.szID, L"home"), "LM_GETITEM %ls %ls", li.szUrl, li.szID);
    SIZE ideal = { 0 };
    CHECK(SendMessageW(link, LM_GETIDEALSIZE, 260, (LPARAM)&ideal) > 0, "LM_GETIDEALSIZE");
    // The month calendar: a date set is the date got, and a click on a day's cell picks it.
    HWND cal = make(MONTHCAL_CLASSW, L"", WS_BORDER, 0, 240, 0, 0, 2022);
    RECT need;
    CHECK(SendMessageW(cal, MCM_GETMINREQRECT, 0, (LPARAM)&need) && need.right > 100, "MCM_GETMINREQRECT %ld", need.right);
    SetWindowPos(cal, NULL, 0, 0, need.right, need.bottom, SWP_NOMOVE | SWP_NOZORDER);
    SYSTEMTIME st = { 2026, 12, 0, 21 };
    CHECK(SendMessageW(cal, MCM_SETCURSEL, 0, (LPARAM)&st), "MCM_SETCURSEL");
    SYSTEMTIME got = { 0 };
    CHECK(SendMessageW(cal, MCM_GETCURSEL, 0, (LPARAM)&got) && got.wYear == 2026 && got.wMonth == 12 && got.wDay == 21 && got.wDayOfWeek == 1, "MCM_GETCURSEL %d-%d-%d %d", got.wYear, got.wMonth, got.wDay, got.wDayOfWeek);
    MCGRIDINFO grid = { sizeof grid };
    grid.dwPart = MCGIP_CALENDARCELL; grid.dwFlags = MCGIF_DATE | MCGIF_RECT; grid.iCalendar = 0; grid.iRow = 2; grid.iCol = 3;
    CHECK(SendMessageW(cal, MCM_GETCALENDARGRIDINFO, 0, (LPARAM)&grid), "MCM_GETCALENDARGRIDINFO");
    notify_count = 0;
    click(cal, (grid.rc.left + grid.rc.right) / 2, (grid.rc.top + grid.rc.bottom) / 2);
    SendMessageW(cal, MCM_GETCURSEL, 0, (LPARAM)&got);
    CHECK(got.wDay == grid.stStart.wDay && got.wMonth == grid.stStart.wMonth, "calendar click: %d/%d, cell %d/%d", got.wMonth, got.wDay, grid.stStart.wMonth, grid.stStart.wDay);
    CHECK(notified(MCN_SELCHANGE) && notified(MCN_SELECT), "MCN_SELCHANGE and MCN_SELECT");
    MCHITTESTINFO hit = { sizeof hit };
    hit.pt.x = (grid.rc.left + grid.rc.right) / 2; hit.pt.y = (grid.rc.top + grid.rc.bottom) / 2;
    CHECK(SendMessageW(cal, MCM_HITTEST, 0, (LPARAM)&hit) == MCHT_CALENDARDATE && hit.st.wDay == grid.stStart.wDay, "MCM_HITTEST %x", hit.uHit);
    // The date and time picker: a format, a date, and the arrow keys.
    HWND dt = make(DATETIMEPICK_CLASSW, L"", DTS_SHORTDATEFORMAT, 300, 240, 160, 24, 2023);
    SendMessageW(dt, DTM_SETFORMATW, 0, (LPARAM)L"yyyy'-'MM'-'dd");
    SYSTEMTIME d = { 2026, 12, 1, 21, 9, 30, 0, 0 };
    CHECK(SendMessageW(dt, DTM_SETSYSTEMTIME, GDT_VALID, (LPARAM)&d), "DTM_SETSYSTEMTIME");
    wchar_t text[32] = { 0 };
    GetWindowTextW(dt, text, 32);
    CHECK(!wcscmp(text, L"2026-12-21"), "picker text: %ls", text);
    SetFocus(dt);
    notify_count = 0;
    press(VK_RIGHT); press(VK_RIGHT);
    press(VK_UP);
    SYSTEMTIME after = { 0 };
    CHECK(SendMessageW(dt, DTM_GETSYSTEMTIME, 0, (LPARAM)&after) == GDT_VALID && after.wDay == 22 && after.wMonth == 12, "picker Up on the day: %d-%d-%d", after.wYear, after.wMonth, after.wDay);
    CHECK(notified(DTN_DATETIMECHANGE), "DTN_DATETIMECHANGE");
    press('5');
    SendMessageW(dt, DTM_GETSYSTEMTIME, 0, (LPARAM)&after);
    CHECK(after.wDay == 5, "picker typed day: %d", after.wDay);
}

/// A tiny AVI of two 8-bit frames, 16 by 16, written beside the program.
static void write_avi(const wchar_t *path) {
    unsigned char buf[4096];
    unsigned char *p = buf;
#define U32(v) do { DWORD _v = (DWORD)(v); memcpy(p, &_v, 4); p += 4; } while (0)
#define U16(v) do { WORD _v = (WORD)(v); memcpy(p, &_v, 2); p += 2; } while (0)
#define CC(s) do { memcpy(p, s, 4); p += 4; } while (0)
    CC("RIFF"); unsigned char *riff = p; U32(0); CC("AVI ");
    CC("LIST"); unsigned char *hdrl = p; U32(0); CC("hdrl");
    CC("avih"); U32(56); U32(100000); U32(0); U32(0); U32(0x10); U32(2); U32(0); U32(1); U32(0); U32(16); U32(16); U32(0); U32(0); U32(0); U32(0);
    CC("LIST"); unsigned char *strl = p; U32(0); CC("strl");
    CC("strh"); U32(56); CC("vids"); CC("DIB "); U32(0); U16(0); U16(0); U32(0); U32(1); U32(10); U32(0); U32(2); U32(0); U32(0); U32(0); U16(0); U16(0); U16(16); U16(16);
    CC("strf"); U32(40 + 4 * 2); U32(40); U32(16); U32(16); U16(1); U16(8); U32(0); U32(256); U32(0); U32(0); U32(2); U32(0);
    U32(0x000000FF); U32(0x0000FF00);
    { DWORD v = (DWORD)(p - strl - 4); memcpy(strl, &v, 4); }
    { DWORD v = (DWORD)(p - hdrl - 4); memcpy(hdrl, &v, 4); }
    CC("LIST"); unsigned char *movi = p; U32(0); CC("movi");
    for (int f = 0; f < 2; f++) { CC("00db"); U32(256); memset(p, f, 256); p += 256; }
    { DWORD v = (DWORD)(p - movi - 4); memcpy(movi, &v, 4); }
    { DWORD v = (DWORD)(p - riff - 4); memcpy(riff, &v, 4); }
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD done;
    WriteFile(h, buf, (DWORD)(p - buf), &done, NULL);
    CloseHandle(h);
}
static void test_animate(void) {
    HWND an = make(ANIMATE_CLASSW, L"", ACS_TRANSPARENT, 480, 210, 0, 0, 2030);
    CHECK(!SendMessageW(an, ACM_OPENW, 0, (LPARAM)L"C:\\no such clip.avi"), "ACM_OPEN of a missing file");
    wchar_t path[MAX_PATH];
    swprintf(path, MAX_PATH, L"%lsclip.avi", dir);
    write_avi(path);
    CHECK(SendMessageW(an, ACM_OPENW, 0, (LPARAM)path), "ACM_OPEN of an AVI");
    RECT r;
    GetClientRect(an, &r);
    CHECK(r.right == 16 && r.bottom == 16, "the control takes the clip's size: %ld x %ld", r.right, r.bottom);
    CHECK(SendMessageW(an, ACM_PLAY, (WPARAM)-1, MAKELPARAM(0, -1)), "ACM_PLAY");
    CHECK(SendMessageW(an, ACM_ISPLAYING, 0, 0), "ACM_ISPLAYING");
    pump();
    CHECK(commands[2030] >= 0, "ACN_START");
    SendMessageW(an, ACM_STOP, 0, 0);
    CHECK(!SendMessageW(an, ACM_ISPLAYING, 0, 0), "ACM_STOP");
}

// Property sheets: two pages from templates in memory.
static int page_active[2], page_apply[2], page_init[2], wizard_finish, wizard_next;
static HWND sheet_window;
static INT_PTR CALLBACK page_proc(HWND d, UINT m, WPARAM wp, LPARAM lp) {
    (void)wp;
    if (m == WM_INITDIALOG) { int i = (int)((PROPSHEETPAGEW *)lp)->lParam; SetWindowLongPtrW(d, DWLP_USER, i); page_init[i]++; return TRUE; }
    if (m == WM_NOTIFY) {
        int i = (int)GetWindowLongPtrW(d, DWLP_USER);
        NMHDR *h = (NMHDR *)lp;
        sheet_window = h->hwndFrom;
        switch (h->code) {
        case PSN_SETACTIVE: page_active[i]++; SetWindowLongPtrW(d, DWLP_MSGRESULT, 0); return TRUE;
        case PSN_APPLY: page_apply[i]++; SetWindowLongPtrW(d, DWLP_MSGRESULT, PSNRET_NOERROR); return TRUE;
        case PSN_KILLACTIVE: SetWindowLongPtrW(d, DWLP_MSGRESULT, FALSE); return TRUE;
        case PSN_WIZNEXT: wizard_next++; SetWindowLongPtrW(d, DWLP_MSGRESULT, 0); return TRUE;
        case PSN_WIZFINISH: wizard_finish++; SetWindowLongPtrW(d, DWLP_MSGRESULT, 0); return TRUE;
        }
    }
    return FALSE;
}
static struct { DLGTEMPLATE t; WORD menu, cls, title; WORD pt; WCHAR face[13]; } page_template;
static void make_template(void) {
    // Disabled, as Visual C++ makes the templates of pages; the sheet has it enabled nevertheless.
    page_template.t.style = WS_CHILD | WS_DISABLED | DS_SETFONT | DS_CONTROL;
    page_template.t.cx = 200; page_template.t.cy = 120;
    page_template.pt = 8;
    wcscpy(page_template.face, L"MS Shell Dlg");
}
static int sheet_step, wizard_disabled;
static void CALLBACK sheet_timer(HWND w, UINT m, UINT_PTR id, DWORD t) {
    (void)w; (void)m; (void)t;
    static int busy;
    if (!sheet_window || busy) return;
    busy = 1;
    switch (sheet_step++) {
    case 0: PropSheet_SetCurSel(sheet_window, NULL, 1); break;
    case 1: snap(sheet_window, L"sheet"); break;
    default: KillTimer(NULL, id); PropSheet_PressButton(sheet_window, PSBTN_OK);
    }
    busy = 0;
}
static void CALLBACK wizard_timer(HWND w, UINT m, UINT_PTR id, DWORD t) {
    (void)w; (void)m; (void)t;
    static int busy;
    if (!sheet_window || busy) return;
    busy = 1;
    switch (sheet_step++) {
    case 0: PropSheet_SetWizButtons(sheet_window, wizard_disabled ? 0 : PSWIZB_NEXT); PropSheet_PressButton(sheet_window, PSBTN_NEXT); break;
    case 1: { HWND page = PropSheet_GetCurrentPageHwnd(sheet_window); CHECK(page && IsWindowEnabled(page), "a page of a disabled template takes clicks"); }
            PropSheet_SetWizButtons(sheet_window, PSWIZB_BACK | PSWIZB_FINISH); snap(sheet_window, L"wizard"); break;
    default: KillTimer(NULL, id); PropSheet_PressButton(sheet_window, PSBTN_FINISH);
    }
    busy = 0;
}
static void test_sheets(void) {
    make_template();
    PROPSHEETPAGEW pages[2] = { { sizeof(PROPSHEETPAGEW) }, { sizeof(PROPSHEETPAGEW) } };
    for (int i = 0; i < 2; i++) {
        pages[i].dwFlags = PSP_DLGINDIRECT | PSP_USETITLE;
        pages[i].hInstance = instance;
        pages[i].pResource = &page_template.t;
        pages[i].pszTitle = i ? L"Second" : L"First";
        pages[i].pfnDlgProc = page_proc;
        pages[i].lParam = i;
    }
    PROPSHEETHEADERW h = { sizeof h };
    h.dwFlags = PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW;
    h.hwndParent = main_window;
    h.hInstance = instance;
    h.pszCaption = L"Settings";
    h.nPages = 2;
    h.ppsp = pages;
    sheet_step = 0; sheet_window = NULL;
    UINT_PTR timer = SetTimer(NULL, 0, 40, sheet_timer);
    INT_PTR r = PropertySheetW(&h);
    KillTimer(NULL, timer);
    CHECK(r > 0, "PropertySheet: %lld", (long long)r);
    CHECK(page_init[0] == 1 && page_init[1] == 1, "pages made when shown: %d %d", page_init[0], page_init[1]);
    CHECK(page_active[0] == 1 && page_active[1] == 1, "PSN_SETACTIVE: %d %d", page_active[0], page_active[1]);
    CHECK(page_apply[0] == 1 && page_apply[1] == 1, "PSN_APPLY: %d %d", page_apply[0], page_apply[1]);
    // A wizard of the same pages, through CreatePropertySheetPage.
    HPROPSHEETPAGE hp[2] = { CreatePropertySheetPageW(&pages[0]), CreatePropertySheetPageW(&pages[1]) };
    CHECK(hp[0] && hp[1], "CreatePropertySheetPage");
    PROPSHEETHEADERW w = { sizeof w };
    w.dwFlags = PSH_WIZARD;
    w.hwndParent = main_window;
    w.hInstance = instance;
    w.nPages = 2;
    w.phpage = hp;
    memset(page_active, 0, sizeof page_active);
    sheet_step = 0; sheet_window = NULL;
    timer = SetTimer(NULL, 0, 40, wizard_timer);
    r = PropertySheetW(&w);
    KillTimer(NULL, timer);
    CHECK(r != 0 && r != -1, "wizard: %lld", (long long)r);
    CHECK(wizard_next == 1 && wizard_finish == 1, "PSN_WIZNEXT %d, PSN_WIZFINISH %d", wizard_next, wizard_finish);
    CHECK(page_active[1] == 1, "wizard's second page shown");
    // PSM_PRESSBUTTON goes on with the button disabled too, which DirectX's web setup counts on.
    for (int i = 0; i < 2; i++) hp[i] = CreatePropertySheetPageW(&pages[i]);
    memset(page_active, 0, sizeof page_active);
    wizard_next = wizard_finish = sheet_step = 0; sheet_window = NULL; wizard_disabled = 1;
    timer = SetTimer(NULL, 0, 40, wizard_timer);
    r = PropertySheetW(&w);
    KillTimer(NULL, timer);
    CHECK(r != 0 && r != -1 && wizard_next == 1 && wizard_finish == 1 && page_active[1] == 1, "a disabled Next that the program presses: %lld, %d, %d", (long long)r, wizard_next, wizard_finish);
}

// Task dialogs.
static int task_events[16];
static HRESULT CALLBACK task_callback(HWND w, UINT n, WPARAM wp, LPARAM lp, LONG_PTR data) {
    (void)lp;
    if (n < 16) task_events[n]++;
    CHECK(data == 42, "lpCallbackData");
    if (n == TDN_CREATED) {
        SendMessageW(w, TDM_CLICK_RADIO_BUTTON, 202, 0);
        SendMessageW(w, TDM_CLICK_VERIFICATION, TRUE, FALSE);
        SendMessageW(w, TDM_SET_ELEMENT_TEXT, TDE_CONTENT, (LPARAM)L"Changed content");
        snap(w, L"task");
        PostMessageW(w, TDM_CLICK_BUTTON, 101, 0);
    }
    // The first click is refused, and the dialog stays; the second ends it.
    if (n == TDN_BUTTON_CLICKED && wp == 101 && task_events[TDN_BUTTON_CLICKED] == 1) { PostMessageW(w, TDM_CLICK_BUTTON, 101, 0); return S_FALSE; }
    return S_OK;
}
static void CALLBACK task_timer(HWND w, UINT m, UINT_PTR id, DWORD t) {
    (void)w; (void)m; (void)t;
    // By its title: which window is active follows the Mac's, and another app may be in front.
    HWND a = FindWindowW(NULL, L"Question");
    if (a) { KillTimer(NULL, id); PostMessageW(a, WM_COMMAND, IDYES, 0); }
}
static void test_tasks(void) {
    TASKDIALOG_BUTTON buttons[2] = { { 101, L"Save\nKeep the changes" }, { 102, L"Discard" } };
    TASKDIALOG_BUTTON radios[2] = { { 201, L"Once" }, { 202, L"Always" } };
    TASKDIALOGCONFIG c = { sizeof c };
    c.hwndParent = main_window;
    c.hInstance = instance;
    c.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ENABLE_HYPERLINKS | TDF_ALLOW_DIALOG_CANCELLATION;
    c.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    c.pszWindowTitle = L"Task";
    c.pszMainIcon = TD_WARNING_ICON;
    c.pszMainInstruction = L"Save the changes?";
    c.pszContent = L"The file has <a href=\"x\">changes</a>.";
    c.cButtons = 2; c.pButtons = buttons;
    c.cRadioButtons = 2; c.pRadioButtons = radios;
    c.pszVerificationText = L"Don't ask again";
    c.pszFooter = L"Footer";
    c.pfCallback = task_callback;
    c.lpCallbackData = 42;
    int button = 0, radio = 0;
    BOOL verified = FALSE;
    HRESULT hr = TaskDialogIndirect(&c, &button, &radio, &verified);
    CHECK(hr == S_OK, "TaskDialogIndirect: %08lx", hr);
    CHECK(task_events[TDN_BUTTON_CLICKED] == 2, "refused click: %d", task_events[TDN_BUTTON_CLICKED]);
    CHECK(task_events[TDN_CREATED] == 1 && task_events[TDN_DIALOG_CONSTRUCTED] == 1 && task_events[TDN_DESTROYED] == 1, "TDN_ created %d constructed %d destroyed %d", task_events[TDN_CREATED], task_events[TDN_DIALOG_CONSTRUCTED], task_events[TDN_DESTROYED]);
    CHECK(task_events[TDN_RADIO_BUTTON_CLICKED] == 1 && radio == 202, "radio: %d", radio);
    CHECK(task_events[TDN_VERIFICATION_CLICKED] == 1 && verified, "verification");
    CHECK(button == 101, "button: %d", button);
    // TaskDialog, answered by a timer.
    UINT_PTR timer = SetTimer(NULL, 0, 40, task_timer);
    int pressed = 0;
    hr = TaskDialog(main_window, instance, L"Question", L"Go on?", L"Yes or no.", TDCBF_YES_BUTTON | TDCBF_NO_BUTTON, TD_INFORMATION_ICON, &pressed);
    KillTimer(NULL, timer);
    CHECK(hr == S_OK && pressed == IDYES, "TaskDialog: %08lx %d", hr, pressed);
}

/// Whether a part runs: all of them, or those that the command line names.
static PWSTR wanted;
static int part(const wchar_t *name) { return !wanted || !*wanted || wcsstr(wanted, name) != NULL; }

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev; (void)show;
    wanted = cmd;
    instance = inst;
    setvbuf(stdout, NULL, _IONBF, 0);
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    wchar_t *slash = wcsrchr(dir, L'\\');
    if (slash) slash[1] = 0;
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_WIN95_CLASSES | ICC_DATE_CLASSES | ICC_LINK_CLASS | ICC_INTERNET_CLASSES | ICC_USEREX_CLASSES | ICC_COOL_CLASSES | ICC_ANIMATE_CLASS };
    CHECK(InitCommonControlsEx(&icc), "InitCommonControlsEx");
    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = window_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"MastComctlTest";
    CHECK(RegisterClassExW(&wc), "RegisterClassEx");
    main_window = CreateWindowExW(0, L"MastComctlTest", L"Common controls", WS_OVERLAPPEDWINDOW, 40, 40, 760, 480, NULL, NULL, inst, NULL);
    CHECK(main_window != NULL, "main window");
    ShowWindow(main_window, SW_SHOW);
    UpdateWindow(main_window);
    pump();
    if (part(L"bars")) test_bars();
    if (part(L"views")) test_views();
    if (part(L"fields")) test_fields();
    if (part(L"animate")) test_animate();
    pump();
    snap(main_window, L"comctl");
    if (part(L"sheets")) test_sheets();
    if (part(L"tasks")) test_tasks();
    DestroyWindow(main_window);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    printf("comctl: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
