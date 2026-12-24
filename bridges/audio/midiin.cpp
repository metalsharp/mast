// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// MIDI input by Core MIDI. It is off, and midiInGetNumDevs gives 0, until MAST_MIDI says which of the Mac's sources a
// program may hear: `all`, or the name of one, which is what tests use for a source of their own.
//
// Core MIDI's thread only notes what came. Each open device has a thread that tells the program, whose function may
// take its time.

#include "winmm.hpp"
#include <CoreMIDI/MIDIServices.h>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <pthread.h>
#include <thread>

namespace {

using Hold = std::unique_lock<std::mutex>;
constexpr UINT MIM_OPEN = 0x3C1, MIM_CLOSE = 0x3C2, MIM_DATA = 0x3C3, MIM_LONGDATA = 0x3C4;

std::string text_of_object(MIDIObjectRef o) {
    CFStringRef s = nullptr;
    if (MIDIObjectGetStringProperty(o, kMIDIPropertyDisplayName, &s) || !s) return "";
    char b[256] = {};
    CFStringGetCString(s, b, sizeof b, kCFStringEncodingUTF8);
    CFRelease(s);
    return b;
}
struct Source { MIDIEndpointRef at; std::string name; };
std::vector<Source> sources() {
    static const std::string wanted = [] { const char *v = getenv("MAST_MIDI"); return std::string(v ? v : ""); }();
    std::vector<Source> all;
    if (wanted.empty()) return all;     // Core MIDI's server isn't even started
    for (ItemCount i = 0, n = MIDIGetNumberOfSources(); i < n; i++) {
        MIDIEndpointRef e = MIDIGetSource(i);
        std::string name = text_of_object(e);
        if (e && (wanted == "all" || name == wanted)) all.push_back({ e, name });
    }
    return all;
}
MIDIClientRef client() {
    static const MIDIClientRef c = [] { MIDIClientRef r = 0; MIDIClientCreateWithBlock(CFSTR("Mast"), &r, nullptr); return r; }();
    return c;
}

class MidiIn : public std::enable_shared_from_this<MidiIn> {
public:
    std::mutex lock;
    std::condition_variable news;
    Teller teller;
    UINT id = 0;
    MIDIEndpointRef source = 0;
    MIDIPortRef port = 0;
    bool started = false, ending = false;
    uint64_t began = 0;
    struct Came { DWORD message, at; std::vector<BYTE> data; bool last; };      // a short message, or a part of a long one
    std::deque<Came> came;
    std::deque<Header> buffers;
    HANDLE_MM through = 0;              // the output that midiConnect gave
    std::thread thread;

