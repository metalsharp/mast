// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// ffmpeg FILE DECODERS...: opens FILE as a program would and decodes all of it with the decoders named, one for each
// kind of stream, `-` for the one FFmpeg takes. `hardware` after them wants VideoToolbox to have made every picture.
// Without arguments: says what is built in, and fails if something is that must not be.
#include <libavcodec/avcodec.h>
#include <libavcodec/bsf.h>
#include <libavformat/avformat.h>
#include <libavutil/hwcontext.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int bad;
#define WANT(c, ...) do { if (!(c)) { bad = 1; printf("  FAILED: " __VA_ARGS__); printf("\n"); } } while (0)

static enum AVPixelFormat hardware(AVCodecContext *c, const enum AVPixelFormat *f) {
  for (; *f != AV_PIX_FMT_NONE; f++) if (*f == AV_PIX_FMT_VIDEOTOOLBOX) return *f;
  return AV_PIX_FMT_NONE;
}

static int about(void) {
  static const char *const no_decoder[] = {"vc1", "vc1image", "wmv1", "wmv2", "wmv3", "wmv3image", "wmav1", "wmav2", "wmapro", "wmalossless", "wmavoice",
    "mss1", "mss2", "mvc1", "mvc2", "xma1", "xma2", "aac", "aac_fixed", "aac_latm", "msmpeg4v1", "msmpeg4v2", "msmpeg4"};
  static const char *const no_demuxer[] = {"asf", "asf_o", "xwma", "vc1", "vc1test", "rtsp", "hls", "sdp"};
  static const char *const no_protocol[] = {"http", "https", "tcp", "udp", "tls", "rtp", "rtmp", "ftp"};
  printf("  libavcodec %u.%u.%u, %s\n", avcodec_version() >> 16, avcodec_version() >> 8 & 255, avcodec_version() & 255, avcodec_license());
  WANT(!strncmp(avcodec_license(), "LGPL version 2.1", 16), "licence");
  WANT(!strstr(avcodec_configuration(), "/Volumes") && !strstr(avcodec_configuration(), "/var"), "a path in the configuration");
  for (size_t i = 0; i < sizeof no_decoder / sizeof *no_decoder; i++) WANT(!avcodec_find_decoder_by_name(no_decoder[i]), "has decoder %s", no_decoder[i]);
  for (size_t i = 0; i < sizeof no_demuxer / sizeof *no_demuxer; i++) WANT(!av_find_input_format(no_demuxer[i]), "has demuxer %s", no_demuxer[i]);
  void *it = NULL; const char *p; const AVCodec *c;
  while ((p = avio_enum_protocols(&it, 0))) for (size_t i = 0; i < sizeof no_protocol / sizeof *no_protocol; i++) WANT(strcmp(p, no_protocol[i]), "has protocol %s", p);
  it = NULL; printf("  decoders:"); while ((c = av_codec_iterate(&it))) if (av_codec_is_decoder(c)) printf(" %s", c->name);
  it = NULL; printf("\n  encoders:"); while ((c = av_codec_iterate(&it))) if (av_codec_is_encoder(c)) printf(" %s", c->name);
  const AVInputFormat *f; it = NULL; printf("\n  demuxers:"); while ((f = av_demuxer_iterate(&it))) printf(" %s", f->name);
  printf("\n");
  return bad;
}

struct stream { AVCodecContext *c; long frames, hard; double sum, square, count; };

static void look(struct stream *s, AVFrame *f) { // converts the frame as a bridge would, and measures it
  s->frames++;
  if (s->c->codec_type == AVMEDIA_TYPE_VIDEO) {
    AVFrame *soft = f;
    if (f->format == AV_PIX_FMT_VIDEOTOOLBOX) { s->hard++; soft = av_frame_alloc(); WANT(av_hwframe_transfer_data(soft, f, 0) >= 0, "no pixels from VideoToolbox"); }
    uint8_t *to[4]; int line[4];
    int size = av_image_alloc(to, line, f->width, f->height, AV_PIX_FMT_BGRA, 16);
    struct SwsContext *w = sws_getContext(f->width, f->height, soft->format, f->width, f->height, AV_PIX_FMT_BGRA, SWS_BILINEAR, NULL, NULL, NULL);
    WANT(w && sws_scale(w, (const uint8_t *const *)soft->data, soft->linesize, 0, f->height, to, line) == f->height, "swscale");
    for (int i = 0; i < size; i++) if ((i & 3) != 3) s->sum += to[0][i], s->square += (double)to[0][i] * to[0][i], s->count++;
    sws_freeContext(w); av_freep(&to[0]);
    if (soft != f) av_frame_free(&soft);
  } else {
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
    SwrContext *r = NULL;
    WANT(swr_alloc_set_opts2(&r, &stereo, AV_SAMPLE_FMT_FLT, 48000, &f->ch_layout, f->format, f->sample_rate, 0, NULL) >= 0 && swr_init(r) >= 0, "swresample");
    static float out[2 * 400000]; uint8_t *to = (uint8_t *)out;
    int n = swr_convert(r, &to, 400000, (const uint8_t *const *)f->extended_data, f->nb_samples);
    for (int i = 0; i < 2 * n; i++) s->sum += out[i], s->square += out[i] * out[i], s->count++;
    swr_free(&r);
  }
}

