// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// MIDI output on the Mac's General MIDI synthesizer, the MIDI stream functions, and .mid files for MCI; and sounds
// from files, which the Mac decodes. MIDI input is in midiin.cpp.

#include "../common/realtime.hpp"
#include "winmm.hpp"
#include <AudioToolbox/AudioToolbox.h>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <pthread.h>
#include <thread>

using audio::Sample;
using Hold = std::unique_lock<std::mutex>;

namespace {

// The synthesizer with a stream. Its thread computes 10 ms at a time; `before` is called first with how many
// microseconds of sound come next, and may play notes.
class Synth {
    AudioUnit unit = nullptr;
    std::unique_ptr<audio::Stream> stream;
    std::thread thread;
    std::atomic<bool> ending{false};
    dispatch_semaphore_t bell = dispatch_semaphore_create(0);
    double time = 0;
    std::mutex lock;
    std::vector<std::array<BYTE, 3>> notes;
    std::vector<std::vector<BYTE>> sysex;
    uint32_t rate = 44100;
    void run() {
        pthread_setname_np("mast.midi");
        realtime();
        uint32_t n = rate / 100;
        std::vector<float> left(n), right(n), both(2 * static_cast<size_t>(n));
        while (!ending) {
            dispatch_semaphore_wait(bell, dispatch_time(DISPATCH_TIME_NOW, 50000000));
            while (!ending && stream->waiting() < 2 * n) {
                if (before) before(10000);
                decltype(notes) now;
                decltype(sysex) long_ones;
                { std::lock_guard g(lock); now.swap(notes); long_ones.swap(sysex); }
                for (auto &s : long_ones) MusicDeviceSysEx(unit, s.data(), static_cast<UInt32>(s.size()));
                for (auto &m : now) MusicDeviceMIDIEvent(unit, m[0], m[1], m[2], 0);
                struct { AudioBufferList list; AudioBuffer second; } b;
                b.list.mNumberBuffers = 2;
                b.list.mBuffers[0] = { 1, n * 4, left.data() };
                b.list.mBuffers[1] = { 1, n * 4, right.data() };
                AudioUnitRenderActionFlags f = 0;
                AudioTimeStamp t = {};
                t.mFlags = kAudioTimeStampSampleTimeValid;
                t.mSampleTime = time;
                time += n;
                if (AudioUnitRender(unit, &f, &t, 0, n, &b.list)) { std::fill(left.begin(), left.end(), 0.0f); std::fill(right.begin(), right.end(), 0.0f); }
                for (uint32_t i = 0; i < n; i++) { both[2 * i] = left[i]; both[2 * i + 1] = right[i]; }
                stream->write(both.data(), n);
            }
        }
    }
public:
    std::function<void(uint32_t)> before;
    bool open() {
        audio::Device d;
        if (!audio::default_device(false, d)) return false;
        AudioComponentDescription what = { kAudioUnitType_MusicDevice, kAudioUnitSubType_DLSSynth, kAudioUnitManufacturer_Apple, 0, 0 };
        AudioComponent c = AudioComponentFindNext(nullptr, &what);
        if (!c || AudioComponentInstanceNew(c, &unit)) return false;
        AudioStreamBasicDescription f = { static_cast<Float64>(rate), kAudioFormatLinearPCM, static_cast<AudioFormatFlags>(kAudioFormatFlagsNativeFloatPacked) | static_cast<AudioFormatFlags>(kAudioFormatFlagIsNonInterleaved), 4, 1, 4, 2, 32, 0 };
        UInt32 most = rate / 100;
        AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &f, sizeof f);
        AudioUnitSetProperty(unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &most, sizeof most);
        if (AudioUnitInitialize(unit)) return false;
        stream = audio::open(d, { Sample::f32, 2, rate, 3 }, rate / 100 * 3, 0);
        if (!stream) return false;
        stream->on_turn([this] { dispatch_semaphore_signal(bell); });
        stream->start();
        return true;
    }
    void begin() { thread = std::thread([this] { run(); }); dispatch_semaphore_signal(bell); }
    ~Synth() {
        ending = true;
        dispatch_semaphore_signal(bell);
        if (thread.joinable()) thread.join();
        stream.reset();
        if (unit) { AudioUnitUninitialize(unit); AudioComponentInstanceDispose(unit); }
        dispatch_release(bell);
    }
    void play(DWORD m) { std::lock_guard g(lock); notes.push_back({ static_cast<BYTE>(m), static_cast<BYTE>(m >> 8 & 127), static_cast<BYTE>(m >> 16 & 127) }); }
    void play(const BYTE *p, size_t n) { std::lock_guard g(lock); sysex.emplace_back(p, p + n); }
    void quiet() { for (DWORD c = 0; c < 16; c++) { play(0xB0 | c | 120 << 8); play(0xB0 | c | 123 << 8); play(0xB0 | c | 64 << 8); } }
    void volume(float l, float r) { if (stream) { stream->volume(0, l); stream->volume(1, r); } }
    void master(float g) { if (stream) stream->master(g); }
};

