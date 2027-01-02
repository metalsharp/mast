// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The keyboard, the mouse and the pads as sources of controls, see input.hpp.
#include <dispatch/dispatch.h>
#include <time.h>
#include "sources.hpp"
#include "wheel.hpp"

DWORD tick_count() { return static_cast<DWORD>(clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 1000000); }

void Source::set(const std::vector<Change> &changes, uint64_t ticks) {
    // `telling` keeps the changes in their order for each listener, and unlisten from coming back while one is told.
    std::lock_guard t(telling);
    std::vector<Change> real;
    std::vector<Listener> to;
    {
        std::lock_guard g(lock);
        state.resize(controls.size());
        for (auto &c : changes) {
            if (c.control >= controls.size()) continue;
            if (controls[c.control].relative) { if (c.value) real.push_back(c); continue; }
            if (state[c.control] == c.value) continue;
            state[c.control] = c.value;
            real.push_back(c);
        }
        for (auto &[n, l] : listeners) to.push_back(l);
    }
    if (!real.empty()) for (auto &l : to) l(real, static_cast<DWORD>(ticks / 10000));
}

namespace {

constexpr GUID SYS_MOUSE = mbi::guid_of("6F1D2B60-D5A0-11CF-BFC7-444553540000"), SYS_KEYBOARD = mbi::guid_of("6F1D2B61-D5A0-11CF-BFC7-444553540000");

class Keyboard final : public Source {
    uint32_t which[256];
public:
    Keyboard() {
        kind = keyboard; name = "Keyboard"; instance = product = SYS_KEYBOARD; usage = 6;
        // The keys of a keyboard with 104 keys and what laptops add, by the codes that DirectInput gives them: the scan
        // code, with 0x80 for the prefix.
        static const BYTE extended[] = { 0x90, 0x99, 0x9C, 0x9D, 0xA0, 0xA1, 0xA2, 0xA4, 0xAE, 0xB0, 0xB2, 0xB3, 0xB5, 0xB7, 0xB8, 0xC5, 0xC7, 0xC8, 0xC9, 0xCB, 0xCD, 0xCF, 0xD0, 0xD1, 0xD2, 0xD3, 0xDB, 0xDC, 0xDD };
        std::vector<int> codes;
        for (int c = 1; c <= 0x58; c++) if (c != 0x54 && c != 0x55) codes.push_back(c);
        for (int c : { 0x64, 0x65, 0x66, 0x70, 0x73, 0x79, 0x7B, 0x7D, 0x8D }) codes.push_back(c);
        for (int c : extended) codes.push_back(c);
        for (auto &w : which) w = ~0u;
        for (int c : codes) { which[c] = static_cast<uint32_t>(controls.size()); controls.push_back({ Control::button, false, 7, 0, static_cast<WORD>(c), 0, 1, key_name(c) }); }
        state.resize(controls.size());
    }
    void key(uint32_t scan, bool down, uint64_t time) {
        uint32_t code = (scan & 0x7F) | (scan & 0x100 ? 0x80 : 0);
        if (which[code] != ~0u) set({ { which[code], down } }, time);
    }
    void release() { std::vector<Change> c; for (uint32_t i = 0; i < controls.size(); i++) c.push_back({ i, 0 }); set(c, clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100); }
private:
    // As user32 names the key.
    static std::string key_name(int code) {
        static const mbi_addr f = program_function("user32.dll", "GetKeyNameTextA");
        char text[64] = {};
        uint64_t a[] = { static_cast<uint64_t>((code & 0x7F) << 16 | (code & 0x80 ? 1 << 24 : 0)), reinterpret_cast<uint64_t>(text), sizeof text };
        if (f && static_cast<int>(host->call_program(f, "ii{out:u8*2}i", a)) > 0) return text;
        snprintf(text, sizeof text, "Key %02X", code);
        return text;
    }
};
class Mouse final : public Source {
public:
    Mouse() {
        kind = mouse; name = "Mouse"; instance = product = SYS_MOUSE; usage = 2;
        controls = { { Control::axis, true, 1, 0x30, 0, -1, -1, "X-axis" }, { Control::axis, true, 1, 0x31, 1, -1, -1, "Y-axis" }, { Control::axis, true, 1, 0x38, 2, -1, -1, "Wheel" } };
        for (WORD i = 0; i < 5; i++) controls.push_back({ Control::button, false, 9, static_cast<WORD>(i + 1), static_cast<WORD>(i + 3), 0, 1, "Button " + std::to_string(i) });
        state.resize(controls.size());
    }
    void release() { set({ { 3, 0 }, { 4, 0 }, { 5, 0 }, { 6, 0 }, { 7, 0 } }, clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100); }
};
std::shared_ptr<Keyboard> the_keyboard;
std::shared_ptr<Mouse> the_mouse;
dispatch_queue_t queue;

// What the host says of the keyboard and the mouse, on its own thread, is handled on another one.
void input(void *, const mbi_input *from) {
    auto *i = new mbi_input(*from);
    dispatch_async_f(queue, i, [](void *p) {
        std::unique_ptr<mbi_input> i(static_cast<mbi_input *>(p));
        switch (i->kind) {
        case MBI_INPUT_KEY: the_keyboard->key(i->code, i->down != 0, i->time); break;
        case MBI_INPUT_MOVE: the_mouse->set({ { 0, i->x }, { 1, i->y } }, i->time); break;
        case MBI_INPUT_BUTTON: if (i->code < 5) the_mouse->set({ { 3 + i->code, i->down != 0 } }, i->time); break;
        case MBI_INPUT_WHEEL: the_mouse->set({ { 2, i->y } }, i->time); break;
        }
    });
}

GUID product_of(WORD vendor, WORD model) { GUID g = mbi::guid_of("00000000-0000-0000-0000-504944564944"); g.a = static_cast<uint32_t>(model) << 16 | vendor; return g; }

// A pad as DirectInput shows Microsoft's controller: both triggers are one axis, ten buttons, and the cross is a hat.
class Pad final : public Source {
public:
    Pad(uint32_t place, const pads::Info &i) {
        kind = pad; name = "Controller (XBOX 360 For Windows)"; vendor = PAD_VENDOR; model = PAD_PRODUCT; product = product_of(vendor, model); number = static_cast<int>(place);
        instance = mbi::guid_of("00000000-7061-6400-8000-4D6173740000");
        instance.a = static_cast<uint32_t>(i.identity ^ i.identity >> 32);
        instance.d[7] = static_cast<uint8_t>(place);
        static const char *const axes[] = { "X Axis", "Y Axis", "Z Axis", "X Rotation", "Y Rotation" };
        for (WORD a = 0; a < 5; a++) controls.push_back({ Control::axis, false, 1, static_cast<WORD>(0x30 + a), a, 0, 0xFFFF, axes[a] });
        for (WORD b = 0; b < 10; b++) controls.push_back({ Control::button, false, 9, static_cast<WORD>(b + 1), b, 0, 1, "Button " + std::to_string(b) });
        controls.push_back({ Control::pov, false, 1, 0x39, 0, 0, 31500, "Hat Switch" });
        state.resize(controls.size());
        state[15] = -1;
        for (int a = 0; a < 5; a++) state[static_cast<size_t>(a)] = 0x7FFF;
        rumbles = i.rumbles;
    }
    void rumble(uint16_t low, uint16_t high) override { if (there()) pads::rumble(static_cast<uint32_t>(number), low, high); }
    void take(const pads::State &s) {
        std::vector<Change> c = { { 0, s.lx + 32768 }, { 1, 32767 - s.ly }, { 2, std::clamp(32767 + (s.left - s.right) * 128, 0, 65535) }, { 3, s.rx + 32768 }, { 4, 32767 - s.ry } };
        static const uint16_t order[10] = { pads::A, pads::B, pads::X, pads::Y, pads::LEFT_SHOULDER, pads::RIGHT_SHOULDER, pads::BACK, pads::START, pads::LEFT_STICK, pads::RIGHT_STICK };
        for (uint32_t b = 0; b < 10; b++) c.push_back({ 5 + b, (s.buttons & order[b]) != 0 });
        static const LONG hat[16] = { -1, 0, 18000, -1, 27000, 31500, 22500, 27000, 9000, 4500, 13500, 9000, -1, 0, 18000, -1 };
        c.push_back({ 15, hat[s.buttons & 15] });
        set(c, clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100);
    }
};
std::mutex pads_lock;
std::shared_ptr<Pad> the_pads[pads::MOST];
std::shared_ptr<Pad> new_pad(uint32_t i, const pads::Info &info) { return std::static_pointer_cast<Pad>(returned(std::make_shared<Pad>(i, info))); }

} // namespace

