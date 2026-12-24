// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A window that draws everything itself and tells of it with providers of UI Automation: a button, a check box, a slider, an edit field
// with a selection, a list, a tree and a label. The interfaces' methods are declared here, as the documentation has them.
#include <windows.h>
#include <oleauto.h>
#include <stdio.h>
#include <string>
#include <vector>

#define STD virtual HRESULT STDMETHODCALLTYPE
struct Simple : IUnknown { STD get_ProviderOptions(int *) = 0; STD GetPatternProvider(int, IUnknown **) = 0; STD GetPropertyValue(int, VARIANT *) = 0; STD get_HostRawElementProvider(Simple **) = 0; };
struct Box { double left, top, width, height; };
struct Root;
struct Fragment : IUnknown {
    STD Navigate(int, Fragment **) = 0; STD GetRuntimeId(SAFEARRAY **) = 0; STD get_BoundingRectangle(Box *) = 0;
    STD GetEmbeddedFragmentRoots(SAFEARRAY **) = 0; STD SetFocus() = 0; STD get_FragmentRoot(Root **) = 0;
};
struct Root : IUnknown { STD ElementProviderFromPoint(double, double, Fragment **) = 0; STD GetFocus(Fragment **) = 0; };
struct InvokeP : IUnknown { STD Invoke() = 0; };
struct ToggleP : IUnknown { STD Toggle() = 0; STD get_ToggleState(int *) = 0; };
struct ValueP : IUnknown { STD SetValue(LPCWSTR) = 0; STD get_Value(BSTR *) = 0; STD get_IsReadOnly(BOOL *) = 0; };
struct RangeP : IUnknown {
    STD SetValue(double) = 0; STD get_Value(double *) = 0; STD get_IsReadOnly(BOOL *) = 0; STD get_Maximum(double *) = 0; STD get_Minimum(double *) = 0;
    STD get_LargeChange(double *) = 0; STD get_SmallChange(double *) = 0;
};
struct ItemP : IUnknown { STD Select() = 0; STD AddToSelection() = 0; STD RemoveFromSelection() = 0; STD get_IsSelected(BOOL *) = 0; STD get_SelectionContainer(Simple **) = 0; };
struct ExpandP : IUnknown { STD Expand() = 0; STD Collapse() = 0; STD get_ExpandCollapseState(int *) = 0; };
struct RangeT;
struct TextP : IUnknown {
    STD GetSelection(SAFEARRAY **) = 0; STD GetVisibleRanges(SAFEARRAY **) = 0; STD RangeFromChild(Simple *, RangeT **) = 0; STD RangeFromPoint(double, double, RangeT **) = 0;
    STD get_DocumentRange(RangeT **) = 0; STD get_SupportedTextSelection(int *) = 0;
};
struct RangeT : IUnknown {
    STD Clone(RangeT **) = 0; STD Compare(RangeT *, BOOL *) = 0; STD CompareEndpoints(int, RangeT *, int, int *) = 0; STD ExpandToEnclosingUnit(int) = 0;
    STD FindAttribute(int, VARIANT, BOOL, RangeT **) = 0; STD FindText(BSTR, BOOL, BOOL, RangeT **) = 0; STD GetAttributeValue(int, VARIANT *) = 0;
    STD GetBoundingRectangles(SAFEARRAY **) = 0; STD GetEnclosingElement(Simple **) = 0; STD GetText(int, BSTR *) = 0; STD Move(int, int, int *) = 0;
    STD MoveEndpointByUnit(int, int, int, int *) = 0; STD MoveEndpointByRange(int, RangeT *, int) = 0; STD Select() = 0; STD AddToSelection() = 0;
    STD RemoveFromSelection() = 0; STD ScrollIntoView(BOOL) = 0; STD GetChildren(SAFEARRAY **) = 0;
};
static GUID id_of(const wchar_t *t) { GUID g; CLSIDFromString(t, &g); return g; }
static const GUID SIMPLE = id_of(L"{d6dd68d1-86fd-4332-8666-9abedea2d24c}"), FRAGMENT = id_of(L"{f7063da8-8359-439c-9297-bbc5299a7d87}"),
    ROOT = id_of(L"{620ce2a5-ab8f-40a9-86cb-de3c75599b58}"), INVOKE = id_of(L"{54fcb24b-e18e-47a2-b4d3-eccbe77599a2}"), TOGGLE = id_of(L"{56d00bd0-c4f4-433c-a836-1a52a57e0892}"),
    VALUE = id_of(L"{c7935180-6fb3-4201-b174-7df73adbf64a}"), RANGE = id_of(L"{36dc7aef-33e6-4691-afe1-2be7274b3d33}"), ITEM = id_of(L"{2acad808-b2d4-452d-a407-91ff1ad167b2}"),
    EXPAND = id_of(L"{d847d3a5-cab0-4a98-8c32-ecb45c59ad24}"), TEXT_ID = id_of(L"{3589c92c-63f3-4367-99bb-ada653b77cf2}"), RANGE_T = id_of(L"{5347ad7b-c355-46f8-aff5-909033582f63}");

