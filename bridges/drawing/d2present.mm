// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// See d2present.hpp.
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <mutex>
#include "d2present.hpp"

bool d2_present(void *place, const void *pixels, size_t stride, uint32_t width, uint32_t height) {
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
        id<MTLBuffer> buffer = [q.device newBufferWithBytes:pixels length:stride * height options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> commands = [q commandBuffer];
        id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
        MTLSize size = MTLSizeMake(MIN(NSUInteger(width), drawable.texture.width), MIN(NSUInteger(height), drawable.texture.height), 1);
        [copy copyFromBuffer:buffer sourceOffset:0 sourceBytesPerRow:stride sourceBytesPerImage:stride * height sourceSize:size toTexture:drawable.texture destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
        [copy endEncoding];
        [commands presentDrawable:drawable];
        [commands commit];
        [commands waitUntilScheduled];
        return true;
    }
}
