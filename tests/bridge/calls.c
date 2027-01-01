// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Which calls of a Direct3D 11 context reach the engine, see host/calls.c: with context.c, which counts them. A call that changes nothing
// may stay away after the first few, and with the word "all" as argument none does. Draws may wait for the next call, and with "all" or "draws"
// none does. All others have to arrive, and in the end each getter says what was set last.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct Thing Thing;
typedef struct Context Context;
#include "context.h"
struct Thing { struct { int32_t (WINAPI *QueryInterface)(Thing *, const void *, void **); uint32_t (WINAPI *AddRef)(Thing *), (WINAPI *Release)(Thing *); int32_t (WINAPI *SetMultithreadProtected)(Thing *, int32_t); } *v; };
struct Context { struct {
#define M(result, name, types, arguments) result (WINAPI *name) arguments;
    METHODS
#undef M
} *v; };
__declspec(dllimport) Context *WINAPI TheContext(uint32_t type);
__declspec(dllimport) Thing *WINAPI TheThing(uint32_t i), *WINAPI TheLock(void), *WINAPI TheSound(void);
__declspec(dllimport) int32_t WINAPI Arrived(void), WINAPI Nothing(void);
__declspec(dllimport) uint32_t WINAPI Drawn(void);
__declspec(dllimport) uint64_t WINAPI Counter(void);
__declspec(dllimport) Context *WINAPI Passing(void);
__declspec(dllimport) int32_t WINAPI Dispatched(Context *c), WINAPI Late(void);
__declspec(dllimport) void WINAPI Refuse(Thing *a), WINAPI Between(void (WINAPI *f)(void));

typedef struct List List;
struct List { struct { int32_t (WINAPI *QueryInterface)(List *, const void *, void **); uint32_t (WINAPI *AddRef)(List *), (WINAPI *Release)(List *);
    void (WINAPI *DrawInstanced)(List *, uint32_t, uint32_t, uint32_t, uint32_t), (WINAPI *SetPipelineState)(List *, Thing *), (WINAPI *RSSetViewports)(List *, uint32_t, const float *);
    uint32_t (WINAPI *Listed)(List *); } *v; };
typedef struct Queue Queue;
struct Queue { struct { int32_t (WINAPI *QueryInterface)(Queue *, const void *, void **); uint32_t (WINAPI *AddRef)(Queue *), (WINAPI *Release)(Queue *);
    int32_t (WINAPI *RegisterMessageCallback)(Queue *, void (WINAPI *)(uint32_t)); } *v; };
__declspec(dllimport) List *WINAPI TheList(void);
__declspec(dllimport) Queue *WINAPI TheQueue(void);

static Context *c;
static Thing *t[8];
static int wrong, all, each;
static void check(int right, const char *what, int a, int b) { if (!right) { wrong++; printf("wrong: %s (%d, %d)\n", what, a, b); fflush(stdout); } }
// How many of 100 equal calls arrive: all, or a few.
static void few(int n, const char *what) { check(all ? n == 100 : n >= 1 && n <= 2, what, n, 0); }
static void every(int n, int wanted, const char *what) { check(n == wanted, what, n, wanted); }

