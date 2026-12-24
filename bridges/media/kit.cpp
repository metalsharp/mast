// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// See kit.hpp. The attributes of media types are from Microsoft's documentation of "Media Type Attributes", "Audio Subtype GUIDs"
// and "Video Subtype GUIDs"; HEAACWAVEINFO and MPEGLAYER3WAVEFORMAT from their own pages.
#include "kit.hpp"
#include <algorithm>
#include <map>
#include <thread>

using media::Parameters;

uint64_t call_module(const char *module, const char *name, const char *types, const uint64_t *arguments) {
    static auto &lock = *new std::mutex;
    static auto &known = *new std::map<std::string, mbi_addr>;
    const std::string key = std::string(module) + '!' + name;
    mbi_addr f = 0;
    {
        std::lock_guard hold(lock);
        if (auto at = known.find(key); at != known.end()) f = at->second;
    }
    if (!f) {
        f = program_function(module, name);
        std::lock_guard hold(lock);
        known[key] = f;
    }
    return f ? host->call_program(f, types, arguments) : *types == 'i' ? static_cast<uint32_t>(E_NOTIMPL) : 0;
}
void task_free(void *p) { if (p) ole("CoTaskMemFree", "vp", p); }
void run(std::function<void()> what) { std::thread(std::move(what)).detach(); }

Ref<IMFAttributes> new_attributes() { IMFAttributes *p = nullptr; mfplat("MFCreateAttributes", "i{out:IMFAttributes}I", &p, 4); return p; }
Ref<IMFMediaType> new_type() { IMFMediaType *p = nullptr; mfplat("MFCreateMediaType", "i{out:IMFMediaType}", &p); return p; }
Ref<IMFSample> new_sample() { IMFSample *p = nullptr; mfplat("MFCreateSample", "i{out:IMFSample}", &p); return p; }
Ref<IMFMediaBuffer> new_buffer(size_t size) { IMFMediaBuffer *p = nullptr; mfplat("MFCreateMemoryBuffer", "iI{out:IMFMediaBuffer}", size, &p); return p; }
Ref<IMFMediaEventQueue> new_queue() { IMFMediaEventQueue *p = nullptr; mfplat("MFCreateEventQueue", "i{out:IMFMediaEventQueue}", &p); return p; }
Ref<IMFMediaEvent> new_event(DWORD type, const GUID &extended, HRESULT status, const PropValue *value) {
    IMFMediaEvent *p = nullptr;
    mfplat("MFCreateMediaEvent", "iIqi{in:PropValue}{out:IMFMediaEvent}", type, &extended, status, value, &p);
    return p;
}
template <class T> static std::vector<T *> plain(const std::vector<Ref<T>> &of) { std::vector<T *> v; for (auto &r : of) v.push_back(r.get()); return v; }
Ref<IMFStreamDescriptor> new_stream_descriptor(DWORD id, const std::vector<Ref<IMFMediaType>> &types) {
    IMFStreamDescriptor *p = nullptr;
    auto list = plain(types);
    mfplat("MFCreateStreamDescriptor", "iII{in:IMFMediaType*1}{out:IMFStreamDescriptor}", id, list.size(), list.data(), &p);
    return p;
}
Ref<IMFPresentationDescriptor> new_presentation(const std::vector<Ref<IMFStreamDescriptor>> &streams) {
    IMFPresentationDescriptor *p = nullptr;
    auto list = plain(streams);
    mfplat("MFCreatePresentationDescriptor", "iI{in:IMFStreamDescriptor*0}{out:IMFPresentationDescriptor}", list.size(), list.data(), &p);
    return p;
}
bool write_buffer(IMFMediaBuffer *b, const void *data, size_t size) {
    BYTE *at = nullptr;
    DWORD most = 0;
    if (!b || failed(b->Lock({ &at }, { &most }, { nullptr }))) return false;
    bool fits = most >= size;
    if (fits) memcpy(at, data, size);
    b->Unlock();
    return fits && !failed(b->SetCurrentLength(static_cast<DWORD>(size)));
}
Ref<IMFMediaBuffer> buffer_of(const void *data, size_t size) {
    auto b = new_buffer(size);
    if (b && !write_buffer(b.get(), data, size)) return {};
    return b;
}
Ref<IMFSample> sample_of(IMFMediaBuffer *buffer, media::Time time, media::Time duration) {
    auto s = new_sample();
    if (!s || !buffer) return {};
    s->AddBuffer(buffer);
    if (time != media::NO_TIME) s->SetSampleTime(time);
    if (duration > 0) s->SetSampleDuration(duration);
    return s;
}
bool read_sample(IMFSample *s, std::vector<uint8_t> &out) {
    IMFMediaBuffer *b = nullptr;
    if (!s || failed(s->ConvertToContiguousBuffer(&b)) || !b) return false;
    Ref<IMFMediaBuffer> own(b);
    BYTE *at = nullptr;
    DWORD length = 0;
    if (failed(b->Lock({ &at }, { nullptr }, { &length }))) return false;
    out.assign(at, at + length);
    b->Unlock();
    return true;
}
media::Packet packet_of(IMFSample *s) {
    std::vector<uint8_t> data;
    if (!read_sample(s, data)) return nullptr;
    auto p = media::new_packet(data.size());
    if (!p) return nullptr;
    memcpy(p->data, data.data(), data.size());
    int64_t t = 0;
    if (!failed(s->GetSampleTime({ &t }))) p->pts = t;
    if (!failed(s->GetSampleDuration({ &t }))) p->duration = t;
    if (get_u32(s, MFSampleExtension_CleanPoint)) p->flags |= AV_PKT_FLAG_KEY;
    p->time_base = media::UNITS;
    return p;
}

