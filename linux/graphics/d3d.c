// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Direct3D for Linux programs, by the engines that Windows programs have too, Mullion and D3DMetal. Linux has no Direct3D of its own: programs
// that use it bring DXVK's and VKD3D-Proton's libraries for Linux, whose names and conventions library.py's have. An object of an engine's is
// used directly: the program reads its table and calls a method by the Mac's address, where the translator stops, see `method_at`. Two things
// aren't as in Windows: wchar_t has 32 bits, and a window is what SDL or GLFW calls one, see `window_of`.
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include "graphics.h"
#include "../../cpu/state.h"
#define COUNT(a) (sizeof(a) / sizeof *(a))
enum { NOT_THERE = (int)0x80004001 };       // E_NOTIMPL

// == Interfaces ==

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;     // of all tables here. They are read without it
enum { INTERFACES = 4096 };
struct scope { const mbi_bridge *bridge; const mbi_interface *by_iid[INTERFACES]; };
static struct scope scopes[BRIDGES];
static const mbi_function unknown_methods[] = {{"QueryInterface", "ipqQ", 0}, {"AddRef", "Ip", 0}, {"Release", "Ip", 0}};
static const mbi_interface unknown = {{0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46}, "IUnknown", unknown_methods, 3};

static size_t hash(uint64_t a) { return (size_t)((a ^ a >> 29) * 0x9E3779B97F4A7C15ull >> 32); }
static size_t hash_iid(const uint8_t *iid) { uint64_t a, b; memcpy(&a, iid, 8), memcpy(&b, iid + 8, 8); return hash(a ^ b * 31); }
static const mbi_interface *interface_of(const struct scope *s, const uint8_t *iid) {
    const mbi_interface *of;
    for (size_t i = hash_iid(iid) % INTERFACES; (of = __atomic_load_n(&s->by_iid[i], __ATOMIC_ACQUIRE)); i = (i + 1) % INTERFACES) if (!memcmp(of->iid, iid, 16)) return of;
    return &unknown;        // whatever it is, it has these three
}
static const mbi_interface *named(const struct scope *s, const char *name, size_t length) {
    for (size_t i = 0; i < s->bridge->interface_count; i++) {
        const mbi_interface *of = &s->bridge->interfaces[i];
        if (strlen(of->name) == length && !memcmp(of->name, name, length)) return of;
    }
    return NULL;
}
void d3d_bridge(int which, const mbi_bridge *bridge) {
    struct scope *s = &scopes[which];
    pthread_mutex_lock(&lock);
    s->bridge = bridge;
    for (size_t k = 0; k < bridge->interface_count && k < INTERFACES / 2; k++) {
        size_t i = hash_iid(bridge->interfaces[k].iid) % INTERFACES;
        while (s->by_iid[i]) i = (i + 1) % INTERFACES;
        __atomic_store_n(&s->by_iid[i], &bridge->interfaces[k], __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&lock);
}

// == What a function gives and takes beyond numbers ==

enum { NOTHING, TEXT, ADAPTER, OUTPUT, HANDLE_OUT, REFUSED };
struct out { uint8_t argument, how, counted; const mbi_interface *of; };     // how: 'o' one, 'q' of the IID in argument `counted`, '*', '@' and '=' as in mbi.h
struct shape { const struct scope *scope; uint8_t count, special, argument, gives; uint16_t rest; const mbi_interface *result; struct out outs[8]; };

static bool begins(const char *text, const char *with) { return !strncmp(text, with, strlen(with)); }
static void specials(struct shape *s, const char *of, const char *name) {
    static const struct { const char *of, *name; uint8_t special, argument; uint16_t rest; } all[] = {
        // Structures that begin with text, of 128 letters and of 32, and what follows it.
        {"IDXGIAdapter", "GetDesc", ADAPTER, 1, 48}, {"IDXGIAdapter", "GetDesc1", ADAPTER, 1, 56}, {"IDXGIAdapter", "GetDesc2", ADAPTER, 1, 64},
        {"IDXGIAdapter", "GetDesc3", ADAPTER, 1, 64}, {"IDXGIOutput", "GetDesc", OUTPUT, 1, 32}, {"IDXGIOutput", "GetDesc1", OUTPUT, 1, 88},
        {"ID3D12", "SetName", TEXT, 1}, {"ID3DUserDefinedAnnotation", "BeginEvent", TEXT, 1}, {"ID3DUserDefinedAnnotation", "SetMarker", TEXT, 1},
        {"ID3D11DeviceContext", "SetMarkerInt", TEXT, 1}, {"ID3D11DeviceContext", "BeginEventInt", TEXT, 1}, {"ID3D12PipelineLibrary", "StorePipeline", TEXT, 1},
        {"ID3D12PipelineLibrary", "LoadGraphicsPipeline", TEXT, 1}, {"ID3D12PipelineLibrary", "LoadComputePipeline", TEXT, 1}, {"ID3D12PipelineLibrary", "LoadPipeline", TEXT, 1},
        {"ID3D12StateObjectProperties", "GetShaderIdentifier", TEXT, 1}, {"ID3D12StateObjectProperties", "GetShaderStackSize", TEXT, 1},
        {"", "D3DPERF_BeginEvent", TEXT, 1}, {"", "D3DPERF_SetMarker", TEXT, 1}, {"", "D3DPERF_SetRegion", TEXT, 1},
        {"IDXGISwapChain", "GetFrameLatencyWaitableObject", HANDLE_OUT},
        // Names are deep inside of these.
        {"ID3D12Device", "CreateStateObject", REFUSED}, {"ID3D12Device", "AddToStateObject", REFUSED}, {"ID3D12Device", "OpenSharedHandleByName", REFUSED},
    };
    for (size_t i = 0; i < COUNT(all); i++) if (begins(of, all[i].of) && !strcmp(name, all[i].name)) s->special = all[i].special, s->argument = all[i].argument, s->rest = all[i].rest;
}
// NULL if there is nothing.
static const struct shape *shape_of(const struct scope *scope, const char *types, const void *const *refs, const char *of, const char *name) {
    struct shape s = {.scope = scope};
    uint8_t argument = 0, iid = 0;
    int ref = 0;
    while (*types == '_' || *types == '%') types++;
    s.gives = (uint8_t)*types++;
    if (s.gives == 'O') s.result = refs ? refs[ref] : NULL, ref++;
    for (const char *c = types; *c; c++, argument++) {
        struct out o = {argument};
        switch (*c) {
        case 's': while (*c != ';') c++; break;
        case 'q': iid = argument; break;
        case 'O': case 'c': ref++; break;
        case 'o': o.how = 'o', o.of = refs ? refs[ref] : NULL, ref++; break;
        case 'Q': o.how = 'q', o.counted = iid; break;
        case '{': {
            const char *end = strchr(c, '}'), *colon = strchr(c, ':'), *star = memchr(c, '*', (size_t)(end - c)), *stop = star ? star : end;
            o.of = !begins(c, "{in:") && !begins(c, "{by:") ? named(scope, colon + 1, (size_t)(stop - colon - 1)) : NULL;
            if (o.of) {
                o.how = star ? star[1] == '@' || star[1] == '=' ? (uint8_t)star[1] : '*' : 'o';
                if (star) o.counted = (uint8_t)atoi(star + (o.how == '*' ? 1 : 2));
            }
            c = end;
        }
        }
        if (o.how && s.count < COUNT(s.outs)) s.outs[s.count++] = o;
    }
    specials(&s, of, name);
    if (!s.count && !s.special && s.gives != 'O') return NULL;
    struct shape *made = malloc(sizeof s);
    *made = s;
    return made;
}

// == Methods, by their addresses ==

enum { METHODS = 1 << 16, TABLES = 1 << 13 };
struct method { uint64_t at; struct entry entry; };
static struct method *methods[METHODS];
static struct table { uint64_t at; const mbi_interface *of; const struct scope *scope; } tables[TABLES];
static size_t method_count, table_count;

static struct method *find(uint64_t at) {
    struct method *m;
    for (size_t i = hash(at) % METHODS; (m = __atomic_load_n(&methods[i], __ATOMIC_ACQUIRE)); i = (i + 1) % METHODS) if (m->at == at) return m;
    return NULL;
}
static bool is_program(uint64_t at) { return at < 1ull << 32 || (at >= 0x200000000000 && at < 0x600000000000); }
// With the lock.
static void add_methods(const struct table *t) {
    for (uint32_t k = 0; k < t->of->method_count && method_count < METHODS / 2; k++) {
        const mbi_function *f = &t->of->methods[k];
        uint64_t at = ((const uint64_t *)t->at)[k];
        // The program's own, which hooks a method.
        if (!at || is_program(at) || find(at) || !f->types) continue;
        struct method *m = calloc(1, sizeof *m);
        m->at = at, m->entry.name = f->name;
        m->entry.shape = shape_of(t->scope, f->types, f->refs, t->of->name, f->name);
        if (!entry_set(&m->entry, (void *)at, f->types)) { say("a method with the types %s, %s of %s, can't be called", f->types, f->name, t->of->name); free(m); continue; }
        size_t i = hash(at) % METHODS;
        while (methods[i]) i = (i + 1) % METHODS;
        __atomic_store_n(&methods[i], m, __ATOMIC_RELEASE);
        method_count++;
    }
}
// The program has this object from now on, by this interface.
static void see(const struct scope *scope, uint64_t object, const mbi_interface *of) {
    if (!object || object & 7) return;
    if (!of) of = &unknown;
    uint64_t table = *(uint64_t *)object;
    if (is_program(table)) return;
    const mbi_interface *there;
    size_t i = hash(table ^ (uint64_t)of) % TABLES;
    for (; (there = __atomic_load_n(&tables[i].of, __ATOMIC_ACQUIRE)); i = (i + 1) % TABLES) if (there == of && tables[i].at == table) return;
    pthread_mutex_lock(&lock);
    for (; tables[i].of; i = (i + 1) % TABLES) if (tables[i].of == of && tables[i].at == table) break;
    if (!tables[i].of && table_count < TABLES - 1) {
        struct table t = {table, of, scope};
        add_methods(&t);
        tables[i].at = table, tables[i].scope = scope;
        __atomic_store_n(&tables[i].of, of, __ATOMIC_RELEASE);
        table_count++;
    }
    pthread_mutex_unlock(&lock);
}
const struct entry *method_at(uint64_t at) {
    struct method *m = find(at);
    if (m) return &m->entry;
    // An engine may put another function into a table later, as D3DMetal's bridge does for textures that are shared.
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < TABLES; i++) if (tables[i].of) add_methods(&tables[i]);
    pthread_mutex_unlock(&lock);
    m = find(at);
    return m ? &m->entry : NULL;
}

