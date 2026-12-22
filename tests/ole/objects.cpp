// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/objects.cpp: ole32.dll and combase.dll: apartments, streams, marshaling, the clipboard, errors and the
// Windows Runtime's strings.
#include "check.h"
#include <roapi.h>
#include <winstring.h>
#include <shlobj.h>

static DWORD WINAPI free_threaded(void *) {
    APTTYPE t; APTTYPEQUALIFIER q;
    IS(CoInitializeEx(NULL, COINIT_MULTITHREADED), S_OK);
    IS(CoGetApartmentType(&t, &q), S_OK); IS(t, APTTYPE_MTA);
    ULONG_PTR token = 0; IS(CoGetContextToken(&token), S_OK); CHECK(token);
    CoUninitialize();
    return 0;
}
static void apartments() {
    APTTYPE t; APTTYPEQUALIFIER q;
    IS(CoGetApartmentType(&t, &q), CO_E_NOTINITIALIZED);
    IS(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED), S_OK);
    IS(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED), S_FALSE);
    IS(CoInitializeEx(NULL, COINIT_MULTITHREADED), RPC_E_CHANGED_MODE);
    IS(CoGetApartmentType(&t, &q), S_OK); IS(t, APTTYPE_MAINSTA); IS(q, APTTYPEQUALIFIER_NONE);
    HANDLE h = CreateThread(NULL, 0, free_threaded, NULL, 0, NULL);
    DWORD i = 9;
    IS(CoWaitForMultipleHandles(0, 5000, 1, &h, &i), S_OK); IS(i, 0);
    CloseHandle(h);
    HANDLE e = CreateEvent(NULL, TRUE, FALSE, NULL);
    IS(CoWaitForMultipleHandles(0, 20, 1, &e, &i), RPC_S_CALLPENDING);
    CloseHandle(e);
    IUnknown *c = NULL; IS(CoGetObjectContext(IID_IUnknown, (void **)&c), S_OK); if (c) c->Release();
    IS(CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE, NULL), S_OK);
    IS(CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE, NULL), RPC_E_TOO_LATE);
    CoUninitialize(); CoUninitialize();
    IS(CoGetApartmentType(&t, &q), CO_E_NOTINITIALIZED);
}

static void streams() {
    IStream *s = NULL, *c = NULL; ULONG n = 0; ULARGE_INTEGER at; LARGE_INTEGER to; char b[16] = {};
    IS(CreateStreamOnHGlobal(NULL, TRUE, &s), S_OK);
    IS(s->Write("hello world", 11, &n), S_OK); IS(n, 11);
    to.QuadPart = 6; IS(s->Seek(to, STREAM_SEEK_SET, &at), S_OK); IS(at.QuadPart, 6);
    IS(s->Read(b, 16, &n), S_OK); IS(n, 5); CHECK(!memcmp(b, "world", 5));
    to.QuadPart = -100; IS(s->Seek(to, STREAM_SEEK_CUR, NULL), STG_E_INVALIDFUNCTION);
    HGLOBAL g = NULL; IS(GetHGlobalFromStream(s, &g), S_OK); CHECK(g && GlobalSize(g) >= 11);
    STATSTG st; IS(s->Stat(&st, STATFLAG_NONAME), S_OK); IS(st.type, STGTY_STREAM); IS(st.cbSize.QuadPart, 11);
    IS(s->Clone(&c), S_OK);
    to.QuadPart = 0; c->Seek(to, STREAM_SEEK_SET, NULL); IS(c->Read(b, 5, &n), S_OK); CHECK(!memcmp(b, "hello", 5));
    ULARGE_INTEGER size; size.QuadPart = 3; IS(s->SetSize(size), S_OK);
    c->Release(); IS(s->Release(), 0);
}

static DWORD WINAPI unmarshaling(void *stream) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IUnknown *p = NULL;
    IS(CoGetInterfaceAndReleaseStream((IStream *)stream, IID_IUnknown, (void **)&p), S_OK); CHECK(p);
    if (p) p->Release();
    CoUninitialize();
    return 0;
}
static void marshaling() {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    static Counted o;
    IStream *s;
    IS(CoMarshalInterThreadInterfaceInStream(IID_IUnknown, &o, &s), S_OK); CHECK(o.count > 1);
    HANDLE h = CreateThread(NULL, 0, unmarshaling, s, 0, NULL);
    DWORD i; CoWaitForMultipleHandles(0, 5000, 1, &h, &i); CloseHandle(h);
    IS(o.count, 1);
    IGlobalInterfaceTable *t = NULL; DWORD cookie = 0; IUnknown *p = NULL;
    IS(CoCreateInstance(CLSID_StdGlobalInterfaceTable, NULL, CLSCTX_INPROC_SERVER, IID_IGlobalInterfaceTable, (void **)&t), S_OK);
    if (t) {
        IS(t->RegisterInterfaceInGlobal(&o, IID_IUnknown, &cookie), S_OK); CHECK(cookie);
        IS(t->GetInterfaceFromGlobal(cookie, IID_IUnknown, (void **)&p), S_OK); if (p) p->Release();
        IS(t->RevokeInterfaceFromGlobal(cookie), S_OK); CHECK(FAILED(t->RevokeInterfaceFromGlobal(cookie)));
        t->Release();
    }
    IUnknown *m = NULL; IMarshal *im = NULL;
    IS(CoCreateFreeThreadedMarshaler(&o, &m), S_OK); CHECK(m);
    if (m) {
        IS(m->QueryInterface(IID_IMarshal, (void **)&im), S_OK); IS(o.count, 2);
        CLSID c; IS(im->GetUnmarshalClass(IID_IUnknown, &o, MSHCTX_INPROC, NULL, MSHLFLAGS_NORMAL, &c), S_OK); IS(c.Data1, 0x33A);
        im->Release(); IS(m->Release(), 0);
    }
    IS(o.count, 1);
    IS(CoLockObjectExternal(&o, TRUE, FALSE), S_OK); CHECK(o.count > 1); IS(CoLockObjectExternal(&o, FALSE, TRUE), S_OK); IS(o.count, 1);
    ULONG k = CoAddRefServerProcess(); IS(CoReleaseServerProcess(), k - 1);
    CoUninitialize();
}

