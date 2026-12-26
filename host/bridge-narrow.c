// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/bridge-narrow.c: the crossings between a 32-bit program and a bridge, whose code and objects are 64-bit ones.
// docs/specification.md has the design, and host/bridge.c what both kinds of programs share.
//
// The program's code may leave a function of its own that is called here by an exception or longjmp, and then nothing
// after that call runs. So no lock is held over one, and nothing is kept that has to be let go of afterwards.

#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "host/bridge-parts.h"

extern void mast_runtime_lock(void);
extern void mast_runtime_unlock(void);
extern void mast_run_guest(uint64_t thread);
extern void mast_native_invoke(void *function, uint64_t *registers, const void *stack, size_t size);
extern const void *const mast_faces[];      // host/native.s
#define FACES 1024
void mast_from_face(uint64_t slot, uint64_t *registers);

// The return address of a function that Mast calls, a field of the process's records; runtime/src/state.rt has it too.
#define PROCESS_CALL_RETURN 0x88

static uint8_t page(uint32_t at) { return bridge_pages[0] ? bridge_pages[0][at >> 12] : 0; }

// Memory of the program's that stays: `kind` is CODE for what it runs, TABLE for vtables, and WRITTEN for what else it can write.
// A program that hooks a method makes the page with its vtable writable, and what ran there wouldn't any more.
enum { WRITTEN, CODE, TABLE };
static void *stays(size_t size, int kind) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static uint64_t next[3], end[3];
    size = (size + 15) & ~(size_t)15;
    void *at = NULL;
    pthread_mutex_lock(&lock);
    if (size > 0x8000) at = (void *)mast_bridge_asks(ASK_ALLOCATE, size, 0, 0, 0);
    else {
        if (next[kind] + size > end[kind]) {
            next[kind] = mast_bridge_asks(kind == CODE ? ASK_STUBS : ASK_ALLOCATE, 0x10000, 0, 0, 0);
            end[kind] = next[kind] ? next[kind] + 0x10000 : 0;
        }
        if (next[kind]) { at = (void *)next[kind]; next[kind] += size; }
    }
    pthread_mutex_unlock(&lock);
    if (!at) bridge_say("there is no room below 4 GB for what a bridge gives the program");
    return at;
}

// Stubs: mov edi, edi; push ebp; mov ebp, esp; pop ebp; mov eax, number; syscall; ret n.
void narrow_stub(uint8_t *to, uint32_t number, const Types *types) {
    uint32_t value = number | NATIVE_BIT;
    uint16_t drop = types && !types->cdecl ? 4 * types->slots : 0;
#if defined(__x86_64__)
    // mov eax, number; call 2B:7FFE2010h; ret n: see host/intel/dispatch.s. A stub has room for 16 bytes.
    to[0] = 0xB8;
    memcpy(to + 1, &value, 4);
    memcpy(to + 5, "\x9a\x10\x20\xfe\x7f\x2b\x00\xc2", 8);
    memcpy(to + 13, &drop, 2);
#else
    memcpy(to, "\x8b\xff\x55\x8b\xec\x5d\xb8", 7);
    memcpy(to + 7, &value, 4);
    memcpy(to + 11, "\x0f\x05\xc2", 3);
    memcpy(to + 14, &drop, 2);
#endif
}

// Interfaces.

static const mbi_function unknown_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 } };
static const mbi_interface unknown = { { 0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 }, "IUnknown", unknown_methods, 3 };
static const mbi_interface *interface_of(const uint8_t *iid) {
    const mbi_interface *of = bridge_interface(iid);
    return of ? of : !memcmp(iid, unknown.iid, 16) ? &unknown : NULL;
}

typedef struct Methods {
    const mbi_interface *of;
    uint32_t vtable;                // the program's, or 0 until a proxy needs it
    const Types *types[];
} Methods;
static Table by_interface;          // an mbi_interface: its Methods. Under the lock of `tables`, as the next ones
static Table relations;             // two interfaces: how they are related, plus 1
static Table proxies;               // a native object: its proxy
static Table faces;                 // an object of the program's: its face
static Table functions;             // a native function: the program's stub

static uint64_t pair(uint64_t a, uint64_t b) { return ((a * 0x9E3779B97F4A7C15ull) ^ (b * 0xC2B2AE3D27D4EB4Full >> 7)) | 1; }

// With the lock held.
static Methods *methods_of(const mbi_interface *of, Scope *scope) {
    uint64_t *there = table_find(&by_interface, (uint64_t)of);
    if (there) return (Methods *)*there;
    Methods *m = calloc(1, sizeof *m + of->method_count * sizeof *m->types);
    m->of = of;
    scope = scope_home(of, scope);
    for (uint32_t i = 0; i < of->method_count; i++) m->types[i] = bridge_types(of->methods[i].types, of->methods[i].refs, scope);
    table_put(&by_interface, (uint64_t)of, (uint64_t)m);
    return m;
}
// 0 if `now` has no methods that `was` hasn't, 1 if it has more after the same ones, 2 if they are others.
static int relation(const mbi_interface *was, const mbi_interface *now) {
    if (was == now) return 0;
    uint64_t key = pair((uint64_t)was, (uint64_t)now), *there = table_find(&relations, key);
    if (there) return (int)*there - 1;
    int r = now->method_count > was->method_count;
    for (uint32_t i = 0; i < was->method_count && i < now->method_count; i++)
        if (strcmp(was->methods[i].name, now->methods[i].name) || strcmp(was->methods[i].types, now->methods[i].types)) { r = 2; break; }
    table_put(&relations, key, (uint64_t)r + 1);
    return r;
}

// Proxies: what the program has for a native object. The vtable's block begins with its Methods.