static const uint32_t strides[4] = { 4, 8, 12, 16 }, offsets[4] = { 0, 4, 8, 12 };
static const float factor[4] = { 1, 0.5f, 0, 1 }, ports[12] = { 0, 0, 8, 8, 0, 1, 1, 1, 4, 4, 0, 1 };
static const int32_t rects[8] = { 0, 0, 8, 8, 1, 1, 4, 4 };
// Every setter, by its number, with one of two values.
enum { SETTERS = 33 };
static void set(Context *c, int which, int value) {
    Thing *list[4] = { t[value], NULL, t[1 - value], t[value] };
    typedef void (WINAPI *Places)(Context *, uint32_t, uint32_t, Thing *const *);
    typedef void (WINAPI *Shader)(Context *, Thing *, void *, uint32_t);
#define PLACES(S) c->v->S##SetConstantBuffers, c->v->S##SetSamplers, c->v->S##SetShaderResources,
#define SHADER(S) c->v->S##SetShader,
    const Places places[18] = { STAGES(PLACES) };
    const Shader shaders[6] = { STAGES(SHADER) };
    if (which < 18) places[which](c, 3, 4, list);
    else if (which < 24) shaders[which - 18](c, t[value], NULL, 0);
    else switch (which) {
    case 24: c->v->IASetInputLayout(c, t[value]); break;
    case 25: c->v->RSSetState(c, t[value]); break;
    case 26: c->v->IASetPrimitiveTopology(c, 4 + value); break;
    case 27: c->v->OMSetDepthStencilState(c, t[value], 7 + value); break;
    case 28: c->v->IASetIndexBuffer(c, t[value], 42, 16 * value); break;
    case 29: c->v->OMSetBlendState(c, t[value], value ? factor : NULL, 0xFFFFFFFF); break;
    case 30: c->v->RSSetViewports(c, 1 + value, ports); break;
    case 31: c->v->RSSetScissorRects(c, 1 + value, rects); break;
    case 32: c->v->IASetVertexBuffers(c, 2, 4, list, strides, value ? offsets : strides); break;
    }
}
static int is(Context *c, int which, int value) {
    Thing *list[4] = { t[value], NULL, t[1 - value], t[value] }, *got[4] = { 0 };
    typedef void (WINAPI *Places)(Context *, uint32_t, uint32_t, Thing **);
    typedef void (WINAPI *Shader)(Context *, Thing **, void *, uint32_t *);
#define PLACES_OF(S) c->v->S##GetConstantBuffers, c->v->S##GetSamplers, c->v->S##GetShaderResources,
#define SHADER_OF(S) c->v->S##GetShader,
    const Places places[18] = { STAGES(PLACES_OF) };
    const Shader shaders[6] = { STAGES(SHADER_OF) };
    uint32_t a = 0, b = 0, st[4] = { 0 }, of[4] = { 0 };
    float f[96] = { 0 };
    int32_t r[64] = { 0 };
    int right = 1;
    if (which < 18) { places[which](c, 3, 4, got); right = !memcmp(got, list, sizeof list); }
    else if (which < 24) shaders[which - 18](c, got, NULL, NULL);
    else switch (which) {
    case 24: c->v->IAGetInputLayout(c, got); break;
    case 25: c->v->RSGetState(c, got); break;
    case 26: c->v->IAGetPrimitiveTopology(c, &a); return a == 4u + value;
    case 27: c->v->OMGetDepthStencilState(c, got, &a); right = a == 7u + value; break;
    case 28: c->v->IAGetIndexBuffer(c, got, &a, &b); right = a == 42 && b == 16u * value; break;
    case 29: c->v->OMGetBlendState(c, got, f, &a); right = a == 0xFFFFFFFF && f[1] == (value ? 0.5f : 1); break;
    case 30: c->v->RSGetViewports(c, &a, f); return a == 1u + value && !memcmp(f, ports, 24 * a);
    case 31: c->v->RSGetScissorRects(c, &a, r); return a == 1u + value && !memcmp(r, rects, 16 * a);
    case 32: c->v->IAGetVertexBuffers(c, 2, 4, got, st, of); right = !memcmp(got, list, sizeof list) && !memcmp(st, strides, 16) && !memcmp(of, value ? offsets : strides, 16); break;
    }
    for (int i = 0; i < 4; i++) if (got[i]) got[i]->v->Release(got[i]);
    return right && got[0] == t[value];
}

// A setter whose calls all change something isn't looked at for a while, and one that repeats is again after this.
static void wake(int which) { for (int i = 0; i < 2100; i++) set(c, which, 0); }

static void (WINAPI *before)(Context *, uint32_t, uint32_t, Thing *const *);
static int seen;
static void WINAPI hook(Context *c, uint32_t start, uint32_t count, Thing *const *list) { seen++; before(c, start, count, list); }
static void WINAPI in_the_middle(void) { set(c, 24, 1); set(c, 0, 1); }
static void WINAPI same_place(void) { for (int i = 0; i < 3; i++) set(c, 0, 0); }

