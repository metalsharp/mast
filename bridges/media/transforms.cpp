// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Media Foundation's transforms: decoders on FFmpeg's, the converter of pictures and the resampler of sound, and how
// programs find them and add their own. From Microsoft's documentation of mftransform.h, "Basic MFT Processing Model" and
// the pages of each decoder.
#include "media.hpp"
#include <algorithm>
#include <deque>

using media::Frame, media::Time;

constexpr DWORD TEST_ONLY = 1, FORMAT_CHANGE = 0x100;
enum : DWORD { FLUSH = 0, DRAIN = 1, SET_D3D_MANAGER = 2, END_OF_STREAM = 0x10000002 };

// One input, one output, and types that are checked against each other.
class Transform : public Object<IMFTransform> {
protected:
    std::mutex lock;
    Ref<IMFMediaType> in, out;
    Ref<IMFAttributes> store = new_attributes(), stream_store = new_attributes();
    virtual Ref<IMFMediaType> input(DWORD n) = 0;                               // NULL after the last
    virtual Ref<IMFMediaType> output(DWORD n) = 0;
    virtual bool take_input(IMFMediaType *type, bool test) = 0;
    virtual bool take_output(IMFMediaType *type, bool test) = 0;
    virtual DWORD output_size() = 0;
    virtual HRESULT process(IMFSample *sample) = 0;
    virtual HRESULT give(TransformOutput &to) = 0;
    virtual void flush() = 0;
    virtual void drain() {}
    virtual bool full() = 0;
    virtual bool ready() = 0;
    virtual void manager(IUnknown *) {}
    virtual DWORD output_flags() { return 1 | 2; }                              // whole samples, one in each buffer
    static HRESULT copy(const Ref<IMFMediaType> &of, IMFMediaType **to) { if (!to) return E_POINTER; *to = nullptr; if (!of) return MF_E_TRANSFORM_TYPE_NOT_SET; auto t = new_type(); of->CopyAllItems(t.get()); return hand(to, t.give()); }
    // Puts bytes into the program's sample, as many as fit, and says how many. Without `parts` all or none.
    static HRESULT put(IMFSample *s, const uint8_t *data, size_t size, bool parts, size_t &done) {
        IMFMediaBuffer *b = nullptr;
        done = 0;
        if (failed(s->GetBufferByIndex(0, &b)) || !b) return E_INVALIDARG;
        Ref<IMFMediaBuffer> own(b);
        DWORD room = 0;
        b->GetMaxLength({ &room });
        if (room < size && (!parts || !room)) return MF_E_BUFFERTOOSMALL;
        done = std::min<size_t>(size, room);
        return write_buffer(b, data, done) ? S_OK : E_FAIL;
    }
public:
    HRESULT GetStreamLimits(Out<DWORD> a, Out<DWORD> b, Out<DWORD> c, Out<DWORD> d) override { if (!a || !b || !c || !d) return E_POINTER; *a = *b = *c = *d = 1; return S_OK; }
    HRESULT GetStreamCount(Out<DWORD> a, Out<DWORD> b) override { if (!a || !b) return E_POINTER; *a = *b = 1; return S_OK; }
    HRESULT GetStreamIDs(DWORD, mbi::out<DWORD, mbi::times(1)>, DWORD, mbi::out<DWORD, mbi::times(3)>) override { return E_NOTIMPL; }      // they are 0, which this says
    HRESULT GetInputStreamInfo(DWORD id, mbi::out<uint32_t, mbi::fixed(6)> info) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        if (!info) return E_POINTER;
        TransformInputInfo i = { 0, 1 | 2, 0, 0, 0 };
        memcpy(info.to, &i, sizeof i);
        return S_OK;
    }
    HRESULT GetOutputStreamInfo(DWORD id, mbi::out<uint32_t, mbi::fixed(3)> info) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        if (!info) return E_POINTER;
        std::lock_guard hold(lock);
        TransformOutputInfo o = { output_flags(), output_size(), 0 };
        memcpy(info.to, &o, sizeof o);
        return S_OK;
    }
    HRESULT GetAttributes(IMFAttributes **to) override { return lend(to, store); }
    HRESULT GetInputStreamAttributes(DWORD id, IMFAttributes **) override { return id ? MF_E_INVALIDSTREAMNUMBER : E_NOTIMPL; }
    HRESULT GetOutputStreamAttributes(DWORD id, IMFAttributes **to) override { return id ? MF_E_INVALIDSTREAMNUMBER : lend(to, stream_store); }
    HRESULT DeleteInputStream(DWORD) override { return E_NOTIMPL; }
    HRESULT AddInputStreams(DWORD, const DWORD *) override { return E_NOTIMPL; }
    HRESULT GetInputAvailableType(DWORD id, DWORD n, IMFMediaType **to) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        if (!to) return E_POINTER;
        std::lock_guard hold(lock);
        *to = input(n).give();
        return *to ? S_OK : MF_E_NO_MORE_TYPES;
    }
    HRESULT GetOutputAvailableType(DWORD id, DWORD n, IMFMediaType **to) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        if (!to) return E_POINTER;
        *to = nullptr;
        std::lock_guard hold(lock);
        if (!in) return MF_E_TRANSFORM_TYPE_NOT_SET;
        *to = output(n).give();
        return *to ? S_OK : MF_E_NO_MORE_TYPES;
    }
    HRESULT SetInputType(DWORD id, IMFMediaType *type, DWORD flags) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        std::lock_guard hold(lock);
        if (!type) { if (!(flags & TEST_ONLY)) { in = {}; out = {}; flush(); } return S_OK; }
        if (!take_input(type, flags & TEST_ONLY)) return MF_E_INVALIDMEDIATYPE;
        if (flags & TEST_ONLY) return S_OK;
        in = new_type();
        type->CopyAllItems(in.get());
        return S_OK;
    }
    HRESULT SetOutputType(DWORD id, IMFMediaType *type, DWORD flags) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        std::lock_guard hold(lock);
        if (!type) { if (!(flags & TEST_ONLY)) out = {}; return S_OK; }
        if (!in) return MF_E_TRANSFORM_TYPE_NOT_SET;
        if (!take_output(type, flags & TEST_ONLY)) return MF_E_INVALIDMEDIATYPE;
        if (flags & TEST_ONLY) return S_OK;
        out = new_type();
        type->CopyAllItems(out.get());
        return S_OK;
    }
    HRESULT GetInputCurrentType(DWORD id, IMFMediaType **to) override { std::lock_guard hold(lock); return id ? MF_E_INVALIDSTREAMNUMBER : copy(in, to); }
    HRESULT GetOutputCurrentType(DWORD id, IMFMediaType **to) override { std::lock_guard hold(lock); return id ? MF_E_INVALIDSTREAMNUMBER : copy(out, to); }
    HRESULT GetInputStatus(DWORD id, Out<DWORD> flags) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        if (!flags) return E_POINTER;
        std::lock_guard hold(lock);
        if (!in || !out) return MF_E_TRANSFORM_TYPE_NOT_SET;
        *flags = !full();
        return S_OK;
    }
    HRESULT GetOutputStatus(Out<DWORD> flags) override {
        if (!flags) return E_POINTER;
        std::lock_guard hold(lock);
        if (!in || !out) return MF_E_TRANSFORM_TYPE_NOT_SET;
        *flags = ready();
        return S_OK;
    }
    HRESULT SetOutputBounds(int64_t, int64_t) override { return E_NOTIMPL; }
    HRESULT ProcessEvent(DWORD, IMFMediaEvent *) override { return E_NOTIMPL; }
    HRESULT ProcessMessage(DWORD message, uintptr_t parameter) override {
        std::lock_guard hold(lock);
        if (message == FLUSH) flush();
        else if (message == DRAIN) { if (!in || !out) return MF_E_TRANSFORM_TYPE_NOT_SET; drain(); }
        else if (message == SET_D3D_MANAGER) manager(parameter ? static_cast<IUnknown *>(host->object_from_program(parameter, &mbi::interface<IUnknown>)) : nullptr);
        return S_OK;
    }
    HRESULT ProcessInput(DWORD id, IMFSample *sample, DWORD) override {
        if (id) return MF_E_INVALIDSTREAMNUMBER;
        if (!sample) return E_POINTER;
        std::lock_guard hold(lock);
        if (!in || !out) return MF_E_TRANSFORM_TYPE_NOT_SET;
        return full() ? MF_E_NOTACCEPTING : process(sample);
    }
    HRESULT ProcessOutput(DWORD, DWORD count, mbi::io<TransformOutput, mbi::times(2)> to, Out<DWORD> status) override {
        if (!to || !status) return E_POINTER;
        if (count != 1) return E_INVALIDARG;
        std::lock_guard hold(lock);
        *status = 0;
        to->status = 0;
        to->events = nullptr;
        if (!in || !out) return MF_E_TRANSFORM_TYPE_NOT_SET;
        return ready() ? give(*to.to) : MF_E_TRANSFORM_NEED_MORE_INPUT;
    }
};

