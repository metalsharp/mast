// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Logitech's wheels, from Logitech's "Force Feedback Protocol V1.6" of 17 December 2020, which it publishes for drivers such as this one
// (opensource.logitech.com), and its description of HID++ 2.0 (github.com/Logitech/cpg-docs). The chapters are the former's. The numbers
// of the G29's and the G923's products, which it doesn't have, are from the public list of USB IDs. No driver's source was read.
//
// There are two protocols. By the classic one (3) a wheel has four places for forces, and knows neither how long one lasts nor
// envelopes. So Mast adds up all that goes by time, 250 times a second, and plays the sum as a constant force in the first place. The
// other three are for springs, dampers and friction, which the wheel has to do itself, as it knows at once where it is. By HID++ (4) a wheel
// plays effects like DirectInput's itself, and answers each request.
//
// Both count a force's level as DirectInput does, by where it comes from: one from the right (3.2, level 255) turns the wheel to the left.
// For HID++ the document doesn't say so, and it is taken to be the same.
#include <unistd.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <dispatch/dispatch.h>
#include <map>
#include <optional>
#include "wheel.hpp"

namespace {

constexpr WORD LOGITECH = 0x046D;
constexpr DWORD FOREVER = 0xFFFFFFFF;
enum : WORD { DRIVING_FORCE = 0xC294, DRIVING_FORCE_PRO = 0xC298, G25 = 0xC299, DRIVING_FORCE_GT = 0xC29A, G27 = 0xC29B, G29 = 0xC24F, G29_CONSOLE = 0xC260, G920 = 0xC262, G923_CONSOLE = 0xC266, G923_XBOX = 0xC26E };
constexpr uint8_t CONSOLE_REPORT = 0x30;
bool named(const hid::Device &d, const char *n) { return d.name.find(n) != std::string::npos; }
bool has_report(const hid::Device &d, uint8_t id, uint32_t bytes) { auto i = d.sizes.find({ hid::OUTPUT, id }); return i != d.sizes.end() && i->second >= 8 * bytes; }

// What both have: a queue on which the device is told what changed since it was last told. A game sets forces in each of its frames and
// mustn't wait for the device, and what is overtaken before it was told is left out.
class Logitech : public Wheel, public std::enable_shared_from_this<Logitech> {
    std::atomic<bool> due{false}, said{false};
protected:
    std::weak_ptr<hid::Device> device;
    dispatch_queue_t queue = dispatch_queue_create("mast.wheel", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
    std::mutex lock;
    DWORD strength = 10000;
    bool off = false;
    explicit Logitech(const std::shared_ptr<hid::Device> &d) : device(d) {}
    ~Logitech() override { dispatch_release(queue); }
    virtual void tell() = 0;            // on the queue
    void changed() { if (!due.exchange(true)) { const auto me = shared_from_this(); dispatch_async(queue, ^{ me->due = false; me->tell(); }); } }
    bool send(const std::vector<uint8_t> &r) {
        auto d = device.lock();
        if (!d || !d->there) return false;
        if (d->send(hid::OUTPUT, r.data(), r.size())) return true;
        if (!said.exchange(true)) say(MBI_LOG_WARNING, "%s didn't take a force", d->name.c_str());
        return false;
    }
public:
    int axis(WORD page, WORD usage) const override { return (page == 1 && usage == 0x30) || (page == 2 && usage == 0xC8) ? 0 : -1; }
    // All but limits of their own for the two sides.
    DWORD features() const override { return 0x200 | 0x400 | 0x800 | 0x1000 | 0x4000 | 0x8000; }
    void finish() override { auto done = dispatch_semaphore_create(0); dispatch_async(queue, ^{ dispatch_semaphore_signal(done); }); dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC)); dispatch_release(done); }
};

class Classic final : public Logitech {
    using Force = std::array<uint8_t, 7>;
    // 3.1 and 3.2
    enum : uint8_t { PLAY_NEW = 0x01, STOP = 0x03, SPRING_ON = 0x04, SPRING_OFF = 0x05, REFRESH = 0x0C, CONSTANT = 0x00, SPRING = 0x0B, DAMPER = 0x0C, FRICTION = 0x0E, ALL_PLACES = 0xF0 };
    struct One { Play p; bool plays = false; uint64_t began = 0; DWORD times = 1; int place = 0; };
    const WORD model;
    const uint8_t id;                   // of the report
    std::map<uint32_t, One> ones;
    uint32_t last = 0;
    bool paused = false, centered = true, anew = false;
    uint64_t clock = 0, seen = 0;       // us that weren't paused
    // The queue's own: what the wheel was told.
    std::optional<Force> places[4];
    std::optional<bool> spring;
    dispatch_source_t timer = nullptr;

