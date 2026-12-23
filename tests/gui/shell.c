// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/shell.c: an ordinary Win32 program that uses shell32, shlwapi, comdlg32, the shell's COM file dialogs,
// uxtheme, dwmapi and imm32. The panels it opens are answered by run.sh through MAST_PANEL_ANSWER, in this order:
//   1 IFileOpenDialog, two files    2 IFileSaveDialog, a new name   3 IFileOpenDialog, Cancel
//   4 GetOpenFileName, two files    5 GetSaveFileName, a new name   6 GetOpenFileName, Cancel
//   7 SHBrowseForFolder, a folder   8 IFileOpenDialog for folders, a folder
// The files are outside the container, in a folder of the Mac's, so each answer becomes a grant: a drive letter
// from F:. run.sh checks MAST_PANEL_LOG and MAST_OPEN_LOG after it.
#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <commdlg.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <imm.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
#define SAME(a, b) (wcscmp((a), (b)) == 0)

static const CLSID my_CLSID_FileOpenDialog = { 0xDC1C5A9C, 0xE88A, 0x4DDE, { 0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7 } };
static const CLSID my_CLSID_FileSaveDialog = { 0xC0B4E2F3, 0xBA21, 0x4773, { 0x8D, 0xBA, 0x33, 0x5E, 0xC9, 0x46, 0xEB, 0x8B } };
static const IID my_IID_IFileOpenDialog = { 0xd57c7288, 0xd4ad, 0x4768, { 0xbe, 0x02, 0x9d, 0x96, 0x95, 0x32, 0xd9, 0x60 } };
static const IID my_IID_IFileSaveDialog = { 0x84bccd23, 0x5fde, 0x4cdb, { 0xae, 0xa4, 0xaf, 0x64, 0xb8, 0x3d, 0x78, 0xab } };
static const IID my_IID_IFileDialog = { 0x42f85136, 0xdb7e, 0x439c, { 0x85, 0xf1, 0xe4, 0x07, 0x5d, 0x13, 0x5f, 0xc8 } };
static const IID my_IID_IShellItem = { 0x43826d1e, 0xe718, 0x42ee, { 0xbc, 0x55, 0xa1, 0xe2, 0x61, 0xc3, 0x7b, 0xfe } };
static const IID my_IID_IShellItemArray = { 0xb63ea76d, 0x1f85, 0x456f, { 0xa1, 0x9c, 0x48, 0x15, 0x9e, 0xfa, 0x85, 0x8b } };
static const IID my_IID_IUnknown = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

/// Whether a path is on a granted drive and ends with a name.
static int granted(const wchar_t *path, const wchar_t *name) {
    size_t n = wcslen(path), m = wcslen(name);
    return n > 3 && path[0] >= L'F' && path[0] <= L'Y' && path[1] == L':' && path[2] == L'\\' && n >= m && SAME(path + n - m, name);
}
static int read_file(const wchar_t *path, char *to, int room) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    DWORD got = 0;
    ReadFile(h, to, room - 1, &got, NULL);
    to[got] = 0;
    CloseHandle(h);
    return (int)got;
}
static void write_file(const wchar_t *path, const char *text) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD put = 0;
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, text, (DWORD)strlen(text), &put, NULL); CloseHandle(h); }
}

static void test_command_line(void) {
    int n = 0;
    LPWSTR *argv = CommandLineToArgvW(L"prog.exe a \"b c\" d\\\\\"e f\"", &n);
    CHECK(argv != NULL && n == 4, "CommandLineToArgvW: %d", n);
    if (argv && n == 4) {
        CHECK(SAME(argv[0], L"prog.exe") && SAME(argv[1], L"a") && SAME(argv[2], L"b c"), "the arguments");
        CHECK(SAME(argv[3], L"d\\e f"), "backslashes before a quote: %ls", argv[3]);
        CHECK(argv[4] == NULL, "the list ends with a null");
    }
    LocalFree(argv);
    argv = CommandLineToArgvW(L"", &n);
    CHECK(argv != NULL && n == 1 && wcsstr(argv[0], L"shell.exe") != NULL, "an empty line gives the program: %d", n);
    LocalFree(argv);
}

