// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The Mac's windows of Linux programs: one for each top window of X11's, with what X11 drew in it, and above that the frames that programs
// draw with the GPU. All of it is on the main thread. Built with ARC.
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#import <QuartzCore/QuartzCore.h>
#include <mach/mach.h>
#include <pthread.h>
#include <servers/bootstrap.h>
#include "desktop.h"

bool desktop_hidden;
static NSRect space;            // all of the screens, as AppKit has them
static NSCursor *cursor;
static BOOL capturing;

static void on_main(void (^work)(void)) { if (pthread_main_np()) work(); else dispatch_async(dispatch_get_main_queue(), work); }
static void on_main_now(void (^work)(void)) { if (pthread_main_np()) work(); else dispatch_sync(dispatch_get_main_queue(), work); }
static void quietly(void (^work)(void)) {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    work();
    [CATransaction commit];
}

// == Screens ==

static void measure(void) {
    space = NSZeroRect;
    for (NSScreen *s in NSScreen.screens) space = NSUnionRect(space, s.frame);
}
static NSRect to_mac(int x, int y, int width, int height) { return NSMakeRect(space.origin.x + x, NSMaxY(space) - y - height, width, height); }
int ui_screens(struct ui_screen *out, int most) {
    __block int n = 0;
    if (desktop_hidden) {
        // The same on every Mac.
        out[0] = (struct ui_screen){1, 0, 0, 1920, 1080, 0, 28, 1920, 1052, 508, 286, 1, 60, "MAST-1"};
        return 1;
    }
    on_main_now(^{
        measure();
        for (NSScreen *s in NSScreen.screens) {
            if (n >= most) break;
            struct ui_screen *o = &out[n++];
            memset(o, 0, sizeof *o);
            o->id = [s.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
            NSRect f = s.frame, v = [NSWindow contentRectForFrameRect:s.visibleFrame styleMask:NSWindowStyleMaskTitled];
            o->x = (int)(f.origin.x - space.origin.x), o->y = (int)(NSMaxY(space) - NSMaxY(f)), o->width = (int)f.size.width, o->height = (int)f.size.height;
            o->work_x = (int)(v.origin.x - space.origin.x), o->work_y = (int)(NSMaxY(space) - NSMaxY(v)), o->work_width = (int)v.size.width, o->work_height = (int)v.size.height;
            CGSize size = CGDisplayScreenSize(o->id);
            // As large as 96 dots to an inch make it, since programs take their letters' size from that.
            o->millimeters_x = (int)(f.size.width * 25.4 / 96), o->millimeters_y = (int)(f.size.height * 25.4 / 96);
            (void)size;
            o->scale = s.backingScaleFactor, o->rate = s.maximumFramesPerSecond ? s.maximumFramesPerSecond : 60;
            snprintf(o->name, sizeof o->name, "MAST-%d", n);
        }
        if (!n) out[n++] = (struct ui_screen){1, 0, 0, 1920, 1080, 0, 28, 1920, 1052, 508, 286, 1, 60, "MAST-1"};
    });
    return n;
}

// == Frames of the GPU: each comes as an IOSurface's port, with the number of what shows it ==

typedef struct { mach_msg_header_t head; mach_msg_body_t body; mach_msg_port_descriptor_t surface; uint64_t number, frame; } Frame;
#define SHOWN CFSTR("mast.shown")
@interface Frames : NSObject
@property CALayer *layer;
@property (nonatomic) IOSurfaceRef surface;
@end
@implementation Frames
- (void)setSurface:(IOSurfaceRef)s { if (s) CFRetain(s); if (_surface) CFRelease(_surface); _surface = s; }
- (void)dealloc { if (_surface) CFRelease(_surface); }
@end
static NSMutableDictionary<NSNumber *, Frames *> *frames;   // with itself locked
static Frames *frames_of(uint64_t number) {
    Frames *f = frames[@(number)];
    if (!f) frames[@(number)] = f = [Frames new];
    return f;
}
static void *serve(void *at) {
    mach_port_t service = (mach_port_t)(uintptr_t)at;
    pthread_setname_np("mast-frames");
    for (;;) @autoreleasepool {
        struct { Frame f; mach_msg_max_trailer_t trailer; } got = {0};
        if (mach_msg(&got.f.head, MACH_RCV_MSG, 0, sizeof got, service, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL)) continue;
        IOSurfaceRef surface = NULL;
        if (got.f.head.msgh_size == sizeof(Frame) && got.f.head.msgh_bits & MACH_MSGH_BITS_COMPLEX && got.f.body.msgh_descriptor_count == 1
            && got.f.surface.type == MACH_MSG_PORT_DESCRIPTOR && got.f.number) surface = IOSurfaceLookupFromMachPort(got.f.surface.name);
        uint64_t number = got.f.number, frame = got.f.frame;
        mach_msg_destroy(&got.f.head);
        if (!surface) continue;
        @synchronized (frames) {
            Frames *f = frames_of(number);
            f.surface = surface;
            if (f.layer) { quietly(^{ f.layer.contents = (__bridge id)surface; }); [CATransaction flush]; }
        }
        // The program may draw in the one before again.
        IOSurfaceSetValue(surface, SHOWN, (__bridge CFNumberRef)@(frame));
        CFRelease(surface);
    }
    return NULL;
}
IOSurfaceRef ui_frame_of(uint64_t number) {
    @synchronized (frames) {
        IOSurfaceRef s = frames[@(number)].surface;
        return s ? (IOSurfaceRef)CFRetain(s) : NULL;
    }
}

// == Keys ==

// By the Mac's number of a key, the one that Linux gives it, and 8 more, as X11 has them.
static const uint8_t x_codes[128] = {
    38, 39, 40, 41, 43, 42, 52, 53, 54, 55, 94, 56, 24, 25, 26, 27, 29, 28, 10, 11, 12, 13, 15, 14, 21, 18, 16, 20, 17, 19, 35, 32,
    30, 34, 31, 33, 36, 46, 44, 48, 45, 47, 51, 59, 61, 57, 58, 60, 23, 65, 49, 22, 0, 9, 134, 133, 50, 66, 64, 37, 62, 108, 105, 0,
    0, 91, 0, 63, 0, 86, 0, 77, 0, 0, 0, 106, 104, 0, 82, 0, 0, 125, 90, 87, 88, 89, 83, 84, 85, 79, 0, 80, 81, 0, 0, 0,
    71, 72, 73, 69, 74, 75, 0, 95, 0, 107, 0, 78, 0, 76, 0, 96, 0, 127, 118, 110, 112, 119, 70, 115, 68, 117, 67, 113, 114, 116, 111, 0,
};
static int x_code(int key) {
    // Keyboards of Europe have these two the other way around.
    if ((key == 10 || key == 50) && KBGetLayoutType(LMGetKbdType()) == kKeyboardISO) key = 60 - key;
    return key < 128 ? x_codes[key] : 0;
}
static uint32_t sym_of(UniChar c) { return !c ? 0 : (c >= 0x20 && c < 0x7F) || (c >= 0xA0 && c < 0x100) ? c : c < 0x20 ? 0 : 0x1000000u | c; }
static uint32_t dead_sym(UniChar c) {
    switch (c) {
    case '`': return 0xFE50;
    case 0xB4: case '\'': return 0xFE51;
    case '^': case 0x2C6: return 0xFE52;
    case '~': case 0x2DC: return 0xFE53;
    case 0xA8: case '"': return 0xFE57;
    default: return sym_of(c);
    }
}
void keyboard_syms(uint32_t syms[256][4]) {
    static const struct { uint8_t code; uint32_t sym; } fixed[] = {
        {36, 0xFF0D}, {23, 0xFF09}, {22, 0xFF08}, {9, 0xFF1B}, {119, 0xFFFF}, {110, 0xFF50}, {113, 0xFF51}, {111, 0xFF52}, {114, 0xFF53}, {116, 0xFF54}, {112, 0xFF55}, {117, 0xFF56},
        {115, 0xFF57}, {118, 0xFF63}, {67, 0xFFBE}, {68, 0xFFBF}, {69, 0xFFC0}, {70, 0xFFC1}, {71, 0xFFC2}, {72, 0xFFC3}, {73, 0xFFC4}, {74, 0xFFC5}, {75, 0xFFC6}, {76, 0xFFC7}, {95, 0xFFC8},
        {96, 0xFFC9}, {90, 0xFFB0}, {87, 0xFFB1}, {88, 0xFFB2}, {89, 0xFFB3}, {83, 0xFFB4}, {84, 0xFFB5}, {85, 0xFFB6}, {79, 0xFFB7}, {80, 0xFFB8}, {81, 0xFFB9}, {104, 0xFF8D}, {63, 0xFFAA},
        {86, 0xFFAB}, {82, 0xFFAD}, {91, 0xFFAE}, {106, 0xFFAF}, {125, 0xFFBD}, {77, 0xFF7F}, {50, 0xFFE1}, {62, 0xFFE2}, {37, 0xFFE3}, {105, 0xFFE4}, {66, 0xFFE5}, {64, 0xFFE9}, {133, 0xFFEB},
        {134, 0xFFEC}, {108, 0xFF7E}, {107, 0xFF61}, {78, 0xFF14}, {127, 0xFF13}, {65, 0x20},
    };
    memset(syms, 0, 256 * sizeof *syms);
    on_main_now(^{
        TISInputSourceRef source = desktop_hidden ? NULL : TISCopyCurrentKeyboardLayoutInputSource();
        CFDataRef data = source ? TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData) : NULL;
        static const char *const plain = "asdfhgzxcv\0bqweryt123465=97-80]ou[ip\0lj'k;\\,/nm.\0\0`", *const shifted = "ASDFHGZXCV\0BQWERYT!@#$^%+(&_*)}OU{IP\0LJ\"K:|<?NM>\0\0~";
        for (int key = 0; key < 51; key++) {
            int code = x_code(key);
            if (!code) continue;
            if (!data) { syms[code][0] = (uint8_t)plain[key], syms[code][1] = (uint8_t)shifted[key]; continue; }
            static const UInt32 with[4] = {0, shiftKey >> 8, optionKey >> 8, (shiftKey | optionKey) >> 8};
            for (int i = 0; i < 4; i++) {
                UInt32 dead = 0;
                UniChar out[4] = {0};
                UniCharCount n = 0;
                const UCKeyboardLayout *layout = (const UCKeyboardLayout *)CFDataGetBytePtr(data);
                UCKeyTranslate(layout, (UInt16)key, kUCKeyActionDown, with[i], LMGetKbdType(), 0, &dead, 4, &n, out);
                bool is_dead = dead && !n;
                if (is_dead) { dead = 0; UCKeyTranslate(layout, (UInt16)key, kUCKeyActionDown, with[i], LMGetKbdType(), kUCKeyTranslateNoDeadKeysMask, &dead, 4, &n, out); }
                syms[code][i] = is_dead ? dead_sym(out[0]) : sym_of(out[0]);
            }
        }
        if (source) CFRelease(source);
    });
    for (size_t i = 0; i < sizeof fixed / sizeof *fixed; i++) for (int k = 0; k < 4; k++) syms[fixed[i].code][k] = fixed[i].sym;
    syms[23][1] = 0xFE20;
}