// == Around a call ==

static uint16_t *narrowed(const uint32_t *text) {
    size_t n = 0, to = 0;
    while (text[n]) n++;
    uint16_t *made = malloc((2 * n + 1) * 2);
    for (size_t i = 0; i < n; i++) {
        if (text[i] < 0x10000) made[to++] = (uint16_t)text[i];
        else made[to++] = (uint16_t)(0xD7C0 + (text[i] >> 10)), made[to++] = (uint16_t)(0xDC00 | (text[i] & 0x3FF));
    }
    made[to] = 0;
    return made;
}
// What was there before the call, and after it. `v` has the arguments, of which this may change some. False: the call isn't made.
bool d3d_before(const struct shape *s, uint64_t *v, uint64_t kept[2]) {
    kept[0] = kept[1] = 0;
    if (s->special == REFUSED) {
        static bool said;
        if (!said) said = true, say("a program wants a state object of Direct3D 12's, for ray tracing or work graphs, which Linux programs don't get yet");
        return false;
    }
    if (s->special < TEXT || s->special > OUTPUT || !v[s->argument]) return true;
    kept[0] = v[s->argument];
    kept[1] = s->special == TEXT ? (uint64_t)narrowed((const uint32_t *)v[s->argument]) : (uint64_t)calloc(1, 1024);
    v[s->argument] = kept[1];
    return true;
}
uint64_t d3d_after(const struct shape *s, const uint64_t *v, const uint64_t kept[2], uint64_t result) {
    bool good = s->gives != 'i' || (int32_t)result >= 0;
    if (kept[1]) {
        if (good && s->special != TEXT) {
            const uint16_t *from = (const uint16_t *)kept[1];
            uint32_t *to = (uint32_t *)kept[0], letters = s->special == ADAPTER ? 128 : 32;
            for (uint32_t i = 0; i < letters; i++) to[i] = from[i];
            memcpy(to + letters, from + letters, s->rest);
        }
        free((void *)kept[1]);
    }
    if (s->special == HANDLE_OUT) return handle_out(result);
    if (s->gives == 'O') see(s->scope, result, s->result);
    if (!good) return result;
    for (int i = 0; i < s->count; i++) {
        const struct out *o = &s->outs[i];
        const uint64_t *at = (const uint64_t *)v[o->argument];
        if (!at) continue;
        uint32_t n = o->how == '*' ? (uint32_t)v[o->counted] : o->how == '=' ? o->counted : o->how == '@' ? v[o->counted] ? *(const uint32_t *)v[o->counted] : 0 : 1;
        const mbi_interface *of = o->how == 'q' ? v[o->counted] ? interface_of(s->scope, (const uint8_t *)v[o->counted]) : NULL : o->of;
        for (uint32_t k = 0; k < n; k++) {
            // S_FALSE may mean that nothing was written, and what is there is anything.
            if (s->gives == 'i' && (int32_t)result && (is_program(at[k]) || at[k] & 7 || !linux_calls->allow(at[k], 0))) continue;
            see(s->scope, at[k], of);
        }
    }
    return result;
}

