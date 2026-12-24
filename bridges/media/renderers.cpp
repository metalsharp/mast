// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Where DirectShow's streams end: the picture renderers (the Video Renderer, VMR-7, VMR-9 and EVR are one class here, with
// the interfaces that each has), the sound renderer, and qedit.dll's sample grabber and null renderer.
#include "filters.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>

using media::Frame, media::SECOND, media::Time;
constexpr LONG CHILD = 0x40000000, FRAMED = 0x00CF0000 | 0x02000000 | 0x04000000;

// The window.

HWND VideoWindow::handle() {
    std::lock_guard hold(lock);
    if (window) return window;
    struct Birth { std::mutex lock; std::condition_variable made; HWND window = 0; bool done = false; };
    auto birth = std::make_shared<Birth>();
    run([birth, this, s = screen, title = caption] {
        // `this` lives as long as the window: the last thing it does is to close that.
        OwnWindow w(title.c_str(), static_cast<DWORD>(FRAMED), 0, [this, s](HWND w, UINT message, uintptr_t a, intptr_t b, intptr_t &answer) {
            uint64_t to = drain;
            switch (message) {
            case 0x0F: user("ValidateRect", "ikp", w.value, nullptr); s->repaint(); return true;         // WM_PAINT
            case 0x14: if (s->picture()) { answer = 1; return true; } return false;                     // WM_ERASEBKGND
            case 0x05: s->repaint(); return false;                                                      // WM_SIZE
            case 0x20: if (!cursor_hidden || (b & 0xFFFF) != 1) return false; user("SetCursor", "kk", 0); answer = 1; return true;      // WM_SETCURSOR over the client area
            case 0x10: if (closed) closed(); user("ShowWindow", "iki", w.value, 0); return true;        // WM_CLOSE by the user
            }
            if (to && ((message >= 0x100 && message <= 0x109) || (message >= 0x200 && message <= 0x20E))) { user("PostMessageW", "ikIZz", to, message, a, b); return true; }
            return false;
        });
        HWND h = w.handle();
        { std::lock_guard hold(birth->lock); birth->window = h; birth->done = true; }
        birth->made.notify_all();
        Reachable message(64);
        while (h && user("IsWindow", "ik", h.value) && static_cast<int32_t>(user("GetMessageW", "ipkII", message.data(), 0, 0, 0)) > 0) {
            uint32_t what;
            memcpy(&what, message.data() + (host->narrow ? 4 : 8), 4);
            if (what == 0x12 || what == 0x8001) break;
            user("TranslateMessage", "ip", message.data());
            user("DispatchMessageW", "zp", message.data());
        }
    });
    std::unique_lock wait(birth->lock);
    birth->made.wait(wait, [&] { return birth->done; });
    window = birth->window;
    if (!window) return window;
    screen->window(window);
    screen->keep_shape(false);
    // As large as the pictures, within the frame.
    Reachable r(sizeof(RECT));
    auto *outer = reinterpret_cast<RECT *>(r.data());
    *outer = { 0, 0, across, down };
    user("AdjustWindowRectEx", "ipIiI", outer, static_cast<DWORD>(FRAMED), 0, 0);
    user("SetWindowPos", "ikkiiiiI", window.value, 0, 0, 0, outer->width(), outer->height(), 0x16);     // not moved, nor before others
    return window;
}
VideoWindow::~VideoWindow() {
    screen->window(0);
    if (!window) return;
    // It is gone when this returns, and so are its messages to this object.
    user("ShowWindow", "iki", window.value, 0);
    user("PostMessageW", "ikIZz", window.value, 0x8001, 0, 0);
    for (int i = 0; i < 500 && user("IsWindow", "ik", window.value); i++) usleep(1000);
}
void VideoWindow::appear() { if (HWND w = handle(); auto_show && w && !user("IsWindowVisible", "ik", w.value)) user("ShowWindow", "iki", w.value, parent ? 8 : 5); }
void VideoWindow::place(LONG x, LONG y, LONG w, LONG h) { user("SetWindowPos", "ikkiiiiI", handle().value, 0, x, y, w, h, 0x14); }
RECT VideoWindow::where() {
    Reachable r(sizeof(RECT));
    auto *p = reinterpret_cast<RECT *>(r.data());
    user("GetWindowRect", "ikp", handle().value, p);
    if (parent) user("MapWindowPoints", "ikkpI", 0, parent.load(), p, 2);
    return *p;
}
void VideoWindow::owner(HWND w) {
    HWND h = handle();
    auto now = static_cast<LONG>(user("GetWindowLongW", "iki", h.value, -16));
    // A child has to be one before it has a parent, and to be none after it.
    if (w) user("SetWindowLongW", "ikiI", h.value, -16, static_cast<DWORD>((now & ~static_cast<LONG>(0x80000000)) | CHILD));
    user("SetParent", "kkk", h.value, w.value);
    if (!w) user("SetWindowLongW", "ikiI", h.value, -16, static_cast<DWORD>(now & ~CHILD));
    parent = w.value;
}
void VideoWindow::full(bool on) {
    HWND h = handle();
    if (on) {
        before = where();
        style = static_cast<LONG>(user("GetWindowLongW", "iki", h.value, -16));
        if (parent) user("SetParent", "kkk", h.value, 0);
        user("SetWindowLongW", "ikiI", h.value, -16, (static_cast<DWORD>(style) & 0x10000000) | 0x80000000);
        user("SetWindowPos", "ikkiiiiI", h.value, 0, 0, 0, static_cast<int32_t>(user("GetSystemMetrics", "ii", 0)), static_cast<int32_t>(user("GetSystemMetrics", "ii", 1)), 0x20);
        screen->keep_shape(true);
    } else {
        user("SetWindowLongW", "ikiI", h.value, -16, static_cast<DWORD>(style));
        if (parent) user("SetParent", "kkk", h.value, parent.load());
        user("SetWindowPos", "ikkiiiiI", h.value, 0, before.left, before.top, before.width(), before.height(), 0x20);
        screen->keep_shape(false);
    }
    whole = on;
}

