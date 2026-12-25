// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/quit.m: Command-Option-Q ends the games that run, wherever the person is, and leaves Steam and the other launchers alone. A panel
// at the screen's edge says so for some seconds after a game's start.
//
// Each process of Mast's with a window asks the Mac for the keys, which needs no permission, and so does Mast.app while it is open: a game
// that hangs doesn't hear of keys itself, but the launcher beside it does. Who hears of them tells all with a word of notify's. Each
// game hears that on a thread of its own, whatever its others wait for, and ends itself as TerminateProcess would.

#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include <notify.h>
#include <signal.h>
#include <unistd.h>
#include "host/quit.h"

extern void mast_out_of_dock(int process);
extern void mast_log_display(const char *format, ...);

// The word that tells this user's games to end. Mast.app has the same one, see app/Sources/MastKit/QuitKeys.swift. MAST_QUIT_WORD, for
// tests, is another one, so that a test doesn't end a game that someone plays.
static const char *word(void) {
    static char name[64];
    const char *own = getenv("MAST_QUIT_WORD");
    if (!name[0] && own && *own) snprintf(name, sizeof name, "%s", own);
    if (!name[0]) snprintf(name, sizeof name, "framework.mast.quit-games.%u", getuid());
    return name;
}
// The program's path on the Mac if it is a game, as runtime/src/choices.rt found. Launchers draw with Direct3D too, so they look like games.
static NSString *game(void) {
    const char *program = getenv("MAST_GAME") ? getenv("MAST_GAME_PROGRAM") : NULL;
    if (!program || !*program) return nil;
    NSString *path = [NSString stringWithUTF8String:program], *small = [path lowercaseString];
    if ([small containsString:@"/steamapps/common/"]) return path;
    for (NSString *launcher in @[@"/steam/", @"/epic games/launcher/", @"/epic games/epic online services/", @"/electronic arts/ea desktop/", @"/origin/", @"/battle.net/",
                                 @"/ubisoft game launcher/", @"/rockstar games/launcher/", @"/rockstar games/social club/", @"/gog galaxy/"])
        if ([small containsString:launcher]) return nil;
    return path;
}
// What the person calls it: the name of Steam's folder for it, or of the program.
static NSString *name_of(NSString *path) {
    NSRange at = [path rangeOfString:@"/steamapps/common/" options:NSCaseInsensitiveSearch];
    if (at.length) {
        NSString *folder = [[[path substringFromIndex:NSMaxRange(at)] componentsSeparatedByString:@"/"] firstObject];
        if (folder.length) return folder;
    }
    return [[path lastPathComponent] stringByDeletingPathExtension];
}

static OSStatus pressed(EventHandlerCallRef next, EventRef event, void *data) {
    (void)next; (void)data;
    EventHotKeyID id = {0, 0};
    if (GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, NULL, sizeof id, NULL, &id) || id.signature != 'MAST') return eventNotHandledErr;
    mast_log_display("Command-Option-Q: the games are told to end");
    notify_post(word());
    return noErr;
}

