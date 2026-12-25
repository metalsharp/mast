// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The file dialogs: the Mac's panels, with the program's kinds of files to choose from and its own controls below them.

#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <dlfcn.h>
#include "panel.h"

extern void mast_ui_on_main(void (^work)(void));
extern void mast_ui_start(void);
extern void mast_ui_dock(void);
extern void mast_ui_docked(void);
extern void mast_runtime_lock(void);
extern void mast_runtime_unlock(void);

static NSString *wide_text(PanelText t) { return t.text ? [NSString stringWithCharacters:(const unichar *)t.text length:t.count] : @""; }
// Windows' labels mark the letter for a key with '&', which the Mac doesn't show; two are one.
static NSString *label(PanelText t) {
    NSMutableString *to = [NSMutableString string];
    NSString *from = wide_text(t);
    for (NSUInteger i = 0; i < [from length]; i++) {
        unichar c = [from characterAtIndex:i];
        if (c == '&') { if (++i >= [from length]) break; c = [from characterAtIndex:i]; }
        [to appendFormat:@"%C", c];
    }
    return to;
}

@interface MastPanelRows : NSObject {
@public
    Panel *panel;
    NSSavePanel *shown;         // nil in a test
    NSPopUpButton *types;
    NSMutableArray *views;      // one for each control, or NSNull; a radio list's is an array of its buttons
    NSStackView *stack;
    BOOL pressed;
}
@end

@implementation MastPanelRows
- (void)dealloc { [types release]; [views release]; [stack release]; [super dealloc]; }
- (void)applyType {
    if (!panel->type_count) return;
    PanelType *t = (PanelType *)panel->types + (panel->chosen - 1);
    NSMutableArray *list = [NSMutableArray array];
    if (t->extensions) {
        for (NSString *e in [[NSString stringWithUTF8String:(const char *)t->extensions] componentsSeparatedByString:@";"]) {
            UTType *u = [e length] ? [UTType typeWithFilenameExtension:e] : nil;
            if (u) [list addObject:u];
        }
    }
    [shown setAllowedContentTypes:list];
}
- (void)typeChosen:(id)sender { (void)sender; panel->chosen = (uint64_t)[types indexOfSelectedItem] + 1; [self applyType]; }
- (void)press:(NSControl *)sender {
    panel->pressed = (uint64_t)[sender tag];
    pressed = YES;
    [shown cancel:nil];
}
- (void)radio:(id)sender { (void)sender; }      // buttons beside each other with one action are one group

