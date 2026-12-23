// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What programs register for others to use, and what the shell makes of files: associations of documents and links,
// shortcuts, data objects and arrays of items; also a thread's DPI awareness and RegLoadAppKey.

#define UNICODE
#define _UNICODE
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000006
#include <windows.h>
#include <initguid.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdio.h>
#include <wchar.h>

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define SAME(a, b) (!wcscmp((a), (b)))

static wchar_t self[MAX_PATH], told[MAX_PATH] = L"C:\\ProgramData\\desktop-told.txt";
static void put(const wchar_t *path, const wchar_t *name, const wchar_t *text) {
    wchar_t key[300];
    swprintf(key, 300, L"Software\\Classes\\%ls", path);
    CHECK(!RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, text, (DWORD)(2 * wcslen(text) + 2)), "%ls", key);
}
static void file(const wchar_t *path, const char *text) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n;
    WriteFile(h, text, (DWORD)strlen(text), &n, NULL);
    CloseHandle(h);
}
// What the program that something was opened with got as its command line, after its name.
static const wchar_t *got(void) {
    static wchar_t text[1024];
    text[0] = 0;
    for (int i = 0; i < 200; i++) {
        HANDLE h = CreateFileW(told, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) { DWORD n = 0; ReadFile(h, text, sizeof text - 2, &n, NULL); text[n / 2] = 0; CloseHandle(h); DeleteFileW(told); break; }
        Sleep(50);
    }
    return text;
}
static BOOL opened(const wchar_t *verb, const wchar_t *what, const wchar_t *more) { DeleteFileW(told); return (INT_PTR)ShellExecuteW(NULL, verb, what, more, NULL, SW_SHOWNORMAL) > 32; }

