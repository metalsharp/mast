// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What winmm.dll's parts have in common. The structures are from Microsoft's documentation of mmeapi.h, mmsystem.h,
// mmiscapi.h and joystickapi.h, packed as they are there.
#pragma once
#include "audio.hpp"
#include <functional>
#include <map>
#include <mutex>
#include <set>

using MMRESULT = UINT;
using HANDLE_MM = HANDLE;
using WORD_PTR = uintptr_t;
constexpr MMRESULT NOERROR = 0, MMSYSERR_ERROR = 1, MMSYSERR_BADDEVICEID = 2, MMSYSERR_ALLOCATED = 4, MMSYSERR_INVALHANDLE = 5, MMSYSERR_NODRIVER = 6, MMSYSERR_NOTSUPPORTED = 8, MMSYSERR_INVALFLAG = 10, MMSYSERR_INVALPARAM = 11,
    WAVERR_BADFORMAT = 32, WAVERR_STILLPLAYING = 33, WAVERR_UNPREPARED = 34, MIDIERR_UNPREPARED = 64, MIDIERR_STILLPLAYING = 65, MIDIERR_NOTREADY = 67;
constexpr DWORD CALLBACK_WINDOW = 0x10000, CALLBACK_THREAD = 0x20000, CALLBACK_FUNCTION = 0x30000, CALLBACK_EVENT = 0x50000, CALLBACK_TYPE = 0x70000;
constexpr DWORD WHDR_DONE = 1, WHDR_PREPARED = 2, WHDR_BEGINLOOP = 4, WHDR_ENDLOOP = 8, WHDR_INQUEUE = 16;

#pragma pack(push, 1)
struct MMTIME { UINT wType; union { DWORD value; BYTE bytes[8]; } u; };
#pragma pack(pop)
static_assert(sizeof(MMTIME) == 12);

// A WAVEHDR or a MIDIHDR of the program's. Both sides work with it for as long as it is queued, so it is used where it is,
// as the program has it: with pointers of 32 or of 64 bits. Both begin with lpData, dwBufferLength, dwBytesRecorded, dwUser
// and dwFlags. Then a WAVEHDR has dwLoops, and a MIDIHDR lpNext, reserved and dwOffset.
struct Header {
    uint8_t *at;
    static size_t pointer() { return host->narrow ? 4 : 8; }
    DWORD &number(size_t offset) const { return *reinterpret_cast<DWORD *>(at + offset); }
    explicit operator bool() const { return at != nullptr; }
    BYTE *data() const { BYTE *p = nullptr; memcpy(&p, at, pointer()); return p; }
    DWORD &length() const { return number(pointer()); }
    DWORD &recorded() const { return number(pointer() + 4); }
    DWORD &flags() const { return number(2 * pointer() + 8); }
    DWORD &loops() const { return number(2 * pointer() + 12); }
    DWORD &offset() const { return number(4 * pointer() + 12); }
};

// How an opened device tells the program what happened.
struct Teller {
    HANDLE_MM device = 0;
    uint64_t to = 0, instance = 0;
    DWORD how = 0;
    Waitable event;
    void open(HANDLE_MM d, uint64_t callback, uint64_t context, DWORD flags) { device = d; to = callback; instance = context; how = flags & CALLBACK_TYPE; if (how == CALLBACK_EVENT) event = Waitable(callback); }
    void tell(UINT message, uint64_t a, uint64_t b) const;
};
void post(HWND window, UINT message, uint64_t a, uint64_t b);

// The objects behind handles: what isn't in here isn't a handle.
template <class T> class Handles {
    std::mutex lock;
    std::map<uint64_t, std::shared_ptr<T>> all;
    uint64_t next;
public:
    explicit Handles(HANDLE_MM first) : next(first) {}
    HANDLE_MM add(std::shared_ptr<T> t) { std::lock_guard g(lock); next += 4; all[next] = std::move(t); return next; }
    std::shared_ptr<T> get(HANDLE_MM h) { std::lock_guard g(lock); auto i = all.find(h); return i == all.end() ? nullptr : i->second; }
    void remove(HANDLE_MM h) { std::shared_ptr<T> gone; std::lock_guard g(lock); auto i = all.find(h); if (i != all.end()) { gone = i->second; all.erase(i); } }
    std::vector<std::shared_ptr<T>> list() { std::lock_guard g(lock); std::vector<std::shared_ptr<T>> v; for (auto &[h, t] : all) v.push_back(t); return v; }
};

// Text for the A or the W form of a function: at most `room` characters with the zero.
template <class Text> void put_text(Text *to, size_t room, const std::string &utf8) {
    if (!to || !room) return;
    size_t n;
    if constexpr (sizeof(Text) == 2) { auto w = widen(utf8); n = std::min(room - 1, w.size()); std::copy_n(w.begin(), n, reinterpret_cast<char16_t *>(to)); }
    else { n = std::min(room - 1, utf8.size()); std::copy_n(utf8.begin(), n, to); }
    to[n] = 0;
}
inline std::string text_of(const char *s) { return s ? s : ""; }
inline std::string text_of(const WCHAR *s) { return s ? narrow(s) : ""; }

// An open MIDI output, for midiConnect.
bool midi_out_there(HANDLE_MM out);
void midi_out_play(HANDLE_MM out, DWORD message);

// A sound that is all in memory, and one that plays it. Players are PlaySound's and MCI's. Their times are in units of
// 100 ns, from which a frame's number comes back exactly.
struct Clip { audio::Format format; std::vector<uint8_t> bytes; uint64_t frames() const { return bytes.size() / format.frame(); } };
bool clip_from_wave(const uint8_t *data, size_t size, Clip &out);
bool clip_from_file(const std::string &mac_path, Clip &out);
std::string mac_path(const std::string &windows);
class Playing {
public:
    virtual ~Playing() = default;
    virtual void play(uint64_t from, uint64_t to, bool loop, std::function<void()> ended) = 0;
    virtual void stop() = 0;
    virtual void pause(bool on) = 0;
    virtual bool running() = 0;
    virtual bool paused() = 0;
    virtual uint64_t position() = 0;
    virtual uint64_t length() = 0;
    virtual void volume(float gain) = 0;
    // Of a song whose times are in beats: the beats (quarter notes) before a time, the time of a beat, and the tempo there
    // in beats a minute. Setting it makes the whole song that much faster or slower.
    virtual bool in_beats() { return false; }
    virtual double beat(uint64_t) { return 0; }
    virtual uint64_t time_of(double) { return 0; }
    virtual double tempo() { return 0; }
    virtual void tempo(double) {}
};
constexpr uint64_t PER_MS = 10000;
std::shared_ptr<Playing> play_clip(std::shared_ptr<Clip> clip);
std::shared_ptr<Playing> play_midi(const std::string &mac_path);

std::vector<mbi_export> wave_exports();
std::vector<mbi_export> midi_exports();
std::vector<mbi_export> midi_in_exports();
std::vector<mbi_export> mci_exports();
std::vector<mbi_export> mmio_exports();
std::vector<mbi_structure> mci_structures();
std::vector<mbi_structure> mmio_structures();
