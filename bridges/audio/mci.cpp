// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// MCI: the devices waveaudio with its recording, mpegvideo (for its sound), sequencer, and cdaudio, which is a drive
// without a disc. By command strings and by messages, both of which end in the same functions. There is no video.

#include "winmm.hpp"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <optional>
#include <thread>

// What the messages come with: structures that each begin with the window to notify.
#pragma pack(push, 1)
struct MciOpen { WORD_PTR callback; UINT id; void *type, *name, *alias; };
struct MciPlay { WORD_PTR callback; DWORD from, to; };
struct MciSeek { WORD_PTR callback; DWORD to; };
struct MciStatus { WORD_PTR callback, value; DWORD item, track; };
struct MciCaps { WORD_PTR callback; DWORD value, item; };
struct MciSet { WORD_PTR callback; DWORD format, audio; };
struct MciWaveSet { WORD_PTR callback; DWORD format, audio; UINT input, output; WORD tag, reserved2, channels, reserved3; DWORD rate, bytes; WORD block, reserved4, bits, reserved5; };
struct MciSequencerSet { WORD_PTR callback; DWORD format, audio, tempo, port, slave, master, offset; };
struct MciInfo { WORD_PTR callback; void *to; DWORD room; };
struct MciSystem { WORD_PTR callback; void *to; DWORD room, number; UINT type; };
struct MciSave { WORD_PTR callback; void *name; };
struct MciSetAudio { WORD_PTR callback; DWORD item, value; };
#pragma pack(pop)
MBI_STRUCTURE(MciOpen, "pack=1 callback:size id:u32 type:ptr name:ptr alias:ptr")
MBI_STRUCTURE(MciPlay, "pack=1 callback:size from:u32 to:u32")
MBI_STRUCTURE(MciSeek, "pack=1 callback:size to:u32")
MBI_STRUCTURE(MciStatus, "pack=1 callback:size value:size item:u32 track:u32")
MBI_STRUCTURE(MciCaps, "pack=1 callback:size value:u32 item:u32")
MBI_STRUCTURE(MciSet, "pack=1 callback:size format:u32 audio:u32")
MBI_STRUCTURE(MciWaveSet, "pack=1 callback:size format:u32 audio:u32 input:u32 output:u32 tag:u16 reserved2:u16 channels:u16 reserved3:u16 rate:u32 bytes:u32 block:u16 reserved4:u16 bits:u16 reserved5:u16")
MBI_STRUCTURE(MciSequencerSet, "pack=1 callback:size format:u32 audio:u32 tempo:u32 port:u32 slave:u32 master:u32 offset:u32")
MBI_STRUCTURE(MciInfo, "pack=1 callback:size to:ptr room:u32")
MBI_STRUCTURE(MciSystem, "pack=1 callback:size to:ptr room:u32 number:u32 type:u32")
MBI_STRUCTURE(MciSave, "pack=1 callback:size name:ptr")
MBI_STRUCTURE(MciSetAudio, "pack=1 callback:size item:u32 value:u32")
std::vector<mbi_structure> mci_structures() {
    return { mbi::structure<MciOpen>, mbi::structure<MciPlay>, mbi::structure<MciSeek>, mbi::structure<MciStatus>, mbi::structure<MciCaps>, mbi::structure<MciSet>, mbi::structure<MciWaveSet>, mbi::structure<MciSequencerSet>, mbi::structure<MciInfo>,
        mbi::structure<MciSystem>, mbi::structure<MciSave>, mbi::structure<MciSetAudio> };
}

namespace {

using audio::Sample;
constexpr DWORD ERR_DEVICE = 257, ERR_KEYWORD = 259, ERR_COMMAND = 261, ERR_HARDWARE = 262, ERR_NAME = 263, ERR_EMPTY = 267, ERR_OVERFLOW = 268, ERR_INTEGER = 270, ERR_MISSING = 273, ERR_UNSUPPORTED = 274, ERR_FILE_NOT_FOUND = 275,
    ERR_NOT_READY = 276, ERR_ALL = 279, ERR_RANGE = 282, ERR_NOT_SAVED = 286, ERR_DUPLICATE_ALIAS = 289, ERR_MUST_SHARE = 291, ERR_TIME_FORMAT = 293, ERR_QUOTE = 294, ERR_INVALID_FILE = 296, ERR_NEW_ALIAS = 299, ERR_NOTIFY_AUTO = 300,
    ERR_NO_FILE = 301, ERR_FILE_NAME = 304, ERR_INPUT = 328;
constexpr UINT OPEN = 0x803, CLOSE = 0x804, PLAY = 0x806, SEEK = 0x807, STOP = 0x808, PAUSE = 0x809, INFO = 0x80A, CAPS = 0x80B, SET = 0x80D, RECORD = 0x80F, SYSINFO = 0x810, SAVE = 0x813, STATUS = 0x814, CUE = 0x830, LOAD = 0x850, RESUME = 0x855,
    DELETE = 0x856, SETAUDIO = 0x873;
constexpr DWORD NOTIFY = 1, WAIT = 2, FROM = 4, TO = 8, TRACK = 0x10, ALL = 0xFFFFFFFF;
constexpr DWORD MODE_STOP = 525, MODE_PLAY = 526, MODE_RECORD = 527, MODE_PAUSE = 529, MODE_OPEN = 530;
constexpr DWORD SUCCESSFUL = 1, SUPERSEDED = 2, ABORTED = 4;
constexpr DWORD MS = 0, HMS = 1, MSF = 2, SMPTE_24 = 4, SMPTE_25 = 5, SMPTE_30 = 6, SMPTE_30_DROP = 7, BYTES = 8, SAMPLES = 9, TMSF = 10, SONG = 0x4001;
enum class Kind : uint8_t { wave, song, movie, disc };
struct Type { const char *name; Kind kind; };
constexpr Type types[] = { { "waveaudio", Kind::wave }, { "mpegvideo", Kind::movie }, { "sequencer", Kind::song }, { "cdaudio", Kind::disc }, { "avivideo", Kind::movie }, { "mpegvideo2", Kind::movie } };
constexpr size_t listed = 4;            // that sysinfo tells of
DWORD number_of(Kind k) { return k == Kind::wave ? 522 : k == Kind::song ? 523 : k == Kind::movie ? 520 : 516; }

// What comes from an input, until it goes into the device's sound.
struct Recorder {
    std::unique_ptr<audio::Stream> in;
    std::mutex lock;
    std::vector<uint8_t> bytes;
    uint32_t frame = 1;
    uint64_t at = 0, most = UINT64_MAX;     // frames
    bool insert = true, over = false, held = false;
    float level = 0;
    std::function<void()> ended;
    ~Recorder() { in.reset(); }
    void turn() {
        std::function<void()> tell;
        {
            std::lock_guard g(lock);
            level = std::max(in->peak(0), level * 0.8f);
            std::vector<uint8_t> part(size_t{4096} * frame);
            while (!over && !held) {
                uint64_t left = most - bytes.size() / frame;
                uint32_t k = in->read(part.data(), static_cast<uint32_t>(std::min<uint64_t>(left, 4096)));
                bytes.insert(bytes.end(), part.begin(), part.begin() + static_cast<ptrdiff_t>(size_t{k} * frame));
                if (k == left || bytes.size() > size_t{1} << 30) { over = true; tell = std::move(ended); ended = nullptr; }
                if (k < 4096) break;
            }
        }
        if (tell) tell();
    }
    uint64_t frames() { std::lock_guard g(lock); return bytes.size() / frame; }
};

struct Device {
    UINT id = 0;
    std::string alias, file;
    Type type = types[0];
    std::shared_ptr<Clip> clip;         // all but a song's
    std::shared_ptr<Playing> sound;
    std::unique_ptr<Recorder> recorder;
    DWORD format = MS;
    bool shared = false, automatic = false, muted = false;
    DWORD volume = 1000;
    UINT input = ALL;
    std::atomic<HWND> notify{0};        // who waits for the end
    bool is(Kind k) const { return type.kind == k; }
};
struct All { std::mutex lock; std::map<UINT, std::shared_ptr<Device>> list; UINT number = 0; std::map<UINT, std::pair<uint64_t, DWORD>> yields; };
All &all() { static auto *a = new All; return *a; }
using Ref = std::shared_ptr<Device>;
std::string lower(std::string s) { for (auto &c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c))); return s; }
Ref by_id(UINT id) { auto &a = all(); std::lock_guard g(a.lock); auto i = a.list.find(id); return i == a.list.end() ? nullptr : i->second; }
Ref by_name(const std::string &name) { auto &a = all(); std::lock_guard g(a.lock); for (auto &[id, d] : a.list) if (lower(d->alias) == lower(name)) return d; return nullptr; }

