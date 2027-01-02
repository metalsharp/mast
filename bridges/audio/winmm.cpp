// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// winmm.dll: wave devices, timers, PlaySound, the mixer, aux and the joystick functions. MIDI is in midi.cpp, MCI in
// mci.cpp and mmio in mmio.cpp.

#include "winmm.hpp"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include "../common/exact.hpp"
#include <list>
#include <pthread.h>
#include <thread>

using audio::Sample;

void post(HWND window, UINT message, uint64_t a, uint64_t b) {
    static const mbi_addr f = program_function("user32.dll", "PostMessageW");
    uint64_t v[] = { window, message, a, b };
    if (f) host->call_program(f, "ikIZz", v);
}
void Teller::tell(UINT message, uint64_t a, uint64_t b) const {
    switch (how) {
        case CALLBACK_WINDOW: post(to, message, device, a); break;
        case CALLBACK_THREAD: {
            static const mbi_addr f = program_function("user32.dll", "PostThreadMessageW");
            uint64_t v[] = { to, message, device, a };
            if (f) host->call_program(f, "iIIZz", v);
            break;
        }
        case CALLBACK_FUNCTION: {
            uint64_t v[] = { device, message, instance, a, b };
            if (to) host->call_program(to, "vkIZZZ", v);
            break;
        }
        case CALLBACK_EVENT: event.set(); break;
        default: break;
    }
}
std::string mac_path(const std::string &windows) {
    auto w = widen(windows);
    std::string s(4096, 0);
    size_t n = host->mac_path(reinterpret_cast<const uint16_t *>(w.c_str()), s.data(), s.size());
    s.resize(n && n <= s.size() ? n - 1 : 0);
    return s;
}

// The mixer's structures.
#pragma pack(push, 1)
template <class Text> struct MixerLine { DWORD size, destination, source, id, line; WORD_PTR user; DWORD type, channels, connections, controls; Text short_name[16], name[64]; DWORD target, device; WORD maker, product; UINT version; Text target_name[32]; };
template <class Text> struct MixerControl { DWORD size, id, type, flags, items; Text short_name[16], name[64]; DWORD bounds[6], metrics[6]; };
struct MixerControls { DWORD size, line, id, count, each; void *at; };
struct MixerDetails { DWORD size, id, channels; WORD_PTR owner; DWORD each; DWORD *at; };
#pragma pack(pop)
using MixerLineA = MixerLine<char>;
using MixerLineW = MixerLine<WCHAR>;
MBI_STRUCTURE(MixerLineA, "pack=1 size:self destination:u32 source:u32 id:u32 line:u32 user:size type:u32 channels:u32 connections:u32 controls:u32 names:bytes*80 target:u32 device:u32 maker:u16 product:u16 version:u32 target_name:bytes*32")
MBI_STRUCTURE(MixerLineW, "pack=1 size:self destination:u32 source:u32 id:u32 line:u32 user:size type:u32 channels:u32 connections:u32 controls:u32 names:bytes*160 target:u32 device:u32 maker:u16 product:u16 version:u32 target_name:bytes*64")
MBI_STRUCTURE(MixerControls, "pack=1 size:self line:u32 id:u32 count:u32 each:u32 at:ptr")
MBI_STRUCTURE(MixerDetails, "pack=1 size:self id:u32 channels:u32 owner:size each:u32 at:ptr")

namespace {

constexpr UINT WAVE_MAPPER = 0xFFFFFFFF;
using Hold = std::unique_lock<std::mutex>;

std::vector<audio::Device> devices_in_order(bool input) {
    auto all = audio::devices(input);
    audio::Device d;
    if (audio::default_device(input, d)) std::stable_partition(all.begin(), all.end(), [&](const audio::Device &x) { return x.id == d.id; });
    return all;
}
bool wave_device(UINT id, bool input, audio::Device &out) {
    if (id == WAVE_MAPPER) return audio::default_device(input, out);
    auto all = devices_in_order(input);
    if (id >= all.size()) return false;
    out = all[id];
    return true;
}

class Wave : public std::enable_shared_from_this<Wave> {
public:
    std::mutex lock;
    audio::Format format;
    std::unique_ptr<audio::Stream> stream;
    Teller teller;
    UINT id = 0;
    audio::Route route = audio::Route::standard;
    bool input, started = false, closing = false;
    DWORD volume = 0xFFFFFFFF;
    struct Block { Header h; uint64_t end; bool sent; };
    std::list<Block> blocks;
    uint32_t offset = 0;                // what of the first unsent block is in the ring, in bytes
    uint64_t put = 0;                   // frames
    std::list<Block>::iterator loop;
    bool in_loop = false;
    DWORD loops = 0;

