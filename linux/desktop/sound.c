// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Sound: PulseAudio's native protocol, version 13, on a socket, as programs, SDL and the plugin of ALSA speak it. Each stream is an
// output of CoreAudio's, which brings it to the device's rate and mixes them all.
#include <AudioToolbox/AudioToolbox.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <os/lock.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include "desktop.h"

enum { VERSION = 13, SINK = 0, NONE = 0xFFFFFFFF, ROOM = 8 << 20 };
enum { BAD_COMMAND = 2, BAD_VALUE = 3, NO_THING = 5, BAD_PROTOCOL = 7, NOT_SUPPORTED = 19, NO_EXTENSION = 21 };
static const char sink_name[] = "mast", sink_about[] = "Mac";

struct buffer { uint8_t *data; size_t size, room; };
struct sound_client { int fd; struct buffer in, out; bool known, gone; uint32_t index, subscribed; struct sound_client *next; };

struct stream {
    struct sound_client *client;
    uint32_t channel, index;
    int format, channels, rate, frame;
    uint8_t map[32];
    char name[128];
    float volume[32];
    uint32_t raw_volume[32];
    bool muted, corked, playing, draining, starved;
    uint32_t drain_tag, most, target, before, least, asked;
    AudioUnit unit;
    // Between the Mac's thread for sound and this one:
    os_unfair_lock lock;
    uint8_t *ring;
    int64_t written, read;          // in bytes, since the stream began
    uint64_t played;                // of these without a pause
    struct stream *next;
};
static struct sound_client *clients;
static struct stream *streams;
static pthread_mutex_t list = PTHREAD_MUTEX_INITIALIZER;
static uint32_t next_index = 1;
static FILE *into;                  // for tests: what would be heard, as pairs of floats

// == What is written in a message, each with a letter before it that says what it is ==

static void add(struct buffer *b, const void *data, size_t size) {
    if (b->size + size > b->room) b->room = (b->size + size) * 2 + 256, b->data = realloc(b->data, b->room);
    memcpy(b->data + b->size, data, size);
    b->size += size;
}
static void add8(struct buffer *b, uint32_t v) { add(b, &(uint8_t){(uint8_t)v}, 1); }
static void add32(struct buffer *b, uint32_t v) { v = htonl(v); add(b, &v, 4); }
static void add64(struct buffer *b, uint64_t v) { add32(b, (uint32_t)(v >> 32)), add32(b, (uint32_t)v); }
static void put_number(struct buffer *b, uint32_t v) { add8(b, 'L'), add32(b, v); }
static void put_text(struct buffer *b, const char *s) { if (!s) { add8(b, 'N'); return; } add8(b, 't'), add(b, s, strlen(s) + 1); }
static void put_bool(struct buffer *b, bool v) { add8(b, v ? '1' : '0'); }
static void put_time(struct buffer *b, uint64_t microseconds) { add8(b, 'U'), add64(b, microseconds); }
static void put_spec(struct buffer *b, int format, int channels, int rate) { add8(b, 'a'), add8(b, (uint32_t)format), add8(b, (uint32_t)channels), add32(b, (uint32_t)rate); }
static void put_map(struct buffer *b, const uint8_t *map, int n) { add8(b, 'm'), add8(b, (uint32_t)n), add(b, map, (size_t)n); }
static void put_volume(struct buffer *b, const uint32_t *v, int n) { add8(b, 'v'), add8(b, (uint32_t)n); for (int i = 0; i < n; i++) add32(b, v[i]); }
static void put_properties(struct buffer *b, const char *key, const char *value) {
    add8(b, 'P');
    if (key) put_text(b, key), put_number(b, (uint32_t)strlen(value) + 1), add8(b, 'x'), add32(b, (uint32_t)strlen(value) + 1), add(b, value, strlen(value) + 1);
    add8(b, 'N');
}

