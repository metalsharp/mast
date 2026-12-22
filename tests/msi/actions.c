// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The custom actions of tests/msi/make.py's packages, as a 64-bit and a 32-bit DLL.

#include <windows.h>
#include <msi.h>
#include <msiquery.h>

static void put(const char *path, const char *text) {
    DWORD n;
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, text, lstrlenA(text), &n, 0);
    CloseHandle(f);
}
// At once: reads and sets a property, reads a table, writes to the log.
__declspec(dllexport) UINT __stdcall Now(MSIHANDLE session) {
    char name[64], line[200], value[64];
    DWORD n = sizeof name;
    if (MsiGetPropertyA(session, "ProductName", name, &n)) return ERROR_INSTALL_FAILURE;
    MSIHANDLE db = MsiGetActiveDatabase(session), view, row;
    n = 0;
    if (MsiDatabaseOpenViewA(db, "SELECT `Value` FROM `Property` WHERE `Property` = 'Manufacturer'", &view) || MsiViewExecute(view, 0) || MsiViewFetch(view, &row)) return ERROR_INSTALL_FAILURE;
    n = sizeof value;
    MsiRecordGetStringA(row, 1, value, &n);
    MsiCloseHandle(row);
    MsiViewClose(view);
    MsiCloseHandle(view);
    MsiCloseHandle(db);
    wsprintfA(line, "%s by %s, %d bits", name, value, (int)sizeof(void *) * 8);
    MsiSetPropertyA(session, sizeof(void *) == 8 ? "SAID64" : "SAID32", line);
    MSIHANDLE told = MsiCreateRecord(1);
    MsiRecordSetStringA(told, 0, "An action says [1]");
    MsiRecordSetStringA(told, 1, line);
    MsiProcessMessage(session, INSTALLMESSAGE_INFO, told);
    MsiCloseHandle(told);
    return ERROR_SUCCESS;
}
// Later: its data says the file that it writes.
__declspec(dllexport) UINT __stdcall Later(MSIHANDLE session) {
    char path[300], line[100], product[64];
    DWORD n = sizeof path, m = sizeof product;
    if (MsiGetPropertyA(session, "CustomActionData", path, &n)) return ERROR_INSTALL_FAILURE;
    MsiGetPropertyA(session, "ProductCode", product, &m);
    wsprintfA(line, "%d %d %s", (int)sizeof(void *) * 8, MsiGetMode(session, MSIRUNMODE_SCHEDULED) | MsiGetMode(session, MSIRUNMODE_ROLLBACK) << 1, product);
    put(path, line);
    return ERROR_SUCCESS;
}
// The files that the ones above made aren't the package's own.
__declspec(dllexport) UINT __stdcall Clean(MSIHANDLE session) {
    char path[300];
    DWORD n = sizeof path - 20;
    if (MsiGetPropertyA(session, "CustomActionData", path, &n)) return ERROR_INSTALL_FAILURE;
    lstrcpyA(path + n, "later64.txt"); DeleteFileA(path);
    lstrcpyA(path + n, "later32.txt"); DeleteFileA(path);
    return ERROR_SUCCESS;
}
__declspec(dllexport) UINT __stdcall Fail(MSIHANDLE session) { return ERROR_INSTALL_FAILURE; }
BOOL WINAPI DllMainCRTStartup(HINSTANCE m, DWORD why, LPVOID p) { return TRUE; }