GUID source_product(WORD vendor, WORD model) { return product_of(vendor, model); }

std::shared_ptr<Wheel> Source::driver() { auto w = unasked_driver(); return w && w->ready() ? w : nullptr; }
int Source::motor_of(uint32_t c) {
    if (c >= controls.size() || controls[c].kind != Control::axis) return -1;
    if (rumbles) return c < 2 ? static_cast<int>(c) : -1;
    auto w = driver();
    return w ? w->axis(controls[c].page, controls[c].usage) : -1;
}

std::shared_ptr<Source> returned(std::shared_ptr<Source> made) {
    static std::mutex m;
    static std::vector<std::weak_ptr<Source>> all;
    std::lock_guard g(m);
    std::erase_if(all, [](auto &w) { return w.expired(); });
    auto same = [&](const Source &s) {
        return !s.there() && s.instance == made->instance && s.product == made->product && s.kind == made->kind && s.rumbles == made->rumbles &&
            std::equal(s.controls.begin(), s.controls.end(), made->controls.begin(), made->controls.end(), [](const Control &a, const Control &b) { return a.kind == b.kind && a.usage == b.usage && a.page == b.page && a.min == b.min && a.max == b.max; });
    };
    for (auto &w : all) if (auto s = w.lock(); s && same(*s)) { s->driver(made->unasked_driver()); s->back(); return s; }
    all.push_back(made);
    return made;
}

