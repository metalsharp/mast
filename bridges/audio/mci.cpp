// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// MCI: the devices waveaudio, mpegvideo (for its sound) and sequencer, by command strings and by messages. There is
// no recording, no video and no CD drive.

#include "winmm.hpp"
#include <algorithm>
#include <condition_variable>
#include <optional>

// What the messages come with: structures that each begin with the window to notify.
#pragma pack(push, 1)
struct MciOpen { WORD_PTR callback; UINT id; void *type, *name, *alias; };
struct MciPlay { WORD_PTR callback; DWORD from, to; };
struct MciStatus { WORD_PTR callback, value; DWORD item, track; };
struct MciCaps { WORD_PTR callback; DWORD value, item; };
struct MciSet { WORD_PTR callback; DWORD format, audio; };
struct MciInfo { WORD_PTR callback; void *to; DWORD room; };
#pragma pack(pop)
MBI_STRUCTURE(MciOpen, "pack=1 callback:size id:u32 type:ptr name:ptr alias:ptr")
MBI_STRUCTURE(MciPlay, "pack=1 callback:size from:u32 to:u32")
MBI_STRUCTURE(MciStatus, "pack=1 callback:size value:size item:u32 track:u32")
MBI_STRUCTURE(MciCaps, "pack=1 callback:size value:u32 item:u32")
MBI_STRUCTURE(MciSet, "pack=1 callback:size format:u32 audio:u32")
MBI_STRUCTURE(MciInfo, "pack=1 callback:size to:ptr room:u32")
std::vector<mbi_structure> mci_structures() { return { mbi::structure<MciOpen>, mbi::structure<MciPlay>, mbi::structure<MciStatus>, mbi::structure<MciCaps>, mbi::structure<MciSet>, mbi::structure<MciInfo> }; }

namespace {

constexpr DWORD ERR_DEVICE = 257, ERR_KEYWORD = 259, ERR_COMMAND = 261, ERR_HARDWARE = 262, ERR_NAME = 263, ERR_OVERFLOW = 265, ERR_UNSUPPORTED = 274, ERR_FILE_NOT_FOUND = 275, ERR_NOT_READY = 276, ERR_INVALID_FILE = 296,
    ERR_DUPLICATE_ALIAS = 289, ERR_MISSING = 273, ERR_RANGE = 282;
constexpr UINT OPEN = 0x803, CLOSE = 0x804, PLAY = 0x806, SEEK = 0x807, STOP = 0x808, PAUSE = 0x809, INFO = 0x80A, CAPS = 0x80B, SET = 0x80D, STATUS = 0x814, RESUME = 0x855, SETAUDIO = 0x873;
constexpr DWORD NOTIFY = 1, WAIT = 2, FROM = 4, TO = 8, ALL = 0xFFFFFFFF;
constexpr DWORD MODE_STOP = 525, MODE_PLAY = 526, MODE_PAUSE = 529;

struct Device {
    UINT id = 0;
    std::string alias, type, file;
    std::shared_ptr<Playing> sound;
    DWORD format = 0;                   // milliseconds; 8, 9, 10 are bytes and samples of waveaudio
    uint64_t instance = 0;
    HWND notify = 0;                    // who waits for the end
};
struct All { std::mutex lock; std::map<UINT, std::shared_ptr<Device>> list; UINT number = 0; };
All &all() { static auto *a = new All; return *a; }
std::string lower(std::string s) { for (auto &c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c))); return s; }
std::shared_ptr<Device> by_id(UINT id) { auto &a = all(); std::lock_guard g(a.lock); auto i = a.list.find(id); return i == a.list.end() ? nullptr : i->second; }
std::shared_ptr<Device> by_name(const std::string &name) { auto &a = all(); std::lock_guard g(a.lock); for (auto &[id, d] : a.list) if (lower(d->alias) == lower(name)) return d; return nullptr; }