class MidiOut {
public:
    Synth synth;                        // the last to be made is the first to go: its thread uses what is below
    std::mutex lock;
    Teller teller;
    bool stream = false, paused = true;
    // The stream's part: blocks of MIDIEVENTs.
    struct Block { Header h; DWORD at; };
    std::deque<Block> blocks;
    DWORD division = 96, tempo = 500000;
    double wait = 0, ticks = 0, ms = 0; // to the next event in microseconds; and where the stream is
    bool counted = false;               // the next event's delta is in `wait`
    void turn(uint32_t us) {
        std::vector<std::pair<Header, DWORD>> tell;      // finished blocks, and callbacks at a place of one
        {
            Hold h(lock);
            if (!stream || paused || blocks.empty()) return;
            double left = us;
            while (!blocks.empty()) {
                auto &b = blocks.front();
                if (b.at + 12 > b.h.recorded()) { tell.push_back({ b.h, 0xFFFFFFFF }); blocks.pop_front(); counted = false; continue; }
                DWORD e[3];
                memcpy(e, b.h.data() + b.at, 12);
                double tick = division & 0x8000 ? 1e6 / ((256 - (division >> 8 & 0xFF)) * std::max(division & 0xFF, 1u)) : static_cast<double>(tempo) / std::max(division, 1u);
                if (!counted) { wait += e[0] * tick; counted = true; }
                if (wait > left) { wait -= left; ticks += left / tick; ms += left / 1000; left = 0; break; }
                left -= wait;
                ticks += wait / tick;
                ms += wait / 1000;
                wait = 0;
                counted = false;
                DWORD kind = e[2] >> 24, size = 12;
                if (kind & 0x80) {      // MEVT_F_LONG: its data follows
                    DWORD n = e[2] & 0xFFFFFF;
                    size += (n + 3) & ~3u;
                    if ((kind & 0x3F) == 0 && b.at + 12 + n <= b.h.recorded()) synth.play(b.h.data() + b.at + 12, n);
                }
                else if ((kind & 0x3F) == 0) synth.play(e[2] & 0xFFFFFF);
                else if ((kind & 0x3F) == 1) tempo = std::max(e[2] & 0xFFFFFF, 1u);
                if (kind & 0x40) { b.h.offset() = b.at; tell.push_back({ b.h, b.at }); }
                b.at += size;
            }
        }
        for (auto &[h, at] : tell) {
            if (at == 0xFFFFFFFF) done(h); else teller.tell(0x3CA, reinterpret_cast<uint64_t>(h.at), 0);       // MOM_POSITIONCB
        }
    }
    void done(Header h) { h.flags() = (h.flags() & ~WHDR_INQUEUE) | WHDR_DONE; teller.tell(0x3C9, reinterpret_cast<uint64_t>(h.at), 0); }
    std::vector<Header> clear() { Hold h(lock); std::vector<Header> v; for (auto &b : blocks) v.push_back(b.h); blocks.clear(); wait = 0; counted = false; return v; }
};
Handles<MidiOut> outs(0x20000);
std::atomic<DWORD> midi_volume{0xFFFFFFFF};