static HRESULT(WINAPI *host_of)(HWND, Simple **);
static LRESULT(WINAPI *give)(HWND, WPARAM, LPARAM, Simple *);
static HRESULT(WINAPI *raise)(Simple *, int);
static HRESULT(WINAPI *raise_property)(Simple *, int, VARIANT, VARIANT);
static HRESULT(WINAPI *notice)(Simple *, int, int, BSTR, BSTR);
static BOOL(WINAPI *listening)(void);
static HWND top;
static int alive;
static void say(const char *what, const wchar_t *more) { printf("%s %ls\n", what, more); fflush(stdout); }

// The program's own elements: what they are, never freed. A provider is made of one as it is asked for.
struct Thing {
    int type; std::wstring name; double x, y, w, h; Thing *up; std::vector<Thing *> in;
    bool on = false, open = true, enabled = true, picked = false; double number = 0; std::wstring value; int from = 0, count = 0; int id = 0;
};
static std::vector<Thing *> things;
static Thing *focus;
static Thing *add(Thing *up, int type, const wchar_t *name, double x, double y, double w, double h) {
    Thing *t = new Thing{ type, name, x, y, w, h, up };
    t->id = (int)things.size() + 100;
    if (up) up->in.push_back(t);
    things.push_back(t);
    return t;
}
template <class I> struct Counted : I { long refs = 1; Counted() { alive++; } virtual ~Counted() { alive--; } ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; } ULONG STDMETHODCALLTYPE Release() override { long n = --refs; if (!n) delete this; return n; } };
#define ASKED(iid) HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **to) override { if (id == IID_IUnknown || id == iid) { *to = this; this->AddRef(); return S_OK; } *to = NULL; return E_NOINTERFACE; }

struct Element;
static Element *make(Thing *t);
static Simple *simple(Thing *t);
static void event(Thing *t, int id) { Simple *p = simple(t); raise(p, id); p->Release(); }
static void property(Thing *t, int id) { Simple *p = simple(t); VARIANT v; VariantInit(&v); raise_property(p, id, v, v); p->Release(); }

struct Invoke_ : Counted<InvokeP> { Thing *t; Invoke_(Thing *a) : t(a) {} ASKED(INVOKE)
    HRESULT STDMETHODCALLTYPE Invoke() override {
        say("invoke", t->name.c_str());
        event(t, 20009);
        BSTR b = SysAllocString(L"The game has begun"), a = SysAllocString(L"start");
        Simple *p = simple(t); notice(p, 0, 0, b, a); p->Release();
        SysFreeString(a); SysFreeString(b);
        return S_OK;
    } };
struct Toggle_ : Counted<ToggleP> { Thing *t; Toggle_(Thing *a) : t(a) {} ASKED(TOGGLE)
    HRESULT STDMETHODCALLTYPE Toggle() override { t->on = !t->on; say("toggle", t->name.c_str()); property(t, 30086); return S_OK; }
    HRESULT STDMETHODCALLTYPE get_ToggleState(int *n) override { *n = t->on; return S_OK; } };
