// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// xinput1_1.dll to xinput1_4.dll, xinput9_1_0.dll and xinputuap.dll, from Microsoft's documentation of xinput.h. The two
// functions that only have an ordinal, 100 and 108, are as programs that call them, SDL for one, declare them.
#include <algorithm>
#include <mutex>
#include "input.hpp"

namespace {

constexpr DWORD SUCCESS = 0, BAD_ARGUMENTS = 160, NOT_CONNECTED = 1167, EMPTY = 4306;
struct GAMEPAD { WORD buttons; BYTE left, right; int16_t lx, ly, rx, ry; };
struct STATE { DWORD packet; GAMEPAD pad; };
struct VIBRATION { WORD left, right; };
struct CAPABILITIES { BYTE type, subtype; WORD flags; GAMEPAD pad; VIBRATION motors; };
struct CAPABILITIES_EX { CAPABILITIES basic; WORD vendor, product, version, unknown; DWORD more; };
struct BATTERY { BYTE type, level; };
struct KEYSTROKE { WORD key, character, flags; BYTE user, hid; };
static_assert(sizeof(STATE) == 16 && sizeof(CAPABILITIES) == 20 && sizeof(CAPABILITIES_EX) == 32 && sizeof(KEYSTROKE) == 8);

std::atomic<bool> enabled{true};
VIBRATION wanted[pads::MOST];

DWORD get(DWORD user, STATE *out, WORD mask) {
    if (!out || user >= pads::MOST) return BAD_ARGUMENTS;
    pads::State s;
    uint32_t packet;
    if (!pads::state(user, s, &packet)) return NOT_CONNECTED;
    if (!enabled) s = {};
    *out = { packet, { static_cast<WORD>(s.buttons & mask), s.left, s.right, s.lx, s.ly, s.rx, s.ry } };
    return SUCCESS;
}
DWORD XInputGetState(DWORD user, STATE *out) { return get(user, out, 0xF3FF); }
DWORD XInputGetStateEx(DWORD user, STATE *out) { return get(user, out, 0xF7FF); }
DWORD XInputSetState(DWORD user, VIBRATION *v) {
    if (!v || user >= pads::MOST) return BAD_ARGUMENTS;
    pads::State s;
    if (!pads::state(user, s)) return NOT_CONNECTED;
    wanted[user] = *v;
    if (enabled) pads::rumble(user, v->left, v->right);
    return SUCCESS;
}
void XInputEnable(BOOL on) {
    enabled = on != 0;
    for (DWORD i = 0; i < pads::MOST; i++) pads::rumble(i, on ? wanted[i].left : 0, on ? wanted[i].right : 0);
}
DWORD XInputGetCapabilities(DWORD user, DWORD flags, CAPABILITIES *out) {
    if (!out || user >= pads::MOST || flags & ~1u) return BAD_ARGUMENTS;
    pads::Info i;
    if (!pads::info(user, i)) return NOT_CONNECTED;
    // A gamepad (1, 1), with both motors, and the resolution of each control.
    *out = { 1, 1, static_cast<WORD>((i.rumbles ? 1 : 0) | (i.wireless ? 2 : 0)), { 0xF3FF, 0xFF, 0xFF, -64, -64, -64, -64 }, { static_cast<WORD>(i.rumbles ? 0xFF : 0), static_cast<WORD>(i.rumbles ? 0xFF : 0) } };
    return SUCCESS;
}
DWORD XInputGetCapabilitiesEx(DWORD, DWORD user, DWORD flags, CAPABILITIES_EX *out) {
    if (!out) return BAD_ARGUMENTS;
    *out = {};
    if (DWORD r = XInputGetCapabilities(user, flags, &out->basic)) return r;
    out->vendor = PAD_VENDOR;
    out->product = PAD_PRODUCT;
    out->version = PAD_VERSION;
    return SUCCESS;
}
DWORD XInputGetBatteryInformation(DWORD user, BYTE device, BATTERY *out) {
    if (!out || user >= pads::MOST || device > 1) return BAD_ARGUMENTS;
    *out = {};
    pads::Info i;
    if (!pads::info(user, i)) return NOT_CONNECTED;
    if (device == 1) return SUCCESS;        // no headset: disconnected
    if (!i.wireless || i.battery < 0) *out = { 1, 3 };      // on a wire, full
    else *out = { 3, static_cast<BYTE>(i.battery < 10 ? 0 : i.battery < 40 ? 1 : i.battery < 70 ? 2 : 3) };
    return SUCCESS;
}
DWORD XInputGetDSoundAudioDeviceGuids(DWORD user, GUID *render, GUID *capture) {
    if (!render || !capture || user >= pads::MOST) return BAD_ARGUMENTS;
    pads::State s;
    if (!pads::state(user, s)) return NOT_CONNECTED;
    *render = *capture = GUID_NULL;
    return SUCCESS;
}
DWORD XInputGetAudioDeviceIds(DWORD user, WCHAR *render, UINT *render_count, WCHAR *capture, UINT *capture_count) {
    if (user >= pads::MOST) return BAD_ARGUMENTS;
    pads::State s;
    if (!pads::state(user, s)) return NOT_CONNECTED;
    if (render_count) { if (render && *render_count) *render = 0; *render_count = 0; }
    if (capture_count) { if (capture && *capture_count) *capture = 0; *capture_count = 0; }
    return SUCCESS;
}

// Keystrokes: the buttons, the triggers past their threshold, and the sticks in eight directions. A key that is held
// repeats after 400 ms, each 100 ms.
constexpr WORD LEFT_KEYS[9] = { 0x5820, 0x5825, 0x5822, 0x5826, 0x5821, 0x5827, 0x5823, 0x5824, 0 };   // from up, clockwise
struct Key { uint32_t bit; WORD key; };
constexpr Key KEYS[] = { { 0x1000, 0x5800 }, { 0x2000, 0x5801 }, { 0x4000, 0x5802 }, { 0x8000, 0x5803 }, { 0x200, 0x5804 }, { 0x100, 0x5805 }, { 0x10000, 0x5806 }, { 0x20000, 0x5807 },
    { 1, 0x5810 }, { 2, 0x5811 }, { 4, 0x5812 }, { 8, 0x5813 }, { 0x10, 0x5814 }, { 0x20, 0x5815 }, { 0x40, 0x5816 }, { 0x80, 0x5817 } };
struct Held { uint32_t buttons = 0; WORD sticks[2] = {}; WORD last = 0; uint64_t repeat = 0; } held[pads::MOST];
std::mutex keys_lock;
WORD direction(int x, int y, int dead, WORD base) {
    if (std::abs(x) <= dead && std::abs(y) <= dead) return 0;
    // An eighth of the circle for each: tan(22.5 degrees) is about 53/128.
    bool h = std::abs(x) * 128 > std::abs(y) * 53, v = std::abs(y) * 128 > std::abs(x) * 53;
    int i = v && y > 0 ? (h ? (x > 0 ? 1 : 7) : 0) : v ? (h ? (x > 0 ? 3 : 5) : 4) : x > 0 ? 2 : 6;
    return static_cast<WORD>(LEFT_KEYS[i] + base);
}
bool keystroke(DWORD user, KEYSTROKE *out) {
    pads::State s;
    auto &h = held[user];
    bool there = pads::state(user, s);
    if (!enabled) s = {};
    uint32_t now = s.buttons | (s.left > 30 ? 0x10000 : 0) | (s.right > 30 ? 0x20000 : 0);
    if (!there && !h.buttons && !h.sticks[0] && !h.sticks[1]) return false;
    uint64_t time = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000;
    auto give = [&](WORD key, WORD flags) { *out = { key, 0, flags, static_cast<BYTE>(user), 0 }; if (flags & 1) { h.last = key; h.repeat = time + (flags & 4 ? 100 : 400); } else if (h.last == key) h.last = 0; return true; };
    for (auto &k : KEYS) if ((now ^ h.buttons) & k.bit) { h.buttons ^= k.bit; return give(k.key, now & k.bit ? 1 : 2); }
    WORD sticks[2] = { direction(s.lx, s.ly, 7849, 0), direction(s.rx, s.ry, 8689, 0x10) };
    for (int i = 0; i < 2; i++) if (sticks[i] != h.sticks[i]) {
        if (WORD was = h.sticks[i]) { h.sticks[i] = 0; return give(was, 2); }
        h.sticks[i] = sticks[i];
        return give(sticks[i], 1);
    }
    return h.last && time >= h.repeat && give(h.last, 5);
}
DWORD XInputGetKeystroke(DWORD user, DWORD, KEYSTROKE *out) {
    if (!out || (user >= pads::MOST && user != 0xFF)) return BAD_ARGUMENTS;
    std::lock_guard g(keys_lock);
    pads::State s;
    bool any = false;
    for (DWORD i = user == 0xFF ? 0 : user; i < (user == 0xFF ? pads::MOST : user + 1); i++) {
        any |= pads::state(i, s);
        if (keystroke(i, out)) return SUCCESS;
    }
    return any ? EMPTY : NOT_CONNECTED;
}

constexpr mbi_export at(uint32_t ordinal, mbi_export e) { e.ordinal = ordinal; return e; }
#define COMMON at(2, MBI_EXPORT(XInputGetState, XInputGetState)), at(3, MBI_EXPORT(XInputSetState, XInputSetState)), at(4, MBI_EXPORT(XInputGetCapabilities, XInputGetCapabilities))
const mbi_export v1[] = { COMMON, at(5, MBI_EXPORT(XInputEnable, XInputEnable)), at(6, MBI_EXPORT(XInputGetDSoundAudioDeviceGuids, XInputGetDSoundAudioDeviceGuids)) };
const mbi_export v3[] = { COMMON, at(5, MBI_EXPORT(XInputEnable, XInputEnable)), at(6, MBI_EXPORT(XInputGetDSoundAudioDeviceGuids, XInputGetDSoundAudioDeviceGuids)),
    at(7, MBI_EXPORT(XInputGetBatteryInformation, XInputGetBatteryInformation)), at(8, MBI_EXPORT(XInputGetKeystroke, XInputGetKeystroke)), at(100, mbi::row(nullptr, XInputGetStateEx)) };
const mbi_export v4[] = { COMMON, at(5, MBI_EXPORT(XInputEnable, XInputEnable)), at(7, MBI_EXPORT(XInputGetBatteryInformation, XInputGetBatteryInformation)),
    at(8, MBI_EXPORT(XInputGetKeystroke, XInputGetKeystroke)), at(10, MBI_EXPORT(XInputGetAudioDeviceIds, XInputGetAudioDeviceIds)), at(100, mbi::row(nullptr, XInputGetStateEx)), at(108, mbi::row(nullptr, XInputGetCapabilitiesEx)) };
const mbi_export v9[] = { COMMON, at(5, MBI_EXPORT(XInputGetDSoundAudioDeviceGuids, XInputGetDSoundAudioDeviceGuids)) };

} // namespace

std::vector<mbi_module> xinput_modules() {
    return { { "xinput1_1.dll", v1, std::size(v1), "9.12.589.0" }, { "xinput1_2.dll", v1, std::size(v1), "9.14.701.0" }, { "xinput1_3.dll", v3, std::size(v3), "9.18.944.0" },
        { "xinput1_4.dll", v4, std::size(v4), "10.0.19041.1" }, { "xinputuap.dll", v4, std::size(v4), "10.0.19041.1" }, { "xinput9_1_0.dll", v9, std::size(v9), "10.0.19041.1" } };
}
