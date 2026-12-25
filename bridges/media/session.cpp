// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The media session: topologies, clocks, the renderers of sound and pictures, the sample grabber, sinks of the program's
// own, and the session that plays by them. From Microsoft's documentation of "Media Session", "Topologies", "Presentation
// Clock", "Media Sinks" and of each method. A session plays a source of the bridge's straight from its file; transforms
// of the program's own in a topology are passed over.
#include <algorithm>
#include <map>
#include "media.hpp"

using media::Frame, media::SECOND, media::Time;
static Time system_time() { return static_cast<Time>(call_module("mfplat.dll", "MFGetSystemTime", "l", nullptr)); }

int track_of(IMFMediaSource *source, IMFStreamDescriptor *stream) {
    DWORD id = 0, count = 0;
    if (!stream || failed(stream->GetStreamIdentifier({ &id }))) return -1;
    if (file_of(source)) return static_cast<int>(id) - 1;
    IMFPresentationDescriptor *p = nullptr;
    if (failed(source->CreatePresentationDescriptor(&p)) || !p) return -1;
    Ref<IMFPresentationDescriptor> held(p);
    p->GetStreamDescriptorCount({ &count });
    for (DWORD i = 0; i < count; i++) {
        BOOL on = 0;
        DWORD other = 0;
        IMFStreamDescriptor *d = nullptr;
        if (failed(p->GetStreamDescriptorByIndex(i, { &on }, &d)) || !d) continue;
        d->GetStreamIdentifier({ &other });
        d->Release();
        if (other == id) return static_cast<int>(i);
    }
    return -1;
}
int first_track(const media::Feed &f, bool video, HRESULT &error) {
    for (size_t i = 0; i < f.tracks.size(); i++) {
        if (f.tracks[i].is->codec_type != (video ? AVMEDIA_TYPE_VIDEO : AVMEDIA_TYPE_AUDIO)) continue;
        if (media::can_decode(f.tracks[i].is->codec_id)) return static_cast<int>(i);
        error = MF_E_TOPO_CODEC_NOT_FOUND;
    }
    return -1;
}

// Clocks.

constexpr Time CURRENT_POSITION = INT64_MAX;
enum : DWORD { INVALID = 0, RUNNING = 1, STOPPED = 2, PAUSED = 3 };
static HRESULT clock_properties(ClockProperties *p) { if (!p) return E_POINTER; *p = {}; p->qwClockFrequency = SECOND; p->dwClockTolerance = 1; p->dwClockJitter = 1; return S_OK; }

// The system's time from where it was started, or the player's.
class TimeSource final : public Object<IMFPresentationTimeSource, IMFClockStateSink> {
    std::mutex lock;
    DWORD state = INVALID;
    Time offset = 0, since = 0;
    float speed = 1;
    Time at(Time now) { return state == RUNNING ? offset + static_cast<Time>(static_cast<double>(now - since) * speed) : offset; }
    std::function<Time()> of;                           // another one's
public:
    void follow(std::function<Time()> o) { std::lock_guard hold(lock); of = std::move(o); }
    HRESULT GetClockCharacteristics(Out<DWORD> f) override { if (!f) return E_POINTER; *f = 2 | 4 | 8; return S_OK; }      // 10 MHz, on when the source is, by the system
    HRESULT GetCorrelatedTime(DWORD, Out<int64_t> t, Out<int64_t> s) override { if (!t || !s) return E_POINTER; std::lock_guard hold(lock); Time now = system_time(); *t = of ? of() : at(now); *s = now; return S_OK; }
    HRESULT GetContinuityKey(Out<DWORD> k) override { if (!k) return E_POINTER; *k = 0; return S_OK; }
    HRESULT GetState(DWORD, Out<DWORD> s) override { if (!s) return E_POINTER; std::lock_guard hold(lock); *s = state; return S_OK; }
    HRESULT GetProperties(ClockProperties *p) override { return clock_properties(p); }
    HRESULT GetUnderlyingClock(IMFClock **out) override { if (!out) return E_POINTER; *out = nullptr; return MF_E_NO_CLOCK; }
    HRESULT OnClockStart(int64_t system, int64_t to) override { std::lock_guard hold(lock); if (to != CURRENT_POSITION) offset = to; since = system; state = RUNNING; return S_OK; }
    HRESULT OnClockStop(int64_t) override { std::lock_guard hold(lock); offset = 0; state = STOPPED; return S_OK; }
    HRESULT OnClockPause(int64_t system) override { std::lock_guard hold(lock); offset = at(system); state = PAUSED; return S_OK; }
    HRESULT OnClockRestart(int64_t system) override { std::lock_guard hold(lock); since = system; state = RUNNING; return S_OK; }
    HRESULT OnClockSetRate(int64_t system, float rate) override { std::lock_guard hold(lock); offset = at(system); since = system; speed = rate; return S_OK; }
};

class PresentationClock final : public Object<IMFPresentationClock, IMFRateControl, IMFShutdown> {
    std::mutex lock;
    Ref<IMFPresentationTimeSource> source;
    std::vector<Ref<IMFClockStateSink>> sinks;
    DWORD state = INVALID;
    float speed = 1;
    bool gone = false;
    // The source first, then every sink.
    template <class F> HRESULT all(F f) {
        std::vector<Ref<IMFClockStateSink>> to;
        { std::lock_guard hold(lock); if (auto s = query<IMFClockStateSink>(source)) to.push_back(s); to.insert(to.end(), sinks.begin(), sinks.end()); }
        HRESULT r = S_OK;
        for (auto &s : to) if (HRESULT e = f(s.get()); failed(e)) r = e;
        return r;
    }
    HRESULT to(DWORD next) {
        std::lock_guard hold(lock);
        if (gone) return MF_E_SHUTDOWN;
        if (!source) return MF_E_CLOCK_NO_TIME_SOURCE;
        if (state == next || (next == PAUSED && state != RUNNING)) return state == next ? MF_E_CLOCK_STATE_ALREADY_SET : MF_E_INVALIDREQUEST;
        state = next;
        return S_OK;
    }
public:
    HRESULT GetClockCharacteristics(Out<DWORD> f) override { std::lock_guard hold(lock); return source ? source->GetClockCharacteristics(f) : MF_E_CLOCK_NO_TIME_SOURCE; }
    HRESULT GetCorrelatedTime(DWORD r, Out<int64_t> t, Out<int64_t> s) override { Ref<IMFPresentationTimeSource> o; { std::lock_guard hold(lock); o = source; } return o ? o->GetCorrelatedTime(r, t, s) : MF_E_CLOCK_NO_TIME_SOURCE; }
    HRESULT GetContinuityKey(Out<DWORD> k) override { if (!k) return E_POINTER; *k = 0; return S_OK; }
    HRESULT GetState(DWORD, Out<DWORD> s) override { if (!s) return E_POINTER; std::lock_guard hold(lock); *s = state; return S_OK; }
    HRESULT GetProperties(ClockProperties *p) override { { std::lock_guard hold(lock); if (!source) return MF_E_CLOCK_NO_TIME_SOURCE; } return clock_properties(p); }
    HRESULT SetTimeSource(IMFPresentationTimeSource *s) override { if (!s) return E_INVALIDARG; std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; source = Ref<IMFPresentationTimeSource>::share(s); return S_OK; }
    HRESULT GetTimeSource(IMFPresentationTimeSource **out) override { std::lock_guard hold(lock); return lend(out, source, MF_E_CLOCK_NO_TIME_SOURCE); }
    HRESULT GetTime(Out<int64_t> t) override { int64_t s; return t ? GetCorrelatedTime(0, t, { &s }) : E_POINTER; }
    HRESULT AddClockStateSink(IMFClockStateSink *s) override {
        if (!s) return E_INVALIDARG;
        DWORD now;
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; sinks.push_back(Ref<IMFClockStateSink>::share(s)); now = state; }
        // One that comes later hears at once that the clock runs.
        int64_t t = 0;
        if (now == RUNNING && !failed(GetTime({ &t }))) s->OnClockStart(system_time(), t);
        return S_OK;
    }
    HRESULT RemoveClockStateSink(IMFClockStateSink *s) override {
        Ref<IMFClockStateSink> held;                    // let go of without the lock
        std::lock_guard hold(lock);
        for (auto i = sinks.begin(); i != sinks.end(); ++i) if (i->get() == s) { held = *i; sinks.erase(i); return S_OK; }
        return E_INVALIDARG;
    }
    HRESULT Start(int64_t offset) override {
        bool again;
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; if (!source) return MF_E_CLOCK_NO_TIME_SOURCE; again = state == PAUSED && offset == CURRENT_POSITION; if (offset == CURRENT_POSITION && state != PAUSED && state != RUNNING) offset = 0; state = RUNNING; }
        Time now = system_time();
        return all([&](IMFClockStateSink *s) { return again ? s->OnClockRestart(now) : s->OnClockStart(now, offset); });
    }
    HRESULT Stop() override { HRESULT r = to(STOPPED); Time now = system_time(); return failed(r) ? r : all([&](IMFClockStateSink *s) { return s->OnClockStop(now); }); }
    HRESULT Pause() override { HRESULT r = to(PAUSED); Time now = system_time(); return failed(r) ? r : all([&](IMFClockStateSink *s) { return s->OnClockPause(now); }); }
    HRESULT SetRate(BOOL, float rate) override { if (!(rate > 0)) return MF_E_UNSUPPORTED_RATE; { std::lock_guard hold(lock); speed = rate; } Time now = system_time(); return all([&](IMFClockStateSink *s) { return s->OnClockSetRate(now, rate); }); }
    HRESULT GetRate(BOOL *thin, float *rate) override { if (thin) *thin = 0; if (!rate) return E_POINTER; std::lock_guard hold(lock); *rate = speed; return S_OK; }
    HRESULT Shutdown() override { std::vector<Ref<IMFClockStateSink>> old; std::lock_guard hold(lock); gone = true; old.swap(sinks); return S_OK; }
    HRESULT GetShutdownStatus(Out<DWORD> s) override { if (!s) return E_POINTER; std::lock_guard hold(lock); if (!gone) return MF_E_INVALIDREQUEST; *s = 1; return S_OK; }
};

