// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A minimized window has a tile in the Dock, which must be gone before its process leaves the Dock: a launcher that minimizes itself
// left an empty one for good. `tile end` ends by itself, `tile wait` waits to be ended, and without an argument it does both.
#include <windows.h>
#include <stdio.h>
#include <string.h>
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } }
int main(int n, char **a) {
    if (n > 1) {
        WNDCLASSW c = { 0, DefWindowProcW, 0, 0, GetModuleHandleW(NULL), NULL, NULL, (HBRUSH)(COLOR_WINDOW + 1), NULL, L"tile" };
        RegisterClassW(&c);
        HWND w = CreateWindowW(L"tile", L"Mast Dock test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 300, 200, NULL, NULL, c.hInstance, NULL);
        pump(500);
        ShowWindow(w, SW_MINIMIZE);
        pump(1200);
        if (!IsIconic(w)) return 9;
        if (!strcmp(a[1], "wait")) { HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"tile-is-low"); SetEvent(e); pump(20000); }
        return 0;
    }
    HANDLE low = CreateEventW(NULL, TRUE, FALSE, L"tile-is-low");
    for (int i = 0; i < 2; i++) {
        STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION p; char line[300]; DWORD code = 0;
        snprintf(line, sizeof line, "\"%s\" %s", a[0], i ? "wait" : "end");
        if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &s, &p)) return printf("not started: %lu\n", GetLastError()), 1;
        if (i) { if (WaitForSingleObject(low, 15000)) return puts("it was never minimized"), 1; TerminateProcess(p.hProcess, 5); }
        if (WaitForSingleObject(p.hProcess, 15000)) return puts("it doesn't end"), 1;
        GetExitCodeProcess(p.hProcess, &code);
        if (code != (i ? 5u : 0u)) return printf("%d ended with %lu\n", i, code), 1;
    }
    return 0;
}