void tell(Device &d, DWORD how) { HWND w = std::exchange(d.notify, 0); if (w) post(w, 0x3B9, how, d.id); }       // MM_MCINOTIFY
DWORD open(const std::string &file, std::string type, const std::string &alias, std::shared_ptr<Device> &out) {
    type = lower(type);
    if (!alias.empty() && by_name(alias)) return ERR_DUPLICATE_ALIAS;
    if (type == "cdaudio" || type == "videodisc" || type == "vcr") return ERR_HARDWARE;
    auto d = std::make_shared<Device>();
    std::string end = lower(file.substr(std::min(file.rfind('.'), file.size())));
    if (type.empty()) type = end == ".mid" || end == ".midi" || end == ".rmi" ? "sequencer" : end == ".wav" ? "waveaudio" : "mpegvideo";
    if (type != "waveaudio" && type != "sequencer" && type != "mpegvideo" && type != "mpegvideo2" && type != "avivideo") return ERR_NAME;
    if (!file.empty()) {
        std::string path = mac_path(file);
        if (path.empty() || access(path.c_str(), F_OK)) return ERR_FILE_NOT_FOUND;
        if (type == "sequencer") d->sound = play_midi(path);
        else { auto c = std::make_shared<Clip>(); if (clip_from_file(path, *c)) d->sound = play_clip(c); }
        if (!d->sound) return ERR_INVALID_FILE;
    }
    d->type = type;
    d->file = file;
    d->alias = alias.empty() ? file.empty() ? type : file : alias;
    auto &a = all();
    std::lock_guard g(a.lock);
    d->id = ++a.number;
    a.list[d->id] = d;
    out = d;
    return 0;
}
DWORD play(const std::shared_ptr<Device> &d, std::optional<DWORD> from, std::optional<DWORD> to, bool loop, bool wait, HWND notify) {
    if (!d->sound) return ERR_NOT_READY;
    tell(*d, 2);                        // superseded
    uint64_t end = d->sound->length();
    if ((from && *from > end) || (to && *to > end)) return ERR_RANGE;
    struct Over { std::mutex lock; std::condition_variable c; bool yes = false; };
    auto over = std::make_shared<Over>();
    uint64_t at = from ? *from : d->sound->position();
    if (!from && at >= end) at = d->type == "waveaudio" ? end : 0;
    d->notify = notify;
    std::weak_ptr<Device> weak = d;
    d->sound->play(at, to ? *to : end, loop, [weak, over] {
        if (auto k = weak.lock()) tell(*k, 1);      // successful
        std::lock_guard g(over->lock);
        over->yes = true;
        over->c.notify_all();
    });
    if (wait) { std::unique_lock h(over->lock); over->c.wait_for(h, std::chrono::milliseconds(end + 5000), [&] { return over->yes; }); }
    return 0;
}
DWORD close(const std::shared_ptr<Device> &d) {
    if (d->sound) d->sound->stop();
    tell(*d, 4);                        // aborted
    auto &a = all();
    std::lock_guard g(a.lock);
    a.list.erase(d->id);
    return 0;
}
DWORD mode(Device &d) { return !d.sound ? MODE_STOP : d.sound->running() ? MODE_PLAY : d.sound->paused() ? MODE_PAUSE : MODE_STOP; }
DWORD status(Device &d, DWORD item, uint64_t &out) {
    switch (item) {
        case 1: out = d.sound ? d.sound->length() : 0; return 0;            // length
        case 2: out = d.sound ? d.sound->position() : 0; return 0;          // position
        case 3: out = 1; return 0;                                          // tracks
        case 4: out = mode(d); return 0;
        case 5: out = 1; return 0;                                          // media present
        case 6: out = d.format; return 0;
        case 7: out = 1; return 0;                                          // ready
        case 8: out = 1; return 0;                                          // the current track
        default: return ERR_UNSUPPORTED;
    }
}
DWORD seek(Device &d, uint64_t to) { if (!d.sound) return ERR_NOT_READY; if (to > d.sound->length()) return ERR_RANGE; d.sound->play(to, to, false, nullptr); d.sound->stop(); return 0; }

