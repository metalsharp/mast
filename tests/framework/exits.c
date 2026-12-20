// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Ends with the exit code that it gets, or shows what it was started with.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

int wmain(int argc, wchar_t **argv) {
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