// == The libraries' own functions ==

bool d3d_resolve(struct entry *e) {
    const char *n = e->name;
    const char *module = begins(n, "D3D12") ? "d3d12.dll" : begins(n, "D3D11") ? "d3d11.dll" : begins(n, "D3D10Core") ? "d3d10core.dll" : begins(n, "D3D10") ? "d3d10_1.dll"
        : strstr(n, "DXGI") ? "dxgi.dll" : "d3d9.dll";
    const mbi_module *m = module_of(module);
    int which = bridge_of(module);
    for (size_t i = 0; m && i < m->export_count; i++) {
        const mbi_export *x = &m->exports[i];
        if (!x->name || strcmp(x->name, n) || !x->function) continue;
        struct entry made = {.name = n};
        if (!entry_set(&made, NULL, x->types)) return false;
        made.shape = shape_of(&scopes[which], x->types, x->refs, "", n);
        *e = made;
        __atomic_store_n(&e->function, x->function, __ATOMIC_RELEASE);
        return true;
    }
    say("%s isn't in %s", n, m ? "this engine" : "any engine");
    return false;
}
uint64_t d3d_missing(const char *name) { return begins(name, "Direct3DCreate9") && !strstr(name, "Ex") ? 0 : (uint32_t)NOT_THERE; }

