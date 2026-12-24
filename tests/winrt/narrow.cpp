// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/winrt/narrow.cpp: a 32-bit program finds none of the classes, and nothing is left on its stack. run.sh builds it for that.
#include "winrt.h"

static void test_none() {
    for (const wchar_t *t : { L"Windows.Gaming.Input.Gamepad", L"Windows.Foundation.PropertyValue", L"Windows.System.DispatcherQueue" }) { P f; IS(factory(t, FACTORY, f), REGDB_E_CLASSNOTREG); CHECK(!f.p); }
    P o; IS(make(L"Windows.Foundation.Collections.PropertySet", o), REGDB_E_CLASSNOTREG); CHECK(!o.p);
    struct Options { DWORD size; int thread, apartment; } options = { 12, 2, 0 };
    auto f = (HRESULT (WINAPI *)(Options, void **))(void *)GetProcAddress(LoadLibraryW(L"coremessaging.dll"), "CreateDispatcherQueueController"); CHECK(f);
    if (f) for (int i = 0; i < 1000; i++) { void *c = (void *)1; if (SUCCEEDED(f(options, &c)) || c) { fail("CreateDispatcherQueueController", __LINE__, i); break; } }
}

static const Test tests[] = { { "none", test_none } };
MAIN_RT(tests)