// Topologies. A node knows its neighbours without holding them: the topology does that.

enum : DWORD { OUTPUT_NODE = 0, SOURCE_NODE = 1, TRANSFORM_NODE = 2, TEE_NODE = 3 };
static std::recursive_mutex &graph() { static auto &l = *new std::recursive_mutex; return l; }
static uint64_t next_id() { static std::atomic<uint64_t> n{ 1 }; return n++; }

class Node final : public Attributed<IMFTopologyNode> {
public:
    struct Link { Node *to = nullptr; DWORD index = 0; Ref<IMFMediaType> type; };
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A11");
    DWORD type;
    uint64_t id = next_id();
    Ref<IUnknown> object;
    std::vector<Link> in, out;
    explicit Node(DWORD type) : type(type) {}
    ~Node() override { std::lock_guard hold(graph()); for (auto &l : in) if (l.to) l.to->out[l.index].to = nullptr; for (auto &l : out) if (l.to) l.to->in[l.index].to = nullptr; }
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    static void join(Node *a, DWORD from, Node *b, DWORD to) {
        std::lock_guard hold(graph());
        if (a->out.size() <= from) a->out.resize(from + 1);
        if (b->in.size() <= to) b->in.resize(to + 1);
        a->DisconnectOutput(from);
        if (auto &l = b->in[to]; l.to) l.to->DisconnectOutput(l.index);
        a->out[from].to = b; a->out[from].index = to;
        b->in[to].to = a; b->in[to].index = from;
    }
    HRESULT SetObject(IUnknown *o) override { std::lock_guard hold(graph()); object = Ref<IUnknown>::share(o); return S_OK; }
    HRESULT GetObject(IUnknown **o) override { std::lock_guard hold(graph()); return lend(o, object, E_FAIL); }
    HRESULT GetNodeType(DWORD *t) override { if (!t) return E_POINTER; *t = type; return S_OK; }
    HRESULT GetTopoNodeID(uint64_t *i) override { if (!i) return E_POINTER; *i = id; return S_OK; }
    HRESULT SetTopoNodeID(uint64_t i) override { id = i; return S_OK; }
    HRESULT GetInputCount(DWORD *n) override { if (!n) return E_POINTER; std::lock_guard hold(graph()); *n = static_cast<DWORD>(in.size()); return S_OK; }
    HRESULT GetOutputCount(DWORD *n) override { if (!n) return E_POINTER; std::lock_guard hold(graph()); *n = static_cast<DWORD>(out.size()); return S_OK; }
    HRESULT ConnectOutput(DWORD n, IMFTopologyNode *to, DWORD input) override {
        auto b = mine<Node>(to);
        if (!b || n > 255 || input > 255 || type == OUTPUT_NODE || b->type == SOURCE_NODE) return E_INVALIDARG;
        join(this, n, b.get(), input);
        return S_OK;
    }
    HRESULT DisconnectOutput(DWORD n) override {
        std::lock_guard hold(graph());
        if (n >= out.size() || !out[n].to) return MF_E_NOT_FOUND;
        out[n].to->in[out[n].index].to = nullptr;
        out[n].to = nullptr;
        return S_OK;
    }
    static HRESULT get(std::vector<Link> &of, DWORD n, IMFTopologyNode **to, DWORD *index) {
        if (!to || !index) return E_POINTER;
        *to = nullptr;
        std::lock_guard hold(graph());
        if (n >= of.size() || !of[n].to) return MF_E_NOT_FOUND;
        of[n].to->AddRef();
        *to = of[n].to;
        *index = of[n].index;
        return S_OK;
    }
    HRESULT GetInput(DWORD n, IMFTopologyNode **from, DWORD *output) override { return get(in, n, from, output); }
    HRESULT GetOutput(DWORD n, IMFTopologyNode **to, DWORD *input) override { return get(out, n, to, input); }
    static HRESULT prefer(std::vector<Link> &of, DWORD n, IMFMediaType *t) { std::lock_guard hold(graph()); if (n > 255) return E_INVALIDARG; if (of.size() <= n) of.resize(n + 1); of[n].type = Ref<IMFMediaType>::share(t); return S_OK; }
    static HRESULT preferred(std::vector<Link> &of, DWORD n, IMFMediaType **t) { std::lock_guard hold(graph()); if (t) *t = nullptr; return n < of.size() ? lend(t, of[n].type, E_FAIL) : E_INVALIDARG; }
    HRESULT SetOutputPrefType(DWORD n, IMFMediaType *t) override { return type == OUTPUT_NODE ? E_NOTIMPL : prefer(out, n, t); }
    HRESULT GetOutputPrefType(DWORD n, IMFMediaType **t) override { return preferred(out, n, t); }
    HRESULT SetInputPrefType(DWORD n, IMFMediaType *t) override { return type == SOURCE_NODE ? E_NOTIMPL : prefer(in, n, t); }
    HRESULT GetInputPrefType(DWORD n, IMFMediaType **t) override { return preferred(in, n, t); }
    HRESULT CloneFrom(IMFTopologyNode *node) override {
        auto o = mine<Node>(node);
        if (!o) return E_POINTER;
        if (o->type != type) return MF_E_INVALIDREQUEST;
        std::lock_guard hold(graph());
        id = o->id;
        object = o->object;
        auto types = [](auto &to, auto &of) { to.resize(std::max(to.size(), of.size())); for (size_t i = 0; i < of.size(); i++) to[i].type = of[i].type; };
        types(in, o->in);
        types(out, o->out);
        return o->store->CopyAllItems(store.get());
    }
};
class Topology final : public Attributed<IMFTopology> {
    uint64_t id = next_id();
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A12");
    std::vector<Ref<Node>> nodes;
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    HRESULT GetTopologyID(uint64_t *i) override { if (!i) return E_POINTER; *i = id; return S_OK; }
    HRESULT AddNode(IMFTopologyNode *node) override {
        auto n = mine<Node>(node);
        if (!n) return E_POINTER;
        std::lock_guard hold(graph());
        for (auto &o : nodes) if (o->id == n->id) return E_INVALIDARG;
        nodes.push_back(n);
        return S_OK;
    }
    HRESULT RemoveNode(IMFTopologyNode *node) override {
        auto n = mine<Node>(node);
        std::lock_guard hold(graph());
        for (auto i = nodes.begin(); i != nodes.end(); ++i) if (i->get() == n.get()) {
            for (DWORD k = 0; k < n->out.size(); k++) n->DisconnectOutput(k);
            for (auto &l : n->in) if (l.to) l.to->DisconnectOutput(l.index);
            nodes.erase(i);
            return S_OK;
        }
        return E_INVALIDARG;
    }
    HRESULT GetNodeCount(WORD *n) override { if (!n) return E_POINTER; std::lock_guard hold(graph()); *n = static_cast<WORD>(nodes.size()); return S_OK; }
    HRESULT GetNode(WORD i, IMFTopologyNode **out) override { if (!out) return E_POINTER; *out = nullptr; std::lock_guard hold(graph()); if (i >= nodes.size()) return MF_E_INVALIDINDEX; *out = Ref<Node>(nodes[i]).give(); return S_OK; }
    HRESULT Clear() override { std::vector<Ref<Node>> old; std::lock_guard hold(graph()); old.swap(nodes); return S_OK; }
    HRESULT CloneFrom(IMFTopology *from) override {
        auto o = mine<Topology>(from);
        if (!o) return E_POINTER;
        Clear();
        std::lock_guard hold(graph());
        std::map<Node *, Node *> made;
        for (auto &n : o->nodes) { Ref<Node> c(new Node(n->type)); c->CloneFrom(n.get()); made[n.get()] = c.get(); nodes.push_back(c); }
        for (auto &n : o->nodes) for (size_t i = 0; i < n->out.size(); i++) if (auto to = made.find(n->out[i].to); to != made.end()) Node::join(made[n.get()], static_cast<DWORD>(i), to->second, n->out[i].index);
        return o->store->CopyAllItems(store.get());
    }
    HRESULT GetNodeByID(uint64_t i, IMFTopologyNode **out) override { if (!out) return E_POINTER; *out = nullptr; std::lock_guard hold(graph()); for (auto &n : nodes) if (n->id == i) { *out = Ref<Node>(n).give(); return S_OK; } return MF_E_NOT_FOUND; }
    HRESULT collect(DWORD type, IMFCollection **out) {
        if (!out) return E_POINTER;
        auto *c = new_collection();
        std::lock_guard hold(graph());
        for (auto &n : nodes) if (n->type == type) c->AddElement(n.get());
        return hand(out, c);
    }
    HRESULT GetSourceNodeCollection(IMFCollection **out) override { return collect(SOURCE_NODE, out); }
    HRESULT GetOutputNodeCollection(IMFCollection **out) override { return collect(OUTPUT_NODE, out); }
};
// Puts the decoder that the bridge would use between a compressed stream and what comes after it.
class Loader final : public Object<IMFTopoLoader> {
    HRESULT Load(IMFTopology *partial, IMFTopology **full, IMFTopology *) override {
        if (!partial || !full) return E_POINTER;
        *full = nullptr;
        Ref<Topology> t(new Topology);
        HRESULT r = t->CloneFrom(partial);
        if (failed(r)) return r;
        std::vector<Ref<Node>> sources;
        { std::lock_guard hold(graph()); for (auto &n : t->nodes) if (n->type == SOURCE_NODE) sources.push_back(n); }
        for (auto &s : sources) {
            auto d = get_object<IMFStreamDescriptor>(s.get(), MF_TOPONODE_STREAM_DESCRIPTOR);
            IMFMediaTypeHandler *h = nullptr;
            IMFMediaType *is = nullptr;
            if (!d || failed(d->GetMediaTypeHandler(&h)) || !h) return MF_E_TOPO_UNSUPPORTED;
            Ref<IMFMediaTypeHandler> handler(h);
            if (failed(h->GetCurrentMediaType(&is)) || !is) return MF_E_TOPO_UNSUPPORTED;
            Ref<IMFMediaType> type(is);
            BOOL packed = 0;
            type->IsCompressedFormat({ &packed });
            Node *next = s->out.empty() ? nullptr : s->out[0].to;
            if (!packed || !next || next->type == TRANSFORM_NODE) continue;
            auto p = parameters_of(type.get());
            if (!p || !media::can_decode(p->codec_id)) return MF_E_TOPO_CODEC_NOT_FOUND;
            auto decoder = decoder_for(type.get());
            if (!decoder) continue;                     // one that has no transform is decoded all the same
            Ref<Node> n(new Node(TRANSFORM_NODE));
            n->object = Ref<IUnknown>(decoder);
            DWORD input = s->out[0].index;
            Node::join(s.get(), 0, n.get(), 0);
            Node::join(n.get(), 0, next, input);
            t->nodes.push_back(n);
        }
        *full = t.give();
        return S_OK;
    }
};

