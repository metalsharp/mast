// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Standard output that is a file: run.sh starts this with `>` and with `>>`. It says each word it is given. "back" goes back to
// the start of the file, and "place" says how far the file has come.
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int n, char **v) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD done;
    for (int i = 1; i < n; i++) {
        char b[64];
        if (!strcmp(v[i], "back")) { SetFilePointer(h, 0, NULL, FILE_BEGIN); continue; }
        if (!strcmp(v[i], "place")) sprintf(b, "%lu\n", SetFilePointer(h, 0, NULL, FILE_CURRENT)); else sprintf(b, "%s\n", v[i]);
        if (!WriteFile(h, b, (DWORD)strlen(b), &done, NULL) || done != strlen(b)) return 1;
    }
    return 0;
}