static void associations(void) {
    wchar_t c[600], out[600];
    swprintf(c, 600, L"\"%ls\" told \"%%1\" %%*", self); put(L"MastDesk.Doc\\shell\\open\\command", NULL, c);
    swprintf(c, 600, L"\"%ls\" told print \"%%L\"", self); put(L"MastDesk.Doc\\shell\\print\\command", NULL, c);
    put(L"MastDesk.Doc", NULL, L"Mast's document"); put(L"MastDesk.Doc\\DefaultIcon", NULL, L"C:\\x.dll,3");
    put(L".mastdesk", NULL, L"MastDesk.Doc"); put(L".mastdesk", L"Content Type", L"application/x-mast");
    swprintf(c, 600, L"\"%ls\" told link -- \"%%1\"", self); put(L"mastdesk\\shell\\open\\command", NULL, c); put(L"mastdesk", L"URL Protocol", L"");
    file(L"C:\\ProgramData\\a file.mastdesk", "x");
    CHECK(opened(NULL, L"C:\\ProgramData\\a file.mastdesk", L"-more") && SAME(got(), L"told \"C:\\ProgramData\\a file.mastdesk\" -more"), "a document");
    CHECK(opened(L"print", L"C:\\ProgramData\\a file.mastdesk", NULL) && SAME(got(), L"told print \"C:\\ProgramData\\a file.mastdesk\""), "a verb");
    CHECK(!opened(L"nosuch", L"C:\\ProgramData\\a file.mastdesk", NULL), "a verb that isn't there");
    CHECK(opened(L"open", L"mastdesk://run/12?a=b%20c", NULL) && SAME(got(), L"told link -- \"mastdesk://run/12?a=b%20c\""), "a link");
    file(L"C:\\ProgramData\\game.url", "[InternetShortcut]\r\nIconIndex=0\r\nURL=mastdesk://game/7\r\n");
    CHECK(opened(NULL, L"C:\\ProgramData\\game.url", NULL) && SAME(got(), L"told link -- \"mastdesk://game/7\""), "a .url file");
    IShellLinkW *link = NULL; IPersistFile *f = NULL;
    CHECK(!CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link), "a shortcut");
    IShellLinkW_SetPath(link, self); IShellLinkW_SetArguments(link, L"told by link");
    IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&f); IPersistFile_Save(f, L"C:\\ProgramData\\desk.lnk", TRUE); IPersistFile_Release(f); IShellLinkW_Release(link);
    CHECK(opened(NULL, L"C:\\ProgramData\\desk.lnk", L"and more") && SAME(got(), L"told by link and more"), "a .lnk file");
    DWORD n = 600;
    HRESULT r = AssocQueryStringW(0, ASSOCSTR_EXECUTABLE, L".mastdesk", NULL, out, &n);
    CHECK(r == S_OK && SAME(out, self) && n == wcslen(self) + 1, "the program: %lx %ls %lu", r, out, n);
    n = 0;
    CHECK(AssocQueryStringW(0, ASSOCSTR_EXECUTABLE, L".mastdesk", NULL, NULL, &n) == S_FALSE && n == wcslen(self) + 1, "its size: %lu", n);
    n = 4;
    CHECK(AssocQueryStringW(ASSOCF_NOTRUNCATE, ASSOCSTR_EXECUTABLE, L".mastdesk", NULL, out, &n) == E_POINTER && n == wcslen(self) + 1, "too little room: %lu", n);
    n = 600; CHECK(!AssocQueryStringW(0, ASSOCSTR_COMMAND, L".mastdesk", L"print", out, &n) && wcsstr(out, L"told print"), "a verb's command: %ls", out);
    n = 600; CHECK(!AssocQueryStringW(0, ASSOCSTR_FRIENDLYDOCNAME, L".mastdesk", NULL, out, &n) && SAME(out, L"Mast's document"), "the kind: %ls", out);
    n = 600; CHECK(!AssocQueryStringW(0, ASSOCSTR_CONTENTTYPE, L".mastdesk", NULL, out, &n) && SAME(out, L"application/x-mast"), "the MIME type: %ls", out);
    n = 600; CHECK(!AssocQueryStringW(0, ASSOCSTR_DEFAULTICON, L".mastdesk", NULL, out, &n) && SAME(out, L"C:\\x.dll,3"), "the icon: %ls", out);
    char narrow[600]; n = 600;
    CHECK(!AssocQueryStringA(0, ASSOCSTR_FRIENDLYDOCNAME, ".mastdesk", NULL, narrow, &n) && !strcmp(narrow, "Mast's document") && n == 16, "in the A form: %s", narrow);
    n = 600; CHECK(AssocQueryStringW(0, ASSOCSTR_COMMAND, L".nosuchtype", NULL, out, &n) == HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION), "no association");
    CHECK((INT_PTR)FindExecutableW(L"C:\\ProgramData\\a file.mastdesk", NULL, out) > 32 && SAME(out, self), "FindExecutable %ls", out);
    SHFILEINFOW info;
    CHECK(SHGetFileInfoW(L"C:\\ProgramData\\a file.mastdesk", 0, &info, sizeof info, SHGFI_TYPENAME) && SAME(info.szTypeName, L"Mast's document"), "SHGetFileInfo: %ls", info.szTypeName);
    HKEY k = NULL;
    CHECK(!AssocQueryKeyW(0, ASSOCKEY_CLASS, L".mastdesk", NULL, &k) && k && !RegQueryValueExW(k, NULL, NULL, NULL, (BYTE *)out, (n = sizeof out, &n)) && SAME(out, L"Mast's document"), "AssocQueryKey");
    if (k) RegCloseKey(k);
}