    explicit Wave(bool input) : input(input) {}
    ~Wave() { stream.reset(); }
    void turn() {
        std::vector<Header> done;
        {
            Hold h(lock);
            if (closing) return;
            if (input) take(done); else feed(done);
        }
        for (auto h : done) finish(h);
    }
    // The header's flags change before the program hears of it, from which on it may free the header.
    void finish(Header h) {
        std::atomic_ref<DWORD>(h.flags()).fetch_and(~WHDR_INQUEUE);
        std::atomic_ref<DWORD>(h.flags()).fetch_or(WHDR_DONE);
        teller.tell(input ? 0x3C0 : 0x3BD, reinterpret_cast<uint64_t>(h.at), 0);
    }
    void feed(std::vector<Header> &done) {
        auto i = blocks.begin();
        while (i != blocks.end() && i->sent) ++i;
        while (i != blocks.end()) {
            Header h = i->h;
            if (h.flags() & WHDR_BEGINLOOP && !in_loop && h.loops() > 1) { in_loop = true; loop = i; loops = h.loops() - 1; }
            uint32_t n = (h.length() - offset) / format.frame();
            if (n) {
                uint32_t k = stream->write(h.data() + offset, n);
                offset += k * format.frame();
                put += k;
                if (k < n) break;
            }
            offset = 0;
            i->end = put;
            if (h.flags() & WHDR_ENDLOOP && in_loop) {
                if (loops) { if (loops != 0xFFFFFFFF) loops--; i = loop; continue; }
                in_loop = false;
            }
            i->sent = true;
            // The blocks of a loop that has ended are all sent.
            for (auto k = blocks.begin(); k != i; ++k) k->sent = true;
            ++i;
        }
        uint64_t heard = stream->position(nullptr);
        while (!blocks.empty() && blocks.front().sent && blocks.front().end <= heard) { done.push_back(blocks.front().h); blocks.pop_front(); }
    }
    void take(std::vector<Header> &done) {
        if (!started) return;
        while (!blocks.empty()) {
            Header h = blocks.front().h;
            uint32_t n = (h.length() - h.recorded()) / format.frame(), k = n ? stream->read(h.data() + h.recorded(), n) : 0;
            h.recorded() += k * format.frame();
            if (k < n) break;
            done.push_back(h);
            blocks.pop_front();
        }
    }
    // Gives all blocks back, and begins at 0. Streams begin and go without `lock`: both wait for the engine's thread, which may
    // be in turn(), waiting for `lock`.
    void reset() {
        std::vector<Header> done;
        std::unique_ptr<audio::Stream> other = input ? nullptr : fresh();
        {
            Hold h(lock);
            stream->stop();
            stream->reset();
            for (auto &b : blocks) done.push_back(b.h);
            blocks.clear();
            offset = 0;
            put = 0;
            in_loop = false;
            base = stream->position(nullptr);
            if (other) { std::swap(stream, other); base = 0; set_volume(); }
            started = !input;
            if (started) stream->start();
        }
        other.reset();
        for (auto h : done) finish(h);
    }
    uint64_t base = 0;
    audio::Device device;
    void set_volume() { if (!input) { stream->volume(0, static_cast<float>(volume & 0xFFFF) / 65535); stream->volume(1, static_cast<float>(volume >> 16) / 65535); } }
    // A stream whose position starts at 0.
    std::unique_ptr<audio::Stream> fresh() {
        auto s = audio::open(device, format, std::max(format.rate / 10, 256u), 0, false, route);
        if (s) s->lenient();
        if (s) s->on_turn([this] { turn(); });
        return s;
    }
};
Handles<Wave> waves(0x10000);

MMRESULT wave_open(bool input, mbi::out<HANDLE_MM> out, UINT id, const WAVEFORMATEX *w, uintptr_t callback, uintptr_t instance, DWORD flags) {
    bool query = (flags & 1) != 0;
    if (!w || (!out && !query)) return MMSYSERR_INVALPARAM;
    audio::Device d;
    if (!wave_device(id, input, d)) return MMSYSERR_BADDEVICEID;
    auto f = audio::read(w);
    if (f.sample == Sample::none || f.rate < 100 || f.rate > 400000 || w->nBlockAlign != f.frame()) return WAVERR_BADFORMAT;
    if (query) return NOERROR;
    auto wave = std::make_shared<Wave>(input);
    wave->format = f;
    wave->device = d;
    if (id != WAVE_MAPPER) wave->route = audio::Route::chosen;
    wave->id = id == WAVE_MAPPER ? 0 : id;
    if (!(wave->stream = wave->fresh())) return MMSYSERR_ALLOCATED;
    wave->set_volume();
    if (!input) { wave->stream->start(); wave->started = true; }
    HANDLE_MM h = waves.add(wave);
    wave->teller.open(h, callback, instance, flags);
    *out = h;
    wave->teller.tell(input ? 0x3BE : 0x3BB, 0, 0);
    return NOERROR;
}
MMRESULT wave_close(bool input, HANDLE_MM h) {
    auto w = waves.get(h);
    if (!w || w->input != input) return MMSYSERR_INVALHANDLE;
    { Hold g(w->lock); if (!w->blocks.empty()) return WAVERR_STILLPLAYING; w->closing = true; w->stream->stop(); }
    waves.remove(h);
    w->teller.tell(input ? 0x3BF : 0x3BC, 0, 0);
    return NOERROR;
}
MMRESULT prepare(HANDLE_MM h, void *header, UINT n) { Header p{static_cast<uint8_t *>(header)}; if (!waves.get(h)) return MMSYSERR_INVALHANDLE; if (!p || n < 32) return MMSYSERR_INVALPARAM; p.flags() = (p.flags() | WHDR_PREPARED) & ~WHDR_DONE; return NOERROR; }
MMRESULT unprepare(HANDLE_MM h, void *header, UINT n) { Header p{static_cast<uint8_t *>(header)};
    if (!waves.get(h)) return MMSYSERR_INVALHANDLE;
    if (!p || n < 32) return MMSYSERR_INVALPARAM;
    if (p.flags() & WHDR_INQUEUE) return WAVERR_STILLPLAYING;
    p.flags() = (p.flags() & ~WHDR_PREPARED) | WHDR_DONE;
    return NOERROR;
}
MMRESULT add_block(bool input, HANDLE_MM h, Header p, UINT n) {
    auto w = waves.get(h);
    if (!w || w->input != input) return MMSYSERR_INVALHANDLE;
    if (!p || n < 32) return MMSYSERR_INVALPARAM;
    if (!(p.flags() & WHDR_PREPARED)) return WAVERR_UNPREPARED;
    if (p.flags() & WHDR_INQUEUE) return WAVERR_STILLPLAYING;
    if (!p.data()) return MMSYSERR_INVALPARAM;
    std::vector<Header> done;
    {
        Hold g(w->lock);
        p.flags() = (p.flags() & ~WHDR_DONE) | WHDR_INQUEUE;
        if (input) p.recorded() = 0;
        w->blocks.push_back({ p, 0, false });
        if (!input) w->feed(done);
    }
    for (auto d : done) w->finish(d);
    return NOERROR;
}
MMRESULT position(bool input, HANDLE_MM h, MMTIME *t, UINT n) {
    auto w = waves.get(h);
    if (!w || w->input != input) return MMSYSERR_INVALHANDLE;
    if (!t || n < sizeof *t) return MMSYSERR_INVALPARAM;
    Hold g(w->lock);
    uint64_t at = w->stream->position(nullptr);
    if (!input) at = std::min(at, w->put);
    switch (t->wType) {
        case 1: t->u.value = static_cast<DWORD>(at * 1000 / w->format.rate); break;     // TIME_MS
        case 2: t->u.value = static_cast<DWORD>(at); break;                             // TIME_SAMPLES
        default: t->wType = 4; t->u.value = static_cast<DWORD>(at * w->format.frame()); // TIME_BYTES
    }
    return NOERROR;
}

UINT waveOutGetNumDevs() { return static_cast<UINT>(audio::devices(false).size()); }
UINT waveInGetNumDevs() { return static_cast<UINT>(audio::devices(true).size()); }
template <class Text> MMRESULT wave_caps(bool input, uint64_t id, void *out, UINT size) {
    if (!out) return MMSYSERR_INVALPARAM;
    audio::Device d;
    if (auto w = waves.get(id)) d = w->device;
    else if (!wave_device(static_cast<UINT>(id), input, d)) return MMSYSERR_BADDEVICEID;
#pragma pack(push, 1)
    struct Caps { WORD maker, product; UINT version; Text name[32]; DWORD formats; WORD channels, reserved; DWORD support; } c = {};
#pragma pack(pop)
    c.maker = 1;
    c.product = 0xFFFF;
    c.version = 0x0A00;
    put_text(c.name, 32, static_cast<UINT>(id) == WAVE_MAPPER ? "Microsoft Sound Mapper" : (input ? "Microphone (" : "Speakers (") + d.name + ")");
    c.formats = 0xFFFFF;                // 11 to 96 kHz, mono and stereo, 8 and 16 bits
    c.channels = static_cast<WORD>(d.channels);
    c.support = 0x2C;                   // volume, one for each side, and positions to the sample
    memcpy(out, &c, std::min<size_t>(size, input ? offsetof(Caps, support) : sizeof c));
    return NOERROR;
}
MMRESULT waveOutGetDevCapsA(uintptr_t id, void *o, UINT n) { return wave_caps<char>(false, id, o, n); }
MMRESULT waveOutGetDevCapsW(uintptr_t id, void *o, UINT n) { return wave_caps<WCHAR>(false, id, o, n); }
MMRESULT waveInGetDevCapsA(uintptr_t id, void *o, UINT n) { return wave_caps<char>(true, id, o, n); }
MMRESULT waveInGetDevCapsW(uintptr_t id, void *o, UINT n) { return wave_caps<WCHAR>(true, id, o, n); }
MMRESULT waveOutOpen(mbi::out<HANDLE_MM> o, UINT id, const WAVEFORMATEX *w, uintptr_t c, uintptr_t i, DWORD f) { return wave_open(false, o, id, w, c, i, f); }
MMRESULT waveInOpen(mbi::out<HANDLE_MM> o, UINT id, const WAVEFORMATEX *w, uintptr_t c, uintptr_t i, DWORD f) { return wave_open(true, o, id, w, c, i, f); }
MMRESULT waveOutClose(HANDLE_MM h) { return wave_close(false, h); }
MMRESULT waveInClose(HANDLE_MM h) { return wave_close(true, h); }
MMRESULT waveOutWrite(HANDLE_MM h, void *p, UINT n) { return add_block(false, h, { static_cast<uint8_t *>(p) }, n); }
MMRESULT waveInAddBuffer(HANDLE_MM h, void *p, UINT n) { return add_block(true, h, { static_cast<uint8_t *>(p) }, n); }
MMRESULT waveOutPause(HANDLE_MM h) { auto w = waves.get(h); if (!w || w->input) return MMSYSERR_INVALHANDLE; Hold g(w->lock); w->stream->stop(); return NOERROR; }
MMRESULT waveOutRestart(HANDLE_MM h) { auto w = waves.get(h); if (!w || w->input) return MMSYSERR_INVALHANDLE; Hold g(w->lock); w->stream->start(); return NOERROR; }
MMRESULT waveOutReset(HANDLE_MM h) { auto w = waves.get(h); if (!w || w->input) return MMSYSERR_INVALHANDLE; w->reset(); return NOERROR; }
MMRESULT waveOutBreakLoop(HANDLE_MM h) { auto w = waves.get(h); if (!w || w->input) return MMSYSERR_INVALHANDLE; Hold g(w->lock); w->loops = 0; return NOERROR; }
MMRESULT waveOutGetPosition(HANDLE_MM h, MMTIME *t, UINT n) { return position(false, h, t, n); }
MMRESULT waveInGetPosition(HANDLE_MM h, MMTIME *t, UINT n) { return position(true, h, t, n); }
MMRESULT waveInStart(HANDLE_MM h) { auto w = waves.get(h); if (!w || !w->input) return MMSYSERR_INVALHANDLE; Hold g(w->lock); if (!w->started) { w->stream->reset(); w->started = true; w->stream->start(); } return NOERROR; }
MMRESULT waveInStop(HANDLE_MM h) {
    // The block that has something in it comes back with what it has.
    auto w = waves.get(h);
    if (!w || !w->input) return MMSYSERR_INVALHANDLE;
    Header part{nullptr};
    { Hold g(w->lock); w->started = false; w->stream->stop(); if (!w->blocks.empty() && w->blocks.front().h.recorded()) { part = w->blocks.front().h; w->blocks.pop_front(); } }
    if (part) w->finish(part);
    return NOERROR;
}
MMRESULT waveInReset(HANDLE_MM h) { auto w = waves.get(h); if (!w || !w->input) return MMSYSERR_INVALHANDLE; w->reset(); return NOERROR; }
MMRESULT wave_id(HANDLE_MM h, UINT *out) { auto w = waves.get(h); if (!w) return MMSYSERR_INVALHANDLE; if (!out) return MMSYSERR_INVALPARAM; *out = w->id; return NOERROR; }
std::atomic<DWORD> wave_volume{0xFFFFFFFF};     // of streams that are opened by number
MMRESULT waveOutGetVolume(HANDLE_MM h, DWORD *out) { if (!out) return MMSYSERR_INVALPARAM; auto w = waves.get(h); *out = w ? w->volume : wave_volume.load(); return NOERROR; }
MMRESULT waveOutSetVolume(HANDLE_MM h, DWORD v) {
    if (auto w = waves.get(h)) { Hold g(w->lock); w->volume = v; w->set_volume(); return NOERROR; }
    // A number in place of a handle; WAVE_MAPPER is one that a 32-bit program's handles have as -1.
    if (static_cast<UINT>(h) != WAVE_MAPPER && h >= waveOutGetNumDevs()) return MMSYSERR_INVALHANDLE;
    wave_volume = v;
    for (auto &w : waves.list()) { Hold g(w->lock); w->volume = v; w->set_volume(); }
    return NOERROR;
}
MMRESULT waveOutGetPitch(HANDLE_MM, DWORD *) { return MMSYSERR_NOTSUPPORTED; }
MMRESULT waveOutSetPitch(HANDLE_MM, DWORD) { return MMSYSERR_NOTSUPPORTED; }
MMRESULT no_message(HANDLE_MM, UINT, uintptr_t, uintptr_t) { return MMSYSERR_NOTSUPPORTED; }
// The messages that are documented for programs: which device the mapper takes, and a device's name for WASAPI.
MMRESULT wave_message(bool input, uint64_t id, UINT message, uintptr_t a, uintptr_t b) {
    auto w = waves.get(id);
    if (message == 0x2015) {            // DRVM_MAPPER_PREFERRED_GET: the first, and no flags
        if (!a || !b) return MMSYSERR_INVALPARAM;
        *reinterpret_cast<DWORD *>(a) = input ? !waveInGetNumDevs() ? WAVE_MAPPER : 0 : !waveOutGetNumDevs() ? WAVE_MAPPER : 0;
        *reinterpret_cast<DWORD *>(b) = 0;
        return NOERROR;
    }
    if (message != 0x811 && message != 0x812) return MMSYSERR_NOTSUPPORTED;     // DRV_QUERYFUNCTIONINSTANCEID, …IDSIZE
    audio::Device d;
    if (w) d = w->device; else if (!wave_device(static_cast<UINT>(id), input, d)) return MMSYSERR_BADDEVICEID;
    auto name = endpoint_id(d);
    size_t size = 2 * (name.size() + 1);
    if (!a) return MMSYSERR_INVALPARAM;
    if (message == 0x812) { *reinterpret_cast<DWORD *>(a) = static_cast<DWORD>(size); return NOERROR; }
    if (b < size) return MMSYSERR_INVALPARAM;
    memcpy(reinterpret_cast<void *>(a), name.c_str(), size);
    return NOERROR;
}
MMRESULT waveOutMessage(HANDLE_MM h, UINT m, uintptr_t a, uintptr_t b) { return wave_message(false, h, m, a, b); }
MMRESULT waveInMessage(HANDLE_MM h, UINT m, uintptr_t a, uintptr_t b) { return wave_message(true, h, m, a, b); }
const char *error_text(MMRESULT e) {
    switch (e) {
        case 0: return "The specified command was carried out.";
        case 1: return "Undefined external error.";
        case 2: return "A device ID has been used that is out of range for your system.";
        case 3: return "The driver was not enabled.";
        case 4: return "The specified device is already in use.";
        case 5: return "The specified device handle is invalid.";
        case 6: return "There is no driver installed on your system.";
        case 7: return "There is not enough memory available for this task.";
        case 8: return "This function is not supported.";
        case 10: return "An invalid flag was passed to a system function.";
        case 11: return "An invalid parameter was passed to a system function.";
        case 32: return "The specified format is not supported or cannot be translated.";
        case 33: return "Media data is still playing.";
        case 34: return "The wave header was not prepared.";
        case 35: return "The device can only be opened with the WAVE_ALLOWSYNC flag.";
        case 64: return "The MIDI header was not prepared.";
        case 65: return "MIDI data is still playing or being recorded.";
        case 66: return "There is no MIDI map.";
        case 67: return "The MIDI port is busy or not ready.";
        case 68: return "The MIDI device is no longer there.";
        case 69: return "The MIDI setup is not valid.";
        case 70: return "The operation is not supported in the mode that the device was opened with.";
        default: return nullptr;
    }
}
template <class Text> MMRESULT get_error(MMRESULT e, Text *to, UINT n) { const char *t = error_text(e); if (!t) return 9; if (!to || !n) return MMSYSERR_INVALPARAM; put_text(to, n, t); return NOERROR; }

// Timers.

constexpr UINT TIMERR_NOCANDO = 97;
DWORD timeGetTime() { return static_cast<DWORD>(audio::now() / 10000); }
MMRESULT timeGetSystemTime(MMTIME *t, UINT n) { if (!t || n < sizeof *t) return MMSYSERR_INVALPARAM; t->wType = 1; t->u.value = timeGetTime(); return NOERROR; }
MMRESULT timeBeginPeriod(UINT ms) { return ms ? NOERROR : TIMERR_NOCANDO; }
MMRESULT timeGetDevCaps(UINT *out, UINT n) { if (!out || n < 8) return TIMERR_NOCANDO; out[0] = 1; out[1] = 1000000; return NOERROR; }
// As on Windows, one thread calls every timer's function.
struct Timers {
    struct One { uint64_t next, every, proc, user; UINT flags; std::shared_ptr<Waitable> event; };
    std::mutex lock;
    Change changed;
    std::condition_variable over;
    std::map<UINT, One> all;
    UINT number = 0, calling = 0, calling_flags = 0;
    std::thread::id me;
    void run() {
        pthread_setname_np("mast.timers");
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
        Hold h(lock);
        for (;;) {
            auto first = std::min_element(all.begin(), all.end(), [](auto &a, auto &b) { return a.second.next < b.second.next; });
            if (first == all.end()) { changed.wait(h); continue; }
            uint64_t t = audio::now();
            if (first->second.next > t) { changed.wait_for(h, std::chrono::nanoseconds((first->second.next - t) * 100)); continue; }
            One o = first->second;
            UINT id = first->first;
            // One that is late goes on from its own beat, unless it is far behind.
            if (o.flags & 1) first->second.next = std::max(o.next + o.every, t > o.every * 8 ? t - o.every * 8 : 0); else all.erase(first);
            calling = id;
            calling_flags = o.flags;
            h.unlock();
            if (o.flags & 0x30) { if (o.event) o.event->set(); }
            else { uint64_t v[] = { id, 0, o.user, 0, 0 }; host->call_program(o.proc, "vIIZZZ", v); }
            h.lock();
            calling = 0;
            over.notify_all();
        }
    }
};
Timers &timers() { static Timers *t = [] { auto *k = new Timers; std::thread th([k] { k->run(); }); k->me = th.get_id(); th.detach(); return k; }(); return *t; }
MMRESULT timeSetEvent(UINT delay, UINT, uintptr_t proc, uintptr_t user, UINT flags) {
    if (delay < 1 || delay > 1000000 || !proc) return 0;
    auto &t = timers();
    Hold h(t.lock);
    UINT id = ++t.number ? t.number : ++t.number;
    uint64_t every = static_cast<uint64_t>(delay) * 10000;
    t.all[id] = { audio::now() + every, every, proc, user, flags, flags & 0x30 ? std::make_shared<Waitable>(proc) : nullptr };
    t.changed.notify_all();
    return id;
}
MMRESULT timeKillEvent(UINT id) {
    auto &t = timers();
    Hold h(t.lock);
    bool there = t.all.erase(id) != 0;
    // Only a timer with TIME_KILL_SYNCHRONOUS promises that nothing comes after this. Another's function may want a lock that this
    // thread holds, so it isn't waited for.
    if (t.calling == id) { there = true; if (t.calling_flags & 0x100 && std::this_thread::get_id() != t.me) t.over.wait(h, [&] { return t.calling != id; }); }
    return there ? NOERROR : MMSYSERR_INVALPARAM;
}

// PlaySound.

struct Sounds { std::mutex lock; std::shared_ptr<Playing> now; };
Sounds &sounds() { static auto *s = new Sounds; return *s; }
uint64_t program_call(const char *module, const char *name, const char *types, std::initializer_list<uint64_t> a) { mbi_addr f = program_function(module, name); return f ? host->call_program(f, types, a.begin()) : 0; }
bool resource(uint64_t module, const void *name, bool wide, Clip &out) {
    static const char16_t wave[] = u"WAVE";
    static const char wave_a[] = "WAVE";
    uint64_t r = program_call("kernel32.dll", wide ? "FindResourceW" : "FindResourceA", wide ? "kkpW" : "kkpS", { module, reinterpret_cast<uint64_t>(name), wide ? reinterpret_cast<uint64_t>(wave) : reinterpret_cast<uint64_t>(wave_a) });
    if (!r) return false;
    uint64_t data = program_call("kernel32.dll", "LoadResource", "pkk", { module, r }), size = static_cast<uint32_t>(program_call("kernel32.dll", "SizeofResource", "Ikk", { module, r }));
    return data && size && clip_from_wave(reinterpret_cast<const uint8_t *>(data), size, out);
}
template <class Text> BOOL play_sound(const Text *what, uint64_t module, DWORD flags) {
    auto &s = sounds();
    std::shared_ptr<Playing> old;
    {
        std::lock_guard g(s.lock);
        if (what && flags & 0x10 && s.now && s.now->running()) return 0;    // SND_NOSTOP
        old = std::exchange(s.now, nullptr);
    }
    if (old) old->stop();
    old.reset();
    if (!what || flags & 0x40) return 1;                                    // SND_PURGE
    auto clip = std::make_shared<Clip>();
    bool found = false;
    if ((flags & 0x40004) == 0x40004) found = resource(module, what, sizeof(Text) == 2, *clip);
    else if (flags & 4) { uint32_t n; memcpy(&n, reinterpret_cast<const uint8_t *>(what) + 4, 4); found = clip_from_wave(reinterpret_cast<const uint8_t *>(what), static_cast<size_t>(n) + 8, *clip); }
    else if ((flags & 0x110000) != 0x110000 && !(flags & 0x10000)) {
        std::string name = text_of(what);
        found = clip_from_file(mac_path(name), *clip) || clip_from_file(mac_path(name + ".wav"), *clip);
    }
    if (!found) {
        if (flags & 2) return 0;                                            // SND_NODEFAULT
        program_call("user32.dll", "MessageBeep", "iI", { 0 });
        return flags & 0x10000 ? 1 : 0;
    }
    auto p = play_clip(clip);
    if (!p) return 0;
    { std::lock_guard g(s.lock); s.now = p; }
    if (flags & 1) { p->play(0, p->length(), (flags & 8) != 0, nullptr); return 1; }
    auto over = std::make_shared<std::pair<std::mutex, std::condition_variable>>();
    auto done = std::make_shared<bool>(false);
    p->play(0, p->length(), false, [over, done] { std::lock_guard g(over->first); *done = true; over->second.notify_all(); });
    Hold h(over->first);
    over->second.wait_for(h, std::chrono::milliseconds(p->length() / PER_MS + 2000), [&] { return *done; });
    return 1;
}
BOOL PlaySoundA(const char *w, HANDLE m, DWORD f) { return play_sound(w, m, f); }
BOOL PlaySoundW(const WCHAR *w, HANDLE m, DWORD f) { return play_sound(w, m, f); }
BOOL sndPlaySoundA(const char *w, UINT f) { return play_sound(w, 0, f); }
BOOL sndPlaySoundW(const WCHAR *w, UINT f) { return play_sound(w, 0, f); }

// The mixer: for each output one line, with a volume and a mute control that act on the program's own wave sound.

std::atomic<bool> muted{false};
UINT mixerGetNumDevs() { return waveOutGetNumDevs(); }
MMRESULT mixerOpen(mbi::out<HANDLE_MM> h, UINT id, uintptr_t, uintptr_t, DWORD) { if (id >= mixerGetNumDevs()) return MMSYSERR_BADDEVICEID; if (h) *h = 0x8000 + id; return NOERROR; }
MMRESULT mixerClose(HANDLE_MM h) { return h >= 0x8000 && h < 0x8100 ? NOERROR : MMSYSERR_INVALHANDLE; }
MMRESULT mixerGetID(HANDLE_MM h, UINT *id, DWORD) { if (!id) return MMSYSERR_INVALPARAM; *id = h >= 0x8000 && h < 0x8100 ? static_cast<UINT>(h - 0x8000) : 0; return NOERROR; }
template <class Text> MMRESULT mixer_caps(uintptr_t, void *out, UINT n) {
#pragma pack(push, 1)
    struct { WORD maker, product; UINT version; Text name[32]; DWORD support, destinations; } c = {};
#pragma pack(pop)
    audio::Device d;
    if (!out) return MMSYSERR_INVALPARAM;
    if (!audio::default_device(false, d)) return MMSYSERR_BADDEVICEID;
    c.maker = 1; c.product = 104; c.version = 0x0A00;
    put_text(c.name, 32, "Speakers (" + d.name + ")");
    c.destinations = 1;
    memcpy(out, &c, std::min<size_t>(n, sizeof c));
    return NOERROR;
}
template <class Text> MMRESULT mixer_line(HANDLE_MM, MixerLine<Text> *l, DWORD flags) {
    audio::Device d;
    if (!l || l->size < sizeof *l) return MMSYSERR_INVALPARAM;
    if (!audio::default_device(false, d)) return MMSYSERR_NODRIVER;
    switch (flags & 15) {
        case 0: if (l->destination) return 1024; break;                     // MIXERR_INVALLINE
        case 2: if (l->id != 0xFFFF0000) return 1024; break;
        case 3: if (l->type != 4 && l->type != 0x1008) return 1024; break;  // speakers, or wave out
        default: return 1024;
    }
    DWORD type = (flags & 15) == 3 ? l->type : 4;
    *l = {};
    l->size = sizeof *l;
    l->id = 0xFFFF0000;
    l->line = 1;                        // active
    l->type = type;
    l->channels = 2;
    l->controls = 2;
    put_text(l->short_name, 16, "Volume");
    put_text(l->name, 64, "Master Volume");
    l->target = 1;
    put_text(l->target_name, 32, "Speakers (" + d.name + ")");
    return NOERROR;
}
template <class Text> MMRESULT mixer_controls(HANDLE_MM, MixerControls *c, DWORD flags) {
    if (!c || !c->at || c->each < sizeof(MixerControl<Text>)) return MMSYSERR_INVALPARAM;
    auto fill = [&](DWORD id) {
        auto *k = reinterpret_cast<MixerControl<Text> *>(static_cast<uint8_t *>(c->at) + (((flags & 15) == 0) ? id * c->each : 0));
        *k = {};
        k->size = sizeof *k;
        k->id = id;
        k->type = id ? 0x20010002 : 0x50030001;     // mute, volume
        k->flags = 1;                               // one value for all channels
        put_text(k->short_name, 16, id ? "Mute" : "Volume");
        put_text(k->name, 64, id ? "Master Mute" : "Master Volume");
        k->bounds[1] = id ? 1 : 65535;
        k->metrics[0] = id ? 0 : 192;
    };
    switch (flags & 15) {
        case 0: if (c->count < 2) return MMSYSERR_INVALPARAM; fill(0); fill(1); return NOERROR;
        case 1: if (c->id > 1) return 1025; fill(c->id); return NOERROR;
        case 2: if (c->id == 0x50030001) fill(0); else if (c->id == 0x20010002) fill(1); else return 1025; return NOERROR;
        default: return MMSYSERR_INVALFLAG;
    }
}
MMRESULT mixer_get(HANDLE_MM, MixerDetails *d, DWORD) {
    if (!d || !d->at || d->id > 1) return MMSYSERR_INVALPARAM;
    for (DWORD i = 0; i < std::max(d->channels, 1u); i++) d->at[i] = d->id ? muted.load() : i ? wave_volume >> 16 : wave_volume & 0xFFFF;
    return NOERROR;
}
MMRESULT mixer_set(HANDLE_MM, MixerDetails *d, DWORD) {
    if (!d || !d->at || d->id > 1) return MMSYSERR_INVALPARAM;
    if (d->id) muted = d->at[0] != 0;
    else wave_volume = (d->at[0] & 0xFFFF) | (d->at[d->channels > 1 ? 1 : 0] & 0xFFFF) << 16;
    DWORD v = wave_volume;
    for (auto &w : waves.list()) { Hold g(w->lock); w->volume = muted ? 0 : v; w->set_volume(); }
    return NOERROR;
}
MMRESULT mixerGetDevCapsA(uintptr_t i, void *o, UINT n) { return mixer_caps<char>(i, o, n); }
MMRESULT mixerGetDevCapsW(uintptr_t i, void *o, UINT n) { return mixer_caps<WCHAR>(i, o, n); }
MMRESULT mixerGetLineInfoA(HANDLE_MM h, mbi::io<MixerLineA> l, DWORD f) { return mixer_line(h, l.to, f); }
MMRESULT mixerGetLineInfoW(HANDLE_MM h, mbi::io<MixerLineW> l, DWORD f) { return mixer_line(h, l.to, f); }
MMRESULT mixerGetLineControlsA(HANDLE_MM h, mbi::io<MixerControls> c, DWORD f) { return mixer_controls<char>(h, c, f); }
MMRESULT mixerGetLineControlsW(HANDLE_MM h, mbi::io<MixerControls> c, DWORD f) { return mixer_controls<WCHAR>(h, c, f); }
MMRESULT mixerGetControlDetails(HANDLE_MM h, mbi::io<MixerDetails> d, DWORD f) { return mixer_get(h, d, f); }
MMRESULT mixerSetControlDetails(HANDLE_MM h, mbi::io<MixerDetails> d, DWORD f) { return mixer_set(h, d, f); }
UINT none() { return 0; }
MMRESULT aux_caps(uintptr_t, void *, UINT) { return MMSYSERR_BADDEVICEID; }
MMRESULT aux_volume(UINT, uintptr_t) { return MMSYSERR_BADDEVICEID; }

// The joystick functions, on XInput's first four pads.

constexpr MMRESULT JOYERR_PARMS = 165, JOYERR_UNPLUGGED = 167;
#pragma pack(push, 1)
struct XState { DWORD packet; WORD buttons; BYTE left, right; int16_t lx, ly, rx, ry; };
struct JOYINFOEX { DWORD dwSize, dwFlags, x, y, z, r, u, v, dwButtons, dwButtonNumber, dwPOV, dwReserved1, dwReserved2; };
#pragma pack(pop)
bool pad(UINT id, XState &s) {
    static const mbi_addr f = program_function("xinput1_4.dll", "XInputGetState");
    uint64_t a[] = { id, reinterpret_cast<uint64_t>(&s) };
    return f && id < 4 && static_cast<uint32_t>(host->call_program(f, "II{out:u8*=16}", a)) == 0;
}
UINT joyGetNumDevs() { return 16; }
MMRESULT joyGetPosEx(UINT id, JOYINFOEX *j) {
    if (!j || j->dwSize < sizeof *j) return JOYERR_PARMS;
    XState s = {};
    if (id >= 16) return JOYERR_PARMS;
    if (!pad(id, s)) return JOYERR_UNPLUGGED;
    auto axis = [](int v) { return static_cast<DWORD>(std::clamp(v + 32768, 0, 65535)); };
    j->x = axis(s.lx);
    j->y = axis(-s.ly - 1);
    j->z = static_cast<DWORD>(std::clamp(32767 + (s.left - s.right) * 128, 0, 65535));
    j->u = axis(s.rx);
    j->r = axis(-s.ry - 1);
    j->v = 0;
    // The buttons as Windows' driver for the pad numbers them: A B X Y, shoulders, back, start, the sticks.
    static const WORD order[] = { 0x1000, 0x2000, 0x4000, 0x8000, 0x100, 0x200, 0x20, 0x10, 0x40, 0x80 };
    j->dwButtons = j->dwButtonNumber = 0;
    for (UINT i = 0; i < std::size(order); i++) if (s.buttons & order[i]) { j->dwButtons |= 1u << i; j->dwButtonNumber++; }
    static const WORD hat[16] = { 0xFFFF, 0, 18000, 0xFFFF, 27000, 31500, 22500, 27000, 9000, 4500, 13500, 9000, 0xFFFF, 0, 18000, 0xFFFF };
    j->dwPOV = hat[s.buttons & 15];
    return NOERROR;
}
MMRESULT joyGetPos(UINT id, DWORD *p) {
    if (!p) return JOYERR_PARMS;
    JOYINFOEX j = { sizeof j, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    MMRESULT r = joyGetPosEx(id, &j);
    if (r == NOERROR) { p[0] = j.x; p[1] = j.y; p[2] = j.z; p[3] = j.dwButtons & 15; }
    return r;
}
template <class Text> MMRESULT joy_caps(uintptr_t id, void *out, UINT n) {
#pragma pack(push, 1)
    struct { WORD maker, product; Text name[32]; UINT x0, x1, y0, y1, z0, z1, buttons, fast, slow, r0, r1, u0, u1, v0, v1, caps, axes, used, most; Text key[32], driver[260]; } c = {};
#pragma pack(pop)
    XState s;
    if (!out) return JOYERR_PARMS;
    if (id > 15 && id != UINTPTR_MAX && !(host->narrow && id == UINT32_MAX)) return JOYERR_PARMS;
    if (id < 16 && !pad(static_cast<UINT>(id), s)) return JOYERR_UNPLUGGED;
    c.maker = 0x045E; c.product = 0x028E;
    put_text(c.name, 32, "Microsoft PC-joystick driver");
    c.x1 = c.y1 = c.z1 = c.r1 = c.u1 = 65535;
    c.buttons = 10; c.fast = 10; c.slow = 1000; c.caps = 0x1 | 0x2 | 0x4 | 0x10 | 0x20; c.axes = 6; c.used = 5; c.most = 32;
    put_text(c.key, 32, "DINPUT.DLL");
    memcpy(out, &c, std::min<size_t>(n, sizeof c));
    return NOERROR;
}
MMRESULT joyGetDevCapsA(uintptr_t i, void *o, UINT n) { return joy_caps<char>(i, o, n); }
MMRESULT joyGetDevCapsW(uintptr_t i, void *o, UINT n) { return joy_caps<WCHAR>(i, o, n); }
std::atomic<UINT> threshold[16];
MMRESULT joyGetThreshold(UINT id, UINT *t) { if (id >= 16 || !t) return JOYERR_PARMS; *t = threshold[id]; return NOERROR; }
MMRESULT joySetThreshold(UINT id, UINT t) { if (id >= 16) return JOYERR_PARMS; threshold[id] = t; return NOERROR; }
MMRESULT joyConfigChanged(DWORD) { return NOERROR; }
// The window gets MM_JOY1MOVE, MM_JOY1BUTTONDOWN and the like, at the period that it asks for.
struct Captures { std::mutex lock; std::map<UINT, std::pair<HWND, std::shared_ptr<std::atomic<bool>>>> all; };
Captures &captures() { static auto *c = new Captures; return *c; }
MMRESULT joySetCapture(HWND w, UINT id, UINT period, BOOL changed) {
    XState s;
    if (id >= 2 || !w) return JOYERR_PARMS;
    if (!pad(id, s)) return JOYERR_UNPLUGGED;
    auto on = std::make_shared<std::atomic<bool>>(true);
    { auto &c = captures(); std::lock_guard g(c.lock); if (c.all.count(id)) return 166; c.all[id] = { w, on }; }
    std::thread([=] {
        DWORD last[4] = { 0x10000, 0, 0, 0 };
        while (*on) {
            DWORD p[4];
            if (joyGetPos(id, p) == NOERROR) {
                UINT t = std::max(threshold[id].load(), 1u);
                auto far = [&](int i) { return static_cast<UINT>(std::abs(static_cast<int>(p[i]) - static_cast<int>(last[i]))) >= t; };
                if (!changed || far(0) || far(1)) { post(w, 0x3A0 + id, p[3], p[0] | p[1] << 16); last[0] = p[0]; last[1] = p[1]; }
                if (!changed || far(2)) { post(w, 0x3A2 + id, p[3], p[2]); last[2] = p[2]; }
                DWORD now = p[3] & ~last[3], up = last[3] & ~p[3];
                if (now) post(w, 0x3B5 + id, p[3] | now << 8, p[0] | p[1] << 16);
                if (up) post(w, 0x3B7 + id, p[3] | up << 8, p[0] | p[1] << 16);
                last[3] = p[3];
            }
            nap(std::chrono::milliseconds(std::clamp(period, 10u, 1000u)));
        }
    }).detach();
    return NOERROR;
}
MMRESULT joyReleaseCapture(UINT id) { auto &c = captures(); std::lock_guard g(c.lock); auto i = c.all.find(id); if (i != c.all.end()) { *i->second.second = false; c.all.erase(i); } return NOERROR; }
UINT mmsystemGetVersion() { return 0x0A00; }

} // namespace

std::vector<mbi_export> wave_exports() {
    return {
        MBI_EXPORT(waveOutGetNumDevs, waveOutGetNumDevs), MBI_EXPORT(waveInGetNumDevs, waveInGetNumDevs), MBI_EXPORT(waveOutGetDevCapsA, waveOutGetDevCapsA), MBI_EXPORT(waveOutGetDevCapsW, waveOutGetDevCapsW),
        MBI_EXPORT(waveInGetDevCapsA, waveInGetDevCapsA), MBI_EXPORT(waveInGetDevCapsW, waveInGetDevCapsW), MBI_EXPORT(waveOutOpen, waveOutOpen), MBI_EXPORT(waveInOpen, waveInOpen), MBI_EXPORT(waveOutClose, waveOutClose),
        MBI_EXPORT(waveInClose, waveInClose), MBI_EXPORT(waveOutPrepareHeader, prepare), MBI_EXPORT(waveInPrepareHeader, prepare), MBI_EXPORT(waveOutUnprepareHeader, unprepare), MBI_EXPORT(waveInUnprepareHeader, unprepare),
        MBI_EXPORT(waveOutWrite, waveOutWrite), MBI_EXPORT(waveInAddBuffer, waveInAddBuffer), MBI_EXPORT(waveOutPause, waveOutPause), MBI_EXPORT(waveOutRestart, waveOutRestart), MBI_EXPORT(waveOutReset, waveOutReset),
        MBI_EXPORT(waveOutBreakLoop, waveOutBreakLoop), MBI_EXPORT(waveOutGetPosition, waveOutGetPosition), MBI_EXPORT(waveInGetPosition, waveInGetPosition), MBI_EXPORT(waveInStart, waveInStart), MBI_EXPORT(waveInStop, waveInStop),
        MBI_EXPORT(waveInReset, waveInReset), MBI_EXPORT(waveOutGetID, wave_id), MBI_EXPORT(waveInGetID, wave_id), MBI_EXPORT(waveOutGetVolume, waveOutGetVolume), MBI_EXPORT(waveOutSetVolume, waveOutSetVolume),
        MBI_EXPORT(waveOutGetPitch, waveOutGetPitch), MBI_EXPORT(waveOutSetPitch, waveOutSetPitch), MBI_EXPORT(waveOutGetPlaybackRate, waveOutGetPitch), MBI_EXPORT(waveOutSetPlaybackRate, waveOutSetPitch),
        MBI_EXPORT(waveOutMessage, waveOutMessage), MBI_EXPORT(waveInMessage, waveInMessage), MBI_EXPORT(waveOutGetErrorTextA, get_error<char>), MBI_EXPORT(waveOutGetErrorTextW, get_error<WCHAR>),
        MBI_EXPORT(waveInGetErrorTextA, get_error<char>), MBI_EXPORT(waveInGetErrorTextW, get_error<WCHAR>),
        MBI_EXPORT(midiOutGetErrorTextA, get_error<char>), MBI_EXPORT(midiOutGetErrorTextW, get_error<WCHAR>), MBI_EXPORT(midiInGetErrorTextA, get_error<char>), MBI_EXPORT(midiInGetErrorTextW, get_error<WCHAR>),
        MBI_EXPORT(timeGetTime, timeGetTime), MBI_EXPORT(timeGetSystemTime, timeGetSystemTime), MBI_EXPORT(timeBeginPeriod, timeBeginPeriod), MBI_EXPORT(timeEndPeriod, timeBeginPeriod), MBI_EXPORT(timeGetDevCaps, timeGetDevCaps),
        MBI_EXPORT(timeSetEvent, timeSetEvent), MBI_EXPORT(timeKillEvent, timeKillEvent), MBI_EXPORT(PlaySoundA, PlaySoundA), MBI_EXPORT(PlaySoundW, PlaySoundW), MBI_EXPORT(PlaySound, PlaySoundA),
        MBI_EXPORT(sndPlaySoundA, sndPlaySoundA), MBI_EXPORT(sndPlaySoundW, sndPlaySoundW), MBI_EXPORT(mixerGetNumDevs, mixerGetNumDevs), MBI_EXPORT(mixerOpen, mixerOpen), MBI_EXPORT(mixerClose, mixerClose), MBI_EXPORT(mixerGetID, mixerGetID),
        MBI_EXPORT(mixerGetDevCapsA, mixerGetDevCapsA), MBI_EXPORT(mixerGetDevCapsW, mixerGetDevCapsW), MBI_EXPORT(mixerGetLineInfoA, mixerGetLineInfoA), MBI_EXPORT(mixerGetLineInfoW, mixerGetLineInfoW),
        MBI_EXPORT(mixerGetLineControlsA, mixerGetLineControlsA), MBI_EXPORT(mixerGetLineControlsW, mixerGetLineControlsW), MBI_EXPORT(mixerGetControlDetailsA, mixerGetControlDetails), MBI_EXPORT(mixerGetControlDetailsW, mixerGetControlDetails),
        MBI_EXPORT(mixerSetControlDetails, mixerSetControlDetails), MBI_EXPORT(mixerMessage, no_message), MBI_EXPORT(auxOutMessage, no_message), MBI_EXPORT(auxGetNumDevs, none), MBI_EXPORT(auxGetDevCapsA, aux_caps), MBI_EXPORT(auxGetDevCapsW, aux_caps),
        MBI_EXPORT(auxGetVolume, aux_volume), MBI_EXPORT(auxSetVolume, aux_volume), MBI_EXPORT(joyGetNumDevs, joyGetNumDevs), MBI_EXPORT(joyGetPosEx, joyGetPosEx), MBI_EXPORT(joyGetPos, joyGetPos),
        MBI_EXPORT(joyGetDevCapsA, joyGetDevCapsA), MBI_EXPORT(joyGetDevCapsW, joyGetDevCapsW), MBI_EXPORT(joyGetThreshold, joyGetThreshold), MBI_EXPORT(joySetThreshold, joySetThreshold), MBI_EXPORT(joyConfigChanged, joyConfigChanged),
        MBI_EXPORT(joySetCapture, joySetCapture), MBI_EXPORT(joyReleaseCapture, joyReleaseCapture), MBI_EXPORT(mmsystemGetVersion, mmsystemGetVersion),
    };
}
std::vector<mbi_module> winmm_modules() {
    static const std::vector<mbi_export> all = [] {
        std::vector<mbi_export> v;
        for (auto &p : { wave_exports(), midi_exports(), midi_in_exports(), mci_exports(), mmio_exports() }) v.insert(v.end(), p.begin(), p.end());
        return v;
    }();
    return { { "winmm.dll", all.data(), all.size(), "10.0.19041.1" } };
}
std::vector<mbi_structure> winmm_structures() {
    std::vector<mbi_structure> all = { mbi::structure<MixerLineA>, mbi::structure<MixerLineW>, mbi::structure<MixerControls>, mbi::structure<MixerDetails> };
    for (auto &p : { mci_structures(), mmio_structures() }) all.insert(all.end(), p.begin(), p.end());
    return all;
}
