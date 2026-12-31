// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Calls between the program's code, with the System V ABI for x86-64, and the Mac's.
#include <dlfcn.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "graphics.h"
#include "../../cpu/state.h"

const struct linux_calls *linux_calls;
enum { RAX, RCX, RDX, RBX, RSP, RBP, RSI, RDI };
enum { DYNAMIC = 8192, FIRST_DYNAMIC = 0x4D080000, LIBRARIES = 3, SOME = 4096 };

void say(const char *format, ...) {
    va_list list;
    va_start(list, format);
    fputs("mast: ", stderr);
    vfprintf(stderr, format, list);
    fputc('\n', stderr);
    va_end(list);
}

// == Functions that the program can call ==

static struct library libraries[LIBRARIES];
static struct entry own[LIBRARIES][SOME], dynamic[DYNAMIC];
static uint64_t dynamic_stubs;
static uint32_t dynamic_count;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static bool kind_of(const char **types, uint8_t *kind) {
    char c = *(*types)++;
    switch (c) {
    case 'v': case 'f': case 'd': *kind = (uint8_t)c; return true;
    case 'b': *kind = 0x81; return true;
    case 'B': *kind = 1; return true;
    case 'h': *kind = 0x82; return true;
    case 'H': *kind = 2; return true;
    case 'i': *kind = 0x84; return true;
    case 'I': *kind = 4; return true;
    case 's': { char *end; if (strtol(*types, &end, 10) > 8 || *end != ';') return false; *types = end + 1; *kind = 8; return true; }     // in a register, as a number
    case '{': { const char *end = strchr(*types, '}'); if (!end) return false; *types = end + 1; *kind = 8; return true; }
    case 'l': case 'L': case 'p': case 'z': case 'Z': case 'k': case 'S': case 'W': case 'c': case 'o': case 'O': case 'q': case 'Q': *kind = 8; return true;
    }
    return false;       // larger structures by value, which no function here has
}
bool entry_set(struct entry *e, void *function, const char *types) {
    while (*types == '_' || *types == '%') types++;
    struct entry made = {.name = e->name, .shape = e->shape};
    if (!kind_of(&types, &made.gives)) return false;
    made.simple = made.gives == 'v' || made.gives == 8 || made.gives == 4 || made.gives == 0x84;
    while (*types) {
        if (made.count == sizeof made.takes || !kind_of(&types, &made.takes[made.count])) return false;
        uint8_t k = made.takes[made.count++];
        made.simple &= k == 8 || k == 4 || k == 0x84;
    }
    made.simple &= made.count <= 8;
    *e = made;
    __atomic_store_n(&e->function, function, __ATOMIC_RELEASE);
    return true;
}
uint64_t stub_of(const char *name) {
    // The names are in order.
    for (int i = 0; i < LIBRARIES; i++) {
        const struct library *l = &libraries[i];
        for (uint32_t low = 0, high = l->count; low < high;) {
            uint32_t middle = (low + high) / 2;
            int order = strcmp((const char *)l->names + l->names[middle], name);
            if (!order) return l->stubs + middle * 16ull;
            if (order < 0) low = middle + 1; else high = middle;
        }
    }
    return 0;
}
struct entry *entry_at(uint64_t address) {
    if (address - dynamic_stubs < DYNAMIC * 16ull) return &dynamic[(address - dynamic_stubs) / 16];
    for (int i = 0; i < LIBRARIES; i++) if (address - libraries[i].stubs < libraries[i].count * 16ull) return &own[i][(address - libraries[i].stubs) / 16];
    return NULL;
}
uint64_t import_of(int which) {
    for (int i = 0; i < LIBRARIES; i++) if (libraries[i].imports && libraries[i].imports[which]) return libraries[i].imports[which];
    return 0;
}

