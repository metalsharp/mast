// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectShow's filter graph manager: which filters there are and how they are connected, their states, the clock, events,
// and seeking. From Microsoft's documentation of "The Filter Graph and Its Components", "Intelligent Connect" and "Event
// Notification in DirectShow", and of each method.
#include "filters.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>

using media::SECOND, media::Time;
namespace {
constexpr HRESULT E_ABORT = hr(0x80004004), VFW_S_DUPLICATE_NAME = 0x0004022D, VFW_S_VIDEO_NOT_RENDERED = 0x00040257, VFW_S_AUDIO_NOT_RENDERED = 0x00040258, VFW_E_NO_TIME_FORMAT = hr(0x8004022C);

bool is_out(IPin *p) { int32_t d = 0; return !failed(p->QueryDirection({ &d })) && d == 1; }
Ref<IPin> peer_of(IPin *p) { IPin *o = nullptr; return !failed(p->ConnectedTo(&o)) ? Ref<IPin>(o) : Ref<IPin>(); }
std::vector<Ref<IPin>> pins_of(IBaseFilter *f, bool out) {
    std::vector<Ref<IPin>> all;
    IEnumPins *e = nullptr;
    if (failed(f->EnumPins(&e)) || !e) return all;
    Ref<IEnumPins> held(e);
    for (;;) {
        IPin *p = nullptr;
        ULONG n = 0;
        if (e->Next(1, { &p }, { &n }) != S_OK || !p) return all;
        Ref<IPin> pin(p);
        if (is_out(p) == out) all.push_back(pin);
    }
}
Ref<IBaseFilter> filter_of(IPin *p) { PinInfo i{}; return !failed(p->QueryPinInfo({ &i })) ? Ref<IBaseFilter>(i.filter) : Ref<IBaseFilter>(); }

class Graph final : public Object<IFilterGraph2, IMediaControl, IMediaEventEx, IMediaEventSink, IMediaPosition, IMediaSeeking, IBasicAudio, IMediaFilter> {
    struct Entry { Ref<IBaseFilter> filter; std::u16string name; };
    std::recursive_mutex lock;                          // of what the program does with the graph; no stream's thread takes it
    std::vector<Entry> all;
    std::atomic<DWORD> state{ STOPPED };
    Ref<IReferenceClock> clock;
    bool chosen = false;                                // the program has said which clock, or none
    // Where the stream is: its beginning in the file, and how far it was when it paused.
    Time from = 0, until = 0, begun = 0, passed = 0;
    double rate = 1;
    VideoFace face{ static_cast<IFilterGraph2 *>(this), [this](Showing &s) { return find([&](IBaseFilter *f) { return showing(f, s); }); } };

    // Events, which streams' threads bring.
    std::mutex events;
    std::condition_variable told;
    struct Event { LONG code; intptr_t a, b; };
    std::deque<Event> queue;
    HANDLE signal = 0;
    HWND window = 0;
    LONG message = 0, quiet = 0;
    intptr_t data = 0;
    std::vector<LONG> raw;                              // whose default handling the program has cancelled
    int renderers = 0, finished = 0;
    bool completed = false;

    template <class F> bool find(F f) { std::lock_guard hold(lock); for (auto &e : all) if (f(e.filter.get())) return true; return false; }
    void tell(LONG code, intptr_t a, intptr_t b) {      // with `events` held
        if (quiet & 1) return;                          // AM_MEDIAEVENT_NONOTIFY
        queue.push_back({ code, a, b });
        kernel("SetEvent", "ik", signal.value);
        told.notify_all();
        if (window && message) user("PostMessageW", "ikIZz", window.value, static_cast<DWORD>(message), 0, data);
    }
    void anew() {                                       // the end that was told is no longer true
        std::lock_guard hold(events);
        finished = 0;
        completed = false;
        std::erase_if(queue, [](auto &e) { return e.code == EC_COMPLETE; });
        if (queue.empty()) kernel("ResetEvent", "ik", signal.value);
    }
    Time now() { Time t = 0; if (clock) clock->GetTime({ &t }); else t = clock_now(); return t; }
    Time stream() { return state == RUNNING ? std::max<Time>(now() - begun, 0) : passed; }
    Time length() { Time t = 0; find([&](IBaseFilter *f) { if (auto d = feed_of_filter(f)) t = std::max(t, d->duration); return false; }); return t; }
    Time position() { std::lock_guard hold(lock); Time end = until ? until : length(), t = from + static_cast<Time>(static_cast<double>(stream()) * rate); return end ? std::min(t, end) : t; }

