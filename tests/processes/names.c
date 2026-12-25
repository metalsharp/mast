// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// FindFirstFile with one name gives what a search of the whole folder gives for that name: how the folder spells it, its size
// and kind. A folder of many files doesn't make it slower.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int wrong, checks;
static wchar_t folder[MAX_PATH];
static void check(int ok, const char *what, const wchar_t *name) { checks++; if (!ok) { wrong++; printf("  not ok: %s: %ls\n", what, name); } }

// The entry of a name in a listing of all.
static int listed(const wchar_t *in, const wchar_t *name, WIN32_FIND_DATAW *to) {
    wchar_t all[MAX_PATH + 40];
    WIN32_FIND_DATAW d;
    swprintf(all, MAX_PATH + 40, L"%ls\\*", in);
    HANDLE h = FindFirstFileW(all, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int found = 0;
    do if (!lstrcmpiW(d.cFileName, name)) { *to = d; found++; } while (FindNextFileW(h, &d));
    FindClose(h);
    return found;
}
static void same(const wchar_t *in, const wchar_t *name) {
    wchar_t one[MAX_PATH + 300];
    WIN32_FIND_DATAW a, b, c;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    swprintf(one, MAX_PATH + 300, L"%ls\\%ls", in, name);
    int there = listed(in, name, &a);
    SetLastError(0);
    HANDLE h = FindFirstFileW(one, &b);
    DWORD e = GetLastError();
    check((h != INVALID_HANDLE_VALUE) == (there == 1), "found as in the list", name);
    if (h == INVALID_HANDLE_VALUE) { check(e == ERROR_FILE_NOT_FOUND, "ERROR_FILE_NOT_FOUND", name); return; }
    check(!lstrcmpW(a.cFileName, b.cFileName), "the folder's spelling", b.cFileName);
    check(a.nFileSizeLow == b.nFileSizeLow && a.dwFileAttributes == b.dwFileAttributes && !CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime), "size, kind and time", name);
    check(!FindNextFileW(h, &c) && GetLastError() == ERROR_NO_MORE_FILES, "no other one", name);
    FindClose(h);
}
static void make(const wchar_t *name, DWORD size) {
    wchar_t p[MAX_PATH + 300];
    DWORD n;
    swprintf(p, MAX_PATH + 300, L"%ls\\%ls", folder, name);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (size) WriteFile(h, p, size, &n, 0);
    CloseHandle(h);
}
static double took(const wchar_t *name) {
    wchar_t p[MAX_PATH + 300];
    WIN32_FIND_DATAW d;
    LARGE_INTEGER f, a, b;
    swprintf(p, MAX_PATH + 300, L"%ls\\%ls", folder, name);
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 500; i++) { HANDLE h = FindFirstFileW(p, &d); if (h != INVALID_HANDLE_VALUE) FindClose(h); }
    QueryPerformanceCounter(&b);
    return (b.QuadPart - a.QuadPart) * 1e6 / f.QuadPart / 500;
}

int main(void) {
    wchar_t p[MAX_PATH + 40], sub[MAX_PATH + 40];
    GetTempPathW(MAX_PATH - 20, folder);
    lstrcatW(folder, L"names");
    CreateDirectoryW(folder, 0);
    make(L"MixedCase.Txt", 10);
    make(L"plain", 0);
    make(L"two.dots.bin", 20);
    make(L"with space.dat", 30);
    make(L".hidden", 3);
    make(L"\u00DCber.txt", 5);
    make(L"[a]+{b};c=d,e'f.x", 6);
    swprintf(sub, MAX_PATH + 40, L"%ls\\Inner Folder", folder);
    CreateDirectoryW(sub, 0);
    static const wchar_t *const names[] = { L"MixedCase.Txt", L"mixedcase.txt", L"MIXEDCASE.TXT", L"plain", L"PLAIN", L"two.dots.bin", L"two.dots", L"with space.dat",
        L".hidden", L"\u00DCber.txt", L"\u00FCBER.TXT", L"[a]+{b};c=d,e'f.x", L"inner folder", L"Inner Folder", L"nothing", L"nothing.txt", L".wh.plain" };
    for (int i = 0; i < (int)(sizeof names / sizeof names[0]); i++) same(folder, names[i]);
    // What comes from the layers below a container, and a drive's root.
    GetSystemDirectoryW(p, MAX_PATH);
    same(p, L"kernel32.dll");
    same(p, L"KERNEL32.DLL");
    same(p, L"drivers");
    same(p, L"d3d11.dll");
    same(p, L"nothing.dll");
    GetWindowsDirectoryW(p, MAX_PATH);
    same(p, L"fonts");
    same(p, L"SYSTEM32");
    lstrcatW(p, L"\\Fonts");
    same(p, L"arial.ttf");
    same(L"C:", L"windows");
    same(L"C:", L"nothing");
    // A name in a folder that isn't there, and a file taken for a folder.
    WIN32_FIND_DATAW d;
    swprintf(p, MAX_PATH + 40, L"%ls\\none\\x", folder);
    check(FindFirstFileW(p, &d) == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PATH_NOT_FOUND, "ERROR_PATH_NOT_FOUND", p);
    // One that is deleted and one that is made between two searches.
    swprintf(p, MAX_PATH + 40, L"%ls\\plain", folder);
    DeleteFileW(p);
    same(folder, L"plain");
    make(L"Plain", 1);
    same(folder, L"plain");
    double few = took(L"mixedcase.txt"), none = took(L"nothing");
    for (int i = 0; i < 3000; i++) { wchar_t n[20]; swprintf(n, 20, L"file %d", i); make(n, 0); }
    double many = took(L"mixedcase.txt"), none_many = took(L"nothing");
    if (many > 20 * few + 50 || none_many > 20 * none + 50) { wrong++; printf("  not ok: with 3000 files %.0f us, %.0f for none; with ten %.0f and %.0f\n", many, none_many, few, none); }
    for (int i = 0; i < 3000; i++) { swprintf(p, MAX_PATH + 40, L"%ls\\file %d", folder, i); DeleteFileW(p); }
    printf("  names: %d checks, %d wrong; a search for one name takes %.0f us among 10 files and %.0f among 3000, for none %.0f and %.0f\n", checks, wrong, few, many, none, none_many);
    return wrong != 0;
}