// Decoders.

struct Known { GUID id; const char *name; bool video; std::vector<GUID> inputs, outputs; };
static const std::vector<GUID> &pictures() { static const std::vector<GUID> v = { MFVideoFormat_NV12, numbered(fourcc("YV12")), numbered(fourcc("IYUV")), numbered(fourcc("I420")), MFVideoFormat_YUY2 }; return v; }
// Those of the converters.
static const std::vector<GUID> &every_picture() {
    static const std::vector<GUID> v = { MFVideoFormat_NV12, MFVideoFormat_YUY2, MFVideoFormat_RGB32, MFVideoFormat_ARGB32, MFVideoFormat_RGB24, MFVideoFormat_RGB565, MFVideoFormat_RGB555, numbered(fourcc("YV12")), numbered(fourcc("IYUV")), numbered(fourcc("I420")), numbered(fourcc("UYVY")), numbered(fourcc("P010")) };
    return v;
}
static const std::vector<GUID> sounds = { MFAudioFormat_PCM, MFAudioFormat_Float };

class DecoderTransform final : public Transform {
    const Known &is;
    media::Parameters parameters;
    std::unique_ptr<media::Decoder> decoder;
    AVCodecParserContext *parser = nullptr;     // for sound whose samples may hold several frames or parts of one
    AVCodecContext *parsing = nullptr;
    std::deque<Frame> frames;
    media::Picture picture;
    media::Scaler scaler;
    std::unique_ptr<media::Resampler> sound;
    audio::Format heard;
    std::vector<uint8_t> bytes;                 // sound that waits for room
    Time at = 0;                                // and when it begins
    std::shared_ptr<Gpu> gpu;
    bool ending = false;
    Ref<IMFMediaType> input(DWORD n) override {
        if (n >= is.inputs.size()) return {};
        auto t = new_type();
        t->SetGUID(MF_MT_MAJOR_TYPE, is.video ? MFMediaType_Video : MFMediaType_Audio);
        t->SetGUID(MF_MT_SUBTYPE, is.inputs[n]);
        return t;
    }
    Ref<IMFMediaType> output(DWORD n) override {
        if (is.video) {
            if (n >= pictures().size()) return {};
            return picture_type(*pixel_kind(pictures()[n]), parameters->width, parameters->height, get_u64(in.get(), MF_MT_FRAME_RATE), get_u64(in.get(), MF_MT_PIXEL_ASPECT_RATIO));
        }
        if (n > 1) return {};
        return sound_type({ n ? audio::Sample::f32 : audio::Sample::s16, static_cast<uint32_t>(parameters->ch_layout.nb_channels), static_cast<uint32_t>(parameters->sample_rate), 0 });
    }
    bool take_input(IMFMediaType *type, bool test) override {
        GUID sub = get_guid(type, MF_MT_SUBTYPE);
        if (!(get_guid(type, MF_MT_MAJOR_TYPE) == (is.video ? MFMediaType_Video : MFMediaType_Audio)) || std::find(is.inputs.begin(), is.inputs.end(), sub) == is.inputs.end()) return false;
        auto p = parameters_of(type);
        if (!p || !media::can_decode(p->codec_id) || (!is.video && (p->ch_layout.nb_channels <= 0 || p->sample_rate <= 0))) return false;
        if (test) return true;
        // A size that isn't said is found in the stream.
        if (is.video && (p->width <= 0 || p->height <= 0)) { p->width = 1920; p->height = 1080; }
        parameters = p;
        out = {};
        flush();
        decoder.reset();
        return true;
    }
    bool take_output(IMFMediaType *type, bool test) override {
        if (is.video) {
            const PixelKind *k;
            int w = parameters->width, h = parameters->height, stride;
            if (!read_picture(type, k, w, h, stride) || k->rgb || w != parameters->width || h != parameters->height) return false;
            if (!test) picture = { k->format, k->swapped, w, h, least_stride(*k, w) };
            return true;
        }
        audio::Format f = { audio::Sample::s16, static_cast<uint32_t>(parameters->ch_layout.nb_channels), static_cast<uint32_t>(parameters->sample_rate), 0 };
        if (!read_sound(type, f)) return false;
        if (!test) { heard = f; sound = std::make_unique<media::Resampler>(f); }
        return true;
    }
    DWORD output_size() override { return is.video ? static_cast<DWORD>(picture.width ? picture.size() : 0) : heard.rate ? std::max(4096u, 2048 * std::max(1u, heard.rate / std::max(1, parameters->sample_rate))) * heard.frame() : 0; }
    DWORD output_flags() override { return is.video ? (gpu ? 0x107 : 7) : 1; }
    void flush() override {
        frames.clear();
        bytes.clear();
        ending = false;
        if (decoder) decoder->flush();
        if (sound) sound->reset();
        if (parser) { ff::the.av_parser_close(parser); parser = nullptr; }
    }
    void collect() {
        while (Frame f = decoder->receive()) {
            if (is.video) { frames.push_back(f); continue; }
            if (bytes.empty()) at = f->pts;
            sound->convert(f.get(), bytes);
        }
    }
    void send_sound(const uint8_t *data, int size, Time time) {
        // The parser wants what comes in pieces of its own; the time belongs to the first frame that begins in them.
        if (!parser) parser = ff::the.av_parser_init(parameters->codec_id);
        if (!parser) return;
        if (!parsing) { parsing = ff::the.avcodec_alloc_context3(nullptr); ff::the.avcodec_parameters_to_context(parsing, parameters.get()); }
        std::vector<uint8_t> padded(static_cast<size_t>(size) + AV_INPUT_BUFFER_PADDING_SIZE);
        if (size) memcpy(padded.data(), data, static_cast<size_t>(size));
        const uint8_t *p = padded.data();
        int64_t t = time;
        do {
            uint8_t *one = nullptr;
            int length = 0, used = ff::the.av_parser_parse2(parser, parsing, &one, &length, p, size, t, AV_NOPTS_VALUE, 0);
            if (used < 0) break;
            p += used;
            size -= used;
            t = AV_NOPTS_VALUE;
            if (!length) { if (!used) break; continue; }
            auto packet = media::new_packet(static_cast<size_t>(length));
            memcpy(packet->data, one, static_cast<size_t>(length));
            packet->pts = parser->pts;
            decoder->send(packet.get());
            collect();
        } while (size > 0);
    }
    bool parsed() const { return parameters->codec_id == AV_CODEC_ID_MP3 || parameters->codec_id == AV_CODEC_ID_MP2 || (parameters->codec_id == AV_CODEC_ID_AAC && !parameters->extradata_size); }
    HRESULT process(IMFSample *s) override {
        if (!decoder && !(decoder = media::Decoder::make(parameters.get(), true))) return MF_E_TOPO_CODEC_NOT_FOUND;
        if (ending) { ending = false; decoder->flush(); }
        auto p = packet_of(s);
        if (!p) return E_INVALIDARG;
        if (parsed()) { send_sound(p->data, p->size, p->pts); return S_OK; }
        decoder->send(p.get());
        collect();
        return S_OK;
    }
    void drain() override {
        if (!decoder || ending) return;
        if (parsed()) send_sound(nullptr, 0, AV_NOPTS_VALUE);
        decoder->send(nullptr);
        collect();
        if (sound) sound->convert(nullptr, bytes);
        ending = true;
    }
    bool full() override { return ready(); }
    bool ready() override { return !frames.empty() || !bytes.empty(); }
    void manager(IUnknown *m) override { gpu = m ? gpu_of(m) : nullptr; }
    HRESULT give(TransformOutput &to) override {
        if (!is.video) {
            if (!to.sample) return E_INVALIDARG;
            size_t done;
            HRESULT r = put(to.sample, bytes.data(), bytes.size() / heard.frame() * heard.frame(), true, done);
            if (failed(r)) return r;
            Time length = static_cast<Time>(done / heard.frame()) * media::SECOND / heard.rate;
            to.sample->SetSampleTime(at);
            to.sample->SetSampleDuration(length);
            at += length;
            bytes.erase(bytes.begin(), bytes.begin() + static_cast<ptrdiff_t>(done));
            if (!bytes.empty()) to.status = 0x01000000;         // there is more
            return S_OK;
        }
        Frame f = frames.front();
        if (f->width != picture.width || f->height != picture.height) {
            // The program sets the output type anew, and then gets the picture.
            parameters->width = f->width;
            parameters->height = f->height;
            in->SetUINT64(MF_MT_FRAME_SIZE, two(static_cast<uint32_t>(f->width), static_cast<uint32_t>(f->height)));
            out = {};
            picture = {};
            to.status = FORMAT_CHANGE;
            return MF_E_TRANSFORM_STREAM_CHANGE;
        }
        uint8_t *data;
        auto b = picture_buffer(picture, data, gpu);
        if (!b || !scaler.convert(f.get(), picture, data, picture.stride)) { frames.pop_front(); return E_FAIL; }
        if (gpu) {
            to.sample = sample_of(b.get(), f->pts, f->duration).give();
        } else {
            size_t done;
            if (!to.sample) return E_INVALIDARG;
            HRESULT r = put(to.sample, data, picture.size(), false, done);
            if (failed(r)) return r;
            to.sample->SetSampleTime(f->pts);
            if (f->duration > 0) to.sample->SetSampleDuration(f->duration);
        }
        to.sample->SetUINT32(MFSampleExtension_CleanPoint, f->flags & AV_FRAME_FLAG_KEY ? 1 : 0);
        frames.pop_front();
        return S_OK;
    }
public:
    explicit DecoderTransform(const Known &k) : is(k) { if (is.video) { store->SetUINT32(MF_SA_D3D11_AWARE, 1); store->SetUINT32(MF_SA_D3D_AWARE, 0); } }
    ~DecoderTransform() override { if (parser) ff::the.av_parser_close(parser); if (parsing) ff::the.avcodec_free_context(&parsing); }
};