// Sinks.

// What a frame is in a type that a sink wants: a buffer for a picture or for sound.
class Shape {
    const PixelKind *kind = nullptr;
    int width = 0, height = 0, stride = 0;
    audio::Format format;
    std::unique_ptr<media::Resampler> resampler;
    media::Scaler scaler;
public:
    bool video = false;
    Shape() = default;
    bool set(IMFMediaType *t, const media::Feed::Track &of) {
        video = of.is->codec_type == AVMEDIA_TYPE_VIDEO;
        if (video) {
            width = of.is->width; height = of.is->height;
            return read_picture(t, kind, width, height, stride) && kind;
        }
        format = { audio::Sample::s16, static_cast<uint32_t>(of.is->ch_layout.nb_channels), static_cast<uint32_t>(of.is->sample_rate), 0 };
        return read_sound(t, format);
    }
    void flush() { if (resampler) resampler->reset(); }
    // The bytes of it, and how long they last.
    Ref<IMFSample> sample(const Frame &f) {
        if (video) {
            uint8_t *to;
            media::Picture p = { kind->format, kind->swapped, width, height, std::abs(stride) };
            auto b = picture_buffer(p, to);
            if (!b || !scaler.convert(f.get(), p, to, stride)) return {};
            return sample_of(b.get(), f->pts, f->duration);
        }
        std::vector<uint8_t> bytes;
        if (!resampler) resampler = std::make_unique<media::Resampler>(format);
        if (!resampler->convert(f.get(), bytes) || bytes.empty()) return {};
        return sample_of(buffer_of(bytes.data(), bytes.size()).get(), f->pts, static_cast<Time>(bytes.size() / format.frame()) * SECOND / format.rate);
    }
};

struct GrabberOutlet final : Outlet {
    Ref<IMFSampleGrabberSinkCallback> to;
    Shape shape;
    bool by_clock = true;
    bool timed() override { return by_clock; }
    bool all() override { return true; }
    void take(const Frame &f) override {
        auto s = shape.sample(f);
        IMFMediaBuffer *b = nullptr;
        if (!s || failed(s->ConvertToContiguousBuffer(&b)) || !b) return;
        Ref<IMFMediaBuffer> held(b);
        BYTE *p = nullptr;
        DWORD size = 0;
        int64_t length = 0;
        s->GetSampleDuration({ &length });
        if (failed(b->Lock({ &p }, { nullptr }, { &size }))) return;
        to->OnProcessSample(shape.video ? MFMediaType_Video : MFMediaType_Audio, 0, f->pts, length, p, size);
        b->Unlock();
    }
    void flush() override { shape.flush(); }
};

