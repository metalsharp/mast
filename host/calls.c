// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/calls.c: calls of Direct3D 11 that change nothing don't leave the program.
//
// Games set the same buffers, views and states again before nearly each draw, and each call costs the way to the engine and back. So the
// setters of ID3D11DeviceContext have some code of the program's own before their stubs, signatures/calls.s, which compares with a record of
// what the context has, and returns if it has just that. All that differs, and all that isn't certain, goes to the engine as before. The
// vtable stays as it is: a program that puts a function of its own there is called each time, and calls the same address as ever.
//
// The record is only written here, around the calls that do cross:
//
// - It is of one context, an immediate one. Deferred contexts have none.
// - While a call that may change something runs, the record counts for nothing, for the program's own code may run in it.
// - An object counts only once the context itself has given it back, see `certain`: then the context holds it, no other can have its address, and
//   it wasn't refused, as a view is of what is drawn to.
// - Keeping the record costs a call nearly as much as crossing does. So a kind of setter whose calls hardly ever repeat isn't in it for a
//   while, see `tire`.
// - Outputs take what the shaders read from away, and it is forgotten when they are set. ClearState, command lists and all functions that this
//   file doesn't know drop everything: `kinds` has those that don't.
// - A context that several threads may use at once (SetMultithreadProtected) has no record. Else Direct3D 11 leaves it to the program that only
//   one thread at a time has the context, and what that program does for it also lets the next thread see the record as it is.
//
// And draws wait for each other. Draw, DrawIndexed, DrawInstanced, DrawIndexedInstanced and Dispatch take nothing but numbers and give nothing
// back, so the code before their stubs writes them down in a list, and the next call that does cross takes them along, see `calls_draw`:
//
// - Every other function of a bridge makes the draws of the list first, on whichever thread it is called, and before it does anything else.
//   So the engine sees the order that the program made, a map, a flush or a present comes after what was drawn before it, and an object
//   that the program lets go is still there for the draws that were made with it. `calls_sight` has the few that don't: they can't tell.
// - All that a draw depends on is set by calls that cross, or that would have changed nothing. So the list needs no settings.
// - Each immediate context has a list of its own for good. Only the thread that has the context writes to it, and says that a line is there
//   once it is whole. Whoever makes the draws has `drawing`, and all others that cross meanwhile wait. So no thread of the program holds
//   anything that another waits for, though it may be stopped at any place.
// - A list has 64 lines. What a context draws after that crosses by itself, and takes them along.
//
// An engine that fails in a draw does so in the call that takes it along.
//
// MAST_CALLS=all lets every call go to the engine, and MAST_CALLS=draws each draw by itself.
#include "host/calls.h"

#ifndef MAST_IOS
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const char *name; const uint8_t *code; size_t size; } Setter;
#include "build/calls.h"

// The record's cells, as signatures/calls.s has them.
enum { CONTEXT, RING, HITS = 4, TOPOLOGY = 40, LAYOUT, RASTER, BLEND, FACTOR, MASK = 48, DEPTH, REF, INDEX, FORMAT, FIRST, SHADERS, VERTEX = 64, STRIDES = 96, OFFSETS = 128,
       VIEWPORTS = 160, SCISSORS = 257, BUFFERS = 336, SAMPLERS = 432, VIEWS = 528, AWAKE = 1296 };
// The setters' kinds, in the order of the numbers in calls.s: six of the kinds of shaders for each of the first four.
enum { SET_BUFFERS = 0, SET_SAMPLERS = 6, SET_VIEWS = 12, SET_SHADER = 18, SET_LAYOUT = 24, SET_RASTER, SET_TOPOLOGY, SET_DEPTH, SET_INDEX, SET_BLEND, SET_VIEWPORTS, SET_SCISSORS, SET_VERTEX, SETS };
static const char *const setters[SETS] = {
    "VSSetConstantBuffers", "PSSetConstantBuffers", "GSSetConstantBuffers", "HSSetConstantBuffers", "DSSetConstantBuffers", "CSSetConstantBuffers",
    "VSSetSamplers", "PSSetSamplers", "GSSetSamplers", "HSSetSamplers", "DSSetSamplers", "CSSetSamplers",
    "VSSetShaderResources", "PSSetShaderResources", "GSSetShaderResources", "HSSetShaderResources", "DSSetShaderResources", "CSSetShaderResources",
    "VSSetShader", "PSSetShader", "GSSetShader", "HSSetShader", "DSSetShader", "CSSetShader",
    "IASetInputLayout", "RSSetState", "IASetPrimitiveTopology", "OMSetDepthStencilState", "IASetIndexBuffer", "OMSetBlendState", "RSSetViewports", "RSSetScissorRects", "IASetVertexBuffers",
};
static const char *const draws[] = { "Draw", "DrawIndexed", "DrawInstanced", "DrawIndexedInstanced", "Dispatch" };
enum { DRAWS = sizeof draws / sizeof *draws };
// The method that says what a setter set is at a fixed place in every ID3D11DeviceContext: the order is the interface's on learn.microsoft.com.
static uint16_t getters[SETS];
static uint16_t type_slot;          // GetType's

