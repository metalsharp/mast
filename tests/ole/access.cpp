// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/access.cpp: Active Accessibility: the standard objects of windows and controls, objects of the program's
// through WM_GETOBJECT, and the functions that go over a tree.
#include "check.h"
#include <oleacc.h>

static VARIANT id(long n) { VARIANT v; VariantInit(&v); v.vt = VT_I4; v.lVal = n; return v; }
static std::wstring take(BSTR b) { std::wstring s = b ? b : L"(null)"; SysFreeString(b); return s; }
static std::wstring name(IAccessible *a, long n = 0) { BSTR b = NULL; a->get_accName(id(n), &b); return take(b); }
static std::wstring value(IAccessible *a) { BSTR b = NULL; a->get_accValue(id(0), &b); return take(b); }
static std::wstring action(IAccessible *a) { BSTR b = NULL; a->get_accDefaultAction(id(0), &b); return take(b); }
static std::wstring shortcut(IAccessible *a) { BSTR b = NULL; a->get_accKeyboardShortcut(id(0), &b); return take(b); }
static long role(IAccessible *a, long n = 0) { VARIANT v; VariantInit(&v); HRESULT r = a->get_accRole(id(n), &v); return r == S_OK && v.vt == VT_I4 ? v.lVal : -1; }
static long state(IAccessible *a, long n = 0) { VARIANT v; VariantInit(&v); HRESULT r = a->get_accState(id(n), &v); return r == S_OK && v.vt == VT_I4 ? v.lVal : -1; }
static IAccessible *of(HWND w, DWORD which) { IAccessible *a = NULL; OK(AccessibleObjectFromWindow(w, which, IID_IAccessible, (void **)&a)); return a; }

static IAccessible *mine;      // what the window's procedure gives for its client area
static int asked;
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_GETOBJECT && (DWORD)lp == (DWORD)OBJID_CLIENT) { asked++; if (mine) return LresultFromObject(IID_IAccessible, wp, mine); }
    if (m == WM_GETOBJECT && (DWORD)lp == (DWORD)OBJID_NATIVEOM && mine) return LresultFromObject(IID_IUnknown, wp, mine);
    return DefWindowProcW(w, m, wp, lp);
}
static HWND top, button, check, edit, secret, bar;
static void make() {
    if (top) return;
    WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandle(NULL); c.lpszClassName = L"access";
    RegisterClassW(&c);
    HMENU menu = CreateMenu(); AppendMenuW(menu, MF_STRING, 1, L"&File"); AppendMenuW(menu, MF_STRING, 2, L"&Edit\tF2");
    top = CreateWindowW(L"access", L"A & B", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 60, 400, 300, NULL, menu, c.hInstance, NULL);
    button = CreateWindowW(L"BUTTON", L"&Go && stop", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 10, 10, 80, 24, top, (HMENU)10, c.hInstance, NULL);
    check = CreateWindowW(L"BUTTON", L"C&heck", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 10, 40, 80, 24, top, (HMENU)11, c.hInstance, NULL);
    CreateWindowW(L"STATIC", L"&Name:", WS_CHILD | WS_VISIBLE, 10, 70, 80, 20, top, (HMENU)12, c.hInstance, NULL);
    edit = CreateWindowW(L"EDIT", L"some text", WS_CHILD | WS_VISIBLE, 100, 70, 80, 20, top, (HMENU)13, c.hInstance, NULL);
    secret = CreateWindowW(L"EDIT", L"hidden", WS_CHILD | ES_PASSWORD, 100, 100, 80, 20, top, (HMENU)14, c.hInstance, NULL);
    bar = CreateWindowW(L"BUTTON", L"off", WS_CHILD | WS_VISIBLE | WS_DISABLED, 100, 130, 80, 20, top, (HMENU)15, c.hInstance, NULL);
}