// The messages.
template <class Text> std::string type_of(uintptr_t t, DWORD flags) {
    if (!(flags & 0x2000)) return "";                                       // MCI_OPEN_TYPE
    if (!(flags & 0x1000)) return text_of(reinterpret_cast<const Text *>(t));
    static const char *names[] = { "avivideo", "", "", "cdaudio", "", "", "", "", "", "", "sequencer", "waveaudio" };     // from MCI_DEVTYPE_VCR, 513
    size_t i = (t & 0xFFFF) - 513;
    return i < std::size(names) ? names[i] : "";
}
template <class Text> DWORD command(UINT id, UINT message, uintptr_t flags64, uintptr_t parameters) {
    auto flags = static_cast<DWORD>(flags64);
    auto *p = reinterpret_cast<void *>(parameters);
    HWND notify = 0;
    if (flags & NOTIFY && p) memcpy(&notify, p, host->narrow ? 4 : 8);
    if (message == OPEN) {
        Given<MciOpen> o(p);
        if (!o) return ERR_MISSING;
        std::shared_ptr<Device> d;
        DWORD r = open(flags & 0x200 ? text_of(static_cast<const Text *>(o->name)) : "", type_of<Text>(reinterpret_cast<uintptr_t>(o->type), flags), flags & 0x400 ? text_of(static_cast<const Text *>(o->alias)) : "", d);
        if (r) return r;
        o->id = d->id;
        o.give();
        if (notify) post(notify, 0x3B9, 1, d->id);
        return 0;
    }
    if (id == ALL) {
        std::vector<std::shared_ptr<Device>> v;
        { auto &a = all(); std::lock_guard g(a.lock); for (auto &[i, d] : a.list) v.push_back(d); }
        for (auto &d : v) if (message == CLOSE) close(d); else if (message == STOP && d->sound) d->sound->stop();
        return 0;
    }
    auto d = by_id(id);
    if (!d) return ERR_DEVICE;
    DWORD r = 0;
    switch (message) {
        case CLOSE: return close(d);
        case PLAY: {
            Given<MciPlay> k(p);
            return play(d, flags & FROM && k ? std::optional(k->from) : std::nullopt, flags & TO && k ? std::optional(k->to) : std::nullopt, (flags & 0x10000) != 0, (flags & WAIT) != 0, notify);
        }
        case STOP: if (d->sound) d->sound->stop(); tell(*d, 4); break;
        case PAUSE: if (d->sound) d->sound->pause(true); break;
        case RESUME: if (d->sound) d->sound->pause(false); break;
        case SEEK: r = seek(*d, flags & 0x100 ? 0 : flags & 0x200 ? (d->sound ? d->sound->length() : 0) : p ? Given<MciPlay>(p)->from : 0); break;     // MCI_SEEK_PARMS has only `to`
        case STATUS: { Given<MciStatus> s(p); if (!s) return ERR_MISSING; uint64_t v = 0; r = status(*d, s->item, v); if (!r) { s->value = v; s.give(); } break; }
        case SET: if (p && flags & 0x400) { DWORD f = Given<MciSet>(p)->format; if (f) r = ERR_UNSUPPORTED; else d->format = f; } break;
        case CAPS: { Given<MciCaps> s(p); if (!s) return ERR_MISSING; DWORD item = s->item; s->value = item == 4 ? d->type == "waveaudio" ? 522 : d->type == "sequencer" ? 523 : 519 : item == 2 || item == 5 || item == 7 || item == 8; s.give(); break; }
        case INFO: { Given<MciInfo> i(p); if (!i) return ERR_MISSING; put_text(static_cast<Text *>(i->to), i->room, flags & 0x200 ? d->file : "Mast MCI " + d->type); break; }
        case SETAUDIO: break;
        default: return ERR_COMMAND;
    }
    if (!r && notify) post(notify, 0x3B9, 1, d->id);
    return r;
}