class Collection final : public Object<IMFCollection> {
    std::vector<Ref<IUnknown>> all;
public:
    HRESULT GetElementCount(Out<DWORD> n) override { if (!n) return E_POINTER; *n = static_cast<DWORD>(all.size()); return S_OK; }
    HRESULT GetElement(DWORD i, IUnknown **out) override { if (!out) return E_POINTER; *out = nullptr; if (i >= all.size()) return E_INVALIDARG; return lend(out, all[i], E_UNEXPECTED); }
    HRESULT AddElement(IUnknown *p) override { all.push_back(Ref<IUnknown>::share(p)); return S_OK; }
    HRESULT RemoveElement(DWORD i, IUnknown **out) override { if (!out) return E_POINTER; *out = nullptr; if (i >= all.size()) return E_INVALIDARG; *out = all[i].give(); all.erase(all.begin() + i); return S_OK; }
    HRESULT InsertElementAt(DWORD i, IUnknown *p) override { if (i > all.size()) all.resize(i); all.insert(all.begin() + i, Ref<IUnknown>::share(p)); return S_OK; }
    HRESULT RemoveAllElements() override { all.clear(); return S_OK; }
};
IMFCollection *new_collection() { return new Collection; }

// Media types.

static const PixelKind pixel_kinds[] = {
    { MFVideoFormat_NV12, AV_PIX_FMT_NV12, false, 12, false }, { MFVideoFormat_YUY2, AV_PIX_FMT_YUYV422, false, 16, false },
    { numbered(fourcc("I420")), AV_PIX_FMT_YUV420P, false, 12, false }, { numbered(fourcc("IYUV")), AV_PIX_FMT_YUV420P, false, 12, false }, { numbered(fourcc("YV12")), AV_PIX_FMT_YUV420P, true, 12, false },
    { numbered(fourcc("UYVY")), AV_PIX_FMT_UYVY422, false, 16, false }, { numbered(fourcc("P010")), AV_PIX_FMT_P010LE, false, 24, false },
    { MFVideoFormat_RGB32, AV_PIX_FMT_BGR0, false, 32, true }, { MFVideoFormat_ARGB32, AV_PIX_FMT_BGRA, false, 32, true }, { MFVideoFormat_RGB24, AV_PIX_FMT_BGR24, false, 24, true },
    { MFVideoFormat_RGB565, AV_PIX_FMT_RGB565LE, false, 16, true }, { MFVideoFormat_RGB555, AV_PIX_FMT_RGB555LE, false, 16, true },
    { numbered(32), AV_PIX_FMT_RGBA, false, 32, true }, { numbered(33), AV_PIX_FMT_RGB0, false, 32, true },         // D3DFMT_A8B8G8R8 is 32 and X8B8G8R8 33
};
const PixelKind *pixel_kind(const GUID &subtype) { for (auto &k : pixel_kinds) if (k.subtype == subtype) return &k; return nullptr; }
const PixelKind *pixel_kind(AVPixelFormat f) { for (auto &k : pixel_kinds) if (k.format == f) return &k; return nullptr; }
int least_stride(const PixelKind &k, int width) {
    if (k.rgb) return (width * k.bits + 31) / 32 * 4;
    if (k.format == AV_PIX_FMT_P010LE) return 2 * ((width + 1) & ~1);
    return ((width + 1) & ~1) * (k.bits == 16 ? 2 : 1);
}

