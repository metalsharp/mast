// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What add-ons in the container `shared` leave for the programs of others: `install` runs there, `use` and `after` in another, `still` there.
#include <windows.h>
#include <stdio.h>
#include <string.h>
static int bad;
#define CHECK(x) do { if (!(x)) { bad++; printf("line %d: %s, error %lu\n", __LINE__, #x, GetLastError()); } } while (0)
static void put(const char *path, const char *text) {
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    DWORD n;
    CHECK(f != INVALID_HANDLE_VALUE);
    WriteFile(f, text, (DWORD)strlen(text), &n, 0);
    CloseHandle(f);
}
static const char *get(const char *path) {
    static char b[64];
    DWORD n = 0;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return "none";
    ReadFile(f, b, sizeof b - 1, &n, 0);
    b[n] = 0;
    CloseHandle(f);
    return b;
}
static int listed(const char *pattern) {
    WIN32_FIND_DATAA d;
    int n = 0;
    HANDLE h = FindFirstFileA(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do n++; while (FindNextFileA(h, &d));
    FindClose(h);
    return n;
}
static void set(HKEY root, const char *key, const char *name, const char *value) {
    HKEY k;
    CHECK(RegCreateKeyExA(root, key, 0, 0, 0, KEY_ALL_ACCESS, 0, &k, 0) == 0);
    CHECK(RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)value, (DWORD)strlen(value) + 1) == 0);
    RegCloseKey(k);
}
static const char *value(HKEY root, const char *key, const char *name) {
    static char b[64];
    DWORD n = sizeof b;
    HKEY k;
    if (RegOpenKeyExA(root, key, 0, KEY_READ, &k)) return "none";
    if (RegQueryValueExA(k, name, 0, 0, (BYTE *)b, &n)) strcpy(b, "none");
    RegCloseKey(k);
    return b;
}
#define SYSTEM "C:\\Windows\\System32\\"
#define KEY "Software\\MastAddon"
int main(int c, char **v) {
    // Opened from the Finder, it has no arguments.
    const char *part = c > 1 ? v[1] : "install";
    if (!strcmp(part, "install")) {
        char beside[MAX_PATH];
        GetModuleFileNameA(0, beside, MAX_PATH);
        strcpy(strrchr(beside, '\\') + 1, "installed.dll");
        CHECK(CopyFileA(beside, SYSTEM "mastaddon.dll", FALSE));
        put(SYSTEM "mastaddon.txt", "shared");
        put(SYSTEM "mastgone.txt", "shared");
        CHECK(CreateDirectoryA("C:\\Program Files\\MastAddon", 0));
        put("C:\\Program Files\\MastAddon\\a.txt", "a");
        put("C:\\Users\\Public\\mastaddon.txt", "private");
        CreateDirectoryA("C:\\Windows\\Temp", 0);
        put("C:\\Windows\\Temp\\mastaddon.txt", "private");
        set(HKEY_LOCAL_MACHINE, KEY, "a", "shared");
        set(HKEY_LOCAL_MACHINE, KEY, "b", "shared");
        set(HKEY_LOCAL_MACHINE, KEY "\\Below", "c", "shared");
        set(HKEY_CURRENT_USER, KEY, "a", "private");
        set(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", "mastaddon", "nothing.exe");
    } else if (!strcmp(part, "use")) {
        CHECK(!strcmp(get(SYSTEM "mastaddon.txt"), "shared"));
        CHECK(GetFileAttributesA("c:\\windows\\SYSTEM32\\MastAddon.TXT") != INVALID_FILE_ATTRIBUTES);
        CHECK(listed(SYSTEM "mastaddon.*") == 2);
        CHECK(listed("C:\\Program Files\\MastAddon\\*.txt") == 1);
        CHECK(listed("C:\\Program Files\\Mast*") == 1);
        CHECK(listed(SYSTEM "kernel32.dll") == 1);
        CHECK(LoadLibraryA("mastaddon.dll") != 0);
        CHECK(!strcmp(get("C:\\Users\\Public\\mastaddon.txt"), "none"));
        CHECK(!strcmp(get("C:\\Windows\\Temp\\mastaddon.txt"), "none"));
        CHECK(!strcmp(value(HKEY_LOCAL_MACHINE, KEY, "a"), "shared"));
        CHECK(!strcmp(value(HKEY_LOCAL_MACHINE, KEY "\\Below", "c"), "shared"));
        CHECK(!strcmp(value(HKEY_CURRENT_USER, KEY, "a"), "none"));
        CHECK(!strcmp(value(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", "mastaddon"), "none"));
        // Its own changes are its own.
        put(SYSTEM "mastaddon.txt", "mine");
        CHECK(DeleteFileA(SYSTEM "mastgone.txt"));
        set(HKEY_LOCAL_MACHINE, KEY, "a", "mine");
        HKEY k;
        CHECK(RegOpenKeyExA(HKEY_LOCAL_MACHINE, KEY, 0, KEY_ALL_ACCESS, &k) == 0 && RegDeleteValueA(k, "b") == 0);
        put("C:\\Program Files\\MastAddon\\b.txt", "b");
    } else if (!strcmp(part, "after")) {
        CHECK(!strcmp(get(SYSTEM "mastaddon.txt"), "mine"));
        CHECK(!strcmp(get(SYSTEM "mastgone.txt"), "none") && listed(SYSTEM "mastgone.txt") == 0);
        CHECK(!strcmp(value(HKEY_LOCAL_MACHINE, KEY, "a"), "mine"));
        CHECK(!strcmp(value(HKEY_LOCAL_MACHINE, KEY, "b"), "none"));
        CHECK(!strcmp(value(HKEY_LOCAL_MACHINE, KEY "\\Below", "c"), "shared"));
        CHECK(listed("C:\\Program Files\\MastAddon\\*.txt") == 2);
    } else if (!strcmp(part, "still")) {
        CHECK(!strcmp(get(SYSTEM "mastaddon.txt"), "shared") && !strcmp(get(SYSTEM "mastgone.txt"), "shared"));
        CHECK(!strcmp(value(HKEY_LOCAL_MACHINE, KEY, "a"), "shared") && !strcmp(value(HKEY_LOCAL_MACHINE, KEY, "b"), "shared"));
        CHECK(listed("C:\\Program Files\\MastAddon\\*.txt") == 1);
    } else if (!strcmp(part, "without")) {
        CHECK(!strcmp(get(SYSTEM "mastaddon.txt"), "none") && !strcmp(value(HKEY_LOCAL_MACHINE, KEY, "a"), "none"));
    } else bad++;
    printf("addon %s: done, %d failed\n", part, bad);
    return bad != 0;
}
