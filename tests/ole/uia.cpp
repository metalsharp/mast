// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/uia.cpp: UI Automation's side of the providers, with nobody listening.
#include "check.h"
#include <uiautomation.h>

struct Provider : IRawElementProviderSimple {
    LONG count = 1;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override {
        *to = NULL; if (iid != IID_IUnknown && iid != __uuidof(IRawElementProviderSimple)) return E_NOINTERFACE;
        *to = this; AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++count; }
    STDMETHODIMP_(ULONG) Release() override { return --count; }
    STDMETHODIMP get_ProviderOptions(ProviderOptions *o) override { *o = ProviderOptions_ServerSideProvider; return S_OK; }
    STDMETHODIMP GetPatternProvider(PATTERNID, IUnknown **p) override { *p = NULL; return S_OK; }
    STDMETHODIMP GetPropertyValue(PROPERTYID, VARIANT *v) override { v->vt = VT_EMPTY; return S_OK; }
    STDMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple **p) override { *p = NULL; return S_OK; }
};
static void reserved() {
    IUnknown *a = NULL, *b = NULL, *c = NULL;
    OK(UiaGetReservedNotSupportedValue(&a)); OK(UiaGetReservedNotSupportedValue(&b)); OK(UiaGetReservedMixedAttributeValue(&c));
    CHECK(a && a == b); CHECK(c && c != a);
    a->Release(); b->Release(); a->Release();
    OK(UiaGetReservedNotSupportedValue(&b)); CHECK(a == b);
    IUnknown *q; OK(b->QueryInterface(IID_IUnknown, (void **)&q)); CHECK(q == b);
    IS(UiaGetReservedMixedAttributeValue(NULL), E_INVALIDARG);
}
static void host() {
    HWND w = CreateWindowW(L"STATIC", L"x", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    IRawElementProviderSimple *p = NULL, *up = (IRawElementProviderSimple *)1; OK(UiaHostProviderFromHwnd(w, &p));
    if (!p) { CHECK(p); return; }
    ProviderOptions o; IS(p->get_ProviderOptions(&o), S_OK); IS(o, ProviderOptions_ServerSideProvider);
    VARIANT v; IS(p->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &v), S_OK); IS(v.vt, VT_I4); CHECK((HWND)(LONG_PTR)v.lVal == w);
    IS(p->GetPropertyValue(UIA_NamePropertyId, &v), S_OK); IS(v.vt, VT_EMPTY);
    IS(p->GetPropertyValue(UIA_ProviderDescriptionPropertyId, &v), S_OK); IS(v.vt, VT_BSTR); VariantClear(&v);
    IS(p->get_HostRawElementProvider(&up), S_OK); CHECK(!up);
    IUnknown *u = (IUnknown *)1; IS(p->GetPatternProvider(UIA_InvokePatternId, &u), S_OK); CHECK(!u);
    IS(p->Release(), 0);
    IS(UiaHostProviderFromHwnd((HWND)0x7654, &p), E_INVALIDARG);
    DestroyWindow(w);
}
static void events() {
    Provider p; VARIANT v; VariantInit(&v); v.vt = VT_I4; v.lVal = 3;
    CHECK(!UiaClientsAreListening());
    IS(UiaRaiseAutomationEvent(&p, UIA_AutomationFocusChangedEventId), S_OK);
    if (auto changes = (HRESULT (WINAPI *)(void *, int, void *))(void *)GetProcAddress(GetModuleHandleW(L"uiautomationcore.dll"), "UiaRaiseChangesEvent")) { IS(changes(&p, 0, NULL), S_OK); IS(changes(NULL, 0, NULL), E_INVALIDARG); } else CHECK(!"UiaRaiseChangesEvent");
    IS(UiaRaiseAutomationPropertyChangedEvent(&p, UIA_NamePropertyId, v, v), S_OK);
    int id[2] = { UiaAppendRuntimeId, 5 };
    IS(UiaRaiseStructureChangedEvent(&p, StructureChangeType_ChildRemoved, id, 2), S_OK);
    IS(UiaRaiseAutomationEvent(NULL, UIA_AutomationFocusChangedEventId), E_INVALIDARG);
    HWND w = CreateWindowW(L"STATIC", L"x", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    CHECK(UiaReturnRawElementProvider(w, 0, UiaRootObjectId, &p) != 0); IS(p.count, 2);
    CHECK(UiaReturnRawElementProvider(w, 0, UiaRootObjectId, &p) != 0); IS(p.count, 2);
    IS(UiaReturnRawElementProvider(w, 0, OBJID_CLIENT, &p), 0);
    IS(UiaReturnRawElementProvider(w, 0, 0, NULL), 0); IS(p.count, 1);
    IS(UiaDisconnectProvider(&p), S_OK);
    DestroyWindow(w);
    using Notify = HRESULT(WINAPI *)(IRawElementProviderSimple *, int, int, BSTR, BSTR);
    Notify notify = (Notify)(void *)GetProcAddress(GetModuleHandleW(L"uiautomationcore.dll"), "UiaRaiseNotificationEvent");
    CHECK(notify); if (notify) IS(notify(&p, 0, 0, NULL, NULL), S_OK);
}
static const Test tests[] = { { "reserved", reserved }, { "host", host }, { "events", events } };
MAIN(tests)