static void texts() {
    wchar_t w[64]; char a[64];
    CHECK(GetRoleTextW(ROLE_SYSTEM_PUSHBUTTON, w, 64) == 11); TEXT_IS(w, L"push button");
    CHECK(GetRoleTextW(ROLE_SYSTEM_PUSHBUTTON, NULL, 0) == 11);
    CHECK(GetRoleTextA(ROLE_SYSTEM_TITLEBAR, a, 6) == 5 && !strcmp(a, "title"));
    CHECK(GetRoleTextW(ROLE_SYSTEM_OUTLINEBUTTON, w, 64) != 0); TEXT_IS(w, L"outline button");
    CHECK(GetRoleTextW(ROLE_SYSTEM_CLOCK, w, 64) != 0); TEXT_IS(w, L"clock");
    CHECK(GetRoleTextW(ROLE_SYSTEM_TABLE, w, 64) != 0); TEXT_IS(w, L"table");
    CHECK(GetRoleTextW(ROLE_SYSTEM_ALERT, w, 64) != 0); TEXT_IS(w, L"alert");
    CHECK(GetRoleTextW(ROLE_SYSTEM_SPINBUTTON, w, 64) != 0); TEXT_IS(w, L"spin box");
    CHECK(GetRoleTextW(1000, w, 64) == 0);
    CHECK(GetStateTextW(STATE_SYSTEM_FOCUSABLE, w, 64) == 9); TEXT_IS(w, L"focusable");
    CHECK(GetStateTextW(STATE_SYSTEM_HASPOPUP, w, 64) != 0); TEXT_IS(w, L"has popup");
    CHECK(GetStateTextA(0, a, 64) == 6 && !strcmp(a, "normal"));
}

static void windows() {
    make();
    IAccessible *a = of(top, OBJID_WINDOW);
    if (!a) return;
    IS(role(a), ROLE_SYSTEM_WINDOW);
    TEXT_IS(name(a).c_str(), L"A & B");
    long n = 0; IS(a->get_accChildCount(&n), S_OK); IS(n, 7);
    IS(role(a, 2), ROLE_SYSTEM_TITLEBAR); IS(role(a, 3), ROLE_SYSTEM_MENUBAR); IS(role(a, 4), ROLE_SYSTEM_CLIENT);
    IS(role(a, 8), -1);
    TEXT_IS(name(a, 1).c_str(), L"System"); TEXT_IS(name(a, 3).c_str(), L"Application");
    CHECK(state(a) & STATE_SYSTEM_SIZEABLE); CHECK(state(a) & STATE_SYSTEM_MOVEABLE); CHECK(!(state(a) & STATE_SYSTEM_INVISIBLE));
    CHECK(state(a, 5) & STATE_SYSTEM_INVISIBLE);
    long x, y, w, h; RECT r; GetWindowRect(top, &r);
    IS(a->accLocation(&x, &y, &w, &h, id(0)), S_OK);
    IS(x, r.left); IS(y, r.top); IS(w, r.right - r.left); IS(h, r.bottom - r.top);
    HWND back = NULL; OK(WindowFromAccessibleObject(a, &back)); CHECK(back == top);
    IDispatch *up = NULL; IS(a->get_accParent(&up), S_OK);
    if (up) { IAccessible *p; OK(up->QueryInterface(IID_IAccessible, (void **)&p)); TEXT_IS(name(p).c_str(), L"Desktop"); IS(role(p), ROLE_SYSTEM_CLIENT); p->Release(); up->Release(); }
    VARIANT v; VariantInit(&v); v.vt = VT_BSTR; BSTR b;
    IS(a->get_accName(v, &b), E_INVALIDARG);
    IUnknown *u; OK(a->QueryInterface(IID_IDispatch, (void **)&u)); u->Release();
    IS(a->QueryInterface(IID_IStream, (void **)&u), E_NOINTERFACE);
    IS(a->Release(), 0);

    a = of(top, OBJID_MENU); IS(role(a), ROLE_SYSTEM_MENUBAR); IS(a->get_accChildCount(&n), S_OK); IS(n, 2);
    TEXT_IS(name(a, 1).c_str(), L"File"); TEXT_IS(name(a, 2).c_str(), L"Edit"); IS(role(a, 1), ROLE_SYSTEM_MENUITEM); a->Release();
    a = of(top, OBJID_TITLEBAR); TEXT_IS(value(a).c_str(), L"A & B"); TEXT_IS(name(a, 5).c_str(), L"Close");
    IS(role(a, 5), ROLE_SYSTEM_PUSHBUTTON); CHECK(!(state(a, 5) & STATE_SYSTEM_INVISIBLE)); CHECK(state(a, 1) & STATE_SYSTEM_INVISIBLE); a->Release();
    OK(AccessibleObjectFromWindow(NULL, OBJID_CURSOR, IID_IAccessible, (void **)&a)); IS(role(a), ROLE_SYSTEM_CURSOR); a->Release();
    IS(AccessibleObjectFromWindow((HWND)0x7654, OBJID_WINDOW, IID_IAccessible, (void **)&a), E_INVALIDARG); CHECK(!a);
    CHECK(FAILED(AccessibleObjectFromWindow(top, OBJID_NATIVEOM, IID_IDispatch, (void **)&a)));
}