    uint64_t time() {
        uint64_t t = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000;
        if (!paused && seen) clock += t - seen;
        seen = t;
        return clock;
    }
    void order(uint8_t what) { std::vector<uint8_t> r(8); r[0] = id; r[1] = what; send(r); }
    // 3.2: 127 and 128 are no force.
    static uint8_t level(double v) { v = std::clamp(v, -1.0, 1.0); return static_cast<uint8_t>(v < 0 ? 127 - std::lround(-v * 127) : 128 + std::lround(v * 127)); }
    // Where an effect is in its time, or nothing if it is over. Less than 0 is before its start.
    static std::optional<double> moment(const One &o, uint64_t now) {
        double t = static_cast<double>(now - o.began) - o.p.delay;
        if (t < 0 || o.p.duration == FOREVER) return t;
        if (!o.p.duration || (o.times != FOREVER && t >= static_cast<double>(o.p.duration) * o.times)) return std::nullopt;
        return std::fmod(t, o.p.duration);
    }
    // A force that goes by time: -1 to 1.
    static double strength_at(const Play &p, double t) {
        double most = p.kind == 1 ? std::max(std::abs(p.value[0]), std::abs(p.value[1])) : std::abs(p.value[0]), now = enveloped(most, t, p.duration, p.shaped, p.envelope), v;
        if (p.kind == 0) v = p.value[0] < 0 ? -now : now;
        else if (p.kind == 1) v = most > 0 && p.duration != FOREVER ? (p.value[0] + (static_cast<double>(p.value[1]) - p.value[0]) * t / p.duration) * now / most : 0;
        else v = p.value[1] + now * wave_at(p.kind, t / std::max<DWORD>(static_cast<DWORD>(p.value[3]), 1) + p.value[2] / 36000.0);
        return std::clamp(v / 10000, -1.0, 1.0) * p.gain / 10000 * std::cos(p.angle * M_PI / 18000);
    }
    // 3.2.12, 3.2.13 and 3.2.15. The wheel's left is the lower end, K1's. Nothing if no side has a force.
    std::optional<Force> condition(const Play &p) const {
        if (p.conditions.size() < 6) return std::nullopt;
        auto *c = p.conditions.data();
        double all = p.gain / 10000.0 * strength / 10000.0, right = std::abs(c[1]) / 10000.0 * all, left = std::abs(c[2]) / 10000.0 * all;
        auto clip = static_cast<uint8_t>(std::lround(c[3] / 10000.0 * all * 255));
        uint8_t turned = static_cast<uint8_t>((c[2] < 0 ? 1 : 0) | (c[1] < 0 ? 0x10 : 0));
        if (!clip || (!c[1] && !c[2])) return std::nullopt;
        auto fine = [](double k) { return static_cast<uint8_t>(std::lround(k * 15)); };
        if (p.kind == 7) {
            // The band without a force, in 11 bits. A side that has none is all band.
            auto at = [](LONG q) { return static_cast<uint32_t>(std::lround((std::clamp<LONG>(q, -10000, 10000) + 10000) / 20000.0 * 2047)); };
            uint32_t from = c[2] ? at(c[0] - c[5]) : 0, to = c[1] ? at(c[0] + c[5]) : 2047;
            return Force{ 0, SPRING, static_cast<uint8_t>(from >> 3), static_cast<uint8_t>(to >> 3), static_cast<uint8_t>(fine(right) << 4 | fine(left)), static_cast<uint8_t>((to & 7) << 5 | (from & 7) << 1 | turned), clip };
        }
        if (p.kind == 8) return Force{ 0, DAMPER, fine(left), static_cast<uint8_t>(turned & 1), fine(right), static_cast<uint8_t>(turned >> 4), model == DRIVING_FORCE_PRO ? clip : uint8_t{0} };
        return Force{ 0, FRICTION, static_cast<uint8_t>(std::lround(left * 255)), static_cast<uint8_t>(std::lround(right * 255)), clip, turned, 0 };
    }
    void tell() override {
        std::optional<Force> want[4];
        bool spring_wanted, all_anew, moves = false;
        {
            std::lock_guard g(lock);
            uint64_t now = time();
            double sum = 0;
            bool some = false, taken[4] = { true };
            for (auto &[n, o] : ones) if (!o.plays) o.place = 0; else if (o.place) taken[o.place] = true;
            for (auto &[n, o] : ones) {
                if (!o.plays) continue;
                auto t = moment(o, now);
                if (!t) { o.plays = false; o.place = 0; continue; }
                moves |= o.p.duration != FOREVER || *t < 0 || (o.p.kind > 0 && o.p.kind < 7) || (o.p.shaped && *t <= o.p.envelope[1]);
                if (*t < 0) continue;
                if (o.p.kind < 7) { some = true; sum += strength_at(o.p, *t); continue; }
                // Three at once. One that finds no place gets it when another ends.
                for (int k = 1; k < 4 && !o.place; k++) if (!taken[k]) { taken[k] = true; o.place = k; }
                if (o.place) want[o.place] = condition(o.p);
            }
            if (some) want[0] = Force{ 0, CONSTANT, level(sum * strength / 10000), 0x80, 0x80, 0x80, 0 };
            if (paused || off) for (auto &w : want) w = std::nullopt;
            moves &= !paused;
            spring_wanted = centered && ones.empty();
            all_anew = std::exchange(anew, false);
        }
        if (all_anew) { order(ALL_PLACES | STOP); for (auto &p : places) p = std::nullopt; spring = std::nullopt; }
        for (int k = 0; k < 4; k++) if (!want[k] && places[k]) { order(static_cast<uint8_t>(0x10 << k | STOP)); places[k] = std::nullopt; }
        if (spring != spring_wanted) { order(ALL_PLACES | (spring_wanted ? SPRING_ON : SPRING_OFF)); spring = spring_wanted; }
        for (int k = 0; k < 4; k++) if (want[k] && want[k] != places[k]) {
            // 3.1.11: only a force of the same kind may be refreshed.
            bool same = places[k] && (*places[k])[1] == (*want[k])[1];
            std::vector<uint8_t> r(8);
            r[0] = id;
            std::copy(want[k]->begin(), want[k]->end(), r.begin() + 1);
            r[1] = static_cast<uint8_t>(0x10 << k | (same ? REFRESH : PLAY_NEW));
            if (send(r)) places[k] = want[k];
        }
        if (moves && !timer) {
            // Kept to its time in a process in the background too, see Forces::begin.
            timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, DISPATCH_TIMER_STRICT, queue);
            const auto me = shared_from_this();
            dispatch_source_set_event_handler(timer, ^{ static_cast<Classic &>(*me).tell(); });
            dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, 4 * NSEC_PER_MSEC), 4 * NSEC_PER_MSEC, 0);
            dispatch_resume(timer);
        } else if (!moves && timer) { dispatch_source_cancel(timer); dispatch_release(timer); timer = nullptr; }
    }
    template <class F> void with(uint32_t block, F f) { { std::lock_guard g(lock); auto i = ones.find(block); if (i == ones.end()) return; f(i->second); } changed(); }
