// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// See wheel.hpp. The chapters are those of the standard. Only devices that keep their effects themselves are served (5.11.2), as
// wheels do; for one whose memory the host would have to manage (5.11.1) there are no forces. Samples of a program's own aren't either.
//
// Reports go to the device one after another on a queue, as it takes them no faster than every millisecond or more: a game mustn't wait
// for that in each of its frames. A level that is still waiting there when the next one comes is replaced.
#include <algorithm>
#include <cmath>
#include <deque>
#include <dispatch/dispatch.h>
#include "wheel.hpp"

namespace {

using hid::Item, hid::Preparsed;
constexpr WORD PID = 0x0F, DESKTOP = 1;
// The usages of chapter 5, table 2.
enum : WORD { SET_EFFECT = 0x21, BLOCK = 0x22, PART_OFFSET = 0x23, EFFECT_TYPE = 0x25, DURATION = 0x50, SAMPLE_PERIOD = 0x51, GAIN = 0x52, BUTTON = 0x53, REPEAT = 0x54, AXES = 0x55, BY_DIRECTION = 0x56, DIRECTION = 0x57,
    SET_ENVELOPE = 0x5A, ATTACK_LEVEL, ATTACK_TIME, FADE_LEVEL, FADE_TIME, SET_CONDITION = 0x5F, CENTER = 0x60, POSITIVE, NEGATIVE, POSITIVE_MOST, NEGATIVE_MOST, DEAD_BAND, SET_PERIODIC = 0x6E, BASE = 0x6F, MAGNITUDE = 0x70, PHASE, PERIOD,
    SET_CONSTANT = 0x73, SET_RAMP = 0x74, RAMP_START, RAMP_END, OPERATION_REPORT = 0x77, OPERATION = 0x78, START = 0x79, START_ALONE, STOP, LOOPS = 0x7C, GAIN_REPORT = 0x7D, DEVICE_GAIN = 0x7E,
    LOADED_REPORT = 0x89, LOAD_STATUS = 0x8B, LOADED = 0x8C, FREE_REPORT = 0x90, CONTROL_REPORT = 0x95, CONTROL = 0x96, DELAY = 0xA7, CREATE = 0xAB };
// Effect types by the last digits of DirectInput's GUIDs.
constexpr WORD TYPES[] = { 0x26, 0x27, 0x30, 0x31, 0x32, 0x33, 0x34, 0x40, 0x41, 0x42, 0x43 };
constexpr DWORD FOREVER = 0xFFFFFFFF;

class Pid final : public Wheel, public std::enable_shared_from_this<Pid> {
    std::weak_ptr<hid::Device> device;
    std::vector<uint8_t> data;
    std::map<std::pair<int, int>, uint32_t> sizes;
    std::vector<WORD> motors;           // the usages of the axes, in their order
    dispatch_queue_t queue = dispatch_queue_create("mast.wheel", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
    // What waits for the device. Reports with the same key say the same things anew.
    struct Waiting { uint64_t key; int type; std::vector<uint8_t> bytes; };
    std::mutex lock;
    std::deque<Waiting> waiting;

    const Preparsed &p() const { return *hid::check(data.data()); }
    // Whether an item is in a collection of this usage, at any depth.
    bool in(const Item &i, WORD usage) const {
        for (WORD k = i.collection;; k = p().node()[k].parent) { auto &n = p().node()[k]; if (n.page == PID && n.usage == usage) return true; if (!k) return false; }
    }
    const Item *find(WORD report, WORD usage, WORD inner = 0, WORD page = PID) const {
        for (WORD k = 0; k < p().items; k++) { auto &i = p().item()[k]; if (i.page == page && usage >= i.usage_min && usage <= i.usage_max && in(i, report) && (!inner || in(i, inner))) return &i; }
        return nullptr;
    }
    const Item *any(WORD report) const { for (WORD k = 0; k < p().items; k++) if (in(p().item()[k], report)) return &p().item()[k]; return nullptr; }

    // One report as it is filled in. What the device has no field for is left out.
    struct Report {
        const Pid &of;
        WORD name;
        int type = -1;
        std::vector<uint8_t> bytes;
        Report(const Pid &w, WORD name) : of(w), name(name) {
            auto *i = w.any(name);
            if (!i) return;
            type = i->report;
            auto n = w.sizes.find({ i->report, i->id });
            bytes.resize(1 + (n == w.sizes.end() ? 0 : (n->second + 7) / 8));
            bytes[0] = i->id;
        }
        explicit operator bool() const { return type >= 0; }
        void put(const Item &i, uint32_t at, int64_t v) { for (uint32_t b = 0; b < i.size; b++) if (uint32_t a = at + b; a / 8 < bytes.size()) { auto m = static_cast<uint8_t>(1 << a % 8); if (b < 64 && v >> b & 1) bytes[a / 8] |= m; else bytes[a / 8] &= static_cast<uint8_t>(~m); } }
        void number(const Item *i, int64_t v) { if (i) put(*i, i->at, std::clamp<int64_t>(v, i->low, top(*i))); }
        void number(WORD usage, int64_t v) { number(of.find(name, usage), v); }
        static int64_t top(const Item &i) { return i.high > i.low ? i.high : i.size < 32 ? (1ll << i.size) - 1 : 0x7FFFFFFF; }
        // No value (1, "Null"): one that is outside of what the field counts.
        void none(WORD usage) { if (auto *i = of.find(name, usage)) put(*i, i->at, -1); }
        // A level of -10000 to 10000. A field without a sign has no room for what is below 0.
        void level(WORD usage, LONG v) { if (auto *i = of.find(name, usage)) number(i, std::llround(v < 0 ? v / 10000.0 * (i->low < 0 ? -static_cast<double>(i->low) : 0) : v / 10000.0 * static_cast<double>(top(*i)))); }
        // A time in microseconds. The field says in which unit it counts, by a power of ten of a second, and is taken for milliseconds if it doesn't.
        void time(WORD usage, DWORD us) {
            auto *i = of.find(name, usage);
            if (!i) return;
            int e = static_cast<int>(i->exponent & 15);
            if (e > 7) e -= 16;
            if ((i->units & 0xF000) != 0x1000) e = -3;
            double v = us / 1e6 / std::pow(10, e);
            if (i->physical_high > i->physical_low) v = i->low + (v - i->physical_low) * (static_cast<double>(top(*i)) - i->low) / (static_cast<double>(i->physical_high) - i->physical_low);
            number(i, std::llround(std::min(v, 4e9)));
        }
        // An angle in hundredths of a degree, all around being the field's whole range.
        void angle(const Item *i, double a) {
            if (!i) return;
            a = std::fmod(a, 36000);
            if (a < 0) a += 36000;
            // A field that ends right before the whole circle, as 255 or 35999 do, has one step more than its last number.
            double whole = static_cast<double>(top(*i)) - i->low;
            if (static_cast<int64_t>(whole) % 2) whole++;
            auto v = static_cast<int64_t>(std::llround(a / 36000 * whole));
            number(i, i->low + (v >= static_cast<int64_t>(whole) ? 0 : v));
        }
        // One of the names in a list: its number there, or its own bit.
        void choose(WORD usage) {
            auto *i = of.find(name, usage);
            if (!i) return;
            if (!i->array) { put(*i, i->at + static_cast<uint32_t>(usage - i->usage_min) * i->size, 1); return; }
            int64_t n = usage - i->usage_min;
            for (auto *k = i; k != of.p().item() && k[-1].at == i->at && k[-1].id == i->id && k[-1].report == i->report; k--) n += k[-1].usage_max - k[-1].usage_min + 1;
            put(*i, i->at, i->low + n);
        }
    };
    friend struct Report;

    // `part` tells reports of one kind for one effect from each other. 0 is for what may not be replaced.
    void send(Report &&r, uint32_t block, uint32_t part = 0) {
        if (!r) return;
        uint64_t key = part ? static_cast<uint64_t>(r.name) << 40 | static_cast<uint64_t>(part) << 32 | block : 0;
        {
            std::lock_guard g(lock);
            if (key) for (auto &w : waiting) if (w.key == key) { w.bytes = std::move(r.bytes); return; }
            waiting.push_back({ key, r.type, std::move(r.bytes) });
        }
        auto me = shared_from_this();
        dispatch_async(queue, ^{ me->next(); });
    }
    void next() {
        Waiting w;
        { std::lock_guard g(lock); if (waiting.empty()) return; w = std::move(waiting.front()); waiting.pop_front(); }
        if (auto d = device.lock(); d && d->there && !d->send(w.type, w.bytes.data(), w.bytes.size()) && !said.exchange(true)) say(MBI_LOG_WARNING, "%s didn't take a force", d->name.c_str());
    }
    std::atomic<bool> said{false};

public:
    Pid(const std::shared_ptr<hid::Device> &d) : device(d), data(d->preparsed), sizes(d->sizes) {
        for (WORD k = 0; k < p().items; k++) {
            auto &i = p().item()[k];
            if (i.page == DESKTOP && i.report == hid::OUTPUT && in(i, SET_EFFECT) && in(i, AXES)) for (uint32_t u = i.usage_min; u <= i.usage_max && motors.size() < 8; u++) motors.push_back(static_cast<WORD>(u));
        }
        if (motors.empty()) motors.push_back(0x30);
    }
    ~Pid() override { dispatch_release(queue); }
    bool usable() const { return find(CREATE, TYPES[0]) && any(LOADED_REPORT) && find(SET_EFFECT, BLOCK) && find(OPERATION_REPORT, START) && any(SET_CONSTANT); }

    bool plays(uint32_t kind) const override {
        if (kind >= std::size(TYPES)) return false;
        WORD levels = kind == 0 ? SET_CONSTANT : kind == 1 ? SET_RAMP : kind < 7 ? SET_PERIODIC : SET_CONDITION;
        return find(CREATE, TYPES[kind]) && any(levels);
    }
    DWORD features() const override {
        return (find(SET_ENVELOPE, ATTACK_TIME) ? 0x200 : 0) | (find(SET_ENVELOPE, FADE_TIME) ? 0x400 : 0) | (find(SET_CONDITION, POSITIVE_MOST) ? 0x800 : 0) | (find(SET_CONDITION, NEGATIVE) ? 0x1000 : 0)
            | (find(SET_CONDITION, NEGATIVE_MOST) ? 0x2000 : 0) | (find(SET_CONDITION, DEAD_BAND) ? 0x4000 : 0) | (find(SET_EFFECT, DELAY) ? 0x8000 : 0);
    }
    int axis(WORD page, WORD usage) const override {
        if (page == 2 && usage == 0xC8) { page = DESKTOP; usage = 0x30; }       // a wheel's turn
        if (page != DESKTOP) return -1;
        auto i = std::find(motors.begin(), motors.end(), usage);
        return i == motors.end() ? -1 : static_cast<int>(i - motors.begin());
    }
    // 5.11.2 and 9: it is asked for a place, and then which one it gave.
    uint32_t create(const Play &what) override {
        Report r(*this, CREATE), got(*this, LOADED_REPORT);
        if (!r || !got) return 0;
        r.choose(TYPES[what.kind]);
        __block uint32_t block = 0;
        Report *ask = &r, *answer = &got;
        auto me = shared_from_this();
        // What was sent before comes before, so that a place which was given back is free.
        dispatch_sync(queue, ^{
            for (;;) { { std::lock_guard g(me->lock); if (me->waiting.empty()) break; } me->next(); }
            auto d = me->device.lock();
            if (!d || !d->there || !d->send(ask->type, ask->bytes.data(), ask->bytes.size()) || !d->get(answer->type, answer->bytes.data(), answer->bytes.size())) return;
            auto *index = me->find(LOADED_REPORT, BLOCK), *good = me->find(LOADED_REPORT, LOADED);
            if (!index) return;
            if (good) { Report want(*me, LOADED_REPORT); want.choose(LOADED); if (hid::bits(answer->bytes.data(), answer->bytes.size(), good->at, good->size) != hid::bits(want.bytes.data(), want.bytes.size(), good->at, good->size)) return; }
            block = hid::bits(answer->bytes.data(), answer->bytes.size(), index->at, index->size);
        });
        if (block) set(block, what, what.shaped ? ALL : EFFECT | LEVELS);
        return block;
    }
    void set(uint32_t block, const Play &e, int parts) override {
        // A level without a sign says how strong, and the direction says which way.
        auto *strength = find(SET_CONSTANT, MAGNITUDE);
        bool turned = e.kind == 0 && e.value[0] < 0 && strength && strength->low >= 0;
        if (e.kind == 0 && strength && strength->low >= 0) parts |= parts & LEVELS ? EFFECT : 0;
        if (parts & EFFECT) {
            Report r(*this, SET_EFFECT);
            r.number(BLOCK, block);
            r.choose(TYPES[e.kind]);
            if (e.duration == FOREVER) r.none(DURATION); else r.time(DURATION, e.duration);
            r.time(SAMPLE_PERIOD, e.sample);
            r.level(GAIN, static_cast<LONG>(e.gain));
            r.none(BUTTON);             // buttons start effects here, see Forces::turn
            r.none(REPEAT);
            r.time(DELAY, e.delay);
            for (uint32_t a : e.axes) if (a < motors.size()) if (auto *i = find(SET_EFFECT, motors[a], AXES, DESKTOP)) r.put(*i, i->at + static_cast<uint32_t>(motors[a] - i->usage_min) * i->size, 1);
            // One condition for each axis isn't turned (5.3); all else has a direction, 0 being away from the person and 90 degrees to the right.
            if (e.conditions.size() <= 6 || e.axes.size() < 2) if (auto *i = find(SET_EFFECT, BY_DIRECTION)) r.put(*i, i->at, 1);
            const Item *way = nullptr;
            for (WORD k = 0; k < p().items && !way; k++) if (in(p().item()[k], SET_EFFECT) && in(p().item()[k], DIRECTION)) way = &p().item()[k];
            r.angle(way, e.angle + 9000 + (turned ? 18000 : 0));
            send(std::move(r), block, 1);
        }
        if (parts & LEVELS) {
            if (e.kind == 0) { Report r(*this, SET_CONSTANT); r.number(BLOCK, block); r.level(MAGNITUDE, turned ? -e.value[0] : e.value[0]); send(std::move(r), block, 1); }
            else if (e.kind == 1) { Report r(*this, SET_RAMP); r.number(BLOCK, block); r.level(RAMP_START, e.value[0]); r.level(RAMP_END, e.value[1]); send(std::move(r), block, 1); }
            else if (e.kind < 7) { Report r(*this, SET_PERIODIC); r.number(BLOCK, block); r.level(MAGNITUDE, e.value[0]); r.level(BASE, e.value[1]); r.angle(find(SET_PERIODIC, PHASE), e.value[2]); r.time(PERIOD, static_cast<DWORD>(e.value[3])); send(std::move(r), block, 1); }
            else for (size_t n = 0; n < e.conditions.size() / 6; n++) {
                // The offset says for which axis it is.
                auto *c = &e.conditions[6 * n];
                uint32_t which = e.conditions.size() > 6 && n < e.axes.size() ? e.axes[n] : e.axes.size() == 1 ? e.axes[0] : 0;
                Report r(*this, SET_CONDITION);
                r.number(BLOCK, block);
                r.number(PART_OFFSET, which);
                for (WORD k = 0; k < 6; k++) r.level(static_cast<WORD>(CENTER + k), c[k]);
                send(std::move(r), block, 1 + which);
            }
        }
        if (parts & SHAPE) {
            Report r(*this, SET_ENVELOPE);
            r.number(BLOCK, block);
            r.level(ATTACK_LEVEL, e.shaped ? static_cast<LONG>(e.envelope[0]) : 0); r.time(ATTACK_TIME, e.shaped ? e.envelope[1] : 0);
            r.level(FADE_LEVEL, e.shaped ? static_cast<LONG>(e.envelope[2]) : 0); r.time(FADE_TIME, e.shaped ? e.envelope[3] : 0);
            send(std::move(r), block, 1);
        }
    }
    void operate(uint32_t block, WORD what, DWORD times) {
        Report r(*this, OPERATION_REPORT);
        r.number(BLOCK, block);
        r.choose(what);
        if (times == FOREVER) r.none(LOOPS); else r.number(LOOPS, times);
        send(std::move(r), block);
    }
    void start(uint32_t block, DWORD times, bool alone) override { operate(block, alone ? START_ALONE : START, times); }
    void stop(uint32_t block) override { operate(block, STOP, 0); }
    void free(uint32_t block) override { Report r(*this, FREE_REPORT); r.number(BLOCK, block); send(std::move(r), block); }
    void gain(DWORD g) override { Report r(*this, GAIN_REPORT); r.level(DEVICE_GAIN, static_cast<LONG>(g)); send(std::move(r), 0, 1); }
    void finish() override { auto done = dispatch_semaphore_create(0); dispatch_async(queue, ^{ dispatch_semaphore_signal(done); }); dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC)); dispatch_release(done); }
    void command(Command c) override { Report r(*this, CONTROL_REPORT); if (find(CONTROL_REPORT, c)) { r.choose(c); send(std::move(r), 0); } }
};

} // namespace

std::shared_ptr<Wheel> open_wheel(const std::shared_ptr<hid::Device> &d) {
    if (auto l = logitech::open(d)) return l;
    auto w = std::make_shared<Pid>(d);
    return w->usable() ? w : nullptr;
}