UINT midiOutGetNumDevs() { return audio::devices(false).empty() ? 0 : 1; }
template <class Text> MMRESULT caps(uintptr_t id, void *out, UINT n) {
#pragma pack(push, 1)
    struct { WORD maker, product; UINT version; Text name[32]; WORD technology, voices, notes, mask; DWORD support; } c = {};
#pragma pack(pop)
    if (!out) return MMSYSERR_INVALPARAM;
    if (id && static_cast<UINT>(id) != 0xFFFFFFFF && !outs.get(id)) return MMSYSERR_BADDEVICEID;
    c.maker = 1; c.product = 27; c.version = 0x0100;
    put_text(c.name, 32, "Microsoft GS Wavetable Synth");
    c.technology = 7;                   // MOD_SWSYNTH
    c.voices = c.notes = 32;
    c.mask = 0xFFFF;
    c.support = 3 | 8;                  // volume, left and right; streams
    memcpy(out, &c, std::min<size_t>(n, sizeof c));
    return NOERROR;
}
MMRESULT open(mbi::out<HANDLE_MM> out, UINT id, uintptr_t callback, uintptr_t instance, DWORD flags, bool stream) {
    if (!out) return MMSYSERR_INVALPARAM;
    if (id && id != 0xFFFFFFFF) return MMSYSERR_BADDEVICEID;
    auto m = std::make_shared<MidiOut>();
    if (!m->synth.open()) return MMSYSERR_NODRIVER;
    m->stream = stream;
    DWORD v = midi_volume;
    m->synth.volume(static_cast<float>(v & 0xFFFF) / 65535, static_cast<float>(v >> 16) / 65535);
    HANDLE_MM h = outs.add(m);
    m->teller.open(h, callback, instance, flags);
    m->synth.before = [p = m.get()](uint32_t us) { p->turn(us); };
    m->synth.begin();
    *out = h;
    m->teller.tell(0x3C7, 0, 0);
    return NOERROR;
}
MMRESULT midiOutOpen(mbi::out<HANDLE_MM> o, UINT id, uintptr_t c, uintptr_t i, DWORD f) { return open(o, id, c, i, f, false); }
MMRESULT midiStreamOpen(mbi::out<HANDLE_MM> o, UINT *id, DWORD count, uintptr_t c, uintptr_t i, DWORD f) { return !id || count != 1 ? MMSYSERR_INVALPARAM : open(o, *id, c, i, f, true); }
MMRESULT midiOutClose(HANDLE_MM h) {
    auto m = outs.get(h);
    if (!m) return MMSYSERR_INVALHANDLE;
    { Hold g(m->lock); if (!m->blocks.empty()) return MIDIERR_STILLPLAYING; }
    outs.remove(h);
    m->teller.tell(0x3C8, 0, 0);
    return NOERROR;
}
MMRESULT midiOutShortMsg(HANDLE_MM h, DWORD v) { auto m = outs.get(h); if (!m) return MMSYSERR_INVALHANDLE; m->synth.play(v); return NOERROR; }
MMRESULT prepare(HANDLE_MM h, void *header, UINT) {
    Header p{static_cast<uint8_t *>(header)};
    if (!outs.get(h)) return MMSYSERR_INVALHANDLE; if (!p) return MMSYSERR_INVALPARAM; p.flags() = (p.flags() | WHDR_PREPARED) & ~WHDR_DONE; return NOERROR; }
MMRESULT unprepare(HANDLE_MM h, void *header, UINT) {
    Header p{static_cast<uint8_t *>(header)};
    if (!outs.get(h)) return MMSYSERR_INVALHANDLE; if (!p) return MMSYSERR_INVALPARAM; if (p.flags() & WHDR_INQUEUE) return MIDIERR_STILLPLAYING; p.flags() &= ~WHDR_PREPARED; return NOERROR; }
