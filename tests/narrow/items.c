// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// shell32's and version.dll's rarer functions: item lists and what is below them, names cleaned and resolved, items made from
// others, icons, and where a file is to be installed; and comctl32's arrays, copied and sorted.
#define _WIN32_WINNT 0x0A00
#include <initguid.h>
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <commctrl.h>

void *memset(void *p, int c, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = (char)c; return p; }
void *memcpy(void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) ((volatile char *)p)[i] = ((const char *)q)[i]; return p; }
int memcmp(const void *p, const void *q, size_t n) { for (size_t i = 0; i < n; i++) if (((const char *)p)[i] != ((const char *)q)[i]) return 1; return 0; }

static void say(const char *format, ...) {
    char text[1100];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}

static const GUID windows_folder = { 0xF38BF404, 0x1D43, 0x42F2, { 0x93, 0x05, 0x67, 0xDE, 0x0B, 0x28, 0xFC, 0x23 } };
static WCHAR w[600], v[600];
static char t[600];
typedef BOOL (WINAPI *IsExe)(PCWSTR);
typedef int (WINAPI *Cleanup)(PCWSTR, PWSTR);
typedef int (WINAPI *Resolve)(PWSTR, PCWSTR *, UINT);
typedef BOOL (WINAPI *Unique)(PWSTR, UINT, PCWSTR, PCWSTR, PCWSTR);
typedef int (WINAPI *Command)(PCWSTR, PWSTR, int, DWORD);
typedef LPITEMIDLIST (WINAPI *First)(LPCITEMIDLIST);
static int CALLBACK by_number(void *a, void *b, LPARAM l) { return (*(int *)a - *(int *)b) * (int)l; }
void start(void) {
    CoInitialize(NULL);
    LPITEMIDLIST folder = ILCreateFromPathW(L"C:\\Windows"), below = ILCreateFromPathW(L"C:\\Windows\\System32\\kernel32.dll"), direct = ILCreateFromPathW(L"C:\\Windows\\System32");
    say("lists: %d", ILIsParent(folder, below, FALSE));
    say(" %d %d", ILIsParent(folder, below, TRUE), ILIsParent(folder, direct, TRUE));
    say(" %d %d", ILIsParent(below, folder, FALSE), ILFindChild(folder, below) != NULL);
    LPITEMIDLIST next = ILGetNext(folder);
    say(" %d %d", next->mkid.cb, ILGetNext(next) == NULL);
    HMODULE shell = GetModuleHandleW(L"shell32.dll");
    LPITEMIDLIST first = ((First)(void *)GetProcAddress(shell, "ILCloneFirst"))(folder);
    say(" %d\n", ILIsEqual(first, folder));
    HRESULT r;
    PWSTR name = NULL;
    r = SHGetNameFromIDList(below, SIGDN_FILESYSPATH, &name);
    say("items: %lx %ls", r, name);
    CoTaskMemFree(name);
    IShellItem *item = NULL, *other = NULL;
    r = SHCreateItemFromIDList(direct, &IID_IShellItem, (void **)&item);
    r = SHCreateItemFromRelativeName(item, L"ntdll.dll", NULL, &IID_IShellItem, (void **)&other);
    say(" %lx", r);
    if (other) { other->lpVtbl->GetDisplayName(other, SIGDN_FILESYSPATH, &name); say(" %ls", name); other->lpVtbl->Release(other); }
    r = SHGetKnownFolderItem(&windows_folder, 0, NULL, &IID_IShellItem, (void **)&other);
    say(" %lx", r);
    if (other) { other->lpVtbl->GetDisplayName(other, SIGDN_NORMALDISPLAY, &name); say(" %ls", name); }
    IShellItemArray *array = NULL;
    LPCITEMIDLIST two[2] = { folder, below };
    r = SHCreateShellItemArrayFromIDLists(2, two, &array);
    DWORD n = 0;
    if (array) array->lpVtbl->GetCount(array, &n);
    say(" %lx %d", r, (int)n);
    WIN32_FIND_DATAA data;
    r = SHGetDataFromIDListA(NULL, below, SHGDFIL_FINDDATA, &data, sizeof data);
    say(" %lx %d\n", r, lstrcmpiA(data.cFileName, "kernel32.dll"));
    IsExe is = (IsExe)(void *)GetProcAddress(shell, "PathIsExe");
    say("names: %d %d", is(L"C:\\a.EXE"), is(L"C:\\a.txt"));
    lstrcpyW(w, L"a:b\\c?.txt");
    int k = ((Cleanup)(void *)GetProcAddress(shell, "PathCleanupSpec"))(NULL, w);
    say(" %d %ls", k, w);
    lstrcpyW(w, L"kernel32.dll");
    k = ((Resolve)(void *)GetProcAddress(shell, "PathResolve"))(w, NULL, 1);
    say(" %d %d", k, lstrcmpiW(w, L"C:\\Windows\\System32\\kernel32.dll"));
    lstrcpyW(w, L"C:\\Windows\\nothing.here");
    k = ((Resolve)(void *)GetProcAddress(shell, "PathResolve"))(w, NULL, 1);
    say(" %d", k);
    k = ((Unique)(void *)GetProcAddress(shell, "PathMakeUniqueName"))(w, 300, NULL, L"kernel32.dll", L"C:\\Windows\\System32");
    say(" %d %ls", k, w);
    k = ((Command)(void *)GetProcAddress(shell, "PathProcessCommand"))(L"C:\\Windows\\System32\\kernel32.dll some more", w, 300, 3);
    say(" %d %ls", k, w);
    lstrcpyA(t, "%SystemDrive%\\x");
    DWORD e = DoEnvironmentSubstA(t, 100);
    say(" %lx %s", e, t);
    WCHAR index = 0;
    lstrcpyW(w, L"C:\\Windows\\none.exe");
    HICON icon = ExtractAssociatedIconW(NULL, w, &index);
    HICON copy = DuplicateIcon(NULL, icon);
    say(" %d %d\n", icon != NULL, copy != NULL && copy != icon);
    UINT a = 300, b = 300;
    k = VerFindFileW(VFFF_ISSHAREDFILE, L"kernel32.dll", NULL, L"C:\\App", w, &a, v, &b);
    say("versions: %d %d %d", k & 1, (int)a, (int)b);
    say(" %ls", v);
    a = 3;
    b = 300;
    k = VerFindFileW(0, L"none.dll", NULL, L"C:\\App", w, &a, v, &b);
    say(" %d %d %ls", k, (int)a, v);
    char from[300], to[300];
    GetTempPathA(300, from);
    wsprintfA(to, "%sMastInstall", from);
    CreateDirectoryA(to, NULL);
    wsprintfA(t, "%sone.dat", from);
    CloseHandle(CreateFileA(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
    char rest[300];
    a = 300;
    e = VerInstallFileA(0, "one.dat", "two.dat", from, to, "", rest, &a);
    DeleteFileA(t);
    say(" %lx", e);
    a = 300;
    e = VerInstallFileA(0, "one.dat", "two.dat", from, to, "", rest, &a);
    say(" %lx", e);
    wsprintfA(t, "%s\\two.dat", to);
    say(" %d", DeleteFileA(t));
    RemoveDirectoryA(to);
    e = VerLanguageNameA(0x409, t, 100);
    say(" %s\n", t);
    HDSA list = DSA_Create(sizeof(int), 4);
    int numbers[] = { 5, 1, 9, 3, 7, 1 };
    for (int i = 0; i < 6; i++) DSA_InsertItem(list, DA_LAST, &numbers[i]);
    HDSA twin = DSA_Clone(list);
    say("arrays: %d", DSA_Sort(twin, by_number, -1));
    for (int i = 0; i < 6; i++) say(" %d", *(int *)DSA_GetItemPtr(twin, i));
    say(" %d\n", *(int *)DSA_GetItemPtr(list, 0));
    ExitProcess(0);
}
