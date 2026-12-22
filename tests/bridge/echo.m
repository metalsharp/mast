// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The native side of tests/bridge: functions of every kind of types, objects, callbacks and memory. The guest's side
// is program.c.

#import <Metal/Metal.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "../../include/mbi.h"

static const mbi_host *host;

// Arguments.
static uint64_t many(int8_t a, uint8_t b, int16_t c, uint16_t d, int32_t e, uint32_t f, int64_t g, uint64_t h,
                     int8_t i, uint8_t j, int16_t k, uint16_t l, int32_t m, int64_t n, uint8_t o) {
    int64_t v[] = { a, b, c, d, e, f, g, (int64_t)h, i, j, k, l, m, n, o };
    uint64_t sum = 0;
    for (int x = 0; x < 15; x++) sum = sum * 31 + (uint64_t)v[x];
    return sum;
}
static double mixed(int32_t a, double b, float c, int64_t d, float e, double f, int32_t g, double h, float i, double j, double k, double l, float m) {
    return a + 2 * b + 3 * c + 4 * (double)d + 5 * e + 6 * f + 7 * g + 8 * h + 9 * i + 10 * j + 11 * k + 12 * l + 13 * m;
}
static float half(float a) { return a / 2; }
typedef struct { int32_t x, y; } Two;
typedef struct { uint8_t r, g, b; } Three;
typedef struct { int32_t a, b, c; } Twelve;
typedef struct { uint64_t a, b; } Sixteen;
typedef struct { uint64_t a, b, c; } Large;
typedef struct { float x, y, z, w; } Vector;
typedef struct { float x, y; } Pair;
static int64_t structures(Two p, Three t, Twelve q, Sixteen s, Large l, Two again, Sixteen last) {
    return p.x + 10 * p.y + 100 * (t.r + t.g + t.b) + 1000 * (q.a + q.b + q.c) + 100000 * (int64_t)(s.a + s.b) + 10000000 * (int64_t)(l.a + l.b + l.c)
        + 1000000000 * (int64_t)(again.x + again.y) + 100000000000 * (int64_t)(last.a + last.b);
}
static float reals(Vector v, Pair p, float f, Vector w) { return v.x + 2 * v.y + 3 * v.z + 4 * v.w + 5 * p.x + 6 * p.y + 7 * f + 8 * w.x + 9 * w.y + 10 * w.z + 11 * w.w; }
static int8_t small(int32_t a) { return (int8_t)a; }
static void nothing(void) {}

// Objects: IThing : IUnknown, with methods of several types, and IOther, which it also answers for.
typedef struct Thing { const void *const *vtable; const void *const *other; int32_t count, value; } Thing;
extern const mbi_interface thing_interface, other_interface, guest_interface;
static int32_t thing_query(Thing *t, const uint8_t *iid, void **out);
static uint32_t thing_add(Thing *t) { return (uint32_t)__atomic_add_fetch(&t->count, 1, __ATOMIC_SEQ_CST); }
static uint32_t thing_release(Thing *t) { uint32_t n = (uint32_t)__atomic_sub_fetch(&t->count, 1, __ATOMIC_SEQ_CST); if (!n) free(t); return n; }
static int32_t thing_set(Thing *t, int32_t value, float scale) { t->value = (int32_t)(value * scale); return 0; }
static int32_t thing_get(Thing *t) { return t->value; }
static int32_t thing_clone(Thing *t, Thing **out);
static void thing_describe(Thing *t, uint64_t *out) { out[0] = 7; out[1] = (uint64_t)t->value; out[2] = 9; }
// A guest's object: IGuest : IUnknown { int32 Add(int32, double); }
typedef struct Guest { const struct { int32_t (*query)(struct Guest *, const uint8_t *, void **); uint32_t (*add)(struct Guest *), (*release)(struct Guest *);
    int32_t (*sum)(struct Guest *, int32_t, double); } *v; } Guest;
