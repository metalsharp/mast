// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The shell's folders and item lists: SHGetDesktopFolder, IShellFolder2, IEnumIDList, SHBindToParent, what IShellItem binds to,
// SHGetFileInfo's icons, and SHBrowseForFolder with the program's function. tests/gui/run.sh runs it with one answer of the panel.

#include <windows.h>
#include <initguid.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>

// From Microsoft's documentation; not every mingw-w64 has them.
#define HANDLER(n, a, b, c, ...) static const GUID my_##n = { a, b, c, { __VA_ARGS__ } }
HANDLER(BHID_SFObject, 0x3981E224, 0xF559, 0x11D3, 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5);
HANDLER(BHID_DataObject, 0xB8C0BD9F, 0xED24, 0x455C, 0x83, 0xE6, 0xD5, 0x39, 0x0C, 0x4F, 0xE8, 0xC4);
HANDLER(BHID_Stream, 0x1CEBB3AB, 0x7C10, 0x499A, 0xA4, 0x17, 0x92, 0xCA, 0x16, 0xC4, 0xCB, 0x83);
HANDLER(BHID_EnumItems, 0x94F60519, 0x2850, 0x4924, 0xAA, 0x5A, 0xD1, 0x5E, 0x84, 0x86, 0x80, 0x39);
static const GUID windows = { 0xF38BF404, 0x1D43, 0x42F2, { 0x93, 0x05, 0x67, 0xDE, 0x0B, 0x28, 0xFC, 0x23 } };

static int checks, failures;
#define CHECK(x, ...) do { checks++; if (!(x)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf(" (error %lu)\n", GetLastError()); } } while (0)
#define SAME(a, b) (lstrcmpiW(a, b) == 0)

static const wchar_t *text(STRRET *r, LPCITEMIDLIST l) {
    static wchar_t b[4][MAX_PATH]; static int i; wchar_t *p = b[i++ & 3];
    p[0] = 0;
    StrRetToBufW(r, l, p, MAX_PATH);
    return p;
}
static const wchar_t *name(IShellFolder *f, LPCITEMIDLIST l, DWORD flags) {
    STRRET r; memset(&r, 0x55, sizeof r);
    if (f->GetDisplayNameOf(l, flags, &r) != S_OK) return L"(none)";
    return text(&r, l);
}
static void write(const wchar_t *path, int n) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD w; char c[4096]; memset(c, 'x', sizeof c);
    while (n > 0) { WriteFile(h, c, n > 4096 ? 4096 : n, &w, NULL); n -= 4096; }
    CloseHandle(h);
}
static int ids(LPCITEMIDLIST l) { int n = 0; for (; l && l->mkid.cb; l = ILGetNext(l)) n++; return n; }

static void lists() {
    LPITEMIDLIST l = ILCreateFromPathW(L"C:\\Folders\\sub\\inner.txt"), two = ILCreateFromPathW(L"C:\\Folders");
    CHECK(ids(l) == 4, "one ID for each name: %d", ids(l));
    LPITEMIDLIST below = ILFindChild(two, l);
    CHECK(ids(below) == 2, "the part below: %d", ids(below));
    LPITEMIDLIST c = ILCombine(two, below);
    CHECK(c && ILIsEqual(c, l) && ILGetSize(c) == ILGetSize(l), "put together again");
    CHECK(ILRemoveLastID(c) && ids(c) == 3, "without the last: %d", ids(c));
    wchar_t p[MAX_PATH] = L"";
    CHECK(SHGetPathFromIDListW(c, p) && SAME(p, L"C:\\Folders\\sub"), "its path: %ls", p);
    LPITEMIDLIST first = ILCloneFirst(l);
    CHECK(SHGetPathFromIDListW(first, p) && SAME(p, L"C:\\"), "the first is the drive: %ls", p);
    CHECK(SHGetPathFromIDListW(l, p) && SAME(p, L"C:\\Folders\\sub\\inner.txt"), "the whole path: %ls", p);
    ILFree(l); ILFree(two); ILFree(c); ILFree(first);
    typedef HRESULT (WINAPI *PathEx)(REFKNOWNFOLDERID, DWORD, HANDLE, LPWSTR, UINT);
    PathEx get = (PathEx)(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHGetFolderPathEx");
    CHECK(get && get(windows, 0, NULL, p, 11) == S_OK && SAME(p, L"C:\\Windows") && get(windows, 0, NULL, p, 10) == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), "SHGetFolderPathEx: %ls", p);
}

