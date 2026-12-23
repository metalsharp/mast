// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The media engine: a file that a program plays as a web page plays its video, into a window, for a texture of the program's
// or with only its sound. From Microsoft's documentation of mfmediaengine.h, which leans on HTML5's of media elements.
#include "engine.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include "media.hpp"

using media::SECOND, media::Time;

static HRESULT give_text(const std::u16string &text, Out<WCHAR *> out) {        // a BSTR
    if (!out) return E_POINTER;
    uint64_t a[] = { argument(text.c_str()) };
    *out = reinterpret_cast<WCHAR *>(call_module("oleaut32.dll", "SysAllocString", "pW", a));
    return *out ? S_OK : E_OUTOFMEMORY;
}

class Error final : public Object<IMFMediaError> {
    std::atomic<uint16_t> code{ 0 };
    std::atomic<HRESULT> more{ S_OK };
public:
    uint16_t GetErrorCode() override { return code; }
    HRESULT GetExtendedErrorCode() override { return more; }
    HRESULT SetErrorCode(DWORD e) override { if (e > 5) return E_INVALIDARG; code = static_cast<uint16_t>(e); return S_OK; }
    HRESULT SetExtendedErrorCode(HRESULT e) override { more = e; return S_OK; }
};
class Ranges final : public Object<IMFMediaTimeRange> {
    std::mutex lock;
    std::vector<std::pair<double, double>> all;
public:
    DWORD GetLength() override { std::lock_guard hold(lock); return static_cast<DWORD>(all.size()); }
    HRESULT GetStart(DWORD i, double *t) override { if (!t) return E_POINTER; std::lock_guard hold(lock); if (i >= all.size()) return E_INVALIDARG; *t = all[i].first; return S_OK; }
    HRESULT GetEnd(DWORD i, double *t) override { if (!t) return E_POINTER; std::lock_guard hold(lock); if (i >= all.size()) return E_INVALIDARG; *t = all[i].second; return S_OK; }
    BOOL ContainsTime(double t) override { std::lock_guard hold(lock); return std::any_of(all.begin(), all.end(), [&](auto &r) { return t >= r.first && t <= r.second; }); }
    HRESULT AddRange(double from, double to) override {
        if (!(from <= to)) return E_INVALIDARG;
        std::lock_guard hold(lock);
        all.push_back({ from, to });
        std::sort(all.begin(), all.end());
        // Those that touch are one.
        std::vector<std::pair<double, double>> now;
        for (auto &r : all) if (!now.empty() && r.first <= now.back().second) now.back().second = std::max(now.back().second, r.second); else now.push_back(r);
        all = now;
        return S_OK;
    }
    HRESULT Clear() override { std::lock_guard hold(lock); all.clear(); return S_OK; }
};

// The last picture, for programs that take it themselves.
struct Keeper final : Outlet {
    std::mutex lock;
    media::Frame last;
    bool fresh = false;
    void take(const media::Frame &f) override { std::lock_guard hold(lock); last = f; fresh = true; }
};

enum Happens : DWORD { LOADSTART = 1, ABORT = 4, FAILURE = 5, EMPTIED = 6, PLAY = 8, PAUSE = 9, LOADEDMETADATA = 10, LOADEDDATA = 11, WAITING = 12, PLAYING = 13, CANPLAY = 14, CANPLAYTHROUGH = 15, SEEKING = 16, SEEKED = 17, TIMEUPDATE = 18,
    ENDED = 19, RATECHANGE = 20, DURATIONCHANGE = 21, VOLUMECHANGE = 22, FORMATCHANGE = 1000, BALANCECHANGE = 1003, FRAMESTEPCOMPLETED = 1007, FIRSTFRAMEREADY = 1009, MARKER = 1002 };

