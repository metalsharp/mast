// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The registry of a container that more than one process has open, see hive.sh.
#include <stdio.h>
#include <string.h>
#include <windows.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("  line %d: %s, error %lu\n", __LINE__, #x, GetLastError()); failures++; } } while (0)
static const char top[] = "Software\\Mast hive test";

static DWORD run(const char *what) {
    char line[600], self[400];
    GetModuleFileNameA(NULL, self, sizeof self);
    sprintf(line, "\"%s\" %s", self, what);
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    DWORD code = 99;
    if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 98;
    WaitForSingleObject(pi.hProcess, 60000);
    GetExitCodeProcess(pi.hProcess, &code);
    return code;
}
static int is(HKEY k, const char *name, const char *text) {
    char b[100] = "";
    DWORD n = sizeof b;
    return !RegQueryValueExA(k, name, NULL, NULL, (BYTE *)b, &n) && !strcmp(b, text);
}
static LSTATUS put(HKEY k, const char *name, const char *text) { return RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)text, strlen(text) + 1); }

int main(int count, char **given) {
    const char *what = count > 1 ? given[1] : "";
    HKEY k = NULL, other = NULL;
    if (!strcmp(what, "first")) {
        // Where a program registers itself for one user is there from the start.
        CHECK(!RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Classes", 0, KEY_ALL_ACCESS, &k) && !RegCloseKey(k));
        // What a program writes for all users goes where it says, and once it takes that back where it belongs.
        CHECK(!RegCreateKeyA(HKEY_CURRENT_USER, "MastInstead", &other) && !RegOverridePredefKey(HKEY_CLASSES_ROOT, other) && !RegCloseKey(other));
        CHECK(!RegCreateKeyA(HKEY_CLASSES_ROOT, "MastTest.Class\\CLSID", &k) && !RegCloseKey(k));
        CHECK(!RegOpenKeyA(HKEY_CURRENT_USER, "MastInstead\\MastTest.Class\\CLSID", &k) && !RegCloseKey(k));
        CHECK(RegOpenKeyA(HKEY_LOCAL_MACHINE, "Software\\Classes\\MastTest.Class", &k) == ERROR_FILE_NOT_FOUND);
        CHECK(!RegOverridePredefKey(HKEY_CLASSES_ROOT, NULL) && RegOpenKeyA(HKEY_CLASSES_ROOT, "MastTest.Class", &k) == ERROR_FILE_NOT_FOUND);
        CHECK(RegOverridePredefKey((HKEY)0x1234, NULL) == ERROR_INVALID_HANDLE);
        // A key that is open here, while a child changes what is in it.
        CHECK(!RegCreateKeyA(HKEY_CURRENT_USER, top, &k));
        CHECK(!put(k, "shared", "parent") && !put(k, "away", "x") && !put(k, "mine", "stays"));
        CHECK(!RegCreateKeyA(k, "old", &other) && !RegCloseKey(other));
        CHECK(run("child") == 0);
        CHECK(is(k, "shared", "child") && is(k, "mine", "stays"));
        CHECK(RegQueryValueExA(k, "away", NULL, NULL, NULL, NULL) == ERROR_FILE_NOT_FOUND);
        CHECK(RegOpenKeyA(k, "old", &other) == ERROR_FILE_NOT_FOUND);
        CHECK(!RegOpenKeyA(k, "new\\deep", &other) && is(other, "", "from the child"));
        // The last to write counts.
        CHECK(!put(k, "shared", "parent again"));
        CHECK(run("reads") == 0 && is(k, "shared", "parent again"));
        // Much that counts for nothing: the hive is written anew when this ends.
        char text[80];
        for (int i = 0; i < 500; i++) { sprintf(text, "number %d", i); if (put(k, "often", text)) failures++; }
    } else if (!strcmp(what, "child")) {
        CHECK(!RegOpenKeyA(HKEY_CURRENT_USER, top, &k) && is(k, "shared", "parent"));
        CHECK(!put(k, "shared", "child") && !RegDeleteValueA(k, "away") && !RegDeleteKeyA(k, "old"));
        CHECK(!RegCreateKeyA(k, "new\\deep", &other) && !put(other, "", "from the child"));
        return failures;
    } else if (!strcmp(what, "reads")) {
        CHECK(!RegOpenKeyA(HKEY_CURRENT_USER, top, &k) && is(k, "shared", "parent again"));
        return failures;
    } else {
        // Another run: all is there that either process wrote, and nothing that either took away.
        CHECK(!RegOpenKeyA(HKEY_CURRENT_USER, top, &k));
        CHECK(is(k, "shared", "parent again") && is(k, "mine", "stays") && is(k, "often", "number 499"));
        CHECK(!RegOpenKeyA(k, "new\\deep", &other) && is(other, "", "from the child"));
        CHECK(RegOpenKeyA(k, "old", &other) == ERROR_FILE_NOT_FOUND && RegQueryValueExA(k, "away", NULL, NULL, NULL, NULL) == ERROR_FILE_NOT_FOUND);
    }
    printf("%s: done, %d failed\n", what, failures);
    return failures;
}