void tell(Device &d, DWORD how) { HWND w = d.notify.exchange(0); if (w) post(w, 0x3B9, how, d.id); }      // MM_MCINOTIFY

// Times: units of 100 ns inside, the device's time format outside. Those with parts have them in bytes, the first lowest.
DWORD packed(uint64_t a, uint64_t b, uint64_t c, uint64_t e = 0) { return static_cast<DWORD>((a & 255) | (b & 255) << 8 | (c & 255) << 16 | (e & 255) << 24); }
uint32_t parts_a_second(DWORD format) { return format == MSF || format == TMSF ? 75 : format == SMPTE_24 ? 24 : format == SMPTE_25 ? 25 : 30; }
uint64_t frames_of(const Device &d, uint64_t t) { return d.clip ? (t * d.clip->format.rate + 5000000) / 10000000 : 0; }
uint64_t time_of(const Device &d, uint64_t frames) { return d.clip ? (frames * 10000000 + d.clip->format.rate / 2) / d.clip->format.rate : 0; }
DWORD outside(const Device &d, uint64_t t) {
    uint64_t s = t / 10000000;
    switch (d.format) {
        case BYTES: return static_cast<DWORD>(frames_of(d, t) * d.clip->format.frame());
        case SAMPLES: return static_cast<DWORD>(frames_of(d, t));
        case SONG: return static_cast<DWORD>(d.sound->beat(t) * 4 + 0.001);
        case HMS: return packed(s / 3600, s / 60 % 60, s % 60);
        case MSF: return packed(s / 60, s % 60, t % 10000000 * 75 / 10000000);
        case TMSF: return packed(1, s / 60, s % 60, t % 10000000 * 75 / 10000000);
        case SMPTE_24: case SMPTE_25: case SMPTE_30: case SMPTE_30_DROP: return packed(s / 3600, s / 60 % 60, s % 60, t % 10000000 * parts_a_second(d.format) / 10000000);
        default: return static_cast<DWORD>((t + PER_MS / 2) / PER_MS);
    }
}
uint64_t inside(const Device &d, DWORD v) {
    uint64_t a = v & 255, b = v >> 8 & 255, c = v >> 16 & 255, e = v >> 24, second = 10000000;
    switch (d.format) {
        case BYTES: return time_of(d, v / d.clip->format.frame());
        case SAMPLES: return time_of(d, v);
        case SONG: return d.sound->time_of(v / 4.0);
        case HMS: return (a * 3600 + b * 60 + c) * second;
        case MSF: return (a * 60 + b) * second + (c * second + 74) / 75;
        case TMSF: return (b * 60 + c) * second + (e * second + 74) / 75;
        case SMPTE_24: case SMPTE_25: case SMPTE_30: case SMPTE_30_DROP: { uint32_t f = parts_a_second(d.format); return (a * 3600 + b * 60 + c) * second + (e * second + f - 1) / f; }
        default: return v * PER_MS;
    }
}
// Whether a place is after the end, which only times without parts tell by their numbers.
bool beyond(const Device &d, DWORD v, uint64_t end) { bool parts = (d.format >= HMS && d.format <= SMPTE_30_DROP) || d.format == TMSF; return parts ? inside(d, v) > end : v > outside(d, end); }
// Which formats a device has.
bool has_format(const Device &d, DWORD f) {
    switch (d.type.kind) {
        case Kind::wave: return f == MS || f == BYTES || f == SAMPLES;
        case Kind::song: return f == MS || (f >= SMPTE_24 && f <= SMPTE_30_DROP) || (f == SONG && d.sound && d.sound->in_beats());
        case Kind::disc: return f == MS || f == MSF || f == TMSF;
        default: return f == MS;
    }
}
struct FormatName { DWORD format; const char *name; };
constexpr FormatName format_names[] = { { MS, "milliseconds" }, { HMS, "hms" }, { MSF, "msf" }, { SMPTE_24, "smpte 24" }, { SMPTE_25, "smpte 25" }, { SMPTE_30_DROP, "smpte 30 drop" }, { SMPTE_30, "smpte 30" }, { BYTES, "bytes" }, { SAMPLES, "samples" }, { TMSF, "tmsf" }, { SONG, "song pointer" } };
std::string in_words(const Device &d, DWORD v) {
    if (d.format == MS || d.format == BYTES || d.format == SAMPLES || d.format == SONG) return std::to_string(v);
    char b[32];
    if (d.format == HMS || d.format == MSF) snprintf(b, sizeof b, "%02u:%02u:%02u", v & 255, v >> 8 & 255, v >> 16 & 255);
    else snprintf(b, sizeof b, "%02u:%02u:%02u:%02u", v & 255, v >> 8 & 255, v >> 16 & 255, v >> 24);
    return b;
}

void set_volume(Device &d) { if (d.sound) d.sound->volume(d.muted ? 0 : static_cast<float>(d.volume) / 1000); }
// A player for the sound as it is now, at a place in it.
bool renew(Device &d, uint64_t frame) {
    d.sound.reset();
    if (!d.clip->bytes.empty() && !(d.sound = play_clip(d.clip))) return false;
    set_volume(d);
    if (d.sound) { uint64_t t = time_of(d, frame); d.sound->play(t, t, false, nullptr); d.sound->stop(); }
    return true;
}
// Ends a recording: what came becomes part of the sound.
void keep(Device &d) {
    if (!d.recorder) return;
    auto r = std::move(d.recorder);
    r->in->stop();
    r->turn();
    r->in.reset();
    auto c = std::make_shared<Clip>(*d.clip);
    size_t at = std::min<size_t>(r->at * r->frame, c->bytes.size());
    auto place = c->bytes.begin() + static_cast<ptrdiff_t>(at);
    if (!r->insert) place = c->bytes.erase(place, place + static_cast<ptrdiff_t>(std::min(r->bytes.size(), c->bytes.size() - at)));
    c->bytes.insert(place, r->bytes.begin(), r->bytes.end());
    d.clip = c;
    renew(d, r->at + r->bytes.size() / r->frame);
}
// Before each command: a recording that came to its end by itself is kept.
void settle(Device &d) { bool over = false; if (d.recorder) { std::lock_guard g(d.recorder->lock); over = d.recorder->over; } if (over) keep(d); }