// Command strings: a verb, a device, and words.
struct Words {
    std::vector<std::string> w;
    explicit Words(const std::string &s) {
        for (size_t i = 0; i < s.size();) {
            if (isspace(static_cast<unsigned char>(s[i]))) { i++; continue; }
            if (s[i] == '"') { size_t e = s.find('"', i + 1); if (e == std::string::npos) e = s.size(); w.push_back(s.substr(i + 1, e - i - 1)); i = e + 1; continue; }
            size_t e = i;
            while (e < s.size() && !isspace(static_cast<unsigned char>(s[e]))) e++;
            w.push_back(s.substr(i, e - i));
            i = e;
        }
    }
    bool has(const char *k) const { for (auto &x : w) if (lower(x) == k) return true; return false; }
    std::string after(const char *k) const { for (size_t i = 0; i + 1 < w.size(); i++) if (lower(w[i]) == k) return w[i + 1]; return ""; }
    std::optional<DWORD> number(const char *k) const { auto s = after(k); if (s.empty() || !isdigit(static_cast<unsigned char>(s[0]))) return std::nullopt; return static_cast<DWORD>(strtoul(s.c_str(), nullptr, 10)); }
};
DWORD run(const std::string &text, std::string &answer, HWND window) {
    Words c(text);
    if (c.w.size() < 2) return c.w.empty() ? ERR_MISSING : ERR_COMMAND;
    std::string verb = lower(c.w[0]), name = c.w[1];
    bool wait = c.has("wait");
    HWND notify = c.has("notify") ? window : HWND(0);
    if (verb == "sysinfo") {
        auto &a = all();
        std::lock_guard g(a.lock);
        if (c.has("quantity")) answer = std::to_string(c.has("open") ? a.list.size() : 3);
        else if (auto n = c.number("name")) { static const char *names[] = { "waveaudio", "mpegvideo", "sequencer" }; if (*n < 1 || *n > 3) return ERR_RANGE; answer = names[*n - 1]; }
        return 0;
    }
    if (verb == "open") {
        std::string type = c.after("type");
        size_t bang = name.find('!');
        if (bang != std::string::npos) { type = name.substr(0, bang); name = name.substr(bang + 1); }
        static const char *types[] = { "waveaudio", "mpegvideo", "sequencer", "cdaudio", "avivideo" };
        if (type.empty() && std::any_of(std::begin(types), std::end(types), [&](const char *t) { return lower(name) == t; })) { type = name; name = ""; }
        if (lower(name) == "new") name = "";
        std::shared_ptr<Device> d;
        DWORD r = open(name, type, c.after("alias"), d);
        if (!r) { answer = std::to_string(d->id); if (notify) post(notify, 0x3B9, 1, d->id); }
        return r;
    }
    if (lower(name) == "all") return verb == "close" || verb == "stop" ? command<char>(ALL, verb == "close" ? CLOSE : STOP, 0, 0) : ERR_COMMAND;
    auto d = by_name(name);
    if (!d) {
        // A file or a device that isn't open is opened for this command.
        if (verb != "play" && verb != "status" && verb != "capability") return ERR_NAME;
        if (DWORD r = open(name, "", "", d)) return r == ERR_FILE_NOT_FOUND ? ERR_NAME : r;
    }
    DWORD r = 0;
    if (verb == "close") return close(d);
    if (verb == "play") return play(d, c.number("from"), c.number("to"), c.has("repeat"), wait, notify);
    if (verb == "stop") { if (d->sound) d->sound->stop(); tell(*d, 4); }
    else if (verb == "pause") { if (d->sound) d->sound->pause(true); }
    else if (verb == "resume") { if (d->sound) d->sound->pause(false); }
    else if (verb == "seek") { auto to = lower(c.after("to")); r = seek(*d, to == "start" ? 0 : to == "end" ? (d->sound ? d->sound->length() : 0) : c.number("to").value_or(0)); }
    else if (verb == "set") { if (c.has("format") && !c.has("milliseconds") && !c.has("ms")) r = ERR_UNSUPPORTED; }
    else if (verb == "setaudio") { if (auto v = c.number("to"); v && d->sound) d->sound->volume(static_cast<float>(std::min(*v, 1000u)) / 1000); }
    else if (verb == "status") {
        uint64_t v = 0;
        if (c.has("mode")) { DWORD m = mode(*d); answer = m == MODE_PLAY ? "playing" : m == MODE_PAUSE ? "paused" : "stopped"; }
        else if (c.has("format")) answer = "milliseconds";
        else if (c.has("ready") || c.has("present")) answer = "true";
        else { DWORD item = c.has("length") ? 1 : c.has("position") ? 2 : c.has("tracks") ? 3 : 0; r = item ? status(*d, item, v) : ERR_KEYWORD; if (!r) answer = std::to_string(v); }
    }
    else if (verb == "capability") answer = c.has("play") || c.has("audio") || c.has("files") ? "true" : c.has("type") ? d->type : "false";
    else if (verb == "info") answer = c.has("file") ? d->file : "Mast MCI " + d->type;
    else return ERR_COMMAND;
    if (!r && notify) post(notify, 0x3B9, 1, d->id);
    return r;
}
template <class Text> DWORD send(const Text *text, Text *to, UINT room, HWND window) {
    std::string answer;
    if (!text) return ERR_MISSING;
    DWORD r = run(text_of(text), answer, window);
    if (to && room) { put_text(to, room, answer); if (answer.size() >= room && !r) r = ERR_OVERFLOW; }
    return r;
}
template <class Text> BOOL error_string(DWORD e, Text *to, UINT room) {
    const char *t = nullptr;
    switch (e) {
        case 0: t = "The specified command was carried out."; break;
        case ERR_DEVICE: t = "Invalid MCI device ID."; break;
        case ERR_KEYWORD: t = "The driver cannot recognize the specified command parameter."; break;
        case ERR_COMMAND: t = "The driver cannot recognize the specified command."; break;
        case ERR_HARDWARE: t = "There is a problem with your media device."; break;
        case ERR_NAME: t = "The specified device is not open or is not recognized by MCI."; break;
        case ERR_OVERFLOW: t = "The output string was too large to fit in the return buffer."; break;
        case ERR_MISSING: t = "The specified command requires a parameter."; break;
        case ERR_UNSUPPORTED: t = "The MCI device does not support this command."; break;
        case ERR_FILE_NOT_FOUND: t = "Cannot find the specified file."; break;
        case ERR_NOT_READY: t = "The device driver is not ready."; break;
        case ERR_RANGE: t = "The specified parameter is out of range for the specified command."; break;
        case ERR_DUPLICATE_ALIAS: t = "The specified alias is already being used in this application."; break;
        case ERR_INVALID_FILE: t = "The specified file cannot be played on the specified MCI device."; break;
        default: return 0;
    }
    put_text(to, room, t);
    return 1;
}
template <class Text> UINT device_id(const Text *name) { auto d = by_name(text_of(name)); return d ? d->id : 0; }
HANDLE creator(UINT) { return 0; }
BOOL yield(UINT, uintptr_t, DWORD) { return 1; }

} // namespace

std::vector<mbi_export> mci_exports() {
    return {
        MBI_EXPORT(mciSendStringA, send<char>), MBI_EXPORT(mciSendStringW, send<WCHAR>), MBI_EXPORT(mciSendCommandA, command<char>), MBI_EXPORT(mciSendCommandW, command<WCHAR>), MBI_EXPORT(mciGetErrorStringA, error_string<char>),
        MBI_EXPORT(mciGetErrorStringW, error_string<WCHAR>), MBI_EXPORT(mciGetDeviceIDA, device_id<char>), MBI_EXPORT(mciGetDeviceIDW, device_id<WCHAR>), MBI_EXPORT(mciGetCreatorTask, creator), MBI_EXPORT(mciSetYieldProc, yield),
    };
}