struct reader { const uint8_t *at, *end; bool bad; };
static const uint8_t *take(struct reader *r, size_t size) {
    static const uint8_t zeros[64];
    if (r->bad || (size_t)(r->end - r->at) < size) { r->bad = true; return size <= sizeof zeros ? zeros : NULL; }
    r->at += size;
    return r->at - size;
}
static uint32_t take32(struct reader *r) { uint32_t v; memcpy(&v, take(r, 4), 4); return ntohl(v); }
static bool kind(struct reader *r, char k) { if (*take(r, 1) == k) return true; r->bad = true; return false; }
static uint32_t number(struct reader *r) { return kind(r, 'L') ? take32(r) : 0; }
static bool truth(struct reader *r) { uint8_t c = *take(r, 1); if (c != '0' && c != '1') r->bad = true; return c == '1'; }
static const char *words(struct reader *r) {
    uint8_t c = *take(r, 1);
    if (c == 'N') return NULL;
    const uint8_t *end = c == 't' ? memchr(r->at, 0, (size_t)(r->end - r->at)) : NULL;
    if (!end) { r->bad = true; return NULL; }
    const char *s = (const char *)r->at;
    r->at = end + 1;
    return s;
}
static void properties(struct reader *r, const char *wanted, char *to, size_t size) {
    if (!kind(r, 'P')) return;
    for (const char *key; !r->bad && (key = words(r));) {
        uint32_t n = number(r);
        if (!kind(r, 'x') || take32(r) != n) { r->bad = true; return; }
        const uint8_t *v = take(r, n);
        if (v && wanted && !strcmp(key, wanted) && n) snprintf(to, size, "%.*s", (int)n, (const char *)v);
    }
}

// A message's head: its size, its channel, which is -1 for commands, a place in the stream, and flags.
static void packet(struct sound_client *c, const struct buffer *b) {
    add32(&c->out, (uint32_t)b->size), add32(&c->out, NONE), add64(&c->out, 0), add32(&c->out, 0);
    add(&c->out, b->data, b->size);
}
static void send_reply(struct sound_client *c, uint32_t tag, struct buffer *more) {
    struct buffer b = {0};
    put_number(&b, 2), put_number(&b, tag);
    if (more) add(&b, more->data, more->size), free(more->data);
    packet(c, &b);
    free(b.data);
}
static void send_error(struct sound_client *c, uint32_t tag, uint32_t error) {
    struct buffer b = {0};
    put_number(&b, 0), put_number(&b, tag), put_number(&b, error);
    packet(c, &b);
    free(b.data);
}
static void send_event(struct stream *s, uint32_t command, int64_t bytes) {
    struct buffer b = {0};
    put_number(&b, command), put_number(&b, NONE), put_number(&b, s->channel);
    if (bytes >= 0) put_number(&b, (uint32_t)bytes);
    packet(s->client, &b);
    free(b.data);
}

// == Samples ==