static mbi_addr function_for_program(void *function, const char *types, const void *const *refs) {
    mbi_addr at = 0;
    pthread_mutex_lock(&lock);
    if (dynamic_stubs && dynamic_count < DYNAMIC && entry_set(&dynamic[dynamic_count], function, types)) at = dynamic_stubs + dynamic_count++ * 16ull;
    pthread_mutex_unlock(&lock);
    if (!at) say("a function with the types %s can't be given to the program", types);
    return at;
}
static mbi_addr export_for_program(const char *module, const char *name) {
    // Each has one address, however the program found it.
    uint64_t at = stub_of(name);
    if (at) return at;
    const mbi_module *m = module_of(module);
    static struct { const mbi_export *of; mbi_addr at; } known[2048];
    for (size_t i = 0; m && i < m->export_count; i++) {
        const mbi_export *e = &m->exports[i];
        if (!e->name || strcmp(e->name, name) || !e->function) continue;
        size_t n = (uintptr_t)e / sizeof *e % 2048;
        if (known[n].of == e) return known[n].at;
        mbi_addr a = function_for_program(e->function, e->types, e->refs);
        if (!known[n].of) known[n].at = a, known[n].of = e;
        return a;
    }
    return 0;
}

// == From the program to native code ==

struct numbers { uint64_t whole, real; };
__attribute__((naked)) static struct numbers enter_native(void *function, const uint64_t *integers, const double *reals, const void *stack, size_t size) {
    // The size is a multiple of 16.
    __asm__("stp x29, x30, [sp, #-16]!\n mov x29, sp\n mov x16, x0\n mov x17, x1\n sub sp, sp, x4\n mov x9, sp\n"
            "1: cbz x4, 2f\n ldp x10, x11, [x3], #16\n stp x10, x11, [x9], #16\n sub x4, x4, #16\n b 1b\n"
            "2: ldp d0, d1, [x2]\n ldp d2, d3, [x2, #16]\n ldp d4, d5, [x2, #32]\n ldp d6, d7, [x2, #48]\n"
            "ldp x0, x1, [x17]\n ldp x2, x3, [x17, #16]\n ldp x4, x5, [x17, #32]\n ldp x6, x7, [x17, #48]\n blr x16\n"
            "fmov x1, d0\n mov sp, x29\n ldp x29, x30, [sp], #16\n ret");
}
static uint64_t widened(uint64_t v, uint8_t kind) {
    switch (kind) {
    case 1: return (uint8_t)v;
    case 0x81: return (uint32_t)(int8_t)v;
    case 2: return (uint16_t)v;
    case 0x82: return (uint32_t)(int16_t)v;
    case 4: case 0x84: return (uint32_t)v;
    }
    return v;
}

