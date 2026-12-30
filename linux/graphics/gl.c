// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// GLX and EGL, from Khronos' and SGI's specifications, on WineMetalGL's WGL. A window of X11's has one pixel format there, and a "device
// context" is the window itself: WGL asks for that by functions of user32 and gdi32, which are here too.
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "graphics.h"
#define COUNT(a) (sizeof(a) / sizeof *(a))

// == WGL ==

static struct {
    void *(*create)(uint64_t dc), *(*create_with)(uint64_t dc, void *share, const int *attributes);
    int (*destroy)(void *context), (*current)(uint64_t draw, uint64_t read, void *context), (*set_format)(uint64_t dc, int format, const void *what), (*get_format)(uint64_t dc);
    int (*swap)(uint64_t dc), (*interval)(int), (*attributes)(uint64_t dc, int format, int layer, uint32_t count, const int *names, int *values);
    int (*copy)(void *from, void *to, uint32_t mask);
    void *(*pbuffer)(uint64_t dc, int format, int width, int height, const int *attributes);
    uint64_t (*pbuffer_dc)(void *pbuffer);
    int (*pbuffer_release)(void *pbuffer, uint64_t dc), (*pbuffer_destroy)(void *pbuffer), (*bind)(void *pbuffer, int buffer), (*unbind)(void *pbuffer, int buffer);
    uint64_t (*address)(const char *name);
} wgl;

struct config {
    int color, red, green, blue, alpha, depth, stencil, accumulation, auxiliary, samples, twice, stereo, pbuffer, srgb, most_width, most_height, window;
};
static struct config configs[512];       // from 1 on
static int config_count;
static const int config_names[] = {0x2014, 0x2015, 0x2017, 0x2019, 0x201B, 0x2022, 0x2023, 0x201D, 0x2024, 0x2042, 0x2011, 0x2012, 0x202D, 0x20A9, 0x202F, 0x2030, 0x2001};
_Static_assert(COUNT(config_names) == sizeof(struct config) / sizeof(int), "configs");

static void *extension_of(const char *name) {
    struct entry *e = entry_at(wgl.address(name));
    return e ? e->function : NULL;
}
static void begin(void) {
#define GET(field, name) wgl.field = (__typeof__(wgl.field))export_of("opengl32.dll", name)
    GET(address, "wglGetProcAddress");
    if (!wgl.address) return;
    GET(create, "wglCreateContext"), GET(destroy, "wglDeleteContext"), GET(set_format, "wglSetPixelFormat"), GET(get_format, "wglGetPixelFormat");
    GET(swap, "wglSwapBuffers"), GET(copy, "wglCopyContext");
#undef GET
#define GET(field, name) wgl.field = (__typeof__(wgl.field))extension_of(name)
    GET(create_with, "wglCreateContextAttribsARB"), GET(current, "wglMakeContextCurrentARB"), GET(interval, "wglSwapIntervalEXT");
    GET(attributes, "wglGetPixelFormatAttribivARB"), GET(pbuffer, "wglCreatePbufferARB"), GET(pbuffer_dc, "wglGetPbufferDCARB");
    GET(pbuffer_release, "wglReleasePbufferDCARB"), GET(pbuffer_destroy, "wglDestroyPbufferARB"), GET(bind, "wglBindTexImageARB"), GET(unbind, "wglReleaseTexImageARB");
#undef GET
    int n = 0;
    if (!wgl.attributes || !wgl.current || !wgl.create_with || !wgl.attributes(0, 1, 0, 1, &(int){0x2000}, &n)) return;
    if (n >= (int)COUNT(configs)) n = COUNT(configs) - 1;
    for (int i = 1; i <= n; i++) if (!wgl.attributes(0, i, 0, COUNT(config_names), config_names, (int *)&configs[i])) return;
    config_count = n;
}
static bool ready(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, begin);
    return config_count > 0;
}

// A device context of a window is the window's number. Those with something in the upper half are ours: 1 for windows that nobody has, on which
// contexts are made, and 2 for pbuffers.
#define NOWHERE (1ull << 32)
#define PBUFFER (2ull << 32)
uint64_t gl_program_function(uint32_t number, const uint64_t *a) {
    static _Atomic uint64_t next = PBUFFER;
    switch (number) {
    case 1: return a[0] >> 32 > 1 ? 0 : a[0];   // WindowFromDC
    case 2: return ++next;                      // CreateCompatibleDC
    }
    return 1;                                   // DeleteDC
}
static bool format(uint64_t dc, int config) { return wgl.get_format(dc) || wgl.set_format(dc, config, NULL); }
static uint64_t nowhere(int config) {
    static _Atomic uint64_t next = NOWHERE;
    uint64_t dc = ++next;
    return format(dc, config) ? dc : 0;
}

// Commands of OpenGL's, which the bridge knows by name. Those of newer versions than 1.1 it gives only while there is a context.
bool gl_resolve(struct entry *e) {
    if (!ready()) return false;
    const mbi_module *m = module_of("opengl32.dll");
    for (size_t i = 0; i < m->export_count; i++) if (m->exports[i].name && !strcmp(m->exports[i].name, e->name)) return entry_set(e, m->exports[i].function, m->exports[i].types);
    struct entry *found = entry_at(wgl.address(e->name));
    if (!found || !found->function) return false;
    const char *name = e->name;
    void *function = found->function;
    struct entry made = *found;
    made.name = name, made.function = NULL;
    *e = made;
    __atomic_store_n(&e->function, function, __ATOMIC_RELEASE);
    return true;
}
static void *command(const char *name) {
    struct entry *e = entry_at(stub_of(name));
    return !e ? NULL : e->function || gl_resolve(e) ? e->function : NULL;
}

// == What both have ==

struct context { void *gl; int config; uint64_t home; int client, major; _Atomic int used; bool gone; };
struct drawable { uint64_t dc, id; void *pbuffer; int config, width, height; bool native; struct drawable *next; };
static struct drawable *drawables;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static _Thread_local struct { struct context *context; void *display; struct drawable *draw_surface, *read_surface; uint64_t draw, read; int interval; } now;

