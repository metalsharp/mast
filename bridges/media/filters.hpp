// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectShow's filters as the bridge has them. What reads a file and decodes it is one filter, whose pins give pictures and
// sound that programs' own filters can take; between two of the bridge's own filters the decoded frames go as they are.
#pragma once
#include <condition_variable>
#include "../common/exact.hpp"
#include <map>
#include "dshow.hpp"
#include "media.hpp"

constexpr HRESULT VFW_E_ENUM_OUT_OF_SYNC = hr(0x80040203), VFW_E_ALREADY_CONNECTED = hr(0x80040204), VFW_E_NO_TYPES = hr(0x80040206), VFW_E_NO_ACCEPTABLE_TYPES = hr(0x80040207), VFW_E_INVALID_DIRECTION = hr(0x80040208),
    VFW_E_NOT_CONNECTED = hr(0x80040209), VFW_E_NO_ALLOCATOR = hr(0x8004020A), VFW_E_BUFFER_NOTSET = hr(0x8004020C), VFW_E_NOT_COMMITTED = hr(0x80040211), VFW_E_NOT_FOUND = hr(0x80040216), VFW_E_CANNOT_CONNECT = hr(0x80040217),
    VFW_E_CANNOT_RENDER = hr(0x80040218), VFW_E_NOT_STOPPED = hr(0x80040224), VFW_E_WRONG_STATE = hr(0x80040227), VFW_E_TYPE_NOT_ACCEPTED = hr(0x8004022A), VFW_E_TIMEOUT = hr(0x8004022E), VFW_E_SAMPLE_TIME_NOT_SET = hr(0x80040249),
    VFW_E_MEDIA_TIME_NOT_SET = hr(0x80040251), VFW_E_UNSUPPORTED_STREAM = hr(0x80040265), VFW_S_STATE_INTERMEDIATE = 0x00040237, VFW_S_PARTIAL_RENDER = 0x00040242, VFW_S_NO_MORE_ITEMS = 0x00040103;
enum : LONG { EC_COMPLETE = 1, EC_USERABORT = 2, EC_ERRORABORT = 3, EC_VIDEO_SIZE_CHANGED = 0xA };
enum : DWORD { STOPPED = 0, PAUSED = 1, RUNNING = 2 };

media::Time clock_now();                                // the system's, in units of 100 ns

// An AM_MEDIA_TYPE with its format block.
struct Type {
    GUID major{}, sub{}, kind{};
    BOOL fixed = 1, temporal = 0;
    ULONG size = 0;
    std::vector<uint8_t> format;
    static Type of(const MediaType *p);                 // as a function was given it
    static Type at(const void *program);                // as it lies in the program's memory
    void *made() const;                                 // there, for CoTaskMemFree
    HRESULT give(Out<MediaType> out) const;
    bool fits(const Type &partial) const;               // what `partial` leaves out is as it will
};
void free_type(void *program);
// One that functions of the program's are given.
class TypeView { Reachable format; public: MediaType type; explicit TypeView(const Type &t); };
struct Pixels { const PixelKind *kind = nullptr; int width = 0, height = 0, stride = 0; media::Picture picture() const { return { kind->format, kind->swapped, width, height, std::abs(stride) }; } };
bool read(const Type &t, Pixels &p);
bool read(const Type &t, audio::Format &f);
Type picture_of(const PixelKind &k, int width, int height, media::Time each);
Type sound_of(const audio::Format &f);

template <class I, class T> class Enumerator;

// What a filter's pins know of it.
class Pin;
struct Core {
    std::recursive_mutex state_lock;                    // of changes of the state
    std::mutex lock;                                    // of what follows
    Change changed;
    DWORD state = STOPPED;
    media::Time start = 0;                              // the clock's time of the stream's beginning
    Ref<IReferenceClock> clock;
    IFilterGraph *graph = nullptr;                      // without a reference, as the graph has one of this
    IMediaEventSink *sink = nullptr;                    // the graph's
    std::u16string name;
    std::vector<std::unique_ptr<Pin>> pins;
    IBaseFilter *self = nullptr;
    virtual ~Core() = default;
    virtual HRESULT entered(DWORD from, DWORD to) = 0;  // after the state has changed
    void notify(LONG code, intptr_t a, intptr_t b);
};