// Pictures from one form to another, and to another size.
class PictureTransform final : public Transform {
    const Known &is;
    struct Side { const PixelKind *kind = nullptr; int width = 0, height = 0, stride = 0; } from, to_;
    Ref<IMFSample> held;
    media::Scaler scaler;
    Ref<IMFMediaType> kinds(DWORD n) {
        auto &all = every_picture();
        if (n >= all.size()) return {};
        if (from.width) return picture_type(*pixel_kind(all[n]), from.width, from.height, in ? get_u64(in.get(), MF_MT_FRAME_RATE) : 0, in ? get_u64(in.get(), MF_MT_PIXEL_ASPECT_RATIO) : 0);
        auto t = new_type();
        t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        t->SetGUID(MF_MT_SUBTYPE, all[n]);
        return t;
    }
    Ref<IMFMediaType> input(DWORD n) override { return kinds(n); }
    Ref<IMFMediaType> output(DWORD n) override { return kinds(n); }
    static bool side(IMFMediaType *t, Side &s) {
        if (!(get_guid(t, MF_MT_MAJOR_TYPE) == MFMediaType_Video) || !read_picture(t, s.kind, s.width, s.height, s.stride) || s.width <= 0 || s.height <= 0) return false;
        UINT said = 0;
        // As MFGetStrideForBitmapInfoHeader has it: RGB without a word of it is a DIB, whose last line comes first.
        if (failed(t->GetUINT32(MF_MT_DEFAULT_STRIDE, { &said })) && s.kind->rgb) s.stride = -least_stride(*s.kind, s.width);
        return std::abs(s.stride) >= least_stride(*s.kind, s.width);
    }
    bool take_input(IMFMediaType *t, bool test) override { Side s; if (!side(t, s)) return false; if (!test) { from = s; held = {}; } return true; }
    bool take_output(IMFMediaType *t, bool test) override {
        Side s = from;
        if (!side(t, s)) return false;
        if (is.id == CLSID_CColorConvertDMO && (s.width != from.width || s.height != from.height)) return false;    // that one doesn't scale
        if (!test) to_ = s;
        return true;
    }
    size_t size_of(const Side &s) { return media::Picture{ s.kind->format, s.kind->swapped, s.width, s.height, std::abs(s.stride) }.size(); }
    DWORD output_size() override { return to_.kind ? static_cast<DWORD>(size_of(to_)) : 0; }
    HRESULT process(IMFSample *s) override { held = Ref<IMFSample>::share(s); return S_OK; }
    void flush() override { held = {}; }
    bool full() override { return ready(); }
    bool ready() override { return !!held; }
    HRESULT give(TransformOutput &out) override {
        if (!out.sample) return E_INVALIDARG;
        std::vector<uint8_t> data;
        if (!read_sample(held.get(), data) || data.size() < size_of(from)) { held = {}; return E_INVALIDARG; }
        media::Picture a = { from.kind->format, from.kind->swapped, from.width, from.height, std::abs(from.stride) }, b = { to_.kind->format, to_.kind->swapped, to_.width, to_.height, std::abs(to_.stride) };
        std::vector<uint8_t> made(b.size());
        auto f = media::frame_of(a, data.data(), from.stride);
        if (!scaler.convert(f.get(), b, made.data(), to_.stride)) return E_FAIL;
        size_t done;
        HRESULT r = put(out.sample, made.data(), made.size(), false, done);
        if (failed(r)) return r;
        int64_t t = 0;
        if (!failed(held->GetSampleTime({ &t }))) out.sample->SetSampleTime(t);
        if (!failed(held->GetSampleDuration({ &t }))) out.sample->SetSampleDuration(t);
        held = {};
        return S_OK;
    }
public:
    explicit PictureTransform(const Known &k) : is(k) {}
};

