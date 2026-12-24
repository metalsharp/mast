// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/winrt/gaming.cpp: Windows.Gaming.Input, with the controllers of the file `pads` beside the program, which MAST_PADS names.
#include "winrt.h"
#include <math.h>

struct Vibration { double left, right, left_trigger, right_trigger; };
struct Reading { UINT64 time; UINT32 buttons; double left, right, lx, ly, rx, ry; };
struct Navigation { UINT64 time; UINT32 required, optional; };
#define ABOUT(x, v) do { double a_ = (x), b_ = (v); if (fabs(a_ - b_) > 0.0001) { printf("  line %d: %s is %f, not %f\n", __LINE__, #x, a_, b_); failures++; } } while (0)

static void pads(const char *text) {
    // The bridge must not see half of it.
    FILE *f = fopen("pads.new", "wb"); if (!f) { fail("the pads' file", __LINE__, 0); return; }
    fputs(text, f); fclose(f);
    CHECK(MoveFileExA("pads.new", "pads", MOVEFILE_REPLACE_EXISTING));
}
static std::string motors() {
    FILE *f = fopen("pads.motors", "rb"); if (!f) return "";
    char b[4096]; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f);
    std::string s = b; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    size_t k = s.rfind('\n'); return k == std::string::npos ? s : s.substr(k + 1);
}
template <class F> static bool until(F f) { for (int i = 0; i < 500; i++) { if (f()) return true; Sleep(10); } return false; }
static UINT32 count(void *statics) { P l; OK(call(statics, 10, l.to())); return get<UINT32>(l, 7); }

