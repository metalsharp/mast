// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A driver for Linux' Vulkan loader, by the interface that the loader's documentation gives, version 5. The functions are MetalVulkan's own; only
// where Windows and Linux differ, which is windows and the names of extensions, there is something between.
#include <stdlib.h>
#include <string.h>
#include "graphics.h"

typedef struct { char name[256]; uint32_t version; } Extension;
typedef struct { uint32_t type; const void *next; uint32_t flags; const void *application; uint32_t layer_count; const char *const *layers; uint32_t count; const char *const *names; } InstanceInfo;
enum { INCOMPLETE = 5, OUT_OF_MEMORY = -1, NOT_PRESENT = -7, NATIVE_WINDOW_IN_USE = -1000000001, SURFACE_LOST = -1000000000, WIN32_SURFACE_INFO = 1000009000 };
#define NATIVE(name, gives, ...) \
    static gives (*f)(__VA_ARGS__); \
    if (!f) f = (gives (*)(__VA_ARGS__))export_of("vulkan-1.dll", name)

// What Windows alone has.
static bool foreign(const char *name) { return strstr(name, "win32") || strstr(name, "Win32") || strstr(name, "full_screen_exclusive") || strstr(name, "FullScreenExclusive"); }
static const char xlib[] = "VK_KHR_xlib_surface", xcb[] = "VK_KHR_xcb_surface", win32[] = "VK_KHR_win32_surface";

static int32_t give(Extension *all, uint32_t n, uint32_t *count, Extension *out) {
    if (!out) { *count = n; return 0; }
    uint32_t some = *count < n ? *count : n;
    memcpy(out, all, some * sizeof *all);
    *count = some;
    return some < n ? INCOMPLETE : 0;
}
static int32_t instance_extensions(const char *layer, uint32_t *count, Extension *out) {
    NATIVE("vkEnumerateInstanceExtensionProperties", int32_t, const char *, uint32_t *, Extension *);
    if (!f) { *count = 0; return 0; }
    uint32_t n = 0, to = 0;
    int32_t r = f(layer, &n, NULL);
    Extension *all = r ? NULL : calloc(n + 2, sizeof *all);
    if (!all) return r ? r : OUT_OF_MEMORY;
    r = f(layer, &n, all);
    bool windows = false;
    for (uint32_t i = 0; i < n; i++) {
        windows |= !strcmp(all[i].name, win32);
        if (!foreign(all[i].name)) all[to++] = all[i];
    }
    if (windows) {
        memset(&all[to], 0, 2 * sizeof *all);
        strcpy(all[to].name, xlib), all[to++].version = 6;
        strcpy(all[to].name, xcb), all[to++].version = 6;
    }
    r = r < 0 ? r : give(all, to, count, out);
    free(all);
    return r;
}
static int32_t device_extensions(void *gpu, const char *layer, uint32_t *count, Extension *out) {
    NATIVE("vkEnumerateDeviceExtensionProperties", int32_t, void *, const char *, uint32_t *, Extension *);
    uint32_t n = 0, to = 0;
    int32_t r = f(gpu, layer, &n, NULL);
    Extension *all = r ? NULL : calloc(n + 1, sizeof *all);
    if (!all) return r ? r : OUT_OF_MEMORY;
    r = f(gpu, layer, &n, all);
    for (uint32_t i = 0; i < n; i++) if (!foreign(all[i].name)) all[to++] = all[i];
    r = r < 0 ? r : give(all, to, count, out);
    free(all);
    return r;
}
static int32_t create_instance(const InstanceInfo *info, const void *allocator, void **out) {
    NATIVE("vkCreateInstance", int32_t, const InstanceInfo *, const void *, void **);
    if (!f) return NOT_PRESENT;
    InstanceInfo with = *info;
    const char **names = calloc(info->count + 1, sizeof *names);
    if (!names) return OUT_OF_MEMORY;
    with.count = 0, with.names = names;
    bool windows = false;
    for (uint32_t i = 0; i < info->count; i++) {
        const char *name = info->names[i];
        if (strcmp(name, xlib) && strcmp(name, xcb)) names[with.count++] = name;
        else if (!windows) names[with.count++] = win32, windows = true;
    }
    int32_t r = f(&with, allocator, out);
    free(names);
    return r;
}
static int32_t surface(void *instance, const void *next, uint32_t flags, uint64_t window, const void *allocator, uint64_t *out) {
    struct { uint32_t type; const void *next; uint32_t flags; void *program; uint64_t window; } info = {WIN32_SURFACE_INFO, next, flags, NULL, window};
    NATIVE("vkCreateWin32SurfaceKHR", int32_t, void *, const void *, const void *, uint64_t *);
    // The program made the window by a connection of its own, which may be behind.
    if (!f || !frames_known((uint32_t)window)) return SURFACE_LOST;
    return f(instance, &info, allocator, out);
}
static int32_t xlib_surface(void *instance, const uint64_t *info, const void *allocator, uint64_t *out) {
    return surface(instance, (const void *)info[1], (uint32_t)info[2], info[4], allocator, out);
}
static int32_t xcb_surface(void *instance, const uint64_t *info, const void *allocator, uint64_t *out) {
    return surface(instance, (const void *)info[1], (uint32_t)info[2], (uint32_t)info[4], allocator, out);
}
static uint32_t can_present(void *gpu, uint32_t family, void *display, uint64_t visual) { return 1; }