static void test_paths(void) {
    wchar_t p[MAX_PATH], q[MAX_PATH];
    CHECK(SAME(PathFindFileNameW(L"C:\\a\\b.txt"), L"b.txt"), "PathFindFileName");
    CHECK(SAME(PathFindExtensionW(L"C:\\a.d\\b.tar.gz"), L".gz"), "PathFindExtension");
    CHECK(*PathFindExtensionW(L"C:\\a.d\\b") == 0, "no extension");
    wcscpy(p, L"C:\\a\\b.txt");
    CHECK(PathRemoveFileSpecW(p) && SAME(p, L"C:\\a"), "PathRemoveFileSpec: %ls", p);
    wcscpy(p, L"C:\\a");
    CHECK(PathRemoveFileSpecW(p) && SAME(p, L"C:\\"), "to the root: %ls", p);
    CHECK(PathCombineW(p, L"C:\\a\\b", L"..\\c\\.\\d.txt") && SAME(p, L"C:\\a\\c\\d.txt"), "PathCombine: %ls", p);
    CHECK(PathCombineW(p, L"C:\\a", L"D:\\x") && SAME(p, L"D:\\x"), "PathCombine with a root: %ls", p);
    wcscpy(p, L"C:\\a");
    CHECK(PathAppendW(p, L"\\b\\c") && SAME(p, L"C:\\a\\b\\c"), "PathAppend: %ls", p);
    CHECK(PathCanonicalizeW(q, L"C:\\a\\..\\..\\b\\.\\c") && SAME(q, L"C:\\b\\c"), "PathCanonicalize: %ls", q);
    CHECK(PathIsRelativeW(L"a\\b") && !PathIsRelativeW(L"C:\\a") && !PathIsRelativeW(L"\\a"), "PathIsRelative");
    CHECK(PathIsRootW(L"C:\\") && PathIsRootW(L"\\") && PathIsRootW(L"\\\\server\\share") && !PathIsRootW(L"C:\\a"), "PathIsRoot");
    CHECK(PathMatchSpecW(L"notes.TXT", L"*.log; *.txt") && !PathMatchSpecW(L"notes.md", L"*.txt") && PathMatchSpecW(L"a1", L"a?"), "PathMatchSpec");
    wcscpy(p, L"C:\\Program Files\\x.exe");
    CHECK(PathQuoteSpacesW(p) && SAME(p, L"\"C:\\Program Files\\x.exe\""), "PathQuoteSpaces: %ls", p);
    PathUnquoteSpacesW(p);
    CHECK(SAME(p, L"C:\\Program Files\\x.exe"), "PathUnquoteSpaces");
    wcscpy(p, L"C:\\a\\b.txt");
    CHECK(PathRenameExtensionW(p, L".log") && SAME(p, L"C:\\a\\b.log"), "PathRenameExtension: %ls", p);
    wcscpy(p, L"C:\\a");
    PathAddBackslashW(p);
    CHECK(SAME(p, L"C:\\a\\"), "PathAddBackslash");
    PathRemoveBackslashW(p);
    CHECK(SAME(p, L"C:\\a"), "PathRemoveBackslash");
    wcscpy(p, L"C:\\a\\b.txt");
    PathStripPathW(p);
    CHECK(SAME(p, L"b.txt"), "PathStripPath");
    CHECK(PathCompactPathExW(q, L"C:\\Users\\User\\Documents\\long name.txt", 20, 0) && wcslen(q) <= 19 && wcsstr(q, L"...") != NULL, "PathCompactPathEx: %ls", q);
    CHECK(PathFileExistsW(L"C:\\Windows") && !PathFileExistsW(L"C:\\no such"), "PathFileExists");
    CHECK(PathIsDirectoryW(L"C:\\Windows") != 0, "PathIsDirectory");
    CHECK(SAME(PathGetArgsW(L"\"C:\\a b\\x.exe\" -v"), L"-v"), "PathGetArgs");
    CHECK(PathIsURLW(L"https://example.com/") && !PathIsURLW(L"C:\\a"), "PathIsURL");
    CHECK(SAME(PathSkipRootW(L"C:\\a\\b"), L"a\\b"), "PathSkipRoot");
}

static void test_strings(void) {
    wchar_t b[64];
    CHECK(SAME(StrStrIW(L"Hello World", L"WORLD"), L"World"), "StrStrI");
    const wchar_t *abcb = L"abcb";
    CHECK(StrChrW(abcb, L'b') == abcb + 1 && StrRChrW(abcb, NULL, L'b') == abcb + 3 && StrChrW(abcb, L'z') == NULL, "StrChr and StrRChr");
    CHECK(StrCmpIW(L"abc", L"ABC") == 0 && StrCmpW(L"a", L"b") < 0 && StrCmpNIW(L"abcX", L"ABCy", 3) == 0, "StrCmp");
    CHECK(StrCmpLogicalW(L"file2", L"file10") < 0 && StrCmpLogicalW(L"File10", L"file10") == 0, "StrCmpLogical");
    CHECK(StrFormatByteSizeW(1536, b, 64) && SAME(b, L"1.50 KB"), "StrFormatByteSize: %ls", b);
    CHECK(StrFormatByteSizeW(500, b, 64) && SAME(b, L"500 bytes"), "bytes: %ls", b);
    int v = 0;
    CHECK(StrToIntExW(L"0x1F", STIF_SUPPORT_HEX, &v) && v == 31, "StrToIntEx hex: %d", v);
    CHECK(StrToIntW(L"  -42z") == -42, "StrToInt");
    wcscpy(b, L"  trim me  ");
    CHECK(StrTrimW(b, L" ") && SAME(b, L"trim me"), "StrTrim: [%ls]", b);
    CHECK(wnsprintfW(b, 64, L"%d-%s-%04x", 7, L"x", 0xAB) == 8 && SAME(b, L"7-x-00ab"), "wnsprintf: %ls", b);
    CHECK(wnsprintfW(b, 4, L"%s", L"abcdef") == 3 && SAME(b, L"abc"), "wnsprintf cut: %ls", b);
    CHECK(wsprintfW(b, L"%u:%s", 12u, L"ok") == 5 && SAME(b, L"12:ok"), "wsprintf: %ls", b);
    char a[32];
    CHECK(wsprintfA(a, "%d%c", 5, 'x') == 2 && strcmp(a, "5x") == 0, "wsprintfA: %s", a);
    wchar_t *d = StrDupW(L"dup");
    CHECK(d && SAME(d, L"dup"), "StrDup");
    LocalFree(d);
    LPWSTR t = NULL;
    CHECK(SHStrDupW(L"co", &t) == S_OK && t && SAME(t, L"co"), "SHStrDup");
    CoTaskMemFree(t);
}

static void test_lists(void) {
    wchar_t p[MAX_PATH];
    PIDLIST_ABSOLUTE l = ILCreateFromPathW(L"C:\\Windows\\System32");
    CHECK(l != NULL, "ILCreateFromPath");
    CHECK(SHGetPathFromIDListW(l, p) && SAME(p, L"C:\\Windows\\System32"), "SHGetPathFromIDList: %ls", p);
    PIDLIST_ABSOLUTE c = ILClone(l);
    CHECK(c && ILIsEqual(l, c) && ILGetSize(c) == ILGetSize(l), "ILClone");
    CHECK(ILRemoveLastID(c) && SHGetPathFromIDListW(c, p) && SAME(p, L"C:\\Windows"), "ILRemoveLastID: %ls", p);
    ILFree(c);
    ILFree(l);
    PIDLIST_ABSOLUTE docs = NULL;
    CHECK(SHGetFolderLocation(NULL, CSIDL_PERSONAL, NULL, 0, &docs) == S_OK && docs, "SHGetFolderLocation");
    CHECK(SHGetPathFromIDListW(docs, p) && SAME(p, L"C:\\Users\\User\\Documents"), "Documents: %ls", p);
    ILFree(docs);
    PIDLIST_ABSOLUTE parsed = NULL;
    CHECK(SHParseDisplayName(L"C:\\Windows", NULL, &parsed, 0, NULL) == S_OK && parsed, "SHParseDisplayName");
    ILFree(parsed);
    CHECK(SHParseDisplayName(L"C:\\no such", NULL, &parsed, 0, NULL) != S_OK, "SHParseDisplayName of nothing");
}

