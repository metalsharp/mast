// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The notification area. A program's icon there is an item in the Mac's menu bar, and its balloon is one of the Mac's
// notifications. runtime/src/tray.rt has the Windows side. MAST_TRAY_LOG=FILE, for tests, shows neither and writes a line for each
// change; the steps `tray` and `notice` of MAST_INPUT_SCRIPT are clicks on them.

#import <AppKit/AppKit.h>
#import <UserNotifications/UserNotifications.h>
#include <dlfcn.h>
#include <pthread.h>
#include "tray.h"

// In ui.m: work for AppKit's thread, and an event for the runtime.
extern void mast_ui_on_main(void (^work)(void));
extern void mast_ui_tray_event(uint64_t number, uint64_t what, int64_t x, int64_t y);

// What happened, for the runtime. A press and its release come one after the other.
enum { LEFT_DOWN = 1, LEFT_UP, LEFT_TWICE, RIGHT_DOWN, RIGHT_UP, RIGHT_TWICE, MIDDLE_DOWN, MIDDLE_UP, NOTICE_SHOWN = 10, NOTICE_GONE, NOTICE_CLICKED };
enum { ICONS = 64 };
typedef struct { NSStatusItem *item; id watch; double x, y, width, height; uint64_t notice; } Icon;
static Icon icons[ICONS];                       // on AppKit's thread, but for the places
static pthread_mutex_t places = PTHREAD_MUTEX_INITIALIZER;

static void write_log(NSString *line) {
    const char *path = getenv("MAST_TRAY_LOG");
    FILE *f = path ? fopen(path, "a") : NULL;
    if (f) { fprintf(f, "%s\n", [line UTF8String]); fclose(f); }
}
static int quiet(void) { return getenv("MAST_TRAY_LOG") != NULL; }

// Where the icon is, in points from the main screen's top left.
static void placed(int i) {
    NSRect r = [[[icons[i].item button] window] frame];
    double top = CGDisplayBounds(CGMainDisplayID()).size.height;
    pthread_mutex_lock(&places);
    icons[i].x = r.origin.x; icons[i].y = top - r.origin.y - r.size.height; icons[i].width = r.size.width; icons[i].height = r.size.height;
    pthread_mutex_unlock(&places);
}

@interface MastTray : NSObject <UNUserNotificationCenterDelegate>
- (void)clicked:(id)sender;
@end
@implementation MastTray
- (void)clicked:(id)sender {
    int i = (int)[sender tag];
    NSEvent *e = [NSApp currentEvent];
    NSPoint p = [NSEvent mouseLocation];
    int64_t x = (int64_t)p.x, y = (int64_t)(CGDisplayBounds(CGMainDisplayID()).size.height - p.y);
    int twice = [e clickCount] % 2 == 0;
    uint64_t what = 0;
    placed(i);
    switch ([e type]) {
    // Control and a click is the Mac's other way to say the right button.
    case NSEventTypeLeftMouseDown: what = [e modifierFlags] & NSEventModifierFlagControl ? RIGHT_DOWN : twice ? LEFT_TWICE : LEFT_DOWN; break;
    case NSEventTypeLeftMouseUp: what = [e modifierFlags] & NSEventModifierFlagControl ? RIGHT_UP : LEFT_UP; break;
    case NSEventTypeRightMouseDown: what = twice ? RIGHT_TWICE : RIGHT_DOWN; break;
    case NSEventTypeRightMouseUp: what = RIGHT_UP; break;
    case NSEventTypeOtherMouseDown: what = MIDDLE_DOWN; break;
    case NSEventTypeOtherMouseUp: what = MIDDLE_UP; break;
    default:
        // VoiceOver and the keyboard press the item without a mouse.
        mast_ui_tray_event((uint64_t)i + 1, LEFT_DOWN, x, y);
        what = LEFT_UP;
    }
    mast_ui_tray_event((uint64_t)i + 1, what, x, y);
}
- (void)userNotificationCenter:(UNUserNotificationCenter *)center willPresentNotification:(UNNotification *)n withCompletionHandler:(void (^)(UNNotificationPresentationOptions))done {
    done(UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionList | UNNotificationPresentationOptionSound);
}
- (void)userNotificationCenter:(UNUserNotificationCenter *)center didReceiveNotificationResponse:(UNNotificationResponse *)r withCompletionHandler:(void (^)(void))done {
    int i = [[[[r notification] request] identifier] intValue] - 1;
    BOOL opened = [[r actionIdentifier] isEqualToString:@"com.apple.UNNotificationDefaultActionIdentifier"];
    mast_ui_on_main(^{ if (i >= 0 && i < ICONS && icons[i].notice) { icons[i].notice = 0; mast_ui_tray_event((uint64_t)i + 1, opened ? NOTICE_CLICKED : NOTICE_GONE, 0, 0); } });
    done();
}
@end
static MastTray *target;