// Draws of every kind, and what context.c makes of them.
static uint32_t expected, topology;
static void draw(int i) {
    uint32_t a = i * 7 + 1, b = i & 15, d = i * 3, e = i & 63, f = i;
    uint32_t it[5][6] = { { 0, a, b }, { 1, a, b, (uint32_t)-i }, { 2, a, b, d, e }, { 3, a, b, d, (uint32_t)-i, f }, { 4, a, b, d } }, *of = it[i % 5];
    switch (i % 5) {
    case 0: c->v->Draw(c, a, b); break;
    case 1: c->v->DrawIndexed(c, a, b, -i); break;
    case 2: c->v->DrawInstanced(c, a, b, d, e); break;
    case 3: c->v->DrawIndexedInstanced(c, a, b, d, -i, f); break;
    case 4: c->v->Dispatch(c, a, b, d); break;
    }
    for (int k = 0; k < 6; k++) expected = expected * 31 + of[k];
    expected = expected * 31 + topology;
}
static void topologies(uint32_t t) { topology = t; c->v->IASetPrimitiveTopology(c, t); }
static void same_draws(const char *what, int n) { uint32_t got = Drawn(); check(got == expected, what, n, 0); expected = 0; }
static volatile LONG stop;
static HANDLE go, done;
// Lets objects go and asks for things, as a loader's thread does.
static DWORD WINAPI another(void *p) { (void)p; while (!stop) { t[7]->v->AddRef(t[7]); t[7]->v->Release(t[7]); Nothing(); } return 0; }
// The engine's own count, which a 64-bit program can read without a call.
static volatile const int *counter;
static DWORD WINAPI lets_go(void *p) { WaitForSingleObject(go, INFINITE); t[6]->v->Release(t[6]); *(int *)p = counter ? *counter : 0; SetEvent(done); return 0; }
static void draws(void) {
    if (sizeof(void *) == 8) counter = (const int *)(uintptr_t)Counter();
    wake(26);
    topologies(4);
    Arrived(), Drawn();
    for (int i = 0; i < 40; i++) draw(i);
    if (counter) check(*counter == (each ? 40 : 0), "draws that wait", *counter, 0);
    every(Arrived(), 40, "draws");
    same_draws("40 draws", 0);
    // More than there is room for, with everything else in between.
    for (int i = 0; i < 1000; i++) draw(i);
    same_draws("1000 draws", 0);
    for (int i = 0; i < 3000; i++) { if (i % 7 == 0) topologies(1 + i % 5); if (i % 11 == 0) topologies(topology); if (i % 13 == 0) c->v->OMSetRenderTargets(c, 0, NULL, NULL); draw(i); }
    same_draws("draws and settings", 0);
    // Another thread lets something go: the draws are made before that.
    int there = 0;
    go = CreateEventW(NULL, FALSE, FALSE, NULL), done = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE thread = CreateThread(NULL, 0, lets_go, &there, 0, NULL);
    t[6]->v->AddRef(t[6]);
    Arrived();
    for (int i = 0; i < 10; i++) draw(i);
    SetEvent(go);
    WaitForSingleObject(done, INFINITE);
    if (counter) check(there == 10, "draws before another thread's Release", there, 10);
    WaitForSingleObject(thread, INFINITE);
    same_draws("draws beside another thread", 0);
    HANDLE threads[2];
    for (int k = 0; k < 2; k++) threads[k] = CreateThread(NULL, 0, another, NULL, 0, NULL);
    for (int i = 0; i < 200000; i++) { if (i % 9 == 0) topologies(1 + i % 5); draw(i); }
    same_draws("draws while other threads call", 0);
    stop = 1;
    WaitForMultipleObjects(2, threads, TRUE, INFINITE);
    // A deferred context doesn't wait, and its draws aren't the other's.
    Context *deferred = TheContext(1);
    Arrived();
    for (int i = 0; i < 10; i++) deferred->v->Draw(deferred, 1, 2);
    if (counter) check(*counter == 10, "a deferred context's draws", *counter, 10);
    Drawn(), expected = 0;
    // Several threads may have the context.
    Thing *lock = TheLock();
    lock->v->SetMultithreadProtected(lock, 1);
    Arrived();
    for (int i = 0; i < 10; i++) draw(i);
    if (counter) check(*counter == 10, "draws while several threads may have the context", *counter, 10);
    lock->v->SetMultithreadProtected(lock, 0);
    same_draws("and their order", 0);
    wake(26), wake(0);
    topologies(4);
    Arrived();
    for (int i = 0; i < 10; i++) draw(i);
    if (counter) check(*counter == (each ? 10 : 0), "draws when that is over", *counter, 0);
    same_draws("and the order of these", 0);
}