class Engine final : public Object<IMFMediaEngineEx> {
    struct Look { std::shared_ptr<media::Feed> feed; int video = -1, sound = -1; };
    Ref<IMFMediaEngineNotify> notify;
    std::shared_ptr<Screen> screen;                     // with a window
    std::shared_ptr<Keeper> keeper;                     // without one
    std::mutex lock;                                    // of all that follows
    Ref<IMFMediaError> error;
    std::u16string url;
    std::vector<std::u16string> sources;
    std::shared_ptr<media::Bytes> given;                // the program's own stream
    std::shared_ptr<Player> player;
    std::shared_ptr<Speaker> speaker;
    Look look;
    std::vector<int> chosen;                            // the program's choice of streams, if it has made one
    uint64_t round = 0;
    uint16_t network = 0, ready = 0;
    bool only_sound, gone = false, paused = true, autoplay = false, loop = false, muted = false, seeking = false, over = false, timing = true;
    double volume = 1, balance = 0, usual = 1, speed = 1, marker = NAN;
    DWORD preload = 0, flags;
    Worker worker, teller;                              // what is done, and what the program hears of it

    template <class F> void on(Worker &w, F f, double after = 0) { AddRef(); auto held = std::make_shared<Ref<Engine>>(this); auto g = [f = std::move(f), held]() mutable { f(); }; if (after > 0) w.after(after, g); else w.post(g); }
    void tell(DWORD event, uintptr_t a = 0, DWORD b = 0) { on(teller, [this, event, a, b] { notify->EventNotify(event, a, b); }); }
    std::shared_ptr<Player> now() { std::lock_guard hold(lock); return player; }
    void sounds() {                                     // under the lock
        if (!speaker) return;
        speaker->volume(muted ? 0 : static_cast<float>(volume));
        speaker->balance(static_cast<float>(std::min(1.0, 1 - balance)), static_cast<float>(std::min(1.0, 1 + balance)));
    }
    void fail(DWORD code, HRESULT r) {
        { std::lock_guard hold(lock); auto *e = new Error; e->SetErrorCode(code); e->SetExtendedErrorCode(r); error = Ref<IMFMediaError>(e); network = 3; ready = 0; }
        tell(FAILURE, code, static_cast<DWORD>(r));
    }
    void drop() {
        std::shared_ptr<Player> old;
        std::shared_ptr<Speaker> quiet;
        { std::lock_guard hold(lock); std::swap(old, player); std::swap(quiet, speaker); round++; ready = 0; look = {}; over = seeking = false; }
        if (screen) screen->clear();
        if (keeper) { std::lock_guard hold(keeper->lock); keeper->last = nullptr; keeper->fresh = false; }
    }
    HRESULT open(const std::u16string &name, std::shared_ptr<media::Bytes> bytes, Look &out) {
        HRESULT r = bytes ? S_OK : open_url(name.c_str(), bytes);
        if (failed(r)) return r;
        out.feed = media::File::open(bytes, narrow(name.c_str()));
        if (!out.feed) return MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
        r = S_OK;
        std::vector<int> choice;
        { std::lock_guard hold(lock); choice = chosen; }
        auto wanted = [&](int t) { return t >= 0 && (static_cast<size_t>(t) >= choice.size() || choice[static_cast<size_t>(t)] != 0); };
        if (!only_sound) out.video = first_track(*out.feed, true, r);
        out.sound = first_track(*out.feed, false, r);
        if (!choice.empty()) for (size_t i = 0; i < out.feed->tracks.size() && i < choice.size(); i++) if (choice[i] == 2 && media::can_decode(out.feed->tracks[i].is->codec_id)) (out.feed->tracks[i].is->codec_type == AVMEDIA_TYPE_VIDEO ? out.video : out.sound) = static_cast<int>(i);
        if (!wanted(out.video)) out.video = -1;
        if (!wanted(out.sound)) out.sound = -1;
        return out.video < 0 && out.sound < 0 ? (failed(r) ? r : MF_E_UNSUPPORTED_BYTESTREAM_TYPE) : S_OK;
    }
    void load() {
        drop();
        std::vector<std::u16string> all;
        std::shared_ptr<media::Bytes> bytes;
        { std::lock_guard hold(lock); if (gone) return; network = 2; error = {}; all = sources; bytes = given; if (!url.empty() || bytes) all = { url }; }
        tell(LOADSTART);
        Look l;
        HRESULT r = E_FAIL;
        for (auto &u : all) if (!failed(r = open(u, bytes, l))) { std::lock_guard hold(lock); url = u; break; }
        if (failed(r)) { fail(4, r); return; }
        std::vector<Player::Line> lines;
        std::shared_ptr<Speaker> s;
        if (l.sound >= 0) { s = std::make_shared<Speaker>(); lines.push_back({ l.sound, s }); }
        if (l.video >= 0) { if (screen) lines.push_back({ l.video, screen }); else lines.push_back({ l.video, keeper }); }
        bool go;
        {
            std::lock_guard hold(lock);
            uint64_t mine_ = ++round;
            look = l;
            speaker = s;
            sounds();
            speed = usual;
            player = std::make_shared<Player>(l.feed, lines, s, [this, mine_](Player::What w, HRESULT e) {
                ULONG n = references.load();
                while (n && !references.compare_exchange_weak(n, n + 1)) {}
                if (!n) return;
                on(worker, [this, mine_, w, e] { { std::lock_guard inside(lock); if (mine_ != round) return; } news(w, e); });
                Release();
            });
            player->rate(speed);
            ready = 4;
            network = 1;
            go = autoplay || !paused;
            paused = !go;
        }
        for (DWORD e : { DWORD(DURATIONCHANGE), DWORD(LOADEDMETADATA), DWORD(LOADEDDATA) }) tell(e);
        if (l.video >= 0) tell(FIRSTFRAMEREADY);
        tell(CANPLAY);
        tell(CANPLAYTHROUGH);
        if (go) { tell(PLAY); now()->play(); }
    }
    void news(Player::What w, HRESULT e) {
        bool again = false;
        switch (w) {
            case Player::STARTED: tell(PLAYING); { std::lock_guard hold(lock); clock(round); } break;
            case Player::PAUSED: tell(FRAMESTEPCOMPLETED); break;
            case Player::STOPPED: break;
            case Player::SEEKED: { std::lock_guard hold(lock); seeking = false; } tell(SEEKED); tell(TIMEUPDATE); break;
            case Player::ENDED: {
                { std::lock_guard hold(lock); again = loop && !paused; over = !again; if (!again) paused = false; }
                tell(TIMEUPDATE);
                if (!again) { tell(ENDED); break; }
                tell(SEEKING);
                auto p = now();
                p->seek(0);
                p->play();
                break;
            }
            case Player::FAILED: fail(3, e); break;
        }
    }
    // The time, four times a second; under the lock.
    void clock(uint64_t of) {
        on(worker, [this, of] {
            auto p = now();
            bool mark = false;
            { std::lock_guard hold(lock); if (of != round || gone || !p || !p->playing()) return; if (!timing) return; if (!std::isnan(marker) && static_cast<double>(p->now()) / SECOND >= marker) { mark = true; marker = NAN; } }
            if (mark) tell(MARKER);
            tell(TIMEUPDATE);
            std::lock_guard hold(lock);
            clock(of);
        }, 0.25);
    }
    HRESULT alive() { std::lock_guard hold(lock); return gone ? MF_E_SHUTDOWN : S_OK; }
public:
    Engine(Ref<IMFMediaEngineNotify> n, HWND w, DWORD flags) : notify(std::move(n)), only_sound(flags & 1), flags(flags) {
        if (w) { screen = std::make_shared<Screen>(); screen->window(w); } else keeper = std::make_shared<Keeper>();
        if (flags & 4) muted = true;
    }
    ~Engine() override { std::shared_ptr<Player> old; std::lock_guard hold(lock); std::swap(old, player); }
    HRESULT GetError(IMFMediaError **out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); *out = Ref<IMFMediaError>(error).give(); return S_OK; }
    HRESULT SetErrorCode(DWORD e) override { std::lock_guard hold(lock); if (e > 5) return E_INVALIDARG; if (!e) { error = {}; return S_OK; } auto *n = new Error; n->SetErrorCode(e); error = Ref<IMFMediaError>(n); return S_OK; }
    HRESULT SetSourceElements(IMFMediaEngineSrcElements *e) override {
        std::vector<std::u16string> all;
        for (DWORD i = 0; e && i < e->GetLength(); i++) { WCHAR *t = nullptr; if (!failed(e->GetURL(i, { &t })) && t) { all.push_back(t); uint64_t a[] = { argument(t) }; call_module("oleaut32.dll", "SysFreeString", "vp", a); } }
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; sources = all; url.clear(); given = nullptr; }
        if (!all.empty()) on(worker, [this] { load(); });
        return S_OK;
    }
    HRESULT SetSource(mbi::wide u) override {
        std::u16string text = u ? u.at : u"";
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; url = text; given = nullptr; }
        if (text.empty()) on(worker, [this] { drop(); { std::lock_guard hold(lock); network = 0; } tell(EMPTIED); }); else on(worker, [this] { load(); });
        return S_OK;
    }
    HRESULT GetCurrentSource(Out<WCHAR *> out) override { std::u16string u; { std::lock_guard hold(lock); u = url; } return give_text(u, out); }
    uint16_t GetNetworkState() override { std::lock_guard hold(lock); return network; }
    DWORD GetPreload() override { return preload; }
    HRESULT SetPreload(DWORD p) override { if (p > 4) return E_INVALIDARG; preload = p; return S_OK; }
    HRESULT ranges(IMFMediaTimeRange **out, double to) { if (!out) return E_POINTER; auto *r = new Ranges; if (to > 0) r->AddRange(0, to); *out = r; return S_OK; }
    HRESULT GetBuffered(IMFMediaTimeRange **out) override { double d = GetDuration(); return ranges(out, std::isfinite(d) ? d : 0); }
    HRESULT GetSeekable(IMFMediaTimeRange **out) override { return GetBuffered(out); }
    HRESULT GetPlayed(IMFMediaTimeRange **out) override { return ranges(out, GetCurrentTime()); }
    HRESULT Load() override { if (HRESULT r = alive()) return r; on(worker, [this] { load(); }); return S_OK; }
    HRESULT CanPlayType(mbi::wide type, DWORD *answer) override {
        if (!answer) return E_POINTER;
        std::string t = type ? narrow(type) : "";
        t = t.substr(0, t.find(';'));
        *answer = 0;                                    // not, maybe, or probably
        for (const char *k : { "video/mp4", "audio/mp4", "audio/x-m4a", "audio/mpeg", "audio/mp3", "audio/wav", "audio/x-wav", "audio/aac", "audio/flac", "video/webm", "audio/webm", "video/x-matroska", "video/avi", "video/ogg", "audio/ogg", "video/quicktime" }) if (t == k) *answer = 1;
        return S_OK;
    }
    uint16_t GetReadyState() override { std::lock_guard hold(lock); return ready; }
    BOOL IsSeeking() override { std::lock_guard hold(lock); return seeking; }
    double GetCurrentTime() override { auto p = now(); return p ? static_cast<double>(p->now()) / SECOND : 0; }
    HRESULT SetCurrentTime(double t) override {
        if (HRESULT r = alive()) return r;
        auto p = now();
        if (!p) return MF_E_INVALIDREQUEST;
        { std::lock_guard hold(lock); seeking = true; over = false; }
        tell(SEEKING);
        p->seek(static_cast<Time>(std::max(t, 0.0) * SECOND));
        { std::lock_guard hold(lock); if (paused) return S_OK; }
        p->play();
        return S_OK;
    }
    HRESULT SetCurrentTimeEx(double t, DWORD) override { return SetCurrentTime(t); }
    double GetStartTime() override { return 0; }
    double GetDuration() override { std::lock_guard hold(lock); return look.feed ? static_cast<double>(look.feed->duration) / SECOND : NAN; }
    BOOL IsPaused() override { std::lock_guard hold(lock); return paused; }
    double GetDefaultPlaybackRate() override { std::lock_guard hold(lock); return usual; }
    HRESULT SetDefaultPlaybackRate(double r) override { if (!IsPlaybackRateSupported(r)) return MF_E_UNSUPPORTED_RATE; { std::lock_guard hold(lock); usual = r; } tell(RATECHANGE); return S_OK; }
    double GetPlaybackRate() override { std::lock_guard hold(lock); return speed; }
    HRESULT SetPlaybackRate(double r) override { if (!IsPlaybackRateSupported(r)) return MF_E_UNSUPPORTED_RATE; { std::lock_guard hold(lock); speed = r; } if (auto p = now()) p->rate(r); tell(RATECHANGE); return S_OK; }
    BOOL IsPlaybackRateSupported(double r) override { return r >= 0.1 && r <= 8; }
    BOOL IsEnded() override { std::lock_guard hold(lock); return over; }
    BOOL GetAutoPlay() override { std::lock_guard hold(lock); return autoplay; }
    HRESULT SetAutoPlay(BOOL on) override { std::lock_guard hold(lock); autoplay = on; return S_OK; }
    BOOL GetLoop() override { std::lock_guard hold(lock); return loop; }
    HRESULT SetLoop(BOOL on) override { std::lock_guard hold(lock); loop = on; return S_OK; }
    HRESULT Play() override {
        std::shared_ptr<Player> p;
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; paused = false; over = false; p = player; }
        // Before it is loaded this is only a wish.
        if (p) { tell(PLAY); p->play(); }
        return S_OK;
    }
    HRESULT Pause() override {
        std::shared_ptr<Player> p;
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; if (paused) return S_OK; paused = true; p = player; }
        if (p) p->pause();
        tell(TIMEUPDATE);
        tell(PAUSE);
        return S_OK;
    }
    BOOL GetMuted() override { std::lock_guard hold(lock); return muted; }
    HRESULT SetMuted(BOOL on) override { { std::lock_guard hold(lock); muted = on; sounds(); } tell(VOLUMECHANGE); return S_OK; }
    double GetVolume() override { std::lock_guard hold(lock); return volume; }
    HRESULT SetVolume(double v) override { if (!(v >= 0 && v <= 1)) return E_INVALIDARG; { std::lock_guard hold(lock); volume = v; sounds(); } tell(VOLUMECHANGE); return S_OK; }
    double GetBalance() override { std::lock_guard hold(lock); return balance; }
    HRESULT SetBalance(double b) override { if (!(b >= -1 && b <= 1)) return E_INVALIDARG; { std::lock_guard hold(lock); balance = b; sounds(); } tell(BALANCECHANGE); return S_OK; }
    BOOL HasVideo() override { std::lock_guard hold(lock); return look.video >= 0; }
    BOOL HasAudio() override { std::lock_guard hold(lock); return look.sound >= 0; }
    const AVCodecParameters *picture() { return look.video >= 0 ? look.feed->tracks[static_cast<size_t>(look.video)].is.get() : nullptr; }      // under the lock
    HRESULT GetNativeVideoSize(DWORD *w, DWORD *h) override { std::lock_guard hold(lock); auto *p = picture(); if (!p) return MF_E_INVALIDREQUEST; if (w) *w = static_cast<DWORD>(p->width); if (h) *h = static_cast<DWORD>(p->height); return S_OK; }
    HRESULT GetVideoAspectRatio(DWORD *x, DWORD *y) override {
        std::lock_guard hold(lock);
        auto *p = picture();
        if (!p) return MF_E_INVALIDREQUEST;
        uint64_t a = static_cast<uint64_t>(p->width), b = static_cast<uint64_t>(p->height);
        if (p->sample_aspect_ratio.num > 0 && p->sample_aspect_ratio.den > 0) { a *= static_cast<uint64_t>(p->sample_aspect_ratio.num); b *= static_cast<uint64_t>(p->sample_aspect_ratio.den); }
        uint64_t g = std::gcd(a, b);
        if (g) { a /= g; b /= g; }
        if (x) *x = static_cast<DWORD>(a);
        if (y) *y = static_cast<DWORD>(b);
        return S_OK;
    }
    HRESULT Shutdown() override {
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; gone = true; }
        drop();
        return S_OK;
    }
    HRESULT TransferVideoFrame(IUnknown *to, const NormalizedRect *from, const RECT *where, const DWORD *border) override {
        if (!to) return E_POINTER;
        if (!keeper) return MF_E_INVALIDREQUEST;
        media::Frame f;
        { std::lock_guard hold(keeper->lock); f = keeper->last; }
        return f ? draw_into(to, f, from, where, border) : MF_E_INVALIDREQUEST;
    }
    HRESULT OnVideoStreamTick(int64_t *t) override {
        if (!t) return E_POINTER;
        if (!keeper) return MF_E_INVALIDREQUEST;
        std::lock_guard hold(keeper->lock);
        if (!keeper->last || !keeper->fresh) return S_FALSE;
        keeper->fresh = false;
        *t = keeper->last->pts;
        return S_OK;
    }
    HRESULT SetSourceFromByteStream(IMFByteStream *s, mbi::wide u) override {
        if (!s) return E_POINTER;
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; url = u ? u.at : u""; given = bytes_of(s); }
        on(worker, [this] { load(); });
        return S_OK;
    }
    HRESULT GetStatistics(DWORD, Out<PropValue> v) override { if (!v) return E_POINTER; *v = {}; v->vt = VT_UI4; return S_OK; }
    HRESULT UpdateVideoStream(const NormalizedRect *from, const RECT *where, const DWORD *border) override { if (!screen) return MF_E_INVALIDREQUEST; if (border) screen->border((*border & 0xFF) << 16 | (*border & 0xFF00) | (*border >> 16 & 0xFF)); screen->place(from, where); return S_OK; }
    HRESULT FrameStep(BOOL forward) override { if (!forward) return MF_E_INVALIDREQUEST; auto p = now(); if (!p) return MF_E_INVALIDREQUEST; { std::lock_guard hold(lock); paused = true; } p->step(1); return S_OK; }
    HRESULT GetResourceCharacteristics(DWORD *f) override { if (!f) return E_POINTER; *f = 2; return S_OK; }        // it can seek
    HRESULT GetPresentationAttribute(const GUID &key, Out<PropValue> v) override { if (!v) return E_POINTER; *v = {}; std::lock_guard hold(lock); if (!look.feed) return MF_E_INVALIDREQUEST; if (!(key == MF_PD_DURATION)) return MF_E_ATTRIBUTENOTFOUND; v->vt = VT_UI8; v->i64 = look.feed->duration; return S_OK; }
    HRESULT GetNumberOfStreams(DWORD *n) override { if (!n) return E_POINTER; std::lock_guard hold(lock); if (!look.feed) return MF_E_INVALIDREQUEST; *n = static_cast<DWORD>(look.feed->tracks.size()); return S_OK; }
    HRESULT GetStreamAttribute(DWORD i, const GUID &key, Out<PropValue> v) override {
        if (!v) return E_POINTER;
        *v = {};
        std::shared_ptr<media::Feed> f;
        { std::lock_guard hold(lock); f = look.feed; }
        if (!f) return MF_E_INVALIDREQUEST;
        if (i >= f->tracks.size()) return MF_E_INVALIDSTREAMNUMBER;
        if (key == MF_SD_LANGUAGE && !f->tracks[i].language.empty()) { v->vt = VT_LPWSTR; v->pointer = task_text(widen(f->tracks[i].language)); return S_OK; }
        return type_of(f->tracks[i])->GetItem(key, v);
    }
    HRESULT GetStreamSelection(DWORD i, BOOL *on) override { if (!on) return E_POINTER; std::lock_guard hold(lock); if (!look.feed || i >= look.feed->tracks.size()) return MF_E_INVALIDSTREAMNUMBER; *on = i < chosen.size() ? chosen[i] != 0 : static_cast<int>(i) == look.video || static_cast<int>(i) == look.sound; return S_OK; }
    HRESULT SetStreamSelection(DWORD i, BOOL on) override {
        std::lock_guard hold(lock);
        if (!look.feed || i >= look.feed->tracks.size()) return MF_E_INVALIDSTREAMNUMBER;
        if (chosen.empty()) for (size_t k = 0; k < look.feed->tracks.size(); k++) chosen.push_back(static_cast<int>(k) == look.video || static_cast<int>(k) == look.sound ? 2 : 0);
        // Only one of each kind is played.
        if (on) for (size_t k = 0; k < chosen.size(); k++) if (look.feed->tracks[k].is->codec_type == look.feed->tracks[i].is->codec_type) chosen[k] = 0;
        chosen[i] = on ? 2 : 0;
        return S_OK;
    }
    HRESULT ApplyStreamSelections() override {
        if (HRESULT r = alive()) return r;
        double at = GetCurrentTime();
        on(worker, [this, at] { load(); if (auto p = now()) p->seek(static_cast<Time>(at * SECOND)); });
        return S_OK;
    }
    HRESULT IsProtected(BOOL *is) override { if (!is) return E_POINTER; *is = 0; return S_OK; }
    HRESULT InsertVideoEffect(IUnknown *, BOOL optional) override { return optional ? S_OK : MF_E_TOPO_UNSUPPORTED; }
    HRESULT InsertAudioEffect(IUnknown *, BOOL optional) override { return optional ? S_OK : MF_E_TOPO_UNSUPPORTED; }
    HRESULT RemoveAllEffects() override { return S_OK; }
    HRESULT SetTimelineMarkerTimer(double t) override { std::lock_guard hold(lock); marker = t; return S_OK; }
    HRESULT GetTimelineMarkerTimer(double *t) override { if (!t) return E_POINTER; std::lock_guard hold(lock); *t = marker; return S_OK; }
    HRESULT CancelTimelineMarkerTimer() override { std::lock_guard hold(lock); marker = NAN; return S_OK; }
    BOOL IsStereo3D() override { return 0; }
    HRESULT GetStereo3DFramePackingMode(DWORD *m) override { if (!m) return E_POINTER; *m = 0; return S_OK; }
    HRESULT SetStereo3DFramePackingMode(DWORD) override { return S_OK; }
    HRESULT GetStereo3DRenderMode(DWORD *m) override { if (!m) return E_POINTER; *m = 0; return S_OK; }
    HRESULT SetStereo3DRenderMode(DWORD) override { return S_OK; }
    HRESULT EnableWindowlessSwapchainMode(BOOL on) override { return on ? E_NOTIMPL : S_OK; }
    HRESULT GetVideoSwapchainHandle(Out<HANDLE> h) override { if (!h) return E_POINTER; *h = 0; return E_NOTIMPL; }
    HRESULT EnableHorizontalMirrorMode(BOOL on) override { return on ? E_NOTIMPL : S_OK; }
    HRESULT GetAudioStreamCategory(UINT *c) override { if (!c) return E_POINTER; *c = 0; return S_OK; }
    HRESULT SetAudioStreamCategory(UINT) override { return S_OK; }
    HRESULT GetAudioEndpointRole(UINT *r) override { if (!r) return E_POINTER; *r = 1; return S_OK; }
    HRESULT SetAudioEndpointRole(UINT) override { return S_OK; }
    HRESULT GetRealTimeMode(BOOL *on) override { if (!on) return E_POINTER; *on = (flags & 8) != 0; return S_OK; }
    HRESULT SetRealTimeMode(BOOL) override { return S_OK; }
    HRESULT EnableTimeUpdateTimer(BOOL on) override { std::lock_guard hold(lock); timing = on; if (on && player && player->playing()) clock(round); return S_OK; }
};

class EngineFactory final : public Object<IMFMediaEngineClassFactory> {
    HRESULT CreateInstance(DWORD flags, IMFAttributes *a, IMFMediaEngine **out) override {
        if (!out || !a) return E_POINTER;
        *out = nullptr;
        auto n = get_object<IMFMediaEngineNotify>(a, MF_MEDIA_ENGINE_CALLBACK);
        if (!n) return MF_E_ATTRIBUTENOTFOUND;
        if (!ff::open()) return E_FAIL;
        *out = new Engine(n, get_u64(a, MF_MEDIA_ENGINE_PLAYBACK_HWND), flags);
        return S_OK;
    }
    HRESULT CreateTimeRange(IMFMediaTimeRange **out) override { return hand(out, static_cast<IMFMediaTimeRange *>(new Ranges)); }
    HRESULT CreateError(IMFMediaError **out) override { return hand(out, static_cast<IMFMediaError *>(new Error)); }
};
HRESULT make_engine_factory(const GUID &iid, mbi::any out) { return answer(new EngineFactory, iid, out); }
