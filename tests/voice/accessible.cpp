// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window that draws everything itself and tells of it with an IAccessible of its own: a button, a check box and an edit field that
// are numbers in one object, a list that is an object with items in it, and a real button, a window. `hang` never comes back once
// asked, `slow` takes a while, `gone` ends its window as it is asked and `dies` itself. `thread` has
// no object of its own but a button of another thread's in the window, and with `stuck` that thread doesn't answer.
#include <windows.h>
#include <oleauto.h>
#include <stdio.h>
#include <string.h>

// IAccessible, in the order that oleacc's own object has.
struct Accessible : IDispatch {
    virtual HRESULT STDMETHODCALLTYPE get_accParent(IDispatch **) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accChildCount(long *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accChild(VARIANT, IDispatch **) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accName(VARIANT, BSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accValue(VARIANT, BSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT, BSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accRole(VARIANT, VARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accState(VARIANT, VARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accHelp(VARIANT, BSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accHelpTopic(BSTR *, VARIANT, long *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accKeyboardShortcut(VARIANT, BSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accFocus(VARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accSelection(VARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_accDefaultAction(VARIANT, BSTR *) = 0;
    virtual HRESULT STDMETHODCALLTYPE accSelect(long, VARIANT) = 0;
    virtual HRESULT STDMETHODCALLTYPE accLocation(long *, long *, long *, long *, VARIANT) = 0;
    virtual HRESULT STDMETHODCALLTYPE accNavigate(long, VARIANT, VARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE accHitTest(long, long, VARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_accName(VARIANT, BSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_accValue(VARIANT, BSTR) = 0;
};
static const GUID ACC = { 0x618736E0, 0x3C3D, 0x11CF, { 0x81, 0x0C, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 } };
typedef LRESULT(WINAPI *Give)(REFIID, WPARAM, IUnknown *);
typedef HRESULT(WINAPI *FromWindow)(HWND, DWORD, REFIID, void **);
typedef void(WINAPI *Notify)(DWORD, HWND, LONG, LONG);
static Give give;
static FromWindow from_window;
static HWND top, real;
static const char *how = "";
static int checked = 1, picked = 2, focused = 1, alive;
static bool other;
static wchar_t city[100] = L"Rome";

static HRESULT text(const wchar_t *t, BSTR *to) { *to = t ? SysAllocString(t) : NULL; return t ? S_OK : S_FALSE; }
static HRESULT number(long n, VARIANT *to) { to->vt = VT_I4; to->lVal = n; return S_OK; }

struct Part : Accessible {
    long refs = 1;
    int list;   // the list, else the window's client area
    Part(int l) : list(l) { alive++; }
    virtual ~Part() { alive--; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **to) override {
        if (id == IID_IUnknown || id == IID_IDispatch || id == ACC) { *to = this; AddRef(); return S_OK; }
        *to = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { long n = --refs; if (!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT *n) override { *n = 0; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo **) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR *, UINT, LCID, DISPID *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS *, VARIANT *, EXCEPINFO *, UINT *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE get_accParent(IDispatch **p) override { *p = NULL; return S_FALSE; }
    HRESULT STDMETHODCALLTYPE get_accChildCount(long *n) override { *n = list ? 3 : 5; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_accChild(VARIANT v, IDispatch **p) override {
        *p = NULL;
        if (list || v.vt != VT_I4) return S_FALSE;
        if (v.lVal == 4) { *p = new Part(1); return S_OK; }
        if (v.lVal == 5) return from_window(real, 0, ACC, (void **)p);
        return S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE get_accName(VARIANT v, BSTR *to) override {
        static const wchar_t *mine[] = { L"Canvas", L"Go", L"Sound", L"City" }, *items[] = { L"Players", L"Ada", L"Grace", L"Edsger" };
        if (v.lVal > 3) return E_INVALIDARG;
        return text(list ? items[v.lVal] : mine[v.lVal], to);
    }
    HRESULT STDMETHODCALLTYPE get_accValue(VARIANT v, BSTR *to) override { return text(!list && v.lVal == 3 ? city : NULL, to); }
    HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT v, BSTR *to) override { return text(!list && v.lVal == 1 ? L"Starts the game" : NULL, to); }
    HRESULT STDMETHODCALLTYPE get_accRole(VARIANT v, VARIANT *to) override {
        static const int mine[] = { 10, 43, 44, 42 };
        return number(list ? v.lVal ? 34 : 33 : mine[v.lVal & 3], to);
    }
    HRESULT STDMETHODCALLTYPE get_accState(VARIANT v, VARIANT *to) override {
        long s = 0x100000;
        if (list) s = v.lVal ? 0x300000 | (v.lVal == picked ? 2 : 0) : 0x100000;
        else if (v.lVal == 2) s |= checked ? 0x10 : 0;
        return number(s, to);
    }
    HRESULT STDMETHODCALLTYPE get_accHelp(VARIANT, BSTR *to) override { return text(NULL, to); }
    HRESULT STDMETHODCALLTYPE get_accHelpTopic(BSTR *, VARIANT, long *) override { return S_FALSE; }
    HRESULT STDMETHODCALLTYPE get_accKeyboardShortcut(VARIANT, BSTR *to) override { return text(NULL, to); }
    HRESULT STDMETHODCALLTYPE get_accFocus(VARIANT *to) override { if (list || !focused) { to->vt = VT_EMPTY; return S_FALSE; } return number(focused, to); }
    HRESULT STDMETHODCALLTYPE get_accSelection(VARIANT *to) override { if (list) return number(picked, to); to->vt = VT_EMPTY; return S_FALSE; }
    HRESULT STDMETHODCALLTYPE get_accDefaultAction(VARIANT v, BSTR *to) override { return text(!list && v.lVal == 1 ? L"Press" : !list && v.lVal == 2 ? L"Toggle" : NULL, to); }
    HRESULT STDMETHODCALLTYPE accSelect(long flags, VARIANT v) override;
    HRESULT STDMETHODCALLTYPE accLocation(long *x, long *y, long *w, long *h, VARIANT v) override {
        POINT p = { 10, 10 };
        ClientToScreen(top, &p);
        *x = p.x; *y = p.y; *w = 80; *h = 20;
        if (!list && !v.lVal) { *w = 260; *h = 160; }
        else if (!list) *y += 30 * (v.lVal - 1);
        else { *x += 100; *y += 20 * v.lVal; *h = v.lVal ? 20 : 80; }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE accNavigate(long, VARIANT, VARIANT *) override { return S_FALSE; }
    HRESULT STDMETHODCALLTYPE accHitTest(long, long, VARIANT *) override { return S_FALSE; }
    HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT v) override;
    HRESULT STDMETHODCALLTYPE put_accName(VARIANT, BSTR) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE put_accValue(VARIANT v, BSTR t) override;
};
static void say(const char *what, long n) { printf("%s %ld\n", what, n); fflush(stdout); }
HRESULT Part::accSelect(long flags, VARIANT v) {
    say(flags & 2 ? "select" : "focus", v.lVal);
    if (flags & 2) picked = v.lVal; else focused = v.lVal;
    NotifyWinEvent(flags & 2 ? 0x8006 : 0x8005, top, OBJID_CLIENT, v.lVal);
    return S_OK;
}
HRESULT Part::accDoDefaultAction(VARIANT v) {
    say("does", v.lVal);
    if (v.lVal == 2) { checked = !checked; NotifyWinEvent(0x800A, top, OBJID_CLIENT, 2); }
    return v.lVal == 1 || v.lVal == 2 ? S_OK : E_INVALIDARG;
}
HRESULT Part::put_accValue(VARIANT v, BSTR t) {
    printf("value %ld %ls\n", v.lVal, t); fflush(stdout);
    lstrcpynW(city, t, 100);
    NotifyWinEvent(0x800E, top, OBJID_CLIENT, 3);
    return S_OK;
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETOBJECT && (DWORD)l == (DWORD)OBJID_CLIENT) {
        if (!strcmp(how, "hang")) { say("hangs", 0); Sleep(4000); say("back", 0); }
        if (!strcmp(how, "slow")) Sleep(700);
        if (!strcmp(how, "dies")) { say("dies", 0); ExitProcess(7); }
        if (other) return DefWindowProcW(h, m, w, l);
        if (!strcmp(how, "gone")) { say("goes", 0); DestroyWindow(h); return 0; }
        Part *p = new Part(0);
        LRESULT r = give(ACC, w, p);
        p->Release();
        return r;
    }
    if (m == WM_COMMAND) say("command", LOWORD(w));
    if (m == WM_DESTROY && strcmp(how, "gone")) PostQuitMessage(0);
    return DefWindowProcW(h, m, w, l);
}
static DWORD WINAPI elsewhere(void *ready) {
    HWND h = CreateWindowExW(0, L"BUTTON", L"&Elsewhere", WS_CHILD | WS_VISIBLE, 100, 110, 80, 24, top, (HMENU)8, NULL, NULL);
    SetEvent((HANDLE)ready);
    if (!strcmp(how, "stuck")) Sleep(3000);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return h != NULL;
}
int main(int n, char **a) {
    if (n > 1) how = a[1];
    other = !strcmp(how, "thread") || !strcmp(how, "stuck");
    HMODULE acc = LoadLibraryA("oleacc.dll");
    give = (Give)(void *)GetProcAddress(acc, "LresultFromObject");
    from_window = (FromWindow)(void *)GetProcAddress(acc, "AccessibleObjectFromWindow");
    CoInitialize(NULL);
    WNDCLASSW c = {};
    c.lpfnWndProc = proc; c.lpszClassName = L"VoiceAccessible"; c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    RegisterClassW(&c);
    top = CreateWindowExW(0, L"VoiceAccessible", L"Voice accessible", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 80, 80, 300, 220, NULL, NULL, NULL, NULL);
    real = CreateWindowExW(0, L"BUTTON", L"&Real", WS_CHILD | WS_VISIBLE, 10, 110, 80, 24, top, (HMENU)7, NULL, NULL);
    ShowWindow(top, SW_SHOW);
    if (other) { HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL); CreateThread(NULL, 0, elsewhere, ready, 0, NULL); while (MsgWaitForMultipleObjects(1, &ready, FALSE, INFINITE, QS_ALLINPUT) == 1) { MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); } }
    SetFocus(top);
    SetTimer(NULL, 0, !strcmp(how, "gone") ? 3000 : 30000, NULL);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) { if (m.message == WM_TIMER && !m.hwnd) break; DispatchMessageW(&m); }
    // What was asked for was let go of.
    printf("left %d\n", alive);
    return 0;
}