static void folders() {
    IShellFolder *desk = NULL, *f = NULL, *sub = NULL;
    CHECK(SHGetDesktopFolder(&desk) == S_OK && desk, "SHGetDesktopFolder");
    if (!desk) return;
    ULONG eaten = 0, a = SFGAO_FOLDER | SFGAO_FILESYSTEM | SFGAO_LINK;
    LPITEMIDLIST l = NULL;
    HRESULT r = desk->ParseDisplayName(NULL, NULL, (LPWSTR)L"C:\\Folders", &eaten, &l, &a);
    CHECK(r == S_OK && l && ids(l) == 2 && eaten == 10 && a == (SFGAO_FOLDER | SFGAO_FILESYSTEM), "ParseDisplayName %lx, %lu, %lx", r, eaten, a);
    r = desk->BindToObject(l, NULL, IID_IShellFolder, (void **)&f);
    CHECK(r == S_OK && f, "BindToObject %lx", r);
    if (!f) return;
    LPITEMIDLIST none = NULL;
    CHECK(f->ParseDisplayName(NULL, NULL, (LPWSTR)L"missing.txt", NULL, &none, NULL) == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && !none, "a missing name");

    // What it has.
    IEnumIDList *e = NULL;
    CHECK(f->EnumObjects(NULL, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, &e) == S_OK && e, "EnumObjects");
    LPITEMIDLIST got[8]; ULONG n = 0;
    r = e->Next(8, got, &n);
    CHECK(r == S_FALSE && n == 3, "three in it: %lx, %lu", r, n);
    LPITEMIDLIST big = NULL, small = NULL, folder = NULL;
    for (ULONG i = 0; i < n; i++) {
        const wchar_t *w = name(f, got[i], SHGDN_INFOLDER);
        CHECK(ids(got[i]) == 1, "relative");
        if (SAME(w, L"big.txt")) big = got[i]; else if (SAME(w, L"small.dat")) small = got[i]; else if (SAME(w, L"sub")) folder = got[i]; else CHECK(0, "another: %ls", w);
    }
    CHECK(big && small && folder, "all three");
    if (!big || !small || !folder) return;
    IEnumIDList *again = NULL;
    CHECK(e->Reset() == S_OK && e->Skip(1) == S_OK && e->Clone(&again) == S_OK && again, "Reset, Skip and Clone");
    int left = 0;
    LPITEMIDLIST one;
    while (again && again->Next(1, &one, NULL) == S_OK) { left++; CoTaskMemFree(one); }
    CHECK(left == 2, "the copy goes on from there: %d", left);
    CHECK(e->Skip(5) == S_FALSE, "past the end");
    if (again) again->Release();
    CHECK(e->Release() == 0, "the enumerator is gone");
    int hidden = 0;
    CHECK(f->EnumObjects(NULL, SHCONTF_NONFOLDERS | SHCONTF_INCLUDEHIDDEN, &e) == S_OK, "with hidden ones");
    while (e->Next(1, &one, NULL) == S_OK) { hidden++; CoTaskMemFree(one); }
    CHECK(hidden == 3, "files alone, with the hidden: %d", hidden);
    e->Release();

    // Names, attributes and the order.
    CHECK(SAME(name(f, big, SHGDN_FORPARSING), L"C:\\Folders\\big.txt"), "for parsing: %ls", name(f, big, SHGDN_FORPARSING));
    CHECK(SAME(name(f, big, SHGDN_INFOLDER | SHGDN_FORPARSING), L"big.txt"), "in the folder: %ls", name(f, big, SHGDN_INFOLDER | SHGDN_FORPARSING));
    LPCITEMIDLIST both[2] = { big, small };
    a = SFGAO_FOLDER | SFGAO_FILESYSTEM | SFGAO_STREAM;
    CHECK(f->GetAttributesOf(2, both, &a) == S_OK && a == (SFGAO_FILESYSTEM | SFGAO_STREAM), "two files: %lx", a);
    both[1] = folder; a = SFGAO_FOLDER | SFGAO_FILESYSTEM;
    CHECK(f->GetAttributesOf(2, both, &a) == S_OK && a == SFGAO_FILESYSTEM, "what a file and a folder share: %lx", a);
    CHECK((short)HRESULT_CODE(f->CompareIDs(0, big, small)) < 0 && (short)HRESULT_CODE(f->CompareIDs(0, small, big)) > 0, "by name");
    CHECK((short)HRESULT_CODE(f->CompareIDs(0, folder, big)) < 0, "folders are first");
    CHECK((short)HRESULT_CODE(f->CompareIDs(1, big, small)) > 0, "by size");
    CHECK(HRESULT_CODE(f->CompareIDs(0, big, big)) == 0, "the same");

    // The columns.
    IShellFolder2 *f2 = NULL;
    CHECK(f->QueryInterface(IID_IShellFolder2, (void **)&f2) == S_OK && f2, "IShellFolder2");
    if (f2) {
        SHELLDETAILS d; int columns = 0;
        const wchar_t *titles[] = { L"Name", L"Size", L"Type", L"Date modified" };
        while (f2->GetDetailsOf(NULL, columns, &d) == S_OK && columns < 9) { const wchar_t *w = text(&d.str, NULL); CHECK(columns < 4 && SAME(w, titles[columns]), "title %d: %ls", columns, w); columns++; }
        CHECK(columns == 4, "columns: %d", columns);
        CHECK(f2->GetDetailsOf(big, 1, &d) == S_OK && d.fmt == LVCFMT_RIGHT, "the size's column");
        const wchar_t *w = text(&d.str, big);
        CHECK(wcsstr(w, L"KB"), "its size: %ls", w);
        CHECK(f2->GetDetailsOf(folder, 2, &d) == S_OK && SAME(text(&d.str, folder), L"File folder"), "a folder's kind");
        CHECK(f2->GetDetailsOf(big, 3, &d) == S_OK, "the date's column");
        w = text(&d.str, big);
        CHECK(wcschr(w, L':') && wcschr(w, L'/'), "when it was written: %ls", w);
        SHCOLSTATEF state = 0; SHCOLUMNID id;
        CHECK(f2->GetDefaultColumnState(1, &state) == S_OK && (state & SHCOLSTATE_TYPEMASK) == SHCOLSTATE_TYPE_INT, "a number: %lx", state);
        CHECK(f2->MapColumnToSCID(1, &id) == S_OK && id.pid == 12, "the size's property");
        f2->Release();
    }

    // Below, and back up.
    CHECK(f->BindToObject(folder, NULL, IID_IShellFolder, (void **)&sub) == S_OK && sub, "a folder below");
    CHECK(f->BindToObject(big, NULL, IID_IShellFolder, (void **)&one) != S_OK, "a file is no folder");
    if (sub) {
        IPersistFolder2 *p = NULL; LPITEMIDLIST at = NULL; wchar_t w[MAX_PATH] = L""; CLSID c;
        CHECK(sub->QueryInterface(IID_IPersistFolder2, (void **)&p) == S_OK && p, "IPersistFolder2");
        if (p) {
            CHECK(p->GetCurFolder(&at) == S_OK && SHGetPathFromIDListW(at, w) && SAME(w, L"C:\\Folders\\sub"), "where it is: %ls", w);
            CHECK(p->GetClassID(&c) == S_OK && IsEqualCLSID(c, CLSID_ShellFSFolder), "a folder of files");
            CoTaskMemFree(at); p->Release();
        }
        CHECK(sub->Release() == 0, "the folder below is gone");
    }
    LPITEMIDLIST deep = ILCreateFromPathW(L"C:\\Folders\\sub\\inner.txt"); LPCITEMIDLIST last = NULL; IShellFolder *parent = NULL;
    CHECK(SHBindToParent(deep, IID_IShellFolder, (void **)&parent, &last) == S_OK && parent && ids(last) == 1, "SHBindToParent");
    if (parent) { CHECK(SAME(name(parent, last, SHGDN_NORMAL), L"inner.txt") && SAME(name(parent, last, SHGDN_FORPARSING), L"C:\\Folders\\sub\\inner.txt"), "its last: %ls", name(parent, last, SHGDN_NORMAL)); parent->Release(); }
    LPITEMIDLIST drive = ILCreateFromPathW(L"C:\\");
    CHECK(SHBindToParent(drive, IID_IShellFolder, (void **)&parent, &last) == S_OK && parent, "a drive's parent is the desktop");
    if (parent) { IPersist *p = NULL; CLSID c; parent->QueryInterface(IID_IPersist, (void **)&p); CHECK(p && p->GetClassID(&c) == S_OK && IsEqualCLSID(c, CLSID_ShellDesktop), "the desktop's class"); if (p) p->Release(); parent->Release(); }

    // A file's stream, its data object and a new name.
    IStream *stream = NULL; ULONG read = 0; char bytes[16];
    CHECK(f->BindToStorage(small, NULL, IID_IStream, (void **)&stream) == S_OK && stream, "BindToStorage");
    if (stream) { CHECK(stream->Read(bytes, 16, &read) == S_OK || read == 5, "Read"); CHECK(read == 5 && bytes[0] == 'x', "its bytes: %lu", read); stream->Release(); }
    IDataObject *data = NULL; both[0] = big; both[1] = small;
    CHECK(f->GetUIObjectOf(NULL, 2, both, IID_IDataObject, NULL, (void **)&data) == S_OK && data, "GetUIObjectOf");
    if (data) {
        FORMATETC form = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM m; wchar_t w[MAX_PATH] = L"";
        CHECK(data->GetData(&form, &m) == S_OK, "the files dropped");
        CHECK(DragQueryFileW((HDROP)m.hGlobal, 0xFFFFFFFF, NULL, 0) == 2 && DragQueryFileW((HDROP)m.hGlobal, 1, w, MAX_PATH) && SAME(w, L"C:\\Folders\\small.dat"), "both: %ls", w);
        ReleaseStgMedium(&m); data->Release();
    }
    LPITEMIDLIST renamed = NULL;
    CHECK(f->SetNameOf(NULL, small, L"other.dat", SHGDN_INFOLDER, &renamed) == S_OK && renamed && SAME(name(f, renamed, SHGDN_FORPARSING), L"C:\\Folders\\other.dat"), "SetNameOf");
    CHECK(GetFileAttributesW(L"C:\\Folders\\other.dat") != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(L"C:\\Folders\\small.dat") == INVALID_FILE_ATTRIBUTES, "the file has it");
    CHECK(f->SetNameOf(NULL, renamed, L"a\\b", SHGDN_INFOLDER, NULL) == HRESULT_FROM_WIN32(ERROR_INVALID_NAME), "no name");

    // The desktop has the drives.
    int c = 0, others = 0;
    CHECK(desk->EnumObjects(NULL, SHCONTF_FOLDERS, &e) == S_OK, "the desktop's");
    while (e->Next(1, &one, NULL) == S_OK) { if (SAME(name(desk, one, SHGDN_FORPARSING), L"C:\\")) c++; else others++; CoTaskMemFree(one); }
    CHECK(c == 1, "drive C once: %d and %d others", c, others);
    e->Release();
    for (ULONG i = 0; i < n; i++) CoTaskMemFree(got[i]);
    CHECK(f->Release() == 0, "the folder is gone");
    desk->Release();
}