// A stream sink of the program's own, which asks for each sample by an event.
class ForeignOutlet final : public Outlet, public std::enable_shared_from_this<ForeignOutlet> {
    struct Events final : Object<IMFAsyncCallback> {
        std::weak_ptr<ForeignOutlet> to;
        HRESULT GetParameters(Out<DWORD>, Out<DWORD>) override { return E_NOTIMPL; }
        HRESULT Invoke(IMFAsyncResult *r) override { if (auto t = to.lock()) t->event(r); return S_OK; }
    };
    std::mutex lock;
    int wanted = 0;
    bool finished = false;
    Ref<Events> events;
    void event(IMFAsyncResult *r) {
        IMFMediaEvent *e = nullptr;
        if (failed(sink->EndGetEvent(r, &e)) || !e) return;
        DWORD type = 0;
        e->GetType({ &type });
        e->Release();
        std::function<void()> w;
        { std::lock_guard hold(lock); if (type == MEStreamSinkRequestSample) wanted++; if (type == MEStreamSinkMarker) finished = true; w = wake; }
        if (w) w();
        sink->BeginGetEvent(events.get(), nullptr);
    }
public:
    Ref<IMFStreamSink> sink;
    Shape shape;
    std::function<void()> wake;                         // set under `lock` by `listen`
    void listen(std::function<void()> w) {
        { std::lock_guard hold(lock); wake = std::move(w); }
        if (events) return;
        events = Ref<Events>(new Events);
        events->to = weak_from_this();
        sink->BeginGetEvent(events.get(), nullptr);
    }
    // Agrees on a type with the sink's handler.
    HRESULT agree(const media::Feed::Track &of) {
        IMFMediaTypeHandler *h = nullptr;
        if (failed(sink->GetMediaTypeHandler(&h)) || !h) return MF_E_INVALIDMEDIATYPE;
        Ref<IMFMediaTypeHandler> handler(h);
        IMFMediaType *t = nullptr;
        if (!failed(h->GetCurrentMediaType(&t)) && t) { Ref<IMFMediaType> now(t); if (shape.set(t, of)) return S_OK; }
        auto offer = [&](Ref<IMFMediaType> type) {
            IMFMediaType *closest = nullptr;
            HRESULT r = h->IsMediaTypeSupported(type.get(), &closest);
            if (closest) closest->Release();
            return !failed(r) && !failed(h->SetCurrentMediaType(type.get())) && shape.set(type.get(), of);
        };
        auto full = [&](const GUID &sub) -> Ref<IMFMediaType> {
            if (of.is->codec_type == AVMEDIA_TYPE_VIDEO) { auto k = pixel_kind(sub); return k ? picture_type(*k, of.is->width, of.is->height, two(static_cast<uint32_t>(of.rate.num), static_cast<uint32_t>(of.rate.den)), two(1, 1)) : Ref<IMFMediaType>(); }
            if (!(sub == MFAudioFormat_PCM) && !(sub == MFAudioFormat_Float)) return {};
            return sound_type({ sub == MFAudioFormat_Float ? audio::Sample::f32 : audio::Sample::s16, static_cast<uint32_t>(of.is->ch_layout.nb_channels), static_cast<uint32_t>(of.is->sample_rate), 0 });
        };
        DWORD count = 0;
        h->GetMediaTypeCount({ &count });
        for (DWORD i = 0; i < std::min(count, 100u); i++) {
            t = nullptr;
            if (failed(h->GetMediaTypeByIndex(i, &t)) || !t) continue;
            Ref<IMFMediaType> theirs(t);
            if (auto f = full(get_guid(t, MF_MT_SUBTYPE)); f && offer(f)) return S_OK;
        }
        for (auto &sub : { MFVideoFormat_NV12, MFVideoFormat_YUY2, MFVideoFormat_RGB32, MFVideoFormat_ARGB32, MFAudioFormat_Float, MFAudioFormat_PCM }) if (auto f = full(sub); f && ((sub == MFAudioFormat_Float || sub == MFAudioFormat_PCM) == (of.is->codec_type == AVMEDIA_TYPE_AUDIO)) && offer(f)) return S_OK;
        return MF_E_INVALIDMEDIATYPE;
    }
    bool timed() override { return false; }             // it has the clock itself
    bool room() override { std::lock_guard hold(lock); return wanted > 0; }
    void take(const Frame &f) override { { std::lock_guard hold(lock); wanted--; } if (auto s = shape.sample(f)) { s->SetUINT32(MFSampleExtension_CleanPoint, 1); sink->ProcessSample(shown(s.get())); } }
    void flush() override { { std::lock_guard hold(lock); wanted = 0; finished = false; } shape.flush(); sink->Flush(); }
    void end() override { { std::lock_guard hold(lock); finished = false; } if (failed(sink->PlaceMarker(1, nullptr, nullptr))) { std::lock_guard hold(lock); finished = true; } }     // the end of a segment
    bool done() override { std::lock_guard hold(lock); return finished; }
};