static NSTextField *text(NSString *what, CGFloat size, NSFontWeight weight, CGFloat white) {
    NSTextField *t = [NSTextField labelWithString:what];
    [t setFont:[NSFont systemFontOfSize:size weight:weight]];
    [t setTextColor:[NSColor colorWithWhite:1 alpha:white]];
    [t setLineBreakMode:NSLineBreakByTruncatingTail];
    return t;
}
static NSView *key(NSString *what) {
    NSTextField *t = text(what, 12, NSFontWeightBold, 1);
    NSView *box = [[[NSView alloc] init] autorelease];
    [box setWantsLayer:YES];
    [[box layer] setCornerRadius:6];
    [[box layer] setBorderWidth:1];
    [[box layer] setBorderColor:[[NSColor colorWithWhite:1 alpha:0.35] CGColor]];
    [[box layer] setBackgroundColor:[[NSColor colorWithWhite:1 alpha:0.12] CGColor]];
    [box addSubview:t];
    [t setTranslatesAutoresizingMaskIntoConstraints:NO];
    [NSLayoutConstraint activateConstraints:@[[[t centerXAnchor] constraintEqualToAnchor:[box centerXAnchor]], [[t centerYAnchor] constraintEqualToAnchor:[box centerYAnchor]],
        [[box widthAnchor] constraintGreaterThanOrEqualToAnchor:[t widthAnchor] constant:12], [[box widthAnchor] constraintGreaterThanOrEqualToConstant:24], [[box heightAnchor] constraintEqualToConstant:22]]];
    return box;
}
// Clicks go through it, and it never takes the keys: the game doesn't notice it.
static void show_panel(NSString *name) {
    NSStackView *keys = [NSStackView stackViewWithViews:@[text(@"Press", 13, NSFontWeightRegular, 0.9), key(@"⌘"), key(@"⌥"), key(@"Q"), text(@"to quit playing anytime", 13, NSFontWeightRegular, 0.9)]];
    [keys setSpacing:7];
    NSTextField *title = text(name, 14, NSFontWeightBold, 1);
    NSStackView *all = [NSStackView stackViewWithViews:@[text(@"NOW PLAYING", 10, NSFontWeightBold, 0.65), title, keys]];
    [all setOrientation:NSUserInterfaceLayoutOrientationVertical];
    [all setAlignment:NSLayoutAttributeLeading];
    [all setSpacing:8];
    [all setEdgeInsets:NSEdgeInsetsMake(16, 22, 16, 22)];
    [all setWantsLayer:YES];
    [[all layer] setCornerRadius:16];
    [[all layer] setBorderWidth:1];
    [[all layer] setBorderColor:[[NSColor colorWithWhite:1 alpha:0.18] CGColor]];
    [[all layer] setBackgroundColor:[[NSColor colorWithWhite:0.04 alpha:0.84] CGColor]];
    [[title widthAnchor] constraintLessThanOrEqualToConstant:360].active = YES;
    [[all trailingAnchor] constraintGreaterThanOrEqualToAnchor:[keys trailingAnchor] constant:22].active = YES;
    [[all trailingAnchor] constraintGreaterThanOrEqualToAnchor:[title trailingAnchor] constant:22].active = YES;
    NSSize size = [all fittingSize];
    NSScreen *screen = [[NSApp keyWindow] screen] ?: [NSScreen mainScreen];
    NSRect on = [screen frame], place = NSMakeRect(NSMaxX(on) - size.width - 28, NSMidY(on) - size.height / 2, size.width, size.height);
    BOOL still = [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
    NSPanel *panel = [[NSPanel alloc] initWithContentRect:still ? place : NSOffsetRect(place, 40, 0) styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                                  backing:NSBackingStoreBuffered defer:NO];
    [panel setReleasedWhenClosed:NO];
    [panel setOpaque:NO];
    [panel setBackgroundColor:[NSColor clearColor]];
    [panel setHasShadow:NO];
    [panel setIgnoresMouseEvents:YES];
    [panel setHidesOnDeactivate:NO];
    [panel setLevel:NSScreenSaverWindowLevel];
    [panel setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorStationary | NSWindowCollectionBehaviorIgnoresCycle];
    [panel setContentView:all];
    [panel setAlphaValue:0];
    [panel orderFrontRegardless];
    mast_log_display("the panel with the keys to quit is shown");
    [NSAnimationContext runAnimationGroup:^(NSAnimationContext *c) { [c setDuration:0.35]; [[panel animator] setAlphaValue:1]; [[panel animator] setFrame:place display:YES]; } completionHandler:nil];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 9 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        [NSAnimationContext runAnimationGroup:^(NSAnimationContext *c) { [c setDuration:0.35]; [[panel animator] setAlphaValue:0]; } completionHandler:^{ [panel close]; [panel release]; }];
    });
}

void mast_quit_keys(int quiet) {
    static int once;
    if (once++) return;
    NSString *path = game();
    if (path) {
        int token;
        notify_register_dispatch(word(), &token, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(int t) {
            (void)t;
            mast_out_of_dock(getpid());
            kill(getpid(), SIGKILL);
        });
    }
    if (quiet || getenv("MAST_QUIT_WORD")) return;
    EventTypeSpec what = {kEventClassKeyboard, kEventHotKeyPressed};
    EventHotKeyRef keys;
    EventHotKeyID id = {'MAST', 1};
    OSStatus status = InstallEventHandler(GetApplicationEventTarget(), pressed, 1, &what, NULL, NULL);
    if (!status) status = RegisterEventHotKey(kVK_ANSI_Q, cmdKey | optionKey, id, GetApplicationEventTarget(), 0, &keys);
    mast_log_display("Command-Option-Q: %d, %s", (int)status, path ? "a game" : "no game");
    if (!path) return;
    NSString *name = [name_of(path) copy];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        // Not for one that closed its window meanwhile, as a program that only starts another does.
        if ([NSApp activationPolicy] == NSApplicationActivationPolicyRegular) show_panel(name);
        [name release];
    });
}