static void controls() {
    make();
    IAccessible *a = of(button, OBJID_CLIENT);
    IS(role(a), ROLE_SYSTEM_PUSHBUTTON); TEXT_IS(name(a).c_str(), L"Go & stop"); TEXT_IS(shortcut(a).c_str(), L"Alt+g");
    TEXT_IS(action(a).c_str(), L"Press"); CHECK(state(a) & STATE_SYSTEM_DEFAULT); CHECK(state(a) & STATE_SYSTEM_FOCUSABLE); a->Release();
    a = of(check, OBJID_CLIENT);
    IS(role(a), ROLE_SYSTEM_CHECKBUTTON); TEXT_IS(action(a).c_str(), L"Check"); CHECK(!(state(a) & STATE_SYSTEM_CHECKED));
    IS(a->accDoDefaultAction(id(0)), S_OK);
    MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    CHECK(state(a) & STATE_SYSTEM_CHECKED); TEXT_IS(action(a).c_str(), L"UnCheck"); a->Release();
    a = of(edit, OBJID_CLIENT);
    IS(role(a), ROLE_SYSTEM_TEXT); TEXT_IS(name(a).c_str(), L"Name:"); TEXT_IS(value(a).c_str(), L"some text"); TEXT_IS(shortcut(a).c_str(), L"Alt+n");
    BSTR b = SysAllocString(L"other"); IS(a->put_accValue(id(0), b), S_OK); SysFreeString(b); TEXT_IS(value(a).c_str(), L"other");
    IS(a->accSelect(SELFLAG_TAKEFOCUS, id(0)), S_OK); CHECK(GetFocus() == edit); CHECK(state(a) & STATE_SYSTEM_FOCUSED);
    IS(a->accSelect(SELFLAG_ADDSELECTION | SELFLAG_REMOVESELECTION, id(0)), E_INVALIDARG);
    IDispatch *up = NULL; IS(a->get_accParent(&up), S_OK);
    if (up) { IAccessible *p; OK(up->QueryInterface(IID_IAccessible, (void **)&p)); IS(role(p), ROLE_SYSTEM_WINDOW); TEXT_IS(name(p).c_str(), L"Name:"); p->Release(); up->Release(); }
    a->Release();
    a = of(secret, OBJID_CLIENT); IS(a->get_accValue(id(0), &b), E_ACCESSDENIED); CHECK(state(a) & STATE_SYSTEM_PROTECTED); CHECK(state(a) & STATE_SYSTEM_INVISIBLE); a->Release();
    a = of(bar, OBJID_CLIENT); CHECK(state(a) & STATE_SYSTEM_UNAVAILABLE); a->Release();
}

