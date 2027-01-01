// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// mfreadwrite.dll's source reader, from Microsoft's documentation of mfreadwrite.h: "Using the Source Reader to Process
// Media Data" and "Using the Source Reader in Asynchronous Mode". Pictures can have any size and any form that the bridge
// knows, also without the attributes that Windows wants for that.
#include "media.hpp"
#include <algorithm>
#include <deque>

using media::Feed, media::Frame, media::Packet, media::Time;

constexpr DWORD ALL_STREAMS = 0xFFFFFFFE, FIRST_VIDEO = 0xFFFFFFFC, FIRST_AUDIO = 0xFFFFFFFD, THE_SOURCE = 0xFFFFFFFF;
constexpr DWORD FLAG_ERROR = 1, FLAG_END = 2;

// A track, and what the program wants it as.
struct Lane {
    const Feed::Track *track = nullptr;
    Ref<IMFMediaType> native, type;
    bool chosen = false, video = false, decode = false, drained = false, told = false;
    std::unique_ptr<media::Decoder> decoder;
    std::deque<Ref<IMFSample>> ready;
    media::Picture picture;                     // the program's form of pictures,
    media::Scaler scaler;
    std::unique_ptr<media::Resampler> sound;    // or of sound
    void reset() { ready.clear(); drained = told = false; if (decoder) decoder->flush(); if (sound) sound->reset(); }
    // Takes a packet, or the end with NULL.
    bool take(const AVPacket *p, const std::shared_ptr<Gpu> &gpu) {
        if (!p) drained = true;
        if (!decode) { if (p) if (auto s = packed_sample(p)) ready.push_back(s); return true; }
        if (!decoder && !(decoder = media::Decoder::make(track->is.get()))) return false;
        bool good = decoder->send(p);
        while (Frame f = decoder->receive()) {
            if (video) {
                uint8_t *data;
                auto b = picture_buffer(picture, data, gpu);
                if (!b || !scaler.convert(f.get(), picture, data, picture.stride)) return false;
                Time length = f->duration > 0 ? f->duration : track->rate.num ? media::SECOND * track->rate.den / track->rate.num : 0;
                auto s = sample_of(b.get(), f->pts, length);
                if (s && f->flags & AV_FRAME_FLAG_KEY) s->SetUINT32(MFSampleExtension_CleanPoint, 1);
                ready.push_back(s);
            } else {
                std::vector<uint8_t> out;
                if (!sound->convert(f.get(), out)) return false;
                push(out, f->pts);
                next = f->pts + f->duration;
            }
        }
        if (!p && sound) { std::vector<uint8_t> out; if (sound->convert(nullptr, out)) push(out, next); }
        return good || !p || video;             // a damaged picture isn't the end of a film
    }
private:
    Time next = 0;
    void push(const std::vector<uint8_t> &out, Time at) {
        if (out.empty()) return;
        auto &f = sound->format();
        auto s = sample_of(buffer_of(out.data(), out.size()).get(), at, static_cast<Time>(out.size() / f.frame()) * media::SECOND / f.rate);
        if (s) { s->SetUINT32(MFSampleExtension_CleanPoint, 1); ready.push_back(s); }
    }
};

