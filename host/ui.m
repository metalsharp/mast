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
#import <Carbon/Carbon.h>
#include "host/dock.h"
#include "host/input.h"
#include "host/panel.h"
#include "host/quit.h"
#include "host/tape.h"
#include "host/tray.h"
#include "host/layout.h"
#import "host/voice.h"
#include "host/web.h"
#include "host/compose.h"
#import <QuartzCore/QuartzCore.h>
#import <CoreText/CoreText.h>
#import <ImageIO/ImageIO.h>
#import <IOSurface/IOSurface.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <notify.h>
#include <dlfcn.h>
#include <pthread.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOBSD.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <IOKit/storage/IOBlockStorageDriver.h>
#include <mach/mach.h>
#include <sys/mount.h>
#include <stdatomic.h>

extern void mast_runtime_lock(void);
extern void mast_runtime_unlock(void);

// What mast_ui does, by its first argument. `runtime/src/window.rt` has the same numbers.
enum {
    UI_START = 1, UI_WINDOW_NEW, UI_WINDOW_SHOW, UI_WINDOW_FRAME, UI_WINDOW_TITLE, UI_WINDOW_DESTROY, UI_UNUSED,
    UI_PRESENT, UI_CURSOR, UI_SCREEN, UI_ACTIVATE, UI_ALERT, UI_PANEL, UI_CLIP_GET, UI_CLIP_SET, UI_CLIP_COUNT,
    UI_BEEP, UI_SNAPSHOT, UI_WINDOW_ORDER, UI_TICK, UI_CURSOR_IMAGE, UI_ATTENTION, UI_COLOR, UI_FONT, UI_OPEN, UI_TRASH, UI_IDENTITY, UI_BUNDLES, UI_ALPHA,
    UI_DRAG_EFFECT, UI_DRAG_START, UI_CURSOR_PLACE, UI_CURSOR_CLIP, UI_RAW, UI_WINDOW_STYLE, UI_FULL, UI_MODE, UI_AWAKE, UI_LOOK, UI_TRAY,
    UI_SHAPE = 42, UI_POWER = 60, UI_DOCK, UI_SOON, UI_VOICE, UI_LIMITS, UI_IDLE, UI_COUNTS, UI_WEB, UI_COMPOSE
};
// The events that go to mast_ui_event.
enum {
    EV_MOUSE = 1, EV_KEY, EV_WHEEL, EV_RESIZE, EV_MOVE, EV_CLOSE, EV_ACTIVATE, EV_QUIT, EV_EXPOSE, EV_MINIMIZE, EV_DROP, EV_DRAG, EV_RAW, EV_TRAY, EV_LAYOUT, EV_SOON, EV_VOICE,
    EV_KEYS, EV_LEAVE, EV_SCREEN, EV_POWER, EV_WEB
};
// Window flags of UI_WINDOW_NEW.
enum { W_TITLED = 1, W_RESIZABLE = 2, W_CLOSABLE = 4, W_MINIMIZABLE = 8, W_TOOL = 16, W_TOPMOST = 32, W_POPUP = 64, W_QUIET = 128, W_THROUGH = 256 };

#define SLOTS 4096
typedef struct {
    NSWindow *window;
    NSView *view;
    uint64_t id;
    int used;
    int alphas;             // see UI_ALPHA
    uint32_t key;
    // UI_SHAPE's rectangles, left, top, right and bottom, with pictures_lock.
    int64_t *shape;
    size_t shape_count;
    int shaped, shape_new;
    // OLE drag and drop: what the program's drop target last said of a drag over the window, DROPEFFECT's bits,
    // and the last mouse button's event in it, which a drag that the program starts begins from.
    int drag_effect;
    NSEvent *last_press;
    // The W_ flags it has.
    uint64_t flags;
    // The sizes that the program lets the person give it, without the title bar, see UI_LIMITS. The largest is 0 if it said none.
    NSSize smallest, largest;
    // Full screen, see `full_step`: the size that the program thinks the screen has, or 0, and where the window goes
    // after it, on the program's screen.
    int64_t full_width, full_height;
    int dropped;                    // it let go of the screen while another program was in front, see `let_go`
    int hidden;                     // the program hid it, see windowDidExitFullScreen
    int64_t x, y, width, height;
    int full, moving, leaving, left, low;   // it is so; the Mac is changing it, for the program out of it; the person left it; the program minimized it
    int small, shrinks;             // the program wants it in the Dock; the Mac is putting it there because of that, see `shrink`
    BOOL docked;                    // it is shown and one that a program is in the Dock for, see `enter_dock`
    BOOL backdrop, away;            // it only lies behind a game's window; it is off the screen for that, see `backdrops`
} Slot;
static Slot slots[SLOTS];

// MAST_WINDOWS_EMBED. The program's side: MAST_EMBED names a socket to the caller of mast_launch. The program's main
// window, the first titled one it shows that is no tool window or popup, is never on the screen: its pictures go to
// the caller, as Frame records with the pixels after them, and its input comes back as Input records, which are
// the events that MastWindowView would give. A resize from the caller sizes the window, which tells the program.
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
// The main display's size and what the menu bar and the Dock take of it, on the main thread. It is the one with the menu bar, not the one with the
// key window, which mainScreen is.
static void measure_screen(void) {
    CGRect r = CGDisplayBounds(CGMainDisplayID());
    NSScreen *s = [[NSScreen screens] firstObject];
    if (!s || r.size.width <= 0) return;
    screen_width = r.size.width;
    screen_height = r.size.height;
    NSRect v = [s visibleFrame], f = [s frame];
    work_top = NSMaxY(f) - NSMaxY(v);
    work_bottom = v.origin.y - f.origin.y;
}

static void to_runtime(uint64_t kind, uint64_t id, uint64_t a, uint64_t b, uint64_t c, uint64_t d) {
    if (!ui_record) return;
    if (((kind == EV_MOUSE || kind == EV_WHEEL) && mast_input_kept(0)) || (kind == EV_KEY && mast_input_kept(1))) return;
    mast_runtime_lock();
    mast_tape_event(ui_record, kind, id, a, b, c, d);
    mast_runtime_unlock();
}

// For host/tray.m.
static void start(void);
void mast_ui_on_main(void (^work)(void)) { on_main(work); }
void mast_ui_start(void) { start(); }
void mast_ui_tray_event(uint64_t number, uint64_t what, int64_t x, int64_t y) { to_runtime(EV_TRAY, 0, number, what, (uint64_t)x, (uint64_t)y); }

// For host/voice.m. With a tape nobody is answered: a question has addresses of memory that a tape doesn't have.
void mast_ui_voice_event(uint64_t id, uint64_t a, uint64_t b, uint64_t c, uint64_t d) { if (!mast_tape) to_runtime(EV_VOICE, id, a, b, c, d); }
// For host/web.m, on the same terms.
void mast_ui_web_event(uint64_t id, uint64_t what, uint64_t number, uint64_t text, uint64_t size) { if (mast_tape) free((void *)text); else to_runtime(EV_WEB, id, what, number, text, size); }
static Slot *slot_with(uint64_t id) { for (int i = 0; id && i < SLOTS; i++) if (slots[i].used && slots[i].id == id) return &slots[i]; return NULL; }
NSView *mast_ui_voice_view(uint64_t id) { Slot *s = slot_with(id); return s && s->window && [s->window isVisible] ? s->view : nil; }

// The Mac's sleep and power, for WM_POWERBROADCAST: what: 4 before it sleeps, 0x12 and 7 once it woke, 0xA when it changed between the mains
// and the battery, or the battery's charge did. A program without a window has records of its own for this.
static uint64_t power_record;
uint64_t mast_ui(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f);
static io_connect_t power_port;
static void power_event(uint64_t what) {
    mast_runtime_lock();
    mast_tape_event(power_record, EV_POWER, 0, what, 0, 0, 0);
    mast_runtime_unlock();
}
static void power_told(void *queue, io_service_t service, natural_t type, void *about) {
    (void)service;
    if (type == kIOMessageCanSystemSleep) IOAllowPowerChange(power_port, (long)about);
    else if (type == kIOMessageSystemWillSleep) {
        // Windows gives programs two seconds at most; this is long enough to save something and to say goodbye to a server.
        power_event(4);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), (dispatch_queue_t)queue, ^{ IOAllowPowerChange(power_port, (long)about); });
    } else if (type == kIOMessageSystemHasPoweredOn) { power_event(0x12); power_event(7); }
}
static void watch_power(uint64_t record) {
    if (power_record) return;
    power_record = record;
    dispatch_queue_t queue = dispatch_queue_create("mast.power", DISPATCH_QUEUE_SERIAL);
    // MAST_POWER_EVENTS, for tests: these events a second apart, and nothing of the Mac's own.
    const char *made = getenv("MAST_POWER_EVENTS");
    if (made && *made) {
        char *all = strdup(made);
        dispatch_async(queue, ^{ for (char *p = all; *p;) { sleep(1); power_event(strtoull(p, &p, 0)); while (*p == ' ') p++; } free(all); });
        return;
    }
    dispatch_async(queue, ^{
        io_object_t notifier;
        IONotificationPortRef port = NULL;
        power_port = IORegisterForSystemPower(queue, &port, power_told, &notifier);
        if (power_port && port) IONotificationPortSetDispatchQueue(port, queue);
        static int source, time;
        static uint64_t had;
        had = mast_ui(UI_POWER, 0, 0, 0, 0, 0, 0);
        void (^look)(int) = ^(int token) {
            (void)token;
            // Not each minute less that the battery lasts.
            uint64_t now = mast_ui(UI_POWER, 0, 0, 0, 0, 0, 0);
            if ((uint32_t)now != (uint32_t)had) { had = now; power_event(0xA); }
        };
        notify_register_dispatch(kIOPSNotifyPowerSource, &source, queue, look);
        notify_register_dispatch(kIOPSNotifyTimeRemaining, &time, queue, look);
    });
}

// The Mac's keyboard layout is another.
static void layout_changed(void) { to_runtime(EV_LAYOUT, 0, 0, 0, 0, 0); }

// Raw input: a: what it is, an mbi_input_kind, b: its code and 1 << 32 when it is down, c and d: how far.
void mast_ui_raw(uint64_t kind, uint64_t code, uint64_t down, int64_t x, int64_t y) { to_runtime(EV_RAW, 0, kind, code | down << 32, (uint64_t)x, (uint64_t)y); }

// The Mac's key codes, those of a US keyboard's places, by Apple's names for them, to Windows' virtual keys and scan codes, with 0x100 for
// those that have E0 before them.
static const struct { uint16_t vk, scan; } key_of[128] = {
    [kVK_ANSI_A] = { 'A', 0x1E }, [kVK_ANSI_B] = { 'B', 0x30 }, [kVK_ANSI_C] = { 'C', 0x2E }, [kVK_ANSI_D] = { 'D', 0x20 },
    [kVK_ANSI_E] = { 'E', 0x12 }, [kVK_ANSI_F] = { 'F', 0x21 }, [kVK_ANSI_G] = { 'G', 0x22 }, [kVK_ANSI_H] = { 'H', 0x23 },
    [kVK_ANSI_I] = { 'I', 0x17 }, [kVK_ANSI_J] = { 'J', 0x24 }, [kVK_ANSI_K] = { 'K', 0x25 }, [kVK_ANSI_L] = { 'L', 0x26 },
    [kVK_ANSI_M] = { 'M', 0x32 }, [kVK_ANSI_N] = { 'N', 0x31 }, [kVK_ANSI_O] = { 'O', 0x18 }, [kVK_ANSI_P] = { 'P', 0x19 },
    [kVK_ANSI_Q] = { 'Q', 0x10 }, [kVK_ANSI_R] = { 'R', 0x13 }, [kVK_ANSI_S] = { 'S', 0x1F }, [kVK_ANSI_T] = { 'T', 0x14 },
    [kVK_ANSI_U] = { 'U', 0x16 }, [kVK_ANSI_V] = { 'V', 0x2F }, [kVK_ANSI_W] = { 'W', 0x11 }, [kVK_ANSI_X] = { 'X', 0x2D },
    [kVK_ANSI_Y] = { 'Y', 0x15 }, [kVK_ANSI_Z] = { 'Z', 0x2C },
    [kVK_ANSI_1] = { '1', 0x02 }, [kVK_ANSI_2] = { '2', 0x03 }, [kVK_ANSI_3] = { '3', 0x04 }, [kVK_ANSI_4] = { '4', 0x05 },
    [kVK_ANSI_5] = { '5', 0x06 }, [kVK_ANSI_6] = { '6', 0x07 }, [kVK_ANSI_7] = { '7', 0x08 }, [kVK_ANSI_8] = { '8', 0x09 },
    [kVK_ANSI_9] = { '9', 0x0A }, [kVK_ANSI_0] = { '0', 0x0B },
    [kVK_ANSI_Minus] = { 0xBD, 0x0C }, [kVK_ANSI_Equal] = { 0xBB, 0x0D }, [kVK_ANSI_LeftBracket] = { 0xDB, 0x1A },
    [kVK_ANSI_RightBracket] = { 0xDD, 0x1B }, [kVK_ANSI_Backslash] = { 0xDC, 0x2B }, [kVK_ANSI_Semicolon] = { 0xBA, 0x27 },
    [kVK_ANSI_Quote] = { 0xDE, 0x28 }, [kVK_ANSI_Grave] = { 0xC0, 0x29 }, [kVK_ANSI_Comma] = { 0xBC, 0x33 }, [kVK_ANSI_Period] = { 0xBE, 0x34 },
    [kVK_ANSI_Slash] = { 0xBF, 0x35 }, [kVK_ISO_Section] = { 0xE2, 0x56 },
    [kVK_Return] = { 0x0D, 0x1C }, [kVK_Tab] = { 0x09, 0x0F }, [kVK_Space] = { 0x20, 0x39 }, [kVK_Delete] = { 0x08, 0x0E },
    [kVK_Escape] = { 0x1B, 0x01 },
    [kVK_Command] = { 0x5B, 0x15B }, [kVK_RightCommand] = { 0x5C, 0x15C }, [kVK_Shift] = { 0x10, 0x2A }, [kVK_RightShift] = { 0xA1, 0x36 },
    [kVK_CapsLock] = { 0x14, 0x3A }, [kVK_Option] = { 0x12, 0x38 }, [kVK_RightOption] = { 0xA5, 0x138 }, [kVK_Control] = { 0x11, 0x1D },
    [kVK_RightControl] = { 0xA3, 0x11D },
    [kVK_ANSI_Keypad0] = { 0x60, 0x52 }, [kVK_ANSI_Keypad1] = { 0x61, 0x4F }, [kVK_ANSI_Keypad2] = { 0x62, 0x50 },
    [kVK_ANSI_Keypad3] = { 0x63, 0x51 }, [kVK_ANSI_Keypad4] = { 0x64, 0x4B }, [kVK_ANSI_Keypad5] = { 0x65, 0x4C },
    [kVK_ANSI_Keypad6] = { 0x66, 0x4D }, [kVK_ANSI_Keypad7] = { 0x67, 0x47 }, [kVK_ANSI_Keypad8] = { 0x68, 0x48 },
    [kVK_ANSI_Keypad9] = { 0x69, 0x49 },
    [kVK_ANSI_KeypadDecimal] = { 0x6E, 0x53 }, [kVK_ANSI_KeypadMultiply] = { 0x6A, 0x37 }, [kVK_ANSI_KeypadPlus] = { 0x6B, 0x4E },
    [kVK_ANSI_KeypadClear] = { 0x90, 0x45 }, [kVK_ANSI_KeypadDivide] = { 0x6F, 0x135 }, [kVK_ANSI_KeypadEnter] = { 0x0D, 0x11C },
    [kVK_ANSI_KeypadMinus] = { 0x6D, 0x4A }, [kVK_ANSI_KeypadEquals] = { 0xBB, 0x0D },
    [kVK_F1] = { 0x70, 0x3B }, [kVK_F2] = { 0x71, 0x3C }, [kVK_F3] = { 0x72, 0x3D }, [kVK_F4] = { 0x73, 0x3E }, [kVK_F5] = { 0x74, 0x3F },
    [kVK_F6] = { 0x75, 0x40 }, [kVK_F7] = { 0x76, 0x41 }, [kVK_F8] = { 0x77, 0x42 }, [kVK_F9] = { 0x78, 0x43 }, [kVK_F10] = { 0x79, 0x44 },
    [kVK_F11] = { 0x7A, 0x57 }, [kVK_F12] = { 0x7B, 0x58 }, [kVK_F13] = { 0x7C, 0x64 }, [kVK_F14] = { 0x7D, 0x65 }, [kVK_F15] = { 0x7E, 0x66 },
    [kVK_F16] = { 0x7F, 0x67 }, [kVK_F17] = { 0x80, 0x68 }, [kVK_F18] = { 0x81, 0x69 }, [kVK_F19] = { 0x82, 0x6A }, [kVK_F20] = { 0x83, 0x6B },
    [kVK_Help] = { 0x2D, 0x152 }, [kVK_ForwardDelete] = { 0x2E, 0x153 }, [kVK_Home] = { 0x24, 0x147 }, [kVK_End] = { 0x23, 0x14F },
    [kVK_PageUp] = { 0x21, 0x149 }, [kVK_PageDown] = { 0x22, 0x151 }, [kVK_LeftArrow] = { 0x25, 0x14B }, [kVK_RightArrow] = { 0x27, 0x14D },
    [kVK_UpArrow] = { 0x26, 0x148 }, [kVK_DownArrow] = { 0x28, 0x150 },
};