static void test_file_info(void) {
    SHFILEINFOW info;
    memset(&info, 0, sizeof info);
    DWORD_PTR r = SHGetFileInfoW(L"C:\\Windows", 0, &info, sizeof info, SHGFI_TYPENAME | SHGFI_DISPLAYNAME | SHGFI_ATTRIBUTES);
    CHECK(r != 0 && SAME(info.szTypeName, L"File folder") && SAME(info.szDisplayName, L"Windows"), "SHGetFileInfo of a folder: %ls / %ls", info.szTypeName, info.szDisplayName);
    CHECK((info.dwAttributes & SFGAO_FOLDER) != 0, "a folder's attributes");
    HIMAGELIST small = (HIMAGELIST)SHGetFileInfoW(L"C:\\Windows\\notes.txt", FILE_ATTRIBUTE_NORMAL, &info, sizeof info, SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES | SHGFI_TYPENAME);
    CHECK(small != NULL && ImageList_GetImageCount(small) >= 4, "the system image list");
    CHECK(SAME(info.szTypeName, L"TXT File"), "a document's type: %ls", info.szTypeName);
    memset(&info, 0, sizeof info);
    CHECK(SHGetFileInfoW(L"x.exe", FILE_ATTRIBUTE_NORMAL, &info, sizeof info, SHGFI_ICON | SHGFI_USEFILEATTRIBUTES) && info.hIcon, "an icon");
    DestroyIcon(info.hIcon);
}

static void test_file_operations(void) {
    CreateDirectoryW(L"C:\\Users\\User\\shtest", NULL);
    CreateDirectoryW(L"C:\\Users\\User\\shtest\\inner", NULL);
    write_file(L"C:\\Users\\User\\shtest\\one.txt", "one");
    write_file(L"C:\\Users\\User\\shtest\\inner\\two.txt", "two");
    SHFILEOPSTRUCTW op = { 0 };
    op.wFunc = FO_COPY;
    op.pFrom = L"C:\\Users\\User\\shtest\0";
    op.pTo = L"C:\\Users\\User\\shcopy\0";
    op.fFlags = FOF_NO_UI;
    CHECK(SHFileOperationW(&op) == 0, "FO_COPY of a folder");
    char text[16];
    CHECK(read_file(L"C:\\Users\\User\\shcopy\\inner\\two.txt", text, 16) == 3 && strcmp(text, "two") == 0, "the copy's inside");
    op.wFunc = FO_RENAME;
    op.pFrom = L"C:\\Users\\User\\shcopy\\one.txt\0";
    op.pTo = L"C:\\Users\\User\\shcopy\\uno.txt\0";
    CHECK(SHFileOperationW(&op) == 0 && GetFileAttributesW(L"C:\\Users\\User\\shcopy\\uno.txt") != INVALID_FILE_ATTRIBUTES, "FO_RENAME");
    op.wFunc = FO_MOVE;
    op.pFrom = L"C:\\Users\\User\\shcopy\\*.txt\0";
    op.pTo = L"C:\\Users\\User\\shtest\\inner\0";
    CHECK(SHFileOperationW(&op) == 0 && GetFileAttributesW(L"C:\\Users\\User\\shtest\\inner\\uno.txt") != INVALID_FILE_ATTRIBUTES, "FO_MOVE with a pattern");
    op.wFunc = FO_DELETE;
    op.pFrom = L"C:\\Users\\User\\shcopy\0C:\\Users\\User\\shtest\0";
    op.pTo = NULL;
    CHECK(SHFileOperationW(&op) == 0, "FO_DELETE");
    CHECK(GetFileAttributesW(L"C:\\Users\\User\\shtest") == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(L"C:\\Users\\User\\shcopy") == INVALID_FILE_ATTRIBUTES, "deleted, with what was inside");
    // To the Trash: run.sh sets MAST_NO_TRASH, so it is deleted as Mast does when the Trash can't take it.
    write_file(L"C:\\Users\\User\\trash.txt", "x");
    op.pFrom = L"C:\\Users\\User\\trash.txt\0";
    op.fFlags = FOF_ALLOWUNDO | FOF_NO_UI;
    CHECK(SHFileOperationW(&op) == 0 && GetFileAttributesW(L"C:\\Users\\User\\trash.txt") == INVALID_FILE_ATTRIBUTES, "FOF_ALLOWUNDO");
}

static void test_execute(void) {
    HINSTANCE r = ShellExecuteW(NULL, L"open", L"https://example.com/mast", NULL, NULL, SW_SHOWNORMAL);
    CHECK((INT_PTR)r > 32, "ShellExecute on a URL: %d", (int)(INT_PTR)r);
    write_file(L"C:\\Users\\User\\Documents\\readme.txt", "doc");
    r = ShellExecuteW(NULL, NULL, L"readme.txt", NULL, L"C:\\Users\\User\\Documents", SW_SHOWNORMAL);
    CHECK((INT_PTR)r > 32, "ShellExecute on a document: %d", (int)(INT_PTR)r);
    r = ShellExecuteW(NULL, L"open", L"C:\\no such.txt", NULL, NULL, SW_SHOWNORMAL);
    CHECK((INT_PTR)r == SE_ERR_FNF, "a file that isn't there: %d", (int)(INT_PTR)r);
    // A Windows program: itself, which exits with 7.
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    SHELLEXECUTEINFOW e = { sizeof e };
    e.fMask = SEE_MASK_NOCLOSEPROCESS;
    e.lpFile = self;
    e.lpParameters = L"child";
    e.nShow = SW_HIDE;
    CHECK(ShellExecuteExW(&e) && e.hProcess != NULL && (INT_PTR)e.hInstApp > 32, "ShellExecuteEx on a program");
    if (e.hProcess) {
        CHECK(WaitForSingleObject(e.hProcess, 20000) == WAIT_OBJECT_0, "the program ends");
        DWORD code = 0;
        GetExitCodeProcess(e.hProcess, &code);
        CHECK(code == 7, "its exit code: %lu", code);
        CloseHandle(e.hProcess);
    }
    wchar_t found[MAX_PATH];
    CHECK((INT_PTR)FindExecutableW(self, NULL, found) > 32, "FindExecutable");
}

