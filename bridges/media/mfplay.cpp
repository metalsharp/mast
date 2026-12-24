// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// MFPlay: a player of files with a window, in one object. From Microsoft's documentation of mfplay.h. Its events come on
// the thread that made the player, by its messages, unless the program wants them from any.
#include "engine.hpp"
#include <algorithm>
#include "media.hpp"

using media::SECOND, media::Time;
enum : DWORD { PLAY = 0, PAUSE, STOP, POSITION_SET, RATE_SET, ITEM_CREATED, ITEM_SET, FRAME_STEP, ITEM_CLEARED, MF_EVENT, FAILURE, ENDED };
enum : DWORD { EMPTY = 0, STOPPED, PLAYING, PAUSED, GONE };
constexpr HRESULT MF_E_NOT_READY = MF_E_INVALIDREQUEST;

class Item final : public Object<IMFPMediaItem> {
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A16");
    std::mutex lock;
    Ref<IMFPMediaPlayer> player;                        // that of the program's which made it
    std::u16string url;
    Ref<IUnknown> object;
    std::shared_ptr<media::Feed> feed;
    int video = -1, sound = -1;
    uintptr_t user = 0;
    Time from = 0, to = 0;
    bool video_on = true, sound_on = true;
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    HRESULT GetMediaPlayer(IMFPMediaPlayer **out) override { return lend(out, player); }
    HRESULT GetURL(Out<WCHAR *> out) override { if (!out) return E_POINTER; if (url.empty()) { *out = nullptr; return MF_E_NOT_FOUND; } *out = task_text(url); return S_OK; }
    HRESULT GetObject(IUnknown **out) override { return lend(out, object, MF_E_NOT_FOUND); }
    HRESULT GetUserData(Out<uintptr_t> u) override { if (!u) return E_POINTER; *u = user; return S_OK; }
    HRESULT SetUserData(uintptr_t u) override { user = u; return S_OK; }
    static HRESULT place(const GUID *type, const PropValue *v, Time &t) { if (!type || !v || v->vt == VT_EMPTY) return S_OK; if (!(*type == GUID_NULL)) return MF_E_UNSUPPORTED_TIME_FORMAT; if ((v->vt != VT_I8 && v->vt != VT_UI8) || v->i64 < 0) return E_INVALIDARG; t = v->i64; return S_OK; }
    static void give(GUID *type, Out<PropValue> v, Time t) { if (type) *type = GUID_NULL; if (v) { *v = {}; if (t) { v->vt = VT_I8; v->i64 = t; } } }
    HRESULT GetStartStopPosition(GUID *a, Out<PropValue> start, GUID *b, Out<PropValue> stop) override { std::lock_guard hold(lock); give(a, start, from); give(b, stop, to); return S_OK; }
    HRESULT SetStartStopPosition(const GUID *a, const PropValue *start, const GUID *b, const PropValue *stop) override { std::lock_guard hold(lock); HRESULT r = place(a, start, from); return failed(r) ? r : place(b, stop, to); }
    HRESULT HasVideo(BOOL *has, BOOL *on) override { if (has) *has = video >= 0; if (on) *on = video >= 0 && video_on; return S_OK; }
    HRESULT HasAudio(BOOL *has, BOOL *on) override { if (has) *has = sound >= 0; if (on) *on = sound >= 0 && sound_on; return S_OK; }
    HRESULT IsProtected(BOOL *is) override { if (!is) return E_POINTER; *is = 0; return S_OK; }
    HRESULT GetDuration(const GUID &type, Out<PropValue> v) override { if (!v) return E_POINTER; if (!(type == GUID_NULL)) return MF_E_UNSUPPORTED_TIME_FORMAT; *v = {}; v->vt = VT_UI8; v->i64 = feed->duration; return S_OK; }
    HRESULT GetNumberOfStreams(DWORD *n) override { if (!n) return E_POINTER; *n = static_cast<DWORD>(feed->tracks.size()); return S_OK; }
    HRESULT GetStreamSelection(DWORD i, BOOL *on) override { if (!on) return E_POINTER; if (i >= feed->tracks.size()) return MF_E_INVALIDSTREAMNUMBER; int k = static_cast<int>(i); *on = (k == video && video_on) || (k == sound && sound_on); return S_OK; }
    HRESULT SetStreamSelection(DWORD i, BOOL on) override {
        if (i >= feed->tracks.size()) return MF_E_INVALIDSTREAMNUMBER;
        int k = static_cast<int>(i);
        bool picture = feed->tracks[i].is->codec_type == AVMEDIA_TYPE_VIDEO;
        int &now = picture ? video : sound;
        if (on && !media::can_decode(feed->tracks[i].is->codec_id)) return MF_E_TOPO_CODEC_NOT_FOUND;
        if (on) now = k;
        if (now == k) (picture ? video_on : sound_on) = on;
        return S_OK;
    }
    HRESULT GetStreamAttribute(DWORD i, const GUID &key, Out<PropValue> v) override { if (!v) return E_POINTER; *v = {}; return i < feed->tracks.size() ? type_of(feed->tracks[i])->GetItem(key, v) : MF_E_INVALIDSTREAMNUMBER; }
    HRESULT GetPresentationAttribute(const GUID &key, Out<PropValue> v) override { return key == MF_PD_DURATION ? GetDuration(GUID_NULL, v) : MF_E_ATTRIBUTENOTFOUND; }
    HRESULT GetCharacteristics(DWORD *f) override { if (!f) return E_POINTER; *f = 2 | 4; return S_OK; }       // it can seek and pause
    HRESULT SetStreamSink(DWORD, IUnknown *) override { return E_NOTIMPL; }
    HRESULT GetMetadata(Out<void *> store) override { if (store) *store = nullptr; return E_NOTIMPL; }
};

