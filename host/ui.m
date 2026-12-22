// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/ui.m: the Mac side of user32 and gdi32. The runtime keeps every window's state; this file only shows it.
//
// - mast_ui(what, ...) is AppKit's: one NSWindow for each top-level window, whose content view shows a surface of
//   32-bit pixels that the runtime draws into. AppKit runs on the process's main thread, which mast_ui_main gives
//   it; calls from guest threads go to that thread with dispatch_async and never wait for it, so the runtime's lock
//   is never held while waiting for AppKit. Events of AppKit go the other way: the main thread takes the runtime's
//   lock and gives each to mast_ui_event, which queues it for the window's thread.
// - mast_gdi(what, ...) draws: fills and blits with any raster operation, lines, shapes and text, into a target of
//   32-bit pixels with clip rectangles. Shapes and text use Core Graphics and Core Text; the rest is plain loops.
//
// Built without ARC: retains and releases are written out.

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreText/CoreText.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>

extern void mast_runtime_lock(void);
extern void mast_runtime_unlock(void);
// In the runtime: an event of AppKit's for a window, see `runtime/src/window.rt`.
extern uint64_t mast_ui_event(uint64_t record, uint64_t kind, uint64_t id, uint64_t a, uint64_t b, uint64_t c, uint64_t d);

// What mast_ui does, by its first argument. `runtime/src/window.rt` has the same numbers.
enum {
    UI_START = 1, UI_WINDOW_NEW, UI_WINDOW_SHOW, UI_WINDOW_FRAME, UI_WINDOW_TITLE, UI_WINDOW_DESTROY, UI_UNUSED,
    UI_PRESENT, UI_CURSOR, UI_SCREEN, UI_ACTIVATE, UI_ALERT, UI_PANEL, UI_CLIP_GET, UI_CLIP_SET, UI_CLIP_COUNT,
    UI_BEEP, UI_SNAPSHOT, UI_WINDOW_ORDER, UI_TICK, UI_CURSOR_IMAGE, UI_ATTENTION, UI_COLOR, UI_FONT, UI_OPEN, UI_TRASH, UI_IDENTITY, UI_BUNDLES, UI_ALPHA,
    UI_DRAG_EFFECT, UI_DRAG_START
};
// The events that go to mast_ui_event.
enum {
    EV_MOUSE = 1, EV_KEY, EV_WHEEL, EV_RESIZE, EV_MOVE, EV_CLOSE, EV_ACTIVATE, EV_QUIT, EV_EXPOSE, EV_MINIMIZE, EV_DROP, EV_DRAG
};
// Window flags of UI_WINDOW_NEW.
enum { W_TITLED = 1, W_RESIZABLE = 2, W_CLOSABLE = 4, W_MINIMIZABLE = 8, W_TOOL = 16, W_TOPMOST = 32, W_POPUP = 64 };

#define SLOTS 4096
typedef struct {
    NSWindow *window;
    NSView *view;
    uint64_t id;
    int used;
    // OLE drag and drop: what the program's drop target last said of a drag over the window, DROPEFFECT's bits,
    // and the last mouse button's event in it, which a drag that the program starts begins from.
    int drag_effect;
    NSEvent *last_press;
    // The W_ flags it was made with.
    uint64_t flags;
} Slot;
static Slot slots[SLOTS];