static void items() {
    IShellItem *i = NULL, *file = NULL; IShellFolder *f = NULL; IEnumShellItems *e = NULL; IStream *s = NULL; IDataObject *d = NULL;
    CHECK(SHCreateItemFromParsingName(L"C:\\Folders", NULL, IID_IShellItem, (void **)&i) == S_OK && i, "an item");
    CHECK(SHCreateItemFromParsingName(L"C:\\Folders\\big.txt", NULL, IID_IShellItem, (void **)&file) == S_OK && file, "a file's");
    if (!i || !file) return;
    CHECK(i->BindToHandler(NULL, my_BHID_SFObject, IID_IShellFolder, (void **)&f) == S_OK && f, "its folder");
    if (f) f->Release();
    CHECK(i->BindToHandler(NULL, my_BHID_EnumItems, IID_IEnumShellItems, (void **)&e) == S_OK && e, "its items");
    int n = 0; IShellItem *one;
    while (e && e->Next(1, &one, NULL) == S_OK) { n++; one->Release(); }
    CHECK(n == 4, "all of them: %d", n);
    if (e) e->Release();
    CHECK(file->BindToHandler(NULL, my_BHID_Stream, IID_IStream, (void **)&s) == S_OK && s, "a stream");
    STATSTG st; if (s) { CHECK(s->Stat(&st, STATFLAG_NONAME) == S_OK && st.cbSize.QuadPart == 5000, "its size"); s->Release(); }
    CHECK(file->BindToHandler(NULL, my_BHID_DataObject, IID_IDataObject, (void **)&d) == S_OK && d, "a data object");
    if (d) d->Release();
    // An item of a folder and a list below it.
    LPITEMIDLIST l = ILCreateFromPathW(L"C:\\Folders\\big.txt"); IShellFolder *parent = NULL; LPCITEMIDLIST last; PWSTR w = NULL; IShellItem *made = NULL;
    SHBindToParent(l, IID_IShellFolder, (void **)&parent, &last);
    CHECK(SHCreateShellItem(NULL, parent, last, &made) == S_OK && made && made->GetDisplayName(SIGDN_FILESYSPATH, &w) == S_OK && SAME(w, L"C:\\Folders\\big.txt"), "SHCreateShellItem: %ls", w ? w : L"(none)");
    WIN32_FIND_DATAW found;
    CHECK(SHGetDataFromIDListW(parent, last, SHGDFIL_FINDDATA, &found, sizeof found) == S_OK && SAME(found.cFileName, L"big.txt") && found.nFileSizeLow == 5000, "SHGetDataFromIDList");
    if (made) made->Release();
    if (parent) parent->Release();
    i->Release(); file->Release();
}

