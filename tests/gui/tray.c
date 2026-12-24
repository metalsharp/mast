// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The notification area: icons, their versions' messages, tips, balloons. tests/gui/run.sh clicks by a script and reads what the
// host would show.

#define UNICODE
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000000
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { TOLD = WM_APP + 7 };
static struct { WPARAM w; LPARAM l; POINT at; } heard[64];
static int count;

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == TOLD && count < 64) { heard[count].w = w; heard[count].l = l; GetCursorPos(&heard[count].at); count++; return 0; }
    return DefWindowProcW(h, m, w, l);
}
// Hears until there are N messages, or for ten seconds.
static void hear(int n) {
    DWORD since = GetTickCount();
    MSG m;
    while (count < n && GetTickCount() - since < 10000) {
        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
}
static HICON icon(void) {
    static BYTE and[32], xor[16 * 16 * 4];
    for (int i = 0; i < 256; i++) { xor[4 * i + 2] = 255; xor[4 * i + 3] = 255; }
    return CreateIcon(GetModuleHandleW(NULL), 16, 16, 1, 32, and, xor);
}

int main(void) {
    WNDCLASSW c = { .lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"Tray" };
    RegisterClassW(&c);
    HWND w = CreateWindowW(L"Tray", L"", 0, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL);
    NOTIFYICONDATAW d = { .cbSize = sizeof d, .hWnd = w, .uID = 5, .uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP, .uCallbackMessage = TOLD, .hIcon = icon() };
    wcscpy(d.szTip, L"First \u00F6");
    CHECK(d.hIcon, "an icon");
    CHECK(!Shell_NotifyIconW(NIM_MODIFY, &d), "changed before it is there");
    CHECK(!Shell_NotifyIconW(NIM_DELETE, &d), "deleted before it is there");
    CHECK(Shell_NotifyIconW(NIM_ADD, &d), "NIM_ADD");
    CHECK(!Shell_NotifyIconW(NIM_ADD, &d), "twice");
    // The script clicks with the left button: a move of the first version, uID and the mouse's message.
    hear(2);
    CHECK(count == 2 && heard[0].w == 5 && heard[0].l == WM_LBUTTONDOWN && heard[1].l == WM_LBUTTONUP, "version 0: %d messages, %llx %llx", count, (long long)heard[0].w, (long long)heard[0].l);
    CHECK(heard[1].at.x == 700 && heard[1].at.y == 12, "the cursor: %ld %ld", heard[1].at.x, heard[1].at.y);
    // Version 3, told by a second icon's tip in the A form.
    count = 0;
    d.uVersion = NOTIFYICON_VERSION;
    CHECK(Shell_NotifyIconW(NIM_SETVERSION, &d), "version 3");
    NOTIFYICONDATAA a = { .cbSize = NOTIFYICONDATAA_V1_SIZE, .hWnd = w, .uID = 5, .uFlags = NIF_TIP };
    strcpy(a.szTip, "ready for right");
    CHECK(Shell_NotifyIconA(NIM_MODIFY, &a), "the tip in the A form");
    hear(3);
    CHECK(count == 3 && heard[0].l == WM_RBUTTONDOWN && heard[1].l == WM_RBUTTONUP && heard[2].l == WM_CONTEXTMENU && heard[2].w == 5, "version 3: %d messages", count);
    // Version 4: where in wParam, what and which in lParam.
    count = 0;
    d.uVersion = NOTIFYICON_VERSION_4;
    CHECK(Shell_NotifyIconW(NIM_SETVERSION, &d), "version 4");
    d.uFlags = NIF_TIP | NIF_SHOWTIP; wcscpy(d.szTip, L"ready for double");
    CHECK(Shell_NotifyIconW(NIM_MODIFY, &d), "NIM_MODIFY");
    hear(6);
    CHECK(count == 6 && LOWORD(heard[0].l) == WM_LBUTTONDOWN && HIWORD(heard[0].l) == 5 && LOWORD(heard[0].w) == 700 && HIWORD(heard[0].w) == 12, "version 4: %d messages", count);
    CHECK(count == 6 && LOWORD(heard[2].l) == NIN_SELECT && LOWORD(heard[3].l) == WM_LBUTTONDBLCLK && LOWORD(heard[4].l) == WM_LBUTTONUP, "a double click");
    // A balloon that is clicked.
    count = 0;
    d.uFlags = NIF_INFO; d.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
    wcscpy(d.szInfoTitle, L"Title"); wcscpy(d.szInfo, L"Something was done.");
    CHECK(Shell_NotifyIconW(NIM_MODIFY, &d), "NIF_INFO");
    hear(2);
    CHECK(count == 2 && LOWORD(heard[0].l) == NIN_BALLOONSHOW && LOWORD(heard[1].l) == NIN_BALLOONUSERCLICK, "a balloon: %d messages, %x %x", count, LOWORD(heard[0].l), LOWORD(heard[1].l));
    // Hidden, by a GUID, a second icon, and its place, which a test's icon doesn't have.
    d.uFlags = NIF_STATE; d.dwState = NIS_HIDDEN; d.dwStateMask = NIS_HIDDEN;
    CHECK(Shell_NotifyIconW(NIM_MODIFY, &d), "NIF_STATE");
    GUID g = { 0x1B2C3D4E, 1, 2, { 3, 4, 5, 6, 7, 8, 9, 10 } };
    NOTIFYICONDATAW e = { .cbSize = sizeof e, .hWnd = w, .uFlags = NIF_GUID | NIF_TIP | NIF_ICON, .guidItem = g, .hIcon = d.hIcon };
    wcscpy(e.szTip, L"By GUID");
    CHECK(Shell_NotifyIconW(NIM_ADD, &e), "a GUID");
    e.uID = 77;
    CHECK(Shell_NotifyIconW(NIM_SETFOCUS, &e), "NIM_SETFOCUS");
    NOTIFYICONIDENTIFIER i = { .cbSize = sizeof i, .guidItem = g };
    RECT r;
    CHECK(FAILED(Shell_NotifyIconGetRect(&i, &r)), "no place");
    CHECK(Shell_NotifyIconGetRect(NULL, &r) == E_INVALIDARG, "no identifier");
    CHECK(Shell_NotifyIconW(NIM_DELETE, &e) && !Shell_NotifyIconW(NIM_DELETE, &e), "NIM_DELETE of a GUID");
    CHECK(Shell_NotifyIconW(NIM_DELETE, &d), "NIM_DELETE");
    d.cbSize = 12;
    CHECK(!Shell_NotifyIconW(NIM_ADD, &d) , "too small");
    // The host writes its log on its own thread, which ends with the process.
    Sleep(300);
    printf("tray: %d checks, %d failed\n", checks, failed);
    return failed;
}
