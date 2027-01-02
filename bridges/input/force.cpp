// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectInput's effects, see force.hpp. Every 8 ms the strengths of all that play are added up for the motors: the slow,
// heavy one and the quick, light one. A constant force, a ramp and samples are for both. A wave is for the heavy one if it is
// slow and for the light one if it is quick, and one that is slower than a motor's own turning is followed up and down.
#include <algorithm>
#include <cmath>
#include <dispatch/dispatch.h>
#include "force.hpp"

namespace {

constexpr DWORD INFINITE = 0xFFFFFFFF, NO_BUTTON = 0xFFFFFFFF;
constexpr DWORD OBJECT_IDS = 1, OBJECT_OFFSETS = 2, CARTESIAN = 0x10, POLAR = 0x20, SPHERICAL = 0x40;
constexpr DWORD DURATION = 1, SAMPLE_PERIOD = 2, GAIN = 4, TRIGGER = 8, TRIGGER_REPEAT = 0x10, AXES = 0x20, DIRECTION = 0x40, ENVELOPE = 0x80, SPECIFIC = 0x100, START_DELAY = 0x200, START = 0x20000000, NO_RESTART = 0x40000000, NO_DOWNLOAD = 0x80000000;
constexpr DWORD CONSTANT = 1, RAMP = 2, PERIODIC = 3, CONDITION = 4, CUSTOM = 5;
constexpr GUID force(uint32_t n) { GUID g = mbi::guid_of("13541C20-8E33-11D0-9AD0-00A0C9A06E35"); g.a = 0x13541C20 + n; return g; }

// The program's DIEFFECT, where it is: its pointers have 4 or 8 bytes. The one of version 5 ends before dwStartDelay.
struct View {
    uint8_t *at;
    static size_t p() { return host->narrow ? 4 : 8; }
    static size_t size() { return host->narrow ? 56 : 80; }
    static size_t old_size() { return host->narrow ? 52 : 72; }
    DWORD &number(size_t o) const { return *reinterpret_cast<DWORD *>(at + o); }
    template <class T> T *pointer(size_t o) const { return program_pointer<T>(at + o); }
    bool good() const { return at && (number(0) == size() || number(0) == old_size()); }
    DWORD &flags() const { return number(4); }
    DWORD &duration() const { return number(8); }
    DWORD &sample() const { return number(12); }
    DWORD &gain() const { return number(16); }
    DWORD &button() const { return number(20); }
    DWORD &repeat() const { return number(24); }
    DWORD &count() const { return number(28); }
    DWORD *axes() const { return pointer<DWORD>(32); }
    LONG *directions() const { return pointer<LONG>(32 + p()); }
    DWORD *envelope() const { return pointer<DWORD>(32 + 2 * p()); }
    DWORD &bytes() const { return number(32 + 3 * p()); }
    uint8_t *specific() const { return pointer<uint8_t>(host->narrow ? 48 : 64); }
    bool has_delay() const { return number(0) == size(); }
    DWORD &delay() const { return number(host->narrow ? 52 : 72); }
};

} // namespace

const EffectKind effect_kinds[] = { { force(0), "Constant Force", CONSTANT }, { force(1), "Ramp Force", RAMP }, { force(2), "Square Wave", PERIODIC }, { force(3), "Sine Wave", PERIODIC }, { force(4), "Triangle Wave", PERIODIC },
    { force(5), "Sawtooth Up Wave", PERIODIC }, { force(6), "Sawtooth Down Wave", PERIODIC },
    { force(7), "Spring", CONDITION }, { force(8), "Damper", CONDITION }, { force(9), "Inertia", CONDITION }, { force(10), "Friction", CONDITION }, { force(11), "Custom Force", CUSTOM } };
const size_t effect_kind_count = std::size(effect_kinds);