uint64_t length(Device &d) {
    if (d.recorder) { uint64_t n = d.clip->frames(), k = d.recorder->frames(); return time_of(d, d.recorder->insert ? n + k : std::max(n, d.recorder->at + k)); }
    return d.sound ? d.sound->length() : 0;
}
uint64_t position(Device &d) { return d.recorder ? time_of(d, d.recorder->at + d.recorder->frames()) : d.sound ? d.sound->position() : 0; }
bool ready(const Device &d) { return d.sound || d.is(Kind::wave); }

DWORD open(const std::string &file, std::string name, const std::string &alias, bool shared, bool fresh, Ref &out) {
    name = lower(name);
    if (!alias.empty() && by_name(alias)) return ERR_DUPLICATE_ALIAS;
    std::string end = lower(file.substr(std::min(file.rfind('.'), file.size())));
    if (name.empty()) name = end == ".mid" || end == ".midi" || end == ".rmi" ? "sequencer" : end == ".wav" ? "waveaudio" : end == ".cda" ? "cdaudio" : "mpegvideo";
    auto t = std::find_if(std::begin(types), std::end(types), [&](auto &k) { return name == k.name; });
    if (t == std::end(types)) return ERR_NAME;
    auto d = std::make_shared<Device>();
    d->type = *t;
    d->shared = shared;
    if (d->is(Kind::disc)) {
        // The one drive. A name is its letter, or a track's.
        d->format = MSF;
        auto &a = all();
        std::lock_guard g(a.lock);
        for (auto &[i, o] : a.list) if (o->is(Kind::disc) && !(shared && o->shared)) return ERR_MUST_SHARE;
    } else if (!file.empty()) {
        std::string path = mac_path(file);
        if (path.empty() || access(path.c_str(), F_OK)) return ERR_FILE_NOT_FOUND;
        if (d->is(Kind::song)) d->sound = play_midi(path);
        else { auto c = std::make_shared<Clip>(); if (clip_from_file(path, *c)) { d->clip = c; d->sound = play_clip(c); } }
        if (!d->sound) return ERR_INVALID_FILE;
    } else if (d->is(Kind::wave)) {
        // What a new sound has until `set`: 8 bits, mono, 11025 Hz.
        d->clip = std::make_shared<Clip>(Clip{ { Sample::u8, 1, 11025, audio::default_mask(1) }, {} });
    } else if (fresh) return ERR_UNSUPPORTED;
    d->file = file;
    d->alias = alias.empty() ? file.empty() ? name : file : alias;
    auto &a = all();
    std::lock_guard g(a.lock);
    d->id = ++a.number;
    a.list[d->id] = d;
    out = d;
    return 0;
}
DWORD close(const Ref &d) {
    if (d->recorder) keep(*d);
    if (d->sound) d->sound->stop();
    tell(*d, ABORTED);
    auto &a = all();
    std::lock_guard g(a.lock);
    a.list.erase(d->id);
    a.yields.erase(d->id);
    return 0;
}
struct Over { std::mutex lock; std::condition_variable c; bool yes = false; void set() { std::lock_guard g(lock); yes = true; c.notify_all(); } };
// Waits for the end, for another thread's `stop`, or until the program's yield function says no.
void wait_for(const Ref &d, Over &over) {
    for (;;) {
        { std::unique_lock h(over.lock); if (over.c.wait_for(h, std::chrono::milliseconds(20), [&] { return over.yes; })) return; }
        if (!by_id(d->id) || (!d->recorder && !(d->sound && (d->sound->running() || d->sound->paused())))) return;
        std::pair<uint64_t, DWORD> y = {};
        { auto &a = all(); std::lock_guard g(a.lock); if (auto i = a.yields.find(d->id); i != a.yields.end()) y = i->second; }
        uint64_t v[] = { d->id, y.second };
        if (y.first && static_cast<uint32_t>(host->call_program(y.first, "III", v))) return;
    }
}
DWORD play(const Ref &d, std::optional<DWORD> from, std::optional<DWORD> to, bool loop, bool wait, HWND notify) {
    if (d->is(Kind::disc)) return ERR_HARDWARE;
    if (d->recorder) keep(*d);
    if (!d->sound) return d->is(Kind::wave) && !from && !to ? 0 : ERR_NOT_READY;
    uint64_t length = d->sound->length(), end = length, at = d->sound->position();
    if ((from && beyond(*d, *from, length)) || (to && beyond(*d, *to, length)) || (from && to && inside(*d, *from) > inside(*d, *to))) return ERR_RANGE;
    tell(*d, ABORTED);
    if (from) at = inside(*d, *from); else if (at >= length && !d->is(Kind::wave)) at = 0;
    if (to) end = std::min(inside(*d, *to), length);
    auto over = std::make_shared<Over>();
    d->notify = notify;
    d->sound->play(at, end, loop, [weak = std::weak_ptr<Device>(d), over] {
        if (auto k = weak.lock()) {
            tell(*k, SUCCESSFUL);
            // A device that `play` opened closes itself, but not on the thread that its sound comes from.
            if (k->automatic) std::thread([k] { close(k); }).detach();
        }
        over->set();
    });
    if (wait) wait_for(d, *over);
    return 0;
}
DWORD stop(Device &d) { if (d.recorder) keep(d); if (d.sound) d.sound->stop(); tell(d, ABORTED); return 0; }
DWORD pause(Device &d, bool on) {
    if (d.is(Kind::disc)) return ERR_HARDWARE;
    if (d.recorder) { std::lock_guard g(d.recorder->lock); d.recorder->held = on; if (on) d.recorder->in->stop(); else { d.recorder->in->reset(); d.recorder->in->start(); } }
    else if (d.sound) d.sound->pause(on);
    return 0;
}
DWORD seek(Device &d, std::optional<DWORD> to, bool end) {
    if (d.is(Kind::disc)) return ERR_HARDWARE;
    if (d.recorder) keep(d);
    if (!d.sound) return ready(d) && !to.value_or(0) ? 0 : ERR_NOT_READY;
    uint64_t length = d.sound->length();
    if (to && beyond(d, *to, length)) return ERR_RANGE;
    uint64_t t = end ? length : to ? std::min(inside(d, *to), length) : 0;
    tell(d, ABORTED);
    d.sound->play(t, t, false, nullptr);
    d.sound->stop();
    return 0;
}
DWORD record(const Ref &d, std::optional<DWORD> from, std::optional<DWORD> to, bool overwrite, bool wait, HWND notify) {
    if (!d->is(Kind::wave)) return ERR_UNSUPPORTED;
    stop(*d);
    auto &f = d->clip->format;
    uint64_t length = d->clip->frames(), at = std::min(from ? frames_of(*d, inside(*d, *from)) : d->sound ? frames_of(*d, d->sound->position()) : 0, length);
    if (from && *from > outside(*d, time_of(*d, length))) return ERR_RANGE;
    uint64_t end = to ? frames_of(*d, inside(*d, *to)) : UINT64_MAX;
    if (end <= at) return end == at ? 0 : ERR_RANGE;
    audio::Device in;
    auto inputs = audio::devices(true);
    if (d->input != ALL && d->input < inputs.size()) in = inputs[d->input];
    else if (!audio::default_device(true, in)) return ERR_INPUT;
    auto r = std::make_unique<Recorder>();
    r->in = audio::open(in, f, std::max(f.rate / 2, 256u), 0);
    if (!r->in) return ERR_INPUT;
    r->frame = f.frame();
    r->at = at;
    r->most = to ? end - at : UINT64_MAX;
    r->insert = !overwrite;
    auto over = std::make_shared<Over>();
    r->ended = [weak = std::weak_ptr<Device>(d), over] { if (auto k = weak.lock()) tell(*k, SUCCESSFUL); over->set(); };
    d->notify = notify;
    r->in->on_turn([p = r.get()] { p->turn(); });
    d->recorder = std::move(r);
    d->recorder->in->start();
    if (wait) { wait_for(d, *over); settle(*d); }
    return 0;
}
// Writes a WAV file: first beside its place, so that a failure leaves an older one whole.
DWORD save(Device &d, std::string name) {
    if (!d.is(Kind::wave)) return ERR_UNSUPPORTED;
    if (d.recorder) keep(d);
    if (name.empty()) name = d.file;
    if (name.empty()) return ERR_FILE_NAME;
    std::string path = mac_path(name), part = path + ".part";
    FILE *f = path.empty() ? nullptr : fopen(part.c_str(), "wb");
    if (!f) return ERR_NOT_SAVED;
    auto &c = *d.clip;
    auto put = [&](const void *p, size_t n) { return fwrite(p, 1, n, f) == n; };
    auto w = audio::write(c.format);
    bool simple = c.format.channels <= 2 && c.format.sample != Sample::f32;
    DWORD head = simple ? 16 : sizeof w, data = static_cast<DWORD>(c.bytes.size()), riff = 4 + 8 + head + 8 + data + (data & 1);
    if (simple) w.Format.wFormatTag = WAVE_FORMAT_PCM;
    bool good = put("RIFF", 4) && put(&riff, 4) && put("WAVEfmt ", 8) && put(&head, 4) && put(&w, head) && put("data", 4) && put(&data, 4) && put(c.bytes.data(), data) && (!(data & 1) || put("", 1));
    good = !fclose(f) && good && !rename(part.c_str(), path.c_str());
    if (!good) { unlink(part.c_str()); return ERR_NOT_SAVED; }
    d.file = name;
    return 0;
}
DWORD erase(Device &d, std::optional<DWORD> from, std::optional<DWORD> to) {
    if (!d.is(Kind::wave)) return ERR_UNSUPPORTED;
    uint64_t place = d.recorder ? 0 : position(d);
    stop(d);
    uint64_t length = d.clip->frames(), a = from ? frames_of(d, inside(d, *from)) : frames_of(d, place), b = to ? frames_of(d, inside(d, *to)) : length;
    if (a > length || b > length || a > b) return ERR_RANGE;
    auto c = std::make_shared<Clip>(*d.clip);
    size_t n = c->format.frame();
    c->bytes.erase(c->bytes.begin() + static_cast<ptrdiff_t>(a * n), c->bytes.begin() + static_cast<ptrdiff_t>(b * n));
    d.clip = c;
    return renew(d, a) ? 0 : ERR_HARDWARE;
}
// A new sound's format. One that has something in it keeps its own.
DWORD set_wave(Device &d, std::optional<DWORD> channels, std::optional<DWORD> rate, std::optional<DWORD> bits) {
    if (!d.is(Kind::wave)) return ERR_UNSUPPORTED;
    auto f = d.clip->format;
    if (channels) f.channels = *channels;
    if (rate) f.rate = *rate;
    if (bits) f.sample = *bits == 8 ? Sample::u8 : *bits == 16 ? Sample::s16 : *bits == 24 ? Sample::s24 : *bits == 32 ? Sample::s32 : Sample::none;
    f.mask = audio::default_mask(f.channels);
    if (f.sample == Sample::none || f.channels < 1 || f.channels > 8 || f.rate < 1000 || f.rate > 384000) return ERR_RANGE;
    if (f == d.clip->format) return 0;
    if (d.recorder || !d.clip->bytes.empty()) return ERR_UNSUPPORTED;
    d.clip = std::make_shared<Clip>(Clip{ f, {} });
    return 0;
}
DWORD set_format(Device &d, DWORD f) { if (!has_format(d, f)) return ERR_TIME_FORMAT; d.format = f; return 0; }
DWORD set_tempo(Device &d, DWORD t) { if (!d.is(Kind::song) || !d.sound || !d.sound->in_beats()) return ERR_UNSUPPORTED; if (!t || t > 1000) return ERR_RANGE; d.sound->tempo(t); return 0; }
DWORD set_audio(Device &d, DWORD side, bool on) { if (side) return ERR_UNSUPPORTED; d.muted = !on; set_volume(d); return 0; }