struct CodecName { AVCodecID id; uint32_t code; };
static const CodecName video_codecs[] = {
    { AV_CODEC_ID_H264, fourcc("H264") }, { AV_CODEC_ID_H264, fourcc("h264") }, { AV_CODEC_ID_H264, fourcc("avc1") }, { AV_CODEC_ID_H264, fourcc("AVC1") }, { AV_CODEC_ID_H264, fourcc("X264") }, { AV_CODEC_ID_H264, fourcc("x264") }, { AV_CODEC_ID_H264, fourcc("H264") },
    { AV_CODEC_ID_HEVC, fourcc("HEVC") }, { AV_CODEC_ID_HEVC, fourcc("H265") }, { AV_CODEC_ID_HEVC, fourcc("HEVS") }, { AV_CODEC_ID_HEVC, fourcc("hvc1") }, { AV_CODEC_ID_HEVC, fourcc("hev1") },
    { AV_CODEC_ID_MPEG4, fourcc("MP4V") }, { AV_CODEC_ID_MPEG4, fourcc("mp4v") }, { AV_CODEC_ID_MPEG4, fourcc("XVID") }, { AV_CODEC_ID_MPEG4, fourcc("xvid") }, { AV_CODEC_ID_MPEG4, fourcc("DIVX") }, { AV_CODEC_ID_MPEG4, fourcc("divx") },
    { AV_CODEC_ID_MPEG4, fourcc("DX50") }, { AV_CODEC_ID_MPEG4, fourcc("dx50") }, { AV_CODEC_ID_MPEG4, fourcc("M4S2") }, { AV_CODEC_ID_MPEG4, fourcc("FMP4") },
    { AV_CODEC_ID_MPEG1VIDEO, fourcc("MPG1") }, { AV_CODEC_ID_MJPEG, fourcc("MJPG") }, { AV_CODEC_ID_MJPEG, fourcc("mjpg") }, { AV_CODEC_ID_VP8, fourcc("VP80") }, { AV_CODEC_ID_VP9, fourcc("VP90") }, { AV_CODEC_ID_AV1, fourcc("AV01") },
    { AV_CODEC_ID_THEORA, fourcc("theo") }, { AV_CODEC_ID_BINKVIDEO, fourcc("BIKi") }, { AV_CODEC_ID_SMACKVIDEO, fourcc("SMK2") },
    // Known by name only: there are no decoders for these.
    { AV_CODEC_ID_WMV1, fourcc("WMV1") }, { AV_CODEC_ID_WMV2, fourcc("WMV2") }, { AV_CODEC_ID_WMV3, fourcc("WMV3") }, { AV_CODEC_ID_VC1, fourcc("WVC1") }, { AV_CODEC_ID_MSMPEG4V3, fourcc("MP43") }, { AV_CODEC_ID_MSMPEG4V2, fourcc("MP42") }, { AV_CODEC_ID_H263, fourcc("H263") },
};
static const CodecName audio_codecs[] = {
    { AV_CODEC_ID_PCM_S16LE, 1 }, { AV_CODEC_ID_PCM_F32LE, 3 }, { AV_CODEC_ID_ADPCM_MS, 2 }, { AV_CODEC_ID_PCM_ALAW, 6 }, { AV_CODEC_ID_PCM_MULAW, 7 }, { AV_CODEC_ID_ADPCM_IMA_WAV, 0x11 }, { AV_CODEC_ID_ADPCM_YAMAHA, 0x20 },
    { AV_CODEC_ID_MP2, 0x50 }, { AV_CODEC_ID_MP3, 0x55 }, { AV_CODEC_ID_AAC, 0x1610 }, { AV_CODEC_ID_AAC, 0x1600 }, { AV_CODEC_ID_AAC, 0xFF }, { AV_CODEC_ID_AAC, 0x706D }, { AV_CODEC_ID_AC3, 0x2000 }, { AV_CODEC_ID_FLAC, 0xF1AC }, { AV_CODEC_ID_OPUS, 0x704F },
    { AV_CODEC_ID_VORBIS, 0x566F }, { AV_CODEC_ID_ALAC, 0x6C61 }, { AV_CODEC_ID_WMAV1, 0x160 }, { AV_CODEC_ID_WMAV2, 0x161 }, { AV_CODEC_ID_WMAPRO, 0x162 }, { AV_CODEC_ID_WMALOSSLESS, 0x163 },
};
static bool plain_sound(AVCodecID id, audio::Sample &s) {
    switch (id) {
        case AV_CODEC_ID_PCM_U8: s = audio::Sample::u8; return true;
        case AV_CODEC_ID_PCM_S16LE: s = audio::Sample::s16; return true;
        case AV_CODEC_ID_PCM_S24LE: s = audio::Sample::s24; return true;
        case AV_CODEC_ID_PCM_S32LE: s = audio::Sample::s32; return true;
        case AV_CODEC_ID_PCM_F32LE: s = audio::Sample::f32; return true;
        case AV_CODEC_ID_PCM_F64LE: s = audio::Sample::f64; return true;
        default: return false;
    }
}
GUID subtype_of(const AVCodecParameters *p) {
    audio::Sample s;
    if (p->codec_type == AVMEDIA_TYPE_AUDIO) {
        if (plain_sound(p->codec_id, s)) return s == audio::Sample::f32 || s == audio::Sample::f64 ? MFAudioFormat_Float : MFAudioFormat_PCM;
        for (auto &c : audio_codecs) if (c.id == p->codec_id) return numbered(c.code);
        return numbered(p->codec_tag);
    }
    if (p->codec_id == AV_CODEC_ID_MPEG2VIDEO) return MFVideoFormat_MPEG2;
    if (p->codec_id == AV_CODEC_ID_RAWVIDEO) { if (auto *k = pixel_kind(static_cast<AVPixelFormat>(p->format))) return k->subtype; }
    // The file's own name for MPEG-4 is what programs look at.
    if (p->codec_id == AV_CODEC_ID_MPEG4) for (auto &c : video_codecs) if (c.id == p->codec_id && c.code == p->codec_tag && c.code != fourcc("mp4v")) return numbered(c.code);
    for (auto &c : video_codecs) if (c.id == p->codec_id) return numbered(c.code);
    return numbered(p->codec_tag);
}
AVCodecID codec_of_fourcc(uint32_t code) { for (auto &c : video_codecs) if (c.code == code) return c.id; return AV_CODEC_ID_NONE; }
AVCodecID codec_of(const GUID &g, bool sound) {
    if (g == MFVideoFormat_MPEG2) return AV_CODEC_ID_MPEG2VIDEO;
    if (g == MFAudioFormat_Dolby_AC3) return AV_CODEC_ID_AC3;
    if (!(numbered(g.a) == g)) return AV_CODEC_ID_NONE;
    if (!sound) return codec_of_fourcc(g.a);
    for (auto &c : audio_codecs) if (c.code == g.a) return c.id;
    return AV_CODEC_ID_NONE;
}