class SoundTransform final : public Transform {
    struct Properties final : IWMResamplerProps {
        SoundTransform *of;
        explicit Properties(SoundTransform *t) : of(t) {}
        HRESULT QueryInterface(const GUID &iid, mbi::any out) override { return of->QueryInterface(iid, out); }
        ULONG AddRef() override { return of->AddRef(); }
        ULONG Release() override { return of->Release(); }
        HRESULT SetHalfFilterLength(LONG length) override { return length < 1 || length > 60 ? E_INVALIDARG : S_OK; }     // the quality is always a good one
        HRESULT SetUserChannelMtx(const float *) override { return E_NOTIMPL; }
    } properties{ this };
    audio::Format from, to_;
    std::unique_ptr<media::Resampler> resampler;
    std::vector<uint8_t> bytes;
    Time at = 0;
    void *other(const GUID &iid) override { return iid == mbi::iid<IWMResamplerProps> ? static_cast<IWMResamplerProps *>(&properties) : nullptr; }
    Ref<IMFMediaType> input(DWORD n) override {
        if (n > 1) return {};
        auto t = new_type();
        t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        t->SetGUID(MF_MT_SUBTYPE, sounds[n]);
        return t;
    }
    Ref<IMFMediaType> output(DWORD n) override { audio::Format f = from; f.sample = n ? audio::Sample::f32 : audio::Sample::s16; return n > 1 ? Ref<IMFMediaType>() : sound_type(f); }
    static bool side(IMFMediaType *t, audio::Format &f) { return get_guid(t, MF_MT_MAJOR_TYPE) == MFMediaType_Audio && read_sound(t, f); }
    bool take_input(IMFMediaType *t, bool test) override { audio::Format f; if (!side(t, f)) return false; if (!test) { from = f; flush(); } return true; }
    bool take_output(IMFMediaType *t, bool test) override { audio::Format f = from; if (!side(t, f)) return false; if (!test) { to_ = f; resampler = std::make_unique<media::Resampler>(f); } return true; }
    DWORD output_size() override { return to_.frame(); }
    DWORD output_flags() override { return 1; }
    HRESULT process(IMFSample *s) override {
        std::vector<uint8_t> data;
        if (!read_sample(s, data)) return E_INVALIDARG;
        int64_t t = 0;
        if (!failed(s->GetSampleTime({ &t }))) at = t;
        return resampler->convert(media::sound_frame(from, data.data(), data.size() / from.frame()).get(), bytes) ? S_OK : E_FAIL;
    }
    void flush() override { bytes.clear(); if (resampler) resampler->reset(); }
    void drain() override { if (resampler) resampler->convert(nullptr, bytes); }
    bool full() override { return ready(); }
    bool ready() override { return !bytes.empty(); }
    HRESULT give(TransformOutput &out) override {
        if (!out.sample) return E_INVALIDARG;
        size_t done;
        HRESULT r = put(out.sample, bytes.data(), bytes.size(), true, done);
        if (failed(r)) return r;
        done = done / to_.frame() * to_.frame();
        Time length = static_cast<Time>(done / to_.frame()) * media::SECOND / to_.rate;
        out.sample->SetSampleTime(at);
        out.sample->SetSampleDuration(length);
        at += length;
        bytes.erase(bytes.begin(), bytes.begin() + static_cast<ptrdiff_t>(done));
        if (!bytes.empty()) out.status = 0x01000000;
        return S_OK;
    }
};