// MAST_WINDOWS_EMBED. The program's side: MAST_EMBED names a socket to the caller of mast_launch. The program's main
// window, the first titled one it shows that is no tool window or popup, is never on the screen: its pictures go to
// the caller, as Frame records with the pixels after them, and its input comes back as Input records, which are
// the events that MastView would give. A resize from the caller sizes the window, which tells the program.
// The caller's side is mast_embed_start: a view of Mast's that fills the caller's view, shows the pictures and
// sends what happens to it.
typedef struct { uint32_t kind, width, height, stride; } Frame;  // kind: 1 a picture, 2 hidden, 3 shown, 4 gone
typedef struct { uint64_t kind, a, b, c, d; } Input;              // kind: EV_MOUSE, EV_KEY, EV_WHEEL, EV_RESIZE, EV_ACTIVATE, EV_CLOSE
static int embed_fd = -1, embedded_slot = -1;
// The caller's view's size and whether it has the key, kept for the window that becomes the embedded one.
static uint64_t embed_width, embed_height, embed_active;
static pthread_mutex_t embed_lock = PTHREAD_MUTEX_INITIALIZER;
static int write_all(int fd, const void *at, size_t n) {
    const uint8_t *p = at;
    while (n) {
        ssize_t k = write(fd, p, n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return 0;
        p += k; n -= (size_t)k;
    }
    return 1;
}
static int read_all(int fd, void *at, size_t n) {
    uint8_t *p = at;
    while (n) {
        ssize_t k = read(fd, p, n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return 0;
        p += k; n -= (size_t)k;
    }
    return 1;
}
static void embed_send(uint32_t kind, const uint8_t *pixels, size_t w, size_t h, size_t stride) {
    if (embed_fd < 0) return;
    Frame f = { kind, (uint32_t)w, (uint32_t)h, (uint32_t)stride };
    pthread_mutex_lock(&embed_lock);
    if (!write_all(embed_fd, &f, sizeof f) || (kind == 1 && !write_all(embed_fd, pixels, stride * h))) { close(embed_fd); embed_fd = -1; }
    pthread_mutex_unlock(&embed_lock);
}
static uint64_t ui_record;
static atomic_int started;
static dispatch_semaphore_t go;
static pthread_mutex_t slots_lock = PTHREAD_MUTEX_INITIALIZER;

// Work for AppKit's thread. A block of the run loop's, not of the main queue, so that it runs in modal loops too.
/// The pasteboard: the general one, or with MAST_PASTEBOARD set, one of that name, so that tests leave the user's alone.
static NSPasteboard *board(void) {
    static NSPasteboard *b;
    if (!b) {
        const char *name = getenv("MAST_PASTEBOARD");
        b = [(name && *name ? [NSPasteboard pasteboardWithName:[NSString stringWithUTF8String:name]] : [NSPasteboard generalPasteboard]) retain];
    }
    return b;
}
static void on_main(void (^work)(void)) {
    CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, work);
    CFRunLoopWakeUp(CFRunLoopGetMain());
}
static double screen_height = 900, screen_width = 1440, title_height = 28;
static double work_top = 25, work_bottom = 0;

static void to_runtime(uint64_t kind, uint64_t id, uint64_t a, uint64_t b, uint64_t c, uint64_t d) {
    if (!ui_record) return;
    mast_runtime_lock();
    mast_ui_event(ui_record, kind, id, a, b, c, d);
    mast_runtime_unlock();
}

// The Mac's key codes, those of a US keyboard's places, to Windows' virtual keys and scan codes.
static const uint16_t key_vk[128] = {
    'A','S','D','F','H','G','Z','X','C','V',0xE2,'B','Q','W','E','R','Y','T','1','2','3','4','6','5',0xBB,'9','7',
    0xBD,'8','0',0xDD,'O','U',0xDB,'I','P',0x0D,'L','J',0xDE,'K',0xBA,0xDC,0xBC,0xBF,'N','M',0xBE,0x09,0x20,0xC0,
    0x08,0,0x1B,0x5C,0x5B,0x10,0x14,0x12,0x11,0xA1,0xA5,0xA3,0,0x6E,0,0x6A,0,0x6B,0,0x90,0,0,0,0x6F,0x0D,0,0x6D,0,
    0,0xBB,0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x67,0,0x68,0x69,0,0,0,0x74,0x75,0x76,0x72,0x77,0x78,0,0x7A,0,0x7C,0,
    0x7D,0,0x79,0,0x7B,0,0x7E,0x2D,0x24,0x21,0x2E,0x73,0x23,0x71,0x22,0x70,0x25,0x27,0x28,0x26,0
};
static const uint16_t key_scan[128] = {
    0x1E,0x1F,0x20,0x21,0x23,0x22,0x2C,0x2D,0x2E,0x2F,0x56,0x30,0x10,0x11,0x12,0x13,0x15,0x14,0x02,0x03,0x04,0x05,
    0x07,0x06,0x0D,0x0A,0x08,0x0C,0x09,0x0B,0x1B,0x18,0x16,0x1A,0x17,0x19,0x1C,0x26,0x24,0x28,0x25,0x27,0x2B,0x33,
    0x35,0x31,0x32,0x34,0x0F,0x39,0x29,0x0E,0,0x01,0x15C,0x15B,0x2A,0x3A,0x38,0x1D,0x36,0x138,0x11D,0,0x53,0,0x37,0,
    0x4E,0,0x45,0,0,0,0x135,0x11C,0,0x4A,0,0,0x0D,0x52,0x4F,0x50,0x51,0x4B,0x4C,0x4D,0x47,0,0x48,0x49,0,0,0,0x3F,
    0x40,0x41,0x3D,0x42,0x43,0,0x57,0,0x64,0,0x65,0,0x44,0,0x58,0,0x66,0x152,0x147,0x149,0x153,0x3E,0x14F,0x3C,
    0x151,0x3B,0x14B,0x14D,0x150,0x148,0
};

// Modifier bits that events carry: shift 1, control 2, alt 4, command 8, caps lock 16; then the mouse's buttons
// at 32, 64 and 128 (left, right, middle).
static uint64_t modifiers(NSEventModifierFlags f) {
    uint64_t m = 0;
    if (f & NSEventModifierFlagShift) m |= 1;
    if (f & NSEventModifierFlagControl) m |= 2;
    if (f & NSEventModifierFlagOption) m |= 4;
    if (f & NSEventModifierFlagCommand) m |= 8;
    if (f & NSEventModifierFlagCapsLock) m |= 16;
    NSUInteger b = [NSEvent pressedMouseButtons];
    if (b & 1) m |= 32;
    if (b & 2) m |= 64;
    if (b & 4) m |= 128;
    return m;
}

// What a drag carries, for the runtime: its files' paths, UTF-8, each ended by a zero and the list by another, then
// its text, UTF-8, ended by a zero; in memory that the runtime frees.
static char *drag_payload(NSPasteboard *pb) {
    NSArray *urls = [pb readObjectsForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
    NSString *text = [pb stringForType:NSPasteboardTypeString];
    const char *t = text ? [text UTF8String] : "";
    size_t total = 1 + strlen(t) + 1;
    for (NSURL *u in urls) total += strlen([[u path] fileSystemRepresentation]) + 1;
    char *list = malloc(total), *p = list;
    for (NSURL *u in urls) {
        const char *one = [[u path] fileSystemRepresentation];
        size_t n = strlen(one) + 1;
        memcpy(p, one, n);
        p += n;
    }
    *p++ = 0;
    memcpy(p, t, strlen(t) + 1);
    return list;
}
static NSDragOperation operation_of(int effect) {
    // DROPEFFECT_COPY 1, MOVE 2, LINK 4.
    if (effect & 2) return NSDragOperationMove;
    if (effect & 1) return NSDragOperationCopy;
    if (effect & 4) return NSDragOperationLink;
    return NSDragOperationNone;
}
static void remember_press(int slot, NSEvent *e) {
    if (slots[slot].last_press == e) return;
    [slots[slot].last_press release];
    slots[slot].last_press = [e retain];
}

// A drag that a program starts with DoDragDrop: what it allows, and the window it began in, which hears how it ended
// as EV_DRAG of phase 4 with b: the effect.
@interface MastDragSource : NSObject <NSDraggingSource> { @public int slot; uint64_t allowed; } @end
@implementation MastDragSource
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    NSDragOperation ops = 0;
    if (allowed & 1) ops |= NSDragOperationCopy;
    if (allowed & 4) ops |= NSDragOperationLink;
    // Moving is for the program's own windows: another app would take a file away from where the program has it.
    if ((allowed & 2) && context == NSDraggingContextWithinApplication) ops |= NSDragOperationMove;
    return ops;
}
- (void)draggingSession:(NSDraggingSession *)session endedAtPoint:(NSPoint)p operation:(NSDragOperation)op {
    uint64_t effect = (op & NSDragOperationMove) ? 2 : (op & NSDragOperationCopy) ? 1 : (op & NSDragOperationLink) ? 4 : 0;
    to_runtime(EV_DRAG, slots[slot].id, 0, effect, 0, 4);
    [self release];
}
@end

// EV_KEY's a to d for a key event, see MastView.
static void key_arguments(NSEvent *e, BOOL down, uint64_t *out_a, uint64_t *out_b, uint64_t *out_c, uint64_t *out_d) {
    unsigned code = [e keyCode];
    uint64_t vk = code < 128 ? key_vk[code] : 0, scan = code < 128 ? key_scan[code] : 0;
    uint64_t m = modifiers([e modifierFlags]);
    uint64_t ch = 0;
    if (down && [e type] == NSEventTypeKeyDown) {
        NSString *s = [e characters];
        if ([s length] > 0) ch = [s characterAtIndex:0];
        // Function keys and arrows come as private-use characters: none.
        if (ch >= 0xF700 && ch <= 0xF8FF) ch = 0;
    }
    // Command with C, V, X, Z, A or S is Control's, as Windows programs know them.
    if (m & 8) {
        if (vk == 'C' || vk == 'V' || vk == 'X' || vk == 'Z' || vk == 'A' || vk == 'S' || vk == 'Y') {
            m = (m & ~8ull) | 2;
            ch = vk - 'A' + 1;
        }
    }
    // a: virtual key and scan code, b: 1 for down, 0 for up, 2 for a repeat; c: the character; d: modifiers.
    *out_a = vk | (scan << 16); *out_b = down ? ([e isARepeat] ? 2 : 1) : 0; *out_c = ch; *out_d = m;
}
// A run with MAST_INPUT_SCRIPT is the script's alone: the real keyboard and mouse don't reach the program, its windows
// don't take the Mac's focus from whoever is at it, and which of them is active is kept here, as AppKit would: the
// one shown or activated last, and the next one when that goes.
static int scripted;
static int script_key_slot = -1;
static uint64_t script_ignored;
static void script_make_key(int i) {
    if (i == script_key_slot) return;
    int old = script_key_slot;
    script_key_slot = i;
    if (old >= 0 && slots[old].used) to_runtime(EV_ACTIVATE, slots[old].id, 0, 0, 0, 0);
    if (i >= 0 && slots[i].used) to_runtime(EV_ACTIVATE, slots[i].id, 1, 0, 0, 0);
}
// The active window has gone from the screen: the frontmost one left that can have the keys.
static void script_key_gone(int i) {
    if (!scripted || i != script_key_slot) return;
    int next = -1;
    for (NSWindow *w in [NSApp orderedWindows]) {
        if (![w isVisible] || ![w canBecomeKeyWindow]) continue;
        for (int k = 0; k < SLOTS && next < 0; k++) if (k != i && slots[k].used && slots[k].window == w) next = k;
        if (next >= 0) break;
    }
    script_make_key(next);
}
// Shows a window in front, with the keys.
static void take_key(int i) {
    NSWindow *w = slots[i].window;
    if (scripted) { [w orderFront:nil]; if ([w canBecomeKeyWindow]) script_make_key(i); return; }
    [w makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}
// Whether an event of the real keyboard or mouse is to be ignored; presses are counted, for the script's log.
static BOOL not_the_script(BOOL press) { if (scripted && press) script_ignored++; return scripted != 0; }
@interface MastView : NSView { @public int slot; NSEventModifierFlags last; } @end
@implementation MastView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (BOOL)wantsUpdateLayer { return YES; }
- (void)updateLayer { to_runtime(EV_EXPOSE, slots[slot].id, 0, 0, 0, 0); }
- (void)mouse:(NSEvent *)e kind:(uint64_t)kind {
    if (not_the_script(kind >= 1 && kind <= 3)) return;
    NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
    int64_t x = (int64_t)floor(p.x), y = (int64_t)floor(p.y);
    // a: what happened (0 move, 1 to 3 a button down, 4 to 6 up, 7 to 9 a double click), b: x, c: y, d: modifiers.
    uint64_t what = kind;
    if (kind >= 1 && kind <= 3 && [e clickCount] == 2) what = kind + 6;
    to_runtime(EV_MOUSE, slots[slot].id, what, (uint64_t)x, (uint64_t)y, modifiers([e modifierFlags]));
}
// A drag over a window, as OLE's drop targets see it: EV_DRAG with a: what it carries (see drag_payload) when it
// enters or drops, b and c: the point, as a mouse's, and d: the phase (0 enters, 1 moves, 2 leaves, 3 drops) in its
// low byte, the modifiers above it, the operations the source allows as DROPEFFECT's bits from bit 16, and bit 24
// when the drag comes from outside this process. The answer is the effect the program last gave.
- (void)drag:(id<NSDraggingInfo>)info phase:(uint64_t)phase {
    NSPoint at = [self convertPoint:[info draggingLocation] fromView:nil];
    NSDragOperation ops = [info draggingSourceOperationMask];
    uint64_t allowed = ((ops & NSDragOperationCopy) ? 1 : 0) | ((ops & (NSDragOperationMove | NSDragOperationGeneric)) ? 2 : 0) | ((ops & NSDragOperationLink) ? 4 : 0);
    uint64_t outside = [[info draggingSource] isKindOfClass:[MastDragSource class]] ? 0 : 1;
    uint64_t payload = (phase == 0 || phase == 3) ? (uint64_t)drag_payload([info draggingPasteboard]) : 0;
    uint64_t d = phase | ((uint64_t)modifiers([NSEvent modifierFlags]) << 8) | (allowed << 16) | (outside << 24);
    to_runtime(EV_DRAG, slots[slot].id, payload, (uint64_t)(int64_t)floor(at.x), (uint64_t)(int64_t)floor(at.y), d);
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)info {
    // Until the program answers, as a window that takes files would.
    slots[slot].drag_effect = 1;
    [self drag:info phase:0];
    return operation_of(slots[slot].drag_effect);
}
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)info { [self drag:info phase:1]; return operation_of(slots[slot].drag_effect); }
- (void)draggingExited:(id<NSDraggingInfo>)info { [self drag:info phase:2]; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)info { [self drag:info phase:3]; return slots[slot].drag_effect != 0; }
- (void)mouseMoved:(NSEvent *)e { [self mouse:e kind:0]; }
- (void)mouseDragged:(NSEvent *)e { remember_press(slot, e); [self mouse:e kind:0]; }
- (void)rightMouseDragged:(NSEvent *)e { [self mouse:e kind:0]; }
- (void)otherMouseDragged:(NSEvent *)e { [self mouse:e kind:0]; }
- (void)mouseDown:(NSEvent *)e { remember_press(slot, e); [self mouse:e kind:1]; }
- (void)rightMouseDown:(NSEvent *)e { [self mouse:e kind:2]; }
- (void)otherMouseDown:(NSEvent *)e { [self mouse:e kind:3]; }
- (void)mouseUp:(NSEvent *)e { [self mouse:e kind:4]; }
- (void)rightMouseUp:(NSEvent *)e { [self mouse:e kind:5]; }
- (void)otherMouseUp:(NSEvent *)e { [self mouse:e kind:6]; }
- (void)scrollWheel:(NSEvent *)e {
    if (not_the_script(NO)) return;
    NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
    // Windows' units: 120 a notch. Precise deltas are points.
    double dy = [e scrollingDeltaY], dx = [e scrollingDeltaX];
    if ([e hasPreciseScrollingDeltas]) { dy *= 4; dx *= 4; } else { dy *= 120; dx *= 120; }
    uint64_t xy = ((uint64_t)(uint32_t)(int32_t)floor(p.x)) | ((uint64_t)(uint32_t)(int32_t)floor(p.y) << 32);
    uint64_t d = ((uint64_t)(uint32_t)(int32_t)lround(dy)) | ((uint64_t)(uint32_t)(int32_t)lround(dx) << 32);
    to_runtime(EV_WHEEL, slots[slot].id, xy, d, modifiers([e modifierFlags]), 0);
}
- (void)key:(NSEvent *)e down:(BOOL)down {
    if (not_the_script(down)) return;
    uint64_t a, b, c, d;
    key_arguments(e, down, &a, &b, &c, &d);
    to_runtime(EV_KEY, slots[slot].id, a, b, c, d);
}
- (void)keyDown:(NSEvent *)e { [self key:e down:YES]; }
- (void)keyUp:(NSEvent *)e { [self key:e down:NO]; }
- (void)flagsChanged:(NSEvent *)e {
    NSEventModifierFlags f = [e modifierFlags], changed = f ^ last;
    last = f;
    if (not_the_script(NO)) return;
    struct { NSEventModifierFlags flag; uint64_t vk, scan; } keys[] = {
        { NSEventModifierFlagShift, 0x10, 0x2A }, { NSEventModifierFlagControl, 0x11, 0x1D },
        { NSEventModifierFlagOption, 0x12, 0x38 }, { NSEventModifierFlagCapsLock, 0x14, 0x3A },
    };
    for (int i = 0; i < 4; i++)
        if (changed & keys[i].flag)
            to_runtime(EV_KEY, slots[slot].id, keys[i].vk | (keys[i].scan << 16), (f & keys[i].flag) ? 1 : 0, 0, modifiers(f));
}
- (BOOL)performKeyEquivalent:(NSEvent *)e {
    // Command's own keys go to the Mac's menus; those that are Control's to the program.
    NSString *c = [[e charactersIgnoringModifiers] lowercaseString];
    if (([e modifierFlags] & NSEventModifierFlagCommand) && [c length] == 1 && strchr("cvxzasy", [c characterAtIndex:0])) {
        [self keyDown:e];
        return YES;
    }
    return NO;
}
@end

@interface MastDelegate : NSObject <NSWindowDelegate, NSApplicationDelegate> @end
// The program's icon, as the Dock and the app switcher show it. See UI_IDENTITY.
static NSImage *shown_icon;
static void show_icon(void) {
    if (!shown_icon) return;
    [NSApp setApplicationIconImage:shown_icon];
    [[NSApp dockTile] display];
}
@implementation MastDelegate
- (void)applicationDidBecomeActive:(NSNotification *)n { show_icon(); }
- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)app { return YES; }
static int slot_of(NSWindow *w) { for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].window == w) return i; return -1; }
- (BOOL)windowShouldClose:(NSWindow *)w { if (not_the_script(YES)) return NO; int i = slot_of(w); if (i >= 0) to_runtime(EV_CLOSE, slots[i].id, 0, 0, 0, 0); return NO; }
- (void)windowDidResize:(NSNotification *)n {
    NSWindow *w = [n object]; int i = slot_of(w); if (i < 0) return;
    NSRect r = [[w contentView] frame];
    to_runtime(EV_RESIZE, slots[i].id, (uint64_t)r.size.width, (uint64_t)r.size.height, 0, 0);
}
- (void)windowDidMove:(NSNotification *)n {
    NSWindow *w = [n object]; int i = slot_of(w); if (i < 0) return;
    NSRect r = [w contentRectForFrameRect:[w frame]];
    int64_t x = (int64_t)r.origin.x, y = (int64_t)(screen_height - (r.origin.y + r.size.height));
    to_runtime(EV_MOVE, slots[i].id, (uint64_t)x, (uint64_t)y, 0, 0);
}
- (void)windowDidBecomeKey:(NSNotification *)n { if (scripted) return; int i = slot_of([n object]); if (i >= 0) to_runtime(EV_ACTIVATE, slots[i].id, 1, 0, 0, 0); }
- (void)windowDidResignKey:(NSNotification *)n { if (scripted) return; int i = slot_of([n object]); if (i >= 0) to_runtime(EV_ACTIVATE, slots[i].id, 0, 0, 0, 0); }
- (void)windowDidMiniaturize:(NSNotification *)n { int i = slot_of([n object]); if (i >= 0) to_runtime(EV_MINIMIZE, slots[i].id, 1, 0, 0, 0); }
- (void)windowDidDeminiaturize:(NSNotification *)n { int i = slot_of([n object]); if (i >= 0) to_runtime(EV_MINIMIZE, slots[i].id, 0, 0, 0, 0); }
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a { to_runtime(EV_QUIT, 0, 0, 0, 0, 0); return NSTerminateCancel; }
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return NO; }
@end
static MastDelegate *delegate;

