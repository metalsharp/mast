// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/props.cpp: propsys.dll's values, keys and stores, and rpcrt4.dll's UUIDs and string bindings.
#include "check.h"
#include <propsys.h>
#include <propvarutil.h>
#include <propkey.h>
#include <rpc.h>

// The headers at hand lack these.
extern "C" HRESULT WINAPI InitPropVariantFromUInt32Vector(const ULONG *from, ULONG count, PROPVARIANT *to);
extern "C" ULONG WINAPI PropVariantGetElementCount(REFPROPVARIANT p);
#ifdef __clang__     // llvm-mingw's headers have it, with pointers
#define VariantCompare(a, b) VariantCompare(&(a), &(b))
#else
extern "C" int WINAPI VariantCompare(REFVARIANT a, REFVARIANT b);
#endif

static void values() {
    PROPVARIANT p, q; LONGLONG l = 0; ULONG u = 0; BSTR b = NULL; wchar_t t[64]; PWSTR a = NULL; GUID g;
    PropVariantInit(&p); p.vt = VT_UI4; p.ulVal = 4000000000u;
    IS(PropVariantToInt64(p, &l), S_OK); CHECK(l == 4000000000ll); IS(PropVariantToUInt32(p, &u), S_OK); CHECK(u == 4000000000u);
    LONG i; CHECK(FAILED(PropVariantToInt32(p, &i)));
    IS(PropVariantToBSTR(p, &b), S_OK); TEXT_IS(b, L"4000000000"); SysFreeString(b);
    IS(PropVariantToString(p, t, 64), S_OK); TEXT_IS(t, L"4000000000");
    IS(PropVariantChangeType(&q, p, (PROPVAR_CHANGE_FLAGS)0, VT_LPWSTR), S_OK); IS(q.vt, VT_LPWSTR); TEXT_IS(q.pwszVal, L"4000000000");
    IS(PropVariantToStringAlloc(q, &a), S_OK); TEXT_IS(a, L"4000000000"); CoTaskMemFree(a); PropVariantClear(&q);
    IS(InitPropVariantFromCLSID(IID_IStream, &p), S_OK); IS(p.vt, VT_CLSID); IS(PropVariantToGUID(p, &g), S_OK); CHECK(g == IID_IStream); PropVariantClear(&p);
    static const ULONG many[3] = { 1, 2, 3 }; IS(InitPropVariantFromUInt32Vector(many, 3, &p), S_OK); IS(p.vt, VT_VECTOR | VT_UI4); IS(PropVariantGetElementCount(p), 3);
    ULONG c = 0, out[3]; IS(PropVariantToUInt32Vector(p, out, 3, &c), S_OK); IS(c, 3); IS(out[2], 3); PropVariantClear(&p);
    VARIANT v, w; v.vt = w.vt = VT_I4; v.lVal = 1; w.lVal = 2; IS(VariantCompare(v, w), -1); IS(VariantCompare(w, v), 1); IS(VariantCompare(v, v), 0);
}
static void keys() {
    wchar_t t[PKEYSTR_MAX]; PROPERTYKEY k; PWSTR n = NULL;
    IS(PSStringFromPropertyKey(PKEY_Title, t, PKEYSTR_MAX), S_OK); TEXT_IS(t, L"{F29F85E0-4FF9-1068-AB91-08002B27B3D9} 2");
    IS(PSPropertyKeyFromString(t, &k), S_OK); CHECK(k == PKEY_Title);
    IS(PSGetPropertyKeyFromName(L"System.Title", &k), S_OK); CHECK(k == PKEY_Title);
    IS(PSGetNameFromPropertyKey(PKEY_Title, &n), S_OK); TEXT_IS(n, L"System.Title"); CoTaskMemFree(n);
    IS(PSGetPropertyKeyFromName(L"No.Such.Name", &k), TYPE_E_ELEMENTNOTFOUND);
}
static void stores() {
    IPropertyStore *s = NULL; PROPVARIANT p; DWORD n = 9; PROPERTYKEY k;
    IS(PSCreateMemoryPropertyStore(IID_IPropertyStore, (void **)&s), S_OK); if (!s) return;
    IS(s->GetCount(&n), S_OK); IS(n, 0);
    InitPropVariantFromString(L"A title", &p); IS(s->SetValue(PKEY_Title, p), S_OK); PropVariantClear(&p);
    IS(s->GetCount(&n), S_OK); IS(n, 1); IS(s->GetAt(0, &k), S_OK); CHECK(k == PKEY_Title);
    IS(s->GetValue(PKEY_Title, &p), S_OK); IS(p.vt, VT_LPWSTR); TEXT_IS(p.pwszVal, L"A title"); PropVariantClear(&p);
    IS(s->GetValue(PKEY_Author, &p), S_OK); IS(p.vt, VT_EMPTY);
    IPropertyBag *b = NULL; IS(s->QueryInterface(IID_IPropertyBag, (void **)&b), S_OK);
    if (b) { IS(PSPropertyBag_WriteDWORD(b, L"Depth", 32), S_OK); DWORD d = 0; IS(PSPropertyBag_ReadDWORD(b, L"Depth", &d), S_OK); IS(d, 32); b->Release(); }
    IS(s->Release(), 0);
}
static void uuids() {
    UUID a, b; RPC_WSTR t = NULL; RPC_STATUS e;
    IS(UuidCreate(&a), RPC_S_OK); UuidCreate(&b); IS(UuidCompare(&a, &b, &e) != 0, 1); IS(a.Data3 >> 12, 4); IS(a.Data4[0] & 0xC0, 0x80);
    IS(UuidToStringW(&a, &t), RPC_S_OK); IS(wcslen((wchar_t *)t), 36); IS(UuidFromStringW(t, &b), RPC_S_OK); IS(UuidEqual(&a, &b, &e), TRUE); IS(RpcStringFreeW(&t), RPC_S_OK); CHECK(!t);
    UuidCreateNil(&a); IS(UuidIsNil(&a, &e), TRUE); wchar_t bad[] = L"nothing"; IS(UuidFromStringW((RPC_WSTR)bad, &a), RPC_S_INVALID_STRING_UUID);
    RPC_CSTR s = NULL, p = NULL, o = NULL; IS(RpcStringBindingComposeA(NULL, (RPC_CSTR)"ncalrpc", NULL, (RPC_CSTR)"port", NULL, &s), RPC_S_OK); CHECK(s && !strcmp((char *)s, "ncalrpc:[port]"));
    IS(RpcStringBindingParseA(s, NULL, &p, NULL, &o, NULL), RPC_S_OK); CHECK(p && !strcmp((char *)p, "ncalrpc")); CHECK(o && !strcmp((char *)o, "port"));
    RpcStringFreeA(&s); RpcStringFreeA(&p); RpcStringFreeA(&o);
}
static const Test tests[] = { { "values", values }, { "keys", keys }, { "stores", stores }, { "uuids", uuids } };
MAIN(tests)