    // Those that streams end in come first, so that nothing is given to one that isn't ready, and nobody waits in one that
    // has stopped.
    std::vector<Ref<IBaseFilter>> ordered() {
        std::vector<Ref<IBaseFilter>> out;
        std::vector<IBaseFilter *> seen;
        std::function<void(IBaseFilter *)> visit = [&](IBaseFilter *f) {
            if (std::find(seen.begin(), seen.end(), f) != seen.end()) return;
            seen.push_back(f);
            for (auto &p : pins_of(f, true)) if (auto to = peer_of(p.get())) if (auto next = filter_of(to.get())) for (auto &e : all) if (e.filter.get() == next.get()) visit(next.get());
            out.push_back(Ref<IBaseFilter>::share(f));
        };
        for (auto &e : all) visit(e.filter.get());
        return out;
    }
    void count() {
        int n = 0;
        for (auto &e : all) if (auto m = query<IAMFilterMiscFlags>(e.filter); m && m->GetMiscFlags() & 1) for (auto &p : pins_of(e.filter.get(), false)) if (peer_of(p.get())) { n++; break; }
        std::lock_guard hold(events);
        renderers = n;
    }
    HRESULT ready(DWORD ms, DWORD &now_) {
        auto end = clock_now() + Time(ms) * 10000;
        HRESULT r = S_OK;
        for (auto &e : all) {
            DWORD s = 0;
            Time left = std::max<Time>(end - clock_now(), 0) / 10000;
            HRESULT one = e.filter->GetState(ms == UINT32_MAX ? ms : static_cast<DWORD>(left), { &s });
            if (failed(one)) return one;
            if (one != S_OK) r = one;
        }
        now_ = state;
        return r;
    }

    // Connecting.

