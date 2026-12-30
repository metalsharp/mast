// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A bridge with something that looks like a Direct3D 11 context to Mast and counts the calls that arrive: for host/calls.c. It draws nothing.
#include <string.h>
#include <unistd.h>

#include "../../include/mbi.h"

typedef struct Thing { const void *const *v; int count; } Thing;
struct Now;
typedef struct Context { const void *const *v; uint32_t type; struct Now *now; int count; } Context;
#include "context.h"

static int arrived;
static Thing *refused;              // no context takes this one
static void (*between)(void);       // the program's, called in the middle of the next call that sets something
static Thing things[8];
static struct Now {
    Thing *buffers[6][14], *samplers[6][16], *views[6][128], *shaders[6], *layout, *raster, *depth, *index, *blend, *vertex[32];
    uint32_t topology, ref, format, offset, mask, ports, rects, strides[32], offsets[32];
    float factor[4], port[96];
    int32_t rect[64];
    int dispatched;
} now[2];
#define NOW (*c->now)

static void meanwhile(void) { void (*f)(void) = between; between = 0; if (f) f(); }
static void put(Thing **to, Thing *a) { arrived++; *to = a == refused ? 0 : a; }
static void puts_all(Thing **to, uint32_t start, uint32_t count, Thing *const *list) { arrived++; meanwhile(); for (uint32_t i = 0; i < count; i++) to[start + i] = list[i] == refused ? 0 : list[i]; }
static void gives(Thing *const *from, uint32_t start, uint32_t count, Thing **list) { for (uint32_t i = 0; i < count; i++) { list[i] = from[start + i]; if (list[i]) list[i]->count++; } }
static void give(Thing *a, Thing **to) { gives(&a, 0, 1, to); }

static Context *one(Context *c);
// A context that comes and goes takes a while for some of its answers, as engines do, so that other threads come in between.
static void slowly(Context *c) { static int calls; if (c->count && __atomic_fetch_add(&calls, 1, __ATOMIC_RELAXED) % 4 == 0) usleep(20); }
static int32_t QueryInterface(Context *c, const void *iid, void **out) { (void)iid; *out = one(c); return 0; }
static uint32_t AddRef(Context *c) { return c->count ? __atomic_add_fetch(&c->count, 1, __ATOMIC_SEQ_CST) : 2; }
static uint32_t Release(Context *c);
#define STAGE(S, i) \
    static void S##SetConstantBuffers(Context *c, uint32_t start, uint32_t count, Thing *const *list) { puts_all(NOW.buffers[i], start, count, list); } \
    static void S##SetSamplers(Context *c, uint32_t start, uint32_t count, Thing *const *list) { puts_all(NOW.samplers[i], start, count, list); } \
    static void S##SetShaderResources(Context *c, uint32_t start, uint32_t count, Thing *const *list) { puts_all(NOW.views[i], start, count, list); } \
    static void S##SetShader(Context *c, Thing *a, void *instances, uint32_t count) { (void)instances, (void)count; put(&NOW.shaders[i], a); } \
    static void S##GetConstantBuffers(Context *c, uint32_t start, uint32_t count, Thing **list) { slowly(c); gives(NOW.buffers[i], start, count, list); } \
    static void S##GetSamplers(Context *c, uint32_t start, uint32_t count, Thing **list) { gives(NOW.samplers[i], start, count, list); } \
    static void S##GetShaderResources(Context *c, uint32_t start, uint32_t count, Thing **list) { gives(NOW.views[i], start, count, list); } \
    static void S##GetShader(Context *c, Thing **a, void *instances, uint32_t *count) { (void)instances, (void)count; give(NOW.shaders[i], a); }