// The menus the Mac's menu bar always has: the program's, Edit and Window.
static void menus(void) {
    NSMenu *bar = [[NSMenu alloc] init];
    NSString *name = [[NSProcessInfo processInfo] processName];
    NSMenuItem *app = [[NSMenuItem alloc] init];
    NSMenu *m = [[NSMenu alloc] initWithTitle:name];
    [m addItemWithTitle:[@"Hide " stringByAppendingString:name] action:@selector(hide:) keyEquivalent:@"h"];
    [m addItem:[NSMenuItem separatorItem]];
    [m addItemWithTitle:[@"Quit " stringByAppendingString:name] action:@selector(terminate:) keyEquivalent:@"q"];
    [app setSubmenu:m];
    [bar addItem:app];
    NSMenuItem *window = [[NSMenuItem alloc] init];
    NSMenu *wm = [[NSMenu alloc] initWithTitle:@"Window"];
    [wm addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [wm addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];
    [window setSubmenu:wm];
    [bar addItem:window];
    [NSApp setMainMenu:bar];
    [NSApp setWindowsMenu:wm];
    [m release]; [app release]; [wm release]; [window release]; [bar release];
}

static void start(void) {
    if (!go || atomic_exchange(&started, 1)) return;
    dispatch_semaphore_signal(go);
}

// The process's main thread: it waits until the program first wants AppKit, then runs it for good.
// mast_ui_prepare comes first, before the guest's first thread starts: without it, as in another program that
// uses Mast.framework, there is no AppKit of Mast's and windows stay unseen.
void mast_ui_prepare(void) { go = dispatch_semaphore_create(0); }
// MAST_INPUT_SCRIPT, for tests of whole programs: a file of steps that type into the program's front window as a
// person would, one a line:
//   wait MS            waits
//   window TITLE       waits up to 20 s for a window whose title has TITLE (any, without one), brings it to the front
//                      and makes it the one keys and clicks go to
//   type TEXT          types the text, US keyboard keys, with shift where it needs it; \n is Return, \t is Tab
//   key NAME           a key with modifiers, as ctrl+s, alt+f4, shift+tab, enter, escape, tab, f1 to f12,
//                      up, down, left, right, home, end, delete, backspace, or a letter or digit
//   away, back         the person goes to another program, and comes back to the window
//   snap PATH          the window's picture as a PNG
//   click X Y          a left click at a point of the window's content, in points from its top left; dclick X Y
//                      a double click there, rclick X Y a right one
//   log TEXT           a line in MAST_INPUT_LOG, with the front window's title
// MAST_INPUT_SCRIPT may name several files with '|' between them, for a program and the programs it starts, which
// have its environment: a file whose first step is `program NAME` is for the process whose name (its FileDescription,
// else its file's name, as the Dock shows it) has NAME, and a file without one is for every process. Each process
// runs the first file that is for it.
// Each step waits 60 ms after it, for the program to take it. A step that fails ends the script with a line. The real
// keyboard and mouse are ignored meanwhile, see `scripted`; a line `ignored N` has how many presses there were.
static int script_slot = -1;
static FILE *script_log;
static int find_window(const char *title) {
    __block int found = -1;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{
        for (int i = 0; i < SLOTS && found < 0; i++) {
            if (!slots[i].used || !slots[i].window || ![slots[i].window isVisible]) continue;
            NSString *t = [slots[i].window title];
            if (!*title || (t && [t rangeOfString:[NSString stringWithUTF8String:title]].location != NSNotFound)) found = i;
        }
        dispatch_semaphore_signal(done);
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    return found;
}
static void script_key(uint64_t vk, uint64_t scan, int down, uint64_t ch, uint64_t m) {
    if (script_slot < 0 || !slots[script_slot].used) return;
    uint64_t id = slots[script_slot].id;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{ to_runtime(EV_KEY, id, vk | (scan << 16), down ? 1 : 0, ch, m); dispatch_semaphore_signal(done); });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    usleep(15000);
}
/// A key with its modifiers down around it: m's bits are the host's, 1 shift, 2 control, 4 option.
static void script_press(uint64_t vk, uint64_t scan, uint64_t ch, uint64_t m) {
    if (m & 1) script_key(0x10, 0x2A, 1, 0, 1);
    if (m & 2) script_key(0x11, 0x1D, 1, 0, m & 3);
    if (m & 4) script_key(0x12, 0x38, 1, 0, m & 7);
    script_key(vk, scan, 1, ch, m);
    script_key(vk, scan, 0, 0, m);
    if (m & 4) script_key(0x12, 0x38, 0, 0, m & 3);
    if (m & 2) script_key(0x11, 0x1D, 0, 0, m & 1);
    if (m & 1) script_key(0x10, 0x2A, 0, 0, 0);
}
// The US keyboard's characters: the key, its scan code, and whether shift makes it.
static int char_key(unsigned c, uint64_t *vk, uint64_t *scan, int *shift) {
    static const char row[] = "qwertyuiopasdfghjklzxcvbnm";
    static const uint8_t row_scan[] = { 16,17,18,19,20,21,22,23,24,25,30,31,32,33,34,35,36,37,38,44,45,46,47,48,49,50 };
    static const char digits[] = "1234567890", shifted_digits[] = "!@#$%^&*()";
    static const struct { char plain, shifted; uint8_t vk, scan; } punct[] = {
        { '-', '_', 0xBD, 12 }, { '=', '+', 0xBB, 13 }, { '[', '{', 0xDB, 26 }, { ']', '}', 0xDD, 27 }, { '\\', '|', 0xDC, 43 },
        { ';', ':', 0xBA, 39 }, { '\'', '"', 0xDE, 40 }, { '`', '~', 0xC0, 41 }, { ',', '<', 0xBC, 51 }, { '.', '>', 0xBE, 52 },
        { '/', '?', 0xBF, 53 },
    };
    *shift = 0;
    if (c == ' ') { *vk = 0x20; *scan = 57; return 1; }
    if (c == '\n') { *vk = 0x0D; *scan = 28; return 1; }
    if (c == '\t') { *vk = 0x09; *scan = 15; return 1; }
    for (int i = 0; row[i]; i++) {
        if (c == (unsigned)row[i] || c == (unsigned)row[i] - 32) { *vk = row[i] - 32; *scan = row_scan[i]; *shift = c < 'a'; return 1; }
    }
    for (int i = 0; digits[i]; i++) {
        if (c == (unsigned)digits[i] || c == (unsigned)shifted_digits[i]) { *vk = digits[i]; *scan = i + 2; *shift = c == (unsigned)shifted_digits[i]; return 1; }
    }
    for (size_t i = 0; i < sizeof punct / sizeof punct[0]; i++) {
        if (c == (unsigned)punct[i].plain || c == (unsigned)punct[i].shifted) { *vk = punct[i].vk; *scan = punct[i].scan; *shift = c == (unsigned)punct[i].shifted; return 1; }
    }
    return 0;
}
static int script_named_key(const char *name) {
    uint64_t m = 0;
    for (;;) {
        if (!strncmp(name, "ctrl+", 5)) { m |= 2; name += 5; }
        else if (!strncmp(name, "shift+", 6)) { m |= 1; name += 6; }
        else if (!strncmp(name, "alt+", 4)) { m |= 4; name += 4; }
        else break;
    }
    static const struct { const char *name; uint8_t vk; uint16_t scan; uint8_t ch; } named[] = {
        { "enter", 0x0D, 28, 13 }, { "escape", 0x1B, 1, 27 }, { "tab", 0x09, 15, 9 }, { "backspace", 0x08, 14, 8 },
        { "delete", 0x2E, 0x153, 0 }, { "home", 0x24, 0x147, 0 }, { "end", 0x23, 0x14F, 0 }, { "up", 0x26, 0x148, 0 },
        { "down", 0x28, 0x150, 0 }, { "left", 0x25, 0x14B, 0 }, { "right", 0x27, 0x14D, 0 }, { "space", 0x20, 57, 32 },
        { "f1", 0x70, 59, 0 }, { "f2", 0x71, 60, 0 }, { "f3", 0x72, 61, 0 }, { "f4", 0x73, 62, 0 }, { "f5", 0x74, 63, 0 },
        { "f6", 0x75, 64, 0 }, { "f7", 0x76, 65, 0 }, { "f8", 0x77, 66, 0 }, { "f9", 0x78, 67, 0 }, { "f10", 0x79, 68, 0 },
        { "f11", 0x7A, 87, 0 }, { "f12", 0x7B, 88, 0 },
    };
    for (size_t i = 0; i < sizeof named / sizeof named[0]; i++) {
        if (!strcmp(name, named[i].name)) { script_press(named[i].vk, named[i].scan, (m & 6) ? 0 : named[i].ch, m); return 1; }
    }
    uint64_t vk, scan;
    int shift;
    if (strlen(name) == 1 && char_key((unsigned char)name[0], &vk, &scan, &shift)) {
        uint64_t ch = (m & 2) && vk >= 'A' && vk <= 'Z' ? vk - 'A' + 1 : (m & 6) ? 0 : (unsigned char)name[0];
        script_press(vk, scan, ch, m | (shift ? 1 : 0));
        return 1;
    }
    return 0;
}
static int script_snap(const char *path) {
    if (script_slot < 0) return 0;
    __block int ok = 0;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{
        CGImageRef image = (CGImageRef)[[slots[script_slot].view layer] contents];
        if (image && CFGetTypeID(image) == CGImageGetTypeID()) {
            CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
            CGImageDestinationRef dest = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
            if (dest) { CGImageDestinationAddImage(dest, image, NULL); ok = CGImageDestinationFinalize(dest); CFRelease(dest); }
            CFRelease(url);
        }
        dispatch_semaphore_signal(done);
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    return ok;
}
static void say_script(const char *what, const char *detail) {
    if (!script_log) return;
    __block NSString *title = nil;
    if (script_slot >= 0) {
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        on_main(^{ title = [[slots[script_slot].window title] copy]; dispatch_semaphore_signal(done); });
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        dispatch_release(done);
    }
    fprintf(script_log, "%s %s [%s]\n", what, detail, title ? [title UTF8String] : "");
    fflush(script_log);
    [title release];
}
// The program's name, from UI_IDENTITY, for the scripts' `program` step.
static char identity_name[256];
static volatile int identity_known;
// The first word and the rest of a script's first step.
static int first_step(const char *path, char *word, size_t room, char *rest, size_t rest_room) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[1024];
    int found = 0;
    while (!found && fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!n || line[0] == '#') continue;
        char *r = strchr(line, ' ');
        if (r) *r++ = 0; else r = line + n;
        snprintf(word, room, "%s", line);
        snprintf(rest, rest_room, "%s", r);
        found = 1;
    }
    fclose(f);
    return found;
}
static void *run_script(void *arg);
static void *run_scripts(void *arg) {
    char *list = (char *)arg, *next;
    for (char *path = list; path; path = next) {
        next = strchr(path, '|');
        if (next) *next++ = 0;
        char word[64], rest[512];
        if (!first_step(path, word, sizeof word, rest, sizeof rest)) continue;
        if (!strcmp(word, "program")) {
            // The name comes when the program starts; one that never comes is no match.
            for (int tries = 0; tries < 200 && !identity_known; tries++) usleep(100000);
            if (!identity_known || !strcasestr(identity_name, rest)) continue;
        }
        run_script(strdup(path));
        break;
    }
    free(list);
    return NULL;
}
// The keys to a window of the program's, or, with -1, to another program.
static void script_activate(int i) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{
        if (i < 0) script_make_key(-1);
        else if (slots[i].used && slots[i].window) take_key(i);
        dispatch_semaphore_signal(done);
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
}
static void *run_script(void *arg) {
    FILE *f = fopen((const char *)arg, "r");
    if (!f) return NULL;
    const char *log = getenv("MAST_INPUT_LOG");
    script_log = log && *log ? fopen(log, "a") : NULL;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!n || line[0] == '#') continue;
        char *rest = strchr(line, ' ');
        if (rest) *rest++ = 0; else rest = line + n;
        int ok = 1;
        if (!strcmp(line, "program")) {}
        else if (!strcmp(line, "wait")) usleep((useconds_t)atoi(rest) * 1000);
        else if (!strcmp(line, "window")) {
            ok = 0;
            for (int tries = 0; tries < 200 && !ok; tries++) { int i = find_window(rest); if (i >= 0) { script_slot = i; ok = 1; } else usleep(100000); }
            // It comes to the front of the program's windows and gets the keys, as a person's click would make it.
            if (ok) { script_activate(script_slot); usleep(200000); }
        } else if (!strcmp(line, "away")) { script_activate(-1); usleep(200000); }
        else if (!strcmp(line, "back")) { ok = script_slot >= 0; if (ok) { script_activate(script_slot); usleep(200000); } }
        else if (!strcmp(line, "type")) {
            for (char *p = rest; *p && ok; p++) {
                unsigned c = (unsigned char)*p;
                if (c == '\\' && p[1] == 'n') { c = '\n'; p++; }
                else if (c == '\\' && p[1] == 't') { c = '\t'; p++; }
                uint64_t vk, scan;
                int shift;
                if (!char_key(c, &vk, &scan, &shift)) { ok = 0; break; }
                script_press(vk, scan, c == '\n' ? 13 : c, shift ? 1 : 0);
            }
        } else if (!strcmp(line, "key")) ok = script_named_key(rest);
        else if (!strcmp(line, "snap")) ok = script_snap(rest);
        else if (!strcmp(line, "click") || !strcmp(line, "dclick") || !strcmp(line, "rclick")) {
            int x = 0, y = 0;
            if (sscanf(rest, "%d %d", &x, &y) != 2 || script_slot < 0) ok = 0;
            else {
                // a: 0 move, 1 to 3 a button down, 4 to 6 up, 7 to 9 a double click, as MastView sends them.
                uint64_t button = line[0] == 'r' ? 2 : 1, id = slots[script_slot].id;
                // A double click is a click, then a second press that AppKit counts as the second.
                uint64_t steps[5] = { 0, button, button + 3, button + 6, button + 3 };
                int count = line[0] == 'd' ? 5 : 3;
                for (int k = 0; k < count; k++) {
                    uint64_t what = steps[k];
                    dispatch_semaphore_t done = dispatch_semaphore_create(0);
                    on_main(^{ to_runtime(EV_MOUSE, id, what, (uint64_t)(int64_t)x, (uint64_t)(int64_t)y, 0); dispatch_semaphore_signal(done); });
                    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
                    dispatch_release(done);
                    usleep(30000);
                }
            }
        }
        else if (!strcmp(line, "log")) say_script("log", rest);
        else ok = 0;
        if (!ok) { say_script("failed", line); break; }
        usleep(60000);
    }
    fclose(f);
    if (script_ignored) { char n[64]; snprintf(n, sizeof n, "%llu", (unsigned long long)script_ignored); say_script("ignored", n); }
    say_script("done", "");
    if (script_log) fclose(script_log);
    return NULL;
}