/// How many of an icon's pixels differ from another's.
static int differs(HICON a, HICON b) {
    ICONINFO x, y; int n = 0; static DWORD p[32 * 32], q[32 * 32];
    BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = 32; bi.bmiHeader.biHeight = -32; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    if (!GetIconInfo(a, &x) || !GetIconInfo(b, &y)) return -1;
    HDC dc = GetDC(NULL);
    GetDIBits(dc, x.hbmColor, 0, 32, p, &bi, DIB_RGB_COLORS); GetDIBits(dc, y.hbmColor, 0, 32, q, &bi, DIB_RGB_COLORS);
    ReleaseDC(NULL, dc);
    for (int i = 0; i < 1024; i++) n += (p[i] & 0xFFFFFF) != (q[i] & 0xFFFFFF);
    return n;
}
static void icons() {
    wchar_t self[MAX_PATH]; SHFILEINFOW a = {}, b = {}; GetModuleFileNameW(NULL, self, MAX_PATH);
    CHECK(SHGetFileInfoW(self, 0, &a, sizeof a, SHGFI_ICON | SHGFI_TYPENAME) && a.hIcon, "a program's icon");
    CHECK(SHGetFileInfoW(L"x.exe", FILE_ATTRIBUTE_NORMAL, &b, sizeof b, SHGFI_ICON | SHGFI_USEFILEATTRIBUTES) && b.hIcon, "any program's");
    int n = differs(a.hIcon, b.hIcon);
    CHECK(n > 100, "it is the program's own: %d differ", n);
}