STAGE(VS, 0) STAGE(PS, 1) STAGE(GS, 2) STAGE(HS, 3) STAGE(DS, 4) STAGE(CS, 5)
static void IASetInputLayout(Context *c, Thing *a) { put(&NOW.layout, a); }
static void IAGetInputLayout(Context *c, Thing **a) { give(NOW.layout, a); }
static void RSSetState(Context *c, Thing *a) { put(&NOW.raster, a); }
static void RSGetState(Context *c, Thing **a) { give(NOW.raster, a); }
static void IASetPrimitiveTopology(Context *c, uint32_t t) { arrived++; NOW.topology = t; }
static void IAGetPrimitiveTopology(Context *c, uint32_t *t) { *t = NOW.topology; }
static void OMSetDepthStencilState(Context *c, Thing *a, uint32_t ref) { put(&NOW.depth, a); NOW.ref = ref; }
static void OMGetDepthStencilState(Context *c, Thing **a, uint32_t *ref) { give(NOW.depth, a); *ref = NOW.ref; }
static void IASetIndexBuffer(Context *c, Thing *a, uint32_t format, uint32_t offset) { put(&NOW.index, a); NOW.format = format; NOW.offset = offset; }
static void IAGetIndexBuffer(Context *c, Thing **a, uint32_t *format, uint32_t *offset) { give(NOW.index, a); *format = NOW.format; *offset = NOW.offset; }
static void OMSetBlendState(Context *c, Thing *a, const float *factor, uint32_t mask) {
    static const float ones[4] = { 1, 1, 1, 1 };
    put(&NOW.blend, a);
    memcpy(NOW.factor, factor ? factor : ones, 16);
    NOW.mask = mask;
}
static void OMGetBlendState(Context *c, Thing **a, float *factor, uint32_t *mask) { give(NOW.blend, a); memcpy(factor, NOW.factor, 16); *mask = NOW.mask; }
static void RSSetViewports(Context *c, uint32_t count, const float *list) { arrived++; NOW.ports = count; memcpy(NOW.port, list, 24 * count); }
static void RSGetViewports(Context *c, uint32_t *count, float *list) { *count = NOW.ports; memcpy(list, NOW.port, 24 * NOW.ports); }
static void RSSetScissorRects(Context *c, uint32_t count, const int32_t *list) { arrived++; NOW.rects = count; memcpy(NOW.rect, list, 16 * count); }
static void RSGetScissorRects(Context *c, uint32_t *count, int32_t *list) { *count = NOW.rects; memcpy(list, NOW.rect, 16 * NOW.rects); }
static void IASetVertexBuffers(Context *c, uint32_t start, uint32_t count, Thing *const *list, const uint32_t *strides, const uint32_t *offsets) {
    puts_all(NOW.vertex, start, count, list);
    memcpy(NOW.strides + start, strides, 4 * count);
    memcpy(NOW.offsets + start, offsets, 4 * count);
}
static void IAGetVertexBuffers(Context *c, uint32_t start, uint32_t count, Thing **list, uint32_t *strides, uint32_t *offsets) {
    gives(NOW.vertex, start, count, list);
    memcpy(strides, NOW.strides + start, 4 * count);
    memcpy(offsets, NOW.offsets + start, 4 * count);
}
static uint32_t GetType(Context *c) { slowly(c); return c->type; }
// The draws, with what they were given and the topology that was set, in one number that their order changes too.
static uint32_t drawn;
static void drew(Context *c, uint32_t kind, uint32_t a, uint32_t b, uint32_t d, uint32_t e, uint32_t f) {
    uint32_t all[] = { kind, a, b, d, e, f, NOW.topology };
    for (int i = 0; i < 7; i++) drawn = drawn * 31 + all[i];
    arrived++;
}
static void Draw(Context *c, uint32_t count, uint32_t start) { drew(c, 0, count, start, 0, 0, 0); }
static void DrawIndexed(Context *c, uint32_t count, uint32_t start, int32_t base) { drew(c, 1, count, start, base, 0, 0); }
static void DrawInstanced(Context *c, uint32_t count, uint32_t instances, uint32_t start, uint32_t first) { drew(c, 2, count, instances, start, first, 0); }
static void DrawIndexedInstanced(Context *c, uint32_t count, uint32_t instances, uint32_t start, int32_t base, uint32_t first) { drew(c, 3, count, instances, start, base, first); }
static void Dispatch(Context *c, uint32_t x, uint32_t y, uint32_t z) { drew(c, 4, x, y, z, 0, 0); NOW.dispatched++; }
static void GetDevice(Context *c, Thing **device);
static uint32_t Drawn(void) { uint32_t n = drawn; drawn = 0; return n; }
static const int *Counter(void) { return &arrived; }
static void OMSetRenderTargets(Context *c, uint32_t count, void *list, void *depth) { (void)count, (void)list, (void)depth; arrived++; memset(NOW.views, 0, sizeof NOW.views); }
static void ClearState(Context *c) { arrived++; memset(&NOW, 0, sizeof NOW); }
static void VSSetConstantBuffers1(Context *c, uint32_t start, uint32_t count, Thing *const *list, const uint32_t *first, const uint32_t *constants) { (void)first, (void)constants; puts_all(NOW.buffers[0], start, count, list); }
static void SomethingNew(Context *c) { arrived++; memset(&NOW, 0, sizeof NOW); }