static const uint8_t sample_size[] = {1, 1, 1, 2, 2, 4, 4, 4, 4, 3, 3, 4, 4};
static float law(uint8_t v, bool a) {
    int out;
    if (a) {
        v ^= 0x55;
        int e = v >> 4 & 7, m = v & 15;
        out = e ? (m * 2 + 33) << (e + 2) : (m * 2 + 1) << 3;
        if (!(v & 0x80)) out = -out;
    } else {
        v = (uint8_t)~v;
        out = (((v & 15) << 3) + 132) << (v >> 4 & 7);
        out = v & 0x80 ? 132 - out : out - 132;
    }
    return (float)out / 32768;
}
static float sample(int format, const uint8_t *p) {
    uint32_t v;
    switch (format) {
    case 0: return (p[0] - 128) / 128.f;
    case 1: case 2: return law(*p, format == 1);
    case 3: return (int16_t)(p[0] | p[1] << 8) / 32768.f;
    case 4: return (int16_t)(p[1] | p[0] << 8) / 32768.f;
    case 5: { float f; memcpy(&f, p, 4); return f; }
    case 6: { memcpy(&v, p, 4); v = ntohl(v); float f; memcpy(&f, &v, 4); return f; }
    case 7: memcpy(&v, p, 4); return (float)(int32_t)v / 2147483648.f;
    case 8: memcpy(&v, p, 4); return (float)(int32_t)ntohl(v) / 2147483648.f;
    case 9: return (float)(int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) / 2147483648.f;
    case 10: return (float)(int32_t)((uint32_t)p[2] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[0] << 24) / 2147483648.f;
    case 11: memcpy(&v, p, 4); return (float)(int32_t)(v << 8) / 2147483648.f;
    default: memcpy(&v, p, 4); return (float)(int32_t)(ntohl(v) << 8) / 2147483648.f;
    }
}
// How loud a channel is on the left and on the right, by its place in the room.
static void sides(uint8_t place, float *left, float *right) {
    const float some = .7071f;
    *left = *right = some;
    if (!place) *left = *right = 1;
    if (place == 1 || place == 8) *left = 1, *right = 0;
    if (place == 2 || place == 9) *left = 0, *right = 1;
    if (place == 5 || place == 10) *right = 0;
    if (place == 6 || place == 11) *left = 0;
}

// The next frames as pairs of floats. It says how many there were.
static size_t fetch(struct stream *s, float *to, size_t frames) {
    os_unfair_lock_lock(&s->lock);
    size_t have = s->playing ? (size_t)(s->written - s->read) / (size_t)s->frame : 0;
    if (have > frames) have = frames;
    size_t each = (size_t)(s->frame / s->channels);
    float left[32], right[32];
    for (int c = 0; c < s->channels; c++) {
        sides(s->channels == 1 ? 0 : s->map[c], &left[c], &right[c]);
        float v = s->muted ? 0 : s->volume[c];
        left[c] *= v, right[c] *= v;
    }
    for (size_t i = 0; i < have; i++) {
        float l = 0, r = 0;
        for (int c = 0; c < s->channels; c++) {
            // A sample may go around the ring's end only where frames aren't a power of two.
            uint8_t part[4];
            for (size_t k = 0; k < each; k++) part[k] = s->ring[(size_t)(s->read + (int64_t)k) % ROOM];
            float v = sample(s->format, part);
            l += v * left[c], r += v * right[c];
            s->read += (int64_t)each;
        }
        to[i * 2] = l, to[i * 2 + 1] = r;
    }
    s->played += have * (size_t)s->frame;
    if (s->playing && have < frames) {
        s->starved = true, s->played = 0;
        // It waits until there is enough again, unless the program wants none of that.
        if (s->before) s->playing = false;
    }
    os_unfair_lock_unlock(&s->lock);
    memset(to + have * 2, 0, (frames - have) * 2 * sizeof *to);
    return have;
}
static OSStatus render(void *of, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *when, UInt32 bus, UInt32 frames, AudioBufferList *to) {
    if (!fetch(of, to->mBuffers[0].mData, frames)) *flags |= kAudioUnitRenderAction_OutputIsSilence;
    return noErr;
}
static void *unheard(void *of) {
    // In a test time goes by as with a device.
    float some[4800];
    uint64_t at = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    for (;;) {
        at += 10000000;
        uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        if (at > now) usleep((useconds_t)((at - now) / 1000));
        pthread_mutex_lock(&list);
        for (struct stream *s = streams; s; s = s->next) {
            size_t n = fetch(s, some, (size_t)s->rate / 100 < 2400 ? (size_t)s->rate / 100 : 2400);
            if (into && n) fwrite(some, 8, n, into), fflush(into);
        }
        pthread_mutex_unlock(&list);
    }
}
static bool stream_open(struct stream *s) {
    if (desktop_hidden) {
        static bool runs;
        pthread_t t;
        if (!runs && !pthread_create(&t, NULL, unheard, NULL)) runs = true, pthread_detach(t);
        return runs;
    }
    AudioComponentDescription what = {kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0};
    AudioComponent of = AudioComponentFindNext(NULL, &what);
    if (!of || AudioComponentInstanceNew(of, &s->unit)) return false;
    AudioStreamBasicDescription form = {s->rate, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 8, 1, 8, 2, 32, 0};
    AURenderCallbackStruct call = {render, s};
    if (AudioUnitSetProperty(s->unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &form, sizeof form)
        || AudioUnitSetProperty(s->unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &call, sizeof call) || AudioUnitInitialize(s->unit)) {
        AudioComponentInstanceDispose(s->unit);
        s->unit = NULL;
        return false;
    }
    return true;
}
static void stream_end(struct stream *s) {
    pthread_mutex_lock(&list);
    for (struct stream **p = &streams; *p; p = &(*p)->next) if (*p == s) { *p = s->next; break; }
    pthread_mutex_unlock(&list);
    if (s->unit) AudioOutputUnitStop(s->unit), AudioUnitUninitialize(s->unit), AudioComponentInstanceDispose(s->unit);
    free(s->ring), free(s);
}