// Which there are.

constexpr GUID H264_ES = mbi::guid_of("3F40F4F0-5622-4FF8-B6D8-A17A584BEE5E");
static const std::vector<Known> &known() {
    static const auto &all = *new std::vector<Known>{
        { CLSID_CMSH264DecoderMFT, "Microsoft H264 Video Decoder MFT", true, { MFVideoFormat_H264, H264_ES }, pictures() },
        { CLSID_MSH265DecoderMFT, "Microsoft H265 Video Decoder MFT", true, { MFVideoFormat_HEVC, numbered(fourcc("HEVS")) }, pictures() },
        { CLSID_CMPEG2VidDecoderMS, "Microsoft MPEG Video Decoder MFT", true, { MFVideoFormat_MPEG2, numbered(fourcc("MPG1")) }, pictures() },
        { CLSID_CMpeg4sDecMFT, "Mpeg4s Decoder MFT", true, { numbered(fourcc("MP4V")), numbered(fourcc("M4S2")), numbered(fourcc("XVID")), numbered(fourcc("DIVX")), numbered(fourcc("DX50")) }, pictures() },
        { CLSID_MJPEGDecoderMFT, "MJPEG Decoder MFT", true, { numbered(fourcc("MJPG")) }, pictures() },
        { CLSID_MSVPxDecoder, "Microsoft VPx Video Decoder MFT", true, { numbered(fourcc("VP90")), numbered(fourcc("VP80")) }, pictures() },
        { CLSID_CMSAACDecMFT, "Microsoft AAC Audio Decoder MFT", false, { MFAudioFormat_AAC, numbered(0xFF), MFAudioFormat_ADTS }, sounds },
        { CLSID_CMP3DecMediaObject, "MP3 Decoder MFT", false, { MFAudioFormat_MP3 }, sounds },
        { CLSID_CColorConvertDMO, "Color Converter MFT", true, every_picture(), every_picture() },
        { CLSID_VideoProcessorMFT, "Microsoft Video Processor MFT", true, every_picture(), every_picture() },
        { CLSID_CResamplerMediaObject, "Resampler MFT", false, sounds, sounds },
    };
    return all;
}
static GUID category(const Known &k) {
    if (k.id == CLSID_CColorConvertDMO || k.id == CLSID_VideoProcessorMFT) return MFT_CATEGORY_VIDEO_PROCESSOR;
    if (k.id == CLSID_CResamplerMediaObject) return MFT_CATEGORY_AUDIO_EFFECT;
    return k.video ? MFT_CATEGORY_VIDEO_DECODER : MFT_CATEGORY_AUDIO_DECODER;
}
static IMFTransform *make(const Known &k) {
    if (!ff::open()) return nullptr;
    if (k.id == CLSID_CResamplerMediaObject) return new SoundTransform;
    if (k.id == CLSID_CColorConvertDMO || k.id == CLSID_VideoProcessorMFT) return new PictureTransform(k);
    return new DecoderTransform(k);
}
IMFTransform *decoder_for(IMFMediaType *type) {
    GUID sub = get_guid(type, MF_MT_SUBTYPE);
    for (auto &k : known()) if (std::find(k.inputs.begin(), k.inputs.end(), sub) != k.inputs.end() && (category(k) == MFT_CATEGORY_VIDEO_DECODER || category(k) == MFT_CATEGORY_AUDIO_DECODER)) return make(k);
    return nullptr;
}
template <size_t N> static HRESULT make_known(const GUID &iid, mbi::any out) { return answer(make(known()[N]), iid, out); }
template <size_t... N> static std::vector<Class> list(std::index_sequence<N...>) { return { Class{ known()[N].id, make_known<N> }... }; }
std::vector<Class> transform_classes() { return list(std::make_index_sequence<11>()); }