class Effect final : public Object<IDirectInputEffect> {
public:
    std::shared_ptr<Forces> on;
    GUID id;
    DWORD type, wave;
    // What the program set, and which of it: `known` has DIEP_'s bits.
    DWORD known = 0, duration = INFINITE, sample = 0, gain = 10000, button = NO_BUTTON, repeat = 0, delay = 0, system = CARTESIAN;
    std::vector<uint32_t> axes;
    std::vector<LONG> direction;
    bool shaped = false;
    DWORD envelope[4] = {};             // attack's level and time, fade's level and time
    LONG value[4] = {};                 // the type's own numbers
    std::vector<LONG> samples, conditions;
    DWORD channels = 1;
    // Playing: since when, by the clock of `on`.
    bool loaded = false, playing = false, pressed = false;
    uint32_t block = 0;                 // its place on a wheel, or 0
    uint64_t began = 0, again = 0;
    DWORD iterations = 1;

    Effect(std::shared_ptr<Forces> f, const EffectKind &k) : on(std::move(f)), id(k.id), type(k.type), wave(k.id.a - 0x13541C22) {}
    ~Effect() override { std::lock_guard g(on->lock); unload(); std::erase(on->effects, this); }

    // What a wheel is told. The lock is held.
    Play play() const {
        Play p;
        p.kind = id.a - 0x13541C20;
        p.duration = duration; p.sample = sample; p.gain = gain; p.delay = delay;
        for (auto a : axes) if (int m = on->source->motor_of(a); m >= 0) p.axes.push_back(static_cast<uint32_t>(m));
        // One axis has no angle to another: it is pushed up or down. The second of a stick's points at the person.
        p.angle = direction.size() == 1 ? (direction[0] < 0 ? 18000 : 0) + (p.axes.size() == 1 && p.axes[0] == 1 ? 9000 : 0) : direction.size() > 1 ? angle() : 0;
        p.shaped = shaped;
        memcpy(p.envelope, envelope, sizeof envelope);
        memcpy(p.value, value, sizeof value);
        p.conditions = conditions;
        return p;
    }
    // `parts` of it have changed. False if the device is full.
    bool load(int parts) {
        loaded = true;
        if (!on->wheel) return true;
        if (block) on->wheel->set(block, play(), parts); else block = on->wheel->create(play());
        return loaded = block != 0;
    }
    void unload() { halt(); if (block && on->wheel) { on->wheel->stop(block); on->wheel->free(block); } block = 0; loaded = false; }
    void halt() { if (playing && block && on->wheel) on->wheel->stop(block); playing = false; }

    bool whole() const { return (known & (AXES | DIRECTION | SPECIFIC)) == (AXES | DIRECTION | SPECIFIC) && (type != RAMP || duration != INFINITE); }
    void go(DWORD n, uint64_t time, bool alone = false) { playing = true; iterations = n; began = time; if (block && on->wheel) on->wheel->start(block, n, alone); }
    // What the motors do at a time, 0 to 1 each, and false when it is over.
    bool at(uint64_t time, double out[2]) {
        out[0] = out[1] = 0;
        if (time < began + delay) return true;
        uint64_t t = time - began - delay;
        if (duration != INFINITE) {
            if (!duration || (iterations != INFINITE && t / duration >= iterations)) return false;
            t %= duration;
        }
        double most = type == CONSTANT ? std::abs(value[0]) : type == RAMP ? std::max(std::abs(value[0]), std::abs(value[1])) : type == PERIODIC ? value[0] : 10000, level = most;
        if (shaped && envelope[1] && t < envelope[1]) level = envelope[0] + (most - envelope[0]) * static_cast<double>(t) / envelope[1];
        else if (shaped && envelope[3] && duration != INFINITE && duration - t < envelope[3]) level = envelope[2] + (most - envelope[2]) * static_cast<double>(duration - t) / envelope[3];
        double v = level, heavy = 1, light = 1;
        if (type == RAMP) v = most > 0 ? std::fabs(value[0] + (static_cast<double>(value[1]) - value[0]) * static_cast<double>(t) / duration) * level / most : 0;
        if (type == PERIODIC) {
            double period = std::max<DWORD>(static_cast<DWORD>(value[3]), 1);
            heavy = std::clamp((period - 20000) / 60000, 0.0, 1.0);
            light = 1 - heavy;
            if (period >= 120000) {
                double p = static_cast<double>(t) / period + value[2] / 36000.0;
                p -= std::floor(p);
                double w = wave == 0 ? (p < 0.5 ? 1 : -1) : wave == 1 ? std::sin(2 * M_PI * p) : wave == 2 ? 1 - 4 * std::fabs(p - 0.5) : wave == 3 ? 2 * p - 1 : 1 - 2 * p;
                v = std::fabs(value[1] + level * w);
            } else v = level + std::abs(value[1]);
        }
        if (type == CUSTOM) {
            size_t rows = samples.size() / channels, row = value[0] > 0 ? static_cast<size_t>(t / static_cast<DWORD>(value[0])) % rows : 0;
            v = 0;
            for (DWORD c = 0; c < channels; c++) v = std::max(v, std::fabs(static_cast<double>(samples[row * channels + c])) * level / 10000);
        }
        v = std::clamp(v / 10000, 0.0, 1.0) * gain / 10000;
        out[0] = v * heavy;
        out[1] = v * light;
        return true;
    }