class Pin : public Object<IPin, IMemInputPin> {
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A21");
    Core &of;
    const bool out;
    const std::u16string name;
    Type type;
    Ref<IPin> to;
    Ref<IMemAllocator> allocator;
    Ref<IMemInputPin> memory;                           // of an output's peer
    Pin *direct = nullptr;                              // one of the bridge's that takes frames as they are
    Pin(Core &of, bool out, std::u16string name) : of(of), out(out), name(std::move(name)) {}
    virtual std::vector<Type> types() { return {}; }
    virtual bool accepts(const Type &t) = 0;
    virtual void joined() {}                            // connected, or no longer
    virtual bool takes_frames() { return false; }
    virtual bool gives_frames() { return false; }
    virtual HRESULT frame(const media::Frame &, media::Time, media::Time) { return E_NOTIMPL; }
    virtual HRESULT receive(IMediaSample *) { return E_NOTIMPL; }
    virtual size_t needs() { return 0; }                // bytes of a buffer
    virtual HRESULT link(IPin *peer);                   // agrees on an allocator
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    HRESULT QueryInterface(const GUID &iid, mbi::any p) override;
    ULONG AddRef() override { return of.self->AddRef(); }      // it lives as long as its filter
    ULONG Release() override { return of.self->Release(); }
    HRESULT Connect(IPin *peer, const MediaType *wanted) override;
    HRESULT ReceiveConnection(IPin *from, const MediaType *t) override;
    HRESULT Disconnect() override;
    HRESULT ConnectedTo(IPin **p) override { if (!p) return E_POINTER; *p = nullptr; return lend(p, to, VFW_E_NOT_CONNECTED); }
    HRESULT ConnectionMediaType(Out<MediaType> t) override { if (!t) return E_POINTER; if (!to) { *t = {}; return VFW_E_NOT_CONNECTED; } return type.give(t); }
    HRESULT QueryPinInfo(Out<PinInfo> i) override;
    HRESULT QueryDirection(Out<int32_t> d) override { if (!d) return E_POINTER; *d = out; return S_OK; }
    HRESULT QueryId(Out<WCHAR *> id) override { if (!id) return E_POINTER; *id = task_text(name); return S_OK; }
    HRESULT QueryAccept(const MediaType *t) override { return t && accepts(Type::of(t)) ? S_OK : S_FALSE; }
    HRESULT EnumMediaTypes(IEnumMediaTypes **p) override;
    HRESULT QueryInternalConnections(void *, Out<ULONG>) override { return E_NOTIMPL; }        // each input leads to each output
    HRESULT EndOfStream() override { return out ? E_UNEXPECTED : S_OK; }
    HRESULT BeginFlush() override { return out ? E_UNEXPECTED : S_OK; }
    HRESULT EndFlush() override { return out ? E_UNEXPECTED : S_OK; }
    HRESULT NewSegment(int64_t, int64_t, double) override { return S_OK; }
    HRESULT GetAllocator(IMemAllocator **p) override;
    HRESULT NotifyAllocator(IMemAllocator *a, BOOL) override { allocator = Ref<IMemAllocator>::share(a); return S_OK; }
    HRESULT GetAllocatorRequirements(Out<AllocatorProperties>) override { return E_NOTIMPL; }
    HRESULT Receive(IMediaSample *s) override { return s ? receive(s) : E_POINTER; }
    HRESULT ReceiveMultiple(mbi::in<IMediaSample *, mbi::times(2)> s, LONG count, Out<LONG> done) override { HRESULT r = S_OK; LONG i = 0; for (; i < count && r == S_OK; i++) r = receive(s.to[i]); if (done) *done = i; return r; }
    HRESULT ReceiveCanBlock() override { return S_OK; }
};

