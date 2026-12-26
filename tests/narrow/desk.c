// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// user32: a window's properties in a list, messages with a function for the answer and to all windows, windows in rows, the
// bar of a title, folders in list boxes, and where a popup goes.
#define _WIN32_WINNT 0x0A00
#include <windows.h>

void *memset(void *p, int c, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = (char)c; return p; }
void *memcpy(void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = ((const char *)q)[i]; return p; }
int memcmp(const void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) if (((const char *)p)[i] != ((const char *)q)[i]) return 1; return 0; }

static void say(const char *format, ...) {
    char text[1100];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}

static char t[1000];
static int props;
static ULONG_PTR sum;
static BOOL CALLBACK property(HWND h, LPSTR name, HANDLE value, ULONG_PTR more) {
    props++;
    sum += (ULONG_PTR)value;
    if (more != 77) say(" wrong");
    if (IS_INTRESOURCE(name)) say(" #%d", (int)(ULONG_PTR)name); else say(" %s", name);
    RemovePropA(h, name);
    return TRUE;
}
static LRESULT CALLBACK window(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_APP) return w + l;
    if (m == WM_APP + 1) return BROADCAST_QUERY_DENY;
    return DefWindowProcA(h, m, w, l);
}
static void CALLBACK answer(HWND h, UINT m, ULONG_PTR data, LRESULT r) { say(" [%d %d %d]", m == WM_APP, (int)data, (int)r); }
static HWND make(DWORD style, int x, int y, int cx, int cy, HWND parent) { return CreateWindowExA(0, "MastDesk", "A title", style, x, y, cx, cy, parent, NULL, GetModuleHandleA(NULL), NULL); }
static void where(HWND h, HWND parent) { RECT r; GetWindowRect(h, &r); MapWindowPoints(NULL, parent, (POINT *)&r, 2); say(" %d,%d,%d,%d", (int)r.left, (int)r.top, (int)r.right, (int)r.bottom); }
void start(void) {
    WNDCLASSA c = { 0 };
    c.lpfnWndProc = window;
    c.lpszClassName = "MastDesk";
    c.hInstance = GetModuleHandleA(NULL);
    RegisterClassA(&c);
    HWND h = make(WS_OVERLAPPEDWINDOW, 100, 100, 640, 480, NULL);
    SetPropA(h, "One", (HANDLE)1);
    SetPropA(h, "Two", (HANDLE)2);
    SetPropA(h, MAKEINTATOM(5), (HANDLE)4);
    SetWindowContextHelpId(h, 1234);
    say("properties:");
    int r = EnumPropsExA(h, property, 77);
    say(" %d %d %d", r, props, (int)sum);
    say(" %d", EnumPropsExA(h, property, 77));
    say(" %d\n", (int)GetWindowContextHelpId(h));
    say("messages:");
    r = SendMessageCallbackA(h, WM_APP, 3, 4, answer, 9);
    say(" %d", r);
    DWORD to = BSM_APPLICATIONS;
    say(" %d", (int)BroadcastSystemMessageA(BSF_QUERY, &to, WM_APP + 1, 0, 0));
    say(" %d\n", (int)BroadcastSystemMessageA(0, &to, WM_NULL, 0, 0) > 0);
    // In a parent of its own, whose inside is 600 by 400.
    HWND parent = make(WS_POPUP, 0, 0, 600, 400, NULL);
    HWND kids[5];
    for (int i = 0; i < 5; i++) kids[i] = make(WS_CHILD | WS_VISIBLE | WS_CAPTION | WS_THICKFRAME, 0, 0, 100, 100, parent);
    RECT inside = { 0, 0, 600, 400 };
    ShowWindow(parent, SW_SHOWNA);
    say("rows: %d", TileWindows(parent, MDITILE_VERTICAL, &inside, 3, kids));
    for (int i = 0; i < 3; i++) where(kids[i], parent);
    say("\nsquare: %d", TileWindows(parent, MDITILE_VERTICAL, &inside, 5, kids));
    for (int i = 0; i < 5; i++) where(kids[i], parent);
    say("\ncascade: %d", CascadeWindows(parent, 0, &inside, 3, kids));
    RECT a, b;
    GetWindowRect(kids[2], &a);
    GetWindowRect(kids[1], &b);
    say(" %d %d\n", b.left - a.left == GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CYSIZEFRAME), b.top > a.top);
    TITLEBARINFO bar = { sizeof bar };
    say("title: %d", GetTitleBarInfo(h, &bar));
    say(" %d %lx %lx %lx", (int)(bar.rcTitleBar.bottom - bar.rcTitleBar.top) == GetSystemMetrics(SM_CYCAPTION), bar.rgstate[0], bar.rgstate[2], bar.rgstate[5]);
    bar.cbSize = 3;
    say(" %d %d\n", GetTitleBarInfo(h, &bar), GetKeyboardType(0));
    // A folder of its own with a file and a folder in it.
    char temporary[300], folder[340];
    GetTempPathA(300, temporary);
    wsprintfA(folder, "%sMastDesk", temporary);
    CreateDirectoryA(folder, NULL);
    SetCurrentDirectoryA(folder);
    CreateDirectoryA("below", NULL);
    CloseHandle(CreateFileA("file.txt", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
    SetCurrentDirectoryA("C:\\");
    HWND list = CreateWindowExA(0, "LISTBOX", "", WS_CHILD, 0, 0, 100, 100, h, (HMENU)10, NULL, NULL);
    HWND combo = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | CBS_DROPDOWNLIST, 0, 0, 100, 100, h, (HMENU)11, NULL, NULL);
    HWND label = CreateWindowExA(0, "STATIC", "", WS_CHILD, 0, 0, 100, 20, h, (HMENU)12, NULL, NULL);
    wsprintfA(t, "%s\\*", folder);
    say("folders: %d", DlgDirListA(h, t, 10, 12, DDL_DIRECTORY));
    say(" %s %d", t, (int)SendMessageA(list, LB_GETCOUNT, 0, 0));
    GetWindowTextA(label, t, 300);
    say(" %d", lstrcmpiA(t, folder));
    for (int i = 0; i < 3; i++) {
        SendMessageA(list, LB_SETCURSEL, i, 0);
        r = DlgDirSelectExA(h, t, 100, 10);
        say(" %d %s", r, t);
    }
    lstrcpyA(t, "*.txt");
    say(" %d", DlgDirListComboBoxA(h, t, 11, 0, 0));
    SendMessageA(combo, CB_SETCURSEL, 0, 0);
    say(" %d", DlgDirSelectComboBoxExA(h, t, 100, 11));
    say(" %s\n", t);
    DeleteFileA("file.txt");
    RemoveDirectoryA("below");
    SetCurrentDirectoryA("C:\\");
    RemoveDirectoryA(folder);
    POINT p = { 100, 100 };
    SIZE s = { 50, 40 };
    RECT out, no = { 90, 90, 160, 130 };
    say("popup: %d", CalculatePopupWindowPosition(&p, &s, TPM_LEFTALIGN, NULL, &out));
    say(" %d,%d", (int)out.left, (int)out.top);
    CalculatePopupWindowPosition(&p, &s, TPM_RIGHTALIGN | TPM_BOTTOMALIGN, NULL, &out);
    say(" %d,%d", (int)out.left, (int)out.top);
    CalculatePopupWindowPosition(&p, &s, TPM_VERTICAL, &no, &out);
    say(" %d,%d", (int)out.left, (int)out.top);
    say(" %d\n", TileWindows(parent, MDITILE_HORIZONTAL, NULL, 0, NULL));
    // Without the structure's size, which Windows doesn't look at, and one of shlwapi's functions that programs import by number.
    WNDCLASSEXA all;
    for (int i = 0; i < (int)sizeof all; i++) ((volatile char *)&all)[i] = 0x55;
    ATOM found = GetClassInfoExA(NULL, "BUTTON", &all);
    int (WINAPI *compare)(LPCWSTR, LPCWSTR) = (void *)GetProcAddress(LoadLibraryA("shlwapi.dll"), (LPCSTR)158);
    say("class: %d %d", found != 0, all.lpfnWndProc != NULL && (ULONG_PTR)all.lpfnWndProc != (ULONG_PTR)0x5555555555555555ull);
    say(" %d %d\n", compare != NULL, compare && compare(L"Mast", L"mAST") == 0 && compare(L"a", L"b") < 0);
    ExitProcess(0);
}