    HRESULT Initialize(HANDLE, DWORD, const GUID &) override { return S_OK; }
    HRESULT GetEffectGuid(GUID *out) override { if (!out) return E_POINTER; *out = id; return S_OK; }
    // The angle of two directions as spherical ones are: from the first axis towards the second, in hundredths of a degree.
    double angle() const {
        if (system == CARTESIAN) return std::atan2(direction[1], direction[0]) * 18000 / M_PI;
        return system == POLAR ? direction[0] - 9000.0 : direction[0];
    }
    HRESULT GetParameters(void *effect, DWORD what) override {
        View e{static_cast<uint8_t *>(effect)};
        if (!e.good()) return E_INVALIDARG;
        std::lock_guard g(on->lock);
        HRESULT r = S_OK;
        if (what & DURATION) e.duration() = duration;
        if (what & SAMPLE_PERIOD) e.sample() = sample;
        if (what & GAIN) e.gain() = gain;
        if (what & TRIGGER_REPEAT) e.repeat() = repeat;
        if (what & START_DELAY && e.has_delay()) e.delay() = delay;
        DWORD how = e.flags() & OBJECT_IDS ? 2 : e.flags() & OBJECT_OFFSETS ? 1 : 0;
        if (what & (TRIGGER | AXES) && (!how || !on->name)) return E_INVALIDARG;
        if (what & TRIGGER) e.button() = button == NO_BUTTON ? NO_BUTTON : on->name(button, how);
        if (what & (TRIGGER | AXES)) e.flags() = (e.flags() & ~(OBJECT_IDS | OBJECT_OFFSETS)) | (how == 2 ? OBJECT_IDS : OBJECT_OFFSETS);
        if (what & (AXES | DIRECTION)) {
            auto n = static_cast<DWORD>(axes.size());
            if (e.count() < n) { e.count() = n; return DIERR_MOREDATA; }
            if (what & AXES) { if (n && !e.axes()) return E_POINTER; for (DWORD i = 0; i < n; i++) e.axes()[i] = on->name(axes[i], how); }
            if (what & DIRECTION) {
                if (!e.directions()) return E_POINTER;
                DWORD as = e.flags() & (CARTESIAN | POLAR | SPHERICAL);
                if (as & system || direction.size() != 2) { if (!(as & system)) return E_INVALIDARG; as = system; std::copy(direction.begin(), direction.end(), e.directions()); }
                else if (as & CARTESIAN) { as = CARTESIAN; double a = angle() * M_PI / 18000; e.directions()[0] = static_cast<LONG>(std::lround(10000 * std::cos(a))); e.directions()[1] = static_cast<LONG>(std::lround(10000 * std::sin(a))); }
                else if (as) { as = as & POLAR ? POLAR : SPHERICAL; LONG a = static_cast<LONG>(std::lround(angle() + (as == POLAR ? 9000 : 0))) % 36000; e.directions()[0] = a < 0 ? a + 36000 : a; e.directions()[1] = 0; }
                else return E_INVALIDARG;
                e.flags() = (e.flags() & ~(CARTESIAN | POLAR | SPHERICAL)) | as;
            }
            e.count() = n;
        }
        if (what & ENVELOPE && e.envelope()) { if (e.envelope()[0] != 20) return E_INVALIDARG; if (shaped) memcpy(e.envelope() + 1, envelope, 16); else { DWORD level = type == PERIODIC || type == CONSTANT ? static_cast<DWORD>(std::abs(value[0])) : 10000; DWORD none[4] = { level, 0, level, 0 }; memcpy(e.envelope() + 1, none, 16); } }
        if (what & SPECIFIC) {
            DWORD n = type == CUSTOM ? static_cast<DWORD>(View::p() == 4 ? 16 : 24) : type == CONDITION ? static_cast<DWORD>(conditions.size() * 4) : type == CONSTANT ? 4 : type == RAMP ? 8 : 16;
            if (e.bytes() < n) { e.bytes() = n; return DIERR_MOREDATA; }
            if (!e.specific()) return E_POINTER;
            e.bytes() = n;
            if (type == CONDITION) memcpy(e.specific(), conditions.data(), n);
            else if (type != CUSTOM) memcpy(e.specific(), value, n);
            else {
                auto *k = reinterpret_cast<DWORD *>(e.specific());
                auto have = static_cast<DWORD>(samples.size()), room = k[2];
                uint64_t to = 0;
                memcpy(&to, e.specific() + (View::p() == 4 ? 12 : 16), View::p());
                k[0] = channels; k[1] = static_cast<DWORD>(value[0]); k[2] = have;
                if (room < have || !to) r = DIERR_MOREDATA; else memcpy(reinterpret_cast<void *>(to), samples.data(), size_t{have} * 4);
            }
        }
        return r;
    }
    HRESULT SetParameters(const void *effect, DWORD what) override {
        View e{const_cast<uint8_t *>(static_cast<const uint8_t *>(effect))};
        if (!e.good()) return E_INVALIDARG;
        std::lock_guard g(on->lock);
        DWORD how = e.flags() & OBJECT_IDS ? 2 : e.flags() & OBJECT_OFFSETS ? 1 : 0;
        // Everything is looked at before anything changes.
        uint32_t new_button = NO_BUTTON;
        std::vector<uint32_t> new_axes;
        std::vector<LONG> new_direction, new_samples;
        DWORD as = e.flags() & (CARTESIAN | POLAR | SPHERICAL);
        if (what & TRIGGER && e.button() != NO_BUTTON) {
            if (!how || !on->control) return E_INVALIDARG;
            new_button = on->control(e.button(), how);
            if (new_button == ~0u || on->source->controls[new_button].kind != Control::button) return E_INVALIDARG;
        }
        if (what & GAIN && e.gain() > 10000) return E_INVALIDARG;
        if (what & AXES) {
            if (known & AXES) return hr(0x800700B7);        // DIERR_ALREADYINITIALIZED: axes are set once
            if (!how || !on->control || !e.count() || !e.axes()) return E_INVALIDARG;
            for (DWORD i = 0; i < e.count() && i < 32; i++) {
                uint32_t c = on->control(e.axes()[i], how);
                if (c == ~0u || !on->source->takes_force(c) || std::find(new_axes.begin(), new_axes.end(), c) != new_axes.end()) return E_INVALIDARG;
                new_axes.push_back(c);
            }
        }
        if (what & DIRECTION) {
            size_t n = what & AXES ? new_axes.size() : axes.size();
            if (!e.directions() || !e.count() || e.count() != n || !as || as & (as - 1) || (as == POLAR && n != 2)) return E_INVALIDARG;
            new_direction.assign(e.directions(), e.directions() + n);
        }
        if (what & ENVELOPE && e.envelope() && (e.envelope()[0] != 20 || e.envelope()[1] > 10000 || e.envelope()[3] > 10000)) return E_INVALIDARG;
        if (what & SPECIFIC) {
            auto *k = reinterpret_cast<const LONG *>(e.specific());
            auto far = [](LONG v) { return v < -10000 || v > 10000; };
            DWORD n = type == CUSTOM ? static_cast<DWORD>(View::p() == 4 ? 16 : 24) : type == CONSTANT ? 4 : type == RAMP ? 8 : 16;
            if (type == CONDITION) {
                // DICONDITIONs: one for all of the axes, or one for each.
                size_t many = e.bytes() / 24, all = what & AXES ? new_axes.size() : axes.size();
                if (!k || !many || e.bytes() % 24 || (many != 1 && many != all)) return E_INVALIDARG;
                for (size_t i = 0; i < many * 6; i++) if (far(k[i]) || (i % 6 > 2 && k[i] < 0)) return E_INVALIDARG;
                conditions.assign(k, k + many * 6);
            } else if (!k || e.bytes() != n || (type != CUSTOM && far(k[0])) || (type == RAMP && far(k[1])) || (type == PERIODIC && (k[0] < 0 || far(k[1]) || static_cast<DWORD>(k[2]) >= 36000 || !k[3]))) return E_INVALIDARG;
            if (type == CUSTOM) {
                uint64_t from = 0;
                memcpy(&from, e.specific() + (View::p() == 4 ? 12 : 16), View::p());
                auto c = static_cast<DWORD>(k[0]), all = static_cast<DWORD>(k[2]);
                if (!from || !c || c > 2 || !all || all > 1 << 20 || all % c) return E_INVALIDARG;
                new_samples.assign(reinterpret_cast<const LONG *>(from), reinterpret_cast<const LONG *>(from) + all);
                channels = c;
                value[0] = k[1];
                samples = std::move(new_samples);
            } else if (type != CONDITION) memcpy(value, k, n);
        }
        if (what & DURATION) duration = e.duration();
        if (what & SAMPLE_PERIOD) sample = e.sample();
        if (what & GAIN) gain = e.gain();
        if (what & TRIGGER) button = new_button;
        if (what & TRIGGER_REPEAT) repeat = e.repeat();
        if (what & AXES) axes = std::move(new_axes);
        if (what & DIRECTION) { direction = std::move(new_direction); system = as; }
        if (what & ENVELOPE) { shaped = e.envelope() != nullptr; if (shaped) memcpy(envelope, e.envelope() + 1, 16); }
        if (what & START_DELAY && e.has_delay()) delay = e.delay();
        known |= what & 0x3FF;
        // What plays hears of it at the next turn.
        if (what & NO_DOWNLOAD || !on->held) return DI_DOWNLOADSKIPPED;
        if (!whole()) return what & START ? DIERR_INCOMPLETEEFFECT : S_OK;
        if (!load((what & (DURATION | SAMPLE_PERIOD | GAIN | AXES | DIRECTION | START_DELAY) ? Wheel::EFFECT : 0) | (what & SPECIFIC ? Wheel::LEVELS : 0) | (what & ENVELOPE ? Wheel::SHAPE : 0))) return DIERR_DEVICEFULL;
        if (what & START && !(what & NO_RESTART && playing)) go(1, on->time());
        if (playing || button != NO_BUTTON) on->begin();
        return S_OK;
    }
    HRESULT Start(DWORD n, DWORD flags) override {
        if (flags & ~0x80000001u) return E_INVALIDARG;
        std::lock_guard g(on->lock);
        if (!on->held) return DIERR_NOTEXCLUSIVEACQUIRED;
        if (!whole()) return DIERR_INCOMPLETEEFFECT;
        if (!loaded && flags & 0x80000000) return DIERR_NOTDOWNLOADED;
        if (!loaded && !load(Wheel::ALL)) return DIERR_DEVICEFULL;
        if (flags & 1) for (auto *e : on->effects) e->playing = false;
        if (n) go(n, on->time(), flags & 1); else halt();
        on->begin();
        return S_OK;
    }
    HRESULT Stop() override { std::lock_guard g(on->lock); if (!on->held) return DIERR_NOTEXCLUSIVEACQUIRED; halt(); on->turn(); return S_OK; }
    HRESULT GetEffectStatus(DWORD *out) override { if (!out) return E_INVALIDARG; std::lock_guard g(on->lock); *out = 0; if (!on->held) return DIERR_NOTEXCLUSIVEACQUIRED; on->turn(); *out = playing; return S_OK; }
    HRESULT Download() override {
        std::lock_guard g(on->lock);
        if (!on->held) return DIERR_NOTEXCLUSIVEACQUIRED;
        if (!whole()) return DIERR_INCOMPLETEEFFECT;
        if (!loaded && !load(Wheel::ALL)) return DIERR_DEVICEFULL;
        if (button != NO_BUTTON) on->begin();
        return S_OK;
    }
    HRESULT Unload() override { std::lock_guard g(on->lock); if (!on->held) return DIERR_NOTEXCLUSIVEACQUIRED; unload(); on->turn(); return S_OK; }
    HRESULT Escape(void *) override { return E_NOTIMPL; }
};