// == Streams ==

static struct stream *stream_of(struct sound_client *c, uint32_t channel) {
    struct stream *s = streams;
    while (s && (s->client != c || s->channel != channel)) s = s->next;
    return s;
}
static size_t queued(struct stream *s) {
    os_unfair_lock_lock(&s->lock);
    size_t n = s->written > s->read ? (size_t)(s->written - s->read) : 0;
    os_unfair_lock_unlock(&s->lock);
    return n;
}
static void run(struct stream *s, bool now) {
    if (s->corked || s->playing) return;
    size_t has = queued(s);
    if (!has || (!now && has < s->before)) return;
    os_unfair_lock_lock(&s->lock);
    s->playing = true, s->starved = false;
    os_unfair_lock_unlock(&s->lock);
    if (s->unit) AudioOutputUnitStart(s->unit);
    send_event(s, 86, -1);
}
static uint32_t whole(uint32_t v, int frame) { v -= v % (uint32_t)frame; return v ? v : (uint32_t)frame; }
static void attributes(struct stream *s, uint32_t most, uint32_t target, uint32_t before, uint32_t least) {
    uint32_t second = (uint32_t)(s->rate * s->frame);
    if (most > ROOM / 2) most = ROOM / 2;
    if (target == NONE) target = second / 5;
    if (target > most) target = most;
    // No less than what the Mac takes at once, twice.
    if (target < second / 50) target = second / 50;
    if (most < target) most = target;
    if (least == NONE || least > target / 2) least = target / 4;
    s->most = whole(most, s->frame), s->target = whole(target, s->frame), s->least = whole(least, s->frame);
    s->before = before == NONE || before > s->target ? s->target - s->least : before - before % (uint32_t)s->frame;
}
// The program sends more as soon as there is room for a part.
static void ask(struct stream *s) {
    size_t has = queued(s) + s->asked;
    if (has >= s->target) return;
    uint32_t n = s->target - (uint32_t)has;
    n -= n % (uint32_t)s->frame;
    if (n < s->least) return;
    s->asked += n;
    send_event(s, 61, n);
}
static void data(struct sound_client *c, uint32_t channel, int64_t offset, uint32_t flags, const uint8_t *from, size_t size) {
    struct stream *s = stream_of(c, channel);
    if (!s) return;
    s->asked = size > s->asked ? 0 : s->asked - (uint32_t)size;
    os_unfair_lock_lock(&s->lock);
    int64_t at = (flags & 0xFF) == 1 ? offset : (flags & 0xFF) == 2 ? s->read + offset : s->written + offset;
    // What comes too late isn't played.
    if (at < s->read) { size_t late = (size_t)(s->read - at); if (late > size) late = size; from += late, size -= late, at += (int64_t)late; }
    if (at + (int64_t)size > s->read + ROOM) size = s->read + ROOM > at ? (size_t)(s->read + ROOM - at) : 0;
    for (int64_t i = s->written; i < at; i++) s->ring[(size_t)i % ROOM] = s->format ? 0 : 0x80;
    for (size_t done = 0; done < size;) {
        size_t place = (size_t)(at + (int64_t)done) % ROOM, n = ROOM - place < size - done ? ROOM - place : size - done;
        memcpy(s->ring + place, from + done, n);
        done += n;
    }
    if (at + (int64_t)size > s->written) s->written = at + (int64_t)size;
    os_unfair_lock_unlock(&s->lock);
    run(s, false);
}
static void set_volume(struct stream *s, struct reader *r) {
    if (!kind(r, 'v')) return;
    int n = *take(r, 1);
    for (int i = 0; i < n; i++) {
        uint32_t v = take32(r);
        for (int c = 0; c < s->channels && c < 32; c++) if (c == i || n == 1) s->raw_volume[c] = v, s->volume[c] = powf((float)v / 65536, 3);
    }
}