static void test_drop(HWND w) {
    DragAcceptFiles(w, TRUE);
    CHECK((GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_ACCEPTFILES) != 0, "DragAcceptFiles");
    // An HDROP as a program makes one for itself.
    const wchar_t names[] = L"C:\\a.txt\0C:\\b c.txt\0";
    HGLOBAL g = GlobalAlloc(GMEM_ZEROINIT, sizeof(DROPFILES) + sizeof names);
    DROPFILES *df = (DROPFILES *)g;
    df->pFiles = sizeof(DROPFILES);
    df->pt.x = 5; df->pt.y = 6;
    df->fWide = TRUE;
    memcpy((char *)df + sizeof(DROPFILES), names, sizeof names);
    CHECK(DragQueryFileW((HDROP)g, 0xFFFFFFFF, NULL, 0) == 2, "DragQueryFile's count");
    wchar_t p[MAX_PATH];
    CHECK(DragQueryFileW((HDROP)g, 1, NULL, 0) == 10, "a name's length");
    CHECK(DragQueryFileW((HDROP)g, 1, p, MAX_PATH) == 10 && SAME(p, L"C:\\b c.txt"), "DragQueryFile: %ls", p);
    char a[MAX_PATH];
    CHECK(DragQueryFileA((HDROP)g, 0, a, MAX_PATH) == 8 && strcmp(a, "C:\\a.txt") == 0, "DragQueryFileA: %s", a);
    POINT pt;
    CHECK(DragQueryPoint((HDROP)g, &pt) && pt.x == 5 && pt.y == 6, "DragQueryPoint");
    DragFinish((HDROP)g);
}