- (NSView *)row:(NSString *)name with:(NSView *)view {
    if (![name length]) return view;
    NSStackView *row = [NSStackView stackViewWithViews:@[[NSTextField labelWithString:name], view]];
    [row setSpacing:8];
    return row;
}
- (NSView *)viewOf:(PanelControl *)c number:(NSInteger)number {
    PanelText *items = (PanelText *)c->items;
    switch (c->kind) {
    case CONTROL_DROPDOWN: case CONTROL_MENU: case CONTROL_COMBO: {
        BOOL menu = c->kind == CONTROL_MENU;
        NSPopUpButton *b = [[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:menu] autorelease];
        // Items by hand: addItemWithTitle takes one of the same name away.
        if (menu) [[b menu] addItemWithTitle:label(c->label) action:NULL keyEquivalent:@""];
        for (uint64_t i = 0; i < c->item_count; i++) [[b menu] addItemWithTitle:label(items[i]) action:NULL keyEquivalent:@""];
        if (!menu) [b selectItemAtIndex:c->value >= 0 && (uint64_t)c->value < c->item_count ? (NSInteger)c->value : -1];
        [views addObject:b];
        return menu ? b : [self row:label(c->label) with:b];
    }
    case CONTROL_BUTTON: {
        NSButton *b = [NSButton buttonWithTitle:label(c->label) target:self action:@selector(press:)];
        [b setTag:number];
        [views addObject:b];
        return b;
    }
    case CONTROL_RADIO: {
        NSMutableArray *list = [NSMutableArray array];
        for (uint64_t i = 0; i < c->item_count; i++) {
            NSButton *b = [NSButton radioButtonWithTitle:label(items[i]) target:self action:@selector(radio:)];
            [b setState:c->value == (int64_t)i ? NSControlStateValueOn : NSControlStateValueOff];
            [list addObject:b];
        }
        [views addObject:list];
        NSStackView *column = [NSStackView stackViewWithViews:list];
        [column setOrientation:NSUserInterfaceLayoutOrientationVertical];
        [column setAlignment:NSLayoutAttributeLeading];
        [column setSpacing:4];
        return column;
    }
    case CONTROL_CHECK: {
        NSButton *b = [NSButton checkboxWithTitle:label(c->label) target:nil action:NULL];
        [b setState:c->value ? NSControlStateValueOn : NSControlStateValueOff];
        [views addObject:b];
        return b;
    }
    case CONTROL_EDIT: {
        NSTextField *f = [NSTextField textFieldWithString:wide_text(c->text)];
        [[f widthAnchor] constraintEqualToConstant:220].active = YES;
        [views addObject:f];
        return [self row:label(c->label) with:f];
    }
    case CONTROL_SEPARATOR: {
        NSBox *b = [[[NSBox alloc] initWithFrame:NSMakeRect(0, 0, 260, 1)] autorelease];
        [b setBoxType:NSBoxSeparator];
        [[b widthAnchor] constraintGreaterThanOrEqualToConstant:260].active = YES;
        [views addObject:b];
        return b;
    }
    default: {
        NSTextField *f = [NSTextField labelWithString:label(c->label)];
        [views addObject:f];
        return f;
    }
    }
}
// What goes below the panel's files, or nil.
- (NSView *)build {
    views = [[NSMutableArray alloc] init];
    NSMutableArray *rows = [NSMutableArray array];
    // One kind of files is nothing to choose.
    if (panel->type_count > 1) {
        types = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
        PanelType *t = (PanelType *)panel->types;
        for (uint64_t i = 0; i < panel->type_count; i++) [[types menu] addItemWithTitle:wide_text(t[i].name) action:NULL keyEquivalent:@""];
        [types selectItemAtIndex:(NSInteger)panel->chosen - 1];
        [types setTarget:self];
        [types setAction:@selector(typeChosen:)];
        [rows addObject:[self row:@"File type:" with:types]];
    }
    PanelControl *c = (PanelControl *)panel->controls;
    for (uint64_t i = 0; i < panel->control_count; i++) {
        NSView *v = [self viewOf:c + i number:(NSInteger)i];
        id made = [views lastObject];
        for (id one in [made isKindOfClass:[NSArray class]] ? made : @[made]) if ([one isKindOfClass:[NSControl class]]) [one setEnabled:c[i].enabled != 0];
        if (c[i].shown) [rows addObject:v];
    }
    if (![rows count]) return nil;
    stack = [[NSStackView stackViewWithViews:rows] retain];
    [stack setOrientation:NSUserInterfaceLayoutOrientationVertical];
    [stack setAlignment:NSLayoutAttributeLeading];
    [stack setSpacing:8];
    [stack setEdgeInsets:NSEdgeInsetsMake(10, 20, 10, 20)];
    [stack setTranslatesAutoresizingMaskIntoConstraints:NO];
    NSSize size = [stack fittingSize];
    NSView *holder = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, size.width, size.height)] autorelease];
    [holder addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [[stack topAnchor] constraintEqualToAnchor:[holder topAnchor]], [[stack bottomAnchor] constraintEqualToAnchor:[holder bottomAnchor]],
        [[stack centerXAnchor] constraintEqualToAnchor:[holder centerXAnchor]],
        [[holder widthAnchor] constraintGreaterThanOrEqualToConstant:size.width] ]];
    return holder;
}
// The controls as they are now, for the program.
- (void)collect {
    PanelControl *c = (PanelControl *)panel->controls;
    for (uint64_t i = 0; i < panel->control_count; i++) {
        id v = [views objectAtIndex:i];
        switch (c[i].kind) {
        case CONTROL_DROPDOWN: case CONTROL_COMBO: c[i].value = [v indexOfSelectedItem]; break;
        case CONTROL_MENU: c[i].value = [v indexOfSelectedItem] - 1; break;     // its first item is its title
        case CONTROL_CHECK: c[i].value = [v state] == NSControlStateValueOn; break;
        case CONTROL_RADIO:
            c[i].value = -1;
            for (NSUInteger k = 0; k < [v count]; k++) if ([[v objectAtIndex:k] state] == NSControlStateValueOn) c[i].value = (int64_t)k;
            break;
        case CONTROL_EDIT: {
            NSString *t = [v stringValue];
            c[i].count = [t length] < c[i].room ? [t length] : c[i].room;
            [t getCharacters:(unichar *)c[i].room_at range:NSMakeRange(0, c[i].count)];
            break;
        }
        default: break;
        }
    }
}
// A step of a test's.
- (void)step:(NSString *)step {
    NSRange r = [step rangeOfString:@"="];
    if (r.location == NSNotFound) return;
    NSString *what = [step substringToIndex:r.location], *value = [step substringFromIndex:r.location + 1];
    if ([what isEqualToString:@"type"]) { [types selectItemAtIndex:[value integerValue] - 1]; [self typeChosen:types]; return; }
    if ([what isEqualToString:@"press"]) { [[views objectAtIndex:(NSUInteger)[value integerValue]] performClick:nil]; return; }
    id v = [views objectAtIndex:(NSUInteger)[what integerValue]];
    if ([v isKindOfClass:[NSArray class]]) [[v objectAtIndex:(NSUInteger)[value integerValue]] performClick:nil];
    else if ([v isKindOfClass:[NSPopUpButton class]]) [v selectItemAtIndex:[value integerValue]];
    else if ([v isKindOfClass:[NSButton class]]) [v setState:[value integerValue] ? NSControlStateValueOn : NSControlStateValueOff];
    else [v setStringValue:value];
}
@end