std::vector<uint8_t> wave_of(const AVCodecParameters *p) {
    WAVEFORMATEX w{};
    std::vector<uint8_t> more(p->extradata, p->extradata + p->extradata_size);
    GUID sub = subtype_of(p);
    w.wFormatTag = static_cast<WORD>(sub.a);
    w.nChannels = static_cast<WORD>(p->ch_layout.nb_channels);
    w.nSamplesPerSec = static_cast<DWORD>(p->sample_rate);
    w.wBitsPerSample = static_cast<WORD>(p->bits_per_coded_sample);
    w.nAvgBytesPerSec = static_cast<DWORD>(p->bit_rate / 8);
    w.nBlockAlign = static_cast<WORD>(p->block_align ? p->block_align : 1);
    audio::Sample s;
    if (plain_sound(p->codec_id, s)) {
        audio::Format f = { s, w.nChannels, w.nSamplesPerSec, p->ch_layout.order == AV_CHANNEL_ORDER_NATIVE ? static_cast<uint32_t>(p->ch_layout.u.mask) : 0 };
        WAVEFORMATEXTENSIBLE x = audio::write(f);
        if (f.channels <= 2) { x.Format.wFormatTag = w.wFormatTag; x.Format.cbSize = 0; return { reinterpret_cast<uint8_t *>(&x), reinterpret_cast<uint8_t *>(&x) + sizeof(WAVEFORMATEX) }; }
        return { reinterpret_cast<uint8_t *>(&x), reinterpret_cast<uint8_t *>(&x) + sizeof x };
    }
    if (p->codec_id == AV_CODEC_ID_AAC) {
        // HEAACWAVEINFO: raw AAC, or with ADTS headers where a file has those and nothing that describes the stream.
        uint8_t info[12] = {};
        info[0] = more.empty() ? 1 : 0;
        info[2] = 0xFE;                 // no profile is said
        more.insert(more.begin(), info, info + 12);
        w.wBitsPerSample = 16;
    } else if (p->codec_id == AV_CODEC_ID_MP3) {
        // MPEGLAYER3WAVEFORMAT's own fields.
        WORD block = static_cast<WORD>(p->sample_rate ? 144 * p->bit_rate / p->sample_rate : 0);
        if (p->sample_rate && p->sample_rate < 32000) block /= 2;
        WORD info[6] = { 1, 2, 0, block, 1, 0 };
        more.assign(reinterpret_cast<uint8_t *>(info), reinterpret_cast<uint8_t *>(info) + 12);
        w.wBitsPerSample = 0;
    }
    w.cbSize = static_cast<WORD>(more.size());
    std::vector<uint8_t> all(reinterpret_cast<uint8_t *>(&w), reinterpret_cast<uint8_t *>(&w) + sizeof w);
    all.insert(all.end(), more.begin(), more.end());
    return all;
}
Parameters parameters_of_wave(const WAVEFORMATEX *w, size_t size) {
    if (!w || size < 16 || !ff::open()) return nullptr;
    auto p = media::new_parameters();
    p->codec_type = AVMEDIA_TYPE_AUDIO;
    p->codec_tag = w->wFormatTag;
    p->sample_rate = static_cast<int>(w->nSamplesPerSec);
    p->bit_rate = static_cast<int64_t>(w->nAvgBytesPerSec) * 8;
    p->block_align = w->nBlockAlign;
    p->bits_per_coded_sample = w->wBitsPerSample;
    size_t more = size >= sizeof *w ? std::min<size_t>(w->cbSize, size - sizeof *w) : 0;
    auto *at = reinterpret_cast<const uint8_t *>(w) + sizeof *w;
    uint32_t mask = 0;
    if (audio::Format f = audio::read(w); f.sample != audio::Sample::none) {
        switch (f.sample) {
            case audio::Sample::u8: p->codec_id = AV_CODEC_ID_PCM_U8; break;
            case audio::Sample::s16: p->codec_id = AV_CODEC_ID_PCM_S16LE; break;
            case audio::Sample::s24: p->codec_id = AV_CODEC_ID_PCM_S24LE; break;
            case audio::Sample::s32: p->codec_id = AV_CODEC_ID_PCM_S32LE; break;
            case audio::Sample::f64: p->codec_id = AV_CODEC_ID_PCM_F64LE; break;
            default: p->codec_id = AV_CODEC_ID_PCM_F32LE;
        }
        mask = f.mask;
    } else {
        p->codec_id = codec_of(numbered(w->wFormatTag), true);
        if (w->wFormatTag == WAVE_FORMAT_EXTENSIBLE && more >= 22) p->codec_id = codec_of(reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(w)->SubFormat, true);
        size_t skip = w->wFormatTag == 0x1610 && more >= 12 ? 12 : 0;
        if (p->codec_id != AV_CODEC_ID_MP3 && p->codec_id != AV_CODEC_ID_MP2 && more > skip) media::extra(p.get(), at + skip, more - skip);
    }
    if (!mask || ff::the.av_channel_layout_from_mask(&p->ch_layout, mask) < 0) ff::the.av_channel_layout_default(&p->ch_layout, w->nChannels);
    return p;
}

