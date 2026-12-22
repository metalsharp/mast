// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// gst make FOLDER: writes theora.ogv there, and checks a tone from audiotestsrc through appsink.
// gst FILE...: decodes each with decodebin into appsinks. No sound is played and no window opened.
#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int bad;

static gboolean run(GstElement *pipe, const char *name) { // until the end
  gst_element_set_state(pipe, GST_STATE_PLAYING);
  GstBus *bus = gst_element_get_bus(pipe);
  GstMessage *m = gst_bus_timed_pop_filtered(bus, 30 * GST_SECOND, GST_MESSAGE_EOS | GST_MESSAGE_ERROR);
  gboolean ok = m && GST_MESSAGE_TYPE(m) == GST_MESSAGE_EOS;
  if (!ok) {
    GError *e = NULL; if (m) gst_message_parse_error(m, &e, NULL);
    printf("  FAILED: %s: %s\n", name, e ? e->message : "no end in 30 seconds"); bad = 1; g_clear_error(&e);
  }
  if (m) gst_message_unref(m);
  gst_object_unref(bus);
  return ok;
}

struct sink { long buffers; double square, count; int video; };
static GstFlowReturn sample(GstAppSink *a, gpointer p) {
  struct sink *s = p; GstSample *x = gst_app_sink_pull_sample(a); GstMapInfo m;
  if (!x) return GST_FLOW_EOS;
  if (gst_buffer_map(gst_sample_get_buffer(x), &m, GST_MAP_READ)) {
    s->buffers++;
    if (s->video) for (gsize i = 0; i < m.size; i++) { if ((i & 3) != 3) s->square += (double)m.data[i] * m.data[i], s->count++; }
    else for (gsize i = 0; i < m.size / 4; i++) { float f = ((float *)m.data)[i]; s->square += f * f, s->count++; }
    gst_buffer_unmap(gst_sample_get_buffer(x), &m);
  }
  gst_sample_unref(x);
  return GST_FLOW_OK;
}
static struct sink sinks[8]; static int used;
static void sink_on(GstElement *bin, struct sink *s) {
  GstElement *a = gst_bin_get_by_name(GST_BIN(bin), "a");
  GstAppSinkCallbacks c = {.new_sample = sample};
  g_object_set(a, "sync", FALSE, NULL);
  gst_app_sink_set_callbacks(GST_APP_SINK(a), &c, s, NULL);
  gst_object_unref(a);
}
static void pad(GstElement *d, GstPad *p, gpointer pipe) {
  GstCaps *c = gst_pad_get_current_caps(p); const char *kind = gst_structure_get_name(gst_caps_get_structure(c, 0));
  struct sink *s = &sinks[used++ & 7]; s->video = g_str_has_prefix(kind, "video/");
  GError *e = NULL;
  GstElement *bin = gst_parse_bin_from_description(s->video ? "queue ! videoconvert ! video/x-raw,format=BGRA ! appsink name=a"
    : "queue ! audioconvert ! audioresample ! audio/x-raw,format=F32LE,rate=48000 ! appsink name=a", TRUE, &e);
  if (!bin) { printf("  FAILED: %s\n", e->message); bad = 1; return; }
  sink_on(bin, s);
  gst_bin_add(pipe, bin); gst_element_sync_state_with_parent(bin);
  GstPad *to = gst_element_get_static_pad(bin, "sink"); if (gst_pad_link(p, to) != GST_PAD_LINK_OK) printf("  FAILED: no link for %s\n", kind), bad = 1;
  gst_object_unref(to); gst_caps_unref(c);
}
static void added(GstBin *b, GstBin *in, GstElement *e, gpointer names) {
  GstElementFactory *f = gst_element_get_factory(e);
  if (f && gst_element_factory_list_is_type(f, GST_ELEMENT_FACTORY_TYPE_DECODER | GST_ELEMENT_FACTORY_TYPE_DEMUXER) && !GST_IS_BIN(e)) g_string_append_printf(names, " %s", GST_OBJECT_NAME(f));
}

static void quiet(const gchar *d, GLogLevelFlags l, const gchar *m, gpointer p) {}

int main(int argc, char **argv) {
  gst_init(NULL, NULL);
  g_log_set_handler("GStreamer-GL", G_LOG_LEVEL_WARNING, quiet, NULL); // that there is no NSApplication here
  if (argc > 2 && !strcmp(argv[1], "make")) {
    char *v = gst_version_string(); printf("  %s\n ", v); g_free(v);
    GList *all = gst_registry_get_plugin_list(gst_registry_get()); int n = 0;
    for (GList *l = all; l; l = l->next, n++) printf(" %s", gst_plugin_get_name(l->data));
    printf("\n"); gst_plugin_list_free(all);
    if (n < 20) bad = 1, printf("  FAILED: the plugins weren't found\n");
    struct sink s = {0}; GError *e = NULL;
    GstElement *p = gst_parse_launch("audiotestsrc num-buffers=20 volume=0.5 ! audioconvert ! audioresample ! volume volume=0.5 ! audio/x-raw,format=F32LE,rate=22050,channels=2 ! appsink name=a", &e);
    if (!p) { printf("  FAILED: %s\n", e->message); return 1; }
    sink_on(p, &s); run(p, "audiotestsrc"); gst_element_set_state(p, GST_STATE_NULL);
    double level = sqrt(s.square / s.count); printf("  audiotestsrc: %ld buffers, level %.3f\n", s.buffers, level);
    if (fabs(level - 0.25 / sqrt(2)) > 0.01) bad = 1, printf("  FAILED: the level should be 0.177\n");
    char *text = g_strdup_printf("videotestsrc num-buffers=25 ! video/x-raw,width=160,height=120,framerate=25/1 ! videoconvert ! theoraenc ! queue ! oggmux name=m ! filesink location=\"%s/theora.ogv\" "
      "audiotestsrc num-buffers=43 ! audio/x-raw,rate=44100 ! audioconvert ! vorbisenc ! queue ! m.", argv[2]);
    if (!(p = gst_parse_launch(text, &e))) { printf("  FAILED: %s\n", e->message); return 1; }
    run(p, "theora.ogv"); gst_element_set_state(p, GST_STATE_NULL);
    return bad;
  }
  for (int i = 1; i < argc; i++) {
    memset(sinks, 0, sizeof sinks); used = 0;
    GString *names = g_string_new(NULL); char *base = g_path_get_basename(argv[i]);
    GstElement *p = gst_pipeline_new(NULL), *src = gst_element_factory_make("filesrc", NULL), *d = gst_element_factory_make("decodebin", NULL);
    g_object_set(src, "location", argv[i], NULL); gst_bin_add_many(GST_BIN(p), src, d, NULL); gst_element_link(src, d);
    g_signal_connect(d, "pad-added", G_CALLBACK(pad), p); g_signal_connect(p, "deep-element-added", G_CALLBACK(added), names);
    if (run(p, base)) {
      printf("  %-14s", base);
      for (int j = 0; j < used; j++) {
        double level = sinks[j].count ? sqrt(sinks[j].square / sinks[j].count) : 0;
        printf(" %ld %s of level %.3g,", sinks[j].buffers, sinks[j].video ? "pictures" : "buffers", level);
        if (sinks[j].buffers < 1 || level < 0.001) bad = 1, printf(" FAILED,");
      }
      printf(" by%s\n", names->str);
      if (!used) bad = 1, printf("  FAILED: no streams\n");
    }
    gst_element_set_state(p, GST_STATE_NULL); gst_object_unref(p); g_free(base); g_string_free(names, TRUE);
  }
  return bad;
}
