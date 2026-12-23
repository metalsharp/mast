// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// See engine.hpp. Each device in use has an Endpoint, whose turn comes on the device's own thread: it mixes the
// streams that play into what the device takes, or hands what it recorded to those that record. That thread never
// waits for the program: it leaves word for the engine's own thread, which tells the clients.
//
// MAST_AUDIO=null has one device for output and one for input that aren't the Mac's: nothing is heard, and with
// MAST_AUDIO_FILE what was played is kept there as a WAV file. The input is a tone of 440 Hz.

#include "../common/realtime.hpp"
#include "engine.hpp"
#include <AudioToolbox/AudioToolbox.h>
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <dispatch/dispatch.h>
#include <mach/mach_time.h>
#include <map>
#include <mutex>
#include <os/lock.h>
#include <pthread.h>
#include <thread>
#include <time.h>

namespace audio {

uint64_t now() { return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100; }

std::vector<float> matrix(uint32_t in, uint32_t in_mask, uint32_t out, uint32_t out_mask) {
    std::vector<float> m(static_cast<size_t>(in) * out);
    auto set = [&](uint32_t o, uint32_t i, float g) { if (o < out && i < in) m[o * in + i] = std::max(m[o * in + i], g); };
    if (in == out && (in_mask == out_mask || !in_mask || !out_mask)) { for (uint32_t i = 0; i < in; i++) set(i, i, 1); return m; }
    if (!in_mask) in_mask = default_mask(in);
    if (!out_mask) out_mask = default_mask(out);
    // Where a speaker's channel is among a mask's, or -1.
    auto place = [](uint32_t mask, uint32_t speaker) { return mask & speaker ? __builtin_popcount(mask & (speaker - 1)) : -1; };
    if (in == 1) {                              // mono is in the middle: both front speakers
        for (uint32_t s : { 1u, 2u }) { int o = place(out_mask, s); if (o >= 0) set(static_cast<uint32_t>(o), 0, 1); }
        if (out == 1) set(0, 0, 1);
        return m;
    }
    constexpr float half = 0.70710678f;
    struct Fold { uint32_t speaker, to[2]; float gain; };
    static constexpr Fold folds[] = {
        { 0x4, { 0x1, 0x2 }, half }, { 0x10, { 0x200, 0x1 }, half }, { 0x20, { 0x400, 0x2 }, half }, { 0x200, { 0x10, 0x1 }, half }, { 0x400, { 0x20, 0x2 }, half },
        { 0x100, { 0x10, 0x20 }, half }, { 0x40, { 0x1, 0x4 }, half }, { 0x80, { 0x2, 0x4 }, half }, { 0x1, { 0x4, 0 }, half }, { 0x2, { 0x4, 0 }, half } };
    uint32_t channel = 0;
    for (uint32_t bit = 0; bit < 18 && channel < in; bit++) {
        uint32_t speaker = 1u << bit;
        if (!(in_mask & speaker)) continue;
        int o = place(out_mask, speaker);
        if (o >= 0) set(static_cast<uint32_t>(o), channel, 1);
        else if (speaker != 0x8)                // the low-frequency channel is left out when there is no speaker for it
            for (auto &f : folds) {
                if (f.speaker != speaker) continue;
                bool both = speaker == 0x4 || speaker == 0x100;     // a middle one goes to two; another to the first there is
                bool found = false;
                for (uint32_t t : f.to) { int p = t ? place(out_mask, t) : -1; if (p >= 0 && (both || !found)) { set(static_cast<uint32_t>(p), channel, both || t > 2 ? (both ? half : 1) : f.gain); found = true; } }
                if (!found) for (uint32_t t : { speaker & 0x510 ? 0x1u : 0x2u }) { int p = place(out_mask, t); if (p >= 0) set(static_cast<uint32_t>(p), channel, f.gain); }
            }
        channel++;
    }
    return m;
}

// Devices.

// MAST_AUDIO=silent, for tests: the Mac's own devices and their clocks, which get silence, and what they would have played goes
// to MAST_AUDIO_FILE.
static bool silent() { static const bool is = [] { const char *v = getenv("MAST_AUDIO"); return v && !strcmp(v, "silent"); }(); return is; }
// MAST_AUDIO=null, or null:RATE or null:RATE:CHANNELS for a device with those.
static const char *pretended_as() { static const char *const p = [] { const char *v = getenv("MAST_AUDIO"); return v && !strncmp(v, "null", 4) && (!v[4] || v[4] == ':') ? v + 4 : nullptr; }(); return p; }
static bool pretend() { return pretended_as() != nullptr; }

static std::string text_of(AudioObjectID o, AudioObjectPropertySelector what) {
    AudioObjectPropertyAddress a = { what, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
    CFStringRef s = nullptr;
    UInt32 size = sizeof s;
    if (AudioObjectGetPropertyData(o, &a, 0, nullptr, &size, &s) || !s) return "";
    char b[512] = "";
    CFStringGetCString(s, b, sizeof b, kCFStringEncodingUTF8);
    CFRelease(s);
    return b;
}
template <class T> static bool value(AudioObjectID o, AudioObjectPropertySelector what, T &out, AudioObjectPropertyScope scope = kAudioObjectPropertyScopeGlobal) {
    AudioObjectPropertyAddress a = { what, scope, kAudioObjectPropertyElementMain };
    UInt32 size = sizeof out;
    return AudioObjectGetPropertyData(o, &a, 0, nullptr, &size, &out) == 0;
}
static uint32_t channels_of(AudioObjectID o, bool input) {
    AudioObjectPropertyAddress a = { kAudioDevicePropertyStreamConfiguration, input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMain };
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(o, &a, 0, nullptr, &size) || size < sizeof(AudioBufferList)) return 0;
    std::vector<uint8_t> b(size);
    auto *list = reinterpret_cast<AudioBufferList *>(b.data());
    if (AudioObjectGetPropertyData(o, &a, 0, nullptr, &size, list)) return 0;
    uint32_t n = 0;
    for (UInt32 i = 0; i < list->mNumberBuffers; i++) n += list->mBuffers[i].mNumberChannels;
    return n;
}
static bool describe(AudioObjectID o, bool input, Device &d) {
    uint32_t channels = channels_of(o, input);
    if (!channels) return false;
    UInt32 hidden = 0;
    if (value(o, kAudioDevicePropertyIsHidden, hidden) && hidden) return false;
    d = {};
    d.object = o;
    d.input = input;
    d.id = text_of(o, kAudioDevicePropertyDeviceUID);
    d.name = text_of(o, kAudioObjectPropertyName);
    d.maker = text_of(o, kAudioObjectPropertyManufacturer);
    d.channels = std::min(channels, 8u);
    d.mask = default_mask(d.channels);
    Float64 rate = 48000;
    value(o, kAudioDevicePropertyNominalSampleRate, rate);
    d.rate = static_cast<uint32_t>(rate);
    AudioValueRange r = { 128, 4096 };
    value(o, kAudioDevicePropertyBufferFrameSizeRange, r);
    d.smallest = static_cast<uint32_t>(r.mMinimum);
    d.largest = static_cast<uint32_t>(r.mMaximum);
    value(o, kAudioDevicePropertyTransportType, d.transport);
    return !d.id.empty();
}
static Device pretended(bool input) {
    Device d;
    d.id = input ? "mast-null-input" : "mast-null-output";
    d.name = input ? "Null Microphone" : "Null Speakers";
    d.maker = "Mast";
    d.input = input;
    d.channels = input ? 1 : 2;
    unsigned rate = 0, channels = 0;
    if (sscanf(pretended_as(), ":%u:%u", &rate, &channels) > 0 && rate >= 8000 && rate <= 384000) d.rate = rate;
    if (!input && channels && channels <= 8) d.channels = channels;
    d.mask = default_mask(d.channels);
    return d;
}
std::vector<Device> devices(bool input) {
    if (pretend()) return { pretended(input) };
    std::vector<Device> out;
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, nullptr, &size)) return out;
    std::vector<AudioObjectID> ids(size / sizeof(AudioObjectID));
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &size, ids.data())) return out;
    for (auto id : ids) { Device d; if (describe(id, input, d)) out.push_back(d); }
    return out;
}
bool default_device(bool input, Device &out) {
    if (pretend()) { out = pretended(input); return true; }
    AudioObjectID id = 0;
    return value(kAudioObjectSystemObject, input ? kAudioHardwarePropertyDefaultInputDevice : kAudioHardwarePropertyDefaultOutputDevice, id) && id && describe(id, input, out);
}
bool find_device(const std::string &id, bool input, Device &out) {
    for (auto &d : devices(input)) if (d.id == id) { out = d; return true; }
    return false;
}