int calls_on;
static uint64_t record;             // its address, below 4 GB for a 32-bit program
static uint64_t code, code_used;
static int off = -1;                // whether every call goes to the engine
static int grouping;                // whether draws wait for each other
// The context that the record is of, as the program has it and as native code has it.
static uint64_t owner, owner_native, owner_identity;
static int owner_windows;           // its methods have Windows' convention, see `%` in mbi.h
static uint64_t guard;              // who has SetMultithreadProtected(TRUE)
static uint32_t turn;               // goes on with each call that may change something
static int stale;                   // the record has to be emptied before it counts again
static uint32_t pending;            // the turn of a call that changes something, which began and hasn't ended
static int held;                    // a thread writes into the record, or gives it to another context
static uint32_t generation = 1;     // goes on when a context may be a new one at an old address
static uint32_t owners = 1;         // goes on when the record gets another context: who isn't the one may be the other by a second address
static uint16_t most[18];           // how many places of each array were ever in use
// A kind of setter whose calls hardly ever repeat isn't kept in the record for a while, and costs next to nothing then: `calls_sleep` is
// how many of its calls go by before it is looked at again.
int calls_sleep[SETS];
static uint32_t crossed[SETS], saved[SETS];     // since when it was last looked at: calls that crossed, and the count of those that didn't then
static int streak;                  // how many setters of another immediate context came one after the other

static const uint16_t cells[] = { SHADERS, SHADERS + 1, SHADERS + 2, SHADERS + 3, SHADERS + 4, SHADERS + 5, LAYOUT, RASTER, TOPOLOGY, DEPTH, INDEX, BLEND, VIEWPORTS, SCISSORS, VERTEX };    // from SET_SHADER on
static uint64_t have(int cell) { return bridge_narrow ? ((uint32_t *)record)[cell] : ((uint64_t *)record)[cell]; }
static void put(int cell, uint64_t v) { if (bridge_narrow) ((uint32_t *)record)[cell] = (uint32_t)v; else ((uint64_t *)record)[cell] = v; }
static void counts(uint64_t context) {
    if (bridge_narrow) __atomic_exchange_n((uint32_t *)record, (uint32_t)context, __ATOMIC_SEQ_CST); else __atomic_exchange_n((uint64_t *)record, context, __ATOMIC_SEQ_CST);
}
// All that isn't known has a value that no argument has.
#define UNKNOWN 1
// Only one thread at a time has the record and what says whose it is: a program may have a device for each of its threads. None waits for it,
// it does without the record then.
static int hold(void) { return !__atomic_exchange_n(&held, 1, __ATOMIC_ACQUIRE); }
static void let(void) { __atomic_store_n(&held, 0, __ATOMIC_RELEASE); }
// A call that is over, and only this one: another thread may have begun one since.
static void over(uint32_t its) { __atomic_compare_exchange_n(&pending, &its, 0, 0, __ATOMIC_RELEASE, __ATOMIC_RELAXED); }
static void drop(void) {
    __atomic_add_fetch(&turn, 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&stale, 1, __ATOMIC_SEQ_CST);
    counts(0);
}
static void forget(void) {
    __atomic_add_fetch(&generation, 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&owner, 0, __ATOMIC_SEQ_CST);
    drop();
}
static int first_of(int set) { return set < SET_SAMPLERS ? BUFFERS + 16 * set : set < SET_VIEWS ? SAMPLERS + 16 * (set - SET_SAMPLERS) : VIEWS + 128 * (set - SET_VIEWS); }
static void empty_places(int set) { for (int i = 0, at = first_of(set); i < most[set]; i++) put(at + i, UNKNOWN); most[set] = 0; }
static void empty_inputs(void) {
    for (int i = 0; i < 6; i++) empty_places(SET_VIEWS + i);
    for (int i = 0; i < 32; i++) put(VERTEX + i, UNKNOWN);
    put(INDEX, UNKNOWN);
}
static void no_ring(void);
static void empty(void) {
    for (int i = 0; i < SET_VIEWS; i++) empty_places(i);
    empty_inputs();
    for (int i = 0; i < 6; i++) put(SHADERS + i, UNKNOWN);
    put(LAYOUT, UNKNOWN), put(RASTER, UNKNOWN), put(BLEND, UNKNOWN), put(DEPTH, UNKNOWN);
    // No topology has this number, and no more than 16 viewports are compared.
    put(TOPOLOGY, 0xFFFFFFFF), put(VIEWPORTS, UNKNOWN << 16), put(SCISSORS, UNKNOWN << 16);
}

// What each function does.