static void set_wave(IMFMediaType *t, const std::vector<uint8_t> &wave) {
    auto *w = reinterpret_cast<const WAVEFORMATEX *>(wave.data());
    auto *x = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(w);
    bool extensible = w->wFormatTag == WAVE_FORMAT_EXTENSIBLE;
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    t->SetGUID(MF_MT_SUBTYPE, extensible ? x->SubFormat : numbered(w->wFormatTag));
    t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, w->nChannels);
    t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, w->nSamplesPerSec);
    t->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, w->nAvgBytesPerSec);
    t->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, w->nBlockAlign);
    if (w->wBitsPerSample) t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, w->wBitsPerSample);
    if (extensible) { t->SetUINT32(MF_MT_AUDIO_CHANNEL_MASK, x->dwChannelMask); t->SetUINT32(MF_MT_AUDIO_VALID_BITS_PER_SAMPLE, x->wValidBitsPerSample); }
    else if (w->cbSize) t->SetBlob(MF_MT_USER_DATA, { wave.data() + sizeof *w }, w->cbSize);
    if (!extensible) t->SetUINT32(MF_MT_AUDIO_PREFER_WAVEFORMATEX, 1);
}
Ref<IMFMediaType> sound_type(const audio::Format &f) {
    auto t = new_type();
    if (!t) return t;
    WAVEFORMATEXTENSIBLE x = audio::write(f);
    size_t size = sizeof x;
    if (f.channels <= 2) { x.Format.wFormatTag = f.sample == audio::Sample::f32 || f.sample == audio::Sample::f64 ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM; x.Format.cbSize = 0; size = sizeof x.Format; }
    set_wave(t.get(), { reinterpret_cast<uint8_t *>(&x), reinterpret_cast<uint8_t *>(&x) + size });
    t->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, 1);
    t->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, 1);
    t->SetUINT32(MF_MT_SAMPLE_SIZE, f.frame());
    return t;
}
Ref<IMFMediaType> picture_type(const PixelKind &k, int width, int height, uint64_t rate, uint64_t shape) {
    auto t = new_type();
    if (!t) return t;
    int stride = least_stride(k, width);
    media::Picture p = { k.format, k.swapped, width, height, stride };
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    t->SetGUID(MF_MT_SUBTYPE, k.subtype);
    t->SetUINT64(MF_MT_FRAME_SIZE, two(static_cast<uint32_t>(width), static_cast<uint32_t>(height)));
    if (rate) t->SetUINT64(MF_MT_FRAME_RATE, rate);
    t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, shape ? shape : two(1, 1));
    t->SetUINT32(MF_MT_INTERLACE_MODE, 2);
    t->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, 1);
    t->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, 1);
    t->SetUINT32(MF_MT_SAMPLE_SIZE, static_cast<UINT>(p.size()));
    t->SetUINT32(MF_MT_DEFAULT_STRIDE, static_cast<UINT>(stride));
    return t;
}
Ref<IMFMediaType> type_of(const media::Feed::Track &track) {
    const AVCodecParameters *p = track.is.get();
    auto t = new_type();
    if (!t) return t;
    if (p->codec_type == AVMEDIA_TYPE_AUDIO) {
        set_wave(t.get(), wave_of(p));
        if (p->codec_id == AV_CODEC_ID_AAC) {
            t->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE, p->extradata_size ? 0 : 1);
            t->SetUINT32(MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, 0xFE);
        }
        audio::Sample s;
        if (plain_sound(p->codec_id, s)) { t->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, 1); t->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, 1); t->SetUINT32(MF_MT_SAMPLE_SIZE, static_cast<UINT>(p->block_align)); }
        return t;
    }
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    t->SetGUID(MF_MT_SUBTYPE, subtype_of(p));
    t->SetUINT64(MF_MT_FRAME_SIZE, two(static_cast<uint32_t>(p->width), static_cast<uint32_t>(p->height)));
    if (track.rate.num) t->SetUINT64(MF_MT_FRAME_RATE, two(static_cast<uint32_t>(track.rate.num), static_cast<uint32_t>(track.rate.den)));
    auto shape = p->sample_aspect_ratio;
    t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, shape.num && shape.den ? two(static_cast<uint32_t>(shape.num), static_cast<uint32_t>(shape.den)) : two(1, 1));
    t->SetUINT32(MF_MT_INTERLACE_MODE, p->field_order == AV_FIELD_PROGRESSIVE || p->field_order == AV_FIELD_UNKNOWN ? 2 : 7);
    if (p->bit_rate) t->SetUINT32(MF_MT_AVG_BITRATE, static_cast<UINT>(p->bit_rate));
    if (p->codec_id == AV_CODEC_ID_H264 || p->codec_id == AV_CODEC_ID_HEVC) {
        if (p->profile > 0) t->SetUINT32(MF_MT_MPEG2_PROFILE, static_cast<UINT>(p->profile & 0xFF));
        if (p->level > 0) t->SetUINT32(MF_MT_MPEG2_LEVEL, static_cast<UINT>(p->level));
    }
    if (p->extradata_size) t->SetBlob(p->codec_id == AV_CODEC_ID_H264 || p->codec_id == AV_CODEC_ID_HEVC || p->codec_id == AV_CODEC_ID_MPEG2VIDEO || p->codec_id == AV_CODEC_ID_MPEG1VIDEO || p->codec_id == AV_CODEC_ID_MPEG4 ? MF_MT_MPEG_SEQUENCE_HEADER : MF_MT_USER_DATA, { p->extradata }, static_cast<UINT>(p->extradata_size));
    if (track.rotation) t->SetUINT32(MF_MT_VIDEO_ROTATION, static_cast<UINT>(track.rotation));
    if (p->codec_id == AV_CODEC_ID_RAWVIDEO || p->codec_id == AV_CODEC_ID_MJPEG) t->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, 1);
    return t;
}
Parameters parameters_of(IMFMediaType *t) {
    if (!t || !ff::open()) return nullptr;
    GUID major = get_guid(t, MF_MT_MAJOR_TYPE), sub = get_guid(t, MF_MT_SUBTYPE);
    if (major == MFMediaType_Audio) {
        auto more = get_blob(t, MF_MT_USER_DATA);
        audio::Format f;
        if (read_sound(t, f)) {
            WAVEFORMATEXTENSIBLE x = audio::write(f);
            return parameters_of_wave(&x.Format, sizeof x);
        }
        WAVEFORMATEX w{};
        w.wFormatTag = static_cast<WORD>(sub.a);
        w.nChannels = static_cast<WORD>(get_u32(t, MF_MT_AUDIO_NUM_CHANNELS, 2));
        w.nSamplesPerSec = get_u32(t, MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100);
        w.nAvgBytesPerSec = get_u32(t, MF_MT_AUDIO_AVG_BYTES_PER_SECOND);
        w.nBlockAlign = static_cast<WORD>(get_u32(t, MF_MT_AUDIO_BLOCK_ALIGNMENT));
        w.wBitsPerSample = static_cast<WORD>(get_u32(t, MF_MT_AUDIO_BITS_PER_SAMPLE));
        w.cbSize = static_cast<WORD>(more.size());
        std::vector<uint8_t> all(reinterpret_cast<uint8_t *>(&w), reinterpret_cast<uint8_t *>(&w) + sizeof w);
        all.insert(all.end(), more.begin(), more.end());
        auto p = parameters_of_wave(reinterpret_cast<WAVEFORMATEX *>(all.data()), all.size());
        if (p) p->codec_id = codec_of(sub, true);
        return p;
    }
    if (!(major == MFMediaType_Video)) return nullptr;
    auto p = media::new_parameters();
    uint64_t size = get_u64(t, MF_MT_FRAME_SIZE);
    p->codec_type = AVMEDIA_TYPE_VIDEO;
    p->width = static_cast<int>(size >> 32);
    p->height = static_cast<int>(size & 0xFFFFFFFF);
    if (auto *k = pixel_kind(sub)) { p->codec_id = AV_CODEC_ID_RAWVIDEO; p->format = k->format; }
    else p->codec_id = codec_of(sub, false);
    p->codec_tag = sub.a;
    auto header = get_blob(t, MF_MT_MPEG_SEQUENCE_HEADER);
    if (header.empty()) header = get_blob(t, MF_MT_USER_DATA);
    if (!header.empty()) media::extra(p.get(), header.data(), header.size());
    return p;
}
bool read_picture(IMFMediaType *t, const PixelKind *&kind, int &width, int &height, int &stride) {
    kind = pixel_kind(get_guid(t, MF_MT_SUBTYPE));
    if (!kind) return false;
    if (uint64_t size = get_u64(t, MF_MT_FRAME_SIZE)) { width = static_cast<int>(size >> 32); height = static_cast<int>(size & 0xFFFFFFFF); }
    stride = static_cast<int>(get_u32(t, MF_MT_DEFAULT_STRIDE, static_cast<UINT>(least_stride(*kind, width))));
    return true;
}
bool read_sound(IMFMediaType *t, audio::Format &f) {
    GUID sub = get_guid(t, MF_MT_SUBTYPE);
    UINT bits = get_u32(t, MF_MT_AUDIO_BITS_PER_SAMPLE);
    if (sub == MFAudioFormat_Float) f.sample = bits == 64 ? audio::Sample::f64 : audio::Sample::f32;
    else if (sub == MFAudioFormat_PCM) f.sample = bits == 8 ? audio::Sample::u8 : bits == 24 ? audio::Sample::s24 : bits == 32 ? audio::Sample::s32 : audio::Sample::s16;
    else return false;
    uint32_t channels = get_u32(t, MF_MT_AUDIO_NUM_CHANNELS, f.channels);
    if (channels != f.channels) f.mask = 0;
    f.channels = channels;
    f.rate = get_u32(t, MF_MT_AUDIO_SAMPLES_PER_SECOND, f.rate);
    f.mask = get_u32(t, MF_MT_AUDIO_CHANNEL_MASK, f.mask);
    if (!f.mask) f.mask = audio::default_mask(f.channels);
    return f.channels && f.rate;
}