static DWORD WINAPI goes_on(void *none) { wake(0); for (int i = 0; i < 4; i++) set(c, 0, 0); return (DWORD)(ULONG_PTR)none; }
// Direct3D 12's lists, whose calls go to the engine by a shorter way. It ends with the first call of RegisterMessageCallback, whose function gets
// a TEB and may call what it likes.
static uint32_t told, told_last;
static NT_TIB *block;
static NT_TIB *my_block(void) { return ((NT_TIB *)NtCurrentTeb())->Self; }
static void WINAPI hears(uint32_t n) { if (my_block() == block && GetCurrentThreadId() && TlsGetValue(0) == NULL && Nothing() == 0) told++; SetLastError(n); told_last = GetLastError(); }
static uint32_t record(List *l) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < 2000; i++) {
        l->v->DrawInstanced(l, i, 2, 3, 4); n = n * 31 + i + 4 + 9 + 16;
        l->v->SetPipelineState(l, t[i & 7]); n = n * 31 + (i & 7);
        l->v->RSSetViewports(l, 2, ports); for (int k = 0; k < 12; k++) n = n * 31 + (uint32_t)ports[k];
    }
    return n;
}
static void lists(void) {
    List *l = TheList();
    uint32_t n = record(l);
    check(l->v->Listed(l) == n, "a command list", 0, 0);
    // A 32-bit program's function has to have types.
    if (sizeof(void *) == 4) return;
    Queue *q = TheQueue();
    block = my_block();
    q->v->RegisterMessageCallback(q, hears);
    n = 0;
    for (uint32_t i = 0; i < 200; i++) { l->v->DrawInstanced(l, i, 2, 3, 4); n = n * 31 + i + 4 + 9 + 16; }
    check(l->v->Listed(l) == n && told == 200, "a command list with messages", (int)told, 200);
    l->v->DrawInstanced(l, 1, 0, 0, 0);
    check(told_last == l->v->Listed(l), "the last message", (int)told_last, 1);
    q->v->RegisterMessageCallback(q, NULL);
}

// Threads that each make a context of their own, use it and let it go, as programs with several devices do. What the others do meanwhile
// changes nothing of it: each setting is what was set last, each dispatch arrives there, and none is asked for anything once it is gone.
static LONG lost, other_setting;
static DWORD WINAPI passes(void *of) {
    static const int which[] = { 0, 5, 17, 23, 26 };
    for (int i = 0; i < 1500; i++) {
        Context *mine = Passing();
        int made = 0;
        for (int k = 0; k < 24; k++) {
            int at = which[k % 5], value = (k / 5 + (int)(intptr_t)of) & 1;
            for (int again = 0; again < 6; again++) set(mine, at, value);
            if (!is(mine, at, value)) InterlockedIncrement(&other_setting);
            if (k % 3 == 0) { mine->v->Dispatch(mine, 1, 1, 1); made++; }
        }
        if (Dispatched(mine) != made) InterlockedIncrement(&lost);
        mine->v->Release(mine);
    }
    return 0;
}
static void several(void) {
    HANDLE threads[4];
    for (int i = 0; i < 4; i++) threads[i] = CreateThread(NULL, 0, passes, (void *)(intptr_t)i, 0, NULL);
    WaitForMultipleObjects(4, threads, TRUE, INFINITE);
    for (int i = 0; i < 4; i++) CloseHandle(threads[i]);
    every(Late(), 0, "calls of a context that is gone");
    every(lost, 0, "contexts of several threads that miss a dispatch");
    every(other_setting, 0, "settings of several threads' contexts that are not what was set");
}