typedef struct { uint32_t vtable, unused; uint64_t object; } Proxy;
static uint8_t proxy_chunks[65536];         // whether 64 KB of the program's memory have proxies
#define VTABLE_HEAD 16
static Methods *methods_at(uint32_t vtable) { return *(Methods **)((uint64_t)vtable - VTABLE_HEAD); }

// On Windows an object is the same one by each interface that begins alike, and programs call methods of a longer one than they asked
// for: dgVoodoo asks for an ID3D12CommandList and draws with it. So a vtable goes on after its interface's methods, with stubs that
// `beyond` answers.
#define VTABLE_SLOTS 160
static const char past[] = "a vtable's end";
static uint32_t beyond_stub(uint32_t slot) {    // with the lock held
    static uint32_t first;
    if (!first) {
        uint8_t *at = stays(16 * VTABLE_SLOTS, CODE);
        const Types *types = bridge_types("v", NULL, NULL);
        for (uint32_t i = 0; at && types && i < VTABLE_SLOTS; i++) {
            uint32_t number = bridge_native(NULL, types, past, past, i);
            narrow_stub(at + 16 * i, number ? number - 1 : 0x3FFFFFFF, NULL);
        }
        first = (uint32_t)(uint64_t)at;
    }
    return first ? first + 16 * slot : 0;
}

// The program's vtable of an interface.
static uint32_t vtable_of(const mbi_interface *of, Scope *scope) {
    bridge_lock();
    Methods *m = methods_of(of, scope);
    bridge_unlock();
    uint32_t ready = __atomic_load_n(&m->vtable, __ATOMIC_ACQUIRE);
    if (ready) return ready;
    uint8_t *block = stays(VTABLE_HEAD + 4 * (size_t)(of->method_count > VTABLE_SLOTS ? of->method_count : VTABLE_SLOTS), TABLE), *stubs = stays(16 * (size_t)of->method_count, CODE);
    if (!block || !stubs) return 0;
    bridge_lock();
    if (!m->vtable) {
        *(Methods **)block = m;
        for (uint32_t i = 0; i < of->method_count; i++) {
            uint8_t *stub = stubs + 16 * i;
            uint32_t number = m->types[i] ? bridge_native(NULL, m->types[i], of->name, of->methods[i].name, i) : 0;
            narrow_stub(stub, number ? number - 1 : 0x3FFFFFFF, m->types[i]);
            ((uint32_t *)(block + VTABLE_HEAD))[i] = (uint32_t)(uint64_t)stub;
        }
        for (uint32_t i = of->method_count; i < VTABLE_SLOTS; i++) ((uint32_t *)(block + VTABLE_HEAD))[i] = beyond_stub(i);
        __atomic_store_n(&m->vtable, (uint32_t)(uint64_t)block + VTABLE_HEAD, __ATOMIC_RELEASE);
    }
    bridge_unlock();
    return m->vtable;
}

typedef struct Face { const void *const *vtable; const mbi_interface *of; Scope *scope; uint32_t object; } Face;

uint32_t narrow_object_out(uint64_t object, const mbi_interface *of, Scope *scope) {
    if (object >> 32 == 0) return (uint32_t)object;
    if (object & 7) { bridge_say("a bridge gave the program an object at 0x%llx, which can't be one", object); return 0; }
    if (*(const void *const **)object == mast_faces) return ((Face *)object)->object;
    if (!of) of = &unknown;
    bridge_lock();
    uint64_t *there = table_find(&proxies, object);
    Proxy *p = there ? (Proxy *)*there : NULL;
    if (p && !relation(methods_at(p->vtable)->of, of)) { bridge_unlock(); return (uint32_t)(uint64_t)p; }
    bridge_unlock();
    uint32_t vtable = vtable_of(of, scope);
    if (!vtable) return 0;
    static Proxy *spare, *end;      // under the lock
    bridge_lock();
    for (;;) {
        there = table_find(&proxies, object);
        if (there) {
            // The same object as an interface with more methods, or another object at the address of one that is gone.
            p = (Proxy *)*there;
            if (relation(methods_at(p->vtable)->of, of)) __atomic_store_n(&p->vtable, vtable, __ATOMIC_RELEASE);
            break;
        }
        if (spare != end) {
            p = spare++;
            p->object = object;
            p->vtable = vtable;
            table_put(&proxies, object, (uint64_t)p);
            break;
        }
        bridge_unlock();
        uint64_t chunk = mast_bridge_asks(ASK_ALLOCATE, 0x10000, 0, 0, 0);
        if (!chunk) return 0;
        bridge_lock();
        // If another thread was faster, its chunk is left with what it still has: that is rare and not much.
        spare = (Proxy *)chunk;
        end = (Proxy *)(chunk + 0x10000);
        proxy_chunks[chunk >> 16] = 1;
    }
    bridge_unlock();
    return (uint32_t)(uint64_t)p;
}
static uint64_t proxied(uint32_t at) { return !(at & 15) && proxy_chunks[at >> 16] ? ((Proxy *)(uint64_t)at)->object : 0; }

uint64_t narrow_object_in(uint32_t at, const mbi_interface *of, Scope *scope) {
    if (at < 0x10000 || at >= 0xFFFF0000) return at;
    uint64_t object = proxied(at);
    if (object) return object;
    bridge_lock();
    uint64_t *there = table_find(&faces, at);
    Face *f = there ? (Face *)*there : NULL;
    if (!f) {
        f = malloc(sizeof *f);
        *f = (Face){ mast_faces, of ? of : &unknown, scope_home(of, scope), at };
        table_put(&faces, at, (uint64_t)f);
    } else if (of && relation(f->of, of)) { f->scope = scope_home(of, scope); __atomic_store_n(&f->of, of, __ATOMIC_RELEASE); }
    bridge_unlock();
    return (uint64_t)f;
}

// Handles. Those of the program's fit into 32 bits, and the negative ones are pseudo-handles.

