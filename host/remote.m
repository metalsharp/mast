// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/remote.m: a layer that one process draws in and another shows: a program's window may be in a window of another
// process of its session, see runtime/src/foreign.rt.
//
// QuartzCore has CARemoteLayerServer and CARemoteLayerClient for that, but macOS 27.4 doesn't show their layers. So each
// frame goes over as an IOSurface. The bridge draws in a CAMetalLayer as always, one that is in no window; when a frame
// of it is presented, it is copied into a surface that isn't in use, and the surface's port goes to the process that has
// the Mac's window, which makes it the contents of a layer of its own.
//
// The process with the window checks in a service with launchd, whose name has its number and a random part that is in
// the session's table. Each window that is drawn so has a random number, also in the table, which every frame carries.
//
// Built without ARC.

#import <AppKit/AppKit.h>
#import <IOSurface/IOSurface.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <mach/mach.h>
#include <pthread.h>
#include <servers/bootstrap.h>
#include "host/bridge.h"
#include "host/remote.h"

extern uint64_t mast_bridge_asks(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
extern uint64_t mast_bridge_ask(uint64_t thread, uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
extern NSView *mast_ui_view_of(uint64_t slot);
extern void mast_ui_fit(uint64_t slot, double *scale, double *x, double *y);
extern void mast_ui_work(void (^work)(void));

typedef struct { mach_msg_header_t head; mach_msg_body_t body; mach_msg_port_descriptor_t surface; uint64_t number, frame; } Frame;
// On a surface: the last frame of it that was shown.
#define SHOWN CFSTR("mast.shown")

// Where the window is.

// What is shown by each number: the layer, once the window is known, and the newest surface.
typedef struct { uint64_t number; CALayer *picture; IOSurfaceRef surface; } Shown;
#define MOST_SHOWN 64
static Shown shown[MOST_SHOWN];
static int shown_next;
static pthread_mutex_t shown_lock = PTHREAD_MUTEX_INITIALIZER;
// With the lock. One without a layer gives its place to another number.
static Shown *shown_by(uint64_t number) {
    for (int i = 0; i < MOST_SHOWN; i++) if (shown[i].number == number) return &shown[i];
    for (int i = 0; i < MOST_SHOWN; i++) {
        Shown *s = &shown[(shown_next + i) % MOST_SHOWN];
        if (s->picture) continue;
        shown_next = (int)(s - shown) + 1;
        if (s->surface) CFRelease(s->surface);
        *s = (Shown){ number, nil, NULL };
        return s;
    }
    return NULL;
}
static void put_in(CALayer *picture, IOSurfaceRef surface) {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    [picture setContents:(id)surface];
    [CATransaction commit];
    [CATransaction flush];
}
static void *serve(void *at) {
    mach_port_t service = (mach_port_t)(uintptr_t)at;
    pthread_setname_np("mast-layers");
    for (;;) @autoreleasepool {
        struct { Frame f; mach_msg_max_trailer_t trailer; } got = {0};
        if (mach_msg(&got.f.head, MACH_RCV_MSG, 0, sizeof got, service, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL)) continue;
        IOSurfaceRef surface = NULL;
        if (got.f.head.msgh_size == sizeof(Frame) && got.f.head.msgh_bits & MACH_MSGH_BITS_COMPLEX && got.f.body.msgh_descriptor_count == 1
            && got.f.surface.type == MACH_MSG_PORT_DESCRIPTOR && got.f.number) surface = IOSurfaceLookupFromMachPort(got.f.surface.name);
        uint64_t number = got.f.number, frame = got.f.frame;
        mach_msg_destroy(&got.f.head);
        if (!surface) continue;
        pthread_mutex_lock(&shown_lock);
        Shown *s = shown_by(number);
        if (s) {
            if (s->surface) CFRelease(s->surface);
            s->surface = (IOSurfaceRef)CFRetain(surface);
            if (s->picture) put_in(s->picture, surface);
        }
        pthread_mutex_unlock(&shown_lock);
        IOSurfaceSetValue(surface, SHOWN, (CFNumberRef)@(frame));
        CFRelease(surface);
    }
    return NULL;
}
// The runtime, with its lock: another process sends its frames by this name.
void mast_remote_serve(const char *name) {
    static BOOL served;
    if (served) return;
    mach_port_t service = MACH_PORT_NULL;
    if (bootstrap_check_in(bootstrap_port, (char *)name, &service)) { fprintf(stderr, "mast: other processes' layers can't be shown: no service\n"); return; }
    served = YES;
    pthread_t t;
    if (!pthread_create(&t, NULL, serve, (void *)(uintptr_t)service)) pthread_detach(t);
}

@interface MastRemoteView : NSView
@property (assign) CALayer *picture;
@property (assign) uint64_t number;
@end
@implementation MastRemoteView
- (NSView *)hitTest:(NSPoint)at { return nil; }
- (BOOL)acceptsFirstResponder { return NO; }
@end
static NSMutableDictionary<NSNumber *, MastRemoteView *> *views;    // the main thread's
static void forget(uint64_t number) {
    pthread_mutex_lock(&shown_lock);
    for (int i = 0; i < MOST_SHOWN; i++) if (number && shown[i].number == number) {
        if (shown[i].surface) CFRelease(shown[i].surface);
        shown[i] = (Shown){0};
    }
    pthread_mutex_unlock(&shown_lock);
}

// The runtime, with its lock: the window `hwnd` in one of this process shows the frames of `number`, or with 0 none.
uint64_t mast_remote_show(uint64_t thread, uint64_t hwnd, uint64_t number) {
    int64_t n[WINDOW_NUMBERS] = {0};
    if (number && (!mast_bridge_ask(thread, ASK_WINDOW, hwnd, (uint64_t)n, 0, 0) || n[WINDOW_FOREIGN])) number = 0;
    uint64_t slot = n[WINDOW_SLOT];
    int64_t x = n[WINDOW_X], y = n[WINDOW_Y], w = n[WINDOW_WIDTH], h = n[WINDOW_HEIGHT];
    BOOL visible = n[WINDOW_VISIBLE] != 0;
    mast_ui_work(^{
        NSNumber *key = @(hwnd);
        MastRemoteView *v = [views objectForKey:key];
        NSView *in = number ? mast_ui_view_of(slot) : nil;
        if (!in) { if (v) forget([v number]); [v removeFromSuperview]; [views removeObjectForKey:key]; return; }
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        if (!v) {
            if (!views) views = [[NSMutableDictionary alloc] init];
            v = [[[MastRemoteView alloc] initWithFrame:NSZeroRect] autorelease];
            CALayer *all = [CALayer layer];
            [all setMasksToBounds:YES];
            [v setLayer:all];
            [v setWantsLayer:YES];
            [views setObject:v forKey:key];
        }
        if ([v superview] != in) [in addSubview:v];
        if ([v number] != number) {
            forget([v number]);
            [[v picture] removeFromSuperlayer];
            CALayer *l = [CALayer layer];
            [l setAnchorPoint:CGPointZero];
            [l setOpaque:YES];
            [l setContentsGravity:kCAGravityResize];
            [[v layer] addSublayer:l];
            [v setPicture:l];
            pthread_mutex_lock(&shown_lock);
            Shown *s = shown_by(number);
            if (s) { s->picture = l; if (s->surface) [l setContents:(id)s->surface]; }
            pthread_mutex_unlock(&shown_lock);
            [v setNumber:number];
        }
        double k, fx, fy;
        mast_ui_fit(slot, &k, &fx, &fy);
        [v setFrame:NSMakeRect(fx + x * k, [in isFlipped] ? fy + y * k : [in bounds].size.height - fy - (y + h) * k, w * k, h * k)];
        [[v picture] setFrame:CGRectMake(0, 0, w * k, h * k)];
        [v setHidden:!visible];
        [CATransaction commit];
    });
    return 1;
}

// Where it is drawn.

#define SURFACES 4
@interface MastRemote : NSObject {
@public
    char name[REMOTE_NAME];
    mach_port_t service;
    uint64_t number, frame;
    id<MTLCommandQueue> copies;
    struct { IOSurfaceRef surface; id<MTLTexture> texture; uint64_t frame; } all[SURFACES];
    MTLPixelFormat format;
    size_t width, height, row;      // of the frames; the last in bytes, 0 for one that isn't in a surface
}
@end
@implementation MastRemote
- (void)empty {
    for (int i = 0; i < SURFACES; i++) {
        [all[i].texture release];
        if (all[i].surface) CFRelease(all[i].surface);
        memset(&all[i], 0, sizeof all[i]);
    }
}
- (void)dealloc {
    [self empty];
    [copies release];
    if (service) mach_port_deallocate(mach_task_self(), service);
    [super dealloc];
}
@end

// What a layer's pixels are as an IOSurface's, and the bytes of one.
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

@implementation MastLayer {
    MastRemote *remote;     // while its window is in one of another process; with `self` locked
}
- (void)dealloc { [remote release]; [super dealloc]; }
- (MastRemote *)remote { @synchronized (self) { return [[remote retain] autorelease]; } }
- (void)setRemote:(MastRemote *)to {
    @synchronized (self) { [to retain]; [remote release]; remote = to; }
    // Its frames are read then.
    if (to) [super setFramebufferOnly:NO];
}
- (void)setFramebufferOnly:(BOOL)only { [super setFramebufferOnly:only && ![self remote]]; }
- (id<CAMetalDrawable>)nextDrawable {
    id<CAMetalDrawable> d = [super nextDrawable];
    if (d && [self remote]) [d addPresentedHandler:^(id<MTLDrawable> shown) { [self send:(id<CAMetalDrawable>)shown]; }];
    return d;
}
// A frame was presented: its texture stays what it is as long as the drawable is held.
- (void)send:(id<CAMetalDrawable>)d {
    @autoreleasepool { @synchronized (self) {
        MastRemote *r = remote;
        id<MTLTexture> from = [d texture];
        size_t bytes;
        uint32_t kind = surface_format([from pixelFormat], &bytes);
        if (!r || !from || [from isFramebufferOnly] || !kind) return;
        size_t row = [from iosurface] && !IOSurfaceGetPlaneCount([from iosurface]) ? IOSurfaceGetBytesPerRow([from iosurface]) : 0;
        if (r->format != [from pixelFormat] || r->width != [from width] || r->height != [from height] || r->row != row) {
            [r empty];
            r->format = [from pixelFormat];
            r->width = [from width];
            r->height = [from height];
            r->row = row;
        }
        int free = -1;
        for (int i = 0; i < SURFACES && free < 0; i++) {
            if (!r->all[i].surface) { free = i; break; }
            if (r->all[i].frame == r->frame || IOSurfaceIsInUse(r->all[i].surface)) continue;
            NSNumber *seen = [(id)IOSurfaceCopyValue(r->all[i].surface, SHOWN) autorelease];
            if ([seen unsignedLongLongValue] == r->all[i].frame) free = i;
        }
        // The other process is behind: it gets the next.
        if (free < 0) return;
        if (!r->all[free].surface) {
            // Rows as long as the frame's: between two surfaces of one size whose rows differ, macOS 27.4 now and then copies
            // with the target's row for the source too, and the picture is sheared. tests/graphics/cards.c shows it.
            size_t row = IOSurfaceAlignProperty(kIOSurfaceBytesPerRow, r->row >= r->width * bytes ? r->row : r->width * bytes);
            NSDictionary *how = @{ (id)kIOSurfaceWidth: @(r->width), (id)kIOSurfaceHeight: @(r->height), (id)kIOSurfaceBytesPerElement: @(bytes),
                (id)kIOSurfaceBytesPerRow: @(row), (id)kIOSurfacePixelFormat: @(kind) };
            r->all[free].surface = IOSurfaceCreate((CFDictionaryRef)how);
            if (!r->all[free].surface) return;
            MTLTextureDescriptor *t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:r->format width:r->width height:r->height mipmapped:NO];
            [t setStorageMode:MTLStorageModeShared];
            [t setUsage:MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget];
            r->all[free].texture = [[from device] newTextureWithDescriptor:t iosurface:r->all[free].surface plane:0];
            if (!r->all[free].texture) { CFRelease(r->all[free].surface); r->all[free].surface = NULL; return; }
        }
        CGColorSpaceRef space = [self colorspace];
        CFPropertyListRef named = space ? CGColorSpaceCopyPropertyList(space) : NULL;
        if (named) { IOSurfaceSetValue(r->all[free].surface, kIOSurfaceColorSpace, named); CFRelease(named); }
        if (!r->copies) r->copies = [[from device] newCommandQueue];
        id<MTLCommandBuffer> c = [r->copies commandBuffer];
        id<MTLBlitCommandEncoder> e = [c blitCommandEncoder];
        [e copyFromTexture:from toTexture:r->all[free].texture];
        [e endEncoding];
        uint64_t frame = r->all[free].frame = ++r->frame;
        IOSurfaceRef surface = (IOSurfaceRef)CFRetain(r->all[free].surface);
        [c addCompletedHandler:^(id<MTLCommandBuffer> done) {
            (void)[d texture];      // held until now
            Frame f = {0};
            f.head.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
            f.head.msgh_size = sizeof f;
            f.head.msgh_remote_port = r->service;
            f.body.msgh_descriptor_count = 1;
            f.surface.name = IOSurfaceCreateMachPort(surface);
            f.surface.disposition = MACH_MSG_TYPE_COPY_SEND;
            f.surface.type = MACH_MSG_PORT_DESCRIPTOR;
            f.number = r->number;
            f.frame = frame;
            mach_port_t port = f.surface.name;
            // One that doesn't get there leaves its surface free again.
            if (mach_msg(&f.head, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof f, 0, MACH_PORT_NULL, 100, MACH_PORT_NULL)) IOSurfaceSetValue(surface, SHOWN, (CFNumberRef)@(frame));
            mach_port_deallocate(mach_task_self(), port);
            CFRelease(surface);
        }];
        [c commit];
    } }
}
@end

// host/bridge-ui.m: the layer of a window that is in one of another process from now on, or, with `on` 0, isn't any more.
void mast_remote_draw(uint64_t hwnd, MastLayer *layer, int on) {
    static dispatch_queue_t queue;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ queue = dispatch_queue_create("mast.remote", DISPATCH_QUEUE_SERIAL); });
    [layer retain];
    dispatch_async(queue, ^{ @autoreleasepool {
        MastRemote *was = [layer remote];
        char name[REMOTE_NAME] = {0};
        if (!on || !mast_bridge_asks(ASK_REMOTE, hwnd, (uint64_t)name, 0, 0)) {
            if (was) { [layer setRemote:nil]; mast_bridge_asks(ASK_REMOTE_LAYER, hwnd, 0, 0, 0); }
        } else if (!was || strcmp(was->name, name)) {
            MastRemote *r = [[[MastRemote alloc] init] autorelease];
            memcpy(r->name, name, sizeof name);
            // The other process may not have checked in yet.
            for (int i = 0; i < 300 && bootstrap_look_up(bootstrap_port, name, &r->service); i++) usleep(10000);
            if (!r->service) fprintf(stderr, "mast: a window's layer can't be shown in another process's window\n");
            else {
                do arc4random_buf(&r->number, 8); while (!r->number);
                [layer setRemote:r];
                mast_bridge_asks(ASK_REMOTE_LAYER, hwnd, r->number, 0, 0);
            }
        }
        [layer release];
    } });
}