// Where argument `i` of a call is.
static uint64_t *place_of(uint64_t *r, const struct entry *e, int i) {
    static const uint8_t place[6] = {RDI, RSI, RDX, 10, 8, 9};
    int ints = 0, floats = 0;
    uint64_t *stack = (uint64_t *)r[RSP] + 1;
    for (int k = 0;; k++) {
        bool real = e->takes[k] == 'f' || e->takes[k] == 'd';
        uint64_t *at = real ? floats < 8 ? (uint64_t *)((char *)r + CPU_VECTORS + 16 * floats++) : stack++ : ints < 6 ? &r[place[ints++]] : stack++;
        if (k == i) return at;
    }
}
static void call_plain(uint64_t *r, const struct entry *e);
static void call(uint64_t *r, const struct entry *e) {
    if (!e->shape) { call_plain(r, e); return; }
    uint64_t v[sizeof e->takes], before[sizeof e->takes], kept[2];
    for (int i = 0; i < e->count; i++) v[i] = before[i] = *place_of(r, e, i);
    if (!d3d_before(e->shape, v, kept)) { r[RAX] = d3d_missing(""); return; }
    for (int i = 0; i < e->count; i++) if (v[i] != before[i]) *place_of(r, e, i) = v[i];
    call_plain(r, e);
    r[RAX] = d3d_after(e->shape, v, kept, r[RAX]);
}
static void call_plain(uint64_t *r, const struct entry *e) {
    typedef uint64_t (*Simple)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    const uint64_t *stack = (const uint64_t *)r[RSP] + 1;
    if (e->simple) {
        uint64_t more[2] = {0};
        if (e->count > 6) more[0] = stack[0], more[1] = e->count > 7 ? stack[1] : 0;
        uint64_t v = ((Simple)e->function)(r[RDI], r[RSI], r[RDX], r[10], r[8], r[9], more[0], more[1]);
        r[RAX] = e->gives == 8 ? v : (uint32_t)v;
        return;
    }
    const uint64_t whole[6] = {r[RDI], r[RSI], r[RDX], r[10], r[8], r[9]};
    double *vectors = (double *)((char *)r + CPU_VECTORS);
    uint64_t integers[8] = {0};
    double reals[8] = {0};
    _Alignas(16) uint8_t rest[32 * 8] = {0};
    int ints = 0, floats = 0, x = 0, d = 0;
    size_t used = 0;
    for (int i = 0; i < e->count; i++) {
        uint8_t k = e->takes[i];
        bool real = k == 'f' || k == 'd';
        uint64_t v;
        if (real) { if (floats < 8) memcpy(&v, (char *)vectors + 16 * floats++, 8); else v = *stack++; }
        else v = widened(ints < 6 ? whole[ints++] : *stack++, k);
        if (real && d < 8) memcpy(&reals[d++], &v, 8);
        else if (!real && x < 8) integers[x++] = v;
        else {
            // On the Mac an argument on the stack takes only the room that it needs.
            size_t size = k == 'f' ? 4 : k == 'd' ? 8 : k & 0x7F;
            used = (used + size - 1) & ~(size - 1);
            memcpy(rest + used, &v, size);
            used += size;
        }
    }
    struct numbers n = enter_native(e->function, integers, reals, rest, (used + 15) & ~15ull);
    if (e->gives == 'f' || e->gives == 'd') { memset((char *)r + CPU_VECTORS, 0, 16); memcpy((char *)r + CPU_VECTORS, &n.real, e->gives == 'f' ? 4 : 8); }
    else if (e->gives != 'v') r[RAX] = e->gives == 0x81 ? (uint64_t)(int8_t)n.whole : e->gives == 0x82 ? (uint64_t)(int16_t)n.whole : widened(n.whole, e->gives);
}

// == From native code to the program ==

static uint64_t return_stub;

uint64_t call_guest(uint64_t function, const uint64_t *integers, int count) {
    uint64_t *r = linux_calls->registers();
    if (!r || !return_stub || !function) return 0;
    uint64_t kept[16], rip = r[CPU_RIP / 8], flags = r[CPU_FLAGS / 8];
    memcpy(kept, r, sizeof kept);
    static const uint8_t place[6] = {RDI, RSI, RDX, RCX, 8, 9};
    int more = count > 6 ? count - 6 : 0;
    // Past what the function that called may have below its stack, and as the ABI wants it: a multiple of 16 before the call.
    uint64_t *sp = (uint64_t *)(((r[RSP] - 128) & ~15ull) - (uint64_t)((more + 1) & ~1) * 8);
    for (int i = 0; i < more; i++) sp[i] = integers[6 + i];
    for (int i = 0; i < 6; i++) r[place[i]] = i < count ? integers[i] : 0;
    *--sp = return_stub;
    r[RSP] = (uint64_t)sp;
    r[RAX] = 0;
    r[CPU_RIP / 8] = function;
    linux_calls->go();
    uint64_t gave = r[RDI];
    memcpy(r, kept, sizeof kept);
    r[CPU_RIP / 8] = rip, r[CPU_FLAGS / 8] = flags;
    return gave;
}

// Every callback of OpenGL's and Vulkan's has integers and pointers only, and ten at most.
static mbi_status describe_program_function(mbi_addr function, const char *types, const void *const *refs) { return MBI_OK; }