MMRESULT midiOutLongMsg(HANDLE_MM h, void *header, UINT) {
    Header p{static_cast<uint8_t *>(header)};
   
    auto m = outs.get(h);
    if (!m) return MMSYSERR_INVALHANDLE;
    if (!p || !p.data()) return MMSYSERR_INVALPARAM;
    if (!(p.flags() & WHDR_PREPARED)) return MIDIERR_UNPREPARED;
    m->synth.play(p.data(), p.length());
    m->done(p);
    return NOERROR;
}
MMRESULT midiOutReset(HANDLE_MM h) { auto m = outs.get(h); if (!m) return MMSYSERR_INVALHANDLE; auto v = m->clear(); m->synth.quiet(); for (auto p : v) m->done(p); return NOERROR; }
MMRESULT midiOutGetVolume(HANDLE_MM, DWORD *v) { if (!v) return MMSYSERR_INVALPARAM; *v = midi_volume; return NOERROR; }
MMRESULT midiOutSetVolume(HANDLE_MM, DWORD v) { midi_volume = v; for (auto &m : outs.list()) m->synth.volume(static_cast<float>(v & 0xFFFF) / 65535, static_cast<float>(v >> 16) / 65535); return NOERROR; }
MMRESULT midiOutGetID(HANDLE_MM h, UINT *id) { if (!outs.get(h)) return MMSYSERR_INVALHANDLE; if (!id) return MMSYSERR_INVALPARAM; *id = 0; return NOERROR; }
MMRESULT midiOutCachePatches(HANDLE_MM, UINT, WORD *, UINT) { return NOERROR; }
MMRESULT midiStreamOut(HANDLE_MM h, void *header, UINT) {
    Header p{static_cast<uint8_t *>(header)};
   
    auto m = outs.get(h);
    if (!m || !m->stream) return MMSYSERR_INVALHANDLE;
    if (!p || !p.data() || p.recorded() > 65536) return MMSYSERR_INVALPARAM;
    if (!(p.flags() & WHDR_PREPARED)) return MIDIERR_UNPREPARED;
    if (p.flags() & WHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    Hold g(m->lock);
    p.offset() = 0;
    p.flags() = (p.flags() & ~WHDR_DONE) | WHDR_INQUEUE;
    m->blocks.push_back({ p, 0 });
    return NOERROR;
}
MMRESULT midiStreamPause(HANDLE_MM h) { auto m = outs.get(h); if (!m || !m->stream) return MMSYSERR_INVALHANDLE; Hold g(m->lock); m->paused = true; return NOERROR; }
MMRESULT midiStreamRestart(HANDLE_MM h) { auto m = outs.get(h); if (!m || !m->stream) return MMSYSERR_INVALHANDLE; Hold g(m->lock); m->paused = false; return NOERROR; }
MMRESULT midiStreamStop(HANDLE_MM h) { auto m = outs.get(h); if (!m || !m->stream) return MMSYSERR_INVALHANDLE; { Hold g(m->lock); m->paused = true; m->ticks = m->ms = 0; } return midiOutReset(h); }
MMRESULT midiStreamPosition(HANDLE_MM h, MMTIME *t, UINT n) {
    auto m = outs.get(h);
    if (!m || !m->stream) return MMSYSERR_INVALHANDLE;
    if (!t || n < sizeof *t) return MMSYSERR_INVALPARAM;
    Hold g(m->lock);
    switch (t->wType) {
        case 0x20: t->u.value = static_cast<DWORD>(m->ticks); break;            // TIME_TICKS
        case 0x10:                                                              // TIME_MIDI: in sixteenths, which only a tempo's division has
            if (!(m->division & 0x8000)) { t->u.value = static_cast<DWORD>(m->ticks * 4 / std::max(m->division, 1u)); break; }
            [[fallthrough]];
        default: t->wType = 1; t->u.value = static_cast<DWORD>(m->ms); break;   // TIME_MS
        case 8: {                                                               // TIME_SMPTE, 30 frames a second
            auto f = static_cast<uint64_t>(m->ms * 30 / 1000);
            BYTE b[8] = { static_cast<BYTE>(f / 108000), static_cast<BYTE>(f / 1800 % 60), static_cast<BYTE>(f / 30 % 60), static_cast<BYTE>(f % 30), 30, 0, 0, 0 };
            memcpy(t->u.bytes, b, 8);
        }
    }
    return NOERROR;
}
MMRESULT midiStreamProperty(HANDLE_MM h, DWORD *p, DWORD what) {
    auto m = outs.get(h);
    if (!m) return MMSYSERR_INVALHANDLE;
    // To set or to get, either the division or the tempo.
    if (!p || p[0] < 8 || ((what & 0x80000000) != 0) == ((what & 0x40000000) != 0) || (what & 3) == 0 || (what & 3) == 3) return MMSYSERR_INVALPARAM;
    if (!m->stream) return MMSYSERR_INVALHANDLE;
    Hold g(m->lock);
    DWORD &v = what & 1 ? m->division : m->tempo;
    if (what & 0x80000000) v = p[1]; else p[1] = v;
    return NOERROR;
}
MMRESULT unsupported(HANDLE_MM, UINT, uintptr_t, uintptr_t) { return MMSYSERR_NOTSUPPORTED; }

// A .mid file: its events with their times, from the published Standard MIDI File format.
struct Event { double ms; DWORD message; std::vector<BYTE> data; double beat, tempo; };      // a tempo in us for each beat, 0 in a file of SMPTE's time
bool read_midi(const std::string &path, std::vector<Event> &out) {
    std::ifstream f(path, std::ios::binary);
    std::vector<BYTE> b((std::istreambuf_iterator<char>(f)), {});
    auto big = [&](size_t at, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v = v << 8 | (at + static_cast<size_t>(i) < b.size() ? b[at + static_cast<size_t>(i)] : 0); return v; };
    size_t at = 0;
    if (b.size() > 20 && !memcmp(b.data(), "RIFF", 4)) at = 20;     // .rmi
    if (b.size() < at + 14 || memcmp(&b[at], "MThd", 4)) return false;
    uint32_t division = big(at + 12, 2);
    struct Raw { uint64_t tick; size_t order; DWORD message; std::vector<BYTE> data; uint32_t tempo; };
    std::vector<Raw> raw;
    for (at += 8 + big(at + 4, 4); at + 8 <= b.size(); ) {
        size_t end = std::min(at + 8 + big(at + 4, 4), b.size());
        if (!memcmp(&b[at], "MTrk", 4)) {
            size_t p = at + 8;
            uint64_t tick = 0;
            BYTE status = 0;
            auto number = [&] { uint32_t v = 0; while (p < end) { BYTE c = b[p++]; v = v << 7 | (c & 127); if (!(c & 128)) break; } return v; };
            while (p < end) {
                tick += number();
                if (p >= end) break;
                if (b[p] & 0x80) status = b[p++];
                if (status == 0xFF) {
                    BYTE kind = p < end ? b[p++] : 0;
                    uint32_t n = number();
                    if (kind == 0x51 && n == 3) raw.push_back({ tick, raw.size(), 0, {}, big(p, 3) });
                    p += n;
                    if (kind == 0x2F) { raw.push_back({ tick, raw.size(), 0, {}, 0 }); break; }
                } else if (status == 0xF0 || status == 0xF7) {
                    uint32_t n = number();
                    std::vector<BYTE> d;
                    if (status == 0xF0) d.push_back(0xF0);
                    d.insert(d.end(), b.begin() + static_cast<ptrdiff_t>(std::min(p, end)), b.begin() + static_cast<ptrdiff_t>(std::min(p + n, end)));
                    p += n;
                    raw.push_back({ tick, raw.size(), 0, d, 0 });
                } else {
                    int n = (status & 0xE0) == 0xC0 ? 1 : 2;
                    raw.push_back({ tick, raw.size(), status | big(p, 1) << 8 | (n == 2 ? big(p + 1, 1) << 16 : 0), {}, 0 });
                    p += static_cast<size_t>(n);
                }
            }
        }
        at = end;
    }
    std::sort(raw.begin(), raw.end(), [](auto &a, auto &c) { return a.tick != c.tick ? a.tick < c.tick : a.order < c.order; });
    double ms = 0, tempo = 500000;
    uint64_t last = 0;
    for (auto &r : raw) {
        double tick = division & 0x8000 ? 1000.0 / ((256 - (division >> 8)) * std::max(division & 0xFF, 1u)) : tempo / 1000 / std::max(division, 1u);
        ms += static_cast<double>(r.tick - last) * tick;
        last = r.tick;
        if (r.tempo) tempo = r.tempo;
        out.push_back({ ms, r.message, std::move(r.data), division & 0x8000 ? 0 : static_cast<double>(r.tick) / std::max(division, 1u), division & 0x8000 ? 0 : tempo });
    }
    return !out.empty();
}
class MidiFile final : public Playing {
    Synth synth;
    std::mutex lock;
    std::vector<Event> events;
    size_t next = 0;
    double ms = 0, end = 0, from = 0, speed = 1;
    bool on = false, held = false, again = false;
    std::function<void()> ended;
    void turn(uint32_t us) {
        std::function<void()> tell;
        {
            Hold h(lock);
            if (!on || held) return;
            ms += us / 1000.0 * speed;
            while (next < events.size() && events[next].ms <= std::min(ms, end)) { auto &e = events[next++]; if (!e.data.empty()) synth.play(e.data.data(), e.data.size()); else if (e.message) synth.play(e.message); }
            if (ms >= end) {
                synth.quiet();
                if (again) go(from);
                else { on = false; ms = end; tell = std::move(ended); ended = nullptr; }
            }
        }
        if (tell) tell();
    }
    // Programs and controllers from before the place still count; notes don't.
    void go(double to) {
        ms = to;
        next = 0;
        while (next < events.size() && events[next].ms < to) { auto &e = events[next++]; if (e.message && (e.message & 0xE0) != 0x80) synth.play(e.message); }
    }
public:
    static std::shared_ptr<MidiFile> open(const std::string &path) {
        auto m = std::make_shared<MidiFile>();
        if (!read_midi(path, m->events) || !m->synth.open()) return nullptr;
        m->synth.before = [p = m.get()](uint32_t us) { p->turn(us); };
        m->synth.begin();
        return m;
    }
    void play(uint64_t f, uint64_t to, bool loop, std::function<void()> e) override { Hold h(lock); from = static_cast<double>(f) / PER_MS; end = static_cast<double>(to) / PER_MS; again = loop; ended = std::move(e); synth.quiet(); go(from); on = true; held = false; }
    void stop() override { Hold h(lock); on = false; ended = nullptr; synth.quiet(); }
    void pause(bool p) override { Hold h(lock); held = p; if (p) synth.quiet(); }
    bool running() override { Hold h(lock); return on && !held; }
    bool paused() override { Hold h(lock); return on && held; }
    uint64_t position() override { Hold h(lock); return static_cast<uint64_t>(ms * PER_MS); }
    uint64_t length() override { return static_cast<uint64_t>(events.back().ms * PER_MS); }
    void volume(float g) override { synth.master(g); }
    const Event &before(double t) const { auto i = std::upper_bound(events.begin(), events.end(), t, [](double v, auto &e) { return v < e.ms; }); return i == events.begin() ? *i : *(i - 1); }
    bool in_beats() override { return events.front().tempo > 0; }
    double beat(uint64_t time) override { double t = static_cast<double>(time) / PER_MS; auto &e = before(t); return e.tempo > 0 && t > e.ms ? e.beat + (t - e.ms) * 1000 / e.tempo : e.beat; }
    uint64_t time_of(double b) override {
        auto i = std::upper_bound(events.begin(), events.end(), b, [](double v, auto &e) { return v < e.beat; });
        if (i != events.begin()) --i;
        return static_cast<uint64_t>(std::max(i->ms + (b - i->beat) * i->tempo / 1000, 0.0) * PER_MS);
    }
    double tempo() override { Hold h(lock); auto &e = before(ms); return e.tempo > 0 ? 60000000 / e.tempo * speed : 0; }
    void tempo(double t) override { Hold h(lock); auto &e = before(ms); if (e.tempo > 0 && t > 0) speed = t * e.tempo / 60000000; }
};

class ClipPlayer final : public Playing {
    std::shared_ptr<Clip> clip;
    std::unique_ptr<audio::Stream> stream;
    std::mutex lock;
    uint64_t at = 0, from = 0, to = 0, put = 0, base = 0;
    bool on = false, held = false, again = false;
    std::function<void()> ended;
    // To the nearest, so that a frame's time gives the frame again.
    uint64_t frame(uint64_t time) const { return (time * clip->format.rate + 5000000) / 10000000; }
    uint64_t time(uint64_t frame) const { return (frame * 10000000 + clip->format.rate / 2) / clip->format.rate; }
    void turn() {
        std::function<void()> tell;
        {
            Hold h(lock);
            if (!on || held) return;
            for (;;) {
                if (at >= to) { if (!again || to <= from) break; at = from; }
                uint32_t n = static_cast<uint32_t>(std::min<uint64_t>(to - at, 1u << 20)), k = stream->write(clip->bytes.data() + at * clip->format.frame(), n);
                at += k;
                put += k;
                if (k < n) break;
            }
            if (!again && at >= to && stream->position(nullptr) - base >= put) { on = false; tell = std::move(ended); ended = nullptr; }
        }
        if (tell) tell();
    }
public:
    explicit ClipPlayer(std::shared_ptr<Clip> c) : clip(std::move(c)) {}
    ~ClipPlayer() override { stream.reset(); }
    bool open() {
        audio::Device d;
        if (!audio::default_device(false, d)) return false;
        stream = audio::open(d, clip->format, std::max(clip->format.rate / 10, 256u), 0);
        if (!stream) return false;
        stream->on_turn([this] { turn(); });
        return true;
    }
    void play(uint64_t f, uint64_t t, bool loop, std::function<void()> e) override {
        {
            Hold h(lock);
            stream->stop();
            stream->reset();
            base = stream->position(nullptr);
            put = 0;
            to = std::min(t >= length() ? clip->frames() : frame(t), clip->frames());
            at = from = std::min(frame(f), to);
            again = loop;
            ended = std::move(e);
            on = true;
            held = false;
        }
        turn();
        stream->start();
    }
    void stop() override { Hold h(lock); uint64_t p = place(); on = false; ended = nullptr; stream->stop(); stream->reset(); at = p; }
    void pause(bool p) override { Hold h(lock); held = p; if (p) stream->stop(); else if (on) stream->start(); }
    bool running() override { Hold h(lock); return on && !held; }
    bool paused() override { Hold h(lock); return on && held; }
    uint64_t place() const {
        if (!on) return at;
        uint64_t heard = std::min(stream->position(nullptr) - base, put), n = std::max<uint64_t>(to - from, 1);
        return again ? from + heard % n : from + heard;
    }
    uint64_t position() override { Hold h(lock); return time(place()); }
    uint64_t length() override { return time(clip->frames()); }
    void volume(float g) override { stream->master(g); }
};

} // namespace

