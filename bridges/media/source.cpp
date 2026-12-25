// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Media sources: the one that the bridge has for every kind of file, the source resolver that makes it, and what a
// source of the program's own gives. From Microsoft's documentation of "Writing a Custom Media Source" and of each method.
#include "media.hpp"
#include <algorithm>
#include <deque>

using media::File, media::Packet, media::Time;

std::string mime_of(const std::string &format, bool video) {
    auto has = [&](const char *name) { return format.find(name) != std::string::npos; };
    if (has("mp4")) return video ? "video/mp4" : "audio/mp4";
    if (has("matroska")) return video ? "video/x-matroska" : "audio/x-matroska";
    if (has("avi")) return "video/avi";
    if (has("mpegts")) return "video/vnd.dlna.mpeg-tts";
    if (has("mpeg")) return "video/mpeg";
    if (has("mp3")) return "audio/mpeg";
    if (has("wav")) return "audio/wav";
    if (has("flac")) return "audio/x-flac";
    if (has("ogg")) return video ? "video/ogg" : "audio/ogg";
    if (has("aac")) return "audio/vnd.dlna.adts";
    return "application/octet-stream";
}
Ref<IMFSample> packed_sample(const AVPacket *p) {
    auto s = sample_of(buffer_of(p->data, static_cast<size_t>(p->size)).get(), media::time_of(p), p->duration);
    if (s && p->flags & AV_PKT_FLAG_KEY) s->SetUINT32(MFSampleExtension_CleanPoint, 1);
    return s;
}