public:
    Classic(const std::shared_ptr<hid::Device> &d, uint8_t report) : Logitech(d), model(d->model), id(report) {}
    // 3.2.15 names the wheels that have friction.
    bool plays(uint32_t kind) const override { return kind < 9 || (kind == 10 && (model == DRIVING_FORCE_PRO || model == G25 || model == DRIVING_FORCE_GT || model == G27)); }
    uint32_t create(const Play &p) override { uint32_t n; { std::lock_guard g(lock); n = ++last; ones[n].p = p; } changed(); return n; }
    void set(uint32_t block, const Play &p, int) override { with(block, [&](One &o) { o.p = p; }); }
    void start(uint32_t block, DWORD times, bool alone) override { with(block, [&](One &o) { if (alone) for (auto &[n, x] : ones) x.plays = false; o.plays = true; o.times = times; o.began = time(); }); }
    void stop(uint32_t block) override { with(block, [](One &o) { o.plays = false; }); }
    void free(uint32_t block) override { { std::lock_guard g(lock); ones.erase(block); } changed(); }
    void gain(DWORD g) override { { std::lock_guard h(lock); strength = g; } changed(); }
    void center(bool on) override { std::lock_guard g(lock); centered = on; }     // the command that follows tells it
    void command(Command c) override {
        {
            std::lock_guard g(lock);
            time();
            switch (c) {
                case ON: off = false; break;
                case OFF: off = true; break;
                case RESET: ones.clear(); paused = false; anew = true; break;
                case STOP_ALL: for (auto &[n, o] : ones) o.plays = false; paused = false; break;
                case PAUSE: paused = true; break;
                case GO_ON: paused = false; break;
            }
        }
        changed();
    }
};