static std::mutex watching;
static std::map<int, std::function<void(Change, const Device &)>> watchers;
static std::vector<Device> known[2];
static Device was_default[2];
static void look() {
    std::vector<std::pair<Change, Device>> changes;
    std::vector<std::function<void(Change, const Device &)>> who;
    {
        std::lock_guard g(watching);
        for (int input = 0; input < 2; input++) {
            auto now = devices(input != 0);
            auto has = [](const std::vector<Device> &all, const Device &d) { return std::find_if(all.begin(), all.end(), [&](const Device &x) { return x.id == d.id; }); };
            for (auto &d : now) {
                auto old = has(known[input], d);
                if (old == known[input].end()) changes.push_back({ Change::added, d });
                else if (old->rate != d.rate || old->channels != d.channels) changes.push_back({ Change::format, d });
            }
            for (auto &d : known[input]) if (has(now, d) == now.end()) changes.push_back({ Change::removed, d });
            known[input] = now;
            Device d;
            if (!default_device(input != 0, d)) d = Device{ .input = input != 0 };
            if (d.id != was_default[input].id) changes.push_back({ Change::default_changed, d });
            was_default[input] = d;
        }
        for (auto &w : watchers) who.push_back(w.second);
    }
    for (auto &c : changes) for (auto &w : who) w(c.first, c.second);
}
static dispatch_queue_t watch_queue() { static dispatch_queue_t q = dispatch_queue_create("mast.audio.devices", DISPATCH_QUEUE_SERIAL); return q; }
int watch_devices(std::function<void(Change, const Device &)> what) {
    static std::once_flag once;
    std::call_once(once, [] {
        if (pretend()) return;
        for (int input = 0; input < 2; input++) { known[input] = devices(input != 0); default_device(input != 0, was_default[input]); }
        for (AudioObjectPropertySelector s : { kAudioHardwarePropertyDevices, kAudioHardwarePropertyDefaultOutputDevice, kAudioHardwarePropertyDefaultInputDevice }) {
            AudioObjectPropertyAddress a = { s, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
            AudioObjectAddPropertyListenerBlock(kAudioObjectSystemObject, &a, watch_queue(), ^(UInt32, const AudioObjectPropertyAddress *) { look(); });
        }
    });
    static int next;
    std::lock_guard g(watching);
    watchers[++next] = std::move(what);
    return next;
}
void unwatch_devices(int number) { std::lock_guard g(watching); watchers.erase(number); }

// The engine's thread, which calls the clients.

class Flow;
static std::mutex flows_lock;           // held while a client is called, so a stream that goes isn't being called
static std::vector<Flow *> flows;
static dispatch_semaphore_t bell;
static void ring_bell() { if (bell) dispatch_semaphore_signal(bell); }

static void keep(const float *frames, size_t bytes, const Device &d);
static void ran_dry(uint32_t reserve, const Device &d);

// Endpoints.

class Endpoint {
public:
    Device device;
    uint32_t turn = 0;                  // the frames that the device takes at a time
    uint32_t delay = 0;                 // the frames between its turn and the ear
    std::atomic<bool> gone{false};
    std::vector<Flow *> on;             // under `lock`
    os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;

    Endpoint(const Device &d, uint32_t wanted);
    ~Endpoint();
    void add(Flow *f);
    void remove(Flow *f);
    void work(const float *in, uint32_t in_channels, float *out, uint32_t out_channels, uint32_t frames);
private:
    AudioDeviceIOProcID proc = nullptr;
    AudioObjectPropertyListenerBlock listener = nullptr;
    bool playing = false;
    std::thread thread;                 // of a device that isn't the Mac's
    std::atomic<bool> stopping{false};
    void begin();
    void end();
    void pretend_to_work();
    static OSStatus io(AudioObjectID, const AudioTimeStamp *, const AudioBufferList *in, const AudioTimeStamp *, AudioBufferList *out, const AudioTimeStamp *, void *self);
};

// A stream. The ring's two sides each have a counter that only ever grows.
class Flow final : public Stream {
public:
    std::shared_ptr<Endpoint> end;
    Format format;
    bool input, loopback;
    std::vector<uint8_t> ring;
    uint32_t frames, size;                      // what the client knows of, and what there is with the reserve
    std::atomic<uint64_t> head{0}, tail{0};     // frames put in, and taken out
    std::atomic<bool> live{false}, rung{false};
    std::atomic<double> speed;                  // the frames of the ring for one of the device's
    std::vector<std::atomic<float>> gains, peaks;
    std::atomic<float> whole{1};
    std::vector<float> mix;                     // [device's channel * ours + our channel]
    std::vector<float> last;                    // what the volume was at the end of the turn before
    std::function<void()> client;
    // For the position: the frames before the present turn, how many are in it, and when it began.
    mutable os_unfair_lock clock = OS_UNFAIR_LOCK_INIT;
    uint64_t before = 0, began = 0;
    uint32_t in_turn = 0;
    // The device's side of the ring, as floats: what the resampler has read and not used.
    std::vector<float> window, scratch;
    double at = 0;                              // where in `window` the next frame is
    uint32_t held = 0;                          // the frames in `window`
    // The reserve of a lenient stream, in frames of the ring: what is to wait there beyond what the client is told, and the most
    // of it. The device's thread sets it: up by how long a hole was, down when there was much more than needed for 20 s.
    std::atomic<uint32_t> reserve{0};
    uint32_t most = 0;
    uint32_t hole = 0;                          // the device's frames since the stream ran dry
    bool broken = false;                        // it fell silent, and comes back
    bool flowing = false;                       // it has played something since it was started or ran dry
    uint32_t least = UINT32_MAX, watched = 0;   // the fewest frames that waited after a turn, and over how many of the device's

    Flow(std::shared_ptr<Endpoint> e, const Format &f, uint32_t count, bool loop)
        : end(std::move(e)), format(f), input(end->device.input || loop), loopback(loop), ring(static_cast<size_t>(count) * f.frame()), frames(count), size(count), gains(f.channels), peaks(f.channels) {
        for (auto &g : gains) g = 1;
        for (auto &p : peaks) p = 0;
        last.assign(f.channels, 1);
        speed = static_cast<double>(f.rate) / end->device.rate;
        auto &d = end->device;
        mix = input ? matrix(d.channels, d.mask, f.channels, f.mask) : matrix(f.channels, f.mask, d.channels, d.mask);
        window.resize(static_cast<size_t>(std::max(d.largest, 4096u) * 17 + 64) * std::max(f.channels, d.channels));
        scratch.resize(window.size());
        std::lock_guard g(flows_lock);
        flows.push_back(this);
    }
    ~Flow() override {
        stop();
        std::lock_guard g(flows_lock);
        flows.erase(std::find(flows.begin(), flows.end(), this));
    }
    bool start() override {
        if (end->gone) return false;
        if (!live.exchange(true)) end->add(this);
        return true;
    }
    void stop() override {
        if (!live) return;
        end->remove(this);
        live = false;
        hole = 0;
        flowing = false;
        os_unfair_lock_lock(&clock);
        before += in_turn;
        in_turn = 0;
        os_unfair_lock_unlock(&clock);
    }
    bool running() const override { return live; }
    void reset() override {
        os_unfair_lock_lock(&clock);
        head = tail = before = 0;
        in_turn = 0;
        held = 0;
        at = 0;
        hole = 0;
        flowing = false;
        os_unfair_lock_unlock(&clock);
    }
    uint32_t filled() const { return static_cast<uint32_t>(head.load(std::memory_order_acquire) - tail.load(std::memory_order_acquire)); }
    uint32_t waiting() const override { uint32_t n = filled(), r = reserve; return n > r ? std::min(n - r, frames) : 0; }
    uint32_t room() const override { return frames; }
    bool dry() const override { return !filled(); }
    void lenient() override {
        if (input || live || most) return;
        most = format.rate * 80 / 1000;
        size += most;
        ring.resize(static_cast<size_t>(size) * format.frame());
    }
    void copy_in(const void *from, uint32_t count) {
        uint64_t h = head.load(std::memory_order_relaxed);
        uint32_t each = format.frame();
        for (uint32_t done = 0; done < count;) {
            auto place = static_cast<uint32_t>((h + done) % size);
            uint32_t n = std::min(count - done, size - place);
            uint8_t *to = &ring[static_cast<size_t>(place) * each];
            if (from) memcpy(to, static_cast<const uint8_t *>(from) + static_cast<size_t>(done) * each, static_cast<size_t>(n) * each);
            else memset(to, format.sample == Sample::u8 ? 0x80 : 0, static_cast<size_t>(n) * each);
            done += n;
        }
        head.store(h + count, std::memory_order_release);
    }
    void copy_out(void *to, uint32_t count) {
        uint64_t t = tail.load(std::memory_order_relaxed);
        uint32_t each = format.frame();
        for (uint32_t done = 0; done < count;) {
            auto place = static_cast<uint32_t>((t + done) % size);
            uint32_t n = std::min(count - done, size - place);
            if (to) memcpy(static_cast<uint8_t *>(to) + static_cast<size_t>(done) * each, &ring[static_cast<size_t>(place) * each], static_cast<size_t>(n) * each);
            done += n;
        }
        tail.store(t + count, std::memory_order_release);
    }
    uint32_t write(const void *from, uint32_t count) override { 
        count = std::min(count, frames - waiting());
        copy_in(from, count);
        // One that writes a turn's frames each time it is told to is told again until the reserve is full.
        if (count && reserve && !waiting()) { rung = true; ring_bell(); }
        return count;
    }
    uint32_t read(void *to, uint32_t count) override { count = std::min(count, waiting()); copy_out(to, count); return count; }
    uint64_t position(uint64_t *when) const override {
        os_unfair_lock_lock(&clock);
        uint64_t t = now(), p = before;
        if (live && in_turn) p += std::min<uint64_t>(in_turn, static_cast<uint64_t>(static_cast<double>(t - began) * 1e-7 * end->device.rate * speed));
        os_unfair_lock_unlock(&clock);
        if (when) *when = t;
        return p;
    }
    void volume(uint32_t channel, float gain) override { if (channel < gains.size()) gains[channel] = gain; }
    void master(float gain) override { whole = gain; }
    void rate(double hz) override { speed = hz / end->device.rate; }
    float peak(uint32_t channel) override { return channel < peaks.size() ? peaks[channel].exchange(0) : 0; }
    void on_turn(std::function<void()> what) override { std::lock_guard g(flows_lock); client = std::move(what); }
    bool lost() const override { return end->gone; }
    uint32_t turn() const override { return end->turn; }
    uint32_t latency() const override { return end->delay; }

    void took(uint32_t n) {
        os_unfair_lock_lock(&clock);
        before += in_turn;
        in_turn = n;
        began = now();
        os_unfair_lock_unlock(&clock);
    }
    // On the device's thread: the next `count` frames of the device's rate, added to `out`.
    void play(float *out, uint32_t out_channels, uint32_t count) {
        if (most) judge(count);
        uint32_t c = format.channels;
        double step = speed;
        // What the frames need of the ring. Each comes from the two before it and the two after.
        bool plain = step == 1 && at == 0;
        auto need = plain ? count : static_cast<uint32_t>(at + step * count) + 3;
        need = std::min(need, static_cast<uint32_t>(window.size() / c));
        uint32_t taken = 0;
        if (need > held) {
            taken = std::min(need - held, filled());
            if (taken) {
                copy_out(scratch.data(), taken);
                to_float(format.sample, scratch.data(), window.data() + static_cast<size_t>(held) * c, static_cast<size_t>(taken) * c);
            }
        }
        uint32_t have = held + taken;
        const float *w = window.data();
        std::vector<float> &s = scratch;
        uint32_t made = 0;
        if (plain) { made = std::min(count, have); memcpy(s.data(), w, static_cast<size_t>(made) * c * 4); }
        else {
            // At the end of what is there the last frames stand for the missing ones, so that a stream that ends does so whole.
            for (; made < count; made++) {
                double p = at + step * made;
                auto i = static_cast<uint32_t>(p);
                if (i >= have) break;
                auto t = static_cast<float>(p - i);
                const float *x1 = w + static_cast<size_t>(i) * c, *x0 = i ? x1 - c : x1, *x2 = i + 1 < have ? x1 + c : x1, *x3 = i + 2 < have ? x1 + 2 * c : x2;
                for (uint32_t k = 0; k < c; k++) {      // a cubic through four samples (Catmull-Rom)
                    float a = x0[k], b = x1[k], d = x2[k], e = x3[k];
                    s[static_cast<size_t>(made) * c + k] = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
                }
            }
        }
        // Keep what the next turn still needs.
        double next = plain ? made : at + step * made;
        auto used = std::min(static_cast<uint32_t>(next), have);
        if (used && !plain) used -= 1;                  // the frame before the next one
        held = have - used;
        if (held) memmove(window.data(), w + static_cast<size_t>(used) * c, static_cast<size_t>(held) * c * 4);
        at = held ? next - used : 0;
        took(taken);
        if (!made) return;
        // A stream that runs dry now and then falls silent and comes back without a click.
        if (most && reserve && made < count && !filled()) {
            uint32_t n = std::min(made, 96u);
            for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < c; k++) s[static_cast<size_t>(made - 1 - i) * c + k] *= static_cast<float>(i) / static_cast<float>(n);
            broken = true;
        } else if (broken) {
            uint32_t n = std::min(made, 96u);
            for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < c; k++) s[static_cast<size_t>(i) * c + k] *= static_cast<float>(i) / static_cast<float>(n);
            broken = false;
        }
        // The volume goes to its new value over the turn, without a click.
        float gain[32];
        for (uint32_t k = 0; k < c && k < 32; k++) gain[k] = gains[k] * whole;
        for (uint32_t k = 0; k < c && k < 32; k++) {
            float g = last[k], by = (gain[k] - g) / static_cast<float>(made), top = 0;
            for (uint32_t i = 0; i < made; i++) { float &v = s[static_cast<size_t>(i) * c + k]; g += by; v *= g; top = std::max(top, std::fabs(v)); }
            last[k] = gain[k];
            if (top > peaks[k]) peaks[k] = top;
        }
        for (uint32_t o = 0; o < out_channels && o < end->device.channels; o++)
            for (uint32_t k = 0; k < c; k++) {
                float g = mix[static_cast<size_t>(o) * c + k];
                if (g != 0) for (uint32_t i = 0; i < made; i++) out[static_cast<size_t>(i) * out_channels + o] += g * s[static_cast<size_t>(i) * c + k];
            }
    }
    // On the device's thread, before a turn of `count` frames: whether the reserve is right.
    void judge(uint32_t count) {
        uint32_t n = filled(), r = reserve;
        if (!n && flowing) {
            if (!hole) ran_dry(r, end->device);
            hole += count; if (hole > end->device.rate / 4) { flowing = false; hole = 0; }
            return;
        }
        if (n && hole) {
            // It was late, not at its end. The hole, and half a turn more.
            uint32_t more = static_cast<uint32_t>((hole + count / 2) * speed.load());
            reserve = std::min(most, r + more);
            hole = watched = 0;
            least = UINT32_MAX;
            return;
        }
        if (n) flowing = true;
        if (!r) return;
        least = std::min(least, n);
        watched += count;
        if (watched < 20 * end->device.rate) return;
        // What was never used goes, a turn at a time.
        auto turn = static_cast<uint32_t>(count * speed.load());
        if (least > 3 * turn) reserve = r > turn ? r - turn : 0;
        watched = 0;
        least = UINT32_MAX;
    }
    // What the device recorded, or played, to the ring. What doesn't fit is lost, the oldest first.
    void record(const float *in, uint32_t in_channels, uint32_t count) {
        uint32_t c = format.channels, d = end->device.channels;
        double step = 1 / speed;                        // the device's frames for one of the ring's
        // Mixed to our channels, after what is left of the turn before.
        for (uint32_t i = 0; i < count; i++)
            for (uint32_t k = 0; k < c; k++) {
                float v = 0;
                for (uint32_t x = 0; x < d && x < in_channels; x++) v += mix[static_cast<size_t>(k) * d + x] * in[static_cast<size_t>(i) * in_channels + x];
                window[static_cast<size_t>(held + i) * c + k] = v * gains[k] * whole;
            }
        uint32_t have = held + count, made = 0;
        std::vector<float> &s = scratch;
        while (at + 1 < have && static_cast<size_t>(made + 1) * c <= s.size()) {
            auto i = static_cast<uint32_t>(at);
            auto t = static_cast<float>(at - i);
            for (uint32_t k = 0; k < c; k++) {
                float a = window[static_cast<size_t>(i) * c + k], b = window[static_cast<size_t>(i + 1) * c + k];
                float v = a + (b - a) * t;
                s[static_cast<size_t>(made) * c + k] = v;
                if (std::fabs(v) > peaks[k]) peaks[k] = std::fabs(v);
            }
            made++;
            at += step;
        }
        auto used = std::min(static_cast<uint32_t>(at), have);
        held = have - used;
        memmove(window.data(), window.data() + static_cast<size_t>(used) * c, static_cast<size_t>(held) * c * 4);
        at -= used;
        uint32_t fits = std::min(made, frames - waiting());
        if (fits) {
            from_float(format.sample, s.data(), window.data() + static_cast<size_t>(held) * c, static_cast<size_t>(fits) * c);
            copy_in(window.data() + static_cast<size_t>(held) * c, fits);
        }
        took(made);
    }
};

