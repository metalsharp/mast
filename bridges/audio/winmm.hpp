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
using HANDLE_MM = uint64_t;
using WORD_PTR = uint64_t;
constexpr MMRESULT NOERROR = 0, MMSYSERR_ERROR = 1, MMSYSERR_BADDEVICEID = 2, MMSYSERR_ALLOCATED = 4, MMSYSERR_INVALHANDLE = 5, MMSYSERR_NODRIVER = 6, MMSYSERR_NOTSUPPORTED = 8, MMSYSERR_INVALFLAG = 10, MMSYSERR_INVALPARAM = 11,
    WAVERR_BADFORMAT = 32, WAVERR_STILLPLAYING = 33, WAVERR_UNPREPARED = 34, MIDIERR_UNPREPARED = 64, MIDIERR_STILLPLAYING = 65;
constexpr DWORD CALLBACK_WINDOW = 0x10000, CALLBACK_THREAD = 0x20000, CALLBACK_FUNCTION = 0x30000, CALLBACK_EVENT = 0x50000, CALLBACK_TYPE = 0x70000;
constexpr DWORD WHDR_DONE = 1, WHDR_PREPARED = 2, WHDR_BEGINLOOP = 4, WHDR_ENDLOOP = 8, WHDR_INQUEUE = 16;

#pragma pack(push, 1)
struct WAVEHDR { BYTE *lpData; DWORD dwBufferLength, dwBytesRecorded; WORD_PTR dwUser; DWORD dwFlags, dwLoops; WAVEHDR *lpNext; WORD_PTR reserved; };
struct MIDIHDR { BYTE *lpData; DWORD dwBufferLength, dwBytesRecorded; WORD_PTR dwUser; DWORD dwFlags; MIDIHDR *lpNext; WORD_PTR reserved; DWORD dwOffset; WORD_PTR dwReserved[8]; };
struct MMTIME { UINT wType; union { DWORD value; BYTE bytes[8]; } u; };
#pragma pack(pop)
static_assert(sizeof(WAVEHDR) == 48 && sizeof(MMTIME) == 12);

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
    std::map<HANDLE_MM, std::shared_ptr<T>> all;
    HANDLE_MM next;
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

// A sound that is all in memory, and one that plays it. Players are PlaySound's and MCI's.
struct Clip { audio::Format format; std::vector<uint8_t> bytes; uint64_t frames() const { return bytes.size() / format.frame(); } };
bool clip_from_wave(const uint8_t *data, size_t size, Clip &out);
bool clip_from_file(const std::string &mac_path, Clip &out);
std::string mac_path(const std::string &windows);
class Playing {
public:
    virtual ~Playing() = default;
    virtual void play(uint64_t from, uint64_t to, bool loop, std::function<void()> ended) = 0;      // milliseconds
    virtual void stop() = 0;
    virtual void pause(bool on) = 0;
    virtual bool running() = 0;
    virtual bool paused() = 0;
    virtual uint64_t position() = 0;    // milliseconds
    virtual uint64_t length() = 0;
    virtual void volume(float gain) = 0;
};
std::shared_ptr<Playing> play_clip(std::shared_ptr<Clip> clip);
std::shared_ptr<Playing> play_midi(const std::string &mac_path);

std::vector<mbi_export> wave_exports();
std::vector<mbi_export> midi_exports();
std::vector<mbi_export> mci_exports();
std::vector<mbi_export> mmio_exports();
