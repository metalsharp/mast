// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/calls.cpp: what needs no type library: DispCallFunc, active objects, the shell's links and allocator.
#include "check.h"
#include <shlobj.h>

struct IMany : IUnknown {
    virtual long STDMETHODCALLTYPE Many(long a, long b, double c, long d, float e, long f, short g, BYTE h, __int64 i, long j) = 0;
    virtual double STDMETHODCALLTYPE Half(double v) = 0;
    virtual float STDMETHODCALLTYPE Third(float v) = 0;
    virtual __int64 STDMETHODCALLTYPE Large(__int64 v) = 0;
    virtual VARIANT *STDMETHODCALLTYPE Whole(VARIANT *to, long v) = 0;
    virtual HRESULT STDMETHODCALLTYPE Taken(VARIANT v, BSTR t, VARIANT_BOOL b, DISPPARAMS *p) = 0;
};
static const GUID IID_IMany_ = {0x11112222, 0x3333, 0x4444, {0x55, 0x55, 0x66, 0x66, 0x77, 0x77, 0x88, 0x99}};
struct Many_ : IMany {
    long count = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void **p) override { *p = NULL; if (i != IID_IUnknown && i != IID_IMany_) return E_NOINTERFACE; *p = this; count++; return S_OK; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
    ULONG STDMETHODCALLTYPE Release() override { return --count; }
    long STDMETHODCALLTYPE Many(long a, long b, double c, long d, float e, long f, short g, BYTE h, __int64 i, long j) override { return a + 2 * b + (long)(c * 4) + 8 * d + (long)(e * 16) + 32 * f + 64 * g + 128 * h + (long)(256 * i) + 512 * j; }
    double STDMETHODCALLTYPE Half(double v) override { return v / 2; }
    float STDMETHODCALLTYPE Third(float v) override { return v / 4; }
    __int64 STDMETHODCALLTYPE Large(__int64 v) override { return v * 3; }
    VARIANT *STDMETHODCALLTYPE Whole(VARIANT *to, long v) override { V_VT(to) = VT_I4; V_I4(to) = v * 3; return to; }
    HRESULT STDMETHODCALLTYPE Taken(VARIANT v, BSTR t, VARIANT_BOOL b, DISPPARAMS *p) override { return V_VT(&v) == VT_R8 && V_R8(&v) == 1.5 && same_text(t, L"text") && b == VARIANT_TRUE && !p ? S_OK : E_FAIL; }
};
static long __cdecl plain(long a, double b) { return a + (long)b; }

