// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/quit.c: a window that is there for some seconds. quit.sh tells the games to end meanwhile.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

int main(int count, char **given) {
    HWND w = CreateWindowA("STATIC", "quit", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 200, 120, NULL, NULL, NULL, NULL);
    if (!w) return 2;
    printf("window\n");
    fflush(stdout);
    // One that hangs: nobody looks at the window's messages.
    if (count > 2) Sleep(atoi(given[1]) * 1000);
    MSG m;
    ULONGLONG end = GetTickCount64() + atoi(given[1]) * 1000;
    while (GetTickCount64() < end) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(20); }
    printf("still there\n");
    return 0;
}