// IVideoWindow and IBasicVideo.

HRESULT VideoFace::look(int which, LONG v) {
    if (which == -16 && v & (0x01000000 | 0x20000000)) return E_INVALIDARG;     // nor as a maximized or minimized one
    return with([&](Showing &s) {
        HWND h = s.window->handle();
        if (which == -16 && user("IsWindowVisible", "ik", h.value)) v |= 0x10000000;
        user("SetWindowLongW", "ikiI", h.value, which, static_cast<DWORD>(v));
        user("SetWindowPos", "ikkiiiiI", h.value, 0, 0, 0, 0, 0, 0x37);         // its frame has changed
        return S_OK;
    });
}
HRESULT VideoFace::look(int which, LONG *v) { return !v ? E_POINTER : with([&](Showing &s) { *v = static_cast<LONG>(user("GetWindowLongW", "iki", s.window->handle().value, which)); return S_OK; }); }
HRESULT VideoFace::put_Caption(mbi::wide v) { return with([&](Showing &s) { s.window->caption = v ? v.at : u""; user("SetWindowTextW", "ikW", s.window->handle().value, s.window->caption.c_str()); return S_OK; }); }
HRESULT VideoFace::get_Caption(Out<WCHAR *> v) {
    return !v ? E_POINTER : with([&](Showing &s) { uint64_t a[] = { argument(s.window->caption.c_str()) }; *v = reinterpret_cast<WCHAR *>(call_module("oleaut32.dll", "SysAllocString", "pW", a)); return *v ? S_OK : E_OUTOFMEMORY; });
}
HRESULT VideoFace::get_WindowState(LONG *v) { return !v ? E_POINTER : with([&](Showing &s) { uint64_t h = s.window->handle().value; *v = !user("IsWindowVisible", "ik", h) ? 0 : user("IsIconic", "ik", h) ? 6 : user("IsZoomed", "ik", h) ? 3 : 1; return S_OK; }); }
HRESULT VideoFace::parts(LONG *x, LONG *y, LONG *w, LONG *h, bool source) {
    return !x || !y || !w || !h ? E_POINTER : with([&](Showing &s) {
        NormalizedRect from;
        RECT to;
        s.window->handle();
        s.window->screen->placed(from, to);
        if (source) { *x = static_cast<LONG>(std::lround(from.left * static_cast<float>(s.width))); *y = static_cast<LONG>(std::lround(from.top * static_cast<float>(s.height))); *w = static_cast<LONG>(std::lround(from.right * static_cast<float>(s.width))) - *x; *h = static_cast<LONG>(std::lround(from.bottom * static_cast<float>(s.height))) - *y; }
        else { *x = to.left; *y = to.top; *w = to.width(); *h = to.height(); }
        return S_OK;
    });
}
HRESULT VideoFace::put(LONG x, LONG y, LONG w, LONG h, bool source) {
    if (w <= 0 || h <= 0) return E_INVALIDARG;
    return with([&](Showing &s) -> HRESULT {
        if (!source) { RECT to = { x, y, x + w, y + h }; s.window->screen->place(nullptr, &to); return S_OK; }
        if (!s.width || !s.height || x < 0 || y < 0 || x + w > s.width || y + h > s.height) return E_INVALIDARG;
        auto a = static_cast<float>(s.width), b = static_cast<float>(s.height);
        NormalizedRect from = { static_cast<float>(x) / a, static_cast<float>(y) / b, static_cast<float>(x + w) / a, static_cast<float>(y + h) / b };
        s.window->screen->place(&from, nullptr);
        return S_OK;
    });
}
HRESULT VideoFace::SetDefaultSourcePosition() { return with([&](Showing &s) { NormalizedRect all = { 0, 0, 1, 1 }; s.window->screen->place(&all, nullptr); return S_OK; }); }
HRESULT VideoFace::SetDefaultDestinationPosition() { return with([&](Showing &s) { s.window->screen->fill(); return S_OK; }); }
HRESULT VideoFace::IsUsingDefaultSource() { return with([&](Showing &s) { NormalizedRect from; RECT to; s.window->screen->placed(from, to); return from.left == 0 && from.top == 0 && from.right == 1 && from.bottom == 1 ? S_OK : S_FALSE; }); }
HRESULT VideoFace::GetCurrentImage(LONG *size, LONG *dib) {
    return !size ? E_POINTER : with([&](Showing &s) -> HRESULT {
        if (!dib) { *size = 40 + s.width * s.height * 4; return S_OK; }
        DWORD all = 0;
        auto *d = dib_of(s.window->screen->picture(), all);
        if (!d) return VFW_E_WRONG_STATE;
        HRESULT r = *size < static_cast<LONG>(all) ? E_OUTOFMEMORY : S_OK;
        if (!failed(r)) { memcpy(dib, d, all); *size = static_cast<LONG>(all); }
        task_free(d);
        return r;
    });
}