#define FIRST_TOKEN 0x5000000Cu
#define MOST_TOKENS 0x1000000u
static uint64_t *tokens[MOST_TOKENS / 4096];
static uint32_t token_count;
static Table by_handle;

uint64_t narrow_handle_in(uint32_t handle) {
    if (handle >= 0xFFFF0000) return (uint64_t)(int64_t)(int32_t)handle;
    uint32_t n = (handle - FIRST_TOKEN) / 16;
    if ((handle & 15) == (FIRST_TOKEN & 15) && handle >= FIRST_TOKEN && n < __atomic_load_n(&token_count, __ATOMIC_ACQUIRE)) return tokens[n / 4096][n % 4096];
    return handle;
}
uint32_t narrow_handle_out(uint64_t handle) {
    if (handle >> 32 == 0 || handle >> 31 == 0x1FFFFFFFF) return (uint32_t)handle;
    bridge_lock();
    uint64_t *there = table_find(&by_handle, handle);
    uint32_t token = there ? (uint32_t)*there : 0;
    if (!there && token_count < MOST_TOKENS) {
        uint32_t n = token_count;
        if (!tokens[n / 4096]) tokens[n / 4096] = calloc(4096, 8);
        tokens[n / 4096][n % 4096] = handle;
        token = FIRST_TOKEN + 16 * n;
        table_put(&by_handle, handle, token);
        __atomic_store_n(&token_count, n + 1, __ATOMIC_RELEASE);
    }
    bridge_unlock();
    return token;
}

// Text that the bridge has. The program gets a copy, the same for the same text: most are constants.
uint32_t narrow_text_out(uint64_t at, int unit) {
    static Table texts;
    if (at >> 32 == 0) return (uint32_t)at;
    size_t size = 0;
    uint64_t hash = 14695981039346656037ull + unit;
    if (unit == 1) { do hash = (hash ^ ((uint8_t *)at)[size]) * 1099511628211ull; while (((uint8_t *)at)[size++]); }
    else { do hash = (hash ^ *(uint16_t *)(at + size)) * 1099511628211ull, size += 2; while (*(uint16_t *)(at + size - 2)); }
    if (size > 0x8000) return narrow_pointer_out(at);
    void *copy = NULL;
    for (hash |= 1;; hash += 2) {
        bridge_lock();
        uint64_t *there = table_find(&texts, hash), found = there ? *there : 0;
        if (!found && copy) table_put(&texts, hash, (uint64_t)copy);
        bridge_unlock();
        if (found) { if (!memcmp((void *)found, (void *)at, size)) return (uint32_t)found; continue; }
        if (copy) return (uint32_t)(uint64_t)copy;
        copy = stays(size, WRITTEN);
        if (!copy) return 0;
        memcpy(copy, (void *)at, size);
        hash -= 2;
    }
}

uint32_t narrow_function_out(uint64_t function, const char *text, const void *const *refs, Scope *scope) {
    function = bridge_door_out(function);
    if (function >> 32 == 0) return (uint32_t)function;
    bridge_lock();
    uint64_t *there = table_find(&functions, function), stub = there ? *there : 0;
    const Types *types = stub ? NULL : bridge_types(text, refs, scope);
    bridge_unlock();
    if (stub || !types) return (uint32_t)stub;
    uint8_t *at = stays(16, CODE);
    if (!at) return 0;
    bridge_lock();
    there = table_find(&functions, function);
    if (there) at = (uint8_t *)*there;
    else {
        uint32_t number = bridge_native((void *)function, types, NULL, NULL, 0);
        narrow_stub(at, number ? number - 1 : 0x3FFFFFFF, types);
        table_put(&functions, function, (uint64_t)at);
    }
    bridge_unlock();
    return (uint32_t)(uint64_t)at;
}

// Windows: native memory a second time, where the program reaches it.

typedef struct Window { struct Window *next; uint64_t at, end, object, place; uint32_t low; } Window;
typedef struct Part { struct Part *next; Window *window; } Part;
typedef struct { uint64_t start, end, object, place; int writable; } Region;
static pthread_mutex_t window_lock = PTHREAD_MUTEX_INITIALIZER;     // it comes before the runtime's
static Window *all_windows;
static Table parts;                 // each MB of native memory, plus 1: the windows that have some of it
static size_t window_count, window_bytes, sweep_count = 64, sweep_bytes = 0x8000000;