static int32_t thing_query(Thing *a, const void *iid, void **out) { (void)iid; a->count++; *out = a; return 0; }
static uint32_t thing_more(Thing *a) { return ++a->count; }
static uint32_t thing_less(Thing *a) { return --a->count; }
static const void *const thing_table[] = { thing_query, thing_more, thing_less };
static const mbi_function thing_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 } };
static const mbi_interface interfaces[7];
#define thing interfaces[0]
#define context interfaces[1]
#define lock interfaces[2]
static const void *const to_thing[] = { &thing };

#define M(result, name, types, arguments) { #name, types, to_thing },
static const mbi_function methods[] = { METHODS };
#undef M
#define M(result, name, types, arguments) (const void *)name,
static const void *table[] = { METHODS };
#undef M
static const void *const to_context[] = { &context };
// The object by which a program says that several threads have the context.
static int32_t set_protected(void *self, int32_t on) { (void)self; return on; }
static const void *const lock_table[] = { thing_query, thing_more, thing_less, set_protected };
static Thing lock_object = { lock_table, 1 };
static const mbi_function lock_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 }, { "SetMultithreadProtected", "ipi", 0 } };
static const void *const to_lock[] = { &lock };
// Something of the sound's.
static const mbi_function sound_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 }, { "SetVolume", "ipi", 0 } };
static const void *const to_sound[] = { &interfaces[4] };
static int32_t set_volume(void *self, int32_t to) { (void)self; return to + 1; }
static const void *const sound_table[] = { thing_query, thing_more, thing_less, set_volume };
static Thing sound_object = { sound_table, 1 };
static Thing *TheSound(void) { return &sound_object; }

// A command list of Direct3D 12, whose calls Mast makes in a shorter way as they call nothing of the program's, until the program asked for
// messages. This one has a message for each draw then, whose function comes without types, as Mast sees a call of such a one only by
// the switch that the shorter way does without.
static uint32_t listed;
static void (*message)(uint32_t);
static void list_draw(void *self, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { (void)self; listed = listed * 31 + a + 2 * b + 3 * c + 4 * d; if (message) message(listed); }
static void list_state(void *self, Thing *state) { (void)self; listed = listed * 31 + (uint32_t)(state - things); }
static void list_ports(void *self, uint32_t count, const float *all) { (void)self; for (uint32_t i = 0; i < count * 6; i++) listed = listed * 31 + (uint32_t)all[i]; }
static uint32_t Listed(void *self) { (void)self; uint32_t n = listed; listed = 0; return n; }
static const void *const list_table[] = { thing_query, thing_more, thing_less, list_draw, list_state, list_ports, Listed };
static Thing list_object = { list_table, 1 };
static const mbi_function list_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 }, { "DrawInstanced", "vpIIII", 0 },
    { "SetPipelineState", "vpO", to_thing }, { "RSSetViewports", "vpIp", 0 }, { "Listed", "Ip", 0 } };
static const void *const to_list[] = { &interfaces[5] };
static Thing *TheList(void) { return &list_object; }
static int32_t RegisterMessageCallback(void *self, void (*f)(uint32_t)) { (void)self; message = f; return 0; }
static const void *const queue_table[] = { thing_query, thing_more, thing_less, RegisterMessageCallback };
static Thing queue_object = { queue_table, 1 };
static const mbi_function queue_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 }, { "RegisterMessageCallback", "ipp", 0 } };
static const void *const to_queue[] = { &interfaces[6] };
static Thing *TheQueue(void) { return &queue_object; }

// Its device, which only says that several threads may use it.
static uint32_t GetCreationFlags(void *self) { (void)self; return 0; }
static const void *const device_table[] = { thing_query, thing_more, thing_less, GetCreationFlags };
static Thing device_object = { device_table, 1 };
static void GetDevice(Context *c, Thing **device) { slowly(c); device_object.count++; *device = &device_object; }
static const mbi_function device_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 }, { "GetCreationFlags", "Ip", 0 } };