    std::u16string free_name(const std::u16string &name) {
        std::u16string n = name;
        auto taken = [&] { return std::any_of(all.begin(), all.end(), [&](auto &e) { return e.name == n; }); };
        for (int i = 1; taken(); i++) n = name + widen(" " + std::to_string(i));
        return n;
    }
    HRESULT add(IBaseFilter *f, const std::u16string &name) {
        std::u16string n = free_name(name);
        HRESULT r = f->JoinFilterGraph(shown(static_cast<IFilterGraph *>(shown(static_cast<IFilterGraph2 *>(this)))), { n.c_str() });
        if (failed(r)) return r;
        f->SetSyncSource(clock.get());
        all.push_back({ Ref<IBaseFilter>::share(f), n });
        return n == name ? S_OK : VFW_S_DUPLICATE_NAME;
    }
    void drop(IBaseFilter *f) {
        for (bool out : { false, true }) for (auto &p : pins_of(f, out)) if (auto to = peer_of(p.get())) { to->Disconnect(); p->Disconnect(); }
        f->SetSyncSource(nullptr);
        f->JoinFilterGraph(nullptr, { nullptr });
        std::erase_if(all, [&](auto &e) { return e.filter.get() == f; });
    }
    HRESULT direct(IPin *a, IPin *b, const MediaType *t) {
        HRESULT r = a->Connect(b, t);
        return r;
    }
    // A stream of a file's gets what decodes it.
    HRESULT decoder(IPin *stream, Ref<IBaseFilter> &out) {
        auto feed = feed_behind(stream);
        if (!feed) return VFW_E_CANNOT_RENDER;
        Ref<IBaseFilter> f(new_decode_filter(feed));
        HRESULT r = add(f.get(), u"Decoder");
        if (!failed(r)) r = direct(stream, pins_of(f.get(), false)[0].get(), nullptr);
        if (failed(r)) { drop(f.get()); return r; }
        out = f;
        return S_OK;
    }
    HRESULT join(IPin *a, IPin *b) {
        HRESULT r = direct(a, b, nullptr);
        if (!failed(r)) return S_OK;
        Ref<IBaseFilter> d;
        if (failed(decoder(a, d))) return VFW_E_CANNOT_CONNECT;
        for (auto &p : pins_of(d.get(), true)) if (!failed(direct(p.get(), b, nullptr))) return S_OK;
        drop(d.get());
        return VFW_E_CANNOT_CONNECT;
    }
    // Filters that the program has added come before the usual renderer, and of them those that give something on.
    HRESULT render(IPin *p, int depth, bool only_there) {
        if (depth > 16) return VFW_E_CANNOT_RENDER;
        if (feed_behind(p)) {
            Ref<IBaseFilter> d;
            HRESULT r = decoder(p, d);
            if (failed(r)) return r;
            auto feed = feed_of_filter(d.get());
            bool some = false;
            HRESULT partly = S_OK;
            for (auto &q : pins_of(d.get(), true)) { if (failed(render(q.get(), depth + 1, only_there))) partly = VFW_S_PARTIAL_RENDER; else some = true; }
            // Tracks without a decoder have no pin.
            for (bool video : { true, false }) {
                bool there = std::any_of(feed->tracks.begin(), feed->tracks.end(), [&](auto &t) { return t.is->codec_type == (video ? AVMEDIA_TYPE_VIDEO : AVMEDIA_TYPE_AUDIO); });
                HRESULT why;
                if (there && first_track(*feed, video, why) < 0) partly = video ? VFW_S_VIDEO_NOT_RENDERED : VFW_S_AUDIO_NOT_RENDERED;
            }
            if (!some) { drop(d.get()); return VFW_E_CANNOT_RENDER; }
            return partly;
        }
        auto there = all;
        for (bool gives : { true, false }) for (auto &e : there) {
            auto outs = pins_of(e.filter.get(), true);
            if (outs.empty() == gives) continue;
            for (auto &in : pins_of(e.filter.get(), false)) {
                if (peer_of(in.get()) || failed(direct(p, in.get(), nullptr))) continue;
                bool good = true;
                for (auto &o : pins_of(e.filter.get(), true)) if (!peer_of(o.get()) && failed(render(o.get(), depth + 1, only_there))) good = false;
                if (good) return S_OK;
                p->Disconnect();
                in->Disconnect();
            }
        }
        if (only_there) return VFW_E_CANNOT_RENDER;
        for (bool video : { true, false }) {
            void *made = nullptr;
            if (failed(video ? make_picture_renderer(CLSID_VideoRendererDefault, mbi::iid<IBaseFilter>, { &made }) : make_sound_renderer(mbi::iid<IBaseFilter>, { &made }))) continue;
            Ref<IBaseFilter> f(static_cast<IBaseFilter *>(made));
            if (failed(add(f.get(), video ? u"Video Renderer" : u"Default DirectSound Device"))) continue;
            if (!failed(direct(p, pins_of(f.get(), false)[0].get(), nullptr))) return S_OK;
            drop(f.get());
        }
        return VFW_E_CANNOT_RENDER;
    }
    HRESULT add_source(const WCHAR *file, const std::u16string &name, Ref<IBaseFilter> &out) {
        Ref<IBaseFilter> f(new_file_filter());
        HRESULT r = query<IFileSourceFilter>(f)->Load({ file }, nullptr);
        if (r == hr(0x80040240)) r = VFW_E_UNSUPPORTED_STREAM;
        if (failed(r)) return r;
        out = f;
        return add(f.get(), name);
    }
    void choose_clock() { if (!chosen && !clock) SetDefaultSyncSource(); }

