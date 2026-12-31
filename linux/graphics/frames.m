// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The windows of a Linux program, as the bridges draw in them. The Mac's windows are mast-desktop's, so a window has a CAMetalLayer here that is
// in none. When a frame of it is presented, it is copied into an IOSurface that isn't in use, whose port goes to mast-desktop, which shows it in
// the window. It is what host/remote.m does for Windows programs. What the windows are like comes from mast-desktop by X11's own socket, with the
// extension MAST-FRAMES, see desktop/x11.c. Built with ARC.
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <errno.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <pthread.h>
#include <servers/bootstrap.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "graphics.h"
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// == The display's refreshes ==

static pthread_mutex_t beat_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t beat = PTHREAD_COND_INITIALIZER;
static uint64_t beats, beat_time, period = 16666667;
static CVReturn refreshed(CVDisplayLinkRef link, const CVTimeStamp *now, const CVTimeStamp *shown, CVOptionFlags in, CVOptionFlags *out, void *of) {
    pthread_mutex_lock(&beat_lock);
    beats++;
    beat_time = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    if (shown->videoTimeScale && shown->videoRefreshPeriod) period = (uint64_t)shown->videoRefreshPeriod * 1000000000ull / (uint64_t)shown->videoTimeScale;
    pthread_cond_broadcast(&beat);
    pthread_mutex_unlock(&beat_lock);
    return kCVReturnSuccess;
}
// Until there was a refresh after number `last`, which it then changes. A display that sleeps has none, and time goes by all the same.
static void wait_beat(uint64_t *last) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        CVDisplayLinkRef link = NULL;
        if (CVDisplayLinkCreateWithActiveCGDisplays(&link) || CVDisplayLinkSetOutputCallback(link, refreshed, NULL) || CVDisplayLinkStart(link)) say("no display's refreshes to wait for");
    });
    pthread_mutex_lock(&beat_lock);
    if (beats <= *last) {
        uint64_t most = period + period / 2;
        pthread_cond_timedwait_relative_np(&beat, &beat_lock, &(struct timespec){0, (long)most});
        if (beats <= *last) { beats = *last + 1; beat_time = clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
    }
    *last = beats;
    pthread_mutex_unlock(&beat_lock);
}

// == A layer ==

typedef struct { mach_msg_header_t head; mach_msg_body_t body; mach_msg_port_descriptor_t surface; uint64_t number, frame; } Frame;
#define SHOWN CFSTR("mast.shown")
#define SURFACES 4
static mach_port_t service;

static uint32_t surface_format(MTLPixelFormat format, size_t *bytes) {
    *bytes = 4;
    switch (format) {
    case MTLPixelFormatBGRA8Unorm: case MTLPixelFormatBGRA8Unorm_sRGB: return 'BGRA';
    case MTLPixelFormatRGB10A2Unorm: return 'b3a8';
    case MTLPixelFormatBGR10A2Unorm: return 'l10r';
    case MTLPixelFormatRGBA16Float: *bytes = 8; return 'RGhA';
    default: return 0;
    }
}