static int begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static int among(const char *name, const char *const *list) { for (; *list; list++) if (!strcmp(name, *list)) return 1; return 0; }
// Methods of a context that leave its settings as they are.
static const char *const keeps[] = {
    "DrawAuto", "DrawIndexedInstancedIndirect", "DrawInstancedIndirect", "DispatchIndirect",
    "Map", "Unmap", "UpdateSubresource", "UpdateSubresource1", "CopyResource", "CopySubresourceRegion", "CopySubresourceRegion1", "CopyStructureCount", "ResolveSubresource",
    "Begin", "End", "GetData", "SetPredication", "ClearRenderTargetView", "ClearDepthStencilView", "ClearUnorderedAccessViewUint", "ClearUnorderedAccessViewFloat", "ClearView",
    "GenerateMips", "SetResourceMinLOD", "DiscardResource", "DiscardView", "DiscardView1", "Flush", "Flush1",
    "IsAnnotationEnabled", "SetMarkerInt", "BeginEventInt", "EndEvent", "SetPrivateData", "SetPrivateDataInterface", NULL };
static const char *const cuts[] = { "OMSetRenderTargets", "OMSetRenderTargetsAndUnorderedAccessViews", "CSSetUnorderedAccessViews", "SOSetTargets", NULL };
static const char *const unknown[] = { "QueryInterface", "AddRef", "Release", NULL };
static const char stages[6][3] = { "VS", "PS", "GS", "HS", "DS", "CS" };
// Sound and input, which come all the time from threads of their own, and have nothing of Direct3D's.
static int apart(const char *module) {
    static const char *const those[] = { "IAudio", "IMMDevice", "IXAudio2", "IDirectSound", "IDirectInput", "xaudio2", "xinput", "dsound", "winmm", "mmdevapi", "x3daudio", NULL };
    for (int i = 0; those[i]; i++) if (begins(module, those[i])) return 1;
    return 0;
}
uint8_t calls_kind(const char *module, const char *name) {
    if (!module || !name) return CALL_FORGETS;
    if (apart(module)) return CALL_KEEPS;
    if (begins(module, "ID3D11DeviceContext")) {
        for (int i = 0; i < SETS; i++) if (!strcmp(name, setters[i])) return CALL_SETS + i;
        for (int i = 0; i < DRAWS; i++) if (!strcmp(name, draws[i])) return CALL_DRAWS + i;
        if (among(name, unknown) || among(name, keeps) || begins(name, "Get") || (strlen(name) > 5 && begins(name + 2, "Get"))) return CALL_KEEPS;
        if (among(name, cuts)) return CALL_CUTS;
        for (int i = 0; i < 6; i++) if (begins(name, stages[i]) && !strcmp(name + 2, "SetConstantBuffers1")) return CALL_BUFFERS + i;
        return CALL_DROPS;
    }
    if (!strcmp(name, "SetMultithreadProtected")) return CALL_GUARDS;
    if (among(name, unknown)) return CALL_KEEPS;
    // A new context may be where another was.
    if (begins(module, "ID3D11Device")) return begins(name, "CreateDeferredContext") ? CALL_FORGETS : begins(name, "Create") || begins(name, "Check") || begins(name, "Get") || begins(name, "SetPrivateData") ? CALL_KEEPS : CALL_FORGETS;
    if (begins(module, "ID3D11Video")) return CALL_FORGETS;
    if (begins(module, "ID3D11") || begins(module, "ID3D10Multithread")) return begins(name, "Get") || begins(name, "SetPrivateData") || !strcmp(name, "Enter") || !strcmp(name, "Leave") ? CALL_KEEPS : CALL_FORGETS;
    if (begins(module, "IDXGI")) return begins(name, "Get") ? CALL_KEEPS : CALL_DROPS;
    if (begins(module, "ID3DUserDefinedAnnotation") || begins(module, "ID3D10Blob") || begins(module, "ID3DBlob")) return CALL_KEEPS;
    // Direct3D 12 has no Direct3D 11 context to change: what it does reaches one only through ID3D11On12Device, which is Direct3D 11's, or
    // through a call of the program's, which is seen by itself. Each of its calls made the record of a program that has both forget all.
    if (begins(module, "ID3D12")) return CALL_KEEPS;
    return CALL_FORGETS;
}

// Who could tell that draws are still to come. Making something new doesn't, nor does a context that others record with.
uint8_t calls_sight(const char *module, const char *name) {
    if (!module || !name) return SIGHT_ALL;
    if (!strcmp(name, "AddRef")) return SIGHT_NONE;
    if (apart(module)) return SIGHT_NONE;
    if (among(name, unknown)) return SIGHT_ALL;
    if (begins(module, "ID3D11DeviceContext")) return SIGHT_OWN;
    return begins(module, "ID3D11Device") && (begins(name, "Create") || begins(name, "Check")) ? SIGHT_NONE : SIGHT_ALL;
}