// Modifier bits that events carry: shift 1, control 2, alt 4, command 8, caps lock 16; then the mouse's buttons
// at 32, 64 and 128 (left, right, middle), 256 and 512.
static uint64_t modifiers(NSEventModifierFlags f) {
    uint64_t m = 0;
    if (f & NSEventModifierFlagShift) m |= 1;
    if (f & NSEventModifierFlagControl) m |= 2;
    if (f & NSEventModifierFlagOption) m |= 4;
    // The right Option is AltGr on a layout other than the US one, which is Control and Alt.
    if ((f & NSEventModifierFlagOption) && (f & 0x40) && !mast_layout_us()) m |= 2;
    if (f & NSEventModifierFlagCommand) m |= 8;
    if (f & NSEventModifierFlagCapsLock) m |= 16;
    NSUInteger b = [NSEvent pressedMouseButtons];
    if (b & 1) m |= 32;
    if (b & 2) m |= 64;
    if (b & 4) m |= 128;
    if (b & 8) m |= 256;
    if (b & 16) m |= 512;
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

// EV_KEY's a to d for a key event, see MastWindowView.
static int plays(NSEvent *e) {
    NSWindow *w = [e window];
    if (mast_input_own()) return 1;
    for (int i = 0; w && i < SLOTS; i++) if (slots[i].used && slots[i].window == w) return slots[i].full_width != 0;
    return 0;
}
static void key_arguments(NSEvent *e, BOOL down, uint64_t *out_a, uint64_t *out_b, uint64_t *out_c, uint64_t *out_d) {
    unsigned code = [e keyCode];
    uint64_t vk = code < 128 ? key_of[code].vk : 0, scan = code < 128 ? key_of[code].scan : 0;
    uint64_t m = modifiers([e modifierFlags]);
    uint64_t ch = 0;
    if (down && [e type] == NSEventTypeKeyDown) {
        NSString *s = [e characters];
        if ([s length] > 0) ch = [s characterAtIndex:0];
        // Function keys and arrows come as private-use characters: none.
        if (ch >= 0xF700 && ch <= 0xF8FF) ch = 0;
    }
    // Another layout than the US one: its virtual keys, and what it types, with its dead keys and AltGr.
    if (mast_layout_key(code, &scan, &vk) && down && [e type] == NSEventTypeKeyDown) ch = mast_layout_typed(scan, m);
    // What the Mac's keyboard types by these keys isn't what Windows' does: 127 for the first, 3 for the number pad's Enter, 25 for Tab with
    // Shift. With Control the first two have characters of their own, and Delete has none.
    if (ch || vk == 0x2E) switch (vk) {
    case 0x08: ch = m & 2 ? 0x7F : 8; break;
    case 0x0D: ch = m & 2 ? 10 : 13; break;
    case 0x09: ch = 9; break;
    case 0x2E: ch = 0; break;
    }
    // a: virtual key and scan code, b: 1 for down, 0 for up, 2 for a repeat; c: the character; d: modifiers.
    *out_a = vk | (scan << 16); *out_b = down ? ([e isARepeat] ? 2 : 1) : 0; *out_c = ch; *out_d = m;
}
// The Mac's shortcuts as Windows programs know them: Command is Control, and moving by words and to the ends has keys of its own.
// Not for one that plays, in the full screen or reading the keyboard itself: there each key is what it is. Nor with
// `keys windows` among the game's options. `m` has the modifiers that are held, and gets those that the program sees.
static int mac_shortcut(uint64_t *vk, uint64_t *scan, uint64_t *m, uint64_t *ch) {
    static int off = -1;
    if (off < 0) { const char *e = getenv("MAST_GAME_KEYS"); off = e && !strcmp(e, "windows"); }
    uint64_t k = *vk, shift = *m & 1, to = 2;
    if (off || (*m & 2)) return 0;
    *ch = 0;
    if ((*m & 12) == 4) {   // Option: by words
        if (k != 0x25 && k != 0x27 && k != 0x08 && k != 0x2E) return 0;
        if (k == 0x08) *ch = 0x7F;
    } else if ((*m & 12) == 8) {
        if (k >= 'A' && k <= 'Z') {
            // Hide, Minimize and Quit are the Mac's own.
            if (k == 'H' || k == 'M' || k == 'Q') return 0;
            if (k == 'Z' && shift) { k = 'Y'; *scan = 0x15; shift = 0; }
            *ch = (k - 'A' + 1) | (mast_layout_us() ? 0 : 1ull << 33);
        }
        else if (k >= '0' && k <= '9') {}
        else switch (k) {
        case 0x0D: *ch = 10; break;
        case 0xBB: case 0xBD: case 0xBC: case 0xBF: break;                      // larger, smaller, the settings, a comment
        case 0xBE: k = 0x1B; *scan = 1; *ch = 27; to = 0; break;                // Command and a full stop cancels
        case 0xDB: k = 0x25; *scan = 0x14B; to = 4; break;                      // back, and forward
        case 0xDD: k = 0x27; *scan = 0x14D; to = 4; break;
        case 0x25: k = 0x24; *scan = 0x147; to = 0; break;                      // the line's ends, and the text's
        case 0x27: k = 0x23; *scan = 0x14F; to = 0; break;
        case 0x26: k = 0x24; *scan = 0x147; break;
        case 0x28: k = 0x23; *scan = 0x14F; break;
        default: return 0;
        }
    } else return 0;
    *vk = k; *m = (*m & ~15ull) | shift | to;
    return 1;
}
// Sends a shortcut's keys, all of them: the modifiers go to what the program is to see and back, and the key down and up, since the
// Mac tells of no key that is let go while Command is down. `send` gets EV_KEY's a to d.
static uint64_t under_command[128];      // the keys that went down with Command: the Mac doesn't tell when they are let go, so they are when it is
static uint8_t shortcut_down[128];      // by the Mac's key codes: their own ends are not to be told
static BOOL shortcut(NSEvent *e, BOOL down, void (^send)(uint64_t, uint64_t, uint64_t, uint64_t)) {
    unsigned code = [e keyCode];
    if (code >= 128) return NO;
    if (!down) { BOOL was = shortcut_down[code]; shortcut_down[code] = 0; return was; }
    shortcut_down[code] = 0;
    uint64_t a, b, c, d;
    key_arguments(e, down, &a, &b, &c, &d);
    uint64_t vk = a & 0xFFFF, scan = a >> 16, held = d, m = d, ch = 0;
    if (plays(e) || !mac_shortcut(&vk, &scan, &m, &ch)) return NO;
    shortcut_down[code] = 1;
    // Control first and last, so that Alt never comes and goes alone: that would open the menu bar.
    static const struct { uint64_t bit, left, right; } mods[] = { { 2, 0x11 | 0x1D << 16, 0 }, { 1, 0x10 | 0x2A << 16, 0x10 | 0x36 << 16 }, { 4, 0x12 | 0x38 << 16, 0x12 | 0x138 << 16 } };
    NSUInteger f = [e modifierFlags];
    uint64_t now = held & 7, want = m & 7, rest = held & ~15ull;
    for (int i = 0; i < 3; i++) {
        if (!((now ^ want) & mods[i].bit)) continue;
        now ^= mods[i].bit;
        // The side that is held.
        BOOL right = mods[i].bit == 1 ? (f & 4) && !(f & 2) : mods[i].bit == 4 ? (f & 0x40) && !(f & 0x20) : NO;
        send(right ? mods[i].right : mods[i].left, (now & mods[i].bit) != 0, 0, now | rest);
    }
    send(vk | scan << 16, b, ch, want | rest);
    send(vk | scan << 16, 0, 0, want | rest);
    for (int i = 2; i >= 0; i--) {
        if (!((now ^ held) & mods[i].bit)) continue;
        now ^= mods[i].bit;
        BOOL right = mods[i].bit == 1 ? (f & 4) && !(f & 2) : mods[i].bit == 4 ? (f & 0x40) && !(f & 0x20) : NO;
        // With Control still told, Alt coming back isn't the menu's key.
        send(right ? mods[i].right : mods[i].left, (now & mods[i].bit) != 0, 0, now | rest);
    }
    return YES;
}
// A run with MAST_INPUT_SCRIPT is the script's alone: the real keyboard and mouse don't reach the program, its windows
// don't take the Mac's focus from whoever is at it, and which of them is active is kept here, as AppKit would: the
// one shown or activated last, and the next one when that goes.
static int scripted;
static int script_key_slot = -1;
static uint64_t script_ignored;
static void in_front_again(int i);
static void keys_elsewhere(BOOL front, uint64_t caps);
static void script_make_key(int i) {
    if (i == script_key_slot) return;
    int old = script_key_slot;
    script_key_slot = i;
    if (old >= 0 && slots[old].used) to_runtime(EV_ACTIVATE, slots[old].id, 0, 0, 0, 0);
    if (i < 0 && old >= 0 && slots[old].used) to_runtime(EV_ACTIVATE, slots[old].id, 2, 0, 0, 0);
    if ((i < 0) != (old < 0)) keys_elsewhere(i >= 0, 2);
    if (i >= 0 && slots[i].used) { in_front_again(i); to_runtime(EV_ACTIVATE, slots[i].id, 1, 0, 0, 0); }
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
// The program minimizes its window. The Mac takes a while for that and does nothing else with the window meanwhile, and some games
// minimize theirs and restore it at once, to come to the front. So it begins a moment later, if the program still wants it.
static void shrink(int i) {
    uint64_t id = slots[i].id;
    slots[i].small = 1;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        Slot *s = &slots[i];
        if (!s->used || s->id != id || !s->window || !s->small || s->shrinks || [s->window isMiniaturized]) return;
        s->shrinks = 1;
        [s->window miniaturize:nil];
    });
}
// Whether an event of the real keyboard or mouse is to be ignored; presses are counted, for the script's log.
static BOOL script_own;
static BOOL not_the_script(BOOL press) { if (script_own) return NO; if (scripted && press) script_ignored++; return scripted != 0; }
// ClipCursor's rectangle, on the screen from its top left, for the window that asked. While that window has the
// keyboard, the Mac's pointer is let go of the mouse and moved here by what the mouse moves, so it never leaves.
static int clip_slot = -1, held;
static CGRect clip, clip_asked;
static CGPoint held_at;
static void keep_inside(void) {
    held_at.x = fmin(fmax(held_at.x, clip.origin.x), clip.origin.x + fmax(clip.size.width - 1, 0));
    held_at.y = fmin(fmax(held_at.y, clip.origin.y), clip.origin.y + fmax(clip.size.height - 1, 0));
}
// How the picture of a window lies in its view: as it is, or for one that fills the screen, as large as fits.
static void fit_of(int i, double *scale, double *x, double *y) {
    *scale = 1; *x = *y = 0;
    Slot *s = &slots[i];
    if (!s->full_width || !s->view) return;
    NSSize v = [s->view bounds].size;
    double k = fmin(v.width / s->full_width, v.height / s->full_height);
    if (k <= 0) return;
    *scale = k;
    *x = (v.width - s->full_width * k) / 2;
    *y = (v.height - s->full_height * k) / 2;
}
static uint64_t from_window(int64_t x, int64_t y) { return 1ull << 63 | ((uint64_t)(x + 0x8000) & 0xFFFF) << 32 | ((uint64_t)(y + 0x4000) & 0x7FFF) << 48; }
static NSPoint in_program(int i, NSPoint p) { double k, x, y; fit_of(i, &k, &x, &y); return NSMakePoint((p.x - x) / k, (p.y - y) / k); }
NSRect mast_ui_voice_place(uint64_t id, NSRect r) {
    Slot *s = slot_with(id);
    if (!s || !s->window || !s->view) return NSZeroRect;
    double k, x, y;
    fit_of((int)(s - slots), &k, &x, &y);
    return [s->window convertRectToScreen:[s->view convertRect:NSMakeRect(x + r.origin.x * k, y + r.origin.y * k, r.size.width * k, r.size.height * k) toView:nil]];
}
int mast_ui_voice_active(uint64_t id) { Slot *s = slot_with(id); return s && s->window && (scripted ? script_key_slot == s - slots : [s->window isKeyWindow]); }
// A point of the program's screen on the Mac's, from the top left of both: while a window fills the screen, where its
// picture has it.
static CGPoint on_mac(CGPoint p) {
    for (int i = 0; i < SLOTS; i++) {
        Slot *s = &slots[i];
        if (!s->used || !s->full_width || !s->full || !s->view || ![s->window isVisible]) continue;
        double k, x, y;
        fit_of(i, &k, &x, &y);
        NSPoint q = [s->window convertPointToScreen:[s->view convertPoint:NSMakePoint(x + p.x * k, y + p.y * k) toView:nil]];
        return CGPointMake(q.x, [[[NSScreen screens] firstObject] frame].size.height - q.y);
    }
    return p;
}
// Without a ClipCursor that holds it: a game that fills the screen has the mouse for itself, also while it shows its cursor, in
// a menu. The pointer would wander to another display, and a click there would take the keyboard away. Command-Tab leaves. In
// a window that doesn't cover its display, or that no engine draws in, only a hidden pointer is held.
static int cursor_hidden;
extern int mast_bridge_draws_in(uint64_t slot);
// AppKit's, in the window's coordinates; the headers don't have it, so whether it is there is asked first.
@interface NSWindow (MastConfines) @property NSRect mouseConfinementRect; @end
static NSWindow *confined;                  // compared only: its window may be gone
void mast_log_display(const char *format, ...);
static int has_the_mouse(void) {
    for (int i = 0; i < SLOTS; i++) {
        Slot *s = &slots[i];
        if (!s->used || !s->full_width || !s->window || ![s->window isKeyWindow] || ![s->window isVisible]) continue;
        if (s->full && cursor_hidden) return i;
        NSScreen *on = [s->window screen];
        if (on && !s->moving && NSContainsRect([s->window frame], [on frame]) && (cursor_hidden || mast_bridge_draws_in((uint64_t)i + 1))) return i;
        return -1;
    }
    return -1;
}
// The Mac counts a jump that a program makes as the mouse's in the next event. A pointer moved after each event would never
// stop, so a hidden one stays parked while its place is only counted. One that is seen, where the Mac can't confine it, moves.
static void show_place(void) { if (!cursor_hidden) CGWarpMouseCursorPosition(held_at); }
// What asks the person something over the program's windows, see `ask`.
static NSWindow *asker;
static void hold_pointer(void) {
    int asked = clip_slot >= 0 && slots[clip_slot].used && [slots[clip_slot].window isKeyWindow];
    int who = asked ? clip_slot : has_the_mouse();
    CGRect whole = clip_asked;
    if (!asked && who >= 0) {
        NSRect f = [slots[who].window frame];
        whole = CGRectMake(f.origin.x, [[[NSScreen screens] firstObject] frame].size.height - NSMaxY(f), f.size.width, f.size.height);
    } else if (asked && slots[who].full_width) {
        CGPoint a = on_mac(clip_asked.origin), b = on_mac(CGPointMake(CGRectGetMaxX(clip_asked), CGRectGetMaxY(clip_asked)));
        whole = CGRectMake(a.x, a.y, b.x - a.x, b.y - a.y);
    }
    int keep = !scripted && !asker && who >= 0 && [NSApp isActive];
    // A pointer that the person sees stays the Mac's own, which confines it: moved by Mast, each move would count in the next.
    NSWindow *in = keep && !cursor_hidden && [NSWindow instancesRespondToSelector:@selector(setMouseConfinementRect:)] ? slots[who].window : nil;
    int hold = keep && !in && (asked || cursor_hidden);
    if (hold != held || in != confined) mast_log_display("the pointer is %s: ClipCursor of window %d, window %d has the mouse, cursor %s, program %s", hold ? "held" : in ? "confined" : "free", clip_slot + 1, who + 1, cursor_hidden ? "hidden" : "shown", [NSApp isActive] ? "in front" : "behind");
    if (hold) {
        clip = whole;
        CGPoint before = held_at;
        if (!held) { CGEventRef now = CGEventCreate(NULL); before = held_at = CGEventGetLocation(now); CFRelease(now); }
        keep_inside();
        if (!held) CGAssociateMouseAndMouseCursorPosition(false);
        if (!CGPointEqualToPoint(before, held_at)) show_place();
        if (!held) CGWarpMouseCursorPosition(held_at);
    } else if (held) {
        // Where the program has it, which the parked one wasn't.
        CGWarpMouseCursorPosition(held_at);
        CGAssociateMouseAndMouseCursorPosition(true);
    }
    held = hold;
    if (confined && confined != in) { for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].window == confined) [confined setMouseConfinementRect:NSZeroRect]; }
    if (in) {
        NSRect at = NSMakeRect(whole.origin.x, [[[NSScreen screens] firstObject] frame].size.height - whole.origin.y - whole.size.height, whole.size.width, whole.size.height);
        at = [in convertRectFromScreen:at];
        if (confined != in || !NSEqualRects(at, [in mouseConfinementRect])) [in setMouseConfinementRect:at];
    }
    confined = in;
}
static void tell_place(int i);
@interface MastWindowView : NSView <NSTextInputClient> { @public int slot; NSEventModifierFlags last; NSMutableAttributedString *marked; BOOL composed; NSEvent *pressed; } @end
// The Mac's input methods, as Pinyin, Kotoeri or Rime: one of them is chosen in the menu bar, not a keyboard layout alone. What they make
// goes to the program as characters, see insertText, and the keys that made it not as keys, as with Windows' own input methods. Not for
// a game that fills the screen or reads the keyboard itself, where each key is what it is.
static BOOL composing(NSEvent *e) {
    if (plays(e) || ([e modifierFlags] & (NSEventModifierFlagCommand | NSEventModifierFlagControl))) return NO;
    TISInputSourceRef now = TISCopyCurrentKeyboardInputSource();
    if (!now) return NO;
    CFStringRef type = TISGetInputSourceProperty(now, kTISPropertyInputSourceType);
    BOOL method = type && (CFEqual(type, kTISTypeKeyboardInputMode) || CFEqual(type, kTISTypeKeyboardInputMethodModeEnabled)
        || CFEqual(type, kTISTypeKeyboardInputMethodWithoutModes));
    CFRelease(now);
    return method;
}
// The keys that an input method took, whose letting go the program doesn't hear either.
static uint8_t composed_keys[128];
// Another program has the keyboard now, or this one again (`front`). The Mac doesn't tell a program behind others when a key is let go: all that
// are down count as let go, for the runtime, for the engines, and for what flagsChanged compares with. On the main thread, which
// doesn't hold the runtime's lock here: to_runtime takes it for the event and waits for nothing with it.
static void keys_elsewhere(BOOL front, uint64_t caps) {
    if (!front) mast_input_release();
    memset(under_command, 0, sizeof under_command);
    memset(shortcut_down, 0, sizeof shortcut_down);
    for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].view) {
        MastWindowView *v = (MastWindowView *)slots[i].view;
        v->last = caps == 1 || (caps > 1 && (v->last & NSEventModifierFlagCapsLock)) ? NSEventModifierFlagCapsLock : 0;
    }
    to_runtime(EV_KEYS, 0, front, caps, 0, 0);
}
@implementation MastWindowView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (BOOL)wantsUpdateLayer { return YES; }
- (void)updateLayer { to_runtime(EV_EXPOSE, slots[slot].id, 0, 0, 0, 0); }
// VoiceOver, see voice.m: what is in the window in place of the view itself. One that fills the screen, a game's, is one element with
// the window's title, and the program isn't asked.
- (BOOL)isAccessibilityElement { return slots[slot].full_width != 0; }
- (NSAccessibilityRole)accessibilityRole { return slots[slot].full_width ? NSAccessibilityImageRole : NSAccessibilityGroupRole; }
- (NSString *)accessibilityLabel { return slots[slot].full_width ? [[self window] title] : nil; }
- (NSArray *)accessibilityChildren { return slots[slot].full_width ? @[] : mast_voice_children(slots[slot].id); }
- (id)accessibilityFocusedUIElement { return slots[slot].full_width ? self : mast_voice_focused(slots[slot].id) ?: self; }
- (id)accessibilityHitTest:(NSPoint)at { return slots[slot].full_width ? self : mast_voice_hit(slots[slot].id, at) ?: NSAccessibilityUnignoredAncestor(self); }
- (void)mouse:(NSEvent *)e kind:(uint64_t)kind {
    if (not_the_script(kind >= 1 && kind <= 3)) return;
    if (kind == 0) mast_input_moved(e); else mast_input_button((uint32_t)[e buttonNumber], kind <= 3);
    NSPoint p = [e locationInWindow];
    // An engine's picture may have come after the window filled the screen.
    if (kind == 0 && !held && !confined && slots[slot].full_width) hold_pointer();
    if (held) {
        if (kind == 0) { held_at.x += [e deltaX]; held_at.y += [e deltaY]; keep_inside(); show_place(); }
        p = [[self window] convertPointFromScreen:NSMakePoint(held_at.x, [[[NSScreen screens] firstObject] frame].size.height - held_at.y)];
    }
    p = in_program(slot, [self convertPoint:p fromView:nil]);
    int64_t x = (int64_t)floor(p.x), y = (int64_t)floor(p.y);
    // a: what happened (0 move, 1 to 3 a button down, 4 to 6 up, 7 to 9 a double click; 10 to 12 the same of the
    // fourth button, 13 to 15 of the fifth), b: x, c: y, d: modifiers.
    uint64_t what = kind;
    if (kind >= 1 && kind <= 3 && [e clickCount] == 2) what = kind + 6;
    if (kind == 3 || kind == 6) {
        if ([e buttonNumber] > 4) return;
        if ([e buttonNumber] > 2) what = 10 + 3 * ([e buttonNumber] - 3) + (what - 3) / 3;
    }
    uint64_t base = 0;
    if (!held && !slots[slot].full_width) {
        NSPoint at = [NSEvent mouseLocation];
        base = from_window((int64_t)floor(at.x) - x, (int64_t)floor(screen_height - at.y) - y);
    }
    to_runtime(EV_MOUSE, slots[slot].id, what, (uint64_t)x, (uint64_t)y, modifiers([e modifierFlags]) | base);
}
// A drag over a window, as OLE's drop targets see it: EV_DRAG with a: what it carries (see drag_payload) when it
// enters or drops, b and c: the point, as a mouse's, and d: the phase (0 enters, 1 moves, 2 leaves, 3 drops) in its
// low byte, the modifiers above it, the operations the source allows as DROPEFFECT's bits from bit 16, and bit 24
// when the drag comes from outside this process. The answer is the effect the program last gave.
- (void)drag:(id<NSDraggingInfo>)info phase:(uint64_t)phase {
    NSPoint at = in_program(slot, [self convertPoint:[info draggingLocation] fromView:nil]);
    NSDragOperation ops = [info draggingSourceOperationMask];
    uint64_t allowed = ((ops & NSDragOperationCopy) ? 1 : 0) | ((ops & (NSDragOperationMove | NSDragOperationGeneric)) ? 2 : 0) | ((ops & NSDragOperationLink) ? 4 : 0);
    uint64_t outside = [[info draggingSource] isKindOfClass:[MastDragSource class]] ? 0 : 1;
    uint64_t payload = (phase == 0 || phase == 3) ? (uint64_t)drag_payload([info draggingPasteboard]) : 0;
    uint64_t d = phase | ((modifiers([NSEvent modifierFlags]) & 0xFF) << 8) | (allowed << 16) | (outside << 24);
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
// The pointer goes to the desktop or to another program. One that is held stays, whatever the Mac says.
- (void)mouseExited:(NSEvent *)e {
    if (held || confined || not_the_script(NO)) return;
    NSPoint at = [NSEvent mouseLocation];
    to_runtime(EV_LEAVE, slots[slot].id, 0, (uint64_t)(int64_t)floor(at.x), (uint64_t)(int64_t)floor(screen_height - at.y), 0);
}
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
    NSPoint p = in_program(slot, [self convertPoint:[e locationInWindow] fromView:nil]);
    // Windows' units: 120 a notch. Precise deltas are points.
    double dy = [e scrollingDeltaY], dx = [e scrollingDeltaX];
    if ([e hasPreciseScrollingDeltas]) { dy *= 4; dx *= 4; } else { dy *= 120; dx *= 120; }
    uint64_t xy = ((uint64_t)(uint32_t)(int32_t)floor(p.x)) | ((uint64_t)(uint32_t)(int32_t)floor(p.y) << 32);
    uint64_t d = ((uint64_t)(uint32_t)(int32_t)lround(dy)) | ((uint64_t)(uint32_t)(int32_t)lround(dx) << 32);
    mast_input_wheel((int32_t)-lround(dx), (int32_t)lround(dy));
    to_runtime(EV_WHEEL, slots[slot].id, xy, d, modifiers([e modifierFlags]), 0);
}
- (void)key:(NSEvent *)e down:(BOOL)down {
    if (not_the_script(down)) return;
    unsigned code = [e keyCode];
    if (!down && code < 128 && composed_keys[code]) { composed_keys[code] = 0; return; }
    // While the input method has text that isn't typed yet, each key is its own; otherwise one that it doesn't take, as an arrow, is the
    // program's as usual.
    if (down && ([marked length] || composing(e))) {
        composed = NO;
        pressed = [marked length] ? nil : e;
        [self interpretKeyEvents:@[e]];
        pressed = nil;
        if (composed) { if (code < 128) composed_keys[code] = 1; return; }
    }
    if (shortcut(e, down, ^(uint64_t a, uint64_t b, uint64_t c, uint64_t d) {
        mast_input_key(a & 0xFFFF, a >> 16 & 0x1FF, b != 0, b == 2);
        to_runtime(EV_KEY, slots[slot].id, a, b, c, d);
    })) return;
    uint64_t a, b, c, d;
    key_arguments(e, down, &a, &b, &c, &d);
    if ([e keyCode] < 128) under_command[[e keyCode]] = down && ([e modifierFlags] & NSEventModifierFlagCommand) ? a : 0;
    mast_input_key(a & 0xFFFF, a >> 16 & 0x1FF, down, down && [e isARepeat]);
    to_runtime(EV_KEY, slots[slot].id, a, b, c, d);
}
- (void)keyDown:(NSEvent *)e { [self key:e down:YES]; }
- (void)keyUp:(NSEvent *)e { [self key:e down:NO]; }
// NSTextInputClient, for the input methods. The text goes to the program a character at a time as VK_PACKET, as SendInput's
// KEYEVENTF_UNICODE does, and TranslateMessage makes WM_CHAR of each. The text being composed isn't the program's: the Mac shows it
// in the input method's own window.
- (void)insertText:(id)text replacementRange:(NSRange)range {
    NSString *t = [text isKindOfClass:[NSAttributedString class]] ? [text string] : text;
    // The key's own character, with nothing composed before, as a method in its Latin mode types: the program's, as a key.
    if (pressed && [t isEqualToString:[pressed characters]]) return;
    [marked release]; marked = nil;
    composed = YES;
    for (NSUInteger i = 0; i < [t length]; i++) {
        uint64_t unit = [t characterAtIndex:i];
        to_runtime(EV_KEY, slots[slot].id, 0xE7, 1, unit, 0);
        to_runtime(EV_KEY, slots[slot].id, 0xE7, 0, unit, 0);
    }
}
- (void)setMarkedText:(id)text selectedRange:(NSRange)selected replacementRange:(NSRange)range {
    [marked release];
    marked = [text isKindOfClass:[NSAttributedString class]] ? [text mutableCopy] : [[NSMutableAttributedString alloc] initWithString:text];
    composed = YES;
}
- (void)unmarkText { [marked release]; marked = nil; }
- (BOOL)hasMarkedText { return [marked length] != 0; }
- (NSRange)markedRange { return [marked length] ? NSMakeRange(0, [marked length]) : NSMakeRange(NSNotFound, 0); }
- (NSRange)selectedRange { return NSMakeRange([marked length], 0); }
- (NSArray<NSAttributedStringKey> *)validAttributesForMarkedText { return @[]; }
- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual { return nil; }
- (NSUInteger)characterIndexForPoint:(NSPoint)point { return NSNotFound; }
// Where the input method's window goes: the window's bottom left, as Mast doesn't know where the program's caret is.
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual {
    NSRect r = NSMakeRect(0, [self bounds].size.height - 20, 1, 20);
    return [[self window] convertRectToScreen:[self convertRect:r toView:nil]];
}
// A key that the input method gives back, as Return or an arrow with nothing composed: the program's, as a key.
- (void)doCommandBySelector:(SEL)selector { composed = NO; }
- (void)flagsChanged:(NSEvent *)e {
    NSEventModifierFlags f = [e modifierFlags], changed = f ^ last;
    last = f;
    if (not_the_script(NO)) return;
    if ((changed & NSEventModifierFlagCommand) && !(f & NSEventModifierFlagCommand)) for (int i = 0; i < 128; i++) if (under_command[i]) {
        mast_input_key(under_command[i] & 0xFFFF, under_command[i] >> 16 & 0x1FF, 0, 0);
        to_runtime(EV_KEY, slots[slot].id, under_command[i], 0, 0, modifiers(f));
        under_command[i] = 0;
    }
    // The key itself says whether it is the left one or the right one: 56 and 60 Shift, 59 and 62 Control, 58 and 61
    // Option, 55 and 54 Command, 57 Caps Lock. Its flag stays set while the other of the two is down; the bits below
    // it are each key's own (IOKit's NX_DEVICE ones).
    static const struct { unsigned short code; NSUInteger flag; uint16_t vk, scan; } keys[] = {
        { 56, 0x2, 0x10, 0x2A }, { 60, 0x4, 0x10, 0x36 }, { 59, 0x1, 0x11, 0x1D }, { 62, 0x2000, 0x11, 0x11D }, { 58, 0x20, 0x12, 0x38 },
        { 61, 0x40, 0x12, 0x138 }, { 55, 0x8, 0x5B, 0x15B }, { 54, 0x10, 0x5C, 0x15C }, { 57, NSEventModifierFlagCapsLock, 0x14, 0x3A },
    };
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        if (keys[i].code != [e keyCode] || !(changed & keys[i].flag)) continue;
        int down = (f & keys[i].flag) != 0;
        // Caps Lock says only that it is on or off: a press each time.
        if (keys[i].code == 57) mast_input_key(keys[i].vk, keys[i].scan, 1, 0);
        mast_input_key(keys[i].vk, keys[i].scan, keys[i].code == 57 ? 0 : down, 0);
        // AltGr is Control and then Alt to programs, see `modifiers`.
        int altgr = keys[i].code == 61 && !mast_layout_us();
        if (altgr) to_runtime(EV_KEY, slots[slot].id, 0x11 | 0x1Dull << 16, down, 0, (modifiers(f) & ~4ull) | (down ? 2 : 0));
        // Command is the Mac's own, see key_arguments.
        if (keys[i].vk < 0x5B) to_runtime(EV_KEY, slots[slot].id, keys[i].vk | ((uint64_t)keys[i].scan << 16), down, 0, modifiers(f));
    }
}
- (BOOL)performKeyEquivalent:(NSEvent *)e {
    // Command's own keys go to the Mac's menus; those that are a program's shortcuts to it.
    uint64_t a, b, m, c;
    key_arguments(e, YES, &a, &b, &c, &m);
    uint64_t vk = a & 0xFFFF, scan = a >> 16;
    if ((m & 8) && !plays(e) && mac_shortcut(&vk, &scan, &m, &c)) { [self keyDown:e]; return YES; }
    return NO;
}
@end