// Pictures' buffers. The memory of those that are gone is used again, as each new piece would have to be filled with
// zeros first.

static std::mutex &pool_lock = *new std::mutex;
static std::vector<Reachable> &pool = *new std::vector<Reachable>;
static Reachable take(size_t size) {
    {
        std::lock_guard hold(pool_lock);
        for (auto i = pool.begin(); i != pool.end(); ++i) if (i->size() == size) { Reachable r = std::move(*i); pool.erase(i); return r; }
    }
    return Reachable(size);
}
static void put(Reachable r) {
    std::lock_guard hold(pool_lock);
    if (pool.size() >= 8) pool.erase(pool.begin());
    pool.push_back(std::move(r));
}

// Direct3D 11. The device is another bridge's object, whose methods are called by their places in the documented tables.

constexpr GUID ID3D11Device_ = mbi::guid_of("DB6F6DDB-AC77-4E88-8253-819DF9BBF140");
template <class R, class... A> static R method(void *object, int n, A... a) { return reinterpret_cast<R (*)(void *, A...)>((*static_cast<void ***>(object))[n])(object, a...); }
struct TextureDesc { UINT width, height, mips, layers, format, samples, quality, usage, bind, cpu, misc; };
struct TextureData { const void *pixels; UINT pitch, slice; };
struct Gpu {
    Ref<IUnknown> device;
};
std::shared_ptr<Gpu> gpu_of(IUnknown *manager) {
    auto m = query<IMFDXGIDeviceManager>(manager);
    HANDLE h = 0;
    if (!m || failed(m->OpenDeviceHandle({ &h }))) return nullptr;
    void *device = nullptr;
    if (!failed(m->LockDevice(h, ID3D11Device_, { &device }, 1))) m->UnlockDevice(h, 0); else device = nullptr;
    m->CloseDeviceHandle(h);
    if (!device) return nullptr;
    auto g = std::make_shared<Gpu>();
    g->device = Ref<IUnknown>(static_cast<IUnknown *>(device));
    return g;
}
static UINT dxgi_format(AVPixelFormat f) {
    switch (f) {
        case AV_PIX_FMT_NV12: return 103;
        case AV_PIX_FMT_P010LE: return 104;
        case AV_PIX_FMT_YUYV422: return 107;
        case AV_PIX_FMT_BGRA: return 87;
        case AV_PIX_FMT_BGR0: return 88;
        case AV_PIX_FMT_RGBA: case AV_PIX_FMT_RGB0: return 28;
        default: return 0;
    }
}

