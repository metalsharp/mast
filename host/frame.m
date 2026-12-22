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
    // The formats of a layer: BGRA8, RGBA16Float, and those of 10 bits, whose picture has wrong colours.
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