class Source;
class Stream final : public Generator<IMFMediaStream> {
public:
    Ref<Source> source;
    Ref<IMFStreamDescriptor> is;
    int track;
    bool chosen = false, ended = false, had = false;    // under the source's lock
    std::deque<Ref<IUnknown>> wanted;
    Stream(Ref<Source> s, Ref<IMFStreamDescriptor> is, int track);
    ~Stream() override;
    HRESULT GetMediaSource(IMFMediaSource **out) override;
    HRESULT GetStreamDescriptor(IMFStreamDescriptor **out) override { return lend(out, is); }
    HRESULT RequestSample(IUnknown *token) override;
};
class Source final : public Generator<IMFMediaSource, IMFGetService, IMFRateSupport, IMFRateControl> {
    enum State { stopped, playing, paused, gone };
    std::mutex lock;
    State state = stopped;
    std::vector<Ref<Stream>> streams;
    std::vector<Ref<IMFStreamDescriptor>> descriptors;
    Worker worker;
    float speed = 1;
    // One sample for each wish, in the order of the wishes.
    void serve(Ref<Stream> s) {
        Ref<IUnknown> token;
        {
            std::lock_guard hold(lock);
            if (state != playing || !s->chosen || s->wanted.empty() || s->ended) return;
            token = s->wanted.front();
            s->wanted.pop_front();
        }
        int track = s->track;
        Packet p = file->read(track);
        if (p) {
            auto sample = packed_sample(p.get());
            if (sample && token) sample->SetUnknown(MFSampleExtension_Token, token.get());
            if (sample) s->tell(MEMediaSample, sample.get());
            return;
        }
        bool last;
        {
            std::lock_guard hold(lock);
            s->ended = true;
            s->wanted.clear();
            last = std::all_of(streams.begin(), streams.end(), [](auto &o) { return !o->chosen || o->ended; });
        }
        s->tell(MEEndOfStream);
        if (last) tell(MEEndOfPresentation);
    }
public:
    static constexpr GUID MINE = mbi::guid_of("9C1E5B0A-6D3F-4E0C-9B4F-3A5D1C6E7F03");
    std::shared_ptr<File> file;
    explicit Source(std::shared_ptr<File> f) : file(std::move(f)) {
        for (size_t i = 0; i < file->tracks.size(); i++) {
            if (file->tracks[i].is->codec_type == AVMEDIA_TYPE_DATA) continue;
            auto d = new_stream_descriptor(static_cast<DWORD>(i + 1), { type_of(file->tracks[i]) });
            if (!d) continue;
            if (!file->tracks[i].language.empty()) d->SetString(MF_SD_LANGUAGE, { widen(file->tracks[i].language).c_str() });
            IMFMediaTypeHandler *h = nullptr;
            IMFMediaType *t = nullptr;
            if (!failed(d->GetMediaTypeHandler(&h)) && h) { if (!failed(h->GetMediaTypeByIndex(0, &t)) && t) { h->SetCurrentMediaType(t); t->Release(); } h->Release(); }
            descriptors.push_back(d);
        }
    }
    void *other(const GUID &iid) override { return iid == MINE ? this : nullptr; }
    bool any() const { return !descriptors.empty(); }
    HRESULT GetCharacteristics(Out<DWORD> out) override { if (!out) return E_POINTER; std::lock_guard hold(lock); if (state == gone) return MF_E_SHUTDOWN; *out = 2 | 4; return S_OK; }     // it can seek and pause
    HRESULT CreatePresentationDescriptor(IMFPresentationDescriptor **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        { std::lock_guard hold(lock); if (state == gone) return MF_E_SHUTDOWN; }
        auto p = new_presentation(descriptors);
        if (!p) return E_OUTOFMEMORY;
        // The first track of each kind is chosen.
        bool video = false, sound = false;
        for (size_t i = 0; i < descriptors.size(); i++) {
            DWORD id = 0;
            descriptors[i]->GetStreamIdentifier({ &id });
            bool &had = file->tracks[id - 1].is->codec_type == AVMEDIA_TYPE_VIDEO ? video : sound;
            if (!had) p->SelectStream(static_cast<DWORD>(i)); else p->DeselectStream(static_cast<DWORD>(i));
            had = true;
        }
        if (file->duration) p->SetUINT64(MF_PD_DURATION, static_cast<uint64_t>(file->duration));
        if (int64_t size = file->bytes->size(); size > 0) p->SetUINT64(MF_PD_TOTAL_FILE_SIZE, static_cast<uint64_t>(size));
        p->SetString(MF_PD_MIME_TYPE, { widen(mime_of(file->format, video)).c_str() });
        *out = p.give();
        return S_OK;
    }
    HRESULT Start(IMFPresentationDescriptor *what, const GUID *format, const PropValue *position) override {
        if (!what || !position) return E_INVALIDARG;
        if (format && !(*format == GUID_NULL)) return MF_E_UNSUPPORTED_TIME_FORMAT;
        if (position->vt != VT_EMPTY && position->vt != VT_I8) return MF_E_UNSUPPORTED_TIME_FORMAT;
        bool seek = position->vt == VT_I8;
        Time to = seek ? position->i64 : 0;
        std::vector<int> choice(file->tracks.size());
        DWORD count = 0;
        what->GetStreamDescriptorCount({ &count });
        for (DWORD i = 0; i < count; i++) {
            BOOL on = 0;
            IMFStreamDescriptor *d = nullptr;
            DWORD id = 0;
            if (failed(what->GetStreamDescriptorByIndex(i, { &on }, &d)) || !d) continue;
            if (!failed(d->GetStreamIdentifier({ &id })) && id && id <= choice.size()) choice[id - 1] = on;
            d->Release();
        }
        struct Told { Ref<Stream> stream; bool fresh; };
        std::vector<Told> told;
        bool was_running, resumed;
        {
            std::lock_guard hold(lock);
            if (state == gone) return MF_E_SHUTDOWN;
            was_running = state != stopped;
            resumed = state == paused && !seek;
            for (auto &d : descriptors) {
                DWORD id = 0;
                d->GetStreamIdentifier({ &id });
                int track = static_cast<int>(id) - 1;
                Ref<Stream> s;
                for (auto &o : streams) if (o->track == track) s = o;
                bool on = choice[static_cast<size_t>(track)];
                file->want(track, on);
                if (!on) { if (s) { s->chosen = false; s->wanted.clear(); } continue; }
                bool fresh = !s;
                if (fresh) { s = Ref<Stream>(new Stream(Ref<Source>::share(this), d, track)); streams.push_back(s); }
                s->chosen = true;
                if (seek || !was_running) { s->ended = false; if (seek) s->wanted.clear(); }
                told.push_back({ s, fresh });
            }
            if (seek || !was_running) file->seek(to);
            state = playing;
        }
        for (auto &t : told) tell(t.fresh ? MENewStream : MEUpdatedStream, static_cast<IMFMediaStream *>(t.stream.get()));
        PropValue v = *position;
        bool jumped = was_running && seek;
        if (!was_running && !seek) { v.vt = VT_I8; v.i64 = 0; }
        tell(jumped ? MESourceSeeked : MESourceStarted, S_OK, &v);
        for (auto &t : told) {
            t.stream->tell(jumped && !t.fresh ? MEStreamSeeked : MEStreamStarted, S_OK, &v);
            if (resumed) { size_t n; { std::lock_guard hold(lock); n = t.stream->wanted.size(); } while (n--) want(t.stream); }
        }
        return S_OK;
    }
    void want(Ref<Stream> s) { auto me = Ref<Source>::share(this); worker.post([me, s] { me->serve(s); }); }
    HRESULT ask(Stream *s, IUnknown *token) {
        {
            std::lock_guard hold(lock);
            if (state == gone) return MF_E_SHUTDOWN;
            if (state == stopped || !s->chosen) return MF_E_INVALIDREQUEST;
            if (s->ended) return MF_E_END_OF_STREAM;
            s->wanted.push_back(Ref<IUnknown>::share(token));
        }
        want(Ref<Stream>::share(s));
        return S_OK;
    }
    HRESULT halt(State to, DWORD event, DWORD stream_event) {
        std::vector<Ref<Stream>> all;
        {
            std::lock_guard hold(lock);
            if (state == gone) return MF_E_SHUTDOWN;
            if (to == paused && state != playing) return MF_E_MEDIA_SOURCE_WRONGSTATE;
            state = to;
            for (auto &s : streams) if (s->chosen) { if (to == stopped) s->wanted.clear(); all.push_back(s); }
        }
        tell(event);
        for (auto &s : all) s->tell(stream_event);
        return S_OK;
    }
    HRESULT Stop() override { return halt(stopped, MESourceStopped, MEStreamStopped); }
    HRESULT Pause() override { return halt(paused, MESourcePaused, MEStreamPaused); }
    HRESULT Shutdown() override {
        std::vector<Ref<Stream>> all;
        { std::lock_guard hold(lock); if (state == gone) return MF_E_SHUTDOWN; state = gone; all.swap(streams); }
        for (auto &s : all) s->queue->Shutdown();
        queue->Shutdown();
        return S_OK;
    }
    HRESULT GetService(const GUID &service, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        return service == MF_RATE_CONTROL_SERVICE ? QueryInterface(iid, out) : MF_E_UNSUPPORTED_SERVICE;
    }
    HRESULT GetSlowestRate(DWORD, BOOL, float *rate) override { if (!rate) return E_POINTER; *rate = 0; return S_OK; }
    HRESULT GetFastestRate(DWORD, BOOL, float *rate) override { if (!rate) return E_POINTER; *rate = 8; return S_OK; }
    HRESULT IsRateSupported(BOOL, float rate, float *nearest) override { float r = std::clamp(rate, 0.f, 8.f); if (nearest) *nearest = r; return r == rate ? S_OK : MF_E_UNSUPPORTED_RATE; }
    HRESULT SetRate(BOOL thin, float rate) override { if (HRESULT r = IsRateSupported(thin, rate, nullptr)) return r; speed = rate; return S_OK; }
    HRESULT GetRate(BOOL *thin, float *rate) override { if (thin) *thin = 0; if (rate) *rate = speed; return S_OK; }
};
Stream::Stream(Ref<Source> s, Ref<IMFStreamDescriptor> is, int track) : source(std::move(s)), is(std::move(is)), track(track) {}
Stream::~Stream() = default;
HRESULT Stream::GetMediaSource(IMFMediaSource **out) { if (!out) return E_POINTER; source->AddRef(); *out = source.get(); return S_OK; }
HRESULT Stream::RequestSample(IUnknown *token) { return source->ask(this, token); }

