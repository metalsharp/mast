// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the bridge has of media without any of Windows' interfaces: files and streams, their packets, decoders, and what
// turns pictures and sounds into another form. By FFmpeg's public API, whose libraries are in Libraries/Bundled and are
// opened when a program first needs them. H.264 and HEVC are decoded by VideoToolbox where it can.
//
// All times are in units of 100 ns, from the beginning of the file.
#pragma once
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavcodec/bsf.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/hwcontext.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixdesc.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "../audio/engine.hpp"

namespace ff {
#define FF_FUNCTIONS(X) \
    X(avutil, av_log_set_level) X(avutil, av_malloc) X(avutil, av_mallocz) X(avutil, av_free) X(avutil, av_frame_alloc) X(avutil, av_frame_free) X(avutil, av_frame_copy_props) \
    X(avutil, av_frame_get_buffer) X(avutil, av_hwdevice_ctx_create) X(avutil, av_hwframe_transfer_data) X(avutil, av_rescale_q) X(avutil, av_rescale) X(avutil, av_rescale_rnd) X(avutil, av_buffer_ref) X(avutil, av_buffer_unref) \
    X(avutil, av_channel_layout_from_mask) X(avutil, av_channel_layout_default) X(avutil, av_channel_layout_copy) X(avutil, av_channel_layout_uninit) X(avutil, av_pix_fmt_desc_get) X(avutil, av_get_bytes_per_sample) \
    X(avcodec, avcodec_find_decoder) X(avcodec, avcodec_find_decoder_by_name) X(avcodec, avcodec_alloc_context3) X(avcodec, avcodec_free_context) X(avcodec, avcodec_parameters_alloc) \
    X(avcodec, avcodec_parameters_copy) X(avcodec, avcodec_parameters_free) X(avcodec, avcodec_parameters_to_context) X(avcodec, avcodec_parameters_from_context) X(avcodec, avcodec_open2) X(avcodec, avcodec_send_packet) \
    X(avcodec, avcodec_receive_frame) X(avcodec, avcodec_flush_buffers) X(avcodec, av_packet_alloc) X(avcodec, av_packet_free) X(avcodec, av_new_packet) \
    X(avcodec, av_bsf_get_by_name) X(avcodec, av_bsf_alloc) X(avcodec, av_bsf_init) X(avcodec, av_bsf_send_packet) X(avcodec, av_bsf_receive_packet) X(avcodec, av_bsf_free) X(avcodec, av_bsf_flush) \
    X(avcodec, av_parser_init) X(avcodec, av_parser_parse2) X(avcodec, av_parser_close) \
    X(avformat, avformat_alloc_context) X(avformat, avformat_open_input) X(avformat, avformat_close_input) X(avformat, avformat_find_stream_info) X(avformat, av_read_frame) X(avformat, avformat_seek_file) \
    X(avformat, avio_alloc_context) X(avformat, avio_context_free) \
    X(swscale, sws_getCachedContext) X(swscale, sws_scale) X(swscale, sws_freeContext) X(swscale, sws_setColorspaceDetails) X(swscale, sws_getCoefficients) \
    X(swresample, swr_alloc_set_opts2) X(swresample, swr_init) X(swresample, swr_convert) X(swresample, swr_free) X(swresample, swr_get_delay)
struct Library {
#define X(library, name) decltype(&::name) name;
    FF_FUNCTIONS(X)
#undef X
};
extern Library the;
// Whether the libraries are there; opens them the first time.
bool open();
} // namespace ff