// Those of the program's own, for as long as it runs.
struct Registered { GUID id, category; std::u16string name; DWORD flags; std::vector<TransformTypeInfo> inputs, outputs; Ref<IClassFactory> factory; bool local; };
static std::mutex &registry_lock = *new std::mutex;
static std::vector<Registered> &registered() { static auto &v = *new std::vector<Registered>; return v; }
static HRESULT register_one(Registered r) { std::lock_guard hold(registry_lock); std::erase_if(registered(), [&](auto &o) { return r.factory ? o.factory.get() == r.factory.get() : o.id == r.id && o.local == r.local; }); registered().push_back(std::move(r)); return S_OK; }
static std::vector<TransformTypeInfo> types_of(UINT n, const TransformTypeInfo *t) { return n && t ? std::vector<TransformTypeInfo>(t, t + n) : std::vector<TransformTypeInfo>(); }
// Partial: other programs don't see it.
static HRESULT MFTRegister(GUID id, GUID category, mbi::wide name, DWORD flags, UINT ins, const TransformTypeInfo *in, UINT outs, const TransformTypeInfo *out, IMFAttributes *) { return register_one({ id, category, name ? name.at : u"", flags, types_of(ins, in), types_of(outs, out), {}, false }); }
static HRESULT MFTRegisterLocal(IClassFactory *factory, const GUID &category, mbi::wide name, DWORD flags, UINT ins, const TransformTypeInfo *in, UINT outs, const TransformTypeInfo *out) { return factory ? register_one({ GUID_NULL, category, name ? name.at : u"", flags, types_of(ins, in), types_of(outs, out), Ref<IClassFactory>::share(factory), true }) : E_POINTER; }
static HRESULT MFTRegisterLocalByCLSID(const GUID &id, const GUID &category, mbi::wide name, DWORD flags, UINT ins, const TransformTypeInfo *in, UINT outs, const TransformTypeInfo *out) { return register_one({ id, category, name ? name.at : u"", flags, types_of(ins, in), types_of(outs, out), {}, true }); }
template <class F> static HRESULT unregister(F which) { std::vector<Registered> gone; std::lock_guard hold(registry_lock); auto &v = registered(); for (auto &r : v) if (which(r)) gone.push_back(r); std::erase_if(v, which); return gone.empty() ? hr(0x80070002) : S_OK; }
static HRESULT MFTUnregister(GUID id) { return unregister([&](const Registered &r) { return !r.local && r.id == id; }); }
static HRESULT MFTUnregisterLocal(IClassFactory *f) { return unregister([&](const Registered &r) { return r.local && r.factory && (!f || r.factory.get() == f); }); }
static HRESULT MFTUnregisterLocalByCLSID(GUID id) { return unregister([&](const Registered &r) { return r.local && r.id == id; }); }

