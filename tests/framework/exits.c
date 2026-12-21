// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Ends with the exit code that it gets, or shows what it was started with, or reads a file and tries to write
// beside it, or crashes. Built with -DMISSING it calls a function that Mast hasn't got.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#ifdef MISSING
BOOL WINAPI UserHandleGrantAccess(HANDLE, HANDLE, BOOL);
#endif

static void say(const char *text) { DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, strlen(text), &n, 0); }

int wmain(int argc, wchar_t **argv) {
#ifdef MISSING
    if (argc > 1 && !wcscmp(argv[1], L"missing")) { UserHandleGrantAccess(0, 0, 0); return 4; }
#endif
    if (argc > 1 && !wcscmp(argv[1], L"crash")) { *(volatile int *)16 = 1; return 8; }
    if (argc > 2 && !wcscmp(argv[1], L"file")) {
        char text[256] = {0}; DWORD n = 0;
        HANDLE h = CreateFileW(argv[2], GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
        if (h == INVALID_HANDLE_VALUE) { say("read: no\n"); } else { ReadFile(h, text, 200, &n, 0); CloseHandle(h); say(text); say("\n"); }
        wchar_t beside[300];
        wcscpy(beside, argv[2]);
        wcscpy(wcsrchr(beside, L'\\') + 1, L"written.txt");
        h = CreateFileW(beside, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
        if (h == INVALID_HANDLE_VALUE) { char e[64]; sprintf(e, "write: no %lu\n", GetLastError()); say(e); return 0; }
        WriteFile(h, "new", 3, &n, 0); CloseHandle(h);
        say("write: yes\n");
        return 0;
    }
    if (argc > 1 && !wcscmp(argv[1], L"sleep")) { Sleep(60000); return 9; }
    if (argc > 1 && !wcscmp(argv[1], L"show")) {
        SetConsoleOutputCP(65001);
        char text[512]; DWORD n;
        for (int i = 2; i < argc; i++) {
            int size = WideCharToMultiByte(65001, 0, argv[i], -1, text + 1, 500, 0, 0);
            text[0] = '['; text[size] = ']'; text[size + 1] = '\n';
            WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, size + 2, &n, 0);
        }
        GetCurrentDirectoryA(500, text); strcat(text, "\n"); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, strlen(text), &n, 0);
        GetEnvironmentVariableA("FIRST", text, 500); strcat(text, "\n"); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, strlen(text), &n, 0);
        GetEnvironmentVariableA("SECOND", text, 500); strcat(text, "\n"); WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, strlen(text), &n, 0);
        return 0;
    }
    return (int)wcstoul(argc > 1 ? argv[1] : L"0", 0, 10);
}
