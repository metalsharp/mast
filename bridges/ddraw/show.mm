// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// See show.hpp.
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <mutex>
#include "show.hpp"

bool layer_fits(void *place, uint32_t width, uint32_t height) {
    CAMetalLayer *layer = (__bridge CAMetalLayer *)place;
    return layer.pixelFormat == MTLPixelFormatBGRA8Unorm && layer.drawableSize.width == width && layer.drawableSize.height == height;
}
void layer_release(void *layer) { if (layer) CFRelease(layer); }

bool show_picture(void *place, uint32_t width, uint32_t height, const std::function<bool(uint8_t *, size_t)> &fill) {
    @autoreleasepool {
        CAMetalLayer *layer = (__bridge CAMetalLayer *)place;
        static std::mutex lock;
        static id<MTLDevice> device;
        static id<MTLCommandQueue> queue;
        id<MTLCommandQueue> q;
        {
            std::lock_guard hold(lock);
            if (!layer.device) layer.device = MTLCreateSystemDefaultDevice();
            if (device != layer.device) { device = layer.device; queue = [device newCommandQueue]; }
            q = queue;
        }
        layer.framebufferOnly = NO;                     // a copy goes into it
        id<CAMetalDrawable> drawable = [layer nextDrawable];
        if (!drawable || !q) return false;
        size_t stride = (size_t(width) * 4 + 255) & ~size_t(255);
        // What the program drew until now, and not until there was a place for it.
        id<MTLBuffer> buffer = [q.device newBufferWithLength:stride * height options:MTLResourceStorageModeShared];
        if (!buffer || !fill(static_cast<uint8_t *>(buffer.contents), stride)) return false;
        id<MTLCommandBuffer> commands = [q commandBuffer];
        id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
        MTLSize size = MTLSizeMake(MIN(NSUInteger(width), drawable.texture.width), MIN(NSUInteger(height), drawable.texture.height), 1);
        [copy copyFromBuffer:buffer sourceOffset:0 sourceBytesPerRow:stride sourceBytesPerImage:stride * height sourceSize:size toTexture:drawable.texture destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
        [copy endEncoding];
        [commands presentDrawable:drawable];
        [commands commit];
        return true;
    }
}