// The paths to the program: C strings, then an empty one.
static void give(Panel *pn, NSArray *paths) {
    uint64_t at = 0;
    char *to = (char *)pn->to;
    for (NSString *path in paths) {
        const char *p = [path fileSystemRepresentation];
        size_t n = strlen(p);
        if (at + n + 2 > pn->room) break;
        memcpy(to + at, p, n + 1);
        at += n + 1;
    }
    to[at] = 0;
    if (at > 0) pn->answer = 1;
}

uint64_t mast_panel_show(Panel *pn) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    pn->answer = 0;
    mast_ui_on_main(^{
        NSSavePanel *panel;
        if (pn->kind == 1) panel = [NSSavePanel savePanel];
        else {
            NSOpenPanel *o = [NSOpenPanel openPanel];
            [o setCanChooseFiles:pn->kind == 0];
            [o setCanChooseDirectories:pn->kind == 2];
            [o setAllowsMultipleSelection:pn->many != 0];
            panel = o;
        }
        if (pn->title.count) [panel setMessage:wide_text(pn->title)];
        if (pn->accept.count) [panel setPrompt:label(pn->accept)];
        if (pn->name_label.count) [panel setNameFieldLabel:label(pn->name_label)];
        if (pn->folder) [panel setDirectoryURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:(const char *)pn->folder] isDirectory:YES]];
        if (pn->name && pn->kind == 1) [panel setNameFieldStringValue:[NSString stringWithUTF8String:(const char *)pn->name]];
        [panel setCanCreateDirectories:YES];
        // A name with another extension is the user's own choice, as on Windows.
        if (pn->kind == 1) [panel setAllowsOtherFileTypes:YES];
        MastPanelRows *rows = [[MastPanelRows alloc] init];
        rows->panel = pn;
        rows->shown = panel;
        NSView *more = [rows build];
        if (more) {
            [panel setAccessoryView:more];
            if (pn->kind != 1) [(NSOpenPanel *)panel setAccessoryViewDisclosed:YES];
        }
        if (pn->kind != 2) [rows applyType];
        mast_ui_dock();
        NSModalResponse r = [panel runModal];
        mast_ui_docked();
        [rows collect];
        if (rows->pressed) pn->answer = 2;
        else if (r == NSModalResponseOK) {
            NSMutableArray *paths = [NSMutableArray array];
            for (NSURL *u in pn->kind == 1 ? @[[panel URL]] : [(NSOpenPanel *)panel URLs]) [paths addObject:[u path]];
            give(pn, paths);
        }
        [panel setAccessoryView:nil];
        [rows release];
        dispatch_semaphore_signal(done);
    });
    mast_runtime_unlock();
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    mast_runtime_lock();
    dispatch_release(done);
    return pn->answer;
}

