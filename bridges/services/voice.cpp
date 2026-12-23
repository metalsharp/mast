// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// SpVoice, its events, the markup of what it says, and the engine for the Mac's voices. A voice says one thing after another on
// a thread of its own. It works with any engine that a voice's token names, so voices that programs install speak too. From
// Microsoft's documentation of ISpVoice, ISpTTSEngine, the XML of SAPI 5 and SSML 1.0.
#include "speech.hpp"
#include "xml.hpp"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <unistd.h>

#pragma clang diagnostic ignored "-Woverloaded-virtual"

MBI_FORWARD(IConnectionPoint) MBI_FORWARD(IConnectionPointContainer)
struct IConnectionPoint : IUnknown {
    virtual HRESULT GetConnectionInterface(GUID *out) = 0;
    virtual HRESULT GetConnectionPointContainer(IConnectionPointContainer **out) = 0;
    virtual HRESULT Advise(IUnknown *sink, DWORD *cookie) = 0;
    virtual HRESULT Unadvise(DWORD cookie) = 0;
    virtual HRESULT EnumConnections(IUnknown **out) = 0;
};
MBI_INTERFACE(IConnectionPoint, IUnknown, "B196B286-BAB4-101A-B69C-00AA00341D07", GetConnectionInterface, GetConnectionPointContainer, Advise, Unadvise, EnumConnections)
struct IConnectionPointContainer : IUnknown { virtual HRESULT EnumConnectionPoints(IUnknown **out) = 0; virtual HRESULT FindConnectionPoint(const GUID *iid, IConnectionPoint **out) = 0; };
MBI_INTERFACE(IConnectionPointContainer, IUnknown, "B196B284-BAB4-101A-B69C-00AA00341D07", EnumConnectionPoints, FindConnectionPoint)