static void create(struct sound_client *c, uint32_t tag, struct reader *r) {
    struct stream *s = calloc(1, sizeof *s);
    s->lock = OS_UNFAIR_LOCK_INIT;
    kind(r, 'a'), s->format = *take(r, 1), s->channels = *take(r, 1), s->rate = (int)take32(r);
    kind(r, 'm');
    int n = *take(r, 1);
    const uint8_t *map = take(r, (size_t)n);
    if (r->bad || s->format > 12 || s->channels < 1 || s->channels > 32 || n != s->channels || s->rate < 1000 || s->rate > 384000) { free(s); send_error(c, tag, BAD_VALUE); return; }
    memcpy(s->map, map, (size_t)n);
    s->frame = sample_size[s->format] * s->channels;
    uint32_t sink = number(r);
    const char *name = words(r);
    uint32_t most = number(r);
    s->corked = truth(r);
    uint32_t target = number(r), before = number(r), least = number(r);
    (void)number(r);
    for (int i = 0; i < s->channels; i++) s->volume[i] = 1, s->raw_volume[i] = 65536;
    set_volume(s, r);
    for (int i = 0; i < 7; i++) (void)truth(r);
    s->muted = truth(r);
    (void)truth(r);
    properties(r, "media.name", s->name, sizeof s->name);
    if (r->bad) { free(s); send_error(c, tag, BAD_PROTOCOL); return; }
    if ((sink != NONE && sink != SINK) || (name && strcmp(name, sink_name) && strcmp(name, "@DEFAULT_SINK@"))) { free(s); send_error(c, tag, NO_THING); return; }
    attributes(s, most, target, before, least);
    s->ring = malloc(ROOM);
    s->client = c, s->index = next_index++;
    while (stream_of(c, s->channel)) s->channel++;
    s->asked = s->target;
    if (!stream_open(s)) { free(s->ring), free(s); send_error(c, tag, NO_THING); return; }
    pthread_mutex_lock(&list);
    s->next = streams, streams = s;
    pthread_mutex_unlock(&list);
    struct buffer b = {0};
    put_number(&b, s->channel), put_number(&b, s->index), put_number(&b, s->target);
    put_number(&b, s->most), put_number(&b, s->target), put_number(&b, s->before), put_number(&b, s->least);
    put_spec(&b, s->format, s->channels, s->rate), put_map(&b, s->map, s->channels), put_number(&b, SINK), put_text(&b, sink_name), put_bool(&b, false), put_time(&b, 10000);
    send_reply(c, tag, &b);
}

static uint64_t microseconds(const struct stream *s, int64_t bytes) { return bytes <= 0 ? 0 : (uint64_t)bytes / (uint64_t)s->frame * 1000000 / (uint64_t)s->rate; }