/// Panels 1 to 3 and 8.
static void test_com_dialogs(void) {
    CHECK(SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)), "CoInitializeEx");
    IFileOpenDialog *open = NULL;
    HRESULT hr = CoCreateInstance(&my_CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &my_IID_IFileOpenDialog, (void **)&open);
    CHECK(hr == S_OK && open, "CoCreateInstance(FileOpenDialog): %08lx", hr);
    if (!open) return;
    IUnknown *unknown = NULL;
    CHECK(IFileOpenDialog_QueryInterface(open, &my_IID_IUnknown, (void **)&unknown) == S_OK && unknown, "QueryInterface(IUnknown)");
    if (unknown) IUnknown_Release(unknown);
    IFileSaveDialog *wrong = NULL;
    CHECK(IFileOpenDialog_QueryInterface(open, &my_IID_IFileSaveDialog, (void **)&wrong) == E_NOINTERFACE && !wrong, "no IFileSaveDialog from an open dialog");
    COMDLG_FILTERSPEC types[2] = { { L"Text", L"*.txt;*.log" }, { L"All", L"*.*" } };
    CHECK(IFileOpenDialog_SetFileTypes(open, 2, types) == S_OK, "SetFileTypes");
    CHECK(IFileOpenDialog_SetTitle(open, L"Pick two") == S_OK, "SetTitle");
    FILEOPENDIALOGOPTIONS o = 0;
    IFileOpenDialog_GetOptions(open, &o);
    CHECK((o & FOS_FILEMUSTEXIST) != 0, "the open dialog's options: %lx", o);
    IFileOpenDialog_SetOptions(open, o | FOS_ALLOWMULTISELECT);
    IShellItem *start = NULL;
    CHECK(SHCreateItemFromParsingName(L"C:\\Users\\User\\Documents", NULL, &my_IID_IShellItem, (void **)&start) == S_OK && start, "SHCreateItemFromParsingName");
    if (start) { CHECK(IFileOpenDialog_SetFolder(open, start) == S_OK, "SetFolder"); IShellItem_Release(start); }
    hr = IFileOpenDialog_Show(open, NULL);
    CHECK(hr == S_OK, "Show: %08lx", hr);
    IShellItemArray *items = NULL;
    CHECK(IFileOpenDialog_GetResults(open, &items) == S_OK && items, "GetResults");
    if (items) {
        DWORD n = 0;
        IShellItemArray_GetCount(items, &n);
        CHECK(n == 2, "two chosen: %lu", n);
        IShellItem *second = NULL;
        CHECK(IShellItemArray_GetItemAt(items, 1, &second) == S_OK && second, "GetItemAt");
        if (second) {
            LPWSTR path = NULL;
            CHECK(IShellItem_GetDisplayName(second, SIGDN_FILESYSPATH, &path) == S_OK && path && granted(path, L"\\b.txt"), "the second's path: %ls", path ? path : L"(none)");
            char text[16];
            CHECK(path && read_file(path, text, 16) == 4 && strcmp(text, "beta") == 0, "the granted file reads");
            CoTaskMemFree(path);
            CHECK(IShellItem_GetDisplayName(second, SIGDN_NORMALDISPLAY, &path) == S_OK && SAME(path, L"b.txt"), "its name");
            CoTaskMemFree(path);
            SFGAOF a = 0;
            CHECK(IShellItem_GetAttributes(second, SFGAO_FOLDER, &a) == S_FALSE && a == 0, "not a folder");
            IShellItem *parent = NULL;
            CHECK(IShellItem_GetParent(second, &parent) == S_OK && parent, "GetParent");
            if (parent) {
                CHECK(IShellItem_GetAttributes(parent, SFGAO_FOLDER | SFGAO_FILESYSTEM, &a) == S_OK, "the parent is a folder");
                IShellItem_Release(parent);
            }
            IShellItem_Release(second);
        }
        IShellItemArray_Release(items);
    }
    UINT index = 0;
    CHECK(IFileOpenDialog_GetFileTypeIndex(open, &index) == S_OK && index == 1, "GetFileTypeIndex");
    CHECK(IFileOpenDialog_Release(open) == 0, "the last Release");

    IFileSaveDialog *save = NULL;
    hr = CoCreateInstance(&my_CLSID_FileSaveDialog, NULL, CLSCTX_INPROC_SERVER, &my_IID_IFileSaveDialog, (void **)&save);
    CHECK(hr == S_OK && save, "CoCreateInstance(FileSaveDialog): %08lx", hr);
    if (save) {
        IFileSaveDialog_SetFileName(save, L"report");
        IFileSaveDialog_SetDefaultExtension(save, L"txt");
        CHECK(IFileSaveDialog_Show(save, NULL) == S_OK, "the save dialog");
        IShellItem *result = NULL;
        CHECK(IFileSaveDialog_GetResult(save, &result) == S_OK && result, "GetResult");
        if (result) {
            LPWSTR path = NULL;
            IShellItem_GetDisplayName(result, SIGDN_FILESYSPATH, &path);
            CHECK(path && granted(path, L"\\saved.txt"), "the default extension added: %ls", path ? path : L"(none)");
            if (path) write_file(path, "saved here");
            CoTaskMemFree(path);
            IShellItem_Release(result);
        }
        IFileSaveDialog_Release(save);
    }
    IFileDialog *cancel = NULL;
    CoCreateInstance(&my_CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &my_IID_IFileDialog, (void **)&cancel);
    if (cancel) {
        CHECK(IFileDialog_Show(cancel, NULL) == HRESULT_FROM_WIN32(ERROR_CANCELLED), "Cancel");
        IShellItem *none = NULL;
        CHECK(IFileDialog_GetResult(cancel, &none) != S_OK && !none, "no result after Cancel");
        IFileDialog_Release(cancel);
    }
    /* IFileDialogCustomize: the controls a program adds, as Notepad++'s dialogs do; they keep what is set. */
    static const IID my_IID_IFileDialogCustomize = { 0xe6fdd21a, 0x163f, 0x4975, { 0x9c, 0x8c, 0xa6, 0x9f, 0x1b, 0xa3, 0x70, 0x34 } };
    IFileDialog *custom = NULL;
    CoCreateInstance(&my_CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &my_IID_IFileDialog, (void **)&custom);
    IFileDialogCustomize *c = NULL;
    CHECK(custom && IFileDialog_QueryInterface(custom, &my_IID_IFileDialogCustomize, (void **)&c) == S_OK && c, "QueryInterface(IFileDialogCustomize)");
    if (c) {
        BOOL on = FALSE;
        CHECK(IFileDialogCustomize_AddCheckButton(c, 1, L"Read only", TRUE) == S_OK, "AddCheckButton");
        CHECK(IFileDialogCustomize_GetCheckButtonState(c, 1, &on) == S_OK && on, "a check button as added");
        CHECK(IFileDialogCustomize_SetCheckButtonState(c, 1, FALSE) == S_OK && IFileDialogCustomize_GetCheckButtonState(c, 1, &on) == S_OK && !on, "SetCheckButtonState");
        CHECK(IFileDialogCustomize_AddCheckButton(c, 1, L"again", FALSE) == E_INVALIDARG, "an id taken");
        CDCONTROLSTATEF state = 0;
        CHECK(IFileDialogCustomize_GetControlState(c, 1, &state) == S_OK && state == (CDCS_ENABLED | CDCS_VISIBLE), "a control enabled and visible: %x", (unsigned)state);
        CHECK(IFileDialogCustomize_SetControlState(c, 1, CDCS_VISIBLE) == S_OK && IFileDialogCustomize_GetControlState(c, 1, &state) == S_OK && state == CDCS_VISIBLE, "SetControlState");
        DWORD item = 0;
        CHECK(IFileDialogCustomize_AddComboBox(c, 2) == S_OK, "AddComboBox");
        CHECK(IFileDialogCustomize_GetSelectedControlItem(c, 2, &item) == E_FAIL, "no item selected");
        CHECK(IFileDialogCustomize_AddControlItem(c, 2, 10, L"ten") == S_OK && IFileDialogCustomize_AddControlItem(c, 2, 11, L"eleven") == S_OK, "AddControlItem");
        CHECK(IFileDialogCustomize_SetSelectedControlItem(c, 2, 11) == S_OK && IFileDialogCustomize_GetSelectedControlItem(c, 2, &item) == S_OK && item == 11, "the item selected: %lu", item);
        CHECK(IFileDialogCustomize_SetSelectedControlItem(c, 2, 12) == E_INVALIDARG, "no item 12");
        CHECK(IFileDialogCustomize_RemoveControlItem(c, 2, 11) == S_OK && IFileDialogCustomize_GetSelectedControlItem(c, 2, &item) == E_FAIL, "the selected item removed");
        CHECK(IFileDialogCustomize_RemoveAllControlItems(c, 2) == E_NOTIMPL, "RemoveAllControlItems isn't implemented, as Microsoft Learn says");
        WCHAR *text = NULL;
        CHECK(IFileDialogCustomize_AddEditBox(c, 3, L"typed") == S_OK, "AddEditBox");
        CHECK(IFileDialogCustomize_GetEditBoxText(c, 3, &text) == S_OK && text && !wcscmp(text, L"typed"), "GetEditBoxText");
        CoTaskMemFree(text);
        CHECK(IFileDialogCustomize_SetEditBoxText(c, 3, L"other") == S_OK && IFileDialogCustomize_GetEditBoxText(c, 3, &text) == S_OK && text && !wcscmp(text, L"other"), "SetEditBoxText");
        CoTaskMemFree(text);
        CHECK(IFileDialogCustomize_StartVisualGroup(c, 4, L"Group") == S_OK && IFileDialogCustomize_AddText(c, 5, L"text") == S_OK
            && IFileDialogCustomize_EndVisualGroup(c) == S_OK && IFileDialogCustomize_MakeProminent(c, 4) == S_OK, "a visual group");
        CHECK(IFileDialogCustomize_SetControlLabel(c, 99, L"none") == E_INVALIDARG, "an unknown control");
        IFileDialog *back = NULL;
        CHECK(IFileDialogCustomize_QueryInterface(c, &my_IID_IFileDialog, (void **)&back) == S_OK && back == custom, "back to the dialog");
        if (back) IFileDialog_Release(back);
        IFileDialogCustomize_Release(c);
    }
    if (custom) CHECK(IFileDialog_Release(custom) == 0, "the dialog's last Release, after its customizing's");
    const IID nothing = { 1, 2, 3, { 4 } };
    void *v = (void *)1;
    CHECK(CoCreateInstance(&nothing, NULL, CLSCTX_ALL, &my_IID_IUnknown, &v) == REGDB_E_CLASSNOTREG && v == NULL, "an unknown class");
    IMalloc *m = NULL;
    CHECK(SHGetMalloc(&m) == S_OK && m, "SHGetMalloc");
    if (m) {
        void *p = IMalloc_Alloc(m, 100);
        CHECK(p != NULL && IMalloc_GetSize(m, p) >= 100, "IMalloc");
        IMalloc_Free(m, p);
    }
    CoUninitialize();
}