// The renderers of the bridge's own: a media sink with one stream, whose outlet a session finds.
class Renderer;
class RendererStream final : public Generator<IMFStreamSink, IMFMediaTypeHandler> {
    Renderer &of;
    Ref<IMFMediaType> now;
public:
    explicit RendererStream(Renderer &r) : of(r) {}
    // It lives as long as its sink.
    ULONG AddRef() override;
    ULONG Release() override;
    HRESULT GetMediaSink(IMFMediaSink **out) override;
    HRESULT GetIdentifier(Out<DWORD> id) override { if (!id) return E_POINTER; *id = 0; return S_OK; }
    HRESULT GetMediaTypeHandler(IMFMediaTypeHandler **out) override { if (!out) return E_POINTER; AddRef(); *out = this; return S_OK; }
    HRESULT ProcessSample(IMFSample *) override { return MF_E_NOT_INITIALIZED; }        // a session gives it what it plays
    HRESULT PlaceMarker(DWORD, const PropValue *, const PropValue *) override { return MF_E_NOT_INITIALIZED; }
    HRESULT Flush() override { return S_OK; }
    bool video() const;
    HRESULT IsMediaTypeSupported(IMFMediaType *t, IMFMediaType **closest) override {
        if (closest) *closest = nullptr;
        if (!t) return E_POINTER;
        if (!(get_guid(t, MF_MT_MAJOR_TYPE) == (video() ? MFMediaType_Video : MFMediaType_Audio))) return MF_E_INVALIDMEDIATYPE;
        GUID sub = get_guid(t, MF_MT_SUBTYPE);
        return (video() ? pixel_kind(sub) != nullptr : sub == MFAudioFormat_PCM || sub == MFAudioFormat_Float) ? S_OK : MF_E_INVALIDMEDIATYPE;
    }
    HRESULT GetMediaTypeCount(Out<DWORD> n) override { if (!n) return E_POINTER; *n = video() ? 3 : 2; return S_OK; }
    HRESULT GetMediaTypeByIndex(DWORD i, IMFMediaType **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        const GUID all[] = { MFVideoFormat_NV12, MFVideoFormat_YUY2, MFVideoFormat_RGB32, MFAudioFormat_Float, MFAudioFormat_PCM };
        if (i >= (video() ? 3u : 2u)) return MF_E_NO_MORE_TYPES;
        auto t = new_type();
        t->SetGUID(MF_MT_MAJOR_TYPE, video() ? MFMediaType_Video : MFMediaType_Audio);
        t->SetGUID(MF_MT_SUBTYPE, all[video() ? i : 3 + i]);
        *out = t.give();
        return S_OK;
    }
    HRESULT SetCurrentMediaType(IMFMediaType *t) override { HRESULT r = IsMediaTypeSupported(t, nullptr); if (!failed(r)) now = Ref<IMFMediaType>::share(t); return r; }
    HRESULT GetCurrentMediaType(IMFMediaType **out) override { if (out) *out = nullptr; return lend(out, now, MF_E_NOT_INITIALIZED); }
    HRESULT GetMajorType(mbi::out<uint32_t, mbi::fixed(4)> t) override { if (!t) return E_POINTER; memcpy(t.to, video() ? &MFMediaType_Video : &MFMediaType_Audio, 16); return S_OK; }
};
class Renderer final : public Object<IMFMediaSink, IMFGetService, IMFSimpleAudioVolume, IMFAudioStreamVolume, IMFVideoDisplayControl> {
    RendererStream stream{ *this };
    Ref<IMFPresentationClock> clock;
    std::mutex lock;
    float level = 1, sides[2] = { 1, 1 };
    bool mute = false;
    DWORD prefs = 0, border = 0, aspect = 1;
    bool full = false;
    void sound() { if (speaker) { speaker->volume(mute ? 0 : level); speaker->balance(sides[0], sides[1]); } }
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A13");
    std::shared_ptr<Speaker> speaker;
    std::shared_ptr<Screen> screen;
    Ref<IMFSampleGrabberSinkCallback> grabber;
    Ref<IMFMediaType> wanted;                           // the grabber's
    bool ignores_clock = false;
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    bool video() const { return screen || (grabber && get_guid(wanted.get(), MF_MT_MAJOR_TYPE) == MFMediaType_Video); }
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        // Only those of its own kind.
        if (out && ((!screen && iid == mbi::iid<IMFVideoDisplayControl>) || (!speaker && (iid == mbi::iid<IMFSimpleAudioVolume> || iid == mbi::iid<IMFAudioStreamVolume>)))) { *out = nullptr; return E_NOINTERFACE; }
        return Object::QueryInterface(iid, out);
    }
    HRESULT GetCharacteristics(Out<DWORD> f) override { if (!f) return E_POINTER; *f = 1; return S_OK; }        // its streams are fixed
    HRESULT AddStreamSink(DWORD, IMFMediaType *, IMFStreamSink **out) override { if (out) *out = nullptr; return hr(0xC00D4A38); }      // MF_E_STREAMSINKS_FIXED
    HRESULT RemoveStreamSink(DWORD) override { return hr(0xC00D4A38); }
    HRESULT GetStreamSinkCount(Out<DWORD> n) override { if (!n) return E_POINTER; *n = 1; return S_OK; }
    HRESULT GetStreamSinkByIndex(DWORD i, IMFStreamSink **out) override { if (!out) return E_POINTER; *out = nullptr; if (i) return MF_E_INVALIDINDEX; stream.AddRef(); *out = &stream; return S_OK; }
    HRESULT GetStreamSinkById(DWORD i, IMFStreamSink **out) override { HRESULT r = GetStreamSinkByIndex(i, out); return r == MF_E_INVALIDINDEX ? MF_E_INVALIDSTREAMNUMBER : r; }
    HRESULT SetPresentationClock(IMFPresentationClock *c) override { std::lock_guard hold(lock); clock = Ref<IMFPresentationClock>::share(c); return S_OK; }
    HRESULT GetPresentationClock(IMFPresentationClock **out) override { if (out) *out = nullptr; std::lock_guard hold(lock); return lend(out, clock, MF_E_NO_CLOCK); }
    HRESULT Shutdown() override { stream.queue->Shutdown(); std::lock_guard hold(lock); clock = {}; return S_OK; }
    HRESULT GetService(const GUID &, const GUID &iid, mbi::any out) override { return QueryInterface(iid, out); }
    HRESULT SetMasterVolume(float v) override { if (!(v >= 0 && v <= 1)) return E_INVALIDARG; std::lock_guard hold(lock); level = v; sound(); return S_OK; }
    HRESULT GetMasterVolume(float *v) override { if (!v) return E_POINTER; std::lock_guard hold(lock); *v = level; return S_OK; }
    HRESULT SetMute(BOOL m) override { std::lock_guard hold(lock); mute = m; sound(); return S_OK; }
    HRESULT GetMute(BOOL *m) override { if (!m) return E_POINTER; std::lock_guard hold(lock); *m = mute; return S_OK; }
    HRESULT GetChannelCount(UINT *n) override { if (!n) return E_POINTER; *n = 2; return S_OK; }
    HRESULT SetChannelVolume(UINT i, float v) override { if (i > 1 || !(v >= 0 && v <= 1)) return E_INVALIDARG; std::lock_guard hold(lock); sides[i] = v; sound(); return S_OK; }
    HRESULT GetChannelVolume(UINT i, float *v) override { if (i > 1 || !v) return E_INVALIDARG; std::lock_guard hold(lock); *v = sides[i]; return S_OK; }
    HRESULT SetAllVolumes(UINT n, const float *v) override { if (n != 2 || !v) return E_INVALIDARG; HRESULT r = SetChannelVolume(0, v[0]); return failed(r) ? r : SetChannelVolume(1, v[1]); }
    HRESULT GetAllVolumes(UINT n, float *v) override { if (n != 2 || !v) return E_INVALIDARG; std::lock_guard hold(lock); v[0] = sides[0]; v[1] = sides[1]; return S_OK; }
    HRESULT GetNativeVideoSize(SIZE *size, SIZE *shape) override { if (!size && !shape) return E_POINTER; SIZE s, a; s = screen->size(&a); if (size) *size = s; if (shape) *shape = a; return S_OK; }
    HRESULT GetIdealVideoSize(SIZE *least, SIZE *most) override { if (!least && !most) return E_POINTER; if (least) *least = { 1, 1 }; if (most) *most = { 16384, 16384 }; return S_OK; }
    HRESULT SetVideoPosition(const NormalizedRect *from, const RECT *to) override {
        if (!from && !to) return E_POINTER;
        if (from && !(from->left >= 0 && from->top >= 0 && from->right <= 1 && from->bottom <= 1 && from->left < from->right && from->top < from->bottom)) return E_INVALIDARG;
        if (to && (to->left > to->right || to->top > to->bottom)) return E_INVALIDARG;
        screen->place(from, to);
        return S_OK;
    }
    HRESULT GetVideoPosition(NormalizedRect *from, RECT *to) override { if (!from || !to) return E_POINTER; screen->placed(*from, *to); return S_OK; }
    HRESULT SetAspectRatioMode(DWORD mode) override { if (mode & ~7u) return E_INVALIDARG; aspect = mode; screen->keep_shape(mode & 1); return S_OK; }
    HRESULT GetAspectRatioMode(DWORD *mode) override { if (!mode) return E_POINTER; *mode = aspect; return S_OK; }
    HRESULT SetVideoWindow(HWND w) override { if (!w || !user("IsWindow", "ik", w.value)) return E_INVALIDARG; screen->window(w); return S_OK; }
    HRESULT GetVideoWindow(Out<HWND> w) override { if (!w) return E_POINTER; *w = screen->window(); return S_OK; }
    HRESULT RepaintVideo() override { screen->repaint(); return S_OK; }
    HRESULT GetCurrentImage(void *header, Out<BYTE *> dib, DWORD *size, int64_t *time) override {
        if (!header || !dib || !size) return E_POINTER;
        auto f = screen->picture();
        DWORD all = 0;
        auto *d = dib_of(f, all);
        if (!d) return MF_E_INVALIDREQUEST;
        // The header is apart from the bits.
        memcpy(header, d, 40);
        memmove(d, d + 40, all - 40);
        *dib = d;
        *size = all - 40;
        if (time) *time = f->pts;
        return S_OK;
    }
    HRESULT SetBorderColor(DWORD c) override { border = c; screen->border(c); return S_OK; }
    HRESULT GetBorderColor(DWORD *c) override { if (!c) return E_POINTER; *c = border; return S_OK; }
    HRESULT SetRenderingPrefs(DWORD f) override { prefs = f; return S_OK; }
    HRESULT GetRenderingPrefs(DWORD *f) override { if (!f) return E_POINTER; *f = prefs; return S_OK; }
    HRESULT SetFullscreen(BOOL on) override { full = on; return S_OK; }         // the window is the program's to make large
    HRESULT GetFullscreen(BOOL *on) override { if (!on) return E_POINTER; *on = full; return S_OK; }
};
ULONG RendererStream::AddRef() { return of.AddRef(); }
ULONG RendererStream::Release() { return of.Release(); }
HRESULT RendererStream::GetMediaSink(IMFMediaSink **out) { if (!out) return E_POINTER; of.AddRef(); *out = &of; return S_OK; }
bool RendererStream::video() const { return of.video(); }
// DirectShow's EVR has its IMFVideoDisplayControl from here.
HRESULT make_display(std::shared_ptr<Screen> screen, const GUID &iid, mbi::any out);
static Ref<Renderer> sound_renderer() { Ref<Renderer> r(new Renderer); r->speaker = std::make_shared<Speaker>(); return r; }
static Ref<Renderer> picture_renderer(HWND w) { Ref<Renderer> r(new Renderer); r->screen = std::make_shared<Screen>(); r->screen->window(w); return r; }

