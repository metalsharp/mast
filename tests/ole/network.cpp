// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/network.cpp: the Network List Manager. What it says of the connection is held against the IP helper's.
#include <winsock2.h>
#include "check.h"
#include <iphlpapi.h>
#include <netlistmgr.h>
#include <ocidl.h>
#include <olectl.h>

static const GUID MANAGER = { 0xDCB00C01, 0x570F, 0x4A9B, { 0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B } };
static INetworkListManager *manager() {
    INetworkListManager *m = NULL;
    OK(CoCreateInstance(MANAGER, NULL, CLSCTX_ALL, __uuidof(INetworkListManager), (void **)&m));
    return m;
}
static bool online() { DWORD i = 0; return GetBestInterface(0x01010101, &i) == 0 && i != 0; }

static void connected() {
    INetworkListManager *m = manager(); if (!m) return;
    VARIANT_BOOL b = 5; NLM_CONNECTIVITY c = (NLM_CONNECTIVITY)-1;
    OK(m->GetConnectivity(&c)); OK(m->IsConnectedToInternet(&b));
    IS(!!(c & NLM_CONNECTIVITY_IPV4_INTERNET), online()); IS(b, c ? VARIANT_TRUE : VARIANT_FALSE);
    b = 5; OK(m->IsConnected(&b)); IS(b, c ? VARIANT_TRUE : VARIANT_FALSE);
    IS(m->GetConnectivity(NULL), E_POINTER); IS(m->IsConnected(NULL), E_POINTER);
    IDispatch *d = NULL; OK(m->QueryInterface(IID_IDispatch, (void **)&d)); if (d) d->Release();
    IStream *none = (IStream *)1; IS(m->QueryInterface(IID_IStream, (void **)&none), E_NOINTERFACE); CHECK(!none);
    IUnknown *out = (IUnknown *)1; IS(CoCreateInstance(MANAGER, m, CLSCTX_ALL, IID_IUnknown, (void **)&out), CLASS_E_NOAGGREGATION); CHECK(!out);
    IS(m->Release(), 0);
}
static void networks() {
    INetworkListManager *m = manager(); if (!m) return;
    VARIANT_BOOL b; OK(m->IsConnected(&b));
    IEnumNetworks *all = NULL, *copy = NULL, *not_there = NULL; OK(m->GetNetworks(NLM_ENUM_NETWORK_ALL, &all)); OK(m->GetNetworks(b ? NLM_ENUM_NETWORK_DISCONNECTED : NLM_ENUM_NETWORK_CONNECTED, &not_there));
    if (!all || !not_there) return;
    INetwork *n = NULL, *two[2] = { NULL, NULL }; ULONG got = 9;
    IS(not_there->Next(1, &n, &got), S_FALSE); IS(got, 0); CHECK(!n); IS(not_there->Release(), 0);
    IS(all->Next(2, two, NULL), E_POINTER);
    IS(all->Next(1, &n, NULL), S_OK); IS(all->Next(1, two, &got), S_FALSE); IS(got, 0);
    OK(all->Clone(&copy)); IS(copy->Next(1, two, &got), S_FALSE); OK(copy->Reset()); IS(copy->Next(2, two, &got), S_FALSE); IS(got, 1); if (two[0]) IS(two[0]->Release(), 0); IS(copy->Release(), 0);
    OK(all->Reset()); IS(all->Skip(1), S_OK); IS(all->Skip(1), S_FALSE); IS(all->Release(), 0);
    if (!n) { CHECK(n); return; }
    BSTR t = NULL; OK(n->GetName(&t)); CHECK(t && SysStringLen(t) > 0); SysFreeString(t); t = NULL; OK(n->GetDescription(&t)); CHECK(t != NULL); SysFreeString(t);
    GUID id, other; OK(n->GetNetworkId(&id)); INetwork *same = NULL; OK(m->GetNetwork(id, &same)); if (same) { OK(same->GetNetworkId(&other)); CHECK(id == other); same->Release(); }
    same = (INetwork *)1; IS(m->GetNetwork(GUID_NULL, &same), HRESULT_FROM_WIN32(ERROR_NOT_FOUND)); CHECK(!same);
    NLM_NETWORK_CATEGORY category; OK(n->GetCategory(&category)); IS(category, NLM_NETWORK_CATEGORY_PRIVATE); NLM_DOMAIN_TYPE domain; OK(n->GetDomainType(&domain)); IS(domain, NLM_DOMAIN_TYPE_NON_DOMAIN_NETWORK);
    DWORD w[4] = { 0, 0, 0, 0 }; OK(n->GetTimeCreatedAndConnected(w, w + 1, w + 2, w + 3)); CHECK(w[1] && w[3]); IS(n->GetTimeCreatedAndConnected(w, NULL, w, w), E_POINTER);
    IS(n->Release(), 0); IS(m->Release(), 0);
}
static void connections() {
    INetworkListManager *m = manager(); if (!m) return;
    IEnumNetworkConnections *all = NULL; OK(m->GetNetworkConnections(&all)); INetworkConnection *c = NULL; ULONG got = 0;
    HRESULT r = all->Next(1, &c, &got); all->Release(); IS(r == S_OK, online()); if (r != S_OK) { m->Release(); return; }
    INetwork *n = NULL; OK(c->GetNetwork(&n)); if (n) n->Release();
    GUID id, adapter; OK(c->GetConnectionId(&id)); OK(c->GetAdapterId(&adapter)); CHECK(id != adapter);
    INetworkConnection *same = NULL; OK(m->GetNetworkConnection(id, &same)); if (same) same->Release();
    // The adapter is one that GetAdaptersAddresses names.
    ULONG size = 0; GetAdaptersAddresses(AF_UNSPEC, 0, NULL, NULL, &size); IP_ADAPTER_ADDRESSES *a = (IP_ADAPTER_ADDRESSES *)malloc(size); IS(GetAdaptersAddresses(AF_UNSPEC, 0, NULL, a, &size), 0);
    WCHAR text[40]; char narrow[40]; StringFromGUID2(adapter, text, 40); WideCharToMultiByte(CP_ACP, 0, text, -1, narrow, 40, NULL, NULL);
    bool there = false; for (IP_ADAPTER_ADDRESSES *i = a; i; i = i->Next) there |= !_stricmp(i->AdapterName, narrow); CHECK(there); free(a);
    INetworkConnectionCost *cost = NULL; OK(c->QueryInterface(__uuidof(INetworkConnectionCost), (void **)&cost)); DWORD v = 0; NLM_DATAPLAN_STATUS plan;
    if (cost) { OK(cost->GetCost(&v)); IS(v, NLM_CONNECTION_COST_UNRESTRICTED); OK(cost->GetDataPlanStatus(&plan)); CHECK(plan.InterfaceGuid == adapter); IS(plan.DataLimitInMegabytes, NLM_UNKNOWN_DATAPLAN_STATUS); cost->Release(); }
    IS(c->Release(), 0);
    INetworkCostManager *costs = NULL; OK(m->QueryInterface(__uuidof(INetworkCostManager), (void **)&costs)); if (costs) { v = 0; OK(costs->GetCost(&v, NULL)); IS(v, NLM_CONNECTION_COST_UNRESTRICTED); costs->Release(); }
    IS(m->Release(), 0);
}