struct Value_ : Counted<ValueP> { Thing *t; Value_(Thing *a) : t(a) {} ASKED(VALUE)
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR v) override { t->value = v; t->from = t->count = 0; say("value", v); property(t, 30045); return S_OK; }
    HRESULT STDMETHODCALLTYPE get_Value(BSTR *b) override { *b = SysAllocString(t->value.c_str()); return S_OK; }
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL *b) override { *b = FALSE; return S_OK; } };
struct Range_ : Counted<RangeP> { Thing *t; Range_(Thing *a) : t(a) {} ASKED(RANGE)
    HRESULT STDMETHODCALLTYPE SetValue(double v) override { t->number = v; printf("number %.2f\n", v); fflush(stdout); property(t, 30047); return S_OK; }
    HRESULT STDMETHODCALLTYPE get_Value(double *v) override { *v = t->number; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL *b) override { *b = FALSE; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_Maximum(double *v) override { *v = 2; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_Minimum(double *v) override { *v = -1; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_LargeChange(double *v) override { *v = 1; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_SmallChange(double *v) override { *v = 0.25; return S_OK; } };
struct Item_ : Counted<ItemP> { Thing *t; Item_(Thing *a) : t(a) {} ASKED(ITEM)
    HRESULT STDMETHODCALLTYPE Select() override { for (Thing *o : t->up->in) o->picked = false; t->picked = true; say("select", t->name.c_str()); event(t, 20012); return S_OK; }
    HRESULT STDMETHODCALLTYPE AddToSelection() override { return E_FAIL; }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override { return E_FAIL; }
    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL *b) override { *b = t->picked; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_SelectionContainer(Simple **p) override { *p = simple(t->up); return S_OK; } };
struct Expand_ : Counted<ExpandP> { Thing *t; Expand_(Thing *a) : t(a) {} ASKED(EXPAND)
    HRESULT STDMETHODCALLTYPE Expand() override { t->open = true; say("expand", t->name.c_str()); property(t, 30070); return S_OK; }
    HRESULT STDMETHODCALLTYPE Collapse() override { t->open = false; say("collapse", t->name.c_str()); property(t, 30070); return S_OK; }
    HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(int *n) override { *n = t->in.empty() ? 3 : t->open; return S_OK; } };
struct TextRange_ : Counted<RangeT> { Thing *t; int a, b; TextRange_(Thing *o, int x, int y) : t(o), a(x), b(y) {} ASKED(RANGE_T)
    int &end(int which) { return which ? b : a; }
    void order(int which) { if (a > b) { if (which) a = b; else b = a; } }
    HRESULT STDMETHODCALLTYPE Clone(RangeT **r) override { *r = new TextRange_(t, a, b); return S_OK; }
    HRESULT STDMETHODCALLTYPE Compare(RangeT *r, BOOL *is) override { TextRange_ *o = (TextRange_ *)r; *is = o->a == a && o->b == b; return S_OK; }
    HRESULT STDMETHODCALLTYPE CompareEndpoints(int which, RangeT *r, int other, int *n) override { *n = end(which) - ((TextRange_ *)r)->end(other); return S_OK; }
    HRESULT STDMETHODCALLTYPE ExpandToEnclosingUnit(int) override { a = 0; b = (int)t->value.size(); return S_OK; }
    HRESULT STDMETHODCALLTYPE FindAttribute(int, VARIANT, BOOL, RangeT **r) override { *r = NULL; return S_OK; }
    HRESULT STDMETHODCALLTYPE FindText(BSTR, BOOL, BOOL, RangeT **r) override { *r = NULL; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetAttributeValue(int, VARIANT *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetBoundingRectangles(SAFEARRAY **p) override { *p = NULL; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetEnclosingElement(Simple **p) override { *p = simple(t); return S_OK; }
    HRESULT STDMETHODCALLTYPE GetText(int most, BSTR *to) override { std::wstring s = t->value.substr(a, b - a); if (most >= 0 && (int)s.size() > most) s.resize(most); *to = SysAllocString(s.c_str()); return S_OK; }
    HRESULT STDMETHODCALLTYPE Move(int, int, int *n) override { *n = 0; return S_OK; }
    HRESULT STDMETHODCALLTYPE MoveEndpointByUnit(int which, int, int count, int *moved) override {
        int was = end(which), n = was + count; if (n < 0) n = 0; if (n > (int)t->value.size()) n = (int)t->value.size();
        end(which) = n; order(which); *moved = n - was; return S_OK;
    }
    HRESULT STDMETHODCALLTYPE MoveEndpointByRange(int which, RangeT *r, int other) override { end(which) = ((TextRange_ *)r)->end(other); order(which); return S_OK; }
    HRESULT STDMETHODCALLTYPE Select() override { t->from = a; t->count = b - a; printf("range %d %d\n", a, b); fflush(stdout); event(t, 20014); return S_OK; }
    HRESULT STDMETHODCALLTYPE AddToSelection() override { return E_FAIL; }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override { return E_FAIL; }
    HRESULT STDMETHODCALLTYPE ScrollIntoView(BOOL) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetChildren(SAFEARRAY **p) override { *p = NULL; return S_OK; } };
struct Text_ : Counted<TextP> { Thing *t; Text_(Thing *a) : t(a) {} ASKED(TEXT_ID)
    HRESULT STDMETHODCALLTYPE GetSelection(SAFEARRAY **p) override { *p = SafeArrayCreateVector(VT_UNKNOWN, 0, 1); TextRange_ *r = new TextRange_(t, t->from, t->from + t->count); LONG i = 0; SafeArrayPutElement(*p, &i, r); r->Release(); return S_OK; }
    HRESULT STDMETHODCALLTYPE GetVisibleRanges(SAFEARRAY **p) override { *p = NULL; return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE RangeFromChild(Simple *, RangeT **r) override { *r = NULL; return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE RangeFromPoint(double, double, RangeT **r) override { *r = NULL; return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE get_DocumentRange(RangeT **r) override { *r = new TextRange_(t, 0, (int)t->value.size()); return S_OK; }
    HRESULT STDMETHODCALLTYPE get_SupportedTextSelection(int *n) override { *n = 1; return S_OK; } };

struct Element : Simple, Fragment, Root {
    Thing *t; long refs = 1;
    Element(Thing *a) : t(a) { alive++; }
    virtual ~Element() { alive--; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **to) override {
        *to = NULL;
        if (id == IID_IUnknown || id == SIMPLE) *to = (Simple *)this;
        else if (id == FRAGMENT) *to = (Fragment *)this;
        else if (id == ROOT && !t->up) *to = (Root *)this;
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { long n = --refs; if (!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(int *n) override { *n = 2; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(int id, IUnknown **p) override {
        *p = NULL;
        if (id == 10000 && t->type == 50000) *p = new Invoke_(t);
        if (id == 10015 && t->type == 50002) *p = new Toggle_(t);
        if (id == 10002 && t->type == 50004) *p = new Value_(t);
        if (id == 10003 && t->type == 50015) *p = new Range_(t);
        if (id == 10010 && (t->type == 50007 || t->type == 50024)) *p = new Item_(t);
        if (id == 10005 && t->type == 50024) *p = new Expand_(t);
        if (id == 10014 && t->type == 50004) *p = new Text_(t);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(int id, VARIANT *v) override {
        VariantInit(v);
        auto yes = [&](bool b) { v->vt = VT_BOOL; v->boolVal = b ? VARIANT_TRUE : VARIANT_FALSE; };
        if (id == 30003) { v->vt = VT_I4; v->lVal = t->type; }
        if (id == 30005) { v->vt = VT_BSTR; v->bstrVal = SysAllocString(t->name.c_str()); }
        if (id == 30009) yes(t->type != 50020 && t->up);
        if (id == 30008) yes(t == focus);
        if (id == 30010) yes(t->enabled);
        if (id == 30016) yes(t->type != 50033);
        if (id == 30013 && t->type == 50015) { v->vt = VT_BSTR; v->bstrVal = SysAllocString(L"How warm it is"); }
        if (id == 30004 && t->type == 50025) { v->vt = VT_BSTR; v->bstrVal = SysAllocString(L"compass"); }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(Simple **p) override { *p = NULL; return t->up ? S_OK : host_of(top, p); }
    HRESULT STDMETHODCALLTYPE Navigate(int way, Fragment **p) override {
        *p = NULL;
        Thing *to = NULL;
        size_t i = 0;
        if (t->up) while (t->up->in[i] != t) i++;
        if (way == 0) to = t->up;
        if (way == 1 && t->up && i + 1 < t->up->in.size()) to = t->up->in[i + 1];
        if (way == 2 && t->up && i) to = t->up->in[i - 1];
        if (way == 3 && t->open && !t->in.empty()) to = t->in.front();
        if (way == 4 && t->open && !t->in.empty()) to = t->in.back();
        if (to) *p = make(to);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY **p) override {
        *p = NULL;
        if (!t->up) return S_OK;
        *p = SafeArrayCreateVector(VT_I4, 0, 2);
        int ids[2] = { 3, t->id };
        for (LONG i = 0; i < 2; i++) SafeArrayPutElement(*p, &i, &ids[i]);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(Box *b) override { POINT o = { 0, 0 }; ClientToScreen(top, &o); *b = { o.x + t->x, o.y + t->y, t->w, t->h }; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY **p) override { *p = NULL; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFocus() override { focus = t; say("focus", t->name.c_str()); event(t, 20005); return S_OK; }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(Root **p) override { *p = make(things[0]); return S_OK; }
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double, double, Fragment **p) override { *p = NULL; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetFocus(Fragment **p) override { *p = focus ? make(focus) : NULL; return S_OK; }
};
static Element *make(Thing *t) { return new Element(t); }
static Simple *simple(Thing *t) { return make(t); }

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETOBJECT && (DWORD)l == (DWORD)-25) { Simple *p = simple(things[0]); LRESULT r = give(h, w, l, p); p->Release(); return r; }
    if (m == WM_DESTROY) { give(h, 0, 0, NULL); PostQuitMessage(0); }
    return DefWindowProcW(h, m, w, l);
}
int main() {
    HMODULE core = LoadLibraryA("uiautomationcore.dll");
    host_of = (decltype(host_of))(void *)GetProcAddress(core, "UiaHostProviderFromHwnd");
    give = (decltype(give))(void *)GetProcAddress(core, "UiaReturnRawElementProvider");
    raise = (decltype(raise))(void *)GetProcAddress(core, "UiaRaiseAutomationEvent");
    raise_property = (decltype(raise_property))(void *)GetProcAddress(core, "UiaRaiseAutomationPropertyChangedEvent");
    notice = (decltype(notice))(void *)GetProcAddress(core, "UiaRaiseNotificationEvent");
    listening = (decltype(listening))(void *)GetProcAddress(core, "UiaClientsAreListening");
    CoInitialize(NULL);
    printf("listening %d\n", listening());
    Thing *root = add(NULL, 50033, L"", 0, 0, 380, 240);
    focus = add(root, 50000, L"Start", 10, 10, 80, 20);
    add(root, 50002, L"Music", 10, 40, 80, 20)->on = true;
    add(root, 50015, L"Warmth", 10, 70, 120, 20)->number = 0.5;
    Thing *edit = add(root, 50004, L"Nickname", 10, 100, 120, 20);
    edit->value = L"Countess"; edit->from = 2; edit->count = 3;
    add(root, 50020, L"Two players are online", 10, 130, 150, 20);
    add(root, 50025, L"North", 10, 160, 60, 20);
    add(root, 50000, L"Later", 100, 10, 60, 20)->enabled = false;
    Thing *list = add(root, 50008, L"Servers", 170, 10, 90, 80);
    add(list, 50007, L"Berlin", 170, 10, 90, 20)->picked = true;
    add(list, 50007, L"Lisbon", 170, 30, 90, 20);
    Thing *tree = add(root, 50023, L"Maps", 270, 10, 100, 100), *pane = add(root, 50033, L"hidden", 170, 120, 100, 40);
    Thing *woods = add(tree, 50024, L"Woods", 270, 10, 100, 20);
    add(woods, 50024, L"Pines", 280, 30, 90, 20);
    add(pane, 50020, L"In a pane", 170, 120, 100, 20);
    WNDCLASSW c = {};
    c.lpfnWndProc = proc; c.lpszClassName = L"VoiceProviders"; c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    RegisterClassW(&c);
    top = CreateWindowExW(0, L"VoiceProviders", L"Voice providers", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 100, 100, 400, 280, NULL, NULL, NULL, NULL);
    ShowWindow(top, SW_SHOW);
    SetFocus(top);
    SetTimer(NULL, 0, 30000, NULL);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) { if (m.message == WM_TIMER && !m.hwnd) break; DispatchMessageW(&m); }
    printf("listening %d\nleft %d\n", listening(), alive);
    return 0;
}