// The program's side of MAST_WINDOWS_EMBED: the caller's input, for the embedded window.
static void *embed_reader(void *unused) {
    (void)unused;
    Input in;
    int fd = embed_fd;
    while (fd >= 0 && read_all(fd, &in, sizeof in)) {
        Input copy = in;
        on_main(^{
            // Kept first, for a main window that isn't there yet.
            if (copy.kind == EV_RESIZE) { embed_width = copy.a; embed_height = copy.b; }
            if (copy.kind == EV_ACTIVATE) embed_active = copy.a;
            int i = embedded_slot;
            if (i < 0 || !slots[i].used || !slots[i].window) return;
            if (copy.kind == EV_RESIZE) {
                // The window takes the caller's size, and windowDidResize tells the program.
                [slots[i].window setContentSize:NSMakeSize((double)copy.a, (double)copy.b)];
                return;
            }
            to_runtime(copy.kind, slots[i].id, copy.a, copy.b, copy.c, copy.d);
        });
    }
    // The caller let go of the view: the program is told to close its window, as a person would close it.
    on_main(^{ int i = embedded_slot; if (i >= 0 && slots[i].used) to_runtime(EV_CLOSE, slots[i].id, 0, 0, 0, 0); });
    return NULL;
}

void mast_ui_main(void) {
    dispatch_semaphore_wait(go, DISPATCH_TIME_FOREVER);
    const char *embed = getenv("MAST_EMBED");
    if (embed && *embed) {
        embed_fd = atoi(embed);
        int on = 1;
        setsockopt(embed_fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
        unsetenv("MAST_EMBED");
        pthread_t t;
        pthread_create(&t, NULL, embed_reader, NULL);
        pthread_detach(t);
    }
    const char *script = getenv("MAST_INPUT_SCRIPT");
    if (script && *script) { scripted = 1; pthread_t t; pthread_create(&t, NULL, run_scripts, strdup(script)); pthread_detach(t); }
    @autoreleasepool {
        // No saved state: a Windows program puts its windows back itself, and macOS would otherwise offer to reopen
        // the windows of a process that quit, which it can't.
        [[NSUserDefaults standardUserDefaults] registerDefaults:@{@"NSQuitAlwaysKeepsWindows": @NO}];
        [NSApplication sharedApplication];
        delegate = [[MastDelegate alloc] init];
        [NSApp setDelegate:delegate];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        menus();
        NSRect v = [[NSScreen mainScreen] visibleFrame], f = [[NSScreen mainScreen] frame];
        work_top = f.size.height - (v.origin.y + v.size.height);
        work_bottom = v.origin.y;
        [NSApp finishLaunching];
        if (!scripted) [NSApp activateIgnoringOtherApps:YES];
    }
    for (;;) @autoreleasepool { [NSApp run]; }
}

static NSRect mac_rect(int64_t x, int64_t y, int64_t w, int64_t h) {
    return NSMakeRect(x, screen_height - (y + h), w, h);
}

// Shows a copy of pixels, made now, in a window's view.
static void present(int i, const uint8_t *pixels, size_t w, size_t h, size_t stride) {
    if (!w || !h || !pixels) return;
    if (i == embedded_slot) { embed_send(1, pixels, w, h, stride); return; }
    CFDataRef data = CFDataCreate(NULL, pixels, stride * h);
    CGDataProviderRef p = CGDataProviderCreateWithCFData(data);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image = CGImageCreate(w, h, 8, 32, stride, space, kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst,
        p, NULL, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(space); CGDataProviderRelease(p); CFRelease(data);
    if (!image) return;
    on_main(^{
        if (slots[i].used && slots[i].view) {
            [CATransaction begin];
            [CATransaction setDisableActions:YES];
            [[slots[i].view layer] setContents:(id)image];
            [CATransaction commit];
        }
        CGImageRelease(image);
    });
}

// A record of UI_ALERT: the caption, the text (UTF-16 and lengths), MessageBox's type, and where the answer goes.
typedef struct { uint64_t caption, caption_count, text, text_count, type, answer; } Alert;
// A record of UI_PANEL: 0 to open, 1 to save, 2 for a folder; the title; the folder to start in and the file's
// name (UTF-8); the extensions allowed, UTF-8 and separated by ';', or 0 for any; several files; where the chosen
// paths go (UTF-8, each ended by a zero, then another zero) and its room; the answer: 1 chosen, 0 not.
typedef struct { uint64_t kind, title, title_count, folder, name, types, many, to, room, answer; } Panel;
// A record of UI_COLOR: the colour, 0x00BBGGRR as Windows has it, which the choice replaces; the answer.
typedef struct { uint64_t rgb, answer; } ColorChoice;
// A record of UI_FONT: the face's name, UTF-16 with a zero after it in room for 32 units; its size in tenths of a
// point; bold; italic: all of which the choice replaces; the answer.
typedef struct { uint64_t face, tenths, bold, italic, answer; } FontChoice;

static NSString *ns_wide(uint64_t at, uint64_t count) {
    return at ? [NSString stringWithCharacters:(const unichar *)at length:count] : @"";
}

// NSCursor's hide and unhide count; Mast's cursor is shown or not.
static int cursor_hidden;
static void show_cursor(int on) {
    if (on && cursor_hidden) { [NSCursor unhide]; cursor_hidden = 0; }
    if (!on && !cursor_hidden) { [NSCursor hide]; cursor_hidden = 1; }
}

uint64_t mast_ui(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    switch (what) {
    case UI_START: {
        ui_record = a;
        if (!go) return 0;
        CGRect r = CGDisplayBounds(CGMainDisplayID());
        screen_width = r.size.width;
        screen_height = r.size.height;
        NSRect frame = [NSWindow frameRectForContentRect:NSMakeRect(0, 0, 100, 100) styleMask:NSWindowStyleMaskTitled];
        title_height = frame.size.height - 100;
        start();
        return 1;
    }
    case UI_SCREEN: {
        // Into a: the screen's width and height, the work area's top and bottom margins, the title bar's height,
        // and the display's scale.
        int64_t *o = (int64_t *)a;
        CGRect r = CGDisplayBounds(CGMainDisplayID());
        o[0] = (int64_t)r.size.width; o[1] = (int64_t)r.size.height;
        o[2] = (int64_t)work_top; o[3] = (int64_t)work_bottom; o[4] = (int64_t)title_height;
        CGDisplayModeRef mode = CGDisplayCopyDisplayMode(CGMainDisplayID());
        o[5] = mode ? (int64_t)(CGDisplayModeGetPixelWidth(mode) / (r.size.width ? r.size.width : 1)) : 1;
        if (mode) CGDisplayModeRelease(mode);
        return 1;
    }
    case UI_WINDOW_NEW: {
        // a: the runtime's id; b: x and y, c: width and height (32 bits each, screen points, top left); d: flags.
        int i;
        pthread_mutex_lock(&slots_lock);
        for (i = 0; i < SLOTS && slots[i].used; i++) {}
        if (i == SLOTS) { pthread_mutex_unlock(&slots_lock); return 0; }
        Slot *s = &slots[i];
        memset(s, 0, sizeof *s);
        s->used = 1;
        s->id = a;
        s->flags = d;
        pthread_mutex_unlock(&slots_lock);
        start();
        int64_t x = (int32_t)b, y = (int32_t)(b >> 32), w = (int32_t)c, h = (int32_t)(c >> 32);
        uint64_t flags = d;
        on_main(^{
            NSWindowStyleMask mask = 0;
            if (flags & W_TITLED) mask |= NSWindowStyleMaskTitled;
            if (flags & W_RESIZABLE) mask |= NSWindowStyleMaskResizable;
            if (flags & W_CLOSABLE) mask |= NSWindowStyleMaskClosable;
            if (flags & W_MINIMIZABLE) mask |= NSWindowStyleMaskMiniaturizable;
            if (!(flags & W_TITLED)) mask = NSWindowStyleMaskBorderless;
            NSWindow *win = [[NSWindow alloc] initWithContentRect:mac_rect(x, y, w > 0 ? w : 1, h > 0 ? h : 1)
                styleMask:mask backing:NSBackingStoreBuffered defer:NO];
            [win setReleasedWhenClosed:NO];
            [win setRestorable:NO];
            [win setDelegate:delegate];
            [win setAcceptsMouseMovedEvents:YES];
            if (flags & W_TOPMOST) [win setLevel:NSFloatingWindowLevel];
            MastView *v = [[MastView alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
            v->slot = i;
            [v setWantsLayer:YES];
            [[v layer] setContentsGravity:kCAGravityTopLeft];
            [[v layer] setContentsScale:1.0];
            [[v layer] setMagnificationFilter:kCAFilterNearest];
            [[v layer] setBackgroundColor:[[NSColor windowBackgroundColor] CGColor]];
            [v registerForDraggedTypes:@[NSPasteboardTypeFileURL, NSPasteboardTypeString]];
            [win setContentView:v];
            [win makeFirstResponder:v];
            s->window = win;
            s->view = v;
        });
        return (uint64_t)i + 1;
    }
    case UI_WINDOW_SHOW: {
        // a: the slot; b: 0 hide, 1 show and activate, 2 show without, 3 minimize, 4 maximize, 5 restore.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        uint64_t how = b;
        if (embed_fd >= 0 && embedded_slot < 0 && how != 0 && (slots[i].flags & W_TITLED) && !(slots[i].flags & (W_TOOL | W_POPUP)))
            embedded_slot = i;
        if (i == embedded_slot) {
            // Never on the screen: the caller shows it, hides it, and has the key. It takes the caller's size.
            embed_send(how == 0 ? 2 : 3, NULL, 0, 0, 0);
            on_main(^{
                if (i != embedded_slot || !slots[i].window) return;
                NSSize now = [[slots[i].window contentView] frame].size;
                if (embed_width && (now.width != embed_width || now.height != embed_height))
                    [slots[i].window setContentSize:NSMakeSize((double)embed_width, (double)embed_height)];
                if (embed_active) to_runtime(EV_ACTIVATE, slots[i].id, 1, 0, 0, 0);
            });
            return 1;
        }
        on_main(^{
            NSWindow *w = slots[i].window;
            if (!w) return;
            switch (how) {
            case 0: [w orderOut:nil]; script_key_gone(i); break;
            case 1: take_key(i); break;
            case 2: [w orderFront:nil]; break;
            case 3: [w miniaturize:nil]; break;
            case 4: if (![w isZoomed]) [w zoom:nil]; take_key(i); break;
            case 5: if ([w isMiniaturized]) [w deminiaturize:nil]; else if ([w isZoomed]) [w zoom:nil]; break;
            }
        });
        return 1;
    }
    case UI_WINDOW_FRAME: {
        // a: the slot; b: x and y; c: width and height, of the content.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        int64_t x = (int32_t)b, y = (int32_t)(b >> 32), w = (int32_t)c, h = (int32_t)(c >> 32);
        on_main(^{
            NSWindow *win = slots[i].window;
            if (!win) return;
            NSRect r = [win frameRectForContentRect:mac_rect(x, y, w > 0 ? w : 1, h > 0 ? h : 1)];
            if (!NSEqualRects(r, [win frame])) [win setFrame:r display:NO];
        });
        return 1;
    }
    case UI_WINDOW_TITLE: {
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        NSString *t = [ns_wide(b, c) retain];
        on_main(^{
            if (slots[i].window) [slots[i].window setTitle:t];
            [t release];
        });
        return 1;
    }
    case UI_WINDOW_ORDER: {
        // a: the slot; b: 1 to the front, 0 to the back.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        uint64_t front = b;
        on_main(^{
            if (!slots[i].window || ![slots[i].window isVisible]) return;
            if (front) [slots[i].window orderFront:nil]; else [slots[i].window orderBack:nil];
        });
        return 1;
    }
    case UI_WINDOW_DESTROY: {
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        slots[i].id = 0;
        if (i == embedded_slot) { embed_send(4, NULL, 0, 0, 0); embedded_slot = -1; }
        on_main(^{
            Slot *s = &slots[i];
            if (s->window) { [s->window setDelegate:nil]; [s->window orderOut:nil]; script_key_gone(i); [s->window close]; [s->window release]; }
            if (s->view) [s->view release];
            [s->last_press release];
            s->last_press = nil;
            s->drag_effect = 0;
            s->window = nil;
            s->view = nil;
            pthread_mutex_lock(&slots_lock);
            s->used = 0;
            pthread_mutex_unlock(&slots_lock);
        });
        return 1;
    }
    case UI_PRESENT: {
        // a: the slot; b: pixels; c: width and height (32 bits each); d: bytes a row.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        present(i, (const uint8_t *)b, (uint32_t)c, (uint32_t)(c >> 32), d);
        return 1;
    }
    case UI_ACTIVATE: {
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        on_main(^{
            if (slots[i].window && [slots[i].window isVisible]) take_key(i);
        });
        return 1;
    }
    case UI_CURSOR: {
        // a: one of IDC_'s numbers, or 0 for none.
        uint64_t kind = a;
        on_main(^{
            NSCursor *c = [NSCursor arrowCursor];
            switch (kind) {
            case 32513: c = [NSCursor IBeamCursor]; break;
            case 32515: c = [NSCursor crosshairCursor]; break;
            case 32644: c = [NSCursor resizeLeftRightCursor]; break;
            case 32645: c = [NSCursor resizeUpDownCursor]; break;
            case 32642: c = [NSCursor frameResizeCursorFromPosition:NSCursorFrameResizePositionTopLeft
                                                         inDirections:NSCursorFrameResizeDirectionsAll]; break;
            case 32643: c = [NSCursor frameResizeCursorFromPosition:NSCursorFrameResizePositionTopRight
                                                         inDirections:NSCursorFrameResizeDirectionsAll]; break;
            case 32649: c = [NSCursor pointingHandCursor]; break;
            case 32648: c = [NSCursor operationNotAllowedCursor]; break;
            case 32646: c = [NSCursor openHandCursor]; break;
            }
            show_cursor(kind != 0);
            if (kind != 0) [c set];
        });
        return 1;
    }
    case UI_CURSOR_IMAGE: {
        // a: 32-bit pixels of premultiplied alpha; b: width | height << 32; c: hot spot x | y << 32.
        size_t w = (size_t)(b & 0xFFFFFFFF), h = (size_t)(b >> 32);
        if (w == 0 || h == 0 || w > 256 || h > 256) return 0;
        CFDataRef pixels = CFDataCreate(NULL, (const UInt8 *)a, (CFIndex)(w * h * 4));
        CGFloat hx = (CGFloat)(c & 0xFFFFFFFF), hy = (CGFloat)(c >> 32);
        on_main(^{
            CGDataProviderRef provider = CGDataProviderCreateWithCFData(pixels);
            CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
            CGImageRef image = CGImageCreate(w, h, 8, 32, w * 4, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little,
                                             provider, NULL, false, kCGRenderingIntentDefault);
            CGColorSpaceRelease(space);
            CGDataProviderRelease(provider);
            CFRelease(pixels);
            if (!image) return;
            NSImage *picture = [[NSImage alloc] initWithCGImage:image size:NSMakeSize((CGFloat)w, (CGFloat)h)];
            CGImageRelease(image);
            NSCursor *cursor = [[NSCursor alloc] initWithImage:picture hotSpot:NSMakePoint(hx, hy)];
            [picture release];
            show_cursor(1);
            [cursor set];
            [cursor release];
        });
        return 1;
    }
    case UI_BEEP:
        on_main(^{ NSBeep(); });
        return 1;
    case UI_ALPHA: {
        // SetLayeredWindowAttributes: a: the slot; b: the opacity, 0 to 255.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        CGFloat alpha = (CGFloat)(b & 0xFF) / 255.0;
        on_main(^{ NSWindow *w = slots[i].window; if (w) { [w setOpaque:alpha >= 1.0]; [w setAlphaValue:alpha]; } });
        return 1;
    }
    case UI_DRAG_EFFECT: {
        // a: the slot; b: the effect the program's drop target gave.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        slots[i].drag_effect = (int)b;
        return 1;
    }
    case UI_DRAG_START: {
        // DoDragDrop: a: the slot of the window it starts in; b: what it carries, as drag_payload makes it, which the
        // runtime keeps; c: the effects it allows. 1 when the Mac's drag began, from the mouse's last press in the
        // window; then EV_DRAG tells how it ends. MAST_DRAG_TEST, for tests, drags without a mouse: to the middle of
        // the window, from this process ("own") or as if from another app ("outside").
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        const char *test = getenv("MAST_DRAG_TEST");
        const char *payload = (const char *)b;
        uint64_t allowed = c;
        if (test && *test) {
            size_t n = 0;
            while (payload[n]) n += strlen(payload + n) + 1;
            n += 1 + strlen(payload + n + 1) + 1;
            char *copy = malloc(n);
            memcpy(copy, payload, n);
            uint64_t outside = strcmp(test, "outside") == 0 ? 1 : 0;
            uint64_t id = slots[i].id;
            on_main(^{
                NSView *v = slots[i].view;
                NSRect r = [v bounds];
                uint64_t x = (uint64_t)(int64_t)(r.size.width / 2), y = (uint64_t)(int64_t)(r.size.height / 2);
                uint64_t d = (allowed << 16) | (outside << 24) | (32 << 8);
                char *second = malloc(n);
                memcpy(second, copy, n);
                to_runtime(EV_DRAG, id, (uint64_t)copy, x, y, d | 0);
                to_runtime(EV_DRAG, id, 0, x, y, d | 1);
                to_runtime(EV_DRAG, id, (uint64_t)second, x, y, d | 3);
                // Ended on the program's own window: the runtime has the drop's effect.
                to_runtime(EV_DRAG, id, 0, 0, 0, 4);
            });
            return 1;
        }
        __block int begun = 0;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        on_main(^{
            NSView *v = slots[i].view;
            NSEvent *press = slots[i].last_press;
            if (v && press && [NSEvent pressedMouseButtons]) {
                NSMutableArray *items = [NSMutableArray array];
                NSPoint at = [v convertPoint:[press locationInWindow] fromView:nil];
                const char *p = payload;
                while (*p) {
                    NSURL *u = [NSURL fileURLWithPath:[NSString stringWithUTF8String:p]];
                    NSDraggingItem *item = [[[NSDraggingItem alloc] initWithPasteboardWriter:u] autorelease];
                    NSImage *icon = [[NSWorkspace sharedWorkspace] iconForFile:[u path]];
                    [item setDraggingFrame:NSMakeRect(at.x - 16, at.y - 16, 32, 32) contents:icon];
                    [items addObject:item];
                    p += strlen(p) + 1;
                }
                p++;
                if (*p) {
                    NSString *text = [NSString stringWithUTF8String:p];
                    NSDraggingItem *item = [[[NSDraggingItem alloc] initWithPasteboardWriter:text] autorelease];
                    NSImage *image = [NSImage imageWithSystemSymbolName:@"text.alignleft" accessibilityDescription:nil];
                    [item setDraggingFrame:NSMakeRect(at.x - 12, at.y - 12, 24, 24) contents:image];
                    [items addObject:item];
                }
                if ([items count]) {
                    MastDragSource *source = [[MastDragSource alloc] init];
                    source->slot = i;
                    source->allowed = allowed;
                    [v beginDraggingSessionWithItems:items event:press source:source];
                    begun = 1;
                }
            }
            dispatch_semaphore_signal(done);
        });
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        dispatch_release(done);
        return begun;
    }
    case UI_ATTENTION: {
        // FlashWindowEx: the Dock icon bounces, once (a = 1) or until the app is active (a = 2); a = 0 stops it.
        static NSInteger request = -1;
        if (!go) return 0;
        uint64_t how = a;
        on_main(^{
            if (request >= 0) { [NSApp cancelUserAttentionRequest:request]; request = -1; }
            if (how != 0 && ![NSApp isActive])
                request = [NSApp requestUserAttention:how == 2 ? NSCriticalRequest : NSInformationalRequest];
        });
        return 1;
    }
    case UI_ALERT: {
        // Modal: the calling thread waits without the runtime's lock.
        if (!go) return 0;
        Alert *al = (Alert *)a;
        NSString *caption = [ns_wide(al->caption, al->caption_count) retain], *text = [ns_wide(al->text, al->text_count) retain];
        uint64_t type = al->type;
        // MAST_ALERT_LOG, for tests: a line of the caption, the text and the type, and the default button's answer,
        // with nothing shown.
        const char *alert_log = getenv("MAST_ALERT_LOG");
        if (alert_log && *alert_log) {
            static const uint64_t first[7][3] = { { 1 }, { 1, 2 }, { 3, 4, 5 }, { 6, 7, 2 }, { 6, 7 }, { 4, 2 }, { 2, 10, 11 } };
            static const int counts[7] = { 1, 2, 3, 3, 2, 2, 3 };
            uint64_t k = type & 0xF; if (k > 6) k = 0;
            uint64_t def = (type >> 8) & 0xF;
            FILE *f = fopen(alert_log, "a");
            if (f) { fprintf(f, "%s|%s|%llx\n", [caption UTF8String], [text UTF8String], (unsigned long long)type); fclose(f); }
            [caption release];
            [text release];
            return first[k][def < (uint64_t)counts[k] ? def : 0];
        }
        __block uint64_t answer = 1;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        start();
        on_main(^{
            NSAlert *alert = [[NSAlert alloc] init];
            [alert setMessageText:caption];
            [alert setInformativeText:text];
            uint64_t icon = type & 0xF0;
            [alert setAlertStyle:icon == 0x10 ? NSAlertStyleCritical : icon == 0x30 ? NSAlertStyleWarning : NSAlertStyleInformational];
            // The buttons of each MB_ type and their answers, IDOK 1 to IDCONTINUE 11.
            static const char *names[7][3] = { { "OK" }, { "OK", "Cancel" }, { "Abort", "Retry", "Ignore" },
                { "Yes", "No", "Cancel" }, { "Yes", "No" }, { "Retry", "Cancel" }, { "Cancel", "Try Again", "Continue" } };
            static const uint64_t ids[7][3] = { { 1 }, { 1, 2 }, { 3, 4, 5 }, { 6, 7, 2 }, { 6, 7 }, { 4, 2 }, { 2, 10, 11 } };
            uint64_t k = type & 0xF; if (k > 6) k = 0;
            uint64_t def = (type >> 8) & 0xF;
            int n = 0;
            for (int j = 0; j < 3 && names[k][j]; j++) n++;
            // NSAlert's first button is the default: Windows' default goes first, the others in their order.
            int order[3], m = 0;
            if (def < (uint64_t)n) order[m++] = (int)def;
            for (int j = 0; j < n; j++) if (j != (int)def || def >= (uint64_t)n) order[m++] = j;
            for (int j = 0; j < m; j++) [alert addButtonWithTitle:[NSString stringWithUTF8String:names[k][order[j]]]];
            NSModalResponse r = [alert runModal];
            int chosen = (int)(r - NSAlertFirstButtonReturn);
            answer = (chosen >= 0 && chosen < m) ? ids[k][order[chosen]] : ids[k][0];
            [alert release];
            [caption release]; [text release];
            dispatch_semaphore_signal(done);
        });
        mast_runtime_unlock();
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        mast_runtime_lock();
        dispatch_release(done);
        al->answer = answer;
        return answer;
    }
    case UI_PANEL: {
        Panel *pn = (Panel *)a;
        // For tests: MAST_PANEL_ANSWER has the paths chosen, separated by ';', or is empty for Cancel; with '|'
        // between them, an answer for each panel in turn, and Cancel after the last. MAST_PANEL_LOG, if it is set,
        // gets a line of what each panel asked.
        const char *scripted = getenv("MAST_PANEL_ANSWER");
        static int panels_asked;
        char one[4096];
        if (scripted) {
            int k = panels_asked++;
            const char *p = scripted;
            while (k > 0 && p) { p = strchr(p, '|'); if (p) p++; k--; }
            size_t n = 0;
            if (p) { const char *end = strchr(p, '|'); n = end ? (size_t)(end - p) : strlen(p); }
            if (n >= sizeof one) n = sizeof one - 1;
            if (p) memcpy(one, p, n);
            one[n] = 0;
            scripted = one;
        }
        if (scripted) {
            const char *log = getenv("MAST_PANEL_LOG");
            if (log && *log) {
                FILE *f = fopen(log, "a");
                if (f) {
                    NSString *title = ns_wide(pn->title, pn->title_count);
                    fprintf(f, "kind=%llu many=%llu title=%s folder=%s name=%s types=%s\n", (unsigned long long)pn->kind,
                            (unsigned long long)pn->many, [title UTF8String], pn->folder ? (const char *)pn->folder : "",
                            pn->name ? (const char *)pn->name : "", pn->types ? (const char *)pn->types : "*");
                    fclose(f);
                }
            }
            pn->answer = 0;
            size_t n = strlen(scripted);
            if (n == 0 || n + 2 > pn->room) return 0;
            char *to = (char *)pn->to;
            for (size_t i = 0; i < n; i++) to[i] = scripted[i] == ';' ? 0 : scripted[i];
            to[n] = 0; to[n + 1] = 0;
            pn->answer = 1;
            return 1;
        }
        if (!go) return 0;
        NSString *title = [ns_wide(pn->title, pn->title_count) retain];
        NSString *folder = pn->folder ? [[NSString stringWithUTF8String:(const char *)pn->folder] retain] : nil;
        NSString *name = pn->name ? [[NSString stringWithUTF8String:(const char *)pn->name] retain] : nil;
        NSString *types = pn->types ? [[NSString stringWithUTF8String:(const char *)pn->types] retain] : nil;
        uint64_t kind = pn->kind, many = pn->many;
        __block NSArray *chosen = nil;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        start();
        on_main(^{
            NSSavePanel *panel;
            if (kind == 1) panel = [NSSavePanel savePanel];
            else {
                NSOpenPanel *o = [NSOpenPanel openPanel];
                [o setCanChooseFiles:kind == 0];
                [o setCanChooseDirectories:kind == 2];
                [o setAllowsMultipleSelection:many != 0];
                panel = o;
            }
            if ([title length]) [panel setMessage:title];
            if (folder) [panel setDirectoryURL:[NSURL fileURLWithPath:folder isDirectory:YES]];
            if (name && kind == 1) [panel setNameFieldStringValue:name];
            if (types && [types length] && kind != 2) {
                NSMutableArray *list = [NSMutableArray array];
                for (NSString *t in [types componentsSeparatedByString:@";"]) {
                    if (![t length] || [t isEqualToString:@"*"]) { list = nil; break; }
                    UTType *u = [UTType typeWithFilenameExtension:t];
                    if (u) [list addObject:u];
                }
                if (list && [list count]) [panel setAllowedContentTypes:list];
            }
            [panel setCanCreateDirectories:YES];
            if ([panel runModal] == NSModalResponseOK)
                chosen = [(kind == 1 ? @[[panel URL]] : [(NSOpenPanel *)panel URLs]) retain];
            [title release]; [folder release]; [name release]; [types release];
            dispatch_semaphore_signal(done);
        });
        mast_runtime_unlock();
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        mast_runtime_lock();
        dispatch_release(done);
        pn->answer = 0;
        if (chosen && [chosen count]) {
            uint64_t at = 0;
            char *to = (char *)pn->to;
            for (NSURL *u in chosen) {
                const char *p = [[u path] fileSystemRepresentation];
                size_t n = strlen(p);
                if (at + n + 2 > pn->room) break;
                memcpy(to + at, p, n + 1);
                at += n + 1;
            }
            if (at > 0) { to[at] = 0; pn->answer = 1; }
        }
        [chosen release];
        return pn->answer;
    }
    case UI_COLOR: {
        // ChooseColor: an alert with a colour well, OK and Cancel. MAST_COLOR_ANSWER, for tests, is RRGGBB or empty.
        ColorChoice *cc = (ColorChoice *)a;
        const char *scripted = getenv("MAST_COLOR_ANSWER");
        if (scripted) {
            cc->answer = 0;
            if (strlen(scripted) == 6) {
                unsigned v = (unsigned)strtoul(scripted, NULL, 16);
                cc->rgb = ((v >> 16) & 0xFF) | (v & 0xFF00) | ((v & 0xFF) << 16);
                cc->answer = 1;
            }
            return cc->answer;
        }
        if (!go) return 0;
        uint64_t rgb = cc->rgb;
        __block uint64_t chosen = rgb, ok = 0;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        start();
        on_main(^{
            NSAlert *alert = [[NSAlert alloc] init];
            [alert setMessageText:@"Color"];
            [alert addButtonWithTitle:@"OK"];
            [alert addButtonWithTitle:@"Cancel"];
            NSColorWell *well = [[NSColorWell alloc] initWithFrame:NSMakeRect(0, 0, 220, 44)];
            [well setColor:[NSColor colorWithSRGBRed:(rgb & 0xFF) / 255.0 green:((rgb >> 8) & 0xFF) / 255.0 blue:((rgb >> 16) & 0xFF) / 255.0 alpha:1]];
            [alert setAccessoryView:well];
            if ([alert runModal] == NSAlertFirstButtonReturn) {
                NSColor *c = [[well color] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
                uint64_t r = (uint64_t)lround([c redComponent] * 255), g = (uint64_t)lround([c greenComponent] * 255), b = (uint64_t)lround([c blueComponent] * 255);
                chosen = r | g << 8 | b << 16;
                ok = 1;
            }
            [[NSColorPanel sharedColorPanel] orderOut:nil];
            [well release];
            [alert release];
            dispatch_semaphore_signal(done);
        });
        mast_runtime_unlock();
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        mast_runtime_lock();
        dispatch_release(done);
        cc->rgb = chosen;
        cc->answer = ok;
        return ok;
    }
    case UI_FONT: {
        // ChooseFont: an alert with the Mac's font families, a size, bold and italic. MAST_FONT_ANSWER, for tests,
        // is face;tenths;bold;italic or empty.
        FontChoice *fc = (FontChoice *)a;
        unichar *face = (unichar *)fc->face;
        const char *scripted = getenv("MAST_FONT_ANSWER");
        if (scripted) {
            fc->answer = 0;
            NSArray *parts = [[NSString stringWithUTF8String:scripted] componentsSeparatedByString:@";"];
            if ([parts count] == 4) {
                NSString *name = parts[0];
                NSUInteger n = [name length] < 31 ? [name length] : 31;
                [name getCharacters:face range:NSMakeRange(0, n)];
                face[n] = 0;
                fc->tenths = (uint64_t)[parts[1] integerValue];
                fc->bold = (uint64_t)[parts[2] integerValue];
                fc->italic = (uint64_t)[parts[3] integerValue];
                fc->answer = 1;
            }
            return fc->answer;
        }
        if (!go) return 0;
        NSUInteger length = 0;
        while (length < 31 && face[length]) length++;
        NSString *current = [[NSString stringWithCharacters:face length:length] retain];
        __block uint64_t tenths = fc->tenths ? fc->tenths : 100, bold = fc->bold, italic = fc->italic, ok = 0;
        __block NSString *picked = nil;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        start();
        on_main(^{
            NSAlert *alert = [[NSAlert alloc] init];
            [alert setMessageText:@"Font"];
            [alert addButtonWithTitle:@"OK"];
            [alert addButtonWithTitle:@"Cancel"];
            NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 300, 84)];
            NSPopUpButton *families = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 54, 300, 26) pullsDown:NO];
            NSArray *names = [[[NSFontManager sharedFontManager] availableFontFamilies] sortedArrayUsingSelector:@selector(localizedCaseInsensitiveCompare:)];
            [families addItemsWithTitles:names];
            if ([current length] && [names containsObject:current]) [families selectItemWithTitle:current];
            NSComboBox *size = [[NSComboBox alloc] initWithFrame:NSMakeRect(0, 26, 80, 26)];
            [size addItemsWithObjectValues:@[@"8", @"9", @"10", @"11", @"12", @"14", @"16", @"18", @"20", @"24", @"28", @"36", @"48", @"72"]];
            [size setStringValue:[NSString stringWithFormat:@"%g", tenths / 10.0]];
            NSButton *b = [NSButton checkboxWithTitle:@"Bold" target:nil action:nil];
            [b setFrame:NSMakeRect(100, 28, 80, 22)];
            [b setState:bold ? NSControlStateValueOn : NSControlStateValueOff];
            NSButton *i = [NSButton checkboxWithTitle:@"Italic" target:nil action:nil];
            [i setFrame:NSMakeRect(190, 28, 80, 22)];
            [i setState:italic ? NSControlStateValueOn : NSControlStateValueOff];
            [view addSubview:families]; [view addSubview:size]; [view addSubview:b]; [view addSubview:i];
            [alert setAccessoryView:view];
            if ([alert runModal] == NSAlertFirstButtonReturn) {
                picked = [[families titleOfSelectedItem] retain];
                double points = [size doubleValue];
                tenths = (uint64_t)lround((points > 0 ? points : 10) * 10);
                bold = [b state] == NSControlStateValueOn;
                italic = [i state] == NSControlStateValueOn;
                ok = 1;
            }
            [families release]; [size release]; [view release];
            [alert release];
            dispatch_semaphore_signal(done);
        });
        mast_runtime_unlock();
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        mast_runtime_lock();
        dispatch_release(done);
        [current release];
        fc->answer = ok;
        if (ok) {
            NSUInteger n = [picked length] < 31 ? [picked length] : 31;
            [picked getCharacters:face range:NSMakeRange(0, n)];
            face[n] = 0;
            fc->tenths = tenths; fc->bold = bold; fc->italic = italic;
        }
        [picked release];
        return ok;
    }
    case UI_BUNDLES: {
        // a: the container's folder; b: the runtime's list of shortcuts' programs, c of them. See host/bundles.m.
        extern int64_t mast_bundles_update(const char *, const void *, uint64_t);
        return mast_bundles_update((const char *)a, (const void *)b, c);
    }
    case UI_IDENTITY: {
        // The program's icon (a: premultiplied BGRA pixels, b by c, or none) and name (d: UTF-16, e units), for
        // the Dock, the app switcher and the menu bar. MAST_IDENTITY_LOG, for tests, gets the name and the size.
        NSString *name = ns_wide(d, e);
        if (name) { snprintf(identity_name, sizeof identity_name, "%s", [name UTF8String]); identity_known = 1; }
        NSImage *icon = nil;
        if (a && b && c) {
            CFDataRef data = CFDataCreate(NULL, (const uint8_t *)a, 4 * b * c);
            CGDataProviderRef p = CGDataProviderCreateWithCFData(data);
            CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            CGImageRef image = CGImageCreate(b, c, 8, 32, 4 * b, space, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst,
                p, NULL, false, kCGRenderingIntentDefault);
            CGColorSpaceRelease(space); CGDataProviderRelease(p); CFRelease(data);
            if (image) { icon = [[NSImage alloc] initWithCGImage:image size:NSMakeSize(b, c)]; CGImageRelease(image); }
        }
        // A program without an icon, in a process whose bundle has none either (one that `mast run` started),
        // shows Mast's, from the framework's resources.
        NSBundle *main = [NSBundle mainBundle];
        BOOL ours = [[[main executablePath] lastPathComponent] isEqualToString:@"mast-host"];
        if (!icon && (ours || (![main objectForInfoDictionaryKey:@"CFBundleIconFile"] && ![main objectForInfoDictionaryKey:@"CFBundleIconName"]))) {
            Dl_info me;
            if (dladdr((const void *)&mast_ui_main, &me) && me.dli_fname) {
                // libmast.dylib is in Versions/A/Libraries; the icon is in Versions/A/Resources.
                NSString *library = [[NSString stringWithUTF8String:me.dli_fname] stringByResolvingSymlinksInPath];
                NSString *at = [[[library stringByDeletingLastPathComponent] stringByDeletingLastPathComponent]
                    stringByAppendingPathComponent:@"Resources/Mast.icns"];
                icon = [[NSImage alloc] initWithContentsOfFile:at];
            }
        }
        const char *log = getenv("MAST_IDENTITY_LOG");
        if (log && *log) {
            FILE *f = fopen(log, "a");
            if (f) {
                fprintf(f, "name=%s icon=%llux%llu%s\n", [name UTF8String], (unsigned long long)b, (unsigned long long)c,
                    icon && !(a && b && c) ? " mast" : "");
                fclose(f);
            }
        }
        [name retain];
        on_main(^{
            // Kept, and shown again once the app is active: the Dock makes the tile of a process that has just
            // become a regular app from its bundle, and can drop an icon given before that.
            if (icon) { [shown_icon release]; shown_icon = [icon retain]; show_icon(); }
            // For tests: what the app's icon is once AppKit has settled, as a PNG beside the log.
            if (log && *log) {
                char *where = strdup(log);
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
                    NSImage *now = [NSApp applicationIconImage];
                    CGImageRef cg = [now CGImageForProposedRect:NULL context:nil hints:nil];
                    NSString *png = [[NSString stringWithUTF8String:where] stringByAppendingString:@".png"];
                    if (cg) {
                        CGImageDestinationRef dest = CGImageDestinationCreateWithURL((CFURLRef)[NSURL fileURLWithPath:png], CFSTR("public.png"), 1, NULL);
                        if (dest) { CGImageDestinationAddImage(dest, cg, NULL); CGImageDestinationFinalize(dest); CFRelease(dest); }
                    }
                    free(where);
                });
            }
            [[NSProcessInfo processInfo] setProcessName:name];
            NSMenuItem *first = [[NSApp mainMenu] itemAtIndex:0];
            if (first) { [[first submenu] setTitle:name]; [first setTitle:name]; }
            [icon release];
            [name release];
        });
        return 1;
    }
    case UI_OPEN: {
        // ShellExecute on what has no Windows program: a: UTF-8, b: 1 for a file's path, 0 for a URL, 2 for a file
        // to show selected in the Finder. To the Mac's own app for it. MAST_OPEN_LOG, for tests, gets a line instead.
        const char *what = (const char *)a;
        const char *log = getenv("MAST_OPEN_LOG");
        if (log && *log) {
            FILE *f = fopen(log, "a");
            if (!f) return 0;
            fprintf(f, "%s %s\n", b == 2 ? "reveal" : b ? "file" : "url", what);
            fclose(f);
            return 1;
        }
        NSString *text = [NSString stringWithUTF8String:what];
        NSURL *u = b ? [NSURL fileURLWithPath:text] : [NSURL URLWithString:text];
        if (!u) return 0;
        if (b == 2) { [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[u]]; return 1; }
        return [[NSWorkspace sharedWorkspace] openURL:u] ? 1 : 0;
    }
    case UI_TRASH: {
        // A file or folder to the Trash, as a delete that can be undone is: a, its path, UTF-8. 0 if it can't be,
        // or with MAST_NO_TRASH set, for tests, which then delete it.
        if (getenv("MAST_NO_TRASH")) return 0;
        NSURL *u = [NSURL fileURLWithPath:[NSString stringWithUTF8String:(const char *)a]];
        return [[NSFileManager defaultManager] trashItemAtURL:u resultingItemURL:nil error:nil] ? 1 : 0;
    }
    case UI_CLIP_SET: {
        // a: UTF-16 text and b: its length; or a = 0 to empty the clipboard.
        NSPasteboard *pb = board();
        [pb clearContents];
        if (a) [pb setString:ns_wide(a, b) forType:NSPasteboardTypeString];
        return (uint64_t)[pb changeCount];
    }
    case UI_CLIP_GET: {
        // Into a, room for b units: the clipboard's text. Its length, or 0 with none.
        NSString *t = [board() stringForType:NSPasteboardTypeString];
        if (!t) return 0;
        NSUInteger n = [t length];
        if (a && b) [t getCharacters:(unichar *)a range:NSMakeRange(0, n < b ? n : b)];
        return n;
    }
    case UI_CLIP_COUNT:
        return (uint64_t)[board() changeCount];
    case UI_SNAPSHOT: {
        // a: pixels; b: width and height; c: bytes a row; d: a path, UTF-8. The pixels as a PNG file, for tests.
        size_t w = (uint32_t)b, h = (uint32_t)(b >> 32);
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef ctx = CGBitmapContextCreate((void *)a, w, h, 8, c, space, kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst);
        CGImageRef image = ctx ? CGBitmapContextCreateImage(ctx) : NULL;
        uint64_t ok = 0;
        if (image) {
            CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)d, strlen((const char *)d), false);
            CGImageDestinationRef dest = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
            if (dest) { CGImageDestinationAddImage(dest, image, NULL); ok = CGImageDestinationFinalize(dest); CFRelease(dest); }
            CFRelease(url);
            CGImageRelease(image);
        }
        if (ctx) CGContextRelease(ctx);
        CGColorSpaceRelease(space);
        return ok;
    }
    case UI_TICK:
        return started;
    }
    return 0;
}