namespace speech {

const GUID OWN_ENGINE = mbi::guid_of("4D535450-0001-4000-8000-000000000001");
static const GUID VOICE_EVENTS = mbi::guid_of("A372ACD1-3BEF-4BBD-8FFB-CB3E2B416AF8");      // _ISpeechVoiceEvents
enum : WORD { START = 1, END = 2, VOICE = 3, BOOKMARK = 4, WORD_AT = 5, SENTENCE = 7 };
enum : DWORD { ASYNC = 1, PURGE = 2, FILE_NAME = 4, IS_XML = 8, NOT_XML = 16, PERSIST = 32 };

// What the engine is given to say: SPVTEXTFRAG with its SPVSTATE.
struct State { int32_t rate = 0, pitch = 0, volume = 100; bool emphasis = false; WORD language = 0; };
struct Fragment { enum Action : int32_t { SPEAK, SILENCE, PRONOUNCE, MARK, SPELL } action = SPEAK; State state; std::u16string text; size_t at = 0; uint32_t silence = 0; };
// The list as it is in memory, in a 32-bit program's form if it is one: next, action, language, emphasis, rate, volume, pitch and
// its range, silence, phonemes, part of speech, three texts of context, text, length and place.
struct Places { size_t language, emphasis, rate, volume, pitch, silence, text, length, source, size; };
static Places places() { return host->narrow ? Places{ 8, 12, 16, 20, 24, 32, 56, 60, 64, 68 } : Places{ 12, 16, 20, 24, 28, 36, 80, 88, 92, 96 }; }
static void put_pointer(uint8_t *at, const void *p) { uint64_t v = reinterpret_cast<uint64_t>(p); memcpy(at, &v, host->narrow ? 4 : 8); }
static uint8_t *get_pointer(const uint8_t *at) { uint64_t v = 0; memcpy(&v, at, host->narrow ? 4 : 8); return reinterpret_cast<uint8_t *>(v); }
static Reachable make_list(std::span<const Fragment> all) {
    Places p = places();
    size_t text = all.size() * p.size, size = text;
    for (auto &f : all) size += f.text.size() * 2 + 2;
    Reachable r(size);
    uint8_t *base = r.data();
    for (size_t i = 0; base && i < all.size(); i++) {
        auto &f = all[i];
        uint8_t *at = base + i * p.size;
        auto put = [&](size_t where, auto v) { memcpy(at + where, &v, sizeof v); };
        if (i + 1 < all.size()) put_pointer(at, at + p.size);
        size_t action = host->narrow ? 4 : 8;
        put(action, int32_t(f.action)); put(p.language, f.state.language); put(p.emphasis, int32_t(f.state.emphasis)); put(p.rate, f.state.rate); put(p.volume, f.state.volume); put(p.pitch, f.state.pitch); put(p.silence, f.silence);
        memcpy(base + text, f.text.c_str(), f.text.size() * 2 + 2);
        put_pointer(at + p.text, base + text);
        put(p.length, uint32_t(f.text.size())); put(p.source, uint32_t(f.at));
        text += f.text.size() * 2 + 2;
    }
    return r;
}
static std::vector<Fragment> read_list(const uint8_t *at) {
    std::vector<Fragment> all;
    Places p = places();
    for (; at; at = get_pointer(at)) {
        auto get = [&](size_t where, auto &v) { memcpy(&v, at + where, sizeof v); };
        Fragment f;
        uint32_t length = 0, source = 0;
        int32_t action = 0, emphasis = 0;
        get(host->narrow ? 4 : 8, action); get(p.language, f.state.language); get(p.emphasis, emphasis); get(p.rate, f.state.rate); get(p.volume, f.state.volume); get(p.pitch, f.state.pitch); get(p.silence, f.silence); get(p.length, length); get(p.source, source);
        f.action = Fragment::Action(action);
        f.at = source;
        if (auto *t = get_pointer(at + p.text)) f.text.assign(reinterpret_cast<const char16_t *>(t), length);
        all.push_back(std::move(f));
    }
    return all;
}

// The engine that the tokens of the Mac's voices name.
class Engine final : public Object<ISpTTSEngine, ISpObjectWithToken> {
    Ref<ISpObjectToken> token;
    static Wave own() { return Wave::pcm(22050, 1, 16); }
    // Where a long text can be parted: after a sentence, or else between words.
    static std::vector<std::pair<size_t, size_t>> pieces(const std::u16string &t) {
        std::vector<std::pair<size_t, size_t>> all;
        for (size_t at = 0; at < t.size();) {
            size_t end = t.size();
            if (end - at > 1500) {
                size_t sentence = 0, space = 0;
                for (size_t i = at + 200; i < at + 1500; i++) if (t[i] == ' ' || t[i] == '\n' || t[i] == 0x3002) { space = i + 1; if (t[i] != ' ' || t[i - 1] == '.' || t[i - 1] == '!' || t[i - 1] == '?') sentence = i + 1; }
                end = sentence ? sentence : space ? space : at + 1500;
            }
            all.push_back({ at, end - at });
            at = end;
        }
        return all;
    }
public:
    HRESULT SetObjectToken(ISpObjectToken *t) override { if (!t) return E_INVALIDARG; if (token) return ALREADY_INITIALIZED; token = Ref<ISpObjectToken>::share(t); return S_OK; }
    HRESULT GetObjectToken(ISpObjectToken **out) override { if (!out) return E_POINTER; *out = Ref<ISpObjectToken>(token).give(); return *out ? S_OK : S_FALSE; }
    HRESULT GetOutputFormat(const GUID *, WaveIn, GUID *id, mbi::out<void *> wave) override { if (!id) return E_POINTER; *id = WAVE_FORMAT; return give_wave(own(), wave); }
    HRESULT Speak(DWORD, const GUID *id, WaveIn wave, HANDLE list, ISpTTSEngineSite *site) override {
        if (!site || !list.value) return E_INVALIDARG;
        if (id && *id != WAVE_FORMAT) return UNSUPPORTED_FORMAT;
        const Wave to = wave ? Wave::of(&wave[0]) : own();
        const std::u16string voice = token ? token_text(token.get(), u"MacVoice") : u"";
        uint64_t offset = 0;                                // bytes that were written
        int skip = 0;                                       // sentences still to be left out
        auto event = [&](WORD kind, WORD what, uintptr_t w, intptr_t l) { SPEVENT e{ kind, what, 0, offset, w, l }; site->AddEvents({ &e }, 1); };
        // Whether to go on. A skip forward leaves out sentences from the next on.
        auto go_on = [&] {
            DWORD a = site->GetActions();
            if (a & 1) return false;
            if (a & 2) { int32_t type = 0, count = 0; site->GetSkipInfo(&type, &count); if (count > 0) skip += count; site->CompleteSkip(std::max(count, 0)); }
            return true;
        };
        auto write = [&](const char *data, size_t size) {
            for (size_t part = std::max<size_t>(to.align, to.bytes / 20 / to.align * to.align), at = 0; at < size; at += part) {
                if (!go_on()) return false;
                ULONG n = ULONG(std::min(part, size - at)), done = 0;
                if (site->Write({ reinterpret_cast<const BYTE *>(data + at) }, n, &done) < 0) return false;
                offset += n;
                if (skip) return true;
            }
            return true;
        };
        for (auto &f : read_list(reinterpret_cast<const uint8_t *>(list.value))) {
            if (!go_on()) return S_OK;
            if (f.action == Fragment::MARK) { std::u16string t = f.text; event(BOOKMARK, 4, uintptr_t(atoi(narrow(t.c_str()).c_str())), reinterpret_cast<intptr_t>(t.c_str())); continue; }
            if (f.action == Fragment::SILENCE) { std::string none(size_t(uint64_t(to.rate) * f.silence / 1000) * to.align, to.tag == 1 && to.bits == 8 ? char(0x80) : char(0)); if (!write(none.data(), none.size())) return S_OK; continue; }
            if (f.action > Fragment::SPELL || f.text.empty()) continue;
            for (auto [from, length] : pieces(f.text)) {
                std::u16string t = f.text.substr(from, length);
                if (f.action == Fragment::SPELL) { std::u16string s; for (char16_t c : t) { s += c; s += u' '; } t = s; }
                int32_t rate = 0;
                site->GetRate(&rate);
                Spoken said;
                if (!go_on()) return S_OK;
                if (!synthesize(t, voice, rate + f.state.rate, f.state.pitch, said)) return E_FAIL;
                // As floats of the engine's own rate into the format that is wanted.
                Converter turn({ 3, 1, DWORD(said.rate), DWORD(said.rate) * 4, 4, 32 }, to);
                if (!turn.good()) return UNSUPPORTED_FORMAT;
                size_t done = 0, sentence_end = 0;
                auto say_until = [&](size_t end) {
                    if (end <= done && end < said.samples.size()) return true;
                    WORD volume = 100;
                    site->GetVolume(&volume);
                    // Small parts, so that the volume can be changed while it speaks.
                    while (done < end) {
                        size_t n = std::min(end - done, size_t(said.rate / 10));
                        float gain = float(volume) * float(f.state.volume) / 10000;
                        for (size_t i = done; i < done + n; i++) said.samples[i] = std::clamp(said.samples[i] * gain, -1.0f, 1.0f);
                        std::string o = turn.turn(said.samples.data() + done, n * 4, done + n == said.samples.size());
                        done += n;
                        if (!write(o.data(), o.size())) return false;
                        if (skip) return true;
                        site->GetVolume(&volume);
                    }
                    return true;
                };
                const size_t unit = f.action == Fragment::SPELL ? 2 : 1;
                for (auto &m : said.marks) {
                    size_t at = std::min(size_t(m.offset), said.samples.size());
                    if (!skip && !say_until(at)) return S_OK;
                    if (skip && m.sentence && at >= sentence_end) { if (m.offset > done || done) skip--; done = std::max(done, at); }
                    if (m.sentence) sentence_end = at + 1;
                    if (skip) continue;
                    // Without the blanks at its end.
                    size_t n = std::min(m.length, t.size() - std::min(t.size(), m.at));
                    while (n && (t[m.at + n - 1] == ' ' || t[m.at + n - 1] == '\n' || t[m.at + n - 1] == '\r')) n--;
                    event(m.sentence ? SENTENCE : WORD_AT, 0, std::max<size_t>(n / unit, 1), intptr_t(f.at + from + m.at / unit));
                }
                if (skip) { skip--; continue; }
                if (!say_until(said.samples.size())) return S_OK;
            }
        }
        return S_OK;
    }
};

// The markup.

struct Said { std::vector<Fragment> fragments; std::u16string voice; };       // with one voice, or the one that is set
static int32_t whole(const std::u16string *t, int32_t otherwise = 0) { return t ? atoi(narrow(t->c_str()).c_str()) : otherwise; }
class Markup {
    std::vector<Said> all;
    bool ssml = false;
    void add(Fragment f, const std::u16string &voice) { if (all.empty() || all.back().voice != voice) all.push_back({ {}, voice }); all.back().fragments.push_back(std::move(f)); }
    void silence(uint32_t ms, const State &s, size_t at, const std::u16string &v) { Fragment f; f.action = Fragment::SILENCE; f.state = s; f.silence = ms; f.at = at; add(std::move(f), v); }
    void mark(const std::u16string &name, const State &s, size_t at, const std::u16string &v) { Fragment f; f.action = Fragment::MARK; f.state = s; f.text = name; f.at = at; add(std::move(f), v); }
    static uint32_t time(const std::u16string &t) { std::string n = narrow(t.c_str()); double v = strtod(n.c_str(), nullptr); return uint32_t(std::clamp(n.ends_with("ms") ? v : n.ends_with("s") ? v * 1000 : v, 0.0, 65535.0)); }
    // SSML's rate, pitch and volume: words, percentages and numbers.
    static int32_t rate_of(const std::u16string &t, int32_t now) {
        static const std::map<std::u16string, int32_t> words = { { u"x-slow", -8 }, { u"slow", -4 }, { u"medium", 0 }, { u"default", 0 }, { u"fast", 4 }, { u"x-fast", 8 } };
        if (auto w = words.find(t); w != words.end()) return w->second;
        double v = strtod(narrow(t.c_str()).c_str(), nullptr), speed = t.ends_with(u"%") ? 1 + v / 100 : v;
        return speed > 0 ? now + int32_t(lround(log(speed) / log(3) * 10)) : now;
    }
    static int32_t pitch_of(const std::u16string &t, int32_t now) {
        static const std::map<std::u16string, int32_t> words = { { u"x-low", -10 }, { u"low", -5 }, { u"medium", 0 }, { u"default", 0 }, { u"high", 5 }, { u"x-high", 10 } };
        if (auto w = words.find(t); w != words.end()) return w->second;
        double v = strtod(narrow(t.c_str()).c_str(), nullptr);
        if (t.ends_with(u"%")) return v > -100 ? now + int32_t(lround(log2(1 + v / 100) * 24)) : now;
        return t.ends_with(u"st") ? now + int32_t(lround(v * 2)) : now;        // half tones, of which SAPI's steps are halves
    }
    static int32_t volume_of(const std::u16string &t, int32_t now) {
        static const std::map<std::u16string, int32_t> words = { { u"silent", 0 }, { u"x-soft", 20 }, { u"soft", 40 }, { u"medium", 60 }, { u"default", 100 }, { u"loud", 80 }, { u"x-loud", 100 } };
        if (auto w = words.find(t); w != words.end()) return w->second;
        double v = strtod(narrow(t.c_str()).c_str(), nullptr);
        bool relative = t.starts_with(u"+") || t.starts_with(u"-");
        return std::clamp(int32_t(relative ? now + v : v), 0, 100);
    }
    static std::u16string pick(const std::u16string &required, const std::u16string &optional, const std::u16string &now) { HRESULT r; auto found = find_tokens(VOICES, required, optional, r); return found.empty() ? now : token_id(found[0].get()); }
    void element(const Node &n, State s, std::u16string voice, bool spell) {
        if (n->name.empty()) { if (!xml_trimmed(n->text).empty()) { Fragment f; f.action = spell ? Fragment::SPELL : Fragment::SPEAK; f.state = s; f.text = n->text; f.at = n->at; add(std::move(f), voice); } return; }
        auto a = [&](const char16_t *name) { return n->attribute(name); };
        const std::u16string name = lower(n->name);
        State after = s;
        bool rest = false;                                  // an empty element changes what comes after it
        if (ssml) {
            if (name == u"break") {
                static const std::map<std::u16string, uint32_t> strengths = { { u"none", 0 }, { u"x-weak", 100 }, { u"weak", 200 }, { u"medium", 400 }, { u"strong", 700 }, { u"x-strong", 1000 } };
                uint32_t ms = 400;
                if (auto v = a(u"strength")) if (auto k = strengths.find(*v); k != strengths.end()) ms = k->second;
                if (auto v = a(u"time")) ms = time(*v);
                silence(ms, s, n->at, voice);
            } else if (name == u"mark") { if (auto v = a(u"name")) mark(*v, s, n->at, voice); }
            else if (name == u"prosody") { if (auto v = a(u"rate")) s.rate = rate_of(*v, s.rate); if (auto v = a(u"pitch")) s.pitch = pitch_of(*v, s.pitch); if (auto v = a(u"volume")) s.volume = volume_of(*v, s.volume); }
            else if (name == u"emphasis") s.emphasis = true;
            else if (name == u"say-as") { auto v = a(u"interpret-as"); spell |= v && (*v == u"characters" || *v == u"spell-out" || *v == u"letters"); }
            else if (name == u"sub") { if (auto v = a(u"alias")) { Fragment f; f.state = s; f.text = *v; f.at = n->at; add(std::move(f), voice); return; } }
            else if (name == u"voice") {
                std::u16string q;
                auto want = [&](const char16_t *what, const std::u16string *v) { if (v && !v->empty()) q += (q.empty() ? u"" : u";") + std::u16string(what) + u"=" + *v; };
                want(u"Name", a(u"name")); want(u"Gender", a(u"gender"));
                if (auto v = a(u"xml:lang")) { char hex[12]; snprintf(hex, sizeof hex, "%X", language_number(*v)); auto w = widen(hex); want(u"Language", &w); }
                voice = pick(q, u"", voice);
            } else if (name == u"audio" || name == u"metadata" || name == u"meta" || name == u"lexicon" || name == u"desc") return;       // sound files in markup aren't played
        } else {
            rest = n->children.empty();
            if (name == u"silence") silence(uint32_t(std::clamp(whole(a(u"msec")), 0, 65535)), s, n->at, voice), rest = false;
            else if (name == u"bookmark") { if (auto v = a(u"mark")) mark(*v, s, n->at, voice); rest = false; }
            else if (name == u"volume") s.volume = std::clamp(whole(a(u"level"), 100), 0, 100);
            else if (name == u"rate") s.rate = a(u"absspeed") ? whole(a(u"absspeed")) : s.rate + whole(a(u"speed"));
            else if (name == u"pitch") s.pitch = a(u"absmiddle") ? whole(a(u"absmiddle")) : s.pitch + whole(a(u"middle"));
            else if (name == u"emph") s.emphasis = true;
            else if (name == u"spell") spell = true;
            else if (name == u"voice") voice = pick(a(u"required") ? *a(u"required") : u"", a(u"optional") ? *a(u"optional") : u"", voice);
            else if (name == u"lang") { if (auto v = a(u"langid")) voice = pick(u"Language=" + *v, u"", voice); }
        }
        if (rest) { now = s; now_voice = voice; return; }
        State outer = now;
        std::u16string outer_voice = now_voice;
        now = s;
        now_voice = voice;
        for (auto &c : n->children) element(c, now, now_voice, spell);
        now = outer;
        now_voice = outer_voice;
        // A pause after a paragraph, which its end alone doesn't make.
        if (name == u"p") silence(300, after, n->at + n->length, voice);
    }
    State now;
    std::u16string now_voice;
public:
    // Whether it was markup. `state` is where it begins, and with PERSIST what stays.
    bool read(const std::u16string &text, State &state, std::vector<Said> &out) {
        // SAPI's markup needs no element around all.
        const std::u16string open = u"<sapi>";
        size_t first = text.find(u"<speak"), moved = 0;
        ssml = first != text.npos && xml_trimmed(text.substr(0, first)).empty();
        if (!ssml && first != text.npos && xml_trimmed(text.substr(0, first)).starts_with(u"<?xml")) ssml = true;
        Node n = xml_read(text, true);
        if (!n && !ssml) { n = xml_read(open + text + u"</sapi>", true); moved = open.size(); }
        if (!n) return false;
        now = state;
        element(n, now, u"", false);
        if (!moved && !ssml && n->children.empty()) state = now;
        for (auto &s : all) for (auto &f : s.fragments) f.at -= std::min(f.at, moved);
        out = std::move(all);
        return true;
    }
};

// Events.

struct Event { WORD kind; WORD what; ULONG stream; uint64_t offset; uintptr_t w; intptr_t l; std::u16string text; Ref<ISpObjectToken> token; };
// Tells the program that there are events, in the way that it chose. Functions are called on the thread that gave them, as it
// takes its messages.
class Notifier {
    std::mutex lock;
    enum Way { NONE, SINK, WINDOW, FUNCTION, OBJECT, EVENT } way = NONE;
    Ref<ISpNotifySink> sink;
    HANDLE window{0}, target{0}, event{0}, own{0};
    UINT message = 0;
    uintptr_t w = 0;
    intptr_t l = 0;
    static std::mutex &windows_lock() { static auto *m = new std::mutex; return *m; }
    static std::map<uint64_t, std::function<void()>> &windows() { static auto *m = new std::map<uint64_t, std::function<void()>>; return *m; }
    static intptr_t procedure(HANDLE window, UINT message, uintptr_t w, intptr_t l) {
        if (message == 0x8000) {                            // WM_APP
            std::function<void()> f;
            { std::lock_guard g(windows_lock()); if (auto at = windows().find(window.value); at != windows().end()) f = at->second; }
            if (f) f();
            return 0;
        }
        return program<intptr_t>("user32.dll", "DefWindowProcW", window, message, w, l);
    }
public:
    // A window that only takes messages, of the thread that asks.
    static HANDLE make_window(std::function<void()> call) {
        HANDLE h = program<HANDLE>("user32.dll", "CreateWindowExW", DWORD(0), mbi::wide{ u"Static" }, mbi::wide{ u"" }, DWORD(0), int32_t(0), int32_t(0), int32_t(0), int32_t(0), HANDLE(uint64_t(-3)), HANDLE(0), HANDLE(0), static_cast<void *>(nullptr));
        if (!h.value) return h;
        { std::lock_guard g(windows_lock()); windows()[h.value] = std::move(call); }
        static const mbi_addr at = host->function_for_program(reinterpret_cast<void *>(procedure), "zkIZz", nullptr);
        if (host->narrow) program<int32_t>("user32.dll", "SetWindowLongW", h, int32_t(-4), int32_t(at)); else program<int64_t>("user32.dll", "SetWindowLongPtrW", h, int32_t(-4), int64_t(at));
        return h;
    }
    static void drop_window(HANDLE h) { if (!h.value || leaving) return; { std::lock_guard g(windows_lock()); windows().erase(h.value); } program<BOOL>("user32.dll", "PostMessageW", h, UINT(0x10), uintptr_t(0), intptr_t(0)); }      // WM_CLOSE, as another thread can't destroy it
    static void post(HANDLE h) { program<BOOL>("user32.dll", "PostMessageW", h, UINT(0x8000), uintptr_t(0), intptr_t(0)); }
    ~Notifier() { drop_window(own); if (event.value && !leaving) program<BOOL>("kernel32.dll", "CloseHandle", event); }
    HRESULT to_sink(ISpNotifySink *s) { std::lock_guard g(lock); sink = s ? Ref<ISpNotifySink>::share(s) : Ref<ISpNotifySink>(); way = s ? SINK : NONE; return S_OK; }
    HRESULT to_window(HANDLE h, UINT m, uintptr_t a, intptr_t b) { if (!program<BOOL>("user32.dll", "IsWindow", h)) return E_INVALIDARG; std::lock_guard g(lock); way = WINDOW; window = h; message = m; w = a; l = b; return S_OK; }
    HRESULT to_function(HANDLE f, uintptr_t a, intptr_t b, bool object) {
        std::lock_guard g(lock);
        drop_window(own);
        own = HANDLE(0);
        way = NONE;
        if (!f.value) return S_OK;
        own = make_window([f, a, b, object] {
            // An object without IUnknown: its first method, which takes it and the two values.
            if (object) { uint64_t table = reinterpret_cast<uint64_t>(get_pointer(reinterpret_cast<uint8_t *>(f.value))); call_address<HRESULT>(reinterpret_cast<uint64_t>(get_pointer(reinterpret_cast<uint8_t *>(table))), f, a, b); }
            else call_address<void>(f.value, a, b);
        });
        if (!own.value) return E_FAIL;
        way = object ? OBJECT : FUNCTION;
        return S_OK;
    }
    HRESULT to_event() { std::lock_guard g(lock); if (!event.value) event = program<HANDLE>("kernel32.dll", "CreateEventW", static_cast<void *>(nullptr), BOOL(0), BOOL(0), mbi::wide{ nullptr }); way = EVENT; return event.value ? S_OK : E_FAIL; }
    HANDLE handle() { std::lock_guard g(lock); return way == EVENT ? event : HANDLE(0); }
    void tell() {
        std::unique_lock g(lock);
        Way how = way;
        HANDLE h = how == WINDOW ? window : how == EVENT ? event : own;
        Ref<ISpNotifySink> s = sink;
        UINT m = message;
        uintptr_t a = w;
        intptr_t b = l;
        g.unlock();
        if (how == SINK) s->Notify();
        else if (how == WINDOW) program<BOOL>("user32.dll", "PostMessageW", h, m, a, b);
        else if (how == EVENT) program<BOOL>("kernel32.dll", "SetEvent", h);
        else if (how != NONE) post(h);
    }
};

// What a voice is told to say, and the voice.

struct Item { ULONG number; std::vector<Said> said; Ref<IStream> stream; };
// The part of a voice that its thread uses too, which may be there longer than the voice.
struct Speaker : std::enable_shared_from_this<Speaker> {
    std::mutex lock;
    std::condition_variable change;
    std::deque<Item> queue;
    bool busy = false, abort = false, gone = false, running = false;
    int paused = 0;
    ULONG last = 0;
    SPVOICESTATUS status{ 0, 0, S_OK, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    std::u16string bookmark;
    int32_t rate = 0, volume = 100;
    int32_t skip = 0, skipped = 0;
    bool skipping = false;
    Ref<ISpObjectToken> voice;                              // none: the default
    std::map<std::u16string, Ref<ISpTTSEngine>> engines;
    Ref<ISpStreamFormat> output;                            // none: the default device, made as it is needed
    Ref<ISpMMSysAudio> device;
    bool allow_changes = true;
    HANDLE done{0};
    // Events.
    uint64_t interest = 0, queued = 0;
    std::deque<Event> events;
    Notifier notifier;
    std::vector<std::pair<DWORD, Ref<IDispatch>>> sinks;
    DWORD next_sink = 1;
    int32_t script_interest = 0x83FE;                       // SVEAllEvents without the levels of the sound
    HANDLE script_window{0};
    std::deque<Event> script_events;

    ~Speaker() { Notifier::drop_window(script_window); if (done.value && !leaving) program<BOOL>("kernel32.dll", "CloseHandle", done); }
    void happen(Event e) {
        bool tell = false, tell_scripts = false;
        {
            std::lock_guard g(lock);
            if (e.kind == WORD_AT) { status.ulInputWordPos = ULONG(e.l); status.ulInputWordLen = ULONG(e.w); }
            else if (e.kind == SENTENCE) { status.ulInputSentPos = ULONG(e.l); status.ulInputSentLen = ULONG(e.w); }
            else if (e.kind == BOOKMARK) { bookmark = e.text; status.lBookmarkId = int32_t(e.w); }
            uint64_t bit = 1ull << e.kind;
            if (!sinks.empty() && uint32_t(script_interest) & bit) { script_events.push_back(e); tell_scripts = true; }
            tell = interest & bit;
            if (queued & bit) events.push_back(std::move(e));
        }
        if (tell) notifier.tell();
        if (tell_scripts) Notifier::post(script_window);
    }
    // For scripts, on the thread that asked for them: _ISpeechVoiceEvents.
    void tell_scripts() {
        for (;;) {
            Event e;
            std::vector<Ref<IDispatch>> to;
            { std::lock_guard g(lock); if (script_events.empty()) return; e = std::move(script_events.front()); script_events.pop_front(); for (auto &s : sinks) to.push_back(s.second); }
            std::vector<VARIANT> a = { of_number(int32_t(e.stream)), of_number(int32_t(e.offset)) };
            if (e.kind == VOICE) { auto t = for_scripts(e.token); a.push_back(of_object(t.give())); }
            else if (e.kind == BOOKMARK) { a.push_back(of_text(e.text)); a.push_back(of_number(int32_t(e.w))); }
            else if (e.kind == WORD_AT || e.kind == SENTENCE) { a.push_back(of_number(int32_t(e.l))); a.push_back(of_number(int32_t(e.w))); }
            std::reverse(a.begin(), a.end());
            DISPPARAMS p{ a.data(), nullptr, UINT(a.size()), 0 };
            for (auto &s : to) s->Invoke(e.kind, &GUID_NULL, 0x400, 1, { &p }, { nullptr }, { nullptr }, nullptr);
            for (auto &v : a) clear(v);
        }
    }
    bool stopped() { std::lock_guard g(lock); return abort || gone || leaving; }
    void work();
    void purge() { std::lock_guard g(lock); queue.clear(); if (busy) abort = true; change.notify_all(); }
    void begin() { if (!running) { running = true; start_thread([me = shared_from_this()] { me->work(); }); } }
    void set_done(bool on) { if (done.value) program<BOOL>("kernel32.dll", on ? "SetEvent" : "ResetEvent", done); }
    HRESULT speak(Item &item);
};

// Where an engine's sound and events go: into the output's format, and to the program as they are heard.
class Site final : public Object<ISpTTSEngineSite> {
    Speaker &v;
    ULONG number;
    Ref<ISpStreamFormat> to;
    Sound *sound;
    uint64_t start = 0;                                     // where the output was
    uint64_t first = 0, sent = 0;                           // of the output: where it was at first, and what came
    uint64_t begun = 0, taken = 0;                          // of the engine's bytes: before this call of it, and all
    std::deque<Event> waiting;                              // with their places in the output
    std::unique_ptr<Converter> converter;
    Wave from, into;
    uint64_t place(uint64_t bytes) const { return start + uint64_t(double(bytes) / from.bytes * into.bytes) / into.align * into.align; }
    void due(uint64_t now) { while (!waiting.empty() && waiting.front().offset <= now) { Event e = std::move(waiting.front()); waiting.pop_front(); v.happen(std::move(e)); } }
    bool during() { due(sound->played()); return !v.stopped() && !v.skipping; }
public:
    HRESULT error = S_OK;
    Site(Speaker &v, ULONG number, Ref<ISpStreamFormat> to, Sound *sound, const Wave &into) : v(v), number(number), to(std::move(to)), sound(sound), into(into) {
        if (sound) start = sound->written(); else { uint64_t n = 0; if (this->to->Seek(0, 1, { &n }) >= 0) start = n; }
        first = start;
    }
    // Another engine or another format, from here on.
    bool of(const Wave &w) {
        if (converter && w == from) { begun = taken; return true; }
        start = place_now();
        begun = taken = 0;
        from = w;
        converter = std::make_unique<Converter>(from, into);
        return converter->good();
    }
    uint64_t end() const { return first + sent; }
    uint64_t place_now() const { return converter ? place(taken) : start; }
    void add(Event e) {
        e.stream = number;
        if (sound) { auto at = std::upper_bound(waiting.begin(), waiting.end(), e.offset, [](uint64_t o, const Event &x) { return o < x.offset; }); waiting.insert(at, std::move(e)); due(sound->played()); }
        else v.happen(std::move(e));
    }
    HRESULT AddEvents(mbi::in<SPEVENT, mbi::times(2)> all, ULONG count) override {
        if (!all && count) return E_POINTER;
        for (ULONG i = 0; i < count; i++) {
            const SPEVENT &e = all[i];
            Event o{ e.eEventId, e.elParamType, number, place(begun + e.ullAudioStreamOffset), e.wParam, e.lParam, {}, {} };
            if (e.elParamType == 4 && e.lParam) o.text = text_of(reinterpret_cast<const WCHAR *>(e.lParam));
            add(std::move(o));
        }
        return S_OK;
    }
    HRESULT GetEventInterest(uint64_t *out) override { if (!out) return E_POINTER; std::lock_guard g(v.lock); *out = v.interest | v.queued | (v.sinks.empty() ? 0 : uint32_t(v.script_interest)) | 1u << WORD_AT | 1u << SENTENCE | 1u << BOOKMARK; return S_OK; }
    DWORD GetActions() override {
        std::unique_lock g(v.lock);
        while (v.paused && !v.abort && !v.gone && !leaving) v.change.wait_for(g, std::chrono::milliseconds(200));
        return (v.abort || v.gone || leaving || error < 0 ? 1 : 0) | (v.skipping ? 2 : 0);
    }
    HRESULT send(const std::string &data) {
        if (data.empty()) return S_OK;
        sent += data.size();
        if (sound) { HRESULT r = sound->play(data.data(), data.size(), [this] { return during(); }); due(sound->played()); return r; }
        for (size_t at = 0; at < data.size();) {
            ULONG n = 0;
            HRESULT r = to->Write({ reinterpret_cast<const BYTE *>(data.data() + at) }, ULONG(std::min<size_t>(data.size() - at, 1 << 20)), { &n });
            if (r < 0) return r;
            if (!n) return E_FAIL;
            at += n;
        }
        return S_OK;
    }
    HRESULT Write(mbi::in<BYTE, mbi::times(2)> data, ULONG size, ULONG *written) override {
        if (written) *written = 0;
        if (!data && size) return E_POINTER;
        if (!size) return S_OK;
        HRESULT r = send(converter->turn(&data[0], size, false));
        if (r < 0) { error = r; return r; }
        taken += size;
        if (written) *written = size;
        return S_OK;
    }
    HRESULT GetRate(int32_t *out) override { if (!out) return E_POINTER; std::lock_guard g(v.lock); *out = v.rate; return S_OK; }
    HRESULT GetVolume(WORD *out) override { if (!out) return E_POINTER; std::lock_guard g(v.lock); *out = WORD(v.volume); return S_OK; }
    HRESULT GetSkipInfo(int32_t *type, int32_t *count) override { if (!type || !count) return E_POINTER; std::lock_guard g(v.lock); *type = 1; *count = v.skip; if (sound) sound->stop(); return S_OK; }        // SPVST_SENTENCE
    HRESULT CompleteSkip(int32_t n) override { std::lock_guard g(v.lock); v.skipped = n; v.skipping = false; v.change.notify_all(); return S_OK; }
    HRESULT finish() {
        if (converter) if (HRESULT r = send(converter->turn(nullptr, 0, true)); r < 0) return r;
        if (sound) {
            HRESULT r = sound->finish([this] { return during() || (v.skipping && !v.stopped()); });
            if (v.stopped()) { sound->stop(); waiting.clear(); return S_OK; }
            due(~0ull);
            return r;
        }
        return S_OK;
    }
};

static bool format_of(ISpTTSEngine *e, const Wave &like, Wave &w) {
    GUID id{};
    void *p = nullptr;
    BYTE wanted[20] = {};
    like.put(wanted);
    if (e->GetOutputFormat(&WAVE_FORMAT, WaveIn{ wanted }, &id, { &p }) < 0 || !p) return false;
    w = Wave::of(static_cast<BYTE *>(p));
    program<void>("ole32.dll", "CoTaskMemFree", p);
    return id == WAVE_FORMAT;
}
HRESULT Speaker::speak(Item &item) {
    // Where it goes.
    Ref<ISpStreamFormat> to;
    Ref<ISpObjectToken> set;
    bool own_device = false, change_format;
    {
        std::lock_guard g(lock);
        if (!output && !device) device = new_device();
        to = output ? output : Ref<ISpStreamFormat>::share(static_cast<ISpStreamFormat *>(device.get()));
        own_device = !output;
        set = voice;
        change_format = allow_changes;
    }
    Sound *sound = sound_of(to.get());
    // The voices of a process wait for each other at the device.
    static auto *turn = new std::timed_mutex;
    std::unique_lock<std::timed_mutex> mine(*turn, std::defer_lock);
    if (sound) while (!mine.try_lock_for(std::chrono::milliseconds(20))) if (stopped()) return S_OK;
    Wave into;
    GUID id{};
    if (!read_wave(to.get(), id, into) || id != WAVE_FORMAT) return UNSUPPORTED_FORMAT;
    std::unique_ptr<Site> site;
    auto begin_site = [&](const Wave &like) {
        if (site) return;
        if (sound && (own_device || change_format)) { sound->use(like); into = like; }
        site.reset();
        site = std::unique_ptr<Site>(new Site(*this, item.number, to, sound, into));
        site->add({ START, 0, item.number, site->place_now(), 0, 0, {}, {} });
    };
    HRESULT r = S_OK;
    if (item.stream) {
        // Sound that is there already.
        void *p = nullptr;
        Wave w;
        GUID kind = WAVE_FORMAT;
        if (item.stream->QueryInterface(mbi::iid<ISpStreamFormat>, { &p }) >= 0) { Ref<ISpStreamFormat> f(static_cast<ISpStreamFormat *>(p)); if (!read_wave(f.get(), kind, w)) return UNSUPPORTED_FORMAT; }
        if (kind != WAVE_FORMAT) return UNSUPPORTED_FORMAT;
        begin_site(w);
        if (!site->of(w)) r = UNSUPPORTED_FORMAT;
        std::vector<BYTE> room(std::max<size_t>(w.align, w.bytes / 10 / std::max<WORD>(w.align, 1) * w.align));
        while (r >= 0 && !(site->GetActions() & 1)) {
            ULONG n = 0;
            r = item.stream->Read({ room.data() }, ULONG(room.size()), { &n });
            if (r < 0 || !n) break;
            if (w.tag == 1 && w.bits == 16) { WORD v = 100; site->GetVolume(&v); for (size_t i = 0; i + 2 <= n; i += 2) { int16_t s; memcpy(&s, &room[i], 2); s = int16_t(s * v / 100); memcpy(&room[i], &s, 2); } }
            r = site->Write({ room.data() }, n, nullptr);
        }
    } else for (auto &s : item.said) {
        if (stopped()) break;
        Ref<ISpObjectToken> token = s.voice.empty() ? set : open_token(s.voice);
        if (!token) token = open_token(default_voice());
        if (!token) { r = NOT_FOUND; break; }
        std::u16string name = token_id(token.get());
        Ref<ISpTTSEngine> &engine = engines[lower(name)];
        if (!engine) {
            void *e = nullptr;
            r = token->CreateInstance(nullptr, 0x17, mbi::iid<ISpTTSEngine>, { &e });
            if (r < 0 || !e) { r = r < 0 ? r : E_FAIL; break; }
            engine = Ref<ISpTTSEngine>(static_cast<ISpTTSEngine *>(e));
        }
        Wave w;
        if (!format_of(engine.get(), into, w)) { r = UNSUPPORTED_FORMAT; break; }
        begin_site(w);
        if (!site->of(w)) { r = UNSUPPORTED_FORMAT; break; }
        site->add({ VOICE, 1, item.number, site->place_now(), 0, 0, {}, token });
        Reachable list = make_list(s.fragments);
        if (!list.data()) { r = E_OUTOFMEMORY; break; }
        BYTE wave[20] = {};
        w.put(wave);
        host->expose_object(site.get(), &mbi::interface<ISpTTSEngineSite>);
        r = engine->Speak(0, &WAVE_FORMAT, WaveIn{ wave }, HANDLE(reinterpret_cast<uint64_t>(list.data())), site.get());
        if (site->error < 0 && !stopped()) r = site->error;
        if (r < 0) break;
    }
    begin_site(into);
    if (r >= 0) r = site->finish();
    site->add({ END, 0, item.number, site->end(), 0, 0, {}, {} });
    if (sound) site->finish();
    // An engine that keeps its site has done so against the rules: it is gone with this.
    return r;
}
void Speaker::work() {
    std::unique_lock g(lock);
    while (!gone && !leaving) {
        if (queue.empty()) { change.wait_for(g, std::chrono::seconds(1)); continue; }
        Item item = std::move(queue.front());
        queue.pop_front();
        busy = true;
        abort = false;
        status.ulCurrentStream = item.number;
        status.dwRunningState = 2;                          // SPRS_IS_SPEAKING
        g.unlock();
        HRESULT r = speak(item);
        item = {};
        g.lock();
        status.hrLastResult = r;
        busy = abort = false;
        skipping = false;
        if (queue.empty()) { status.dwRunningState = 1; set_done(true); }
        change.notify_all();
    }
    // The engines go on the thread that made them.
    auto old = std::move(engines);
    engines.clear();
    g.unlock();
}

class Status final : public Automation<ISpeechVoiceStatus> {
    SPVOICESTATUS s;
    std::u16string bookmark;
public:
    Status(const SPVOICESTATUS &s, std::u16string b) : s(s), bookmark(std::move(b)) {}
#define PART(type, name, field) HRESULT get_##name(type *out) override { if (!out) return E_POINTER; *out = type(s.field); return S_OK; }
    PART(int32_t, CurrentStreamNumber, ulCurrentStream) PART(int32_t, LastStreamNumberQueued, ulLastStreamQueued) PART(int32_t, LastHResult, hrLastResult) PART(int32_t, RunningState, dwRunningState) PART(int32_t, InputWordPosition, ulInputWordPos)
    PART(int32_t, InputWordLength, ulInputWordLen) PART(int32_t, InputSentencePosition, ulInputSentPos) PART(int32_t, InputSentenceLength, ulInputSentLen) PART(int32_t, LastBookmarkId, lBookmarkId) PART(int16_t, PhonemeId, PhonemeId) PART(int16_t, VisemeId, VisemeId)
#undef PART
    HRESULT get_LastBookmark(mbi::out<WCHAR *> out) override { return give(out, bookmark); }
};

static bool read_text_file(const std::u16string &name, std::u16string &out) {
    std::string d;
    if (!read_file(mac_path(name), d)) return false;
    if (d.size() >= 2 && uint8_t(d[0]) == 0xFF && uint8_t(d[1]) == 0xFE) { out.assign(reinterpret_cast<const char16_t *>(d.data() + 2), d.size() / 2 - 1); return true; }
    if (d.starts_with("\xEF\xBB\xBF")) d = d.substr(3);
    out = widen(d);
    if (out.empty() && !d.empty()) for (unsigned char c : d) out += char16_t(c);        // not UTF-8
    return true;
}

class SpVoice final : public Automation<ISpeechVoice, ISpVoice, IConnectionPointContainer> {
    std::shared_ptr<Speaker> s = std::make_shared<Speaker>();
    State persistent;
    int32_t priority = 0, boundary = 0;
    ULONG timeout = 10000;
    Ref<ISpObjectToken> output_token;