// The view as the window server draws it, in a window beyond the screens' edge: the Mac's controls draw little by themselves.
static void picture(NSView *view, NSString *path) {
    CGImageRef (*create)(CGRect, uint32_t, uint32_t, uint32_t) = dlsym(RTLD_DEFAULT, "CGWindowListCreateImage");
    NSWindow *w = [[NSWindow alloc] initWithContentRect:[view frame] styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    [w setReleasedWhenClosed:NO];
    [w setContentView:view];
    [w setFrameOrigin:NSMakePoint(-20000, -20000)];
    [w orderBack:nil];
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.4]];
    // kCGWindowListOptionIncludingWindow and kCGWindowImageBoundsIgnoreFraming.
    CGImageRef image = create ? create(CGRectNull, 1u << 3, (uint32_t)[w windowNumber], 1) : NULL;
    if (image) {
        NSBitmapImageRep *b = [[NSBitmapImageRep alloc] initWithCGImage:image];
        [[b representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
        [b release];
        CGImageRelease(image);
    }
    [w close];
    [w release];
}
int mast_panel_scripted(Panel *pn) {
    const char *scripted = getenv("MAST_PANEL_ANSWER"), *log = getenv("MAST_PANEL_LOG"), *pictures = getenv("MAST_PANEL_PICTURES");
    static int asked;
    if (!scripted) return 0;
    int number = asked++;
    @autoreleasepool {
        NSArray *answers = [[NSString stringWithUTF8String:scripted] componentsSeparatedByString:@"|"];
        NSString *answer = number < (int)[answers count] ? [answers objectAtIndex:(NSUInteger)number] : @"";
        NSMutableArray *steps = [NSMutableArray array];
        while ([answer hasPrefix:@"["]) {
            NSRange end = [answer rangeOfString:@"]"];
            if (end.location == NSNotFound) break;
            [steps addObject:[answer substringWithRange:NSMakeRange(1, end.location - 1)]];
            answer = [answer substringFromIndex:end.location + 1];
        }
        PanelType *t = pn->type_count ? (PanelType *)pn->types + (pn->chosen - 1) : NULL;
        FILE *f = log && *log ? fopen(log, "a") : NULL;
        if (f) {
            fprintf(f, "kind=%llu many=%llu title=%s folder=%s name=%s types=%s\n", (unsigned long long)pn->kind, (unsigned long long)pn->many,
                    [wide_text(pn->title) UTF8String], pn->folder ? (const char *)pn->folder : "", pn->name ? (const char *)pn->name : "",
                    t && t->extensions ? (const char *)t->extensions : "*");
            fclose(f);
        }
        pn->answer = 0;
        __block BOOL pressed = NO;
        if ([steps count] || pn->control_count || (pictures && *pictures)) {
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            mast_ui_start();
            mast_ui_on_main(^{
                MastPanelRows *rows = [[MastPanelRows alloc] init];
                rows->panel = pn;
                NSView *more = [rows build];
                for (NSString *s in steps) [rows step:s];
                [rows collect];
                pressed = rows->pressed;
                if (more && pictures && *pictures) picture(more, [NSString stringWithFormat:@"%s/panel-%d.png", pictures, number]);
                [rows release];
                dispatch_semaphore_signal(done);
            });
            mast_runtime_unlock();
            dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
            mast_runtime_lock();
            dispatch_release(done);
        }
        if (pressed) pn->answer = 2;
        else if ([answer length]) give(pn, [answer componentsSeparatedByString:@";"]);
    }
    return 1;
}
