// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// leftovers.c: `hold NAME` has shared memory of 4 MB until it is ended, `look NAME` says what is in it, `wait` lets the cleanup run.
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int count, char **a) {
    if (count == 2) { Sleep(2500); return 0; }
    if (count < 3) return 2;
    int hold = !strcmp(a[1], "hold");
    HANDLE h = hold ? CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4 << 20, a[2]) : OpenFileMappingA(FILE_MAP_READ, FALSE, a[2]);
    int *p = h ? MapViewOfFile(h, hold ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, 0) : NULL;
    if (!p) { printf("none\n"); return 1; }
    if (!hold) { printf("%d %d\n", p[0], p[(4 << 20) / 4 - 1]); return 0; }
    for (int i = 0; i < (4 << 20) / 4; i++) p[i] = 7 + i;
    printf("ready\n");
    fflush(stdout);
    Sleep(60000);
    return 0;
}
