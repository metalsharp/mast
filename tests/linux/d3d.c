// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// d3d 9|11|12|speed: Direct3D as a Linux program has it that was built for DXVK's and VKD3D-Proton's libraries for Linux: objects whose methods are
// called by their place in the table, wchar_t of 32 bits, and events that are eventfds. Methods are called by number, so it needs no headers.
#include <dlfcn.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } Guid;
static const Guid Factory2 = {0x50c83a1c, 0xe072, 0x4c48, {0x87, 0xb0, 0x36, 0x30, 0xfa, 0x36, 0xa6, 0xd0}}, Texture = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}},
    DxgiDevice = {0x54ec77fa, 0x1377, 0x44e6, {0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c}}, Device12 = {0x189819f1, 0x1db6, 0x4b57, {0xbe, 0x54, 0x18, 0x21, 0x33, 0x9b, 0x85, 0xf7}},
    Queue = {0x0ec870a6, 0x5d7e, 0x4c22, {0x8c, 0xfc, 0x5b, 0xaa, 0xe0, 0x76, 0x16, 0xed}}, Allocator = {0x6102dee4, 0xaf59, 0x4b09, {0xb9, 0x99, 0xb4, 0x4d, 0x73, 0xf0, 0x9b, 0x24}},
    List = {0x5b160d0f, 0xac1b, 0x4185, {0x8b, 0xa8, 0xb3, 0xae, 0x42, 0xa5, 0xa4, 0x55}}, Heap = {0x8efb471d, 0x616c, 0x4f49, {0x90, 0xf7, 0x12, 0x7b, 0xb7, 0x63, 0xfa, 0x51}},
    Fence = {0x0a753dcf, 0xc4d8, 0x4b91, {0xad, 0xf6, 0xbe, 0x5a, 0x60, 0xd9, 0x5a, 0x76}}, Resource = {0x696442be, 0xa72e, 0x4059, {0xbc, 0x79, 0x5b, 0x5c, 0x98, 0x04, 0x0f, 0xad}},
    SwapChain3 = {0x94d99bdb, 0xf1f8, 0x4ab0, {0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1}};

typedef void **Object;
#define M(object, n, result, ...) ((result (*)(Object, ##__VA_ARGS__))(*(void ***)(object))[n])
static int bad;
static int check(const char *what, int good) { printf("%s %s\n", good ? "ok " : "BAD", what); fflush(stdout); bad |= !good; return good; }
static void must(const char *what, int good) { if (!check(what, good)) exit(1); }
static void *from(const char *library, const char *name) {
    void *l = dlopen(library, RTLD_NOW), *f = l ? dlsym(l, name) : NULL;
    if (!f) { puts(dlerror()); exit(1); }
    return f;
}
static uint64_t nanoseconds(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000 + (uint64_t)t.tv_nsec; }
static uint32_t release(Object o) { return M(o, 2, uint32_t)(o); }

static void *display, *made_by_sdl;
static unsigned long window(void) {
    // A program with SDL gives SDL's own window.
    const char *sdl = getenv("D3D_SDL");
    if (sdl && *sdl == '3') {
        must("SDL 3", ((int (*)(uint32_t))from("libSDL3.so.0", "SDL_Init"))(0x20) & 1);
        made_by_sdl = ((void *(*)(const char *, int, int, uint64_t))from("libSDL3.so.0", "SDL_CreateWindow"))("d3d", 320, 200, 0);
    } else if (sdl) {
        must("SDL 2", ((int (*)(uint32_t))from("libSDL2-2.0.so.0", "SDL_Init"))(0x20) == 0);
        made_by_sdl = ((void *(*)(const char *, int, int, int, int, uint32_t))from("libSDL2-2.0.so.0", "SDL_CreateWindow"))("d3d", 0, 0, 320, 200, 4);
    }
    if (sdl) { must("a window of SDL's", made_by_sdl != NULL); return 0; }
    const char *x = "libX11.so.6";
    display = ((void *(*)(const char *))from(x, "XOpenDisplay"))(NULL);
    must("a display", display != NULL);
    unsigned long root = ((unsigned long (*)(void *))from(x, "XDefaultRootWindow"))(display);
    unsigned long w = ((unsigned long (*)(void *, unsigned long, int, int, unsigned, unsigned, unsigned, unsigned long, unsigned long))from(x, "XCreateSimpleWindow"))(display, root, 0, 0, 320, 200, 0, 0, 0);
    ((int (*)(void *, unsigned long))from(x, "XMapWindow"))(display, w);
    ((int (*)(void *, int))from(x, "XSync"))(display, 0);
    return w;
}
// Its first member is all that Linux programs give of a window themselves: DXVK's structure for XCB.
static void *window_for_dxvk(unsigned long w) { if (made_by_sdl) return made_by_sdl; static struct { void *connection; uint32_t window, width, height, minimized; } x = {0}; x.window = (uint32_t)w, x.width = 320, x.height = 200; return &x; }
static const float blue[4] = {.2f, .4f, .8f, 1};

