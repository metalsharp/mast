// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What a program shows on its button of the taskbar is on the Mac's Dock icon here: how far a task is, and a small icon.
// runtime/src/taskbar.rt has the Windows side. Also the display's gamma ramp. For tests, MAST_DOCK_LOG=FILE gets a line for each
// change, and MAST_DOCK_PICTURE=FILE what the Dock would show, as a PNG; with the first the display keeps its ramp.

#import <AppKit/AppKit.h>
#include "dock.h"

extern void mast_ui_on_main(void (^work)(void));

// On AppKit's thread.
static int state;
static double done_part;
static NSImage *mark;

void mast_dock_log(const char *line) {
    const char *path = getenv("MAST_DOCK_LOG");
    FILE *f = path ? fopen(path, "a") : NULL;
    if (f) { fprintf(f, "%s\n", line); fclose(f); }
}

@interface MastTile : NSView
@end
@implementation MastTile
- (void)drawRect:(NSRect)dirty {
    NSRect all = [self bounds];
    CGFloat u = all.size.width / 128;
    [[NSApp applicationIconImage] drawInRect:all fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
    if (mark) [mark drawInRect:NSMakeRect(80 * u, 80 * u, 46 * u, 46 * u) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
    if (!state) return;
    NSRect bar = NSMakeRect(10 * u, 12 * u, 108 * u, 14 * u);
    NSBezierPath *outer = [NSBezierPath bezierPathWithRoundedRect:bar xRadius:7 * u yRadius:7 * u];
    [[NSColor colorWithWhite:0 alpha:0.65] setFill];
    [outer fill];
    [[NSColor colorWithWhite:1 alpha:0.85] setStroke];
    [outer setLineWidth:1.5 * u];
    [outer stroke];
    NSRect in = NSInsetRect(bar, 2.5 * u, 2.5 * u);
    NSColor *color = state & 4 ? [NSColor systemRedColor] : state & 8 ? [NSColor systemYellowColor] : [NSColor systemGreenColor];
    [color setFill];
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:in xRadius:4.5 * u yRadius:4.5 * u] addClip];
    if (state & 1) {
        // No end is known: stripes.
        for (CGFloat x = in.origin.x - in.size.height; x < NSMaxX(in); x += 16 * u) {
            NSBezierPath *p = [NSBezierPath bezierPath];
            [p moveToPoint:NSMakePoint(x, in.origin.y)];
            [p lineToPoint:NSMakePoint(x + 8 * u, in.origin.y)];
            [p lineToPoint:NSMakePoint(x + 8 * u + in.size.height, NSMaxY(in))];
            [p lineToPoint:NSMakePoint(x + in.size.height, NSMaxY(in))];
            [p closePath];
            [p fill];
        }
    } else { in.size.width *= done_part; NSRectFill(in); }
    [NSGraphicsContext restoreGraphicsState];
}
@end
static MastTile *tile;

static void show(void) {
    const char *picture = getenv("MAST_DOCK_PICTURE");
    if (picture) {
        MastTile *t = [[[MastTile alloc] initWithFrame:NSMakeRect(0, 0, 128, 128)] autorelease];
        NSBitmapImageRep *r = [t bitmapImageRepForCachingDisplayInRect:[t bounds]];
        [t cacheDisplayInRect:[t bounds] toBitmapImageRep:r];
        [[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithUTF8String:picture] atomically:YES];
    }
    if (getenv("MAST_DOCK_LOG")) return;
    NSDockTile *dock = [NSApp dockTile];
    if (!state && !mark) { [dock setContentView:nil]; [tile release]; tile = nil; }
    else if (!tile) { tile = [[MastTile alloc] initWithFrame:NSMakeRect(0, 0, [dock size].width, [dock size].height)]; [dock setContentView:tile]; }
    [dock display];
}
void mast_dock_progress(int64_t to, int64_t value) {
    mast_ui_on_main(^{
        int now = to >= 0 ? (int)to : state;
        double part = value >= 0 ? (double)value / 1000 : done_part;
        // How far it is, is only known of a task that has an end: a value makes a task without one a usual one.
        if (value >= 0 && to < 0 && (now == 0 || now & 1)) now = 2;
        if (now == state && part == done_part) return;
        state = now;
        done_part = part > 1 ? 1 : part;
        char line[64];
        snprintf(line, sizeof line, "progress %d %d", state, (int)(done_part * 1000 + 0.5));
        mast_dock_log(line);
        show();
    });
}
void mast_dock_mark(uint64_t pixels, uint64_t size) {
    size_t w = (size_t)(size & 0xFFFFFFFF), h = (size_t)(size >> 32);
    CFDataRef data = pixels && w && h && w <= 256 && h <= 256 ? CFDataCreate(NULL, (const UInt8 *)pixels, (CFIndex)(w * h * 4)) : NULL;
    mast_ui_on_main(^{
        [mark release];
        mark = nil;
        if (data) {
            CGDataProviderRef from = CGDataProviderCreateWithCFData(data);
            CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            CGImageRef image = CGImageCreate(w, h, 8, 32, w * 4, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, from, NULL, true, kCGRenderingIntentDefault);
            CGColorSpaceRelease(space);
            CGDataProviderRelease(from);
            CFRelease(data);
            if (image) { mark = [[NSImage alloc] initWithCGImage:image size:NSMakeSize(w, h)]; CGImageRelease(image); }
        }
        char line[64];
        if (mark) snprintf(line, sizeof line, "mark %zux%zu", w, h); else snprintf(line, sizeof line, "no mark");
        mast_dock_log(line);
        show();
    });
}

// The ramp. The Mac takes its own back when the process ends.
static CGGammaValue ramps[3][256];
static int ramp_there, ramp_on, in_front;
static void apply(void) {
    int want = ramp_there && in_front;
    if (!want && !ramp_on) return;
    ramp_on = want;
    mast_dock_log(want ? "ramp on" : "ramp off");
    if (getenv("MAST_DOCK_LOG")) return;
    if (want) CGSetDisplayTransferByTable(CGMainDisplayID(), 256, ramps[0], ramps[1], ramps[2]); else CGDisplayRestoreColorSyncSettings();
}
void mast_dock_gamma(const uint16_t *ramp) {
    uint16_t *copy = NULL;
    if (ramp) { copy = malloc(1536); if (!copy) return; memcpy(copy, ramp, 1536); }
    mast_ui_on_main(^{
        ramp_there = copy != NULL;
        for (int c = 0; copy && c < 3; c++) for (int i = 0; i < 256; i++) ramps[c][i] = copy[256 * c + i] / 65535.0f;
        free(copy);
        apply();
    });
}
void mast_dock_front(int front) { if (front != in_front) { in_front = front; apply(); } }
