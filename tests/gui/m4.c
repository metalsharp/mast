// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What M4's classic programs ask of Windows beyond the controls: OLE drag and drop both ways, Windows hooks,
// monitors, the keyboard's characters, message boxes, GUIDs, hashes, URLs and the rest that Notepad++, PuTTY and
// 7-Zip import. Its argument says how the host's drag goes: "own", as from this program, or "outside", as from
// another app (MAST_DRAG_TEST, which run.sh sets to the same).

#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <bcrypt.h>
#include <wininet.h>
#include <sensapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
#define SAME(a, b) (wcscmp((a), (b)) == 0)

static HWND main_window;
static int outside;

static void pump(void) {
    MSG m;
    for (int round = 0; round < 4; round++) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        Sleep(5);
    }
}

// A data object of the program's own: text, and a file.

static const wchar_t drag_text[] = L"drag me\r\nline two";
static wchar_t drag_file[MAX_PATH];
typedef struct { IDataObject face; LONG refs; } Data;
static HRESULT STDMETHODCALLTYPE data_query(IDataObject *o, REFIID iid, void **to) {
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IDataObject)) { *to = o; IDataObject_AddRef(o); return S_OK; }
    *to = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE data_add(IDataObject *o) { return ++((Data *)o)->refs; }
static ULONG STDMETHODCALLTYPE data_release(IDataObject *o) { return --((Data *)o)->refs; }
static HGLOBAL global_copy(const void *from, SIZE_T size) {
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, size);
    void *p = GlobalLock(h);
    memcpy(p, from, size);
    GlobalUnlock(h);
    return h;
}
static HRESULT STDMETHODCALLTYPE data_get(IDataObject *o, FORMATETC *f, STGMEDIUM *m) {
    (void)o;
    if (!(f->tymed & TYMED_HGLOBAL)) return DV_E_TYMED;
    if (f->cfFormat == CF_UNICODETEXT) {
        m->hGlobal = global_copy(drag_text, sizeof drag_text);
    } else if (f->cfFormat == CF_HDROP) {
        size_t n = wcslen(drag_file);
        size_t size = sizeof(DROPFILES) + 2 * (n + 2);
        char *b = calloc(1, size);
        DROPFILES *d = (DROPFILES *)b;
        d->pFiles = sizeof(DROPFILES);
        d->fWide = TRUE;
        memcpy(b + sizeof(DROPFILES), drag_file, 2 * n);
        m->hGlobal = global_copy(b, size);
        free(b);
    } else return DV_E_FORMATETC;
    m->tymed = TYMED_HGLOBAL;
    m->pUnkForRelease = NULL;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE data_get_here(IDataObject *o, FORMATETC *f, STGMEDIUM *m) { (void)o; (void)f; (void)m; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE data_query_get(IDataObject *o, FORMATETC *f) { (void)o; return f->cfFormat == CF_UNICODETEXT || f->cfFormat == CF_HDROP || f->cfFormat == 0xC123 ? S_OK : DV_E_FORMATETC; }
static HRESULT STDMETHODCALLTYPE data_canonical(IDataObject *o, FORMATETC *a, FORMATETC *b) { (void)o; (void)a; (void)b; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE data_set(IDataObject *o, FORMATETC *f, STGMEDIUM *m, BOOL r) { (void)o; (void)f; (void)m; (void)r; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE data_enum(IDataObject *o, DWORD d, IEnumFORMATETC **e) { (void)o; (void)d; *e = NULL; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE data_advise(IDataObject *o, FORMATETC *f, DWORD a, IAdviseSink *s, DWORD *c) { (void)o; (void)f; (void)a; (void)s; (void)c; return OLE_E_ADVISENOTSUPPORTED; }
static HRESULT STDMETHODCALLTYPE data_unadvise(IDataObject *o, DWORD c) { (void)o; (void)c; return OLE_E_ADVISENOTSUPPORTED; }
static HRESULT STDMETHODCALLTYPE data_enum_advise(IDataObject *o, IEnumSTATDATA **e) { (void)o; (void)e; return OLE_E_ADVISENOTSUPPORTED; }
static IDataObjectVtbl data_table = { data_query, data_add, data_release, data_get, data_get_here, data_query_get,
    data_canonical, data_set, data_enum, data_advise, data_unadvise, data_enum_advise };
static Data source_data = { { &data_table }, 1 };

// A drop source that counts what it hears.
typedef struct { IDropSource face; LONG refs; int asked, feedback; DWORD last_effect; } Source;
static HRESULT STDMETHODCALLTYPE source_query(IDropSource *o, REFIID iid, void **to) {
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IDropSource)) { *to = o; IDropSource_AddRef(o); return S_OK; }
    *to = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE source_add(IDropSource *o) { return ++((Source *)o)->refs; }
static ULONG STDMETHODCALLTYPE source_release(IDropSource *o) { return --((Source *)o)->refs; }
static HRESULT STDMETHODCALLTYPE source_continue(IDropSource *o, BOOL escape, DWORD keys) { (void)keys; ((Source *)o)->asked++; return escape ? DRAGDROP_S_CANCEL : S_OK; }
static HRESULT STDMETHODCALLTYPE source_feedback(IDropSource *o, DWORD effect) { ((Source *)o)->feedback++; ((Source *)o)->last_effect = effect; return DRAGDROP_S_USEDEFAULTCURSORS; }
static IDropSourceVtbl source_table = { source_query, source_add, source_release, source_continue, source_feedback };
static Source source = { { &source_table }, 1, 0, 0, 0 };

// A drop target that keeps what it was given.
typedef struct {
    IDropTarget face; LONG refs;
    int enters, overs, leaves, drops;
    IDataObject *data;
    DWORD allowed;
    wchar_t text[64], file[MAX_PATH];
    char ansi[64];
    int formats[4], format_count;
    HRESULT bitmap;
} Target;
static HRESULT STDMETHODCALLTYPE target_query(IDropTarget *o, REFIID iid, void **to) {
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IDropTarget)) { *to = o; IDropTarget_AddRef(o); return S_OK; }
    *to = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE target_add(IDropTarget *o) { return ++((Target *)o)->refs; }
static ULONG STDMETHODCALLTYPE target_release(IDropTarget *o) { return --((Target *)o)->refs; }
static HRESULT STDMETHODCALLTYPE target_enter(IDropTarget *o, IDataObject *d, DWORD keys, POINTL pt, DWORD *effect) {
    (void)keys; (void)pt;
    Target *t = (Target *)o;
    t->enters++;
    t->data = d;
    t->allowed = *effect;
    *effect &= DROPEFFECT_COPY;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE target_over(IDropTarget *o, DWORD keys, POINTL pt, DWORD *effect) {
    (void)keys; (void)pt;
    ((Target *)o)->overs++;
    *effect &= DROPEFFECT_COPY;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE target_leave(IDropTarget *o) { ((Target *)o)->leaves++; return S_OK; }
static HRESULT STDMETHODCALLTYPE target_drop(IDropTarget *o, IDataObject *d, DWORD keys, POINTL pt, DWORD *effect) {
    (void)keys; (void)pt;
    Target *t = (Target *)o;
    t->drops++;
    t->data = d;
    FORMATETC f = { CF_UNICODETEXT, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM m = { 0 };
    if (IDataObject_GetData(d, &f, &m) == S_OK) {
        const wchar_t *p = GlobalLock(m.hGlobal);
        wcsncpy(t->text, p, 63);
        GlobalUnlock(m.hGlobal);
        ReleaseStgMedium(&m);
    }
    f.cfFormat = CF_HDROP;
    if (IDataObject_GetData(d, &f, &m) == S_OK) {
        DragQueryFileW((HDROP)m.hGlobal, 0, t->file, MAX_PATH);
        ReleaseStgMedium(&m);
    }
    f.cfFormat = CF_TEXT;
    if (IDataObject_GetData(d, &f, &m) == S_OK) {
        const char *p = GlobalLock(m.hGlobal);
        strncpy(t->ansi, p, 63);
        GlobalUnlock(m.hGlobal);
        ReleaseStgMedium(&m);
    }
    f.cfFormat = CF_BITMAP;
    t->bitmap = IDataObject_QueryGetData(d, &f);
    IEnumFORMATETC *e = NULL;
    if (IDataObject_EnumFormatEtc(d, DATADIR_GET, &e) == S_OK && e) {
        FORMATETC got[4];
        ULONG n = 0;
        IEnumFORMATETC_Next(e, 4, got, &n);
        for (ULONG i = 0; i < n && i < 4; i++) t->formats[i] = got[i].cfFormat;
        t->format_count = (int)n;
        IEnumFORMATETC_Release(e);
    }
    *effect &= DROPEFFECT_COPY;
    return S_OK;
}
static IDropTargetVtbl target_table = { target_query, target_add, target_release, target_enter, target_over, target_leave, target_drop };
static Target target = { { &target_table }, 1 };

static void test_drag_and_drop(void) {
    CHECK(OleInitialize(NULL) == S_OK, "OleInitialize");
    CHECK(RegisterDragDrop(NULL, &target.face) == DRAGDROP_E_INVALIDHWND, "RegisterDragDrop of no window");
    CHECK(RegisterDragDrop(main_window, &target.face) == S_OK, "RegisterDragDrop");
    CHECK(target.refs == 2, "the target's reference: %ld", target.refs);
    CHECK(RegisterDragDrop(main_window, &target.face) == DRAGDROP_E_ALREADYREGISTERED, "RegisterDragDrop again");
    HWND other = CreateWindowExW(0, L"MastM4Test", L"other", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    CHECK(RevokeDragDrop(other) == DRAGDROP_E_NOTREGISTERED, "RevokeDragDrop of a window without a target");
    DestroyWindow(other);

    // The file the drag carries.
    GetTempPathW(MAX_PATH, drag_file);
    wcscat(drag_file, L"dragged file.txt");
    HANDLE f = CreateFileW(drag_file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(f != INVALID_HANDLE_VALUE, "the dragged file");
    CloseHandle(f);

    SetForegroundWindow(main_window);
    SetActiveWindow(main_window);
    SetCapture(main_window);
    DWORD effect = 0xFFFF;
    HRESULT hr = DoDragDrop(&source_data.face, &source.face, DROPEFFECT_COPY | DROPEFFECT_MOVE, &effect);
    ReleaseCapture();
    CHECK(hr == DRAGDROP_S_DROP, "DoDragDrop: %08lx", hr);
    CHECK(effect == DROPEFFECT_COPY, "the effect: %lu", effect);
    CHECK(target.enters == 1 && target.drops == 1, "enters %d, drops %d", target.enters, target.drops);
    CHECK(target.allowed == (DROPEFFECT_COPY | DROPEFFECT_MOVE), "the allowed effects: %lu", target.allowed);
    CHECK(source.feedback >= 1 && source.last_effect == DROPEFFECT_COPY, "GiveFeedback: %d, %lu", source.feedback, source.last_effect);
    CHECK(source.refs == 1 && source_data.refs == 1, "the source's references: %ld, %ld", source.refs, source_data.refs);
    CHECK(SAME(target.text, drag_text), "the dropped text: %ls", target.text);
    CHECK(_wcsicmp(target.file, drag_file) == 0, "the dropped file: %ls", target.file);
    if (outside) {
        // Mast's data object, with the Mac's drag's text and files.
        CHECK(target.data != &source_data.face, "another app's data object");
        CHECK(strcmp(target.ansi, "drag me\r\nline two") == 0, "CF_TEXT: %s", target.ansi);
        CHECK(target.bitmap == DV_E_FORMATETC, "QueryGetData of a bitmap: %08lx", target.bitmap);
        CHECK(target.format_count == 3 && target.formats[0] == CF_HDROP && target.formats[1] == CF_UNICODETEXT && target.formats[2] == CF_TEXT,
              "the formats: %d", target.format_count);
    } else {
        // The program's own data object, with all of its formats.
        CHECK(target.data == &source_data.face, "the program's own data object");
    }
    CHECK(RevokeDragDrop(main_window) == S_OK, "RevokeDragDrop");
    CHECK(target.refs == 1, "the target released: %ld", target.refs);
    CHECK(RevokeDragDrop(main_window) == DRAGDROP_E_NOTREGISTERED, "RevokeDragDrop again");
    DeleteFileW(drag_file);
    OleUninitialize();
}

// GUIDs.
static void test_guids(void) {
    static const GUID g = { 0x12345678, 0x9ABC, 0xDEF0, { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF } };
    wchar_t text[64];
    CHECK(StringFromGUID2(&g, text, 64) == 39 && SAME(text, L"{12345678-9ABC-DEF0-0123-456789ABCDEF}"), "StringFromGUID2: %ls", text);
    CHECK(StringFromGUID2(&g, text, 38) == 0, "StringFromGUID2 with too little room");
    GUID back;
    CHECK(CLSIDFromString(L"{12345678-9abc-def0-0123-456789abcdef}", &back) == S_OK && IsEqualGUID(&back, &g), "CLSIDFromString");
    CHECK(CLSIDFromString(L"{12345678-9abc-def0-0123-456789abcdeX}", &back) == CO_E_CLASSSTRING, "CLSIDFromString of no GUID");
    CHECK(IIDFromString(L"{12345678-9ABC-DEF0-0123-456789ABCDEF}", &back) == S_OK && IsEqualGUID(&back, &g), "IIDFromString");
    LPOLESTR s = NULL;
    CHECK(StringFromCLSID(&g, &s) == S_OK && s && SAME(s, L"{12345678-9ABC-DEF0-0123-456789ABCDEF}"), "StringFromCLSID");
    CoTaskMemFree(s);
    GUID a, b;
    CHECK(CoCreateGuid(&a) == S_OK && CoCreateGuid(&b) == S_OK && !IsEqualGUID(&a, &b), "CoCreateGuid");
    CHECK((a.Data3 >> 12) == 4 && (a.Data4[0] & 0xC0) == 0x80, "a GUID of version 4: %04x %02x", a.Data3, a.Data4[0]);
    HKEY k;
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\Mast.Test.1\\CLSID", 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == 0, "the ProgID's key");
    RegSetValueExW(k, NULL, 0, REG_SZ, (const BYTE *)L"{12345678-9ABC-DEF0-0123-456789ABCDEF}", 78);
    RegCloseKey(k);
    CHECK(CLSIDFromProgID(L"Mast.Test.1", &back) == S_OK && IsEqualGUID(&back, &g), "CLSIDFromProgID");
    CHECK(CLSIDFromString(L"Mast.Test.1", &back) == S_OK && IsEqualGUID(&back, &g), "CLSIDFromString of a ProgID");
    CHECK(CLSIDFromProgID(L"Mast.Nothing", &back) == CO_E_CLASSSTRING, "CLSIDFromProgID of nothing");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\Mast.Test.1");
    // HKEY_CLASSES_ROOT's subkeys, as RegEnumKey lists them.
    wchar_t name[256];
    CHECK(RegEnumKeyW(HKEY_CURRENT_USER, 0, name, 256) == 0 && name[0], "RegEnumKeyW");
    char aname[256];
    CHECK(RegEnumKeyA(HKEY_CURRENT_USER, 0, aname, 256) == 0 && aname[0], "RegEnumKeyA");
    CHECK(RegEnumKeyW(HKEY_CURRENT_USER, 100000, name, 256) == ERROR_NO_MORE_ITEMS, "RegEnumKeyW past the end");
}

// Hooks.
static int hook_keys, hook_messages, got_q, got_w;
static HHOOK keyboard_hook, message_hook;
static LRESULT CALLBACK keyboard_proc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) { hook_keys++; if (wp == 'Q') return 1; }
    return CallNextHookEx(keyboard_hook, code, wp, lp);
}
static LRESULT CALLBACK message_proc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) hook_messages++;
    return CallNextHookEx(message_hook, code, wp, lp);
}
static void key(WORD vk, int up) {
    INPUT in = { 0 };
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    SendInput(1, &in, sizeof in);
}
static void test_hooks(void) {
    CHECK(SetWindowsHookExW(99, keyboard_proc, NULL, 0) == NULL && GetLastError() == ERROR_INVALID_HOOK_FILTER, "a hook of no kind");
    keyboard_hook = SetWindowsHookExW(WH_KEYBOARD, keyboard_proc, NULL, GetCurrentThreadId());
    message_hook = SetWindowsHookExW(WH_GETMESSAGE, message_proc, NULL, GetCurrentThreadId());
    CHECK(keyboard_hook && message_hook, "SetWindowsHookEx");
    SetForegroundWindow(main_window);
    SetFocus(main_window);
    pump();
    got_q = got_w = 0;
    key('Q', 0); key('Q', 1); key('W', 0); key('W', 1);
    pump();
    CHECK(hook_keys >= 2, "WH_KEYBOARD: %d", hook_keys);
    CHECK(!got_q && got_w, "a key the hook kept: Q %d, W %d", got_q, got_w);
    CHECK(hook_messages > 0, "WH_GETMESSAGE: %d", hook_messages);
    CHECK(UnhookWindowsHookEx(keyboard_hook) && UnhookWindowsHookEx(message_hook), "UnhookWindowsHookEx");
    CHECK(!UnhookWindowsHookEx(keyboard_hook), "UnhookWindowsHookEx again");
    int before = hook_keys;
    key('W', 0); key('W', 1);
    pump();
    CHECK(hook_keys == before, "no hook after it is gone");
}

// Monitors.
static int monitors_seen;
static BOOL CALLBACK monitor_proc(HMONITOR m, HDC dc, LPRECT r, LPARAM data) {
    (void)dc; (void)data;
    monitors_seen++;
    CHECK(m != NULL && r->right > r->left, "EnumDisplayMonitors' monitor");
    return TRUE;
}
static void test_monitors(void) {
    HMONITOR m = MonitorFromWindow(main_window, MONITOR_DEFAULTTONEAREST);
    CHECK(m != NULL, "MonitorFromWindow");
    MONITORINFOEXW info = { 0 };
    info.cbSize = sizeof info;
    CHECK(GetMonitorInfoW(m, (MONITORINFO *)&info), "GetMonitorInfoW");
    CHECK(info.rcMonitor.left == 0 && info.rcMonitor.top == 0 && info.rcMonitor.right == GetSystemMetrics(SM_CXSCREEN) && info.rcMonitor.bottom == GetSystemMetrics(SM_CYSCREEN),
          "the monitor's rectangle: %ld %ld %ld %ld", info.rcMonitor.left, info.rcMonitor.top, info.rcMonitor.right, info.rcMonitor.bottom);
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    CHECK(EqualRect(&work, &info.rcWork), "the work area: %ld %ld %ld %ld, and %ld %ld %ld %ld", work.left, work.top, work.right, work.bottom,
          info.rcWork.left, info.rcWork.top, info.rcWork.right, info.rcWork.bottom);
    CHECK(info.dwFlags == MONITORINFOF_PRIMARY && SAME(info.szDevice, L"\\\\.\\DISPLAY1"), "the primary: %ls", info.szDevice);
    MONITORINFO small = { sizeof small };
    CHECK(GetMonitorInfoW(m, &small), "GetMonitorInfo of MONITORINFO");
    MONITORINFO bad = { 12 };
    CHECK(!GetMonitorInfoW(m, &bad), "GetMonitorInfo of a wrong size");
    POINT away = { -100000, -100000 };
    CHECK(MonitorFromPoint(away, MONITOR_DEFAULTTONULL) == NULL && MonitorFromPoint(away, MONITOR_DEFAULTTONEAREST) == m, "MonitorFromPoint");
    RECT r = { 10, 10, 20, 20 };
    CHECK(MonitorFromRect(&r, MONITOR_DEFAULTTONULL) == m, "MonitorFromRect");
    CHECK(EnumDisplayMonitors(NULL, NULL, monitor_proc, 0) && monitors_seen == GetSystemMetrics(SM_CMONITORS), "EnumDisplayMonitors: %d", monitors_seen);
    DISPLAY_DEVICEW dd = { sizeof dd };
    CHECK(EnumDisplayDevicesW(NULL, 0, &dd, 0) && (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE), "EnumDisplayDevices");
    CHECK(!EnumDisplayDevicesW(NULL, monitors_seen, &dd, 0), "EnumDisplayDevices past the last");
}

// The keyboard's characters.
static void test_keyboard(void) {
    CHECK((UINT_PTR)GetKeyboardLayout(0) == 0x04090409, "GetKeyboardLayout");
    BYTE state[256] = { 0 };
    wchar_t c[4] = { 0 };
    CHECK(ToUnicode('A', 30, state, c, 4, 0) == 1 && c[0] == 'a', "ToUnicode: %x", c[0]);
    state[VK_SHIFT] = 0x80;
    CHECK(ToUnicode('1', 2, state, c, 4, 0) == 1 && c[0] == '!', "ToUnicode with shift: %x", c[0]);
    state[VK_SHIFT] = 0;
    state[VK_CONTROL] = 0x80;
    CHECK(ToUnicode('C', 46, state, c, 4, 0) == 1 && c[0] == 3, "ToUnicode with control: %x", c[0]);
    state[VK_CONTROL] = 0;
    WORD w = 0;
    CHECK(ToAscii(VK_OEM_PERIOD, 52, state, &w, 0) == 1 && w == '.', "ToAscii: %x", w);
    CHECK(ToUnicode(VK_F1, 59, state, c, 4, 0) == 0, "ToUnicode of a key without a character");
    CHECK(IsCharAlphaW(L'\x00e9') && !IsCharAlphaW(L'1') && IsCharAlphaNumericW(L'1') && IsCharLowerW(L'a') && !IsCharLowerW(L'A'), "IsChar*W");
    CHECK(IsCharAlphaA('z') && !IsCharAlphaA('#') && IsCharUpperA('Q'), "IsChar*A");
}

// Message boxes, which MAST_ALERT_LOG answers.
static void test_message_boxes(void) {
    MSGBOXPARAMSW p = { sizeof p };
    p.hwndOwner = main_window;
    p.lpszText = L"Indirect text";
    p.lpszCaption = L"Indirect caption";
    p.dwStyle = MB_YESNO | MB_DEFBUTTON2;
    CHECK(MessageBoxIndirectW(&p) == IDNO, "MessageBoxIndirectW");
    MSGBOXPARAMSA pa = { sizeof pa };
    pa.lpszText = "Narrow text";
    pa.dwStyle = MB_OK;
    CHECK(MessageBoxIndirectA(&pa) == IDOK, "MessageBoxIndirectA");
}

// GDI's text facts.
static void test_text(void) {
    HDC dc = GetDC(main_window);
    ABCFLOAT abc;
    CHECK(GetCharABCWidthsFloatW(dc, 'W', 'W', &abc) && abc.abcfB > 1.0f, "GetCharABCWidthsFloatW: %f", abc.abcfB);
    {
        // Source's games place each letter by these: the space before it, its black box and the space after it.
        ABC w; GLYPHMETRICS g; int step; MAT2 same = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
        HFONT big = CreateFontW(-60, 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, ANTIALIASED_QUALITY, 0, L"Arial");
        HGDIOBJ before = SelectObject(dc, big);
        for (const WCHAR *c = L"IATg"; *c; c++) {
            CHECK(GetCharABCWidthsW(dc, *c, *c, &w) && GetCharWidth32W(dc, *c, *c, &step) && w.abcA + (int)w.abcB + w.abcC == step, "%c: %d %u %d, not %d", *c, w.abcA, w.abcB, w.abcC, step);
            CHECK(GetGlyphOutlineW(dc, *c, GGO_METRICS, &g, 0, NULL, &same) != GDI_ERROR && g.gmptGlyphOrigin.x == w.abcA && g.gmBlackBoxX == w.abcB, "%c's box: %ld %u", *c, g.gmptGlyphOrigin.x, g.gmBlackBoxX);
        }
        CHECK(GetCharABCWidthsA(dc, 'I', 'I', &w) && w.abcA > 0 && w.abcC > 0, "I's space: %d %d", w.abcA, w.abcC);
        DWORD n = GetKerningPairsW(dc, 0, NULL);
        KERNINGPAIR *k = calloc(n + 1, sizeof *k);
        int av = 0;
        CHECK(n > 100 && GetKerningPairsW(dc, n, k) == n, "Arial's kerning pairs: %lu", n);
        for (DWORD i = 0; i < n; i++) if (k[i].wFirst == 'A' && k[i].wSecond == 'V') av = k[i].iKernAmount;
        CHECK(av < 0, "A and V: %d", av);
        free(k);
        SelectObject(dc, before);
        DeleteObject(big);
    }
    FLOAT widths[2];
    CHECK(GetCharWidthFloatW(dc, 'i', 'j', widths) && widths[0] > 0.0f, "GetCharWidthFloatW");
    GCP_RESULTSW r = { sizeof r };
    int dx[5], caret[5];
    UINT order[5];
    wchar_t out[6];
    r.lpDx = dx; r.lpCaretPos = caret; r.lpOrder = order; r.lpOutString = out; r.nGlyphs = 5;
    DWORD size = GetCharacterPlacementW(dc, L"Hello", 5, 0, &r, 0);
    SIZE ext;
    GetTextExtentPoint32W(dc, L"Hello", 5, &ext);
    CHECK(LOWORD(size) == ext.cx && HIWORD(size) == ext.cy, "GetCharacterPlacementW: %lx, %ld %ld", size, ext.cx, ext.cy);
    CHECK(r.nGlyphs == 5 && caret[0] == 0 && caret[1] == dx[0] && order[4] == 4 && out[1] == 'e', "GetCharacterPlacementW's results");
    CHARSETINFO cs;
    CHECK(TranslateCharsetInfo((DWORD *)(UINT_PTR)1251, &cs, TCI_SRCCODEPAGE) && cs.ciCharset == RUSSIAN_CHARSET, "TranslateCharsetInfo of a code page");
    CHECK(TranslateCharsetInfo((DWORD *)(UINT_PTR)SHIFTJIS_CHARSET, &cs, TCI_SRCCHARSET) && cs.ciACP == 932 && cs.fs.fsCsb[0] == (1u << 17), "TranslateCharsetInfo of a charset");
    OUTLINETEXTMETRICA otm;
    CHECK(GetOutlineTextMetricsA(dc, sizeof otm, &otm) == sizeof otm && otm.otmTextMetrics.tmHeight > 0, "GetOutlineTextMetricsA");
    ReleaseDC(main_window, dc);
}

// Hashes, by FIPS 180's and RFC 4231's examples.
static void hex_of(const BYTE *b, int n, char *to) { for (int i = 0; i < n; i++) sprintf(to + 2 * i, "%02x", b[i]); }
static void test_hashes(void) {
    BCRYPT_ALG_HANDLE a = NULL;
    CHECK(BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0, "BCryptOpenAlgorithmProvider");
    DWORD length = 0, got = 0;
    CHECK(BCryptGetProperty(a, BCRYPT_HASH_LENGTH, (PUCHAR)&length, 4, &got, 0) == 0 && length == 32 && got == 4, "HashDigestLength");
    DWORD object = 0;
    CHECK(BCryptGetProperty(a, BCRYPT_OBJECT_LENGTH, (PUCHAR)&object, 4, &got, 0) == 0 && object > 0, "ObjectLength");
    BYTE room[256], digest[64];
    char text[129];
    BCRYPT_HASH_HANDLE h = NULL;
    CHECK(BCryptCreateHash(a, &h, room, object, NULL, 0, 0) == 0, "BCryptCreateHash");
    BCryptHashData(h, (PUCHAR)"a", 1, 0);
    BCryptHashData(h, (PUCHAR)"bc", 2, 0);
    CHECK(BCryptFinishHash(h, digest, 32, 0) == 0, "BCryptFinishHash");
    hex_of(digest, 32, text);
    CHECK(strcmp(text, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "SHA-256 of abc: %s", text);
    CHECK(BCryptDestroyHash(h) == 0 && BCryptCloseAlgorithmProvider(a, 0) == 0, "closed");
    CHECK(BCryptOpenAlgorithmProvider(&a, BCRYPT_MD5_ALGORITHM, NULL, 0) == 0 && BCryptHash(a, NULL, 0, (PUCHAR)"abc", 3, digest, 16) == 0, "MD5");
    hex_of(digest, 16, text);
    CHECK(strcmp(text, "900150983cd24fb0d6963f7d28e17f72") == 0, "MD5 of abc: %s", text);
    BCryptCloseAlgorithmProvider(a, 0);
    CHECK(BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG) == 0, "HMAC");
    CHECK(BCryptCreateHash(a, &h, NULL, 0, (PUCHAR)"Jefe", 4, 0) == 0, "an HMAC's hash");
    BCryptHashData(h, (PUCHAR)"what do ya want for nothing?", 28, 0);
    BCryptFinishHash(h, digest, 32, 0);
    hex_of(digest, 32, text);
    CHECK(strcmp(text, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843") == 0, "HMAC-SHA-256: %s", text);
    BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(a, 0);
    CHECK(BCryptOpenAlgorithmProvider(&a, L"NOPE", NULL, 0) == (NTSTATUS)0xC0000225, "an algorithm there isn't");
}

// URLs, the network, text, paths and the rest.
/* An image's section, as Notepad++ maps each plugin to see what it is: the view is the image laid out. */
static void test_image_section(void) {
    wchar_t me[MAX_PATH];
    GetModuleFileNameW(NULL, me, MAX_PATH);
    HANDLE f = CreateFileW(me, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(f != INVALID_HANDLE_VALUE, "opening the program's own file");
    HANDLE m = CreateFileMappingW(f, NULL, SEC_IMAGE | PAGE_READONLY, 0, 0, NULL);
    CHECK(m != NULL, "CreateFileMappingW with SEC_IMAGE: %lu", GetLastError());
    BYTE *v = m ? MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
    CHECK(v != NULL, "a view of the image's section: %lu", GetLastError());
    if (v) {
        IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(v + ((IMAGE_DOS_HEADER *)v)->e_lfanew);
        CHECK(((IMAGE_DOS_HEADER *)v)->e_magic == IMAGE_DOS_SIGNATURE && nt->Signature == IMAGE_NT_SIGNATURE && nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64,
              "the view's headers: %x", nt->FileHeader.Machine);
        /* Text has no pointers that a view somewhere else moves: it is at the same place in both. */
        static const char marker[] = "the marker of the image section test";
        size_t rva = (size_t)((const BYTE *)marker - (const BYTE *)GetModuleHandleW(NULL));
        CHECK(rva < nt->OptionalHeader.SizeOfImage && !memcmp(v + rva, marker, sizeof marker), "the sections at their places: %zx", rva);
        CHECK(v != (BYTE *)GetModuleHandleW(NULL), "the view apart from the program");
        MEMORY_BASIC_INFORMATION mbi;
        CHECK(VirtualQuery(v, &mbi, sizeof mbi) && mbi.Protect == PAGE_READONLY, "the headers can only be read: %lx", mbi.Protect);
        CHECK(UnmapViewOfFile(v), "UnmapViewOfFile of the image's view");
    }
    if (m) CloseHandle(m);
    CloseHandle(f);
    /* A file that isn't an image isn't one's section. */
    wchar_t text[MAX_PATH];
    GetTempPathW(MAX_PATH, text);
    wcscat(text, L"m4-not-image.txt");
    HANDLE t = CreateFileW(text, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD wrote;
    WriteFile(t, "not an image, but long enough to be looked at as one by mistake, if it were", 76, &wrote, NULL);
    SetLastError(0);
    HANDLE bad = CreateFileMappingW(t, NULL, SEC_IMAGE | PAGE_READONLY, 0, 0, NULL);
    CHECK(bad == NULL && GetLastError() == ERROR_BAD_EXE_FORMAT, "SEC_IMAGE of a text file: %lu", GetLastError());
    if (bad) CloseHandle(bad);
    CloseHandle(t);
    DeleteFileW(text);
}
static void test_rest(void) {
    URL_COMPONENTSW u = { sizeof u };
    wchar_t host[64], path[128];
    u.lpszHostName = host; u.dwHostNameLength = 64;
    u.lpszUrlPath = path; u.dwUrlPathLength = 128;
    u.dwSchemeLength = 1; u.dwExtraInfoLength = 1; u.dwUserNameLength = 1; u.dwPasswordLength = 1;
    CHECK(InternetCrackUrlW(L"https://user:pw@example.com:8443/a/b.html?x=1#top", 0, 0, &u), "InternetCrackUrlW");
    CHECK(u.nScheme == INTERNET_SCHEME_HTTPS && u.dwSchemeLength == 5 && SAME(host, L"example.com") && u.nPort == 8443, "the URL's scheme, host and port: %d %ls %d", u.nScheme, host, u.nPort);
    CHECK(SAME(path, L"/a/b.html") && u.dwExtraInfoLength == 8 && u.lpszExtraInfo && u.lpszExtraInfo[0] == '?', "the URL's path and the rest: %ls %lu", path, u.dwExtraInfoLength);
    CHECK(u.dwUserNameLength == 4 && u.dwPasswordLength == 2, "the URL's user: %lu %lu", u.dwUserNameLength, u.dwPasswordLength);
    URL_COMPONENTSW v = { sizeof v };
    v.dwHostNameLength = 1;
    CHECK(InternetCrackUrlW(L"http://example.org/", 0, 0, &v) && v.nPort == 80 && v.dwHostNameLength == 11, "a default port");
    CHECK(!InternetCrackUrlW(L"no scheme", 0, 0, &v), "a URL without a scheme");
    DWORD how = 0;
    CHECK(IsNetworkAlive(&how) && how == NETWORK_ALIVE_LAN, "IsNetworkAlive");
    int tests = IS_TEXT_UNICODE_UNICODE_MASK;
    CHECK(IsTextUnicode(L"Hello, world", 24, &tests), "IsTextUnicode of UTF-16");
    tests = IS_TEXT_UNICODE_UNICODE_MASK;
    CHECK(!IsTextUnicode("Hello, world, this is ANSI", 26, &tests), "IsTextUnicode of ANSI");
    CHECK(PathGetDriveNumberW(L"d:\\x") == 3 && PathGetDriveNumberW(L"\\\\server\\x") == -1, "PathGetDriveNumber");
    CHECK(PathIsNetworkPathW(L"\\\\server\\share") && !PathIsNetworkPathW(L"C:\\x"), "PathIsNetworkPath");
    // msvcrt's command line, which programs read as data.
    HMODULE crt = LoadLibraryW(L"msvcrt.dll");
    char **command = crt ? (char **)GetProcAddress(crt, "_acmdln") : NULL;
    CHECK(command && *command && strcmp(*command, GetCommandLineA()) == 0, "msvcrt's _acmdln: %s", command && *command ? *command : "(none)");
    wchar_t **wide = crt ? (wchar_t **)GetProcAddress(crt, "_wcmdln") : NULL;
    CHECK(wide && *wide && SAME(*wide, GetCommandLineW()), "msvcrt's _wcmdln");
    // The Finder shows a file.
    wchar_t file[MAX_PATH];
    GetTempPathW(MAX_PATH, file);
    wcscat(file, L"shown.txt");
    CloseHandle(CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
    PIDLIST_ABSOLUTE item = ILCreateFromPathW(file);
    CHECK(item && SHOpenFolderAndSelectItems(item, 0, NULL, 0) == S_OK, "SHOpenFolderAndSelectItems");
    PCUITEMID_CHILD items[1] = { (PCUITEMID_CHILD)item };
    CHECK(SHOpenFolderAndSelectItems(item, 1, items, 0) == S_OK, "SHOpenFolderAndSelectItems with an item");
    ILFree(item);
    DeleteFileW(file);
    // Layered windows.
    CHECK(SetLayeredWindowAttributes(main_window, 0, 200, LWA_ALPHA), "SetLayeredWindowAttributes");
    SetLayeredWindowAttributes(main_window, 0, 255, LWA_ALPHA);
    // Old kernel32.
    MEMORYSTATUS ms = { sizeof ms };
    GlobalMemoryStatus(&ms);
    CHECK(ms.dwTotalPhys > 0, "GlobalMemoryStatus");
    DWORD type = 0;
    CHECK(GetProductInfo(10, 0, 0, 0, &type) && type == PRODUCT_PROFESSIONAL, "GetProductInfo: %lx", type);
    char upper[16] = { 0 };
    CHECK(LCMapStringA(LOCALE_USER_DEFAULT, LCMAP_UPPERCASE, "abc", 4, upper, 16) == 4 && strcmp(upper, "ABC") == 0, "LCMapStringA: %s", upper);
    WORD kinds[3];
    CHECK(GetStringTypeExA(LOCALE_USER_DEFAULT, CT_CTYPE1, "a1 ", 3, kinds) && (kinds[0] & C1_ALPHA) && (kinds[1] & C1_DIGIT) && (kinds[2] & C1_SPACE), "GetStringTypeExA");
    wchar_t from[MAX_PATH], to[MAX_PATH];
    GetTempPathW(MAX_PATH, from);
    wcscpy(to, from);
    wcscat(from, L"copy from.txt");
    wcscat(to, L"copy to.txt");
    HANDLE hf = CreateFileW(from, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n;
    WriteFile(hf, "copied", 6, &n, NULL);
    CloseHandle(hf);
    CHECK(CopyFileExW(from, to, NULL, NULL, NULL, 0), "CopyFileExW");
    CHECK(ReplaceFileW(to, from, NULL, 0, NULL, NULL), "ReplaceFileW");
    CHECK(GetFileAttributesW(from) == INVALID_FILE_ATTRIBUTES, "ReplaceFile takes the replacement");
    DeleteFileW(to);
    SetLastError(0);
    CHECK(SHCreateDirectory(NULL, L"C:\\users\\Public\\Mast m4\\a\\b") == 0, "SHCreateDirectory");
    RemoveDirectoryW(L"C:\\users\\Public\\Mast m4\\a\\b");
    RemoveDirectoryW(L"C:\\users\\Public\\Mast m4\\a");
    RemoveDirectoryW(L"C:\\users\\Public\\Mast m4");
}

static LRESULT CALLBACK window_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_KEYDOWN && wp == 'Q') got_q = 1;
    if (m == WM_KEYDOWN && wp == 'W') got_w = 1;
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev; (void)show;
    outside = cmd && wcsstr(cmd, L"outside") != NULL;
    WNDCLASSW c = { 0 };
    c.lpfnWndProc = window_proc;
    c.hInstance = inst;
    c.lpszClassName = L"MastM4Test";
    c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&c);
    // WNDCLASS, not WNDCLASSEX: its fields are at their own places.
    WNDCLASSW back;
    memset(&back, 0x5A, sizeof back);
    CHECK(GetClassInfoW(inst, L"MastM4Test", &back) != 0, "GetClassInfoW");
    CHECK(back.lpfnWndProc == window_proc && back.hInstance == inst && back.hCursor == c.hCursor && back.style == 0, "GetClassInfoW's fields");
    main_window = CreateWindowExW(WS_EX_LAYERED, L"MastM4Test", L"M4", WS_OVERLAPPEDWINDOW, 80, 80, 420, 300, NULL, NULL, inst, NULL);
    ShowWindow(main_window, SW_SHOW);
    UpdateWindow(main_window);
    pump();
    test_drag_and_drop();
    pump();
    if (!outside) {
        test_guids();
        test_hooks();
        test_monitors();
        test_keyboard();
        test_message_boxes();
        test_text();
        test_hashes();
        test_image_section();
        test_rest();
    }
    DestroyWindow(main_window);
    pump();
    printf("m4%s: %d checks, %d failed\n", outside ? " (a drag from another app)" : "", checks, failures);
    fflush(stdout);
    return failures ? 1 : 0;
}