static void put_sink(struct buffer *b) {
    static const uint8_t both[] = {1, 2};
    static const uint32_t full[] = {65536, 65536};
    put_number(b, SINK), put_text(b, sink_name), put_text(b, sink_about), put_spec(b, 5, 2, 48000), put_map(b, both, 2), put_number(b, NONE), put_volume(b, full, 2), put_bool(b, false);
    put_number(b, NONE), put_text(b, NULL), put_time(b, 10000), put_text(b, "mast"), put_number(b, 0x12), put_properties(b, "device.description", sink_about), put_time(b, 10000);
}
static void put_input(struct buffer *b, struct stream *s) {
    put_number(b, s->index), put_text(b, s->name), put_number(b, NONE), put_number(b, s->client->index), put_number(b, SINK), put_spec(b, s->format, s->channels, s->rate);
    put_map(b, s->map, s->channels), put_volume(b, s->raw_volume, s->channels), put_time(b, microseconds(s, (int64_t)queued(s))), put_time(b, 10000), put_text(b, NULL), put_text(b, "mast");
    put_bool(b, s->muted), put_properties(b, "media.name", s->name);
}

static void command(struct sound_client *c, const uint8_t *from, size_t size) {
    struct reader r = {from, from + size, false};
    uint32_t what = number(&r), tag = number(&r);
    struct buffer b = {0};
    if (r.bad) { c->gone = true; return; }
    if (!c->known && what != 8) { send_error(c, tag, 1); return; }
    struct stream *s = NULL;
    switch (what) {
    case 4: case 12: case 14: case 41: case 42: case 43: case 46: case 60: case 72: case 74: case 81: case 84:
        if (!(s = stream_of(c, number(&r)))) { send_error(c, tag, NO_THING); return; }
    }
    switch (what) {
    case 8:
        // Whoever reaches the socket is the same user, so the cookie doesn't matter.
        if ((number(&r) & 0xFFFF) < VERSION) { send_error(c, tag, 17); return; }
        c->known = true;
        put_number(&b, VERSION);
        break;
    case 9: put_number(&b, c->index); break;
    case 3: create(c, tag, &r); return;
    case 4: stream_end(s); break;
    case 10: { const char *name = words(&r); if (name && strcmp(name, sink_name) && strcmp(name, "@DEFAULT_SINK@")) { send_error(c, tag, NO_THING); return; } put_number(&b, SINK); break; }
    case 5: case 11: case 23: send_error(c, tag, NO_THING); return;       // nothing is recorded
    case 12:
        if (s->draining) send_reply(c, s->drain_tag, NULL);
        s->draining = true, s->drain_tag = tag;
        run(s, true);
        return;
    case 13: for (int i = 0; i < 5; i++) put_number(&b, 0); break;
    case 14: {
        kind(&r, 'T');
        uint32_t seconds = take32(&r), parts = take32(&r);
        struct timeval now;
        gettimeofday(&now, NULL);
        os_unfair_lock_lock(&s->lock);
        int64_t written = s->written, read = s->read;
        uint64_t played = s->played;
        bool playing = s->playing;
        os_unfair_lock_unlock(&s->lock);
        put_time(&b, 10000), put_time(&b, 0), put_bool(&b, playing), add8(&b, 'T'), add32(&b, seconds), add32(&b, parts), add8(&b, 'T'), add32(&b, (uint32_t)now.tv_sec), add32(&b, (uint32_t)now.tv_usec);
        add8(&b, 'r'), add64(&b, (uint64_t)written), add8(&b, 'r'), add64(&b, (uint64_t)read), add8(&b, 'R'), add64(&b, playing ? 0 : (uint64_t)-1), add8(&b, 'R'), add64(&b, played);
        break;
    }
    case 20: {
        char host[64] = "mast";
        put_text(&b, "pulseaudio"), put_text(&b, "13.0 (Mast)"), put_text(&b, "mast"), put_text(&b, host), put_spec(&b, 5, 2, 48000), put_text(&b, sink_name), put_text(&b, NULL), put_number(&b, 0x4D415354);
        break;
    }
    case 21: {
        uint32_t index = number(&r);
        const char *name = words(&r);
        if ((index != NONE && index != SINK) || (name && strcmp(name, sink_name) && strcmp(name, "@DEFAULT_SINK@"))) { send_error(c, tag, NO_THING); return; }
        put_sink(&b);
        break;
    }
    case 22: put_sink(&b); break;
    case 24: case 26: case 28: case 32: case 34: case 89: break;            // lists of what there is none of
    case 29: {
        uint32_t index = number(&r);
        for (s = streams; s && s->index != index; s = s->next) {}
        if (!s) { send_error(c, tag, NO_THING); return; }
        put_input(&b, s);
        break;
    }
    case 30: for (s = streams; s; s = s->next) put_input(&b, s); break;
    case 35: c->subscribed = number(&r); break;
    case 36: case 39: case 44: case 45: case 82: case 85: break;            // the Mac's own volume is the user's
    case 37: case 69: {
        uint32_t index = number(&r);
        for (s = streams; s && s->index != index; s = s->next) {}
        if (!s) { send_error(c, tag, NO_THING); return; }
        if (what == 37) set_volume(s, &r); else s->muted = truth(&r);
        break;
    }
    case 41:
        s->corked = truth(&r);
        if (s->corked) { os_unfair_lock_lock(&s->lock); s->playing = false; os_unfair_lock_unlock(&s->lock); if (s->unit) AudioOutputUnitStop(s->unit); }
        else run(s, false);
        break;
    case 42:
        os_unfair_lock_lock(&s->lock);
        // The indexes go on; what is waiting isn't heard.
        s->read = s->written;
        if (s->before) s->playing = false;
        os_unfair_lock_unlock(&s->lock);
        break;
    case 43: run(s, true); break;
    case 60: os_unfair_lock_lock(&s->lock); s->playing = false; os_unfair_lock_unlock(&s->lock); run(s, false); break;
    case 46: { const char *name = words(&r); if (name) snprintf(s->name, sizeof s->name, "%s", name); break; }
    case 72: {
        uint32_t most = number(&r), target = number(&r), before = number(&r), least = number(&r);
        attributes(s, most, target, before, least);
        put_number(&b, s->most), put_number(&b, s->target), put_number(&b, s->before), put_number(&b, s->least), put_time(&b, 10000);
        break;
    }
    case 74: {
        int rate = (int)number(&r);
        if (rate < 1000 || rate > 384000) { send_error(c, tag, BAD_VALUE); return; }
        s->rate = rate;
        AudioStreamBasicDescription form = {rate, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 8, 1, 8, 2, 32, 0};
        if (s->unit) AudioUnitUninitialize(s->unit), AudioUnitSetProperty(s->unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &form, sizeof form), AudioUnitInitialize(s->unit), s->playing ? AudioOutputUnitStart(s->unit) : 0;
        break;
    }
    case 81: (void)number(&r); properties(&r, "media.name", s->name, sizeof s->name); break;
    case 84: break;
    case 87: send_error(c, tag, NO_EXTENSION); return;
    case 25: case 27: case 31: case 33: case 88: send_error(c, tag, NO_THING); return;
    default: send_error(c, tag, what > 104 ? BAD_COMMAND : NOT_SUPPORTED); return;
    }
    if (r.bad) { free(b.data); send_error(c, tag, BAD_PROTOCOL); return; }
    send_reply(c, tag, &b);
}