// Renderers.

// What each has: samples wait for their time, the first one is there before the graph runs, and the end is told once.
class Ending : public Pin {
public:
    bool flushing = false, have = false, ended = false;     // under the filter's lock
    Time segment = 0, last = 0;
    double rate = 1;
    explicit Ending(Core &c) : Pin(c, false, u"In") {}
    bool gone() const { return flushing || of.state == STOPPED; }
    void cue() { std::lock_guard hold(of.lock); have = true; of.changed.notify_all(); }
    // Calls `show` in time, or at once as the picture of a graph that is paused. `late` is how much too late it is.
    HRESULT at(Time when, const std::function<void(Time late)> &show) {
        std::unique_lock hold(of.lock);
        bool shown = false;
        Time late = 0;
        have = true;
        of.changed.notify_all();
        for (;;) {
            if (gone()) return S_FALSE;
            if (of.state == PAUSED) {
                if (!shown && show) { shown = true; hold.unlock(); show(0); hold.lock(); continue; }
                of.changed.wait(hold);
                continue;
            }
            Ref<IReferenceClock> clock = of.clock;
            Time from = of.start, now = 0;
            if (!clock) break;
            hold.unlock();
            clock->GetTime({ &now });
            hold.lock();
            Time left = from + when - now;
            late = -left;
            if (left <= 0) break;
            if (of.state == RUNNING && !gone()) of.changed.wait_for(hold, std::chrono::nanoseconds(std::min(left, SECOND / 20) * 100));
        }
        hold.unlock();
        if (!shown && show) show(late);
        return S_OK;
    }
    void complete() {
        { std::lock_guard hold(of.lock); if (gone() || ended) return; ended = true; }
        of.notify(EC_COMPLETE, S_OK, 0);
    }
    HRESULT EndOfStream() override { if (at(last, nullptr) == S_OK) complete(); return S_OK; }
    HRESULT BeginFlush() override { std::lock_guard hold(of.lock); flushing = true; of.changed.notify_all(); return S_OK; }
    HRESULT EndFlush() override { std::lock_guard hold(of.lock); flushing = have = ended = false; last = 0; return S_OK; }
    HRESULT NewSegment(int64_t from, int64_t, double r) override { std::lock_guard hold(of.lock); segment = from; rate = r; return S_OK; }
};
template <class P, class... More> class Renderer : public Filter<IAMFilterMiscFlags, More...> {
public:
    using Base = Filter<IAMFilterMiscFlags, More...>;
    Renderer(const GUID &id) : Base(id) { this->pins.push_back(std::make_unique<P>(*this)); }
    P &pin() { return static_cast<P &>(*this->pins[0]); }
    ULONG GetMiscFlags() override { return 1; }             // AM_FILTER_MISC_FLAGS_IS_RENDERER
    HRESULT GetState(DWORD ms, Out<DWORD> s) override {
        if (!s) return E_POINTER;
        std::unique_lock hold(this->lock);
        auto there = [&] { return this->state != PAUSED || !pin().to || pin().have; };
        if (ms == UINT32_MAX) this->changed.wait(hold, there); else this->changed.wait_for(hold, std::chrono::milliseconds(ms), there);
        *s = this->state;
        return there() ? S_OK : VFW_S_STATE_INTERMEDIATE;
    }
    HRESULT entered(DWORD, DWORD now) override { if (now == STOPPED) { std::lock_guard hold(this->lock); pin().have = pin().ended = pin().flushing = false; pin().last = 0; } return S_OK; }
};