// The item as the menu bar has it, as a PNG.
static void picture_of(int number, NSString *path) {
    NSStatusBarButton *b = number > 0 && number <= ICONS ? [icons[number - 1].item button] : nil;
    NSBitmapImageRep *r = b ? [b bitmapImageRepForCachingDisplayInRect:[b bounds]] : nil;
    if (!r) return;
    [b cacheDisplayInRect:[b bounds] toBitmapImageRep:r];
    [[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
}
void mast_tray_click(int number, const char *how) {
    if (!strncmp(how, "snap ", 5)) {
        NSString *path = [[NSString stringWithUTF8String:how + 5] retain];
        mast_ui_on_main(^{ picture_of(number, path); [path release]; });
        return;
    }
    int right = !strcmp(how, "right"), twice = !strcmp(how, "double");
    uint64_t n = (uint64_t)number;
    mast_ui_on_main(^{
        mast_ui_tray_event(n, right ? RIGHT_DOWN : LEFT_DOWN, 700, 12);
        mast_ui_tray_event(n, right ? RIGHT_UP : LEFT_UP, 700, 12);
        if (twice) { mast_ui_tray_event(n, LEFT_TWICE, 700, 12); mast_ui_tray_event(n, LEFT_UP, 700, 12); }
    });
}
void mast_tray_notice_click(int number) {
    mast_ui_on_main(^{ if (number > 0 && number <= ICONS && icons[number - 1].notice) { icons[number - 1].notice = 0; mast_ui_tray_event((uint64_t)number, NOTICE_CLICKED, 0, 0); } });
}

static NSString *text_of(uint64_t at, uint64_t count) { return at ? [NSString stringWithCharacters:(const unichar *)at length:count] : @""; }
static NSImage *image_of(CFDataRef pixels, size_t w, size_t h) {
    CGDataProviderRef from = CGDataProviderCreateWithCFData(pixels);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image = CGImageCreate(w, h, 8, 32, w * 4, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, from, NULL, true, kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(from);
    if (!image) return nil;
    NSImage *picture = [[NSImage alloc] initWithCGImage:image size:NSMakeSize(18, 18)];
    CGImageRelease(image);
    return [picture autorelease];
}

uint64_t mast_tray_set(uint64_t number, uint64_t what, uint64_t pixels, uint64_t size, uint64_t text, uint64_t count) {
    if (number == 0 || number > ICONS) return 0;
    int i = (int)number - 1;
    size_t w = (size_t)(size & 0xFFFFFFFF), h = (size_t)(size >> 32);
    CFDataRef picture = what & MAST_TRAY_ICON && pixels && w && h && w <= 256 && h <= 256 ? CFDataCreate(NULL, (const UInt8 *)pixels, (CFIndex)(w * h * 4)) : NULL;
    NSString *tip = what & MAST_TRAY_TIP ? [text_of(text, count) retain] : nil;
    mast_ui_on_main(^{
        Icon *it = &icons[i];
        if (quiet()) {
            write_log([NSString stringWithFormat:@"%llu %s%s%@", number, what & MAST_TRAY_GONE ? "gone" : what & MAST_TRAY_HIDDEN ? "hidden" : "shown",
                picture ? [[NSString stringWithFormat:@" %zux%zu", w, h] UTF8String] : "", tip ? [@" " stringByAppendingString:tip] : @""]);
        } else if (what & MAST_TRAY_GONE) {
            if (it->watch) { [[NSNotificationCenter defaultCenter] removeObserver:it->watch]; it->watch = nil; }
            if (it->item) { [[NSStatusBar systemStatusBar] removeStatusItem:it->item]; [it->item release]; it->item = nil; }
        } else {
            if (!target) target = [[MastTray alloc] init];
            if (!it->item) {
                it->item = [[[NSStatusBar systemStatusBar] statusItemWithLength:NSSquareStatusItemLength] retain];
                NSStatusBarButton *b = [it->item button];
                [b setTag:i];
                [b setTarget:target];
                [b setAction:@selector(clicked:)];
                [b sendActionOn:NSEventMaskLeftMouseDown | NSEventMaskLeftMouseUp | NSEventMaskRightMouseDown | NSEventMaskRightMouseUp | NSEventMaskOtherMouseDown | NSEventMaskOtherMouseUp];
                it->watch = [[NSNotificationCenter defaultCenter] addObserverForName:NSWindowDidMoveNotification object:[b window] queue:nil usingBlock:^(NSNotification *n) { placed(i); }];
            }
            if (picture) [[it->item button] setImage:image_of(picture, w, h)];
            if (tip) { [[it->item button] setToolTip:tip]; [[it->item button] setAccessibilityLabel:tip]; }
            [it->item setVisible:!(what & MAST_TRAY_HIDDEN)];
            placed(i);
        }
        if (picture) CFRelease(picture);
        [tip release];
    });
    return 1;
}

uint64_t mast_tray_place(uint64_t number, int64_t *to) {
    if (number == 0 || number > ICONS) return 0;
    pthread_mutex_lock(&places);
    Icon it = icons[number - 1];
    pthread_mutex_unlock(&places);
    if (it.width == 0) return 0;
    to[0] = (int64_t)it.x; to[1] = (int64_t)it.y; to[2] = (int64_t)(it.x + it.width); to[3] = (int64_t)(it.y + it.height);
    return 1;
}

// The Mac says when a notification is clicked or put away, but not when its banner goes, so that is after ten seconds.
static void shown(int i, uint64_t turn) {
    mast_ui_on_main(^{ if (icons[i].notice == turn) mast_ui_tray_event((uint64_t)i + 1, NOTICE_SHOWN, 0, 0); });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC), dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        mast_ui_on_main(^{ if (icons[i].notice == turn) { icons[i].notice = 0; mast_ui_tray_event((uint64_t)i + 1, NOTICE_GONE, 0, 0); } });
    });
}