HRESULT make_display(std::shared_ptr<Screen> screen, const GUID &iid, mbi::any out) {
    *out = nullptr;
    Ref<Renderer> r(new Renderer);
    r->screen = std::move(screen);
    return r->QueryInterface(iid, out);
}

class RendererActivate final : public Attributed<IMFActivate> {
    std::function<Ref<Renderer>()> make;
    std::mutex lock;
    Ref<Renderer> made;
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A14");
    explicit RendererActivate(std::function<Ref<Renderer>()> m) : make(std::move(m)) {}
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    Ref<Renderer> renderer() {
        std::lock_guard hold(lock);
        if (!made) { made = make(); made->ignores_clock = get_u32(store.get(), MF_SAMPLEGRABBERSINK_IGNORE_CLOCK); }
        return made;
    }
    HRESULT ActivateObject(const GUID &iid, mbi::any out) override { return out ? renderer()->QueryInterface(iid, out) : E_POINTER; }
    HRESULT ShutdownObject() override { Ref<Renderer> old; { std::lock_guard hold(lock); std::swap(old, made); } if (old) old->Shutdown(); return S_OK; }
    HRESULT DetachObject() override { return E_NOTIMPL; }
};

// The session.

class Session final : public Generator<IMFMediaSession, IMFGetService, IMFRateControl, IMFRateSupport> {
    struct Show {                                       // a topology that is ready to be played
        Ref<IMFTopology> is;
        std::shared_ptr<media::Feed> feed;
        std::vector<Player::Line> lines;
        std::shared_ptr<Speaker> speaker;
        std::vector<Ref<Renderer>> renderers;
        std::vector<std::shared_ptr<ForeignOutlet>> foreign;
        std::vector<Ref<IMFMediaSink>> sinks;
        std::vector<Ref<IMFSampleGrabberSinkCallback>> grabbers;
        Time from = 0;
    };
    std::mutex lock;
    bool gone = false;
    Worker worker;                                      // what the session does, one after another
    std::deque<std::shared_ptr<Show>> shows;            // the first one is on
    std::shared_ptr<Player> player;
    uint64_t round = 0;                                 // tells the players' news apart
    int starts = 0;
    enum { stopped, playing, paused, closed } state = stopped;
    float speed = 1;
    Ref<PresentationClock> clock{ new PresentationClock };
    Ref<TimeSource> time{ new TimeSource };