    class Point final : public Object<IConnectionPoint> {
        Ref<IUnknown> of;
        std::shared_ptr<Speaker> s;
    public:
        Point(Ref<IUnknown> of, std::shared_ptr<Speaker> s) : of(std::move(of)), s(std::move(s)) {}
        HRESULT GetConnectionInterface(GUID *out) override { if (!out) return E_POINTER; *out = VOICE_EVENTS; return S_OK; }
        HRESULT GetConnectionPointContainer(IConnectionPointContainer **out) override { void *p = nullptr; if (!out) return E_POINTER; HRESULT r = of->QueryInterface(mbi::iid<IConnectionPointContainer>, { &p }); *out = static_cast<IConnectionPointContainer *>(p); return r; }
        HRESULT Advise(IUnknown *sink, DWORD *cookie) override {
            if (!sink || !cookie) return E_POINTER;
            void *p = nullptr;
            *cookie = 0;
            if (sink->QueryInterface(mbi::iid<IDispatch>, { &p }) < 0 && sink->QueryInterface(VOICE_EVENTS, { &p }) < 0) return hr(0x80040202);     // CONNECT_E_CANNOTCONNECT
            if (!s->script_window.value) { std::weak_ptr<Speaker> weak = s; s->script_window = Notifier::make_window([weak] { if (auto s = weak.lock()) s->tell_scripts(); }); }
            std::lock_guard g(s->lock);
            *cookie = s->next_sink++;
            s->sinks.push_back({ *cookie, Ref<IDispatch>(static_cast<IDispatch *>(p)) });
            return S_OK;
        }
        HRESULT Unadvise(DWORD cookie) override { std::lock_guard g(s->lock); return std::erase_if(s->sinks, [&](auto &x) { return x.first == cookie; }) ? S_OK : hr(0x80040200); }       // CONNECT_E_NOCONNECTION
        HRESULT EnumConnections(IUnknown **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    };
    HRESULT enqueue(Item item, DWORD flags, ULONG *number) {
        if (flags & PURGE) s->purge();
        ULONG n;
        {
            std::lock_guard g(s->lock);
            n = item.number = ++s->last;
            s->status.ulLastStreamQueued = n;
            if (!s->busy) s->status.dwRunningState = 0;     // waits to speak
            s->set_done(false);
            s->queue.push_back(std::move(item));
            s->begin();
            s->change.notify_all();
        }
        if (number) *number = n;
        if (flags & ASYNC) return S_OK;
        std::unique_lock g(s->lock);
        while (!leaving && (s->busy ? s->status.ulCurrentStream <= n : !s->queue.empty() && s->queue.front().number <= n)) s->change.wait_for(g, std::chrono::milliseconds(200));
        return s->status.hrLastResult < 0 ? s->status.hrLastResult : S_OK;
    }
public:
    ~SpVoice() override { { std::lock_guard g(s->lock); s->gone = true; s->queue.clear(); s->interest = s->queued = 0; } s->change.notify_all(); }
    using Automation::GetIDsOfNames;
    // ISpNotifySource and ISpEventSource.
    HRESULT SetNotifySink(ISpNotifySink *k) override { return s->notifier.to_sink(k); }
    HRESULT SetNotifyWindowMessage(HANDLE h, UINT m, uintptr_t w, intptr_t l) override { return s->notifier.to_window(h, m, w, l); }
    HRESULT SetNotifyCallbackFunction(HANDLE f, uintptr_t w, intptr_t l) override { return s->notifier.to_function(f, w, l, false); }
    HRESULT SetNotifyCallbackInterface(HANDLE o, uintptr_t w, intptr_t l) override { return s->notifier.to_function(o, w, l, true); }
    HRESULT SetNotifyWin32Event() override { return s->notifier.to_event(); }
    HRESULT WaitForNotifyEvent(DWORD ms) override { HANDLE h = s->notifier.handle(); if (!h.value) return UNINITIALIZED; return program<DWORD>("kernel32.dll", "WaitForSingleObject", h, ms) ? S_FALSE : S_OK; }
    HANDLE GetNotifyEventHandle() override { return s->notifier.handle(); }
    HRESULT SetInterest(uint64_t events, uint64_t queued) override {
        constexpr uint64_t check = 1ull << 30 | 1ull << 33;     // SPFEI_FLAGCHECK
        if ((events && (events & check) != check) || (queued && (queued & check) != check) || (queued & ~events)) return E_INVALIDARG;
        std::lock_guard g(s->lock);
        s->interest = events; s->queued = queued;
        return S_OK;
    }
    HRESULT GetEvents(ULONG count, mbi::out<SPEVENT, mbi::times(1)> to, ULONG *got) override {
        if (!to) return E_POINTER;
        std::lock_guard g(s->lock);
        ULONG n = 0;
        for (; n < count && !s->events.empty(); n++) {
            Event e = std::move(s->events.front());
            s->events.pop_front();
            SPEVENT o{ e.kind, e.what, e.stream, e.offset, e.w, e.l };
            // The text and the token are the program's now, to free and to release.
            if (e.what == 4) o.lParam = reinterpret_cast<intptr_t>(task_text(e.text));
            if (e.token) { auto *k = e.token.give(); o.lParam = intptr_t(host->object_for_program(k, &mbi::interface<ISpObjectToken>)); }
            to[n] = o;
        }
        for (ULONG i = n; i < count; i++) to[i] = {};
        if (got) *got = n;
        return n == count ? S_OK : S_FALSE;
    }
    HRESULT GetInfo(SPEVENTSOURCEINFO *out) override { if (!out) return E_POINTER; std::lock_guard g(s->lock); *out = { s->interest, s->queued, ULONG(s->events.size()), 0 }; return S_OK; }