bool Forces::plays(const EffectKind &kind) const { return with ? with->plays(kind.id.a - 0x13541C20) : kind.type != CONDITION; }
HRESULT Forces::create(const GUID &kind, const void *effect, IDirectInputEffect **out) {
    for (auto &k : effect_kinds) if (k.id == kind && plays(k)) {
        auto *e = new Effect(shared_from_this(), k);
        View v{const_cast<uint8_t *>(static_cast<const uint8_t *>(effect))};
        // The device's defaults stay for what a structure of version 5 lacks.
        HRESULT r = !effect ? S_OK : v.good() ? e->SetParameters(effect, DURATION | SAMPLE_PERIOD | GAIN | TRIGGER | TRIGGER_REPEAT | AXES | DIRECTION | ENVELOPE | SPECIFIC | START_DELAY) : E_INVALIDARG;
        if (r < 0) { e->Release(); return r; }
        std::lock_guard g(lock);
        effects.push_back(e);
        *out = e;
        if (e->loaded && e->button != NO_BUTTON) begin();
        return S_OK;
    }
    return hr(0x80040154);              // DIERR_DEVICENOTREG
}
uint64_t Forces::time() {
    uint64_t t = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000;
    if (!paused && last) clock += t - last;
    last = t;
    return clock;
}
void Forces::hold(bool on) {
    std::lock_guard g(lock);
    if (held == on) return;
    held = on;
    // A wheel begins with nothing, and is left so.
    if (on) {
        paused = off = false;
        if (with && (wheel = source->driver())) { wheel->command(Wheel::RESET); wheel->command(Wheel::ON); wheel->gain(strength); }
    } else {
        for (auto *e : effects) { e->unload(); e->pressed = false; }
        if (wheel) { wheel->command(Wheel::STOP_ALL); wheel->command(Wheel::RESET); wheel = nullptr; }
    }
    turn();
}
void Forces::close() { hold(false); std::lock_guard g(lock); control = nullptr; name = nullptr; }
HRESULT Forces::command(DWORD what) {
    std::lock_guard g(lock);
    if (!held) return DIERR_NOTEXCLUSIVEACQUIRED;
    time();
    switch (what) {
        case 1: for (auto *e : effects) { e->loaded = e->playing = false; e->block = 0; } paused = off = false; break;    // DISFFC_RESET
        case 2: for (auto *e : effects) e->playing = false; paused = false; break;
        case 4: paused = true; break;
        case 8: paused = false; break;
        case 0x10: off = false; break;
        case 0x20: off = true; break;
        default: return E_INVALIDARG;
    }
    if (wheel) {
        wheel->command(what == 1 ? Wheel::RESET : what == 2 ? Wheel::STOP_ALL : what == 4 ? Wheel::PAUSE : what == 8 ? Wheel::GO_ON : what == 0x10 ? Wheel::ON : Wheel::OFF);
        if (what == 1) { wheel->command(Wheel::ON); wheel->gain(strength); }
    }
    turn();
    return S_OK;
}
HRESULT Forces::state(DWORD &out) {
    std::lock_guard g(lock);
    out = 0;
    if (!held) return DIERR_NOTEXCLUSIVEACQUIRED;
    turn();
    bool some = false, plays = false;
    for (auto *e : effects) { some |= e->loaded; plays |= e->playing; }
    out = (some ? 0 : 1) | (plays ? 0 : 2) | (paused ? 4 : 0) | (off ? 0x20 : 0x10) | 0x40;     // DIGFFS_EMPTY, STOPPED, PAUSED, ACTUATORS…, POWERON
    return S_OK;
}
std::vector<IDirectInputEffect *> Forces::list() { std::lock_guard g(lock); std::vector<IDirectInputEffect *> v; for (auto *e : effects) { e->AddRef(); v.push_back(e); } return v; }
// Sets the motors for this moment. False if nothing plays or waits for a button. The lock is held.
bool Forces::turn() {
    uint64_t t = time();
    double sum[2] = {};
    bool any = false;
    std::vector<LONG> buttons;
    for (auto *e : effects) {
        if (e->loaded && e->button != NO_BUTTON) {
            any = true;
            if (buttons.empty()) buttons = source->values();
            bool down = e->button < buttons.size() && buttons[e->button];
            if (down && !e->pressed) e->go(1, t);
            if (!down && e->pressed) e->halt();
            if (down && e->pressed && !e->playing && e->repeat != INFINITE && t >= e->again) e->go(1, t);
            e->pressed = down;
        }
        if (!e->playing) continue;
        double v[2];
        if (!e->at(t, v)) { e->playing = false; e->again = t + e->repeat; continue; }
        any |= !with;                   // a wheel ends them itself
        sum[0] += v[0];
        sum[1] += v[1];
    }
    if (with) return any;
    uint16_t to[2];
    for (int i = 0; i < 2; i++) to[i] = paused || off ? 0 : static_cast<uint16_t>(std::lround(std::min(sum[i] * strength / 10000, 1.0) * 65535));
    if (to[0] != now[0] || to[1] != now[1]) { now[0] = to[0]; now[1] = to[1]; source->rumble(to[0], to[1]); }
    return any;
}
// The motors are set every 8 ms by a timer that the Mac keeps to its time. A thread that sleeps 8 ms wakes up to 100 ms later in a
// process that the Mac runs in the background, as one started by another program's tool can be: an envelope came as a few late steps.
void Forces::begin() {
    turn();
    if (running) return;
    running = true;
    static dispatch_queue_t queue = dispatch_queue_create_with_target("mast.forces", DISPATCH_QUEUE_SERIAL, dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0));
    dispatch_source_t timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, DISPATCH_TIMER_STRICT, queue);
    dispatch_set_context(timer, new std::pair(shared_from_this(), timer));
    dispatch_source_set_event_handler_f(timer, tick);
    dispatch_source_set_cancel_handler_f(timer, [](void *c) {
        auto *keep = static_cast<std::pair<std::shared_ptr<Forces>, dispatch_source_t> *>(c);
        dispatch_release(keep->second);
        delete keep;
    });
    dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, 8 * NSEC_PER_MSEC), 8 * NSEC_PER_MSEC, 0);
    dispatch_resume(timer);
}
/// tick: sets the motors, and stops the timer when no effect plays.
void Forces::tick(void *c) {
    auto *keep = static_cast<std::pair<std::shared_ptr<Forces>, dispatch_source_t> *>(c);
    Forces &f = *keep->first;
    std::lock_guard g(f.lock);
    if (!f.running || f.turn()) return;
    f.running = false;
    dispatch_source_cancel(keep->second);
}