static uint64_t instance_function(void *instance, const char *name) {
    if (!name) return 0;
    if (!instance && !strncmp(name, "vk_icd", 6)) return stub_of(name);
    if (foreign(name)) return 0;
    if (strstr(name, "Xlib") || strstr(name, "Xcb")) return stub_of(name);
    NATIVE("vkGetInstanceProcAddr", uint64_t, void *, const char *);
    return f ? f(instance, name) : 0;
}
static uint64_t device_function(void *device, const char *name) {
    NATIVE("vkGetDeviceProcAddr", uint64_t, void *, const char *);
    return name && !foreign(name) ? f(device, name) : 0;
}
// Those whose first argument is a physical device, which the loader has to know of functions that it hasn't heard of.
static uint64_t gpu_function(void *instance, const char *name) {
    static const char *const starts[] = {"vkGetPhysicalDevice", "vkEnumerateDevice", "vkEnumeratePhysicalDeviceQueue", "vkGetDisplay", "vkCreateDisplayMode", "vkReleaseDisplay"};
    for (size_t i = 0; i < sizeof starts / sizeof *starts; i++) if (!strncmp(name, starts[i], strlen(starts[i]))) return instance_function(instance, name);
    return !strcmp(name, "vkCreateDevice") ? instance_function(instance, name) : 0;
}
static int32_t negotiate(uint32_t *version) { if (*version > 5) *version = 5; return 0; }

void *vulkan_find(const char *name, const char **types) {
    static const struct { const char *name, *types; void *function; } all[] = {
        {"vk_icdNegotiateLoaderICDInterfaceVersion", "ip", negotiate}, {"vk_icdGetInstanceProcAddr", "Lpp", instance_function}, {"vk_icdGetPhysicalDeviceProcAddr", "Lpp", gpu_function},
        {"vkCreateInstance", "ippp", create_instance}, {"vkEnumerateInstanceExtensionProperties", "ippp", instance_extensions},
        {"vkEnumerateDeviceExtensionProperties", "ipppp", device_extensions}, {"vkGetInstanceProcAddr", "Lpp", instance_function}, {"vkGetDeviceProcAddr", "Lpp", device_function},
        {"vkCreateXlibSurfaceKHR", "ipppp", xlib_surface}, {"vkCreateXcbSurfaceKHR", "ipppp", xcb_surface},
        {"vkGetPhysicalDeviceXlibPresentationSupportKHR", "IpIpL", can_present}, {"vkGetPhysicalDeviceXcbPresentationSupportKHR", "IpIpI", can_present},
    };
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) if (!strcmp(all[i].name, name)) { *types = all[i].types; return all[i].function; }
    return NULL;
}