static void data(void) {
    file(L"C:\\ProgramData\\one.txt", "1"); file(L"C:\\ProgramData\\two.txt", "2");
    LPITEMIDLIST folder = ILCreateFromPathW(L"C:\\ProgramData"), l[2] = { ILCreateFromPathW(L"C:\\ProgramData\\one.txt"), ILCreateFromPathW(L"C:\\ProgramData\\two.txt") };
    LPCITEMIDLIST child[2] = { ILFindLastID(l[0]), ILFindLastID(l[1]) };
    IDataObject *o = NULL;
    HRESULT r = SHCreateDataObject(folder, 2, child, NULL, &IID_IDataObject, (void **)&o);
    CHECK(r == S_OK && o, "SHCreateDataObject %lx", r);
    if (!o) return;
    FORMATETC f = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM m;
    wchar_t name[MAX_PATH];
    CHECK(IDataObject_GetData(o, &f, &m) == S_OK && DragQueryFileW((HDROP)m.hGlobal, ~0u, NULL, 0) == 2 && DragQueryFileW((HDROP)m.hGlobal, 1, name, MAX_PATH) && SAME(name, L"C:\\ProgramData\\two.txt"), "CF_HDROP");
    ReleaseStgMedium(&m);
    f.cfFormat = (CLIPFORMAT)RegisterClipboardFormatW(CFSTR_SHELLIDLIST);
    CHECK(IDataObject_GetData(o, &f, &m) == S_OK, "the lists");
    CIDA *c = GlobalLock(m.hGlobal);
    CHECK(c && c->cidl == 2 && SHGetPathFromIDListW((LPCITEMIDLIST)((BYTE *)c + c->aoffset[0]), name) && SAME(name, L"C:\\ProgramData"), "the folder's");
    LPITEMIDLIST second = c ? ILCombine(folder, (LPCITEMIDLIST)((BYTE *)c + c->aoffset[2])) : NULL;
    CHECK(second && SHGetPathFromIDListW(second, name) && SAME(name, L"C:\\ProgramData\\two.txt"), "the second's");
    GlobalUnlock(m.hGlobal); ReleaseStgMedium(&m);
    // What SetData leaves comes back: a block and a stream.
    f.cfFormat = (CLIPFORMAT)RegisterClipboardFormatW(L"Mast block");
    CHECK(IDataObject_QueryGetData(o, &f) == DV_E_FORMATETC, "not there yet");
    m.tymed = TYMED_HGLOBAL; m.pUnkForRelease = NULL; m.hGlobal = GlobalAlloc(GMEM_MOVEABLE, 8); strcpy(GlobalLock(m.hGlobal), "seven"); GlobalUnlock(m.hGlobal);
    CHECK(IDataObject_SetData(o, &f, &m, FALSE) == S_OK, "SetData, a copy");
    strcpy(GlobalLock(m.hGlobal), "eight"); GlobalUnlock(m.hGlobal);
    STGMEDIUM b;
    CHECK(IDataObject_GetData(o, &f, &b) == S_OK && !strcmp(GlobalLock(b.hGlobal), "seven"), "its own copy");
    GlobalUnlock(b.hGlobal); ReleaseStgMedium(&b);
    CHECK(IDataObject_SetData(o, &f, &m, TRUE) == S_OK && IDataObject_GetData(o, &f, &b) == S_OK && !strcmp(GlobalLock(b.hGlobal), "eight"), "SetData, given away");
    GlobalUnlock(b.hGlobal); ReleaseStgMedium(&b);
    FORMATETC g = { (CLIPFORMAT)RegisterClipboardFormatW(L"Mast stream"), NULL, DVASPECT_CONTENT, -1, TYMED_ISTREAM };
    m.tymed = TYMED_ISTREAM; m.pUnkForRelease = NULL; m.pstm = SHCreateMemStream((const BYTE *)"abc", 3);
    CHECK(IDataObject_SetData(o, &g, &m, TRUE) == S_OK && IDataObject_GetData(o, &g, &b) == S_OK && b.tymed == TYMED_ISTREAM && b.pstm == m.pstm, "a stream");
    ReleaseStgMedium(&b);
    g.tymed = TYMED_HGLOBAL;
    CHECK(IDataObject_QueryGetData(o, &g) == DV_E_TYMED, "another medium");
    IEnumFORMATETC *e = NULL; int n = 0, streams = 0;
    CHECK(IDataObject_EnumFormatEtc(o, DATADIR_GET, &e) == S_OK, "EnumFormatEtc");
    while (e && IEnumFORMATETC_Next(e, 1, &g, NULL) == S_OK) { n++; streams += g.tymed == TYMED_ISTREAM; }
    CHECK(n == 4 && streams == 1, "%d formats, %d streams", n, streams);
    if (e) IEnumFORMATETC_Release(e);
    // The items that an object's files are.
    IShellItemArray *a = NULL; IShellItem *item = NULL; DWORD count = 0;
    CHECK(SHCreateShellItemArrayFromDataObject(o, &IID_IShellItemArray, (void **)&a) == S_OK && IShellItemArray_GetCount(a, &count) == S_OK && count == 2, "%lu items", count);
    IEnumShellItems *i = NULL; IShellItem *two[3] = {0}; ULONG had = 0;
    CHECK(a && IShellItemArray_EnumItems(a, &i) == S_OK && IEnumShellItems_Next(i, 3, two, &had) == S_FALSE && had == 2, "EnumItems, %lu", had);
    PWSTR text = NULL;
    CHECK(two[1] && IShellItem_GetDisplayName(two[1], SIGDN_FILESYSPATH, &text) == S_OK && SAME(text, L"C:\\ProgramData\\two.txt"), "the second");
    CoTaskMemFree(text);
    CHECK(i && IEnumShellItems_Next(i, 1, two + 2, NULL) == S_FALSE && IEnumShellItems_Reset(i) == S_OK && IEnumShellItems_Skip(i, 1) == S_OK && IEnumShellItems_Next(i, 1, two + 2, NULL) == S_OK && two[2] == two[1], "Skip and Reset");
    for (int j = 0; j < 3; j++) if (two[j]) IShellItem_Release(two[j]);
    if (i) IEnumShellItems_Release(i);
    if (a) IShellItemArray_Release(a);
    CHECK(SHGetItemFromDataObject(o, DOGIF_ONLY_IF_ONE, &IID_IShellItem, (void **)&item) == E_FAIL && !item, "only if one");
    CHECK(SHGetItemFromDataObject(o, DOGIF_DEFAULT, &IID_IShellItem, (void **)&item) == S_OK && item, "the first");
    if (item) IShellItem_Release(item);
    SFGAOF attributes = 0; UINT files = 0;
    CHECK(SHGetAttributesFromDataObject(o, SFGAO_FILESYSTEM | SFGAO_FOLDER, &attributes, &files) == S_OK && attributes == SFGAO_FILESYSTEM && files == 2, "attributes %lx of %u", (long)attributes, files);
    a = NULL;
    CHECK(SHCreateShellItemArray(folder, NULL, 2, child, &a) == S_OK && a && IShellItemArray_GetCount(a, &count) == S_OK && count == 2, "SHCreateShellItemArray");
    if (a) IShellItemArray_Release(a);
    // An object inside another answers for what that one hasn't.
    IDataObject *outer = NULL;
    f.cfFormat = (CLIPFORMAT)RegisterClipboardFormatW(L"Mast block");
    CHECK(SHCreateDataObject(NULL, 0, NULL, o, &IID_IDataObject, (void **)&outer) == S_OK && IDataObject_QueryGetData(outer, &f) == S_OK && IDataObject_GetData(outer, &f, &b) == S_OK && !strcmp(GlobalLock(b.hGlobal), "eight"), "an inner object");
    GlobalUnlock(b.hGlobal); ReleaseStgMedium(&b);
    if (outer) CHECK(IDataObject_Release(outer) == 0, "the outer one's references");
    CHECK(IDataObject_Release(o) == 0, "references left");
    SHELLFLAGSTATE state; memset(&state, 0, sizeof state);
    SHGetSettings(&state, SSF_SHOWEXTENSIONS | SSF_SHOWALLOBJECTS);
    CHECK(state.fShowExtensions && !state.fShowAllObjects, "SHGetSettings");
    ILFree(folder); ILFree(l[0]); ILFree(l[1]);
}