class PictureBuffer final : public Object<IMFMediaBuffer, IMF2DBuffer2, IMFDXGIBuffer> {
    media::Picture is;
    Reachable memory;
    DWORD length;
    std::shared_ptr<Gpu> gpu;
    Ref<IUnknown> texture;
    Ref<IMFAttributes> kept;
    std::mutex lock;
public:
    PictureBuffer(const media::Picture &p, const std::shared_ptr<Gpu> &gpu) : is(p), memory(take(p.size())), length(static_cast<DWORD>(p.size())), gpu(dxgi_format(p.format) ? gpu : nullptr) {}
    ~PictureBuffer() override { put(std::move(memory)); }
    uint8_t *data() const { return memory.data(); }
    HRESULT QueryInterface(const GUID &iid, mbi::any out) override {
        if (!gpu && out && iid == mbi::iid<IMFDXGIBuffer>) { *out = nullptr; return E_NOINTERFACE; }
        return Object::QueryInterface(iid, out);
    }
    HRESULT Lock(Out<BYTE *> to, Out<DWORD> most, Out<DWORD> now) override {
        if (!to) return E_POINTER;
        *to = memory.data();
        if (most) *most = static_cast<DWORD>(memory.size());
        if (now) *now = length;
        return S_OK;
    }
    HRESULT Unlock() override { return S_OK; }
    HRESULT GetCurrentLength(Out<DWORD> n) override { if (!n) return E_POINTER; *n = length; return S_OK; }
    HRESULT SetCurrentLength(DWORD n) override { if (n > memory.size()) return E_INVALIDARG; length = n; return S_OK; }
    HRESULT GetMaxLength(Out<DWORD> n) override { if (!n) return E_POINTER; *n = static_cast<DWORD>(memory.size()); return S_OK; }
    HRESULT Lock2D(Out<BYTE *> line, Out<LONG> pitch) override { return Lock2DSize(0, line, pitch, { nullptr }, { nullptr }); }
    HRESULT Unlock2D() override { return S_OK; }
    HRESULT GetScanline0AndPitch(Out<BYTE *> line, Out<LONG> pitch) override { return Lock2D(line, pitch); }
    HRESULT IsContiguousFormat(Out<BOOL> yes) override { if (!yes) return E_POINTER; *yes = 1; return S_OK; }
    HRESULT GetContiguousLength(Out<DWORD> n) override { return GetMaxLength(n); }
    HRESULT ContiguousCopyTo(mbi::out<BYTE, mbi::times(2)> to, DWORD size) override {
        if (!to) return E_POINTER;
        if (size < memory.size()) return E_INVALIDARG;
        memcpy(to, memory.data(), memory.size());
        return S_OK;
    }
    HRESULT ContiguousCopyFrom(mbi::in<BYTE, mbi::times(2)> from, DWORD size) override {
        if (!from) return E_POINTER;
        memcpy(memory.data(), from, std::min<size_t>(size, memory.size()));
        return S_OK;
    }
    HRESULT Lock2DSize(DWORD, Out<BYTE *> line, Out<LONG> pitch, Out<BYTE *> start, Out<DWORD> size) override {
        if (!line || !pitch) return E_POINTER;
        *line = memory.data();
        *pitch = is.stride;
        if (start) *start = memory.data();
        if (size) *size = static_cast<DWORD>(memory.size());
        return S_OK;
    }
    HRESULT Copy2DTo(IMF2DBuffer2 *to) override {
        auto b = query<IMFMediaBuffer>(to);
        if (!b) return E_INVALIDARG;
        return write_buffer(b.get(), memory.data(), memory.size()) ? S_OK : MF_E_BUFFERTOOSMALL;
    }
    // The texture is made when the program asks for it.
    HRESULT GetResource(const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        std::lock_guard hold(lock);
        if (!texture) {
            TextureDesc d = { static_cast<UINT>(is.width), static_cast<UINT>(is.height), 1, 1, dxgi_format(is.format), 1, 0, 0, 8, 0, 0 };
            TextureData from = { memory.data(), static_cast<UINT>(is.stride), static_cast<UINT>(memory.size()) };
            void *made = nullptr;
            HRESULT r = method<HRESULT>(gpu->device.get(), 5, &d, &from, &made);
            if (failed(r) || !made) { say(MBI_LOG_WARNING, "no texture of format %u for a picture: %08X", d.format, static_cast<unsigned>(r)); return failed(r) ? r : E_FAIL; }
            texture = Ref<IUnknown>(static_cast<IUnknown *>(made));
        }
        return texture->QueryInterface(iid, out);
    }
    HRESULT GetSubresourceIndex(Out<UINT> n) override { if (!n) return E_POINTER; *n = 0; return S_OK; }
    HRESULT GetUnknown(const GUID &key, const GUID &iid, mbi::any out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        return kept && !failed(kept->GetUnknown(key, iid, out)) ? S_OK : MF_E_NOT_FOUND;
    }
    HRESULT SetUnknown(const GUID &key, IUnknown *what) override { if (!kept) kept = new_attributes(); return what ? kept->SetUnknown(key, what) : kept->DeleteItem(key); }
};
Ref<IMFMediaBuffer> picture_buffer(const media::Picture &p, uint8_t *&data, const std::shared_ptr<Gpu> &gpu) {
    auto *b = new PictureBuffer(p, gpu);
    data = b->data();
    if (!data) { b->Release(); return {}; }
    return Ref<IMFMediaBuffer>(shown(static_cast<IMFMediaBuffer *>(b)));
}
constexpr GUID ID3D11Texture2D_ = mbi::guid_of("6F15AAF2-D208-4E89-9AB4-489535D34F9C");
HRESULT draw_into(IUnknown *to, const media::Frame &f, const NormalizedRect *from, const RECT *where, const DWORD *border) {
    void *p = nullptr;
    if (failed(to->QueryInterface(ID3D11Texture2D_, { &p })) || !p) return E_NOINTERFACE;
    Ref<IUnknown> texture(static_cast<IUnknown *>(p));
    TextureDesc d{};
    method<void>(p, 10, &d);
    bool red = d.format == 27 || d.format == 28 || d.format == 29;
    if (!red && d.format != 87 && d.format != 88 && d.format != 90 && d.format != 91 && d.format != 93) return MF_E_INVALIDMEDIATYPE;
    RECT t = where ? *where : RECT{ 0, 0, static_cast<LONG>(d.width), static_cast<LONG>(d.height) };
    if (t.left < 0 || t.top < 0 || t.right > static_cast<LONG>(d.width) || t.bottom > static_cast<LONG>(d.height) || t.width() <= 0 || t.height() <= 0) return E_INVALIDARG;
    std::vector<uint8_t> pixels;
    if (!media::paint(f, from ? *from : NormalizedRect{ 0, 0, 1, 1 }, t.width(), t.height(), true, border ? *border : 0xFF000000, red ? AV_PIX_FMT_RGBA : AV_PIX_FMT_BGRA, pixels)) return E_FAIL;
    void *device = nullptr, *context = nullptr;
    method<void>(p, 3, &device);
    if (!device) return E_FAIL;
    Ref<IUnknown> own(static_cast<IUnknown *>(device));
    method<void>(device, 40, &context);
    if (!context) return E_FAIL;
    Ref<IUnknown> held(static_cast<IUnknown *>(context));
    const UINT box[6] = { static_cast<UINT>(t.left), static_cast<UINT>(t.top), 0, static_cast<UINT>(t.right), static_cast<UINT>(t.bottom), 1 };
    method<void>(context, 48, p, 0u, &box[0], static_cast<const void *>(pixels.data()), static_cast<UINT>(t.width()) * 4, 0u);
    return S_OK;
}