    bool open(const Source &s) {
        source = s.at;
        if (!client() || MIDIInputPortCreateWithProtocol(client(), CFSTR("input"), kMIDIProtocol_1_0, &port, ^(const MIDIEventList *list, void *) { take(list); })) return false;
        if (MIDIPortConnectSource(port, source, nullptr)) return false;
        thread = std::thread([self = shared_from_this()] { self->run(); });
        return true;
    }
    void finish() {
        if (port) MIDIPortDispose(port);
        port = 0;
        { Hold h(lock); ending = true; news.notify_all(); }
        if (!thread.joinable()) return;
        // The program may close a device in its own function, though it shouldn't.
        if (thread.get_id() == std::this_thread::get_id()) thread.detach(); else thread.join();
    }
    // Universal MIDI packets with messages of MIDI 1.0: 1 the system's, 2 a channel's, 3 parts of 6 bytes of a long one.
    void take(const MIDIEventList *list) {
        Hold h(lock);
        if (!started) return;
        auto at = static_cast<DWORD>((audio::now() - began) / 10000);
        const MIDIEventPacket *p = &list->packet[0];
        for (UInt32 i = 0; i < list->numPackets; i++, p = MIDIEventPacketNext(p))
            for (UInt32 k = 0; k < p->wordCount;) {
                static const BYTE sizes[16] = { 1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4 };
                UInt32 w = p->words[k], kind = w >> 28, n = sizes[kind];
                if (k + n > p->wordCount) break;
                if (kind == 1 || kind == 2) came.push_back({ (w >> 16 & 0xFF) | (w >> 8 & 0x7F) << 8 | (w & 0x7F) << 16, at, {}, true });
                if (kind == 3) {
                    UInt32 v = p->words[k + 1], how = w >> 20 & 15, count = std::min(w >> 16 & 15u, 6u);
                    BYTE b[6] = { static_cast<BYTE>(w >> 8), static_cast<BYTE>(w), static_cast<BYTE>(v >> 24), static_cast<BYTE>(v >> 16), static_cast<BYTE>(v >> 8), static_cast<BYTE>(v) };
                    if (how < 2) came.push_back({ 0, at, { 0xF0 }, false });    // 0 all of it, 1 its begin, 2 more, 3 its end
                    if (came.empty() || came.back().data.empty() || came.back().last) came.push_back({ 0, at, {}, false });
                    auto &c = came.back();
                    c.data.insert(c.data.end(), b, b + count);
                    if (how == 0 || how == 3) { c.data.push_back(0xF7); c.last = true; }
                }
                k += n;
            }
        news.notify_all();
    }
    void run() {
        pthread_setname_np("mast.midi.in");
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
        Hold h(lock);
        for (;;) {
            news.wait(h, [&] { return ending || !came.empty(); });
            if (ending) return;
            Came c = std::move(came.front());
            came.pop_front();
            HANDLE_MM out = through;
            if (c.data.empty()) {
                h.unlock();
                if (out) midi_out_play(out, c.message);
                teller.tell(MIM_DATA, c.message, c.at);
                h.lock();
                continue;
            }
            // A long message goes into the program's buffers. Without one it is lost, as on Windows.
            for (size_t k = 0; k < c.data.size() && !buffers.empty() && !ending;) {
                Header b = buffers.front();
                auto n = std::min<size_t>(c.data.size() - k, b.length() - b.recorded());
                memcpy(b.data() + b.recorded(), &c.data[k], n);
                b.recorded() += static_cast<DWORD>(n);
                k += n;
                if (b.recorded() < b.length() && !(c.last && k == c.data.size())) break;
                buffers.pop_front();
                h.unlock();
                give(b, c.at);
                h.lock();
            }
        }
    }
    // The header's flags change before the program hears of it, from which on it may free the header.
    void give(Header b, DWORD at) const {
        std::atomic_ref<DWORD>(b.flags()).fetch_and(~WHDR_INQUEUE);
        std::atomic_ref<DWORD>(b.flags()).fetch_or(WHDR_DONE);
        teller.tell(MIM_LONGDATA, reinterpret_cast<uint64_t>(b.at), at);
    }
    DWORD time() const { return began ? static_cast<DWORD>((audio::now() - began) / 10000) : 0; }
};
Handles<MidiIn> ins(0x30000);

UINT midiInGetNumDevs() { return static_cast<UINT>(sources().size()); }
template <class Text> MMRESULT caps(uintptr_t id, void *out, UINT n) {
#pragma pack(push, 1)
    struct { WORD maker, product; UINT version; Text name[32]; DWORD support; } c = {};
#pragma pack(pop)
    auto all = sources();
    if (auto m = ins.get(id)) id = m->id;
    if (id >= all.size()) return MMSYSERR_BADDEVICEID;
    if (!out) return MMSYSERR_INVALPARAM;
    c.maker = 1; c.product = 0xFFFF; c.version = 0x0100;
    put_text(c.name, 32, all[id].name);
    memcpy(out, &c, std::min<size_t>(n, sizeof c));
    return NOERROR;
}
MMRESULT midiInOpen(mbi::out<HANDLE_MM> out, UINT id, uintptr_t callback, uintptr_t instance, DWORD flags) {
    if (!out) return MMSYSERR_INVALPARAM;
    auto all = sources();
    if (id >= all.size()) return MMSYSERR_BADDEVICEID;
    auto m = std::make_shared<MidiIn>();
    m->id = id;
    HANDLE_MM h = ins.add(m);
    m->teller.open(h, callback, instance, flags);
    if (!m->open(all[id])) { m->finish(); ins.remove(h); return MMSYSERR_ERROR; }
    *out = h;
    m->teller.tell(MIM_OPEN, 0, 0);
    return NOERROR;
}
MMRESULT midiInClose(HANDLE_MM h) {
    auto m = ins.get(h);
    if (!m) return MMSYSERR_INVALHANDLE;
    { Hold g(m->lock); if (!m->buffers.empty()) return MIDIERR_STILLPLAYING; m->started = false; m->came.clear(); }
    ins.remove(h);
    m->finish();
    m->teller.tell(MIM_CLOSE, 0, 0);
    return NOERROR;
}
MMRESULT midiInStart(HANDLE_MM h) { auto m = ins.get(h); if (!m) return MMSYSERR_INVALHANDLE; Hold g(m->lock); if (!m->started) { m->began = audio::now(); m->started = true; } return NOERROR; }
MMRESULT midiInStop(HANDLE_MM h) {
    // The buffer that has something in it comes back with what it has.
    auto m = ins.get(h);
    if (!m) return MMSYSERR_INVALHANDLE;
    Header part{nullptr};
    { Hold g(m->lock); m->started = false; if (!m->buffers.empty() && m->buffers.front().recorded()) { part = m->buffers.front(); m->buffers.pop_front(); } }
    if (part) m->give(part, m->time());
    return NOERROR;
}
MMRESULT midiInReset(HANDLE_MM h) {
    auto m = ins.get(h);
    if (!m) return MMSYSERR_INVALHANDLE;
    std::deque<Header> all;
    { Hold g(m->lock); m->started = false; m->came.clear(); all.swap(m->buffers); }
    for (auto b : all) m->give(b, m->time());
    return NOERROR;
}
MMRESULT prepare(HANDLE_MM h, void *header, UINT) {
    Header p{static_cast<uint8_t *>(header)};
    if (!ins.get(h)) return MMSYSERR_INVALHANDLE;
    if (!p || !p.data()) return MMSYSERR_INVALPARAM;
    p.flags() = (p.flags() | WHDR_PREPARED) & ~WHDR_DONE;
    return NOERROR;
}
MMRESULT unprepare(HANDLE_MM h, void *header, UINT) {
    Header p{static_cast<uint8_t *>(header)};
    if (!ins.get(h)) return MMSYSERR_INVALHANDLE;
    if (!p) return MMSYSERR_INVALPARAM;
    if (p.flags() & WHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    p.flags() &= ~WHDR_PREPARED;
    return NOERROR;
}
MMRESULT midiInAddBuffer(HANDLE_MM h, void *header, UINT) {
    Header p{static_cast<uint8_t *>(header)};
    auto m = ins.get(h);
    if (!m) return MMSYSERR_INVALHANDLE;
    if (!p || !p.data() || !p.length()) return MMSYSERR_INVALPARAM;
    if (!(p.flags() & WHDR_PREPARED)) return MIDIERR_UNPREPARED;
    if (p.flags() & WHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    Hold g(m->lock);
    p.recorded() = 0;
    p.flags() = (p.flags() & ~WHDR_DONE) | WHDR_INQUEUE;
    m->buffers.push_back(p);
    return NOERROR;
}
MMRESULT midiInGetID(HANDLE_MM h, UINT *out) { auto m = ins.get(h); if (!m) return MMSYSERR_INVALHANDLE; if (!out) return MMSYSERR_INVALPARAM; *out = m->id; return NOERROR; }
MMRESULT unsupported(HANDLE_MM, UINT, uintptr_t, uintptr_t) { return MMSYSERR_NOTSUPPORTED; }
// What the input hears, the output plays, beside what the program is told.
MMRESULT midiConnect(HANDLE_MM in, HANDLE_MM out, void *) {
    auto m = ins.get(in);
    if (!m || !midi_out_there(out)) return MMSYSERR_INVALHANDLE;
    Hold g(m->lock);
    if (m->through) return MIDIERR_NOTREADY;
    m->through = out;
    return NOERROR;
}
MMRESULT midiDisconnect(HANDLE_MM in, HANDLE_MM out, void *) {
    auto m = ins.get(in);
    if (!m) return MMSYSERR_INVALHANDLE;
    Hold g(m->lock);
    if (!m->through || m->through != out) return MMSYSERR_INVALHANDLE;
    m->through = 0;
    return NOERROR;
}

} // namespace

std::vector<mbi_export> midi_in_exports() {
    return {
        MBI_EXPORT(midiInGetNumDevs, midiInGetNumDevs), MBI_EXPORT(midiInGetDevCapsA, caps<char>), MBI_EXPORT(midiInGetDevCapsW, caps<WCHAR>), MBI_EXPORT(midiInOpen, midiInOpen), MBI_EXPORT(midiInClose, midiInClose),
        MBI_EXPORT(midiInStart, midiInStart), MBI_EXPORT(midiInStop, midiInStop), MBI_EXPORT(midiInReset, midiInReset), MBI_EXPORT(midiInPrepareHeader, prepare), MBI_EXPORT(midiInUnprepareHeader, unprepare),
        MBI_EXPORT(midiInAddBuffer, midiInAddBuffer), MBI_EXPORT(midiInGetID, midiInGetID), MBI_EXPORT(midiInMessage, unsupported), MBI_EXPORT(midiConnect, midiConnect), MBI_EXPORT(midiDisconnect, midiDisconnect),
    };
}
