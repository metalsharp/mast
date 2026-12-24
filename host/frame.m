// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// `frames PREFIX` of a script (MAST_INPUT_SCRIPT, see host/ui.m): what the program's Metal layers last got, each in
// PREFIX-process-number.png. A picture of the window, as `screen` takes it, is white while the Mac is locked. Only a
// process with a script holds on to its frames.

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define MOST 32
static struct { CAMetalLayer *layer; id<CAMetalDrawable> last; } held[MOST];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static id (*next_drawable)(id, SEL);
static void (*set_only)(id, SEL, BOOL);

static id our_next(CAMetalLayer *self, SEL name) {
    set_only(self, @selector(setFramebufferOnly:), NO);
    id<CAMetalDrawable> d = next_drawable(self, name), old = nil;
    if (!d) { static int told; if (told++ < 3) fprintf(stderr, "mast: a layer has no drawable now\n"); return d; }
    pthread_mutex_lock(&lock);
    int free = -1, i;
    for (i = 0; i < MOST && held[i].layer != self; i++) if (!held[i].layer && free < 0) free = i;
    if (i == MOST) i = free;
    if (i >= 0) { if (!held[i].layer) held[i].layer = [self retain]; old = held[i].last; held[i].last = [d retain]; }
    pthread_mutex_unlock(&lock);
    [old release];
    return d;
}
static void our_only(CAMetalLayer *self, SEL name, BOOL only) { set_only(self, name, NO); }

int mast_script_watches;
void mast_script_watch(void) {
    mast_script_watches = 1;
    Method next = class_getInstanceMethod([CAMetalLayer class], @selector(nextDrawable)), only = class_getInstanceMethod([CAMetalLayer class], @selector(setFramebufferOnly:));
    set_only = (void *)method_setImplementation(only, (IMP)our_only);
    next_drawable = (void *)method_setImplementation(next, (IMP)our_next);
}

// MAST_FRAMES=N tells every N seconds, on stderr, how many frames the program's Metal layers showed, and the time between two of
// them: the middle one, what 95 and 99 in 100 are below, and the longest. By the display's own times, so that an uneven rhythm is
// seen, and then the same of when the engine asked for them, and how long it waited for a drawable. Metal's own HUD has no rate
// while the Mac is locked.
static id (*uncounted_next)(id, SEL);
#define ROOM 8192
typedef struct { pthread_mutex_t lock; double last; uint32_t count; float all[ROOM]; } Intervals;
static Intervals shown = { .lock = PTHREAD_MUTEX_INITIALIZER }, asked = { .lock = PTHREAD_MUTEX_INITIALIZER }, waited = { .lock = PTHREAD_MUTEX_INITIALIZER };
static void note(Intervals *i, double ms) { pthread_mutex_lock(&i->lock); if (i->count < ROOM) i->all[i->count++] = (float)ms; pthread_mutex_unlock(&i->lock); }
static void moment(Intervals *i, double seconds) {
    pthread_mutex_lock(&i->lock);
    double last = i->last;
    if (seconds > last) i->last = seconds;
    pthread_mutex_unlock(&i->lock);
    if (last > 0 && seconds > last) note(i, (seconds - last) * 1000);
}
static int by_size(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static uint32_t tell(Intervals *i, char *to, size_t room) {
    static float mine[ROOM];                                            // the timer's alone
    pthread_mutex_lock(&i->lock);
    uint32_t n = i->count;
    memcpy(mine, i->all, n * sizeof *mine);
    i->count = 0;
    pthread_mutex_unlock(&i->lock);
    if (!n) { snprintf(to, room, "none"); return 0; }
    qsort(mine, n, sizeof *mine, by_size);
    snprintf(to, room, "%.1f/%.1f/%.1f/%.1f", mine[n / 2], mine[(uint64_t)n * 95 / 100], mine[(uint64_t)n * 99 / 100], mine[n - 1]);
    return n;
}
static id counted_next(CAMetalLayer *self, SEL name) {
    double before = CACurrentMediaTime();
    id d = uncounted_next(self, name);
    double now = CACurrentMediaTime();
    note(&waited, (now - before) * 1000);
    moment(&asked, now);
    // 0 is one that was never shown.
    [(id<MTLDrawable>)d addPresentedHandler:^(id<MTLDrawable> it) { if ([it presentedTime] > 0) moment(&shown, [it presentedTime]); }];
    return d;
}
void mast_count_frames(void) {
    const char *every = getenv("MAST_FRAMES");
    int seconds = every ? atoi(every) : 0;
    if (seconds <= 0) return;
    Method next = class_getInstanceMethod([CAMetalLayer class], @selector(nextDrawable));
    uncounted_next = (void *)method_setImplementation(next, (IMP)counted_next);
    dispatch_source_t t = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0));
    dispatch_source_set_timer(t, dispatch_time(DISPATCH_TIME_NOW, seconds * NSEC_PER_SEC), seconds * NSEC_PER_SEC, 0);
    dispatch_source_set_event_handler(t, ^{
        char s[64], a[64], w[64];
        uint32_t n = tell(&shown, s, sizeof s), m = tell(&asked, a, sizeof a);
        tell(&waited, w, sizeof w);
        if (n || m) fprintf(stderr, "mast: %d: %.1f frames a second shown, ms between %s; %.1f asked for, %s; waited %s\n", getpid(), (double)n / seconds, s, (double)m / seconds, a, w);
    });
    dispatch_resume(t);
}