Ref<IMFMediaSource> new_source(std::shared_ptr<File> file) {
    auto s = Ref<Source>(new Source(std::move(file)));
    return s->any() ? Ref<IMFMediaSource>(s.give()) : Ref<IMFMediaSource>();
}
std::shared_ptr<File> file_of(IUnknown *source) { auto s = mine<Source>(source); return s ? s->file : nullptr; }

// A source of the program's own, asked for one sample at a time.
class Foreign final : public media::Feed {
    struct Each { DWORD id = 0, index = 0; Ref<IMFMediaStream> stream; bool ended = false; Time last = 0; };
    Ref<IMFMediaSource> source;
    Ref<IMFPresentationDescriptor> what;
    std::vector<Each> each;
    std::mutex lock;
    bool started = false;
    Time at = media::NO_TIME;
    // The next event, with its value as an object if it has one.
    static HRESULT next(IMFMediaEventGenerator *of, DWORD &type, Ref<IUnknown> &object) {
        IMFMediaEvent *e = nullptr;
        HRESULT r = of->GetEvent(0, &e), status = S_OK;
        if (failed(r) || !e) return failed(r) ? r : E_FAIL;
        Ref<IMFMediaEvent> held(e);
        e->GetType({ &type });
        e->GetStatus({ &status });
        PropValue v{};
        object = {};
        if (!failed(e->GetValue({ &v })) && v.vt == VT_UNKNOWN) object = Ref<IUnknown>(v.object);
        return failed(status) || type == MEError ? (failed(status) ? status : E_FAIL) : S_OK;
    }
    bool start() {
        for (size_t i = 0; i < each.size(); i++) { if (tracks[i].wanted) what->SelectStream(each[i].index); else what->DeselectStream(each[i].index); each[i].ended = false; }
        PropValue v{};
        if (at != media::NO_TIME) { v.vt = VT_I8; v.i64 = at; }
        GUID none{};
        if (failed(source->Start(what.get(), &none, &v))) return false;
        for (;;) {
            DWORD type = 0;
            Ref<IUnknown> o;
            if (failed(next(source.get(), type, o))) return false;
            if (type == MENewStream || type == MEUpdatedStream) {
                auto s = query<IMFMediaStream>(o);
                IMFStreamDescriptor *d = nullptr;
                DWORD id = 0;
                if (!s || failed(s->GetStreamDescriptor(&d)) || !d) continue;
                d->GetStreamIdentifier({ &id });
                d->Release();
                for (auto &e : each) if (e.id == id) e.stream = s;
            }
            if (type == MESourceStarted || type == MESourceSeeked) break;
        }
        return started = true;
    }
public:
    explicit Foreign(IMFMediaSource *s) : source(Ref<IMFMediaSource>::share(s)) {}
    HRESULT open() {
        IMFPresentationDescriptor *p = nullptr;
        HRESULT r = source->CreatePresentationDescriptor(&p);
        if (failed(r) || !p) return failed(r) ? r : E_FAIL;
        what = Ref<IMFPresentationDescriptor>(p);
        duration = static_cast<Time>(get_u64(p, MF_PD_DURATION));
        DWORD count = 0;
        p->GetStreamDescriptorCount({ &count });
        for (DWORD i = 0; i < count; i++) {
            BOOL on = 0;
            IMFStreamDescriptor *d = nullptr;
            IMFMediaTypeHandler *h = nullptr;
            IMFMediaType *t = nullptr;
            if (failed(p->GetStreamDescriptorByIndex(i, { &on }, &d)) || !d) continue;
            Ref<IMFStreamDescriptor> descriptor(d);
            if (failed(d->GetMediaTypeHandler(&h)) || !h) continue;
            Ref<IMFMediaTypeHandler> handler(h);
            if ((failed(h->GetCurrentMediaType(&t)) || !t) && (failed(h->GetMediaTypeByIndex(0, &t)) || !t)) continue;
            Ref<IMFMediaType> type(t);
            h->SetCurrentMediaType(t);
            Track k;
            k.is = parameters_of(t);
            if (!k.is) continue;
            if (uint64_t rate = get_u64(t, MF_MT_FRAME_RATE)) k.rate = { static_cast<int>(rate >> 32), static_cast<int>(rate) };
            k.duration = duration;
            k.wanted = on;
            Each e;
            d->GetStreamIdentifier({ &e.id });
            e.index = i;
            tracks.push_back(k);
            each.push_back(e);
        }
        return tracks.empty() ? MF_E_INVALIDMEDIATYPE : S_OK;
    }
    Packet read(int &track) override {
        std::lock_guard hold(lock);
        if (!started && !start()) return nullptr;
        int i = track;
        if (i < 0) for (size_t k = 0; k < each.size(); k++) if (tracks[k].wanted && !each[k].ended && each[k].stream && (i < 0 || each[k].last < each[static_cast<size_t>(i)].last)) i = static_cast<int>(k);
        if (i < 0 || static_cast<size_t>(i) >= each.size()) return nullptr;
        track = i;
        auto &e = each[static_cast<size_t>(i)];
        if (!e.stream || e.ended || failed(e.stream->RequestSample(nullptr))) { e.ended = true; return nullptr; }
        for (;;) {
            DWORD type = 0;
            Ref<IUnknown> o;
            if (failed(next(e.stream.get(), type, o)) || type == MEEndOfStream) { e.ended = true; return nullptr; }
            if (type != MEMediaSample) continue;
            auto p = packet_of(query<IMFSample>(o).get());
            if (p && media::time_of(p.get()) != media::NO_TIME) e.last = media::time_of(p.get());
            return p;
        }
    }
    bool seek(Time to) override { std::lock_guard hold(lock); at = to; for (auto &e : each) e.last = to; return start(); }
    void want(int track, bool wanted) override {
        std::lock_guard hold(lock);
        auto i = static_cast<size_t>(track);
        if (i >= tracks.size() || tracks[i].wanted == wanted) return;
        tracks[i].wanted = wanted;
        started = false;
    }
};
std::shared_ptr<media::Feed> feed_of(IMFMediaSource *source, HRESULT &error) {
    error = S_OK;
    if (auto f = file_of(source)) return f;
    auto f = std::make_shared<Foreign>(source);
    error = f->open();
    return failed(error) ? nullptr : f;
}