static void clipboard() {
    IS(OleInitialize(NULL), S_OK);
    IDataObject *d = NULL, *g = NULL;
    HWND w = CreateWindowA("STATIC", "", 0, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    CHECK(OpenClipboard(w)); EmptyClipboard();
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, 12); memcpy(GlobalLock(h), L"Ole!\0", 12); GlobalUnlock(h);
    CHECK(SetClipboardData(CF_UNICODETEXT, h)); CloseClipboard();
    IS(OleGetClipboard(&g), S_OK);
    if (g) {
        FORMATETC f = { CF_UNICODETEXT, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM m = {};
        IS(g->QueryGetData(&f), S_OK); IS(g->GetData(&f, &m), S_OK);
        if (m.hGlobal) { TEXT_IS((wchar_t *)GlobalLock(m.hGlobal), L"Ole!"); GlobalUnlock(m.hGlobal); }
        ReleaseStgMedium(&m);
        f.cfFormat = CF_WAVE; CHECK(FAILED(g->QueryGetData(&f)));
        IS(OleIsCurrentClipboard(g), S_FALSE);
        g->Release();
    }
    IS(OleSetClipboard(NULL), S_OK); (void)d;
    DestroyWindow(w);
    OleUninitialize();
}

static void errors() {
    ICreateErrorInfo *c = NULL; IErrorInfo *e = NULL, *f = NULL; BSTR b = NULL;
    IS(GetErrorInfo(0, &e), S_FALSE);
    IS(CreateErrorInfo(&c), S_OK); wchar_t t[] = L"It broke"; IS(c->SetDescription(t), S_OK);
    IS(c->QueryInterface(IID_IErrorInfo, (void **)&e), S_OK); IS(SetErrorInfo(0, e), S_OK); e->Release(); c->Release();
    IS(GetErrorInfo(0, &f), S_OK); if (f) { f->GetDescription(&b); TEXT_IS(b, L"It broke"); SysFreeString(b); IS(f->Release(), 0); }
    IS(GetErrorInfo(0, &f), S_FALSE);
}

static void strings() {
    HSTRING a = NULL, b = NULL, c = NULL, r; HSTRING_HEADER h; UINT32 n; INT32 o; BOOL z;
    IS(WindowsCreateString(L"Windows", 7, &a), S_OK); IS(WindowsCreateStringReference(L".Foundation", 11, &h, &r), S_OK);
    IS(WindowsConcatString(a, r, &b), S_OK); TEXT_IS(WindowsGetStringRawBuffer(b, &n), L"Windows.Foundation"); IS(n, 18);
    IS(WindowsDuplicateString(r, &c), S_OK); IS(WindowsCompareStringOrdinal(c, r, &o), S_OK); IS(o, 0); IS(WindowsDeleteString(c), S_OK);
    IS(WindowsSubstringWithSpecifiedLength(b, 8, 5, &c), S_OK); TEXT_IS(WindowsGetStringRawBuffer(c, NULL), L"Found"); WindowsDeleteString(c);
    IS(WindowsCreateString(NULL, 0, &c), S_OK); CHECK(!c); CHECK(WindowsIsStringEmpty(c)); TEXT_IS(WindowsGetStringRawBuffer(c, &n), L"");
    IS(WindowsCreateString(L"a\0b", 3, &c), S_OK); IS(WindowsStringHasEmbeddedNull(c, &z), S_OK); CHECK(z); WindowsDeleteString(c);
    WindowsDeleteString(a); WindowsDeleteString(b);
    IS(RoInitialize(RO_INIT_MULTITHREADED), S_OK);
    void *f = NULL; WindowsCreateString(L"No.Such.Class", 13, &a); IS(RoGetActivationFactory(a, IID_IUnknown, &f), REGDB_E_CLASSNOTREG); WindowsDeleteString(a);
    RoUninitialize();
}
static const Test tests[] = { { "apartments", apartments }, { "streams", streams }, { "marshaling", marshaling }, { "clipboard", clipboard }, { "errors", errors }, { "strings", strings } };
MAIN(tests)