@interface LinuxLayer : CAMetalLayer
@end
@implementation LinuxLayer {
@public
    uint64_t number, frame, last;
    BOOL paced;
    id<MTLCommandQueue> copies;
    struct { IOSurfaceRef surface; id<MTLTexture> texture; uint64_t frame; } all[SURFACES];
    MTLPixelFormat format;
    size_t width, height, row;
}
- (void)empty { for (int i = 0; i < SURFACES; i++) { if (all[i].surface) CFRelease(all[i].surface); all[i].surface = NULL, all[i].texture = nil, all[i].frame = 0; } }
- (void)dealloc { [self empty]; }
- (void)setFramebufferOnly:(BOOL)only { [super setFramebufferOnly:NO]; }     // its frames are read
- (id<CAMetalDrawable>)nextDrawable {
    // A layer in no window shows each frame at once, so the pace comes from here.
    if (paced) wait_beat(&last);
    id<CAMetalDrawable> d = [super nextDrawable];
    [d addPresentedHandler:^(id<MTLDrawable> shown) { [self send:(id<CAMetalDrawable>)shown]; }];
    return d;
}
- (void)send:(id<CAMetalDrawable>)d {
    @autoreleasepool { @synchronized (self) {
        id<MTLTexture> from = d.texture;
        size_t bytes;
        uint32_t kind = surface_format(from.pixelFormat, &bytes);
        if (!from || from.framebufferOnly || !kind || !service) return;
        size_t rows = from.iosurface && !IOSurfaceGetPlaneCount(from.iosurface) ? IOSurfaceGetBytesPerRow(from.iosurface) : 0;
        if (format != from.pixelFormat || width != from.width || height != from.height || row != rows) {
            [self empty];
            format = from.pixelFormat, width = from.width, height = from.height, row = rows;
        }
        int free = -1;
        for (int i = 0; i < SURFACES && free < 0; i++) {
            if (!all[i].surface) { free = i; break; }
            if (all[i].frame == frame || IOSurfaceIsInUse(all[i].surface)) continue;
            NSNumber *seen = CFBridgingRelease(IOSurfaceCopyValue(all[i].surface, SHOWN));
            if (seen.unsignedLongLongValue == all[i].frame) free = i;
        }
        // mast-desktop is behind: it gets the next.
        if (free < 0) return;
        if (!all[free].surface) {
            // Rows as long as the frame's, see host/remote.m.
            size_t length = IOSurfaceAlignProperty(kIOSurfaceBytesPerRow, row >= width * bytes ? row : width * bytes);
            NSDictionary *how = @{(id)kIOSurfaceWidth: @(width), (id)kIOSurfaceHeight: @(height), (id)kIOSurfaceBytesPerElement: @(bytes),
                                  (id)kIOSurfaceBytesPerRow: @(length), (id)kIOSurfacePixelFormat: @(kind)};
            IOSurfaceRef made = IOSurfaceCreate((__bridge CFDictionaryRef)how);
            if (!made) return;
            MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:width height:height mipmapped:NO];
            t.storageMode = MTLStorageModeShared;
            t.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
            all[free].texture = [from.device newTextureWithDescriptor:t iosurface:made plane:0];
            if (!all[free].texture) { CFRelease(made); return; }
            all[free].surface = made;
        }
        CFPropertyListRef named = self.colorspace ? CGColorSpaceCopyPropertyList(self.colorspace) : NULL;
        if (named) { IOSurfaceSetValue(all[free].surface, kIOSurfaceColorSpace, named); CFRelease(named); }
        if (!copies) copies = [from.device newCommandQueue];
        id<MTLCommandBuffer> c = [copies commandBuffer];
        id<MTLBlitCommandEncoder> e = [c blitCommandEncoder];
        [e copyFromTexture:from toTexture:all[free].texture];
        [e endEncoding];
        uint64_t now = all[free].frame = ++frame, to = number;
        IOSurfaceRef surface = (IOSurfaceRef)CFRetain(all[free].surface);
        [c addCompletedHandler:^(id<MTLCommandBuffer> done) {
            (void)d.texture;        // held until now
            Frame f = {0};
            f.head.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
            f.head.msgh_size = sizeof f;
            f.head.msgh_remote_port = service;
            f.body.msgh_descriptor_count = 1;
            mach_port_t port = f.surface.name = IOSurfaceCreateMachPort(surface);
            f.surface.disposition = MACH_MSG_TYPE_COPY_SEND;
            f.surface.type = MACH_MSG_PORT_DESCRIPTOR;
            f.number = to, f.frame = now;
            // One that doesn't get there leaves its surface free again.
            if (mach_msg(&f.head, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof f, 0, MACH_PORT_NULL, 100, MACH_PORT_NULL)) IOSurfaceSetValue(surface, SHOWN, (__bridge CFNumberRef)@(now));
            mach_port_deallocate(mach_task_self(), port);
            CFRelease(surface);
        }];
        [c commit];
    } }
}
@end

// == Windows, as mast-desktop tells of them ==

typedef struct Listener { mbi_hwnd given; mbi_window_callback callback; void *context; struct Listener *next; } Listener;
@interface Window : NSObject {
@public
    uint32_t id;
    BOOL alive, told, visible;
    int width, height;
    LinuxLayer *layer;
    Listener *listeners;
}
@end
@implementation Window
@end
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;    // of all that follows
static pthread_cond_t change = PTHREAD_COND_INITIALIZER;
static NSMutableDictionary<NSNumber *, Window *> *windows;
static dispatch_queue_t events;
static char on_events;
static int server = -1;
static uint8_t extension;