    void post(std::function<void()> what) { AddRef(); worker.post([what = std::move(what), held = std::make_shared<Ref<Session>>(this)] { what(); }); }
    std::shared_ptr<Player> now() { std::lock_guard hold(lock); return player; }
    void topology_status(IMFTopology *t, DWORD status) {
        PropValue v{};
        v.vt = VT_UNKNOWN;
        v.object = shown(t);
        auto e = new_event(MESessionTopologyStatus, GUID_NULL, S_OK, &v);
        if (e) { e->SetUINT32(MF_EVENT_TOPOLOGY_STATUS, status); queue->QueueEvent(e.get()); }
    }
    // What an output node leads to.
    HRESULT output(Node &n, int track, Show &s) {
        auto &of = s.feed->tracks[static_cast<size_t>(track)];
        Ref<IUnknown> object;
        { std::lock_guard hold(graph()); object = n.object; }
        if (!object) return MF_E_TOPO_UNSUPPORTED;
        Ref<Renderer> r;
        if (auto a = mine<RendererActivate>(object.get())) r = a->renderer();
        Ref<IMFStreamSink> stream;
        if (!r) {
            Ref<IMFMediaSink> sink = query<IMFMediaSink>(object);
            stream = query<IMFStreamSink>(object);
            if (auto a = query<IMFActivate>(object); a && !stream && !sink) {
                void *p = nullptr;
                if (!failed(a->ActivateObject(mbi::iid<IMFStreamSink>, { &p })) && p) stream = Ref<IMFStreamSink>(static_cast<IMFStreamSink *>(p));
                else if (p = nullptr; !failed(a->ActivateObject(mbi::iid<IMFMediaSink>, { &p })) && p) sink = Ref<IMFMediaSink>(static_cast<IMFMediaSink *>(p));
            }
            IMFStreamSink *found = nullptr;
            if (!stream && sink && !failed(sink->GetStreamSinkById(get_u32(&n, MF_TOPONODE_STREAMID), &found))) stream = Ref<IMFStreamSink>(found);
            if (!stream) return MF_E_TOPO_UNSUPPORTED;
            IMFMediaSink *of_stream = nullptr;
            if (!sink && !failed(stream->GetMediaSink(&of_stream))) sink = Ref<IMFMediaSink>(of_stream);
            r = mine<Renderer>(sink.get());
            if (!r && sink && std::none_of(s.sinks.begin(), s.sinks.end(), [&](auto &o) { return o.get() == sink.get(); })) s.sinks.push_back(sink);
        }
        if (!r) {
            auto o = std::make_shared<ForeignOutlet>();
            o->sink = stream;
            HRESULT e = o->agree(of);
            if (failed(e)) return e;
            s.foreign.push_back(o);
            s.lines.push_back({ track, o });
            return S_OK;
        }
        if (r->video() != (of.is->codec_type == AVMEDIA_TYPE_VIDEO)) return MF_E_INVALIDMEDIATYPE;
        s.renderers.push_back(r);
        if (r->speaker) { if (!s.speaker) { s.speaker = r->speaker; s.lines.push_back({ track, s.speaker }); } }
        else if (r->screen) s.lines.push_back({ track, r->screen });
        else {
            auto o = std::make_shared<GrabberOutlet>();
            o->to = r->grabber;
            o->by_clock = !r->ignores_clock;
            if (!o->shape.set(r->wanted.get(), of)) return MF_E_INVALIDMEDIATYPE;
            s.lines.push_back({ track, o });
            s.grabbers.push_back(r->grabber);
        }
        return S_OK;
    }
    HRESULT build(IMFTopology *is, std::shared_ptr<Show> &out) {
        auto t = mine<Topology>(is);
        if (!t) return E_INVALIDARG;
        auto s = std::make_shared<Show>();
        s->is = Ref<IMFTopology>::share(is);
        std::vector<Ref<Node>> outputs;
        { std::lock_guard hold(graph()); for (auto &n : t->nodes) if (n->type == OUTPUT_NODE) outputs.push_back(n); }
        Ref<IMFMediaSource> source;
        for (auto &n : outputs) {
            Ref<Node> from = n;
            for (int depth = 0; from && from->type != SOURCE_NODE && depth < 32; depth++) { std::lock_guard hold(graph()); from = from->in.empty() ? Ref<Node>() : Ref<Node>::share(from->in[0].to); }
            if (!from || from->type != SOURCE_NODE) continue;               // one that nothing comes to
            auto of = get_object<IMFMediaSource>(from.get(), MF_TOPONODE_SOURCE);
            auto stream = get_object<IMFStreamDescriptor>(from.get(), MF_TOPONODE_STREAM_DESCRIPTOR);
            if (!of || !stream) return hr(0xC00D5215);                      // MF_E_TOPO_MISSING_SOURCE
            HRESULT r = S_OK;
            if (!source) {
                source = of;
                if (!(s->feed = feed_of(of.get(), r))) return r;
                s->from = static_cast<Time>(get_u64(from.get(), MF_TOPONODE_MEDIASTART));
            } else if (source.get() != of.get()) return MF_E_TOPO_UNSUPPORTED;      // only one source at a time
            int track = track_of(of.get(), stream.get());
            if (track < 0 || static_cast<size_t>(track) >= s->feed->tracks.size()) return MF_E_INVALIDSTREAMNUMBER;
            if (!media::can_decode(s->feed->tracks[static_cast<size_t>(track)].is->codec_id)) return MF_E_TOPO_CODEC_NOT_FOUND;
            if (failed(r = output(*n.get(), track, *s))) return r;
        }
        if (s->lines.empty()) return MF_E_TOPO_UNSUPPORTED;
        out = s;
        return S_OK;
    }
    // Makes the player of the first topology.
    void prepare() {
        auto s = shows.front();
        uint64_t mine_ = ++round;
        auto p = std::make_shared<Player>(s->feed, s->lines, s->speaker, [this, mine_](Player::What w, HRESULT r) {
            // Not if the session is just going away, which waits for this.
            ULONG n = references.load();
            while (n && !references.compare_exchange_weak(n, n + 1)) {}
            if (!n) return;
            post([this, mine_, w, r] { if (mine_ == round) news(w, r); });
            Release();
        });
        for (auto &o : s->foreign) { std::weak_ptr<Player> to = p; o->listen([to] { if (auto q = to.lock()) q->wake(); }); }
        clock->SetTimeSource(time.get());
        // A sink adds itself to the clock's, as the documentation asks of it.
        for (auto &k : s->sinks) k->SetPresentationClock(clock.get());
        for (auto &r : s->renderers) r->SetPresentationClock(clock.get());
        for (auto &g : s->grabbers) { g->OnSetPresentationClock(clock.get()); clock->AddClockStateSink(g.get()); }
        p->rate(static_cast<double>(speed));
        if (s->from) p->seek(s->from);
        std::lock_guard hold(lock);
        player = p;
    }
    void drop() {                                       // the first topology
        std::shared_ptr<Player> old;
        { std::lock_guard hold(lock); std::swap(old, player); }
        round++;
        old = nullptr;
        if (shows.empty()) return;
        auto s = shows.front();
        shows.pop_front();
        clock->Stop();
        for (auto &g : s->grabbers) clock->RemoveClockStateSink(g.get());
        for (auto &k : s->sinks) k->SetPresentationClock(nullptr);
        for (auto &r : s->renderers) if (r->screen) r->screen->clear();
    }
    void news(Player::What w, HRESULT r) {
        auto p = now();
        if (!p || shows.empty()) return;
        auto top = shows.front()->is;
        switch (w) {
            case Player::STARTED:
                state = playing;
                if (starts <= 0) break;
                starts = 0;
                clock->Start(p->now());
                tell(MESessionStarted);
                topology_status(top.get(), 200);        // MF_TOPOSTATUS_STARTED_SOURCE
                break;
            case Player::PAUSED: if (state == playing) state = paused; clock->Pause(); tell(MESessionPaused); break;
            case Player::STOPPED: state = stopped; clock->Stop(); tell(MESessionStopped); break;
            case Player::SEEKED: break;
            case Player::ENDED:
                state = stopped;
                tell(MEEndOfPresentation);
                topology_status(top.get(), 400);        // MF_TOPOSTATUS_ENDED
                if (shows.size() > 1) { drop(); prepare(); starts = 1; now()->play(); break; }
                clock->Stop();
                tell(MESessionEnded);
                break;
            case Player::FAILED: tell(MEError, r); break;
        }
    }
    bool is_gone() { std::lock_guard hold(lock); return gone; }
    HRESULT wish(std::function<void()> what) { if (is_gone()) return MF_E_SHUTDOWN; post(std::move(what)); return S_OK; }
public:
    static constexpr GUID MINE = mbi::guid_of("5B0C9B0E-1B0D-4B2E-9C55-0F2C1D9C6A15");
    void begin() { time->follow([this] { auto p = now(); return p ? p->now() : 0; }); }
    ~Session() override { time->follow(nullptr); std::shared_ptr<Player> old; { std::lock_guard hold(lock); std::swap(old, player); } }
    HRESULT SetTopology(DWORD flags, IMFTopology *t) override {
        if (!t && !(flags & 4)) return E_INVALIDARG;
        auto held = Ref<IMFTopology>::share(t);
        return wish([this, flags, held] {
            if (flags & 4) { drop(); return; }          // takes the current one away
            std::shared_ptr<Show> s;
            HRESULT r = build(held.get(), s);
            if (flags & 1) while (!shows.empty()) drop();
            PropValue v{};
            v.vt = VT_UNKNOWN;
            v.object = shown(held.get());
            tell(MESessionTopologySet, r, &v);
            if (failed(r)) return;
            shows.push_back(s);
            if (shows.size() == 1) { prepare(); state = stopped; }
            topology_status(held.get(), 100);           // MF_TOPOSTATUS_READY
            PropValue caps{};
            if (auto e = new_event(MESessionCapabilitiesChanged, GUID_NULL, S_OK, &caps)) { e->SetUINT32(MF_EVENT_SESSIONCAPS, 0x17); e->SetUINT32(MF_EVENT_SESSIONCAPS_DELTA, 0x17); queue->QueueEvent(e.get()); }
        });
    }
    HRESULT ClearTopologies() override { return wish([this] { while (shows.size() > 1) shows.pop_back(); if (state != playing && state != paused) drop(); tell(MESessionTopologiesCleared); }); }
    HRESULT Start(const GUID *format, const PropValue *position) override {
        if (!position) return E_INVALIDARG;
        if (format && !(*format == GUID_NULL)) return MF_E_UNSUPPORTED_TIME_FORMAT;
        if (position->vt != VT_EMPTY && position->vt != VT_I8) return MF_E_UNSUPPORTED_TIME_FORMAT;
        bool seek = position->vt == VT_I8;
        Time to = seek ? position->i64 : 0;
        return wish([this, seek, to] {
            auto p = now();
            if (!p) { tell(MESessionStarted, MF_E_INVALIDREQUEST); return; }
            starts++;
            if (seek) p->seek(to);
            p->play();
        });
    }
    HRESULT Pause() override { return wish([this] { auto p = now(); if (p && state != stopped) p->pause(); else tell(MESessionPaused, hr(0xC00D4A3F)); }); }      // MF_E_SESSION_PAUSEWHILESTOPPED
    HRESULT Stop() override { return wish([this] { if (auto p = now()) p->stop(); else tell(MESessionStopped); }); }
    HRESULT Close() override { return wish([this] { while (!shows.empty()) drop(); state = closed; tell(MESessionClosed); }); }
    HRESULT Shutdown() override {
        { std::lock_guard hold(lock); if (gone) return MF_E_SHUTDOWN; gone = true; }
        post([this] { while (!shows.empty()) drop(); clock->Shutdown(); });
        queue->Shutdown();
        return S_OK;
    }
    HRESULT GetClock(IMFClock **out) override { if (!out) return E_POINTER; *out = Ref<PresentationClock>(clock).give(); return S_OK; }
    HRESULT GetSessionCapabilities(DWORD *f) override { if (!f) return E_POINTER; *f = 0x17; return S_OK; }         // start, seek, pause, faster forward
    HRESULT GetFullTopology(DWORD flags, uint64_t id, IMFTopology **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        // Kept by the worker, which gives it from there.
        auto done = std::make_shared<std::pair<std::mutex, std::condition_variable>>();
        auto found = std::make_shared<std::pair<bool, Ref<IMFTopology>>>();
        if (HRESULT r = wish([this, flags, id, done, found] {
            for (auto &s : shows) { uint64_t i = 0; s->is->GetTopologyID(&i); if (flags & 1 || i == id) { found->second = s->is; break; } }
            std::lock_guard hold(done->first);
            found->first = true;
            done->second.notify_all();
        }); failed(r)) return r;
        std::unique_lock hold(done->first);
        done->second.wait(hold, [&] { return found->first; });
        return lend(out, found->second, MF_E_NOT_FOUND);
    }
    HRESULT GetService(const GUID &service, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (service == MF_RATE_CONTROL_SERVICE) return QueryInterface(iid, out);
        struct Turn { std::mutex lock; std::condition_variable changed; bool done = false; std::vector<Ref<Renderer>> all; };
        auto t = std::make_shared<Turn>();
        if (HRESULT r = wish([this, t] { std::lock_guard hold(t->lock); if (!shows.empty()) t->all = shows.front()->renderers; t->done = true; t->changed.notify_all(); }); failed(r)) return r;
        { std::unique_lock hold(t->lock); t->changed.wait(hold, [&] { return t->done; }); }
        for (auto &r : t->all) if (!failed(r->QueryInterface(iid, out))) return S_OK;
        return t->all.empty() ? MF_E_NOT_AVAILABLE : E_NOINTERFACE;
    }
    HRESULT SetRate(BOOL thin, float rate) override {
        if (thin || !(rate >= 0.1f && rate <= 8)) return MF_E_UNSUPPORTED_RATE;
        return wish([this, rate] { speed = rate; if (auto p = now()) p->rate(static_cast<double>(rate)); clock->SetRate(0, rate); PropValue v{}; v.vt = VT_R4; v.f32 = rate; tell(MESessionRateChanged, S_OK, &v); });
    }
    HRESULT GetRate(BOOL *thin, float *rate) override { if (thin) *thin = 0; if (rate) *rate = speed; return rate ? S_OK : E_POINTER; }
    HRESULT GetSlowestRate(DWORD d, BOOL thin, float *rate) override { if (!rate) return E_POINTER; if (d) return hr(0xC00D9C50); if (thin) return hr(0xC00D9C52); *rate = 0.1f; return S_OK; }       // MF_E_REVERSE_UNSUPPORTED, MF_E_THINNING_UNSUPPORTED
    HRESULT GetFastestRate(DWORD d, BOOL thin, float *rate) override { HRESULT r = GetSlowestRate(d, thin, rate); if (!failed(r)) *rate = 8; return r; }
    HRESULT IsRateSupported(BOOL thin, float rate, float *nearest) override { if (nearest) *nearest = std::clamp(rate, 0.1f, 8.0f); return thin || !(rate >= 0.1f && rate <= 8) ? MF_E_UNSUPPORTED_RATE : S_OK; }
};

