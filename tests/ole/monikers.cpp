// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/monikers.cpp: names of objects, the running object table, and the parsing of display names.
#include "check.h"

static void show(IMoniker *m, const wchar_t *what, int line) {
    IBindCtx *c = NULL; LPOLESTR t = NULL; CreateBindCtx(0, &c); HRESULT r = m ? m->GetDisplayName(c, NULL, &t) : E_POINTER;
    if (FAILED(r) || !same_text(t, what)) { printf("  line %d: the name is \"%ls\" (%lx), not \"%ls\"\n", line, t ? t : L"", r, what); failures++; }
    CoTaskMemFree(t); if (c) c->Release();
}
#define NAME(m, t) show(m, t, __LINE__)
static void names() {
    CoInitialize(NULL);
    IMoniker *a = NULL, *b = NULL, *r = NULL, *i = NULL, *c = NULL, *n = NULL, *x = NULL; DWORD k;
    IS(CreateFileMoniker(L"C:\\projects\\docs\\report.doc", &a), S_OK); IS(CreateFileMoniker(L"C:\\projects\\art\\pictures.bmp", &b), S_OK);
    IS(a->RelativePathTo(b, &r), S_OK); NAME(r, L"..\\..\\art\\pictures.bmp"); IS(a->ComposeWith(r, TRUE, &c), S_OK); NAME(c, L"C:\\projects\\art\\pictures.bmp"); IS(c->IsEqual(b), S_OK); c->Release(); r->Release();
    IS(CreateItemMoniker(L"!", L"Cell", &i), S_OK); IS(a->ComposeWith(i, TRUE, &c), MK_E_NEEDGENERIC); IS(a->ComposeWith(i, FALSE, &c), S_OK); NAME(c, L"C:\\projects\\docs\\report.doc!Cell");
    IS(c->IsSystemMoniker(&k), S_OK); IS(k, MKSYS_GENERICCOMPOSITE); IS(a->IsSystemMoniker(&k), S_OK); IS(k, MKSYS_FILEMONIKER);
    IS(CreateAntiMoniker(&n), S_OK); IS(c->ComposeWith(n, FALSE, &x), S_OK); IS(x->IsEqual(a), S_OK); x->Release(); IS(MonikerCommonPrefixWith(c, a, &x), MK_S_HIM); x->Release();
    // Through a stream.
    IStream *s = NULL; LARGE_INTEGER z = {}; CreateStreamOnHGlobal(NULL, TRUE, &s); IS(OleSaveToStream(c, s), S_OK); s->Seek(z, 0, NULL); IS(OleLoadFromStream(s, IID_IMoniker, (void **)&x), S_OK); if (x) { IS(x->IsEqual(c), S_OK); x->Release(); } s->Release();
    IS(c->Release(), 0); IS(n->Release(), 0); IS(i->Release(), 0); IS(a->Release(), 0); IS(b->Release(), 0);
    CoUninitialize();
}
static void running() {
    CoInitialize(NULL);
    IRunningObjectTable *t = NULL; IMoniker *a = NULL, *b = NULL; Counted o; DWORD k = 0; IUnknown *p = NULL;
    IS(GetRunningObjectTable(0, &t), S_OK); CreateItemMoniker(L"!", L"Mast", &a); CreateItemMoniker(L"!", L"mast", &b); if (!t) return;
    IS(t->IsRunning(a), S_FALSE); IS(t->GetObject(a, &p), MK_E_UNAVAILABLE); IS(t->Register(ROTFLAGS_REGISTRATIONKEEPSALIVE, &o, a, &k), S_OK); CHECK(k); IS(t->IsRunning(b), S_OK);
    IS(t->GetObject(b, &p), S_OK); CHECK(p == &o); if (p) p->Release(); p = NULL; IS(BindMoniker(a, 0, IID_IUnknown, (void **)&p), S_OK); if (p) p->Release();
    IS(t->Revoke(k), S_OK); IS(t->IsRunning(a), S_FALSE); IS(o.count, 1); a->Release(); b->Release(); t->Release();
    CoUninitialize();
}
static void parsing() {
    CoInitialize(NULL);
    IBindCtx *c = NULL; IMoniker *m = NULL; ULONG n = 0; IUnknown *p = NULL; IS(CreateBindCtx(0, &c), S_OK);
    IS(MkParseDisplayName(c, L"clsid:00000323-0000-0000-C000-000000000046:", &n, &m), S_OK); IS(n, 43); if (m) m->Release();
    m = NULL; IS(MkParseDisplayName(c, L"no such thing", &n, &m), MK_E_SYNTAX); CHECK(!m);
    IS(CoGetObject(L"new:{00000323-0000-0000-C000-000000000046}", NULL, IID_IUnknown, (void **)&p), S_OK); if (p) p->Release();
    BIND_OPTS o = { sizeof o }; IS(c->GetBindOptions(&o), S_OK); IS(o.grfMode, STGM_READWRITE); c->Release();
    CoUninitialize();
}
static const Test tests[] = { { "names", names }, { "running", running }, { "parsing", parsing } };
MAIN(tests)