// == Windows ==

static uint64_t guest_text(const char *s) { return (uint64_t)s; }      // constants of this library may be read by the program
static uint64_t guest_function(const char *library, const char *name) {
    uint64_t open = import_of(IMPORT_DLOPEN), symbol = import_of(IMPORT_DLSYM);
    if (!symbol) return 0;
    uint64_t handle = open ? call_guest(open, (uint64_t[]){guest_text(library), 1 | 4}, 2) : 0;     // RTLD_LAZY and RTLD_NOLOAD
    // Without a handle: all that the program was linked with.
    return call_guest(symbol, (uint64_t[]){handle, guest_text(name)}, 2);
}
// X11's number of what a program says is a window: SDL's, GLFW's or its own pointer, as DXVK for Linux takes them.
static uint32_t asked_window(uint64_t given) {
    if (given < 1ull << 32 && frames_known((uint32_t)given)) return (uint32_t)given;
    if (!linux_calls->registers() || !(is_program(given) || linux_calls->allow(given, 0))) return 0;
    uint64_t f = guest_function("libSDL3.so.0", "SDL_GetWindowProperties"), g = guest_function("libSDL3.so.0", "SDL_GetNumberProperty");
    if (f && g) {
        uint64_t properties = (uint32_t)call_guest(f, &given, 1);
        uint32_t id = properties ? (uint32_t)call_guest(g, (uint64_t[]){properties, guest_text("SDL.window.x11.window"), 0}, 3) : 0;
        if (id) return id;
    }
    if ((f = guest_function("libSDL2-2.0.so.0", "SDL_GetWindowWMInfo"))) {
        uint32_t *info = calloc(1, 256), id = 0;
        *(uint8_t *)info = 2;                                                   // the version that it is asked by
        if ((uint32_t)call_guest(f, (uint64_t[]){given, (uint64_t)info}, 2) && info[1] == 2) id = (uint32_t)((uint64_t *)info)[2];
        free(info);
        if (id) return id;
    }
    if ((f = guest_function("libglfw.so.3", "glfwGetX11Window"))) {
        uint32_t id = (uint32_t)call_guest(f, &given, 1);
        if (id) return id;
    }
    // DXVK's own structure for XCB: a connection, and the window.
    uint32_t id = ((const uint32_t *)given)[2];
    return frames_known(id) ? id : 0;
}
uint64_t window_of(uint64_t given) {
    static struct { uint64_t given; uint32_t id; } known[256];
    static int next;
    if (!given || given >> 32 == 1 || given >> 32 == 2) return given;           // gl.c's own
    uint32_t id = 0;
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < COUNT(known); i++) if (known[i].given == given) id = known[i].id;
    pthread_mutex_unlock(&lock);
    // The program may have made another window at the same place since.
    if (id && (id == given || frames_known(id))) return id;
    if (!(id = asked_window(given))) return 0;
    pthread_mutex_lock(&lock);
    size_t i = 0;
    while (i < COUNT(known) && known[i].given != given) i++;
    if (i == COUNT(known)) i = (size_t)next++ % COUNT(known);
    known[i].given = given, known[i].id = id;
    pthread_mutex_unlock(&lock);
    return id;
}