class TransformActivate final : public Attributed<IMFActivate> {
    Registered is;
    const Known *own;
    Ref<IUnknown> object;
    std::mutex lock;
public:
    TransformActivate(Registered r, const Known *k) : is(std::move(r)), own(k) {
        store->SetString(MFT_FRIENDLY_NAME_Attribute, { is.name.c_str() });
        store->SetGUID(MFT_TRANSFORM_CLSID_Attribute, is.id);
        store->SetGUID(MF_TRANSFORM_CATEGORY_Attribute, is.category);
        store->SetUINT32(MF_TRANSFORM_FLAGS_Attribute, is.flags ? is.flags : 1);
        if (!is.inputs.empty()) store->SetBlob(MFT_INPUT_TYPES_Attributes, { reinterpret_cast<const BYTE *>(is.inputs.data()) }, static_cast<UINT>(32 * is.inputs.size()));
        if (!is.outputs.empty()) store->SetBlob(MFT_OUTPUT_TYPES_Attributes, { reinterpret_cast<const BYTE *>(is.outputs.data()) }, static_cast<UINT>(32 * is.outputs.size()));
    }
    HRESULT ActivateObject(const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        std::lock_guard hold(lock);
        if (!object) {
            void *p = nullptr;
            HRESULT r = S_OK;
            if (own) p = static_cast<IUnknown *>(make(*own));
            else if (is.factory) r = is.factory->CreateInstance(nullptr, mbi::iid<IUnknown>, { &p });
            else r = static_cast<HRESULT>(ole("CoCreateInstance", "iq{by:IUnknown}IqQ", &is.id, nullptr, 1, &mbi::iid<IUnknown>, &p));
            if (failed(r) || !p) return failed(r) ? r : E_FAIL;
            object = Ref<IUnknown>(static_cast<IUnknown *>(p));
        }
        return object->QueryInterface(iid, out);
    }
    HRESULT ShutdownObject() override { std::lock_guard hold(lock); object = {}; return S_OK; }
    HRESULT DetachObject() override { std::lock_guard hold(lock); object = {}; return S_OK; }
};