    // ISpVoice.
    HRESULT SetOutput(IUnknown *o, BOOL allow) override {
        Ref<ISpStreamFormat> to;
        Ref<ISpObjectToken> token;
        if (o) {
            void *p = nullptr;
            if (o->QueryInterface(mbi::iid<ISpStreamFormat>, { &p }) >= 0) to = Ref<ISpStreamFormat>(static_cast<ISpStreamFormat *>(p));
            else if (o->QueryInterface(mbi::iid<ISpObjectToken>, { &p }) >= 0) {
                token = Ref<ISpObjectToken>(static_cast<ISpObjectToken *>(p));
                HRESULT r = token->CreateInstance(nullptr, 0x17, mbi::iid<ISpAudio>, { &p });
                if (r < 0) return r;
                to = Ref<ISpStreamFormat>(static_cast<ISpAudio *>(p));
            } else return E_INVALIDARG;
        }
        s->purge();
        idle(~0u);
        std::lock_guard g(s->lock);
        s->output = std::move(to);
        s->allow_changes = allow;
        output_token = std::move(token);
        return S_OK;
    }
    HRESULT GetOutputObjectToken(ISpObjectToken **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        { std::lock_guard g(s->lock); if (output_token) { *out = Ref<ISpObjectToken>(output_token).give(); return S_OK; } if (s->output) return S_FALSE; }
        HRESULT r;
        auto all = find_tokens(OUTPUTS, u"", u"", r);
        if (all.empty()) return AUDIO_NOT_FOUND;
        *out = all[0].give();
        return S_OK;
    }
    HRESULT GetOutputStream(ISpStreamFormat **out) override {
        if (!out) return E_POINTER;
        std::lock_guard g(s->lock);
        if (!s->output && !s->device) s->device = new_device();
        *out = s->output ? Ref<ISpStreamFormat>(s->output).give() : static_cast<ISpStreamFormat *>(Ref<ISpMMSysAudio>(s->device).give());
        return S_OK;
    }
    HRESULT Pause() override { std::lock_guard g(s->lock); if (!s->paused++) pause_sound(true); return S_OK; }
    HRESULT Resume() override { std::lock_guard g(s->lock); if (s->paused && !--s->paused) pause_sound(false); s->change.notify_all(); return S_OK; }
    void pause_sound(bool on) { if (Sound *d = s->output ? sound_of(s->output.get()) : sound_of(s->device.get())) d->pause(on); }
    HRESULT SetVoice(ISpObjectToken *t) override { std::lock_guard g(s->lock); s->voice = t ? Ref<ISpObjectToken>::share(t) : Ref<ISpObjectToken>(); return S_OK; }
    HRESULT GetVoice(ISpObjectToken **out) override {
        if (!out) return E_POINTER;
        Ref<ISpObjectToken> t;
        { std::lock_guard g(s->lock); t = s->voice; }
        if (!t) t = open_default();
        *out = t.give();
        return *out ? S_OK : NOT_FOUND;
    }
    static Ref<ISpObjectToken> open_default() {
        // The user's choice first, as the category says.
        HRESULT r;
        auto all = find_tokens(VOICES, u"", u"", r);
        return all.empty() ? Ref<ISpObjectToken>() : all[0];
    }
    HRESULT Speak(const WCHAR *text, DWORD flags, ULONG *number) override {
        if (number) *number = 0;
        if (flags & ~0x1FFu || (flags & IS_XML && flags & NOT_XML)) return INVALID_FLAGS;
        if (!text) {
            if (!(flags & PURGE)) return E_POINTER;
            s->purge();
            if (!(flags & ASYNC)) idle(~0u);
            return S_OK;
        }
        std::u16string t = text;
        if (flags & FILE_NAME) {
            if (lower(t).ends_with(u".wav")) {
                void *p = nullptr;
                Ref<IClassFactory> f;
                if (HRESULT r = stream_class(mbi::guid_of("715D9C59-4442-11D2-9605-00C04F8EE628"), mbi::iid<IClassFactory>, { &p }); r < 0) return r;
                f = Ref<IClassFactory>(static_cast<IClassFactory *>(p));
                f->CreateInstance(nullptr, mbi::iid<ISpStream>, { &p });
                Ref<ISpStream> file(static_cast<ISpStream *>(p));
                if (HRESULT r = file->BindToFile(t.c_str(), 0, nullptr, WaveIn{ nullptr }, 0); r < 0) return r;
                return enqueue({ 0, {}, Ref<IStream>::share(static_cast<IStream *>(file.get())) }, flags, number);
            }
            if (!read_text_file(t, t)) return hr(0x80070002);
        }
        Item item{ 0, {}, {} };
        bool looks = xml_trimmed(t).starts_with(u"<"), marked = false;
        State state = persistent;
        if (flags & IS_XML || (looks && !(flags & NOT_XML))) {
            marked = Markup().read(t, state, item.said);
            if (!marked && flags & IS_XML) return XML_BAD_SYNTAX;
            if (marked && flags & PERSIST) persistent = state;
        }
        if (!marked) { Fragment f; f.state = persistent; f.text = t; item.said.push_back({ { f }, u"" }); }
        return enqueue(std::move(item), flags, number);
    }
    HRESULT SpeakStream(IStream *stream, DWORD flags, ULONG *number) override {
        if (number) *number = 0;
        if (!stream) return E_POINTER;
        void *p = nullptr;
        GUID id = TEXT_FORMAT;
        Wave w;
        if (stream->QueryInterface(mbi::iid<ISpStreamFormat>, { &p }) >= 0) { Ref<ISpStreamFormat> f(static_cast<ISpStreamFormat *>(p)); if (!read_wave(f.get(), id, w)) return UNSUPPORTED_FORMAT; }
        if (id == WAVE_FORMAT) return enqueue({ 0, {}, Ref<IStream>::share(stream) }, flags, number);
        // Text, of 16 bits or of 8.
        std::string all;
        std::vector<BYTE> room(65536);
        for (ULONG n = 0; stream->Read({ room.data() }, ULONG(room.size()), { &n }) >= 0 && n; n = 0) all.append(reinterpret_cast<char *>(room.data()), n);
        std::u16string t;
        if (all.size() >= 2 && (!all[1] || uint8_t(all[0]) == 0xFF)) { t.assign(reinterpret_cast<const char16_t *>(all.data()), all.size() / 2); if (t[0] == 0xFEFF) t.erase(0, 1); t = t.c_str(); } else t = widen(all);
        return Speak(t.c_str(), flags, number);
    }
    HRESULT GetStatus(SPVOICESTATUS *out, mbi::out<WCHAR *> bookmark) override { std::lock_guard g(s->lock); if (out) *out = s->status; if (bookmark) return give_task(bookmark, s->bookmark); return S_OK; }
    HRESULT Skip(const WCHAR *type, int32_t count, ULONG *skipped) override {
        if (skipped) *skipped = 0;
        if (!same(text_of(type), u"SENTENCE")) return E_INVALIDARG;
        std::unique_lock g(s->lock);
        if (!s->busy) return S_OK;
        s->skip = count; s->skipped = 0; s->skipping = true;
        while (s->skipping && s->busy && !leaving) s->change.wait_for(g, std::chrono::milliseconds(100));
        if (skipped) *skipped = ULONG(s->skipped);
        return S_OK;
    }
    HRESULT SetPriority(int32_t p) override { if (p < 0 || p > 2) return E_INVALIDARG; priority = p; return S_OK; }
    HRESULT GetPriority(int32_t *out) override { if (!out) return E_POINTER; *out = priority; return S_OK; }
    HRESULT SetAlertBoundary(int32_t b) override { boundary = b; return S_OK; }
    HRESULT GetAlertBoundary(int32_t *out) override { if (!out) return E_POINTER; *out = boundary; return S_OK; }
    HRESULT SetRate(int32_t r) override { if (r < -10 || r > 10) return E_INVALIDARG; std::lock_guard g(s->lock); s->rate = r; return S_OK; }
    HRESULT GetRate(int32_t *out) override { if (!out) return E_POINTER; std::lock_guard g(s->lock); *out = s->rate; return S_OK; }
    HRESULT SetVolume(WORD v) override { if (v > 100) return E_INVALIDARG; std::lock_guard g(s->lock); s->volume = v; return S_OK; }
    HRESULT GetVolume(WORD *out) override { if (!out) return E_POINTER; std::lock_guard g(s->lock); *out = WORD(s->volume); return S_OK; }
    HRESULT idle(ULONG ms) {
        std::unique_lock g(s->lock);
        auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while ((s->busy || !s->queue.empty()) && !leaving) {
            if (ms != ~0u && std::chrono::steady_clock::now() >= until) return S_FALSE;
            s->change.wait_for(g, std::chrono::milliseconds(50));
        }
        return S_OK;
    }
    HRESULT WaitUntilDone(ULONG ms) override { return idle(ms); }
    HRESULT SetSyncSpeakTimeout(ULONG ms) override { timeout = ms; return S_OK; }
    HRESULT GetSyncSpeakTimeout(ULONG *out) override { if (!out) return E_POINTER; *out = timeout; return S_OK; }
    HANDLE SpeakCompleteEvent() override {
        std::lock_guard g(s->lock);
        if (!s->done.value) s->done = program<HANDLE>("kernel32.dll", "CreateEventW", static_cast<void *>(nullptr), BOOL(1), BOOL(!s->busy && s->queue.empty()), mbi::wide{ nullptr });
        return s->done;
    }
    HRESULT IsUISupported(const WCHAR *, HANDLE, ULONG, BOOL *out) override { if (!out) return E_POINTER; *out = 0; return S_OK; }
    HRESULT DisplayUI(HANDLE, const WCHAR *, const WCHAR *, HANDLE, ULONG) override { return E_NOTIMPL; }