// The resolver.

constexpr DWORD WANT_SOURCE = 1, WANT_BYTES = 2, IS_SOURCE = 0, IS_BYTES = 1;
struct Cancel final : Object<IUnknown> {};
struct Found final : Object<IUnknown> { HRESULT status = S_OK; DWORD type = 0; Ref<IUnknown> object; };
static HRESULT resolve(std::shared_ptr<media::Bytes> bytes, const std::string &name, DWORD flags, DWORD *type, IUnknown **out) {
    if (flags & WANT_BYTES && !(flags & WANT_SOURCE)) { if (type) *type = IS_BYTES; return hand(out, static_cast<IUnknown *>(new_byte_stream(bytes))); }
    auto file = File::open(bytes, name);
    auto source = file ? new_source(file) : Ref<IMFMediaSource>();
    if (!source) return MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
    if (type) *type = IS_SOURCE;
    // Programs use it as the source that it is without asking for that interface, and on Windows it is the same object.
    if (host->narrow) host->object_for_program(source.get(), &mbi::interface<IMFMediaSource>); else host->expose_object(source.get(), &mbi::interface<IMFMediaSource>);
    *out = source.give();
    return S_OK;
}
class Resolver final : public Object<IMFSourceResolver> {
    HRESULT begin(std::function<HRESULT(DWORD *, IUnknown **)> what, IUnknown **cancel, IMFAsyncCallback *callback, IUnknown *state) {
        if (!callback) return E_POINTER;
        if (cancel) *cancel = new Cancel;
        auto found = Ref<Found>(new Found);
        auto result = new_result(found.get(), callback, state);
        post(MULTITHREADED_QUEUE, [=] {
            IUnknown *o = nullptr;
            found->status = what(&found->type, &o);
            found->object = Ref<IUnknown>(o);
            complete(result.get(), found->status);
        });
        return S_OK;
    }
    HRESULT end(IMFAsyncResult *result, DWORD *type, IUnknown **out) {
        if (!result || !out) return E_POINTER;
        *out = nullptr;
        IUnknown *o = nullptr;
        if (failed(result->GetObject(&o)) || !o) return E_INVALIDARG;
        Ref<IUnknown> held(o);
        auto *found = static_cast<Found *>(o);
        if (failed(found->status)) return found->status;
        if (type) *type = found->type;
        return lend(out, found->object, E_FAIL);
    }
public:
    HRESULT CreateObjectFromURL(mbi::wide url, DWORD flags, IUnknown *, DWORD *type, IUnknown **out) override {
        if (!url || !out) return E_POINTER;
        *out = nullptr;
        std::shared_ptr<media::Bytes> bytes;
        HRESULT r = open_url(url, bytes);
        return failed(r) ? r : resolve(bytes, narrow(url), flags, type, out);
    }
    HRESULT CreateObjectFromByteStream(IMFByteStream *stream, mbi::wide url, DWORD flags, IUnknown *, DWORD *type, IUnknown **out) override {
        if (!stream || !out) return E_POINTER;
        *out = nullptr;
        return resolve(bytes_of(stream), url ? narrow(url) : "", flags | WANT_SOURCE, type, out);
    }
    HRESULT BeginCreateObjectFromURL(mbi::wide url, DWORD flags, IUnknown *, IUnknown **cancel, IMFAsyncCallback *callback, IUnknown *state) override {
        if (!url) return E_POINTER;
        std::u16string name = url.at;
        auto me = Ref<Resolver>::share(this);
        return begin([=](DWORD *type, IUnknown **out) { return me->CreateObjectFromURL({ name.c_str() }, flags, nullptr, type, out); }, cancel, callback, state);
    }
    HRESULT EndCreateObjectFromURL(IMFAsyncResult *result, DWORD *type, IUnknown **out) override { return end(result, type, out); }
    HRESULT BeginCreateObjectFromByteStream(IMFByteStream *stream, mbi::wide url, DWORD flags, IUnknown *, IUnknown **cancel, IMFAsyncCallback *callback, IUnknown *state) override {
        if (!stream) return E_POINTER;
        std::u16string name = url ? url.at : u"";
        auto me = Ref<Resolver>::share(this);
        auto from = Ref<IMFByteStream>::share(stream);
        return begin([=](DWORD *type, IUnknown **out) { return me->CreateObjectFromByteStream(from.get(), { name.c_str() }, flags, nullptr, type, out); }, cancel, callback, state);
    }
    HRESULT EndCreateObjectFromByteStream(IMFAsyncResult *result, DWORD *type, IUnknown **out) override { return end(result, type, out); }
    HRESULT CancelObjectCreation(IUnknown *) override { return S_OK; }
};
static HRESULT MFCreateSourceResolver(IMFSourceResolver **out) { return hand(out, static_cast<IMFSourceResolver *>(new Resolver)); }