static void test_gamepad() {
    pads("0 0 0 0 0 0 0 0\n");
    P f; OK(factory(L"Windows.Gaming.Input.Gamepad", I_GAMEPADS, f));
    OBJECT(f, L"Windows.Gaming.Input.Gamepad");
    CHECK(until([&] { return count(f) == 1; }));
    P list; OK(call(f, 10, list.to()));
    OBJECT(list, L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.Input.Gamepad>");
    P view; OK(view.ask(list, VIEW_GAMEPAD));
    IS(((IUnknown *)(void *)list)->QueryInterface(VIEW_RAW, (void **)view.to()), E_NOINTERFACE);
    P pad; OK(call(list, 6, 0u, pad.to()));
    OBJECT(pad, L"Windows.Gaming.Input.Gamepad");
    P none; IS(call(list, 6, 1u, none.to()), BOUNDS); CHECK(!none.p);
    // The same controller is the same object, so a program can look for it in the list.
    P again, other; OK(call(f, 10, again.to())); OK(call(again, 6, 0u, other.to())); CHECK(other.p == pad.p);
    UINT32 at = 9; bool found = false; OK(call(list, 8, pad.p, &at, &found)); CHECK(found && at == 0);
    OK(call(list, 8, f.p, &at, &found)); CHECK(!found);
    void *many[3] = {}; UINT32 n = 9; OK(call(list, 9, 0u, 3u, many, &n)); IS(n, 1); CHECK(many[0] == pad.p); release(many[0]);
    P all, it; OK(all.ask(list, ITERABLE_GAMEPAD)); OK(call(all, 6, it.to()));
    OBJECT(it, L"Windows.Foundation.Collections.IIterator`1<Windows.Gaming.Input.Gamepad>");
    CHECK(get<bool>(it, 7)); P first; OK(call(it, 6, first.to())); CHECK(first.p == pad.p);
    bool more = true; OK(call(it, 8, &more)); CHECK(!more); IS(call(it, 6, first.to()), BOUNDS);

    Reading r = get<Reading>(pad, 8);
    IS(r.buttons, 0); ABOUT(r.lx, 0); UINT64 before = r.time;
    // A, right shoulder and up; both triggers and all axes to their ends.
    pads("0 1201 255 51 32767 -32768 0 16384\n");
    CHECK(until([&] { r = get<Reading>(pad, 8); return r.buttons != 0; }));
    // GamepadButtons: Menu 1, View 2, A 4, B 8, X 10, Y 20, up 40, down 80, left 100, right 200, shoulders 400 and 800, sticks 1000 and 2000.
    IS(r.buttons, 0x4 | 0x40 | 0x800);
    ABOUT(r.left, 1); ABOUT(r.right, 0.2); ABOUT(r.lx, 1); ABOUT(r.ly, -1); ABOUT(r.rx, 0); ABOUT(r.ry, 0.50001);
    CHECK(r.time > before);
    pads("0 e1fe 0 0 0 0 0 0\n");
    CHECK(until([&] { r = get<Reading>(pad, 8); return r.buttons != 0x844; }));
    IS(r.buttons, 0x1 | 0x2 | 0x8 | 0x10 | 0x20 | 0x80 | 0x100 | 0x200 | 0x400 | 0x1000 | 0x2000);

    P two; OK(two.ask(pad, I_GAMEPAD2));
    int label = 0; OK(call(two, 6, 4u, &label)); IS(label, 9); OK(call(two, 6, 1u, &label)); IS(label, 2); OK(call(two, 6, 0x10000000u, &label)); IS(label, 0);
    P of; OK(of.ask(pad, I_CONTROLLER));
    P s2, same; OK(factory(L"Windows.Gaming.Input.Gamepad", I_GAMEPADS2, s2)); OK(call(s2, 6, of.p, same.to())); CHECK(same.p == pad.p);
    P headset; OK(call(of, 12, headset.to())); CHECK(!headset.p);
    P battery, report; OK(battery.ask(pad, I_BATTERY)); OK(call(battery, 6, report.to())); CHECK(!report.p);
}
static void test_motors() {
    pads("0 0 0 0 0 0 0 0\n");
    P f; OK(factory(L"Windows.Gaming.Input.Gamepad", I_GAMEPADS, f));
    CHECK(until([&] { return count(f) == 1; }));
    P list, pad; OK(call(f, 10, list.to())); OK(call(list, 6, 0u, pad.to()));
    Vibration v = { 1, 0.5, 0.25, 0 };
    OK(call(pad, 7, v));
    v = {}; OK(call(pad, 6, &v)); ABOUT(v.left, 1); ABOUT(v.right, 0.5); ABOUT(v.left_trigger, 0.25); ABOUT(v.right_trigger, 0);
    CHECK(until([] { return motors() == "0 65535 32767"; }));
    OK(call(pad, 7, Vibration{}));
    CHECK(until([] { return motors() == "0 0 0"; }));
}
static void test_events() {
    pads("0 0 0 0 0 0 0 0\n");
    P f; OK(factory(L"Windows.Gaming.Input.Gamepad", I_GAMEPADS, f));
    CHECK(until([&] { return count(f) == 1; }));
    P list, pad; OK(call(f, 10, list.to())); OK(call(list, 6, 0u, pad.to()));
    void *came = NULL, *went = NULL, *sender = (void *)1; DWORD thread = 0;
    Handler added([&](void *a, void *b) { sender = a; came = b; thread = GetCurrentThreadId(); }), removed([&](void *, void *b) { went = b; });
    INT64 one = 0, two = 0;
    // One that is there already is told of too.
    OK(call(f, 6, &added, &one)); OK(call(f, 8, &removed, &two));
    CHECK(one && two && one != two);
    CHECK(added.wait(1)); CHECK(came == pad.p); CHECK(!sender); CHECK(thread != GetCurrentThreadId());
    pads("0 0 0 0 0 0 0 0\n2 1000 0 0 0 0 0 0\n");
    CHECK(added.wait(2)); CHECK(came != pad.p); IS(count(f), 2);
    IS(removed.calls, 0);
    pads("2 1000 0 0 0 0 0 0\n");
    CHECK(removed.wait(1)); CHECK(went == pad.p); IS(count(f), 1);
    // The object stays one, and reports nothing pressed.
    Reading r = get<Reading>(pad, 8); IS(r.buttons, 0);
    P s2, of, same; OK(factory(L"Windows.Gaming.Input.Gamepad", I_GAMEPADS2, s2)); OK(of.ask(pad, I_CONTROLLER)); OK(call(s2, 6, of.p, same.to())); CHECK(!same.p);
    OK(call(f, 7, one)); OK(call(f, 9, two));
    IS(added.count, 1); IS(removed.count, 1);
    IS(added.calls, 2);
    pads("0 0 0 0 0 0 0 0\n"); CHECK(until([&] { return count(f) == 1; })); Sleep(300); IS(added.calls, 2); IS(removed.calls, 1);
    OK(call(f, 7, one));
}
static void test_raw() {
    pads("0 5009 255 0 -32768 32767 0 0\n");
    P f; OK(factory(L"Windows.Gaming.Input.RawGameController", I_RAWS, f));
    CHECK(until([&] { return count(f) == 1; }));
    P list, raw; OK(call(f, 10, list.to())); OK(call(list, 6, 0u, raw.to()));
    OBJECT(raw, L"Windows.Gaming.Input.RawGameController");
    IS(get<int>(raw, 6), 6); IS(get<int>(raw, 7), 10); IS(get<int>(raw, 11), 1); IS(get<UINT16>(raw, 9), 0x28E); IS(get<UINT16>(raw, 10), 0x45E);
    P none; OK(call(raw, 8, none.to())); OBJECT(none, L"Windows.Foundation.Collections.IVectorView`1<Windows.Gaming.Input.ForceFeedback.ForceFeedbackMotor>"); IS(get<UINT32>(none, 7), 0);
    int label = 0; OK(call(raw, 12, 0, &label)); IS(label, 9); OK(call(raw, 12, 3, &label)); IS(label, 12); IS(call(raw, 12, 10, &label), E_INVALIDARG);
    int kind = 9; OK(call(raw, 14, 0, &kind)); IS(kind, 2); IS(call(raw, 14, 1, &kind), E_INVALIDARG);
    bool buttons[10]; int cross[1] = { 9 }; double axes[6]; UINT64 time = 0;
    CHECK(until([&] { OK(call(raw, 13, 10u, buttons, 1u, cross, 6u, axes, &time)); return buttons[0]; }));
    // A and X; up and right, which is GameControllerSwitchPosition's UpRight.
    CHECK(buttons[0] && !buttons[1] && buttons[2] && !buttons[3]); IS(cross[0], 2);
    ABOUT(axes[0], 0); ABOUT(axes[1], 0); ABOUT(axes[4], 1); ABOUT(axes[5], 0); CHECK(time != 0);
    axes[1] = 7; OK(call(raw, 13, 0u, (bool *)NULL, 0u, (int *)NULL, 1u, axes, &time)); ABOUT(axes[1], 7);
    P two; OK(two.ask(raw, I_RAW2)); CHECK(!words(two, 7).empty()); CHECK(!words(two, 8).empty());
    P haptics; OK(call(two, 6, haptics.to())); IS(get<UINT32>(haptics, 7), 0);
    // The same controller as a gamepad and back.
    P s2, of, pad; OK(factory(L"Windows.Gaming.Input.Gamepad", I_GAMEPADS2, s2)); OK(of.ask(raw, I_CONTROLLER)); OK(call(s2, 6, of.p, pad.to())); CHECK(pad.p);
    if (!pad.p) return;
    P back; OK(of.ask(pad, I_CONTROLLER)); OK(call(f, 11, of.p, back.to())); CHECK(back.p == raw.p);
}
static void test_others() {
    pads("");
    P f; OK(factory(L"Windows.Gaming.Input.UINavigationController", I_NAVIGATIONS, f));
    CHECK(until([&] { return count(f) == 0; }));
    pads("1 9000 0 0 0 0 -32768 32767\n");
    CHECK(until([&] { return count(f) == 1; }));
    P list, one; OK(call(f, 10, list.to())); OK(call(list, 6, 0u, one.to()));
    OBJECT(one, L"Windows.Gaming.Input.UINavigationController");
    Navigation n = {}; CHECK(until([&] { n = get<Navigation>(one, 6); return n.required != 0; }));
    // Accept; Context2, and the right stick up and to the left.
    IS(n.required, 4); IS(n.optional, 0x2 | 0x100 | 0x400);
    int label = 0; OK(call(one, 8, 4u, &label)); IS(label, 9); OK(call(one, 7, 1u, &label)); IS(label, 11);
    static const struct { const wchar_t *name; const GUID *iid, *view; } empty[] = {
        { L"Windows.Gaming.Input.ArcadeStick", &I_ARCADES, &VIEW_ARCADE }, { L"Windows.Gaming.Input.FlightStick", &I_FLIGHTS, &VIEW_FLIGHT }, { L"Windows.Gaming.Input.RacingWheel", &I_WHEELS, &VIEW_WHEEL } };
    for (auto &e : empty) {
        P s, l, v, i; OK(factory(e.name, *e.iid, s)); IS(count(s), 0); OK(call(s, 10, l.to())); OK(v.ask(l, *e.view));
        void *o; IS(call(l, 6, 0u, &o), BOUNDS);
        Handler h; INT64 token = 0; OK(call(s, 6, &h, &token)); CHECK(token); OK(call(s, 7, token)); IS(h.count, 1);
    }
}

static const Test tests[] = { { "gamepad", test_gamepad }, { "motors", test_motors }, { "events", test_events }, { "raw", test_raw }, { "others", test_others } };
MAIN_RT(tests)