class Hidpp final : public Logitech {
    enum : uint8_t { LONG_REPORT = 0x11, LONGEST_REPORT = 0x12, WHEEL = 0xFF, ME = 0x0D, ROOT = 0 };
    enum Method : uint8_t { GET_INFO, RESET_ALL, DOWNLOAD, SET_STATE, DESTROY, GET_GAINS = 7, SET_GAINS };      // 4.1
    enum State : uint8_t { AS_IT_IS, STOPPED, PLAYING, PAUSED };
    static constexpr WORD FORCE_FEEDBACK = 0x8123;
    // The answer that is waited for. It outlives the driver if a report comes as that goes.
    struct Inbox {
        std::mutex lock;
        int feature = -1, method = 0;
        std::vector<uint8_t> got;
        dispatch_semaphore_t here = dispatch_semaphore_create(0);
        ~Inbox() { dispatch_release(here); }
        void take(const uint8_t *r, size_t n) {
            std::lock_guard g(lock);
            if (n < 7 || (r[0] != LONG_REPORT && r[0] != LONGEST_REPORT) || r[1] != WHEEL || r[2] != feature || r[3] != (method << 4 | ME)) return;
            feature = -1;
            got.assign(r + 4, r + n);
            got.resize(16);
            dispatch_semaphore_signal(here);
        }
    };
    struct One { Play p; DWORD times = 1; bool plays = false, changed = false, begins = false; State state = AS_IT_IS; };
    const size_t long_size, longest_size;       // of the reports, 0 if there is none
    std::shared_ptr<Inbox> inbox = std::make_shared<Inbox>();
    std::atomic<int> is{-1};            // whether it has forces: -1 isn't known
    int asked = 0;
    uint8_t feature = 0;
    uint16_t boost = 0, found = 0xFFFF, gain_told = 0;      // the gains as they were, and as they are
    std::map<uint32_t, One> ones;
    std::vector<uint32_t> leaving;
    bool anew = false, wanted = false;  // wanted: the gain is the program's