// == The loop ==

static void client_end(struct sound_client *c) {
    for (struct stream *s = streams, *n; s; s = n) { n = s->next; if (s->client == c) stream_end(s); }
    for (struct sound_client **p = &clients; *p; p = &(*p)->next) if (*p == c) { *p = c->next; break; }
    close(c->fd);
    free(c->in.data), free(c->out.data), free(c);
}
static void hear(struct sound_client *c) {
    uint8_t some[65536];
    ssize_t n = read(c->fd, some, sizeof some);
    if (n <= 0) { if (!n || (errno != EAGAIN && errno != EINTR)) c->gone = true; return; }
    add(&c->in, some, (size_t)n);
    size_t at = 0;
    while (c->in.size - at >= 20) {
        uint32_t head[5];
        memcpy(head, c->in.data + at, 20);
        for (int i = 0; i < 5; i++) head[i] = ntohl(head[i]);
        // Memory that is shared was never offered.
        if (head[0] > 16 << 20 || head[4] & 0xE0000000) { c->gone = true; return; }
        if (c->in.size - at - 20 < head[0]) break;
        const uint8_t *body = c->in.data + at + 20;
        if (head[1] == NONE) command(c, body, head[0]); else data(c, head[1], (int64_t)((uint64_t)head[2] << 32 | head[3]), head[4], body, head[0]);
        at += 20 + head[0];
        if (c->gone) return;
    }
    memmove(c->in.data, c->in.data + at, c->in.size - at);
    c->in.size -= at;
}
void sound_main(int listener) {
    pthread_setname_np("mast-sound");
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    const char *file = getenv("MAST_LINUX_SOUND_FILE");
    if (file && desktop_hidden) into = fopen(file, "wb");
    struct pollfd *all = NULL;
    for (;;) {
        size_t n = 1, room = 1;
        for (struct sound_client *c = clients; c; c = c->next) room++;
        all = realloc(all, room * sizeof *all);
        all[0] = (struct pollfd){listener, POLLIN, 0};
        for (struct sound_client *c = clients; c; c = c->next) all[n++] = (struct pollfd){c->fd, (short)(POLLIN | (c->out.size ? POLLOUT : 0)), 0};
        bool busy = false;
        for (struct stream *s = streams; s; s = s->next) busy |= s->playing || s->draining || s->starved;
        poll(all, (nfds_t)n, busy ? 3 : -1);
        n = 1;
        for (struct sound_client *c = clients; c; c = c->next, n++) if (all[n].revents & (POLLIN | POLLHUP)) hear(c);
        for (struct stream *s = streams; s; s = s->next) {
            if (s->starved && !queued(s)) {
                s->starved = false;
                if (!s->playing && s->unit) AudioOutputUnitStop(s->unit);
                if (s->draining) send_reply(s->client, s->drain_tag, NULL), s->draining = false;
                else send_event(s, 63, -1);
            }
            if (s->draining && !queued(s)) send_reply(s->client, s->drain_tag, NULL), s->draining = false;
            if (!s->corked) ask(s);
        }
        for (struct sound_client *c = clients, *next; c; c = next) {
            next = c->next;
            size_t at = 0;
            while (at < c->out.size) {
                ssize_t w = write(c->fd, c->out.data + at, c->out.size - at);
                if (w > 0) at += (size_t)w;
                else { if (w < 0 && errno != EAGAIN && errno != EINTR) c->gone = true; break; }
            }
            memmove(c->out.data, c->out.data + at, c->out.size - at);
            c->out.size -= at;
            if (c->gone) client_end(c);
        }
        if (all[0].revents & POLLIN) {
            int fd = accept(listener, NULL, NULL);
            if (fd < 0) continue;
            fcntl(fd, F_SETFL, O_NONBLOCK);
            fcntl(fd, F_SETFD, FD_CLOEXEC);
            setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &(int){1}, sizeof(int));
            struct sound_client *c = calloc(1, sizeof *c);
            c->fd = fd, c->index = next_index++, c->next = clients, clients = c;
        }
    }
}