struct swap { uint32_t width, height, format; int stereo; uint32_t samples, quality, usage, buffers, scaling, effect, alpha, flags; };
static Object factory(void) {
    Object f = NULL;
    must("a factory", ((int (*)(uint32_t, const Guid *, Object *))from("libdxvk_dxgi.so.0", "CreateDXGIFactory2"))(0, &Factory2, &f) >= 0 && f);
    return f;
}
static void name_of(Object f) {
    Object adapter = NULL;
    must("an adapter", M(f, 7, int, uint32_t, Object *)(f, 0, &adapter) >= 0);
    struct { wchar_t name[128]; uint32_t vendor, device, system, revision; uint64_t video, ram, shared; uint32_t luid[2]; uint64_t after; } d;
    memset(&d, 0x5A, sizeof d);
    int r = M(adapter, 8, int, void *)(adapter, &d);
    printf("%ls, vendor %x, %llu MB\n", d.name, d.vendor, (unsigned long long)d.video >> 20);
    check("its name", r >= 0 && wcslen(d.name) > 3 && wcslen(d.name) < 100 && d.vendor && d.vendor < 0x10000 && d.video > 1 << 20 && d.after == 0x5A5A5A5A5A5A5A5A);
    release(adapter);
}

static int test_11(int speed) {
    Object device = NULL, context = NULL;
    uint32_t level = 0;
    must("a device", ((int (*)(void *, uint32_t, void *, uint32_t, const uint32_t *, uint32_t, uint32_t, Object *, uint32_t *, Object *))from("libdxvk_d3d11.so.0", "D3D11CreateDevice"))(
        NULL, 1, NULL, 0, NULL, 0, 7, &device, &level, &context) >= 0 && device && context);
    check("its level", level >= 0xb000);
    if (speed) {
        uint64_t a = nanoseconds();
        for (int i = 0; i < 200000; i++) M(device, 1, uint32_t)(device), release(device);
        uint64_t b = nanoseconds();
        for (int i = 0; i < 200000; i++) M(context, 33, void, uint32_t, void *, void *)(context, 0, NULL, NULL);
        uint64_t c = nanoseconds();
        Object t[8] = {0};
        for (int i = 0; i < 200000; i++) M(context, 89, void, uint32_t, Object *, Object *)(context, 8, t, NULL);
        uint64_t d = nanoseconds();
        printf("AddRef %.0f ns, OMSetRenderTargets %.0f ns, OMGetRenderTargets %.0f ns\n", (double)(b - a) / 4e5, (double)(c - b) / 2e5, (double)(d - c) / 2e5);
        return 0;
    }
    // A picture that is cleared, copied and read.
    struct { uint32_t width, height, mips, array, format, samples, quality, usage, bind, cpu, misc; } what = {16, 16, 1, 1, 28, 1, 0, 0, 0x20, 0, 0}, back = what;
    back.usage = 3, back.bind = 0, back.cpu = 0x20000;
    Object picture = NULL, copy = NULL, view = NULL, seen[2] = {0};
    must("textures", M(device, 5, int, void *, void *, Object *)(device, &what, NULL, &picture) >= 0 && M(device, 5, int, void *, void *, Object *)(device, &back, NULL, &copy) >= 0);
    must("a view", M(device, 9, int, Object, void *, Object *)(device, picture, NULL, &view) >= 0);
    M(context, 33, void, uint32_t, Object *, Object)(context, 1, &view, NULL);
    M(context, 89, void, uint32_t, Object *, Object *)(context, 2, seen, NULL);
    check("what is set", seen[0] == view && !seen[1]);
    release(seen[0]);
    M(context, 50, void, Object, const float *)(context, view, blue);
    M(context, 47, void, Object, Object)(context, copy, picture);
    struct { uint8_t *data; uint32_t row, depth; } map = {0};
    must("memory of the GPU's", M(context, 14, int, Object, uint32_t, uint32_t, uint32_t, void *)(context, copy, 0, 1, 0, &map) >= 0 && map.data);
    const uint8_t *p = map.data + 7 * map.row + 5 * 4;
    check("the picture", p[0] == 51 && p[1] == 102 && p[2] == 204 && p[3] == 255);
    M(context, 15, void, Object, uint32_t)(context, copy, 0);

    // The factory by way of the device, as programs do.
    Object dxgi = NULL, adapter = NULL, f = NULL, chain = NULL;
    must("DXGI's device", M(device, 0, int, const Guid *, Object *)(device, &DxgiDevice, &dxgi) >= 0 && M(dxgi, 7, int, Object *)(dxgi, &adapter) >= 0 && M(adapter, 6, int, const Guid *, Object *)(adapter, &Factory2, &f) >= 0);
    name_of(f);
    unsigned long w = window();
    struct swap s = {320, 200, 28, 0, 1, 0, 0x20, 2, 0, 4, 0, 0};
    must("a swap chain", M(f, 15, int, Object, void *, struct swap *, void *, Object, Object *)(f, device, window_for_dxvk(w), &s, NULL, NULL, &chain) >= 0 && chain);
    for (int i = 0; i < 180; i++) {
        Object buffer = NULL, target = NULL;
        if (M(chain, 9, int, uint32_t, const Guid *, Object *)(chain, 0, &Texture, &buffer) < 0 || M(device, 9, int, Object, void *, Object *)(device, buffer, NULL, &target) < 0) return check("a frame", 0);
        M(context, 50, void, Object, const float *)(context, target, blue);
        release(target), release(buffer);
        int r = M(chain, 8, int, uint32_t, uint32_t)(chain, 1, 0);
        if (r < 0) return check("a frame is shown", 0);
    }
    check("frames", 1);
    M(context, 33, void, uint32_t, Object *, Object)(context, 0, NULL, NULL);
    release(chain), release(f), release(adapter), release(dxgi), release(view), release(copy), release(picture), release(context);
    uint32_t left = release(device);
    check("all is given back", !left || getenv("D3D_KEEPS"));     // Apple's engine keeps some of it for itself
    return bad;
}