// == Windows ==

@interface LinuxWindow : NSWindow <NSWindowDelegate>
@property uint32_t number;
@property struct ui_look look;
@property BOOL quiet;           // it is this program that moves it
@end
@interface LinuxView : NSView
@end
static NSMutableDictionary<NSNumber *, LinuxWindow *> *windows;

static void tell(struct ui_event e) { desktop_tell(&e); }

@implementation LinuxView {
    NSTrackingArea *area;
}
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (LinuxWindow *)of { return (LinuxWindow *)self.window; }
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (area) [self removeTrackingArea:area];
    area = [[NSTrackingArea alloc] initWithRect:self.bounds options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingCursorUpdate | NSTrackingActiveAlways | NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:area];
}
- (void)cursorUpdate:(NSEvent *)e { [cursor ? cursor : NSCursor.arrowCursor set]; }
- (void)resetCursorRects { [self addCursorRect:self.bounds cursor:cursor ? cursor : NSCursor.arrowCursor]; }
- (struct ui_event)event:(NSEvent *)e kind:(int)kind {
    NSPoint p = [NSEvent mouseLocation];
    struct ui_event o = {.kind = kind, .id = self.of.number};
    if (e.window == self.window) p = [self.window convertPointToScreen:e.locationInWindow];
    o.x = (int)floor(p.x - space.origin.x), o.y = (int)floor(NSMaxY(space) - p.y);
    o.locks = e.modifierFlags & NSEventModifierFlagCapsLock ? 1 : 0;
    return o;
}
- (void)moved:(NSEvent *)e {
    struct ui_event o = [self event:e kind:UI_MOTION];
    o.dx = e.deltaX, o.dy = e.deltaY;
    // While a button is down the Mac says the window where it went down.
    if (e.type != NSEventTypeMouseMoved && !capturing) {
        NSInteger n = [NSWindow windowNumberAtPoint:[NSEvent mouseLocation] belowWindowWithWindowNumber:0];
        NSWindow *w = [NSApp windowWithWindowNumber:n];
        if ([w isKindOfClass:LinuxWindow.class]) o.id = ((LinuxWindow *)w).number;
    }
    tell(o);
}
- (void)mouseMoved:(NSEvent *)e { [self moved:e]; }
- (void)mouseDragged:(NSEvent *)e { [self moved:e]; }
- (void)rightMouseDragged:(NSEvent *)e { [self moved:e]; }
- (void)otherMouseDragged:(NSEvent *)e { [self moved:e]; }
- (void)mouseEntered:(NSEvent *)e { [self moved:e]; }
- (void)mouseExited:(NSEvent *)e { tell((struct ui_event){.kind = UI_LEFT, .id = self.of.number}); }
- (void)button:(NSEvent *)e down:(BOOL)down {
    struct ui_event o = [self event:e kind:UI_BUTTON];
    static const uint8_t numbers[] = {1, 3, 2, 8, 9};
    NSInteger n = e.buttonNumber;
    o.code = n < 5 ? numbers[n] : (int)n + 5, o.down = down;
    // Control with a click is a click of the right button only on the Mac: programs see both keys and button.
    tell(o);
}
- (void)mouseDown:(NSEvent *)e { [self button:e down:YES]; }
- (void)mouseUp:(NSEvent *)e { [self button:e down:NO]; }
- (void)rightMouseDown:(NSEvent *)e { [self button:e down:YES]; }
- (void)rightMouseUp:(NSEvent *)e { [self button:e down:NO]; }
- (void)otherMouseDown:(NSEvent *)e { [self button:e down:YES]; }
- (void)otherMouseUp:(NSEvent *)e { [self button:e down:NO]; }
- (void)scrollWheel:(NSEvent *)e {
    struct ui_event o = [self event:e kind:UI_WHEEL];
    double k = e.hasPreciseScrollingDeltas ? 1 / 16.0 : 1;
    o.dx = e.scrollingDeltaX * k, o.dy = e.scrollingDeltaY * k;
    if (!e.hasPreciseScrollingDeltas) { if (o.dy && fabs(o.dy) < 1) o.dy = copysign(1, o.dy); if (o.dx && fabs(o.dx) < 1) o.dx = copysign(1, o.dx); }
    tell(o);
}
- (void)key:(NSEvent *)e down:(BOOL)down {
    struct ui_event o = [self event:e kind:UI_KEY];
    o.code = x_code(e.keyCode), o.down = down, o.on = down && e.type == NSEventTypeKeyDown && e.isARepeat;
    if (o.code) tell(o);
}
- (void)keyDown:(NSEvent *)e { [self key:e down:YES]; }
- (void)keyUp:(NSEvent *)e { [self key:e down:NO]; }
- (void)flagsChanged:(NSEvent *)e {
    // The lower bits say which of the two keys is down.
    static const struct { uint8_t key; uint32_t bit; } all[] = {{56, 2}, {60, 4}, {59, 1}, {62, 0x2000}, {58, 0x20}, {61, 0x40}, {55, 8}, {54, 0x10}};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) if (all[i].key == e.keyCode) [self key:e down:(e.modifierFlags & all[i].bit) != 0];
    if (e.keyCode == 57) [self key:e down:YES], [self key:e down:NO];
}
@end