static int told[4]; static wchar_t chosen[MAX_PATH];
static int CALLBACK callback(HWND h, UINT m, LPARAM l, LPARAM data) {
    if (data != 1234) return 0;
    if (m == BFFM_INITIALIZED) {
        told[1]++;
        CHECK(IsWindow(h) && !IsWindowVisible(h), "the window to tell");
        SendMessageW(h, BFFM_SETSELECTIONW, TRUE, (LPARAM)L"C:\\Folders");
        SendMessageW(h, BFFM_SETOKTEXT, 0, (LPARAM)L"Take it");
        SendMessageW(h, BFFM_ENABLEOK, 0, TRUE);
    }
    if (m == BFFM_SELCHANGED) { told[2]++; SHGetPathFromIDListW((LPCITEMIDLIST)l, chosen); }
    return 0;
}
static void browsing() {
    wchar_t shown[MAX_PATH] = L"", path[MAX_PATH] = L"";
    BROWSEINFOW b = {}; b.pszDisplayName = shown; b.lpszTitle = L"Which?"; b.ulFlags = BIF_NEWDIALOGSTYLE; b.lpfn = callback; b.lParam = 1234;
    LPITEMIDLIST l = SHBrowseForFolderW(&b);
    CHECK(l && SHGetPathFromIDListW(l, path) && SAME(path, chosen) && SAME(shown, L"chosen"), "SHBrowseForFolder: %ls, %ls", path, shown);
    CHECK(told[1] == 1 && told[2] == 1, "the function was told: %d, %d", told[1], told[2]);
    CoTaskMemFree(l);
    // The next answer is none.
    CHECK(SHBrowseForFolderW(&b) == NULL && told[1] == 2 && told[2] == 1, "nothing chosen");
}

int main(void) {
    CoInitialize(NULL);
    CreateDirectoryW(L"C:\\Folders", NULL); CreateDirectoryW(L"C:\\Folders\\sub", NULL);
    DeleteFileW(L"C:\\Folders\\other.dat");
    write(L"C:\\Folders\\big.txt", 5000); write(L"C:\\Folders\\small.dat", 5); write(L"C:\\Folders\\sub\\inner.txt", 3);
    SetFileAttributesW(L"C:\\Folders\\hidden.txt", FILE_ATTRIBUTE_NORMAL); write(L"C:\\Folders\\hidden.txt", 1); SetFileAttributesW(L"C:\\Folders\\hidden.txt", FILE_ATTRIBUTE_HIDDEN);
    lists(); folders(); items(); icons(); browsing();
    printf("shellfolders: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