namespace media {

using Time = int64_t;
constexpr Time SECOND = 10000000, NO_TIME = INT64_MIN;
constexpr AVRational UNITS = { 1, 10000000 };

using Packet = std::shared_ptr<AVPacket>;       // its pts, dts and duration in units of 100 ns
using Frame = std::shared_ptr<AVFrame>;         // the same of its pts and duration
using Parameters = std::shared_ptr<AVCodecParameters>;
Packet new_packet(size_t size = 0);
Frame new_frame();
Parameters new_parameters();
void extra(AVCodecParameters *p, const void *data, size_t size);
inline Time time_of(const AVPacket *p) { return p->pts != AV_NOPTS_VALUE ? p->pts : p->dts != AV_NOPTS_VALUE ? p->dts : NO_TIME; }

// Where a file's bytes come from.
struct Bytes {
    virtual ~Bytes() = default;
    virtual int64_t size() = 0;                                 // -1 if it can't be known
    virtual int read(int64_t at, uint8_t *to, int size) = 0;    // 0 at the end, less for an error
    virtual int write(int64_t, const uint8_t *, int) { return -1; }
    virtual bool resize(int64_t) { return false; }
};
// `flags` are open's.
std::shared_ptr<Bytes> file_bytes(const std::string &mac_path, int flags = 0);

// Tracks and their packets: a file, or a source of the program's own.
class Feed {
public:
    struct Track { Parameters is; AVRational rate{}; Time duration = 0; bool wanted = true; std::string language; int rotation = 0; };
    virtual ~Feed() = default;
    std::vector<Track> tracks;
    Time duration = 0;
    std::string format;                         // FFmpeg's name of it, such as "mov,mp4,m4a,3gp,3g2,mj2"
    // The next packet of a track, or of any wanted one if `track` is -1; `track` then says of which. NULL at the end. What
    // comes before of other wanted tracks is kept for them.
    virtual Packet read(int &track) = 0;
    // Goes to the last key frame at a time or before it.
    virtual bool seek(Time to) = 0;
    // Packets of a track that isn't wanted are left out.
    virtual void want(int track, bool wanted) = 0;
};
class File final : public Feed {
public:
    // NULL for what no format is known of.
    static std::shared_ptr<File> open(std::shared_ptr<Bytes> bytes, const std::string &name);
    ~File() override;
    Packet read(int &track) override;
    bool seek(Time to) override;
    void want(int track, bool wanted) override;
    std::shared_ptr<Bytes> bytes;
private:
    AVFormatContext *context = nullptr;
    AVIOContext *io = nullptr;
    int64_t at = 0;
    Time start = 0;
    bool ended = false;
    std::mutex lock;
    std::vector<std::vector<Packet>> kept;
    std::vector<std::shared_ptr<AVBSFContext>> filters;
    bool more();
    static int read_bytes(void *file, uint8_t *to, int size);
    static int64_t seek_bytes(void *file, int64_t to, int whence);
};

// Whether there is a decoder for it: not for WMV, WMA and VC-1.
bool can_decode(AVCodecID id);
class Decoder {
public:
    // `prompt`: each picture as soon as it can be, rather than several at once on several processors.
    static std::unique_ptr<Decoder> make(const AVCodecParameters *of, bool prompt = false);
    ~Decoder();
    // Takes a packet, or with NULL says that no more come. What is decoded has to be taken before the next one.
    bool send(const AVPacket *packet);
    Frame receive();                            // NULL if it needs more
    void flush();
private:
    Parameters is;
    bool plain = false;                         // pictures that aren't compressed, which need no decoder
    bool prompt = false, drained = false;
    bool open();
    void close();
    std::vector<Frame> ready;
    AVCodecContext *context = nullptr;
    AVBufferRef *device = nullptr;
    Time next = NO_TIME;                        // where sound without times goes on
    static AVPixelFormat choose(AVCodecContext *context, const AVPixelFormat *of);
};

// How a picture lies in memory, without gaps between its planes.
struct Picture {
    AVPixelFormat format = AV_PIX_FMT_NONE;
    bool swapped = false;                       // the chroma planes are V and then U
    int width = 0, height = 0, stride = 0;
    size_t size() const;
    // Where the planes are; a negative stride has the last line first.
    void planes(uint8_t *at, int stride, uint8_t *to[4], int strides[4]) const;
};
struct Part { int x, y, width, height; };
class Scaler {
    SwsContext *context = nullptr;
public:
    ~Scaler();
    // All of the picture, or a part of it in its pixels.
    bool convert(const AVFrame *from, const Picture &to, uint8_t *at, int stride, const Part *part = nullptr);
};
// What a picture in memory is as a frame, which doesn't own it.
Frame frame_of(const Picture &is, uint8_t *at, int stride);

class Resampler {
    SwrContext *context = nullptr;
    audio::Format to;
    int from_rate = 0, from_format = -1, from_channels = 0;
    double speed = 1;
public:
    explicit Resampler(const audio::Format &to, double speed = 1) : to(to), speed(speed) {}
    ~Resampler();
    const audio::Format &format() const { return to; }
    // Adds a frame's sound to `out`; with NULL what is still inside.
    bool convert(const AVFrame *from, std::vector<uint8_t> &out);
    void reset();
};
AVSampleFormat sample_format(audio::Sample s);
audio::Format format_of(const AVFrame *f);
Frame sound_frame(const audio::Format &is, const void *samples, size_t frames);

} // namespace media