static void present(void) {
    LinuxWindow *w = (LinuxWindow *)NSApp.keyWindow;
    BOOL full = [w isKindOfClass:LinuxWindow.class] && w.look.full_screen && NSApp.active;
    NSApplicationPresentationOptions how = full ? NSApplicationPresentationAutoHideDock | NSApplicationPresentationAutoHideMenuBar : NSApplicationPresentationDefault;
    if (NSApp.presentationOptions != how) NSApp.presentationOptions = how;
}

@implementation LinuxWindow
- (BOOL)canBecomeKeyWindow { return !self.look.passive; }
- (BOOL)canBecomeMainWindow { return !self.look.passive; }
// The program says where it goes, and under the menu bar is a place too.
- (NSRect)constrainFrameRect:(NSRect)r toScreen:(NSScreen *)s { return self.look.framed ? [super constrainFrameRect:r toScreen:s] : r; }
- (void)report {
    if (self.quiet) return;
    NSRect c = [self contentRectForFrameRect:self.frame];
    struct ui_look l = self.look;
    l.x = (int)(c.origin.x - space.origin.x), l.y = (int)(NSMaxY(space) - NSMaxY(c)), l.width = (int)c.size.width, l.height = (int)c.size.height;
    self.look = l;
    tell((struct ui_event){.kind = UI_MOVED, .id = self.number, .x = l.x, .y = l.y, .width = l.width, .height = l.height});
}
- (void)windowDidMove:(NSNotification *)n { [self report]; }
- (void)windowDidResize:(NSNotification *)n { [self report]; }
- (void)windowDidBecomeKey:(NSNotification *)n { tell((struct ui_event){.kind = UI_FOCUS, .id = self.number}); present(); }
- (void)windowDidResignKey:(NSNotification *)n { tell((struct ui_event){.kind = UI_BLUR, .id = self.number}); present(); }
- (void)windowDidMiniaturize:(NSNotification *)n { tell((struct ui_event){.kind = UI_MINIMIZED, .id = self.number, .on = true}); }
- (void)windowDidDeminiaturize:(NSNotification *)n { tell((struct ui_event){.kind = UI_MINIMIZED, .id = self.number}); }
- (void)windowDidChangeOcclusionState:(NSNotification *)n { tell((struct ui_event){.kind = UI_VISIBLE, .id = self.number, .on = (self.occlusionState & NSWindowOcclusionStateVisible) != 0}); }
- (BOOL)windowShouldClose:(NSWindow *)w { tell((struct ui_event){.kind = UI_CLOSE, .id = self.number}); return NO; }
@end