DWORD mode(Device &d) {
    if (d.is(Kind::disc)) return MODE_OPEN;
    if (d.recorder) return d.recorder->held ? MODE_PAUSE : MODE_RECORD;
    return !d.sound ? MODE_STOP : d.sound->running() ? MODE_PLAY : d.sound->paused() ? MODE_PAUSE : MODE_STOP;
}
DWORD status(Device &d, DWORD item, std::optional<DWORD> track, bool start, uint64_t &out) {
    // A drive without a disc knows its mode and its time format, and that there is nothing in it.
    if (d.is(Kind::disc)) switch (item) {
        case 4: out = MODE_OPEN; return 0;
        case 5: case 7: out = 0; return 0;
        case 6: out = d.format; return 0;
        case 1: case 2: case 3: case 8: case 0x4001: return ERR_HARDWARE;
        default: return ERR_UNSUPPORTED;
    }
    switch (item) {
        case 1: if (track && *track != 1) return ERR_RANGE; out = outside(d, length(d)); return 0;
        case 2: if (track && *track != 1) return ERR_RANGE; out = outside(d, track || start ? 0 : position(d)); return 0;
        case 3: case 8: out = 1; return 0;                                  // tracks, the current track
        case 4: out = mode(d); return 0;
        case 5: case 7: out = ready(d); return 0;                           // media present, ready
        case 6: out = d.format; return 0;
        default: break;
    }
    if (d.is(Kind::wave)) {
        auto &f = d.clip->format;
        switch (item) {
            case 0x4001: out = f.sample == Sample::f32 ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM; return 0;
            case 0x4002: out = f.channels; return 0;
            case 0x4003: out = f.rate; return 0;
            case 0x4004: out = f.rate * f.frame(); return 0;
            case 0x4005: out = f.frame(); return 0;
            case 0x4006: out = f.bytes() * 8; return 0;
            case 0x4007: { float l = 0; if (d.recorder) { std::lock_guard g(d.recorder->lock); l = d.recorder->level; } out = static_cast<uint64_t>(std::clamp(l, 0.0f, 1.0f) * (f.sample == Sample::u8 ? 127 : 32767)); return 0; }
            case 0x400000: if (d.input == ALL) return 325; out = d.input; return 0;     // MCIERR_WAVE_INPUTUNSPECIFIED
            case 0x800000: return 324;                                      // MCIERR_WAVE_OUTPUTUNSPECIFIED
            default: return ERR_UNSUPPORTED;
        }
    }
    if (d.is(Kind::song)) switch (item) {
        case 0x4002: out = d.sound ? static_cast<uint64_t>(std::lround(d.sound->tempo())) : 0; return 0;
        case 0x4003: out = 65535; return 0;                                 // the port: the mapper's
        case 0x4007: out = 0x4002; return 0;                                // slave to the file
        case 0x4008: out = 65533; return 0;                                 // and nobody's master
        case 0x4009: out = 0; return 0;
        case 0x400A: out = d.sound && !d.sound->in_beats() ? 1219 : 1216; return 0;     // SMPTE's 30, or parts of a quarter note
        default: return ERR_UNSUPPORTED;
    }
    if (item == 0x4019) { out = d.volume; return 0; }                       // MCI_DGV_STATUS_VOLUME
    return ERR_UNSUPPORTED;
}
bool capable(const Device &d, DWORD item) {
    switch (item) {
        case 1: case 9: return d.is(Kind::wave);                            // record, save
        case 2: case 8: return true;                                        // audio, play
        case 5: return !d.is(Kind::disc);                                   // files
        case 6: return !d.is(Kind::disc);                                   // compound
        case 7: return d.is(Kind::disc);                                    // eject
        default: return false;                                              // video among them, which isn't shown
    }
}
DWORD capability(const Device &d, DWORD item, uint64_t &out) {
    if (item == 4) out = number_of(d.type.kind);
    else if (item >= 1 && item <= 9) out = capable(d, item);
    else if (d.is(Kind::wave) && item == 0x4001) out = audio::devices(true).size();
    else if (d.is(Kind::wave) && item == 0x4002) out = audio::devices(false).size();
    else if (d.is(Kind::song) && item >= 0x4001 && item <= 0x4003) out = item == 0x4003 ? 1 : 16;       // tracks and channels, ports
    else return ERR_UNSUPPORTED;
    return 0;
}
DWORD info(const Device &d, DWORD what, std::string &out) {
    if (what & 0x100) out = std::string("Mast MCI ") + d.type.name;
    else if (what & 0x200 && !d.is(Kind::disc)) out = d.file;
    else if (what & 0xC00 && d.is(Kind::disc)) return ERR_HARDWARE;         // a disc's own numbers
    else if (what & 0x3000 && d.is(Kind::song)) out = "";
    else return what ? ERR_UNSUPPORTED : ERR_MISSING;
    return 0;
}
// How many devices of a type there are, or are open, and what each is called.
std::vector<std::string> system_names(const std::string &type, bool opened) {
    std::vector<std::string> v;
    if (!opened) { for (size_t i = 0; i < listed; i++) if (type == "all" || type == types[i].name) v.emplace_back(types[i].name); return v; }
    auto &a = all();
    std::lock_guard g(a.lock);
    for (auto &[i, d] : a.list) if (type == "all" || type == d->type.name) v.push_back(d->alias);
    return v;
}
void succeed(Device &d, HWND notify) { if (notify) { tell(d, SUPERSEDED); post(notify, 0x3B9, SUCCESSFUL, d.id); } }

