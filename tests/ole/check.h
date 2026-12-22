// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/check.h: what the programs of tests/ole share.
#pragma once
#define _WIN32_WINNT 0x0A00
#define _USE_MATH_DEFINES
#include <windows.h>
#include <initguid.h>
#include <objbase.h>
#include <ole2.h>
#include <oleauto.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int failures;
static void fail(const char *what, int line, long r) { printf("  line %d: %s: %lx\n", line, what, r); failures++; }
#define CHECK(x) do { if (!(x)) fail(#x, __LINE__, GetLastError()); } while (0)
#define OK(x) do { HRESULT r_ = (x); if (FAILED(r_)) fail(#x, __LINE__, r_); } while (0)
#define IS(x, v) do { long r_ = (long)(x), v_ = (long)(v); if (r_ != v_) { printf("  line %d: %s is %lx, not %lx\n", __LINE__, #x, r_, v_); failures++; } } while (0)
[[maybe_unused]] static bool same_text(const wchar_t *a, const wchar_t *b) { return a && b && !wcscmp(a, b); }
#define TEXT_IS(x, v) do { const wchar_t *a_ = (x); if (!same_text(a_, v)) { printf("  line %d: %s is \"%ls\", not \"%ls\"\n", __LINE__, #x, a_ ? a_ : L"(null)", v); failures++; } } while (0)

struct Test { const char *name; void (*run)(); };
static int run_all(const Test *tests, int count, int n, char **v) {
    setvbuf(stdout, NULL, _IONBF, 0);
    int all = 0;
    for (int i = 0; i < count; i++) {
        if (n > 1 && strcmp(v[1], tests[i].name)) continue;
        failures = 0;
        tests[i].run();
        printf("%s: done, %d failed\n", tests[i].name, failures);
        all += failures;
    }
    return all != 0;
}
#define MAIN(tests) int main(int n, char **v) { return run_all(tests, sizeof tests / sizeof *tests, n, v); }

// An object of the program's that counts its references, without a marshaler of its own.
struct Counted : IUnknown {
    LONG count = 1, calls = 0;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **to) override {
        *to = NULL;
        if (iid != IID_IUnknown) return E_NOINTERFACE;
        *to = this; AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&count); }
    ULONG STDMETHODCALLTYPE Release() override { return InterlockedDecrement(&count); }
    virtual ~Counted() {}
};
