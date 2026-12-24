// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Which control an action is for, see actions.hpp. A semantic's highest byte is a genre, or says that it is a key of the
// keyboard's (0x81), a part of the mouse (0x82) or a control of any device (0xFF). Bits 8 to 10 are its kind: an axis (2, and
// 3 a relative one), a button (4) or a hat (6). Of an axis, bits 15 to 19 say which one, and the lowest byte the how
// manieth. Of a genre's button the lowest byte is its number from 1, in the order of how much a game needs it, and above
// 0xF0 are those that every genre has: the pause, the menu and the device's own.
#include <algorithm>
#include "actions.hpp"

namespace {

enum : DWORD { X = 1, Y, Z, R, U, V, ACCELERATOR, BRAKE, CLUTCH, SLIDER };
// The axes that stand for one of a semantic's, by HID's usages, the best first.
std::vector<uint32_t> usages(const Source &s, DWORD axis) {
    if (s.kind == Source::wheel) switch (axis) { case X: return { 0x200C8, 0x10030 }; case ACCELERATOR: return { 0x200C4, 0x10031, 0x10032 }; case BRAKE: return { 0x200C5, 0x10035 }; case CLUTCH: return { 0x200C6 }; default: break; }
    switch (axis) {
        case X: return { 0x10030, 0x10033 };
        case Y: return { 0x10031, 0x10034 };
        case Z: return { 0x10032, 0x10036 };
        case R: return { 0x10035, 0x10033 };
        case U: return { 0x10033 };
        case V: return { 0x10034 };
        case ACCELERATOR: return { 0x10032 };       // both triggers of a pad
        case BRAKE: return { 0x10035 };
        case SLIDER: return { 0x10036, 0x10037, 0x10032 };
        default: return {};
    }
}

} // namespace

std::vector<uint32_t> map_actions(const Source &s, const ActionFormat &format) {
    auto &c = s.controls;
    std::vector<uint32_t> of(format.count(), ~0u);
    std::vector<bool> used(c.size());
    bool game = s.kind != Source::mouse && s.kind != Source::keyboard;
    std::vector<uint32_t> buttons, hats;
    for (uint32_t i = 0; i < c.size(); i++) if (c[i].kind == Control::button) buttons.push_back(i); else if (c[i].kind == Control::pov) hats.push_back(i);
    // A pad's Back and Start are for the pause and the menu, and not among the others.
    uint32_t pause = ~0u, menu = ~0u;
    if (s.kind == Source::pad && buttons.size() >= 10) { pause = buttons[6]; menu = buttons[7]; buttons.erase(buttons.begin() + 6, buttons.begin() + 8); }
    auto take = [&](DWORD i, uint32_t control) { if (control == ~0u || used[control]) return false; used[control] = true; of[i] = control; return true; };
    auto find = [&](Control::Kind kind, auto what) { for (uint32_t i = 0; i < c.size(); i++) if (c[i].kind == kind && what(c[i])) return i; return ~0u; };
    for (DWORD i = 0; i < format.count(); i++) {
        auto a = format.action(i);
        DWORD m = a.semantic(), genre = m >> 24, kind = m >> 8 & 7, low = m & 0xFF;
        if (a.flags() & (ACTION_APP_MAPPED | ACTION_APP_NO_MAP)) continue;
        if (genre == 0x81) { if (s.kind == Source::keyboard) take(i, find(Control::button, [&](auto &k) { return k.instance == low; })); continue; }
        if (genre == 0x82) {
            // By the offset in DIMOUSESTATE2.
            if (s.kind == Source::mouse) take(i, kind == 4 ? find(Control::button, [&](auto &k) { return k.instance - 3u + 12 == low; }) : find(Control::axis, [&](auto &k) { return k.instance * 4u == low; }));
            continue;
        }
        if (genre == 0x83 || !game) continue;       // voice
        if (kind == 2 || kind == 3) {
            // The how manieth is among those that are left.
            for (uint32_t u : usages(s, m >> 15 & 31)) if (take(i, find(Control::axis, [&](auto &k) { return (static_cast<uint32_t>(k.page) << 16 | k.usage) == u && !k.relative; }))) break;
        } else if (kind == 6) { if (low >= 1 && low <= hats.size()) take(i, hats[low - 1]); }
        else if (kind == 4) {
            if (genre == 0xFF) { if (low < buttons.size()) take(i, buttons[low]); }
            else if (low == 0xFC) take(i, pause);
            else if (low == 0xFD) take(i, menu);
            else if (low >= 1 && low <= buttons.size()) take(i, buttons[low - 1]);
        }
    }
    return of;
}