// The messages.
const char *type_name(DWORD n) { for (auto &t : types) if (number_of(t.kind) == (n & 0xFFFF)) return t.name; return ""; }
template <class Text> DWORD command(UINT id, UINT message, uintptr_t flags64, uintptr_t parameters) {
    auto flags = static_cast<DWORD>(flags64);
    auto *p = reinterpret_cast<void *>(parameters);
    HWND notify = 0;
    if (flags & NOTIFY && p) memcpy(&notify, p, host->narrow ? 4 : 8);
    auto text = [](const void *t) { return text_of(static_cast<const Text *>(t)); };
    if (message == OPEN) {
        Given<MciOpen> o(p);
        if (!o) return 297;                                                 // MCIERR_NULL_PARAMETER_BLOCK
        Ref d;
        std::string type = !(flags & 0x2000) ? "" : flags & 0x1000 ? type_name(static_cast<DWORD>(reinterpret_cast<uintptr_t>(o->type))) : text(o->type);
        if (flags & 0x2000 && type.empty()) return ERR_NAME;
        std::string file = flags & 0x200 && !(flags & 0x800) ? text(o->name) : "";
        if (DWORD r = open(file, type, flags & 0x400 ? text(o->alias) : "", (flags & 0x100) != 0, flags & 0x200 && file.empty(), d)) return r;
        o->id = d->id;
        o.give();
        succeed(*d, notify);
        return 0;
    }
    if (message == SYSINFO) {
        Given<MciSystem> s(p);
        if (!s) return 297;
        if (!s->to) return ERR_MISSING;
        auto names = system_names(id == ALL || !s->type ? "all" : type_name(s->type), (flags & 0x200) != 0);
        if (flags & 0x100) { auto n = static_cast<DWORD>(names.size()); if (s->room < 4) return ERR_OVERFLOW; memcpy(s->to, &n, 4); return 0; }
        if (!(flags & 0xC00)) return ERR_MISSING;
        DWORD n = std::max(s->number, 1u);
        if (n > names.size()) return ERR_RANGE;
        put_text(static_cast<Text *>(s->to), s->room, names[n - 1]);
        return names[n - 1].size() >= s->room ? ERR_OVERFLOW : 0;
    }
    if (id == ALL) {
        if (message != CLOSE && message != STOP && message != PAUSE && message != RESUME) return ERR_ALL;
        std::vector<Ref> v;
        { auto &a = all(); std::lock_guard g(a.lock); for (auto &[i, d] : a.list) v.push_back(d); }
        for (auto &d : v) if (message == CLOSE) close(d); else if (message == STOP) stop(*d); else pause(*d, message == PAUSE);
        return 0;
    }
    auto d = by_id(id);
    if (!d) return ERR_DEVICE;
    settle(*d);
    DWORD r = 0;
    auto from_to = [&](auto &k) { return std::pair(flags & FROM && k ? std::optional(k->from) : std::nullopt, flags & TO && k ? std::optional(k->to) : std::nullopt); };
    switch (message) {
        case CLOSE: return close(d);
        case PLAY: { Given<MciPlay> k(p); auto [a, b] = from_to(k); return play(d, a, b, (flags & 0x10000) != 0, (flags & WAIT) != 0, notify); }
        case RECORD: { Given<MciPlay> k(p); auto [a, b] = from_to(k); return record(d, a, b, (flags & 0x200) != 0, (flags & WAIT) != 0, notify); }
        case DELETE: { Given<MciPlay> k(p); auto [a, b] = from_to(k); r = erase(*d, a, b); break; }
        case STOP: r = stop(*d); break;
        case PAUSE: r = pause(*d, true); break;
        case RESUME: r = pause(*d, false); break;
        case CUE: if (!d->is(Kind::wave)) r = ERR_UNSUPPORTED; break;
        case LOAD: r = ERR_UNSUPPORTED; break;
        case SAVE: { Given<MciSave> s(p); r = save(*d, flags & 0x100 && s ? text(s->name) : ""); break; }
        case SEEK: {
            if (!(flags & (TO | 0x300))) return ERR_MISSING;
            Given<MciSeek> s(p);
            if (flags & TO && !s) return 297;
            r = seek(*d, flags & TO ? std::optional(s->to) : std::nullopt, (flags & 0x200) != 0);
            break;
        }
        case STATUS: {
            Given<MciStatus> s(p);
            if (!s) return 297;
            if (!(flags & 0x100)) return ERR_MISSING;
            uint64_t v = 0;
            r = status(*d, s->item, flags & TRACK ? std::optional(s->track) : std::nullopt, (flags & 0x200) != 0, v);
            if (!r) { s->value = v; s.give(); }
            break;
        }
        case SET: {
            if (!p) return 297;
            if (flags & 0x300 && !d->is(Kind::disc)) return ERR_UNSUPPORTED;     // the door
            if (flags & 0x400) r = set_format(*d, Given<MciSet>(p)->format);
            if (!r && flags & 0x800) r = set_audio(*d, Given<MciSet>(p)->audio, !(flags & 0x4000));
            if (!r && d->is(Kind::wave)) {
                Given<MciWaveSet> w(flags & 0xCFF0000 ? p : nullptr);
                if (w && flags & 0x10000 && w->tag != WAVE_FORMAT_PCM) return ERR_UNSUPPORTED;
                if (w && flags & 0x260000) r = set_wave(*d, flags & 0x20000 ? std::optional<DWORD>(w->channels) : std::nullopt, flags & 0x40000 ? std::optional(w->rate) : std::nullopt, flags & 0x200000 ? std::optional<DWORD>(w->bits) : std::nullopt);
                if (w && flags & 0x400000) { if (w->input >= audio::devices(true).size()) r = ERR_RANGE; else d->input = w->input; }
                if (flags & 0x4000000) d->input = ALL;
            }
            if (!r && d->is(Kind::song) && flags & 0x10000) r = set_tempo(*d, Given<MciSequencerSet>(p)->tempo);
            break;
        }
        case CAPS: { Given<MciCaps> s(p); if (!s) return 297; uint64_t v = 0; r = capability(*d, s->item, v); if (!r) { s->value = static_cast<DWORD>(v); s.give(); } break; }
        case INFO: {
            Given<MciInfo> i(p);
            std::string s;
            if (!i || !i->to) return 297;
            r = info(*d, flags & 0x3F00, s);
            if (!r) { put_text(static_cast<Text *>(i->to), i->room, s); if (s.size() >= i->room) r = ERR_OVERFLOW; }
            break;
        }
        case SETAUDIO: {
            Given<MciSetAudio> s(p);
            if (!d->is(Kind::movie)) r = ERR_UNSUPPORTED;
            else if (s && flags & 0x800000 && s->item == 0x4002 && flags & 0x1000000) { if (s->value > 1000) return ERR_RANGE; d->volume = s->value; set_volume(*d); }
            else if (flags & 0x6000) r = set_audio(*d, 0, !(flags & 0x4000));
            else r = ERR_UNSUPPORTED;
            break;
        }
        default: return ERR_COMMAND;
    }
    if (!r) succeed(*d, notify);
    return r;
}