int main(int count, char **given) {
    all = count > 1 && !strcmp(given[1], "all");
    each = count > 1;
    c = TheContext(0);
    for (int i = 0; i < 8; i++) t[i] = TheThing(i);
    char what[80];
    for (int which = 0; which < SETTERS; which++) {
        wake(which);
        Arrived();
        for (int i = 0; i < 100; i++) set(c, which, 0);
        sprintf(what, "setter %d again and again", which);
        few(Arrived(), what);
        // Each that changes something arrives.
        for (int i = 0; i < 100; i++) set(c, which, i & 1);
        sprintf(what, "setter %d with two values in turn", which);
        every(Arrived(), 100, what);
        for (int value = 1; value >= 0; value--) { set(c, which, value); set(c, which, value); set(c, which, value); check(is(c, which, value), "a getter's answer", which, value); }
        // Calls that take it away, after which the same one has to arrive, and draws, which don't.
        static const struct { const char *name; int cuts; } calls[] = { { "Draw", 0 }, { "ClearState", 1 }, { "SomethingNew", 1 }, { "Nothing", 1 }, { "OMSetRenderTargets", 2 }, { "VSSetConstantBuffers1", 3 } };
        for (int k = 0; k < 6; k++) {
            wake(which);
            Arrived();
            for (int i = 0; i < 4; i++) set(c, which, 0);
            for (int i = 0; i < 100; i++) {
                Thing *other = t[2];
                switch (k) {
                case 0: c->v->Draw(c, 3, 0); break;
                case 1: c->v->ClearState(c); break;
                case 2: c->v->SomethingNew(c); break;
                case 3: Nothing(); break;
                case 4: c->v->OMSetRenderTargets(c, 0, NULL, NULL); break;
                case 5: c->v->VSSetConstantBuffers1(c, 3, 1, &other, strides, strides); break;
                }
                set(c, which, 0);
            }
            int n = Arrived() - (k == 3 ? 0 : 100), needed = calls[k].cuts == 1 || (calls[k].cuts == 2 && which < 18 && which % 3 == 2) || (calls[k].cuts == 3 && !which);
            sprintf(what, "setter %d after %s", which, calls[k].name);
            check(needed || all ? n >= 101 && n <= 104 : n <= 104, what, n, needed);
            if (!needed && !all && calls[k].cuts == 0) check(n <= 4, what, n, needed);
            check(is(c, which, 0), what, 1, 1);
        }
    }
    // One that the context doesn't take is asked for each time.
    Refuse(t[0]);
    for (int which = 0; which < SETTERS; which++) {
        if (which == 26 || which == 30 || which == 31) continue;
        Arrived();
        for (int i = 0; i < 100; i++) set(c, which, 0);
        sprintf(what, "setter %d with what is refused", which);
        every(Arrived(), 100, what);
    }
    Refuse(NULL);
    // A deferred context has every call, and its calls change nothing here.
    Context *deferred = TheContext(1);
    wake(0);
    Arrived();
    for (int i = 0; i < 4; i++) set(c, 0, 0);
    int first = 0;
    for (int i = 0; i < 100; i++) { set(deferred, 0, 1); set(c, 0, 0); }
    first = Arrived();
    check(all ? first == 204 : first >= 101 && first <= 104, "a deferred context beside the other", first, 0);
    check(is(c, 0, 0) && is(deferred, 0, 1), "each context has its own", 0, 0);
    // The program's code in the middle of a call.
    for (int i = 0; i < 20; i++) {
        for (int k = 0; k < 3; k++) { set(c, 24, 0); set(c, 0, 0); }
        if (i % 4 == 0) { wake(24); wake(0); wake(5); }
        Between(in_the_middle);
        set(c, 5, i & 1);
        check(is(c, 24, 1) && is(c, 0, 1), "what the program sets in the middle of a call", i, 0);
        set(c, 24, 0); set(c, 0, 0);
        check(is(c, 24, 0) && is(c, 0, 0), "and what it sets afterwards", i, 0);
        // The call that goes on has the last word.
        Between(same_place);
        set(c, 0, 1);
        check(is(c, 0, 1), "a call goes on after another to the same place", i, 0);
        for (int k = 0; k < 3; k++) set(c, 0, 0);
        check(is(c, 0, 0), "and the next one counts", i, 0);
    }
    // Sound has nothing to do with it.
    Thing *sound = TheSound();
    wake(0);
    Arrived();
    for (int i = 0; i < 100; i++) { sound->v->SetMultithreadProtected(sound, i); set(c, 0, 0); }
    few(Arrived(), "calls with some of the sound's in between");
    // Nor has Direct3D 12.
    List *twelve = TheList();
    float port[6] = { 1, 2, 3, 4, 0, 1 };
    wake(0);
    Arrived();
    for (int i = 0; i < 100; i++) { twelve->v->RSSetViewports(twelve, 1, port); set(c, 0, 0); }
    few(Arrived(), "calls with some of Direct3D 12's in between");
    twelve->v->Listed(twelve);
    // A method of the program's own in the vtable sees every call.
    DWORD was;
    for (int round = 0; round < 2; round++) {
        for (int i = 0; i < 4; i++) set(c, 0, 0);
        check(VirtualProtect(&c->v->VSSetConstantBuffers, sizeof(void *), PAGE_READWRITE, &was), "a vtable can be written to", 0, 0);
        before = c->v->VSSetConstantBuffers;
        c->v->VSSetConstantBuffers = hook;
        VirtualProtect(&c->v->VSSetConstantBuffers, sizeof(void *), was, &was);
        seen = 0;
        for (int i = 0; i < 100; i++) set(c, 0, 0);
        every(seen, 100, "calls that a hook sees");
        set(c, 0, 1);
        check(is(c, 0, 1), "what the hook passes on", 0, 0);
        VirtualProtect(&c->v->VSSetConstantBuffers, sizeof(void *), PAGE_READWRITE, &was);
        c->v->VSSetConstantBuffers = before;
        VirtualProtect(&c->v->VSSetConstantBuffers, sizeof(void *), was, &was);
    }
    // Several threads may have the context: every call arrives, until that is over.
    Thing *lock = TheLock();
    lock->v->SetMultithreadProtected(lock, 1);
    Arrived();
    for (int i = 0; i < 100; i++) set(c, 0, 0);
    every(Arrived(), 100, "calls while several threads may have the context");
    lock->v->SetMultithreadProtected(lock, 0);
    wake(0);
    Arrived();
    for (int i = 0; i < 100; i++) set(c, 0, 0);
    few(Arrived(), "calls when that is over");
    draws();
    several();
    // The same context by another address, which this thread saw while no context had the record, and another thread went on with the first:
    // what is set there counts too.
    Nothing();
    Context *other = TheContext(2);
    other->v->OMSetRenderTargets(other, 0, NULL, NULL);
    HANDLE thread = CreateThread(NULL, 0, goes_on, NULL, 0, NULL);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    set(other, 0, 1);
    set(c, 0, 0);
    check(is(c, 0, 0), "what is set after the same context's other address was used", 0, 0);
    // Counts and places that no context has go to it as they are, and none of them is read here.
    c->v->PSSetShaderResources(c, 0, 0, NULL);
    c->v->PSSetShaderResources(c, 5, 0, NULL);
    lists();
    printf("calls: %d wrong\n", wrong);
    fflush(stdout);
    return wrong != 0;
}