int main(int argc, char **argv) {
  if (argc < 2) return about();
  av_log_set_level(AV_LOG_ERROR);
  int want_hard = 0;
  if (!strcmp(argv[argc - 1], "hardware")) want_hard = 1, argc--;
  AVFormatContext *in = NULL;
  if (avformat_open_input(&in, argv[1], NULL, NULL) < 0 || avformat_find_stream_info(in, NULL) < 0) { printf("  FAILED: can't open %s\n", argv[1]); return 1; }
  struct stream s[8] = {{0}};
  for (unsigned i = 0; i < in->nb_streams && i < 8; i++) {
    AVCodecParameters *p = in->streams[i]->codecpar;
    const AVCodec *d = NULL;
    for (int a = 2; a < argc && !d; a++) { const AVCodec *n = avcodec_find_decoder_by_name(argv[a]); if (n && n->id == p->codec_id) d = n; }
    if (!d && argc > 2 && strcmp(argv[2], "-")) { WANT(0, "%s: no decoder of those named", avcodec_get_name(p->codec_id)); continue; }
    if (!d) d = avcodec_find_decoder(p->codec_id);
    if (!d) { WANT(0, "no decoder for %s", avcodec_get_name(p->codec_id)); continue; }
    s[i].c = avcodec_alloc_context3(d);
    avcodec_parameters_to_context(s[i].c, p);
    s[i].c->thread_count = 2;
    if (want_hard && p->codec_type == AVMEDIA_TYPE_VIDEO) {
      WANT(av_hwdevice_ctx_create(&s[i].c->hw_device_ctx, AV_HWDEVICE_TYPE_VIDEOTOOLBOX, NULL, NULL, 0) >= 0, "no VideoToolbox");
      s[i].c->get_format = hardware;
    }
    if (avcodec_open2(s[i].c, d, NULL) < 0) { WANT(0, "can't open %s", d->name); avcodec_free_context(&s[i].c); }
  }
  AVPacket *p = av_packet_alloc(); AVFrame *f = av_frame_alloc();
  for (int more = 1; more;) {
    more = av_read_frame(in, p) >= 0;
    for (unsigned i = 0; i < in->nb_streams && i < 8; i++) {
      if (!s[i].c || (more && p->stream_index != (int)i)) continue;
      int r = avcodec_send_packet(s[i].c, more ? p : NULL);
      WANT(r >= 0, "%s: %s", s[i].c->codec->name, av_err2str(r));
      while (avcodec_receive_frame(s[i].c, f) >= 0) look(&s[i], f);
    }
    av_packet_unref(p);
  }
  for (unsigned i = 0; i < in->nb_streams && i < 8; i++) if (s[i].c) {
    double mean = s[i].count ? s[i].sum / s[i].count : 0, level = s[i].count ? sqrt(s[i].square / s[i].count) : 0;
    printf("  %-10s %-14s %4ld frames%s, level %.3g\n", in->iformat->name[0] == 'm' && strchr(in->iformat->name, ',') ? strrchr(argv[1], '.') + 1 : in->iformat->name,
      s[i].c->codec->name, s[i].frames, s[i].hard ? " by VideoToolbox" : "", level);
    WANT(s[i].frames > 1 && level > 0.001 && !isnan(mean), "nothing decoded");
    if (want_hard && s[i].c->codec_type == AVMEDIA_TYPE_VIDEO) WANT(s[i].hard == s[i].frames, "%ld of %ld frames by VideoToolbox", s[i].hard, s[i].frames);
    avcodec_free_context(&s[i].c);
  }
  avformat_close_input(&in);
  return bad;
}