// A sample's picture as a frame of its own.
static Frame picture_in(const Pixels &p, IMediaSample *s) {
    BYTE *at = nullptr;
    auto k = p.picture();
    if (failed(s->GetPointer({ &at })) || !at || static_cast<size_t>(std::max(s->GetActualDataLength(), 0)) < k.size()) return nullptr;
    struct Held { std::vector<uint8_t> bytes; Frame frame; };
    auto h = std::make_shared<Held>();
    h->bytes.assign(at, at + k.size());
    h->frame = media::frame_of(k, h->bytes.data(), p.stride);
    return h->frame ? Frame(h, h->frame.get()) : nullptr;
}

class PicturePin final : public Ending {
public:
    std::shared_ptr<Screen> screen = std::make_shared<Screen>();
    Pixels is;
    Time drawn = 0;
    explicit PicturePin(Core &c) : Ending(c) {}
    bool accepts(const Type &t) override { Pixels p; return read(t, p); }
    void joined() override { if (to) read(type, is); }
    bool takes_frames() override { return true; }
    HRESULT frame(const Frame &f, Time start, Time stop) override {
        last = stop;
        return at(start, [&](Time late) {
            Time now = clock_now();
            // One that is too late is left out, but not all of them.
            if (late > SECOND / 10 && now - drawn < SECOND / 5) return;
            drawn = now;
            screen->take(f);
        });
    }
    HRESULT receive(IMediaSample *s) override {
        void *t = nullptr;
        if (s->GetMediaType({ &t }) == S_OK && t) { Type k = Type::at(t); free_type(t); if (accepts(k)) { type = k; read(k, is); } }
        Frame f = picture_in(is, s);
        if (!f) return E_INVALIDARG;
        int64_t a = 0, b = 0;
        HRESULT r = s->GetTime({ &a }, { &b });
        if (r == VFW_E_SAMPLE_TIME_NOT_SET) a = b = last;
        return frame(f, a, b);
    }
};
// The modes are VMRMode's: windowed, windowless and renderless.
class PictureRenderer final : public Renderer<PicturePin, IVMRWindowlessControl, IVMRWindowlessControl9, IVMRFilterConfig, IVMRFilterConfig9, IMFGetService> {
    VideoFace face;
    std::shared_ptr<VideoWindow> window;
    DWORD mode = 1, aspect = 0, border = 0, key = 0, prefs = 0;
    RECT part{};
    bool vmr7() const { return id == CLSID_VideoMixingRenderer || id == CLSID_VideoRendererDefault; }
    bool vmr9() const { return id == CLSID_VideoMixingRenderer9; }
    bool evr() const { return id == CLSID_EnhancedVideoRenderer; }
    bool own() const { return mode == 1 && !(evr() && window->screen->window() && !shown_own); }
    bool shown_own = false;
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A25");
    explicit PictureRenderer(const GUID &id) : Renderer(id), face(static_cast<IBaseFilter *>(this), [this](Showing &s) { return show(s); }), window(std::make_shared<VideoWindow>(pin().screen)) { window->closed = [this] { notify(EC_USERABORT, 0, 0); }; }
    bool show(Showing &s) {
        if (!own()) return false;
        s.window = window;
        s.width = pin().is.width;
        s.height = pin().is.height;
        if (pin().to && pin().type.format.size() >= 48) memcpy(&s.each, pin().type.format.data() + 40, 8);
        return true;
    }
    void *other(const GUID &iid) override { return iid == MINE ? this : mode == 1 ? face.find(iid) : nullptr; }
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        if (out && (((iid == mbi::iid<IVMRWindowlessControl>) && !(vmr7() && mode == 2)) || ((iid == mbi::iid<IVMRWindowlessControl9>) && !(vmr9() && mode == 2)) || ((iid == mbi::iid<IVMRFilterConfig>) && !vmr7()) || ((iid == mbi::iid<IVMRFilterConfig9>) && !vmr9()) || (iid == mbi::iid<IMFGetService> && !evr()))) { *out = nullptr; return E_NOINTERFACE; }
        return Renderer::QueryInterface(iid, out);
    }
    HRESULT entered(DWORD was, DWORD now) override {
        if (was == STOPPED && now != STOPPED && pin().to && own()) { shown_own = true; window->size(pin().is.width, pin().is.height); window->appear(); }
        return Renderer::entered(was, now);
    }
    HRESULT GetService(const GUID &, const GUID &iid, mbi::any out) override { return out ? make_display(pin().screen, iid, out) : E_POINTER; }

    HRESULT SetImageCompositor(IUnknown *) override { return E_NOTIMPL; }
    HRESULT SetNumberOfStreams(DWORD n) override { return n == 1 ? S_OK : !n || n > 16 ? E_INVALIDARG : E_NOTIMPL; }
    HRESULT GetNumberOfStreams(DWORD *n) override { if (!n) return E_POINTER; *n = 1; return S_OK; }
    HRESULT SetRenderingPrefs(DWORD p) override { prefs = p; return S_OK; }
    HRESULT GetRenderingPrefs(DWORD *p) override { if (!p) return E_POINTER; *p = prefs; return S_OK; }
    HRESULT SetRenderingMode(DWORD m) override {
        if (m == 4) return E_NOTIMPL;                       // no allocator-presenter of the program's
        if (m != 1 && m != 2) return E_INVALIDARG;
        if (pin().to || (mode == 2 && m != 2)) return VFW_E_WRONG_STATE;
        mode = m;
        return S_OK;
    }
    HRESULT GetRenderingMode(DWORD *m) override { if (!m) return E_POINTER; *m = mode; return S_OK; }

    HRESULT GetNativeVideoSize(LONG *w, LONG *h, LONG *x, LONG *y) override {
        SIZE shape, s = pin().screen->size(&shape);
        if (!s.cx) s = shape = { pin().is.width, pin().is.height };
        if (w) *w = s.cx;
        if (h) *h = s.cy;
        if (x) *x = shape.cx;
        if (y) *y = shape.cy;
        return S_OK;
    }
    HRESULT GetMinIdealVideoSize(LONG *w, LONG *h) override { if (!w || !h) return E_POINTER; *w = *h = 1; return S_OK; }
    HRESULT GetMaxIdealVideoSize(LONG *w, LONG *h) override { if (!w || !h) return E_POINTER; *w = *h = 16384; return S_OK; }
    HRESULT SetVideoPosition(const RECT *from, const RECT *to) override {
        if (!from && !to) return E_POINTER;
        NormalizedRect n = { 0, 0, 1, 1 };
        auto w = static_cast<float>(pin().is.width), h = static_cast<float>(pin().is.height);
        if (from) {
            if (from->width() <= 0 || from->height() <= 0 || w <= 0) return E_INVALIDARG;
            n = { static_cast<float>(from->left) / w, static_cast<float>(from->top) / h, static_cast<float>(from->right) / w, static_cast<float>(from->bottom) / h };
            if (n.left < 0 || n.top < 0 || n.right > 1 || n.bottom > 1) return E_INVALIDARG;
        }
        part = from ? *from : RECT{ 0, 0, pin().is.width, pin().is.height };
        pin().screen->place(&n, to);
        return S_OK;
    }
    HRESULT GetVideoPosition(RECT *from, RECT *to) override {
        NormalizedRect n;
        RECT t;
        pin().screen->placed(n, t);
        if (from) *from = part.width() ? part : RECT{ 0, 0, pin().is.width, pin().is.height };
        if (to) *to = t;
        return S_OK;
    }
    HRESULT GetAspectRatioMode(DWORD *m) override { if (!m) return E_POINTER; *m = aspect; return S_OK; }
    HRESULT SetAspectRatioMode(DWORD m) override { if (m > 1) return E_INVALIDARG; aspect = m; pin().screen->keep_shape(m == 1); return S_OK; }
    HRESULT SetVideoClippingWindow(HWND w) override { if (!w || !user("IsWindow", "ik", w.value)) return E_INVALIDARG; pin().screen->keep_shape(aspect == 1); pin().screen->window(w); return S_OK; }
    HRESULT RepaintVideo(HWND, HANDLE) override { pin().screen->repaint(); return S_OK; }
    HRESULT DisplayModeChanged() override { return S_OK; }
    HRESULT GetCurrentImage(Out<BYTE *> dib) override { if (!dib) return E_POINTER; DWORD n = 0; *dib = dib_of(pin().screen->picture(), n); return *dib ? S_OK : VFW_E_WRONG_STATE; }
    HRESULT SetBorderColor(DWORD c) override { border = c; pin().screen->border(c); return S_OK; }
    HRESULT GetBorderColor(DWORD *c) override { if (!c) return E_POINTER; *c = border; return S_OK; }
    HRESULT SetColorKey(DWORD c) override { key = c; return S_OK; }
    HRESULT GetColorKey(DWORD *c) override { if (!c) return E_POINTER; *c = key; return S_OK; }
};
bool showing(IBaseFilter *f, Showing &out) { auto r = mine<PictureRenderer>(f); return r && r->show(out); }
HRESULT make_picture_renderer(const GUID &id, const GUID &iid, mbi::any out) { return answer(static_cast<IBaseFilter *>(new PictureRenderer(id)), iid, out); }