// The caller's side of MAST_WINDOWS_EMBED, in the process that called mast_launch: a view of Mast's in the caller's
// view, filling it, which shows the pictures that come from the socket and sends its input there.
@interface MastEmbedView : NSView { @public int fd; NSEventModifierFlags last; } @end
@implementation MastEmbedView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (void)send:(uint64_t)kind a:(uint64_t)a b:(uint64_t)b c:(uint64_t)c d:(uint64_t)d {
    if (fd < 0) return;
    Input in = { kind, a, b, c, d };
    if (!write_all(fd, &in, sizeof in)) { close(fd); fd = -1; }
}
- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    [self send:EV_RESIZE a:(uint64_t)size.width b:(uint64_t)size.height c:0 d:0];
}
- (BOOL)becomeFirstResponder { [self send:EV_ACTIVATE a:1 b:0 c:0 d:0]; return YES; }
- (BOOL)resignFirstResponder { [self send:EV_ACTIVATE a:0 b:0 c:0 d:0]; return YES; }
- (void)viewDidMoveToWindow { [[self window] setAcceptsMouseMovedEvents:YES]; }
- (void)mouse:(NSEvent *)e kind:(uint64_t)kind {
    NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
    uint64_t what = kind;
    if (kind >= 1 && kind <= 3 && [e clickCount] == 2) what = kind + 6;
    if (kind >= 1 && kind <= 3) [[self window] makeFirstResponder:self];
    [self send:EV_MOUSE a:what b:(uint64_t)(int64_t)floor(p.x) c:(uint64_t)(int64_t)floor(p.y) d:modifiers([e modifierFlags])];
}
- (void)mouseMoved:(NSEvent *)e { [self mouse:e kind:0]; }
- (void)mouseDragged:(NSEvent *)e { [self mouse:e kind:0]; }
- (void)rightMouseDragged:(NSEvent *)e { [self mouse:e kind:0]; }
- (void)mouseDown:(NSEvent *)e { [self mouse:e kind:1]; }
- (void)rightMouseDown:(NSEvent *)e { [self mouse:e kind:2]; }
- (void)otherMouseDown:(NSEvent *)e { [self mouse:e kind:3]; }
- (void)mouseUp:(NSEvent *)e { [self mouse:e kind:4]; }
- (void)rightMouseUp:(NSEvent *)e { [self mouse:e kind:5]; }
- (void)otherMouseUp:(NSEvent *)e { [self mouse:e kind:6]; }
- (void)scrollWheel:(NSEvent *)e {
    NSPoint p = [self convertPoint:[e locationInWindow] fromView:nil];
    double dy = [e scrollingDeltaY], dx = [e scrollingDeltaX];
    if ([e hasPreciseScrollingDeltas]) { dy *= 4; dx *= 4; } else { dy *= 120; dx *= 120; }
    uint64_t xy = ((uint64_t)(uint32_t)(int32_t)floor(p.x)) | ((uint64_t)(uint32_t)(int32_t)floor(p.y) << 32);
    uint64_t d = ((uint64_t)(uint32_t)(int32_t)lround(dy)) | ((uint64_t)(uint32_t)(int32_t)lround(dx) << 32);
    [self send:EV_WHEEL a:xy b:d c:modifiers([e modifierFlags]) d:0];
}
- (void)keyDown:(NSEvent *)e { uint64_t a, b, c, d; key_arguments(e, YES, &a, &b, &c, &d); [self send:EV_KEY a:a b:b c:c d:d]; }
- (void)keyUp:(NSEvent *)e { uint64_t a, b, c, d; key_arguments(e, NO, &a, &b, &c, &d); [self send:EV_KEY a:a b:b c:c d:d]; }
- (void)flagsChanged:(NSEvent *)e {
    NSEventModifierFlags f = [e modifierFlags], changed = f ^ last;
    last = f;
    struct { NSEventModifierFlags flag; uint64_t vk, scan; } keys[] = {
        { NSEventModifierFlagShift, 0x10, 0x2A }, { NSEventModifierFlagControl, 0x11, 0x1D },
        { NSEventModifierFlagOption, 0x12, 0x38 }, { NSEventModifierFlagCapsLock, 0x14, 0x3A },
    };
    for (int i = 0; i < 4; i++)
        if (changed & keys[i].flag) [self send:EV_KEY a:keys[i].vk | (keys[i].scan << 16) b:(f & keys[i].flag) ? 1 : 0 c:0 d:modifiers(f)];
}
@end