static void tree() {
    make();
    IAccessible *a = of(top, OBJID_CLIENT);
    long n = 0, got = 0; IS(a->get_accChildCount(&n), S_OK); IS(n, 6);
    VARIANT v[8];
    IS(AccessibleChildren(a, 0, 8, v, &got), S_FALSE); IS(got, 6);
    std::wstring all;
    for (long i = 0; i < got; i++) {
        IS(v[i].vt, VT_DISPATCH);
        IAccessible *c; OK(v[i].pdispVal->QueryInterface(IID_IAccessible, (void **)&c)); all += name(c) + L"|"; IS(role(c), ROLE_SYSTEM_WINDOW); c->Release(); VariantClear(&v[i]);
    }
    CHECK(all.find(L"Go & stop|") != std::wstring::npos);
    IS(AccessibleChildren(a, 4, 2, v, &got), S_OK); IS(got, 2); VariantClear(v); VariantClear(v + 1);
    IS(AccessibleChildren(NULL, 0, 2, v, &got), E_INVALIDARG);
    VariantInit(v); IS(a->accNavigate(NAVDIR_FIRSTCHILD, id(0), v), S_OK); IS(v->vt, VT_DISPATCH); VariantClear(v);
    IS(a->accNavigate(NAVDIR_NEXT, id(6), v), S_FALSE); IS(v->vt, VT_EMPTY);
    IEnumVARIANT *e; OK(a->QueryInterface(IID_IEnumVARIANT, (void **)&e));
    ULONG k = 0; IS(e->Skip(5), S_OK); IS(e->Next(2, v, &k), S_FALSE); IS(k, 1); VariantClear(v); IS(e->Skip(1), S_FALSE); e->Release();
    POINT p = { 20, 20 }; ClientToScreen(top, &p);
    IS(a->accHitTest(p.x, p.y, v), S_OK); IS(v->vt, VT_DISPATCH); VariantClear(v);
    IS(a->accHitTest(-5000, p.y, v), S_FALSE); IS(v->vt, VT_EMPTY);
    IAccessible *at = NULL; IS(AccessibleObjectFromPoint(p, &at, v), S_OK);
    if (at) { IS(role(at), ROLE_SYSTEM_PUSHBUTTON); IS(v->vt, VT_I4); IS(v->lVal, 0); at->Release(); }
    // By name, as scripts do.
    LPOLESTR text = (LPOLESTR)L"accName"; DISPID d = 0; OK(a->GetIDsOfNames(IID_NULL, &text, 1, 0, &d)); IS(d, DISPID_ACC_NAME);
    DISPPARAMS none = {}; OK(a->Invoke(d, IID_NULL, 0, DISPATCH_PROPERTYGET, &none, v, NULL, NULL)); IS(v->vt, VT_BSTR); TEXT_IS(v->bstrVal, L"A & B"); VariantClear(v);
    OK(a->Invoke(DISPID_ACC_ROLE, IID_NULL, 0, DISPATCH_PROPERTYGET, &none, v, NULL, NULL)); IS(v->lVal, ROLE_SYSTEM_CLIENT);
    a->Release();
}