// A window without a title bar can have the keyboard too, unless the program made it not to.
@interface MastWindow : NSWindow { @public int slot; } @end
@implementation MastWindow
- (BOOL)canBecomeKeyWindow { return !(slots[slot].flags & W_QUIET); }
- (BOOL)canBecomeMainWindow { return !(slots[slot].flags & (W_QUIET | W_TOOL)); }
// The Mac keeps windows below its menu bar. One without a title bar is where the program put it, as on Windows.
- (id)accessibilityFocusedUIElement { return [slots[slot].view accessibilityFocusedUIElement] ?: self; }
- (NSRect)constrainFrameRect:(NSRect)r toScreen:(NSScreen *)on { return slots[slot].flags & W_TITLED ? [super constrainFrameRect:r toScreen:on] : r; }
@end

static NSRect mac_rect(int64_t x, int64_t y, int64_t w, int64_t h) {
    return NSMakeRect(x, screen_height - (y + h), w, h);
}
static NSWindowStyleMask mask_of(uint64_t flags) {
    if (!(flags & W_TITLED)) return NSWindowStyleMaskBorderless | ((flags & W_MINIMIZABLE) ? NSWindowStyleMaskMiniaturizable : 0);
    return NSWindowStyleMaskTitled | ((flags & W_RESIZABLE) ? NSWindowStyleMaskResizable : 0) | ((flags & W_CLOSABLE) ? NSWindowStyleMaskClosable : 0)
        | ((flags & W_MINIMIZABLE) ? NSWindowStyleMaskMiniaturizable : 0);
}

// Full screen. A program's window that covers its screen gets the Mac's full screen, in a space of its own, and its
// picture as large as fits, whatever size the program thinks the screen has. The Mac takes its time over that and says
// when it is done; `full_step` goes on from there toward what the program wants by then. If the person leaves full
// screen, the window stays as they put it, with the same picture in it, until they or the program want it back.
// MAST_FULL_SCREEN=window, for tests, does all of it in an ordinary window.
// The slot whose window gets the style or frame that the program gave it, on the main thread: the sizes that it has on the way
// aren't the person's doing, and the program doesn't hear of them.
static int framed = -1;
extern void mast_bridge_place_layers(uint64_t slot);
static int no_space(void);
// Whether the program is in front in full screen, for the display's ramp.
static void tell_front(void) {
    int full = 0;
    if (no_space() == 2) { mast_dock_front(0); return; }
    for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].window && slots[i].full && slots[i].full_width) full = 1;
    mast_dock_front(full && ([NSApp isActive] || no_space()));
}
static void lay_out(int i) {
    Slot *s = &slots[i];
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    [[s->view layer] setContentsGravity:s->full_width ? kCAGravityResizeAspect : kCAGravityTopLeft];
    [[s->view layer] setMagnificationFilter:s->full_width ? kCAFilterLinear : kCAFilterNearest];
    [[s->view layer] setBackgroundColor:s->alphas ? NULL : [(s->full_width ? [NSColor blackColor] : [NSColor windowBackgroundColor]) CGColor]];
    [CATransaction commit];
    mast_bridge_place_layers((uint64_t)i + 1);
    hold_pointer();
    tell_front();
}
static void put_back(int i) {
    Slot *s = &slots[i];
    int was = framed;
    framed = i;
    [s->window setStyleMask:mask_of(s->flags)];
    [s->window setLevel:(s->flags & W_TOPMOST) ? NSFloatingWindowLevel : NSNormalWindowLevel];
    [s->window setFrame:[s->window frameRectForContentRect:mac_rect(s->x, s->y, s->width > 0 ? s->width : 1, s->height > 0 ? s->height : 1)] display:YES];
    [s->window makeFirstResponder:s->view];
    framed = was;
}
// 1 for tests, 2 if a person wants the game in a window, see runtime/src/options.rt.
static int no_space(void) {
    static int is = -1;
    if (is < 0) {
        const char *e = getenv("MAST_FULL_SCREEN"), *d = getenv("MAST_GAME_DISPLAY");
        is = e && !strcmp(e, "window") ? 1 : d && !strcmp(d, "window") ? 2 : 0;
    }
    return is;
}
// Where a game that a person wants in a window gets its picture: most of the display's free part, in the picture's own shape.
#include <stdarg.h>
#include <sys/stat.h>
static NSRect window_for(NSWindow *w, int64_t width, int64_t height) {
    NSRect all = [([w screen] ?: [NSScreen mainScreen]) visibleFrame], room = [w contentRectForFrameRect:all];
    double k = fmin(1, 0.9 * fmin(room.size.width / width, room.size.height / height));
    NSSize size = NSMakeSize(floor(width * k), floor(height * k));
    return [w frameRectForContentRect:NSMakeRect(floor(NSMidX(room) - size.width / 2), floor(NSMidY(room) - size.height / 2), size.width, size.height)];
}
// "log yes": what happens to the game's windows and the display's mode, a line each, in Mast's folder of logs.
void mast_log_display(const char *format, ...) {
    static _Atomic int state;
    static FILE *file;
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static int told = -1;
    if (told < 0) { const char *l = getenv("MAST_LOG"); told = (l && !strcmp(l, "info")) || getenv("MAST_TRACE_FILES") != NULL; }
    if (told) {
        extern int64_t mast_log(const void *at, int64_t size);
        char text[600], line[700];
        va_list with;
        va_start(with, format);
        vsnprintf(text, sizeof text, format, with);
        va_end(with);
        int n = snprintf(line, sizeof line, "mast: %d: %s\n", getpid(), text);
        mast_log(line, n);
    }
    if (state == 2) return;
    pthread_mutex_lock(&lock);
    if (!state) {
        const char *e = getenv("MAST_GAME_LOG"), *program = getenv("MAST_GAME_PROGRAM"), *home = getenv("HOME");
        if (e && !strcmp(e, "yes") && home) {
            char path[1400];
            const char *name = program && strrchr(program, '/') ? strrchr(program, '/') + 1 : "program";
            snprintf(path, sizeof path, "%s/Library/Logs/Mast", home);
            mkdir(path, 0755);
            snprintf(path, sizeof path, "%s/Library/Logs/Mast/%.200s-display.log", home, name);
            file = fopen(path, "w");
        }
        state = file ? 1 : 2;
    }
    // Up to 64 MB: a game that changes its window without end mustn't fill the disk.
    if (file && ftello(file) < 64 << 20) {
        struct timespec now;
        struct tm local;
        clock_gettime(CLOCK_REALTIME, &now);
        localtime_r(&now.tv_sec, &local);
        fprintf(file, "%02d:%02d:%02d.%03ld ", local.tm_hour, local.tm_min, local.tm_sec, now.tv_nsec / 1000000);
        va_list more;
        va_start(more, format);
        vfprintf(file, format, more);
        va_end(more);
        fputc('\n', file);
        fflush(file);
    }
    pthread_mutex_unlock(&lock);
}
// A game lays a black window over the whole screen behind its own: a disabled tool window, which a person never sees on Windows. In full screen
// the game has a space of its own and that window doesn't: it lay black over the desktop, and the Mac went to it in the middle of the game.
// So it is off the Mac's screen for as long as another of the program's windows is in full screen, and the program doesn't hear of it.
static BOOL behind_a_game(int i) {
    if (!slots[i].backdrop) return NO;
    for (int k = 0; k < SLOTS; k++) if (k != i && slots[k].used && slots[k].window && (slots[k].full_width || slots[k].full || slots[k].moving)) return YES;
    return NO;
}
static void backdrops(void) {
    for (int i = 0; i < SLOTS; i++) {
        Slot *s = &slots[i];
        if (!s->used || !s->window || !(s->backdrop || s->away)) continue;
        BOOL off = behind_a_game(i);
        if (off && !s->away && [s->window isVisible]) { mast_log_display("window %d lies behind the game and is off the screen", i + 1); s->away = YES; [s->window orderOut:nil]; }
        else if (!off && s->away) { s->away = NO; if (!s->hidden) [s->window orderBack:nil]; }
    }
}
static void full_step(int i) {
    Slot *s = &slots[i];
    NSWindow *w = s->window;
    backdrops();
    if (!w || s->moving) return;
    BOOL want = s->full_width != 0 && [w isVisible] && !s->left;
    if (want == (s->full != 0)) { lay_out(i); return; }
    if (want) {
        [w setLevel:NSNormalWindowLevel];
        [w setStyleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable];
        [w setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];
        [w makeFirstResponder:s->view];
    }
    if (no_space()) {
        s->full = want;
        if (want) [w setFrame:no_space() == 2 ? window_for(w, s->full_width, s->full_height) : [w frameRectForContentRect:mac_rect(100, 100, 960, 600)] display:YES]; else put_back(i);
        lay_out(i);
        return;
    }
    s->moving = 1;
    s->leaving = !want;
    lay_out(i);
    [w toggleFullScreen:nil];
}