/// Panels 4 to 6.
static void test_common_dialogs(HWND w) {
    wchar_t buffer[1024] = L"";
    OPENFILENAMEW ofn = { sizeof ofn };
    ofn.hwndOwner = w;
    ofn.lpstrFilter = L"Text\0*.txt\0All\0*.*\0";
    ofn.lpstrFile = buffer;
    ofn.nMaxFile = 1024;
    ofn.lpstrTitle = L"Two files";
    ofn.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST;
    CHECK(GetOpenFileNameW(&ofn), "GetOpenFileName: %lx", CommDlgExtendedError());
    // The folder, then each name.
    const wchar_t *first = buffer + wcslen(buffer) + 1;
    CHECK(buffer[1] == L':' && SAME(first, L"a.txt") && SAME(first + 6, L"b.txt") && first[12] == 0, "the folder and the names: %ls | %ls", buffer, first);
    wchar_t one[MAX_PATH];
    PathCombineW(one, buffer, first);
    char text[16];
    CHECK(read_file(one, text, 16) == 5 && strcmp(text, "alpha") == 0, "the first reads: %ls", one);
    wchar_t save[MAX_PATH] = L"note";
    OPENFILENAMEW sfn = { sizeof sfn };
    sfn.hwndOwner = w;
    sfn.lpstrFilter = L"Text\0*.txt\0";
    sfn.lpstrFile = save;
    sfn.nMaxFile = MAX_PATH;
    sfn.lpstrDefExt = L"txt";
    sfn.Flags = OFN_OVERWRITEPROMPT;
    CHECK(GetSaveFileNameW(&sfn), "GetSaveFileName: %lx", CommDlgExtendedError());
    CHECK(granted(save, L"\\note.txt") && sfn.nFileExtension > 0 && SAME(save + sfn.nFileExtension, L"txt") && SAME(save + sfn.nFileOffset, L"note.txt"), "the name to save: %ls", save);
    buffer[0] = 0;
    ofn.Flags = OFN_EXPLORER;
    CHECK(!GetOpenFileNameW(&ofn) && CommDlgExtendedError() == 0, "Cancel");
    wchar_t title[64];
    CHECK(GetFileTitleW(L"C:\\a\\b.txt", title, 64) == 0 && (SAME(title, L"b.txt") || SAME(title, L"b")), "GetFileTitle: %ls", title);
    COLORREF custom[16] = { 0 };
    CHOOSECOLORW cc = { sizeof cc };
    cc.hwndOwner = w;
    cc.rgbResult = RGB(1, 2, 3);
    cc.lpCustColors = custom;
    cc.Flags = CC_RGBINIT;
    CHECK(ChooseColorW(&cc) && cc.rgbResult == RGB(0x12, 0x34, 0x56), "ChooseColor: %06lx", cc.rgbResult);
    LOGFONTW lf = { 0 };
    CHOOSEFONTW cf = { sizeof cf };
    cf.hwndOwner = w;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS;
    CHECK(ChooseFontW(&cf) && SAME(lf.lfFaceName, L"Menlo") && cf.iPointSize == 120 && lf.lfWeight >= 700 && !lf.lfItalic, "ChooseFont: %ls %d %ld", lf.lfFaceName, cf.iPointSize, lf.lfWeight);
    CHECK(lf.lfHeight < 0 && -lf.lfHeight == MulDiv(12, 96, 72), "the font's height: %ld", lf.lfHeight);
}

/// Panel 7, then 8.
static void test_folders(void) {
    wchar_t name[MAX_PATH] = L"";
    BROWSEINFOW bi = { 0 };
    bi.pszDisplayName = name;
    bi.lpszTitle = L"A folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE l = SHBrowseForFolderW(&bi);
    CHECK(l != NULL && SAME(name, L"sub"), "SHBrowseForFolder: %ls", name);
    wchar_t p[MAX_PATH];
    CHECK(l && SHGetPathFromIDListW(l, p) && granted(p, L"\\sub"), "the folder's path: %ls", p);
    wchar_t inside[MAX_PATH];
    PathCombineW(inside, p, L"inner.txt");
    char text[16];
    CHECK(read_file(inside, text, 16) == 5 && strcmp(text, "inner") == 0, "a file in the granted folder: %ls", inside);
    CoTaskMemFree(l);
    CoInitialize(NULL);
    IFileOpenDialog *open = NULL;
    CoCreateInstance(&my_CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &my_IID_IFileOpenDialog, (void **)&open);
    if (open) {
        IFileOpenDialog_SetOptions(open, FOS_PICKFOLDERS);
        CHECK(IFileOpenDialog_Show(open, NULL) == S_OK, "a folder from IFileOpenDialog");
        IShellItem *item = NULL;
        IFileOpenDialog_GetResult(open, &item);
        if (item) {
            SFGAOF a = 0;
            CHECK(IShellItem_GetAttributes(item, SFGAO_FOLDER, &a) == S_OK, "it is a folder");
            PIDLIST_ABSOLUTE il = NULL;
            CHECK(SHGetIDListFromObject((IUnknown *)item, &il) == S_OK && il && SHGetPathFromIDListW(il, p) && granted(p, L"\\sub"), "SHGetIDListFromObject: %ls", p);
            CoTaskMemFree(il);
            IShellItem_Release(item);
        }
        IFileOpenDialog_Release(open);
    }
    CoUninitialize();
    DWORD drives = GetLogicalDrives();
    CHECK((drives & (1 << ('F' - 'A'))) != 0, "the grants' drives: %lx", drives);
}