// The memory at an address: where it is, and which object of the kernel's it is of, and where in that.
static int region_of(uint64_t at, Region *r) {
    mach_vm_address_t start = at;
    mach_vm_size_t size = 0;
    natural_t depth = 64;
    vm_region_submap_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_SUBMAP_INFO_COUNT_64;
    if (mach_vm_region_recurse(mach_task_self(), &start, &size, &depth, (vm_region_recurse_info_t)&info, &count) || start > at || !(info.protection & VM_PROT_READ)) return 0;
    *r = (Region){ start, start + size, info.object_id_full, info.offset - start, (info.protection & VM_PROT_WRITE) != 0 };
    return 1;
}
static int still(const Window *w, const Region *r) { return w->object == r->object && w->place == r->place; }
static void drop_window(Window *w) {
    for (uint64_t mb = w->at >> 20; mb <= (w->end - 1) >> 20; mb++) {
        uint64_t *there = table_find(&parts, mb + 1);
        for (Part **p = (Part **)there; *p; p = &(*p)->next) if ((*p)->window == w) { Part *gone = *p; *p = gone->next; free(gone); break; }
    }
    mast_bridge_asks(ASK_FREE, w->low, 0, 0, 0);
    window_count--;
    window_bytes -= w->end - w->at;
    free(w);
}
// Takes away the windows whose memory the bridge has let go of.
static void sweep(void) {
    for (Window **at = &all_windows; *at; ) {
        Window *w = *at;
        Region r;
        if (region_of(w->at, &r) && still(w, &r)) { at = &w->next; continue; }
        *at = w->next;
        drop_window(w);
    }
    sweep_count = 2 * window_count < 64 ? 64 : 2 * window_count;
    sweep_bytes = window_bytes + 0x8000000;
}
#define LARGEST 0x1000000           // of memory that a bridge gave without a size
void *narrow_low(const void *address, size_t size) {
    uint64_t at = (uint64_t)address, need = size ? size : 1;
    if (at >> 32 == 0) return (void *)address;
    Region r;
    pthread_mutex_lock(&window_lock);
    if (at >> 47 || !region_of(at, &r)) { pthread_mutex_unlock(&window_lock); return NULL; }
    uint64_t *there = table_find(&parts, (at >> 20) + 1);
    for (Part *p = there ? (Part *)*there : NULL; p; p = p->next) {
        Window *w = p->window;
        if (at >= w->at && at + need <= w->end && still(w, &r)) { uint64_t low = w->low + (at - w->at); pthread_mutex_unlock(&window_lock); return (void *)low; }
    }
    uint64_t from = r.start, to = r.end;
    if (size && to - from > 0x100000) { from = at & ~0x3FFFull; to = (at + size + 0x3FFF) & ~0x3FFFull; }
    else if (!size && to - from > LARGEST) { from = at & ~0xFFFFFull; to = from + LARGEST; }
    if (from < r.start) from = r.start;
    if (to > r.end && at + need <= r.end) to = r.end;
    if (at + need > to) to = (at + need + 0xFFF) & ~0xFFFull;
    size_t whole = to - from;
    if (window_count >= sweep_count || window_bytes + whole > sweep_bytes) sweep();
    uint64_t low = whole >> 32 ? 0 : mast_bridge_asks(ASK_ALLOCATE, whole, 0, 0, 0);
    if (!low && whole >> 32 == 0) { sweep(); low = mast_bridge_asks(ASK_ALLOCATE, whole, 0, 0, 0); }
    mach_vm_address_t target = low;
    vm_prot_t now, most;
    kern_return_t failed = !low ? KERN_NO_SPACE
        : mach_vm_remap(mach_task_self(), &target, whole, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE, mach_task_self(), from, FALSE, &now, &most, VM_INHERIT_NONE);
    // The mapping may give the memory an object that it hadn't yet.
    if (failed || !region_of(at, &r)) {
        if (low) mast_bridge_asks(ASK_FREE, low, 0, 0, 0);
        pthread_mutex_unlock(&window_lock);
        bridge_say("%zu bytes of a bridge's memory can't be shown to the program below 4 GB: %s", whole, low ? mach_error_string(failed) : "there is no room");
        return NULL;
    }
    if (!(now & VM_PROT_WRITE)) {
        mast_runtime_lock();
        for (uint64_t p = low >> 12; p <= (low + whole - 1) >> 12; p++) bridge_pages[0][p] &= ~PAGE_WRITE;
        mast_runtime_unlock();
    }
    Window *w = malloc(sizeof *w);
    *w = (Window){ all_windows, from, to, r.object, r.place, (uint32_t)low };
    all_windows = w;
    window_count++;
    window_bytes += whole;
    for (uint64_t mb = from >> 20; mb <= (to - 1) >> 20; mb++) {
        Part *p = malloc(sizeof *p);
        there = table_find(&parts, mb + 1);
        *p = (Part){ there ? (Part *)*there : NULL, w };
        table_put(&parts, mb + 1, (uint64_t)p);
    }
    pthread_mutex_unlock(&window_lock);
    return (void *)(low + (at - from));
}
uint32_t narrow_pointer_out(uint64_t at) {
    at = bridge_door_out(at);
    // A pointer of all ones, such as INVALID_HANDLE_VALUE, is a number.
    if (at >> 32 == 0 || at >> 31 == 0x1FFFFFFFF) return (uint32_t)at;
    void *low = narrow_low((void *)at, 0);
    if (!low && bridge_level >= MBI_LOG_WARNING) bridge_say("a bridge gave the program the address 0x%llx, where the program can't reach", at);
    return (uint32_t)(uint64_t)low;
}

// Memory for what pointers in structures lead to.

static void *from_room(Maker *m, uint64_t key, size_t size) { (void)key; return room_get(m->of, size); }
// What a function gave and the program keeps: the same memory for the same place in the bridge, and larger if need be.
static void *that_stays(Maker *m, uint64_t key, size_t size) {
    static Table kept;
    (void)m;
    bridge_lock();
    uint64_t *there = table_find(&kept, key);
    uint32_t *at = there ? (uint32_t *)*there : NULL;
    bridge_unlock();
    if (at && *at >= size) return at + 4;
    at = stays(size + 16, WRITTEN);
    if (!at) return NULL;
    *at = (uint32_t)size;
    bridge_lock();
    table_put(&kept, key, (uint64_t)at);
    bridge_unlock();
    return at + 4;
}
// The same for what the program's own objects gave the bridge.
static void *that_stays_native(Maker *m, uint64_t key, size_t size) {
    static Table kept;
    (void)m;
    bridge_lock();
    uint64_t *there = table_find(&kept, key);
    uint64_t *at = there ? (uint64_t *)*there : NULL;
    if (!at || *at < size) { at = calloc(1, size + 16); *at = size; table_put(&kept, key, (uint64_t)at); }
    bridge_unlock();
    return at + 2;
}

static __thread Room *room_now;             // of the program's call that this thread is in

