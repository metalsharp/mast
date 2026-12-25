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
typedef struct Thing { const void *const *vtable; const void *const *other; const void *const *hidden; int32_t count, value; } Thing;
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
// An interface of the bridge's own, that it describes nowhere.
static Thing *hidden_of(void *at) { return (Thing *)((char *)at - offsetof(Thing, hidden)); }
static int32_t hidden_query(void *o, const uint8_t *iid, void **out) { return thing_query(hidden_of(o), iid, out); }
static uint32_t hidden_add(void *o) { return thing_add(hidden_of(o)); }
static uint32_t hidden_release(void *o) { return thing_release(hidden_of(o)); }
static const void *const hidden_table[] = { hidden_query, hidden_add, hidden_release };
static const uint8_t hidden_iid[16] = { 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x71 };
static const void *const thing_table[] = { thing_query, thing_add, thing_release, thing_set, thing_get, thing_clone, thing_describe, thing_use };
static const void *const other_table[] = { other_query, other_add, other_release, other_twice };
static Thing *thing_new(int32_t value) { Thing *t = malloc(sizeof *t); *t = (Thing){ thing_table, other_table, hidden_table, 1, value }; return t; }
static int32_t thing_clone(Thing *t, Thing **out) { *out = thing_new(t->value + 1); return 0; }
static int32_t thing_query(Thing *t, const uint8_t *iid, void **out) {
    if (!memcmp(iid, thing_interface.iid, 16)) *out = t;
    else if (!memcmp(iid, other_interface.iid, 16)) *out = &t->other;
    else if (!memcmp(iid, hidden_iid, 16)) *out = &t->hidden;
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
// IThing2 : IThing, which a function gives as an IThing.
static int32_t thing_newer(Thing *t, int32_t by) { return t->value * by; }
static const mbi_function newer_methods[] = { UNKNOWN, { "Set", "ipif", 0 }, { "Get", "ip", 0 }, { "Clone", "ipo", to_thing }, { "Describe", "vpp", 0 }, { "Use", "ipO", to_guest }, { "Newer", "ipi", 0 } };
static const mbi_interface newer_interface = { { 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x71 }, "IThing2", newer_methods, 9 };
static int32_t newer_query(Thing *t, const uint8_t *iid, void **out) {
    if (memcmp(iid, newer_interface.iid, 16)) return thing_query(t, iid, out);
    *out = t;
    thing_add(t);
    return 0;
}
static const void *const newer_table[] = { newer_query, thing_add, thing_release, thing_set, thing_get, thing_clone, thing_describe, thing_use, thing_newer };
static int32_t make_newer(int32_t value, Thing **out) { *out = thing_new(value); (*out)->vtable = newer_table; return 0; }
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
// A function of a DLL that the program hasn't loaded, or that isn't there, asked for on a thread that Mast didn't start.
typedef struct { const char *dll, *name; uint64_t found; } Wanted;
static void *look_up(void *at) { Wanted *w = at; w->found = host->program_export(w->dll, w->name); return NULL; }
static uint64_t export_on_thread(const char *dll, const char *name) {
    Wanted w = { dll, name, 0 };
    pthread_t t;
    pthread_create(&t, NULL, look_up, &w);
    pthread_join(t, NULL);
    return w.found;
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
// Signals whatever the handle has now, as an engine does with an event that the program closed since.
static int32_t signal_any(mbi_handle h) {
    mbi_object *o;
    if (host->object_open(h, &o)) return -1;
    host->event_set(o);
    host->event_reset(o);
    int32_t released = host->semaphore_release(o, 1) == MBI_OK;
    host->object_close(o);
    return released;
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

// What differs between 32-bit and 64-bit programs, for narrow.c, which is built for both.
typedef struct Item { uint8_t kind; size_t size; const char *name; void *data; uint64_t handle; uint64_t large; intptr_t small; Thing *thing; } Item;
typedef struct Part { uint32_t number; const Item *item; } Part;
typedef struct Whole {
    uint32_t size, which;
    union { uint32_t number; void *pointer; Item item; } u;
    uint32_t count;
    Part *parts;
    const char *const *names;
    int32_t (*back)(struct Whole *, int32_t, double);
    void *two[2];
    uint32_t added;                 // a later version's
    void *last;
} Whole;
typedef struct Link { uint32_t tag; void *next; } Link;
typedef struct LinkA { uint32_t tag; void *next; size_t in; size_t out; } LinkA;
typedef struct LinkB { uint32_t tag; void *next; uint64_t value; void *pointer; } LinkB;
typedef struct Mapped { void *data; uint32_t pitch; } Mapped;
typedef struct Place { size_t at; } Place;
typedef struct Wide { void *a; size_t b, c; } Wide;
#define STRUCTURE(name, tag, fields) { #name, fields, sizeof(name), tag }
static const mbi_structure structures_of[] = {
    STRUCTURE(Item, 0, "kind:u8 size:size name:str data:ptr handle:handle large:u64 small:long thing:object:IThing"),
    STRUCTURE(Part, 0, "number:u32 item:ptr>Item"),
    STRUCTURE(Whole, 0, "size:self which:u32 u:union:u32@which=1,3|ptr@which=2|Item@which&4 count:u32 parts:ptr>Part*count names:ptr>str*=2"
        " back:call:i{io:Whole}id two:ptr*2 added:u32 last:ptr"),
    STRUCTURE(LinkA, 1000, "tag:u32 next:chain in:size out:size"),
    STRUCTURE(LinkB, 1001, "tag:u32 next:chain value:u64 pointer:ptr"),
    STRUCTURE(Mapped, 0, "data:ptr pitch:u32"),
    STRUCTURE(Place, 0, "at:size"),
    STRUCTURE(Wide, 0, "a:ptr b:size c:size"),
};
static int32_t sum_things(uint32_t n, Thing *const *t) { int32_t sum = 0; for (uint32_t i = 0; i < n; i++) sum = sum * 10 + (t[i] ? t[i]->value : 0); return sum; }
static int32_t make_things(uint32_t *n, Thing **out) { if (*n > 3) *n = 3; for (uint32_t i = 0; i < *n; i++) out[i] = thing_new(100 + (int32_t)i); return 0; }
static Guest *guest_kept;
static void keep_guest(Guest *g) { guest_kept = g; }
static Guest *kept_guest(void) { return guest_kept; }
static int32_t fail_with(Thing **out, Item *item, int touch) { if (touch) *out = NULL; (void)item; return (int32_t)0x80004005; }
static uint64_t read_item(const Item *i) {
    if (!i) return 1;
    return i->kind + 10 * i->size + 100 * strlen(i->name) + 1000 * *(uint32_t *)i->data + 100000 * i->large + (uint64_t)(-i->small) * 10000000 + (i->thing ? (uint64_t)i->thing->value * 1000000000 : 0);
}
static uint32_t shared_word = 5;
static int32_t fill_items(uint32_t n, Item *out) {
    static const char *const names[] = { "zero", "one", "two" };
    for (uint32_t i = 0; i < n; i++) out[i] = (Item){ (uint8_t)i, 1000 + i, names[i % 3], &shared_word, 0x1122334455660000 + 16 * i, 0x123456789A + i, -(intptr_t)i, thing_new((int32_t)i) };
    return 0;
}
static uint32_t handle_number(const void *handle) { return ((uint64_t)handle & 0xFFFFFFFFFFFF0000) == 0x1122334455660000 ? (uint32_t)((uint64_t)handle & 0xFFFF) / 16 : (uint64_t)handle == ~0ull ? 77 : 99; }
static uint32_t word_now(void) { return shared_word; }
static int64_t read_whole(Whole *w) {
    int64_t r = w->size == sizeof(Whole) ? 1 : w->size == offsetof(Whole, added) ? 2 : 0;
    if (w->which == 1) r += 10 * w->u.number;
    else if (w->which == 2) r += 10 * *(uint32_t *)w->u.pointer;
    else if (w->which & 4) r += 10 * (int64_t)w->u.item.size;
    for (uint32_t i = 0; i < w->count; i++) r += 1000 * (int64_t)(w->parts[i].number * (w->parts[i].item ? w->parts[i].item->size : 1));
    r += 1000000 * (int64_t)(strlen(w->names[0]) + strlen(w->names[1]));
    r += 100000000 * (int64_t)(*(uint32_t *)w->two[0] + *(uint32_t *)w->two[1]);
    // Which a 64-bit program needs, as nothing looks at its structures.
    host->describe_program_function((mbi_addr)w->back, "i{io:Whole}id", NULL);
    int32_t b = w->back(w, 3, 0.5);
    r += 10000000000 * b;
    w->u.number = 4321;
    w->which = 1;
    if (w->count) w->parts[0].number = 88;
    return r;
}
static int32_t chain(void *first) {
    int32_t r = 0;
    for (Link *l = first; l; l = l->next)
        if (l->tag == 1000) { LinkA *a = (LinkA *)l; r = r * 100 + (int32_t)a->in; a->out = a->in * 2; }
        else if (l->tag == 1001) { LinkB *b = (LinkB *)l; r = r * 100 + (int32_t)b->value; b->pointer = &shared_word; }
        else r = -1;
    return r;
}
static id<MTLDevice> metal(void) { static id<MTLDevice> d; if (!d) d = MTLCreateSystemDefaultDevice(); return d; }
static id<MTLBuffer> mapped_buffer;
static int32_t map_buffer(uint32_t size, Mapped *out) {
    if (!size) return (int32_t)0x80004005;
    [mapped_buffer release];
    mapped_buffer = [metal() newBufferWithLength:size options:MTLResourceStorageModeShared];
    ((uint32_t *)mapped_buffer.contents)[1] = size;
    *out = (Mapped){ mapped_buffer.contents, size / 4 };
    return 0;
}
// Fills the second half on the GPU with a byte, and gives the word at an index.
static uint32_t gpu_fill(uint32_t byte, uint32_t index) {
    static id<MTLCommandQueue> queue;
    if (!queue) queue = [metal() newCommandQueue];
    @autoreleasepool {
    id<MTLCommandBuffer> c = [queue commandBuffer];
    id<MTLBlitCommandEncoder> e = [c blitCommandEncoder];
    [e fillBuffer:mapped_buffer range:NSMakeRange(mapped_buffer.length / 2, mapped_buffer.length / 2) value:(uint8_t)byte];
    [e endEncoding];
    [c commit];
    [c waitUntilCompleted];
    }
    return ((uint32_t *)mapped_buffer.contents)[index];
}
// Metal's buffer on memory that the host gave.
static uint32_t *low_buffer(uint32_t size) {
    void *at = NULL;
    if (host->allocate(size, &at)) return NULL;
    id<MTLBuffer> b = [metal() newBufferWithBytesNoCopy:at length:size options:MTLResourceStorageModeShared deallocator:nil];
    if (!b || b.contents != at) return NULL;
    mapped_buffer = b;
    return at;
}
// The part of a large block that `low` gives, and the same again.
static uint32_t *part_of(uint32_t size, uint32_t at) {
    static uint32_t *all;
    if (!all) all = mmap(NULL, 0x40000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    // A 64-bit program reaches memory of the bridge's own making once it is told of it.
    host->expose((char *)all + at, size, 1);
    all[at / 4] = at;
    uint32_t *a = host->low((char *)all + at, size), *b = host->low((char *)all + at, size);
    return a == b ? a : NULL;
}
// Memory that comes and goes.
static uint32_t *passing(uint32_t value, uint32_t size) {
    static void *last;
    static uint32_t last_size;
    if (last) { host->conceal(last, last_size); munmap(last, last_size); }
    last = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    last_size = size;
    host->expose(last, size, 1);
    *(uint32_t *)last = value;
    return last;
}
static uint64_t place_sum(Place a, uint32_t b, Wide w, Place c) { return a.at + 10 * b + 100 * (w.a ? *(uint32_t *)w.a : 0) + 1000 * w.b + 10000 * w.c + 100000 * c.at; }
static uint32_t by_c(uint32_t a, size_t b, intptr_t c) { return a + (uint32_t)b * 10 + (c == -2 ? 1000 : 0); }
static void void_out(void **data, uint64_t *number, void *const *in, uint32_t n) { *data = &shared_word; *number = 0; for (uint32_t i = 0; i < n; i++) *number += *(uint32_t *)in[i]; }
static uint32_t text_size(const char *a, const uint16_t *b) { uint32_t n = 0; while (b[n]) n++; return (uint32_t)strlen(a) * 100 + n; }
static const uint16_t *wide_text(void) { static const uint16_t t[] = { 'w', 'i', 'd', 'e', 0 }; return t; }

// Calls of the program's, with arguments of every kind.
typedef int64_t (*Every)(int8_t, uint16_t, int64_t, float, double, size_t, const void *, void *, const char *, const uint16_t *, const Item *, Item *, Thing *, Vector, Three, uint32_t *);
static int64_t call_every(Every f) {
    Item in[2] = { { 1, 2, "three", &shared_word, 0x1122334455660040, 5, -6, NULL }, { 7, 8, "nine", NULL, 0, 10, 11, NULL } };
    Item out = { 9, 9, "untouched", NULL, 9, 9, 9, NULL };
    uint32_t numbers[4] = { 1, 2, 3, 4 };
    static const uint16_t w[] = { 'a', 'b', 'c', 0 };
    Thing *t = thing_new(44);
    int64_t r = f(-1, 65000, -5000000000, 1.5f, 2.25, 123, &shared_word, (void *)0x1122334455660050, "text", w, in, &out, t, (Vector){ 1, 2, 3, 4 }, (Three){ 5, 6, 7 }, numbers);
    int kept = out.kind == 9 && !strcmp(out.name, "untouched") && out.size == 4242 && out.thing == t && out.small == -3;
    thing_release(t);
    return r + (kept ? 0 : 1000000) + (numbers[2] == 33 ? 0 : 2000000);
}
typedef struct Maker { const struct { int32_t (*query)(struct Maker *, const uint8_t *, void **); uint32_t (*add)(struct Maker *), (*release)(struct Maker *);
    int32_t (*make)(struct Maker *, Guest **); float (*real)(struct Maker *, float, uint64_t); int32_t (*things)(struct Maker *, uint32_t, Thing *const *); Thing *(*give)(struct Maker *); } *v; } Maker;
static int32_t use_maker(Maker *m, Thing *own) {
    Guest *g = NULL, *q = NULL;
    void *none = (void *)1;
    if (m->v->make(m, &g) || !g) return -1;
    int32_t r = g->v->sum(g, 5, 0.25);
    if (g->v->query(g, guest_interface.iid, (void **)&q) || q != g) return -2;
    q->v->release(q);
    if (g->v->query(g, other_interface.iid, &none) >= 0 || none) return -3;
    if (m->v->real(m, 0.5f, 1ull << 33) != 0.5f + 8) return -4;
    Thing *two[2] = { own, NULL };
    if (m->v->things(m, 2, two) != own->value) return -5;
    if (m->v->give(m) != own) return -6;
    g->v->release(g);
    return r;
}
static uint32_t (*leave_through)(void *);
static uint32_t call_and_leave(uint32_t (*f)(void *), void *at, uint32_t size, const Item *item) { char *big = alloca(size); memset(big, 1, size); leave_through = f; return f(at) + (uint32_t)big[size - 1] + (uint32_t)item->size; }
static int64_t sum_on_threads(int64_t (*f)(void *, int64_t), void *context) { return call_on_thread(f, context); }
static uint64_t call_named(uint64_t (*f)(uint32_t, double), uint32_t a, double b) {
    uint64_t v[2] = { a };
    memcpy(&v[1], &b, 8);
    char types[8] = "LId";
    return host->call_program((mbi_addr)f, types, v);
}
static int32_t by_hand(size_t at, size_t out) {
    // Structures that no types describe.
    const Item *i = host->structures_from_program("Item", at, 1);
    int32_t size = i ? (int32_t)i->size : -1;
    Item give = { 3, 33, "by hand", NULL, 0, 0, 0, NULL };
    return host->structures_to_program("Item", &give, out, 1) ? -2 : size;
}
static uint32_t is_narrow(void) { return host->narrow; }

extern const mbi_interface maker_interface;
static const void *const to_maker_and_thing[] = { &maker_interface, &thing_interface };
static const mbi_function maker_methods[] = { UNKNOWN, { "Make", "ipo", to_guest }, { "Real", "fpfL", 0 }, { "Things", "ipI{in:IThing*1}", 0 }, { "Give", "Op", to_thing } };
const mbi_interface maker_interface = { { 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x71 }, "IMaker", maker_methods, 7 };
// What a base's pointer is: the same object, by a shorter interface.
static const mbi_interface base_interface = { { 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x71 }, "IBase", thing_methods, 5 };
static const void *const to_base_and_thing[] = { &base_interface, &thing_interface };
static Thing *as_base(Thing *t) { return t; }
static const void *const every[] = { "lbHlfdZpkSW{in:Item*=2}{out:Item}{by:IThing}F4s3;{io:u32*=4}" };
static const void *const named[] = { "Ip" }, *const summing[] = { "lpl" };

static const void *const typed[] = { "didfpif" };
// Native code with x64 Windows' convention, as Apple's D3DMetal has under Rosetta 2. It means nothing on arm64.
#if defined(__x86_64__)
#define AS_WINDOWS __attribute__((ms_abi))
#else
#define AS_WINDOWS
#endif
typedef double(AS_WINDOWS *Windowed)(int32_t a, double b, uint8_t c, float d, int64_t e, double f, int32_t g);
static AS_WINDOWS double as_windows(Windowed of, int32_t a, double b, float c, int64_t d, double e, uint8_t f, float g) {
    double sum = 0;
    for (int i = 0; i < 3; i++) sum += of(a + i, b, f, c, d, e, i) + g;
    return sum;
}
static const void *const windowed[] = { "%didBfldi" };

static const mbi_export exports[] = {
    { "Many", many, "LbBhHiIlLbBhHilB", 0, 0 }, { "Mixed", mixed, "didflfdidfdddf", 0, 0 }, { "Half", half, "ff", 0, 0 },
    { "Structures", structures, "ls8;s3;s12;s16;s24;s8;s16;", 0, 0 }, { "Reals", reals, "fF4F2fF4", 0, 0 },
    { "Small", small, "bi", 0, 0 }, { "Nothing", nothing, "v", 0, 5 },
    { "MakeThing", make_thing, "iiqQ", 0, 0 }, { "GiveThing", give_thing, "Oi", to_thing, 0 }, { "MakeNewer", make_newer, "iio", to_thing, 0 },
    { "CallTyped", call_typed, "dci", typed, 0 }, { "CallPlain", call_plain, "lppl", 0, 0 }, { "CallOnThread", call_on_thread, "lpp", 0, 0 },
    { "ExportOnThread", export_on_thread, "Lpp", 0, 0 }, { "CallLater", call_later, "LppL", 0, 0 }, { "MakeEvent", make_event, "L", 0, 0 }, { "WaitFor", wait_for, "iLI", 0, 0 },
    { "SignalAny", signal_any, "iL", 0, 0 },
    { "MetalMemory", metal_memory, "pI", 0, 0 }, { "OwnMemory", own_memory, "pi", 0, 0 }, { "Text", text, "p", 0, 0 },
    { "GetFunction", get_function, "Lp", 0, 0 }, { "Facts", facts, "ipI", 0, 0 }, { "CallBackThrough", call_back_through, "Lpp", 0, 0 },
    { NULL, added, "lll", 0, 42 },
    { "SumThings", sum_things, "iI{in:IThing*0}", 0, 0 }, { "MakeThings", make_things, "ip{out:IThing*@0}", 0, 0 }, { "AsBase", as_base, "OO", to_base_and_thing, 0 },
    { "KeepGuest", keep_guest, "vO", to_guest, 0 }, { "KeptGuest", kept_guest, "O", to_guest, 0 }, { "FailWith", fail_with, "io{out:Item}i", to_thing, 0 },
    { "ReadItem", read_item, "L{in:Item}", 0, 0 }, { "FillItems", fill_items, "iI{out:Item*0}", 0, 0 }, { "HandleNumber", handle_number, "Ik", 0, 0 },
    { "WordNow", word_now, "I", 0, 0 }, { "ReadWhole", read_whole, "l{io:Whole}", 0, 0 }, { "Chain", chain, "i{io:LinkA}", 0, 0 },
    { "MapBuffer", map_buffer, "iI{out:Mapped}", 0, 0 }, { "GpuFill", gpu_fill, "III", 0, 0 }, { "LowBuffer", low_buffer, "pI", 0, 0 },
    { "PartOf", part_of, "pII", 0, 0 }, { "Passing", passing, "pII", 0, 0 }, { "PlaceSum", place_sum, "L{by:Place}I{by:Wide}{by:Place}", 0, 0 },
    { "ByC", by_c, "_IIZz", 0, 0 }, { "VoidOut", void_out, "v{out:ptr}p{in:ptr*3}I", 0, 0 }, { "TextSize", text_size, "ISW", 0, 0 },
    { "ConstantText", text, "S", 0, 0 }, { "WideText", wide_text, "W", 0, 0 }, { "CallEvery", call_every, "lc", every, 0 },
    { "UseMaker", use_maker, "iOO", to_maker_and_thing, 0 }, { "CallAndLeave", call_and_leave, "IcpI{in:Item}", named, 0 },
    { "SumOnThreads", sum_on_threads, "lcp", summing, 0 }, { "CallNamed", call_named, "LpId", 0, 0 }, { "ByHand", by_hand, "iZZ", 0, 0 },
    { "IsNarrow", is_narrow, "I", 0, 0 }, { "MakeSignal", make_event, "k", 0, 0 }, { "WaitForHandle", wait_for, "ikI", 0, 0 },
    { "AsWindows", as_windows, "%dcidfldBf", windowed, 0 },
};
static const mbi_export others[] = { { "Added", added, "lll", 0, 0 } };
static const mbi_module modules[] = { { "mbiecho.dll", exports, sizeof exports / sizeof *exports, "3.1.4.1" }, { "mbiother.dll", others, 1, NULL } };
static mbi_status attach(const mbi_host *h) { host = h; return h->abi_version == MBI_ABI_VERSION && h->size >= sizeof(mbi_host) ? MBI_OK : MBI_FAILED; }
static void detach(void) { fprintf(stderr, "echo: detached\n"); }
__attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry(void) {
    static mbi_interface all[6];
    all[0] = thing_interface; all[1] = other_interface; all[2] = guest_interface; all[3] = maker_interface; all[4] = base_interface; all[5] = newer_interface;
    static mbi_bridge b = { MBI_ABI_VERSION, sizeof(mbi_bridge), "echo", "1.0", "AGPL-3.0-only", modules, 2, all, 6, attach, detach,
        structures_of, sizeof structures_of / sizeof *structures_of };
    return &b;
}