static struct context *context_new(int config, struct context *share, const int *attributes) {
    if (!ready() || config < 1 || config > config_count) return NULL;
    uint64_t home = nowhere(config);
    void *gl = !home ? NULL : attributes || share ? wgl.create_with(home, share ? share->gl : NULL, attributes ? attributes : (int[]){0}) : wgl.create(home);
    if (!gl) return NULL;
    struct context *c = calloc(1, sizeof *c);
    *c = (struct context){.gl = gl, .config = config, .home = home, .client = 0x30A2};
    return c;
}
static void context_drop(struct context *c) {
    if (c->gone && !c->used) wgl.destroy(c->gl), free(c);
}
static bool make_current(struct context *c, uint64_t draw, uint64_t read) {
    struct context *before = now.context;
    if (!c) { if (before) wgl.current(0, 0, NULL); }
    else if (!format(draw, c->config) || !format(read, c->config) || !wgl.current(draw, read, c->gl)) return false;
    now.context = c;
    if (c) c->used++;
    if (before) before->used--, context_drop(before);
    return true;
}
// The program's own connection may still have what it asked for of a window.
static void sync_window(void *display, uint64_t window) {
    static _Thread_local uint64_t last;
    if (window >> 32 || window == last || !display) return;
    last = window;
    uint64_t f = import_of(IMPORT_SYNC);
    if (f) call_guest(f, (uint64_t[]){(uint64_t)display, 0}, 2);
}
static struct drawable *pbuffer_new(int config, int width, int height) {
    void *p = wgl.pbuffer(0, config, width > 0 ? width : 1, height > 0 ? height : 1, NULL);
    uint64_t dc = p ? wgl.pbuffer_dc(p) : 0;
    if (!dc) return NULL;
    struct drawable *d = calloc(1, sizeof *d);
    static uint64_t next = 0x7D000000;
    pthread_mutex_lock(&lock);
    *d = (struct drawable){.dc = dc, .id = ++next, .pbuffer = p, .config = config, .width = width, .height = height, .next = drawables};
    drawables = d;
    pthread_mutex_unlock(&lock);
    return d;
}
static struct drawable *drawable_of(uint64_t id) {
    pthread_mutex_lock(&lock);
    struct drawable *d = drawables;
    while (d && d->id != id) d = d->next;
    pthread_mutex_unlock(&lock);
    return d;
}
static void drawable_drop(struct drawable *d) {
    if (!d) return;
    pthread_mutex_lock(&lock);
    for (struct drawable **at = &drawables; *at; at = &(*at)->next) if (*at == d) { *at = d->next; break; }
    pthread_mutex_unlock(&lock);
    if (d->pbuffer) wgl.pbuffer_release(d->pbuffer, d->dc), wgl.pbuffer_destroy(d->pbuffer);
    free(d);
}
static uint64_t dc_of(uint64_t id) { struct drawable *d = id < 0x7D000000 ? NULL : drawable_of(id); return d ? d->dc : id; }
static void size_of(uint64_t id, int *width, int *height) {
    struct drawable *d = id < 0x7D000000 ? NULL : drawable_of(id);
    mbi_window info = {.size = sizeof info};
    if (d && d->pbuffer) *width = d->width, *height = d->height;
    else if (bridge_host.window_info(d ? d->dc : id, &info) == MBI_OK) *width = info.width, *height = info.height;
    else *width = *height = 0;
}
static uint64_t function_address(const char *name) { return name ? stub_of(name) : 0; }

// == GLX ==

enum { BAD_ATTRIBUTE = 2, NO_EXTENSION = 3, BAD_VISUAL = 4, BAD_CONTEXT = 5, ANY = -1 };
struct visual { void *visual; uint64_t id; int screen, depth, class_; uint64_t red, green, blue; int entries, bits; };

static int glx_attribute(int config, int name, int *value) {
    if (config < 1 || config > config_count) return BAD_VISUAL;
    const struct config *c = &configs[config];
    switch (name) {
    case 1: case 4: case 0x8012: *value = 1; break;             // USE_GL, RGBA, X_RENDERABLE
    case 2: *value = c->red + c->green + c->blue + c->alpha; break;
    case 3: *value = 0; break;
    case 5: *value = c->twice; break;
    case 6: *value = c->stereo; break;
    case 7: *value = c->auxiliary; break;
    case 8: *value = c->red; break;
    case 9: *value = c->green; break;
    case 10: *value = c->blue; break;
    case 11: *value = c->alpha; break;
    case 12: *value = c->depth; break;
    case 13: *value = c->stencil; break;
    case 14: case 15: case 16: case 17: *value = c->accumulation / 4; break;
    case 0x20: case 0x23: *value = 0x8000; break;               // CONFIG_CAVEAT, TRANSPARENT_TYPE
    case 0x24: case 0x25: case 0x26: case 0x27: case 0x28: *value = 0; break;
    case 0x22: *value = 0x8002; break;                          // TRUE_COLOR
    case 0x800B: *value = 0x21; break;                          // VISUAL_ID
    case 0x800C: *value = 0; break;
    case 0x8010: *value = (c->window ? 3 : 0) | (c->pbuffer ? 4 : 0); break;
    case 0x8011: *value = 1; break;
    case 0x8013: *value = config; break;
    case 0x8016: *value = c->most_width; break;
    case 0x8017: *value = c->most_height; break;
    case 0x8018: *value = c->most_width * c->most_height; break;
    case 100000: *value = c->samples > 0; break;
    case 100001: *value = c->samples; break;
    case 0x20B2: *value = c->srgb; break;
    case 0x20B0: case 0x20D0: case 0x20D1: case 0x20D2: case 0x20D3: *value = 0; break;
    case 0x20D4: *value = 0; break;
    case 0x8060: *value = 0x8063; break;                        // SWAP_METHOD_OML: undefined
    default: return BAD_ATTRIBUTE;
    }
    return 0;
}