class SoundPin final : public Ending {
public:
    std::shared_ptr<Speaker> speaker = std::make_shared<Speaker>();
    audio::Format is;
    bool begun = false, plays = false;
    Time base = 0;
    double speed = 1;
    explicit SoundPin(Core &c) : Ending(c) {}
    bool accepts(const Type &t) override { audio::Format f; return read(t, f); }
    void joined() override { if (to) read(type, is); }
    bool takes_frames() override { return true; }
    HRESULT give(const Frame &f, Time from, double how) {
        std::unique_lock hold(of.lock);
        if (gone()) return S_FALSE;
        if (!begun) { begun = true; base = from; speed = how; speaker->begin(from, how); }
        while (!speaker->room()) { have = true; of.changed.notify_all(); of.changed.wait_for(hold, std::chrono::milliseconds(10)); if (gone()) return S_FALSE; }
        speaker->take(f);
        if (speaker->ready()) { have = true; of.changed.notify_all(); }
        return S_OK;
    }
    // Frames have the file's times, and samples the stream's.
    HRESULT frame(const Frame &f, Time, Time) override { return give(f, segment, rate); }
    HRESULT receive(IMediaSample *s) override {
        BYTE *p = nullptr;
        size_t n = static_cast<size_t>(std::max(s->GetActualDataLength(), 0)) / is.frame();
        if (failed(s->GetPointer({ &p })) || !p) return E_INVALIDARG;
        if (!n) return S_OK;
        Frame f = media::sound_frame(is, p, n);
        int64_t a = 0, b = 0;
        if (s->GetTime({ &a }, { &b }) == VFW_E_SAMPLE_TIME_NOT_SET) a = last;
        last = a + static_cast<Time>(n) * SECOND / is.rate;
        f->pts = a;
        return give(f, 0, 1);
    }
    HRESULT EndOfStream() override {
        {
            std::unique_lock hold(of.lock);
            if (gone()) return S_OK;
            speaker->end();
            have = true;
            of.changed.notify_all();
            while (begun && !(of.state == RUNNING && speaker->ended())) { of.changed.wait_for(hold, std::chrono::milliseconds(of.state == RUNNING ? 10 : 100)); if (gone()) return S_OK; }
        }
        if (at(0, nullptr) == S_OK) complete();
        return S_OK;
    }
    void silence() { std::lock_guard hold(of.lock); speaker->flush(); begun = plays = false; }
    HRESULT BeginFlush() override { Ending::BeginFlush(); silence(); return S_OK; }
};
class SoundRenderer final : public Renderer<SoundPin, IBasicAudio> {
    LONG level = 0, side = 0;
    struct Ticking { std::mutex lock; bool on = true; };        // outlives this, as a tick may still be to come
    std::shared_ptr<Ticking> ticking;
    void loud() { auto v = [](LONG x) { return x <= -10000 ? 0.0f : static_cast<float>(std::pow(10.0, x / 2000.0)); }; pin().speaker->volume(v(level)); pin().speaker->balance(v(std::min(-side, 0)), v(std::min(side, 0))); }
    // Gives the device its sound while the graph runs, and keeps the graph's clock to the device's.
    void tick() {
        Ref<IReferenceClock> c;
        Time now = 0, from;
        { std::lock_guard hold(lock); if (state != RUNNING) return; c = clock; from = start; }
        if (c) c->GetTime({ &now });
        std::unique_lock hold(lock);
        auto &p = pin();
        if (state != RUNNING || p.flushing || !p.begun || from != start) return;
        if (!p.plays) { if (!p.speaker->ready() || (c && now < from)) return; p.speaker->start(); p.plays = true; return; }
        p.speaker->pump();
        if (!c || p.speaker->ended()) return;
        Time off = static_cast<Time>(static_cast<double>(p.speaker->time() - p.base) / p.speed) - (now - from);
        hold.unlock();
        steer(c.get(), std::abs(off) > SECOND / 10 ? off : off / 8);
    }
    Worker worker;
    void later(std::shared_ptr<Ticking> t) { worker.after(0.01, [this, t] { std::lock_guard hold(t->lock); if (t->on) { tick(); later(t); } }); }
public:
    SoundRenderer() : Renderer(CLSID_DSoundRender) {}
    ~SoundRenderer() override { quiet(); }
    void quiet() { if (ticking) { std::lock_guard hold(ticking->lock); ticking->on = false; } ticking = nullptr; }      // after a tick that is at work
    HRESULT entered(DWORD was, DWORD now) override {
        if (now == RUNNING) { if (!ticking) { ticking = std::make_shared<Ticking>(); later(ticking); } }
        else quiet();
        if (now == PAUSED) { std::lock_guard hold(lock); pin().speaker->stop(); pin().plays = false; }
        if (now == STOPPED) pin().silence();
        return Renderer::entered(was, now);
    }
    HRESULT GetTypeInfoCount(UINT *n) override { return VideoFace::no_types(n); }
    HRESULT GetTypeInfo(UINT, DWORD, Out<void *> out) override { return VideoFace::no_type(out); }
    HRESULT GetIDsOfNames(const GUID &, void *, UINT, DWORD, LONG *) override { return E_NOTIMPL; }
    HRESULT Invoke(LONG, const GUID &, DWORD, WORD, void *, void *, void *, UINT *) override { return E_NOTIMPL; }
    HRESULT put_Volume(LONG v) override { if (v < -10000 || v > 0) return E_INVALIDARG; level = v; loud(); return S_OK; }
    HRESULT get_Volume(LONG *v) override { if (!v) return E_POINTER; *v = level; return S_OK; }
    HRESULT put_Balance(LONG v) override { if (v < -10000 || v > 10000) return E_INVALIDARG; side = v; loud(); return S_OK; }
    HRESULT get_Balance(LONG *v) override { if (!v) return E_POINTER; *v = side; return S_OK; }
};
HRESULT make_sound_renderer(const GUID &iid, mbi::any out) { return answer(static_cast<IBaseFilter *>(new SoundRenderer), iid, out); }