uint64_t mast_tray_notice(uint64_t number, uint64_t silent, uint64_t title, uint64_t title_count, uint64_t text, uint64_t count) {
    if (number == 0 || number > ICONS) return 0;
    int i = (int)number - 1;
    NSString *head = [text_of(title, title_count) retain], *body = [text_of(text, count) retain];
    static uint64_t turns;
    uint64_t turn = __atomic_add_fetch(&turns, 1, __ATOMIC_RELAXED);
    mast_ui_on_main(^{
        NSString *name = [NSString stringWithFormat:@"%d", i + 1];
        icons[i].notice = [body length] ? turn : 0;
        if (quiet()) {
            write_log([NSString stringWithFormat:@"%llu notice%s [%@] %@", number, silent ? " silent" : "", head, body]);
            if ([body length]) shown(i, turn);
        } else if ([[NSBundle mainBundle] bundleIdentifier] && dlopen("/System/Library/Frameworks/UserNotifications.framework/UserNotifications", RTLD_LAZY)) {
            // The framework is loaded when a program first has something to say, as it isn't needed to start.
            UNUserNotificationCenter *center = [NSClassFromString(@"UNUserNotificationCenter") currentNotificationCenter];
            if (!target) target = [[MastTray alloc] init];
            [center setDelegate:target];
            if (![body length]) [center removeDeliveredNotificationsWithIdentifiers:@[name]];
            else {
                UNMutableNotificationContent *c = [[NSClassFromString(@"UNMutableNotificationContent") alloc] init];
                [c setTitle:head];
                [c setBody:body];
                if (!silent) [c setSound:[NSClassFromString(@"UNNotificationSound") defaultSound]];
                UNNotificationRequest *r = [NSClassFromString(@"UNNotificationRequest") requestWithIdentifier:name content:c trigger:nil];
                // The Mac asks the person once for each program.
                [center requestAuthorizationWithOptions:UNAuthorizationOptionAlert | UNAuthorizationOptionSound completionHandler:^(BOOL granted, NSError *e) {
                    if (granted) [center addNotificationRequest:r withCompletionHandler:nil];
                    shown(i, turn);
                }];
                [c release];
            }
        }
        [head release];
        [body release];
    });
    return 1;
}
