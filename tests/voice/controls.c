// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Standard controls, for what VoiceOver hears of them. A line on stdout for each thing that the program is told.
#define _WIN32_IE 0x0600
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

static HWND top, child[40];
static int count;
static HWND make(const wchar_t *class, const wchar_t *text, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, class, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, top, (HMENU)(INT_PTR)id, NULL, NULL);
    if (!c) { printf("no %ls\n", class); fflush(stdout); }
    child[count++] = c;
    return c;
}
static void say(const char *what, int id, int code) {
    wchar_t text[100] = L"";
    HWND c = GetDlgItem(top, id);
    if (c) GetWindowTextW(c, text, 100);
    printf("%s %d %d %ls\n", what, id, code, text);
    fflush(stdout);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND) {
        int id = LOWORD(w), code = HIWORD(w);
        // The focus comes and goes with the test's windows.
        if (l && (code == BN_SETFOCUS || code == BN_KILLFOCUS) && id < 20) return 0;
        if (id == 11 && (code == EN_SETFOCUS || code == EN_KILLFOCUS || code == EN_UPDATE)) return 0;
        say("command", id, code);
        if (id == 20 && code == BN_CLICKED) SetWindowTextW(GetDlgItem(h, 10), L"&Other name:");
        return 0;
    }
    if (m == WM_HSCROLL) { printf("scroll %d at %d\n", LOWORD(w), (int)SendMessageW((HWND)l, TBM_GETPOS, 0, 0)); fflush(stdout); return 0; }
    if (m == WM_NOTIFY) {
        NMHDR *n = (NMHDR *)l;
        if (n->code == TCN_SELCHANGE || n->code == NM_CLICK) { printf("notify %d %d\n", (int)n->idFrom, (int)n->code); fflush(stdout); }
        if (n->code == TVN_SELCHANGEDW) { printf("tree\n"); fflush(stdout); }
        if (n->code == LVN_ITEMCHANGED && (((NMLISTVIEW *)l)->uNewState & LVIS_SELECTED)) { printf("item %d\n", ((NMLISTVIEW *)l)->iItem); fflush(stdout); }
        return 0;
    }
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(h, m, w, l);
}
int main(void) {
    INITCOMMONCONTROLSEX all = { sizeof all, 0xFFFF };
    InitCommonControlsEx(&all);
    WNDCLASSW c = { 0 };
    c.lpfnWndProc = proc; c.lpszClassName = L"VoiceControls"; c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); c.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&c);
    HMENU bar = CreateMenu(), file = CreatePopupMenu(), more = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, 101, L"&Open...\tCtrl+O");
    AppendMenuW(file, MF_STRING | MF_GRAYED, 102, L"&Save");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING | MF_CHECKED, 103, L"&Read only");
    AppendMenuW(more, MF_STRING, 104, L"&About");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)file, L"&File");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)more, L"&Help");
    top = CreateWindowExW(0, L"VoiceControls", L"Voice controls", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 60, 60, 620, 520, NULL, bar, NULL, NULL);
    make(L"STATIC", L"&Name:", 0, 10, 10, 60, 20, 10);
    make(L"EDIT", L"Ada", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 80, 10, 120, 22, 11);
    make(L"STATIC", L"&Password:", 0, 210, 10, 70, 20, 12);
    make(L"EDIT", L"secret", WS_BORDER | WS_TABSTOP | ES_PASSWORD, 290, 10, 100, 22, 13);
    make(L"EDIT", L"one\r\ntwo\r\nthree", WS_BORDER | WS_TABSTOP | ES_MULTILINE | ES_WANTRETURN, 400, 10, 190, 60, 14);
    make(L"BUTTON", L"&OK", WS_TABSTOP, 10, 40, 80, 24, 20);
    HWND off = make(L"BUTTON", L"Not now", WS_TABSTOP, 100, 40, 80, 24, 21);
    EnableWindow(off, FALSE);
    make(L"BUTTON", L"&Loud", WS_TABSTOP | BS_AUTOCHECKBOX, 190, 40, 80, 24, 22);
    make(L"BUTTON", L"Colour", BS_GROUPBOX, 10, 70, 180, 50, 23);
    make(L"BUTTON", L"&Red", WS_GROUP | BS_AUTORADIOBUTTON, 20, 90, 70, 20, 24);
    make(L"BUTTON", L"&Blue", BS_AUTORADIOBUTTON, 100, 90, 70, 20, 25);
    CheckRadioButton(top, 24, 25, 24);
    make(L"STATIC", L"Fruit", WS_GROUP, 10, 130, 60, 18, 29);
    HWND list = make(L"LISTBOX", NULL, WS_BORDER | WS_TABSTOP | LBS_NOTIFY, 10, 150, 100, 60, 30);
    const wchar_t *fruit[] = { L"Apple", L"Pear", L"Plum" };
    for (int i = 0; i < 3; i++) SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)fruit[i]);
    SendMessageW(list, LB_SETCURSEL, 1, 0);
    make(L"STATIC", L"Size", 0, 120, 130, 60, 18, 31);
    HWND combo = make(L"COMBOBOX", NULL, WS_TABSTOP | CBS_DROPDOWNLIST, 120, 150, 100, 200, 32);
    SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)L"Small");
    SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)L"Large");
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
    make(L"STATIC", L"City", 0, 230, 130, 60, 18, 33);
    combo = make(L"COMBOBOX", NULL, WS_TABSTOP | CBS_DROPDOWN, 230, 150, 100, 200, 34);
    SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)L"Paris");
    SetWindowTextW(combo, L"Rome");
    make(L"STATIC", L"Volume", 0, 340, 130, 60, 18, 35);
    HWND slider = make(TRACKBAR_CLASSW, NULL, WS_TABSTOP, 340, 150, 120, 30, 36);
    SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELONG(0, 10));
    SendMessageW(slider, TBM_SETPOS, TRUE, 4);
    HWND bar2 = make(PROGRESS_CLASSW, NULL, 0, 470, 150, 120, 18, 37);
    SendMessageW(bar2, PBM_SETPOS, 30, 0);
    HWND number = make(L"EDIT", L"7", WS_BORDER | ES_NUMBER, 340, 190, 60, 22, 38);
    HWND spin = make(UPDOWN_CLASSW, NULL, UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS, 0, 0, 0, 0, 39);
    SendMessageW(spin, UDM_SETBUDDY, (WPARAM)number, 0);
    SendMessageW(spin, UDM_SETRANGE32, 0, 9);
    SendMessageW(spin, UDM_SETPOS32, 0, 7);
    HWND tab = make(WC_TABCONTROLW, NULL, WS_TABSTOP, 10, 220, 180, 80, 40);
    TCITEMW t = { TCIF_TEXT };
    t.pszText = (wchar_t *)L"First"; SendMessageW(tab, TCM_INSERTITEMW, 0, (LPARAM)&t);
    t.pszText = (wchar_t *)L"Second"; SendMessageW(tab, TCM_INSERTITEMW, 1, (LPARAM)&t);
    HWND tree = make(WC_TREEVIEWW, NULL, WS_BORDER | WS_TABSTOP | TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT, 200, 220, 180, 100, 41);
    TVINSERTSTRUCTW v = { 0 };
    v.hInsertAfter = TVI_LAST; v.item.mask = TVIF_TEXT;
    v.item.pszText = (wchar_t *)L"Animals"; HTREEITEM animals = (HTREEITEM)SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&v);
    v.item.pszText = (wchar_t *)L"Plants"; HTREEITEM plants = (HTREEITEM)SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&v);
    v.hParent = animals; v.item.pszText = (wchar_t *)L"Cat"; SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&v);
    v.hParent = plants; v.item.pszText = (wchar_t *)L"Oak"; SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&v);
    SendMessageW(tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)animals);
    HWND files = make(WC_LISTVIEWW, NULL, WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL, 390, 220, 200, 100, 42);
    LVCOLUMNW column = { LVCF_TEXT | LVCF_WIDTH };
    column.cx = 90; column.pszText = (wchar_t *)L"File"; SendMessageW(files, LVM_INSERTCOLUMNW, 0, (LPARAM)&column);
    column.pszText = (wchar_t *)L"Kind"; SendMessageW(files, LVM_INSERTCOLUMNW, 1, (LPARAM)&column);
    const wchar_t *names[][2] = { { L"a.txt", L"Text" }, { L"b.png", L"Picture" } };
    for (int i = 0; i < 2; i++) {
        LVITEMW item = { LVIF_TEXT, i };
        item.pszText = (wchar_t *)names[i][0]; SendMessageW(files, LVM_INSERTITEMW, 0, (LPARAM)&item);
        item.iSubItem = 1; item.pszText = (wchar_t *)names[i][1]; SendMessageW(files, LVM_SETITEMTEXTW, i, (LPARAM)&item);
    }
    HWND tools = make(TOOLBARCLASSNAMEW, NULL, CCS_NOPARENTALIGN | CCS_NORESIZE | TBSTYLE_LIST, 10, 330, 250, 30, 43);
    SendMessageW(tools, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    TBBUTTON b[3] = { { I_IMAGENONE, 201, TBSTATE_ENABLED, BTNS_AUTOSIZE, { 0 }, 0, (INT_PTR)L"Back" }, { I_IMAGENONE, 202, TBSTATE_ENABLED | TBSTATE_CHECKED, BTNS_CHECK | BTNS_AUTOSIZE, { 0 }, 0, (INT_PTR)L"Bold" },
                      { I_IMAGENONE, 203, 0, BTNS_AUTOSIZE, { 0 }, 0, (INT_PTR)L"Stop" } };
    SendMessageW(tools, TB_ADDBUTTONSW, 3, (LPARAM)b);
    make(L"SysLink", L"Read <a href=\"https://example.org\">the notes</a> first.", WS_TABSTOP, 280, 330, 250, 24, 44);
    HWND status = make(STATUSCLASSNAMEW, L"Ready", 0, 0, 0, 0, 0, 45);
    ShowWindow(top, SW_SHOW);
    SendMessageW(status, WM_SIZE, 0, 0);
    SetFocus(GetDlgItem(top, 11));
    SendMessageW(GetDlgItem(top, 11), EM_SETSEL, 1, 3);
    MSG m;
    SetTimer(NULL, 0, 40000, NULL);
    while (GetMessageW(&m, NULL, 0, 0) > 0) { if (m.message == WM_TIMER && !m.hwnd) break; TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