template <class... More> class Filter : public Object<IBaseFilter, More...>, public Core {
public:
    const GUID id;
    explicit Filter(const GUID &id) : id(id) { self = this; }
    HRESULT GetClassID(mbi::out<uint32_t, mbi::fixed(4)> out) override { if (!out) return E_POINTER; memcpy(out.to, &id, 16); return S_OK; }
    HRESULT go(DWORD next, media::Time from) {
        std::lock_guard changing(state_lock);
        DWORD was;
        { std::lock_guard hold(lock); was = state; state = next; start = from; }
        changed.notify_all();
        return was == next && next != RUNNING ? S_OK : entered(was, next);
    }
    HRESULT Stop() override { return go(STOPPED, 0); }
    HRESULT Pause() override { return go(PAUSED, 0); }
    HRESULT Run(int64_t from) override { return go(RUNNING, from); }
    HRESULT GetState(DWORD, Out<DWORD> s) override { if (!s) return E_POINTER; std::lock_guard hold(lock); *s = state; return S_OK; }
    HRESULT SetSyncSource(IReferenceClock *c) override { std::lock_guard hold(lock); clock = Ref<IReferenceClock>::share(c); return S_OK; }
    HRESULT GetSyncSource(IReferenceClock **out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); *out = Ref<IReferenceClock>(clock).give(); return S_OK; }
    HRESULT EnumPins(IEnumPins **out) override;
    HRESULT FindPin(mbi::wide id_, IPin **out) override { if (!out || !id_) return E_POINTER; *out = nullptr; for (auto &p : pins) if (p->name == id_.at) { p->AddRef(); *out = p.get(); return S_OK; } return VFW_E_NOT_FOUND; }
    HRESULT QueryFilterInfo(Out<FilterInfo> i) override {
        if (!i) return E_POINTER;
        *i = {};
        std::copy_n(name.begin(), std::min<size_t>(name.size(), 127), i->name);
        if ((i->graph = graph)) shown(graph)->AddRef();
        return S_OK;
    }
    HRESULT JoinFilterGraph(IFilterGraph *g, mbi::wide n) override { std::lock_guard hold(lock); graph = g; sink = query<IMediaEventSink>(g).get(); if (n) name = n.at; if (!g) name.clear(); return S_OK; }
    HRESULT QueryVendorInfo(Out<WCHAR *> v) override { if (v) *v = nullptr; return E_NOTIMPL; }
};

// Next, Skip, Reset and Clone of a list; `T` is how one is held, and `give` hands it out.
template <class T> struct Handed { using type = decltype(std::declval<T &>().get()); };
template <> struct Handed<Type> { using type = void *; };
template <class I, class T> class Enumerator final : public Object<I> {
public:
    using Given = typename Handed<T>::type;
    explicit Enumerator(std::vector<T> all, size_t at = 0) : all(std::move(all)), at(at) {}
    HRESULT Next(ULONG n, mbi::out<Given, mbi::times(1)> out, Out<ULONG> got) override {
        if (!out) return E_POINTER;
        ULONG i = 0;
        for (; i < n && at < all.size(); i++, at++) { if constexpr (std::is_same_v<T, Type>) out.to[i] = all[at].made(); else out.to[i] = T(all[at]).give(); }
        if (got) *got = i;
        return i == n ? S_OK : S_FALSE;
    }
    HRESULT Skip(ULONG n) override { size_t left = all.size() - at; at += std::min<size_t>(n, left); return n <= left ? S_OK : S_FALSE; }
    HRESULT Reset() override { at = 0; return S_OK; }
    HRESULT Clone(I **out) override { if (!out) return E_POINTER; *out = new Enumerator(all, at); return S_OK; }
private:
    std::vector<T> all;
    size_t at;
};
template <class... More> HRESULT Filter<More...>::EnumPins(IEnumPins **out) {
    if (!out) return E_POINTER;
    std::vector<Ref<IPin>> all;
    for (auto &p : pins) all.push_back(Ref<IPin>::share(p.get()));
    *out = new Enumerator<IEnumPins, Ref<IPin>>(std::move(all));
    return S_OK;
}

IMemAllocator *new_allocator();
Ref<IReferenceClock> new_clock();
// Moves a clock of the bridge's a little, so that it keeps to the sound.
void steer(IReferenceClock *clock, media::Time by);

// "File Source": a file, with one pin that gives it as a stream, and what decodes such a stream.
IBaseFilter *new_file_filter();
IBaseFilter *new_decode_filter(std::shared_ptr<media::Feed> feed);
std::shared_ptr<media::Feed> feed_behind(IPin *stream);
std::shared_ptr<media::Feed> feed_of_filter(IBaseFilter *decoder);
// Whether it is one that decodes. What flows from it is stopped, and flows again from another time.
bool seek_filter(IBaseFilter *decoder, media::Time to, media::Time stop, double rate);
HRESULT make_picture_renderer(const GUID &id, const GUID &iid, mbi::any out);
HRESULT make_sound_renderer(const GUID &iid, mbi::any out);
HRESULT make_grabber(const GUID &iid, mbi::any out);
HRESULT make_null_renderer(const GUID &iid, mbi::any out);
// session.cpp: a renderer's IMFVideoDisplayControl for a screen.
HRESULT make_display(std::shared_ptr<Screen> screen, const GUID &iid, mbi::any out);