// What a Direct3D 12 program calls thousands of times for each frame, and what only writes down numbers and addresses: the recording of a
// command list, and views and their handles. Nothing of the program's is called from there. An object of the program's own as an argument is
// another matter, see call_direct in bridge.c, and so the types have to say where one could be. Direct3D 12's lists hold no references, so
// nothing goes away in these either, as in Direct3D 11's setters, whose last reference may be to something that tells the program of its end.
// AddRef only counts, while Release may end an object and what it holds.
// What a debug layer has to say could go to the program from anywhere, once it asked for that: QUIET_ENDS.
static const char *const quiet_lists[] = {
    "DrawInstanced", "DrawIndexedInstanced", "Dispatch", "IASetPrimitiveTopology", "IASetIndexBuffer", "IASetVertexBuffers", "RSSetViewports", "RSSetScissorRects",
    "OMSetBlendFactor", "OMSetStencilRef", "OMSetRenderTargets", "SetComputeRootDescriptorTable", "SetGraphicsRootDescriptorTable",
    "SetComputeRoot32BitConstant", "SetGraphicsRoot32BitConstant", "SetComputeRoot32BitConstants", "SetGraphicsRoot32BitConstants",
    "SetComputeRootConstantBufferView", "SetGraphicsRootConstantBufferView", "SetComputeRootShaderResourceView", "SetGraphicsRootShaderResourceView",
    "SetComputeRootUnorderedAccessView", "SetGraphicsRootUnorderedAccessView", NULL };
static const char *const quiet_lists_objects[] = { "SetPipelineState", "SetComputeRootSignature", "SetGraphicsRootSignature", NULL };
static const char *const quiet_devices[] = { "CreateConstantBufferView", "CreateSampler", "CopyDescriptors", "CopyDescriptorsSimple", "GetDescriptorHandleIncrementSize", NULL };
static const char *const quiet_devices_objects[] = { "CreateShaderResourceView", "CreateUnorderedAccessView", "CreateRenderTargetView", "CreateDepthStencilView", NULL };
uint8_t calls_quiet(const char *module, const char *name, const Types *types) {
    if (!module || !name) return QUIET_NOT;
    if (!strcmp(name, "RegisterMessageCallback")) return QUIET_ENDS;
    if (begins(module, "ID3D12") && !strcmp(name, "AddRef")) return QUIET;
    int object = types->count > 1 && types->a[1].kind == 'O';
    if (begins(module, "ID3D12GraphicsCommandList")) return among(name, quiet_lists) || (object && among(name, quiet_lists_objects)) ? QUIET : QUIET_NOT;
    if (begins(module, "ID3D12Device")) return among(name, quiet_devices) || (object && among(name, quiet_devices_objects)) ? QUIET : QUIET_NOT;
    return begins(module, "ID3D12Resource") && !strcmp(name, "GetGPUVirtualAddress") ? QUIET : QUIET_NOT;
}

// The code before the stubs.

