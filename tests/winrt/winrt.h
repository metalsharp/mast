// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/winrt/winrt.h: what the programs of tests/winrt share. A method is called by its place in the vtable, as the metadata has it, with
// the types that it has there: nothing of a header for the Windows Runtime is used.
#pragma once
#include "../ole/check.h"
#include <functional>
#include "ids.h"

typedef struct Text__ *Text;
extern "C" {
HRESULT WINAPI RoInitialize(int kind);
void WINAPI RoUninitialize(void);
HRESULT WINAPI RoGetActivationFactory(Text name, REFIID iid, void **to);
HRESULT WINAPI RoActivateInstance(Text name, void **to);
HRESULT WINAPI WindowsCreateString(const wchar_t *text, UINT32 size, Text *to);
HRESULT WINAPI WindowsDeleteString(Text text);
const wchar_t *WINAPI WindowsGetStringRawBuffer(Text text, UINT32 *size);
}
static const HRESULT BOUNDS = 0x8000000B, CLOSED = 0x80000013, MISMATCH = 0x80028CA0;
static const GUID FACTORY = { 0x35, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID INSPECTABLE = { 0xAF86E2E0, 0xB12D, 0x4C6A, { 0x9C, 0x5A, 0xD7, 0xAA, 0x65, 0x10, 0x1E, 0x90 } };

template <class... A> static HRESULT call(void *o, int slot, A... a) { return ((HRESULT (WINAPI *)(void *, A...))(*(void ***)o)[slot])(o, a...); }
[[maybe_unused]] static ULONG release(void *o) { return o ? ((IUnknown *)o)->Release() : 0; }

// A text for one call.
struct T {
    Text t = NULL;
    T(const wchar_t *w) { WindowsCreateString(w, (UINT32)wcslen(w), &t); }
    ~T() { WindowsDeleteString(t); }
    operator Text() const { return t; }
};
// A pointer to an interface.
struct P {
    void *p = NULL;
    P() {}
    P(const P &) = delete;
    ~P() { release(p); }
    void **to() { release(p); p = NULL; return &p; }
    operator void *() const { return p; }
    HRESULT ask(void *o, REFIID iid) { void **t = to(); return ((IUnknown *)o)->QueryInterface(iid, t); }
};
[[maybe_unused]] static HRESULT factory(const wchar_t *name, REFIID iid, P &to) { return RoGetActivationFactory(T(name), iid, to.to()); }
[[maybe_unused]] static HRESULT make(const wchar_t *name, P &to) { return RoActivateInstance(T(name), to.to()); }
// What a method without other arguments gives.
template <class V> static V get(void *o, int slot) { V v = {}; OK(call(o, slot, &v)); return v; }
[[maybe_unused]] static std::wstring taken(Text t) { UINT32 n = 0; const wchar_t *w = WindowsGetStringRawBuffer(t, &n); std::wstring s(w, n); WindowsDeleteString(t); return s; }
template <class... A> static std::wstring words(void *o, int slot, A... a) { Text t = NULL; HRESULT r = call(o, slot, a..., &t); if (FAILED(r)) { fail("a text", slot, r); return L"(failed)"; } return taken(t); }
#define WORDS_ARE(x, v) do { std::wstring s_ = (x); if (s_ != std::wstring(v)) { printf("  line %d: %s is \"%ls\", not \"%ls\"\n", __LINE__, #x, s_.c_str(), v); failures++; } } while (0)

// A function of the program's for an event or a queue: any delegate, whose Invoke is its only method.
struct Handler {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **to) { *to = this; AddRef(); return S_OK; }
    virtual ULONG STDMETHODCALLTYPE AddRef() { return InterlockedIncrement(&count); }
    virtual ULONG STDMETHODCALLTYPE Release() { return InterlockedDecrement(&count); }
    virtual HRESULT STDMETHODCALLTYPE Invoke(void *a, void *b) { InterlockedIncrement(&calls); if (run) run(a, b); return S_OK; }
    LONG count = 1, calls = 0;
    std::function<void(void *, void *)> run;
    Handler() {}
    Handler(std::function<void(void *, void *)> f) : run(f) {}
    // Until it was called so often, for at most five seconds.
    bool wait(LONG n) { for (int i = 0; i < 500 && calls < n; i++) Sleep(10); return calls >= n; }
};

// One that an operation keeps for longer than the function that asks.
[[maybe_unused]] static Handler &kept_handler(std::function<void(void *, void *)> f = {}) { return *new Handler(f); }

// What every object of the Windows Runtime keeps to: one identity whatever is asked for, the interfaces that GetIids names, a name.
[[maybe_unused]] static void check_object(void *o, const wchar_t *name, int line) {
    if (!o) { fail("an object", line, 0); return; }
    IUnknown *u = NULL, *v = NULL;
    ((IUnknown *)o)->QueryInterface(IID_IUnknown, (void **)&u);
    UINT32 n = 0; GUID *ids = NULL;
    if (call(o, 3, &n, &ids) || !n) { fail("GetIids", line, n); }
    for (UINT32 i = 0; i < n; i++) {
        void *p = NULL;
        if (((IUnknown *)o)->QueryInterface(ids[i], &p) || !p) { fail("an interface that GetIids names", line, i); continue; }
        ((IUnknown *)p)->QueryInterface(IID_IUnknown, (void **)&v);
        if (u != v) fail("the identity", line, i);
        release(v); v = NULL;
        void *w = NULL;
        if (((IUnknown *)p)->QueryInterface(INSPECTABLE, &w) || !w) fail("IInspectable", line, i);
        release(w); release(p);
    }
    CoTaskMemFree(ids);
    void *p = (void *)1;
    if (((IUnknown *)o)->QueryInterface(IID_IDispatch, &p) != E_NOINTERFACE || p) fail("an interface that isn't there", line, 0);
    if (((IUnknown *)o)->QueryInterface(__uuidof(IAgileObject), &p)) fail("IAgileObject", line, 0); else release(p);
    int trust = -1;
    if (call(o, 5, &trust) || trust != 0) fail("GetTrustLevel", line, trust);
    std::wstring w = words(o, 4);
    if (w != name) { printf("  line %d: its name is \"%ls\", not \"%ls\"\n", line, w.c_str(), name); failures++; }
    release(u);
}
#define OBJECT(o, name) check_object(o, name, __LINE__)
// The last reference goes here.
#define LAST(one) do { ULONG n_ = release((one).p); (one).p = NULL; IS(n_, 0); } while (0)
#define MAIN_RT(tests) int main(int n, char **v) { RoInitialize(1); int r = run_all(tests, sizeof tests / sizeof *tests, n, v); RoUninitialize(); return r; }
