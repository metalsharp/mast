/* Copyright 2026 MetalSharp
 * SPDX-License-Identifier: AGPL-3.0-only
 *
 * place.c: says where the program lies, for place.sh, and whether the file that it is given is there from its own folder.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int count, char **words) {
    char own[MAX_PATH], now[MAX_PATH];
    GetModuleFileNameA(NULL, own, sizeof own);
    GetCurrentDirectoryA(sizeof now, now);
    printf("%s %s", own, now);
    if (count > 1) printf(" %s", GetFileAttributesA(words[1]) != INVALID_FILE_ATTRIBUTES ? "there" : "missing");
    if (count > 2) { STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION p; fflush(stdout); printf(" | "); fflush(stdout); /* the same from one that it starts */
        char line[600]; sprintf(line, "\"%s\" %s", own, words[1]);
        if (CreateProcessA(own, line, NULL, NULL, TRUE, 0, NULL, NULL, &s, &p)) WaitForSingleObject(p.hProcess, 20000); }
    printf("\n");
    return 0;
}