    // ISpeechVoice.
    HRESULT get_Status(ISpeechVoiceStatus **out) override { if (!out) return E_POINTER; std::lock_guard g(s->lock); *out = new Status(s->status, s->bookmark); return S_OK; }
    HRESULT get_Voice(ISpeechObjectToken **out) override { if (!out) return E_POINTER; *out = nullptr; ISpObjectToken *t = nullptr; HRESULT r = GetVoice(&t); if (r >= 0) *out = for_scripts(Ref<ISpObjectToken>(t)).give(); return r; }
    static Ref<ISpObjectToken> token_of(IUnknown *o) { void *p = nullptr; return o && o->QueryInterface(mbi::iid<ISpObjectToken>, { &p }) >= 0 ? Ref<ISpObjectToken>(static_cast<ISpObjectToken *>(p)) : Ref<ISpObjectToken>(); }
    HRESULT putref_Voice(ISpeechObjectToken *t) override { auto k = token_of(t); return t && !k ? E_INVALIDARG : SetVoice(k.get()); }
    HRESULT get_AudioOutput(ISpeechObjectToken **out) override { if (!out) return E_POINTER; *out = nullptr; ISpObjectToken *t = nullptr; HRESULT r = GetOutputObjectToken(&t); if (t) *out = for_scripts(Ref<ISpObjectToken>(t)).give(); return r; }
    HRESULT putref_AudioOutput(ISpeechObjectToken *t) override { return SetOutput(t, s->allow_changes); }
    HRESULT get_AudioOutputStream(ISpeechBaseStream **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        std::lock_guard g(s->lock);
        void *p = nullptr;
        if (!s->output || s->output->QueryInterface(mbi::iid<ISpeechBaseStream>, { &p }) < 0) return S_FALSE;
        *out = static_cast<ISpeechBaseStream *>(p);
        return S_OK;
    }
    HRESULT putref_AudioOutputStream(ISpeechBaseStream *t) override { return SetOutput(t, s->allow_changes); }
    HRESULT get_Rate(int32_t *out) override { return GetRate(out); }
    HRESULT put_Rate(int32_t r) override { return SetRate(r); }
    HRESULT get_Volume(int32_t *out) override { if (!out) return E_POINTER; WORD v = 0; HRESULT r = GetVolume(&v); *out = v; return r; }
    HRESULT put_Volume(int32_t v) override { return v < 0 || v > 100 ? E_INVALIDARG : SetVolume(WORD(v)); }
    HRESULT put_AllowAudioOutputFormatChangesOnNextSet(VARIANT_BOOL a) override { std::lock_guard g(s->lock); s->allow_changes = a != 0; return S_OK; }
    HRESULT get_AllowAudioOutputFormatChangesOnNextSet(VARIANT_BOOL *out) override { if (!out) return E_POINTER; std::lock_guard g(s->lock); *out = truth(s->allow_changes); return S_OK; }
    HRESULT get_EventInterests(int32_t *out) override { if (!out) return E_POINTER; std::lock_guard g(s->lock); *out = s->script_interest; return S_OK; }
    HRESULT put_EventInterests(int32_t v) override { std::lock_guard g(s->lock); s->script_interest = v; return S_OK; }
    HRESULT put_Priority(int32_t v) override { return SetPriority(v); }
    HRESULT get_Priority(int32_t *out) override { return GetPriority(out); }
    HRESULT put_AlertBoundary(int32_t v) override { return SetAlertBoundary(v); }
    HRESULT get_AlertBoundary(int32_t *out) override { return GetAlertBoundary(out); }
    HRESULT put_SynchronousSpeakTimeout(int32_t v) override { return SetSyncSpeakTimeout(ULONG(v)); }
    HRESULT get_SynchronousSpeakTimeout(int32_t *out) override { return GetSyncSpeakTimeout(reinterpret_cast<ULONG *>(out)); }
    HRESULT Speak(const WCHAR *t, int32_t flags, int32_t *number) override { return Speak(t && *t ? t : flags & int32_t(PURGE) ? nullptr : u"", DWORD(flags), reinterpret_cast<ULONG *>(number)); }
    HRESULT SpeakStream(ISpeechBaseStream *t, int32_t flags, int32_t *number) override { void *p = nullptr; if (!t) return E_POINTER; if (HRESULT r = t->QueryInterface(mbi::iid<IStream>, { &p }); r < 0) return r; Ref<IStream> k(static_cast<IStream *>(p)); return SpeakStream(k.get(), DWORD(flags), reinterpret_cast<ULONG *>(number)); }
    HRESULT Skip(const WCHAR *type, int32_t count, int32_t *skipped) override { return Skip(type, count, reinterpret_cast<ULONG *>(skipped)); }
    HRESULT GetVoices(const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out) override { return speech_tokens(VOICES, required, optional, out); }
    HRESULT GetAudioOutputs(const WCHAR *required, const WCHAR *optional, ISpeechObjectTokens **out) override { return speech_tokens(OUTPUTS, required, optional, out); }
    HRESULT WaitUntilDone(int32_t ms, VARIANT_BOOL *out) override { HRESULT r = idle(ULONG(ms)); if (out) *out = truth(r == S_OK); return S_OK; }
    HRESULT SpeakCompleteEvent(int32_t *out) override { if (!out) return E_POINTER; *out = int32_t(SpeakCompleteEvent().value); return S_OK; }
    HRESULT IsUISupported(const WCHAR *, mbi::in<VARIANT>, VARIANT_BOOL *out) override { if (!out) return E_POINTER; *out = truth(false); return S_OK; }
    HRESULT DisplayUI(int32_t, const WCHAR *, const WCHAR *, mbi::in<VARIANT>) override { return E_NOTIMPL; }