    void go_on() {                                      // from where it is, by the clock
        begun = now() - passed;
        for (auto &f : ordered()) f->Run(begun);
        state = RUNNING;
    }
    HRESULT halt() {
        HRESULT r = S_OK;
        for (auto &f : ordered()) if (HRESULT one = f->Pause(); failed(one)) r = one;
        return r;
    }
    HRESULT move(Time to, Time stop, double speed) {
        std::lock_guard hold(lock);
        DWORD was = state;
        if (was == RUNNING) { passed = stream(); state = PAUSED; halt(); }
        bool can = false;
        for (auto &e : all) can |= seek_filter(e.filter.get(), to, stop, speed);
        if (can || all.empty()) { from = to; until = stop; rate = speed; passed = 0; anew(); }
        if (was == RUNNING) { DWORD s; ready(300, s); go_on(); }
        return can ? S_OK : E_NOTIMPL;
    }
    Ref<IBasicAudio> sound() { Ref<IBasicAudio> a; find([&](IBaseFilter *f) { return !!(a = query<IBasicAudio>(f)); }); return a; }
    void *other(const GUID &iid) override { return face.find(iid); }
public:
    Graph() { signal = HANDLE(kernel("CreateEventW", "kpiip", nullptr, 1, 0, nullptr)); }
    ~Graph() override {
        references = 1 << 30;                           // filters that let go of it now don't delete it again
        Stop();
        while (!all.empty()) drop(Ref<IBaseFilter>(all.back().filter).get());
        kernel("CloseHandle", "ik", signal.value);
    }
    // Automation isn't there: scripts' late calls.
    HRESULT GetTypeInfoCount(UINT *n) override { return VideoFace::no_types(n); }
    HRESULT GetTypeInfo(UINT, DWORD, Out<void *> out) override { return VideoFace::no_type(out); }
    HRESULT GetIDsOfNames(const GUID &, void *, UINT, DWORD, LONG *) override { return E_NOTIMPL; }
    HRESULT Invoke(LONG, const GUID &, DWORD, WORD, void *, void *, void *, UINT *) override { return E_NOTIMPL; }