static int test_12(void) {
    Object device = NULL, queue = NULL, allocator = NULL, list = NULL, heap = NULL, fence = NULL, first = NULL, chain = NULL, buffers[2];
    must("a device", ((int (*)(void *, uint32_t, const Guid *, Object *))from("libvkd3d-proton-d3d12.so", "D3D12CreateDevice"))(NULL, 0xb000, &Device12, &device) >= 0 && device);
    check("a name", M(device, 6, int, const wchar_t *)(device, L"Linux \U0001F427") >= 0);
    struct { int type, priority; uint32_t flags, node; } q = {0};
    must("a queue", M(device, 8, int, void *, const Guid *, Object *)(device, &q, &Queue, &queue) >= 0);
    struct { int type, priority; uint32_t flags, node; } again = {9, 9, 9, 9};
    M(queue, 18, void *, void *)(queue, &again);
    check("a structure that is given back", again.type == 0 && again.priority == 0 && again.flags == 0 && again.node < 2);
    must("an allocator", M(device, 9, int, uint32_t, const Guid *, Object *)(device, 0, &Allocator, &allocator) >= 0);
    must("a list", M(device, 12, int, uint32_t, uint32_t, Object, Object, const Guid *, Object *)(device, 0, 0, allocator, NULL, &List, &list) >= 0 && M(list, 9, int)(list) >= 0);
    struct { int type; uint32_t count, flags, node; } h = {2, 2, 0, 0};
    must("descriptors", M(device, 14, int, void *, const Guid *, Object *)(device, &h, &Heap, &heap) >= 0);
    uint64_t at = 0;
    M(heap, 9, void *, uint64_t *)(heap, &at);
    check("where they are", at != 0);
    must("a fence", M(device, 36, int, uint64_t, uint32_t, const Guid *, Object *)(device, 0, 0, &Fence, &fence) >= 0);

    Object f = factory();
    name_of(f);
    unsigned long w = window();
    struct swap s = {320, 200, 28, 0, 1, 0, 0x20, 2, 0, 4, 0, 0x40};
    must("a swap chain", M(f, 15, int, Object, void *, struct swap *, void *, Object, Object *)(f, queue, window_for_dxvk(w), &s, NULL, NULL, &first) >= 0 && M(first, 0, int, const Guid *, Object *)(first, &SwapChain3, &chain) >= 0);
    M(chain, 31, int, uint32_t)(chain, 1);
    intptr_t next = M(chain, 33, intptr_t)(chain);
    check("a file that says when the next frame may begin", next > 0 && next < 1024);
    uint32_t step = M(device, 15, uint32_t, uint32_t)(device, 2);
    for (uint32_t i = 0; i < 2; i++) {
        must("a buffer", M(chain, 9, int, uint32_t, const Guid *, Object *)(chain, i, &Resource, &buffers[i]) >= 0);
        M(device, 20, void, Object, void *, uint64_t)(device, buffers[i], NULL, at + i * step);
    }
    int event = eventfd(0, 0), waits = 0;
    for (uint64_t i = 1; i <= 180; i++) {
        struct pollfd p = {(int)next, POLLIN, 0};
        uint64_t n;
        waits += poll(&p, 1, 2000) == 1 && read((int)next, &n, 8) == 8;
        uint32_t now = M(chain, 36, uint32_t)(chain);
        if (M(allocator, 8, int)(allocator) < 0 || M(list, 10, int, Object, Object)(list, allocator, NULL) < 0) return check("a list again", 0);
        struct { uint32_t type, flags; Object what; uint32_t part, before, after; } b = {0, 0, buffers[now], ~0u, 0, 4};
        M(list, 26, void, uint32_t, void *)(list, 1, &b);
        M(list, 48, void, uint64_t, const float *, uint32_t, void *)(list, at + now * step, blue, 0, NULL);
        b.before = 4, b.after = 0;
        M(list, 26, void, uint32_t, void *)(list, 1, &b);
        if (M(list, 9, int)(list) < 0) return check("a list is closed", 0);
        M(queue, 10, void, uint32_t, Object *)(queue, 1, &list);
        if (M(chain, 8, int, uint32_t, uint32_t)(chain, 1, 0) < 0) return check("a frame is shown", 0);
        M(queue, 14, int, Object, uint64_t)(queue, fence, i);
        if (M(fence, 9, int, uint64_t, void *)(fence, i, (void *)(intptr_t)event) < 0) return check("an event", 0);
        struct pollfd e = {event, POLLIN, 0};
        if (poll(&e, 1, 5000) != 1 || read(event, &n, 8) != 8 || M(fence, 8, uint64_t)(fence) < i) return check("the GPU is done", 0);
    }
    check("frames, each with an event", 1);
    printf("%d of 180 waits\n", waits);
    check("waits for the next frame", waits > 170);
    release(buffers[0]), release(buffers[1]), release(chain), release(first), release(f), release(fence), release(heap), release(list), release(allocator), release(queue), release(device);
    return bad;
}

