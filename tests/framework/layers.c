// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Looks at the layers of the files and the registry, and changes them: `first` in a new container, `again` in one
// where `first` ran.

#include <stdio.h>
#include <string.h>
#include <windows.h>

static int failures;
#define CHECK(it) do { if (!(it)) { failures++; printf("layers.c:%d: %s (error %lu)\n", __LINE__, #it, GetLastError()); } } while (0)
static const char *const VERSION = "Software\\Microsoft\\Windows NT\\CurrentVersion", *const OWN = "Software\\Mast Tests\\Layers";

static int there(const char *path) { return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES; }
static void put(const char *path, const char *text) {
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD n;
    CHECK(f != INVALID_HANDLE_VALUE);
    CHECK(WriteFile(f, text, strlen(text), &n, 0) && n == strlen(text));
    CloseHandle(f);
}
static int is(const char *path, const char *text) {
    char b[256] = ""; DWORD n = 0;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, b, 255, &n, 0); CloseHandle(f);
    return n == strlen(text) && !memcmp(b, text, n);
}
static int listed(const char *pattern, const char *name) {
    WIN32_FIND_DATAA d; int count = 0;
    HANDLE h = FindFirstFileA(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do count += !lstrcmpiA(d.cFileName, name); while (FindNextFileA(h, &d));
    FindClose(h);
    return count;
}
static int value(HKEY root, const char *key, const char *name, char *to) {
    HKEY k; DWORD size = 256, kind; to[0] = 0;
    if (RegOpenKeyExA(root, key, 0, KEY_READ, &k)) return 0;
    LONG r = RegQueryValueExA(k, name, 0, &kind, (BYTE *)to, &size);
    RegCloseKey(k);
    return r == 0;
}

int main(int argc, char **argv) {
    char text[300]; HKEY k;
    const char *what = argc > 1 ? argv[1] : "first";
    setvbuf(stdout, 0, _IONBF, 0);
    if (!strcmp(what, "where")) { GetModuleFileNameA(0, text, 300); puts(text); return 0; }
    if (!strcmp(what, "hold")) { puts("ready"); Sleep(60000); return 0; }

    // The system layer is there in every container.
    CHECK(there("C:\\Windows\\System32\\kernel32.dll") && there("c:\\WINDOWS\\system32\\NTDLL.dll"));
    CHECK(there("C:\\Users\\User\\Documents") && there("C:\\Program Files"));
    if (!strcmp(what, "first")) {
        CHECK(!there("C:\\Users\\User\\kept.txt") && !there("C:\\Windows\\own.txt"));
        CHECK(value(HKEY_LOCAL_MACHINE, VERSION, "CurrentBuild", text) && !strcmp(text, "26200"));
        CHECK(value(HKEY_LOCAL_MACHINE, VERSION, "EditionID", text));
        CHECK(!value(HKEY_CURRENT_USER, OWN, "Name", text));

        CHECK(there("C:\\Windows\\win.ini"));
        put("C:\\Users\\User\\kept.txt", "kept");
        put("C:\\Windows\\own.txt", "own");
        CHECK(listed("C:\\Windows\\*", "own.txt") == 1 && listed("C:\\Windows\\*", "System32") == 1);
        // A change of the system layer's file is made to a copy of it, and deleting it hides it.
        HANDLE f = CreateFileA("C:\\Windows\\System32\\version.dll", GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0); DWORD n;
        CHECK(f != INVALID_HANDLE_VALUE);
        LARGE_INTEGER size; CHECK(GetFileSizeEx(f, &size) && size.QuadPart > 1000);
        CHECK(WriteFile(f, "ZZ", 2, &n, 0)); CloseHandle(f);
        CHECK(DeleteFileA("C:\\Windows\\win.ini"));
        CHECK(!there("C:\\Windows\\win.ini") && listed("C:\\Windows\\*", "win.ini") == 0);
        CHECK(MoveFileA("C:\\Windows\\System32\\vcruntime140.dll", "C:\\Users\\User\\moved.dll"));
        // A folder that was deleted and made again is empty.
        CHECK(RemoveDirectoryA("C:\\Users\\User\\Music") && CreateDirectoryA("C:\\Users\\User\\Music", 0));

        CHECK(RegCreateKeyExA(HKEY_CURRENT_USER, OWN, 0, 0, 0, KEY_ALL_ACCESS, 0, &k, 0) == 0);
        CHECK(RegSetValueExA(k, "Name", 0, REG_SZ, (const BYTE *)"value", 6) == 0); RegCloseKey(k);
        CHECK(RegOpenKeyExA(HKEY_LOCAL_MACHINE, VERSION, 0, KEY_ALL_ACCESS, &k) == 0);
        CHECK(RegSetValueExA(k, "CurrentBuild", 0, REG_SZ, (const BYTE *)"1", 2) == 0);
        CHECK(RegDeleteValueA(k, "EditionID") == 0); RegCloseKey(k);
        CHECK(RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Mast Tests\\Volatile", 0, 0, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, 0, &k, 0) == 0);
        RegCloseKey(k);
    }
    // After the changes, now and in later processes.
    CHECK(is("C:\\Users\\User\\kept.txt", "kept") && is("C:\\Windows\\own.txt", "own"));
    CHECK(listed("C:\\Windows\\System32\\*", "version.dll") == 1 && listed("C:\\Windows\\System32\\*", "kernel32.dll") == 1);
    CHECK(!there("C:\\Windows\\win.ini") && !there("C:\\Windows\\System32\\vcruntime140.dll") && there("C:\\Users\\User\\moved.dll"));
    CHECK(there("C:\\Users\\User\\Music") && listed("C:\\Users\\User\\*", "Music") == 1);
    HANDLE f = CreateFileA("C:\\Windows\\System32\\version.dll", GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0); DWORD n;
    CHECK(ReadFile(f, text, 4, &n, 0) && text[0] == 'Z' && text[1] == 'Z'); CHECK(GetFileSize(f, 0) > 1000); CloseHandle(f);
    CHECK(value(HKEY_CURRENT_USER, OWN, "Name", text) && !strcmp(text, "value"));
    CHECK(value(HKEY_LOCAL_MACHINE, VERSION, "CurrentBuild", text) && !strcmp(text, "1"));
    CHECK(!value(HKEY_LOCAL_MACHINE, VERSION, "EditionID", text));
    CHECK(value(HKEY_LOCAL_MACHINE, VERSION, "CurrentVersion", text));
    if (strcmp(what, "first")) CHECK(RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Mast Tests\\Volatile", 0, KEY_READ, &k) == ERROR_FILE_NOT_FOUND);
    // What isn't the program's to see.
    CHECK(!there("Z:\\") && !there("D:\\..\\..\\..\\..\\etc\\passwd") && !there("C:\\.mast.registry"));
    return failures;
}