void *narrow_structures_in(const Structure *s, uint64_t at, uint32_t count) {
    if (at < 0x10000 || structure_same(s)) return (void *)at;
    if (!room_now) return NULL;
    Maker m = { from_room, room_now, 0 };
    char *copy = room_get(room_now, count * structure_size(s, 1));
    for (uint32_t i = 0; i < count; i++) structure_widen(s, (char *)at + i * structure_size(s, 0), copy + i * structure_size(s, 1), &m, 0, NULL);
    return copy;
}
void narrow_structures_out(const Structure *s, const void *from, uint64_t to, uint32_t count) {
    Maker m = { that_stays, NULL, 1 };
    for (uint32_t i = 0; i < count; i++) structure_shrink(s, (char *)from + i * structure_size(s, 1), (char *)to + i * structure_size(s, 0), &m, NULL, 0);
}

// Real numbers on the x87's stack, where a 32-bit function returns them.

static void push_real(uint64_t t, double d) {
    uint64_t v, status = FIELD(t, CPU_X87_STATUS), top = ((status >> 11) + 7) & 7;
    memcpy(&v, &d, 8);
    FIELD(t, CPU_X87_STATUS) = (status & ~0x3800ull) | top << 11;
    FIELD(t, CPU_X87_TAGS) |= 1ull << top;
    uint64_t sign = v >> 63 << 15, exponent = v >> 52 & 0x7FF, fraction = v & 0xFFFFFFFFFFFFF, low, high;
    if (exponent == 0x7FF) { low = 1ull << 63 | fraction << 11; high = 0x7FFF; }
    else if (exponent) { low = 1ull << 63 | fraction << 11; high = exponent + 15360; }
    else if (!fraction) low = high = 0;
    else { int by = __builtin_clzll(fraction); low = fraction << by; high = 15372 - by; }
    FIELD(t, CPU_X87 + 16 * top) = low;
    FIELD(t, CPU_X87 + 16 * top + 8) = high | sign;
}
static double pop_real(uint64_t t) {
    uint64_t status = FIELD(t, CPU_X87_STATUS), top = status >> 11 & 7;
    uint64_t low = FIELD(t, CPU_X87 + 16 * top), high = FIELD(t, CPU_X87 + 16 * top + 8);
    FIELD(t, CPU_X87_TAGS) &= ~(1ull << top);
    FIELD(t, CPU_X87_STATUS) = (status & ~0x3800ull) | ((top + 1) & 7) << 11;
    int exponent = high & 0x7FFF;
    double d;
    if (exponent == 0x7FFF) d = low << 1 ? __builtin_nan("") : __builtin_inf();
    // The 64 bits are rounded once, to nearest, and no exponent that a double has makes it less exact than that.
    else d = low ? __builtin_ldexp((double)low, exponent - 16383 - 63) : 0;
    return high & 0x8000 ? -d : d;
}

// Calls.

static uint32_t count_of(const Argument *a, const uint64_t *values) {
    if (!a->counted) return 1;
    if (a->counted == '=') return a->number;
    uint64_t v = values[a->number];
    if (a->counted == '*') return (uint32_t)v;
    return v < 0x10000 ? 0 : *(uint32_t *)v;
}
static uint32_t slots_of(const Argument *a) {
    switch (a->kind) {
    case 'l': case 'L': case 'd': return 2;
    case 's': return a->structure ? (uint32_t)(structure_size(a->structure, 0) + 3) / 4 : (a->size + 3u) / 4;
    case 'F': return a->size;
    case 'D': return 2 * a->size;
    }
    return 1;
}
static uint64_t extended(char kind, uint64_t v) {
    switch (kind) {
    // The Mac's caller extends what has fewer than 32 bits, to 32.
    case 'b': return (uint32_t)(int32_t)(int8_t)v;
    case 'B': return (uint8_t)v;
    case 'h': return (uint32_t)(int32_t)(int16_t)v;
    case 'H': return (uint16_t)v;
    }
    return (uint32_t)v;
}