static BOOL all_of(void *to, size_t size) {
    for (size_t at = 0; at < size;) {
        ssize_t n = read(server, (char *)to + at, size - at);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return NO;
        at += (size_t)n;
    }
    return YES;
}
static void ask(const uint32_t *words, uint8_t what, int count) {
    uint32_t r[8] = {extension | (uint32_t)what << 8 | (uint32_t)count << 16};
    memcpy(r + 1, words, (size_t)(count - 1) * 4);
    while (write(server, r, (size_t)count * 4) < 0 && errno == EINTR) {}
}

static void tell(Window *w, mbi_window_event event) {
    dispatch_async(events, ^{
        // The listeners may go meanwhile, but not while one is called: `window_events_end` waits for this queue.
        pthread_mutex_lock(&lock);
        int n = 0;
        Listener some[32];
        for (Listener *l = w->listeners; l && n < 32; l = l->next) some[n++] = *l;
        pthread_mutex_unlock(&lock);
        for (int i = 0; i < n; i++) some[i].callback(some[i].context, some[i].given, event);
    });
}
static void *hear(void *of) {
    pthread_setname_np("mast-windows");
    uint8_t e[32];
    while (all_of(e, 32)) @autoreleasepool {
        uint32_t more = 0, id;
        if (e[0] == 1 || (e[0] & 0x7F) == 35) memcpy(&more, e + 4, 4);
        for (uint8_t rest[4]; more; more--) if (!all_of(rest, 4)) return NULL;
        if ((e[0] & 0x7F) != 94) continue;
        memcpy(&id, e + 4, 4);
        pthread_mutex_lock(&lock);
        Window *w = windows[@(id)];
        if (w) {
            BOOL alive = e[1] & 1, visible = (e[1] & 2) != 0, was = w->alive;
            uint32_t width, height;
            memcpy(&width, e + 8, 4), memcpy(&height, e + 12, 4);
            BOOL sized = (int)width != w->width || (int)height != w->height, shown = visible != w->visible;
            w->told = YES, w->alive = alive;
            if (alive) w->visible = visible, w->width = (int)width, w->height = (int)height;
            else w->visible = NO;
            pthread_cond_broadcast(&change);
            if (was && !alive) { tell(w, MBI_WINDOW_DESTROYED); [windows removeObjectForKey:@(id)]; }
            else if (alive) {
                if (sized) tell(w, MBI_WINDOW_RESIZED);
                if (shown) tell(w, visible ? MBI_WINDOW_SHOWN : MBI_WINDOW_HIDDEN);
            }
        }
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

// The connection to mast-desktop, as a client of X11's that has no windows.
static BOOL connect_server(void) {
    static BOOL tried;
    if (tried) return server >= 0;
    tried = YES;
    const char *path = getenv("MAST_LINUX_DESKTOP");
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    if (!path || strlen(path) >= sizeof a.sun_path) return NO;
    strcpy(a.sun_path, path);
    server = socket(AF_UNIX, SOCK_STREAM, 0);
    fcntl(server, F_SETFD, FD_CLOEXEC);
    setsockopt(server, SOL_SOCKET, SO_NOSIGPIPE, &(int){1}, sizeof(int));
    uint8_t hello[12] = {'l', 0, 11}, head[32], name[128] = {0};
    uint8_t query[20] = {98, 0, 5, 0, 11, 0, 0, 0, 'M', 'A', 'S', 'T', '-', 'F', 'R', 'A', 'M', 'E', 'S'};
    BOOL good = !connect(server, (struct sockaddr *)&a, sizeof a) && write(server, hello, 12) == 12 && all_of(head, 8) && head[0] == 1;
    for (uint32_t n = good ? (head[6] | (uint32_t)head[7] << 8) * 4u : 0; good && n; n -= 4) good = all_of(head, 4);
    good = good && write(server, query, 20) == 20 && all_of(head, 32) && head[0] == 1 && head[8];
    if (good) {
        extension = head[9];
        ask(NULL, 0, 1);
        uint32_t size = 0;
        good = all_of(head, 32) && head[0] == 1;
        if (good) memcpy(&size, head + 4, 4);
        good = good && size * 4 < sizeof name && all_of(name, size * 4);
    }
    // It may not have checked in yet.
    for (int i = 0; good && i < 300 && bootstrap_look_up(bootstrap_port, (char *)name, &service); i++) usleep(10000);
    pthread_t t;
    if (!good || !service || pthread_create(&t, NULL, hear, NULL)) { if (server >= 0) close(server); server = -1; return NO; }
    pthread_detach(t);
    return YES;
}

// With the lock. The window, whose client may not have sent the server yet that it is there.
static Window *known(mbi_hwnd id) {
    if (!id || id >> 32 || !connect_server()) return nil;
    Window *w = windows[@(id)];
    if (!w) {
        w = [Window new];
        w->id = (uint32_t)id;
        windows[@(id)] = w;
    }
    for (int i = 0; !w->alive && i < 50 && server >= 0; i++) {
        w->told = NO;
        ask((uint32_t[]){w->id, 1}, 1, 3);
        while (!w->told) if (pthread_cond_timedwait_relative_np(&change, &lock, &(struct timespec){1, 0})) break;
        if (w->alive) break;
        pthread_mutex_unlock(&lock);
        usleep(20000);
        pthread_mutex_lock(&lock);
    }
    if (!w->alive) { [windows removeObjectForKey:@(id)]; return nil; }
    return w;
}
bool frames_known(uint32_t id) {
    pthread_mutex_lock(&lock);
    bool is = known(id) != nil;
    pthread_mutex_unlock(&lock);
    return is;
}

static mbi_status window_info(mbi_hwnd id, mbi_window *out) {
    if (id) id = window_of(id);
    mbi_window info = {.size = out->size, .width = 1, .height = 1, .backing_scale = 1, .top_level = 1, .outer_width = 1, .outer_height = 1};
    // One that OpenGL's part made up, for a context that has no window.
    if (!(id >> 32)) {
        pthread_mutex_lock(&lock);
        Window *w = known(id);
        if (w) info.width = info.outer_width = w->width, info.height = info.outer_height = w->height, info.visible = w->visible, info.active = 1, info.display = CGMainDisplayID();
        pthread_mutex_unlock(&lock);
        if (!w) return MBI_NOT_FOUND;
    }
    memcpy(out, &info, out->size < sizeof info ? out->size : sizeof info);
    return MBI_OK;
}
static void *window_layer(mbi_hwnd id) {
    id = window_of(id);
    pthread_mutex_lock(&lock);
    Window *w = known(id);
    if (w && !w->layer) {
        LinuxLayer *l = [LinuxLayer layer];
        do arc4random_buf(&l->number, 8); while (!l->number);
        l->paced = YES;
        l.framebufferOnly = NO;
        l.drawableSize = CGSizeMake(w->width, w->height);
        w->layer = l;
        ask((uint32_t[]){w->id, (uint32_t)l->number, (uint32_t)(l->number >> 32)}, 2, 4);
    }
    void *layer = w ? (void *)CFBridgingRetain(w->layer) : NULL;
    pthread_mutex_unlock(&lock);
    return layer;
}
static mbi_status layer_configure(mbi_hwnd id, const mbi_layer_config *config) {
    LinuxLayer *layer = (__bridge_transfer LinuxLayer *)window_layer(id);
    if (!layer) return MBI_NOT_FOUND;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    if (config->pixel_format) layer.pixelFormat = (MTLPixelFormat)config->pixel_format;
    if (config->drawable_width && config->drawable_height) layer.drawableSize = CGSizeMake(config->drawable_width, config->drawable_height);
    layer->paced = !config->tearing;
    layer.displaySyncEnabled = NO;
    if (config->drawable_count == 2 || config->drawable_count == 3) layer.maximumDrawableCount = config->drawable_count;
    layer.opaque = config->opaque != 0;
    CFStringRef name = config->color_space == MBI_COLOR_SCRGB_LINEAR ? kCGColorSpaceExtendedLinearSRGB
        : config->color_space == MBI_COLOR_HDR10_PQ ? kCGColorSpaceITUR_2100_PQ
        : config->color_space == MBI_COLOR_BT2020 ? kCGColorSpaceITUR_2020 : config->color_space == MBI_COLOR_SRGB_LINEAR ? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(name);
    layer.colorspace = space;
    CGColorSpaceRelease(space);
    layer.wantsExtendedDynamicRangeContent = config->color_space == MBI_COLOR_SCRGB_LINEAR || config->color_space == MBI_COLOR_HDR10_PQ;
    [CATransaction commit];
    [CATransaction flush];
    return MBI_OK;
}
static mbi_status window_events(mbi_hwnd id, mbi_window_callback callback, void *context) {
    mbi_hwnd given = id;
    id = window_of(id);
    if (id >> 32) return MBI_OK;
    pthread_mutex_lock(&lock);
    Window *w = known(id);
    if (w) {
        Listener *l = malloc(sizeof *l);
        *l = (Listener){given, callback, context, w->listeners};
        w->listeners = l;
    }
    pthread_mutex_unlock(&lock);
    return w ? MBI_OK : MBI_NOT_FOUND;
}
static void window_events_end(mbi_hwnd id, mbi_window_callback callback, void *context) {
    if (id >> 32 == 1 || id >> 32 == 2) return;
    // By what it was given: the window may be gone, and nobody knows it by that any more.
    pthread_mutex_lock(&lock);
    for (NSNumber *key in windows)
        for (Listener **at = &windows[key]->listeners; *at; at = &(*at)->next)
            if ((*at)->given == id && (*at)->callback == callback && (*at)->context == context) { Listener *l = *at; *at = l->next; free(l); break; }
    pthread_mutex_unlock(&lock);
    if (!dispatch_get_specific(&on_events)) dispatch_sync(events, ^{});
}
// X11's programs ask the window manager for these, which is mast-desktop.
static mbi_status window_full_screen(mbi_hwnd id, int on, const mbi_display_mode *mode) { return MBI_FAILED; }
static mbi_status window_resize(mbi_hwnd id, uint32_t width, uint32_t height) { return MBI_FAILED; }
static mbi_status wait_for_refresh(mbi_hwnd id, uint64_t *time) {
    static _Thread_local uint64_t last;
    wait_beat(&last);
    if (time) *time = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    return MBI_OK;
}
static mbi_status display_wait(uint32_t number, uint64_t *time) { return wait_for_refresh(0, time); }

static mbi_status display_mode(uint32_t number, uint32_t mode, mbi_display_mode *out) {
    CGDirectDisplayID ids[16];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(16, ids, &count) || number >= count || mode) return MBI_NOT_FOUND;
    CGRect r = CGDisplayBounds(ids[number]);
    CGDisplayModeRef now = CGDisplayCopyDisplayMode(ids[number]);
    double rate = now ? CGDisplayModeGetRefreshRate(now) : 0;
    CGDisplayModeRelease(now);
    *out = (mbi_display_mode){(uint32_t)r.size.width, (uint32_t)r.size.height, rate > 0 ? (uint32_t)(rate * 1000 + .5) : 60000, 1000};
    return MBI_OK;
}
static mbi_status display_info(uint32_t number, mbi_display *out) {
    mbi_display d = {.size = out->size, .mode_count = 1, .sdr_nits = 100, .max_nits = 500, .max_full_nits = 500, .headroom = 1,
                     .red = {.68f, .32f}, .green = {.265f, .69f}, .blue = {.15f, .06f}, .white = {.3127f, .329f}};
    CGDirectDisplayID ids[16];
    uint32_t count = 0;
    if (display_mode(number, 0, &d.mode) != MBI_OK || CGGetActiveDisplayList(16, ids, &count) || number >= count) return MBI_NOT_FOUND;
    CGRect r = CGDisplayBounds(ids[number]);
    d.id = ids[number], d.monitor = number + 1;
    d.x = (int32_t)r.origin.x, d.y = (int32_t)r.origin.y, d.width = (int32_t)r.size.width, d.height = (int32_t)r.size.height;
    memcpy(out, &d, out->size < sizeof d ? out->size : sizeof d);
    return MBI_OK;
}

void frames_begin(mbi_host *host) {
    windows = [NSMutableDictionary new];
    events = dispatch_queue_create("mast.windows", DISPATCH_QUEUE_SERIAL);
    dispatch_queue_set_specific(events, &on_events, &on_events, NULL);
    host->window_info = window_info, host->window_layer = window_layer, host->layer_configure = layer_configure, host->window_events = window_events;
    host->window_events_end = window_events_end, host->window_full_screen = window_full_screen, host->window_resize = window_resize;
    host->wait_for_refresh = wait_for_refresh, host->display_wait = display_wait, host->display_info = display_info, host->display_mode = display_mode;
}
