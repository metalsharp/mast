// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// See core.hpp.
#include "core.hpp"
#include <algorithm>
#include <cmath>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ff {
Library the;
bool open() {
    static const bool there = [] {
        Dl_info me;
        if (!dladdr(reinterpret_cast<void *>(&open), &me)) return false;
        // Bridges/media/libmast-media.dylib is beside Libraries/Bundled.
        std::string at = me.dli_fname;
        for (int i = 0; i < 3; i++) at.resize(std::min(at.size(), at.rfind('/')));
        at += "/Libraries/Bundled/lib";
        auto library = [&](const char *name, int version) {
            std::string path = at + name + "." + std::to_string(version) + ".dylib";
            void *l = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
            if (!l) say(MBI_LOG_WARNING, "FFmpeg can't be opened: %s", dlerror());
            return l;
        };
        void *avutil = library("avutil", LIBAVUTIL_VERSION_MAJOR), *swresample = library("swresample", LIBSWRESAMPLE_VERSION_MAJOR), *swscale = library("swscale", LIBSWSCALE_VERSION_MAJOR),
            *avcodec = library("avcodec", LIBAVCODEC_VERSION_MAJOR), *avformat = library("avformat", LIBAVFORMAT_VERSION_MAJOR);
        if (!avutil || !swresample || !swscale || !avcodec || !avformat) return false;
#define X(library, name) if (!(the.name = reinterpret_cast<decltype(the.name)>(dlsym(library, #name)))) { say(MBI_LOG_WARNING, "FFmpeg has no " #name); return false; }
        FF_FUNCTIONS(X)
#undef X
        the.av_log_set_level(host->log_wanted(MBI_LOG_TRACE) ? AV_LOG_INFO : AV_LOG_QUIET);
        return true;
    }();
    return there;
}
} // namespace ff