// The program called the method `slot`, which the interface that it knows its object by hasn't. If the object has one as itself that
// has it, the vtable is that one's from now on, and the stub returns into the method instead of to the caller. Else into nothing, as
// it can't be known what the call left on the stack.
static uint64_t beyond(uint64_t t, uint32_t slot) {
    uint32_t top = (uint32_t)FIELD(t, RSP), given = top + 4, last = top - 4;
    if ((page(given + 3) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ || (page(given) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return given;
    if ((page(last) & (PAGE_WRITE | PAGE_GUARD)) != PAGE_WRITE) return last;
    mast_runtime_unlock();
    uint32_t to = 0;
    Proxy *p = (Proxy *)(uint64_t)*(uint32_t *)(uint64_t)given;
    uint64_t object = proxied(*(uint32_t *)(uint64_t)given);
    if (object) {
        const mbi_interface *was = methods_at(p->vtable)->of, *of = bridge_longer(object, was, slot);
        uint32_t vtable = of ? vtable_of(of, scope_home(of, NULL)) : 0;
        if (vtable) { __atomic_store_n(&p->vtable, vtable, __ATOMIC_RELEASE); to = ((uint32_t *)(uint64_t)vtable)[slot]; }
        else bridge_say("method %u of an object was called, which was given as %s", slot, was->name);
    }
    mast_runtime_lock();
    *(uint32_t *)(uint64_t)last = to;
    FIELD(t, RSP) = last;
    return 0;
}

// The program called this native function. The runtime's lock is held as this begins and as it ends. It gives 0, or the
// address of an argument on the program's stack that isn't there.
uint64_t mast_native_narrow(uint64_t t, const Native *n) {
    const Types *types = n->types;
    if (__builtin_expect(n->module == past, 0)) return beyond(t, n->slot);
    uint32_t at = (uint32_t)FIELD(t, RSP) + 4, last = at + 4 * types->slots - 1;
    if (types->slots) {
        if ((page(at) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return at;
        if ((page(last) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return last;
    }
    mast_runtime_unlock();
    bridge_current = t;
    Room room, *outer = room_now;
    room_begin(&room);
    room_now = &room;
    Maker inside = { from_room, &room, 0 }, stay = { that_stays, NULL, 1 };
    Scope *scope = types->scope;
    uint64_t registers[16] = {0}, stack[types->stack / 8 + 2];
    // What the program gave, and what the function gets of it. `cells` is where the function puts an object that it gives,
    // which had `was` before, or the address of the copy of structures.
    uint32_t raw[MOST_ARGUMENTS], counts[MOST_ARGUMENTS];
    uint64_t values[MOST_ARGUMENTS], cells[MOST_ARGUMENTS], was[MOST_ARGUMENTS];
    const mbi_interface *gives[MOST_ARGUMENTS];
    const uint8_t *iid = NULL;
    void *function = n->function;
    const char *slot = (const char *)(uint64_t)at;
    // The numbers first, since some say how many structures there are.
    for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        uint64_t v = 0;
        raw[i] = 0;
        cells[i] = 0;
        if (a->kind != 's' && a->kind != 'F' && a->kind != 'D') { memcpy(&v, slot, 4 * slots_of(a)); raw[i] = (uint32_t)v; }
        switch (a->kind) {
        case 'b': case 'B': case 'h': case 'H': v = extended(a->kind, v); break;
        case 'z': v = (uint64_t)(int64_t)(int32_t)v; break;
        case 'k': v = narrow_handle_in((uint32_t)v); break;
        case 'O': v = narrow_object_in((uint32_t)v, a->ref, scope); break;
        case 'c': if (v) { bridge_see_function(v, a->ref, NULL, scope); v = bridge_door_in(v); } break;
        case 'q': iid = v < 0x10000 ? NULL : (const uint8_t *)v; break;
        case 'o': case 'Q':
            if (v < 0x10000) break;
            gives[i] = a->kind == 'o' ? a->ref : iid ? interface_of(iid) : NULL;
            cells[i] = was[i] = *(uint32_t *)v;
            v = (uint64_t)&cells[i];
            break;
        case 's': case 'F': case 'D': v = (uint64_t)slot; break;
        }
        values[i] = v;
        slot += 4 * slots_of(a);
    }
    if (!function) {
        uint64_t object = proxied(raw[0]);
        if (!object) {
            bridge_say("%s of %s was called for something that is no object of the bridge's: 0x%x", n->name, n->module, raw[0]);
            room_now = outer;
            mast_runtime_lock();
            FIELD(t, RAX) = 0x80070057;
            return 0;
        }
        values[0] = object;
        function = (*(void ***)object)[n->slot];
    }
    for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        if (a->kind == '{' && values[i] >= 0x10000 && a->structure && !structure_same(a->structure)) {
            uint32_t many = counts[i] = count_of(a, values);
            size_t near = structure_size(a->structure, 0), far = structure_size(a->structure, 1);
            char *copy = room_get(&room, many * far);
            for (uint32_t k = 0; k < many; k++) structure_widen(a->structure, (const char *)values[i] + k * near, copy + k * far, &inside, a->way == 'o', NULL);
            cells[i] = (uint64_t)copy;
        }
    }
    uint8_t *out = (uint8_t *)stack;
    for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        uint64_t v = a->kind == '{' && cells[i] ? cells[i] : values[i];
        const void *from = &v;
        size_t size = 8;
        switch (a->kind) {
        case 'b': case 'B': size = 1; break;
        case 'h': case 'H': size = 2; break;
        case 'i': case 'I': case 'f': size = 4; break;
        case 's':
            from = (const void *)v;
            size = a->size;
            if (a->structure && !structure_same(a->structure)) {
                void *copy = room_get(&room, structure_size(a->structure, 1));
                structure_widen(a->structure, from, copy, &inside, 0, NULL);
                from = copy;
            }
#if !defined(__x86_64__)
            // A large one goes by its address, and the function may write to it.
            if (size > 16) { void *copy = room_get(&room, size); memcpy(copy, from, size); v = (uint64_t)copy; from = &v; size = 8; }
#endif
            break;
        case 'F': case 'D': from = (const void *)v; size = (a->kind == 'F' ? 4 : 8) * a->size; break;
        }
        if (a->where == 2) memcpy(out + a->at, from, size);
#if defined(__x86_64__)
        else if (a->where == 1) { if (size & 4) registers[8 + a->at + size / 8] = 0; memcpy(&registers[8 + a->at], from, size); }
#endif
        else if (a->where == 1) { size_t each = a->kind == 'f' || a->kind == 'F' ? 4 : 8; for (size_t k = 0; k * each < size; k++) { registers[8 + a->at + k] = 0; memcpy(&registers[8 + a->at + k], (const char *)from + each * k, each); } }
        else { registers[a->at] = 0; if (a->where == 3) registers[a->at + 1] = 0; if (size < 4) size = 4; memcpy(&registers[a->at], from, size); }
    }
    mast_native_invoke(function, registers, stack, types->stack);
    uint64_t result = registers[0];
    // An HRESULT that is a failure says that no object was given.
    int failed = types->result == 'i' && (int32_t)result < 0;
    for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        if ((a->kind == 'o' || a->kind == 'Q') && raw[i] >= 0x10000 && cells[i] != was[i]) {
            uint32_t given = 0;
            if (a->kind == 'Q' && !gives[i] && cells[i] >> 32 && !failed) {
                // Without its methods the program can do nothing with it.
                uint32_t g[4] = {0};
                if (iid) memcpy(g, iid, 16);
                bridge_say("%s of %s was asked for an interface that the bridge doesn't describe: %08x-%04x-%04x-%08x%08x",
                    n->name ? n->name : "a function", n->module ? n->module : "a bridge", g[0], g[1] & 0xFFFF, g[1] >> 16, __builtin_bswap32(g[2]), __builtin_bswap32(g[3]));
                ((uint32_t (*)(void *))(*(void ***)cells[i])[2])((void *)cells[i]);
                if (types->result == 'i') result = 0x80004002;
            } else if (cells[i] && !failed) given = narrow_object_out(cells[i], gives[i], scope);
            *(uint32_t *)(uint64_t)raw[i] = given;
        }
        if (a->kind != '{' || !cells[i] || a->way == 'i') continue;
        // The program has room for as many as it said, and the function may have said since that there are fewer.
        uint32_t many = a->counted == '@' ? count_of(a, values) : counts[i];
        if (many > counts[i]) many = counts[i];
        size_t near = structure_size(a->structure, 0), far = structure_size(a->structure, 1);
        for (uint32_t k = 0; k < many; k++) structure_shrink(a->structure, (const char *)cells[i] + k * far, (char *)values[i] + k * near, &stay, &room, failed);
    }
    double real = 0;
    switch (types->result) {
    case 'f': { float f; memcpy(&f, &registers[8], 4); real = f; break; }
    case 'd': memcpy(&real, &registers[8], 8); break;
    case 'O': result = narrow_object_out(result, types->result_ref, scope); break;
    case 'p': {
        // A method that gives back where it put a structure: that is the program's, not the copy of it.
        uint64_t own = 0;
        for (uint32_t i = 0; i < types->count && !own; i++) if (result && (uint64_t)cells[i] == result) own = raw[i];
        result = own ? own : narrow_pointer_out(result);
        break;
    }
    case 'k': result = narrow_handle_out(result); break;
    case 'S': result = narrow_text_out(result, 1); break;
    case 'W': result = narrow_text_out(result, 2); break;
    case 'l': case 'L': break;
    case 'Z': result = result >> 32 && (int64_t)result > 0 ? 0xFFFFFFFF : (uint32_t)result; break;
    default: result = extended(types->result, result);
    }
    room_end(&room);
    room_now = outer;
    mast_runtime_lock();
    if (types->result == 'f' || types->result == 'd') push_real(t, real);
    else { FIELD(t, RAX) = (uint32_t)result; if (types->result == 'l' || types->result == 'L') FIELD(t, RDX) = result >> 32; }
    return 0;
}

// Memory on the program's stack for the time of a call of its function.
typedef struct { uint32_t at; int failed; } Lent;
#define MOST_LENT 0x20000
static void *lend(Lent *l, size_t size) {
    if (size > MOST_LENT) { l->failed = 1; return NULL; }
    uint32_t to = (uint32_t)((l->at - size) & ~15ull);
    // The stack grows by one page after the other.
    for (uint32_t p = (l->at - 1) >> 12; p >= to >> 12; p--)
        if ((page(p << 12) & (PAGE_READ | PAGE_WRITE | PAGE_GUARD)) != (PAGE_READ | PAGE_WRITE) && !mast_bridge_asks(ASK_READABLE, (uint64_t)p << 12, 1, 2, 0)) { l->failed = 1; return NULL; }
    l->at = to;
    memset((void *)(uint64_t)to, 0, size);
    return (void *)(uint64_t)to;
}
static void *from_stack(Maker *m, uint64_t key, size_t size) { (void)key; return lend(m->of, size); }
static uint32_t lent_copy(Lent *l, uint64_t from, size_t size) {
    // What is too large for the stack is seen where it is.
    void *to = size > MOST_LENT ? narrow_low((void *)from, size) : lend(l, size);
    if (to && size <= MOST_LENT) memcpy(to, (void *)from, size);
    return (uint32_t)(uint64_t)to;
}

Result narrow_call(uint32_t function, const Types *types, const uint64_t *values) {
    uint64_t t = bridge_current;
    Room *inside = room_now;
    Result none = {0};
    uint32_t slots[256], n = 0;
    uint32_t lent[MOST_ARGUMENTS] = {0}, counts[MOST_ARGUMENTS] = {0};
    void *before[MOST_ARGUMENTS] = {0};
    Lent l = { (uint32_t)FIELD(t, RSP) - 16, 0 };
    Maker near_maker = { from_stack, &l, 0 }, far_maker = { that_stays_native, NULL, 0 };
    Scope *scope = types ? types->scope : NULL;
    Room room;
    room_begin(&room);
    if (!types)
        // Nothing says how large each is.
        for (int i = 0; i < 8; i++) slots[n++] = (uint32_t)values[i];
    for (int i = 0; types && i < types->count; i++) {
        const Argument *a = &types->a[i];
        uint64_t v = values[i];
        uint32_t w = (uint32_t)v;
        int wide = v >> 32 != 0 && v >> 47 == 0;
        switch (a->kind) {
        case 'b': case 'B': case 'h': case 'H': w = (uint32_t)extended(a->kind, v); break;
        case 'l': case 'L': case 'd': slots[n++] = w; w = v >> 32; break;
        case 'k': w = narrow_handle_out(v); break;
        case 'p': w = narrow_pointer_out(v); break;
        case 'O': w = narrow_object_out(v, a->ref, scope); break;
        case 'c': w = narrow_function_out(v, a->ref, NULL, scope); break;
        case 'q': if (wide) w = lent_copy(&l, v, 16); break;
        case 'o': case 'Q': if (wide) w = lent[i] = (uint32_t)(uint64_t)lend(&l, 4); break;
        case 'S': if (wide) w = lent_copy(&l, v, strlen((char *)v) + 1); break;
        case 'W': if (wide) { size_t k = 0; while (((uint16_t *)v)[k]) k++; w = lent_copy(&l, v, 2 * k + 2); } break;
        case '{': {
            if (!wide || !a->structure) { w = narrow_pointer_out(v); break; }
            size_t near = structure_size(a->structure, 0), far = structure_size(a->structure, 1);
            uint32_t many = counts[i] = count_of(a, values);
            if (many * near >= MOST_LENT) { w = structure_same(a->structure) ? (uint32_t)(uint64_t)narrow_low((void *)v, many * near) : 0; break; }
            char *to = lend(&l, many * near + 1);
            if (!to) break;
            w = lent[i] = (uint32_t)(uint64_t)to;
            // The function sees what the bridge has there, as on Windows, so that a zero that it writes counts as a change. What
            // can't be shown as it is has a pattern instead, which nobody writes.
            if (a->way == 'o') { if (structure_same(a->structure)) memcpy(to, (void *)v, many * near); else memset(to, 0xCD, many * near); }
            else for (uint32_t k = 0; k < many; k++) structure_shrink(a->structure, (char *)v + k * far, to + k * near, &near_maker, NULL, 0);
            // What the function doesn't change stays as the bridge had it.
            if (a->way != 'i') { before[i] = room_get(&room, many * near); memcpy(before[i], to, many * near); }
            break;
        }
        case 's': case 'F': case 'D': {
            size_t size = a->kind == 's' ? a->size : (a->kind == 'F' ? 4 : 8) * a->size;
            const void *from = size == 1 || size == 2 || size == 4 || size == 8 ? &values[i] : (const void *)v;
            slots[n + slots_of(a) - 1] = 0;
            if (a->structure && !structure_same(a->structure)) structure_shrink(a->structure, from, memset(&slots[n], 0, 4 * slots_of(a)), &near_maker, NULL, 0);
            else memcpy(&slots[n], from, size);
            n += slots_of(a);
            continue;
        }
        }
        slots[n++] = w;
    }
    // The frame: the return address, and the arguments from a multiple of 16 on.
    char *arguments = l.failed ? NULL : lend(&l, 4 * n + 16);
    uint32_t *frame = arguments ? (uint32_t *)(lend(&l, 16) ? arguments - 4 : NULL) : NULL;
    if (!frame) {
        bridge_say("a function of the program's can't be called: its stack has no room");
        room_end(&room);
        return none;
    }
    memcpy(arguments, slots, 4 * n);
    *frame = (uint32_t)FIELD(FIELD(t, THREAD_PROCESS), PROCESS_CALL_RETURN);
    mast_runtime_lock();
    uint64_t rip = FIELD(t, RIP), rsp = FIELD(t, RSP);
    FIELD(t, RSP) = (uint64_t)frame;
    FIELD(t, RIP) = function;
    mast_run_guest(t);
    FIELD(t, RIP) = rip;
    FIELD(t, RSP) = rsp;
    uint64_t whole = (uint32_t)FIELD(t, RAX), high = (uint32_t)FIELD(t, RDX);
    char gave = types ? types->result : 'I';
    double real = gave == 'f' || gave == 'd' ? pop_real(t) : 0;
    mast_runtime_unlock();
    bridge_current = t;
    room_now = inside;
    int failed = gave == 'i' && (int32_t)whole < 0;
    const uint8_t *iid = NULL;
    for (int i = 0; types && i < types->count; i++) {
        const Argument *a = &types->a[i];
        if (a->kind == 'q') iid = (const uint8_t *)values[i];
        if (!lent[i]) continue;
        if (a->kind == 'o' || a->kind == 'Q') {
            uint32_t object = *(uint32_t *)(uint64_t)lent[i];
            *(uint64_t *)values[i] = failed ? 0 : narrow_object_in(object, a->kind == 'o' ? a->ref : iid ? interface_of(iid) : NULL, scope);
        } else if (before[i]) {
            size_t near = structure_size(a->structure, 0), far = structure_size(a->structure, 1);
            for (uint32_t k = 0; k < counts[i]; k++) structure_widen(a->structure, (char *)(uint64_t)lent[i] + k * near, (char *)values[i] + k * far, &far_maker, 0, (char *)before[i] + k * near);
        }
    }
    room_end(&room);
    Result r = { whole, 0 };
    switch (gave) {
    case 'l': case 'L': r.whole |= high << 32; break;
    case 'z': r.whole = (uint64_t)(int64_t)(int32_t)whole; break;
    case 'k': r.whole = narrow_handle_in((uint32_t)whole); break;
    case 'O': r.whole = narrow_object_in((uint32_t)whole, types->result_ref, scope); break;
    case 'f': { float f = (float)real; memcpy(&r.real, &f, 4); break; }
    case 'd': memcpy(&r.real, &real, 8); break;
    default: r.whole = gave == 'p' || gave == 'Z' ? whole : extended(gave, whole);
    }
    return r;
}

// Native code called a method of an object of the program's: `registers` is as for mast_from_native.
typedef struct { uint64_t slot, *registers; } Facing;
static void faced(void *at) {
    const Facing *c = at;
    const Face *f = (const Face *)c->registers[0];
    const mbi_interface *of = __atomic_load_n(&f->of, __ATOMIC_ACQUIRE);
    bridge_lock();
    const Types *types = c->slot < of->method_count ? methods_of(of, f->scope)->types[c->slot] : NULL;
    bridge_unlock();
    if (!types) {
        bridge_say("a bridge called method %llu of an object of the program's, which %s hasn't", c->slot, of->name);
        c->registers[0] = 0x80004001;
        c->registers[8] = 0;
        return;
    }
    uint64_t values[MOST_ARGUMENTS], wholes[MOST_ARGUMENTS][4];
    bridge_values(types, c->registers, values, wholes);
    values[0] = f->object;
    uint32_t vtable = *(uint32_t *)(uint64_t)f->object, function = ((uint32_t *)(uint64_t)vtable)[c->slot];
    Result r = narrow_call(function, types, values);
    c->registers[0] = r.whole;
    c->registers[8] = r.real;
}
void mast_from_face(uint64_t slot, uint64_t *registers) {
    Facing c = { slot, registers };
    if (!bridge_enter(faced, &c)) registers[0] = registers[8] = 0;
}