static void clients() {
    pthread_setname_np("mast.audio");
    realtime();
    for (;;) {
        dispatch_semaphore_wait(bell, DISPATCH_TIME_FOREVER);
        std::lock_guard g(flows_lock);
        for (Flow *f : flows) if (f->rung.exchange(false) && f->client) f->client();
    }
}

Endpoint::Endpoint(const Device &d, uint32_t wanted) : device(d) {
    static std::once_flag once;
    std::call_once(once, [] { bell = dispatch_semaphore_create(0); std::thread(clients).detach(); });
    turn = std::clamp(wanted ? wanted : d.rate / 100, d.smallest, d.largest);
    if (!d.object) { delay = turn; return; }
    AudioObjectPropertyScope scope = d.input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput;
    AudioObjectPropertyAddress a = { kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
    UInt32 size = turn;
    AudioObjectSetPropertyData(d.object, &a, 0, nullptr, sizeof size, &size);
    if (value(d.object, kAudioDevicePropertyBufferFrameSize, size)) turn = size;
    UInt32 late = 0, safe = 0;
    value(d.object, kAudioDevicePropertyLatency, late, scope);
    value(d.object, kAudioDevicePropertySafetyOffset, safe, scope);
    delay = turn + late + safe;
    AudioDeviceCreateIOProcID(d.object, io, this, &proc);
    // The device going, or getting another rate, ends the streams on it, as on Windows.
    std::atomic<bool> *flag = &gone;
    AudioObjectID object = d.object;
    uint32_t rate = d.rate;
    listener = Block_copy(^(UInt32, const AudioObjectPropertyAddress *) {
        UInt32 alive = 0;
        Float64 hz = 0;
        if (!value(object, kAudioDevicePropertyDeviceIsAlive, alive) || !alive || (value(object, kAudioDevicePropertyNominalSampleRate, hz) && static_cast<uint32_t>(hz) != rate)) {
            *flag = true;
            {   // Those that wait for the next turn hear of it.
                os_unfair_lock_lock(&this->lock);
                for (Flow *f : this->on) f->rung = true;
                os_unfair_lock_unlock(&this->lock);
            }
            ring_bell();
        }
    });
    for (AudioObjectPropertySelector s : { kAudioDevicePropertyDeviceIsAlive, kAudioDevicePropertyNominalSampleRate }) {
        AudioObjectPropertyAddress p = { s, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
        AudioObjectAddPropertyListenerBlock(d.object, &p, watch_queue(), listener);
    }
}
Endpoint::~Endpoint() {
    end();
    if (!device.object) return;
    for (AudioObjectPropertySelector s : { kAudioDevicePropertyDeviceIsAlive, kAudioDevicePropertyNominalSampleRate }) {
        AudioObjectPropertyAddress p = { s, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
        AudioObjectRemovePropertyListenerBlock(device.object, &p, watch_queue(), listener);
    }
    // One that is being called now is let finish.
    dispatch_sync(watch_queue(), ^{});
    Block_release(listener);
    if (proc) AudioDeviceDestroyIOProcID(device.object, proc);
}
void Endpoint::add(Flow *f) {
    os_unfair_lock_lock(&lock);
    on.push_back(f);
    bool first = !playing;
    playing = true;
    os_unfair_lock_unlock(&lock);
    if (first) begin();
}
void Endpoint::remove(Flow *f) {
    os_unfair_lock_lock(&lock);
    on.erase(std::remove(on.begin(), on.end(), f), on.end());
    bool last = on.empty() && playing;
    if (last) playing = false;
    os_unfair_lock_unlock(&lock);
    if (last) end();
}
static std::mutex beginning;
void Endpoint::begin() {
    std::lock_guard g(beginning);
    if (device.object) { AudioDeviceStart(device.object, proc); return; }
    if (thread.joinable()) { stopping = true; thread.join(); }
    stopping = false;
    thread = std::thread([this] { pretend_to_work(); });
}
void Endpoint::end() {
    std::lock_guard g(beginning);
    if (device.object) { if (proc) AudioDeviceStop(device.object, proc); return; }
    stopping = true;
    if (thread.joinable()) thread.join();
}
void Endpoint::work(const float *in, uint32_t in_channels, float *out, uint32_t out_channels, uint32_t frames) {
    os_unfair_lock_lock(&lock);
    if (out) {
        for (Flow *f : on) if (!f->loopback) f->play(out, out_channels, frames);
        for (Flow *f : on) if (f->loopback) f->record(out, out_channels, frames);
        for (size_t i = 0; i < static_cast<size_t>(frames) * out_channels; i++) out[i] = std::clamp(out[i], -1.0f, 1.0f);
    } else if (in) for (Flow *f : on) f->record(in, in_channels, frames);
    for (Flow *f : on) f->rung = true;
    os_unfair_lock_unlock(&lock);
    ring_bell();
}
OSStatus Endpoint::io(AudioObjectID, const AudioTimeStamp *, const AudioBufferList *in, const AudioTimeStamp *, AudioBufferList *out, const AudioTimeStamp *, void *self) {
    auto *e = static_cast<Endpoint *>(self);
    if (e->device.input) {
        if (in && in->mNumberBuffers && in->mBuffers[0].mData && in->mBuffers[0].mNumberChannels)
            e->work(static_cast<const float *>(in->mBuffers[0].mData), in->mBuffers[0].mNumberChannels, nullptr, 0, in->mBuffers[0].mDataByteSize / 4 / in->mBuffers[0].mNumberChannels);
        return 0;
    }
    if (!out || !out->mNumberBuffers) return 0;
    if (silent()) {
        for (UInt32 i = 0; i < out->mNumberBuffers; i++) if (out->mBuffers[i].mData) memset(out->mBuffers[i].mData, 0, out->mBuffers[i].mDataByteSize);
        uint32_t all = 0;
        for (UInt32 i = 0; i < out->mNumberBuffers; i++) all += out->mBuffers[i].mNumberChannels;
        if (!all) return 0;
        uint32_t n = out->mBuffers[0].mDataByteSize / 4 / std::max(out->mBuffers[0].mNumberChannels, 1u), channels = e->device.channels;
        auto *b = new std::vector<float>(static_cast<size_t>(n) * channels);
        e->work(nullptr, 0, b->data(), channels, n);
        static dispatch_queue_t writer = dispatch_queue_create("mast.audio.file", DISPATCH_QUEUE_SERIAL);
        Device d = e->device;
        dispatch_async(writer, ^{ keep(b->data(), b->size() * 4, d); delete b; });
        return 0;
    }
    for (UInt32 i = 0; i < out->mNumberBuffers; i++) if (out->mBuffers[i].mData) memset(out->mBuffers[i].mData, 0, out->mBuffers[i].mDataByteSize);
    AudioBuffer &b = out->mBuffers[0];
    if (!b.mData || !b.mNumberChannels) return 0;
    uint32_t frames = b.mDataByteSize / 4 / b.mNumberChannels;
    if (out->mNumberBuffers == 1) { e->work(nullptr, 0, static_cast<float *>(b.mData), b.mNumberChannels, frames); return 0; }
    // A device with a buffer for each channel or pair: mixed together, then taken apart.
    static thread_local std::vector<float> together;
    uint32_t all = e->device.channels;
    together.assign(static_cast<size_t>(frames) * all, 0);
    e->work(nullptr, 0, together.data(), all, frames);
    uint32_t first = 0;
    for (UInt32 i = 0; i < out->mNumberBuffers; i++) {
        AudioBuffer &o = out->mBuffers[i];
        auto *to = static_cast<float *>(o.mData);
        if (to) for (uint32_t c = 0; c < o.mNumberChannels && first + c < all; c++) for (uint32_t k = 0; k < frames && k < o.mDataByteSize / 4 / o.mNumberChannels; k++) to[k * o.mNumberChannels + c] = together[k * all + first + c];
        first += o.mNumberChannels;
    }
    return 0;
}

// With MAST_AUDIO_FILE, FILE.dry has when a stream had nothing to play, in seconds of the file, and its reserve in frames: a
// silence in the file that isn't told here is the program's own.
static std::atomic<uint64_t> kept_frames;
static void ran_dry(uint32_t reserve, const Device &d) {
    static const char *to = getenv("MAST_AUDIO_FILE");
    if (!to || !*to) return;
    static FILE *f = fopen((std::string(to) + ".dry").c_str(), "w");
    if (f) { fprintf(f, "%.4f reserve %u\n", static_cast<double>(kept_frames.load()) / d.rate, reserve); fflush(f); }
}
// The file that a pretended device plays to: a WAV of 32-bit floats, whose sizes are written at the end.
static std::mutex file_lock;
static FILE *file;
static uint32_t file_size;
static void keep(const float *frames, size_t bytes, const Device &d) {
    std::lock_guard g(file_lock);
    if (!file) {
        const char *path = getenv("MAST_AUDIO_FILE");
        if (!path || !(file = fopen(path, "wb"))) return;
        WAVEFORMATEX w = { WAVE_FORMAT_IEEE_FLOAT, static_cast<WORD>(d.channels), d.rate, d.rate * d.channels * 4, static_cast<WORD>(d.channels * 4), 32, 0 };
        uint32_t sixteen = 16, none = 0;
        fwrite("RIFF", 1, 4, file); fwrite(&none, 4, 1, file); fwrite("WAVEfmt ", 1, 8, file); fwrite(&sixteen, 4, 1, file); fwrite(&w, 1, 16, file); fwrite("data", 1, 4, file); fwrite(&none, 4, 1, file);
    }
    fwrite(frames, 1, bytes, file);
    file_size += static_cast<uint32_t>(bytes);
    kept_frames += bytes / 4 / d.channels;
}
void leave() {
    std::lock_guard g(file_lock);
    if (!file) return;
    uint32_t all = file_size + 36;
    fseek(file, 4, SEEK_SET); fwrite(&all, 4, 1, file);
    fseek(file, 40, SEEK_SET); fwrite(&file_size, 4, 1, file);
    fclose(file);
    file = nullptr;
}
void Endpoint::pretend_to_work() {
    realtime();
    std::vector<float> b(static_cast<size_t>(turn) * device.channels);
    double phase = 0;
    uint64_t next = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), each = static_cast<uint64_t>(turn) * 1000000000 / device.rate;
    while (!stopping) {
        if (device.input) {
            for (uint32_t i = 0; i < turn; i++) { b[i] = 0.25f * static_cast<float>(std::sin(phase)); phase += 2 * M_PI * 440 / device.rate; }
            work(b.data(), 1, nullptr, 0, turn);
        } else {
            std::fill(b.begin(), b.end(), 0.0f);
            work(nullptr, 0, b.data(), device.channels, turn);
            keep(b.data(), b.size() * 4, device);
        }
        next += each;
        uint64_t t = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        if (next > t) { timespec wait = { static_cast<time_t>((next - t) / 1000000000), static_cast<long>((next - t) % 1000000000) }; nanosleep(&wait, nullptr); }
        else if (t - next > 100000000) next = t;
    }
}

std::unique_ptr<Stream> open(const Device &device, const Format &format, uint32_t ring, uint32_t turn, bool loopback) {
    if (format.sample == Sample::none || format.channels > 32 || !ring) return nullptr;
    // Streams of a device share its Endpoint. One that asks for shorter turns has them, and the others with it.
    static std::mutex m;
    static std::map<std::pair<std::string, bool>, std::weak_ptr<Endpoint>> all;
    std::lock_guard g(m);
    auto &slot = all[{ device.id, device.input }];
    auto e = slot.lock();
    if (!e || e->gone || e->device.rate != device.rate || (turn && turn < e->turn)) { e = std::make_shared<Endpoint>(device, turn); slot = e; }
    return std::make_unique<Flow>(e, format, ring, loopback);
}

} // namespace audio
