// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What tests/msi/run.sh runs, as a 64-bit and as a 32-bit program: the functions of msi.dll with the packages beside it. It
// prints check.txt.

#include <windows.h>
#include <msi.h>
#include <msiquery.h>
#include <stdio.h>
#include <string.h>

#define ONE "{00010001-1111-4222-8333-444455556666}"
#define TWO "{00010002-1111-4222-8333-444455556666}"
#define FAILS "{00010004-1111-4222-8333-444455556666}"
#define MAIN "{00030001-1111-4222-8333-444455556666}"
#define FOLDER "C:\\Program Files\\Small Product\\"

static char here[300];
static const char *beside(const char *name) { static char path[400]; sprintf(path, "%s\\%s", here, name); return path; }
static const char *without(const char *w) { return !strncmp(w, "C:\\Program Files", 16) ? w + 3 : w; }

static void rows(MSIHANDLE db, const char *sql, MSIHANDLE given) {
    MSIHANDLE view, row;
    UINT e = MsiDatabaseOpenViewA(db, sql, &view);
    if (!e) e = MsiViewExecute(view, given);
    printf("%s: %u\n", sql, e);
    if (e) return;
    while (!(e = MsiViewFetch(view, &row))) {
        UINT n = MsiRecordGetFieldCount(row);
        for (UINT i = 1; i <= n; i++) {
            char b[300];
            DWORD size = sizeof b;
            MsiRecordGetStringA(row, i, b, &size);
            printf("%s%s", i > 1 ? " | " : "    ", b);
        }
        printf("\n");
        MsiCloseHandle(row);
    }
    printf("  then %u\n", e);
    MsiViewClose(view);
    MsiCloseHandle(view);
}
static void databases(void) {
    MSIHANDLE db, info, view, row;
    printf("open %u, nothing there %u\n", MsiOpenDatabaseA(beside("one.msi"), MSIDBOPEN_READONLY, &db), MsiOpenDatabaseA(beside("no.msi"), MSIDBOPEN_READONLY, &view));
    rows(db, "SELECT `File`, `FileName`, `FileSize` FROM `File` ORDER BY `FileSize`", 0);
    rows(db, "SELECT `File`.`File`, `Component`.`Directory_` FROM `File`, `Component` WHERE `File`.`Component_` = `Component`.`Component` AND `File`.`Sequence` > 2", 0);
    MSIHANDLE given = MsiCreateRecord(1);
    MsiRecordSetStringA(given, 1, "ProductName");
    rows(db, "SELECT `Value` FROM `Property` WHERE `Property` = ?", given);
    rows(db, "SELECT DISTINCT `Component_` FROM `Registry`", 0);
    rows(db, "SELECT `Nothing` FROM `Property`", 0);
    char b[200];
    DWORD size = sizeof b;
    UINT kind;
    INT number;
    FILETIME time;
    MsiGetSummaryInformationA(db, 0, 0, &info);
    MsiSummaryInfoGetPropertyA(info, 7, &kind, &number, &time, b, &size);
    printf("summary: %u %s\n", kind, b);
    MsiSummaryInfoGetPropertyA(info, 15, &kind, &number, &time, b, &size);
    printf("summary: %u %d\n", kind, number);
    MsiCloseHandle(info);
    printf("there: %d %d\n", MsiDatabaseIsTablePersistentA(db, "File"), MsiDatabaseIsTablePersistentA(db, "Nothing"));
    MsiCloseHandle(db);

    // One of its own.
    printf("create %u\n", MsiOpenDatabaseA("C:\\own.msi", MSIDBOPEN_CREATE, &db));
    rows(db, "CREATE TABLE `Things` (`Name` CHAR(30) NOT NULL, `Count` LONG, `Data` OBJECT PRIMARY KEY `Name`)", 0);
    rows(db, "INSERT INTO `Things` (`Name`, `Count`) VALUES ('pear', 3)", 0);
    rows(db, "INSERT INTO `Things` (`Name`, `Count`) VALUES ('apple', -70000)", 0);
    rows(db, "INSERT INTO `Things` (`Name`, `Count`) VALUES ('pear', 4)", 0);
    MSIHANDLE put = MsiCreateRecord(3);
    MsiRecordSetStringA(put, 1, "with data");
    MsiRecordSetInteger(put, 2, 9);
    printf("stream %u\n", MsiRecordSetStreamA(put, 3, beside("two.cab")));
    rows(db, "INSERT INTO `Things` (`Name`, `Count`, `Data`) VALUES (?, ?, ?)", put);
    rows(db, "UPDATE `Things` SET `Count` = 5 WHERE `Name` = 'pear'", 0);
    printf("commit %u\n", MsiDatabaseCommit(db));
    MsiCloseHandle(db);
    printf("again %u\n", MsiOpenDatabaseA("C:\\own.msi", MSIDBOPEN_TRANSACT, &db));
    rows(db, "SELECT `Name`, `Count` FROM `Things` ORDER BY `Name`", 0);
    MsiDatabaseOpenViewA(db, "SELECT `Data` FROM `Things` WHERE `Count` = 9", &view);
    MsiViewExecute(view, 0);
    if (!MsiViewFetch(view, &row)) {
        char head[4];
        DWORD n = 4, all = MsiRecordDataSize(row, 1);
        MsiRecordReadStream(row, 1, head, &n);
        printf("a stream: %s, starts %.4s\n", all > 90000 ? "long" : "short", head);
        MsiCloseHandle(row);
    }
    MsiCloseHandle(view);
    rows(db, "DELETE FROM `Things` WHERE `Count` = 5", 0);
    rows(db, "SELECT `Name` FROM `Things`", 0);
    MsiCloseHandle(db);
}
static void session(void) {
    MSIHANDLE p;
    char b[300];
    DWORD size = sizeof b;
    printf("package %u\n", MsiOpenPackageExA(beside("one.msi"), 0, &p));
    const char *conditions[] = { "GREETING = \"none\"", "NOT Installed AND VersionNT64", "1 < 2 AND \"a\" ~= \"A\"", "GREETING >< \"on\"", "Nothing", "(", "", 0 };
    for (int i = 0; conditions[i]; i++) printf("  '%s': %d\n", conditions[i], MsiEvaluateConditionA(p, conditions[i]));
    MSIHANDLE r = MsiCreateRecord(2);
    MsiRecordSetStringA(r, 0, "[1] has [2], [\\[]ProductName[\\]] is [ProductName]{, not [Nothing]}{, but [2]}");
    MsiRecordSetStringA(r, 1, "It");
    MsiRecordSetInteger(r, 2, 7);
    MsiFormatRecordA(p, r, b, &size);
    printf("  %s\n", b);
    printf("  costs %u %u %u\n", MsiDoActionA(p, "CostInitialize"), MsiDoActionA(p, "FileCost"), MsiDoActionA(p, "CostFinalize"));
    size = sizeof b;
    MsiGetTargetPathA(p, "SUB", b, &size);
    printf("  %s\n", without(b));
    INSTALLSTATE now, then;
    MsiSetFeatureStateA(p, "Extra", INSTALLSTATE_LOCAL);
    UINT e = MsiGetFeatureStateA(p, "Extra", &now, &then);
    printf("  Extra %u: %d %d\n", e, now, then);
    e = MsiGetComponentStateA(p, "c_never", &now, &then);
    printf("  c_never %u: %d %d\n", e, now, then);
    MsiCloseHandle(p);
}
static void state(const char *product) {
    char b[300];
    DWORD n = sizeof b;
    printf("  state %d", MsiQueryProductStateA(product));
    if (!MsiGetProductInfoA(product, "VersionString", b, &n)) printf(", version %s", b);
    n = sizeof b;
    if (!MsiGetProductInfoA(product, "InstalledProductName", b, &n)) printf(", name %s", b);
    n = sizeof b;
    INSTALLSTATE i = MsiGetComponentPathA(product, MAIN, b, &n);
    printf(", file %d %s", i, i > 0 ? without(b) : "");
    printf(", features %d %d\n", MsiQueryFeatureStateA(product, "Main"), MsiQueryFeatureStateA(product, "Extra"));
}
static void file(const char *path) {
    char b[300];
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    DWORD n = 0, sum = 0, size = 0;
    const char *name = strrchr(path, '\\') + 1;
    if (f == INVALID_HANDLE_VALUE) { printf("  %s: %lu\n", name, GetLastError()); return; }
    char first[80] = "";
    while (ReadFile(f, b, sizeof b, &n, 0) && n) {
        if (!size) { memcpy(first, b, n < 79 ? n : 79); first[n < 79 ? n : 79] = 0; for (char *p = first; *p; p++) if (*p < 32 || *p > 126) { *p = 0; break; } }
        for (DWORD i = 0; i < n; i++) sum = sum * 31 + (BYTE)b[i];
        size += n;
    }
    printf("  %s: %lu bytes, %08lx, %s\n", name, size, sum, first);
    CloseHandle(f);
}
static void what_is_there(void) {
    static const char *names[] = { "hello.txt", "A longer name.txt", "sub\\odd.bin", "extra.txt", "later64.txt", "later32.txt", 0 };
    char path[300];
    for (int i = 0; names[i]; i++) { sprintf(path, FOLDER "%s", names[i]); file(path); }
    HKEY k;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Small", 0, KEY_READ | KEY_WOW64_64KEY, &k)) printf("  no key\n");
    else {
        static const char *values[] = { "Folder", "Number", "Bytes", "Many", "Greeting", "File", 0 };
        for (int i = 0; values[i]; i++) {
            BYTE b[300];
            DWORD kind = 0, n = sizeof b;
            if (RegQueryValueExA(k, values[i], 0, &kind, b, &n)) { printf("  no %s\n", values[i]); continue; }
            printf("  %s, kind %lu:", values[i], kind);
            if (kind == REG_SZ) printf(" %s\n", without((char *)b)); else { for (DWORD j = 0; j < n; j++) printf(" %02x", b[j]); printf("\n"); }
        }
        RegCloseKey(k);
    }
    char b[100];
    GetPrivateProfileStringA("one", "version", "none", b, sizeof b, FOLDER "small.ini");
    printf("  ini %s, empty %s, shortcut %s\n", b, GetFileAttributesA(FOLDER "empty") == INVALID_FILE_ATTRIBUTES ? "gone" : "there",
        GetFileAttributesA("C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\Small Product.lnk") == INVALID_FILE_ATTRIBUTES ? "gone" : "there");
}
static int CALLBACK told(LPVOID context, UINT kind, LPCSTR text) {
    // What a setup with its own window sees: errors, and how many actions there were.
    int *counts = context;
    if (kind >> 24 == INSTALLMESSAGE_ACTIONSTART >> 24) counts[0]++;
    if (kind >> 24 == INSTALLMESSAGE_ACTIONDATA >> 24) counts[1]++;
    if (kind >> 24 == INSTALLMESSAGE_PROGRESS >> 24) counts[2]++;
    if (kind >> 24 == INSTALLMESSAGE_ERROR >> 24) printf("  told: %s\n", text);
    return kind >> 24 == INSTALLMESSAGE_ERROR >> 24 ? 0 : IDOK;
}
int main(void) {
    int counts[3] = {0};
    char b[300];
    GetModuleFileNameA(0, here, sizeof here);
    *strrchr(here, '\\') = 0;
    setvbuf(stdout, 0, _IONBF, 0);
    databases();
    session();
    printf("level %d\n", MsiSetInternalUI(INSTALLUILEVEL_NONE, 0));
    MsiSetExternalUIA(told, INSTALLLOGMODE_ERROR | INSTALLLOGMODE_ACTIONSTART | INSTALLLOGMODE_ACTIONDATA | INSTALLLOGMODE_PROGRESS, counts);
    printf("not there: %d %u\n", MsiQueryProductStateA(ONE), MsiConfigureProductA(ONE, 0, INSTALLSTATE_ABSENT));
    printf("refused: %u\n", MsiInstallProductA(beside("one.msi"), "REFUSED=1"));
    printf("fails: %u\n", MsiInstallProductA(beside("fails.msi"), ""));
    state(FAILS);
    what_is_there();
    file("C:\\undone.txt");
    printf("install: %u\n", MsiInstallProductA(beside("one.msi"), "GREETING=\"Two words\""));
    printf("  heard %s %s %s\n", counts[0] > 20 ? "actions" : "too few actions", counts[1] > 5 ? "data" : "too little data", counts[2] > 5 ? "progress" : "too little progress");
    state(ONE);
    what_is_there();
    printf("add Extra: %u\n", MsiConfigureFeatureA(ONE, "Extra", INSTALLSTATE_LOCAL));
    state(ONE);
    file(FOLDER "extra.txt");
    DeleteFileA(FOLDER "hello.txt");
    printf("repair: %u\n", MsiReinstallProductA(ONE, REINSTALLMODE_FILEOLDERVERSION | REINSTALLMODE_MACHINEDATA | REINSTALLMODE_SHORTCUT));
    file(FOLDER "hello.txt");
    printf("newer: %u\n", MsiInstallProductA(beside("two.msi"), ""));
    state(ONE);
    state(TWO);
    what_is_there();
    for (DWORD i = 0; !MsiEnumProductsA(i, b); i++) printf("  product %s\n", b);
    for (DWORD i = 0; !MsiEnumRelatedProductsA("{00020000-1111-4222-8333-444455556666}", 0, i, b); i++) printf("  related %s\n", b);
    printf("remove: %u\n", MsiConfigureProductA(TWO, INSTALLLEVEL_DEFAULT, INSTALLSTATE_ABSENT));
    state(TWO);
    what_is_there();
    printf("folder %s\n", GetFileAttributesA("C:\\Program Files\\Small Product") == INVALID_FILE_ATTRIBUTES ? "gone" : "there");
    return 0;
}