// A game that fills the screen gives back the display's mode and minimizes its window as another program comes to the front.
// It would leave its space then, and lie over the other program with nothing in it. It stays there instead, as it is, until the
// person comes back; most take the screen again at once, and one that doesn't gets its window after all.
static void let_go(int i) {
    Slot *s = &slots[i];
    if (!s->dropped) return;
    mast_log_display("window %d doesn't fill the screen any more", i + 1);
    s->dropped = 0;
    s->full_width = s->full_height = 0;
    s->low = 0;
    full_step(i);
}
static void in_front_again(int i) {
    if (slots[i].low) { slots[i].low = 0; to_runtime(EV_MINIMIZE, slots[i].id, 0, 0, 0, 0); }
    if (!slots[i].dropped) return;
    uint64_t id = slots[i].id;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 1500 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        // Gone again meanwhile: then it is for the next time.
        if (slots[i].used && slots[i].id == id && (scripted ? script_key_slot >= 0 : [NSApp isActive])) let_go(i);
    });
}
@interface MastDelegate : NSObject <NSWindowDelegate, NSApplicationDelegate> @end
// The program's icon, as the Dock and the app switcher show it. See UI_IDENTITY.
static NSImage *shown_icon;
static void show_icon(void) {
    if (!shown_icon) return;
    [NSApp setApplicationIconImage:shown_icon];
    [[NSApp dockTile] display];
}
// A process is in the Dock once it shows a window of its program, and not for having started this code: one with an icon in the tray, or a
// helper that waits for messages, has none on Windows' taskbar either. It leaves before it ends, or the Dock would keep it among the
// recent apps, under the name of its bundle.
static BOOL in_dock;
// Windows lets a program behind others go on as before. The Mac would slow its timers and its network down after a while (App Nap),
// and a game would lose its server.
static void stay_awake(BOOL on) {
    static id<NSObject> activity;
    if (on == (activity != nil)) return;
    if (on) activity = [[[NSProcessInfo processInfo] beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"A Windows program has a window"] retain];
    else { [[NSProcessInfo processInfo] endActivity:activity]; [activity release]; activity = nil; }
}
extern void (*mast_at_end)(void);
static int dock_word = -1;       // of notify's: its state is 1 while the process is in the Dock, for mast_out_of_dock
// A minimized window has a tile of its own there. The Dock would keep that for good once the process has left it.
static void no_tiles(void) {
    for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].window && [slots[i].window isMiniaturized]) [slots[i].window orderOut:nil];
}
static void leave_dock(void) {
    BOOL tiles = NO;
    for (int i = 0; i < SLOTS && !tiles; i++) tiles = slots[i].used && slots[i].window && [slots[i].window isMiniaturized];
    if (tiles && [NSThread isMainThread]) no_tiles();
    else if (tiles) {
        // The main thread may be busy, or waiting for this one.
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        dispatch_async(dispatch_get_main_queue(), ^{ no_tiles(); dispatch_semaphore_signal(done); });
        // Then the process stays in the Dock, which clears the tiles of one that ends there by itself.
        if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 150 * NSEC_PER_MSEC))) {
            mast_dock_log("stays for its tiles");
            if (dock_word >= 0) notify_set_state(dock_word, 0);
            return;
        }
    }
    if (tiles) mast_dock_log("tiles gone");
    ProcessSerialNumber me = {0, kCurrentProcess};
    TransformProcessType(&me, kProcessTransformToUIElementApplication);
    if (dock_word >= 0) notify_set_state(dock_word, 0);
}
static void enter_dock(void) {
    if (in_dock) return;
    in_dock = YES;
    stay_awake(YES);
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    mast_at_end = leave_dock;
    if (dock_word < 0) {
        char name[64];
        snprintf(name, sizeof name, "framework.mast.dock.%d", getpid());
        if (notify_register_dispatch(name, &dock_word, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(int w) { (void)w; leave_dock(); })) dock_word = -1;
    }
    if (dock_word >= 0) notify_set_state(dock_word, 1);
    show_icon();
    mast_quit_keys(scripted);
}
// Once no window of the program is left it goes from the Dock, as from Windows' taskbar. A program that shows its next one soon stays.
static void window_gone(void) {
    if (!in_dock) return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        if (!in_dock || [NSApp modalWindow]) return;
        for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].docked) return;
        in_dock = NO;
        stay_awake(NO);
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        if (dock_word >= 0) notify_set_state(dock_word, 0);
    });
}
// Shows an alert until the person has answered, on the main thread. A game's window may fill the screen, or be on its way to: the alert
// goes to the space that the person sees, over that window, and they get a pointer for it. A program that waits for an answer to
// something that nobody sees looks as if it hung.
static void put_asker_first(void) {
    if (!asker) return;
    NSInteger level = NSModalPanelWindowLevel;
    for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].window && [slots[i].window isVisible]) level = MAX(level, [slots[i].window level] + 1);
    if ([asker isVisible] && [asker isOnActiveSpace] && [asker level] >= level) return;
    [asker setLevel:level];
    [asker orderFrontRegardless];
    [asker makeKeyWindow];
}
static NSModalResponse ask(NSAlert *alert) {
    enter_dock();
    NSWindow *before = asker;
    asker = [alert window];
    [asker setCollectionBehavior:NSWindowCollectionBehaviorMoveToActiveSpace | NSWindowCollectionBehaviorFullScreenAuxiliary];
    if (!before && cursor_hidden) [NSCursor unhide];
    hold_pointer();
    // A window on its way to full screen gets there first, which it wouldn't beside an alert.
    for (int tries = 0; tries < 60; tries++) {
        int moving = 0;
        for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].moving) moving = 1;
        if (!moving) break;
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
    [NSApp activate];
    // The program goes on beside it and may change its window.
    NSTimer *look = [NSTimer timerWithTimeInterval:0.3 repeats:YES block:^(NSTimer *t) { (void)t; put_asker_first(); }];
    [[NSRunLoop currentRunLoop] addTimer:look forMode:NSModalPanelRunLoopMode];
    NSModalResponse r = [alert runModal];
    [look invalidate];
    asker = before;
    if (!before && cursor_hidden) [NSCursor hide];
    hold_pointer();
    window_gone();
    return r;
}
// Before another process of Mast's is ended by force: it is asked to leave the Dock, which nobody else can do for it.
void mast_out_of_dock(int process) {
    char name[64];
    int word;
    uint64_t state = 0;
    snprintf(name, sizeof name, "framework.mast.dock.%d", process);
    if (notify_register_check(name, &word)) return;
    if (!notify_get_state(word, &state) && state) {
        notify_post(name);
        for (int i = 0; i < 100 && state; i++) { usleep(2000); if (notify_get_state(word, &state)) break; }
    }
    notify_cancel(word);
}
void mast_ui_dock(void) { enter_dock(); }
void mast_ui_docked(void) { window_gone(); }
// Whether MAST_OPEN_LOG, for tests, got a line instead of the Mac being asked to open or show something.
static BOOL open_logged(const char *what, uint64_t how) {
    const char *log = getenv("MAST_OPEN_LOG");
    if (!log || !*log) return NO;
    FILE *f = fopen(log, "a");
    if (f) { fprintf(f, "%s %s\n", how == 2 ? "reveal" : how ? "file" : "url", what); fclose(f); }
    return YES;
}
extern char mast_own_container[];
static int last_key = -1;              // the slot whose window had the keys last
static uint64_t lent, lent_told;       // the window that lent them to a panel of the Mac's, and whether the keyboard knows, see windowDidResignKey
// They are back, or are the window's `to` now, or another program's with 0. If they aren't with the window that lent them, it hears that it isn't active.
static void lent_until(uint64_t to) {
    uint64_t was = lent, told = lent_told;
    lent = lent_told = 0;
    if (told && to) keys_elsewhere(YES, ([NSEvent modifierFlags] & NSEventModifierFlagCapsLock) != 0);
    if (was && was != to && slot_with(was)) to_runtime(EV_ACTIVATE, was, 0, 0, 0, 0);
}
// Windows tells a window that comes under the pointer where that is, with a WM_MOUSEMOVE that nobody's hand made. The Mac tells of moves alone: until
// the first one a program would think the pointer at 0, 0, and ReShade says that there is no keyboard or mouse.
static void tell_place(int i) {
    Slot *s = &slots[i];
    if (scripted || !s->used || !s->window || !s->view || ![s->window isVisible] || ![s->window isKeyWindow]) return;
    NSPoint at = held ? NSMakePoint(held_at.x, [[[NSScreen screens] firstObject] frame].size.height - held_at.y) : [NSEvent mouseLocation];
    NSPoint p = [s->view convertPoint:[s->window convertPointFromScreen:at] fromView:nil];
    if (!NSPointInRect(p, [s->view bounds])) return;
    p = in_program(i, p);
    int64_t x = (int64_t)floor(p.x), y = (int64_t)floor(p.y);
    uint64_t base = held || s->full_width ? 0 : from_window((int64_t)floor(at.x) - x, (int64_t)floor(screen_height - at.y) - y);
    to_runtime(EV_MOUSE, s->id, 0, (uint64_t)x, (uint64_t)y, modifiers([NSEvent modifierFlags]) | base);
}
@implementation MastDelegate
// The folder with what this program and those that share its container installed and wrote: their C: drive.
- (void)showFiles:(id)sender {
    if (!mast_own_container[0] || open_logged(mast_own_container, 2)) return;
    [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:mast_own_container] isDirectory:YES]];
}
- (void)applicationDidBecomeActive:(NSNotification *)n { mast_log_display("the program is in front"); show_icon();
    if (!scripted) keys_elsewhere(YES, ([NSEvent modifierFlags] & NSEventModifierFlagCapsLock) != 0);
    hold_pointer(); tell_front(); }
- (void)applicationDidResignActive:(NSNotification *)n { mast_log_display("another program is in front"); hold_pointer(); mast_dock_front(0);
    // The key window has heard already that it isn't active, see windowDidResignKey.
    lent_until(0);
    if (!scripted && last_key >= 0 && slots[last_key].used) to_runtime(EV_ACTIVATE, slots[last_key].id, 2, 0, 0, 0);
    if (!scripted) keys_elsewhere(NO, 2);
}
// Another display is the main one, or it has another size, or the Dock and the menu bar leave another part free. On the main thread, without
// the runtime's lock. The runtime asks UI_SCREEN as it gets the event, which waits for nobody.
- (void)applicationDidChangeScreenParameters:(NSNotification *)n {
    double before = screen_height;
    measure_screen();
    to_runtime(EV_SCREEN, 0, 0, 0, 0, 0);
    // The Mac counts from the bottom: windows that stayed are somewhere else for the program.
    for (int i = 0; i < SLOTS && screen_height != before; i++) if (slots[i].used && slots[i].window) [self moved:i];
}
- (void)moved:(int)i {
    if (i < 0 || i == framed || slots[i].full_width || slots[i].moving) return;
    NSWindow *w = slots[i].window;
    NSRect r = [w contentRectForFrameRect:[w frame]];
    int64_t x = (int64_t)r.origin.x, y = (int64_t)(screen_height - (r.origin.y + r.size.height));
    to_runtime(EV_MOVE, slots[i].id, (uint64_t)x, (uint64_t)y, 0, 0);
}
- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)app { return YES; }
static int slot_of(NSWindow *w) { for (int i = 0; i < SLOTS; i++) if (slots[i].used && slots[i].window == w) return i; return -1; }
- (BOOL)windowShouldClose:(NSWindow *)w { if (not_the_script(YES)) return NO; int i = slot_of(w); if (i >= 0) to_runtime(EV_CLOSE, slots[i].id, 0, 0, 0, 0); return NO; }
// Only while the person drags an edge: what the program or the Mac's full screen asks for goes as it is.
- (NSSize)windowWillResize:(NSWindow *)w toSize:(NSSize)size {
    int i = slot_of(w);
    if (i < 0 || ![w inLiveResize] || slots[i].full_width || slots[i].moving || slots[i].full || slots[i].largest.width <= 0) return size;
    NSSize in = [w contentRectForFrameRect:NSMakeRect(0, 0, size.width, size.height)].size, most = slots[i].largest, least = slots[i].smallest;
    in.width = MAX(MIN(in.width, most.width), least.width); in.height = MAX(MIN(in.height, most.height), least.height);
    return [w frameRectForContentRect:NSMakeRect(0, 0, in.width, in.height)].size;
}
- (void)windowDidResize:(NSNotification *)n {
    NSWindow *w = [n object]; int i = slot_of(w); if (i < 0 || i == framed) return;
    if (slots[i].full_width || slots[i].moving) { lay_out(i); return; }
    NSRect r = [[w contentView] frame];
    mast_log_display("window %d has the size %.0f x %.0f", i + 1, r.size.width, r.size.height);
    to_runtime(EV_RESIZE, slots[i].id, (uint64_t)r.size.width, (uint64_t)r.size.height, 0, 0);
}
- (void)windowDidMove:(NSNotification *)n { [self moved:slot_of([n object])]; }
// Without the menu bar and the title, which would come at the screen's top edge, in the middle of a game. Command-Tab, Mission
// Control and the menu's keys stay. A window that the person made full screen themselves has them as every Mac window.
- (NSApplicationPresentationOptions)window:(NSWindow *)w willUseFullScreenPresentationOptions:(NSApplicationPresentationOptions)usual {
    int i = slot_of(w);
    if (i < 0 || !slots[i].full_width) return usual;
    return NSApplicationPresentationFullScreen | NSApplicationPresentationHideDock | NSApplicationPresentationHideMenuBar;
}
- (void)windowDidEnterFullScreen:(NSNotification *)n {
    int i = slot_of([n object]); if (i < 0) return;
    mast_log_display("window %d is in the Mac's full screen", i + 1);
    slots[i].moving = 0; slots[i].full = 1; slots[i].left = 0;
    lay_out(i);
    full_step(i);
    put_asker_first();
    tell_place(i);
}
- (void)windowDidExitFullScreen:(NSNotification *)n {
    int i = slot_of([n object]); if (i < 0) return;
    Slot *s = &slots[i];
    mast_log_display("window %d left the Mac's full screen", i + 1);
    // The program still wants it: the person left. Unless Mast took it out for the program, which wanted it again on the way.
    s->left = !s->leaving && s->full_width != 0 && [s->window isVisible];
    s->leaving = 0;
    s->moving = 0; s->full = 0;
    if (!s->full_width) put_back(i);
    // The Mac shows a window that leaves full screen, also one that the program has hidden. ELDEN RING hides its own first as it ends, and destroys it
    // 11 seconds later: it lay over the desktop for so long, with nothing in it.
    if (s->hidden) [s->window orderOut:nil];
    lay_out(i);
    full_step(i);
}
// There is no space for it: the window covers the screen in the one that it is in.
- (void)windowDidFailToEnterFullScreen:(NSWindow *)w {
    int i = slot_of(w); if (i < 0) return;
    slots[i].moving = 0; slots[i].left = 1;
    // Only once AppKit is done with it: until then the window has the style of full screen, and to take that away is an exception, which would end
    // the program.
    dispatch_async(dispatch_get_main_queue(), ^{
        int i = slot_of(w);
        if (i < 0 || slots[i].moving || slots[i].full || !slots[i].left) return;
        [w setStyleMask:NSWindowStyleMaskBorderless | ([w styleMask] & NSWindowStyleMaskFullScreen)];
        [w setLevel:NSMainMenuWindowLevel + 1];
        [w setFrame:[([w screen] ?: [NSScreen mainScreen]) frame] display:YES];
        lay_out(i);
    });
    lay_out(i);
}
- (void)windowDidFailToExitFullScreen:(NSWindow *)w { int i = slot_of(w); if (i >= 0) { slots[i].moving = slots[i].leaving = 0; lay_out(i); } }
- (void)windowDidBecomeKey:(NSNotification *)n {
    if (scripted) return;
    hold_pointer();
    int i = slot_of([n object]);
    if (i < 0) return;
    lent_until(slots[i].id);
    last_key = i;
    in_front_again(i);
    to_runtime(EV_ACTIVATE, slots[i].id, 1, 0, 0, 0);
    tell_place(i);
}
// Spotlight, the Mac's questions and other panels take the keys while the program stays in front. A game that fills the screen doesn't hear of it: it
// would give the screen back and minimize its window, with nobody having gone anywhere. The keys that are held are let go, unless another window of
// the program has them at once.
- (void)windowDidResignKey:(NSNotification *)n {
    if (scripted) return;
    hold_pointer();
    int i = slot_of([n object]);
    if (i < 0) return;
    uint64_t id = slots[i].id;
    if (!slots[i].full || ![NSApp isActive] || asker) { to_runtime(EV_ACTIVATE, id, 0, 0, 0, 0); return; }
    lent = id;
    dispatch_async(dispatch_get_main_queue(), ^{ if (lent == id && !lent_told) { lent_told = 1; keys_elsewhere(NO, 2); } });
}
// The program hears only of what the person did: of its own it knows, and may have changed its mind since.
- (void)windowDidMiniaturize:(NSNotification *)n {
    int i = slot_of([n object]);
    if (i < 0) return;
    mast_log_display("window %d is in the Dock", i + 1);
    if (!slots[i].shrinks) { slots[i].small = 1; to_runtime(EV_MINIMIZE, slots[i].id, 1, 0, 0, 0); }
    else if (!slots[i].small) [slots[i].window deminiaturize:nil];
    slots[i].shrinks = 0;
}
- (void)windowDidDeminiaturize:(NSNotification *)n {
    int i = slot_of([n object]);
    if (i < 0) return;
    mast_log_display("window %d is out of the Dock", i + 1);
    if (slots[i].small) { slots[i].small = 0; to_runtime(EV_MINIMIZE, slots[i].id, 0, 0, 0, 0); }
    full_step(i);
}
// The runtime asks the windows to close, and looks each second whether the program goes, see runtime/src/quit.rt.
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a {
    static uint64_t asked;
    uint64_t now = ++asked;
    to_runtime(EV_QUIT, 0, 0, 0, 0, 0);
    for (uint64_t turn = 1; turn <= 45; turn++)
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(turn * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (now == asked) to_runtime(EV_QUIT, 0, turn, 0, 0, 0); });
    return NSTerminateCancel;
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return NO; }
@end
static MastDelegate *delegate;