static HRESULT MFCreateMediaSession(IMFAttributes *, IMFMediaSession **out) { if (!out) return E_POINTER; auto *s = new Session; s->begin(); *out = s; return S_OK; }
static HRESULT MFCreateTopology(IMFTopology **out) { return hand(out, static_cast<IMFTopology *>(new Topology)); }
static HRESULT MFCreateTopologyNode(DWORD type, IMFTopologyNode **out) { return !out ? E_POINTER : type > TEE_NODE ? E_INVALIDARG : hand(out, static_cast<IMFTopologyNode *>(new Node(type))); }
static HRESULT MFCreateTopoLoader(IMFTopoLoader **out) { return hand(out, static_cast<IMFTopoLoader *>(new Loader)); }
static HRESULT MFCreatePresentationClock(IMFPresentationClock **out) { return hand(out, static_cast<IMFPresentationClock *>(new PresentationClock)); }
static HRESULT MFCreateSystemTimeSource(IMFPresentationTimeSource **out) { return hand(out, static_cast<IMFPresentationTimeSource *>(new TimeSource)); }
static HRESULT MFCreateAudioRenderer(IMFAttributes *, IMFMediaSink **out) { return out ? (*out = sound_renderer().give(), S_OK) : E_POINTER; }
static HRESULT MFCreateAudioRendererActivate(IMFActivate **out) { return hand(out, static_cast<IMFActivate *>(new RendererActivate(sound_renderer))); }
static HRESULT MFCreateVideoRenderer(const GUID &iid, mbi::any out) { if (!out) return E_POINTER; *out = nullptr; return picture_renderer(0)->QueryInterface(iid, out); }
static HRESULT MFCreateVideoRendererActivate(HWND w, IMFActivate **out) { return hand(out, static_cast<IMFActivate *>(new RendererActivate([w] { return picture_renderer(w); }))); }
static HRESULT MFCreateSampleGrabberSinkActivate(IMFMediaType *t, IMFSampleGrabberSinkCallback *c, IMFActivate **out) {
    if (!t || !c || !out) return E_POINTER;
    auto type = Ref<IMFMediaType>::share(t);
    auto to = Ref<IMFSampleGrabberSinkCallback>::share(c);
    return hand(out, static_cast<IMFActivate *>(new RendererActivate([type, to] { Ref<Renderer> r(new Renderer); r->grabber = to; r->wanted = type; return r; })));
}
static HRESULT MFShutdownObject(IUnknown *o) { if (auto s = query<IMFShutdown>(o)) return s->Shutdown(); return S_OK; }
static HRESULT MFRequireProtectedEnvironment(IMFPresentationDescriptor *p) { return p ? S_FALSE : E_POINTER; }
// Partial: Mast has no Windows Media, see docs/specification.md, so there are no ASF files. They are here as programs that import them
// don't start without.
static HRESULT MFCreateASFContentInfo(mbi::out<void *> out) { if (!out) return E_POINTER; *out = nullptr; return E_NOTIMPL; }
static HRESULT MFCreateASFProfile(mbi::out<void *> out) { if (!out) return E_POINTER; *out = nullptr; return E_NOTIMPL; }
static HRESULT MFCreateASFMediaSinkActivate(mbi::wide, IUnknown *, mbi::out<void *> out) { if (!out) return E_POINTER; *out = nullptr; return E_NOTIMPL; }

extern const std::vector<mbi_export> session_exports = { MBI_EXPORT(MFCreateASFContentInfo, MFCreateASFContentInfo), MBI_EXPORT(MFCreateASFProfile, MFCreateASFProfile), MBI_EXPORT(MFCreateASFMediaSinkActivate, MFCreateASFMediaSinkActivate),
    MBI_EXPORT(MFCreateMediaSession, MFCreateMediaSession), MBI_EXPORT(MFCreateTopology, MFCreateTopology), MBI_EXPORT(MFCreateTopologyNode, MFCreateTopologyNode),
    MBI_EXPORT(MFCreateTopoLoader, MFCreateTopoLoader), MBI_EXPORT(MFCreatePresentationClock, MFCreatePresentationClock), MBI_EXPORT(MFCreateSystemTimeSource, MFCreateSystemTimeSource), MBI_EXPORT(MFCreateAudioRenderer, MFCreateAudioRenderer),
    MBI_EXPORT(MFCreateAudioRendererActivate, MFCreateAudioRendererActivate), MBI_EXPORT(MFCreateVideoRenderer, MFCreateVideoRenderer), MBI_EXPORT(MFCreateVideoRendererActivate, MFCreateVideoRendererActivate),
    MBI_EXPORT(MFCreateSampleGrabberSinkActivate, MFCreateSampleGrabberSinkActivate), MBI_EXPORT(MFShutdownObject, MFShutdownObject), MBI_EXPORT(MFRequireProtectedEnvironment, MFRequireProtectedEnvironment) };