static int32_t thing_use(Thing *t, Guest *g) { g->v->add(g); int32_t r = g->v->sum(g, t->value, 0.5); g->v->release(g); return r; }
static Thing *other_of(void *at) { return (Thing *)((char *)at - offsetof(Thing, other)); }
static int32_t other_query(void *o, const uint8_t *iid, void **out) { return thing_query(other_of(o), iid, out); }
static uint32_t other_add(void *o) { return thing_add(other_of(o)); }
static uint32_t other_release(void *o) { return thing_release(other_of(o)); }
static double other_twice(void *o, double by) { return other_of(o)->value * 2 * by; }
static const void *const thing_table[] = { thing_query, thing_add, thing_release, thing_set, thing_get, thing_clone, thing_describe, thing_use };
static const void *const other_table[] = { other_query, other_add, other_release, other_twice };
static Thing *thing_new(int32_t value) { Thing *t = malloc(sizeof *t); *t = (Thing){ thing_table, other_table, 1, value }; return t; }
static int32_t thing_clone(Thing *t, Thing **out) { *out = thing_new(t->value + 1); return 0; }
static int32_t thing_query(Thing *t, const uint8_t *iid, void **out) {
    if (!memcmp(iid, thing_interface.iid, 16)) *out = t;
    else if (!memcmp(iid, other_interface.iid, 16)) *out = &t->other;
    else { *out = NULL; return (int32_t)0x80004002; }
    thing_add(t);
    return 0;
}
#define UNKNOWN { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 }
static const void *const to_thing[] = { &thing_interface };
static const void *const to_guest[] = { &guest_interface };
static const mbi_function thing_methods[] = { UNKNOWN, { "Set", "ipif", 0 }, { "Get", "ip", 0 }, { "Clone", "ipo", to_thing }, { "Describe", "vpp", 0 }, { "Use", "ipO", to_guest } };
static const mbi_function other_methods[] = { UNKNOWN, { "Twice", "dpd", 0 } };
static const mbi_function guest_methods[] = { UNKNOWN, { "Sum", "ipid", 0 } };
const mbi_interface thing_interface = { { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x71 }, "IThing", thing_methods, 8 };
const mbi_interface other_interface = { { 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x71 }, "IOther", other_methods, 4 };
const mbi_interface guest_interface = { { 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x71 }, "IGuest", guest_methods, 4 };
static int32_t make_thing(int32_t value, const uint8_t *iid, void **out) { Thing *t = thing_new(value); int32_t r = thing_query(t, iid, out); thing_release(t); return r; }
static Thing *give_thing(int32_t value) { return thing_new(value); }

// Callbacks: typed, untyped, from another thread, and nested.
typedef double (*Typed)(int32_t, double, float, const int32_t *, int32_t, float);
typedef int64_t (*Plain)(void *, int64_t);
static double call_typed(Typed f, int32_t a) { int32_t on_the_stack[4] = { 5, 6, 7, 8 }; return f(a, 1.5, 2.5f, on_the_stack, 100, 0.25f); }
static int64_t call_plain(Plain f, void *context, int64_t times) { int64_t sum = 0; for (int64_t i = 0; i < times; i++) sum += f(context, i); return sum; }
typedef struct { Plain f; void *context; int64_t result; } Work;
static void *on_thread(void *at) { Work *w = at; for (int64_t i = 0; i < 100; i++) w->result += w->f(w->context, i); return NULL; }
static int64_t call_on_thread(Plain f, void *context) {
    Work w[4];
    pthread_t t[4];
    int64_t sum = 0;
    for (int i = 0; i < 4; i++) { w[i] = (Work){ f, context, 0 }; pthread_create(&t[i], NULL, on_thread, &w[i]); }
    for (int i = 0; i < 4; i++) { pthread_join(t[i], NULL); sum += w[i].result; }
    return sum;
}
static uint64_t call_later(Plain f, void *context, mbi_handle done) {
    mbi_object *event;
    if (host->object_open(done, &event)) return 0;
    dispatch_async(dispatch_get_global_queue(0, 0), ^{ f(context, 1000); host->event_set(event); host->object_close(event); });
    return 1;
}
static uint64_t make_event(void) {
    mbi_handle h = 0;
    mbi_object *e;
    if (host->event_create(0, 0, &h, &e)) return 0;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 20000000), dispatch_get_global_queue(0, 0), ^{ host->event_set(e); host->object_close(e); });
    return h;
}
static int32_t wait_for(mbi_handle h, uint32_t milliseconds) {
    mbi_object *e;
    if (host->object_open(h, &e)) return -100;
    int32_t r = host->object_wait(e, milliseconds);
    host->object_close(e);
    return r;
}

