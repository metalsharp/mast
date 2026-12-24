// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/intel/icon.m: whether icons are the same picture, for icon.sh.
//   icon same A B          two files, in any format of the Mac's
//   icon running B PID...  the icon that the Mac has for the app of one of these processes, against a file. The Mac gives it a rim of its
//                          own, so it has to be much nearer to the file than to the blank icon of an app without one
#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

enum { SIDE = 64 };
static void pixels(NSImage *image, uint8_t *to) {
    memset(to, 0, 4 * SIDE * SIDE);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c = CGBitmapContextCreate(to, SIDE, SIDE, 8, 4 * SIDE, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    NSRect all = NSMakeRect(0, 0, SIDE, SIDE);
    [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:c flipped:NO]];
    [image drawInRect:all];
    CGContextRelease(c);
    CGColorSpaceRelease(space);
}
// The mean difference of a pixel's part, of 255.
static double apart(NSImage *a, NSImage *b) {
    static uint8_t p[4 * SIDE * SIDE], q[4 * SIDE * SIDE];
    pixels(a, p);
    pixels(b, q);
    double sum = 0;
    for (int i = 0; i < 4 * SIDE * SIDE; i++) sum += abs(p[i] - q[i]);
    return sum / (4 * SIDE * SIDE);
}
int main(int count, char **values) {
    @autoreleasepool {
        if (count < 4) return 2;
        NSImage *(^file)(const char *) = ^(const char *at) { return [[NSImage alloc] initWithContentsOfFile:[NSString stringWithUTF8String:at]]; };
        NSImage *a = nil, *b = nil;
        if (!strcmp(values[1], "same")) { a = file(values[2]); b = file(values[3]); }
        else {
            b = file(values[2]);
            for (int i = 3; i < count && !a; i++) {
                NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:atoi(values[i])];
                if (app.bundleURL) { a = app.icon; printf("%s, ", app.bundleURL.lastPathComponent.UTF8String); }
            }
        }
        if (!a || !b) { printf("no %s\n", a ? "file" : "icon"); return 1; }
        double d = apart(a, b);
        if (!strcmp(values[1], "same")) { printf("%.1f of 255 apart\n", d); return d > 6; }
        double blank = apart(a, [[NSWorkspace sharedWorkspace] iconForContentType:UTTypeApplicationBundle]);
        printf("%.1f of 255 apart, and %.1f from a blank one\n", d, blank);
        return d > blank / 2;
    }
}
