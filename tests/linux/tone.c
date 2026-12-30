// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Plays 0.3 seconds of 440 Hz with the system's own libpulse, whose way to the sound server is what is tested: once with its simple
// interface, 16 bits and two channels, and once as SDL does, with a stream that asks for data, one channel of floats.
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct spec { int format; uint32_t rate; uint8_t channels; };
struct attr { uint32_t most, target, before, least, fragment; };
static void *lib;
static void *get(const char *name) { void *f = dlsym(lib, name); if (!f) { printf("no %s\n", name); exit(1); } return f; }

static float at;
static int left = 14400, asked;
static void more(void *stream, size_t bytes, void *of) {
    int (*pa_write)(void *, const void *, size_t, void (*)(void *), int64_t, int) = get("pa_stream_write");
    static float out[48000];
    size_t n = bytes / 4 < 48000 ? bytes / 4 : 48000;
    asked++;
    if ((int)n > left) n = (size_t)left;
    for (size_t i = 0; i < n; i++) out[i] = .5f * sinf(at += 2 * (float)M_PI * 440 / 48000);
    left -= (int)n;
    if (n) pa_write(stream, out, n * 4, NULL, 0, 0);
}
static int finished;
static void done(void *stream, int ok, void *of) { finished = ok ? 1 : -1; }

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "simple")) {
        if (!(lib = dlopen("libpulse-simple.so.0", RTLD_NOW))) { puts(dlerror()); return 1; }
        void *(*make)(const char *, const char *, int, const char *, const char *, const struct spec *, const void *, const struct attr *, int *) = get("pa_simple_new");
        int (*out)(void *, const void *, size_t, int *) = get("pa_simple_write"), (*drain)(void *, int *) = get("pa_simple_drain"), e = 0;
        uint64_t (*latency)(void *, int *) = get("pa_simple_get_latency");
        void *s = make(NULL, "tone", 1, NULL, "a tone", &(struct spec){3, 44100, 2}, NULL, NULL, &e);
        if (!s) { printf("no stream: %d\n", e); return 1; }
        static int16_t all[13230 * 2];
        for (int i = 0; i < 13230; i++) all[2 * i] = (int16_t)(16000 * sin(2 * M_PI * 440 * i / 44100)), all[2 * i + 1] = 0;
        if (out(s, all, sizeof all, &e)) { printf("not written: %d\n", e); return 1; }
        uint64_t l = latency(s, &e);
        printf("latency %s\n", l > 0 && l < 1000000 ? "is right" : "is wrong");
        printf("drained %d\n", drain(s, &e));
        return 0;
    }
    if (!(lib = dlopen("libpulse.so.0", RTLD_NOW))) { puts(dlerror()); return 1; }
    void *(*loop_new)(void) = get("pa_mainloop_new"), *(*api)(void *) = get("pa_mainloop_get_api"), *(*context_new)(void *, const char *) = get("pa_context_new");
    int (*connect)(void *, const char *, int, void *) = get("pa_context_connect"), (*state)(void *) = get("pa_context_get_state"), (*turn)(void *, int, int *) = get("pa_mainloop_iterate");
    void *(*stream_new)(void *, const char *, const struct spec *, const void *) = get("pa_stream_new");
    int (*play)(void *, const char *, const struct attr *, int, const void *, void *) = get("pa_stream_connect_playback"), (*stream_state)(void *) = get("pa_stream_get_state");
    void (*on_write)(void *, void (*)(void *, size_t, void *), void *) = get("pa_stream_set_write_callback");
    void *(*drain)(void *, void (*)(void *, int, void *), void *) = get("pa_stream_drain");
    void *loop = loop_new(), *context = context_new(api(loop), "tone");
    if (connect(context, NULL, 0, NULL)) { puts("no connection"); return 1; }
    while (state(context) < 4) turn(loop, 1, NULL);
    if (state(context) != 4) { puts("refused"); return 1; }
    void *s = stream_new(context, "a tone", &(struct spec){5, 48000, 1}, NULL);
    on_write(s, more, NULL);
    // As SDL: 20 ms at a time, with the latency that this means.
    play(s, NULL, &(struct attr){~0u, 7680, ~0u, 3840, ~0u}, 0x2000, NULL, NULL);
    while (stream_state(s) < 2) turn(loop, 1, NULL);
    printf("stream %s\n", stream_state(s) == 2 ? "is ready" : "failed");
    while (left > 0) turn(loop, 1, NULL);
    drain(s, done, NULL);
    while (!finished) turn(loop, 1, NULL);
    printf("asked %s, drained %d\n", asked >= 4 ? "often" : "too seldom", finished);
    return 0;
}