// Memory.
static uint32_t *metal_memory(uint32_t count) {
    static id<MTLBuffer> buffer;
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    buffer = [device newBufferWithLength:count * 4 options:MTLResourceStorageModeShared];
    uint32_t *p = [buffer contents];
    for (uint32_t i = 0; i < count; i++) p[i] = i * 3;
    return p;
}
static uint32_t *own_memory(int exposed) {
    uint32_t *p = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    p[0] = 77;
    if (exposed) host->expose(p, 65536, MBI_READ | MBI_WRITE);
    return p;
}
static const char *text(void) { return "a constant of the bridge's"; }

static int64_t added(int64_t a, int64_t b) { return a + b; }
static uint64_t get_function(const char *name) {
    if (!strcmp(name, "added")) return host->function_for_program(added, "lll", NULL);
    return host->export_for_program("mbiecho.dll", name);
}
static int32_t facts(char *to, uint32_t room) {
    char name[256] = "", cache[1024] = "", setting[64] = "", path[1024] = "";
    static const uint16_t windows[] = { 'C', ':', '\\', 'W', 'i', 'n', 'd', 'o', 'w', 's', 0 };
    host->program_name(name, sizeof name);
    host->cache_folder(cache, sizeof cache);
    size_t n = host->setting("Quality", setting, sizeof setting);
    size_t m = host->mac_path(windows, path, sizeof path);
    host->set_last_error(1234);
    return snprintf(to, room, "%s|%d|%zu|%s|%d", name, strstr(cache, "/Bridges/") != NULL, n, setting, m > 8 && !strcmp(path + m - 8, "Windows"));
}
static uint64_t call_back_through(Typed f, uint32_t *error) {
    uint64_t a[6];
    int32_t numbers[4] = { 1, 2, 3, 4 };
    double d = 1.5;
    float x = 2.5f, y = 0.25f;
    memset(a, 0, sizeof a);
    a[0] = 3; memcpy(&a[1], &d, 8); memcpy(&a[2], &x, 4); a[3] = (uint64_t)numbers; a[4] = 100; memcpy(&a[5], &y, 4);
    uint64_t r = host->call_program((mbi_addr)f, "didfpif", a);
    *error = host->get_last_error();
    return r;
}

static const void *const typed[] = { "didfpif" };
static const mbi_export exports[] = {
    { "Many", many, "LbBhHiIlLbBhHilB", 0, 0 }, { "Mixed", mixed, "didflfdidfdddf", 0, 0 }, { "Half", half, "ff", 0, 0 },
    { "Structures", structures, "ls8;s3;s12;s16;s24;s8;s16;", 0, 0 }, { "Reals", reals, "fF4F2fF4", 0, 0 },
    { "Small", small, "bi", 0, 0 }, { "Nothing", nothing, "v", 0, 5 },
    { "MakeThing", make_thing, "iiqQ", 0, 0 }, { "GiveThing", give_thing, "Oi", to_thing, 0 },
    { "CallTyped", call_typed, "dci", typed, 0 }, { "CallPlain", call_plain, "lppl", 0, 0 }, { "CallOnThread", call_on_thread, "lpp", 0, 0 },
    { "CallLater", call_later, "LppL", 0, 0 }, { "MakeEvent", make_event, "L", 0, 0 }, { "WaitFor", wait_for, "iLI", 0, 0 },
    { "MetalMemory", metal_memory, "pI", 0, 0 }, { "OwnMemory", own_memory, "pi", 0, 0 }, { "Text", text, "p", 0, 0 },
    { "GetFunction", get_function, "Lp", 0, 0 }, { "Facts", facts, "ipI", 0, 0 }, { "CallBackThrough", call_back_through, "Lpp", 0, 0 },
    { NULL, added, "lll", 0, 42 },
};
static const mbi_export others[] = { { "Added", added, "lll", 0, 0 } };
static const mbi_module modules[] = { { "mbiecho.dll", exports, sizeof exports / sizeof *exports, "3.1.4.1" }, { "mbiother.dll", others, 1, NULL } };
static mbi_status attach(const mbi_host *h) { host = h; return h->abi_version == MBI_ABI_VERSION && h->size >= sizeof(mbi_host) ? MBI_OK : MBI_FAILED; }
static void detach(void) { fprintf(stderr, "echo: detached\n"); }
__attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry(void) {
    static mbi_interface all[3];
    all[0] = thing_interface; all[1] = other_interface; all[2] = guest_interface;
    static mbi_bridge b = { MBI_ABI_VERSION, sizeof(mbi_bridge), "echo", "1.0", "AGPL-3.0-only", modules, 2, all, 3, attach, detach };
    return &b;
}
