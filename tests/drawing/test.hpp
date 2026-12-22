// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the programs of tests/drawing/run.sh have in common: checks that say where they failed, objects that count their
// references, and a stream of the program's own.
#pragma once
#define INITGUID
#include <windows.h>
#include <objbase.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

static int failures, checks;
static void fail(const char *what, long line, long r) { printf("line %ld: %s: 0x%08lx\n", line, what, (unsigned long)r); fflush(stdout); failures++; }
#define OK(call) do { HRESULT r_ = (call); checks++; if (FAILED(r_)) { fail(#call, __LINE__, r_); return; } } while (0)
#define CHECK(what) do { checks++; if (!(what)) fail(#what, __LINE__, 0); } while (0)
#define IS(call, wanted) do { HRESULT r_ = (call); checks++; if (r_ != (HRESULT)(wanted)) fail(#call " isn't " #wanted, __LINE__, r_); } while (0)
#undef NEAR
#define NEAR(a, b, by) do { double a_ = (a), b_ = (b); checks++; if (!(fabs(a_ - b_) <= (by))) { char t_[400]; snprintf(t_, sizeof t_, "%s is %g, not %g", #a, a_, b_); fail(t_, __LINE__, 0); } } while (0)

// An object's count, by taking one more and letting go of it.
[[maybe_unused]] static ULONG count(IUnknown *o) { o->AddRef(); return o->Release(); }
template <class T> static ULONG drop(T *&o) { ULONG n = o ? o->Release() : 0; o = nullptr; return n; }
#define GONE(o) do { ULONG n_ = drop(o); checks++; if (n_) fail(#o " has references left", __LINE__, (long)n_); } while (0)

template <class I> class Own : public I {
public:
    LONG references = 1;
    virtual ~Own() {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override {
        if (iid == __uuidof(IUnknown) || iid == __uuidof(I) || also(iid)) { *out = (I *)this; AddRef(); return S_OK; }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    virtual bool also(REFIID) { return false; }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&references); }
    ULONG STDMETHODCALLTYPE Release() override { ULONG n = InterlockedDecrement(&references); if (!n) delete this; return n; }
};

// A stream of the program's own, in its memory.
struct Memory : Own<IStream> {
    std::vector<BYTE> bytes;
    size_t at = 0;
    bool also(REFIID i) override { return i == __uuidof(ISequentialStream); }
    HRESULT STDMETHODCALLTYPE Read(void *to, ULONG n, ULONG *got) override { ULONG k = (ULONG)std::min<size_t>(n, at < bytes.size() ? bytes.size() - at : 0); memcpy(to, bytes.data() + at, k); at += k; if (got) *got = k; return k == n ? S_OK : S_FALSE; }
    HRESULT STDMETHODCALLTYPE Write(const void *from, ULONG n, ULONG *done) override { if (at + n > bytes.size()) bytes.resize(at + n); memcpy(bytes.data() + at, from, n); at += n; if (done) *done = n; return S_OK; }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER by, DWORD from, ULARGE_INTEGER *now) override { LONGLONG p = by.QuadPart + (from == STREAM_SEEK_CUR ? (LONGLONG)at : from == STREAM_SEEK_END ? (LONGLONG)bytes.size() : 0); if (p < 0) return STG_E_INVALIDFUNCTION; at = (size_t)p; if (now) now->QuadPart = at; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER n) override { bytes.resize((size_t)n.QuadPart); return S_OK; }
    HRESULT STDMETHODCALLTYPE CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Commit(DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE Revert() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return STG_E_INVALIDFUNCTION; }
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return STG_E_INVALIDFUNCTION; }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG *s, DWORD) override { memset(s, 0, sizeof *s); s->type = STGTY_STREAM; s->cbSize.QuadPart = bytes.size(); return S_OK; }
    HRESULT STDMETHODCALLTYPE Clone(IStream **) override { return E_NOTIMPL; }
};
[[maybe_unused]] static std::vector<BYTE> file_bytes(const wchar_t *path) {
    std::vector<BYTE> b;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return b;
    b.resize(GetFileSize(f, NULL));
    DWORD n = 0;
    ReadFile(f, b.data(), (DWORD)b.size(), &n, NULL);
    CloseHandle(f);
    return b;
}
// Which of a program's tests its first argument names, and how they went.
struct Named { const char *name; void (*run)(); };
template <size_t N> static int run_named(const Named (&list)[N], int argc, char **argv) {
    for (auto &t : list) if (argc < 2 || !strcmp(argv[1], t.name)) { int before = failures; t.run(); printf("%s: %s\n", t.name, failures == before ? "done" : "FAILED"); fflush(stdout); }
    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
