// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// What tests/processes/rules.sh starts. `rules start NUMBER PATH...` starts programs as Steam does, with a game's number; without that it
// writes what it was given into a file beside it.
#include <stdio.h>
#include <string.h>
#include <windows.h>
int main(int count, char **arguments) {
    if (count > 3 && !strcmp(arguments[1], "start")) {
        if (strcmp(arguments[2], "0")) SetEnvironmentVariableA("SteamAppId", arguments[2]);
        STARTUPINFOA s = { sizeof s };
        PROCESS_INFORMATION p;
        char line[1024];
        snprintf(line, sizeof line, "\"%s\" -own", arguments[3]);
        if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &s, &p)) { printf("no start: %lu\n", GetLastError()); return 9; }
        WaitForSingleObject(p.hProcess, INFINITE);
        DWORD code = 9;
        GetExitCodeProcess(p.hProcess, &code);
        return (int)code;
    }
    // Any engine writes last-game.conf.
    LoadLibraryA("d3d11.dll");
    char path[MAX_PATH], deck[64] = "none";
    GetModuleFileNameA(NULL, path, sizeof path);
    GetEnvironmentVariableA("SteamDeck", deck, sizeof deck);
    char *name = strrchr(path, '\\') + 1, *line = strstr(GetCommandLineA(), "-own");
    char out[MAX_PATH + 8];
    snprintf(out, sizeof out, "C:\\ran.txt");
    FILE *f = fopen(out, "wb");
    if (!f) return 8;
    fprintf(f, "%s|%s|%s\n", name, line ? line : "", deck);
    fclose(f);
    return 0;
}