struct Sink : INetworkListManagerEvents {
    LONG count = 1;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override {
        *to = NULL; if (iid != IID_IUnknown && iid != __uuidof(INetworkListManagerEvents)) return E_NOINTERFACE;
        *to = this; AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++count; }
    STDMETHODIMP_(ULONG) Release() override { return --count; }
    STDMETHODIMP ConnectivityChanged(NLM_CONNECTIVITY) override { return S_OK; }
};
static void events() {
    INetworkListManager *m = manager(); if (!m) return;
    IConnectionPointContainer *all = NULL, *back = NULL; OK(m->QueryInterface(IID_IConnectionPointContainer, (void **)&all)); if (!all) return;
    IConnectionPoint *p = NULL, *q = (IConnectionPoint *)1, *cost = NULL; OK(all->FindConnectionPoint(__uuidof(INetworkListManagerEvents), &p)); IS(all->FindConnectionPoint(IID_IStream, &q), CONNECT_E_NOCONNECTION); CHECK(!q); if (!p) return;
    IID iid; OK(p->GetConnectionInterface(&iid)); CHECK(iid == __uuidof(INetworkListManagerEvents)); OK(p->GetConnectionPointContainer(&back)); CHECK(back == all); if (back) back->Release();
    Sink one, two; DWORD a = 0, b = 0, c = 7; OK(p->Advise(&one, &a)); OK(p->Advise(&two, &b)); CHECK(a && b && a != b); IS(one.count, 2);
    OK(all->FindConnectionPoint(__uuidof(INetworkCostManagerEvents), &cost)); if (cost) { IS(cost->Advise(&one, &c), CONNECT_E_CANNOTCONNECT); IS(c, 0); IS(cost->Unadvise(a), CONNECT_E_NOCONNECTION); cost->Release(); }
    IEnumConnections *l = NULL; OK(p->EnumConnections(&l)); CONNECTDATA d[3]; ULONG got = 0; if (l) { IS(l->Next(3, d, &got), S_FALSE); IS(got, 2); for (ULONG i = 0; i < got; i++) { CHECK(d[i].dwCookie == a ? d[i].pUnk == &one : d[i].dwCookie == b && d[i].pUnk == &two); d[i].pUnk->Release(); } l->Release(); }
    IS(one.count, 2);
    // Another object for the same point has the same connections.
    OK(all->FindConnectionPoint(__uuidof(INetworkListManagerEvents), &q)); if (q) { OK(q->Unadvise(a)); q->Release(); } IS(one.count, 1); IS(p->Unadvise(a), CONNECT_E_NOCONNECTION);
    IEnumConnectionPoints *points = NULL; OK(all->EnumConnectionPoints(&points)); int n = 0; if (points) { while (points->Next(1, &q, NULL) == S_OK) { n++; q->Release(); } points->Release(); } IS(n, 5);
    p->Release(); all->Release(); IS(two.count, 2); IS(m->Release(), 0); IS(two.count, 1);
}

static const Test tests[] = { { "connected", connected }, { "networks", networks }, { "connections", connections }, { "events", events } };
MAIN(tests)