    // On the queue. Every request is answered, and the next one waits for that, so that no answer is taken for another's.
    bool ask(uint8_t to, uint8_t method, const std::vector<uint8_t> &what, std::vector<uint8_t> *answer = nullptr) {
        size_t size = what.size() + 4 <= long_size ? long_size : longest_size;
        if (what.size() + 4 > size) return false;
        std::vector<uint8_t> r(size);
        r[0] = size == long_size ? LONG_REPORT : LONGEST_REPORT; r[1] = WHEEL; r[2] = to; r[3] = static_cast<uint8_t>(method << 4 | ME);
        std::copy(what.begin(), what.end(), r.begin() + 4);
        { std::lock_guard g(inbox->lock); inbox->feature = to; inbox->method = method; }
        while (!dispatch_semaphore_wait(inbox->here, DISPATCH_TIME_NOW)) {}
        if (!send(r) || dispatch_semaphore_wait(inbox->here, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC))) { std::lock_guard g(inbox->lock); inbox->feature = -1; return false; }
        if (answer) { std::lock_guard g(inbox->lock); *answer = inbox->got; }
        return true;
    }
    // 4.1.3: an effect as the wheel takes it. Times are in milliseconds, 0 being without an end, and numbers have their upper byte first.
    static std::vector<uint8_t> packed(uint32_t block, const One &o, bool begins) {
        static constexpr uint8_t types[] = { 0, 10, 2, 1, 3, 4, 5, 6, 7, 9, 8 };
        auto &p = o.p;
        std::vector<uint8_t> r = { static_cast<uint8_t>(block), static_cast<uint8_t>((begins ? 0x80 : 0) | types[p.kind]) };
        auto word = [&](long v) { r.push_back(static_cast<uint8_t>(v >> 8)); r.push_back(static_cast<uint8_t>(v)); };
        auto time = [&](double us, long least = 0) { word(std::clamp(std::lround(us / 1000), least, 0xFFFFl)); };
        double gain = p.gain / 10000.0;
        auto part = [&](double v, double most) { word(std::lround(std::clamp(v / 10000, -1.0, 1.0) * most)); };
        // It knows no repeats, so these make it longer. One that lasts longer than it can count ends early, which is better than never.
        if (p.duration == FOREVER || o.times == FOREVER) word(0); else time(static_cast<double>(p.duration) * std::max<DWORD>(o.times, 1), 1);
        time(p.delay);
        double way = gain * std::cos(p.angle * M_PI / 18000);
        if (p.kind >= 7) {
            LONG c[6] = {};
            std::copy_n(p.conditions.begin(), std::min<size_t>(6, p.conditions.size()), c);
            part(c[4] * gain, 0xFFFF); part(c[2] * gain, 0x7FFF); part(c[5], 0x7FFF); part(c[0], 0x7FFF); part(c[1] * gain, 0x7FFF); part(c[3] * gain, 0xFFFF);
            return r;
        }
        part(p.value[0] * way, 0x7FFF);
        if (p.kind) part(p.value[1] * way, 0x7FFF);
        // The phase has a sign and 16 bits, so it is taken to go around once in them.
        if (p.kind > 1) { time(static_cast<DWORD>(p.value[3]), 1); word(std::lround(p.value[2] / 36000.0 * 0x10000)); }
        for (int k = 0; k < 4; k += 2) { r.push_back(static_cast<uint8_t>(std::lround(p.shaped ? std::min(p.envelope[k] / 10000.0, 1.0) * gain * 255 : 0))); time(p.shaped ? p.envelope[k + 1] : 0); }
        return r;
    }
    void tell() override {
        std::vector<uint32_t> go;
        std::map<uint32_t, One> now;
        bool all_anew;
        uint16_t gain;
        {
            std::lock_guard g(lock);
            go = std::exchange(leaving, {});
            now = ones;
            for (auto &[n, o] : ones) { o.changed = o.begins = false; o.state = AS_IT_IS; }
            all_anew = std::exchange(anew, false);
            gain = !wanted ? found : off ? uint16_t{0} : static_cast<uint16_t>(std::lround(strength / 10000.0 * 0xFFFF));
        }
        // 4.1.2: this stops and frees all, and the wheel's own spring is on again.
        if (all_anew) ask(feature, RESET_ALL, {});
        else for (uint32_t n : go) ask(feature, DESTROY, { static_cast<uint8_t>(n) });
        if (gain != gain_told && ask(feature, SET_GAINS, { static_cast<uint8_t>(gain >> 8), static_cast<uint8_t>(gain), static_cast<uint8_t>(boost >> 8), static_cast<uint8_t>(boost) })) gain_told = gain;
        for (auto &[n, o] : now) {
            if (o.state == STOPPED) ask(feature, SET_STATE, { static_cast<uint8_t>(n), STOPPED });
            if (o.changed || o.begins) ask(feature, DOWNLOAD, packed(n, o, o.begins));
            if (o.state > STOPPED) ask(feature, SET_STATE, { static_cast<uint8_t>(n), o.state });
        }
    }
    template <class F> void with(uint32_t block, F f) { { std::lock_guard g(lock); auto i = ones.find(block); if (i == ones.end()) return; f(i->second); } changed(); }
    static void end(One &o) { if (o.plays || o.begins) o.state = STOPPED; o.plays = o.begins = false; }