static const Setter *setter_of(const Native *n) {
    if (n->call < CALL_SETS || off || bridge_arm || !record) return NULL;
    int draw = n->call >= CALL_DRAWS;
    if (draw && (!grouping || (n->types && (n->types->result != 'v' || n->types->count < 3 || n->types->count > 6)))) return NULL;
    const char *name = draw ? draws[n->call - CALL_DRAWS] : setters[n->call - CALL_SETS];
    const Setter *all = bridge_narrow ? calls32 : calls;
    size_t count = bridge_narrow ? sizeof calls32 / sizeof *calls32 : sizeof calls / sizeof *calls;
    for (size_t i = 0; i < count; i++) if (!strcmp(all[i].name, name)) return &all[i];
    return NULL;
}
size_t calls_before_stub(uint8_t *to, const Native *n, uint32_t number) {
    const Setter *s = setter_of(n);
    if (!s) return 0;
    if (!to) return s->size;
    memcpy(to, s->code, s->size);
    static const uint8_t place[8] = { 0xA5, 0x5A, 0xA5, 0x5A, 0xA5, 0x5A, 0xA5, 0x5A };
    uint64_t value = bridge_narrow ? record >> 16 : record;
    size_t size = bridge_narrow ? 2 : 8;
    for (size_t i = 0; i + size <= s->size; i++) if (!memcmp(to + i, place, size)) { memcpy(to + i, &value, size); i += size - 1; }
    static const uint8_t its[4] = { 0x5A, 0xC3, 0x5A, 0xC3 };
    if (n->call >= CALL_DRAWS) for (size_t i = 0; i + 4 <= s->size; i++) if (!memcmp(to + i, its, 4)) { memcpy(to + i, &number, 4); break; }
    return s->size;
}
void calls_ahead(void) {
    static pthread_mutex_t making = PTHREAD_MUTEX_INITIALIZER;
    if (__atomic_load_n(&off, __ATOMIC_ACQUIRE) >= 0) return;
    pthread_mutex_lock(&making);
    if (off < 0) {
        const char *how = getenv("MAST_CALLS"), *trace = getenv("MAST_TRACE");
        int no = bridge_arm || (how && !strcmp(how, "all")) || (trace && *trace);
        // A trace has every call that the program makes.
        if (!no) {
            record = mast_bridge_asks(ASK_ALLOCATE, 0x10000, 0, 0, 0);
            if (!bridge_narrow) code = mast_bridge_asks(ASK_STUBS, 0, 0, 0, 0);
            if (!record || record & 0xFFFF || (!bridge_narrow && !code)) no = 1; else { for (int i = 0; i < 18; i++) most[i] = i < SET_VIEWS ? 16 : 128; empty(); no_ring(); grouping = !(how && !strcmp(how, "draws")); }
        }
        __atomic_store_n(&off, no, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&making);
}
uint8_t *calls_room(const Native *n) {
    size_t size = calls_before_stub(NULL, n, 0);
    if (!size || !code) return NULL;
    size = (size + 16 + 15) & ~(size_t)15;
    if (code_used + size > 0x10000) return NULL;
    code_used += size;
    return (uint8_t *)code + code_used - size;
}

// The engine's own methods, whatever the program put into the vtable.

#if defined(__x86_64__)
#define ASKS(windows, result, types, f, ...) ((windows) ? ((result (__attribute__((ms_abi)) *)types)(f))(__VA_ARGS__) : ((result (*)types)(f))(__VA_ARGS__))
#else
#define ASKS(windows, result, types, f, ...) (((result (*)types)(f))(__VA_ARGS__))
#endif
static void let_go(uint64_t object, int windows) { ASKS(windows, uint32_t, (uint64_t), bridge_method(object, 2), object); }
static uint64_t native_of(uint64_t object) { return bridge_narrow ? bridge_proxied((uint32_t)object) : object; }
static uint64_t identity(uint64_t object, int windows) {
    static const uint8_t iid[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 };
    uint64_t it = 0;
    if (ASKS(windows, int32_t, (uint64_t, const uint8_t *, uint64_t *), bridge_method(object, 0), object, iid, &it) < 0 || !it) return 0;
    let_go(it, windows);
    return it;
}
// Where the methods are that say what is set, from the first context that is seen.
static int find_getters(void) {
    if (type_slot) return 1;
    const mbi_interface *of = bridge_named("ID3D11DeviceContext");
    if (!of) return 0;
    for (int i = 0; i < SETS; i++) {
        char name[40];
        strlcpy(name, setters[i], sizeof name);
        name[2] = 'G';
        for (uint32_t k = 0; k < of->method_count; k++) if (!strcmp(of->methods[k].name, name)) getters[i] = k;
        if (!getters[i]) return 0;
    }
    for (uint32_t k = 0; k < of->method_count; k++) if (!strcmp(of->methods[k].name, "GetType")) type_slot = k;
    return type_slot != 0;
}

// The lists of draws.

// As signatures/calls.s has it. A 32-bit program has the lower halves.
enum { LINES = 64, RINGS = 8 };
typedef struct Ring { uint64_t context, written, made, unused[5]; struct { uint32_t number, a[5], unused[2]; } line[LINES]; } Ring;
static uint64_t ring_of[RINGS];     // each list's context as the program has it, which stays
int calls_rings;                    // how many there are
static uint64_t drawing;            // the thread that makes draws of a list, or 0
static uintptr_t drawing_at;        // where its stack is
static Ring *ring(int i) { return (Ring *)(record + 0x4000 + (uint64_t)i * ((sizeof(Ring) + 63) & ~(size_t)63)); }
// The one behind the others is no context's.
static void no_ring(void) { ring(RINGS)->context = 1; put(RING, (uint64_t)ring(RINGS)); }
static void take_ring(uint64_t context) {
    int i = 0;
    while (i < calls_rings && (ring_of[i] != context || ring(i)->context != context)) i++;
    if (i == RINGS) { no_ring(); return; }
    if (i == calls_rings) { ring_of[i] = context; ring(i)->context = context; __atomic_store_n(&calls_rings, i + 1, __ATOMIC_SEQ_CST); }
    put(RING, (uint64_t)ring(i));
}
// Several threads may have the context from now on. A thread that is just writing a line writes it to a list that nobody uses again.
static void leave_rings(void) {
    no_ring();
    for (int i = 0; i < calls_rings; i++) __atomic_store_n(&ring(i)->context, 1, __ATOMIC_SEQ_CST);
}
static int waits(int i) { return __atomic_load_n((uint32_t *)&ring(i)->written, __ATOMIC_ACQUIRE) != __atomic_load_n((uint32_t *)&ring(i)->made, __ATOMIC_ACQUIRE); }
static __attribute__((noinline)) void make_draws(uint64_t me) {
    uint64_t none = 0;
    uintptr_t here = (uintptr_t)__builtin_frame_address(0);
    while (!__atomic_compare_exchange_n(&drawing, &none, me, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
        if (none == me) {
            // The program's code within one of these draws. Or one that never came back, whose stack is over.
            if (here < drawing_at) return;
            __atomic_store_n(&drawing, 0, __ATOMIC_RELEASE);
        } else sched_yield();
        none = 0;
    }
    drawing_at = here;
    // Only those that are there now: the program may go on drawing on another thread.
    for (int i = 0; i < calls_rings; i++) for (uint32_t end = __atomic_load_n((uint32_t *)&ring(i)->written, __ATOMIC_ACQUIRE), left = LINES; left && end != (uint32_t)ring(i)->made; left--) {
        Ring *r = ring(i);
        uint32_t made = (uint32_t)r->made, number = r->line[made % LINES].number, a[5];
        memcpy(a, r->line[made % LINES].a, sizeof a);
        Native *n = bridge_numbered(number);
        uint64_t object = native_of(ring_of[i]);
        // One that never comes back isn't made again.
        __atomic_store_n((uint32_t *)&r->made, made + 1, __ATOMIC_RELEASE);
        // It is the program's memory, so it may say anything.
        if (n && n->call >= CALL_DRAWS && object) {
            void *f = n->function ? n->function : (*(void ***)object)[n->slot];
            ASKS(n->types->windows, void, (uint64_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t), f, object, a[0], a[1], a[2], a[3], a[4]);
        }
    }
    __atomic_store_n(&drawing, 0, __ATOMIC_RELEASE);
}
// Whether a context is a deferred one, which only records. An immediate one may be one of ours by another address.
static int records(uint64_t context, int windows) {
    static __thread struct { uint64_t context; uint32_t generation; int records; } last;
    uint32_t now = __atomic_load_n(&generation, __ATOMIC_ACQUIRE);
    if (last.context == context && last.generation == now) return last.records;
    uint64_t object = native_of(context);
    if (!object || !type_slot) return 0;
    last.context = context;
    last.generation = now;
    return last.records = ASKS(windows, uint32_t, (uint64_t), bridge_method(object, type_slot), object) == 1;
}
void calls_draw(const Native *n, uint64_t first) {
    int rings = calls_rings, any = 0, own = 0;
    for (int i = 0; i < rings; i++) any |= waits(i), own |= ring_of[i] == first;
    if (!any && !__atomic_load_n(&drawing, __ATOMIC_ACQUIRE)) return;
    if (n->sight == SIGHT_OWN && !own && records(first, n->types->windows)) return;
    make_draws((uint64_t)pthread_self());
}

// Whether the program said that only one thread at a time uses the whole device (D3D11_CREATE_DEVICE_SINGLETHREADED). Then no other may make its
// draws. One that doesn't say counts as such.
static int one_thread(void) {
    const mbi_interface *context = bridge_named("ID3D11DeviceContext"), *of = bridge_named("ID3D11Device");
    uint32_t device_slot = 0, flags_slot = 0;
    for (uint32_t k = 0; context && k < context->method_count; k++) if (!strcmp(context->methods[k].name, "GetDevice")) device_slot = k;
    for (uint32_t k = 0; of && k < of->method_count; k++) if (!strcmp(of->methods[k].name, "GetCreationFlags")) flags_slot = k;
    if (!device_slot || !flags_slot) return 1;
    uint64_t device = 0;
    ASKS(owner_windows, void, (uint64_t, uint64_t *), bridge_method(owner_native, device_slot), owner_native, &device);
    if (!device) return 1;
    uint32_t flags = ASKS(owner_windows, uint32_t, (uint64_t), bridge_method(device, flags_slot), device);
    let_go(device, owner_windows);
    return flags & 1;
}

// Whether the record is of this context. Another one that is immediate gets it if it goes on alone.
static int mine(uint64_t context, const Native *n, int sets) {
    static __thread struct { uint64_t context; uint32_t generation, owners; int immediate; } last;
    if (context == __atomic_load_n(&owner, __ATOMIC_ACQUIRE)) { streak = 0; return 1; }
    int windows = n->types->windows;
    uint32_t whose = __atomic_load_n(&owners, __ATOMIC_ACQUIRE);
    if (last.context != context || last.owners != whose || last.generation != __atomic_load_n(&generation, __ATOMIC_ACQUIRE)) {
        uint64_t object = native_of(context);
        if (!object || !find_getters()) return 0;
        // The same context by another address would change what the record says unseen. While the record goes to another context, the identity
        // may still be of one that is gone, and this one be where that was.
        if (!hold()) { drop(); return 0; }
        int same = __atomic_load_n(&owner, __ATOMIC_ACQUIRE) && identity(object, windows) == owner_identity;
        let();
        if (same) { __atomic_store_n(&off, 1, __ATOMIC_SEQ_CST); drop(); return 0; }
        last.context = context;
        last.generation = generation;
        last.owners = whose;
        last.immediate = ASKS(windows, uint32_t, (uint64_t), bridge_method(object, type_slot), object) == 0;
    }
    if (!sets || !last.immediate || (owner && ++streak < 16)) return 0;
    if (!hold()) return 0;
    __atomic_store_n(&owner, 1, __ATOMIC_SEQ_CST);
    drop();
    owner_native = native_of(context);
    owner_identity = identity(owner_native, windows);
    owner_windows = windows;
    if (grouping && !one_thread()) take_ring(context); else no_ring();
    __atomic_store_n(&calls_on, 1, __ATOMIC_SEQ_CST);
    __atomic_add_fetch(&owners, 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&owner, context, __ATOMIC_SEQ_CST);
    let();
    return 1;
}

// Puts objects into the record that a call set, and asks the context for those that are new. What it gives back is certain.
static void certain(int set, int cell, uint32_t start, uint32_t count, const uint64_t *objects) {
    int open = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint64_t had = have(cell + i), now = objects[i];
        if (had == now) continue;
        if (!now) { put(cell + i, 0); continue; }
        open = 1;
        put(cell + i, now | 1);
    }
    if (!open) return;
    uint64_t got[CALL_MOST] = {0};
    uint32_t a[32], b[32];
    float four[4];
    void *f = bridge_method(owner_native, getters[set]);
    if (set < SET_SHADER) ASKS(owner_windows, void, (uint64_t, uint32_t, uint32_t, uint64_t *), f, owner_native, start, count, got);
    else if (set == SET_VERTEX) ASKS(owner_windows, void, (uint64_t, uint32_t, uint32_t, uint64_t *, uint32_t *, uint32_t *), f, owner_native, start, count, got, a, b);
    else if (set < SET_LAYOUT) ASKS(owner_windows, void, (uint64_t, uint64_t *, uint64_t *, uint32_t *), f, owner_native, got, NULL, NULL);
    else if (set == SET_LAYOUT || set == SET_RASTER) ASKS(owner_windows, void, (uint64_t, uint64_t *), f, owner_native, got);
    else if (set == SET_DEPTH) ASKS(owner_windows, void, (uint64_t, uint64_t *, uint32_t *), f, owner_native, got, a);
    else if (set == SET_INDEX) ASKS(owner_windows, void, (uint64_t, uint64_t *, uint32_t *, uint32_t *), f, owner_native, got, a, b);
    else if (set == SET_BLEND) ASKS(owner_windows, void, (uint64_t, uint64_t *, float *, uint32_t *), f, owner_native, got, four, a);
    for (uint32_t i = 0; i < count; i++) {
        if (objects[i] && got[i] == native_of(objects[i])) put(cell + i, objects[i]);
        if (got[i]) let_go(got[i], owner_windows);
    }
}

// The program's arguments, before the call: it may write over them as soon as the engine has them.
static uint64_t pointer_at(uint64_t list, uint32_t i) { return bridge_narrow ? ((uint32_t *)list)[i] : ((uint64_t *)list)[i]; }
static int take(Crossing *c, int set, const uint64_t *v) {
    if (set < SET_SHADER || set == SET_VERTEX) {
        uint32_t room = set < SET_SAMPLERS ? 14 : set < SET_VIEWS ? 16 : set < SET_SHADER ? 128 : 32;
        c->start = (uint32_t)v[1];
        c->count = (uint32_t)v[2];
        if (!c->count) return 1;
        if (c->start >= room || c->count > room - c->start || !v[3]) return 0;
        for (uint32_t i = 0; i < c->count; i++) c->values[i] = pointer_at(v[3], i);
        if (set != SET_VERTEX) return 1;
        if (!v[4] || !v[5]) return 0;
        memcpy(c->more, (void *)v[4], 4 * c->count);
        memcpy(c->more + 32, (void *)v[5], 4 * c->count);
        return 1;
    }
    c->values[0] = v[1];
    if (set < SET_LAYOUT) return !(uint32_t)v[3];
    if (set == SET_DEPTH) c->more[0] = (uint32_t)v[2];
    if (set == SET_INDEX) c->more[0] = (uint32_t)v[2], c->more[1] = (uint32_t)v[3];
    if (set == SET_BLEND) {
        static const float ones[4] = { 1, 1, 1, 1 };
        memcpy(c->more, v[2] ? (void *)v[2] : ones, 16);
        c->more[4] = (uint32_t)v[3];
    }
    if (set == SET_VIEWPORTS || set == SET_SCISSORS) {
        c->count = (uint32_t)v[1];
        if (!c->count || c->count > 16 || !v[2]) return 0;
        memcpy(c->more, (void *)v[2], c->count * (set == SET_VIEWPORTS ? 24 : 16));
    }
    return 1;
}
static void write_down(const Crossing *c, int set) {
    if (set < SET_SHADER) {
        if (most[set] < c->start + c->count) most[set] = c->start + c->count;
        certain(set, first_of(set) + c->start, c->start, c->count, c->values);
        return;
    }
    switch (set) {
    case SET_VERTEX:
        for (uint32_t i = 0; i < c->count; i++) put(STRIDES + c->start + i, c->more[i]), put(OFFSETS + c->start + i, c->more[32 + i]);
        certain(set, VERTEX + c->start, c->start, c->count, c->values);
        return;
    case SET_TOPOLOGY: put(TOPOLOGY, (uint32_t)c->values[0]); return;
    case SET_VIEWPORTS: case SET_SCISSORS: {
        int cell = set == SET_VIEWPORTS ? VIEWPORTS : SCISSORS;
        put(cell, c->count);
        for (uint32_t i = 0; i < c->count * (set == SET_VIEWPORTS ? 6 : 4); i++) put(cell + 1 + i, c->more[i]);
        return;
    }
    case SET_LAYOUT: certain(set, LAYOUT, 0, 1, c->values); return;
    case SET_RASTER: certain(set, RASTER, 0, 1, c->values); return;
    case SET_DEPTH: put(REF, c->more[0]); certain(set, DEPTH, 0, 1, c->values); return;
    case SET_INDEX: put(FORMAT, c->more[0]); put(FIRST, c->more[1]); certain(set, INDEX, 0, 1, c->values); return;
    case SET_BLEND: for (int i = 0; i < 4; i++) put(FACTOR + i, c->more[i]); put(MASK, c->more[4]); certain(set, BLEND, 0, 1, c->values); return;
    default: certain(set, SHADERS + set - SET_SHADER, 0, 1, c->values); return;
    }
}

// After a call that crossed: whether as many stay in the program is looked at after each 32.
static void tire(int set) {
    if (!crossed[set]++) { put(AWAKE + set, 1); saved[set] = (uint32_t)have(HITS + set); return; }
    if (crossed[set] < 32) return;
    crossed[set] = 0;
    if ((uint32_t)have(HITS + set) - saved[set] >= 32) return;
    put(AWAKE + set, 0);
    if (set < SET_SHADER) empty_places(set); else put(cells[set - SET_SHADER], UNKNOWN << (set == SET_VIEWPORTS || set == SET_SCISSORS || set == SET_TOPOLOGY ? 16 : 0));
    if (set == SET_VERTEX) for (int i = 0; i < 32; i++) put(VERTEX + i, UNKNOWN);
    __atomic_store_n(&calls_sleep[set], 2048, __ATOMIC_RELAXED);
}

void calls_begin(Crossing *c, const Native *n, const uint64_t *arguments) {
    c->what = c->turn = 0;
    // The lists of draws are there even if the record is given up.
    if (n->call == CALL_GUARDS && (uint32_t)arguments[1] && record) leave_rings();
    if (__atomic_load_n(&off, __ATOMIC_ACQUIRE)) return;
    switch (n->call) {
    case CALL_FORGETS: if (calls_on) forget(); c->what = CALL_FORGETS + 1; return;
    case CALL_GUARDS:
        // With two that say so it stays as it is for good.
        if ((uint32_t)arguments[1]) { if (guard && guard != arguments[0]) __atomic_store_n(&off, 1, __ATOMIC_SEQ_CST); guard = arguments[0]; }
        else if (guard == arguments[0]) guard = 0;
        if (calls_on) forget();
        return;
    }
    if (n->call == CALL_DROPS && !begins(n->module, "ID3D11DeviceContext")) { if (calls_on) drop(); c->what = CALL_DROPS; return; }
    if (__atomic_load_n(&guard, __ATOMIC_ACQUIRE) || !mine(arguments[0], n, n->call >= CALL_SETS)) return;
    c->what = n->call;
    // What an earlier call did that never came back, because the program went on elsewhere, isn't known. Or this is one in another.
    c->turn = __atomic_add_fetch(&turn, 1, __ATOMIC_SEQ_CST);
    if (__atomic_exchange_n(&pending, c->turn, __ATOMIC_SEQ_CST)) stale = 1;
    if (n->call >= CALL_SETS && !take(c, n->call - CALL_SETS, arguments)) c->what = CALL_DROPS;
    if (__atomic_load_n(&owner, __ATOMIC_SEQ_CST) != arguments[0]) { c->what = 0; over(c->turn); return; }
    if (bridge_narrow) *(uint32_t *)record = 0; else *(uint64_t *)record = 0;
}
void calls_end(Crossing *c, const uint64_t *arguments) {
    if (!c->what) return;
    if (c->what == CALL_FORGETS + 1) { if (calls_on) forget(); return; }
    // The record is still this context's if nothing came in between, and nobody gives it to another while it is held.
    // Once all calls go to the engine nobody keeps the record any more, so a call that began before must not make it count.
    int has = c->what != CALL_DROPS && !__atomic_load_n(&off, __ATOMIC_SEQ_CST) && hold();
    if (!has || __atomic_load_n(&turn, __ATOMIC_SEQ_CST) != c->turn) { if (calls_on) drop(); if (has) let(); over(c->turn); return; }
    if (__atomic_load_n(&stale, __ATOMIC_RELAXED)) { stale = 0; empty(); }
    // Another thread's call may have sent this kind to sleep since this one began: then the next ones aren't seen, and the record has none.
    if (c->what >= CALL_SETS) { if (!__atomic_load_n(&calls_sleep[c->what - CALL_SETS], __ATOMIC_RELAXED)) { write_down(c, c->what - CALL_SETS); tire(c->what - CALL_SETS); } }
    else if (c->what == CALL_CUTS) empty_inputs();
    else empty_places(SET_BUFFERS + c->what - CALL_BUFFERS);
    counts(arguments[0]);
    // Another thread's call that may change something came in between.
    if (__atomic_load_n(&turn, __ATOMIC_SEQ_CST) != c->turn) drop();
    let();
    over(c->turn);
}
#endif
