// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Type libraries made in memory, IDispatch from a type's description, and records.
#include "check.h"
#include <oleauto.h>
#include <math.h>

struct IThing : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Add(long left, long right, long *sum) = 0;
    virtual HRESULT STDMETHODCALLTYPE Scale(double by, float also, double *to) = 0;
    virtual HRESULT STDMETHODCALLTYPE Join(BSTR a, VARIANT b, BSTR *to) = 0;
    virtual HRESULT STDMETHODCALLTYPE Fail() = 0;
    virtual double STDMETHODCALLTYPE Half(double v) = 0;
    virtual long STDMETHODCALLTYPE Many(long a, long b, double c, long d, float e, long f, short g, BYTE h, __int64 i, long j) = 0;
    // It returns a VARIANT: Visual C++ passes the object first and then the result's room, g++ the other way round.
    virtual VARIANT *STDMETHODCALLTYPE Whole(VARIANT *to, long v) = 0;
    virtual float STDMETHODCALLTYPE Third(float v) = 0;
};
static const GUID IID_IThing_ = {0x11112222, 0x3333, 0x4444, {0x55, 0x55, 0x66, 0x66, 0x77, 0x77, 0x88, 0x88}};
struct Thing : IThing, ISupportErrorInfo {
    long count = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void **p) override {
        *p = NULL;
        if (IsEqualGUID(i, IID_IUnknown) || IsEqualGUID(i, IID_IThing_)) *p = static_cast<IThing *>(this);
        else if (IsEqualGUID(i, IID_ISupportErrorInfo)) *p = static_cast<ISupportErrorInfo *>(this);
        else return E_NOINTERFACE;
        count++; return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
    ULONG STDMETHODCALLTYPE Release() override { return --count; }
    HRESULT STDMETHODCALLTYPE InterfaceSupportsErrorInfo(REFIID) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE Add(long a, long b, long *to) override { *to = a + b; return S_OK; }
    HRESULT STDMETHODCALLTYPE Scale(double a, float b, double *to) override { *to = a * b; return S_OK; }
    HRESULT STDMETHODCALLTYPE Join(BSTR a, VARIANT b, BSTR *to) override {
        wchar_t t[64]; wsprintfW(t, L"%s:%d:%d", a, V_VT(&b), V_VT(&b) == VT_I4 ? V_I4(&b) : V_VT(&b) == VT_ERROR ? 1 : 0); *to = SysAllocString(t); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Fail() override {
        ICreateErrorInfo *c; IErrorInfo *e; CreateErrorInfo(&c); c->SetDescription((LPOLESTR)L"it broke"); c->SetSource((LPOLESTR)L"Thing");
        c->QueryInterface(IID_IErrorInfo, (void **)&e); SetErrorInfo(0, e); e->Release(); c->Release(); return E_ACCESSDENIED;
    }
    double STDMETHODCALLTYPE Half(double v) override { return v / 2; }
    long STDMETHODCALLTYPE Many(long a, long b, double c, long d, float e, long f, short g, BYTE h, __int64 i, long j) override { return a + 2 * b + (long)(c * 4) + 8 * d + (long)(e * 16) + 32 * f + 64 * g + 128 * h + (long)(256 * i) + 512 * j; }
    VARIANT *STDMETHODCALLTYPE Whole(VARIANT *to, long v) override { V_VT(to) = VT_I4; V_I4(to) = v * 3; return to; }
    float STDMETHODCALLTYPE Third(float v) override { return v / 4; }
};

static ELEMDESC element(VARTYPE t, USHORT flags, TYPEDESC *to = NULL) { ELEMDESC e = {}; e.tdesc.vt = t; e.tdesc.lptdesc = to; e.paramdesc.wParamFlags = flags; return e; }
static TYPEDESC of(VARTYPE t) { TYPEDESC d = {}; d.vt = t; return d; }
static void add(ICreateTypeInfo *t, UINT at, MEMBERID id, const wchar_t *const *names, ELEMDESC *list, SHORT count, SHORT optional = 0, VARTYPE back = VT_HRESULT) {
    FUNCDESC f = {}; f.memid = id; f.funckind = FUNC_PUREVIRTUAL; f.invkind = INVOKE_FUNC; f.callconv = CC_STDCALL; f.cParams = count; f.cParamsOpt = optional; f.lprgelemdescParam = list; f.elemdescFunc.tdesc.vt = back;
    IS(t->AddFuncDesc(at, &f), S_OK);
    UINT n = 1; while (n < 8 && names[n]) n++;
    IS(t->SetFuncAndParamNames(at, (LPOLESTR *)names, n), S_OK);
}
static ITypeInfo *thing_type(ICreateTypeLib2 **lib) {
    ICreateTypeInfo *t; ITypeInfo *i;
    IS(CreateTypeLib2(SYS_WIN64, L"C:\\things.tlb", lib), S_OK); IS((*lib)->SetName((LPOLESTR)L"Things"), S_OK);
    IS((*lib)->CreateTypeInfo((LPOLESTR)L"IThing", TKIND_INTERFACE, &t), S_OK); IS(t->SetGuid(IID_IThing_), S_OK);
    TYPEDESC i4 = of(VT_I4), r8 = of(VT_R8), bs = of(VT_BSTR);
    ELEMDESC a[] = {element(VT_I4, PARAMFLAG_FIN), element(VT_I4, PARAMFLAG_FIN), element(VT_PTR, PARAMFLAG_FOUT | PARAMFLAG_FRETVAL, &i4)};
    ELEMDESC b[] = {element(VT_R8, PARAMFLAG_FIN), element(VT_R4, PARAMFLAG_FIN), element(VT_PTR, PARAMFLAG_FOUT | PARAMFLAG_FRETVAL, &r8)};
    ELEMDESC c[] = {element(VT_BSTR, PARAMFLAG_FIN), element(VT_VARIANT, PARAMFLAG_FIN | PARAMFLAG_FOPT), element(VT_PTR, PARAMFLAG_FOUT | PARAMFLAG_FRETVAL, &bs)};
    ELEMDESC d[] = {element(VT_R8, PARAMFLAG_FIN)};
    const wchar_t *an[] = {L"Add", L"left", L"right", NULL}, *bn[] = {L"Scale", L"by", L"also", NULL}, *cn[] = {L"Join", L"a", L"b", NULL}, *fn[] = {L"Fail", NULL}, *hn[] = {L"Half", L"v", NULL};
    add(t, 0, 1, an, a, 3); add(t, 1, 2, bn, b, 3); add(t, 2, 3, cn, c, 3, 1); add(t, 3, 4, fn, NULL, 0); add(t, 4, 5, hn, d, 1, 0, VT_R8);
    // Its base is IUnknown, which has three methods.
    ICreateTypeInfo *u; ITypeInfo *ui; IS((*lib)->CreateTypeInfo((LPOLESTR)L"Base", TKIND_INTERFACE, &u), S_OK); const wchar_t *qn[] = {L"Q", NULL}, *rn[] = {L"R", NULL}, *sn[] = {L"S", NULL};
    add(u, 0, 0x60000000, qn, NULL, 0); add(u, 1, 0x60000001, rn, NULL, 0); add(u, 2, 0x60000002, sn, NULL, 0); IS(u->LayOut(), S_OK);
    HREFTYPE h; IS(u->QueryInterface(IID_ITypeInfo, (void **)&ui), S_OK); IS(t->AddRefTypeInfo(ui, &h), S_OK); IS(t->AddImplType(0, h), S_OK);
    IS(t->LayOut(), S_OK); IS(t->QueryInterface(IID_ITypeInfo, (void **)&i), S_OK); t->Release(); u->Release(); ui->Release(); return i;
}
static void libraries() {
    ICreateTypeLib2 *m; ITypeInfo *i = thing_type(&m); ITypeLib *l; TYPEATTR *a; FUNCDESC *f; UINT n; BSTR b[4];
    IS(m->QueryInterface(IID_ITypeLib, (void **)&l), S_OK); CHECK(l->GetTypeInfoCount() == 2);
    IS(i->GetTypeAttr(&a), S_OK); CHECK(a->cFuncs == 5 && a->typekind == TKIND_INTERFACE && a->cbSizeVft == 64 && a->cImplTypes == 1 && IsEqualGUID(a->guid, IID_IThing_)); i->ReleaseTypeAttr(a);
    IS(i->GetFuncDesc(1, &f), S_OK); CHECK(f->memid == 2 && f->oVft == 32 && f->cParams == 3 && f->lprgelemdescParam[2].tdesc.lptdesc->vt == VT_R8); i->ReleaseFuncDesc(f);
    IS(i->GetNames(1, b, 4, &n), S_OK); CHECK(n == 3 && !wcscmp(b[2], L"right")); while (n) SysFreeString(b[--n]);
    LPOLESTR names[] = {(LPOLESTR)L"JOIN", (LPOLESTR)L"b"}; MEMBERID ids[2]; IS(i->GetIDsOfNames(names, 2, ids), S_OK); CHECK(ids[0] == 3 && ids[1] == 1);
    names[0] = (LPOLESTR)L"q"; IS(i->GetIDsOfNames(names, 1, ids), S_OK); CHECK(ids[0] == 0x60000000);
    names[0] = (LPOLESTR)L"nothing"; IS(i->GetIDsOfNames(names, 1, ids), DISP_E_UNKNOWNNAME);
    IS(LoadTypeLib(L"C:\\no such file.tlb", &l), (HRESULT)0x80030002); GUID g = {1, 2, 3, {4}}; ITypeLib *x; IS(LoadRegTypeLib(g, 1, 0, 0, &x), TYPE_E_LIBNOTREGISTERED);
    i->Release(); m->Release();
}
static void set(VARIANT *v, long n) { V_VT(v) = VT_I4; V_I4(v) = n; }
static void calls() {
    ICreateTypeLib2 *m; ITypeInfo *i = thing_type(&m); Thing thing; IThing *t = &thing; VARIANT v[4], r; EXCEPINFO e; UINT bad = 9; DISPPARAMS p = {v, NULL, 2, 0};
    set(&v[1], 40); V_VT(&v[0]) = VT_BSTR; V_BSTR(&v[0]) = SysAllocString(L"2"); VariantInit(&r);
    IS(DispInvoke(t, i, 1, DISPATCH_METHOD, &p, &r, &e, &bad), S_OK); CHECK(V_VT(&r) == VT_I4 && V_I4(&r) == 42);
    VariantClear(&v[0]); V_VT(&v[0]) = VT_R4; V_R4(&v[0]) = 1.5f; set(&v[1], 3);
    IS(DispInvoke(t, i, 2, DISPATCH_METHOD, &p, &r, &e, &bad), S_OK); CHECK(V_VT(&r) == VT_R8 && V_R8(&r) == 4.5);
    p.cArgs = 1; V_VT(&v[0]) = VT_BSTR; V_BSTR(&v[0]) = SysAllocString(L"x");
    IS(DispInvoke(t, i, 3, DISPATCH_METHOD, &p, &r, &e, &bad), S_OK); CHECK(V_VT(&r) == VT_BSTR && !wcscmp(V_BSTR(&r), L"x:10:1")); VariantClear(&r);
    IS(DispInvoke(t, i, 1, DISPATCH_METHOD, &p, &r, &e, &bad), DISP_E_TYPEMISMATCH); VariantClear(&v[0]);
    p.cArgs = 0; IS(DispInvoke(t, i, 1, DISPATCH_METHOD, &p, &r, &e, &bad), DISP_E_PARAMNOTOPTIONAL);
    IS(DispInvoke(t, i, 4, DISPATCH_METHOD, &p, &r, &e, &bad), DISP_E_EXCEPTION); CHECK(e.scode == E_ACCESSDENIED && !wcscmp(e.bstrDescription, L"it broke") && !wcscmp(e.bstrSource, L"Thing"));
    p.cArgs = 1; V_VT(&v[0]) = VT_R8; V_R8(&v[0]) = 5; IS(DispInvoke(t, i, 5, DISPATCH_METHOD, &p, &r, &e, &bad), S_OK); CHECK(V_VT(&r) == VT_R8 && V_R8(&r) == 2.5);
    IS(DispInvoke(t, i, 99, DISPATCH_METHOD, &p, &r, &e, &bad), DISP_E_MEMBERNOTFOUND);
    // By the vtable alone: more arguments than registers, of all sizes, and results in every way.
    VARIANT a[10]; VARIANTARG *pa[10]; VARTYPE ty[10] = {VT_I4, VT_I4, VT_R8, VT_I4, VT_R4, VT_I4, VT_I2, VT_UI1, VT_I8, VT_I4};
    for (int k = 0; k < 10; k++) { pa[k] = &a[k]; VariantInit(&a[k]); V_VT(&a[k]) = ty[k]; } V_I4(&a[0]) = 1; V_I4(&a[1]) = -2; V_R8(&a[2]) = 2.5; V_I4(&a[3]) = 3; V_R4(&a[4]) = 0.5f; V_I4(&a[5]) = 5; V_I2(&a[6]) = -6; V_UI1(&a[7]) = 7; V_I8(&a[8]) = 8; V_I4(&a[9]) = 9;
    IS(DispCallFunc(t, 8 * sizeof(void *), CC_STDCALL, VT_I4, 10, ty, pa, &r), S_OK); CHECK(V_VT(&r) == VT_I4 && V_I4(&r) == thing.Many(1, -2, 2.5, 3, 0.5f, 5, -6, 7, 8, 9));
    set(&a[0], 7); IS(DispCallFunc(t, 9 * sizeof(void *), CC_STDCALL, VT_VARIANT, 1, ty, pa, &r), S_OK); CHECK(V_VT(&r) == VT_I4 && V_I4(&r) == 21);
    V_VT(&a[0]) = VT_R4; V_R4(&a[0]) = 3.f; ty[0] = VT_R4; IS(DispCallFunc(t, 10 * sizeof(void *), CC_STDCALL, VT_R4, 1, ty, pa, &r), S_OK); CHECK(V_VT(&r) == VT_R4 && V_R4(&r) == 0.75f);
    CHECK(thing.count == 1); i->Release(); m->Release();
}
static void dispatches() {
    PARAMDATA ap[] = {{(OLECHAR *)L"left", VT_I4}, {(OLECHAR *)L"right", VT_I4}}, hp[] = {{(OLECHAR *)L"v", VT_R8}};
    METHODDATA md[] = {{(OLECHAR *)L"Half", hp, 5, 7, CC_STDCALL, 1, DISPATCH_METHOD, VT_R8}}; INTERFACEDATA id = {md, 1}; ITypeInfo *i; IUnknown *u; IDispatch *d; Thing thing; (void)ap;
    IS(CreateDispTypeInfo(&id, LOCALE_SYSTEM_DEFAULT, &i), S_OK); IS(CreateStdDispatch(NULL, static_cast<IThing *>(&thing), i, &u), S_OK); IS(u->QueryInterface(IID_IDispatch, (void **)&d), S_OK);
    LPOLESTR n = (LPOLESTR)L"half"; DISPID at; IS(d->GetIDsOfNames(IID_NULL, &n, 1, 0, &at), S_OK); CHECK(at == 5); UINT c; IS(d->GetTypeInfoCount(&c), S_OK); CHECK(c == 1);
    VARIANT v, r; set(&v, 9); VariantInit(&r); DISPPARAMS p = {&v, NULL, 1, 0}; IS(d->Invoke(at, IID_NULL, 0, DISPATCH_METHOD, &p, &r, NULL, NULL), S_OK); CHECK(V_VT(&r) == VT_R8 && V_R8(&r) == 4.5);
    UINT bad = 5; VARIANT w; VariantInit(&w); IS(DispGetParam(&p, 0, VT_BSTR, &w, &bad), S_OK); CHECK(V_VT(&w) == VT_BSTR && !wcscmp(V_BSTR(&w), L"9")); VariantClear(&w); IS(DispGetParam(&p, 1, VT_BSTR, &w, &bad), DISP_E_PARAMNOTFOUND);
    d->Release(); u->Release(); i->Release();
    DWORD reg; IUnknown *got; IS(GetActiveObject(IID_IThing_, NULL, &got), MK_E_UNAVAILABLE); IS(RegisterActiveObject(static_cast<IThing *>(&thing), IID_IThing_, ACTIVEOBJECT_STRONG, &reg), S_OK);
    IS(GetActiveObject(IID_IThing_, NULL, &got), S_OK); CHECK(got == static_cast<IThing *>(&thing)); got->Release(); IS(RevokeActiveObject(reg, NULL), S_OK); CHECK(thing.count == 1);
}
struct Point_ { short tag; BSTR name; double x; VARIANT any; };
static void records() {
    ICreateTypeLib2 *m; ICreateTypeInfo *t; ITypeInfo *i; IRecordInfo *q; GUID g = {7, 8, 9, {1}}; IS(CreateTypeLib2(SYS_WIN64, L"r.tlb", &m), S_OK); IS(m->CreateTypeInfo((LPOLESTR)L"Point", TKIND_RECORD, &t), S_OK); t->SetGuid(g);
    const wchar_t *names[] = {L"Tag", L"Name", L"X", L"Any"}; VARTYPE ty[] = {VT_I2, VT_BSTR, VT_R8, VT_VARIANT};
    for (UINT k = 0; k < 4; k++) { VARDESC v = {}; v.memid = MEMBERID_NIL; v.varkind = VAR_PERINSTANCE; v.elemdescVar.tdesc.vt = ty[k]; IS(t->AddVarDesc(k, &v), S_OK); IS(t->SetVarName(k, (LPOLESTR)names[k]), S_OK); }
    IS(t->LayOut(), S_OK); IS(t->QueryInterface(IID_ITypeInfo, (void **)&i), S_OK); IS(GetRecordInfoFromTypeInfo(i, &q), S_OK); ULONG size; IS(q->GetSize(&size), S_OK); CHECK(size == sizeof(Point_));
    Point_ *p = (Point_ *)q->RecordCreate(); VARIANT v, r; V_VT(&v) = VT_BSTR; V_BSTR(&v) = SysAllocString(L"12"); IS(q->PutField(INVOKE_PROPERTYPUT, p, L"tag", &v), S_OK); IS(q->PutField(INVOKE_PROPERTYPUT, p, L"Name", &v), S_OK); IS(q->PutField(INVOKE_PROPERTYPUT, p, L"Any", &v), S_OK); IS(q->PutField(INVOKE_PROPERTYPUT, p, L"X", &v), S_OK);
    CHECK(p->tag == 12 && !wcscmp(p->name, L"12") && p->x == 12.0 && V_VT(&p->any) == VT_BSTR); VariantInit(&r); IS(q->GetField(p, L"X", &r), S_OK); CHECK(V_VT(&r) == VT_R8 && V_R8(&r) == 12.0);
    // In a VARIANT, and in a safe array.
    VARIANT a, b; V_VT(&a) = VT_RECORD; V_RECORD(&a) = p; V_RECORDINFO(&a) = q; q->AddRef(); VariantInit(&b); IS(VariantCopy(&b, &a), S_OK); CHECK(V_VT(&b) == VT_RECORD && V_RECORD(&b) != p && !wcscmp(((Point_ *)V_RECORD(&b))->name, L"12"));
    SAFEARRAYBOUND bound = {3, 0}; SAFEARRAY *s = SafeArrayCreateEx(VT_RECORD, 1, &bound, q); CHECK(s && s->cbElements == sizeof(Point_)); LONG at = 1; IS(SafeArrayPutElement(s, &at, p), S_OK); Point_ out = {}; IS(SafeArrayGetElement(s, &at, &out), S_OK); CHECK(out.name && !wcscmp(out.name, L"12") && out.name != p->name);
    IS(q->RecordClear(&out), S_OK); IS(SafeArrayDestroy(s), S_OK); IS(VariantClear(&a), S_OK); IS(VariantClear(&b), S_OK); VariantClear(&v); q->Release(); i->Release(); t->Release(); m->Release();
}
static const Test tests[] = { { "libraries", libraries }, { "calls", calls }, { "dispatches", dispatches }, { "records", records } };
MAIN(tests)
