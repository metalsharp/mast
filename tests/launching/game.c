// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/launching/game.c: a program that stands for a game, an installer or a launcher. It writes the arguments it got beside itself.
#include <windows.h>
#include <stdio.h>
// What games import, though this one doesn't call it.
__declspec(dllimport) HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, REFIID, void **, IUnknown *);
void *volatile used = DirectInput8Create;
int WINAPI WinMain(HINSTANCE me, HINSTANCE x, LPSTR line, int show) {
    char at[MAX_PATH];
    GetModuleFileNameA(NULL, at, sizeof at);
    strcat(at, ".log");
    FILE *f = fopen(at, "a");
    if (f) { fprintf(f, "[%s]\n", line); fclose(f); }
    // As a launcher's setup does: a scheme for links, and a shortcut on the desktop that is one.
    if (strstr(line, "/link")) {
        HKEY k;
        char command[MAX_PATH + 40];
        GetModuleFileNameA(NULL, at, sizeof at);
        snprintf(command, sizeof command, "\"%s\" open \"%%1\"", at);
        if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Classes\\testplay", 0, NULL, 0, KEY_WRITE, NULL, &k, NULL)) return 2;
        RegSetValueExA(k, "URL Protocol", 0, REG_SZ, (const BYTE *)"", 1);
        RegCloseKey(k);
        if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Classes\\testplay\\shell\\open\\command", 0, NULL, 0, KEY_WRITE, NULL, &k, NULL)) return 3;
        RegSetValueExA(k, NULL, 0, REG_SZ, (const BYTE *)command, strlen(command) + 1);
        RegCloseKey(k);
        CreateDirectoryA("C:\\Users\\User\\Desktop", NULL);
        f = fopen("C:\\Users\\User\\Desktop\\Fourth Game.url", "w");
        if (!f) return 4;
        fputs("[InternetShortcut]\r\nURL=testplay://launch/635/0\r\nIconIndex=0\r\n", f);
        fclose(f);
    }
    return 0;
}
