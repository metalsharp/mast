// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/winrt/queue.cpp: DispatcherQueue on the program's thread and on one of its own, its timers and its end.
#include "winrt.h"

struct Options { DWORD size; int thread, apartment; };
extern "C" HRESULT WINAPI CreateDispatcherQueueController(Options, void **);
static HRESULT begin(int thread, int apartment, P &c) {
    static auto f = (decltype(&CreateDispatcherQueueController))(void *)GetProcAddress(LoadLibraryW(L"coremessaging.dll"), "CreateDispatcherQueueController");
    return f(Options{ sizeof(Options), thread, apartment }, c.to());
}
template <class F> static bool pump(F done) {
    for (ULONGLONG end = GetTickCount64() + 5000; GetTickCount64() < end;) {
        if (done()) return true;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
        for (MSG m; PeekMessageW(&m, NULL, 0, 0, PM_REMOVE);) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    return false;
}
static int status(void *o) { P i; OK(i.ask(o, I_ASYNC_INFO)); return get<int>(i, 7); }

static void test_own() {
    P s, c, q, again; OK(factory(L"Windows.System.DispatcherQueue", I_QUEUES, s)); OK(call(s, 6, q.to())); CHECK(!q.p);
    OK(begin(2, 0, c)); OBJECT(c, L"Windows.System.DispatcherQueueController"); OK(call(c, 6, q.to())); OBJECT(q, L"Windows.System.DispatcherQueue"); OK(call(s, 6, again.to())); CHECK(again.p == q.p);
    P other; CHECK(FAILED(begin(2, 0, other))); CHECK(!other.p); P two; OK(two.ask(q, I_QUEUE2)); CHECK(get<bool>(two, 6));
    std::string order; Handler low([&](void *, void *) { order += 'l'; }), normal([&](void *, void *) { order += 'n'; }), high([&](void *, void *) { order += 'h'; });
    bool ok = false; OK(call(q, 8, -10, &low, &ok)); CHECK(ok); OK(call(q, 7, &normal, &ok)); OK(call(q, 8, 0, &normal, &ok)); OK(call(q, 8, 10, &high, &ok)); CHECK(order.empty()); IS(call(q, 8, 5, &low, &ok), E_INVALIDARG);
    CHECK(pump([&] { return order.size() == 4; })); if (order != "hnnl") { printf("  the order is %s\n", order.c_str()); failures++; } IS(normal.count, 1);
    // From inside of one, and from another thread.
    Handler more([&](void *, void *) { bool b; call(q, 7, &normal, &b); }); OK(call(q, 7, &more, &ok)); CHECK(pump([&] { return order.size() == 5; }));
    struct Both { void *q; Handler h; } both = { q.p, {} }; HANDLE t = CreateThread(NULL, 0, [](void *p) -> DWORD { bool b; auto x = (Both *)p; call(x->q, 7, &x->h, &b); P y; y.ask(x->q, I_QUEUE2); return get<bool>(y, 6); }, &both, 0, NULL);
    CHECK(pump([&] { return both.h.calls == 1; })); WaitForSingleObject(t, 5000); DWORD code = 9; GetExitCodeThread(t, &code); IS(code, 0); CloseHandle(t);
    // The end: a deferral holds it up, what is added meanwhile still runs, and then nothing more is taken.
    P d; order.clear(); Handler starting([&](void *a, void *e) { CHECK(a == q.p); OBJECT(e, L"Windows.System.DispatcherQueueShutdownStartingEventArgs"); order += 's'; OK(call(e, 6, d.to())); bool b; OK(call(q, 7, &normal, &b)); CHECK(b); }), completed([&](void *a, void *) { CHECK(a == q.p); order += 'c'; });
    INT64 one, three; OK(call(q, 9, &starting, &one)); OK(call(q, 11, &completed, &three)); P end; OK(call(c, 7, end.to())); OBJECT(end, L"Windows.Foundation.IAsyncAction"); IS(status(end), 0); CHECK(order.empty());
    Handler &done = kept_handler([&](void *a, void *b) { CHECK(a == end.p); IS((INT_PTR)b, 1); order += 'd'; }); OK(call(end, 6, &done));
    CHECK(pump([&] { return order == "sn"; })); ULONGLONG until = GetTickCount64() + 200; pump([&] { return GetTickCount64() > until; }); CHECK(order == "sn"); IS(status(end), 0);
    OK(call(d, 6)); CHECK(pump([&] { return order.size() == 4; })); CHECK(order == "sncd"); IS(status(end), 1); OK(call(end, 8));
    ok = true; OK(call(q, 7, &normal, &ok)); CHECK(!ok); OK(call(s, 6, again.to())); CHECK(!again.p);
    P late; OK(call(c, 7, late.to())); IS(status(late), 1);
    for (P *p : { &two, &d }) { release(p->p); p->p = NULL; } release(c.p); c.p = NULL; LAST(q); IS(starting.count, 1); IS(completed.count, 1);
    // Another one after it.
    OK(begin(2, 2, c)); OK(call(c, 6, q.to())); OK(call(q, 7, &normal, &ok)); LONG before = normal.calls; CHECK(pump([&] { return normal.calls > before; })); OK(call(c, 7, end.to())); CHECK(pump([&] { return status(end) == 1; }));
}
static void test_thread() {
    P s, c, q; OK(factory(L"Windows.System.DispatcherQueueController", I_QUEUE_CONTROLLERS, s)); OK(call(s, 6, c.to())); OK(call(c, 6, q.to())); P two; OK(two.ask(q, I_QUEUE2)); CHECK(!get<bool>(two, 6));
    DWORD first = 0, second = 0; bool own = false, here = false; APTTYPE kind = APTTYPE_CURRENT; P qs; OK(factory(L"Windows.System.DispatcherQueue", I_QUEUES, qs));
    Handler a([&](void *, void *) { first = GetCurrentThreadId(); own = get<bool>(two, 6); P x; call(qs, 6, x.to()); here = x.p == q.p; APTTYPEQUALIFIER y; CoGetApartmentType(&kind, &y); }), b([&](void *, void *) { second = GetCurrentThreadId(); });
    bool ok = false; OK(call(q, 7, &a, &ok)); CHECK(ok); OK(call(q, 7, &b, &ok)); CHECK(b.wait(1)); CHECK(first && first == second && first != GetCurrentThreadId()); CHECK(own); CHECK(here); CHECK(kind == APTTYPE_STA || kind == APTTYPE_MAINSTA);
    HANDLE t = OpenThread(SYNCHRONIZE, FALSE, first); P end; OK(call(c, 7, end.to())); Handler &done = kept_handler(); OK(call(end, 6, &done)); CHECK(done.wait(1)); IS(WaitForSingleObject(t, 5000), 0); CloseHandle(t);
    ok = true; OK(call(q, 7, &a, &ok)); CHECK(!ok); IS(a.count, 1);
    OK(begin(1, 0, c)); OK(call(c, 7, end.to())); Handler &e = kept_handler(); OK(call(end, 6, &e)); CHECK(e.wait(1));
    CHECK(FAILED(begin(3, 0, c)));
}
static void test_timers() {
    P s, c, q, t; OK(factory(L"Windows.System.DispatcherQueueController", I_QUEUE_CONTROLLERS, s)); OK(call(s, 6, c.to())); OK(call(c, 6, q.to())); OK(call(q, 6, t.to())); OBJECT(t, L"Windows.System.DispatcherQueueTimer");
    CHECK(get<bool>(t, 9)); CHECK(!get<bool>(t, 8)); IS(get<INT64>(t, 6), 0); OK(call(t, 7, (INT64)300000)); IS(get<INT64>(t, 6), 300000);
    void *from = NULL; Handler tick([&](void *a, void *) { from = a; }); INT64 token; OK(call(t, 13, &tick, &token)); Sleep(80); IS(tick.calls, 0);
    ULONGLONG began = GetTickCount64(); OK(call(t, 11)); CHECK(get<bool>(t, 8)); CHECK(tick.wait(4)); ULONGLONG took = GetTickCount64() - began; CHECK(took >= 110 && took < 1500); CHECK(from == t.p);
    OK(call(t, 12)); CHECK(!get<bool>(t, 8)); Sleep(30); LONG n = tick.calls; Sleep(150); IS(tick.calls, n);
    // Once.
    OK(call(t, 10, false)); CHECK(!get<bool>(t, 9)); OK(call(t, 11)); CHECK(tick.wait(n + 1)); Sleep(150); IS(tick.calls, n + 1); CHECK(!get<bool>(t, 8));
    IS(call(t, 7, (INT64)-1), E_INVALIDARG);
    // The queue's end stops it.
    OK(call(t, 10, true)); OK(call(t, 11)); P end; OK(call(c, 7, end.to())); Handler &done = kept_handler(); OK(call(end, 6, &done)); CHECK(done.wait(1)); CHECK(!get<bool>(t, 8)); n = tick.calls; Sleep(100); IS(tick.calls, n);
    OK(call(t, 14, token)); IS(tick.count, 1);
}

static const Test tests[] = { { "own", test_own }, { "thread", test_thread }, { "timers", test_timers } };
MAIN_RT(tests)