static void test_looks(HWND w) {
    CHECK(!IsThemeActive() && !IsAppThemed(), "visual styles are off");
    CHECK(OpenThemeData(w, L"BUTTON") == NULL, "no theme");
    CHECK(SetWindowTheme(w, L"Explorer", NULL) == S_OK, "SetWindowTheme");
    BOOL on = FALSE;
    CHECK(DwmIsCompositionEnabled(&on) == S_OK && on, "composition");
    RECT r, frame;
    GetWindowRect(w, &r);
    CHECK(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof frame) == S_OK && EqualRect(&r, &frame), "the frame's bounds");
    BOOL dark = TRUE;
    CHECK(DwmSetWindowAttribute(w, 20, &dark, sizeof dark) == S_OK, "DwmSetWindowAttribute");
    COLORREF color = RGB(0x20, 0x40, 0x60), got = 0;
    CHECK(DwmSetWindowAttribute(w, 35, &color, sizeof color) == S_OK, "the title's color");
    CHECK(DwmGetWindowAttribute(w, 35, &got, sizeof got) == S_OK && got == color, "the title's color again: %lx", got);
    color = 0xFFFFFFFF;
    CHECK(DwmSetWindowAttribute(w, 35, &color, sizeof color) == S_OK, "the usual color");
    struct { DWORD what; void *at; SIZE_T size; } data = { 26, &dark, sizeof dark };
    BOOL (WINAPI *set)(HWND, void *) = (void *)GetProcAddress(GetModuleHandleA("user32"), "SetWindowCompositionAttribute");
    BOOL (WINAPI *get)(HWND, void *) = (void *)GetProcAddress(GetModuleHandleA("user32"), "GetWindowCompositionAttribute");
    CHECK(set(w, &data), "SetWindowCompositionAttribute");
    dark = 7;
    CHECK(get(w, &data) && dark == 1, "a dark title bar");
    dark = FALSE;
    CHECK(set(w, &data) && get(w, &data) && !dark, "a light one");
    HRESULT (WINAPI *mode)(DWORD *) = (void *)GetProcAddress(LoadLibraryA("wldp.dll"), "WldpQueryWindowsLockdownMode");
    DWORD locked = 9;
    CHECK(mode && mode(&locked) == S_OK && locked == 0, "no lockdown");
    CHECK(ImmGetContext(w) == NULL, "no input context");
    CHECK(IsOS(OS_NT) && !IsOS(OS_WOW6432), "IsOS");
    CHECK(ColorHLSToRGB(0, 120, 240) == RGB(255, 0, 0), "ColorHLSToRGB: %06lx", ColorHLSToRGB(0, 120, 240));
    WORD h, l, s;
    ColorRGBToHLS(RGB(0, 0, 255), &h, &l, &s);
    CHECK(h == 160 && l == 120 && s == 240, "ColorRGBToHLS: %u %u %u", h, l, s);
}

static LRESULT CALLBACK window_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, wp, lp);
}

