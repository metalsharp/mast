// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// gpu gl|vulkan|speed: what programs do with OpenGL and Vulkan that a demo doesn't show: functions of the program's that the driver calls, files
// that are read into the GPU's memory, threads, and windows that change their size.
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static void *lib, *x11;
static void *from(void *l, const char *name) { void *f = dlsym(l, name); if (!f) { printf("no %s\n", name); exit(1); } return f; }
static void *(*address)(const char *);
static void *gl(const char *name) { void *f = address(name); if (!f) { printf("no %s\n", name); exit(1); } return f; }
static int bad;
static void check(const char *what, int good) { printf("%s %s\n", good ? "ok " : "BAD", what); bad |= !good; }
static uint64_t nanoseconds(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000 + (uint64_t)t.tv_nsec; }

// A file with known bytes.
static int file_with(uint8_t *to, size_t size) {
    char name[] = "/tmp/gpuXXXXXX";
    int f = mkstemp(name);
    unlink(name);
    for (size_t i = 0; i < size; i++) to[i] = (uint8_t)(i * 7 + i / 256);
    if (write(f, to, size) != (ssize_t)size) exit(1);
    lseek(f, 0, SEEK_SET);
    return f;
}

static int heard;
static char heard_text[64];
static void on_gl(unsigned source, unsigned type, unsigned id, unsigned severity, int length, const char *text, const void *of) {
    heard += source == 0x824A && type == 0x8268 && id == 77 && severity == 0x9146 && of == &heard;
    snprintf(heard_text, sizeof heard_text, "%.*s", length, text);
}
static void *display;
static void *(*create)(void *, void *, void *, int, const int *);
static int (*current)(void *, unsigned long, void *);
static void *second(void *of) {
    // A context of its own that shares, on a thread of its own.
    void **a = of;
    if (!current(display, (unsigned long)a[2], a[0])) return NULL;
    unsigned *buffer = a[1];
    int value = 0;
    ((void (*)(unsigned, unsigned))gl("glBindBuffer"))(0x8892, *buffer);
    ((void (*)(unsigned, long, long, void *))gl("glGetBufferSubData"))(0x8892, 4, 4, &value);
    current(display, 0, NULL);
    return (void *)(long)value;
}
static int test_gl(int speed) {
    if (!(x11 = dlopen("libX11.so.6", RTLD_NOW)) || !(lib = dlopen("libGL.so.1", RTLD_NOW))) { puts(dlerror()); return 1; }
    address = from(lib, "glXGetProcAddress");
    display = ((void *(*)(const char *))from(x11, "XOpenDisplay"))(NULL);
    if (!display) { puts("no display"); return 1; }
    int n = 0;
    void **configs = ((void **(*)(void *, int, const int *, int *))gl("glXChooseFBConfig"))(display, 0, (int[]){0x8011, 1, 8, 8, 9, 8, 10, 8, 12, 24, 5, 1, 0}, &n);
    check("configs", n > 0);
    create = gl("glXCreateContextAttribsARB"), current = gl("glXMakeCurrent");
    int wants[] = {0x2091, 4, 0x2092, 5, 0x2094, 1, 0x9126, 1, 0};
    void *context = create(display, configs[0], NULL, 1, wants), *other = create(display, configs[0], context, 1, wants);
    unsigned long root = ((unsigned long (*)(void *))from(x11, "XDefaultRootWindow"))(display);
    unsigned long window = ((unsigned long (*)(void *, unsigned long, int, int, unsigned, unsigned, unsigned, unsigned long, unsigned long))from(x11, "XCreateSimpleWindow"))(display, root, 0, 0, 200, 100, 0, 0, 0);
    ((int (*)(void *, unsigned long))from(x11, "XMapWindow"))(display, window);
    check("context", context && other && current(display, window, context));
    unsigned (*error)(void) = gl("glGetError");
    if (speed) {
        void (*color)(float, float, float, float) = gl("glClearColor");
        void (*bind)(unsigned, unsigned) = gl("glBindBuffer");
        uint64_t a = nanoseconds();
        for (int i = 0; i < 200000; i++) error();
        uint64_t b = nanoseconds();
        for (int i = 0; i < 200000; i++) bind(0x8892, 0);
        uint64_t c = nanoseconds();
        for (int i = 0; i < 200000; i++) color(0, 0, (float)i, 1);
        uint64_t d = nanoseconds();
        printf("glGetError %.0f ns, glBindBuffer %.0f ns, glClearColor %.0f ns\n", (double)(b - a) / 2e5, (double)(c - b) / 2e5, (double)(d - c) / 2e5);
        return 0;
    }
    ((void (*)(unsigned))gl("glEnable"))(0x92E0);
    ((void (*)(unsigned))gl("glEnable"))(0x8242);
    ((void (*)(void *, const void *))gl("glDebugMessageCallback"))((void *)on_gl, &heard);
    ((void (*)(unsigned, unsigned, unsigned, unsigned, int, const char *))gl("glDebugMessageInsert"))(0x824A, 0x8268, 77, 0x9146, -1, "from the program");
    check("the driver calls the program", heard == 1 && !strcmp(heard_text, "from the program"));

    static uint8_t bytes[70000];
    int file = file_with(bytes, sizeof bytes);
    unsigned buffer = 0;
    ((void (*)(int, unsigned *))gl("glGenBuffers"))(1, &buffer);
    ((void (*)(unsigned, unsigned))gl("glBindBuffer"))(0x8892, buffer);
    ((void (*)(unsigned, long, const void *, unsigned))gl("glBufferData"))(0x8892, sizeof bytes, NULL, 0x88E4);
    void *map = ((void *(*)(unsigned, long, long, unsigned))gl("glMapBufferRange"))(0x8892, 0, sizeof bytes, 2);
    ssize_t got = map ? read(file, map, sizeof bytes) : -1;
    ((unsigned char (*)(unsigned))gl("glUnmapBuffer"))(0x8892);
    static uint8_t back[sizeof bytes];
    ((void (*)(unsigned, long, long, void *))gl("glGetBufferSubData"))(0x8892, 0, sizeof back, back);
    check("a file read into a buffer", got == sizeof bytes && !memcmp(back, bytes, sizeof bytes));

    ((void (*)(void))gl("glFinish"))();
    pthread_t t;
    void *value = NULL;
    pthread_create(&t, NULL, second, (void *[]){other, &buffer, (void *)window});
    pthread_join(t, &value);
    int want;
    memcpy(&want, bytes + 4, 4);
    check("a second context on another thread", (int)(long)value == want);

    void (*color)(float, float, float, float) = gl("glClearColor"), (*clear)(unsigned) = gl("glClear"), (*swap)(void *, unsigned long) = gl("glXSwapBuffers");
    void (*size)(void *, unsigned long, int, unsigned *) = gl("glXQueryDrawable");
    ((int (*)(void *, unsigned long, unsigned, unsigned))from(x11, "XResizeWindow"))(display, window, 320, 240);
    ((int (*)(void *, int))from(x11, "XSync"))(display, 0);
    unsigned width = 0, height = 0;
    for (int i = 0; i < 100 && width != 320; i++) size(display, window, 0x801D, &width), size(display, window, 0x801E, &height), usleep(10000);
    check("the window's new size", width == 320 && height == 240);
    for (int i = 0; i < 20; i++) color(.2f, .4f, .8f, 1), clear(0x4000), swap(display, window);
    uint32_t pixel = 0;
    ((void (*)(unsigned))gl("glReadBuffer"))(0x404);
    ((void (*)(int, int, int, int, unsigned, unsigned, void *))gl("glReadPixels"))(319, 239, 1, 1, 0x1908, 0x1401, &pixel);
    check("a color read back", pixel == 0xFFCC6633);
    check("no error", error() == 0);
    // As games do for a message box, or to ask what system it is.
    FILE *said = popen("echo here", "r");
    char line[16] = "";
    if (said) fgets(line, sizeof line, said);
    check("another program meanwhile", said && !pclose(said) && !strcmp(line, "here\n"));
    fflush(stdout);
    // The rest looks at the window meanwhile.
    for (int i = 0; i < 150; i++) clear(0x4000), swap(display, window);
    current(display, 0, NULL);
    ((void (*)(void *, void *))gl("glXDestroyContext"))(display, other);
    ((void (*)(void *, void *))gl("glXDestroyContext"))(display, context);
    ((int (*)(void *))from(x11, "XCloseDisplay"))(display);
    return bad;
}