static DWORD WINAPI other(void *p) { *(DPI_AWARENESS_CONTEXT *)p = GetThreadDpiAwarenessContext(); return 0; }
static void awareness(void) {
    DPI_AWARENESS_CONTEXT first = GetThreadDpiAwarenessContext(), its = NULL;
    CHECK(AreDpiAwarenessContextsEqual(first, DPI_AWARENESS_CONTEXT_UNAWARE) && !IsProcessDPIAware(), "without a manifest");
    CHECK(SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) == first, "the one before");
    CHECK(GetAwarenessFromDpiAwarenessContext(GetThreadDpiAwarenessContext()) == DPI_AWARENESS_PER_MONITOR_AWARE, "the thread's");
    HWND w = CreateWindowW(L"STATIC", L"", 0, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    CHECK(!SetThreadDpiAwarenessContext((DPI_AWARENESS_CONTEXT)(LONG_PTR)-9) && GetLastError() == ERROR_INVALID_PARAMETER, "no context");
    SetThreadDpiAwarenessContext(first);
    CHECK(AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(w), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2), "the window keeps its thread's");
    DestroyWindow(w);
    CHECK(SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE) && !SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE) && GetLastError() == ERROR_ACCESS_DENIED, "the process's, once");
    HANDLE t = CreateThread(NULL, 0, other, &its, 0, NULL);
    WaitForSingleObject(t, INFINITE); CloseHandle(t);
    CHECK(AreDpiAwarenessContextsEqual(its, DPI_AWARENESS_CONTEXT_SYSTEM_AWARE) && IsProcessDPIAware(), "another thread's");
    // A handle of LoadResource is no block of memory, though programs lock and unlock it. Any place in the program is one.
    for (int i = 0; i < 16; i += 8) CHECK(GlobalLock((char *)other + i) && GlobalUnlock((char *)other + i), "a place in a module");
}