static void *embed_pictures(void *record) {
    MastEmbedView *v = record;
    int fd = v->fd;
    Frame f;
    while (read_all(fd, &f, sizeof f)) {
        if (f.kind == 1) {
            size_t n = (size_t)f.stride * f.height;
            if (f.stride < f.width * 4 || n > ((size_t)1 << 30)) break;
            uint8_t *pixels = malloc(n);
            if (!pixels || !read_all(fd, pixels, n)) { free(pixels); break; }
            CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, pixels, n, kCFAllocatorMalloc);
            CGDataProviderRef p = CGDataProviderCreateWithCFData(data);
            CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            CGImageRef image = CGImageCreate(f.width, f.height, 8, 32, f.stride, space, kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst,
                p, NULL, false, kCGRenderingIntentDefault);
            CGColorSpaceRelease(space); CGDataProviderRelease(p); CFRelease(data);
            if (!image) continue;
            on_main(^{
                [CATransaction begin];
                [CATransaction setDisableActions:YES];
                [[v layer] setContents:(id)image];
                [CATransaction commit];
                CGImageRelease(image);
            });
        } else if (f.kind == 2 || f.kind == 3) {
            BOOL hidden = f.kind == 2;
            on_main(^{ [v setHidden:hidden]; });
        } else if (f.kind == 4) {
            break;
        }
    }
    // The program's window is gone, or the program: the view goes with it.
    on_main(^{
        if (v->fd >= 0) { close(v->fd); v->fd = -1; }
        [v removeFromSuperview];
        [v release];
    });
    return NULL;
}

// From runtime/src/launch.rt: the socket's end that the caller keeps, and the caller's NSView. 0, or an error number.
int64_t mast_embed_start(int64_t fd, void *view) {
    int on = 1;
    setsockopt((int)fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
    MastEmbedView *v = [[MastEmbedView alloc] initWithFrame:NSZeroRect];
    v->fd = (int)fd;
    NSView *host = (NSView *)view;
    [host retain];
    on_main(^{
        [v setWantsLayer:YES];
        [[v layer] setContentsGravity:kCAGravityTopLeft];
        [[v layer] setContentsScale:1.0];
        [[v layer] setBackgroundColor:[[NSColor windowBackgroundColor] CGColor]];
        [v setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
        [host addSubview:v];
        [v setFrame:[host bounds]];
        [[host window] makeFirstResponder:v];
        [host release];
    });
    // The reader starts after the view is in place, in the main thread's order, and takes the view's reference.
    pthread_t t;
    int r = pthread_create(&t, NULL, embed_pictures, v);
    if (r) { on_main(^{ [v removeFromSuperview]; [v release]; }); return r; }
    pthread_detach(t);
    return 0;
}