class NullPin final : public Ending {
public:
    explicit NullPin(Core &c) : Ending(c) {}
    bool accepts(const Type &) override { return true; }
    bool takes_frames() override { return true; }
    HRESULT frame(const Frame &, Time start, Time stop) override { last = stop; return at(start, nullptr); }
    HRESULT receive(IMediaSample *s) override { int64_t a = 0, b = 0; if (s->GetTime({ &a }, { &b }) == VFW_E_SAMPLE_TIME_NOT_SET) a = b = last; return frame(nullptr, a, b); }
};
class NullRenderer final : public Renderer<NullPin> { public: NullRenderer() : Renderer(CLSID_NullRenderer) {} };
HRESULT make_null_renderer(const GUID &iid, mbi::any out) { return answer(static_cast<IBaseFilter *>(new NullRenderer), iid, out); }

// The sample grabber: what comes in goes out as it is.

class Grabber final : public Filter<ISampleGrabber> {
    struct In final : Pin {
        Grabber &g;
        explicit In(Grabber &g) : Pin(g, false, u"In"), g(g) {}
        Pin &next() { return *g.pins[1]; }
        bool accepts(const Type &t) override { return t.fits(g.wanted); }
        std::vector<Type> types() override { if (g.wanted.major == GUID_NULL) return {}; return { g.wanted }; }
        HRESULT receive(IMediaSample *s) override { return g.receive(s); }
        HRESULT EndOfStream() override { return next().to ? next().to->EndOfStream() : S_OK; }
        HRESULT BeginFlush() override { return next().to ? next().to->BeginFlush() : S_OK; }
        HRESULT EndFlush() override { { std::lock_guard hold(g.lock); g.over = false; } return next().to ? next().to->EndFlush() : S_OK; }
        HRESULT NewSegment(int64_t a, int64_t b, double r) override { return next().to ? next().to->NewSegment(a, b, r) : S_OK; }
    };
    struct Out final : Pin {
        Grabber &g;
        explicit Out(Grabber &g) : Pin(g, true, u"Out"), g(g) {}
        std::vector<Type> types() override { if (!g.pins[0]->to) return {}; return { g.pins[0]->type }; }
        bool accepts(const Type &t) override { return g.pins[0]->to && t.fits(g.pins[0]->type); }
        HRESULT link(IPin *peer) override {
            memory = query<IMemInputPin>(peer);
            if (!memory) return E_NOINTERFACE;
            if (auto &a = g.pins[0]->allocator) memory->NotifyAllocator(a.get(), 1);
            return S_OK;
        }
    };
    Type wanted;
    Ref<ISampleGrabberCB> callback;
    LONG which = 0;
    bool keeps = false, once = false, over = false;
    std::vector<uint8_t> kept;
    HRESULT receive(IMediaSample *s) {
        Ref<ISampleGrabberCB> c;
        LONG how;
        BYTE *p = nullptr;
        LONG n = s->GetActualDataLength();
        s->GetPointer({ &p });
        {
            std::lock_guard hold(lock);
            if (over || state == STOPPED) return S_FALSE;
            if (keeps && p && n > 0) kept.assign(p, p + n);
            c = callback;
            how = which;
            over = once;
        }
        int64_t a = 0, b = 0;
        s->GetTime({ &a }, { &b });
        double t = static_cast<double>(a) / SECOND;
        if (c) { if (how == 0) c->SampleCB(t, s); else c->BufferCB(t, p, n); }
        auto &out = *pins[1];
        HRESULT r = out.memory ? out.memory->Receive(s) : S_OK;
        if (once && out.to) out.to->EndOfStream();
        return once ? S_FALSE : r;
    }
public:
    Grabber() : Filter(CLSID_SampleGrabber) { pins.push_back(std::make_unique<In>(*this)); pins.push_back(std::make_unique<Out>(*this)); }
    HRESULT entered(DWORD was, DWORD) override { if (was == STOPPED) { std::lock_guard hold(lock); over = false; } return S_OK; }
    HRESULT SetOneShot(BOOL on) override { std::lock_guard hold(lock); once = on; return S_OK; }
    HRESULT SetMediaType(const MediaType *t) override { std::lock_guard hold(lock); wanted = t ? Type::of(t) : Type{}; return S_OK; }
    HRESULT GetConnectedMediaType(::Out<MediaType> t) override { return pins[0]->ConnectionMediaType(t); }
    HRESULT SetBufferSamples(BOOL on) override { std::lock_guard hold(lock); keeps = on; if (!on) kept.clear(); return S_OK; }
    HRESULT GetCurrentBuffer(LONG *size, LONG *to) override {
        if (!size) return E_POINTER;
        std::lock_guard hold(lock);
        if (!pins[0]->to) return VFW_E_NOT_CONNECTED;
        if (!keeps) return E_INVALIDARG;
        if (kept.empty()) return VFW_E_WRONG_STATE;
        LONG n = static_cast<LONG>(kept.size());
        if (to) { if (*size < n) return E_OUTOFMEMORY; memcpy(to, kept.data(), kept.size()); }
        *size = n;
        return S_OK;
    }
    HRESULT GetCurrentSample(IMediaSample **out) override { if (out) *out = nullptr; return E_NOTIMPL; }
    HRESULT SetCallback(ISampleGrabberCB *c, LONG how) override { if (how != 0 && how != 1) return E_INVALIDARG; std::lock_guard hold(lock); callback = Ref<ISampleGrabberCB>::share(c); which = how; return S_OK; }
};
HRESULT make_grabber(const GUID &iid, mbi::any out) { return answer(static_cast<IBaseFilter *>(new Grabber), iid, out); }