// The best first: fewer samples than others that do, two buffers, more depth where some was asked for.
struct wants { int least[8]; int samples, twice, stereo, kinds, srgb, id, buffer; };     // red green blue alpha depth stencil accumulation auxiliary
static const struct wants *sorting_for;
static int order(const void *a, const void *b) {
    const struct config *x = &configs[*(const int *)a], *y = &configs[*(const int *)b];
    const struct wants *w = sorting_for;
    int cx = (w->least[0] > 0) * x->red + (w->least[1] > 0) * x->green + (w->least[2] > 0) * x->blue + (w->least[3] > 0) * x->alpha;
    int cy = (w->least[0] > 0) * y->red + (w->least[1] > 0) * y->green + (w->least[2] > 0) * y->blue + (w->least[3] > 0) * y->alpha;
    // Ten bits only for those who ask for more than eight.
    int tx = x->red > 8 && w->least[0] <= 8, ty = y->red > 8 && w->least[0] <= 8;
    if (tx != ty) return tx - ty;
    if (cx != cy) return cy - cx;
    if (x->color != y->color) return x->color - y->color;
    if (x->twice != y->twice) return y->twice - x->twice;
    if (x->samples != y->samples) return x->samples - y->samples;
    if (x->depth != y->depth) return w->least[4] > 0 ? y->depth - x->depth : x->depth - y->depth;
    if (x->stencil != y->stencil) return x->stencil - y->stencil;
    if (x->accumulation != y->accumulation) return x->accumulation - y->accumulation;
    return *(const int *)a - *(const int *)b;
}
static int choose(const struct wants *w, int *out) {
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
    int n = 0;
    for (int i = 1; i <= config_count; i++) {
        const struct config *c = &configs[i];
        const int has[8] = {c->red, c->green, c->blue, c->alpha, c->depth, c->stencil, c->accumulation / 4, c->auxiliary};
        bool good = c->samples >= w->samples && (w->twice == ANY || w->twice == c->twice) && (w->stereo == ANY || w->stereo == c->stereo) && (w->srgb == ANY || w->srgb <= c->srgb)
            && (w->id == ANY || w->id == i) && (!(w->kinds & 3) || c->window) && (!(w->kinds & 4) || c->pbuffer) && c->red + c->green + c->blue + c->alpha >= w->buffer;
        for (int k = 0; k < 8; k++) good = good && has[k] >= w->least[k];
        if (good) out[n++] = i;
    }
    pthread_mutex_lock(&one);
    sorting_for = w;
    qsort(out, (size_t)n, sizeof *out, order);
    pthread_mutex_unlock(&one);
    return n;
}

static bool glx_wants(const int *a, bool visual, struct wants *w) {
    *w = (struct wants){.twice = visual ? 0 : ANY, .stereo = 0, .kinds = 1, .srgb = ANY, .id = ANY};
    while (a && *a) {
        int name = *a++, value = 1;
        // The older call has some attributes that are only there or not.
        if (!visual || (name != 1 && name != 4 && name != 5 && name != 6)) value = *a++;
        if (value == ANY && name != 5) continue;
        switch (name) {
        case 2: w->buffer = value; break;
        case 5: w->twice = value; break;
        case 6: w->stereo = value; break;
        case 7: w->least[7] = value; break;
        case 8: case 9: case 10: case 11: case 12: case 13: w->least[name - 8] = value; break;
        case 14: case 15: case 16: case 17: if (value > w->least[6]) w->least[6] = value; break;
        case 0x22: if (value != 0x8002) return false; break;
        case 0x20: if (value != 0x8000) return false; break;
        case 0x8010: w->kinds = value; break;
        case 0x8011: if (!(value & 1)) return false; break;
        case 0x8013: *w = (struct wants){.twice = ANY, .stereo = ANY, .srgb = ANY, .id = value}; return true;
        case 100000: if (value > w->samples) w->samples = value; break;
        case 100001: if (value > w->samples) w->samples = value; break;
        case 0x20B2: w->srgb = value; break;
        case 3: if (value) return false; break;
        }
    }
    return true;
}
static uint64_t guest_alloc(size_t size) { uint64_t f = import_of(IMPORT_MALLOC); return f ? call_guest(f, (uint64_t[]){size}, 1) : 0; }
static uint64_t *config_list(const int *all, int n) {
    uint64_t *out = n ? (uint64_t *)guest_alloc((size_t)n * 8) : NULL;
    for (int i = 0; out && i < n; i++) out[i] = (uint64_t)all[i];
    return out;
}
static uint64_t *glXChooseFBConfig(void *display, int screen, const int *attributes, int *count) {
    struct wants w;
    int all[COUNT(configs)], n = ready() && glx_wants(attributes, false, &w) ? choose(&w, all) : 0;
    *count = n;
    return config_list(all, n);
}
static uint64_t *glXGetFBConfigs(void *display, int screen, int *count) {
    int all[COUNT(configs)];
    struct wants w = {.twice = ANY, .stereo = ANY, .srgb = ANY, .id = ANY};
    int n = ready() ? choose(&w, all) : 0;
    *count = n;
    return config_list(all, n);
}
static int glXGetFBConfigAttrib(void *display, uint64_t config, int name, int *value) { return ready() ? glx_attribute((int)config, name, value) : NO_EXTENSION; }

// Which config a visual was given for: the visual itself is the same for all of them.
static struct { const struct visual *visual; int config; } given[64];
static int given_next;
static struct visual *visual_for(void *display, int config) {
    uint64_t f = import_of(IMPORT_VISUALS);
    struct visual *want = (struct visual *)guest_alloc(sizeof *want + 8), *found;
    if (!f || !want) return NULL;
    memset(want, 0, sizeof *want + 8);
    want->id = 0x21;
    found = (struct visual *)call_guest(f, (uint64_t[]){(uint64_t)display, 1, (uint64_t)want, (uint64_t)(want + 1)}, 4);
    call_guest(import_of(IMPORT_FREE), (uint64_t[]){(uint64_t)want}, 1);
    if (!found) return NULL;
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < COUNT(given); i++) if (given[i].visual == found) given[i].visual = NULL;
    given[given_next].config = config, given[given_next].visual = found;
    given_next = (given_next + 1) % (int)COUNT(given);
    pthread_mutex_unlock(&lock);
    return found;
}
static int config_of(const struct visual *v) {
    int config = 0, all[COUNT(configs)];
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < COUNT(given); i++) if (v && given[i].visual == v) config = given[i].config;
    pthread_mutex_unlock(&lock);
    if (config) return config;
    struct wants usual = {.least = {8, 8, 8, 8, 24, 8}, .twice = 1, .kinds = 1, .srgb = ANY, .id = ANY};
    return choose(&usual, all) ? all[0] : 0;
}
static struct visual *glXGetVisualFromFBConfig(void *display, uint64_t config) { return ready() && config - 1 < (uint64_t)config_count ? visual_for(display, (int)config) : NULL; }
static struct visual *glXChooseVisual(void *display, int screen, const int *attributes) {
    struct wants w;
    int all[COUNT(configs)];
    return ready() && glx_wants(attributes, true, &w) && choose(&w, all) ? visual_for(display, all[0]) : NULL;
}
static int glXGetConfig(void *display, const struct visual *v, int name, int *value) { return ready() ? glx_attribute(config_of(v), name, value) : NO_EXTENSION; }