    HRESULT EnumConnectionPoints(IUnknown **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT FindConnectionPoint(const GUID *iid, IConnectionPoint **out) override { if (!iid || !out) return E_POINTER; *out = nullptr; if (*iid != VOICE_EVENTS) return hr(0x80040200); *out = new Point(Ref<IUnknown>::share(static_cast<ISpeechVoice *>(this)), s); return S_OK; }
};

HRESULT class_object(const GUID &clsid, const GUID &iid, mbi::any out) {
    if (clsid == mbi::guid_of("96749377-3391-11D2-9EE3-00C04F797396")) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new SpVoice, i, o); }), iid, out);
    if (clsid == OWN_ENGINE) return answer(new Factory([](const GUID &i, mbi::any o) { return answer(new Engine, i, o); }), iid, out);
    // As where no recognizer is installed.
    if (clsid == mbi::guid_of("3BEE4890-4FE9-4A37-8C1E-5E7E12791C1F") || clsid == mbi::guid_of("41B89B6B-9399-11D2-9623-00C04F8EE628")) return answer(new Factory([](const GUID &, mbi::any) { return RECOGNIZER_NOT_FOUND; }), iid, out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

} // namespace speech

HRESULT sapi_class(const GUID &clsid, const GUID &iid, mbi::any out) {
    speech::put_voices();
    HRESULT r = speech::class_object(clsid, iid, out);
    if (r == CLASS_E_CLASSNOTAVAILABLE) r = speech::token_class(clsid, iid, out);
    if (r == CLASS_E_CLASSNOTAVAILABLE) r = speech::stream_class(clsid, iid, out);
    return r;
}
std::vector<mbi_interface> speech_interfaces() {
    return { mbi::interface<ISequentialStream>, mbi::interface<IStream>, mbi::interface<ISpNotifySink>, mbi::interface<ISpNotifySource>, mbi::interface<ISpEventSource>, mbi::interface<ISpEventSink>, mbi::interface<ISpStreamFormat>, mbi::interface<ISpStream>,
        mbi::interface<ISpAudio>, mbi::interface<ISpMMSysAudio>, mbi::interface<ISpDataKey>, mbi::interface<ISpRegDataKey>, mbi::interface<ISpObjectToken>, mbi::interface<ISpObjectTokenCategory>, mbi::interface<IEnumSpObjectTokens>, mbi::interface<ISpObjectWithToken>,
        mbi::interface<ISpTTSEngineSite>, mbi::interface<ISpTTSEngine>, mbi::interface<ISpVoice>, mbi::interface<ISpeechDataKey>, mbi::interface<ISpeechObjectToken>, mbi::interface<ISpeechObjectTokens>, mbi::interface<ISpeechObjectTokenCategory>,
        mbi::interface<ISpeechWaveFormatEx>, mbi::interface<ISpeechAudioFormat>, mbi::interface<ISpeechBaseStream>, mbi::interface<ISpeechFileStream>, mbi::interface<ISpeechMemoryStream>, mbi::interface<ISpeechVoiceStatus>, mbi::interface<ISpeechVoice>,
        mbi::interface<IConnectionPoint>, mbi::interface<IConnectionPointContainer> };
}
std::vector<mbi_structure> speech_structures() { return { mbi::structure<STATSTG>, mbi::structure<SPEVENT> }; }