// The menus the Mac's menu bar always has: the program's, Edit and Window.
static void menus(void) {
    NSMenu *bar = [[NSMenu alloc] init];
    NSString *name = [[NSProcessInfo processInfo] processName];
    NSMenuItem *app = [[NSMenuItem alloc] init];
    NSMenu *m = [[NSMenu alloc] initWithTitle:name];
    [[m addItemWithTitle:@"Show Files in Finder" action:@selector(showFiles:) keyEquivalent:@""] setTarget:delegate];
    [m addItem:[NSMenuItem separatorItem]];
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

static BOOL runs;       // whether AppKit's loop has begun or is about to
// Whether the main thread serves the main queue while it waits: with a bridge, whose own work goes there.
static _Atomic BOOL serves;
static void wake(void) {
    dispatch_semaphore_signal(go);
    if (serves) dispatch_async(dispatch_get_main_queue(), ^{ if (!runs) CFRunLoopStop(CFRunLoopGetMain()); });
}
static void start(void) {
    if (!go || atomic_exchange(&started, 1)) return;
    wake();
}

// Work for the main thread, also while it still waits for AppKit to be wanted: a program may ask about displays before
// it has a window, or without ever having one. Before that each piece of work comes with a signal of its own.
typedef struct Early { void (^work)(void); struct Early *next; } Early;
static Early *early, **early_end = &early;
static pthread_mutex_t early_lock = PTHREAD_MUTEX_INITIALIZER;
void mast_ui_work(void (^work)(void)) {
    pthread_mutex_lock(&early_lock);
    if (runs || !go) { pthread_mutex_unlock(&early_lock); on_main(work); return; }
    Early *e = malloc(sizeof *e);
    *e = (Early){ Block_copy(work), NULL };
    *early_end = e;
    early_end = &e->next;
    pthread_mutex_unlock(&early_lock);
    wake();
}
void mast_ui_serve(void) { mast_ui_work(^{ serves = YES; }); }
static void wait_until_wanted(void) {
    for (;;) {
        while (dispatch_semaphore_wait(go, serves ? DISPATCH_TIME_NOW : DISPATCH_TIME_FOREVER)) CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1e9, NO);
        pthread_mutex_lock(&early_lock);
        Early *e = early;
        if (e) { early = e->next; if (!early) early_end = &early; }
        else runs = YES;
        pthread_mutex_unlock(&early_lock);
        if (!e) return;
        @autoreleasepool { e->work(); }
        Block_release(e->work);
        free(e);
    }
}