static void calls() {
    Many_ o; IMany *t = &o; VARIANT a[10], r; VARIANTARG *pa[10]; VARTYPE ty[10] = {VT_I4, VT_I4, VT_R8, VT_I4, VT_R4, VT_I4, VT_I2, VT_UI1, VT_I8, VT_I4};
    // More arguments than registers, of all sizes, and results in every way.
    for (int k = 0; k < 10; k++) { pa[k] = &a[k]; VariantInit(&a[k]); V_VT(&a[k]) = ty[k]; }
    V_I4(&a[0]) = 1; V_I4(&a[1]) = -2; V_R8(&a[2]) = 2.5; V_I4(&a[3]) = 3; V_R4(&a[4]) = 0.5f; V_I4(&a[5]) = 5; V_I2(&a[6]) = -6; V_UI1(&a[7]) = 7; V_I8(&a[8]) = 8; V_I4(&a[9]) = 9; VariantInit(&r);
    auto call = [&](int method, VARTYPE back, UINT n) { return DispCallFunc(t, (3 + method) * sizeof(void *), CC_STDCALL, back, n, ty, pa, &r); };
    IS(call(0, VT_I4, 10), S_OK); CHECK(V_VT(&r) == VT_I4 && V_I4(&r) == o.Many(1, -2, 2.5, 3, 0.5f, 5, -6, 7, 8, 9));
    ty[0] = VT_R8; V_R8(&a[0]) = -5; IS(call(1, VT_R8, 1), S_OK); CHECK(V_VT(&r) == VT_R8 && V_R8(&r) == -2.5);
    V_R8(&a[0]) = 0; IS(call(1, VT_R8, 1), S_OK); CHECK(V_R8(&r) == 0);
    ty[0] = VT_R4; V_R4(&a[0]) = 3; IS(call(2, VT_R4, 1), S_OK); CHECK(V_VT(&r) == VT_R4 && V_R4(&r) == 0.75f);
    ty[0] = VT_I8; V_I8(&a[0]) = -5000000000LL; IS(call(3, VT_I8, 1), S_OK); CHECK(V_VT(&r) == VT_I8 && V_I8(&r) == -15000000000LL);
    ty[0] = VT_I4; V_I4(&a[0]) = 7; IS(call(4, VT_VARIANT, 1), S_OK); CHECK(V_VT(&r) == VT_I4 && V_I4(&r) == 21);
    ty[0] = VT_VARIANT; V_VT(&a[0]) = VT_R8; V_R8(&a[0]) = 1.5;
    ty[1] = VT_BSTR; V_VT(&a[1]) = VT_BSTR; V_BSTR(&a[1]) = SysAllocString(L"text"); ty[2] = VT_BOOL; V_BOOL(&a[2]) = VARIANT_TRUE; ty[3] = VT_PTR; V_BYREF(&a[3]) = NULL;
    IS(call(5, VT_HRESULT, 4), S_OK); IS(V_ERROR(&r), S_OK); VariantClear(&a[1]);
    ty[0] = VT_I4; V_I4(&a[0]) = 40; ty[1] = VT_R8; V_R8(&a[1]) = 2.75; IS(DispCallFunc(NULL, (ULONG_PTR)plain, CC_CDECL, VT_I4, 2, ty, pa, &r), S_OK); IS(V_I4(&r), 42);
    IS(o.count, 1);
}
static void active() {
    Many_ o; DWORD reg; IUnknown *got;
    IS(GetActiveObject(IID_IMany_, NULL, &got), MK_E_UNAVAILABLE); IS(RegisterActiveObject(&o, IID_IMany_, ACTIVEOBJECT_STRONG, &reg), S_OK);
    IS(GetActiveObject(IID_IMany_, NULL, &got), S_OK); CHECK(got == &o); got->Release(); IS(RevokeActiveObject(reg, NULL), S_OK); IS(o.count, 1);
}
static void links() {
    IShellLinkW *l = NULL; IPersistFile *f = NULL; wchar_t b[MAX_PATH]; WIN32_FIND_DATAW d; int n = 0; WORD key = 0; DeleteFileW(L"C:\\test.lnk");
    IS(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void **)&l), S_OK); if (!l) return;
    IS(l->SetPath(L"C:\\windows\\notepad.exe"), S_OK); IS(l->SetArguments(L"-a b"), S_OK); IS(l->SetDescription(L"a link"), S_OK); IS(l->SetIconLocation(L"C:\\windows\\x.ico", -3), S_OK); IS(l->SetHotkey(0x641), S_OK); IS(l->SetShowCmd(SW_SHOWMAXIMIZED), S_OK);
    IS(l->QueryInterface(IID_IPersistFile, (void **)&f), S_OK); if (!f) return;
    IS(f->Save(L"C:\\test.lnk", TRUE), S_OK); f->Release(); IS(l->Release(), 0);
    IS(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void **)&l), S_OK); IS(l->QueryInterface(IID_IPersistFile, (void **)&f), S_OK); IS(f->Load(L"C:\\test.lnk", STGM_READ), S_OK);
    IS(l->GetPath(b, MAX_PATH, &d, 0), S_OK); CHECK(!_wcsicmp(b, L"C:\\windows\\notepad.exe")); IS(l->GetArguments(b, MAX_PATH), S_OK); TEXT_IS(b, L"-a b"); IS(l->GetDescription(b, MAX_PATH), S_OK); TEXT_IS(b, L"a link");
    IS(l->GetIconLocation(b, MAX_PATH, &n), S_OK); TEXT_IS(b, L"C:\\windows\\x.ico"); IS(n, -3); IS(l->GetHotkey(&key), S_OK); IS(key, 0x641); IS(l->GetShowCmd(&n), S_OK); IS(n, SW_SHOWMAXIMIZED);
    LPOLESTR t = NULL; IS(f->GetCurFile(&t), S_OK); TEXT_IS(t, L"C:\\test.lnk"); CoTaskMemFree(t); LPITEMIDLIST p = NULL; IS(l->GetIDList(&p), S_OK); CHECK(p && SHGetPathFromIDListW(p, b) && !_wcsicmp(b, L"C:\\windows\\notepad.exe")); CoTaskMemFree(p);
    f->Release(); IS(l->Release(), 0);
    IShellLinkA *a = NULL; char c[MAX_PATH]; IS(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkA, (void **)&a), S_OK); if (a) { IS(a->SetPath("C:\\windows\\notepad.exe"), S_OK); IS(a->GetPath(c, MAX_PATH, NULL, 0), S_OK); CHECK(!_stricmp(c, "C:\\windows\\notepad.exe")); a->Release(); }
    IMalloc *m = NULL; IS(SHGetMalloc(&m), S_OK); if (m) { void *x = m->Alloc(100); CHECK(x && m->GetSize(x) >= 100 && m->DidAlloc(x) == 1); x = m->Realloc(x, 5000); CHECK(x && m->GetSize(x) >= 5000); m->Free(x); m->HeapMinimize(); m->Release(); }
}
static const Test tests[] = { { "calls", calls }, { "active", active }, { "links", links } };
int main(int n, char **v) { CoInitialize(NULL); return run_all(tests, 3, n, v); }