std::vector<std::shared_ptr<Source>> sources() {
    static std::once_flag once;
    std::call_once(once, [] {
        queue = dispatch_queue_create("mast.input", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
        the_keyboard = std::make_shared<Keyboard>();
        the_mouse = std::make_shared<Mouse>();
        host->input_events(input, nullptr);
        pads::listen([](uint32_t i, bool there, const pads::State &s) {
            std::shared_ptr<Pad> p;
            {
                std::lock_guard g(pads_lock);
                if (!there) { if (the_pads[i]) the_pads[i]->gone(); the_pads[i] = nullptr; return; }
                if (!the_pads[i]) { pads::Info info; if (!pads::info(i, info)) return; the_pads[i] = new_pad(i, info); }
                p = the_pads[i];
            }
            p->take(s);
        });
        for (uint32_t i = 0; i < pads::MOST; i++) {
            pads::State s; pads::Info info;
            if (!pads::state(i, s) || !pads::info(i, info)) continue;
            std::shared_ptr<Pad> p;
            { std::lock_guard g(pads_lock); if (!the_pads[i]) the_pads[i] = new_pad(i, info); p = the_pads[i]; }
            p->take(s);
        }
    });
    std::vector<std::shared_ptr<Source>> all = { the_mouse, the_keyboard };
    { std::lock_guard g(pads_lock); for (auto &p : the_pads) if (p) all.push_back(p); }
    for (auto &s : hid_sources()) all.push_back(s);
    return all;
}
void release_keys() {
    if (queue) dispatch_async(queue, ^{ the_keyboard->release(); the_mouse->release(); });
}