    HRESULT AddFilter(IBaseFilter *f, mbi::wide name) override {
        if (!f) return E_POINTER;
        std::lock_guard hold(lock);
        HRESULT r = add(f, name && *name.at ? std::u16string(name.at) : u"Filter");
        if (!failed(r) && state != STOPPED) { if (state == PAUSED) f->Pause(); else f->Run(begun); }
        return r;
    }
    HRESULT RemoveFilter(IBaseFilter *f) override {
        if (!f) return E_POINTER;
        std::lock_guard hold(lock);
        if (std::none_of(all.begin(), all.end(), [&](auto &e) { return e.filter.get() == f; })) return VFW_E_NOT_FOUND;
        if (state != STOPPED) Stop();
        drop(Ref<IBaseFilter>::share(f).get());
        return S_OK;
    }
    HRESULT EnumFilters(IEnumFilters **out) override {
        if (!out) return E_POINTER;
        std::lock_guard hold(lock);
        std::vector<Ref<IBaseFilter>> list;
        for (auto &e : all) list.insert(list.begin(), e.filter);        // the last one that was added comes first
        *out = new Enumerator<IEnumFilters, Ref<IBaseFilter>>(std::move(list));
        return S_OK;
    }
    HRESULT FindFilterByName(mbi::wide name, IBaseFilter **out) override {
        if (!name || !out) return E_POINTER;
        *out = nullptr;
        std::lock_guard hold(lock);
        for (auto &e : all) if (e.name == name.at) return lend(out, e.filter);
        return VFW_E_NOT_FOUND;
    }
    HRESULT ConnectDirect(IPin *a, IPin *b, const MediaType *t) override { if (!a || !b) return E_POINTER; std::lock_guard hold(lock); return state != STOPPED ? VFW_E_NOT_STOPPED : direct(a, b, t); }
    HRESULT Reconnect(IPin *p) override { return ReconnectEx(p, nullptr); }
    HRESULT ReconnectEx(IPin *p, const MediaType *t) override {
        if (!p) return E_POINTER;
        std::lock_guard hold(lock);
        if (state != STOPPED) return VFW_E_NOT_STOPPED;
        auto other = peer_of(p);
        if (!other) return VFW_E_NOT_CONNECTED;
        auto self = Ref<IPin>::share(p), a = is_out(p) ? self : other, b = is_out(p) ? other : self;
        b->Disconnect();
        a->Disconnect();
        return direct(a.get(), b.get(), t);
    }
    HRESULT Disconnect(IPin *p) override { return p ? p->Disconnect() : E_POINTER; }
    HRESULT SetDefaultSyncSource() override { return SetSyncSource(new_clock().get()); }
    HRESULT Connect(IPin *a, IPin *b) override {
        if (!a || !b) return E_POINTER;
        std::lock_guard hold(lock);
        if (!is_out(a)) std::swap(a, b);
        if (!is_out(a) || is_out(b)) return VFW_E_INVALID_DIRECTION;
        return join(a, b);
    }
    HRESULT Render(IPin *p) override { return RenderEx(p, 0, nullptr); }
    HRESULT RenderEx(IPin *p, DWORD flags, DWORD *) override { if (!p) return E_POINTER; std::lock_guard hold(lock); return !is_out(p) ? VFW_E_INVALID_DIRECTION : render(p, 0, flags & 1); }
    HRESULT RenderFile(mbi::wide file, mbi::wide) override {
        if (!file) return E_POINTER;
        std::lock_guard hold(lock);
        auto before = all;
        Ref<IBaseFilter> source;
        HRESULT r = add_source(file, file.at, source);
        if (failed(r)) return r;
        r = render(pins_of(source.get(), true)[0].get(), 0, false);
        if (failed(r)) for (auto now_ = all; auto &e : now_) if (std::none_of(before.begin(), before.end(), [&](auto &b) { return b.filter.get() == e.filter.get(); })) drop(e.filter.get());
        if (!failed(r)) choose_clock();
        return r;
    }
    HRESULT RenderFile(mbi::wide file) override { return RenderFile(file, mbi::wide{ nullptr }); }
    HRESULT AddSourceFilter(mbi::wide file, mbi::wide name, IBaseFilter **out) override {
        if (!file || !out) return E_POINTER;
        *out = nullptr;
        std::lock_guard hold(lock);
        Ref<IBaseFilter> f;
        HRESULT r = add_source(file, name ? name.at : file.at, f);
        if (!failed(r)) *out = f.give();
        return r;
    }
    HRESULT AddSourceFilter(mbi::wide, IDispatch **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT AddSourceFilterForMoniker(IUnknown *, IUnknown *, mbi::wide, IBaseFilter **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT SetLogFile(uintptr_t) override { return S_OK; }
    HRESULT Abort() override { return S_OK; }
    HRESULT ShouldOperationContinue() override { return S_OK; }
    HRESULT get_FilterCollection(IDispatch **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT get_RegFilterCollection(IDispatch **out) override { return get_FilterCollection(out); }

    HRESULT GetClassID(mbi::out<uint32_t, mbi::fixed(4)> id) override { if (!id) return E_POINTER; memcpy(id.to, &CLSID_FilterGraph, 16); return S_OK; }
    HRESULT SetSyncSource(IReferenceClock *c) override {
        std::lock_guard hold(lock);
        if (state == RUNNING) return VFW_E_NOT_STOPPED;
        clock = Ref<IReferenceClock>::share(c);
        chosen = true;
        for (auto &e : all) e.filter->SetSyncSource(c);
        return S_OK;
    }
    HRESULT GetSyncSource(IReferenceClock **out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); *out = Ref<IReferenceClock>(clock).give(); return S_OK; }
    HRESULT Run() override {
        std::lock_guard hold(lock);
        if (state == RUNNING) return S_OK;
        choose_clock();
        bool over;
        { std::lock_guard e(events); over = completed; }
        if (over && state == STOPPED) move(0, until, rate);     // it was at its end
        if (HRESULT r = Pause(); failed(r)) return r;
        DWORD s;
        ready(300, s);                                  // the first pictures should be in time
        go_on();
        return S_OK;
    }
    HRESULT Run(int64_t) override { return Run(); }
    HRESULT Pause() override {
        std::lock_guard hold(lock);
        if (state == PAUSED) return S_OK;
        choose_clock();
        if (state == RUNNING) passed = stream(); else { passed = 0; anew(); count(); }
        state = PAUSED;
        HRESULT r = halt();
        if (failed(r)) { Stop(); return r; }
        DWORD s;
        return ready(0, s) == S_OK ? S_OK : S_FALSE;
    }
    HRESULT Stop() override {
        std::lock_guard hold(lock);
        if (state == STOPPED) return S_OK;
        Time at = position();
        state = STOPPED;
        for (auto &f : ordered()) f->Stop();
        from = at;
        passed = 0;
        for (auto &e : all) seek_filter(e.filter.get(), from, until, rate);
        return S_OK;
    }
    HRESULT StopWhenReady() override { return Stop(); }
    HRESULT GetState(LONG ms, LONG *s) override { if (!s) return E_POINTER; DWORD n = 0; std::lock_guard hold(lock); HRESULT r = ready(static_cast<DWORD>(ms), n); *s = static_cast<LONG>(n); return r; }
    HRESULT GetState(DWORD ms, Out<DWORD> s) override { if (!s) return E_POINTER; std::lock_guard hold(lock); DWORD n = 0; HRESULT r = ready(ms, n); *s = n; return r; }

    // Events.
    HRESULT Notify(LONG code, intptr_t a, intptr_t b) override {
        std::lock_guard hold(events);
        if (code == EC_COMPLETE && std::find(raw.begin(), raw.end(), code) == raw.end()) {
            // One for all that show something, when the last is through.
            if (++finished < renderers || completed) return S_OK;
            completed = true;
            told.notify_all();
            tell(code, a, 0);
            return S_OK;
        }
        if (code == EC_ERRORABORT || code == EC_USERABORT) { completed = true; told.notify_all(); }
        tell(code, a, b);
        return S_OK;
    }
    HRESULT GetEventHandle(Out<HANDLE> out) override { if (!out) return E_POINTER; *out = signal; return S_OK; }
    HRESULT GetEvent(LONG *code, Out<intptr_t> a, Out<intptr_t> b, LONG ms) override {
        if (!code || !a || !b) return E_POINTER;
        *code = 0;
        *a = *b = 0;
        std::unique_lock hold(events);
        auto there = [&] { return !queue.empty(); };
        if (ms < 0) told.wait(hold, there); else if (!told.wait_for(hold, std::chrono::milliseconds(ms), there)) return E_ABORT;
        Event e = queue.front();
        queue.pop_front();
        if (queue.empty()) kernel("ResetEvent", "ik", signal.value);
        *code = e.code;
        *a = e.a;
        *b = e.b;
        return S_OK;
    }
    HRESULT WaitForCompletion(LONG ms, LONG *code) override {
        if (!code) return E_POINTER;
        *code = 0;
        if (state != RUNNING) return VFW_E_WRONG_STATE;
        std::unique_lock hold(events);
        auto there = [&] { return completed; };
        if (ms < 0) told.wait(hold, there); else if (!told.wait_for(hold, std::chrono::milliseconds(ms), there)) return E_ABORT;
        *code = EC_COMPLETE;
        for (auto &e : queue) if (e.code == EC_ERRORABORT || e.code == EC_USERABORT) *code = e.code;
        std::erase_if(queue, [](auto &e) { return e.code <= EC_ERRORABORT; });
        if (queue.empty()) kernel("ResetEvent", "ik", signal.value);
        return S_OK;
    }
    HRESULT CancelDefaultHandling(LONG code) override { std::lock_guard hold(events); raw.push_back(code); return S_OK; }
    HRESULT RestoreDefaultHandling(LONG code) override { std::lock_guard hold(events); return std::erase(raw, code) ? S_OK : S_FALSE; }
    HRESULT FreeEventParams(LONG, intptr_t, intptr_t) override { return S_OK; }
    HRESULT SetNotifyWindow(HWND w, LONG m, intptr_t d) override { std::lock_guard hold(events); window = w; message = m; data = d; if (w && !queue.empty()) user("PostMessageW", "ikIZz", w.value, static_cast<DWORD>(m), 0, d); return S_OK; }
    HRESULT SetNotifyFlags(LONG f) override { if (f & ~1) return E_INVALIDARG; std::lock_guard hold(events); quiet = f; if (f) { queue.clear(); kernel("ResetEvent", "ik", signal.value); } return S_OK; }
    HRESULT GetNotifyFlags(LONG *f) override { if (!f) return E_POINTER; std::lock_guard hold(events); *f = quiet; return S_OK; }

    // Where it is.
    static double seconds(Time t) { return static_cast<double>(t) / SECOND; }
    static Time units(double s) { return std::llround(s * SECOND); }
    HRESULT get_Duration(double *v) override { if (!v) return E_POINTER; *v = seconds(length()); return S_OK; }
    HRESULT put_CurrentPosition(double v) override { if (!(v >= 0)) return E_INVALIDARG; std::lock_guard hold(lock); return move(units(v), until, rate); }
    HRESULT get_CurrentPosition(double *v) override { if (!v) return E_POINTER; *v = seconds(position()); return S_OK; }
    HRESULT get_StopTime(double *v) override { if (!v) return E_POINTER; std::lock_guard hold(lock); *v = seconds(until ? until : length()); return S_OK; }
    HRESULT put_StopTime(double v) override { if (!(v >= 0)) return E_INVALIDARG; std::lock_guard hold(lock); return move(position(), units(v), rate); }
    HRESULT get_PrerollTime(double *v) override { if (!v) return E_POINTER; *v = 0; return S_OK; }
    HRESULT put_PrerollTime(double) override { return E_NOTIMPL; }
    HRESULT put_Rate(double v) override { if (!(v > 0)) return v < 0 ? E_NOTIMPL : E_INVALIDARG; std::lock_guard hold(lock); return v == rate ? S_OK : move(position(), until, v); }
    HRESULT get_Rate(double *v) override { if (!v) return E_POINTER; *v = rate; return S_OK; }
    HRESULT CanSeekForward(LONG *v) override { if (!v) return E_POINTER; *v = length() ? -1 : 0; return S_OK; }
    HRESULT CanSeekBackward(LONG *v) override { return CanSeekForward(v); }

    // AM_SEEKING_CanSeekAbsolute, Forwards, Backwards, GetCurrentPos, GetStopPos and GetDuration.
    static constexpr DWORD CAN = 0x3F;
    HRESULT GetCapabilities(DWORD *f) override { if (!f) return E_POINTER; *f = length() ? CAN : 0; return S_OK; }
    HRESULT CheckCapabilities(DWORD *f) override { if (!f) return E_POINTER; DWORD want = *f; *f &= length() ? CAN : 0; return *f == want ? S_OK : *f ? S_FALSE : E_FAIL; }
    HRESULT IsFormatSupported(const GUID *g) override { return !g ? E_POINTER : *g == TIME_FORMAT_MEDIA_TIME ? S_OK : S_FALSE; }
    HRESULT QueryPreferredFormat(GUID *g) override { return GetTimeFormat(g); }
    HRESULT GetTimeFormat(GUID *g) override { if (!g) return E_POINTER; *g = TIME_FORMAT_MEDIA_TIME; return S_OK; }
    HRESULT IsUsingTimeFormat(const GUID *g) override { return IsFormatSupported(g); }
    HRESULT SetTimeFormat(const GUID *g) override { return !g ? E_POINTER : *g == TIME_FORMAT_MEDIA_TIME ? S_OK : E_INVALIDARG; }        // no numbers of frames
    HRESULT GetDuration(int64_t *t) override { if (!t) return E_POINTER; *t = length(); return *t ? S_OK : E_NOTIMPL; }
    HRESULT GetStopPosition(int64_t *t) override { if (!t) return E_POINTER; std::lock_guard hold(lock); *t = until ? until : length(); return S_OK; }
    HRESULT GetCurrentPosition(int64_t *t) override { if (!t) return E_POINTER; *t = position(); return S_OK; }
    HRESULT ConvertTimeFormat(int64_t *to, const GUID *a, int64_t from_, const GUID *b) override { if (!to) return E_POINTER; if ((a && !(*a == TIME_FORMAT_MEDIA_TIME)) || (b && !(*b == TIME_FORMAT_MEDIA_TIME))) return VFW_E_NO_TIME_FORMAT; *to = from_; return S_OK; }
    HRESULT SetPositions(int64_t *now_, DWORD how, int64_t *stop, DWORD stop_how) override {
        std::lock_guard hold(lock);
        // AM_SEEKING_AbsolutePositioning, RelativePositioning and, for the end, IncrementalPositioning.
        Time at = position(), end = until;
        DWORD a = how & 3, b = stop_how & 3;
        if ((a && !now_) || (b && !stop)) return E_POINTER;
        if (a == 3) return E_INVALIDARG;
        Time to = a == 1 ? *now_ : a == 2 ? at + *now_ : at;
        if (b) end = b == 1 ? *stop : b == 2 ? (until ? until : length()) + *stop : to + *stop;
        if (to < 0 || end < 0) return E_INVALIDARG;
        if (end >= length()) end = 0;
        if (!a && !b) return S_OK;
        HRESULT r = move(to, end, rate);
        if (how & 8 && now_) *now_ = to;                // AM_SEEKING_ReturnTime
        if (stop_how & 8 && stop) *stop = end ? end : length();
        return r;
    }
    HRESULT GetPositions(int64_t *a, int64_t *b) override { HRESULT r = a ? GetCurrentPosition(a) : S_OK; return failed(r) || !b ? r : GetStopPosition(b); }
    HRESULT GetAvailable(int64_t *a, int64_t *b) override { if (a) *a = 0; if (b) *b = length(); return S_OK; }
    HRESULT SetRate(double v) override { return put_Rate(v); }
    HRESULT GetRate(double *v) override { return get_Rate(v); }
    HRESULT GetPreroll(int64_t *t) override { if (!t) return E_POINTER; *t = 0; return S_OK; }

    HRESULT put_Volume(LONG v) override { auto a = sound(); return a ? a->put_Volume(v) : E_NOTIMPL; }
    HRESULT get_Volume(LONG *v) override { auto a = sound(); return a ? a->get_Volume(v) : E_NOTIMPL; }
    HRESULT put_Balance(LONG v) override { auto a = sound(); return a ? a->put_Balance(v) : E_NOTIMPL; }
    HRESULT get_Balance(LONG *v) override { auto a = sound(); return a ? a->get_Balance(v) : E_NOTIMPL; }
};
HRESULT make_graph(const GUID &iid, mbi::any out) { return answer(static_cast<IFilterGraph2 *>(new Graph), iid, out); }
HRESULT make_file(const GUID &iid, mbi::any out) { return answer(new_file_filter(), iid, out); }
HRESULT make_clock(const GUID &iid, mbi::any out) { return new_clock()->QueryInterface(iid, out); }
HRESULT make_allocator(const GUID &iid, mbi::any out) { return answer(new_allocator(), iid, out); }
template <const GUID &id> HRESULT make_picture(const GUID &iid, mbi::any out) { return make_picture_renderer(id, iid, out); }
} // namespace

std::vector<Class> show_classes() {
    return { { CLSID_FilterGraph, make_graph }, { CLSID_FilterGraphNoThread, make_graph }, { CLSID_AsyncReader, make_file }, { CLSID_SystemClock, make_clock }, { CLSID_MemoryAllocator, make_allocator },
        { CLSID_VideoRenderer, make_picture<CLSID_VideoRenderer> }, { CLSID_VideoRendererDefault, make_picture<CLSID_VideoRendererDefault> }, { CLSID_VideoMixingRenderer, make_picture<CLSID_VideoMixingRenderer> },
        { CLSID_VideoMixingRenderer9, make_picture<CLSID_VideoMixingRenderer9> }, { CLSID_EnhancedVideoRenderer, make_picture<CLSID_EnhancedVideoRenderer> }, { CLSID_DSoundRender, make_sound_renderer }, { CLSID_AudioRender, make_sound_renderer },
        { CLSID_SampleGrabber, make_grabber }, { CLSID_NullRenderer, make_null_renderer } };
}
static DWORD GetErrorText(HRESULT r, mbi::out<WCHAR, mbi::times(2)> to, DWORD room) {
    char t[32];
    snprintf(t, sizeof t, "DirectShow error 0x%08X", static_cast<unsigned>(r));
    auto text = widen(t);
    if (!to || room <= text.size()) return 0;
    std::copy_n(text.c_str(), text.size() + 1, to.to);
    return static_cast<DWORD>(text.size());
}
extern const std::vector<mbi_export> show_exports = { MBI_EXPORT(AMGetErrorTextW, GetErrorText) };
