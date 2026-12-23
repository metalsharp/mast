// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the programs of tests/services have in common: each check prints a line if it fails, and the last line counts them.
#pragma once
#define _WIN32_WINNT 0x0A00
#define INITGUID
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <ole2.h>
#include <oleauto.h>
#include <cstdio>
#include <string>
static int failures, checks;
static bool check(bool good, const char *what) { checks++; if (!good) { failures++; printf("  not ok: %s\n", what); } fflush(stdout); return good; }
static bool ok(HRESULT r, const char *what) { checks++; if (FAILED(r)) { failures++; printf("  not ok: %s: 0x%08lX\n", what, (unsigned long)r); } fflush(stdout); return SUCCEEDED(r); }
static bool is(HRESULT r, HRESULT wanted, const char *what) { checks++; if (r != wanted) { failures++; printf("  not ok: %s: 0x%08lX, not 0x%08lX\n", what, (unsigned long)r, (unsigned long)wanted); } fflush(stdout); return r == wanted; }
static bool number(long long is, long long wanted, const char *what) { checks++; if (is != wanted) { failures++; printf("  not ok: %s: %lld, not %lld\n", what, is, wanted); } fflush(stdout); return is == wanted; }
static bool text(const wchar_t *is, const wchar_t *wanted, const char *what) { checks++; bool g = is && !wcscmp(is, wanted); if (!g) { failures++; printf("  not ok: %s: %ls, not %ls\n", what, is ? is : L"(null)", wanted); } fflush(stdout); return g; }
static int done(const char *part) { printf("%s: done, %d checks, %d failed\n", part, checks, failures); fflush(stdout); return failures != 0; }
struct Bstr { BSTR b = nullptr; Bstr() = default; Bstr(const wchar_t *t) : b(SysAllocString(t)) {} ~Bstr() { SysFreeString(b); } operator BSTR() const { return b; } BSTR *operator&() { SysFreeString(b); b = nullptr; return &b; } };
struct Var : VARIANT { Var() { VariantInit(this); } Var(const wchar_t *t) { VariantInit(this); vt = VT_BSTR; bstrVal = SysAllocString(t); } Var(long n) { VariantInit(this); vt = VT_I4; lVal = n; } ~Var() { VariantClear(this); } Var(const Var &) = delete; };
static const IID no_iid = {};
// Late binding, as a script does it.
static HRESULT late(IDispatch *o, const wchar_t *name, WORD how, VARIANT *result, VARIANT *given = nullptr, UINT count = 0) {
    DISPID id;
    LPOLESTR n = const_cast<LPOLESTR>(name);
    HRESULT r = o->GetIDsOfNames(no_iid, &n, 1, LOCALE_USER_DEFAULT, &id);
    if (FAILED(r)) return r;
    DISPID put = DISPID_PROPERTYPUT;
    DISPPARAMS p = { given, how == DISPATCH_PROPERTYPUT ? &put : nullptr, count, how == DISPATCH_PROPERTYPUT ? 1u : 0u };
    return o->Invoke(id, no_iid, LOCALE_USER_DEFAULT, how, &p, result, nullptr, nullptr);
}