static struct context *glXCreateContext(void *display, const struct visual *v, struct context *share, int direct) { return ready() ? context_new(config_of(v), share, NULL) : NULL; }
static struct context *glXCreateNewContext(void *display, uint64_t config, int type, struct context *share, int direct) { return context_new((int)config, share, NULL); }
static struct context *glXCreateContextAttribsARB(void *display, uint64_t config, struct context *share, int direct, const int *attributes) {
    // The names and values are WGL's too, but for one that only GLX has.
    int to[64], n = 0;
    for (const int *a = attributes; a && *a && n < 60; a += 2) if (*a != 0x8011) to[n++] = a[0], to[n++] = a[1];
    to[n] = 0;
    return context_new((int)config, share, to);
}
static void glXDestroyContext(void *display, struct context *c) { if (c) c->gone = true, context_drop(c); }
static int glXMakeContextCurrent(void *display, uint64_t draw, uint64_t read, struct context *c) {
    if (!ready()) return 0;
    if (c && draw) { sync_window(display, draw); if (read != draw) sync_window(display, read); }
    if (!make_current(c, c && !draw ? c->home : dc_of(draw), c && !read ? c->home : dc_of(read))) return 0;
    now.display = c ? display : NULL, now.draw = c ? draw : 0, now.read = c ? read : 0;
    return 1;
}
static int glXMakeCurrent(void *display, uint64_t drawable, struct context *c) { return glXMakeContextCurrent(display, drawable, drawable, c); }
static void glXCopyContext(void *display, struct context *from, struct context *to, uint64_t mask) { if (from && to) wgl.copy(from->gl, to->gl, (uint32_t)mask); }
static void glXSwapBuffers(void *display, uint64_t drawable) { if (ready()) wgl.swap(dc_of(drawable)); }
static struct context *glXGetCurrentContext(void) { return now.context; }
static void *glXGetCurrentDisplay(void) { return now.display; }
static uint64_t glXGetCurrentDrawable(void) { return now.draw; }
static uint64_t glXGetCurrentReadDrawable(void) { return now.read; }
static int glXIsDirect(void *display, struct context *c) { return 1; }
static int glXQueryExtension(void *display, int *error, int *event) { if (error) *error = 0; if (event) *event = 0; return ready(); }
static int glXQueryVersion(void *display, int *major, int *minor) { if (major) *major = 1; if (minor) *minor = 4; return ready(); }
static const char glx_extensions[] =
    "GLX_ARB_create_context GLX_ARB_create_context_no_error GLX_ARB_create_context_profile GLX_ARB_framebuffer_sRGB GLX_ARB_get_proc_address GLX_ARB_multisample "
    "GLX_EXT_create_context_es2_profile GLX_EXT_create_context_es_profile GLX_EXT_framebuffer_sRGB GLX_EXT_swap_control GLX_EXT_swap_control_tear GLX_EXT_visual_info "
    "GLX_EXT_visual_rating GLX_MESA_swap_control GLX_SGI_swap_control";
static const char *glXQueryExtensionsString(void *display, int screen) { return glx_extensions; }
static const char *glXGetClientString(void *display, int name) { return name == 1 ? "MetalSharp" : name == 2 ? "1.4 Mast" : name == 3 ? glx_extensions : NULL; }
static const char *glXQueryServerString(void *display, int screen, int name) { return glXGetClientString(display, name); }
static uint64_t glXCreateWindow(void *display, uint64_t config, uint64_t window, const int *attributes) {
    if (!ready()) return 0;
    sync_window(display, window);
    format(window, (int)config);
    return window;
}
static void glXDestroyWindow(void *display, uint64_t window) {}
static uint64_t glXCreatePbuffer(void *display, uint64_t config, const int *a) {
    int width = 0, height = 0;
    for (; a && *a; a += 2) { if (a[0] == 0x8041) width = a[1]; if (a[0] == 0x8040) height = a[1]; }
    struct drawable *d = ready() && config - 1 < (uint64_t)config_count ? pbuffer_new((int)config, width, height) : NULL;
    return d ? d->id : 0;
}
static void glXDestroyPbuffer(void *display, uint64_t id) { drawable_drop(drawable_of(id)); }
// What OpenGL draws in one of these stays there, and X11 doesn't see it.
static uint64_t pixmap(int config) {
    static bool said;
    if (!said) said = true, say("a program draws with OpenGL in a pixmap, which X11 won't show");
    struct drawable *d = ready() ? pbuffer_new(config, 1024, 1024) : NULL;
    return d ? d->id : 0;
}
static uint64_t glXCreatePixmap(void *display, uint64_t config, uint64_t from, const int *a) { return pixmap((int)config); }
static uint64_t glXCreateGLXPixmap(void *display, const struct visual *v, uint64_t from) { return pixmap(ready() ? config_of(v) : 0); }
static void glXQueryDrawable(void *display, uint64_t id, int name, unsigned *value) {
    int width, height;
    size_of(id, &width, &height);
    struct drawable *d = drawable_of(id);
    if (!value) return;
    switch (name) {
    case 0x801D: *value = (unsigned)width; break;
    case 0x801E: *value = (unsigned)height; break;
    case 0x801B: *value = 1; break;
    case 0x8013: *value = d ? (unsigned)d->config : ready() ? (unsigned)wgl.get_format(id) : 0; break;
    case 0x20F1: *value = now.interval ? (unsigned)abs(now.interval) : 0; break;
    case 0x20F2: *value = 8; break;
    default: *value = 0;
    }
}
static int glXQueryContext(void *display, struct context *c, int name, int *value) {
    if (!c) return BAD_CONTEXT;
    if (name == 0x8013) *value = c->config; else if (name == 0x8011) *value = 0x8014; else if (name == 0x800C) *value = 0; else return BAD_ATTRIBUTE;
    return 0;
}
static void glXSelectEvent(void *display, uint64_t drawable, uint64_t mask) {}
static void glXGetSelectedEvent(void *display, uint64_t drawable, uint64_t *mask) { if (mask) *mask = 0; }
static int set_interval(int n) { if (!now.context) return BAD_CONTEXT; now.interval = n; return wgl.interval(n) ? 0 : BAD_CONTEXT; }
static void glXSwapIntervalEXT(void *display, uint64_t drawable, int n) { set_interval(n); }
static int glXGetSwapIntervalMESA(void) { return now.interval; }
static void glXUseXFont(uint64_t font, int first, int count, int list) { say("a program wants letters of X11's in OpenGL, which aren't there"); }
static void glXWaitGL(void) { void (*finish)(void) = command("glFinish"); if (finish && now.context) finish(); }
static void nothing(void) {}