// Shortcuts: what installers make with IShellLink and IPersistFile, which becomes an app on the Mac when the
// process ends, and goes when the shortcut does.
#define UNINSTALL_ENTRY L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MastGuiTool"
#define SHORTCUT L"C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\Mast Tests\\Mast Shell Test.lnk"
static void test_shortcuts(void) {
    static const CLSID my_CLSID_ShellLink = { 0x00021401, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    static const IID my_IID_IShellLinkW = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    static const IID my_IID_IShellLinkA = { 0x000214EE, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    static const IID my_IID_IPersistFile = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    wchar_t self[MAX_PATH], gui[MAX_PATH], got[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    wcscpy(gui, self);
    wcscpy(wcsrchr(gui, L'\\') + 1, L"gui.exe");
    CoInitialize(NULL);
    IShellLinkW *link = NULL;
    HRESULT r = CoCreateInstance(&my_CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &my_IID_IShellLinkW, (void **)&link);
    CHECK(r == S_OK && link, "CoCreateInstance(ShellLink) %08lx", (unsigned long)r);
    if (!link) return;
    CHECK(link->lpVtbl->SetPath(link, self) == S_OK, "SetPath");
    CHECK(link->lpVtbl->SetArguments(link, L"child \"two words\"") == S_OK, "SetArguments");
    CHECK(link->lpVtbl->SetDescription(link, L"The shell test") == S_OK, "SetDescription");
    CHECK(link->lpVtbl->SetIconLocation(link, gui, 0) == S_OK, "SetIconLocation");
    CHECK(link->lpVtbl->SetShowCmd(link, SW_SHOWMAXIMIZED) == S_OK, "SetShowCmd");
    IPersistFile *file = NULL;
    CHECK(link->lpVtbl->QueryInterface(link, &my_IID_IPersistFile, (void **)&file) == S_OK && file, "IPersistFile");
    CreateDirectoryW(L"C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\Mast Tests", NULL);
    r = file ? file->lpVtbl->Save(file, SHORTCUT, TRUE) : E_FAIL;
    CHECK(r == S_OK, "Save %08lx", (unsigned long)r);
    CHECK(file && file->lpVtbl->IsDirty(file) == S_FALSE, "IsDirty after Save");
    if (file) file->lpVtbl->Release(file);
    link->lpVtbl->Release(link);
    // Read back by a new one, through both kinds of text.
    r = CoCreateInstance(&my_CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &my_IID_IShellLinkW, (void **)&link);
    file = NULL;
    if (r == S_OK) link->lpVtbl->QueryInterface(link, &my_IID_IPersistFile, (void **)&file);
    CHECK(file && file->lpVtbl->Load(file, SHORTCUT, STGM_READ) == S_OK, "Load");
    WIN32_FIND_DATAW found;
    CHECK(link->lpVtbl->GetPath(link, got, MAX_PATH, &found, 0) == S_OK && SAME(got, self), "GetPath %ls", got);
    CHECK(SAME(found.cFileName, wcsrchr(self, L'\\') + 1), "found %ls", found.cFileName);
    CHECK(link->lpVtbl->GetArguments(link, got, MAX_PATH) == S_OK && SAME(got, L"child \"two words\""), "GetArguments %ls", got);
    CHECK(link->lpVtbl->GetDescription(link, got, MAX_PATH) == S_OK && SAME(got, L"The shell test"), "GetDescription %ls", got);
    int index = 9, show = 0;
    CHECK(link->lpVtbl->GetIconLocation(link, got, MAX_PATH, &index) == S_OK && SAME(got, gui) && index == 0, "GetIconLocation %ls %d", got, index);
    CHECK(link->lpVtbl->GetShowCmd(link, &show) == S_OK && show == SW_SHOWMAXIMIZED, "GetShowCmd %d", show);
    IShellLinkA *narrow = NULL;
    char narrow_path[MAX_PATH], narrow_self[MAX_PATH];
    GetModuleFileNameA(NULL, narrow_self, MAX_PATH);
    CHECK(link->lpVtbl->QueryInterface(link, &my_IID_IShellLinkA, (void **)&narrow) == S_OK && narrow, "IShellLinkA");
    CHECK(narrow && narrow->lpVtbl->GetPath(narrow, narrow_path, MAX_PATH, NULL, 0) == S_OK && !strcmp(narrow_path, narrow_self), "A GetPath %s", narrow_path);
    LPITEMIDLIST list = NULL;
    CHECK(link->lpVtbl->GetIDList(link, &list) == S_OK && list && SHGetPathFromIDListW(list, got) && SAME(got, self), "GetIDList %ls", got);
    if (list) CoTaskMemFree(list);
    if (narrow) narrow->lpVtbl->Release(narrow);
    if (file) file->lpVtbl->Release(file);
    link->lpVtbl->Release(link);
    // The file is Microsoft's format: its header and class.
    char bytes[512];
    int n = read_file(SHORTCUT, bytes, sizeof bytes);
    CHECK(n > 0x4C && *(DWORD *)bytes == 0x4C && !memcmp(bytes + 4, &my_CLSID_ShellLink, 16), "the file's header");
    // The program's icon, from another program's file.
    HICON icon = ExtractIconW(NULL, gui, 0);
    ICONINFO ii;
    BITMAP bm = {0};
    CHECK(icon && GetIconInfo(icon, &ii) && GetObjectW(ii.hbmColor, sizeof bm, &bm) && bm.bmWidth == 32, "ExtractIcon %p %ld", (void *)icon, bm.bmWidth);
    CHECK((UINT_PTR)ExtractIconW(NULL, gui, (UINT)-1) == 1 && ExtractIconW(NULL, self, 0) == NULL, "ExtractIcon counts");
    if (icon) DestroyIcon(icon);
    // A document type that opens with this program, which its app takes, and a program that an installer
    // registered for uninstalling with no shortcut, which gets an app of its own.
    wchar_t command[MAX_PATH + 16];
    swprintf(command, MAX_PATH + 16, L"\"%ls\" \"%%1\"", self);
    CHECK(RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Classes\\.msttest", NULL, REG_SZ, L"MastTest.Document", 36) == 0, ".msttest");
    CHECK(RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Classes\\MastTest.Document\\shell\\open\\command", NULL, REG_SZ, command,
        (DWORD)(2 * wcslen(command) + 2)) == 0, "its command");
    // A scheme of links that it opens, with arguments of its own, and one that the Mac has a program for.
    swprintf(command, MAX_PATH + 16, L"\"%ls\" child -- \"%%1\"", self);
    for (int i = 0; i < 2; i++) {
        const wchar_t *key = i ? L"Software\\Classes\\facetime" : L"Software\\Classes\\masttestlink";
        wchar_t sub[80];
        swprintf(sub, 80, L"%ls\\shell\\open\\command", key);
        CHECK(RegSetKeyValueW(HKEY_CURRENT_USER, key, L"URL Protocol", REG_SZ, L"", 2) == 0
            && RegSetKeyValueW(HKEY_CURRENT_USER, sub, NULL, REG_SZ, command, (DWORD)(2 * wcslen(command) + 2)) == 0, "a scheme");
    }
    swprintf(command, MAX_PATH + 16, L"\"%ls\",0", gui);
    CHECK(RegSetKeyValueW(HKEY_LOCAL_MACHINE, UNINSTALL_ENTRY, L"DisplayName", REG_SZ, L"Mast GUI Tool", 28) == 0
        && RegSetKeyValueW(HKEY_LOCAL_MACHINE, UNINSTALL_ENTRY, L"DisplayIcon", REG_SZ, command, (DWORD)(2 * wcslen(command) + 2)) == 0, "the uninstall entry");
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev; (void)show;
    if (cmd && wcsstr(cmd, L"child")) return 7;
    if (cmd && wcsstr(cmd, L"unlink")) return DeleteFileW(SHORTCUT) && RegDeleteTreeW(HKEY_LOCAL_MACHINE, UNINSTALL_ENTRY) == 0 ? 0 : 3;
    if (cmd && wcsstr(cmd, L"shortcut")) { setvbuf(stdout, NULL, _IONBF, 0); test_shortcuts(); printf("shortcuts: %d checks, %d failed\n", checks, failures); return failures ? 1 : 0; }
    setvbuf(stdout, NULL, _IONBF, 0);
    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = window_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"MastShellTest";
    RegisterClassExW(&wc);
    HWND w = CreateWindowExW(0, L"MastShellTest", L"Shell", WS_OVERLAPPEDWINDOW, 60, 60, 400, 300, NULL, NULL, inst, NULL);
    ShowWindow(w, SW_SHOW);
    test_command_line();
    test_paths();
    test_strings();
    test_lists();
    test_file_info();
    test_file_operations();
    test_execute();
    test_drop(w);
    test_com_dialogs();
    test_common_dialogs(w);
    test_folders();
    test_looks(w);
    DestroyWindow(w);
    printf("shell: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