// The window that a renderer has if the program gives it none: on a thread of its own, as programs that wait for the end of
// the film may never look at their messages.
class VideoWindow {
public:
    explicit VideoWindow(std::shared_ptr<Screen> s) : screen(std::move(s)) {}
    ~VideoWindow();
    HWND handle();                                      // made when it is first asked for
    void size(int width, int height) { across = width; down = height; }
    void appear();                                      // as playing begins, if it should by itself
    void place(LONG x, LONG y, LONG w, LONG h);
    RECT where();
    void owner(HWND w);
    void full(bool on);
    std::shared_ptr<Screen> screen;
    std::function<void()> closed;
    std::atomic<uint64_t> parent{ 0 }, drain{ 0 };
    std::atomic<bool> auto_show{ true }, whole{ false }, cursor_hidden{ false };
    std::u16string caption = u"ActiveMovie Window";
    LONG border = 0;
private:
    std::mutex lock;
    HWND window = 0;
    int across = 320, down = 240;
    RECT before{};
    LONG style = 0;
};
struct Showing {                                        // what IBasicVideo and IVideoWindow need of a renderer
    std::shared_ptr<VideoWindow> window;
    int width = 0, height = 0;
    media::Time each = 0;
};
bool showing(IBaseFilter *f, Showing &out);
// Both, for the graph and for the renderer itself, whose object they belong to.
class VideoFace final : public Object<IVideoWindow, IBasicVideo2> {
    IUnknown *owner;
    std::function<bool(Showing &)> of;
    template <class F> HRESULT with(F f) { Showing s; return of(s) ? f(s) : E_NOINTERFACE; }
    HRESULT flag(LONG *v, std::atomic<bool> VideoWindow::*which) { return !v ? E_POINTER : with([&](Showing &s) { *v = -((*s.window).*which).load(); return S_OK; }); }
    HRESULT edge(LONG *v, LONG RECT::*which) { return !v ? E_POINTER : with([&](Showing &s) { *v = s.window->where().*which; return S_OK; }); }
    HRESULT look(int which, LONG v);
    HRESULT look(int which, LONG *v);
    HRESULT parts(LONG *x, LONG *y, LONG *w, LONG *h, bool source);
    HRESULT put(LONG x, LONG y, LONG w, LONG h, bool source);
    HRESULT one(LONG v, int which, bool source) { LONG r[4]; HRESULT e = parts(r, r + 1, r + 2, r + 3, source); if (failed(e)) return e; r[which] = v; return put(r[0], r[1], r[2], r[3], source); }
    HRESULT one(LONG *v, int which, bool source) { if (!v) return E_POINTER; LONG r[4]; HRESULT e = parts(r, r + 1, r + 2, r + 3, source); if (!failed(e)) *v = r[which]; return e; }
public:
    VideoFace(IUnknown *owner, std::function<bool(Showing &)> of) : owner(owner), of(std::move(of)) {}
    void *find(const GUID &iid) { return iid == mbi::iid<IVideoWindow> ? static_cast<void *>(static_cast<IVideoWindow *>(this)) : iid == mbi::iid<IBasicVideo> || iid == mbi::iid<IBasicVideo2> ? static_cast<void *>(static_cast<IBasicVideo2 *>(this)) : nullptr; }
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override { return owner->QueryInterface(iid, out); }
    ULONG AddRef() override { return owner->AddRef(); }
    ULONG Release() override { return owner->Release(); }
    HRESULT GetTypeInfoCount(UINT *n) override { return no_types(n); }
    HRESULT GetTypeInfo(UINT, DWORD, Out<void *> out) override { return no_type(out); }
    HRESULT GetIDsOfNames(const GUID &, void *, UINT, DWORD, LONG *) override { return E_NOTIMPL; }
    HRESULT Invoke(LONG, const GUID &, DWORD, WORD, void *, void *, void *, UINT *) override { return E_NOTIMPL; }
    static HRESULT no_types(UINT *n) { if (!n) return E_POINTER; *n = 0; return S_OK; }
    static HRESULT no_type(Out<void *> out) { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT put_Caption(mbi::wide v) override;
    HRESULT get_Caption(Out<WCHAR *> v) override;
    HRESULT put_WindowStyle(LONG v) override { return look(-16, v); }
    HRESULT get_WindowStyle(LONG *v) override { return look(-16, v); }
    HRESULT put_WindowStyleEx(LONG v) override { return look(-20, v); }
    HRESULT get_WindowStyleEx(LONG *v) override { return look(-20, v); }
    HRESULT put_AutoShow(LONG v) override { return with([&](Showing &s) { s.window->auto_show = v != 0; return S_OK; }); }
    HRESULT get_AutoShow(LONG *v) override { return flag(v, &VideoWindow::auto_show); }
    HRESULT put_WindowState(LONG v) override { return with([&](Showing &s) { user("ShowWindow", "iki", s.window->handle().value, v); return S_OK; }); }
    HRESULT get_WindowState(LONG *v) override;
    HRESULT put_BackgroundPalette(LONG) override { return S_OK; }
    HRESULT get_BackgroundPalette(LONG *v) override { if (!v) return E_POINTER; *v = 0; return S_OK; }
    HRESULT put_Visible(LONG v) override { return put_WindowState(v ? 5 : 0); }
    HRESULT get_Visible(LONG *v) override { return !v ? E_POINTER : with([&](Showing &s) { *v = user("IsWindowVisible", "ik", s.window->handle().value) ? -1 : 0; return S_OK; }); }
    HRESULT put_Left(LONG v) override { return with([&](Showing &s) { RECT r = s.window->where(); s.window->place(v, r.top, r.width(), r.height()); return S_OK; }); }
    HRESULT get_Left(LONG *v) override { return edge(v, &RECT::left); }
    HRESULT put_Width(LONG v) override { return with([&](Showing &s) { RECT r = s.window->where(); s.window->place(r.left, r.top, v, r.height()); return S_OK; }); }
    HRESULT get_Width(LONG *v) override { return !v ? E_POINTER : with([&](Showing &s) { *v = s.window->where().width(); return S_OK; }); }
    HRESULT put_Top(LONG v) override { return with([&](Showing &s) { RECT r = s.window->where(); s.window->place(r.left, v, r.width(), r.height()); return S_OK; }); }
    HRESULT get_Top(LONG *v) override { return edge(v, &RECT::top); }
    HRESULT put_Height(LONG v) override { return with([&](Showing &s) { RECT r = s.window->where(); s.window->place(r.left, r.top, r.width(), v); return S_OK; }); }
    HRESULT get_Height(LONG *v) override { return !v ? E_POINTER : with([&](Showing &s) { *v = s.window->where().height(); return S_OK; }); }
    HRESULT put_Owner(HWND v) override { return with([&](Showing &s) { s.window->owner(v); return S_OK; }); }
    HRESULT get_Owner(Out<HWND> v) override { return !v ? E_POINTER : with([&](Showing &s) { *v = HWND(s.window->parent.load()); return S_OK; }); }
    HRESULT put_MessageDrain(HWND v) override { return with([&](Showing &s) { s.window->drain = v.value; return S_OK; }); }
    HRESULT get_MessageDrain(Out<HWND> v) override { return !v ? E_POINTER : with([&](Showing &s) { *v = HWND(s.window->drain.load()); return S_OK; }); }
    HRESULT get_BorderColor(LONG *v) override { return !v ? E_POINTER : with([&](Showing &s) { *v = s.window->border; return S_OK; }); }
    HRESULT put_BorderColor(LONG v) override { return with([&](Showing &s) { s.window->border = v; s.window->screen->border(static_cast<DWORD>(v)); return S_OK; }); }
    HRESULT get_FullScreenMode(LONG *v) override { return flag(v, &VideoWindow::whole); }
    HRESULT put_FullScreenMode(LONG v) override { return with([&](Showing &s) { if (s.window->whole == (v != 0)) return S_FALSE; s.window->full(v != 0); return S_OK; }); }
    HRESULT SetWindowForeground(LONG) override { return with([&](Showing &s) { user("SetForegroundWindow", "ik", s.window->handle().value); return S_OK; }); }
    HRESULT NotifyOwnerMessage(HWND, LONG, intptr_t, intptr_t) override { return S_OK; }
    HRESULT SetWindowPosition(LONG x, LONG y, LONG w, LONG h) override { return with([&](Showing &s) { s.window->place(x, y, w, h); return S_OK; }); }
    HRESULT GetWindowPosition(LONG *x, LONG *y, LONG *w, LONG *h) override { return !x || !y || !w || !h ? E_POINTER : with([&](Showing &s) { RECT r = s.window->where(); *x = r.left; *y = r.top; *w = r.width(); *h = r.height(); return S_OK; }); }
    HRESULT GetMinIdealImageSize(LONG *w, LONG *h) override { return GetVideoSize(w, h); }
    HRESULT GetMaxIdealImageSize(LONG *w, LONG *h) override { return GetVideoSize(w, h); }
    HRESULT GetRestorePosition(LONG *x, LONG *y, LONG *w, LONG *h) override { return GetWindowPosition(x, y, w, h); }
    HRESULT HideCursor(LONG hide) override { return with([&](Showing &s) { s.window->cursor_hidden = hide != 0; return S_OK; }); }
    HRESULT IsCursorHidden(LONG *v) override { return flag(v, &VideoWindow::cursor_hidden); }

    HRESULT get_AvgTimePerFrame(double *v) override { return !v ? E_POINTER : with([&](Showing &s) { *v = static_cast<double>(s.each) / media::SECOND; return S_OK; }); }
    HRESULT get_BitRate(LONG *v) override { if (!v) return E_POINTER; *v = 0; return S_OK; }
    HRESULT get_BitErrorRate(LONG *v) override { return get_BitRate(v); }
    HRESULT get_VideoWidth(LONG *v) override { LONG h; return GetVideoSize(v, &h); }
    HRESULT get_VideoHeight(LONG *v) override { LONG w; return GetVideoSize(&w, v); }
    HRESULT put_SourceLeft(LONG v) override { return one(v, 0, true); }
    HRESULT get_SourceLeft(LONG *v) override { return one(v, 0, true); }
    HRESULT put_SourceWidth(LONG v) override { return one(v, 2, true); }
    HRESULT get_SourceWidth(LONG *v) override { return one(v, 2, true); }
    HRESULT put_SourceTop(LONG v) override { return one(v, 1, true); }
    HRESULT get_SourceTop(LONG *v) override { return one(v, 1, true); }
    HRESULT put_SourceHeight(LONG v) override { return one(v, 3, true); }
    HRESULT get_SourceHeight(LONG *v) override { return one(v, 3, true); }
    HRESULT put_DestinationLeft(LONG v) override { return one(v, 0, false); }
    HRESULT get_DestinationLeft(LONG *v) override { return one(v, 0, false); }
    HRESULT put_DestinationWidth(LONG v) override { return one(v, 2, false); }
    HRESULT get_DestinationWidth(LONG *v) override { return one(v, 2, false); }
    HRESULT put_DestinationTop(LONG v) override { return one(v, 1, false); }
    HRESULT get_DestinationTop(LONG *v) override { return one(v, 1, false); }
    HRESULT put_DestinationHeight(LONG v) override { return one(v, 3, false); }
    HRESULT get_DestinationHeight(LONG *v) override { return one(v, 3, false); }
    HRESULT SetSourcePosition(LONG x, LONG y, LONG w, LONG h) override { return put(x, y, w, h, true); }
    HRESULT GetSourcePosition(LONG *x, LONG *y, LONG *w, LONG *h) override { return parts(x, y, w, h, true); }
    HRESULT SetDefaultSourcePosition() override;
    HRESULT SetDestinationPosition(LONG x, LONG y, LONG w, LONG h) override { return put(x, y, w, h, false); }
    HRESULT GetDestinationPosition(LONG *x, LONG *y, LONG *w, LONG *h) override { return parts(x, y, w, h, false); }
    HRESULT SetDefaultDestinationPosition() override;
    HRESULT GetVideoSize(LONG *w, LONG *h) override { return !w || !h ? E_POINTER : with([&](Showing &s) { *w = s.width; *h = s.height; return S_OK; }); }
    HRESULT GetVideoPaletteEntries(LONG, LONG, LONG *got, LONG *) override { if (got) *got = 0; return hr(0x80040226); }        // VFW_E_NO_PALETTE_AVAILABLE
    HRESULT GetCurrentImage(LONG *size, LONG *dib) override;
    HRESULT IsUsingDefaultSource() override;
    HRESULT IsUsingDefaultDestination() override { return with([&](Showing &s) { return s.window->screen->fills() ? S_OK : S_FALSE; }); }
    HRESULT GetPreferredAspectRatio(LONG *x, LONG *y) override { return GetVideoSize(x, y); }
};

// Of any filter, the program's too, see graph.cpp.
bool is_out(IPin *p);
Ref<IPin> peer_of(IPin *p);
std::vector<Ref<IPin>> pins_of(IBaseFilter *f, bool out);
Ref<IBaseFilter> filter_of(IPin *p);
HRESULT make_graph(const GUID &iid, mbi::any out);
HRESULT make_capture_builder(const GUID &iid, mbi::any out);