// == EGL ==

enum { EGL_GOOD = 0x3000, NOT_INITIALIZED, BAD_ACCESS, BAD_ALLOC, BAD_EGL_ATTRIBUTE, BAD_CONFIG, BAD_EGL_CONTEXT, BAD_CURRENT, BAD_DISPLAY, BAD_MATCH, BAD_PIXMAP, BAD_NATIVE_WINDOW, BAD_PARAMETER, BAD_SURFACE };
static _Thread_local int egl_error = EGL_GOOD, egl_interface = 0x30A0;
static _Thread_local bool egl_current;
struct display { void *native; int platform; bool begun, made; };
static struct display displays[16];
struct sync { void *of; };

static uint64_t bad(int error) { egl_error = error; return 0; }
static uint64_t fine(uint64_t v) { egl_error = EGL_GOOD; return v; }
static bool usable(struct display *d) {
    if (d < displays || d >= displays + COUNT(displays) || !d->made) return bad(BAD_DISPLAY);
    return d->begun || bad(NOT_INITIALIZED);
}
static struct display *display_for(int platform, void *native) {
    if (platform != 0x31D5 && platform != 0x31DC && platform != 0x31DD) { bad(BAD_PARAMETER); return NULL; }
    struct display *found = NULL;
    pthread_mutex_lock(&lock);
    for (size_t i = 0; i < COUNT(displays) && !found; i++) if (!displays[i].made || (displays[i].native == native && displays[i].platform == platform)) found = &displays[i];
    if (found) found->native = native, found->platform = platform, found->made = true;
    pthread_mutex_unlock(&lock);
    return found;
}
static struct display *eglGetDisplay(void *native) { return display_for(0x31D5, native); }
static struct display *eglGetPlatformDisplay(int platform, void *native, const void *attributes) { return display_for(platform, native); }
static int eglInitialize(struct display *d, int *major, int *minor) {
    if (d < displays || d >= displays + COUNT(displays) || !d->made) return (int)bad(BAD_DISPLAY);
    if (!ready()) return (int)bad(NOT_INITIALIZED);
    d->begun = true;
    if (major) *major = 1;
    if (minor) *minor = 5;
    return (int)fine(1);
}
static int eglTerminate(struct display *d) { if (d < displays || d >= displays + COUNT(displays) || !d->made) return (int)bad(BAD_DISPLAY); d->begun = false; return (int)fine(1); }
static int eglGetError(void) { int e = egl_error; egl_error = EGL_GOOD; return e; }
static const char *eglQueryString(struct display *d, int name) {
    if (!d && name == 0x3055)
        return (const char *)fine((uint64_t)"EGL_EXT_client_extensions EGL_EXT_platform_base EGL_EXT_platform_x11 EGL_EXT_platform_xcb EGL_KHR_client_get_all_proc_addresses EGL_KHR_platform_x11 EGL_MESA_platform_surfaceless");
    if (!d && name == 0x3054) return (const char *)fine((uint64_t)"1.5 Mast");
    if (!usable(d)) return NULL;
    switch (name) {
    case 0x3053: return (const char *)fine((uint64_t)"MetalSharp");
    case 0x3054: return (const char *)fine((uint64_t)"1.5 Mast");
    case 0x308D: return (const char *)fine((uint64_t)"OpenGL OpenGL_ES");
    case 0x3055: return (const char *)fine((uint64_t)"EGL_KHR_create_context EGL_KHR_create_context_no_error EGL_KHR_fence_sync EGL_KHR_get_all_proc_addresses EGL_KHR_no_config_context EGL_KHR_surfaceless_context EGL_KHR_wait_sync");
    }
    return (const char *)bad(BAD_PARAMETER);
}