// The decoder of a track, as GetServiceForStream gives it: what it puts out is the reader's current type for that track.
// It decodes nothing of its own; the reader does that.
class TrackDecoder final : public Object<IMFTransform> {
    Ref<IMFSourceReader> reader;
    DWORD stream;
    Ref<IMFAttributes> store = new_attributes(), stream_store = new_attributes();
public:
    TrackDecoder(IMFSourceReader *r, DWORD s) : reader(Ref<IMFSourceReader>::share(r)), stream(s) {
        store->SetUINT32(MF_SA_D3D11_AWARE, 1);
        // The pool a program makes for the pictures: the reader keeps a picture or two of its own while the program has others.
        store->SetUINT32(MF_SA_MINIMUM_OUTPUT_SAMPLE_COUNT, 4);
    }
    HRESULT GetStreamLimits(Out<DWORD> a, Out<DWORD> b, Out<DWORD> c, Out<DWORD> d) override { if (!a || !b || !c || !d) return E_POINTER; *a = *b = *c = *d = 1; return S_OK; }
    HRESULT GetStreamCount(Out<DWORD> a, Out<DWORD> b) override { if (!a || !b) return E_POINTER; *a = *b = 1; return S_OK; }
    HRESULT GetStreamIDs(DWORD, mbi::out<DWORD, mbi::times(1)>, DWORD, mbi::out<DWORD, mbi::times(3)>) override { return E_NOTIMPL; }
    HRESULT GetInputStreamInfo(DWORD id, mbi::out<uint32_t, mbi::fixed(6)>) override { return id ? MF_E_INVALIDSTREAMNUMBER : E_NOTIMPL; }
    HRESULT GetOutputStreamInfo(DWORD id, mbi::out<uint32_t, mbi::fixed(3)>) override { return id ? MF_E_INVALIDSTREAMNUMBER : E_NOTIMPL; }
    HRESULT GetAttributes(IMFAttributes **to) override { return lend(to, store); }
    HRESULT GetInputStreamAttributes(DWORD id, IMFAttributes **) override { return id ? MF_E_INVALIDSTREAMNUMBER : E_NOTIMPL; }
    HRESULT GetOutputStreamAttributes(DWORD id, IMFAttributes **to) override { return id ? MF_E_INVALIDSTREAMNUMBER : lend(to, stream_store); }
    HRESULT DeleteInputStream(DWORD) override { return E_NOTIMPL; }
    HRESULT AddInputStreams(DWORD, const DWORD *) override { return E_NOTIMPL; }
    HRESULT GetInputAvailableType(DWORD id, DWORD n, IMFMediaType **to) override { return id ? MF_E_INVALIDSTREAMNUMBER : n ? MF_E_NO_MORE_TYPES : reader->GetNativeMediaType(stream, 0, to); }
    HRESULT GetOutputAvailableType(DWORD id, DWORD n, IMFMediaType **to) override { return id ? MF_E_INVALIDSTREAMNUMBER : n ? MF_E_NO_MORE_TYPES : reader->GetCurrentMediaType(stream, to); }
    HRESULT SetInputType(DWORD, IMFMediaType *, DWORD) override { return E_NOTIMPL; }
    HRESULT SetOutputType(DWORD, IMFMediaType *, DWORD) override { return E_NOTIMPL; }
    HRESULT GetInputCurrentType(DWORD id, IMFMediaType **to) override { return id ? MF_E_INVALIDSTREAMNUMBER : reader->GetNativeMediaType(stream, 0, to); }
    HRESULT GetOutputCurrentType(DWORD id, IMFMediaType **to) override { return id ? MF_E_INVALIDSTREAMNUMBER : reader->GetCurrentMediaType(stream, to); }
    HRESULT GetInputStatus(DWORD, Out<DWORD>) override { return E_NOTIMPL; }
    HRESULT GetOutputStatus(Out<DWORD>) override { return E_NOTIMPL; }
    HRESULT SetOutputBounds(int64_t, int64_t) override { return E_NOTIMPL; }
    HRESULT ProcessEvent(DWORD, IMFMediaEvent *) override { return E_NOTIMPL; }
    HRESULT ProcessMessage(DWORD, uintptr_t) override { return E_NOTIMPL; }
    HRESULT ProcessInput(DWORD, IMFSample *, DWORD) override { return E_NOTIMPL; }
    HRESULT ProcessOutput(DWORD, DWORD, mbi::io<TransformOutput, mbi::times(2)>, Out<DWORD>) override { return E_NOTIMPL; }
};