static HRESULT MFGetService(IUnknown *object, const GUID &service, const GUID &iid, mbi::any out) {
    if (!object || !out) return E_POINTER;
    *out = nullptr;
    auto s = query<IMFGetService>(object);
    return s ? s->GetService(service, iid, out) : MF_E_UNSUPPORTED_SERVICE;
}

// Cameras and microphones aren't shown here: none is found, and the device of any link isn't there.
constexpr GUID SOURCE_TYPE = mbi::guid_of("C60AC5FE-252A-478F-A0EF-BC8FA5F7CAD3");
static HRESULT kind_of_device(IMFAttributes *a) { GUID g; return a->GetGUID(SOURCE_TYPE, { reinterpret_cast<uint32_t *>(&g) }); }
static HRESULT MFEnumDeviceSources(IMFAttributes *a, mbi::out<void *> out, UINT *count) {
    if (!a || !out || !count) return E_INVALIDARG;
    *out = nullptr;
    *count = 0;
    return kind_of_device(a);
}
static HRESULT MFCreateDeviceSource(IMFAttributes *a, IMFMediaSource **out) {
    if (!a || !out) return E_INVALIDARG;
    *out = nullptr;
    HRESULT r = kind_of_device(a);
    return failed(r) ? r : MF_E_NOT_FOUND;
}
extern const std::vector<mbi_export> source_exports = { MBI_EXPORT(MFCreateSourceResolver, MFCreateSourceResolver), MBI_EXPORT(MFGetService, MFGetService), MBI_EXPORT(MFEnumDeviceSources, MFEnumDeviceSources), MBI_EXPORT(MFCreateDeviceSource, MFCreateDeviceSource) };