static bool egl_has(int i) { return configs[i].window && configs[i].twice; }
static int egl_attribute(int i, int name, int *value) {
    const struct config *c = &configs[i];
    switch (name) {
    case 0x3020: *value = c->red + c->green + c->blue + c->alpha; break;
    case 0x3021: *value = c->alpha; break;
    case 0x3022: *value = c->blue; break;
    case 0x3023: *value = c->green; break;
    case 0x3024: *value = c->red; break;
    case 0x3025: *value = c->depth; break;
    case 0x3026: *value = c->stencil; break;
    case 0x3027: case 0x3034: case 0x3041: *value = 0x3038; break;
    case 0x3028: *value = i; break;
    case 0x3029: case 0x3035: case 0x3036: case 0x3037: case 0x3039: case 0x303A: case 0x303B: case 0x303D: case 0x303E: *value = 0; break;
    case 0x302A: *value = c->most_height; break;
    case 0x302B: *value = c->most_width * c->most_height; break;
    case 0x302C: *value = c->most_width; break;
    case 0x302D: *value = 1; break;
    case 0x302E: *value = 0x21; break;
    case 0x302F: *value = 4; break;             // TrueColor
    case 0x3031: *value = c->samples; break;
    case 0x3032: *value = c->samples > 0; break;
    case 0x3033: *value = 4 | (c->pbuffer ? 1 : 0); break;
    case 0x303C: *value = 8; break;
    case 0x303F: *value = 0x308E; break;
    case 0x3040: case 0x3042: *value = 1 | 4 | 8 | 0x40; break;
    default: return (int)bad(BAD_EGL_ATTRIBUTE);
    }
    return (int)fine(1);
}
static int give_configs(const int *all, int n, uint64_t *out, int most, int *count) {
    if (!count) return (int)bad(BAD_PARAMETER);
    int to = 0;
    for (int i = 0; i < n; i++) { if (!egl_has(all[i])) continue; if (out && to >= most) break; if (out) out[to] = (uint64_t)all[i]; to++; }
    *count = to;
    return (int)fine(1);
}
static int eglGetConfigs(struct display *d, uint64_t *out, int most, int *count) {
    int all[COUNT(configs)];
    for (int i = 0; i < config_count; i++) all[i] = i + 1;
    return usable(d) ? give_configs(all, config_count, out, most, count) : 0;
}
static int eglChooseConfig(struct display *d, const int *a, uint64_t *out, int most, int *count) {
    if (!usable(d)) return 0;
    struct wants w = {.twice = 1, .stereo = ANY, .kinds = 1, .srgb = ANY, .id = ANY};
    bool none = false;
    for (; a && *a != 0x3038; a += 2) {
        int v = a[1];
        if (v == ANY) continue;
        switch (a[0]) {
        case 0x3024: w.least[0] = v; break;
        case 0x3023: w.least[1] = v; break;
        case 0x3022: w.least[2] = v; break;
        case 0x3021: w.least[3] = v; break;
        case 0x3025: w.least[4] = v; break;
        case 0x3026: w.least[5] = v; break;
        case 0x3020: w.buffer = v; break;
        case 0x3031: case 0x3032: if (v > w.samples) w.samples = v; break;
        case 0x3028: w.id = v; break;
        case 0x3033: w.kinds = (v & 4 ? 1 : 0) | (v & 1 ? 4 : 0); none |= (v & ~(1 | 4 | 0x400)) != 0; break;
        case 0x3027: case 0x3034: none |= v != 0x3038; break;
        case 0x3040: case 0x3042: none |= (v & ~(1 | 4 | 8 | 0x40)) != 0; break;
        case 0x302E: none |= v != 0x21; break;
        }
    }
    int all[COUNT(configs)];
    return give_configs(all, none ? 0 : choose(&w, all), out, most, count);
}
static int eglGetConfigAttrib(struct display *d, uint64_t config, int name, int *value) {
    if (!usable(d)) return 0;
    return config - 1 < (uint64_t)config_count ? egl_attribute((int)config, name, value) : (int)bad(BAD_CONFIG);
}
static int eglBindAPI(int which) { if (which != 0x30A0 && which != 0x30A2) return (int)bad(BAD_PARAMETER); egl_interface = which; return (int)fine(1); }
static int eglQueryAPI(void) { return egl_interface; }

static struct context *eglCreateContext(struct display *d, uint64_t config, struct context *share, const int *a) {
    if (!usable(d)) return NULL;
    if (!config) { struct wants w = {.least = {8, 8, 8, 8, 24, 8}, .twice = 1, .kinds = 1, .srgb = ANY, .id = ANY}; int all[COUNT(configs)]; config = choose(&w, all) ? (uint64_t)all[0] : 0; }
    if (config - 1 >= (uint64_t)config_count) { bad(BAD_CONFIG); return NULL; }
    int major = 1, minor = 0, flags = 0, profile = 0, no_error = 0, to[16], n = 0;
    for (; a && *a != 0x3038; a += 2) switch (a[0]) {
        case 0x3098: major = a[1]; break;
        case 0x30FB: minor = a[1]; break;
        case 0x30FC: flags |= a[1]; break;
        case 0x30FD: profile = a[1]; break;
        case 0x31B0: flags |= a[1] ? 1 : 0; break;
        case 0x31B1: flags |= a[1] ? 2 : 0; break;
        case 0x31B2: case 0x31BD: case 0x3138: case 0x30BF: break;      // how a reset is told: there is none
        case 0x31B3: no_error = a[1]; break;
        default: bad(BAD_EGL_ATTRIBUTE); return NULL;
        }
    bool es = egl_interface == 0x30A0;
    to[n++] = 0x2091, to[n++] = major, to[n++] = 0x2092, to[n++] = minor;
    if (es) to[n++] = 0x9126, to[n++] = 4;
    else if (major > 3 || (major == 3 && minor >= 2)) to[n++] = 0x9126, to[n++] = profile ? profile : 1;
    if (flags & 3) to[n++] = 0x2094, to[n++] = flags & (es ? 1 : 3);
    if (no_error) to[n++] = 0x31B3, to[n++] = 1;
    to[n] = 0;
    struct context *c = context_new((int)config, share, to);
    if (!c) { bad(BAD_MATCH); return NULL; }
    c->client = egl_interface, c->major = major;
    return (struct context *)fine((uint64_t)c);
}
static int eglDestroyContext(struct display *d, struct context *c) {
    if (!usable(d)) return 0;
    if (!c) return (int)bad(BAD_EGL_CONTEXT);
    c->gone = true;
    context_drop(c);
    return (int)fine(1);
}