class Reader final : public Object<IMFSourceReaderEx> {
    std::shared_ptr<Feed> feed;
    Ref<IMFMediaSource> source;                 // shut down with the reader
    bool leave_source = false;
    std::vector<std::unique_ptr<Lane>> lanes;
    std::vector<int> index;                     // of the reader's streams: the feed's tracks
    std::shared_ptr<Gpu> gpu;
    std::recursive_mutex lock;                  // of what is above
    Ref<IMFSourceReaderCallback> callback;
    std::mutex asking;
    int asked = 0;                              // of the asynchronous reads: how many wait,
    unsigned round = 0;                         // and since which Flush
    Worker worker;

    int find(DWORD stream) const {
        if (stream < index.size()) return static_cast<int>(stream);
        if (stream == FIRST_VIDEO || stream == FIRST_AUDIO) for (size_t i = 0; i < lanes.size(); i++) if (lanes[i]->video == (stream == FIRST_VIDEO)) return static_cast<int>(i);
        return -1;
    }
    HRESULT read(DWORD stream, DWORD flags, DWORD &actual, DWORD &got, Time &time, Ref<IMFSample> &sample) {
        std::lock_guard hold(lock);
        bool any = stream == ALL_STREAMS;
        int one = any ? -1 : find(stream);
        got = 0;
        time = 0;
        if (!any && one < 0) return MF_E_INVALIDSTREAMNUMBER;
        actual = one < 0 ? 0 : static_cast<DWORD>(one);
        if (one >= 0 && !lanes[static_cast<size_t>(one)]->chosen) return MF_E_INVALIDREQUEST;
        if (any && std::none_of(lanes.begin(), lanes.end(), [](auto &l) { return l->chosen; })) return MF_E_INVALIDREQUEST;
        for (;;) {
            // What is there already, the earliest first.
            int best = -1;
            Time earliest = 0;
            for (size_t i = 0; i < lanes.size(); i++) {
                auto &l = *lanes[i];
                if (!l.chosen || (one >= 0 && one != static_cast<int>(i)) || l.ready.empty()) continue;
                Time t = 0;
                l.ready.front()->GetSampleTime({ &t });
                if (best < 0 || t < earliest) { best = static_cast<int>(i); earliest = t; }
            }
            if (best >= 0) {
                auto &l = *lanes[static_cast<size_t>(best)];
                sample = l.ready.front();
                l.ready.pop_front();
                time = earliest;
                actual = static_cast<DWORD>(best);
                return S_OK;
            }
            if (flags & 1) return S_OK;         // drain: only what is there
            // An end is told once for each stream when any is asked for, and then of the last again and again.
            bool all_drained = true;
            for (size_t i = 0; i < lanes.size(); i++) {
                auto &l = *lanes[i];
                if (!l.chosen || (one >= 0 && one != static_cast<int>(i))) continue;
                if (!l.drained) { all_drained = false; continue; }
                if (!l.told || one >= 0) { l.told = true; actual = static_cast<DWORD>(i); got = FLAG_END; return S_OK; }
                actual = static_cast<DWORD>(i);
            }
            if (all_drained) { got = FLAG_END; return S_OK; }
            int track = one < 0 ? -1 : index[static_cast<size_t>(one)];
            Packet p = feed->read(track);
            if (!p) {
                for (size_t i = 0; i < lanes.size(); i++) if (lanes[i]->chosen && !lanes[i]->drained && (one < 0 || one == static_cast<int>(i))) lanes[i]->take(nullptr, gpu);
                continue;
            }
            auto at = std::find(index.begin(), index.end(), track);
            if (at == index.end()) continue;
            auto i = static_cast<size_t>(at - index.begin());
            if (lanes[i]->chosen && !lanes[i]->take(p.get(), gpu)) { actual = static_cast<DWORD>(i); got = FLAG_ERROR; return lanes[i]->decoder ? E_FAIL : MF_E_TOPO_CODEC_NOT_FOUND; }
        }
    }
    bool waits() { std::lock_guard hold(asking); return asked > 0; }
public:
    explicit Reader(std::shared_ptr<Feed> f, IMFMediaSource *s) : feed(std::move(f)), source(Ref<IMFMediaSource>::share(s)) {
        bool had[2] = {};
        for (size_t i = 0; i < feed->tracks.size(); i++) {
            auto &t = feed->tracks[i];
            if (t.is->codec_type != AVMEDIA_TYPE_VIDEO && t.is->codec_type != AVMEDIA_TYPE_AUDIO) continue;
            auto l = std::make_unique<Lane>();
            l->track = &t;
            l->video = t.is->codec_type == AVMEDIA_TYPE_VIDEO;
            l->native = type_of(t);
            l->type = l->native;
            l->chosen = !had[l->video];         // the first of each kind
            had[l->video] = true;
            feed->want(static_cast<int>(i), l->chosen);
            lanes.push_back(std::move(l));
            index.push_back(static_cast<int>(i));
        }
    }
    ~Reader() override { if (source && !leave_source) source->Shutdown(); }
    void configure(IMFAttributes *a) {
        if (!a) return;
        callback = get_object<IMFSourceReaderCallback>(a, MF_SOURCE_READER_ASYNC_CALLBACK);
        leave_source = get_u32(a, MF_SOURCE_READER_DISCONNECT_MEDIASOURCE_ON_SHUTDOWN);
        if (auto m = get_object<IUnknown>(a, MF_SOURCE_READER_D3D_MANAGER)) gpu = gpu_of(m.get());
    }
    HRESULT GetStreamSelection(DWORD stream, BOOL *out) override {
        std::lock_guard hold(lock);
        int i = find(stream);
        if (!out) return E_POINTER;
        if (i < 0) return MF_E_INVALIDSTREAMNUMBER;
        *out = lanes[static_cast<size_t>(i)]->chosen;
        return S_OK;
    }
    HRESULT SetStreamSelection(DWORD stream, BOOL on) override {
        std::lock_guard hold(lock);
        int one = find(stream);
        if (one < 0 && stream != ALL_STREAMS) return MF_E_INVALIDSTREAMNUMBER;
        for (size_t i = 0; i < lanes.size(); i++) {
            if (one >= 0 && one != static_cast<int>(i)) continue;
            if (lanes[i]->chosen == !!on) continue;
            lanes[i]->chosen = on;
            lanes[i]->reset();
            feed->want(index[i], on);
        }
        return S_OK;
    }
    HRESULT GetNativeMediaType(DWORD stream, DWORD n, IMFMediaType **out) override {
        std::lock_guard hold(lock);
        if (!out) return E_POINTER;
        *out = nullptr;
        int i = find(stream);
        if (i < 0) return MF_E_INVALIDSTREAMNUMBER;
        if (n && n != 0xFFFFFFFF) return MF_E_NO_MORE_TYPES;
        return copy(lanes[static_cast<size_t>(i)]->native, out);
    }
    static HRESULT copy(const Ref<IMFMediaType> &of, IMFMediaType **out) { auto t = new_type(); if (t) of->CopyAllItems(t.get()); return hand(out, t.give()); }
    HRESULT GetCurrentMediaType(DWORD stream, IMFMediaType **out) override {
        std::lock_guard hold(lock);
        if (!out) return E_POINTER;
        *out = nullptr;
        int i = find(stream);
        return i < 0 ? MF_E_INVALIDSTREAMNUMBER : copy(lanes[static_cast<size_t>(i)]->type, out);
    }
    HRESULT SetCurrentMediaType(DWORD stream, DWORD *, IMFMediaType *type) override {
        std::lock_guard hold(lock);
        if (!type) return E_INVALIDARG;
        int i = find(stream);
        if (i < 0) return MF_E_INVALIDSTREAMNUMBER;
        if (waits()) return MF_E_INVALIDREQUEST;
        auto &l = *lanes[static_cast<size_t>(i)];
        GUID major = get_guid(type, MF_MT_MAJOR_TYPE), sub = get_guid(type, MF_MT_SUBTYPE);
        if (!(major == (l.video ? MFMediaType_Video : MFMediaType_Audio)) || sub == GUID_NULL) return MF_E_INVALIDMEDIATYPE;
        const PixelKind *kind = nullptr;
        int width = l.track->is->width, height = l.track->is->height, stride = 0;
        audio::Format f = { audio::Sample::s16, static_cast<uint32_t>(l.track->is->ch_layout.nb_channels), static_cast<uint32_t>(l.track->is->sample_rate), 0 };
        if (l.track->is->ch_layout.order == AV_CHANNEL_ORDER_NATIVE) f.mask = static_cast<uint32_t>(l.track->is->ch_layout.u.mask);
        bool plain = l.video ? read_picture(type, kind, width, height, stride) : read_sound(type, f);
        if (!plain) {
            // The file's own form, or one that nothing makes of it.
            if (!(sub == get_guid(l.native.get(), MF_MT_SUBTYPE))) return MF_E_INVALIDMEDIATYPE;
            l.reset();
            l.decode = false;
            l.type = l.native;
            return S_OK;
        }
        if (!media::can_decode(l.track->is->codec_id)) return MF_E_TOPO_CODEC_NOT_FOUND;
        if (l.video) {
            if (width <= 0 || height <= 0) return MF_E_INVALIDMEDIATYPE;
            uint64_t rate = get_u64(l.native.get(), MF_MT_FRAME_RATE), shape = get_u64(l.native.get(), MF_MT_PIXEL_ASPECT_RATIO);
            l.type = picture_type(*kind, width, height, rate, shape);
            l.picture = { kind->format, kind->swapped, width, height, least_stride(*kind, width) };
        } else {
            l.type = sound_type(f);
            l.sound = std::make_unique<media::Resampler>(f);
        }
        l.reset();
        l.decode = true;
        return S_OK;
    }
    HRESULT SetCurrentPosition(const GUID &format, const PropValue *position) override {
        if (!position) return E_INVALIDARG;
        if (!(format == GUID_NULL)) return MF_E_UNSUPPORTED_TIME_FORMAT;
        if (position->vt != VT_I8) return MF_E_INVALIDREQUEST;
        if (waits()) return MF_E_INVALIDREQUEST;
        std::lock_guard hold(lock);
        for (auto &l : lanes) l->reset();
        return feed->seek(std::max<Time>(position->i64, 0)) ? S_OK : E_FAIL;
    }
    HRESULT ReadSample(DWORD stream, DWORD flags, DWORD *actual, DWORD *got, int64_t *time, IMFSample **out) override {
        if (callback) {
            if (actual || got || time || out) return E_INVALIDARG;
            unsigned mine;
            { std::lock_guard hold(asking); asked++; mine = round; }
            auto me = Ref<Reader>::share(this);
            worker.post([=] {
                { std::lock_guard hold(me->asking); if (me->round != mine) return; }
                DWORD which = 0, what = 0;
                Time at = 0;
                Ref<IMFSample> sample;
                HRESULT r = me->read(stream, flags, which, what, at, sample);
                { std::lock_guard hold(me->asking); if (me->round != mine) return; me->asked--; }
                if (failed(r)) what |= FLAG_ERROR;
                me->callback->OnReadSample(r, which, what, at, sample.get());
            });
            return S_OK;
        }
        if (!got || !out) return E_POINTER;
        *out = nullptr;
        DWORD which = 0, what = 0;
        Time at = 0;
        Ref<IMFSample> sample;
        HRESULT r = read(stream, flags, which, what, at, sample);
        if (actual) *actual = which;
        *got = what | (failed(r) ? FLAG_ERROR : 0);
        if (time) *time = at;
        *out = sample.give();
        return r;
    }
    HRESULT Flush(DWORD stream) override {
        if (stream != ALL_STREAMS && find(stream) < 0) return MF_E_INVALIDSTREAMNUMBER;
        auto empty = [this, stream] {
            std::lock_guard hold(lock);
            int one = find(stream);
            for (size_t i = 0; i < lanes.size(); i++) if (one < 0 || one == static_cast<int>(i)) lanes[i]->reset();
        };
        if (!callback) { empty(); return S_OK; }
        { std::lock_guard hold(asking); round++; asked = 0; }
        auto me = Ref<Reader>::share(this);
        worker.post([me, empty, stream] { empty(); me->callback->OnFlush(stream); });
        return S_OK;
    }
    HRESULT GetServiceForStream(DWORD stream, const GUID &service, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (stream != THE_SOURCE) {
            int i = find(stream);
            if (i < 0) return MF_E_INVALIDSTREAMNUMBER;
            // Nothing but the track's decoder answers for a track, and only for a track the reader decodes.
            if (!(service == GUID_NULL) || !lanes[static_cast<size_t>(i)]->decode) return MF_E_UNSUPPORTED_SERVICE;
            Ref<IMFTransform> decoder(new TrackDecoder(this, static_cast<DWORD>(i)));
            return decoder->QueryInterface(iid, out);
        }
        if (!source) return MF_E_UNSUPPORTED_SERVICE;
        if (service == GUID_NULL) return source->QueryInterface(iid, out);
        auto s = query<IMFGetService>(source);
        return s ? s->GetService(service, iid, out) : MF_E_UNSUPPORTED_SERVICE;
    }
    HRESULT GetPresentationAttribute(DWORD stream, const GUID &key, Out<PropValue> out) override {
        if (!out) return E_POINTER;
        *out.to = PropValue{};
        if (stream != THE_SOURCE) {
            int i = find(stream);
            if (i < 0) return MF_E_INVALIDSTREAMNUMBER;
            auto &t = *lanes[static_cast<size_t>(i)]->track;
            if (!(key == MF_SD_LANGUAGE) || t.language.empty()) return MF_E_ATTRIBUTENOTFOUND;
            out->vt = VT_LPWSTR;
            out->pointer = task_text(widen(t.language));
            return S_OK;
        }
        if (key == MF_SOURCE_READER_MEDIASOURCE_CHARACTERISTICS) {
            DWORD flags = 2 | 4;                // it can seek and pause
            if (source) source->GetCharacteristics({ &flags });
            out->vt = VT_UI4;
            out->u32 = flags;
            return S_OK;
        }
        if (key == MF_PD_DURATION && feed->duration) { out->vt = VT_UI8; out->u64 = static_cast<uint64_t>(feed->duration); return S_OK; }
        IMFPresentationDescriptor *p = nullptr;
        if (!source || failed(source->CreatePresentationDescriptor(&p)) || !p) return MF_E_ATTRIBUTENOTFOUND;
        HRESULT r = p->GetItem(key, out);
        p->Release();
        return r;
    }
    HRESULT SetNativeMediaType(DWORD stream, IMFMediaType *type, DWORD *flags) override {
        if (!type || !flags) return E_POINTER;
        *flags = 0;
        int i = find(stream);
        if (i < 0) return MF_E_INVALIDSTREAMNUMBER;
        return get_guid(type, MF_MT_SUBTYPE) == get_guid(lanes[static_cast<size_t>(i)]->native.get(), MF_MT_SUBTYPE) ? S_OK : MF_E_INVALIDMEDIATYPE;
    }
    // Partial: the reader has no transforms of the program's own.
    HRESULT AddTransformForStream(DWORD, IUnknown *) override { return E_NOTIMPL; }
    HRESULT RemoveAllTransformsForStream(DWORD stream) override { return find(stream) < 0 ? MF_E_INVALIDSTREAMNUMBER : S_OK; }
    HRESULT GetTransformForStream(DWORD stream, DWORD, GUID *, IMFTransform **out) override { if (!out) return E_POINTER; *out = nullptr; return find(stream) < 0 ? MF_E_INVALIDSTREAMNUMBER : MF_E_INVALIDINDEX; }
};