uint64_t graphics_called(uint64_t function, const uint64_t *x, const uint64_t *stack) {
    if (!linux_calls->registers()) {
        static bool said;
        if (!said) said = true, say("a function of the program's was called on a thread that isn't one of its own, and left out");
        return 0;
    }
    uint64_t all[10];
    memcpy(all, x, 64);
    all[8] = stack[0], all[9] = stack[1];
    return call_guest(function, all, 10);
}
// A thread comes here in place of an address of the program's, see host_fault in main.c.
__attribute__((naked)) static void enter_guest(void) {
    __asm__("stp x29, x30, [sp, #-16]!\n mov x29, sp\n sub sp, sp, #64\n"
            "stp x0, x1, [sp]\n stp x2, x3, [sp, #16]\n stp x4, x5, [sp, #32]\n stp x6, x7, [sp, #48]\n"
            "mov x0, x16\n mov x1, sp\n add x2, x29, #16\n bl _graphics_called\n mov sp, x29\n ldp x29, x30, [sp], #16\n ret");
}
static uint64_t call_program(mbi_addr function, const char *types, const uint64_t *arguments) {
    // Some that the bridges ask for are Windows' own, which this library has.
    if (function < 0x1000) return gl_program_function((uint32_t)function, arguments);
    int count = 0;
    uint8_t kind;
    for (types++; *types && kind_of(&types, &kind); count++) {}
    return call_guest(function, arguments, count);
}

// == Libraries ==

static void begin(uint64_t *r) {
    // As library.py has it: which of the two, how many functions, and where the rest is from here.
    const uint32_t *d = (const uint32_t *)r[RDI];
    const char *base = (const char *)d;
    if (d[0] != 0x3154534D || d[1] >= LIBRARIES || d[2] > SOME) { say("a library that isn't of this Mast"); return; }
    struct library l = {.first = 0x4D010000 + 0x10000 * d[1], .count = d[2], .stubs = (uint64_t)base + (uint64_t)(int64_t)(int32_t)d[3],
                        .names = (const uint32_t *)(base + (int32_t)d[4]), .imports = (const uint64_t *)(base + (int32_t)d[5])};
    pthread_mutex_lock(&lock);
    for (uint32_t i = 0; i < l.count; i++) own[d[1]][i].name = (const char *)l.names + l.names[i];
    libraries[d[1]] = l;
    if (!dynamic_stubs) dynamic_stubs = (uint64_t)base + (uint64_t)(int64_t)(int32_t)d[6];
    if (!return_stub) return_stub = (uint64_t)base + (uint64_t)(int64_t)(int32_t)d[7];
    pthread_mutex_unlock(&lock);
}

static struct { const char *folder, *library; const mbi_bridge *bridge; bool tried; } bridges[BRIDGES] = {{"WineMetalGL", "libwinemetalgl.dylib"}, {"MetalVulkan", "libmetalvulkan.dylib"},
    {"Mullion", "libmullion.dylib"}, {"D3DMetal", "libd3dmetal-bridge.dylib"}};