public:
    Hidpp(const std::shared_ptr<hid::Device> &d) : Logitech(d), long_size(d->sizes.at({ hid::OUTPUT, LONG_REPORT }) / 8 + 1), longest_size(has_report(*d, LONGEST_REPORT, 24) ? d->sizes.at({ hid::OUTPUT, LONGEST_REPORT }) / 8 + 1 : 0) {
        d->hears = [box = inbox](const uint8_t *r, size_t n) { box->take(r, n); };
    }
    static bool may_be(const hid::Device &d) { return has_report(d, LONG_REPORT, 19); }
    bool ready() override {
        if (is >= 0) return is;
        dispatch_sync(queue, ^{
            if (is >= 0) return;
            std::vector<uint8_t> a;
            if (!ask(ROOT, 0, { FORCE_FEEDBACK >> 8, FORCE_FEEDBACK & 0xFF }, &a)) { if (++asked == 3) is = 0; return; }
            feature = a[0];
            bool good = feature && ask(feature, GET_INFO, {}, &a) && a[0] && a[1] & 1;
            if (good && ask(feature, GET_GAINS, {}, &a)) { found = gain_told = static_cast<uint16_t>(a[0] << 8 | a[1]); boost = static_cast<uint16_t>(a[2] << 8 | a[3]); }
            is = good;
        });
        return is == 1;
    }
    bool plays(uint32_t kind) const override { return kind < 11; }
    uint32_t create(const Play &p) override {
        __block uint32_t block = 0;
        One o;
        o.p = p;
        const One *made = &o;
        dispatch_sync(queue, ^{
            // What goes, goes before, so that there is room.
            tell();
            std::vector<uint8_t> a;
            if (ask(feature, DOWNLOAD, packed(0, *made, false), &a)) block = a[0];
        });
        if (block) { std::lock_guard g(lock); ones[block] = o; }
        return block;
    }
    void set(uint32_t block, const Play &p, int) override { with(block, [&](One &o) { o.p = p; o.changed = true; }); }
    void start(uint32_t block, DWORD times, bool alone) override { with(block, [&](One &o) { if (alone) for (auto &[n, x] : ones) if (&x != &o) end(x); o.plays = o.begins = true; o.state = AS_IT_IS; o.times = times; }); }
    void stop(uint32_t block) override { with(block, [](One &o) { o.plays = true; end(o); }); }
    void free(uint32_t block) override { { std::lock_guard g(lock); if (ones.erase(block)) leaving.push_back(block); } changed(); }
    void gain(DWORD g) override { { std::lock_guard h(lock); strength = g; wanted = true; } changed(); }
    void command(Command c) override {
        {
            std::lock_guard g(lock);
            switch (c) {
                case ON: off = false; break;
                case OFF: off = true; break;
                case RESET: ones.clear(); leaving.clear(); anew = true; wanted = false; break;
                case STOP_ALL: for (auto &[n, o] : ones) end(o); break;
                case PAUSE: for (auto &[n, o] : ones) if (o.plays) o.state = PAUSED; break;
                case GO_ON: for (auto &[n, o] : ones) if (o.plays) o.state = PLAYING; break;
            }
        }
        changed();
    }
};

} // namespace

namespace logitech {

bool is_wheel(const hid::Device &d) {
    if (d.vendor != LOGITECH) return false;
    for (WORD m : { DRIVING_FORCE, DRIVING_FORCE_PRO, G25, DRIVING_FORCE_GT, G27, G29, G29_CONSOLE, G920, G923_CONSOLE, G923_XBOX }) if (d.model == m) return true;
    return named(d, "G29 ") || named(d, "G920 ") || named(d, "G923 ");
}
std::shared_ptr<Wheel> open(const std::shared_ptr<hid::Device> &d) {
    if (!is_wheel(*d)) return nullptr;
    if (has_report(*d, 0, 7)) return std::make_shared<Classic>(d, uint8_t{0});
    if (has_report(*d, CONSOLE_REPORT, 7)) return std::make_shared<Classic>(d, CONSOLE_REPORT);
    return Hidpp::may_be(*d) ? std::make_shared<Hidpp>(d) : nullptr;
}
// A.2 and A.4. The first of two reports that A.4 has for a G29 in its PlayStation 3 mode is no report, but what USB sends before one.
std::vector<uint8_t> waking(const hid::Device &d) {
    if (d.vendor != LOGITECH) return {};
    auto report = [&](uint8_t id, std::initializer_list<uint8_t> what) { std::vector<uint8_t> r(8); r[0] = id; std::copy(what.begin(), what.end(), r.begin() + 1); return r; };
    if ((d.model == G29_CONSOLE || d.model == G923_CONSOLE) && has_report(d, CONSOLE_REPORT, 4)) { auto r = report(CONSOLE_REPORT, { 0xF8, 0x09, 0x05, 0x01 }); r.resize(d.sizes.at({ hid::OUTPUT, CONSOLE_REPORT }) / 8 + 1); return r; }
    bool old = d.model == DRIVING_FORCE, pro = d.model == DRIVING_FORCE_PRO;
    if (!has_report(d, 0, 7) || (!old && !pro && d.model != G25)) return {};
    // Newer than the table, whose first line would take it for a Driving Force GT.
    if (named(d, "G29 ")) return report(0, { 0xF8, 0x09, 0x05, 0x01 });
    if ((old || pro) && (d.version & 0xFF00) == 0x1300) return report(0, { 0xF8, 0x09, 0x03, 0x01 });
    if ((d.version & 0xFFF0) == 0x1230) return report(0, { 0xF8, 0x09, 0x04, 0x01 });
    if ((old || pro) && (d.version & 0xFF00) == 0x1200) return report(0, { 0xF8, 0x10 });
    if (old && (d.version & 0xF000) == 0x1000) return report(0, { 0xF8, 0x01 });
    return {};
}

} // namespace logitech