static HRESULT from_source(IMFMediaSource *source, IMFAttributes *a, IMFSourceReader **out) {
    if (!source || !out) return E_INVALIDARG;
    *out = nullptr;
    HRESULT r = S_OK;
    auto feed = feed_of(source, r);
    if (!feed) return r;
    auto *reader = new Reader(feed, source);
    reader->configure(a);
    *out = reader;
    return S_OK;
}
static HRESULT from_bytes(std::shared_ptr<media::Bytes> bytes, const std::string &name, IMFAttributes *a, IMFSourceReader **out) {
    auto file = media::File::open(std::move(bytes), name);
    auto source = file ? new_source(file) : Ref<IMFMediaSource>();
    return source ? from_source(source.get(), a, out) : MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
}
static HRESULT MFCreateSourceReaderFromMediaSource(IUnknown *source, IMFAttributes *a, IMFSourceReader **out) {
    if (!source || !out) return E_INVALIDARG;
    *out = nullptr;
    auto s = query<IMFMediaSource>(source);
    return s ? from_source(s.get(), a, out) : E_NOINTERFACE;
}
static HRESULT MFCreateSourceReaderFromByteStream(IMFByteStream *stream, IMFAttributes *a, IMFSourceReader **out) {
    if (!stream || !out) return E_INVALIDARG;
    *out = nullptr;
    return from_bytes(bytes_of(stream), "", a, out);
}
static HRESULT MFCreateSourceReaderFromURL(mbi::wide url, IMFAttributes *a, IMFSourceReader **out) {
    if (!url || !out) return E_INVALIDARG;
    *out = nullptr;
    std::shared_ptr<media::Bytes> bytes;
    HRESULT r = open_url(url, bytes);
    return failed(r) ? r : from_bytes(bytes, narrow(url), a, out);
}

