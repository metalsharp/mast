// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/remote.h: the layer that a bridge draws a window in, see host/remote.m.

#import <QuartzCore/QuartzCore.h>

@interface MastLayer : CAMetalLayer
@end
void mast_remote_draw(uint64_t hwnd, MastLayer *layer, int on);
