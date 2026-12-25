// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/together.c: a program of two processes, as Steam is one. client.exe has a hidden window at most, and starts
// bin\helper.exe, which has the window that a person sees. It starts it anew whenever it ends. See together.sh.
//   client obeys    ends its helper and itself when it is told that the session ends
//   client ignores  takes no notice of that
//   client deaf     has no window at all
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int obeys;
static PROCESS_INFORMATION helper;
static LRESULT CALLBACK client_window(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_ENDSESSION && a) {
        printf("client told\n");
        if (obeys) { TerminateProcess(helper.hProcess, 0); printf("client done\n"); fflush(stdout); ExitProcess(0); }
        return 0;
    }
    return DefWindowProcA(w, m, a, b);
}
static LRESULT CALLBACK helper_window(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_CLOSE) { printf("helper hidden\n"); ShowWindow(w, SW_HIDE); return 0; }
    if (m == WM_ENDSESSION && a) { printf("helper told\n"); fflush(stdout); ExitProcess(0); }
    return DefWindowProcA(w, m, a, b);
}
static HWND window(const char *title, WNDPROC p, DWORD style) {
    WNDCLASSA c = { .lpfnWndProc = p, .hInstance = GetModuleHandleA(NULL), .lpszClassName = title };
    RegisterClassA(&c);
    return CreateWindowA(title, title, style, 40, 40, 300, 200, NULL, NULL, c.hInstance, NULL);
}
static void pump(DWORD ms) {
    MSG m;
    for (ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end; Sleep(10)) while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
}

int main(int count, char **given) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (count < 2) {
        printf("helper starts\n");
        window("Together", helper_window, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        pump(60000);
        printf("helper left\n");
        return 0;
    }
    obeys = !strcmp(given[1], "obeys");
    if (strcmp(given[1], "deaf")) window("Client", client_window, WS_OVERLAPPEDWINDOW);
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, sizeof path);
    strcpy(strrchr(path, '\\'), "\\bin\\helper.exe");
    for (ULONGLONG end = GetTickCount64() + 60000; GetTickCount64() < end;) {
        STARTUPINFOA s = { .cb = sizeof s };
        if (!CreateProcessA(path, NULL, NULL, NULL, TRUE, 0, NULL, NULL, &s, &helper)) { printf("no helper: %lu\n", GetLastError()); return 2; }
        while (WaitForSingleObject(helper.hProcess, 0) == WAIT_TIMEOUT && GetTickCount64() < end) pump(50);
    }
    printf("client left\n");
    return 0;
}