// The process's main thread: it waits until the program first wants AppKit, then runs it for good.
// mast_ui_prepare comes first, before the guest's first thread starts: without it, as in another program that
// uses Mast.framework, there is no AppKit of Mast's and windows stay unseen.
void mast_ui_prepare(void) { go = dispatch_semaphore_create(0); }
// MAST_INPUT_SCRIPT, for tests of whole programs: a file of steps that type into the program's front window as a
// person would, one a line:
//   wait MS            waits
//   window TITLE       waits up to 20 s for a window whose title has TITLE (any, without one), brings it to the front
//                      and makes it the one keys and clicks go to; ^TITLE is the frontmost of several with it
//   type TEXT          types the text, US keyboard keys, with shift where it needs it; \n is Return, \t is Tab
//   key NAME           a key with modifiers, as ctrl+s, alt+f4, altgr+q, shift+tab, enter, escape, tab, f1 to f12,
//                      up, down, left, right, home, end, pageup, pagedown, delete, backspace, or a letter or digit
//   hold NAME          a key goes down and stays, until the person goes to another program
//   out                the pointer leaves the window
//   power N            the Mac sleeps, 4, wakes, 0x12, or has power from elsewhere, 0xA
//   size W H           the window's content gets this size, as if the person had dragged an edge
//   layout             the next of MAST_KEYBOARD's layouts is in use, as if the person had chosen it
//   away, back         the person goes to another program, and comes back to the window
//   snap PATH          the window's picture as a PNG
//   screen PATH        its picture as the Mac shows it, and scene PATH that of all the program's windows and what is between
//   hit X Y            says on stdout which of the program's windows the Mac gives a click at that point
//   click X Y          a left click at a point of the window's content, in points from its top left; dclick X Y
//                      a double click there, rclick X Y a right one
//   wheel X Y N        N notches of the wheel at that point, up, or down if N is negative
//   until PATH TEXT    waits up to 20 s for a file with a line that has TEXT in it, or that begins with it after a ^
//   tray N HOW         a click on the program's icon number N in the notification area: left, right or double; or
//                      snap PATH, its picture as a PNG
//   notice N           a click on that icon's balloon
//   voice PATH         what VoiceOver would hear of the window, a line for each element, see host/voice.m
//   voice-do DO|ROLE|NAME|WITH   does something with one of these elements, as VoiceOver would
//   log TEXT           a line in MAST_INPUT_LOG, with the front window's title
//   windows PREFIX     every window's picture, as `screen`, in PREFIX-process-number.png
//   frames PREFIX      what the program's Metal layers last got, also while the Mac is locked, see host/frame.m
//   more               goes on with lines that come to the file later, for as long as the program runs
//   counts             with MAST_JIT_STATS, the operations that the interpreter ran most since the last time, in Mast's log
// MAST_INPUT_SCRIPT may name several files with '|' between them, for a program and the programs it starts, which
// have its environment: a file whose first step is `program NAME` is for the process whose name (its FileDescription,
// else its file's name, as the Dock shows it) has NAME, and a file without one is for every process. Each process
// runs the first file that is for it.
// Each step waits 60 ms after it, for the program to take it. A step that fails ends the script with a line. The real
// keyboard and mouse are ignored meanwhile, see `scripted`; a line `ignored N` has how many presses there were.
extern uint64_t *x86_counts(void);
// A line of Mast's log: standard error, or its file with MAST_TRACE_FILES, as for a game that Steam starts.
static void tell_line(const char *format, ...) {
    extern int64_t mast_log(const void *, int64_t);
    char line[512];
    va_list all;
    va_start(all, format);
    int n = vsnprintf(line, sizeof line, format, all);
    va_end(all);
    if (n > 0) mast_log(line, n < (int)sizeof line ? n : (int)sizeof line - 1);
}
static void script_counts(void) {
    extern uint64_t x86_cache(uint64_t);
    tell_line("mast: blocks %llu, translated %llu, from files %llu, dropped for a write %llu, as asked %llu, collected %llu times\n", x86_cache(3), x86_cache(6), x86_cache(5), x86_cache(7), x86_cache(8), x86_cache(0));
    uint64_t *now = x86_counts();
    static uint64_t before[256 * 256];
    if (!now) return;
    static uint64_t since[256 * 256];
    // Rows 160 to 223 are the addresses, below. From 240 on x87 is, by opcode and ModRM, which gets 24 lines of its own.
    for (int i = 0; i < 256 * 256; i++) { if (i >> 8 >= 160 && i >> 8 < 240) continue; uint64_t n = now[i]; since[i] = n - before[i]; before[i] = n; }
    for (int k = 0; k < 48; k++) {
        int best = k < 24 ? 0 : 240 << 8;
        for (int i = best; i < (k < 24 ? 240 : 256) << 8; i++) if (since[i] > since[best]) best = i;
        if (!since[best]) continue;
        tell_line("mast: interpreted %d.%d %llu\n", best >> 8, best & 0xFF, since[best]);
        since[best] = 0;
    }
    // Of x87's, where they are, see `sample` in x87.rt.
    static uint64_t had[4096];
    uint64_t *x87 = now + (160 << 8);
    for (int k = 0; k < 40; k++) {
        int best = 0;
        for (int i = 0; i < 4096; i++) if (x87[4 * i + 1] - had[i] > x87[4 * best + 1] - had[best]) best = i;
        uint64_t *w = x87 + 4 * best, n = w[1] - had[best];
        if (n < 1000) break;
        had[best] = w[1];
        tell_line("mast: x87 at %llx %llu times: %02llX %02llX, control %llx, status %llx, tags %llx, page %llx, doubles %llx\n", w[0], n, w[2] >> 24 & 0xFF, w[2] >> 16 & 0xFF,
            w[2] & 0xFFFF, w[3] & 0xFFFF, w[3] >> 16 & 0xFF, w[2] >> 32, w[3] >> 32);
    }
    for (int i = 0; i < 4096; i++) had[i] = x87[4 * i + 1];
}
static void *tell_counts(void *every) { for (;;) { sleep((unsigned)(intptr_t)every); script_counts(); } return NULL; }
static int script_slot = -1;
static FILE *script_log;
static int find_window(const char *title) {
    __block int found = -1;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    int front = *title == '^';
    if (front) title++;
    on_main(^{
        for (int i = 0; i < SLOTS && (front || found < 0); i++) {
            if (!slots[i].used || !slots[i].window || ![slots[i].window isVisible]) continue;
            NSString *t = [slots[i].window title];
            if (*title && !(t && [t rangeOfString:[NSString stringWithUTF8String:title]].location != NSNotFound)) continue;
            if (found < 0 || [slots[i].window orderedIndex] < [slots[found].window orderedIndex]) found = i;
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
    // With MAST_KEYBOARD the names are of the places on the US keyboard, and the layout says what they are.
    uint64_t own = scan < 0x100 ? mast_layout_vk(scan) : 0;
    if (own) { vk = own; ch = down ? mast_layout_typed(scan, m) : 0; }
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{ mast_input_key((uint32_t)vk, (uint32_t)scan, down, 0); to_runtime(EV_KEY, id, vk | (scan << 16), down ? 1 : 0, ch, m); dispatch_semaphore_signal(done); });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    usleep(15000);
}
/// A key with its modifiers down around it: m's bits are the host's, 1 shift, 2 control, 4 option.
static BOOL script_holds;
static void script_press(uint64_t vk, uint64_t scan, uint64_t ch, uint64_t m) {
    if (script_holds) { script_key(vk, scan, 1, ch, m); return; }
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
// A key as the Mac's keyboard sends it, with cmd+ and opt+, through AppKit's own events, so that shortcuts become what they do.
static int script_mac_code(unsigned short code, unichar character, NSEventModifierFlags f) {
    if (script_slot < 0) return 0;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{
        static const struct { NSEventModifierFlags flag, own; unsigned short code; } mods[] = { { NSEventModifierFlagShift, 2, 56 }, { NSEventModifierFlagControl, 1, 59 }, { NSEventModifierFlagOption, 0x20, 58 }, { NSEventModifierFlagCommand, 8, 55 } };
        NSView *v = slots[script_slot].view;
        __block NSEventModifierFlags now = 0;
        NSEvent *(^event)(NSEventType, unsigned short) = ^(NSEventType type, unsigned short key) {
            NSString *typed = type == NSEventTypeFlagsChanged ? @"" : [NSString stringWithCharacters:&character length:1];
            return [NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:now timestamp:0 windowNumber:[[v window] windowNumber] context:nil characters:typed charactersIgnoringModifiers:typed isARepeat:NO keyCode:key];
        };
        script_own = YES;
        for (int i = 0; i < 4; i++) if (f & mods[i].flag) { now |= mods[i].flag | mods[i].own; [v flagsChanged:event(NSEventTypeFlagsChanged, mods[i].code)]; }
        NSEvent *e = event(NSEventTypeKeyDown, code);
        // The Mac tells of no key that is let go while Command is down.
        if (f & NSEventModifierFlagCommand) { if (![v performKeyEquivalent:e]) [v keyDown:e]; }
        else { [v keyDown:e]; [v keyUp:event(NSEventTypeKeyUp, code)]; }
        for (int i = 3; i >= 0; i--) if (f & mods[i].flag) { now &= ~(mods[i].flag | mods[i].own); [v flagsChanged:event(NSEventTypeFlagsChanged, mods[i].code)]; }
        script_own = NO;
        dispatch_semaphore_signal(done);
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    usleep(30000);
    return 1;
}
static int script_mac_key(uint64_t scan, NSEventModifierFlags f) {
    unsigned short code = 0;
    while (code < 128 && key_of[code].scan != scan) code++;
    // An arrow has a character of AppKit's own.
    return code < 128 && script_mac_code(code, scan >= 0x100 ? 0xF700 : 'x', f);
}
// `mac+NAME`: a key by Apple's own code and with the character that the Mac's keyboard gives, so not by the table above, which this tests.
static int script_apple_key(const char *name) {
    static const struct { const char *name; uint8_t code; unichar character; } keys[] = {
        { "backspace", kVK_Delete, 0x7F }, { "delete", kVK_ForwardDelete, NSDeleteFunctionKey }, { "enter", kVK_Return, 13 }, { "tab", kVK_Tab, 9 }, { "escape", kVK_Escape, 27 },
        { "left", kVK_LeftArrow, NSLeftArrowFunctionKey }, { "right", kVK_RightArrow, NSRightArrowFunctionKey }, { "up", kVK_UpArrow, NSUpArrowFunctionKey }, { "down", kVK_DownArrow, NSDownArrowFunctionKey },
        { "home", kVK_Home, NSHomeFunctionKey }, { "end", kVK_End, NSEndFunctionKey }, { "pageup", kVK_PageUp, NSPageUpFunctionKey }, { "pagedown", kVK_PageDown, NSPageDownFunctionKey }, { "help", kVK_Help, NSHelpFunctionKey },
        { "f1", kVK_F1, NSF1FunctionKey }, { "f2", kVK_F2, NSF2FunctionKey }, { "f3", kVK_F3, NSF3FunctionKey }, { "f4", kVK_F4, NSF4FunctionKey }, { "f5", kVK_F5, NSF5FunctionKey }, { "f6", kVK_F6, NSF6FunctionKey },
        { "f7", kVK_F7, NSF7FunctionKey }, { "f8", kVK_F8, NSF8FunctionKey }, { "f9", kVK_F9, NSF9FunctionKey }, { "f10", kVK_F10, NSF10FunctionKey }, { "f11", kVK_F11, NSF11FunctionKey }, { "f12", kVK_F12, NSF12FunctionKey },
        { "kp0", kVK_ANSI_Keypad0, '0' }, { "kp1", kVK_ANSI_Keypad1, '1' }, { "kp2", kVK_ANSI_Keypad2, '2' }, { "kp3", kVK_ANSI_Keypad3, '3' }, { "kp4", kVK_ANSI_Keypad4, '4' }, { "kp5", kVK_ANSI_Keypad5, '5' },
        { "kp6", kVK_ANSI_Keypad6, '6' }, { "kp7", kVK_ANSI_Keypad7, '7' }, { "kp8", kVK_ANSI_Keypad8, '8' }, { "kp9", kVK_ANSI_Keypad9, '9' }, { "kp.", kVK_ANSI_KeypadDecimal, '.' }, { "kp*", kVK_ANSI_KeypadMultiply, '*' },
        { "kp+", kVK_ANSI_KeypadPlus, '+' }, { "kp-", kVK_ANSI_KeypadMinus, '-' }, { "kp/", kVK_ANSI_KeypadDivide, '/' }, { "kpenter", kVK_ANSI_KeypadEnter, 3 }, { "clear", kVK_ANSI_KeypadClear, NSClearLineFunctionKey },
        { "a", kVK_ANSI_A, 'a' }, { "z", kVK_ANSI_Z, 'z' }, { "1", kVK_ANSI_1, '1' }, { "space", kVK_Space, ' ' },
    };
    NSEventModifierFlags f = 0;
    if (!strncmp(name, "shift+", 6)) { f = NSEventModifierFlagShift; name += 6; }
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++)
        if (!strcmp(name, keys[i].name)) return script_mac_code(keys[i].code, f && keys[i].code == kVK_Tab ? NSBackTabCharacter : keys[i].character, f);
    return 0;
}
static int script_named_key(const char *name) {
    if (!strncmp(name, "mac+", 4)) return script_apple_key(name + 4);
    uint64_t m = 0;
    NSEventModifierFlags mac = 0;
    if (strstr(name, "cmd+") || strstr(name, "opt+")) for (;;) {
        if (!strncmp(name, "cmd+", 4)) { mac |= NSEventModifierFlagCommand; name += 4; }
        else if (!strncmp(name, "opt+", 4)) { mac |= NSEventModifierFlagOption; name += 4; }
        else if (!strncmp(name, "ctrl+", 5)) { mac |= NSEventModifierFlagControl; name += 5; }
        else if (!strncmp(name, "shift+", 6)) { mac |= NSEventModifierFlagShift; name += 6; }
        else break;
    }
    for (;;) {
        if (!strncmp(name, "ctrl+", 5)) { m |= 2; name += 5; }
        else if (!strncmp(name, "shift+", 6)) { m |= 1; name += 6; }
        else if (!strncmp(name, "alt+", 4)) { m |= 4; name += 4; }
        else if (!strncmp(name, "altgr+", 6)) { m |= 6; name += 6; }
        else break;
    }
    static const struct { const char *name; uint8_t vk; uint16_t scan; uint8_t ch; } named[] = {
        { "enter", 0x0D, 28, 13 }, { "escape", 0x1B, 1, 27 }, { "tab", 0x09, 15, 9 }, { "backspace", 0x08, 14, 8 },
        { "delete", 0x2E, 0x153, 0 }, { "pageup", 0x21, 0x149, 0 }, { "pagedown", 0x22, 0x151, 0 }, { "home", 0x24, 0x147, 0 }, { "end", 0x23, 0x14F, 0 }, { "up", 0x26, 0x148, 0 },
        { "down", 0x28, 0x150, 0 }, { "left", 0x25, 0x14B, 0 }, { "right", 0x27, 0x14D, 0 }, { "space", 0x20, 57, 32 },
        { "f1", 0x70, 59, 0 }, { "f2", 0x71, 60, 0 }, { "f3", 0x72, 61, 0 }, { "f4", 0x73, 62, 0 }, { "f5", 0x74, 63, 0 },
        { "f6", 0x75, 64, 0 }, { "f7", 0x76, 65, 0 }, { "f8", 0x77, 66, 0 }, { "f9", 0x78, 67, 0 }, { "f10", 0x79, 68, 0 },
        { "f11", 0x7A, 87, 0 }, { "f12", 0x7B, 88, 0 },
    };
    for (size_t i = 0; i < sizeof named / sizeof named[0]; i++) {
        if (!strcmp(name, named[i].name) && mac) return script_mac_key(named[i].scan, mac);
        if (!strcmp(name, named[i].name)) { script_press(named[i].vk, named[i].scan, (m & 6) ? 0 : named[i].ch, m); return 1; }
    }
    uint64_t vk, scan;
    int shift;
    if (strlen(name) == 1 && char_key((unsigned char)name[0], &vk, &scan, &shift)) {
        if (mac) return script_mac_key(scan, mac);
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
        IOSurfaceRef drawn = (IOSurfaceRef)[[slots[script_slot].view layer] contents];
        CGImageRef image = NULL;
        if (drawn && CFGetTypeID(drawn) == IOSurfaceGetTypeID()) {
            IOSurfaceLock(drawn, kIOSurfaceLockReadOnly, NULL);
            size_t row = IOSurfaceGetBytesPerRow(drawn), h = IOSurfaceGetHeight(drawn);
            CFDataRef bytes = CFDataCreate(NULL, IOSurfaceGetBaseAddress(drawn), (CFIndex)(row * h));
            IOSurfaceUnlock(drawn, kIOSurfaceLockReadOnly, NULL);
            CGDataProviderRef from = CGDataProviderCreateWithCFData(bytes);
            CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            image = CGImageCreate(IOSurfaceGetWidth(drawn), h, 8, 32, row, space, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst, from, NULL, false,
                kCGRenderingIntentDefault);
            CGColorSpaceRelease(space); CGDataProviderRelease(from); CFRelease(bytes);
        }
        if (image) {
            CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
            CGImageDestinationRef dest = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
            if (dest) { CGImageDestinationAddImage(dest, image, NULL); ok = CGImageDestinationFinalize(dest); CFRelease(dest); }
            CFRelease(url);
            CGImageRelease(image);
        }
        dispatch_semaphore_signal(done);
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    return ok;
}
// The script's window as it is on the screen, with the layers that bridges draw in: `snap` has only what GDI drew. A
// process may see its own windows without being allowed to record the screen. The function isn't in the SDK any more.
// With `all`, it is all of the program's windows as they lie over each other, but nobody else's.
static int script_window(const char *path, BOOL all) {
    if (script_slot < 0) return 0;
    CGImageRef (*create)(CGRect, uint32_t, uint32_t, uint32_t) = dlsym(RTLD_DEFAULT, "CGWindowListCreateImage");
    CGImageRef (*create_of)(CGRect, CFArrayRef, uint32_t) = dlsym(RTLD_DEFAULT, "CGWindowListCreateImageFromArray");
    __block uint32_t number = 0;
    __block CGRect place = CGRectNull;
    __block CFMutableArrayRef list = NULL;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{
        NSWindow *w = slots[script_slot].window;
        number = (uint32_t)[w windowNumber];
        if (all) {
            NSRect f = [w frame];
            for (int i = 0; i < SLOTS; i++) if (slots[i].used && [slots[i].window isVisible]) f = NSUnionRect(f, [slots[i].window frame]);
            place = CGRectMake(f.origin.x, NSMaxY([[[NSScreen screens] firstObject] frame]) - NSMaxY(f), f.size.width, f.size.height);
            list = CFArrayCreateMutable(NULL, 0, NULL);
            for (NSNumber *n in [NSWindow windowNumbersWithOptions:0]) CFArrayAppendValue(list, (const void *)(uintptr_t)[n unsignedIntValue]);
        }
        dispatch_semaphore_signal(done);
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
    // kCGWindowListOptionIncludingWindow; kCGWindowImageBoundsIgnoreFraming.
    CGImageRef image = all ? (create_of ? create_of(place, list, 0) : NULL) : create ? create(CGRectNull, 1 << 3, number, 1) : NULL;
    if (list) CFRelease(list);
    if (!image) return 0;
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
    CGImageDestinationRef dest = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, NULL);
    int ok = 0;
    if (dest) { CGImageDestinationAddImage(dest, image, NULL); ok = CGImageDestinationFinalize(dest); CFRelease(dest); }
    CFRelease(url);
    CGImageRelease(image);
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
/// A picture of each visible window of this process, PREFIX-pid-slot.png, and its title and size on stderr.
static void script_windows(const char *prefix) {
    int before = script_slot;
    for (int i = 0; i < SLOTS; i++) {
        __block int seen = 0;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        on_main(^{
            if (slots[i].used && slots[i].window && [slots[i].window isVisible]) {
                NSRect f = [[slots[i].window contentView] frame];
                fprintf(stderr, "mast: window %d-%d %.0fx%.0f \"%s\"\n", getpid(), i, f.size.width, f.size.height, [[slots[i].window title] UTF8String] ?: "");
                seen = 1;
            }
            dispatch_semaphore_signal(done);
        });
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        dispatch_release(done);
        if (!seen) continue;
        char path[600];
        snprintf(path, sizeof path, "%s-%d-%d.png", prefix, getpid(), i);
        script_slot = i;
        script_window(path, NO);
    }
    script_slot = before;
}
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
extern void mast_script_frames(const char *prefix), mast_script_watch(void);     // host/frame.m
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
    int more = 0;
    for (;;) {
        if (!fgets(line, sizeof line, f)) {
            if (!more) break;
            clearerr(f);
            usleep(100000);
            continue;
        }
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!n || line[0] == '#') continue;
        char *rest = strchr(line, ' ');
        if (rest) *rest++ = 0; else rest = line + n;
        int ok = 1;
        if (!strcmp(line, "program")) {}
        else if (!strcmp(line, "more")) more = 1;    // Lines that come to the file later are done as they come.
        else if (!strcmp(line, "layout")) on_main(^{ mast_layout_next(); });
        else if (!strcmp(line, "wait")) usleep((useconds_t)atoi(rest) * 1000);
        else if (!strcmp(line, "window")) {
            ok = 0;
            for (int tries = 0; tries < 200 && !ok; tries++) { int i = find_window(rest); if (i >= 0) { script_slot = i; ok = 1; } else usleep(100000); }
            // It comes to the front of the program's windows and gets the keys, as a person's click would make it.
            if (ok) { script_activate(script_slot); usleep(200000); }
        } else if (!strcmp(line, "away")) { script_activate(-1); usleep(200000); }
        else if (!strcmp(line, "back")) { ok = script_slot >= 0; if (ok) { script_activate(script_slot); usleep(200000); } }
        else if (!strcmp(line, "until")) {
            char *text = strrchr(rest, '/'); text = text ? strchr(text, ' ') : NULL;
            ok = 0;
            if (text) *text++ = 0;
            for (int tries = 0; text && tries < 200 && !ok; tries++) {
                char l[1024];
                FILE *g = fopen(rest, "r");
                while (g && !ok && fgets(l, sizeof l, g)) ok = *text == '^' ? !strncmp(l, text + 1, strlen(text + 1)) : strstr(l, text) != NULL;
                if (g) fclose(g);
                if (!ok) usleep(100000);
            }
        }
        else if (!strcmp(line, "quit")) on_main(^{ [NSApp terminate:nil]; });
        else if (!strcmp(line, "tray")) { char *how = strchr(rest, ' '); mast_tray_click(atoi(rest), how ? how + 1 : "left"); }
        else if (!strcmp(line, "notice")) mast_tray_notice_click(atoi(rest));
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
        // What an input method does, as the Mac's Pinyin: it shows `marked` as it is composed, and then types `typed` (UTF-8).
        else if (!strcmp(line, "compose")) {
            char *typed = strchr(rest, ' ');
            ok = typed && script_slot >= 0;
            if (ok) {
                *typed++ = 0;
                NSString *m = [NSString stringWithUTF8String:rest], *t = [NSString stringWithUTF8String:typed];
                int slot = script_slot;
                on_main(^{
                    script_own = YES;
                    MastWindowView *v = (MastWindowView *)slots[slot].view;
                    [v setMarkedText:m selectedRange:NSMakeRange([m length], 0) replacementRange:NSMakeRange(NSNotFound, 0)];
                    [v insertText:t replacementRange:NSMakeRange(NSNotFound, 0)];
                    script_own = NO;
                });
                usleep(100000);
            }
        }
        else if (!strcmp(line, "hold")) { script_holds = YES; ok = script_named_key(rest); script_holds = NO; }
        else if (!strcmp(line, "power")) { uint64_t what = strtoull(rest, NULL, 0); on_main(^{ to_runtime(EV_POWER, 0, what, 0, 0, 0); if (what == 0x12) to_runtime(EV_POWER, 0, 7, 0, 0, 0); }); }
        else if (!strcmp(line, "out") || !strcmp(line, "size")) {
            double w = 0, h = 0;
            BOOL out = line[0] == 'o';
            int slot = script_slot;
            ok = slot >= 0 && (out || sscanf(rest, "%lf %lf", &w, &h) == 2);
            if (ok) on_main(^{
                if (!slots[slot].used || !slots[slot].window) return;
                if (!out) { [slots[slot].window setContentSize:NSMakeSize(w, h)]; return; }
                NSRect f = [slots[slot].window frame];
                to_runtime(EV_LEAVE, slots[slot].id, 0, (uint64_t)(int64_t)(NSMaxX(f) + 20), (uint64_t)(int64_t)(screen_height - NSMinY(f)), 0);
            });
        }
        else if (!strcmp(line, "menu")) {     // an item of the program's own menu in the Mac's menu bar
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            NSString *title = [NSString stringWithUTF8String:rest];
            __block int found = 0;
            on_main(^{
                NSMenu *m = [[[NSApp mainMenu] itemAtIndex:0] submenu];
                NSInteger n = [m indexOfItemWithTitle:title];
                if (n >= 0) { [m performActionForItemAtIndex:n]; found = 1; }
                dispatch_semaphore_signal(done);
            });
            dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
            dispatch_release(done);
            ok = found;
        }
        else if (!strcmp(line, "snap")) ok = script_snap(rest);
        else if (!strcmp(line, "screen") || !strcmp(line, "scene")) ok = script_window(rest, line[1] == 'c' && line[2] == 'e');
        else if (!strcmp(line, "hit")) {
            // Which of the program's windows the Mac would give a click at a point of this one's contents, whatever others lie over it.
            int x = 0, y = 0;
            if (sscanf(rest, "%d %d", &x, &y) != 2 || script_slot < 0) ok = 0;
            else {
                dispatch_semaphore_t done = dispatch_semaphore_create(0);
                on_main(^{
                    NSView *v = slots[script_slot].view;
                    NSPoint at = [[v window] convertPointToScreen:[v convertPoint:NSMakePoint(x, y) toView:nil]];
                    NSInteger n = 0;
                    const char *name = "none";
                    while ((n = [NSWindow windowNumberAtPoint:at belowWindowWithWindowNumber:n]) > 0) {
                        NSWindow *w = [NSApp windowWithWindowNumber:n];
                        if (w) { name = [[w title] UTF8String]; break; }
                    }
                    printf("hit %d %d %s\n", x, y, name);
                    fflush(stdout);
                    dispatch_semaphore_signal(done);
                });
                dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
                dispatch_release(done);
            }
        }
        else if (!strcmp(line, "click") || !strcmp(line, "dclick") || !strcmp(line, "rclick")) {
            int x = 0, y = 0;
            if (sscanf(rest, "%d %d", &x, &y) != 2 || script_slot < 0) ok = 0;
            else {
                // a: 0 move, 1 to 3 a button down, 4 to 6 up, 7 to 9 a double click, as MastWindowView sends them.
                uint64_t button = line[0] == 'r' ? 2 : 1, id = slots[script_slot].id;
                // A double click is a click, then a second press that AppKit counts as the second.
                uint64_t steps[5] = { 0, button, button + 3, button + 6, button + 3 };
                int count = line[0] == 'd' ? 5 : 3;
                for (int k = 0; k < count; k++) {
                    uint64_t what = steps[k];
                    // As long as a person's finger is down: a game that looks at the button once a frame misses less.
                    if (what >= 4 && what <= 6) usleep(50000);
                    dispatch_semaphore_t done = dispatch_semaphore_create(0);
                    on_main(^{
                        if (what) mast_input_button((uint32_t)button - 1, (what - 1) / 3 != 1);
                        to_runtime(EV_MOUSE, id, what, (uint64_t)(int64_t)x, (uint64_t)(int64_t)y, what && (what - 1) / 3 != 1 ? 16 << button : 0);
                        dispatch_semaphore_signal(done);
                    });
                    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
                    dispatch_release(done);
                    usleep(30000);
                }
            }
        }
        else if (!strcmp(line, "drag")) {   // the left button goes down at the first point and up at the second
            int x = 0, y = 0, tx = 0, ty = 0;
            if (sscanf(rest, "%d %d %d %d", &x, &y, &tx, &ty) != 4 || script_slot < 0) ok = 0;
            else {
                int i = script_slot;
                __block NSPoint from = NSZeroPoint;
                for (int k = 0; k <= 11; k++) {
                    dispatch_semaphore_t done = dispatch_semaphore_create(0);
                    on_main(^{
                        if (slots[i].used && slots[i].window) {
                            NSRect r = [slots[i].window contentRectForFrameRect:[slots[i].window frame]];
                            NSPoint now = NSMakePoint(r.origin.x, screen_height - (r.origin.y + r.size.height));
                            if (k == 0) from = now;
                            int step = k > 10 ? 10 : k;
                            int64_t px = (int64_t)(from.x - now.x) + x + (tx - x) * step / 10, py = (int64_t)(from.y - now.y) + y + (ty - y) * step / 10;
                            if (k == 0 || k == 11) mast_input_button(0, k == 0);
                            uint64_t d = from_window((int64_t)now.x, (int64_t)now.y) | (k < 11 ? 32 : 0);
                            if (k == 0) to_runtime(EV_MOUSE, slots[i].id, 0, (uint64_t)px, (uint64_t)py, d & ~32ull);
                            to_runtime(EV_MOUSE, slots[i].id, k == 0 ? 1 : k == 11 ? 4 : 0, (uint64_t)px, (uint64_t)py, d);
                            if (k == 11) fprintf(stderr, "mast: dragged from %.0f %.0f to %.0f %.0f\n", from.x, from.y, now.x, now.y);
                        }
                        dispatch_semaphore_signal(done);
                    });
                    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
                    dispatch_release(done);
                    usleep(k == 10 ? 400000 : 60000);
                }
            }
        }
        else if (!strcmp(line, "wheel")) {
            int x = 0, y = 0, notches = 0;
            if (sscanf(rest, "%d %d %d", &x, &y, &notches) != 3 || script_slot < 0) ok = 0;
            else {
                uint64_t id = slots[script_slot].id, xy = (uint64_t)(uint32_t)x | (uint64_t)(uint32_t)y << 32;
                uint64_t by = (uint64_t)(uint32_t)(notches * 120);
                on_main(^{
                    to_runtime(EV_MOUSE, id, 0, (uint64_t)(int64_t)x, (uint64_t)(int64_t)y, 0);
                    to_runtime(EV_WHEEL, id, xy, by, 0, 0);
                });
            }
        }
        else if (!strcmp(line, "by")) {     // the mouse moves by that much, as raw input sees it
            int x = 0, y = 0;
            if (sscanf(rest, "%d %d", &x, &y) != 2) ok = 0; else on_main(^{ mast_input_by(x, y); });
        }
        else if (!strcmp(line, "voice")) ok = script_slot >= 0 && mast_voice_write(slots[script_slot].id, rest);
        else if (!strcmp(line, "voice-do")) ok = script_slot >= 0 && mast_voice_do(slots[script_slot].id, rest);
        else if (!strcmp(line, "log")) say_script("log", rest);
        else if (!strcmp(line, "counts")) script_counts();
        else if (!strcmp(line, "windows")) script_windows(rest);
        else if (!strcmp(line, "frames")) mast_script_frames(rest);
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
            if (copy.kind == EV_ACTIVATE) { embed_active = copy.a; if (!copy.a) keys_elsewhere(NO, 2); }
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

// Whether the trace waits to be asked for, see `Ltrace` in host/dispatch.s.
volatile int mast_trace_waits;
int64_t mast_trace_held(int64_t unused) { (void)unused; return mast_trace_waits; }
// From the start, as the main thread comes to `mast_ui_main` only with the first window.
__attribute__((constructor)) static void trace_waits(void) { mast_trace_waits = getenv("MAST_TRACE_LATER") != NULL; }

void mast_ui_main(void) {
    // MAST_JIT_STATS=N tells the translator's counts every N seconds, for programs that show no window yet too.
    extern void mast_count_frames(void), mast_leftovers(void);
    mast_count_frames();
    mast_leftovers();
    const char *every = getenv("MAST_JIT_STATS");
    if (every && atoi(every) > 1) { pthread_t t; pthread_create(&t, NULL, tell_counts, (void *)(intptr_t)atoi(every)); pthread_detach(t); }
    // Before the program's own thread shows a window, which looks at it.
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
    wait_until_wanted();
    mast_layout_load();
    mast_layout_watch(layout_changed);
    const char *script = getenv("MAST_INPUT_SCRIPT");
    // MAST_PICTURES=PREFIX, to look into a program that a person uses: `notifyutil -p mast.pictures` has each program save its
    // windows' pictures and its layers' last frames, as the steps `windows` and `frames` do.
    const char *pictures_to = getenv("MAST_PICTURES");
    if (pictures_to && *pictures_to) {
        static int token;
        char *prefix = strdup(pictures_to);
        if (!script || !*script) mast_script_watch();
        notify_register_dispatch("mast.pictures", &token, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(int t) { (void)t; script_windows(prefix); char drawn[1024]; snprintf(drawn, sizeof drawn, "%s-frame", prefix); mast_script_frames(drawn); });
    }
    // MAST_TRACE_LATER=1: what MAST_TRACE asks for is only told after `notifyutil -p mast.trace`, and until the next one. The
    // step a program is slow at is found so without the millions of calls before it.
    if (getenv("MAST_TRACE_LATER")) {
        static int token;
        notify_register_dispatch("mast.trace", &token, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(int t) { (void)t; mast_trace_waits = !mast_trace_waits; });
    }
    if (script && *script) { scripted = 1; mast_script_watch(); pthread_t t; pthread_create(&t, NULL, run_scripts, strdup(script)); pthread_detach(t); }
    @autoreleasepool {
        // No saved state: a Windows program puts its windows back itself, and macOS would otherwise offer to reopen
        // the windows of a process that quit, which it can't. After crashes it asks so in an alert that holds up the
        // start; only ApplePersistenceIgnoreState stops that, at the price of a line of AppKit's on stderr.
        [[NSUserDefaults standardUserDefaults] registerDefaults:@{@"NSQuitAlwaysKeepsWindows": @NO, @"ApplePersistenceIgnoreState": @YES}];
        [NSApplication sharedApplication];
        delegate = [[MastDelegate alloc] init];
        [NSApp setDelegate:delegate];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        menus();
        measure_screen();
        [NSApp finishLaunching];
    }
    for (;;) @autoreleasepool { [NSApp run]; }
}

// The pictures of each window that it draws itself: surfaces that the window server reads as they are. The graphics chip
// matches their colours, where a CGImage would have each picture converted on the main thread. `next` waits for the main
// thread, which only ever gets the newest: a program that draws faster than the screen doesn't fill its queue, and input
// goes on.
typedef struct { IOSurfaceRef all[3]; size_t width, height; int next, shown, asked; } Pictures;
static Pictures pictures[SLOTS];
static pthread_mutex_t pictures_lock = PTHREAD_MUTEX_INITIALIZER;

// With the lock.
static void drop_pictures(Pictures *q) {
    for (int n = 0; n < 3; n++) if (q->all[n]) { CFRelease(q->all[n]); q->all[n] = NULL; }
    q->next = q->shown = -1;
}
static IOSurfaceRef new_picture(size_t w, size_t h) {
    size_t row = IOSurfaceAlignProperty(kIOSurfaceBytesPerRow, w * 4);
    IOSurfaceRef s = IOSurfaceCreate((CFDictionaryRef)@{(id)kIOSurfaceWidth: @(w), (id)kIOSurfaceHeight: @(h), (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfaceBytesPerRow: @(row), (id)kIOSurfaceAllocSize: @(row * h), (id)kIOSurfacePixelFormat: @((uint32_t)'BGRA')});
    if (!s) return NULL;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CFPropertyListRef named = CGColorSpaceCopyPropertyList(space);
    if (named) { IOSurfaceSetValue(s, kIOSurfaceColorSpace, named); CFRelease(named); }
    CGColorSpaceRelease(space);
    return s;
}
// The slot's window is gone.
static void forget_pictures(int i) {
    pthread_mutex_lock(&pictures_lock);
    drop_pictures(&pictures[i]);
    free(slots[i].shape);
    slots[i].shape = NULL;
    slots[i].shape_count = 0;
    slots[i].shaped = slots[i].shape_new = 0;
    pthread_mutex_unlock(&pictures_lock);
}

static void copy_row(uint32_t *t, const uint32_t *f, size_t from, size_t to, int alphas, uint32_t key) {
    if (alphas == 1) memcpy(t + from, f + from, (to - from) * 4);
    else if (alphas == 2) for (size_t x = from; x < to; x++) t[x] = (f[x] & 0xFFFFFF) == key ? 0 : f[x] | 0xFF000000;
    else for (size_t x = from; x < to; x++) t[x] = f[x] | 0xFF000000;
}
// Whether a window lets what is behind it be seen, on the main thread.
static void set_see_through(int i) {
    NSWindow *w = slots[i].window;
    BOOL through = slots[i].alphas != 0 || slots[i].shaped;
    if (!w || [w isOpaque] != through) return;
    [w setOpaque:!through];
    [w setBackgroundColor:through ? [NSColor clearColor] : [NSColor windowBackgroundColor]];
    [w setHasShadow:!through];
    [[slots[i].view layer] setBackgroundColor:through ? NULL : [[NSColor windowBackgroundColor] CGColor]];
}
// Cuts a window's view to its region, on the main thread. The Mac gives clicks to a layer with a
// picture of an IOSurface wherever it is, whatever its pixels' alphas; to a masked one only inside of the mask.
static void set_mask(int i) {
    CALayer *layer = [slots[i].view layer];
    CAShapeLayer *mask = nil;
    pthread_mutex_lock(&pictures_lock);
    CGRect all = [layer bounds];
    BOOL keep = !slots[i].shape_new && (!slots[i].shaped || CGRectEqualToRect([[layer mask] frame], all));
    if (!keep && slots[i].shaped && !slots[i].full_width) {
        CGFloat k = 1 / [layer contentsScale];
        CGMutablePathRef path = CGPathCreateMutable();
        for (size_t n = 0; n < slots[i].shape_count; n++) {
            const int64_t *r = slots[i].shape + 4 * n;
            CGPathAddRect(path, NULL, CGRectMake(r[0] * k, r[1] * k, (r[2] - r[0]) * k, (r[3] - r[1]) * k));
        }
        mask = [CAShapeLayer layer];
        [mask setFrame:all];
        [mask setPath:path];
        CGPathRelease(path);
    }
    slots[i].shape_new = 0;
    pthread_mutex_unlock(&pictures_lock);
    if (!keep) [layer setMask:mask];
}

// Shows a copy of pixels, made now, in a window's view.
static void present(int i, const uint8_t *pixels, size_t w, size_t h, size_t stride) {
    if (!w || !h || !pixels) return;
    if (i == embedded_slot) { embed_send(1, pixels, w, h, stride); return; }
    int alphas = slots[i].alphas;
    uint32_t key = slots[i].key;
    Pictures *q = &pictures[i];
    @autoreleasepool {
        pthread_mutex_lock(&pictures_lock);
        if (q->width != w || q->height != h || !q->all[0]) {
            drop_pictures(q);
            for (int n = 0; n < 3; n++) q->all[n] = new_picture(w, h);
            q->width = w; q->height = h;
        }
        // One that waits is replaced; else one that neither the layer nor the window server has.
        int n = q->next;
        for (int k = 0; n < 0 && k < 3; k++) if (k != q->shown && q->all[k] && !IOSurfaceIsInUse(q->all[k])) n = k;
        for (int k = 0; n < 0 && k < 3; k++) if (k != q->shown) n = k;
        IOSurfaceRef s = q->all[n];
        if (!s) { drop_pictures(q); pthread_mutex_unlock(&pictures_lock); return; }
        IOSurfaceLock(s, 0, NULL);
        uint8_t *to = IOSurfaceGetBaseAddress(s);
        size_t row = IOSurfaceGetBytesPerRow(s);
        for (size_t y = 0; y < h; y++) {
            const uint32_t *f = (const uint32_t *)(pixels + y * stride);
            uint32_t *t = (uint32_t *)(to + y * row);
            if (slots[i].shaped) memset(t, 0, w * 4); else copy_row(t, f, 0, w, alphas, key);
        }
        for (size_t k = 0; slots[i].shaped && k < slots[i].shape_count; k++) {
            const int64_t *r = slots[i].shape + 4 * k;
            size_t left = r[0] < 0 ? 0 : (size_t)r[0], right = r[2] < 0 ? 0 : (size_t)r[2] > w ? w : (size_t)r[2], end = r[3] < 0 ? 0 : (size_t)r[3] > h ? h : (size_t)r[3];
            for (size_t y = r[1] < 0 ? 0 : (size_t)r[1]; left < right && y < end; y++) copy_row((uint32_t *)(to + y * row), (const uint32_t *)(pixels + y * stride), left, right, alphas, key);
        }
        IOSurfaceUnlock(s, 0, NULL);
        q->next = n;
        int asked = q->asked;
        q->asked = 1;
        pthread_mutex_unlock(&pictures_lock);
        if (asked) return;
    }
    on_main(^{
        pthread_mutex_lock(&pictures_lock);
        q->asked = 0;
        IOSurfaceRef s = q->next >= 0 ? (IOSurfaceRef)CFRetain(q->all[q->next]) : NULL;
        if (s) { q->shown = q->next; q->next = -1; }
        pthread_mutex_unlock(&pictures_lock);
        if (!s) return;
        if (slots[i].used && slots[i].view) {
            [CATransaction begin];
            [CATransaction setDisableActions:YES];
            [[slots[i].view layer] setContents:(id)s];
            set_mask(i);
            [CATransaction commit];
        }
        CFRelease(s);
    });
}

// A record of UI_ALERT: the caption, the text (UTF-16 and lengths), MessageBox's type, and where the answer goes.
typedef struct { uint64_t caption, caption_count, text, text_count, type, answer; } Alert;
// A record of UI_COLOR: the colour, 0x00BBGGRR as Windows has it, which the choice replaces; the answer.
typedef struct { uint64_t rgb, answer; } ColorChoice;
// A record of UI_FONT: the face's name, UTF-16 with a zero after it in room for 32 units; its size in tenths of a
// point; bold; italic: all of which the choice replaces; the answer.
typedef struct { uint64_t face, tenths, bold, italic, answer; } FontChoice;

static NSString *ns_wide(uint64_t at, uint64_t count) {
    return at ? [NSString stringWithCharacters:(const unichar *)at length:count] : @"";
}

// NSCursor's hide and unhide count; Mast's cursor is shown or not.
static void show_cursor(int on) {
    if (on != cursor_hidden) return;
    if (!asker) { if (on) [NSCursor unhide]; else [NSCursor hide]; }
    cursor_hidden = !on;
    hold_pointer();
}

// A program's own cursor from its pixels, the caller's to release.
static NSCursor *cursor_of(uint64_t pixels, uint64_t size, uint64_t hot) {
    size_t w = (size_t)(size & 0xFFFFFFFF), h = (size_t)(size >> 32);
    if (!pixels || w == 0 || h == 0 || w > 256 || h > 256) return nil;
    CFDataRef data = CFDataCreate(NULL, (const UInt8 *)pixels, (CFIndex)(w * h * 4));
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGImageRef image = CGImageCreate(w, h, 8, 32, w * 4, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, provider, NULL, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(provider);
    CFRelease(data);
    if (!image) return nil;
    NSImage *picture = [[NSImage alloc] initWithCGImage:image size:NSMakeSize((CGFloat)w, (CGFloat)h)];
    CGImageRelease(image);
    NSCursor *cursor = [[NSCursor alloc] initWithImage:picture hotSpot:NSMakePoint((CGFloat)(hot & 0xFFFFFFFF), (CGFloat)(hot >> 32))];
    [picture release];
    return cursor;
}
// An animated cursor shows its steps for as long as no other cursor takes its place: each one that is set has a number.
static uint64_t cursor_turn;
static void animate_cursor(NSArray *all, double *times, NSUInteger at, uint64_t turn) {
    [all retain];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(times[at] * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        if (turn == cursor_turn) {
            NSUInteger next = (at + 1) % [all count];
            if (!cursor_hidden && [NSApp isActive]) [(NSCursor *)[all objectAtIndex:next] set];
            animate_cursor(all, times, next, turn);
        } else free(times);
        [all release];
    });
}

// For host/bridge-ui.m, on the main thread.
NSWindow *mast_ui_window_of(uint64_t slot) { return slot && slot <= SLOTS && slots[slot - 1].used ? slots[slot - 1].window : nil; }
// How a bridge's layer lies in the window: where, and how large a point of the program's is.
void mast_ui_fit(uint64_t slot, double *scale, double *x, double *y) { *scale = 1; *x = *y = 0; if (slot && slot <= SLOTS && slots[slot - 1].used) fit_of((int)slot - 1, scale, x, y); }
// Whether the window is on the screen though its program minimized it: one in the Mac's full screen stays there until the person comes back, and
// so does the picture that an engine made. The window's own surface would be seen without it, which is white in most games. One that the program
// hid is seen for the moment that the Mac takes to leave full screen.
int mast_ui_stays(uint64_t slot) { return slot && slot <= SLOTS && slots[slot - 1].used && slots[slot - 1].full && (slots[slot - 1].low || slots[slot - 1].dropped || slots[slot - 1].hidden); }
int mast_ui_is_full(uint64_t slot) { return slot && slot <= SLOTS && slots[slot - 1].used && slots[slot - 1].full_width != 0; }
NSView *mast_ui_view_of(uint64_t slot) { return slot && slot <= SLOTS && slots[slot - 1].used ? slots[slot - 1].view : nil; }

// What performance counters count, for runtime/src/pdh.rt. what 1: each processor's idle and whole time in ticks go to `to`, for `c` of them
// at most, and how many there are is the answer. 2: how many ns the transfers of the disk took together that the open file `c` is on. 3: how
// many bytes of memory the graphics card uses. 0 if that isn't known.
static uint64_t counts(uint64_t what, uint64_t *to, uint64_t c) {
    if (what == 1) {
        natural_t n = 0;
        processor_info_array_t info;
        mach_msg_type_number_t words = 0;
        mach_port_t host = mach_host_self();
        kern_return_t r = host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &n, &info, &words);
        mach_port_deallocate(mach_task_self(), host);
        if (r) return 0;
        for (natural_t i = 0; i < n && i < c; i++) {
            const unsigned int *t = ((processor_cpu_load_info_t)info)[i].cpu_ticks;
            to[2 * i] = t[CPU_STATE_IDLE];
            to[2 * i + 1] = (uint64_t)t[CPU_STATE_IDLE] + t[CPU_STATE_USER] + t[CPU_STATE_SYSTEM] + t[CPU_STATE_NICE];
        }
        vm_deallocate(mach_task_self(), (vm_address_t)info, words * sizeof(integer_t));
        return n;
    }
    if (what == 4) {
        // After how many seconds the Mac turns its screen off and sleeps, 0 for never: with mains, and then the same on its battery. How many there are.
        static CFDictionaryRef (*active)(void);
        static dispatch_once_t once;
        dispatch_once(&once, ^{ active = (CFDictionaryRef (*)(void))dlsym(RTLD_DEFAULT, "IOPMCopyActivePMPreferences"); });
        CFDictionaryRef all = active ? active() : NULL;
        uint64_t n = 0;
        for (NSString *supply in @[@"AC Power", @"Battery Power"]) {
            NSDictionary *own = all && CFGetTypeID(all) == CFDictionaryGetTypeID() ? [(NSDictionary *)all objectForKey:supply] : nil;
            NSNumber *screen = [own objectForKey:@"Display Sleep Timer"], *whole = [own objectForKey:@"System Sleep Timer"];
            if (!screen || !whole) break;
            to[n++] = [screen unsignedIntValue] * 60;
            to[n++] = [whole unsignedIntValue] * 60;
        }
        if (all) CFRelease(all);
        return n;
    }
    uint64_t found = 0;
    if (what == 2) {
        // A volume lies on others, down to the disk whose driver counts.
        struct statfs f;
        if (fstatfs((int)c, &f) || strncmp(f.f_mntfromname, "/dev/", 5)) return 0;
        io_service_t volume = IOServiceGetMatchingService(kIOMainPortDefault, IOBSDNameMatching(kIOMainPortDefault, 0, f.f_mntfromname + 5));
        while (volume && !found) {
            // APFS has statistics of its own by the same name, without times.
            CFDictionaryRef d = IORegistryEntryCreateCFProperty(volume, CFSTR(kIOBlockStorageDriverStatisticsKey), NULL, 0);
            if (d && CFGetTypeID(d) == CFDictionaryGetTypeID()) {
                NSNumber *reads = [(NSDictionary *)d objectForKey:@kIOBlockStorageDriverStatisticsTotalReadTimeKey], *writes = [(NSDictionary *)d objectForKey:@kIOBlockStorageDriverStatisticsTotalWriteTimeKey];
                if (reads && writes) { *to = [reads unsignedLongLongValue] + [writes unsignedLongLongValue]; found = 1; }
            }
            if (d) CFRelease(d);
            io_registry_entry_t below = 0;
            if (found || IORegistryEntryGetParentEntry(volume, kIOServicePlane, &below)) below = 0;
            IOObjectRelease(volume);
            volume = below;
        }
    } else if (what == 3) {
        io_service_t card = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOAccelerator"));
        if (!card) return 0;
        CFDictionaryRef d = IORegistryEntryCreateCFProperty(card, CFSTR("PerformanceStatistics"), NULL, 0);
        IOObjectRelease(card);
        if (d && CFGetTypeID(d) == CFDictionaryGetTypeID()) {
            NSNumber *used = [(NSDictionary *)d objectForKey:@"In use system memory"];
            if (used) { *to = [used unsignedLongLongValue]; found = 1; }
        }
        if (d) CFRelease(d);
    }
    return found;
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
        extern int mast_ui_screen_wanted(uint32_t *width, uint32_t *height);
        uint32_t width, height;
        if (mast_ui_screen_wanted(&width, &height)) { o[0] = width; o[1] = height; o[2] = o[3] = 0; }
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
        s->x = x; s->y = y; s->width = w; s->height = h;
        mast_log_display("window %d is made at %lld, %lld, %lld x %lld", i + 1, x, y, w, h);
        uint64_t flags = d;
        on_main(^{
            MastWindow *win = [[MastWindow alloc] initWithContentRect:mac_rect(x, y, w > 0 ? w : 1, h > 0 ? h : 1)
                styleMask:mask_of(flags) backing:NSBackingStoreBuffered defer:NO];
            win->slot = i;
            // Beside a full-screen window, in its space.
            [win setCollectionBehavior:NSWindowCollectionBehaviorFullScreenAuxiliary];
            [win setReleasedWhenClosed:NO];
            [win setRestorable:NO];
            [win setDelegate:delegate];
            [win setAcceptsMouseMovedEvents:YES];
            if (flags & W_TOPMOST) [win setLevel:NSFloatingWindowLevel];
            if (flags & W_THROUGH) [win setIgnoresMouseEvents:YES];
            MastWindowView *v = [[MastWindowView alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
            v->slot = i;
            [v setWantsLayer:YES];
            [[v layer] setContentsGravity:kCAGravityTopLeft];
            [[v layer] setContentsScale:1.0];
            [[v layer] setMagnificationFilter:kCAFilterNearest];
            [[v layer] setBackgroundColor:[[NSColor windowBackgroundColor] CGColor]];
            [v registerForDraggedTypes:@[NSPasteboardTypeFileURL, NSPasteboardTypeString]];
            // For mouseExited; the moves come without it.
            [v addTrackingArea:[[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways | NSTrackingInVisibleRect owner:v userInfo:nil] autorelease]];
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
            // Menus and hints are popups that don't take the keys.
            uint64_t kind = slots[i].flags;
            if (how != 0 && how != 3 && !(kind & (W_TOOL | W_QUIET)) && (!(kind & W_POPUP) || how != 2)) { slots[i].docked = YES; enter_dock(); }
            if (how == 0) { slots[i].docked = NO; window_gone(); }
            slots[i].hidden = how == 0;
            if (how != 0 && behind_a_game(i)) { slots[i].away = YES; [w orderOut:nil]; return; }
            switch (how) {
            case 0: slots[i].small = 0; let_go(i); [w orderOut:nil]; script_key_gone(i); break;
            case 1: take_key(i); full_step(i); break;
            case 2: [w orderFront:nil]; full_step(i); break;
            // One that fills the screen has a space of its own to be left in; the program's window comes back when
            // the person comes back to it.
            // So does one that the Mac can't put into the Dock.
            case 3: if (slots[i].full_width || !([w styleMask] & NSWindowStyleMaskMiniaturizable)) slots[i].low = 1; else shrink(i); break;
            case 4: if (![w isZoomed]) [w zoom:nil]; take_key(i); break;
            case 5: {
                int was = slots[i].small;
                slots[i].small = 0;
                if (slots[i].low) slots[i].low = 0;
                else if ([w isMiniaturized]) [w deminiaturize:nil];
                else if (was && !slots[i].shrinks) { if (![w isVisible]) [w orderFront:nil]; full_step(i); }
                else if (!was && [w isZoomed]) [w zoom:nil];
                break;
            }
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
            slots[i].x = x; slots[i].y = y; slots[i].width = w; slots[i].height = h;
            if (!win || slots[i].full_width || slots[i].full || slots[i].moving) return;
            NSRect r = [win frameRectForContentRect:mac_rect(x, y, w > 0 ? w : 1, h > 0 ? h : 1)];
            if (NSEqualRects(r, [win frame])) return;
            // The program knows of it, and may have gone on to another size already: it hears only of what it didn't ask for.
            framed = i;
            [win setFrame:r display:NO];
            framed = -1;
            NSRect got = [win frame];
            NSNotification *n = [NSNotification notificationWithName:NSWindowDidResizeNotification object:win];
            if (!NSEqualSizes(got.size, r.size)) [(id<NSWindowDelegate>)[win delegate] windowDidResize:n];
            if (!NSEqualPoints(got.origin, r.origin)) [(id<NSWindowDelegate>)[win delegate] windowDidMove:n];
        });
        return 1;
    }
    case UI_LIMITS: {
        // a: the slot; b, c: the smallest and the largest size, width and height in 32 bits each.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        on_main(^{
            slots[i].smallest = NSMakeSize((uint32_t)b, (uint32_t)(b >> 32));
            slots[i].largest = NSMakeSize((uint32_t)c, (uint32_t)(c >> 32));
        });
        return 1;
    }
    case UI_WINDOW_STYLE: {
        // a: the slot; b: the flags that it has from now on, as in UI_WINDOW_NEW.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        on_main(^{
            Slot *s = &slots[i];
            uint64_t was = s->flags;
            s->flags = b;
            if (!s->window || was == b || s->full_width || s->full || s->moving) return;
            if ((was ^ b) & W_THROUGH) [s->window setIgnoresMouseEvents:(b & W_THROUGH) != 0];
            if (mask_of(was) != mask_of(b)) {
                NSRect inside = [s->window contentRectForFrameRect:[s->window frame]];
                NSString *title = [[[s->window title] retain] autorelease];
                framed = i;
                [s->window setStyleMask:mask_of(b)];
                [s->window setTitle:title];
                [s->window setFrame:[s->window frameRectForContentRect:inside] display:YES];
                framed = -1;
                [s->window makeFirstResponder:s->view];
            }
            if ((was ^ b) & W_TOPMOST) [s->window setLevel:(b & W_TOPMOST) ? NSFloatingWindowLevel : NSNormalWindowLevel];
        });
        return 1;
    }
    case UI_FULL: {
        // a: the slot; b: width | height << 32 of the program's screen, which the window fills, or 0. With c the window, whose styles
        // are d and e, lies over the screen without filling it, which is for the log.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used || i == embedded_slot) return 0;
        if (c) {
            static uint64_t told[SLOTS];
            uint64_t now = d << 32 | (e & 0xFFFFFFFF);
            if (told[i] != now) mast_log_display("window %d lies over the screen and doesn't fill it: style %08x, extended %08x", i + 1, (unsigned)d, (unsigned)e);
            told[i] = now;
            BOOL only_behind = (d & 0x08000000) && (e & 0x80);      // WS_DISABLED and WS_EX_TOOLWINDOW
            on_main(^{ slots[i].backdrop = only_behind; backdrops(); });
            return 1;
        }
        on_main(^{
            Slot *s = &slots[i];
            int64_t w = (int64_t)(b & 0xFFFFFFFF), h = (int64_t)(b >> 32);
            if (!s->window) return;
            if (!w && s->full && (scripted ? script_key_slot < 0 : ![NSApp isActive])) {
                if (!s->dropped) mast_log_display("window %d let go of the screen behind another program, and stays", i + 1);
                s->dropped = 1;
                return;
            }
            BOOL stayed = s->dropped;
            s->dropped = 0;
            if (s->full_width == w && s->full_height == h) { if (stayed) mast_bridge_place_layers((uint64_t)i + 1); return; }
            if (!s->full_width) s->left = 0;
            mast_log_display(w ? "window %d fills the screen, %lld x %lld" : "window %d doesn't fill the screen any more", i + 1, w, h);
            BOOL was_left = s->left && w == 0;
            s->full_width = w;
            s->full_height = h;
            if (was_left) { s->left = 0; put_back(i); }
            if (!w) s->low = 0;
            // A game that changes its resolution lets go of the screen for a moment and takes it again: the window stays there.
            if (!w && s->full && !s->moving && !no_space() && [s->window isVisible]) {
                NSWindow *of = [s->window retain];
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 400 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
                    if (slots[i].used && slots[i].window == of && !slots[i].full_width) full_step(i);
                    [of release];
                });
                return;
            }
            full_step(i);
        });
        return 1;
    }
    case UI_MODE: {
        // a: which of the main display's modes, or -1 for the one it has; b: where its width, height and refresh rate
        // go, 8 bytes each. How many there are.
        extern uint64_t mast_bridge_mode(uint64_t which, uint64_t *out, uint64_t number);
        return mast_bridge_mode(a, (uint64_t *)b, c);
    }
    case UI_IDLE: {
        // A count that the Mac keeps for all programs; which keys they were isn't told.
        double idle = CGEventSourceSecondsSinceLastEventType(kCGEventSourceStateCombinedSessionState, kCGAnyInputEventType);
        return idle > 0 && idle < 1e9 ? (uint64_t)(idle * 1000) : 0;
    }
    case UI_POWER: {
        // The Mac's power: bit 0: it has a battery, 1: it is on mains, 2: it charges; bits 8 to 15 percent; from bit 32
        // the seconds left. 0: nothing is known. With a: from now on the runtime hears of changes, by the thread's records b.
        if (a) { watch_power(b); return 0; }
        CFTypeRef info = IOPSCopyPowerSourcesInfo();
        if (!info) return 0;
        CFArrayRef list = IOPSCopyPowerSourcesList(info);
        uint64_t r = 2;
        CFStringRef from = IOPSGetProvidingPowerSourceType(info);
        if (from && CFEqual(from, CFSTR(kIOPMBatteryPowerKey))) r = 0;
        for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++) {
            NSDictionary *d = (NSDictionary *)IOPSGetPowerSourceDescription(info, CFArrayGetValueAtIndex(list, i));
            if (![[d objectForKey:@kIOPSTypeKey] isEqual:@kIOPSInternalBatteryType]) continue;
            int64_t now = [[d objectForKey:@kIOPSCurrentCapacityKey] longLongValue], most = [[d objectForKey:@kIOPSMaxCapacityKey] longLongValue];
            int64_t left = [[d objectForKey:@kIOPSTimeToEmptyKey] longLongValue];
            r |= 1;
            if ([[d objectForKey:@kIOPSIsChargingKey] boolValue]) r |= 4;
            if (most > 0) r |= (uint64_t)(now * 100 / most) << 8;
            if (left > 0) r |= (uint64_t)(left * 60) << 32;
        }
        if (list) CFRelease(list);
        CFRelease(info);
        return r;
    }
    case UI_COUNTS: return counts(a, (uint64_t *)b, c);
    case UI_AWAKE: {
        // SetThreadExecutionState: a: whether the system stays awake, b: whether the display does; or c: 1 to start the system's idle
        // timer anew, 2 the display's too. Some programs do that for each picture, and the Mac's timers count minutes.
        if (c) {
            static _Atomic uint64_t last[2];
            uint64_t at = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), before = atomic_load(&last[c == 2]);
            if ((before && at - before < 10 * NSEC_PER_SEC) || !atomic_compare_exchange_strong(&last[c == 2], &before, at)) return 1;
            IOPMAssertionID one = kIOPMNullAssertionID;
            if (c == 2) IOPMAssertionDeclareUserActivity(CFSTR("A Windows program asked for the display"), kIOPMUserActiveLocal, &one);
            else IOPMAssertionCreateWithDescription(kIOPMAssertPreventUserIdleSystemSleep, CFSTR("A Windows program asked to stay awake"), NULL, NULL, NULL, 60, kIOPMAssertionTimeoutActionRelease, &one);
            return 1;
        }
        static id<NSObject> activity;
        static uint64_t now;
        uint64_t next = a | b << 1;
        on_main(^{
            if (next == now) return;
            now = next;
            NSProcessInfo *p = [NSProcessInfo processInfo];
            if (activity) { [p endActivity:activity]; [activity release]; activity = nil; }
            if (next) activity = [[p beginActivityWithOptions:NSActivityUserInitiated | ((next & 1) ? NSActivityIdleSystemSleepDisabled : 0) | ((next & 2) ? NSActivityIdleDisplaySleepDisabled : 0) reason:@"A Windows program asked to stay awake"] retain];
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
            s->docked = NO;
            window_gone();
            tell_front();
            forget_pictures(i);
            pthread_mutex_lock(&slots_lock);
            s->used = 0;
            pthread_mutex_unlock(&slots_lock);
            backdrops();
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
            cursor_turn++;
            show_cursor(kind != 0);
            if (kind != 0) [c set];
        });
        return 1;
    }
    case UI_CURSOR_IMAGE: {
        // a: 32-bit pixels of premultiplied alpha; b: width | height << 32; c: hot spot x | y << 32; e: an animated one's
        // steps, or 0: how many, then for each the same three and how long it shows, in 60ths of a second.
        const uint64_t *steps = (const uint64_t *)e;
        NSCursor *one = cursor_of(a, b, c);
        if (!one) return 0;
        NSMutableArray *all = nil;
        uint64_t n = steps ? steps[0] : 0;
        double *times = NULL;
        if (n > 1) {
            all = [[NSMutableArray alloc] init];
            times = calloc(n, sizeof *times);
            for (uint64_t i = 0; i < n; i++) {
                const uint64_t *at = steps + 1 + 4 * i;
                NSCursor *next = cursor_of(at[0], at[1], at[2]);
                [all addObject:next ?: one];
                times[i] = (double)at[3] / 60;
                [next release];
            }
        }
        on_main(^{
            show_cursor(1);
            [one set];
            [one release];
            cursor_turn++;
            if (all) animate_cursor(all, times, 0, cursor_turn);
            [all release];
        });
        return 1;
    }
    case UI_BEEP:
        on_main(^{ NSBeep(); });
        return 1;
    case UI_RAW: mast_input_raw(a != 0); return 1;
    case UI_CURSOR_PLACE: {
        // SetCursorPos: a and b: the point on the screen. Only the program in front may move the Mac's pointer.
        if (scripted) return 1;
        CGPoint to = CGPointMake((double)(int64_t)a, (double)(int64_t)b);
        on_main(^{
            if (![NSApp isActive]) return;
            CGPoint there = on_mac(to);
            if (held) { held_at = there; keep_inside(); show_place(); return; }
            CGWarpMouseCursorPosition(there);
            // Without this the Mac ignores the mouse for a quarter of a second.
            CGAssociateMouseAndMouseCursorPosition(true);
        });
        return 1;
    }
    case UI_CURSOR_CLIP: {
        // ClipCursor: a: the slot of the program's window that is active, or 0 for none; b and c: the rectangle's
        // corner and its size on the screen, x | y << 32. See hold_pointer.
        int i = (int)a - 1;
        if (scripted || i >= SLOTS) return 1;
        CGRect r = CGRectMake((int32_t)(uint32_t)b, (int32_t)(b >> 32), (uint32_t)c, (double)(c >> 32));
        on_main(^{ clip_slot = i; clip_asked = r; hold_pointer(); });
        return 1;
    }
    case UI_TRAY: {
        // The notification area, see host/tray.m. a: 1 an icon: b: its number, c: what changes, d: pixels, e: their size, f: its tip; 2 where it is, into c; 3 a
        // balloon: c: 1 without a sound, d: its title, e: its text. A text is the address of its place and its length.
        const uint64_t *first = (const uint64_t *)(a == 1 ? f : d), *second = (const uint64_t *)e;
        if (a == 1) return mast_tray_set(b, c, d, e, first ? first[0] : 0, first ? first[1] : 0);
        if (a == 2) return mast_tray_place(b, (int64_t *)c);
        return mast_tray_notice(b, c, first[0], first[1], second[0], second[1]);
    }
    case UI_VOICE: return mast_voice_told(a, b, c, d, e, f);
    case UI_WEB: return mast_web_told(a, b, c, d, e, f);
    case UI_COMPOSE: return mast_bridge_compose(a, b, c, d, (const int64_t *)e);
    case UI_SOON: {
        // a: the slot. Its window gets EV_SOON a frame from now, whatever its thread does then.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        uint64_t id = slots[i].id;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 60), dispatch_get_main_queue(), ^{ to_runtime(EV_SOON, id, 0, 0, 0, 0); });
        return 1;
    }
    case UI_DOCK: {
        // See host/dock.m. a: 1 how far a task is: b: its state, c: of 1000, or -1 for either as it was; 2 the small icon: b: pixels,
        // c: their size; 3 the display's ramp, b, or 0 for none.
        if (a == 1) mast_dock_progress((int64_t)b, (int64_t)c);
        else if (a == 2) mast_dock_mark(b, c);
        else mast_dock_gamma((const uint16_t *)b);
        return 1;
    }
    case UI_LOOK: {
        // The title bar's look, as a program asked the compositor for it: a: the slot; b: 1 for a dark one; c: 1 if it has a
        // color of its own, d, 0x00BBGGRR.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        on_main(^{
            NSWindow *w = slots[i].window;
            if (!w) return;
            // Words of a color of the program's are light where that is dark.
            CGFloat red = (d & 0xFF) / 255.0, green = (d >> 8 & 0xFF) / 255.0, blue = (d >> 16 & 0xFF) / 255.0;
            BOOL dark = c ? 0.299 * red + 0.587 * green + 0.114 * blue < 0.5 : b != 0;
            [w setAppearance:dark ? [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] : c ? [NSAppearance appearanceNamed:NSAppearanceNameAqua] : nil];
            [w setTitlebarAppearsTransparent:c != 0];
            if ([w isOpaque]) [w setBackgroundColor:c ? [NSColor colorWithSRGBRed:red green:green blue:blue alpha:1] : [NSColor windowBackgroundColor]];
        });
        return 1;
    }
    case UI_ALPHA: {
        // A layered window: a: the slot; b: the opacity, 0 to 255; c: 1 if its pixels have alphas, 2 if those of the
        // color d, 0x00RRGGBB, are seen through.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        CGFloat alpha = (CGFloat)(b & 0xFF) / 255.0;
        slots[i].key = (uint32_t)d;
        slots[i].alphas = (int)c;
        on_main(^{
            NSWindow *w = slots[i].window;
            if (!w) return;
            [w setAlphaValue:alpha];
            set_see_through(i);
        });
        return 1;
    }
    case UI_SHAPE: {
        // A window's region: a: the slot; b: its rectangles, left, top, right and bottom of 64 bits each, in the picture's pixels;
        // c: how many; d: whether it has one. Pictures shown from now on have it.
        int i = (int)a - 1;
        if (i < 0 || i >= SLOTS || !slots[i].used) return 0;
        int64_t *shape = c ? malloc(32 * c) : NULL;
        if (shape) memcpy(shape, (const void *)b, 32 * c);
        pthread_mutex_lock(&pictures_lock);
        free(slots[i].shape);
        slots[i].shape = shape;
        slots[i].shape_count = shape ? c : 0;
        slots[i].shaped = d != 0;
        slots[i].shape_new = 1;
        pthread_mutex_unlock(&pictures_lock);
        on_main(^{ set_see_through(i); });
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
        uint64_t id = slots[i].id;
        on_main(^{
            // Without the lock, below, the window may have gone meanwhile.
            BOOL there = slots[i].used && slots[i].id == id;
            NSView *v = there ? slots[i].view : nil;
            NSEvent *press = there ? slots[i].last_press : nil;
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
        // The main thread takes the runtime's lock for each event, and the mouse is moving: with the lock held here it would wait for that and
        // never get to the block. The runtime keeps the payload until this returns.
        mast_runtime_unlock();
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        mast_runtime_lock();
        dispatch_release(done);
        return begun;
    }
    case UI_ATTENTION: {
        // FlashWindowEx: the Dock icon bounces, once (a = 1) or until the app is active (a = 2); a = 0 stops it.
        static NSInteger request = -1;
        if (!go) return 0;
        uint64_t how = a;
        mast_dock_log(how == 2 ? "flash until active" : how ? "flash once" : "flash no more");
        if (getenv("MAST_DOCK_LOG")) return 1;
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
            // MAST_ALERT_ANSWER=no: a question gets the answer that agrees to nothing. Programs ask whether they may send data.
            const char *wanted = getenv("MAST_ALERT_ANSWER");
            if (wanted && !strcmp(wanted, "no")) { static const uint64_t refuses[7] = { 1, 2, 3, 7, 7, 2, 2 }; return refuses[k]; }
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
            NSModalResponse r = ask(alert);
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
    case UI_PANEL:
        // See panel.m; a test's answers come from the environment.
        if (mast_panel_scripted((Panel *)a)) return ((Panel *)a)->answer;
        if (!go) return 0;
        start();
        return mast_panel_show((Panel *)a);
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
            BOOL took = ask(alert) == NSAlertFirstButtonReturn;
            if (took) {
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
            BOOL took = ask(alert) == NSAlertFirstButtonReturn;
            if (took) {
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
        if (open_logged(what, b)) return 1;
        NSString *text = [NSString stringWithUTF8String:what];
        NSURL *u = b ? [NSURL fileURLWithPath:text] : [NSURL URLWithString:text];
        if (!u) return 0;
        if (b == 2) { [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[u]]; return 1; }
        // Without an app for it the Mac would ask the person which one to take, where Windows tells the program that there is none.
        if (![[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:u]) return 0;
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
- (void)key:(NSEvent *)e down:(BOOL)down {
    uint64_t a, b, c, d;
    if (shortcut(e, down, ^(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { [self send:EV_KEY a:a b:b c:c d:d]; })) return;
    key_arguments(e, down, &a, &b, &c, &d);
    [self send:EV_KEY a:a b:b c:c d:d];
}
- (void)keyDown:(NSEvent *)e { [self key:e down:YES]; }
- (void)keyUp:(NSEvent *)e { [self key:e down:NO]; }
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