static int write_texture(id<MTLTexture> from, const char *path) {
    size_t w = [from width], h = [from height], row = (w * 8 + 255) & ~(size_t)255;
    MTLPixelFormat f = [from pixelFormat];
    size_t bytes = f == MTLPixelFormatRGBA16Float ? 8 : 4;
    id<MTLCommandQueue> queue = [[from device] newCommandQueue];
    id<MTLBuffer> to = [[from device] newBufferWithLength:row * h options:MTLResourceStorageModeShared];
    id<MTLCommandBuffer> c = [queue commandBuffer];
    id<MTLBlitCommandEncoder> e = [c blitCommandEncoder];
    [e copyFromTexture:from sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(w, h, 1)
              toBuffer:to destinationOffset:0 destinationBytesPerRow:row destinationBytesPerImage:row * h];
    [e endEncoding];
    [c commit];
    [c waitUntilCompleted];
    // The formats of a layer: BGRA8, RGBA16Float, and those of 10 bits, whose upper 8 make a picture.
    if (f == MTLPixelFormatBGR10A2Unorm || f == MTLPixelFormatRGB10A2Unorm)
        for (size_t y = 0; y < h; y++) {
            uint32_t *p = (uint32_t *)((char *)[to contents] + y * row);
            for (size_t x = 0; x < w; x++) {
                uint32_t v = p[x], low = v >> 2 & 0xFF, middle = v >> 12 & 0xFF, high = v >> 22 & 0xFF;
                p[x] = f == MTLPixelFormatBGR10A2Unorm ? low | middle << 8 | high << 16 : high | middle << 8 | low << 16;
            }
        }
    CGBitmapInfo info = bytes == 8 ? kCGBitmapFloatComponents | kCGBitmapByteOrder16Little | kCGImageAlphaNoneSkipLast : kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(bytes == 8 ? kCGColorSpaceExtendedLinearSRGB : kCGColorSpaceSRGB);
    CGDataProviderRef data = CGDataProviderCreateWithData(NULL, [to contents], row * h, NULL);
    CGImageRef image = CGImageCreate(w, h, bytes == 8 ? 16 : 8, bytes * 8, row, space, info, data, NULL, false, kCGRenderingIntentDefault);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
    CGImageDestinationRef file = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
    int ok = 0;
    if (file && image) { CGImageDestinationAddImage(file, image, NULL); ok = CGImageDestinationFinalize(file); }
    if (file) CFRelease(file);
    CFRelease(url);
    CGImageRelease(image);
    CGDataProviderRelease(data);
    CGColorSpaceRelease(space);
    [to release];
    [queue release];
    return ok;
}

void mast_script_frames(const char *prefix) {
    @autoreleasepool {
        for (int i = 0; i < MOST; i++) {
            pthread_mutex_lock(&lock);
            id<CAMetalDrawable> d = [held[i].last retain];
            pthread_mutex_unlock(&lock);
            if (!d) continue;
            // It may still be drawn.
            usleep(100000);
            char path[1024];
            snprintf(path, sizeof path, "%s-%d-%d.png", prefix, getpid(), i);
            fprintf(stderr, "mast: frame %d-%d %lux%lu%s\n", getpid(), i, (unsigned long)[[d texture] width], (unsigned long)[[d texture] height], write_texture([d texture], path) ? "" : ", which can't be written");
            [d release];
        }
    }
}