static struct drawable *window_surface(struct display *d, uint64_t config, uint64_t window) {
    if (!usable(d)) return NULL;
    if (config - 1 >= (uint64_t)config_count) { bad(BAD_CONFIG); return NULL; }
    if (d->platform == 0x31D5) sync_window(d->native, window);
    if (!window || window >> 32 || !frames_known((uint32_t)window)) { bad(BAD_NATIVE_WINDOW); return NULL; }
    if (!format(window, (int)config)) { bad(BAD_MATCH); return NULL; }
    struct drawable *s = calloc(1, sizeof *s);
    *s = (struct drawable){.dc = window, .id = window, .config = (int)config, .native = true};
    return (struct drawable *)fine((uint64_t)s);
}
static struct drawable *eglCreateWindowSurface(struct display *d, uint64_t config, uint64_t window, const int *a) { return window_surface(d, config, window); }
static struct drawable *eglCreatePlatformWindowSurface(struct display *d, uint64_t config, const void *window, const void *a) {
    if (!usable(d)) return NULL;
    if (!window) { bad(BAD_NATIVE_WINDOW); return NULL; }
    return window_surface(d, config, d->platform == 0x31DC ? *(const uint32_t *)window : *(const uint64_t *)window);
}
static struct drawable *eglCreatePbufferSurface(struct display *d, uint64_t config, const int *a) {
    if (!usable(d)) return NULL;
    if (config - 1 >= (uint64_t)config_count) { bad(BAD_CONFIG); return NULL; }
    int width = 0, height = 0;
    for (; a && *a != 0x3038; a += 2) { if (a[0] == 0x3057) width = a[1]; if (a[0] == 0x3056) height = a[1]; }
    struct drawable *s = pbuffer_new((int)config, width, height);
    if (!s) { bad(BAD_ALLOC); return NULL; }
    return (struct drawable *)fine((uint64_t)s);
}
static struct drawable *no_surface(struct display *d) { if (usable(d)) bad(BAD_MATCH); return NULL; }
static int eglDestroySurface(struct display *d, struct drawable *s) {
    if (!usable(d)) return 0;
    if (!s) return (int)bad(BAD_SURFACE);
    if (now.draw_surface == s || now.read_surface == s) { if (s->native) return (int)fine(1); }     // what is current stays, and it is little
    drawable_drop(s);
    return (int)fine(1);
}
static int eglMakeCurrent(struct display *d, struct drawable *draw, struct drawable *read, struct context *c) {
    if (c && !usable(d)) return 0;
    if (!ready()) return (int)bad(NOT_INITIALIZED);
    if (!c && (draw || read)) return (int)bad(BAD_MATCH);
    if (!make_current(c, c ? draw ? draw->dc : c->home : 0, c ? read ? read->dc : c->home : 0)) return (int)bad(BAD_ACCESS);
    now.display = c ? d : NULL, now.draw_surface = c ? draw : NULL, now.read_surface = c ? read : NULL;
    egl_current = c != NULL;
    return (int)fine(1);
}
static int eglSwapBuffers(struct display *d, struct drawable *s) {
    if (!usable(d)) return 0;
    if (!s) return (int)bad(BAD_SURFACE);
    return (int)(wgl.swap(s->dc) ? fine(1) : bad(BAD_NATIVE_WINDOW));
}
static int eglSwapInterval(struct display *d, int n) { if (!usable(d)) return 0; return (int)(set_interval(n < 0 ? 0 : n) ? bad(BAD_EGL_CONTEXT) : fine(1)); }
static int eglQuerySurface(struct display *d, struct drawable *s, int name, int *value) {
    if (!usable(d)) return 0;
    if (!s) return (int)bad(BAD_SURFACE);
    int width = s->width, height = s->height;
    if (s->native) size_of(s->dc, &width, &height);
    switch (name) {
    case 0x3057: *value = width; break;
    case 0x3056: *value = height; break;
    case 0x3028: *value = s->config; break;
    case 0x3086: *value = 0x3084; break;
    case 0x3093: *value = 0x3095; break;
    case 0x3099: *value = 0x309A; break;
    case 0x3058: case 0x3082: case 0x3083: *value = 0; break;
    case 0x3080: case 0x3081: *value = 0x305C; break;
    case 0x3090: case 0x3091: case 0x3092: *value = -1; break;
    case 0x309D: *value = 0x3089; break;            // GL_COLORSPACE_SRGB
    default: return (int)bad(BAD_EGL_ATTRIBUTE);
    }
    return (int)fine(1);
}
static int eglSurfaceAttrib(struct display *d, struct drawable *s, int name, int value) { return usable(d) ? (int)fine(1) : 0; }
static int eglQueryContext(struct display *d, struct context *c, int name, int *value) {
    if (!usable(d)) return 0;
    if (!c) return (int)bad(BAD_EGL_CONTEXT);
    switch (name) {
    case 0x3028: *value = c->config; break;
    case 0x3097: *value = c->client; break;
    case 0x3098: *value = c->major; break;
    case 0x3086: *value = now.draw_surface ? 0x3084 : 0x3038; break;
    default: return (int)bad(BAD_EGL_ATTRIBUTE);
    }
    return (int)fine(1);
}
static struct context *eglGetCurrentContext(void) { return egl_current ? now.context : NULL; }
static void *eglGetCurrentDisplay(void) { return egl_current ? now.display : NULL; }
static struct drawable *eglGetCurrentSurface(int which) { return !egl_current ? NULL : which == 0x305A ? now.read_surface : now.draw_surface; }
static int eglReleaseThread(void) { if (egl_current) make_current(NULL, 0, 0), egl_current = false; egl_error = EGL_GOOD, egl_interface = 0x30A0; return 1; }
static int egl_wait(void) { glXWaitGL(); return (int)fine(1); }
static int egl_no(struct display *d) { return (int)bad(BAD_MATCH); }
static void *no_image(struct display *d) { bad(BAD_PARAMETER); return NULL; }

static struct sync *eglCreateSync(struct display *d, int type, const void *a) {
    void *(*fence)(uint32_t, uint32_t) = command("glFenceSync");
    if (!usable(d)) return NULL;
    if (type != 0x30F9) { bad(BAD_EGL_ATTRIBUTE); return NULL; }
    if (!fence || !now.context) { bad(BAD_MATCH); return NULL; }
    struct sync *s = calloc(1, sizeof *s);
    s->of = fence(0x9117, 0);
    return (struct sync *)fine((uint64_t)s);
}
static int eglDestroySync(struct display *d, struct sync *s) {
    void (*drop)(void *) = command("glDeleteSync");
    if (!s) return (int)bad(BAD_PARAMETER);
    if (drop && now.context) drop(s->of);
    free(s);
    return (int)fine(1);
}
static int eglClientWaitSync(struct display *d, struct sync *s, int flags, uint64_t time) {
    uint32_t (*wait)(void *, uint32_t, uint64_t) = command("glClientWaitSync");
    if (!s || !wait || !now.context) return (int)bad(BAD_PARAMETER);
    uint32_t r = wait(s->of, flags & 1, time);
    return r == 0x911B ? 0x30F5 : r == 0x911D ? (int)bad(BAD_PARAMETER) : 0x30F6;
}
static int eglWaitSync(struct display *d, struct sync *s, int flags) {
    void (*wait)(void *, uint32_t, uint64_t) = command("glWaitSync");
    if (!s || !wait || !now.context) return (int)bad(BAD_PARAMETER);
    wait(s->of, 0, ~0ull);
    return (int)fine(1);
}
static int sync_attribute(struct sync *s, int name) {
    if (name == 0x30F7) return 0x30F9;
    if (name == 0x30F8) return 0x30F0;
    return name == 0x30F1 ? (eglClientWaitSync(NULL, s, 0, 0) == 0x30F6 ? 0x30F2 : 0x30F3) : 0;
}
static int eglGetSyncAttrib(struct display *d, struct sync *s, int name, uint64_t *value) { if (!s || !value) return (int)bad(BAD_PARAMETER); *value = (uint64_t)sync_attribute(s, name); return (int)fine(1); }
static int eglGetSyncAttribKHR(struct display *d, struct sync *s, int name, int *value) { if (!s || !value) return (int)bad(BAD_PARAMETER); *value = sync_attribute(s, name); return (int)fine(1); }