namespace media {
using ff::the;

Packet new_packet(size_t size) {
    AVPacket *p = the.av_packet_alloc();
    if (size && the.av_new_packet(p, static_cast<int>(size)) < 0) { the.av_packet_free(&p); return nullptr; }
    return Packet(p, [](AVPacket *p) { the.av_packet_free(&p); });
}
Frame new_frame() { return Frame(the.av_frame_alloc(), [](AVFrame *f) { the.av_frame_free(&f); }); }
Parameters new_parameters() { return Parameters(the.avcodec_parameters_alloc(), [](AVCodecParameters *p) { the.avcodec_parameters_free(&p); }); }
void extra(AVCodecParameters *p, const void *data, size_t size) {
    the.av_free(p->extradata);
    p->extradata = nullptr;
    p->extradata_size = 0;
    if (!size) return;
    p->extradata = static_cast<uint8_t *>(the.av_mallocz(size + AV_INPUT_BUFFER_PADDING_SIZE));
    memcpy(p->extradata, data, size);
    p->extradata_size = static_cast<int>(size);
}

// Files.

class MacFile final : public Bytes {
    int file;
public:
    explicit MacFile(int f) : file(f) {}
    ~MacFile() override { close(file); }
    int64_t size() override { struct stat s; return fstat(file, &s) ? -1 : s.st_size; }
    int read(int64_t at, uint8_t *to, int size) override { return static_cast<int>(pread(file, to, static_cast<size_t>(size), at)); }
    int write(int64_t at, const uint8_t *from, int size) override { return static_cast<int>(pwrite(file, from, static_cast<size_t>(size), at)); }
    bool resize(int64_t size) override { return !ftruncate(file, size); }
};
std::shared_ptr<Bytes> file_bytes(const std::string &path, int flags) {
    int f = ::open(path.c_str(), flags | O_CLOEXEC, 0666);
    struct stat s;
    if (f < 0) return nullptr;
    if (fstat(f, &s) || !S_ISREG(s.st_mode)) { close(f); return nullptr; }
    return std::make_shared<MacFile>(f);
}

int File::read_bytes(void *o, uint8_t *to, int size) {
    auto *f = static_cast<File *>(o);
    int n = f->bytes->read(f->at, to, size);
    if (n > 0) f->at += n;
    return n > 0 ? n : n == 0 ? AVERROR_EOF : AVERROR(EIO);
}
int64_t File::seek_bytes(void *o, int64_t to, int whence) {
    auto *f = static_cast<File *>(o);
    int64_t size = f->bytes->size();
    whence &= ~AVSEEK_FORCE;
    if (whence == AVSEEK_SIZE) return size < 0 ? AVERROR(ENOSYS) : size;
    if (whence == SEEK_CUR) to += f->at; else if (whence == SEEK_END) to += size;
    if (to < 0) return AVERROR(EINVAL);
    return f->at = to;
}
std::shared_ptr<File> File::open(std::shared_ptr<Bytes> bytes, const std::string &name) {
    if (!bytes || !ff::open()) return nullptr;
    auto f = std::make_shared<File>();
    f->bytes = std::move(bytes);
    constexpr int buffer = 0x10000;
    f->io = the.avio_alloc_context(static_cast<uint8_t *>(the.av_malloc(buffer)), buffer, 0, f.get(), read_bytes, nullptr, seek_bytes);
    f->context = the.avformat_alloc_context();
    f->context->pb = f->io;
    f->context->flags |= AVFMT_FLAG_CUSTOM_IO | AVFMT_FLAG_GENPTS;
    if (the.avformat_open_input(&f->context, name.c_str(), nullptr, nullptr) < 0) { f->context = nullptr; return nullptr; }
    // A file that names no other is what a program gives; a playlist could reach anything.
    if (the.avformat_find_stream_info(f->context, nullptr) < 0 || !f->context->nb_streams) return nullptr;
    AVFormatContext *c = f->context;
    f->format = c->iformat->name;
    f->start = c->start_time == AV_NOPTS_VALUE ? 0 : c->start_time * 10;
    // An encoder's lead that a file says is to be left out begins before 0: that is no time of its own.
    if (f->start < 0 && f->start > -SECOND / 5) f->start = 0;
    f->duration = c->duration == AV_NOPTS_VALUE || c->duration < 0 ? 0 : c->duration * 10;
    for (unsigned i = 0; i < c->nb_streams; i++) {
        AVStream *s = c->streams[i];
        Track t;
        t.is = new_parameters();
        the.avcodec_parameters_copy(t.is.get(), s->codecpar);
        if (auto *p = t.is.get(); p->codec_id == AV_CODEC_ID_RAWVIDEO && p->format == AV_PIX_FMT_NONE) {
            // As a BITMAPINFOHEADER has it: RGB without a code of its own.
            uint32_t code = p->codec_tag;
            int bits = p->bits_per_coded_sample;
            p->format = code == MKTAG('Y', 'U', 'Y', '2') ? AV_PIX_FMT_YUYV422 : code == MKTAG('U', 'Y', 'V', 'Y') ? AV_PIX_FMT_UYVY422 : code == MKTAG('N', 'V', '1', '2') ? AV_PIX_FMT_NV12
                : code == MKTAG('I', '4', '2', '0') || code == MKTAG('I', 'Y', 'U', 'V') ? AV_PIX_FMT_YUV420P : bits == 32 ? AV_PIX_FMT_BGR0 : bits == 16 ? AV_PIX_FMT_RGB555LE : bits == 24 ? AV_PIX_FMT_BGR24 : AV_PIX_FMT_NONE;
        }
        t.rate = s->avg_frame_rate.num ? s->avg_frame_rate : s->r_frame_rate;
        t.duration = s->duration == AV_NOPTS_VALUE ? f->duration : the.av_rescale_q(s->duration, s->time_base, UNITS);
        auto kind = s->codecpar->codec_type;
        t.wanted = (kind == AVMEDIA_TYPE_VIDEO && !(s->disposition & AV_DISPOSITION_ATTACHED_PIC)) || kind == AVMEDIA_TYPE_AUDIO;
        if (!t.wanted) t.is->codec_type = AVMEDIA_TYPE_DATA;
        if (auto *side = s->codecpar->coded_side_data)
            for (int k = 0; k < s->codecpar->nb_coded_side_data; k++)
                if (side[k].type == AV_PKT_DATA_DISPLAYMATRIX && side[k].size >= 36) {
                    auto *m = reinterpret_cast<const int32_t *>(side[k].data);
                    t.rotation = m[1] > 0 && !m[0] ? 90 : m[1] < 0 && !m[0] ? 270 : m[0] < 0 ? 180 : 0;
                }
        s->discard = t.wanted ? AVDISCARD_DEFAULT : AVDISCARD_ALL;
        // Windows' own form of H.264 and HEVC has start codes and not lengths, and the parameters in a form with them too.
        std::shared_ptr<AVBSFContext> filter;
        auto id = s->codecpar->codec_id;
        if ((id == AV_CODEC_ID_H264 || id == AV_CODEC_ID_HEVC) && s->codecpar->extradata_size > 6 && s->codecpar->extradata[0] == 1) {
            AVBSFContext *b = nullptr;
            if (the.av_bsf_alloc(the.av_bsf_get_by_name(id == AV_CODEC_ID_H264 ? "h264_mp4toannexb" : "hevc_mp4toannexb"), &b) >= 0) {
                the.avcodec_parameters_copy(b->par_in, s->codecpar);
                b->time_base_in = UNITS;
                if (the.av_bsf_init(b) >= 0) { extra(t.is.get(), b->par_out->extradata, static_cast<size_t>(b->par_out->extradata_size)); filter = { b, [](AVBSFContext *b) { the.av_bsf_free(&b); } }; }
                else the.av_bsf_free(&b);
            }
        }
        f->filters.push_back(filter);
        f->tracks.push_back(std::move(t));
        f->kept.emplace_back();
    }
    return f;
}
File::~File() {
    filters.clear();
    if (context) the.avformat_close_input(&context);
    if (io) { the.av_free(io->buffer); the.avio_context_free(&io); }
}
// Reads one packet more, into its track's list.
bool File::more() {
    while (!ended) {
        Packet p = new_packet();
        if (the.av_read_frame(context, p.get()) < 0) { ended = true; break; }
        auto i = static_cast<size_t>(p->stream_index);
        if (i >= tracks.size() || !tracks[i].wanted || !p->size) continue;
        AVRational base = context->streams[i]->time_base;
        auto convert = [&](int64_t t) { return t == AV_NOPTS_VALUE ? t : the.av_rescale_q(t, base, UNITS) - start; };
        p->pts = convert(p->pts);
        p->dts = convert(p->dts);
        p->duration = the.av_rescale_q(p->duration, base, UNITS);
        p->time_base = UNITS;
        if (auto &filter = filters[i]) {
            if (the.av_bsf_send_packet(filter.get(), p.get()) < 0) continue;
            Packet out = new_packet();
            if (the.av_bsf_receive_packet(filter.get(), out.get()) < 0) continue;
            p = out;
        }
        kept[i].push_back(p);
        return true;
    }
    return false;
}
Packet File::read(int &track) {
    std::lock_guard hold(lock);
    for (;;) {
        int best = -1;
        // In the order of their times, however far apart the file has the tracks: but not all of it is read for that.
        if (track < 0) for (size_t read = 0; read < 1000; read++) {
            bool every = true;
            for (size_t i = 0; i < kept.size(); i++) if (tracks[i].wanted && kept[i].empty()) every = false;
            if (every || !more()) break;
        }
        if (track >= 0) { if (static_cast<size_t>(track) < kept.size() && !kept[static_cast<size_t>(track)].empty()) best = track; }
        else for (size_t i = 0; i < kept.size(); i++) if (!kept[i].empty() && (best < 0 || time_of(kept[i][0].get()) < time_of(kept[static_cast<size_t>(best)][0].get()))) best = static_cast<int>(i);
        if (best >= 0) {
            auto &list = kept[static_cast<size_t>(best)];
            Packet p = list.front();
            list.erase(list.begin());
            track = best;
            return p;
        }
        if (track >= 0 && (static_cast<size_t>(track) >= tracks.size() || !tracks[static_cast<size_t>(track)].wanted)) return nullptr;
        if (!more()) return nullptr;
    }
}
bool File::seek(Time to) {
    std::lock_guard hold(lock);
    for (auto &k : kept) k.clear();
    for (auto &f : filters) if (f) the.av_bsf_flush(f.get());
    ended = false;
    // The video's key frames are what matters, if there is video.
    int by = -1;
    for (size_t i = 0; i < tracks.size() && by < 0; i++) if (tracks[i].wanted && tracks[i].is->codec_type == AVMEDIA_TYPE_VIDEO) by = static_cast<int>(i);
    int64_t t = the.av_rescale_q(to + start, UNITS, by < 0 ? AVRational{ 1, AV_TIME_BASE } : context->streams[by]->time_base);
    if (the.avformat_seek_file(context, by, INT64_MIN, t, t, 0) >= 0) return true;
    return the.avformat_seek_file(context, by, INT64_MIN, t, INT64_MAX, 0) >= 0;
}
void File::want(int track, bool wanted) {
    std::lock_guard hold(lock);
    auto i = static_cast<size_t>(track);
    if (i >= tracks.size() || tracks[i].is->codec_type == AVMEDIA_TYPE_DATA) return;
    tracks[i].wanted = wanted;
    context->streams[i]->discard = wanted ? AVDISCARD_DEFAULT : AVDISCARD_ALL;
    if (!wanted) kept[i].clear();
}

// Decoders.

static const AVCodec *codec_of(AVCodecID id) {
    // dav1d before FFmpeg's own, which only drives hardware.
    if (id == AV_CODEC_ID_AV1) if (auto *c = the.avcodec_find_decoder_by_name("libdav1d")) return c;
    return the.avcodec_find_decoder(id);
}
bool can_decode(AVCodecID id) { return ff::open() && id != AV_CODEC_ID_NONE && (id == AV_CODEC_ID_RAWVIDEO || codec_of(id)); }
AVPixelFormat Decoder::choose(AVCodecContext *context, const AVPixelFormat *of) {
    if (context->hw_device_ctx) for (auto *f = of; *f != AV_PIX_FMT_NONE; f++) if (*f == AV_PIX_FMT_VIDEOTOOLBOX) return *f;
    for (auto *f = of; *f != AV_PIX_FMT_NONE; f++) if (!(the.av_pix_fmt_desc_get(*f)->flags & AV_PIX_FMT_FLAG_HWACCEL)) return *f;
    return AV_PIX_FMT_NONE;
}
std::unique_ptr<Decoder> Decoder::make(const AVCodecParameters *of, bool prompt) {
    if (!ff::open()) return nullptr;
    auto d = std::make_unique<Decoder>();
    d->is = new_parameters();
    the.avcodec_parameters_copy(d->is.get(), of);
    d->prompt = prompt;
    d->plain = of->codec_id == AV_CODEC_ID_RAWVIDEO;
    return d->plain || d->open() ? std::move(d) : nullptr;
}
bool Decoder::open() {
    const AVCodec *codec = codec_of(is->codec_id);
    if (!codec) return false;
    AVCodecContext *c = context = the.avcodec_alloc_context3(codec);
    if (the.avcodec_parameters_to_context(c, is.get()) < 0) return false;
    c->pkt_timebase = UNITS;
    bool hardware = is->codec_id == AV_CODEC_ID_H264 || is->codec_id == AV_CODEC_ID_HEVC;
    char set[8];
    if (host->setting("hardware", set, sizeof set) > 1 && !strcmp(set, "no")) hardware = false;
    if (hardware && the.av_hwdevice_ctx_create(&device, AV_HWDEVICE_TYPE_VIDEOTOOLBOX, nullptr, nullptr, 0) >= 0) {
        c->hw_device_ctx = the.av_buffer_ref(device);
        c->thread_count = 1;
    } else if (c->codec_type == AVMEDIA_TYPE_VIDEO) { c->thread_count = 4; c->thread_type = prompt ? FF_THREAD_SLICE : FF_THREAD_FRAME | FF_THREAD_SLICE; }
    if (c->codec_type == AVMEDIA_TYPE_VIDEO) c->get_format = choose;
    // Without a file that says how far pictures are out of order, the stream's level does, or the first ones would be lost.
    if (prompt && is->codec_id == AV_CODEC_ID_H264) c->strict_std_compliance = FF_COMPLIANCE_STRICT;
    return the.avcodec_open2(c, codec, nullptr) >= 0;
}
void Decoder::close() { if (context) the.avcodec_free_context(&context); if (device) the.av_buffer_unref(&device); }
Decoder::~Decoder() { close(); }
// Pictures as they are in a file: RGB with lines of whole 32 bits, and the last one first if the file's description says so.
static Frame plain_frame(const AVCodecParameters *is, const AVPacket *p) {
    auto format = static_cast<AVPixelFormat>(is->format);
    const AVPixFmtDescriptor *d = the.av_pix_fmt_desc_get(format);
    if (!d || is->width <= 0 || is->height <= 0) return nullptr;
    int bytes = d->comp[0].step, stride = d->flags & AV_PIX_FMT_FLAG_RGB ? (is->width * bytes + 3) & ~3 : ((is->width + 1) & ~1) * (format == AV_PIX_FMT_YUYV422 || format == AV_PIX_FMT_UYVY422 || format == AV_PIX_FMT_P010LE ? 2 : 1);
    Picture from = { format, false, is->width, is->height, stride };
    if (static_cast<size_t>(p->size) < from.size()) return nullptr;
    bool upside_down = is->extradata_size >= 8 && !memcmp(is->extradata, "BottomUp", 8);
    Frame given = frame_of(from, p->data, upside_down ? -stride : stride), f = new_frame();
    f->format = format;
    f->width = is->width;
    f->height = is->height;
    if (the.av_frame_get_buffer(f.get(), 0) < 0) return nullptr;
    int lines = 1 << d->log2_chroma_h;
    for (int i = 0; i < 4 && f->data[i]; i++) {
        int high = i ? (is->height + lines - 1) / lines : is->height;
        size_t n = static_cast<size_t>(std::min(std::abs(given->linesize[i]), f->linesize[i]));
        for (int y = 0; y < high; y++) memcpy(f->data[i] + static_cast<ptrdiff_t>(y) * f->linesize[i], given->data[i] + static_cast<ptrdiff_t>(y) * given->linesize[i], n);
    }
    f->pts = time_of(p) == NO_TIME ? 0 : time_of(p);
    f->duration = p->duration;
    return f;
}
bool Decoder::send(const AVPacket *p) {
    if (plain) { if (p) if (auto f = plain_frame(is.get(), p)) ready.push_back(f); return true; }
    if (!p) drained = true;
    return context && the.avcodec_send_packet(context, p) >= 0;
}
Frame Decoder::receive() {
    if (plain) { if (ready.empty()) return nullptr; Frame f = ready.front(); ready.erase(ready.begin()); return f; }
    Frame f = new_frame();
    if (!context || the.avcodec_receive_frame(context, f.get()) < 0) return nullptr;
    if (f->format == AV_PIX_FMT_VIDEOTOOLBOX) {
        Frame here = new_frame();
        if (the.av_hwframe_transfer_data(here.get(), f.get(), 0) < 0) return nullptr;
        the.av_frame_copy_props(here.get(), f.get());
        f = here;
    }
    if (f->best_effort_timestamp != AV_NOPTS_VALUE) f->pts = f->best_effort_timestamp;
    if (f->sample_rate) f->duration = the.av_rescale(f->nb_samples, SECOND, f->sample_rate);
    if (f->pts == AV_NOPTS_VALUE) f->pts = next == NO_TIME ? 0 : next;
    next = f->pts + f->duration;
    return f;
}
void Decoder::flush() {
    ready.clear();
    next = NO_TIME;
    if (plain) return;
    // Not every decoder goes on after its end: AudioToolbox's stays silent.
    if (drained) { close(); open(); } else if (context) the.avcodec_flush_buffers(context);
    drained = false;
}

// Pictures.

size_t Picture::size() const {
    auto s = static_cast<size_t>(stride), h = static_cast<size_t>(height);
    switch (format) {
        case AV_PIX_FMT_NV12: case AV_PIX_FMT_P010LE: return s * h + s * ((h + 1) / 2);
        case AV_PIX_FMT_YUV420P: return s * h + 2 * ((s + 1) / 2 * ((h + 1) / 2));
        default: return s * h;
    }
}
void Picture::planes(uint8_t *at, int s, uint8_t *to[4], int strides[4]) const {
    memset(to, 0, 4 * sizeof *to);
    memset(strides, 0, 4 * sizeof *strides);
    to[0] = s < 0 ? at + static_cast<ptrdiff_t>(-s) * (height - 1) : at;
    strides[0] = s;
    if (format == AV_PIX_FMT_NV12 || format == AV_PIX_FMT_P010LE) { to[1] = at + static_cast<ptrdiff_t>(s) * height; strides[1] = s; }
    if (format == AV_PIX_FMT_YUV420P) {
        int c = (s + 1) / 2;
        to[1] = at + static_cast<ptrdiff_t>(s) * height;
        to[2] = to[1] + static_cast<ptrdiff_t>(c) * ((height + 1) / 2);
        strides[1] = strides[2] = c;
        if (swapped) std::swap(to[1], to[2]);
    }
}
Frame frame_of(const Picture &is, uint8_t *at, int stride) {
    Frame f = new_frame();
    f->format = is.format;
    f->width = is.width;
    f->height = is.height;
    is.planes(at, stride, f->data, f->linesize);
    return f;
}
Scaler::~Scaler() { if (context) the.sws_freeContext(context); }
bool Scaler::convert(const AVFrame *f, const Picture &to, uint8_t *at, int stride, const Part *part) {
    uint8_t *out[4];
    int strides[4];
    to.planes(at, stride, out, strides);
    Part all = { 0, 0, f->width, f->height };
    if (part) all = { part->x & ~1, part->y & ~1, part->width, part->height };
    all.width = std::min(all.width, f->width - all.x);
    all.height = std::min(all.height, f->height - all.y);
    if (all.width <= 0 || all.height <= 0 || to.width <= 0 || to.height <= 0) return false;
    const uint8_t *from[4];
    auto format = static_cast<AVPixelFormat>(f->format);
    const AVPixFmtDescriptor *d = the.av_pix_fmt_desc_get(format);
    if (!d) return false;
    for (int i = 0; i < 4; i++) {
        from[i] = f->data[i];
        if (!from[i] || (!all.x && !all.y)) continue;
        int step = 0;
        for (int k = 0; k < d->nb_components; k++) if (d->comp[k].plane == i) step = std::max(step, d->comp[k].step);
        bool chroma = i == 1 || i == 2;
        from[i] += static_cast<ptrdiff_t>(all.y >> (chroma ? d->log2_chroma_h : 0)) * f->linesize[i] + (all.x >> (chroma ? d->log2_chroma_w : 0)) * step;
    }
    bool same = format == to.format && all.width == to.width && all.height == to.height;
    if (same && (format == AV_PIX_FMT_NV12 || format == AV_PIX_FMT_P010LE || format == AV_PIX_FMT_YUV420P || !from[1])) {
        for (int i = 0; i < 4 && out[i] && from[i]; i++) {
            int lines = i ? (to.height + 1) / 2 : to.height, bytes = std::min(std::abs(strides[i]), std::abs(f->linesize[i]));
            for (int y = 0; y < lines; y++) memcpy(out[i] + static_cast<ptrdiff_t>(y) * strides[i], from[i] + static_cast<ptrdiff_t>(y) * f->linesize[i], static_cast<size_t>(bytes));
        }
        return true;
    }
    context = the.sws_getCachedContext(context, all.width, all.height, format, to.width, to.height, to.format, all.width == to.width && all.height == to.height ? SWS_POINT | SWS_ACCURATE_RND : SWS_BILINEAR | SWS_ACCURATE_RND, nullptr, nullptr, nullptr);
    if (!context) return false;
    // What isn't said is as usual: BT.601 for small pictures, BT.709 for large ones, and video's range.
    int space = f->colorspace == AVCOL_SPC_UNSPECIFIED || f->colorspace == AVCOL_SPC_RGB ? (f->height > 576 ? SWS_CS_ITU709 : SWS_CS_ITU601) : f->colorspace;
    const int *table = the.sws_getCoefficients(space);
    int full = f->color_range == AVCOL_RANGE_JPEG || format == AV_PIX_FMT_YUVJ420P || format == AV_PIX_FMT_YUVJ422P || format == AV_PIX_FMT_YUVJ444P;
    the.sws_setColorspaceDetails(context, table, full, table, 0, 0, 1 << 16, 1 << 16);
    return the.sws_scale(context, from, f->linesize, 0, all.height, out, strides) > 0;
}

// Sound.

AVSampleFormat sample_format(audio::Sample s) {
    switch (s) {
        case audio::Sample::u8: return AV_SAMPLE_FMT_U8;
        case audio::Sample::s16: return AV_SAMPLE_FMT_S16;
        case audio::Sample::s24: case audio::Sample::s32: return AV_SAMPLE_FMT_S32;
        case audio::Sample::f32: return AV_SAMPLE_FMT_FLT;
        case audio::Sample::f64: return AV_SAMPLE_FMT_DBL;
        default: return AV_SAMPLE_FMT_NONE;
    }
}
audio::Format format_of(const AVFrame *f) {
    audio::Format o;
    o.channels = static_cast<uint32_t>(f->ch_layout.nb_channels);
    o.rate = static_cast<uint32_t>(f->sample_rate);
    o.mask = f->ch_layout.order == AV_CHANNEL_ORDER_NATIVE ? static_cast<uint32_t>(f->ch_layout.u.mask) : 0;
    o.sample = audio::Sample::f32;
    return o;
}
static void layout_of(const audio::Format &f, AVChannelLayout &l) {
    l = {};
    if (!f.mask || __builtin_popcount(f.mask) != static_cast<int>(f.channels) || the.av_channel_layout_from_mask(&l, f.mask) < 0) the.av_channel_layout_default(&l, static_cast<int>(f.channels));
}
Frame sound_frame(const audio::Format &is, const void *samples, size_t frames) {
    Frame f = new_frame();
    f->format = sample_format(is.sample);
    f->sample_rate = static_cast<int>(is.rate);
    f->nb_samples = static_cast<int>(frames);
    layout_of(is, f->ch_layout);
    if (!frames || the.av_frame_get_buffer(f.get(), 0) < 0) return f;
    size_t n = frames * is.channels;
    if (is.sample == audio::Sample::s24) {
        auto *from = static_cast<const uint8_t *>(samples);
        auto *to = reinterpret_cast<uint32_t *>(f->data[0]);
        for (size_t i = 0; i < n; i++) to[i] = static_cast<uint32_t>(from[3 * i]) << 8 | static_cast<uint32_t>(from[3 * i + 1]) << 16 | static_cast<uint32_t>(from[3 * i + 2]) << 24;
    } else memcpy(f->data[0], samples, n * is.bytes());
    return f;
}
Resampler::~Resampler() { reset(); }
void Resampler::reset() { if (context) the.swr_free(&context); context = nullptr; }
bool Resampler::convert(const AVFrame *f, std::vector<uint8_t> &out) {
    if (f && context && (f->sample_rate != from_rate || f->format != from_format || f->ch_layout.nb_channels != from_channels)) {
        if (!convert(nullptr, out)) return false;
        reset();
    }
    if (!context) {
        if (!f) return true;
        AVChannelLayout l, given = {};
        layout_of(to, l);
        if (f->ch_layout.order == AV_CHANNEL_ORDER_NATIVE) the.av_channel_layout_copy(&given, &f->ch_layout); else the.av_channel_layout_default(&given, f->ch_layout.nb_channels);
        int r = the.swr_alloc_set_opts2(&context, &l, sample_format(to.sample), static_cast<int>(lround(to.rate / speed)), &given, static_cast<AVSampleFormat>(f->format), f->sample_rate, 0, nullptr);
        the.av_channel_layout_uninit(&given);
        the.av_channel_layout_uninit(&l);
        if (r < 0 || the.swr_init(context) < 0) { reset(); return false; }
        from_rate = f->sample_rate;
        from_format = f->format;
        from_channels = f->ch_layout.nb_channels;
    }
    int rate = static_cast<int>(lround(to.rate / speed));
    int64_t room = the.swr_get_delay(context, rate) + (f ? the.av_rescale_rnd(f->nb_samples, rate, from_rate, AV_ROUND_UP) : 0) + 32;
    size_t had = out.size();
    bool packed = to.sample == audio::Sample::s24;
    size_t each = (packed ? 4 : to.bytes()) * to.channels;
    std::vector<uint8_t> wide;
    if (packed) wide.resize(static_cast<size_t>(room) * each); else out.resize(had + static_cast<size_t>(room) * each);
    uint8_t *at = packed ? wide.data() : out.data() + had;
    int n = the.swr_convert(context, &at, static_cast<int>(room), f ? const_cast<const uint8_t **>(f->extended_data) : nullptr, f ? f->nb_samples : 0);
    if (n < 0) n = 0;
    if (packed) {
        size_t count = static_cast<size_t>(n) * to.channels;
        out.resize(had + 3 * count);
        for (size_t i = 0; i < count; i++) memcpy(out.data() + had + 3 * i, wide.data() + 4 * i + 1, 3);
    } else out.resize(had + static_cast<size_t>(n) * each);
    return true;
}

} // namespace media