static NSWindowStyleMask style_of(const struct ui_look *l) {
    if (!l->framed) return NSWindowStyleMaskBorderless;
    return NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | (l->resizable ? NSWindowStyleMaskResizable : 0);
}
static void menu(void) {
    if (NSApp.mainMenu) return;
    NSMenu *bar = [NSMenu new];
    NSString *name = NSProcessInfo.processInfo.processName;
    NSMenuItem *first = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""], *second = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
    NSMenu *app = first.submenu = [NSMenu new], *all = second.submenu = [[NSMenu alloc] initWithTitle:@"Window"];
    [app addItemWithTitle:[@"Hide " stringByAppendingString:name] action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"].keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    [app addItem:NSMenuItem.separatorItem];
    [app addItemWithTitle:[@"Quit " stringByAppendingString:name] action:@selector(terminate:) keyEquivalent:@"q"];
    [all addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [all addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    NSApp.mainMenu = bar;
    NSApp.windowsMenu = all;
}

// Without the Mac's windows: which would have the keyboard.
static NSMutableOrderedSet<NSNumber *> *standing;
static void hidden_window(uint32_t number, const struct ui_look *l) {
    if (!standing) standing = [NSMutableOrderedSet new];
    BOOL was = [standing containsObject:@(number)], is = l && l->shown && !l->passive && !l->minimized;
    if (was == is) return;
    if (is) [standing addObject:@(number)]; else [standing removeObject:@(number)];
    if (!is) tell((struct ui_event){.kind = UI_BLUR, .id = number});
    if (standing.count) tell((struct ui_event){.kind = UI_FOCUS, .id = standing.lastObject.unsignedIntValue});
}

void ui_window(uint32_t number, const struct ui_look *given) {
    struct ui_look l = *given;
    on_main(^{
        if (desktop_hidden) { hidden_window(number, &l); return; }
        LinuxWindow *w = windows[@(number)];
        if (!w) {
            if (!l.shown) return;
            w = [[LinuxWindow alloc] initWithContentRect:to_mac(l.x, l.y, l.width, l.height) styleMask:style_of(&l) backing:NSBackingStoreBuffered defer:NO];
            w.releasedWhenClosed = NO;
            w.number = number;
            w.delegate = w;
            w.acceptsMouseMovedEvents = YES;
            w.collectionBehavior = NSWindowCollectionBehaviorFullScreenNone;
            w.tabbingMode = NSWindowTabbingModeDisallowed;
            w.animationBehavior = NSWindowAnimationBehaviorNone;
            LinuxView *v = [[LinuxView alloc] initWithFrame:NSMakeRect(0, 0, l.width, l.height)];
            CALayer *all = [CALayer layer];
            all.geometryFlipped = YES;
            all.contentsGravity = kCAGravityTopLeft;
            all.masksToBounds = YES;
            v.layer = all;
            v.wantsLayer = YES;
            w.contentView = v;
            [w makeFirstResponder:v];
            windows[@(number)] = w;
        }
        struct ui_look was = w.look;
        w.quiet = YES;
        w.look = l;
        if (w.styleMask != style_of(&l)) { w.styleMask = style_of(&l); [w makeFirstResponder:w.contentView]; }
        NSRect frame = [w frameRectForContentRect:to_mac(l.x, l.y, l.width, l.height)];
        if (!NSEqualRects(frame, w.frame)) [w setFrame:frame display:YES];
        w.opaque = l.opaque;
        if (!l.opaque) w.backgroundColor = NSColor.clearColor; else w.backgroundColor = NSColor.blackColor;
        w.hasShadow = l.framed || l.opaque;
        w.level = l.passive ? NSPopUpMenuWindowLevel : l.above ? NSFloatingWindowLevel : NSNormalWindowLevel;
        w.hidesOnDeactivate = l.passive;
        w.contentMinSize = NSMakeSize(l.least_width > 1 ? l.least_width : 1, l.least_height > 1 ? l.least_height : 1);
        w.contentMaxSize = NSMakeSize(l.most_width > 0 ? l.most_width : 1e6, l.most_height > 0 ? l.most_height : 1e6);
        NSString *title = [NSString stringWithUTF8String:l.title];
        w.title = title ? title : @"";
        if (l.shown && !was.shown) {
            if (!l.passive && NSApp.activationPolicy != NSApplicationActivationPolicyRegular) { NSApp.activationPolicy = NSApplicationActivationPolicyRegular; menu(); }
            LinuxWindow *over = l.over ? windows[@(l.over)] : nil;
            if (over && over.visible && !l.passive) [over addChildWindow:w ordered:NSWindowAbove];
            if (l.minimized) [w miniaturize:nil];
            else if (l.passive) [w orderFront:nil];
            else { [w makeKeyAndOrderFront:nil]; [NSApp activate]; }
        } else if (!l.shown && was.shown) {
            [w.parentWindow removeChildWindow:w];
            [w orderOut:nil];
        } else if (l.shown && l.minimized != was.minimized) { if (l.minimized) [w miniaturize:nil]; else [w deminiaturize:nil]; }
        w.quiet = NO;
        // The Mac may have put it elsewhere.
        NSRect c = [w contentRectForFrameRect:w.frame], asked = to_mac(l.x, l.y, l.width, l.height);
        if (l.shown && !NSEqualRects(c, asked)) [w report];
        present();
    });
}
void ui_window_gone(uint32_t number) {
    on_main(^{
        if (desktop_hidden) { hidden_window(number, NULL); return; }
        LinuxWindow *w = windows[@(number)];
        if (!w) return;
        [windows removeObjectForKey:@(number)];
        w.delegate = nil;
        [w.parentWindow removeChildWindow:w];
        for (NSWindow *c in w.childWindows) [w removeChildWindow:c];
        [w orderOut:nil];
        [w close];
        present();
    });
}
void ui_picture(uint32_t number, IOSurfaceRef surface) {
    CFRetain(surface);
    IOSurfaceIncrementUseCount(surface);
    on_main(^{
        LinuxWindow *w = windows[@(number)];
        if (w) quietly(^{ w.contentView.layer.contents = (__bridge id)surface; });
        IOSurfaceDecrementUseCount(surface);
        CFRelease(surface);
    });
}
void ui_frames(uint64_t number, uint32_t in, int x, int y, int width, int height, bool clipped) {
    on_main(^{
        @synchronized (frames) {
            Frames *f = frames[@(number)];
            LinuxWindow *w = in ? windows[@(in)] : nil;
            if (!in) { [f.layer removeFromSuperlayer]; [frames removeObjectForKey:@(number)]; return; }
            if (!f) f = frames_of(number);
            if (!w) return;
            quietly(^{
                if (!f.layer) {
                    f.layer = [CALayer layer];
                    f.layer.anchorPoint = CGPointZero;
                    f.layer.opaque = YES;
                    f.layer.contentsGravity = kCAGravityResize;
                    f.layer.contents = (__bridge id)f.surface;
                }
                if (f.layer.superlayer != w.contentView.layer) [w.contentView.layer addSublayer:f.layer];
                f.layer.frame = CGRectMake(x, y, width, height);
                f.layer.hidden = width <= 0;
            });
        }
    });
}
void ui_raise(uint32_t id) { on_main(^{ LinuxWindow *w = windows[@(id)]; if (w.visible) [w orderFront:nil]; }); }
void ui_activate(uint32_t id) {
    on_main(^{
        if (desktop_hidden) { if ([standing containsObject:@(id)]) tell((struct ui_event){.kind = UI_FOCUS, .id = id}); return; }
        LinuxWindow *w = windows[@(id)];
        if (w.visible && w.canBecomeKeyWindow) [w makeKeyAndOrderFront:nil];
    });
}
void ui_icon(const uint32_t *pixels, int width, int height) {
    if (desktop_hidden) return;
    NSBitmapImageRep *r = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:width pixelsHigh:height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
        colorSpaceName:NSDeviceRGBColorSpace bitmapFormat:NSBitmapFormatAlphaNonpremultiplied bytesPerRow:width * 4 bitsPerPixel:32];
    for (int i = 0; i < width * height; i++) {
        uint32_t v = pixels[i];
        uint8_t *o = r.bitmapData + i * 4;
        o[0] = (uint8_t)(v >> 16), o[1] = (uint8_t)(v >> 8), o[2] = (uint8_t)v, o[3] = (uint8_t)(v >> 24);
    }
    NSImage *image = [[NSImage alloc] initWithSize:NSMakeSize(width, height)];
    [image addRepresentation:r];
    on_main(^{ NSApp.applicationIconImage = image; });
}

// == The mouse's own ==

static NSCursor *mac_cursor(int kind) {
    switch (kind) {
    case 152: return NSCursor.IBeamCursor;
    case 58: case 60: return NSCursor.pointingHandCursor;
    case 30: case 34: case 90: case 130: return NSCursor.crosshairCursor;
    case 52: return NSCursor.openHandCursor;
    case 0: case 88: return NSCursor.operationNotAllowedCursor;
    case 70: case 96: case 108: return [NSCursor columnResizeCursor];
    case 16: case 138: case 116: return [NSCursor rowResizeCursor];
    case 134: case 14: return [NSCursor frameResizeCursorFromPosition:NSCursorFrameResizePositionTopLeft inDirections:NSCursorFrameResizeDirectionsAll];
    case 136: case 12: return [NSCursor frameResizeCursorFromPosition:NSCursorFrameResizePositionTopRight inDirections:NSCursorFrameResizeDirectionsAll];
    default: return NSCursor.arrowCursor;
    }
}
void ui_cursor(const struct ui_cursor *look) {
    if (desktop_hidden) return;
    NSImage *image = nil;
    int kind = look->kind, width = kind == CURSOR_PICTURE ? look->width : 1, height = kind == CURSOR_PICTURE ? look->height : 1;
    NSPoint hot = NSMakePoint(look->hot_x < width ? look->hot_x : width - 1, look->hot_y < height ? look->hot_y : height - 1);
    if (kind < 0) {
        NSBitmapImageRep *r = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:width pixelsHigh:height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
            colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:width * 4 bitsPerPixel:32];
        for (int i = 0; i < width * height; i++) {
            uint32_t v = kind == CURSOR_PICTURE ? look->pixels[i] : 0;
            uint8_t *o = r.bitmapData + i * 4;
            o[0] = (uint8_t)(v >> 16), o[1] = (uint8_t)(v >> 8), o[2] = (uint8_t)v, o[3] = (uint8_t)(v >> 24);
        }
        image = [[NSImage alloc] initWithSize:NSMakeSize(width, height)];
        [image addRepresentation:r];
    }
    on_main(^{
        cursor = image ? [[NSCursor alloc] initWithImage:image hotSpot:hot] : mac_cursor(kind);
        for (LinuxWindow *w in windows.allValues) {
            [w invalidateCursorRectsForView:w.contentView];
            if (NSApp.active && w.visible && NSPointInRect(NSEvent.mouseLocation, [w convertRectToScreen:w.contentView.frame])) [cursor set];
        }
    });
}
static void hold_mouse(void) { CGAssociateMouseAndMouseCursorPosition(!(capturing && NSApp.active)); }
void ui_capture(bool on) { on_main(^{ if (desktop_hidden) return; capturing = on; hold_mouse(); }); }
void ui_warp(int x, int y) {
    on_main(^{
        // Never while the person is in another program.
        if (desktop_hidden || !NSApp.active) return;
        NSScreen *first = NSScreen.screens.firstObject;
        CGWarpMouseCursorPosition(CGPointMake(space.origin.x + x, NSMaxY(first.frame) - (NSMaxY(space) - y)));
        // The Mac holds the mouse for a moment after this unless it is told not to.
        hold_mouse();
    });
}
void ui_bell(void) { on_main(^{ if (!desktop_hidden) NSBeep(); }); }