// == Events and semaphores ==
//
// A HANDLE of the program's is the number of an eventfd, as VKD3D-Proton for Linux has it. What the engines make is here, with a number that no
// file has, and gets an eventfd once the program sees it.

struct mbi_object { _Atomic int references; bool semaphore, manual; uint32_t count, most; pthread_mutex_t lock; pthread_cond_t change; void *event; int file; };
#define OWN (1ull << 40)
enum { OBJECTS = 4096 };
static mbi_object *handles[OBJECTS];

static void object_close(mbi_object *o) {
    if (!o || --o->references) return;
    if (o->event) linux_calls->event_drop(o->event);
    pthread_mutex_destroy(&o->lock), pthread_cond_destroy(&o->change);
    free(o);
}
static mbi_object *object_new(bool semaphore, bool manual, uint32_t count, uint32_t most) {
    mbi_object *o = calloc(1, sizeof *o);
    o->references = 1, o->semaphore = semaphore, o->manual = manual, o->count = count, o->most = most, o->file = -1;
    pthread_mutex_init(&o->lock, NULL), pthread_cond_init(&o->change, NULL);
    return o;
}
static mbi_status object_handle(mbi_object *o, mbi_handle *out) {
    if (o->file >= 0) { *out = (mbi_handle)o->file; return MBI_OK; }
    mbi_status r = MBI_NO_MEMORY;
    pthread_mutex_lock(&lock);
    for (size_t i = 0; r && i < OBJECTS; i++) if (!handles[i]) { handles[i] = o, o->references++, *out = OWN | i, r = MBI_OK; }
    pthread_mutex_unlock(&lock);
    return r;
}
static mbi_status made(mbi_object *o, mbi_handle *handle, mbi_object **out) {
    mbi_status r = handle ? object_handle(o, handle) : MBI_OK;
    if (out && !r) *out = o; else object_close(o);
    return r;
}
static mbi_status event_create(int manual, int set, mbi_handle *handle, mbi_object **out) { return made(object_new(false, manual, set != 0, 1), handle, out); }
static mbi_status semaphore_create(uint32_t count, uint32_t most, mbi_handle *handle, mbi_object **out) { return made(object_new(true, false, count, most), handle, out); }
static mbi_status object_open(mbi_handle handle, mbi_object **out) {
    if (handle >> 40 == 1 && (uint32_t)handle < OBJECTS) {
        pthread_mutex_lock(&lock);
        mbi_object *o = handles[(uint32_t)handle];
        if (o) o->references++;
        pthread_mutex_unlock(&lock);
        *out = o;
        return o ? MBI_OK : MBI_NOT_FOUND;
    }
    void *event = handle >> 31 ? NULL : linux_calls->event_of((int)handle);
    if (!event) return MBI_NOT_FOUND;
    mbi_object *o = object_new(false, false, 0, 1);
    o->event = event, o->file = (int)handle;
    *out = o;
    return MBI_OK;
}
static mbi_status handle_close(mbi_handle handle) {
    if (handle >> 40 != 1 || (uint32_t)handle >= OBJECTS) return MBI_FAILED;        // the program's files are its own
    pthread_mutex_lock(&lock);
    mbi_object *o = handles[(uint32_t)handle];
    handles[(uint32_t)handle] = NULL;
    pthread_mutex_unlock(&lock);
    object_close(o);
    return o ? MBI_OK : MBI_NOT_FOUND;
}
static mbi_status add(mbi_object *o, uint32_t n) {
    pthread_mutex_lock(&o->lock);
    bool full = o->semaphore && !o->event && (n > o->most || o->count > o->most - n);
    if (!full) o->count = o->semaphore ? o->count + n : 1;
    pthread_cond_broadcast(&o->change);
    void *event = o->event;
    pthread_mutex_unlock(&o->lock);
    if (event && !full) linux_calls->event_add(event, n);
    return full ? MBI_FAILED : MBI_OK;
}
static void event_set(mbi_object *o) { add(o, 1); }
static void event_reset(mbi_object *o) { pthread_mutex_lock(&o->lock); o->count = 0; pthread_mutex_unlock(&o->lock); }
static mbi_status object_wait(mbi_object *o, uint32_t milliseconds) {
    if (o->event) return linux_calls->event_wait(o->event, milliseconds);
    uint64_t end = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) + milliseconds * 1000000ull;
    mbi_status r = MBI_OK;
    pthread_mutex_lock(&o->lock);
    while (!o->count && !r) {
        if (milliseconds == ~0u) { pthread_cond_wait(&o->change, &o->lock); continue; }
        uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        if (now >= end) r = MBI_TIMEOUT;
        else pthread_cond_timedwait_relative_np(&o->change, &o->lock, &(struct timespec){(time_t)((end - now) / 1000000000), (long)((end - now) % 1000000000)});
    }
    if (!r && !o->manual) o->count = o->semaphore ? o->count - 1 : 0;
    pthread_mutex_unlock(&o->lock);
    return r;
}
// What the program gets of a handle that an engine gives it: a file that can be read once the object is signaled.
uint64_t handle_out(uint64_t handle) {
    mbi_object *o = NULL;
    if (handle >> 40 != 1 || object_open(handle, &o)) return handle;
    pthread_mutex_lock(&o->lock);
    if (!o->event) o->file = linux_calls->event_make(o->count, o->semaphore, &o->event);
    int file = o->file;
    pthread_mutex_unlock(&o->lock);
    object_close(o);
    return file >= 0 ? (uint64_t)file : 0;
}

static mbi_status add_interfaces(const mbi_interface *of, size_t count) { return MBI_FAILED; }     // none of these bridges does it
static mbi_status expose_object(void *object, const mbi_interface *of) {
    for (int i = 0; i < BRIDGES; i++) if (scopes[i].bridge && of >= scopes[i].bridge->interfaces && of < scopes[i].bridge->interfaces + scopes[i].bridge->interface_count) { see(&scopes[i], (uint64_t)object, of); return MBI_OK; }
    return MBI_NOT_FOUND;
}
void d3d_begin(mbi_host *host) {
    host->add_interfaces = add_interfaces, host->expose_object = expose_object;
    host->object_open = object_open, host->event_create = event_create, host->semaphore_create = semaphore_create, host->event_set = event_set, host->event_reset = event_reset;
    host->semaphore_release = add, host->object_wait = object_wait, host->object_close = object_close, host->handle_close = handle_close, host->object_handle = object_handle;
}