class FilePlayer final : public Object<IMFPMediaPlayer> {
    std::shared_ptr<Screen> screen = std::make_shared<Screen>();
    Ref<IMFPMediaPlayerCallback> callback;
    std::mutex lock;
    Ref<Item> item;
    std::shared_ptr<Player> player;
    std::shared_ptr<Speaker> speaker;
    DWORD state = EMPTY, aspect = 1, border = 0;
    float volume = 1, balance = 0, speed = 1;
    bool mute = false, waits_for_play = false, stepping = false;
    uint64_t round = 0;
    Worker worker;
    struct News { PlayEvent event; Ref<IMFPMediaItem> item; };
    std::deque<News> news;
    std::unique_ptr<OwnWindow> window;                  // where the events come out

    bool hold_on() { ULONG n = references.load(); while (n && !references.compare_exchange_weak(n, n + 1)) {} return n; }
    void deliver() {
        for (;;) {
            News n;
            { std::lock_guard hold(lock); if (news.empty()) return; n = news.front(); news.pop_front(); }
            // Fields of a structure, whose kinds the program's side doesn't see.
            n.event.player = shown(static_cast<IMFPMediaPlayer *>(this));
            n.event.item = shown(n.item.get());
            callback->OnMediaPlayerEvent({ &n.event });
        }
    }
    void tell(DWORD type, HRESULT status = S_OK, Ref<Item> of = {}, uintptr_t more = 0) {
        if (!callback) return;
        {
            std::lock_guard hold(lock);
            News n;
            if (!of && type != ITEM_CREATED) of = item;
            if (of) { of->AddRef(); n.item = Ref<IMFPMediaItem>(of.get()); }
            n.event = { type, status, nullptr, state, nullptr, nullptr, more };
            news.push_back(n);
        }
        if (window) { window->post(0x8000); return; }
        AddRef();
        worker.post([this, held = std::make_shared<Ref<FilePlayer>>(this)] { deliver(); });
    }
    void sounds() { if (speaker) { speaker->volume(mute ? 0 : volume); speaker->balance(std::min(1.0f, 1 - balance), std::min(1.0f, 1 + balance)); } }
    void set(DWORD s) { std::lock_guard hold(lock); if (state != GONE) state = s; }
    void drop() {
        std::shared_ptr<Player> old;
        Ref<Item> gone;
        std::lock_guard hold(lock);
        std::swap(old, player);
        std::swap(gone, item);
        speaker = nullptr;
        round++;
    }
    std::shared_ptr<Player> now() { std::lock_guard hold(lock); return player; }
    void heard(Player::What w, HRESULT r) {
        switch (w) {
            case Player::STARTED: set(PLAYING); { std::lock_guard hold(lock); if (!waits_for_play) break; waits_for_play = false; } tell(PLAY); break;
            case Player::PAUSED: { bool stepped; { std::lock_guard hold(lock); stepped = stepping; stepping = false; } set(PAUSED); tell(stepped ? FRAME_STEP : PAUSE); break; }
            case Player::STOPPED: set(STOPPED); tell(STOP); break;
            case Player::SEEKED: tell(POSITION_SET); break;
            case Player::ENDED: set(STOPPED); tell(ENDED); break;
            case Player::FAILED: tell(FAILURE, r); break;
        }
    }
    HRESULT create(std::shared_ptr<media::Feed> feed, HRESULT r, std::u16string url, IUnknown *object, uintptr_t user, BOOL sync, IMFPMediaItem **out) {
        Ref<Item> i(new Item);
        AddRef();
        i->player = Ref<IMFPMediaPlayer>(this);
        i->url = std::move(url);
        i->object = Ref<IUnknown>::share(object);
        i->user = user;
        i->feed = feed;
        if (feed) {
            HRESULT e = MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
            i->video = first_track(*feed, true, e);
            i->sound = first_track(*feed, false, e);
            r = i->video < 0 && i->sound < 0 ? e : S_OK;
        }
        if (sync) { if (failed(r) || !out) return failed(r) ? r : E_POINTER; *out = Ref<Item>(i).give(); return S_OK; }
        if (failed(r)) i = {};
        tell(ITEM_CREATED, r, i, user);
        return S_OK;
    }
    HRESULT alive() { std::lock_guard hold(lock); return state == GONE ? MF_E_SHUTDOWN : S_OK; }
public:
    FilePlayer(HWND w, DWORD options, IMFPMediaPlayerCallback *c) : callback(Ref<IMFPMediaPlayerCallback>::share(c)) {
        screen->window(w);
        if (c && !(options & 1)) window = std::make_unique<OwnWindow>(u"MFPlay", 0, MESSAGES_ONLY, [this](HWND, UINT m, uintptr_t, intptr_t, intptr_t &) { if (m != 0x8000) return false; if (hold_on()) { deliver(); Release(); } return true; });
    }
    ~FilePlayer() override { drop(); }
    HRESULT Play() override { auto p = now(); if (!p) return alive() ? MF_E_SHUTDOWN : MF_E_NOT_READY; { std::lock_guard hold(lock); waits_for_play = true; } p->play(); return S_OK; }
    HRESULT Pause() override { auto p = now(); if (!p) return alive() ? MF_E_SHUTDOWN : MF_E_NOT_READY; { std::lock_guard hold(lock); if (state == STOPPED) return MF_E_INVALIDREQUEST; } p->pause(); return S_OK; }
    HRESULT Stop() override { auto p = now(); if (!p) return alive() ? MF_E_SHUTDOWN : MF_E_NOT_READY; p->stop(); return S_OK; }
    HRESULT FrameStep() override { auto p = now(); if (!p) return alive() ? MF_E_SHUTDOWN : MF_E_NOT_READY; { std::lock_guard hold(lock); stepping = true; } p->step(1); return S_OK; }
    HRESULT SetPosition(const GUID &type, const PropValue *v) override {
        if (!v) return E_POINTER;
        if (!(type == GUID_NULL)) return MF_E_UNSUPPORTED_TIME_FORMAT;
        if ((v->vt != VT_I8 && v->vt != VT_UI8) || v->i64 < 0) return E_INVALIDARG;
        auto p = now();
        if (!p) return MF_E_NOT_READY;
        if (p->feed().duration && v->i64 > p->feed().duration) return MF_E_OUT_OF_RANGE;
        p->seek(v->i64);
        return S_OK;
    }
    HRESULT GetPosition(const GUID &type, Out<PropValue> v) override { if (!v) return E_POINTER; *v = {}; if (!(type == GUID_NULL)) return MF_E_UNSUPPORTED_TIME_FORMAT; auto p = now(); if (!p) return MF_E_NOT_READY; v->vt = VT_UI8; v->i64 = p->now(); return S_OK; }
    HRESULT GetDuration(const GUID &type, Out<PropValue> v) override { Ref<Item> i; { std::lock_guard hold(lock); i = item; } return i ? i->GetDuration(type, v) : MF_E_NOT_READY; }
    HRESULT SetRate(float r) override {
        if (r == 0.0f) return E_INVALIDARG;
        if (!(r >= 0.1f && r <= 8)) return MF_E_OUT_OF_RANGE;
        { std::lock_guard hold(lock); speed = r; }
        if (auto p = now()) p->rate(static_cast<double>(r));
        uint32_t bits;
        memcpy(&bits, &r, 4);
        tell(RATE_SET, S_OK, {}, bits);
        return S_OK;
    }
    HRESULT GetRate(float *r) override { if (!r) return E_POINTER; std::lock_guard hold(lock); *r = speed; return S_OK; }
    HRESULT GetSupportedRates(BOOL forward, float *slowest, float *fastest) override { if (!forward) return MF_E_UNSUPPORTED_RATE; if (slowest) *slowest = 0.1f; if (fastest) *fastest = 8; return S_OK; }
    HRESULT GetState(DWORD *s) override { if (!s) return E_POINTER; std::lock_guard hold(lock); *s = state; return S_OK; }
    HRESULT CreateMediaItemFromURL(mbi::wide url, BOOL sync, uintptr_t user, IMFPMediaItem **out) override {
        if (!url) return E_POINTER;
        if (out) *out = nullptr;
        if (HRESULT r = alive()) return r;
        std::u16string name = url.at;
        if (!sync) { AddRef(); worker.post([this, name, user, held = std::make_shared<Ref<FilePlayer>>(this)] { from_url(name, user, 0, nullptr); }); return S_OK; }
        return from_url(name, user, 1, out);
    }
    HRESULT from_url(const std::u16string &name, uintptr_t user, BOOL sync, IMFPMediaItem **out) {
        std::shared_ptr<media::Bytes> bytes;
        std::shared_ptr<media::Feed> feed;
        HRESULT r = open_url(name.c_str(), bytes);
        if (!failed(r) && !(feed = media::File::open(bytes, narrow(name.c_str())))) r = MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
        return create(feed, r, name, nullptr, user, sync, out);
    }
    HRESULT CreateMediaItemFromObject(IUnknown *o, BOOL sync, uintptr_t user, IMFPMediaItem **out) override {
        if (!o) return E_POINTER;
        if (out) *out = nullptr;
        if (HRESULT r = alive()) return r;
        HRESULT r = MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
        std::shared_ptr<media::Feed> feed;
        if (auto s = query<IMFMediaSource>(o)) feed = feed_of(s.get(), r);
        else if (auto b = query<IMFByteStream>(o)) feed = media::File::open(bytes_of(b.get()), "");
        else if (auto i = query<IStream>(o)) feed = media::File::open(bytes_of(i.get()), "");
        return create(feed, r, u"", o, user, sync, out);
    }
    HRESULT SetMediaItem(IMFPMediaItem *next) override {
        auto i = mine<Item>(next);
        if (!i) return E_INVALIDARG;
        if (HRESULT r = alive()) return r;
        drop();
        std::vector<Player::Line> lines;
        std::shared_ptr<Speaker> s;
        if (i->sound >= 0 && i->sound_on) { s = std::make_shared<Speaker>(); lines.push_back({ i->sound, s }); }
        if (i->video >= 0 && i->video_on && screen->window()) lines.push_back({ i->video, screen });
        if (lines.empty()) return MF_E_TOPO_UNSUPPORTED;
        {
            std::lock_guard hold(lock);
            uint64_t mine_ = ++round;
            speaker = s;
            sounds();
            player = std::make_shared<Player>(i->feed, lines, s, [this, mine_](Player::What w, HRESULT e) { if (!hold_on()) return; bool on; { std::lock_guard inside(lock); on = mine_ == round; } if (on) heard(w, e); Release(); });
            player->rate(static_cast<double>(speed));
            if (i->from) player->seek(i->from);
            item = i;
            state = STOPPED;
        }
        tell(ITEM_SET, S_OK, i);
        return S_OK;
    }
    HRESULT ClearMediaItem() override { if (HRESULT r = alive()) return r; Ref<Item> old; { std::lock_guard hold(lock); old = item; } drop(); set(EMPTY); screen->clear(); tell(ITEM_CLEARED, S_OK, old); return S_OK; }
    HRESULT GetMediaItem(IMFPMediaItem **out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); *out = Ref<Item>(item).give(); return *out ? S_OK : MF_E_NOT_FOUND; }
    HRESULT GetVolume(float *v) override { if (!v) return E_POINTER; std::lock_guard hold(lock); *v = volume; return S_OK; }
    HRESULT SetVolume(float v) override { if (!(v >= 0 && v <= 1)) return E_INVALIDARG; std::lock_guard hold(lock); volume = v; sounds(); return S_OK; }
    HRESULT GetBalance(float *b) override { if (!b) return E_POINTER; std::lock_guard hold(lock); *b = balance; return S_OK; }
    HRESULT SetBalance(float b) override { if (!(b >= -1 && b <= 1)) return E_INVALIDARG; std::lock_guard hold(lock); balance = b; sounds(); return S_OK; }
    HRESULT GetMute(BOOL *m) override { if (!m) return E_POINTER; std::lock_guard hold(lock); *m = mute; return S_OK; }
    HRESULT SetMute(BOOL m) override { std::lock_guard hold(lock); mute = m; sounds(); return S_OK; }
    HRESULT GetNativeVideoSize(SIZE *size, SIZE *shape) override {
        if (!size && !shape) return E_POINTER;
        std::lock_guard hold(lock);
        if (!item || item->video < 0) return MF_E_INVALIDREQUEST;
        auto *p = item->feed->tracks[static_cast<size_t>(item->video)].is.get();
        SIZE s = { p->width, p->height }, a = s;
        if (p->sample_aspect_ratio.num > 0 && p->sample_aspect_ratio.den > 0) a.cx = static_cast<LONG>(int64_t(s.cx) * p->sample_aspect_ratio.num / p->sample_aspect_ratio.den);
        if (size) *size = s;
        if (shape) *shape = a;
        return S_OK;
    }
    HRESULT GetIdealVideoSize(SIZE *least, SIZE *most) override { if (!least && !most) return E_POINTER; if (least) *least = { 1, 1 }; if (most) *most = { 16384, 16384 }; return S_OK; }
    HRESULT SetVideoSourceRect(const NormalizedRect *r) override { if (!r) return E_POINTER; if (!(r->left >= 0 && r->top >= 0 && r->right <= 1 && r->bottom <= 1 && r->left < r->right && r->top < r->bottom)) return E_INVALIDARG; screen->place(r, nullptr); return S_OK; }
    HRESULT GetVideoSourceRect(NormalizedRect *r) override { if (!r) return E_POINTER; RECT t{}; screen->placed(*r, t); return S_OK; }
    HRESULT SetAspectRatioMode(DWORD m) override { if (m & ~7u) return E_INVALIDARG; aspect = m; screen->keep_shape(m & 1); return S_OK; }
    HRESULT GetAspectRatioMode(DWORD *m) override { if (!m) return E_POINTER; *m = aspect; return S_OK; }
    HRESULT GetVideoWindow(Out<HWND> w) override { if (!w) return E_POINTER; *w = screen->window(); return S_OK; }
    HRESULT UpdateVideo() override { screen->repaint(); return S_OK; }
    HRESULT SetBorderColor(DWORD c) override { border = c; screen->border(c); return S_OK; }
    HRESULT GetBorderColor(DWORD *c) override { if (!c) return E_POINTER; *c = border; return S_OK; }
    HRESULT InsertEffect(IUnknown *, BOOL optional) override { return optional ? S_OK : MF_E_TOPO_UNSUPPORTED; }
    HRESULT RemoveEffect(IUnknown *) override { return MF_E_NOT_FOUND; }
    HRESULT RemoveAllEffects() override { return S_OK; }
    HRESULT Shutdown() override {
        if (HRESULT r = alive()) return r;
        drop();
        std::deque<News> old;
        std::lock_guard hold(lock);
        state = GONE;
        old.swap(news);
        return S_OK;
    }
};

static HRESULT MFPCreateMediaPlayer(mbi::wide url, BOOL start, DWORD options, IMFPMediaPlayerCallback *callback, HWND window, IMFPMediaPlayer **out) {
    if (out) *out = nullptr;
    if (!out && !url) return E_INVALIDARG;
    if (!ff::open()) return E_FAIL;
    Ref<FilePlayer> p(new FilePlayer(window, options, callback));
    if (url) {
        IMFPMediaItem *i = nullptr;
        HRESULT r = p->CreateMediaItemFromURL(url, 1, 0, &i);
        if (failed(r)) return r;
        r = p->SetMediaItem(i);
        i->Release();
        if (failed(r)) return r;
        if (start) p->Play();
    }
    if (out) *out = p.give(); else p.give();            // one that nothing holds plays on by itself
    return S_OK;
}
extern const std::vector<mbi_export> play_exports = { MBI_EXPORT(MFPCreateMediaPlayer, MFPCreateMediaPlayer) };