static NSPasteboard *board(void) {
    static NSPasteboard *p;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ p = desktop_hidden ? [NSPasteboard pasteboardWithUniqueName] : NSPasteboard.generalPasteboard; });
    return p;
}
void ui_copy(const char *text, size_t size) {
    NSString *s = [[NSString alloc] initWithBytes:text length:size encoding:NSUTF8StringEncoding];
    if (!s) s = [[NSString alloc] initWithBytes:text length:size encoding:NSISOLatin1StringEncoding];
    on_main_now(^{ [board() clearContents]; [board() setString:s ? s : @"" forType:NSPasteboardTypeString]; });
}
char *ui_paste(size_t *size) {
    __block NSData *d = nil;
    on_main_now(^{ d = [[board() stringForType:NSPasteboardTypeString] dataUsingEncoding:NSUTF8StringEncoding]; });
    if (!d) return NULL;
    char *all = malloc(d.length + 1);
    memcpy(all, d.bytes, d.length);
    *size = d.length;
    return all;
}
uint64_t ui_copies(void) {
    __block uint64_t n = 0;
    on_main_now(^{ n = (uint64_t)board().changeCount + 1; });
    return n;
}

// == The program ==

@interface LinuxApplication : NSApplication <NSApplicationDelegate>
@end
@implementation LinuxApplication
- (void)sendEvent:(NSEvent *)e {
    // The Mac keeps a key's release for itself while Command is down.
    if (e.type == NSEventTypeKeyUp && e.modifierFlags & NSEventModifierFlagCommand) [self.keyWindow sendEvent:e]; else [super sendEvent:e];
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a { tell((struct ui_event){.kind = UI_QUIT}); return NSTerminateCancel; }
- (void)applicationDidBecomeActive:(NSNotification *)n { hold_mouse(); present(); }
- (void)applicationDidResignActive:(NSNotification *)n { hold_mouse(); present(); }
- (void)applicationDidChangeScreenParameters:(NSNotification *)n { tell((struct ui_event){.kind = UI_SCREENS}); }
- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)a { return YES; }
@end

void ui_main(const char *name) {
    frames = [NSMutableDictionary new];
    windows = [NSMutableDictionary new];
    mach_port_t service = MACH_PORT_NULL;
    pthread_t t;
    if (bootstrap_check_in(bootstrap_port, (char *)name, &service)) fprintf(stderr, "mast: what Linux programs draw with the GPU can't be shown: no service\n");
    else if (!pthread_create(&t, NULL, serve, (void *)(uintptr_t)service)) pthread_detach(t);
    if (desktop_hidden) { [NSRunLoop.mainRunLoop addPort:[NSMachPort port] forMode:NSDefaultRunLoopMode]; for (;;) CFRunLoopRun(); }
    [LinuxApplication sharedApplication];
    NSApp.delegate = (LinuxApplication *)NSApp;
    NSApp.activationPolicy = NSApplicationActivationPolicyAccessory;
    measure();
    [NSApp run];
    exit(0);
}