void *gl_find(const char *name, const char **types) {
#define F(name, types) {#name, types, name}
    static const struct { const char *name, *types; void *function; } all[] = {
        F(glXChooseFBConfig, "ppipp"), F(glXChooseVisual, "ppip"), F(glXCopyContext, "vpppL"), F(glXCreateContext, "ppppi"), F(glXCreateContextAttribsARB, "ppLpip"),
        F(glXCreateGLXPixmap, "LppL"), F(glXCreateNewContext, "ppLipi"), F(glXCreatePbuffer, "LpLp"), F(glXCreatePixmap, "LpLLp"), F(glXCreateWindow, "LpLLp"),
        F(glXDestroyContext, "vpp"), {"glXDestroyGLXPixmap", "vpL", glXDestroyPbuffer}, F(glXDestroyPbuffer, "vpL"), {"glXDestroyPixmap", "vpL", glXDestroyPbuffer},
        F(glXDestroyWindow, "vpL"), F(glXGetClientString, "ppi"), F(glXGetConfig, "ippip"), F(glXGetCurrentContext, "p"), F(glXGetCurrentDisplay, "p"),
        F(glXGetCurrentDrawable, "L"), F(glXGetCurrentReadDrawable, "L"), F(glXGetFBConfigAttrib, "ipLip"), F(glXGetFBConfigs, "ppip"),
        {"glXGetProcAddress", "Lp", function_address}, {"glXGetProcAddressARB", "Lp", function_address}, F(glXGetSelectedEvent, "vpLp"), F(glXGetSwapIntervalMESA, "i"),
        F(glXGetVisualFromFBConfig, "ppL"), F(glXIsDirect, "ipp"), F(glXMakeContextCurrent, "ipLLp"), F(glXMakeCurrent, "ipLp"), F(glXQueryContext, "ippip"),
        F(glXQueryDrawable, "vpLip"), F(glXQueryExtension, "ippp"), F(glXQueryExtensionsString, "ppi"), F(glXQueryServerString, "ppii"), F(glXQueryVersion, "ippp"),
        F(glXSelectEvent, "vpLL"), F(glXSwapBuffers, "vpL"), F(glXSwapIntervalEXT, "vpLi"), {"glXSwapIntervalMESA", "ii", set_interval}, {"glXSwapIntervalSGI", "ii", set_interval},
        F(glXUseXFont, "vLiii"), F(glXWaitGL, "v"), {"glXWaitX", "v", nothing},
        F(eglBindAPI, "ii"), {"eglBindTexImage", "ippi", egl_no}, F(eglChooseConfig, "ippLip"), F(eglClientWaitSync, "ippiL"), {"eglClientWaitSyncKHR", "ippiL", eglClientWaitSync},
        {"eglCopyBuffers", "ippL", egl_no}, F(eglCreateContext, "ppLpp"), {"eglCreateImage", "pppipp", no_image}, {"eglCreateImageKHR", "pppipp", no_image},
        {"eglCreatePbufferFromClientBuffer", "ppipLp", no_surface}, F(eglCreatePbufferSurface, "ppLp"), {"eglCreatePixmapSurface", "ppLLp", no_surface},
        {"eglCreatePlatformPixmapSurface", "ppLpp", no_surface}, {"eglCreatePlatformPixmapSurfaceEXT", "ppLpp", no_surface}, F(eglCreatePlatformWindowSurface, "ppLpp"),
        {"eglCreatePlatformWindowSurfaceEXT", "ppLpp", eglCreatePlatformWindowSurface}, F(eglCreateSync, "ppip"), {"eglCreateSyncKHR", "ppip", eglCreateSync},
        F(eglCreateWindowSurface, "ppLLp"), F(eglDestroyContext, "ipp"), {"eglDestroyImage", "ipp", egl_no}, {"eglDestroyImageKHR", "ipp", egl_no}, F(eglDestroySurface, "ipp"),
        F(eglDestroySync, "ipp"), {"eglDestroySyncKHR", "ipp", eglDestroySync}, F(eglGetConfigAttrib, "ipLip"), F(eglGetConfigs, "ippip"), F(eglGetCurrentContext, "p"),
        F(eglGetCurrentDisplay, "p"), F(eglGetCurrentSurface, "pi"), F(eglGetDisplay, "pp"), F(eglGetError, "i"), F(eglGetPlatformDisplay, "pipp"),
        {"eglGetPlatformDisplayEXT", "pipp", eglGetPlatformDisplay}, {"eglGetProcAddress", "Lp", function_address}, F(eglGetSyncAttrib, "ippip"), F(eglGetSyncAttribKHR, "ippip"),
        F(eglInitialize, "ippp"), F(eglMakeCurrent, "ipppp"), F(eglQueryAPI, "i"), F(eglQueryContext, "ippip"), F(eglQueryString, "ppi"), F(eglQuerySurface, "ippip"),
        {"eglReleaseTexImage", "ippi", egl_no}, F(eglReleaseThread, "i"), F(eglSurfaceAttrib, "ippii"), F(eglSwapBuffers, "ipp"), F(eglSwapInterval, "ipi"), F(eglTerminate, "ip"),
        {"eglWaitClient", "i", egl_wait}, {"eglWaitGL", "i", egl_wait}, {"eglWaitNative", "ii", egl_wait}, F(eglWaitSync, "ippi"), {"eglWaitSyncKHR", "ippi", eglWaitSync},
    };
#undef F
    if (strncmp(name, "glX", 3) && strncmp(name, "egl", 3)) return NULL;
    for (size_t i = 0; i < COUNT(all); i++) if (!strcmp(all[i].name, name)) { *types = all[i].types; return all[i].function; }
    return NULL;
}
