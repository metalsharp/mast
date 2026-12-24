// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The Mac's shortcuts in a Windows program, see tests/gui/run.sh, whose script presses them through AppKit: each key with the
// modifiers that GetKeyState has for it, a menu's accelerators, and what they do in a text field.
#include <windows.h>
#include <stdio.h>

static HWND edit;
static WNDPROC before;
static BOOL down(int k) { return GetKeyState(k) < 0; }
static LRESULT CALLBACK field(HWND w, UINT m, WPARAM a, LPARAM b) {
    if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && (a < 0x10 || a > 0x12) && a != VK_LWIN && a != VK_RWIN)
        printf("%s%s%s%02X%s\n", down(VK_CONTROL) ? "ctrl+" : "", down(VK_SHIFT) ? "shift+" : "", down(VK_MENU) ? "alt+" : "", (unsigned)a, m == WM_SYSKEYDOWN ? " sys" : "");
    if (m == WM_KEYDOWN && a == VK_F2) {
        char text[100]; DWORD from, to; GetWindowTextA(w, text, sizeof text); SendMessageA(w, EM_GETSEL, (WPARAM)&from, (LPARAM)&to);
        printf("[%s] %lu %lu\n", text, from, to);
    }
    if (m == WM_CHAR && a < 32) printf("char %u\n", (unsigned)a);
    if (m == WM_KEYDOWN && a == VK_F3) {
        BYTE k[256]; GetKeyboardState(k); int n = 0; for (int i = 8; i < 256; i++) if (k[i] & 0x80 && i != VK_F3) n++;
        printf("%d others down\n", n);
    }
    if (m == WM_KEYDOWN && a == VK_F4) PostQuitMessage(0);
    return CallWindowProcA(before, w, m, a, b);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_COMMAND && !b) printf("command %u\n", (unsigned)LOWORD(a));
    if (m == WM_ENTERMENULOOP) { puts("menu"); PostMessageA(w, WM_CANCELMODE, 0, 0); }
    if (m == WM_SETFOCUS) SetFocus(edit);
    return DefWindowProcA(w, m, a, b);
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    WNDCLASSA c = { .lpfnWndProc = proc, .lpszClassName = "Shortcuts" };
    RegisterClassA(&c);
    HMENU bar = CreateMenu(), file = CreatePopupMenu();
    AppendMenuA(file, MF_STRING, 1, "Save"); AppendMenuA(bar, MF_POPUP, (UINT_PTR)file, "File");
    HWND w = CreateWindowA("Shortcuts", "Shortcuts", WS_OVERLAPPEDWINDOW, 100, 100, 400, 200, NULL, bar, NULL, NULL);
    edit = CreateWindowA("EDIT", "one two three", WS_CHILD | WS_VISIBLE, 0, 0, 300, 30, w, NULL, NULL, NULL);
    before = (WNDPROC)SetWindowLongPtrA(edit, GWLP_WNDPROC, (LONG_PTR)field);
    ACCEL keys[] = { { FVIRTKEY | FCONTROL, 'S', 1 }, { FVIRTKEY | FCONTROL, 'Y', 2 }, { FVIRTKEY | FCONTROL | FSHIFT, 'S', 3 }, { FVIRTKEY | FCONTROL, VK_OEM_COMMA, 4 } };
    HACCEL table = CreateAcceleratorTableA(keys, 4);
    ShowWindow(w, SW_SHOW); SetFocus(edit);
    MSG m;
    while (GetMessageA(&m, NULL, 0, 0) > 0) if (!TranslateAcceleratorA(w, table, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    return 0;
}