static unsigned on_vulkan(unsigned severity, unsigned types, const void *data, void *of) {
    const char *const *d = data;
    heard += severity == 0x10 && of == &heard && !strcmp(d[5], "from the program");
    return 0;
}
static int test_vulkan(void) {
    if (!(lib = dlopen("libvulkan.so.1", RTLD_NOW))) { puts(dlerror()); return 1; }
    void *(*instance_function)(void *, const char *) = from(lib, "vkGetInstanceProcAddr");
#define V(name) ((int (*)())instance_function(instance, name))
    void *instance = NULL, *gpus[4], *device, *queue, *pool, *commands;
    const char *extensions[] = {"VK_EXT_debug_utils", "VK_KHR_surface", "VK_KHR_xlib_surface", "VK_KHR_xcb_surface"};
    struct { int type; const void *next; const char *a; unsigned b; const char *c; unsigned d, version; } app = {0, NULL, "gpu", 1, "none", 1, 1 << 22 | 2 << 12};
    struct { int type; const void *next; unsigned flags; const void *app; unsigned layers; const void *l; unsigned count; const char **names; } info = {1, NULL, 0, &app, 0, NULL, 4, extensions};
    int r = ((int (*)(const void *, const void *, void *))instance_function(NULL, "vkCreateInstance"))(&info, NULL, &instance);
    check("an instance", !r);
    if (r) return 1;
    struct { int type; const void *next; unsigned flags, severity, kinds; void *call, *of; } messenger = {1000128004, NULL, 0, 0x1111, 7, (void *)on_vulkan, &heard};
    uint64_t made = 0;
    r = V("vkCreateDebugUtilsMessengerEXT")(instance, &messenger, NULL, &made);
    struct { int type; const void *next; unsigned flags; const char *name; int number; const char *text; unsigned zeros[12]; } message = {1000128003, NULL, 0, "x", 1, "from the program", {0}};
    if (!r) ((void (*)(void *, unsigned, unsigned, const void *))instance_function(instance, "vkSubmitDebugUtilsMessageEXT"))(instance, 0x10, 1, &message);
    check("the driver calls the program", heard == 1);
    unsigned count = 4;
    V("vkEnumeratePhysicalDevices")(instance, &count, gpus);
    check("a GPU", count == 1);
    float priority = 1;
    struct { int type; const void *next; unsigned flags, family, count; const float *p; } q = {2, NULL, 0, 0, 1, &priority};
    struct { int type; const void *next; unsigned flags, queues; const void *q; unsigned layers; const void *l; unsigned count; const char *const *names; const void *f; } d = {3, NULL, 0, 1, &q, 0, NULL, 0, NULL, NULL};
    r = V("vkCreateDevice")(gpus[0], &d, NULL, &device);
    check("a device", !r);
    if (r) return 1;
    ((void (*)(void *, unsigned, unsigned, void *))instance_function(instance, "vkGetDeviceQueue"))(device, 0, 0, &queue);
    uint8_t properties[520];
    ((void (*)(void *, void *))instance_function(instance, "vkGetPhysicalDeviceMemoryProperties"))(gpus[0], properties);
    unsigned kind = 0;
    for (unsigned i = 0; i < *(unsigned *)properties; i++) if ((((unsigned *)properties)[1 + 2 * i] & 6) == 6) kind = i;
    static uint8_t bytes[70000];
    int file = file_with(bytes, sizeof bytes);
    uint64_t buffer, memory, fence;
    struct { int type; const void *next; unsigned flags; uint64_t size; unsigned usage, sharing, families; const void *f; } b = {12, NULL, 0, 2 * sizeof bytes, 3, 0, 0, NULL};
    V("vkCreateBuffer")(device, &b, NULL, &buffer);
    struct { int type; const void *next; uint64_t size; unsigned kind; } a = {5, NULL, 0x40000, kind};
    void *map = NULL;
    r = V("vkAllocateMemory")(device, &a, NULL, &memory);
    r |= ((int (*)(void *, uint64_t, uint64_t, uint64_t))instance_function(instance, "vkBindBufferMemory"))(device, buffer, memory, 0);
    r |= ((int (*)(void *, uint64_t, uint64_t, uint64_t, unsigned, void **))instance_function(instance, "vkMapMemory"))(device, memory, 0, ~0ull, 0, &map);
    check("memory", !r && map);
    if (r) return 1;
    check("a file read into the GPU's memory", read(file, map, sizeof bytes) == sizeof bytes && !memcmp(map, bytes, sizeof bytes));
    struct { int type; const void *next; unsigned flags, family; } p = {39, NULL, 0, 0};
    V("vkCreateCommandPool")(device, &p, NULL, &pool);
    struct { int type; const void *next; void *pool; unsigned level, count; } c = {40, NULL, pool, 0, 1};
    V("vkAllocateCommandBuffers")(device, &c, &commands);
    struct { int type; const void *next; unsigned flags; const void *i; } begin = {42, NULL, 0, NULL};
    V("vkBeginCommandBuffer")(commands, &begin);
    uint64_t copy[3] = {0, sizeof bytes, sizeof bytes};
    ((void (*)(void *, uint64_t, uint64_t, unsigned, const void *))instance_function(instance, "vkCmdCopyBuffer"))(commands, buffer, buffer, 1, copy);
    V("vkEndCommandBuffer")(commands);
    struct { int type; const void *next; unsigned flags; } f = {8, NULL, 0};
    V("vkCreateFence")(device, &f, NULL, &fence);
    struct { int type; const void *next; unsigned waits; const void *w, *s; unsigned count; void **c; unsigned signals; const void *g; } submit = {4, NULL, 0, NULL, NULL, 1, &commands, 0, NULL};
    ((int (*)(void *, unsigned, const void *, uint64_t))instance_function(instance, "vkQueueSubmit"))(queue, 1, &submit, fence);
    r = ((int (*)(void *, unsigned, const void *, unsigned, uint64_t))instance_function(instance, "vkWaitForFences"))(device, 1, &fence, 1, 5000000000ull);
    check("the GPU copied it", !r && !memcmp((uint8_t *)map + sizeof bytes, bytes, sizeof bytes));
    ((void (*)(void *, const void *))instance_function(instance, "vkDestroyDevice"))(device, NULL);
    ((void (*)(void *, uint64_t, const void *))instance_function(instance, "vkDestroyDebugUtilsMessengerEXT"))(instance, made, NULL);
    ((void (*)(void *, const void *))instance_function(instance, "vkDestroyInstance"))(instance, NULL);
    return bad;
}

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "";
    return !strcmp(what, "gl") ? test_gl(0) : !strcmp(what, "speed") ? test_gl(1) : !strcmp(what, "vulkan") ? test_vulkan() : 2;
}