// The third is the first by another address, as engines have it that make an object for each interface.
static Context contexts[3] = { { table, 0, &now[0], 0 }, { table, 1, &now[1], 0 }, { table, 0, &now[0], 0 } };
// Contexts that come and go, and the places are used again. Each call of one that is gone counts, as with an engine it would be of memory
// that isn't there any more.
static Context passing[8];
static struct Now passing_now[8];
static int taken[8], late;
static uint32_t too_late(Context *c) { (void)c; __atomic_add_fetch(&late, 1, __ATOMIC_SEQ_CST); return 0; }
static const void *gone[sizeof table / sizeof *table];
static Context *one(Context *c) { if (!c->count) return &contexts[c->type]; __atomic_add_fetch(&c->count, 1, __ATOMIC_SEQ_CST); return c; }
static uint32_t Release(Context *c) {
    if (!c->count) return 1;
    int left = __atomic_sub_fetch(&c->count, 1, __ATOMIC_SEQ_CST);
    if (!left) { __atomic_store_n(&c->v, gone, __ATOMIC_SEQ_CST); __atomic_store_n(&taken[c - passing], 0, __ATOMIC_SEQ_CST); }
    return left;
}
static Context *Passing(void) {
    for (int i = 0;; i = (i + 1) % 8) if (!__atomic_exchange_n(&taken[i], 1, __ATOMIC_SEQ_CST)) {
        memset(&passing_now[i], 0, sizeof *passing_now);
        passing[i].type = 0, passing[i].now = &passing_now[i], passing[i].count = 1;
        __atomic_store_n(&passing[i].v, table, __ATOMIC_SEQ_CST);
        return &passing[i];
    }
}
static int32_t Dispatched(Context *c) { return NOW.dispatched; }
static int32_t Late(void) { return __atomic_load_n(&late, __ATOMIC_SEQ_CST); }
static Context *TheContext(uint32_t type) { return &contexts[type]; }
static Thing *TheThing(uint32_t i) { things[i].v = thing_table; things[i].count++; return &things[i]; }
static Thing *TheLock(void) { return &lock_object; }
static const char *const names[] = {
#define M(result, name, types, arguments) #name,
    METHODS
#undef M
};
static int32_t Arrived(void) { int n = arrived; arrived = 0; (void)names; return n; }
static void Refuse(Thing *a) { refused = a; }
static void Between(void (*f)(void)) { between = f; }
static int32_t Nothing(void) { return 0; }

static const void *const callback[] = { "v" };
static const mbi_export exports[] = {
    { "TheContext", (void *)TheContext, "OI", to_context, 0 }, { "TheThing", (void *)TheThing, "OI", to_thing, 0 }, { "TheLock", (void *)TheLock, "O", to_lock, 0 },
    { "Refuse", (void *)Refuse, "vO", to_thing, 0 }, { "Between", (void *)Between, "vc", callback, 0 }, { "Nothing", (void *)Nothing, "i", 0, 0 }, { "Arrived", (void *)Arrived, "i", 0, 0 },
    { "Drawn", (void *)Drawn, "I", 0, 0 }, { "Counter", (void *)Counter, "L", 0, 0 }, { "TheSound", (void *)TheSound, "O", to_sound, 0 },
    { "TheList", (void *)TheList, "O", to_list, 0 }, { "TheQueue", (void *)TheQueue, "O", to_queue, 0 },
    { "Passing", (void *)Passing, "O", to_context, 0 }, { "Dispatched", (void *)Dispatched, "iO", to_context, 0 }, { "Late", (void *)Late, "i", 0, 0 },
};
static const mbi_module modules[] = { { "mbicontext.dll", exports, sizeof exports / sizeof *exports, 0 } };
static const mbi_interface interfaces[7] = {
    { { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x72 }, "ID3D11Buffer", thing_methods, 3 },
    { { 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x72 }, "ID3D11DeviceContext", methods, sizeof methods / sizeof *methods },
    { { 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x72 }, "ID3D11Multithread", lock_methods, 4 },
    { { 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x72 }, "ID3D11Device", device_methods, 4 },
    { { 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x72 }, "IAudioTest", sound_methods, 4 },
    { { 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x72 }, "ID3D12GraphicsCommandList", list_methods, 7 },
    { { 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x72 }, "ID3D12InfoQueue1", queue_methods, 4 },
};
static mbi_status attach(const mbi_host *host) { (void)host; for (size_t i = 0; i < sizeof gone / sizeof *gone; i++) gone[i] = (const void *)too_late; return MBI_OK; }
static const mbi_bridge bridge = { MBI_ABI_VERSION, sizeof(mbi_bridge), "context", "1", "AGPL-3.0-only", modules, 1, interfaces, 7, attach, 0 };
__attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry(void) { return &bridge; }
