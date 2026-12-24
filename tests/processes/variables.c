// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What installers do for programs that start later, see tests/processes/run.sh: `variables set` puts folders on the Path in the
// registry and makes variables there, and tells all windows; `variables` started after that finds them in its environment.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int bad;
#define CHECK(x) do { if (!(x)) { printf("variables: line %d: %s, error %lu\n", __LINE__, #x, GetLastError()); bad++; } } while (0)
static const char *of(const char *name) { static char v[4][1024]; static int n; char *to = v[n++ & 3]; *to = 0; GetEnvironmentVariableA(name, to, 1024); return to; }
static void put(HKEY root, const char *key, const char *name, DWORD kind, const char *text) {
    HKEY k;
    CHECK(!RegCreateKeyExA(root, key, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL));
    CHECK(!RegSetValueExA(k, name, 0, kind, (const BYTE *)text, strlen(text) + 1)); RegCloseKey(k);
}
#define MACHINE "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment"

int main(int argc, char **argv) {
    if (argc > 1) {
        char path[1024]; DWORD size = sizeof path, kind = 0;
        CHECK(!RegGetValueA(HKEY_LOCAL_MACHINE, MACHINE, "PATH", RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND | RRF_RT_REG_SZ, &kind, path, &size));
        CHECK(kind == REG_EXPAND_SZ && strstr(path, "%SystemRoot%"));
        strcat(path, ";C:\\One");
        put(HKEY_LOCAL_MACHINE, MACHINE, "PATH", REG_EXPAND_SZ, path);
        put(HKEY_LOCAL_MACHINE, MACHINE, "MAST_BOTH", REG_SZ, "machine");
        put(HKEY_CURRENT_USER, "Environment", "Path", REG_EXPAND_SZ, "%MAST_BOTH%\\Two");
        put(HKEY_CURRENT_USER, "Environment", "MAST_BOTH", REG_SZ, "user");
        // The answer has the size of a pointer: what is beside it stays.
        struct { DWORD_PTR before, result, after; } box = { 0x5A5A5A5A, 7, 0x5A5A5A5A };
        CHECK(SendMessageTimeoutA(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)"Environment", SMTO_ABORTIFHUNG, 5000, &box.result)); CHECK(box.before == 0x5A5A5A5A && box.after == 0x5A5A5A5A);
        HWND w = CreateWindowA("STATIC", "x", WS_POPUP, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
        box.result = 7; CHECK(SendMessageTimeoutW(w, WM_GETTEXTLENGTH, 0, 0, 0, 5000, &box.result)); CHECK(box.result == 1 && box.before == 0x5A5A5A5A && box.after == 0x5A5A5A5A);
        // A tree goes away below a key that is open for writing alone; of one that has none, there is nothing.
        HKEY k, l; CHECK(!RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\MastTree", 0, NULL, 0, KEY_WRITE, NULL, &k, NULL));
        CHECK(!RegCreateKeyExA(k, "A\\B", 0, NULL, 0, KEY_WRITE, NULL, &l, NULL)); RegCloseKey(l);
        CHECK(!RegDeleteTreeA(k, "A")); CHECK(RegDeleteTreeA(k, "A") == ERROR_FILE_NOT_FOUND); CHECK(RegDeleteTreeA(k, NULL) == ERROR_ACCESS_DENIED);
        RegCloseKey(k); CHECK(!RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\MastTree"));
    } else {
        CHECK(!_stricmp(of("PATH"), "C:\\Windows\\system32;C:\\Windows;C:\\One;user\\Two")); CHECK(!strcmp(of("MAST_BOTH"), "user"));
        CHECK(!strcmp(of("TEMP"), "C:\\Users\\User\\AppData\\Local\\Temp")); CHECK(!strcmp(of("PROCESSOR_ARCHITECTURE"), sizeof(void *) == 4 ? "x86" : "AMD64"));
        if (bad) printf("PATH=%s\n", of("PATH"));
    }
    if (!bad) puts("variables: good");
    return bad;
}