class ReadWrite final : public Object<IMFReadWriteClassFactory> {
    template <class T> static HRESULT answer_with(HRESULT r, T *made, const GUID &iid, mbi::any out) { return failed(r) ? r : answer(made, iid, out); }
public:
    HRESULT CreateInstanceFromURL(const GUID &id, mbi::wide url, IMFAttributes *a, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id == CLSID_MFSinkWriter) { IMFSinkWriter *w = nullptr; return answer_with(make_writer(url, nullptr, a, &w), w, iid, out); }
        if (!(id == CLSID_MFSourceReader)) return CLASS_E_CLASSNOTAVAILABLE;
        IMFSourceReader *r = nullptr;
        return answer_with(MFCreateSourceReaderFromURL(url, a, &r), r, iid, out);
    }
    HRESULT CreateInstanceFromObject(const GUID &id, IUnknown *object, IMFAttributes *a, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        // Partial: a sink writer can't have a media sink of the program's.
        if (id == CLSID_MFSinkWriter) { auto s = query<IMFByteStream>(object); IMFSinkWriter *w = nullptr; return s ? answer_with(make_writer({ nullptr }, s.get(), a, &w), w, iid, out) : E_NOTIMPL; }
        if (!(id == CLSID_MFSourceReader)) return CLASS_E_CLASSNOTAVAILABLE;
        IMFSourceReader *r = nullptr;
        if (auto s = query<IMFByteStream>(object)) return answer_with(MFCreateSourceReaderFromByteStream(s.get(), a, &r), r, iid, out);
        return answer_with(MFCreateSourceReaderFromMediaSource(object, a, &r), r, iid, out);
    }
};
HRESULT make_read_write(const GUID &iid, mbi::any out) { return answer(static_cast<IMFReadWriteClassFactory *>(new ReadWrite), iid, out); }
extern const std::vector<mbi_export> reader_exports = { MBI_EXPORT(MFCreateSourceReaderFromMediaSource, MFCreateSourceReaderFromMediaSource), MBI_EXPORT(MFCreateSourceReaderFromByteStream, MFCreateSourceReaderFromByteStream), MBI_EXPORT(MFCreateSourceReaderFromURL, MFCreateSourceReaderFromURL) };