static void load(int i) {
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&one);
    if (!bridges[i].tried) {
        // Beside the framework's other bridges: this library is in Helpers/mast-linux.app/Contents/Frameworks.
        const char *given = getenv("MAST_LINUX_BRIDGES");
        char path[2048];
        Dl_info own_file;
        if (given) snprintf(path, sizeof path, "%s/%s/%s", given, bridges[i].folder, bridges[i].library);
        else if (dladdr((void *)load, &own_file)) {
            snprintf(path, sizeof path, "%s", own_file.dli_fname);
            char *end = strstr(path, "/Helpers/mast-linux.app/");
            snprintf(end ? end : path, sizeof path - (size_t)((end ? end : path) - path), "/Bridges/%s/%s", bridges[i].folder, bridges[i].library);
        }
        void *image = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        mbi_bridge_entry_function entry = image ? (mbi_bridge_entry_function)dlsym(image, "mbi_bridge_entry") : NULL;
        const mbi_bridge *b = entry ? entry() : NULL;
        if (!image) say("no %s: %s", bridges[i].folder, dlerror());
        else if (!b || b->abi_version != MBI_ABI_VERSION || b->process_attach(&bridge_host) != MBI_OK) say("%s can't be used", bridges[i].folder);
        else {
            if (i >= MULLION) d3d_bridge(i, b);
            bridges[i].bridge = b;
        }
        bridges[i].tried = true;
    }
    pthread_mutex_unlock(&one);
}
static const mbi_bridge *loaded(int i) {
    if (!__atomic_load_n(&bridges[i].tried, __ATOMIC_ACQUIRE)) load(i);
    return bridges[i].bridge;
}
int bridge_of(const char *name) {
    if (!strcmp(name, "opengl32.dll")) return OPENGL;
    if (!strcmp(name, "vulkan-1.dll")) return VULKAN;
    // As for Windows programs, whose Direct3D 9 and 10 Apple's has not. Without the person's own copy of it Mullion has all.
    const char *chosen = getenv("MAST_BRIDGES");
    bool apples = chosen && !strncasecmp(chosen, "D3DMetal", 8) && (!strncmp(name, "d3d11", 5) || !strncmp(name, "d3d12", 5) || !strcmp(name, "dxgi.dll"));
    return apples && loaded(D3DMETAL) ? D3DMETAL : MULLION;
}
const mbi_module *module_of(const char *name) {
    int i = bridge_of(name);
    loaded(i);
    const mbi_bridge *b = bridges[i].bridge;
    for (size_t k = 0; b && k < b->module_count; k++) if (!strcmp(b->modules[k].name, name)) return &b->modules[k];
    return NULL;
}
void *export_of(const char *module, const char *name) {
    const mbi_module *m = module_of(module);
    for (size_t i = 0; m && i < m->export_count; i++) if (m->exports[i].name && !strcmp(m->exports[i].name, name)) return m->exports[i].function;
    return NULL;
}

static bool resolve(struct entry *e, int library) {
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
    if (!e->name) return false;
    pthread_mutex_lock(&one);
    if (!e->function) {
        const char *types = NULL;
        void *f = library == 2 ? NULL : library ? vulkan_find(e->name, &types) : gl_find(e->name, &types);
        if (f) entry_set(e, f, types); else if (!library) gl_resolve(e); else if (library == 2) d3d_resolve(e);
    }
    pthread_mutex_unlock(&one);
    return e->function != NULL;
}

static void graphics_call(uint64_t *r, uint32_t number) {
    struct entry *e = NULL;
    int library = -1;
    if (number == CALL_BEGIN) { begin(r); return; }
    if (number - FIRST_DYNAMIC < DYNAMIC) e = &dynamic[number - FIRST_DYNAMIC];
    else if ((library = (int)((number >> 16) - 0x4D01)) >= 0 && library < LIBRARIES && (number & 0xFFFF) < SOME) e = &own[library][number & 0xFFFF];
    if (!e || (!__atomic_load_n(&e->function, __ATOMIC_ACQUIRE) && (library < 0 || !resolve(e, library)))) {
        // As a command of OpenGL's without a context: nothing happens.
        r[RAX] = library == 2 && e && e->name ? d3d_missing(e->name) : 0;
        return;
    }
    call(r, e);
}
static int method(uint64_t *r, uint64_t at) {
    const struct entry *e = method_at(at);
    if (!e) return 0;
    r[10] = r[RCX];         // as the libraries' stubs do before they ask
    call(r, e);
    r[CPU_RIP / 8] = *(const uint64_t *)r[RSP];
    r[RSP] += 8;
    return 1;
}
static void end(void) {
    for (int i = 0; i < BRIDGES; i++) if (bridges[i].bridge && bridges[i].bridge->process_detach) bridges[i].bridge->process_detach();
}

__attribute__((visibility("default"))) const struct linux_graphics *linux_graphics(const struct linux_calls *calls) {
    static const struct linux_graphics mine = {graphics_call, method, enter_guest, end};
    linux_calls = calls;
    host_begin();
    d3d_begin(&bridge_host);
    bridge_host.function_for_program = function_for_program;
    bridge_host.export_for_program = export_for_program;
    bridge_host.describe_program_function = describe_program_function;
    bridge_host.call_program = call_program;
    return &mine;
}