static int test_9(void) {
    Object d3d = ((Object (*)(uint32_t))from("libdxvk_d3d9.so.0", "Direct3DCreate9"))(32), device = NULL, back = NULL, copy = NULL;
    must("Direct3D 9", d3d != NULL);
    struct { char driver[512], description[512], name[32]; uint32_t rest[16]; } id = {0};
    check("the card", M(d3d, 5, int, uint32_t, uint32_t, void *)(d3d, 0, 0, &id) >= 0 && id.description[0]);
    puts(id.description);
    unsigned long w = window();
    struct { uint32_t width, height, format, buffers, samples, quality, effect; void *window; int windowed, depth; uint32_t depth_format, flags, rate, interval; } p = {320, 200, 22, 1, 0, 0, 1, window_for_dxvk(w), 1, 0, 0, 0, 0, 1};
    must("a device", M(d3d, 16, int, uint32_t, uint32_t, void *, uint32_t, void *, Object *)(d3d, 0, 1, window_for_dxvk(w), 0x40, &p, &device) >= 0 && device);
    must("the buffer", M(device, 18, int, uint32_t, uint32_t, uint32_t, Object *)(device, 0, 0, 0, &back) >= 0 && M(device, 36, int, uint32_t, uint32_t, uint32_t, uint32_t, Object *, void *)(device, 320, 200, 22, 2, &copy, NULL) >= 0);
    for (int i = 0; i < 180; i++) {
        if (M(device, 43, int, uint32_t, void *, uint32_t, uint32_t, float, uint32_t)(device, 0, NULL, 1, 0xFF3366CC, 1, 0) < 0) return check("clearing", 0);
        if (!i) {
            struct { int row; uint8_t *data; } l = {0};
            must("reading", M(device, 32, int, Object, Object)(device, back, copy) >= 0 && M(copy, 13, int, void *, void *, uint32_t)(copy, &l, NULL, 0x10) >= 0);
            check("the picture", l.data[0] == 0xCC && l.data[1] == 0x66 && l.data[2] == 0x33);
            M(copy, 14, int)(copy);
        }
        if (M(device, 17, int, void *, void *, void *, void *)(device, NULL, NULL, NULL, NULL) < 0) return check("a frame is shown", 0);
    }
    check("frames", 1);
    release(copy), release(back), release(device), release(d3d);
    return bad;
}

int main(int count, char **a) {
    const char *what = count > 1 ? a[1] : "";
    if (!strcmp(what, "9")) return test_9();
    if (!strcmp(what, "11")) return test_11(0);
    if (!strcmp(what, "speed")) return test_11(1);
    if (!strcmp(what, "12")) return test_12();
    puts("d3d 9|11|12|speed");
    return 2;
}