static std::vector<TransformTypeInfo> infos(const Known &k, const std::vector<GUID> &subs) { std::vector<TransformTypeInfo> v; for (auto &g : subs) v.push_back({ k.video ? MFMediaType_Video : MFMediaType_Audio, g }); return v; }
static bool fits(const std::vector<TransformTypeInfo> &has, const TransformTypeInfo *wanted) {
    if (!wanted) return true;
    return std::any_of(has.begin(), has.end(), [&](auto &t) { return t.major == wanted->major && (t.sub == wanted->sub || wanted->sub == GUID_NULL); });
}
struct Match { Registered is; const Known *own; };
static std::vector<Match> matches(const GUID &wanted, DWORD flags, const TransformTypeInfo *in, const TransformTypeInfo *out) {
    std::vector<Match> v;
    if (!(flags & 0x3F)) flags |= 1 | 0x10;
    {
        std::lock_guard hold(registry_lock);
        for (auto &r : registered()) if (r.category == wanted && flags & (r.local ? 0x10 : r.flags & 7 ? r.flags & 7 : 1) && fits(r.inputs, in) && fits(r.outputs, out)) v.push_back({ r, nullptr });
    }
    if (flags & 1) for (auto &k : known()) {
        Registered r = { k.id, category(k), widen(k.name), 1, infos(k, k.inputs), infos(k, k.outputs), {}, false };
        if (r.category == wanted && fits(r.inputs, in) && fits(r.outputs, out) && media::can_decode(AV_CODEC_ID_PCM_S16LE)) v.push_back({ r, &k });
    }
    return v;
}
static HRESULT MFTEnumEx(GUID wanted, DWORD flags, const TransformTypeInfo *in, const TransformTypeInfo *out, mbi::out<void *> to, UINT *count) {
    if (!to || !count) return E_POINTER;
    *to = nullptr;
    *count = 0;
    auto found = matches(wanted, flags, in, out);
    if (found.empty()) return S_OK;
    // An array of the program's pointers, of 32 bits in a 32-bit program.
    size_t each = host->narrow ? 4 : 8;
    auto *list = static_cast<uint8_t *>(task_memory(each * found.size()));
    if (!list) return E_OUTOFMEMORY;
    for (size_t i = 0; i < found.size(); i++) {
        IMFActivate *a = new TransformActivate(found[i].is, found[i].own);
        mbi_addr at = host->object_for_program(a, &mbi::interface<IMFActivate>);
        memcpy(list + each * i, &at, each);
    }
    *to = list;
    *count = static_cast<UINT>(found.size());
    return S_OK;
}
static HRESULT MFTEnum(GUID wanted, DWORD, const TransformTypeInfo *in, const TransformTypeInfo *out, IMFAttributes *, mbi::out<void *> to, UINT *count) {
    if (!to || !count) return E_POINTER;
    *to = nullptr;
    *count = 0;
    auto found = matches(wanted, 1, in, out);
    if (found.empty()) return S_OK;
    auto *list = static_cast<GUID *>(task_memory(sizeof(GUID) * found.size()));
    if (!list) return E_OUTOFMEMORY;
    for (size_t i = 0; i < found.size(); i++) list[i] = found[i].is.id;
    *to = list;
    *count = static_cast<UINT>(found.size());
    return S_OK;
}
static HRESULT MFTGetInfo(GUID id, mbi::out<void *> name, mbi::out<void *> in, UINT *ins, mbi::out<void *> out, UINT *outs, IMFAttributes **attributes) {
    Registered r;
    bool found = false;
    for (auto &k : known()) if (k.id == id) { r = { id, category(k), widen(k.name), 1, infos(k, k.inputs), infos(k, k.outputs), {}, false }; found = true; }
    { std::lock_guard hold(registry_lock); for (auto &o : registered()) if (o.id == id) { r = o; found = true; } }
    if (!found) return hr(0x80070002);
    auto give = [](const std::vector<TransformTypeInfo> &t, mbi::out<void *> to, UINT *n) { if (n) *n = static_cast<UINT>(t.size()); if (to) { *to = t.empty() ? nullptr : task_memory(32 * t.size()); if (*to) memcpy(*to, t.data(), 32 * t.size()); } };
    if (name) *name = task_text(r.name);
    give(r.inputs, in, ins);
    give(r.outputs, out, outs);
    if (attributes) *attributes = new_attributes().give();
    return S_OK;
}
extern const std::vector<mbi_export> transform_exports = {
    MBI_EXPORT(MFTRegister, MFTRegister), MBI_EXPORT(MFTRegisterLocal, MFTRegisterLocal), MBI_EXPORT(MFTRegisterLocalByCLSID, MFTRegisterLocalByCLSID), MBI_EXPORT(MFTUnregister, MFTUnregister), MBI_EXPORT(MFTUnregisterLocal, MFTUnregisterLocal),
    MBI_EXPORT(MFTUnregisterLocalByCLSID, MFTUnregisterLocalByCLSID), MBI_EXPORT(MFTEnumEx, MFTEnumEx), MBI_EXPORT(MFTEnum, MFTEnum), MBI_EXPORT(MFTGetInfo, MFTGetInfo),
};