// The program's own object: the standard one's with another name, and children that are only numbers.
struct Own : IAccessible {
    LONG count = 1; IAccessible *std = NULL;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override {
        *to = NULL; if (iid != IID_IUnknown && iid != IID_IDispatch && iid != IID_IAccessible) return E_NOINTERFACE;
        *to = this; AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++count; }
    STDMETHODIMP_(ULONG) Release() override { return --count; }
    STDMETHODIMP GetTypeInfoCount(UINT *) override { return E_NOTIMPL; }
    STDMETHODIMP GetTypeInfo(UINT, LCID, ITypeInfo **) override { return E_NOTIMPL; }
    STDMETHODIMP GetIDsOfNames(REFIID, LPOLESTR *, UINT, LCID, DISPID *) override { return E_NOTIMPL; }
    STDMETHODIMP Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS *, VARIANT *, EXCEPINFO *, UINT *) override { return E_NOTIMPL; }
    STDMETHODIMP get_accParent(IDispatch **p) override { return std->get_accParent(p); }
    STDMETHODIMP get_accChildCount(long *n) override { *n = 3; return S_OK; }
    STDMETHODIMP get_accChild(VARIANT v, IDispatch **p) override { *p = NULL; if (v.vt != VT_I4) return E_INVALIDARG; if (v.lVal != 2) return S_FALSE; *p = this; AddRef(); return S_OK; }
    STDMETHODIMP get_accName(VARIANT, BSTR *b) override { *b = SysAllocString(L"my own"); return S_OK; }
    STDMETHODIMP get_accValue(VARIANT, BSTR *) override { return S_FALSE; }
    STDMETHODIMP get_accDescription(VARIANT, BSTR *) override { return S_FALSE; }
    STDMETHODIMP get_accRole(VARIANT, VARIANT *v) override { *v = id(ROLE_SYSTEM_DOCUMENT); return S_OK; }
    STDMETHODIMP get_accState(VARIANT, VARIANT *v) override { *v = id(0); return S_OK; }
    STDMETHODIMP get_accHelp(VARIANT, BSTR *) override { return S_FALSE; }
    STDMETHODIMP get_accHelpTopic(BSTR *, VARIANT, long *) override { return S_FALSE; }
    STDMETHODIMP get_accKeyboardShortcut(VARIANT, BSTR *) override { return S_FALSE; }
    STDMETHODIMP get_accFocus(VARIANT *) override { return S_FALSE; }
    STDMETHODIMP get_accSelection(VARIANT *) override { return S_FALSE; }
    STDMETHODIMP get_accDefaultAction(VARIANT, BSTR *) override { return S_FALSE; }
    STDMETHODIMP accSelect(long, VARIANT) override { return S_FALSE; }
    STDMETHODIMP accLocation(long *, long *, long *, long *, VARIANT) override { return S_FALSE; }
    STDMETHODIMP accNavigate(long, VARIANT, VARIANT *) override { return S_FALSE; }
    STDMETHODIMP accHitTest(long, long, VARIANT *) override { return S_FALSE; }
    STDMETHODIMP accDoDefaultAction(VARIANT) override { return S_FALSE; }
    STDMETHODIMP put_accName(VARIANT, BSTR) override { return E_NOTIMPL; }
    STDMETHODIMP put_accValue(VARIANT, BSTR) override { return E_NOTIMPL; }
};
static void own() {
    make();
    Own o;
    OK(CreateStdAccessibleObject(top, OBJID_CLIENT, IID_IAccessible, (void **)&o.std));
    mine = &o; asked = 0;
    IAccessible *a = of(top, OBJID_CLIENT); IS(asked, 1); CHECK(a == &o); IS(o.count, 2); TEXT_IS(name(a).c_str(), L"my own");
    HWND w = NULL; OK(WindowFromAccessibleObject(a, &w)); CHECK(w == top); IS(o.count, 2);
    VARIANT v[3]; long got = 0; IS(AccessibleChildren(a, 0, 3, v, &got), S_OK); IS(got, 3);
    IS(v[0].vt, VT_I4); IS(v[0].lVal, 1); IS(v[1].vt, VT_DISPATCH); IS(v[2].lVal, 3); VariantClear(&v[1]); IS(o.count, 2);
    a->Release();
    IUnknown *u = NULL; OK(AccessibleObjectFromWindow(top, OBJID_NATIVEOM, IID_IUnknown, (void **)&u)); CHECK(u == &o); if (u) u->Release();
    LRESULT r = LresultFromObject(IID_IAccessible, 0, &o); CHECK(r > 0 && r <= 0x7FFFFFFF); IS(o.count, 2);
    OK(ObjectFromLresult(r, IID_IAccessible, 0, (void **)&a)); IS(o.count, 2); a->Release();
    IS(ObjectFromLresult(r, IID_IAccessible, 0, (void **)&a), E_INVALIDARG);
    IS(LresultFromObject(IID_IStream, 0, &o), E_NOINTERFACE); IS(o.count, 1);
    mine = NULL; o.std->Release(); IS(o.count, 1);
    // An object outlives its window, and says so.
    HWND gone = CreateWindowW(L"STATIC", L"x", WS_CHILD, 0, 0, 1, 1, top, NULL, NULL, NULL);
    a = of(gone, OBJID_CLIENT); DestroyWindow(gone);
    BSTR b; CHECK(FAILED(a->get_accName(id(0), &b))); a->Release();
}

static const Test tests[] = { { "texts", texts }, { "windows", windows }, { "controls", controls }, { "tree", tree }, { "own", own } };
MAIN(tests)
