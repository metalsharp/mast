// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/gui/embed.m: MAST_WINDOWS_EMBED from a Mac program's side. A window of its own with a 320 by 200 view; a
// program launched into the view (embedded.exe); then the picture that arrives in the view must be the program's
// green, which it paints only at the view's size; a click and keys sent to Mast's view must reach the program; and
// Escape ends it, which takes Mast's view away. Prints "embed: N checks, F failed".

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <mast/mast.h>
#include <unistd.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// Runs the main thread's loop until `done` says so, or the time is up.
static BOOL spin(double seconds, BOOL (^done)(void)) {
    NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
    while ([end timeIntervalSinceNow] > 0) {
        if (done()) return YES;
        @autoreleasepool {
            NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]
                inMode:NSDefaultRunLoopMode dequeue:YES];
            if (e) [NSApp sendEvent:e];
        }
    }
    return done();
}

// The colour at the middle of the picture in a layer's contents, as 0xRRGGBB, or -1.
static long middle(CALayer *layer) {
    CGImageRef image = (CGImageRef)[layer contents];
    if (!image || CFGetTypeID(image) != CGImageGetTypeID()) return -1;
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    uint8_t px[4] = {0};
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c = CGBitmapContextCreate(px, 1, 1, 8, 4, space, kCGBitmapByteOrder32Big | kCGImageAlphaNoneSkipLast);
    CGContextDrawImage(c, CGRectMake(-(double)(w / 2), -(double)(h / 2), w, h), image);
    CGContextRelease(c);
    CGColorSpaceRelease(space);
    return (long)px[0] << 16 | px[1] << 8 | px[2];
}

// The program writes text, whose lines end as on Windows.
static NSString *text_of(const char *path) {
    NSString *t = [NSString stringWithContentsOfFile:[NSString stringWithUTF8String:path] encoding:NSUTF8StringEncoding error:nil] ?: @"";
    return [t stringByReplacingOccurrencesOfString:@"\r\n" withString:@"\n"];
}

static void key(NSView *v, NSString *chars, unsigned short code, BOOL down) {
    NSEvent *e = [NSEvent keyEventWithType:down ? NSEventTypeKeyDown : NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0
        timestamp:0 windowNumber:[[v window] windowNumber] context:nil characters:chars charactersIgnoringModifiers:chars
        isARepeat:NO keyCode:code];
    if (down) [v keyDown:e]; else [v keyUp:e];
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "embed program.exe folder\n"); return 2; }
    // The program writes embedded.log in its working folder, which it sees as E:.
    char log_path[4096];
    snprintf(log_path, sizeof log_path, "%s/embedded.log", argv[2]);
    const char *log = log_path;
    unlink(log);
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 320, 200)
            styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        [window setReleasedWhenClosed:NO];
        NSView *host = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 320, 200)];
        [window setContentView:host];
        [window orderFront:nil];

        mast_options o = {sizeof o, .working_dir = argv[2], .stdio = MAST_STDIO_NULL, .window_host = {MAST_WINDOWS_EMBED, 0, host}};
        mast_process *p = NULL;
        const char *args[] = {"embedded.log", NULL};
        CHECK(mast_launch(argv[1], args, &o, &p) == MAST_OK);
        if (!p) { printf("embed: %d checks, %d failed\n", checks, failures); return 1; }
        __block NSView *mine = nil;
        CHECK(spin(10, ^BOOL { mine = [[host subviews] firstObject]; return mine != nil; }));
        CHECK(NSEqualSizes([mine frame].size, NSMakeSize(320, 200)));
        // The program's window took the view's size, and painted green at it.
        CHECK(spin(20, ^BOOL { return middle([mine layer]) == 0x00FF00; }));
        printf("middle %06lx\n", middle([mine layer]));
        CHECK(spin(5, ^BOOL { return [text_of(log) containsString:@"size 320 200"]; }));
        CHECK([[window firstResponder] isEqual:mine]);
        CHECK(spin(5, ^BOOL { return [text_of(log) containsString:@"activate 1"]; }));
        // A click at (30, 40) of the view, top left, and keys.
        NSEvent *click = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:[mine convertPoint:NSMakePoint(30, 40) toView:nil]
            modifierFlags:0 timestamp:0 windowNumber:[window windowNumber] context:nil eventNumber:0 clickCount:1 pressure:1];
        [mine mouseDown:click];
        key(mine, @"h", 4, YES); key(mine, @"h", 4, NO);
        key(mine, @"i", 34, YES); key(mine, @"i", 34, NO);
        CHECK(spin(5, ^BOOL { return [text_of(log) containsString:@"char h\nchar i\n"]; }));
        CHECK([text_of(log) containsString:@"click 30 40"]);
        // A new size for the view goes to the program, which paints red.
        [host setFrameSize:NSMakeSize(400, 260)];
        [window setContentSize:NSMakeSize(400, 260)];
        CHECK(spin(5, ^BOOL { return [text_of(log) containsString:@"size 400 260"]; }));
        CHECK(spin(5, ^BOOL { return middle([mine layer]) == 0xFF0000; }));
        // Escape: the window is gone, and so is Mast's view; the program ends.
        key(mine, @"\x1b", 53, YES); key(mine, @"\x1b", 53, NO);
        CHECK(spin(10, ^BOOL { return [[host subviews] count] == 0; }));
        int code = -1;
        CHECK(mast_wait(p, &code) == MAST_OK && code == 7);
        CHECK([text_of(log) containsString:@"destroyed"]);
        mast_release(p);
        if (failures) printf("%s", [text_of(log) UTF8String]);
    }
    printf("embed: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