// Command strings: a verb, a device, and words.
struct Words {
    std::vector<std::string> w;
    bool open_quote = false;
    explicit Words(const std::string &s) {
        for (size_t i = 0; i < s.size();) {
            if (isspace(static_cast<unsigned char>(s[i]))) { i++; continue; }
            if (s[i] == '"') { size_t e = s.find('"', i + 1); if (e == std::string::npos) { open_quote = true; e = s.size(); } w.push_back(s.substr(i + 1, e - i - 1)); i = e + 1; continue; }
            size_t e = i;
            while (e < s.size() && !isspace(static_cast<unsigned char>(s[e]))) e++;
            w.push_back(s.substr(i, e - i));
            i = e;
        }
    }
    // What comes after the verb and the device.
    bool has(const char *k) const { for (size_t i = 2; i < w.size(); i++) if (lower(w[i]) == k) return true; return false; }
    std::string after(const char *k) const { for (size_t i = 2; i + 1 < w.size(); i++) if (lower(w[i]) == k) return w[i + 1]; return ""; }
    // A number, or up to four with colons between them. `bad` is set if there is something else in its place.
    std::optional<DWORD> number(const char *k, bool &bad) const {
        if (!has(k)) return std::nullopt;
        auto s = after(k);
        DWORD v = 0;
        int part = 0;
        size_t i = 0;
        for (; i < s.size() && isdigit(static_cast<unsigned char>(s[i])) && part < 4; part++) {
            size_t e = i;
            while (e < s.size() && isdigit(static_cast<unsigned char>(s[e]))) e++;
            auto n = static_cast<DWORD>(strtoul(s.substr(i, e - i).c_str(), nullptr, 10));
            v = part || (e < s.size() && s[e] == ':') ? v | (n & 255) << 8 * part : n;
            i = e < s.size() && s[e] == ':' ? e + 1 : e;
        }
        if (s.empty() || i < s.size()) { bad = true; return std::nullopt; }
        return v;
    }
    DWORD what(std::initializer_list<std::pair<const char *, DWORD>> all) const { for (auto &[k, v] : all) if (has(k)) return v; return 0; }
};
DWORD run_set(Device &d, const Words &c) {
    bool bad = false, any = false;
    if (c.has("door")) return d.is(Kind::disc) ? 0 : ERR_UNSUPPORTED;
    if (c.has("audio")) { if (!c.has("on") && !c.has("off")) return ERR_MISSING; return set_audio(d, c.has("left") ? 1 : c.has("right") ? 2 : 0, c.has("on")); }
    if (c.has("format") && c.has("time")) {
        // Up to three words are the format's; what else is set may follow.
        std::string s;
        size_t i = 2;
        while (lower(c.w[i]) != "format") i++;
        for (i++; i < c.w.size(); i++) s += lower(c.w[i]) + " ";
        if (s.empty()) return ERR_MISSING;
        if (s.starts_with("ms ")) s = "milliseconds " + s.substr(3);
        auto f = std::find_if(std::begin(format_names), std::end(format_names), [&](auto &k) { return s.starts_with(std::string(k.name) + " "); });
        if (f == std::end(format_names)) return ERR_TIME_FORMAT;
        if (DWORD r = set_format(d, f->format)) return r;
        any = true;
    }
    if (auto t = c.number("tempo", bad)) return set_tempo(d, *t);
    if (d.is(Kind::wave)) {
        auto channels = c.number("channels", bad), rate = c.number("samplespersec", bad), bits = c.number("bitspersample", bad), input = c.number("input", bad);
        any = any || channels || rate || bits || input || c.has("bytespersec") || c.has("alignment") || c.has("formattag") || c.has("any");
        if (c.has("any")) { d.input = ALL; bad = false; }
        if (bad) return ERR_INTEGER;
        if (auto t = lower(c.after("formattag")); !t.empty() && t != "pcm" && t != "1") return ERR_UNSUPPORTED;
        if (input) { if (*input >= audio::devices(true).size()) return ERR_RANGE; d.input = *input; }
        if (channels || rate || bits) return set_wave(d, channels, rate, bits);
    }
    return bad ? ERR_INTEGER : any ? 0 : ERR_KEYWORD;
}
DWORD run_status(Device &d, const Words &c, std::string &answer) {
    bool bad = false, start = c.has("start");
    auto track = c.number("track", bad);
    DWORD item = c.has("current") ? 8 : c.has("time") ? 6 : c.what({ { "length", 1 }, { "position", 2 }, { "tracks", 3 }, { "mode", 4 }, { "present", 5 }, { "ready", 7 }, { "volume", 0x4019 } });
    if (!item && d.is(Kind::wave)) item = c.what({ { "formattag", 0x4001 }, { "channels", 0x4002 }, { "samplespersec", 0x4003 }, { "bytespersec", 0x4004 }, { "alignment", 0x4005 }, { "bitspersample", 0x4006 }, { "level", 0x4007 }, { "input", 0x400000 }, { "output", 0x800000 } });
    if (!item && d.is(Kind::song)) item = c.what({ { "tempo", 0x4002 }, { "port", 0x4003 }, { "slave", 0x4007 }, { "master", 0x4008 }, { "offset", 0x4009 }, { "division", 0x400A } });
    if (!item && d.is(Kind::disc) && c.has("type")) item = 0x4001;
    if (!item) return c.w.size() < 3 ? ERR_MISSING : ERR_KEYWORD;
    if (bad) return ERR_INTEGER;
    uint64_t v = 0;
    if (DWORD r = status(d, item, track, start, v)) return r;
    if (item == 4) answer = v == MODE_PLAY ? "playing" : v == MODE_PAUSE ? "paused" : v == MODE_RECORD ? "recording" : v == MODE_OPEN ? "open" : "stopped";
    else if (item == 5 || item == 7) answer = v ? "true" : "false";
    else if (item == 6) { for (auto &f : format_names) if (f.format == v) answer = f.name; }
    else if (item == 1 || item == 2) answer = in_words(d, static_cast<DWORD>(v));
    else if (d.is(Kind::wave) && item == 0x4001) answer = v == WAVE_FORMAT_PCM ? "PCM" : std::to_string(v);
    else if (d.is(Kind::song) && item == 0x4003) answer = "mapper";
    else if (d.is(Kind::song) && item == 0x4007) answer = "file";
    else if (d.is(Kind::song) && item == 0x4008) answer = "none";
    else if (d.is(Kind::song) && item == 0x400A) answer = v == 1216 ? "PPQN" : "SMPTE 30 frame";
    else answer = std::to_string(v);
    return 0;
}
DWORD run(const std::string &text, std::string &answer, HWND window) {
    Words c(text);
    if (c.w.empty()) return ERR_EMPTY;
    if (c.open_quote) return ERR_QUOTE;
    std::string verb = lower(c.w[0]);
    if (c.w.size() < 2) return 292;                                         // MCIERR_MISSING_DEVICE_NAME
    std::string name = c.w[1];
    bool wait = c.has("wait"), bad = false;
    HWND notify = c.has("notify") ? window : HWND(0);
    if (verb == "sysinfo") {
        auto names = system_names(lower(name), c.has("open"));
        if (c.has("quantity")) { answer = std::to_string(names.size()); return 0; }
        if (c.has("installname")) { answer = lower(name); return 0; }
        auto n = c.number("name", bad);
        if (bad) return ERR_INTEGER;
        if (!n) return ERR_MISSING;
        if (*n < 1 || *n > names.size()) return ERR_RANGE;
        answer = names[*n - 1];
        return 0;
    }
    if (verb == "open") {
        std::string type = c.after("type"), alias = c.after("alias");
        size_t bang = name.find('!');
        if (bang != std::string::npos) { type = name.substr(0, bang); name = name.substr(bang + 1); }
        if (type.empty() && std::any_of(std::begin(types), std::end(types), [&](auto &t) { return lower(name) == t.name; })) { type = name; name = ""; }
        bool fresh = lower(name) == "new";
        if (fresh) { name = ""; if (alias.empty()) return ERR_NEW_ALIAS; }
        Ref d;
        if (alias.empty() && by_name(name.empty() ? type : name) && !c.has("shareable")) return 265;     // MCIERR_DEVICE_OPEN
        DWORD r = open(name, type, alias, c.has("shareable"), fresh, d);
        if (!r) { answer = std::to_string(d->id); succeed(*d, notify); }
        return r;
    }
    if (lower(name) == "all") { UINT m = verb == "close" ? CLOSE : verb == "stop" ? STOP : verb == "pause" ? PAUSE : verb == "resume" ? RESUME : 0; return m ? command<char>(ALL, m, 0, 0) : ERR_ALL; }
    auto d = by_name(name);
    bool automatic = false;
    if (!d) {
        // A file or a device that isn't open is opened for this one command.
        if (verb != "play" && verb != "status" && verb != "capability" && verb != "info") return ERR_NAME;
        bool device = std::any_of(std::begin(types), std::end(types), [&](auto &t) { return lower(name) == t.name; });
        if (DWORD r = open(device ? "" : name, device ? name : "", "", false, false, d)) return r == ERR_FILE_NOT_FOUND ? ERR_NAME : r;
        automatic = true;
        if (c.has("notify")) { close(d); return ERR_NOTIFY_AUTO; }
    }
    settle(*d);
    auto from = c.number("from", bad), to = verb == "play" || verb == "record" || verb == "delete" ? c.number("to", bad) : std::nullopt;
    if (bad) return ERR_INTEGER;
    DWORD r = 0;
    if (verb == "play") {
        d->automatic = automatic && !wait;
        r = play(d, from, to, c.has("repeat"), wait, notify);
        if (automatic && (wait || r)) close(d);
        return r;
    }
    if (verb == "close") return close(d);
    if (verb == "record") return record(d, from, to, c.has("overwrite"), wait, notify);
    if (verb == "stop") r = stop(*d);
    else if (verb == "pause") r = pause(*d, true);
    else if (verb == "resume") r = pause(*d, false);
    else if (verb == "delete") r = erase(*d, from, to);
    else if (verb == "cue") r = d->is(Kind::wave) ? 0 : ERR_UNSUPPORTED;
    else if (verb == "save") { std::string file = c.w.size() > 2 ? c.w[2] : ""; if (auto k = lower(file); k == "wait" || k == "notify") file = ""; r = save(*d, file); }
    else if (verb == "seek") {
        auto place = lower(c.after("to"));
        if (place.empty()) return ERR_MISSING;
        if (place == "start" || place == "end") r = seek(*d, std::nullopt, place == "end");
        else { auto n = c.number("to", bad); r = bad ? ERR_INTEGER : seek(*d, n, false); }
    }
    else if (verb == "set") r = c.w.size() < 3 ? ERR_MISSING : run_set(*d, c);
    else if (verb == "setaudio") {
        if (!d->is(Kind::movie)) r = ERR_UNSUPPORTED;
        else if (c.has("volume")) { auto v = c.number("to", bad); if (!v) r = bad ? ERR_INTEGER : ERR_MISSING; else if (*v > 1000) r = ERR_RANGE; else { d->volume = *v; set_volume(*d); } }
        else if (c.has("on") || c.has("off")) r = set_audio(*d, c.has("left") ? 1 : c.has("right") ? 2 : 0, c.has("on"));
        else r = ERR_KEYWORD;
    }
    else if (verb == "status") r = run_status(*d, c, answer);
    else if (verb == "capability") {
        DWORD item = c.what({ { "type", 4 }, { "compound", 6 }, { "record", 1 }, { "save", 9 }, { "eject", 7 }, { "play", 8 }, { "audio", 2 }, { "video", 3 }, { "files", 5 } });
        if (!item) item = d->is(Kind::wave) ? c.what({ { "inputs", 0x4001 }, { "outputs", 0x4002 } }) : d->is(Kind::song) ? c.what({ { "tracks", 0x4001 }, { "channels", 0x4002 }, { "ports", 0x4003 } }) : 0;
        uint64_t v = 0;
        // Of digital video devices, whose pictures these would be about.
        if (!item && d->is(Kind::movie) && (c.has("reverse") || c.has("stretch") || c.has("freeze") || c.has("lock") || c.has("palettes") || c.has("test"))) answer = "false";
        else if (!item) r = c.w.size() < 3 ? ERR_MISSING : ERR_KEYWORD;
        else if (item == 4) answer = d->is(Kind::movie) ? "digitalvideo" : d->type.name;
        else { r = capability(*d, item, v); answer = item > 9 ? std::to_string(v) : v ? "true" : "false"; }
    }
    else if (verb == "info") r = c.w.size() < 3 ? ERR_MISSING : info(*d, c.what({ { "product", 0x100 }, { "file", 0x200 }, { "upc", 0x400 }, { "identity", 0x800 }, { "name", 0x1000 }, { "copyright", 0x2000 } }), answer);
    else r = ERR_COMMAND;
    if (r) answer.clear(); else succeed(*d, notify);
    if (automatic) close(d);
    return r;
}
template <class Text> DWORD send(const Text *text, Text *to, UINT room, HWND window) {
    std::string answer;
    if (to && room) to[0] = 0;
    if (!text) return ERR_EMPTY;
    DWORD r = run(text_of(text), answer, window);
    if (to && room) { put_text(to, room, answer); if (answer.size() >= room && !r) r = ERR_OVERFLOW; }
    return r;
}
const char *error_words(DWORD e) {
    switch (e) {
        case 0: return "The specified command was carried out.";
        case ERR_DEVICE: return "Invalid MCI device ID.";
        case ERR_KEYWORD: return "The driver cannot recognize the specified command parameter.";
        case ERR_COMMAND: return "The driver cannot recognize the specified command.";
        case ERR_HARDWARE: return "There is a problem with your media device.";
        case ERR_NAME: return "The specified device is not open or is not recognized by MCI.";
        case 264: return "There is not enough memory for the requested task.";
        case 265: return "The device name is already being used as an alias by this application.";
        case 266: return "The specified device driver could not be loaded.";
        case ERR_EMPTY: return "No command was specified.";
        case ERR_OVERFLOW: return "The output string was too large to fit in the return buffer.";
        case 269: return "The specified command requires a character-string parameter.";
        case ERR_INTEGER: return "The specified integer is invalid for this command.";
        case ERR_MISSING: return "The specified command requires a parameter.";
        case ERR_UNSUPPORTED: return "The MCI device does not support this command.";
        case ERR_FILE_NOT_FOUND: return "Cannot find the specified file.";
        case ERR_NOT_READY: return "The device driver is not ready.";
        case 277: return "A problem occurred in initializing MCI.";
        case ERR_ALL: return "The device name \"all\" cannot be used with this command.";
        case ERR_RANGE: return "The specified parameter is out of range for the specified command.";
        case ERR_NOT_SAVED: return "The file could not be saved.";
        case ERR_DUPLICATE_ALIAS: return "The specified alias is already being used in this application.";
        case ERR_MUST_SHARE: return "The device driver is already in use. To share it, use the shareable parameter with each open command.";
        case 292: return "The specified command requires an alias, file, driver or device name.";
        case ERR_TIME_FORMAT: return "The specified value for the time format is invalid.";
        case ERR_QUOTE: return "A closing double-quotation mark is missing.";
        case ERR_INVALID_FILE: return "The specified file cannot be played on the specified MCI device.";
        case 297: return "A null parameter block was passed to MCI.";
        case ERR_NEW_ALIAS: return "You must specify an alias when using the \"new\" parameter.";
        case ERR_NOTIFY_AUTO: return "The \"notify\" flag cannot be used with auto-opened devices.";
        case ERR_NO_FILE: return "A file name cannot be used with the specified device.";
        case ERR_FILE_NAME: return "The specified command requires a file name.";
        case 324: return "No output device is specified: any that can play the sound is used.";
        case 325: return "No input device is specified: any that can record the sound is used.";
        case ERR_INPUT: return "There is no wave input that can record in the current format.";
        default: return nullptr;
    }
}
template <class Text> BOOL error_string(DWORD e, Text *to, UINT room) { const char *t = error_words(e & 0xFFFF); if (!t || !to || !room) return 0; put_text(to, room, t); return 1; }
template <class Text> UINT device_id(const Text *name) { auto s = text_of(name); if (lower(s) == "all") return ALL; auto d = by_name(s); return d ? d->id : 0; }
HANDLE creator(UINT) { return 0; }
BOOL set_yield(UINT id, uintptr_t proc, DWORD data) {
    if (!by_id(id)) return 0;
    auto &a = all();
    std::lock_guard g(a.lock);
    if (proc) a.yields[id] = { proc, data }; else a.yields.erase(id);
    return 1;
}
uintptr_t get_yield(UINT id, DWORD *data) { auto &a = all(); std::lock_guard g(a.lock); auto i = a.yields.find(id); if (i == a.yields.end()) return 0; if (data) *data = i->second.second; return static_cast<uintptr_t>(i->second.first); }

} // namespace

std::vector<mbi_export> mci_exports() {
    return {
        MBI_EXPORT(mciSendStringA, send<char>), MBI_EXPORT(mciSendStringW, send<WCHAR>), MBI_EXPORT(mciSendCommandA, command<char>), MBI_EXPORT(mciSendCommandW, command<WCHAR>), MBI_EXPORT(mciGetErrorStringA, error_string<char>),
        MBI_EXPORT(mciGetErrorStringW, error_string<WCHAR>), MBI_EXPORT(mciGetDeviceIDA, device_id<char>), MBI_EXPORT(mciGetDeviceIDW, device_id<WCHAR>), MBI_EXPORT(mciGetCreatorTask, creator), MBI_EXPORT(mciSetYieldProc, set_yield),
        MBI_EXPORT(mciGetYieldProc, get_yield),
    };
}