bool midi_out_there(HANDLE_MM h) { return outs.get(h) != nullptr; }
void midi_out_play(HANDLE_MM h, DWORD message) { if (auto m = outs.get(h)) m->synth.play(message); }
std::shared_ptr<Playing> play_midi(const std::string &path) { return MidiFile::open(path); }
std::shared_ptr<Playing> play_clip(std::shared_ptr<Clip> clip) { auto p = std::make_shared<ClipPlayer>(std::move(clip)); return p->open() ? p : nullptr; }

// Decodes what the Mac's file reader opened, at the file's own rate, as 16-bit samples if it isn't plain ones.
static bool decode(ExtAudioFileRef f, Clip &out) {
    AudioStreamBasicDescription in = {};
    UInt32 n = sizeof in;
    if (ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileDataFormat, &n, &in) || !in.mChannelsPerFrame) return false;
    uint32_t c = std::min<uint32_t>(in.mChannelsPerFrame, 8);
    // Plain samples stay as they are, so that MCI tells the file's own format.
    bool plain = in.mFormatID == kAudioFormatLinearPCM && !(in.mFormatFlags & kAudioFormatFlagIsBigEndian), real = plain && in.mFormatFlags & kAudioFormatFlagIsFloat && in.mBitsPerChannel == 32;
    UInt32 bits = plain && (in.mBitsPerChannel == 8 || in.mBitsPerChannel == 24 || in.mBitsPerChannel == 32) ? in.mBitsPerChannel : 16, frame = bits / 8 * c;
    Sample sample = real ? Sample::f32 : bits == 8 ? Sample::u8 : bits == 24 ? Sample::s24 : bits == 32 ? Sample::s32 : Sample::s16;
    AudioStreamBasicDescription as = { in.mSampleRate, kAudioFormatLinearPCM, kAudioFormatFlagIsPacked | (real ? kAudioFormatFlagIsFloat : bits == 8 ? 0 : kAudioFormatFlagIsSignedInteger), frame, 1, frame, c, bits, 0 };
    if (ExtAudioFileSetProperty(f, kExtAudioFileProperty_ClientDataFormat, sizeof as, &as)) return false;
    out.format = { sample, c, static_cast<uint32_t>(in.mSampleRate), audio::default_mask(c) };
    std::vector<uint8_t> part(static_cast<size_t>(16384) * frame);
    for (;;) {
        AudioBufferList b = { 1, { { c, static_cast<UInt32>(part.size()), part.data() } } };
        UInt32 k = 16384;
        if (ExtAudioFileRead(f, &k, &b) || !k) break;
        out.bytes.insert(out.bytes.end(), part.begin(), part.begin() + static_cast<ptrdiff_t>(k * frame));
        if (out.bytes.size() > (size_t{1} << 30)) break;
    }
    return !out.bytes.empty();
}
bool clip_from_file(const std::string &path, Clip &out) {
    if (path.empty()) return false;
    CFURLRef u = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8 *>(path.data()), static_cast<CFIndex>(path.size()), false);
    if (!u) return false;
    ExtAudioFileRef f = nullptr;
    OSStatus e = ExtAudioFileOpenURL(u, &f);
    CFRelease(u);
    if (e) return false;
    bool r = decode(f, out);
    ExtAudioFileDispose(f);
    return r;
}
bool clip_from_wave(const uint8_t *data, size_t size, Clip &out) {
    struct Memory { const uint8_t *p; size_t n; } m = { data, size };
    AudioFileID id = nullptr;
    auto read = [](void *c, SInt64 at, UInt32 want, void *to, UInt32 *got) -> OSStatus {
        auto *k = static_cast<Memory *>(c);
        *got = at < 0 || static_cast<size_t>(at) >= k->n ? 0 : static_cast<UInt32>(std::min<size_t>(want, k->n - static_cast<size_t>(at)));
        if (*got) memcpy(to, k->p + at, *got);
        return noErr;
    };
    if (AudioFileOpenWithCallbacks(&m, read, nullptr, [](void *c) -> SInt64 { return static_cast<SInt64>(static_cast<Memory *>(c)->n); }, nullptr, kAudioFileWAVEType, &id)) return false;
    ExtAudioFileRef f = nullptr;
    bool r = !ExtAudioFileWrapAudioFileID(id, false, &f) && decode(f, out);
    if (f) ExtAudioFileDispose(f);
    AudioFileClose(id);
    return r;
}

