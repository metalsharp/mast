// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/folders.c: folders of the Mac's that the user picks. run.sh answers the panels: a file in a folder, that
// folder itself, and it once more. `folders again` is the next start, and `folders other` a process that ran before the pick.

#define UNICODE
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <stdio.h>
#include <wchar.h>

static int failed, checks;
#define CHECK(x, ...) do { checks++; if (!(x)) { failed++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define NAME L"My Library \x00F6"

static int pick(wchar_t *to) {
    BROWSEINFOW bi = { 0 };
    bi.lpszTitle = L"A library";
    LPITEMIDLIST l = SHBrowseForFolderW(&bi);
    int ok = l && SHGetPathFromIDListW(l, to);
    CoTaskMemFree(l);
    return ok;
}
static int read_all(const wchar_t *path, char *to) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    ReadFile(h, to, 31, &n, NULL);
    to[n] = 0;
    CloseHandle(h);
    return 1;
}

/// What holds for the folder on the drive `d` in every process and at every start.
static void look(wchar_t d) {
    wchar_t root[4] = { d, L':', L'\\', 0 }, p[MAX_PATH], q[MAX_PATH];
    char text[32];
    CHECK(GetLogicalDrives() & (1 << (d - L'A')), "no drive %lc", d);
    CHECK(GetDriveTypeW(root) == DRIVE_FIXED, "its type");
    DWORD a = GetFileAttributesW(root);
    CHECK(a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY, "the root's attributes: %lx", a);
    // The root has the folder and nothing else.
    WIN32_FIND_DATAW f;
    int names = 0, right = 0;
    swprintf(p, MAX_PATH, L"%lc:\\*", d);
    HANDLE h = FindFirstFileW(p, &f);
    CHECK(h != INVALID_HANDLE_VALUE, "the root's list");
    if (h != INVALID_HANDLE_VALUE) {
        do { if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..")) { names++; right += !wcscmp(f.cFileName, NAME) && f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY; } } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    CHECK(names == 1 && right == 1, "%d names in the root, %d right", names, right);
    swprintf(p, MAX_PATH, L"%lc:\\" NAME, d);
    a = GetFileAttributesW(p);
    CHECK(a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY, "the folder's attributes: %lx", a);
    h = FindFirstFileW(p, &f);
    CHECK(h != INVALID_HANDLE_VALUE && !wcscmp(f.cFileName, NAME), "the folder by FindFirstFile");
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    // Its files, by any case and with `..`.
    swprintf(p, MAX_PATH, L"%lc:\\" NAME L"\\steamapps\\one.acf", d);
    CHECK(read_all(p, text) && !strcmp(text, "one"), "a file in it");
    swprintf(q, MAX_PATH, L"%lc:/MY LIBRARY \x00F6/steamapps/../SteamApps/ONE.ACF", towlower(d));
    CHECK(read_all(q, text) && !strcmp(text, "one"), "the same in capitals");
    h = CreateFileW(q, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = GetFinalPathNameByHandleW(h, q, MAX_PATH, 0);
    CHECK(n && !_wcsicmp(q + 4, p), "its whole path: %ls", n ? q : L"(none)");
    CloseHandle(h);
    // Nothing is made or taken away in the root.
    swprintf(p, MAX_PATH, L"%lc:\\new.txt", d);
    h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED, "a file in the root: %lu", GetLastError());
    swprintf(p, MAX_PATH, L"%lc:\\new", d);
    CHECK(!CreateDirectoryW(p, NULL) && GetLastError() == ERROR_ACCESS_DENIED, "a folder in the root: %lu", GetLastError());
    CHECK(GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND, "what isn't there: %lu", GetLastError());
    swprintf(p, MAX_PATH, L"%lc:\\" NAME, d);
    CHECK(!RemoveDirectoryW(p), "the folder can't be removed");
    CHECK(!CreateDirectoryW(p, NULL) && GetLastError() == ERROR_ALREADY_EXISTS, "it is there already: %lu", GetLastError());
    ULARGE_INTEGER room = { 0 }, whole = { 0 };
    CHECK(GetDiskFreeSpaceExW(p, &room, &whole, NULL) && whole.QuadPart > room.QuadPart && room.QuadPart, "the room of its volume");
    ULARGE_INTEGER by_root = { 0 };
    CHECK(GetDiskFreeSpaceExW(root, &room, &by_root, NULL) && by_root.QuadPart == whole.QuadPart, "the room by the root");
    // By a handle too: FileFsFullSizeInformation, in units of 4096 bytes.
    LONG (WINAPI *query)(HANDLE, void *, void *, ULONG, int) = (void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryVolumeInformationFile");
    struct { LONGLONG whole, mine, left; DWORD sectors, bytes; } size = { 0 };
    ULONG_PTR io[2];
    h = CreateFileW(root, FILE_READ_ATTRIBUTES, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    CHECK(h != INVALID_HANDLE_VALUE && query(h, io, &size, sizeof size, 7) == 0 && size.whole == (LONGLONG)(whole.QuadPart / 4096), "the room by a handle of the root");
    CloseHandle(h);
}

int wmain(int argc, wchar_t **argv);
int main(void) { int n; wchar_t **a = CommandLineToArgvW(GetCommandLineW(), &n); return wmain(n, a); }
int wmain(int argc, wchar_t **argv) {
    HANDLE ready = CreateEventW(NULL, FALSE, FALSE, L"MastFoldersReady"), go = CreateEventW(NULL, FALSE, FALSE, L"MastFoldersGo");
    if (argc > 1) {
        // The file's grant came first, and is a drive whose root is the folder.
        if (!wcscmp(argv[1], L"other")) {
            CHECK(!(GetLogicalDrives() & (1 << 6)) && GetFileAttributesW(L"G:\\") == INVALID_FILE_ATTRIBUTES, "G: before the pick");
            SetEvent(ready);
            WaitForSingleObject(go, 20000);
        }
        look(L'G');
        char text[32];
        CHECK(read_all(L"F:\\steamapps\\one.acf", text) && !strcmp(text, "one"), "the drive that is the folder");
        printf("folders %ls: %d checks, %d failed\n", argv[1], checks, failed);
        return failed;
    }
    CoInitialize(NULL);
    wchar_t self[MAX_PATH], line[MAX_PATH + 20], p[MAX_PATH] = L"", q[MAX_PATH] = L"", file[MAX_PATH] = L"";
    OPENFILENAMEW ofn = { sizeof ofn };
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    CHECK(GetOpenFileNameW(&ofn) && !wcscmp(file, L"F:\\libraryfolder.vdf"), "the file: %ls", file);
    GetModuleFileNameW(NULL, self, MAX_PATH);
    swprintf(line, MAX_PATH + 20, L"\"%ls\" other", self);
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi = { 0 };
    CHECK(CreateProcessW(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi), "the other process");
    CHECK(WaitForSingleObject(ready, 20000) == WAIT_OBJECT_0, "it runs");
    CHECK(pick(p) && !wcscmp(p, L"G:\\" NAME), "the folder: %ls", p);
    CHECK(pick(q) && !wcscmp(p, q), "it again: %ls", q);
    SetEvent(go);
    CHECK(WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0, "the other's end");
    DWORD code = 99;
    GetExitCodeProcess(pi.hProcess, &code);
    CHECK(code == 0, "the other failed %lu", code);
    look(L'G');
    // What is made in the folder is in the Mac's.
    CHECK(CreateDirectoryW(L"G:\\" NAME L"\\steamapps\\common", NULL), "a folder made: %lu", GetLastError());
    HANDLE h = CreateFileW(L"G:\\" NAME L"\\steamapps\\part", GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    DWORD n = 0;
    CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, "made", 4, &n, NULL), "a file made");
    CloseHandle(h);
    CHECK(MoveFileW(L"G:\\" NAME L"\\steamapps\\part", L"G:\\" NAME L"\\steamapps\\common\\made.txt"), "moved: %lu", GetLastError());
    CHECK(!MoveFileW(L"G:\\" NAME L"\\steamapps\\common\\made.txt", L"G:\\made.txt"), "not to the root");
    CHECK(SetCurrentDirectoryW(L"G:\\" NAME) && GetFileAttributesW(L"steamapps\\common\\made.txt") != INVALID_FILE_ATTRIBUTES, "by the current folder");
    printf("folders: %d checks, %d failed\n", checks, failed);
    return failed;
}