static void hive(void) {
    const wchar_t *path = L"C:\\ProgramData\\settings.dat";
    HKEY k = NULL, sub = NULL, second = NULL;
    DWORD v = 41, n = 4, zero = 0;
    DeleteFileW(path);
    CHECK(RegLoadAppKeyW(path, &k, KEY_ALL_ACCESS, 0, 1) == ERROR_INVALID_PARAMETER, "the reserved one");
    CHECK(!RegLoadAppKeyW(path, &k, KEY_ALL_ACCESS, 0, 0) && k, "a new hive");
    CHECK(!RegCreateKeyExW(k, L"A\\B", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &sub, NULL) && !RegSetValueExW(sub, L"v", 0, REG_DWORD, (BYTE *)&v, 4), "a key in it");
    RegCloseKey(sub); RegCloseKey(k);
    CHECK(!RegLoadAppKeyA("C:\\ProgramData\\settings.dat", &k, KEY_READ, 0, 0) && !RegGetValueW(k, L"A\\B", L"v", RRF_RT_REG_DWORD, NULL, &zero, &n) && zero == 41, "it is there again: %lu", zero);
    DeleteFileW(L"C:\\ProgramData\\other.dat");
    CHECK(!RegLoadAppKeyW(L"C:\\ProgramData\\other.dat", &second, KEY_ALL_ACCESS, 0, 0) && RegOpenKeyExW(second, L"A", 0, KEY_READ, &sub) == ERROR_FILE_NOT_FOUND, "another file, another hive");
    RegCloseKey(k); RegCloseKey(second);
    file(L"C:\\ProgramData\\real.dat", "regf, as a hive of Windows' begins with");
    CHECK(RegLoadAppKeyW(L"C:\\ProgramData\\real.dat", &k, KEY_READ, 0, 0) == ERROR_BADDB, "a hive of Windows'");
    CHECK(RegLoadAppKeyW(L"C:\\no\\such\\folder.dat", &k, KEY_READ, 0, 0) == ERROR_PATH_NOT_FOUND, "no folder");
}

int wmain(int argc, wchar_t **argv) {
    GetModuleFileNameW(NULL, self, MAX_PATH);
    if (argc > 1 && SAME(argv[1], L"told")) {
        // The command line after the program, for `got`: written beside and moved, so that it is whole.
        const wchar_t *c = GetCommandLineW();
        c = *c == '"' ? wcschr(c + 1, '"') + 1 : wcschr(c, ' ');
        while (*c == ' ') c++;
        size_t n = wcslen(c);
        while (n && c[n - 1] == ' ') n--;
        HANDLE h = CreateFileW(L"C:\\ProgramData\\desktop-part.txt", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD did;
        WriteFile(h, c, (DWORD)(2 * n), &did, NULL);
        CloseHandle(h);
        return !MoveFileExW(L"C:\\ProgramData\\desktop-part.txt", told, MOVEFILE_REPLACE_EXISTING);
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    CoInitialize(NULL);
    associations(); data(); awareness(); hive();
    printf("desktop, %d bits: %d checks, %d failed\n", (int)sizeof(void *) * 8, checks, failed);
    return failed != 0;
}