std::vector<mbi_export> midi_exports() {
    return {
        MBI_EXPORT(midiOutGetNumDevs, midiOutGetNumDevs), MBI_EXPORT(midiOutGetDevCapsA, caps<char>), MBI_EXPORT(midiOutGetDevCapsW, caps<WCHAR>), MBI_EXPORT(midiOutOpen, midiOutOpen), MBI_EXPORT(midiOutClose, midiOutClose),
        MBI_EXPORT(midiOutShortMsg, midiOutShortMsg), MBI_EXPORT(midiOutLongMsg, midiOutLongMsg), MBI_EXPORT(midiOutPrepareHeader, prepare), MBI_EXPORT(midiOutUnprepareHeader, unprepare), MBI_EXPORT(midiOutReset, midiOutReset),
        MBI_EXPORT(midiOutGetVolume, midiOutGetVolume), MBI_EXPORT(midiOutSetVolume, midiOutSetVolume), MBI_EXPORT(midiOutGetID, midiOutGetID), MBI_EXPORT(midiOutCachePatches, midiOutCachePatches),
        MBI_EXPORT(midiOutCacheDrumPatches, midiOutCachePatches), MBI_EXPORT(midiOutMessage, unsupported), MBI_EXPORT(midiStreamOpen, midiStreamOpen), MBI_EXPORT(midiStreamClose, midiOutClose), MBI_EXPORT(midiStreamOut, midiStreamOut),
        MBI_EXPORT(midiStreamPause, midiStreamPause), MBI_EXPORT(midiStreamRestart, midiStreamRestart), MBI_EXPORT(midiStreamStop, midiStreamStop), MBI_EXPORT(midiStreamPosition, midiStreamPosition), MBI_EXPORT(midiStreamProperty, midiStreamProperty),
    };
}
