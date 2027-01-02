// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// voice.m: the program's windows for VoiceOver and the Mac's other assistive programs. The runtime's side is runtime/src/voice.rt.
//
// AppKit asks a window's view on its thread, and what is in the window only the window's own thread knows, which may be busy, wait for
// something, or hang. So the view answers from the last description that the thread gave. The first question asks for one and waits a
// moment for it; every later one gets what is there, and a new description comes when something changed or the last is old. A program
// that doesn't answer has a window with a title and nothing in it.
//
// Nothing of this runs, and the runtime does nothing for it, until AppKit asks for the first time. When nobody has asked for a
// minute, and VoiceOver isn't on, the runtime stops telling what changes.
//
// The roles that elements get are those that W3C's Core Accessibility API Mappings give the same things on the Mac.
#import "voice.h"
#include <pthread.h>
#include <sys/time.h>

// What the runtime tells and is asked, as in voice.rt.
enum { TREE = 1, GONE, CHANGED, SAY };
enum { DESCRIBE = 1, ACT, OFF };
enum { PRESS = 1, FOCUS, SET_VALUE, PICK, INCREMENT, DECREMENT, SET_NUMBER, SELECT_RANGE, EXPAND, COLLAPSE, SHOW_MENU, SCROLL_TO, REPLACE };
#define CAN(n) (1ull << (n))
enum {
    S_UNAVAILABLE = 1, S_SELECTED = 2, S_FOCUSED = 4, S_CHECKED = 0x10, S_MIXED = 0x20, S_READONLY = 0x40, S_EXPANDED = 0x200, S_COLLAPSED = 0x400,
    S_INVISIBLE = 0x8000, S_OFFSCREEN = 0x10000, S_PROTECTED = 0x20000000, S_HASPOPUP = 0x40000000
};
#define S_NUMBER (1ull << 32)
#define S_EDITABLE (1ull << 33)
#define S_LINES (1ull << 34)
#define S_UPRIGHT (1ull << 35)
#define S_NOTHING (1ull << 36)
enum {
    R_TITLEBAR = 1, R_MENUBAR, R_SCROLLBAR, R_GRIP, R_WINDOW = 9, R_CLIENT, R_MENUPOPUP, R_MENUITEM, R_TOOLTIP, R_DOCUMENT = 15, R_PANE, R_DIALOG = 18,
    R_GROUPING = 20, R_SEPARATOR, R_TOOLBAR, R_STATUSBAR, R_TABLE, R_COLUMNHEADER, R_LINK = 30, R_LIST = 33, R_LISTITEM, R_OUTLINE, R_OUTLINEITEM, R_PAGETAB,
    R_PROPERTYPAGE, R_INDICATOR, R_GRAPHIC, R_STATICTEXT, R_TEXT, R_PUSHBUTTON, R_CHECKBUTTON, R_RADIOBUTTON, R_COMBOBOX, R_DROPLIST, R_PROGRESSBAR,
    R_HOTKEYFIELD = 50, R_SLIDER, R_SPINBUTTON, R_BUTTONDROPDOWN = 56, R_BUTTONMENU, R_PAGETABLIST = 60, R_CLOCK, R_SPLITBUTTON, R_IPADDRESS
};
typedef struct {
    uint64_t key, parent, role, state, actions;
    int64_t x, y, w, h;
    double at, low, high, step;
    uint64_t selection, selected, level, index, of;
    uint64_t name, value, help, kind, lines, line_place;
} Record;
_Static_assert(sizeof(Record) == 192, "a record is what voice.rt writes");

static const double WAIT = 0.3, OLD = 1.0, IDLE = 60;
static double now(void) { return CFAbsoluteTimeGetCurrent(); }

@class VoiceWindow;
@interface VoiceElement : NSAccessibilityElement {
@public
    Record r;
    NSString *name, *value, *help, *kind;
    uint32_t *starts;               // where its lines start
    NSUInteger start_count;
    VoiceWindow *window;            // nil once it is gone
    VoiceElement *up;               // what it is in, or nil for the window
    NSArray *inside, *rows;         // the elements in it, and an outline's rows
    VoiceElement *row_of;           // the text of a row
    VoiceElement *text;             // a row's text
    int ignored, generation;
}
@end
@interface VoiceWindow : NSObject {
@public
    uint64_t id, sent, got;         // the numbers of the last request and of the last that was answered
    double asked, answered, cost, waited;
    int dirty, later, known, menu, told;
    int64_t x, y;                   // where the surface was on the program's screen
    int generation;
    NSMutableDictionary *elements;  // by key
    NSArray *inside;
    VoiceElement *focus;
}
@end

static NSMutableDictionary *windows;    // by id
static double last_question;
static int listening;
static uint64_t numbers;
static dispatch_queue_t asking;

// What came from the runtime's threads, until AppKit's thread has it.
typedef struct Came { struct Came *next; uint64_t kind, id, request, window_kind; void *data; size_t size; } Came;
static pthread_mutex_t came_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t came_more = PTHREAD_COND_INITIALIZER;
static Came *came, **came_end = &came;
static int came_told;

static void refresh(VoiceWindow *w);
static void take(void);

// MAST_VOICE_LOG, for tests: a line for each notification.
static FILE *voice_log(void) {
    static FILE *f;
    static int is;
    if (!is) { const char *p = getenv("MAST_VOICE_LOG"); is = 1; if (p && *p) f = fopen(p, "a"); }
    return f;
}
static NSString *one_line(NSString *s) {
    s = [s stringByReplacingOccurrencesOfString:@"\r\n" withString:@"\\n"];
    s = [s stringByReplacingOccurrencesOfString:@"\r" withString:@"\\n"];
    return [s stringByReplacingOccurrencesOfString:@"\n" withString:@"\\n"];
}
static NSString *text_of(id value) {
    if ([value isKindOfClass:[NSAccessibilityElement class]]) value = [value accessibilityLabel];
    return !value ? @"" : [value isKindOfClass:[NSNumber class]] ? [value stringValue] : one_line([value description]);
}
static void post(id element, NSAccessibilityNotificationName name) {
    FILE *f = voice_log();
    if (f) {
        BOOL ours = [element isKindOfClass:[VoiceElement class]];
        fprintf(f, "%s %s \"%s\" %s\n", [name UTF8String], ours ? [[element accessibilityRole] UTF8String] : "window",
                [text_of(ours ? [element accessibilityLabel] : nil) UTF8String], [text_of(ours ? [element accessibilityValue] : nil) UTF8String]);
        fflush(f);
    }
    NSAccessibilityPostNotification(element, name);
}

// Asking.

static void ask(VoiceWindow *w, uint64_t what, uint64_t key, uint64_t action, const void *more, size_t size) {
    if (!asking) asking = dispatch_queue_create("mast.voice", DISPATCH_QUEUE_SERIAL);
    uint64_t id = w->id, number = what == DESCRIBE ? ++numbers : 0;
    if (number) { w->sent = number; w->asked = now(); w->dirty = 0; }
    // The runtime gives it back.
    void *block = NULL;
    if (more) { block = malloc(size); memcpy(block, more, size); }
    listening = 1;
    // Not from here: whoever has the runtime's lock may be at something long.
    dispatch_async(asking, ^{ mast_ui_voice_event(id, what | number << 8, key, action, (uint64_t)block); });
}
static BOOL in_flight(VoiceWindow *w) { return w->sent > w->got && now() - w->asked < 5; }
/// How long after the last description the next may come, so that a window that changes all the time doesn't work for this alone.
static double pause_of(VoiceWindow *w) { return fmin(fmax(4 * w->cost, 0.1), 2); }
static void refresh(VoiceWindow *w) {
    if (in_flight(w)) { w->dirty = 1; return; }
    double left = w->answered + pause_of(w) - now();
    if (left <= 0) { ask(w, DESCRIBE, 0, 0, NULL, 0); return; }
    w->dirty = 1;
    if (w->later) return;
    w->later = 1;
    uint64_t id = w->id;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(left * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        VoiceWindow *again = [windows objectForKey:@(id)];
        if (!again) return;
        again->later = 0;
        if (again->dirty && listening) refresh(again);
    });
}
static void quiet(void) {
    double left = last_question + IDLE - now();
    if (left <= 0 && ![[NSWorkspace sharedWorkspace] isVoiceOverEnabled]) {
        listening = 0;
        if (asking) dispatch_async(asking, ^{ mast_ui_voice_event(0, OFF, 0, 0, 0); });
        return;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(fmax(left, 10) * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ quiet(); });
}
/// A question of AppKit's about a window: what is known of it, as new as can be had without a wait, but for the first time.
static VoiceWindow *question(uint64_t id) {
    if (!id) return nil;
    BOOL first = !listening;
    last_question = now();
    if (!windows) windows = [NSMutableDictionary new];
    VoiceWindow *w = [windows objectForKey:@(id)];
    if (!w) {
        w = [[VoiceWindow new] autorelease];
        w->id = id;
        w->elements = [NSMutableDictionary new];
        [windows setObject:w forKey:@(id)];
    }
    if (first) { listening = 1; quiet(); }
    take();
    // After a time without questions nobody told what changed.
    if (!w->known || first) {
        if (!in_flight(w)) ask(w, DESCRIBE, 0, 0, NULL, 0);
        // Once for each request, so that a program that hangs costs one wait in five seconds.
        if (w->waited < w->asked) {
            w->waited = w->asked;
            struct timeval t;
            gettimeofday(&t, NULL);
            int64_t until = t.tv_sec * 1000000ll + t.tv_usec + (int64_t)(WAIT * 1e6);
            struct timespec end = { until / 1000000, until % 1000000 * 1000 };
            uint64_t want = w->sent;
            pthread_mutex_lock(&came_lock);
            for (;;) {
                BOOL here = NO;
                for (Came *c = came; c; c = c->next) if (c->id == id && c->request >= want) here = YES;
                if (here || pthread_cond_timedwait(&came_more, &came_lock, &end)) break;
            }
            pthread_mutex_unlock(&came_lock);
            take();
        }
    } else if (w->dirty || now() - w->answered > OLD) refresh(w);
    return w;
}

// Told.

static void apply(VoiceWindow *w, const uint8_t *data, size_t size);
static void forget(VoiceWindow *w);
static void changed(uint64_t id, uint64_t kind) {
    if (!listening) return;
    if (!id) { for (VoiceWindow *w in [windows allValues]) refresh(w); return; }
    VoiceWindow *w = [windows objectForKey:@(id)];
    // A menu is a window that nobody asks about, as the keyboard stays with the one below it.
    if (!w && kind == 11 && mast_ui_voice_view(id)) {
        w = [[VoiceWindow new] autorelease];
        w->id = id;
        w->elements = [NSMutableDictionary new];
        [windows setObject:w forKey:@(id)];
    }
    if (w) { if (kind == 11) w->menu = 1; refresh(w); }
}
static void take(void) {
    pthread_mutex_lock(&came_lock);
    Came *c = came;
    came = NULL;
    came_end = &came;
    came_told = 0;
    pthread_mutex_unlock(&came_lock);
    while (c) {
        @autoreleasepool {
            VoiceWindow *w = c->id ? [[[windows objectForKey:@(c->id)] retain] autorelease] : nil;
            if (c->kind == CHANGED) changed(c->id, c->window_kind);
            else if (c->kind == SAY) {
                NSString *s = [[[NSString alloc] initWithCharacters:c->data length:c->size / 2] autorelease];
                FILE *f = voice_log();
                if (f) { fprintf(f, "say \"%s\"\n", [one_line(s) UTF8String]); fflush(f); }
                NSAccessibilityPostNotificationWithUserInfo([NSApp mainWindow] ?: (id)NSApp, NSAccessibilityAnnouncementRequestedNotification,
                    @{ NSAccessibilityAnnouncementKey: s, NSAccessibilityPriorityKey: @(NSAccessibilityPriorityMedium) });
            } else if (w && c->request > w->got) {
                w->got = c->request;
                w->answered = now();
                w->cost = w->answered - w->asked;
                if (c->kind == TREE) { w->menu = c->window_kind == 11; apply(w, c->data, c->size); }
                else { forget(w); [windows removeObjectForKey:@(c->id)]; }
                if (w->dirty && c->kind == TREE) refresh(w);
            }
        }
        Came *next = c->next;
        free(c->data);
        free(c);
        c = next;
    }
}
uint64_t mast_voice_told(uint64_t kind, uint64_t id, uint64_t b, uint64_t c, uint64_t d, uint64_t e) {
    // TREE: b: the description, c: its size, d: the request, e: the window's kind. GONE: d. CHANGED: b: the kind of the window.
    // SAY: b: the text, c: its units.
    pthread_mutex_lock(&came_lock);
    if (kind == CHANGED) for (Came *x = came; x; x = x->next) if (x->kind == CHANGED && x->id == id) { pthread_mutex_unlock(&came_lock); return 1; }
    Came *n = calloc(1, sizeof *n);
    n->kind = kind; n->id = id;
    n->request = kind == TREE || kind == GONE ? d : 0;
    n->window_kind = kind == TREE ? e : kind == CHANGED ? b : 0;
    n->size = kind == TREE ? c : kind == SAY ? 2 * c : 0;
    if (n->size) { n->data = malloc(n->size); memcpy(n->data, (const void *)b, n->size); }
    *came_end = n;
    came_end = &n->next;
    // Changes gather for a moment; the rest goes at once.
    int tell = kind == CHANGED ? !came_told : came_told != 2;
    if (tell) came_told = kind == CHANGED ? 1 : 2;
    pthread_cond_broadcast(&came_more);
    pthread_mutex_unlock(&came_lock);
    if (!tell) return 1;
    if (kind != CHANGED) mast_ui_on_main(^{ take(); });
    else dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 50 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ take(); });
    return 1;
}

// From records to elements.

static BOOL in_line(int role) { return role == R_LISTITEM || role == R_PAGETAB || role == R_MENUITEM || role == R_CHECKBUTTON; }
/// Whether an element is only there to hold others, or says nothing at all.
static BOOL says_nothing(VoiceElement *e, NSUInteger children) {
    if (e->r.state & S_NOTHING) return YES;
    BOOL named = [e->name length] || [e->value length];
    switch (e->r.role) {
    case R_SEPARATOR: case R_SCROLLBAR: case R_INDICATOR: case R_GRIP: case R_TITLEBAR: return YES;
    case 0: case R_WINDOW: case R_CLIENT: case R_DIALOG: case R_PROPERTYPAGE:
        if ([e->kind length] && (named || children)) return NO;
        return children || !named;
    case R_PANE: case R_GROUPING: case R_DOCUMENT: return !(e->r.state & S_EDITABLE) && !named;
    case R_GRAPHIC: return !named && !(e->r.actions & CAN(PRESS));
    case R_STATICTEXT: return !named;
    default: return NO;
    }
}
static BOOL holds_nothing(uint64_t role) { return role == R_SCROLLBAR || role == R_TITLEBAR; }
static NSString *slice(uint64_t place, const uint16_t *units, uint64_t count) {
    uint64_t at = place >> 32, n = place & 0xFFFFFFFF;
    if (!n || at + n > count) return nil;
    return [[NSString alloc] initWithCharacters:units + at length:n];
}
static BOOL differ(NSString *a, NSString *b) { return a != b && ![a ?: @"" isEqualToString:b ?: @""]; }
// AppKit may keep one for VoiceOver after this, and a row's text apart from its row.
static void drop(VoiceElement *e) { e->window = nil; e->up = nil; e->row_of = nil; if (e->text) drop(e->text); }
static VoiceElement *shown_up(VoiceElement *e) { while (e && e->ignored) e = e->up; return e; }

// The rows of an outline, as they come from the top, with those inside of rows after them.
static void rows_in(NSArray *children, NSMutableArray *rows, uint64_t level) {
    for (VoiceElement *e in children) {
        if (e->r.role != R_OUTLINEITEM) { if (e->ignored) rows_in(e->inside, rows, level); continue; }
        if (!e->r.level) e->r.level = level;
        [rows addObject:e];
        rows_in(e->inside, rows, e->r.level + 1);
    }
}
static void flatten(NSArray *children, NSMutableArray *out) {
    for (VoiceElement *e in children) {
        if (!e->ignored) [out addObject:e];
        else if (!holds_nothing(e->r.role)) flatten(e->inside, out);
    }
}
static NSArray *picked(VoiceElement *e) {
    NSMutableArray *a = [NSMutableArray array];
    for (VoiceElement *c in e->rows ?: e->inside) if ((c->r.state & S_SELECTED) || (c->r.role == R_RADIOBUTTON && (c->r.state & S_CHECKED))) [a addObject:c];
    return a;
}
static BOOL is_holder(uint64_t role) { return role == R_LIST || role == R_TABLE || role == R_OUTLINE || role == R_PAGETABLIST || role == R_MENUPOPUP || role == R_MENUBAR; }
/// The element that has the keyboard: in an outline it is the outline, whose selected rows say where in it.
static VoiceElement *focus_of(VoiceElement *e) {
    if (e && e->r.role == R_OUTLINEITEM) { VoiceElement *u = e; while (u && u->r.role != R_OUTLINE) u = u->up; if (u) return u; }
    while (e && e->ignored) e = e->up;
    return e;
}
static void apply(VoiceWindow *w, const uint8_t *data, size_t size) {
    uint64_t head[8];
    if (size < sizeof head) return;
    memcpy(head, data, sizeof head);
    uint64_t n = head[0], count = head[1];
    if (n > 100000 || 64 + n * sizeof(Record) + 2 * count > size) return;
    const uint16_t *units = (const uint16_t *)(data + 64 + n * sizeof(Record));
    BOOL first = !w->known, moved = NO;
    w->known = 1;
    w->x = (int64_t)head[2];
    w->y = (int64_t)head[3];
    w->generation++;
    NSMutableArray *all = [NSMutableArray arrayWithCapacity:n], *values = [NSMutableArray array], *selections = [NSMutableArray array], *titles = [NSMutableArray array], *opened = [NSMutableArray array];
    NSMutableArray *inside = [NSMutableArray arrayWithCapacity:n];
    // What each holder had selected.
    NSMutableDictionary *was_picked = [NSMutableDictionary dictionary];
    for (NSNumber *k in w->elements) { VoiceElement *e = [w->elements objectForKey:k]; if (!e->ignored && is_holder(e->r.role)) [was_picked setObject:picked(e) forKey:k]; }
    for (uint64_t i = 0; i < n; i++) {
        Record r;
        memcpy(&r, data + 64 + i * sizeof r, sizeof r);
        VoiceElement *e = nil;
        // Two with the same key are two elements all the same.
        for (;;) {
            e = [w->elements objectForKey:@(r.key)];
            if (!e || e->generation != w->generation) break;
            r.key = r.key * 0x9E3779B97F4A7C15ull | 1ull << 63;
        }
        NSString *name = slice(r.name, units, count), *value = slice(r.value, units, count), *help = slice(r.help, units, count), *kind = slice(r.kind, units, count);
        if (!e) {
            e = [[VoiceElement new] autorelease];
            [w->elements setObject:e forKey:@(r.key)];
            moved = YES;
        } else {
            uint64_t marks = S_CHECKED | S_MIXED;
            BOOL text = r.role == R_STATICTEXT || r.role == R_LISTITEM;
            BOOL other = differ(e->value, value) || (text && differ(e->name, name));
            if (other || e->r.at != r.at || ((e->r.state ^ r.state) & marks)) [values addObject:e];
            else if ((r.state & S_EDITABLE) && (e->r.selection != r.selection || e->r.selected != r.selected)) [selections addObject:e];
            if (!text && differ(e->name, name)) [titles addObject:e];
            if ((e->r.state ^ r.state) & (S_EXPANDED | S_COLLAPSED)) [opened addObject:e];
            if (e->r.parent != r.parent || e->r.role != r.role || e->r.x != r.x || e->r.y != r.y || e->r.w != r.w || e->r.h != r.h) moved = YES;
        }
        [e->name release]; [e->value release]; [e->help release]; [e->kind release];
        e->name = name; e->value = value; e->help = help; e->kind = kind;
        e->r = r;
        e->window = w;
        e->generation = w->generation;
        free(e->starts);
        e->starts = NULL;
        e->start_count = 0;
        uint64_t at = r.lines >> 32, lines = (r.lines & 0xFFFFFFFF) / 2;
        if (lines && at + 2 * lines <= count) { e->starts = malloc(4 * lines); memcpy(e->starts, units + at, 4 * lines); e->start_count = lines; }
        [all addObject:e];
        [inside addObject:[NSMutableArray array]];
    }
    NSMutableArray *top = [NSMutableArray array];
    for (uint64_t i = 0; i < n; i++) {
        VoiceElement *e = [all objectAtIndex:i];
        uint64_t p = e->r.parent;
        e->up = p && p <= n && p != i + 1 ? [all objectAtIndex:p - 1] : nil;
        [p && p <= n && p != i + 1 ? [inside objectAtIndex:p - 1] : top addObject:e];
    }
    // From the last to the first would do, were not a group box's windows before it as well as after. So whether an element says
    // something asks only for what it is and has.
    for (uint64_t i = 0; i < n; i++) { VoiceElement *e = [all objectAtIndex:i]; e->ignored = says_nothing(e, [[inside objectAtIndex:i] count]); }
    // A window that says nothing of what is in it is one element with its title.
    if (n) {
        VoiceElement *e = [all objectAtIndex:0];
        NSMutableArray *some = [NSMutableArray array];
        flatten([inside objectAtIndex:0], some);
        if (!e->r.parent && (e->r.role == R_WINDOW || e->r.role == R_CLIENT || e->r.role == R_DIALOG)) e->ignored = [some count] != 0;
    }
    for (uint64_t i = 0; i < n; i++) {
        VoiceElement *e = [all objectAtIndex:i];
        [e->inside release];
        e->inside = [[inside objectAtIndex:i] retain];
    }
    // Only then, as it goes through what is in others.
    NSMutableArray *flat = [NSMutableArray arrayWithCapacity:n];
    for (VoiceElement *e in all) {
        NSMutableArray *some = [NSMutableArray array], *rows = nil;
        if (e->r.role == R_OUTLINE) { rows = [NSMutableArray array]; rows_in(e->inside, rows, 1); }
        flatten(e->inside, some);
        [flat addObject:some];
        [e->rows release];
        e->rows = [rows retain];
    }
    NSMutableArray *shown = [NSMutableArray array];
    flatten(top, shown);
    for (uint64_t i = 0; i < n; i++) {
        VoiceElement *e = [all objectAtIndex:i];
        NSMutableArray *some = [flat objectAtIndex:i];
        if (e->rows) {
            // The rows are all the outline's own, whatever else is in it after them.
            NSMutableArray *with = [NSMutableArray arrayWithArray:e->rows];
            for (VoiceElement *c in some) if (c->r.role != R_OUTLINEITEM) [with addObject:c];
            some = with;
        } else if (e->r.role == R_OUTLINEITEM) {
            NSMutableArray *with = [NSMutableArray array];
            for (VoiceElement *c in some) if (c->r.role != R_OUTLINEITEM) [with addObject:c];
            if (![with count]) {
                if (!e->text) e->text = [VoiceElement new];
                VoiceElement *t = e->text;
                [t->name release];
                t->name = [e->name retain];
                t->r = e->r;
                t->r.role = R_STATICTEXT;
                t->window = w;
                t->row_of = e;
                t->up = e;
                [with addObject:t];
            }
            some = with;
        }
        if (![e->inside isEqualToArray:some]) { [e->inside release]; e->inside = [some retain]; }
    }
    for (VoiceElement *e in all) if (e->rows) for (VoiceElement *row in e->rows) row->up = e;
    [w->inside release];
    w->inside = [shown retain];
    NSMutableArray *gone = [NSMutableArray array];
    for (NSNumber *k in [w->elements allKeys]) {
        VoiceElement *e = [w->elements objectForKey:k];
        if (e->generation == w->generation) continue;
        [gone addObject:e];
        [w->elements removeObjectForKey:k];
    }
    if ([gone count]) moved = YES;
    VoiceElement *focus = head[4] && head[4] <= n ? focus_of([all objectAtIndex:head[4] - 1]) : nil, *old = w->focus;
    w->focus = [focus retain];
    // What to say of it.
    if (w->menu && !w->told && [w->inside count]) { w->told = 1; post([w->inside objectAtIndex:0], @"AXMenuOpened"); }
    if (!first) {
        for (VoiceElement *e in titles) if (!e->ignored) post(e, NSAccessibilityTitleChangedNotification);
        for (VoiceElement *e in values) if (!e->ignored) { post(e, NSAccessibilityValueChangedNotification); if (e->r.state & S_EDITABLE) post(e, NSAccessibilitySelectedTextChangedNotification); }
        for (VoiceElement *e in selections) if (!e->ignored) post(e, NSAccessibilitySelectedTextChangedNotification);
        for (VoiceElement *e in opened) if (!e->ignored && e->r.role == R_OUTLINEITEM) post(e, e->r.state & S_EXPANDED ? NSAccessibilityRowExpandedNotification : NSAccessibilityRowCollapsedNotification);
        for (VoiceElement *e in all) {
            NSArray *was = [was_picked objectForKey:@(e->r.key)];
            if (!was || e->ignored || !is_holder(e->r.role) || [was isEqualToArray:picked(e)]) continue;
            post(e, e->rows ? NSAccessibilitySelectedRowsChangedNotification : NSAccessibilitySelectedChildrenChangedNotification);
        }
        if (moved) {
            NSUInteger said = 0;
            for (VoiceElement *e in gone) if (!e->ignored && said++ < 100) NSAccessibilityPostNotification(e, NSAccessibilityUIElementDestroyedNotification);
            NSView *v = mast_ui_voice_view(w->id);
            if (v) post([v window], NSAccessibilityLayoutChangedNotification);
        }
    }
    if (focus && focus != old && (w->menu || mast_ui_voice_active(w->id)) && !(first && !w->menu)) post(focus, NSAccessibilityFocusedUIElementChangedNotification);
    [old release];
    for (VoiceElement *e in gone) drop(e);
}
static void forget(VoiceWindow *w) {
    if (w->menu && w->told && [w->inside count]) post([w->inside objectAtIndex:0], @"AXMenuClosed");
    for (NSNumber *k in w->elements) { VoiceElement *e = [w->elements objectForKey:k]; drop(e); }
    [w->elements removeAllObjects];
    [w->inside release];
    w->inside = nil;
    [w->focus release];
    w->focus = nil;
    w->known = 0;
}

@implementation VoiceWindow
- (void)dealloc { forget(self); [elements release]; [super dealloc]; }
@end

// Doing something.

static BOOL act(VoiceElement *e, uint64_t action, uint64_t a, uint64_t b, NSString *text) {
    if (e->row_of) e = e->row_of;
    if (!e->window) return NO;
    NSUInteger n = [text length];
    uint64_t *more = calloc(1, 24 + 2 * n);
    more[0] = a; more[1] = b; more[2] = n;
    if (n) [text getCharacters:(unichar *)(more + 3) range:NSMakeRange(0, n)];
    ask(e->window, ACT, e->r.key, action, more, 24 + 2 * n);
    free(more);
    return YES;
}
static uint64_t bits_of(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }

@implementation VoiceElement
- (void)dealloc {
    [name release]; [value release]; [help release]; [kind release]; [inside release]; [rows release]; [text release];
    free(starts);
    [super dealloc];
}
- (BOOL)isAccessibilityElement { return window != nil; }
- (BOOL)isText { return (r.role == R_TEXT || r.role == R_DOCUMENT || r.role == R_COMBOBOX) && (r.state & S_EDITABLE) != 0; }
- (NSAccessibilityRole)accessibilityRole {
    switch (r.role) {
    case R_MENUBAR: return NSAccessibilityMenuBarRole;
    case R_MENUPOPUP: return NSAccessibilityMenuRole;
    case R_MENUITEM: return NSAccessibilityMenuItemRole;
    case R_TOOLTIP: return NSAccessibilityHelpTagRole;
    case R_TOOLBAR: return NSAccessibilityToolbarRole;
    case R_TABLE: case R_LIST: return NSAccessibilityListRole;
    case R_LINK: return NSAccessibilityLinkRole;
    case R_LISTITEM: return [inside count] ? NSAccessibilityGroupRole : NSAccessibilityStaticTextRole;
    case R_OUTLINE: return NSAccessibilityOutlineRole;
    case R_OUTLINEITEM: return NSAccessibilityRowRole;
    case R_PAGETABLIST: return NSAccessibilityTabGroupRole;
    case R_PAGETAB: case R_RADIOBUTTON: return NSAccessibilityRadioButtonRole;
    case R_GRAPHIC: return NSAccessibilityImageRole;
    case R_COLUMNHEADER: case R_STATICTEXT: case R_CLOCK: return NSAccessibilityStaticTextRole;
    case R_TEXT: return (r.state & S_LINES) ? NSAccessibilityTextAreaRole : NSAccessibilityTextFieldRole;
    case R_HOTKEYFIELD: return NSAccessibilityTextFieldRole;
    case R_DOCUMENT: return (r.state & S_EDITABLE) ? NSAccessibilityTextAreaRole : NSAccessibilityGroupRole;
    case R_PUSHBUTTON: case R_SPLITBUTTON: return NSAccessibilityButtonRole;
    case R_BUTTONDROPDOWN: case R_BUTTONMENU: return NSAccessibilityMenuButtonRole;
    case R_CHECKBUTTON: return NSAccessibilityCheckBoxRole;
    case R_COMBOBOX: return (r.state & S_EDITABLE) ? NSAccessibilityComboBoxRole : NSAccessibilityPopUpButtonRole;
    case R_DROPLIST: return NSAccessibilityPopUpButtonRole;
    case R_PROGRESSBAR: return NSAccessibilityProgressIndicatorRole;
    case R_SLIDER: return NSAccessibilitySliderRole;
    case R_SPINBUTTON: return NSAccessibilityIncrementorRole;
    default: return NSAccessibilityGroupRole;
    }
}
- (NSAccessibilitySubrole)accessibilitySubrole {
    if (r.role == R_TEXT && (r.state & S_PROTECTED)) return NSAccessibilitySecureTextFieldSubrole;
    if (r.role == R_OUTLINEITEM) return NSAccessibilityOutlineRowSubrole;
    if (r.role == R_PAGETAB) return NSAccessibilityTabButtonSubrole;
    return nil;
}
- (NSString *)accessibilityRoleDescription {
    if ([kind length]) return kind;
    if (r.role == R_STATUSBAR) return @"status bar";
    return NSAccessibilityRoleDescription([self accessibilityRole], [self accessibilitySubrole]);
}
- (BOOL)says { return [[self accessibilityRole] isEqualToString:NSAccessibilityStaticTextRole]; }
/// An item or a cell with a value beside its name.
- (BOOL)twice { return r.role == R_LISTITEM && [value length] && [name length] && differ(name, value); }
- (NSString *)accessibilityLabel { return [self says] && ![self twice] ? nil : name; }
- (NSString *)accessibilityTitle { return nil; }
- (NSString *)accessibilityHelp { return [self isText] ? nil : help; }
- (NSString *)accessibilityPlaceholderValue { return [self isText] || r.role == R_TEXT ? help : nil; }
- (id)accessibilityValue {
    if ([self says]) return [value length] && (![name length] || [self twice]) ? value : name;
    if (r.role == R_CHECKBUTTON || r.role == R_RADIOBUTTON) return @((r.state & S_MIXED) ? 2 : (r.state & S_CHECKED) ? 1 : 0);
    if (r.role == R_PAGETAB) return @((r.state & S_SELECTED) ? 1 : 0);
    // What stands before a menu's item.
    if (r.role == R_MENUITEM) return (r.state & S_CHECKED) ? @"✓" : nil;
    if (r.role == R_PAGETABLIST) return [picked(self) firstObject];
    if (r.state & S_NUMBER) return @(r.at);
    if (r.role == R_TEXT || r.role == R_COMBOBOX || r.role == R_DOCUMENT) return value ?: @"";
    return value;
}
- (id)accessibilityMinValue { return (r.state & S_NUMBER) ? @(r.low) : nil; }
- (id)accessibilityMaxValue { return (r.state & S_NUMBER) ? @(r.high) : nil; }
- (NSAccessibilityOrientation)accessibilityOrientation {
    if (r.role == R_LIST || r.role == R_OUTLINE) return NSAccessibilityOrientationVertical;
    return r.role != R_SLIDER ? NSAccessibilityOrientationUnknown : (r.state & S_UPRIGHT) ? NSAccessibilityOrientationVertical : NSAccessibilityOrientationHorizontal;
}
- (BOOL)isAccessibilityEnabled { return !(r.state & S_UNAVAILABLE); }
- (BOOL)isAccessibilityFocused { return window && window->focus == self; }
- (BOOL)isAccessibilitySelected { return (r.state & S_SELECTED) != 0; }
- (BOOL)isAccessibilityExpanded { return (r.state & S_EXPANDED) != 0; }
- (NSInteger)accessibilityIndex { return r.index ? (NSInteger)r.index - 1 : 0; }
- (NSRect)accessibilityFrame {
    if (!window) return NSZeroRect;
    return mast_ui_voice_place(window->id, NSMakeRect(r.x - window->x, r.y - window->y, r.w, r.h));
}
- (id)accessibilityParent {
    if (!window) return nil;
    VoiceElement *p = shown_up(up);
    return p ? (id)p : (id)NSAccessibilityUnignoredAncestor(mast_ui_voice_view(window->id));
}
- (id)accessibilityWindow { return window ? [mast_ui_voice_view(window->id) window] : nil; }
- (id)accessibilityTopLevelUIElement { return [self accessibilityWindow]; }
- (NSArray *)accessibilityChildren { return inside ?: @[]; }
- (NSArray *)accessibilitySelectedChildren { return picked(self); }
- (NSArray *)accessibilityVisibleChildren {
    NSMutableArray *a = [NSMutableArray array];
    for (VoiceElement *e in inside) if (!(e->r.state & S_OFFSCREEN)) [a addObject:e];
    return a;
}
- (NSArray *)accessibilityTabs {
    NSMutableArray *a = [NSMutableArray array];
    for (VoiceElement *e in inside) if (e->r.role == R_PAGETAB) [a addObject:e];
    return a;
}
// An outline and its rows.
- (NSArray *)accessibilityRows { return rows; }
- (NSInteger)accessibilityRowCount { return (NSInteger)[rows count]; }
- (NSArray *)accessibilitySelectedRows { return picked(self); }
- (NSArray *)accessibilityVisibleRows { return [self accessibilityVisibleChildren]; }
- (NSInteger)accessibilityDisclosureLevel { return r.level ? (NSInteger)r.level - 1 : 0; }
- (BOOL)isAccessibilityDisclosed { return (r.state & S_EXPANDED) != 0; }
- (void)setAccessibilityDisclosed:(BOOL)on { act(self, on ? EXPAND : COLLAPSE, 0, 0, nil); }
- (NSArray *)accessibilityDisclosedRows {
    NSMutableArray *a = [NSMutableArray array];
    NSArray *all = up ? up->rows : nil;
    NSUInteger i = [all indexOfObjectIdenticalTo:self];
    if (all && i != NSNotFound) for (i++; i < [all count]; i++) {
        VoiceElement *e = [all objectAtIndex:i];
        if (e->r.level <= r.level) break;
        if (e->r.level == r.level + 1) [a addObject:e];
    }
    return a;
}
- (id)accessibilityDisclosedByRow {
    NSArray *all = up ? up->rows : nil;
    NSUInteger i = [all indexOfObjectIdenticalTo:self];
    if (all && i != NSNotFound) while (i-- > 0) { VoiceElement *e = [all objectAtIndex:i]; if (e->r.level < r.level) return e; }
    return nil;
}
// A text.
- (NSRange)selection {
    NSUInteger n = [value length], a = MIN(r.selection, n);
    return NSMakeRange(a, MIN(r.selected, n - a));
}
- (NSRange)inside:(NSRange)range { NSUInteger n = [value length], a = MIN(range.location, n); return NSMakeRange(a, MIN(range.length, n - a)); }
- (NSInteger)accessibilityNumberOfCharacters { return (NSInteger)[value length]; }
- (NSString *)accessibilitySelectedText { return [value substringWithRange:[self selection]] ?: @""; }
- (NSRange)accessibilitySelectedTextRange { return [self selection]; }
- (NSArray *)accessibilitySelectedTextRanges { return @[ [NSValue valueWithRange:[self selection]] ]; }
- (NSRange)accessibilityVisibleCharacterRange { return NSMakeRange(0, [value length]); }
- (void)setAccessibilitySelectedTextRange:(NSRange)range { range = [self inside:range]; act(self, SELECT_RANGE, range.location, range.length, nil); }
- (void)setAccessibilitySelectedText:(NSString *)with { act(self, REPLACE, 0, 0, with); }
- (NSString *)accessibilityStringForRange:(NSRange)range { return [value substringWithRange:[self inside:range]] ?: @""; }
- (NSAttributedString *)accessibilityAttributedStringForRange:(NSRange)range { return [[[NSAttributedString alloc] initWithString:[self accessibilityStringForRange:range]] autorelease]; }
/// Where the lines start: as the control has them, or else at the ends of lines in the text.
- (void)lines {
    if (starts) return;
    NSUInteger n = [value length], count = 1, at = 0;
    for (NSUInteger i = 0; i < n; i++) { unichar c = [value characterAtIndex:i]; if (c == '\n' || (c == '\r' && !(i + 1 < n && [value characterAtIndex:i + 1] == '\n'))) count++; }
    starts = malloc(4 * count);
    starts[at++] = 0;
    for (NSUInteger i = 0; i < n; i++) { unichar c = [value characterAtIndex:i]; if (c == '\n' || (c == '\r' && !(i + 1 < n && [value characterAtIndex:i + 1] == '\n'))) starts[at++] = (uint32_t)i + 1; }
    start_count = count;
}
- (NSInteger)accessibilityLineForIndex:(NSInteger)index {
    [self lines];
    NSUInteger k = 0;
    while (k + 1 < start_count && (NSInteger)starts[k + 1] <= index) k++;
    return (NSInteger)k;
}
- (NSRange)accessibilityRangeForLine:(NSInteger)line {
    [self lines];
    if (line < 0 || (NSUInteger)line >= start_count) return NSMakeRange(0, 0);
    NSUInteger a = starts[line], b = (NSUInteger)line + 1 < start_count ? starts[line + 1] : [value length];
    return [self inside:NSMakeRange(a, b > a ? b - a : 0)];
}
- (NSInteger)accessibilityInsertionPointLineNumber { return [self accessibilityLineForIndex:(NSInteger)[self selection].location]; }
- (NSRange)accessibilityRangeForIndex:(NSInteger)index { return [self inside:NSMakeRange((NSUInteger)MAX(index, 0), 1)]; }
- (NSRange)accessibilityStyleRangeForIndex:(NSInteger)index { return NSMakeRange(0, [value length]); }
/// The lines that a range is on, as wide as the element.
- (NSRect)accessibilityFrameForRange:(NSRange)range {
    int64_t height = (int64_t)(r.line_place >> 32), top = (int32_t)r.line_place;
    if (!window || height <= 0) return [self accessibilityFrame];
    int64_t a = [self accessibilityLineForIndex:(NSInteger)range.location], b = [self accessibilityLineForIndex:(NSInteger)(range.length ? NSMaxRange(range) - 1 : range.location)];
    NSRect all = NSMakeRect(r.x - window->x, r.y - window->y, r.w, r.h);
    NSRect lines = NSIntersectionRect(all, NSMakeRect(all.origin.x, all.origin.y + top + a * height, all.size.width, (b - a + 1) * height));
    return NSIsEmptyRect(lines) ? [self accessibilityFrame] : mast_ui_voice_place(window->id, lines);
}
// What can be done.
- (void)setAccessibilityFocused:(BOOL)on { if (on) act(self, FOCUS, 0, 0, nil); }
- (void)setAccessibilityValue:(id)to {
    if ((r.actions & CAN(SET_NUMBER)) && [to respondsToSelector:@selector(doubleValue)]) act(self, SET_NUMBER, bits_of([to doubleValue]), 0, nil);
    else if ((r.actions & CAN(SET_VALUE)) && [to isKindOfClass:[NSString class]]) act(self, SET_VALUE, 0, 0, to);
}
- (void)setAccessibilitySelected:(BOOL)on { if (on) act(self, PICK, 0, 0, nil); }
- (void)setAccessibilitySelectedChildren:(NSArray *)some { id e = [some firstObject]; if ([e isKindOfClass:[VoiceElement class]]) act(e, PICK, 0, 0, nil); }
- (void)setAccessibilitySelectedRows:(NSArray *)some { [self setAccessibilitySelectedChildren:some]; }
- (void)setAccessibilityExpanded:(BOOL)on { act(self, on ? EXPAND : COLLAPSE, 0, 0, nil); }
- (BOOL)accessibilityPerformPress {
    VoiceElement *e = row_of ?: self;
    return [e isAccessibilityEnabled] && act(e, (e->r.actions & CAN(PRESS)) ? PRESS : (e->r.actions & CAN(PICK)) ? PICK : FOCUS, 0, 0, nil);
}
- (BOOL)accessibilityPerformPick { return [self accessibilityPerformPress]; }
- (BOOL)accessibilityPerformIncrement { return act(self, INCREMENT, 0, 0, nil); }
- (BOOL)accessibilityPerformDecrement { return act(self, DECREMENT, 0, 0, nil); }
- (BOOL)accessibilityPerformShowMenu { return act(self, (r.role == R_COMBOBOX && (r.actions & CAN(EXPAND))) ? EXPAND : SHOW_MENU, 0, 0, nil); }
- (BOOL)isAccessibilitySelectorAllowed:(SEL)s {
    #define IS(x) (s == @selector(x))
    VoiceElement *e = row_of ?: self;
    uint64_t can = e->r.actions;
    if (IS(accessibilityPerformPress)) return (can & (CAN(PRESS) | CAN(PICK))) != 0;
    if (IS(accessibilityPerformPick)) return r.role == R_MENUITEM && (can & CAN(PICK));
    if (IS(accessibilityPerformIncrement)) return (can & CAN(INCREMENT)) != 0;
    if (IS(accessibilityPerformDecrement)) return (can & CAN(DECREMENT)) != 0;
    // The program's own menu for it, which only a window can be asked for.
    if (IS(accessibilityPerformShowMenu)) return !row_of && (!(r.key >> 63) || (r.role == R_COMBOBOX && (can & CAN(EXPAND)))) && [self isAccessibilityEnabled];
    if (IS(accessibilityPerformConfirm) || IS(accessibilityPerformCancel) || IS(accessibilityPerformRaise) || IS(accessibilityPerformDelete) || IS(accessibilityPerformShowAlternateUI) || IS(accessibilityPerformShowDefaultUI)) return NO;
    if (IS(setAccessibilityFocused:)) return (can & CAN(FOCUS)) != 0;
    if (IS(setAccessibilityValue:)) return (can & (CAN(SET_VALUE) | CAN(SET_NUMBER))) != 0;
    if (IS(setAccessibilitySelected:)) return (can & CAN(PICK)) != 0;
    if (IS(accessibilityMinValue) || IS(accessibilityMaxValue)) return (r.state & S_NUMBER) != 0;
    if (IS(accessibilityPlaceholderValue)) return [self isText] || r.role == R_TEXT;
    if (IS(isAccessibilitySelected)) return in_line((int)r.role) || r.role == R_OUTLINEITEM;
    if (IS(isAccessibilityExpanded)) return (r.state & (S_EXPANDED | S_COLLAPSED)) && r.role != R_OUTLINEITEM && !row_of;
    if (IS(setAccessibilityExpanded:)) return (can & (CAN(EXPAND) | CAN(COLLAPSE))) && r.role != R_OUTLINEITEM;
    if (IS(accessibilitySelectedChildren) || IS(setAccessibilitySelectedChildren:) || IS(accessibilityVisibleChildren)) return is_holder(r.role) && r.role != R_OUTLINE;
    if (IS(accessibilityTabs)) return r.role == R_PAGETABLIST;
    if (IS(accessibilityRows) || IS(accessibilityRowCount) || IS(accessibilitySelectedRows) || IS(setAccessibilitySelectedRows:) || IS(accessibilityVisibleRows)) return r.role == R_OUTLINE;
    if (IS(accessibilityDisclosureLevel) || IS(isAccessibilityDisclosed) || IS(accessibilityDisclosedRows) || IS(accessibilityDisclosedByRow)) return r.role == R_OUTLINEITEM;
    if (IS(setAccessibilityDisclosed:)) return r.role == R_OUTLINEITEM && (can & (CAN(EXPAND) | CAN(COLLAPSE)));
    if (IS(accessibilityIndex)) return r.role == R_OUTLINEITEM;
    if (IS(accessibilityOrientation)) return r.role == R_SLIDER || r.role == R_LIST || r.role == R_OUTLINE;
    if (IS(accessibilityNumberOfCharacters) || IS(accessibilitySelectedText) || IS(accessibilitySelectedTextRange) || IS(accessibilitySelectedTextRanges) || IS(accessibilityVisibleCharacterRange)
        || IS(accessibilityStringForRange:) || IS(accessibilityAttributedStringForRange:) || IS(accessibilityLineForIndex:) || IS(accessibilityRangeForLine:) || IS(accessibilityInsertionPointLineNumber)
        || IS(accessibilityRangeForIndex:) || IS(accessibilityStyleRangeForIndex:) || IS(accessibilityFrameForRange:)) return [self isText];
    if (IS(setAccessibilitySelectedTextRange:)) return (can & CAN(SELECT_RANGE)) != 0;
    if (IS(setAccessibilitySelectedText:)) return (can & CAN(REPLACE)) != 0;
    #undef IS
    return [super isAccessibilitySelectorAllowed:s];
}
@end

// What the views ask.

NSArray *mast_voice_children(uint64_t id) { VoiceWindow *w = question(id); return w && w->inside ? w->inside : @[]; }
id mast_voice_focused(uint64_t id) {
    VoiceWindow *w = question(id);
    // An open menu has the keyboard, whichever window it belongs to.
    for (VoiceWindow *m in [windows allValues]) if (m->menu && m->known && m->focus && mast_ui_voice_view(m->id)) return m->focus;
    return w ? w->focus : nil;
}
static VoiceElement *deepest(NSArray *among, NSPoint at) {
    VoiceElement *best = nil;
    double least = 0;
    for (VoiceElement *e in among) {
        NSRect f = [e accessibilityFrame];
        VoiceElement *in = NSPointInRect(at, f) || !e->rows ? deepest(e->inside, at) : nil;
        VoiceElement *hit = in ?: NSPointInRect(at, f) ? e : nil;
        if (!hit) continue;
        if (!in && (e->r.state & S_OFFSCREEN)) continue;
        NSRect g = [hit accessibilityFrame];
        double size = g.size.width * g.size.height;
        if (!best || size < least) { best = hit; least = size; }
    }
    return best;
}
id mast_voice_hit(uint64_t id, NSPoint at) { VoiceWindow *w = question(id); return w ? deepest(w->inside, at) : nil; }

// For tests: what AppKit would tell of the script's window, from the window down.

static void write_element(FILE *f, id e, int depth, NSRect whole) {
    NSMutableString *line = [NSMutableString string];
    for (int i = 0; i < depth; i++) [line appendString:@"  "];
    [line appendString:[e accessibilityRole] ?: @"?"];
    if ([e accessibilitySubrole]) [line appendFormat:@"/%@", [e accessibilitySubrole]];
    BOOL ours = [e isKindOfClass:[VoiceElement class]];
    NSString *label = [e accessibilityLabel];
    if ([label length]) [line appendFormat:@" \"%@\"", one_line(label)];
    id value = [e accessibilityValue];
    if ([value isKindOfClass:[VoiceElement class]]) value = [value accessibilityLabel];
    if (value) [line appendFormat:@" = %@", text_of(value)];
    if (ours) {
        #define ALLOWED(x) [e isAccessibilitySelectorAllowed:@selector(x)]
        if (ALLOWED(accessibilityMinValue)) [line appendFormat:@" of %@ to %@", [e accessibilityMinValue], [e accessibilityMaxValue]];
        if (ALLOWED(accessibilitySelectedTextRange)) { NSRange s = [e accessibilitySelectedTextRange]; [line appendFormat:@" selected %lu+%lu line %ld", (unsigned long)s.location, (unsigned long)s.length, (long)[e accessibilityInsertionPointLineNumber]]; }
        if (ALLOWED(accessibilityPlaceholderValue) && [[e accessibilityPlaceholderValue] length]) [line appendFormat:@" placeholder \"%@\"", one_line([e accessibilityPlaceholderValue])];
        if ([[e accessibilityHelp] length]) [line appendFormat:@" help \"%@\"", one_line([e accessibilityHelp])];
        if (![e isAccessibilityEnabled]) [line appendString:@" disabled"];
        if ([e isAccessibilityFocused]) [line appendString:@" focused"];
        if ([e isAccessibilitySelected]) [line appendString:@" selected"];
        if (ALLOWED(isAccessibilityExpanded)) [line appendString:[e isAccessibilityExpanded] ? @" open" : @" closed"];
        if (ALLOWED(accessibilityDisclosureLevel)) [line appendFormat:@" level %ld%s", (long)[e accessibilityDisclosureLevel], [e isAccessibilityDisclosed] ? " open" : ""];
        [line appendString:@" ("];
        NSString *between = @"";
        SEL actions[] = { @selector(accessibilityPerformPress), @selector(accessibilityPerformIncrement), @selector(setAccessibilityFocused:), @selector(setAccessibilityValue:) };
        NSString *names[] = { @"press", @"increment", @"focus", @"set" };
        for (int i = 0; i < 4; i++) if ([e isAccessibilitySelectorAllowed:actions[i]]) { [line appendFormat:@"%@%@", between, names[i]]; between = @" "; }
        [line appendString:@")"];
    }
    NSRect r = [e accessibilityFrame];
    [line appendFormat:@" @%.0f,%.0f %.0fx%.0f", r.origin.x - whole.origin.x, NSMaxY(whole) - NSMaxY(r), r.size.width, r.size.height];
    fprintf(f, "%s\n", [line UTF8String]);
    if (depth < 60) for (id c in [e accessibilityChildren]) {
        // Up again is where it came from.
        id p = [c accessibilityParent];
        if (ours && p != e) fprintf(f, "! the one below has another parent, %s\n", [[p description] UTF8String]);
        write_element(f, c, depth + 1, whole);
    }
}
static id find(NSArray *among, NSString *role, NSString *name) {
    for (id e in among) {
        if (![e isKindOfClass:[VoiceElement class]]) continue;
        NSString *said = [e accessibilityLabel] ?: ([(VoiceElement *)e says] ? [e accessibilityValue] : nil);
        if ([[e accessibilityRole] isEqualToString:role] && [said ?: @"" isEqualToString:name]) return e;
        id in = find([e accessibilityChildren], role, name);
        if (in) return in;
    }
    return nil;
}
static void on_main_now(void (^work)(void)) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    mast_ui_on_main(^{ @autoreleasepool { work(); } dispatch_semaphore_signal(done); });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
}
/// The elements of the window, as AppKit has them: those of its children that are the view or in it.
static NSArray *in_window(NSView *v) {
    NSMutableArray *a = [NSMutableArray array];
    for (id e in [[v window] accessibilityChildren]) if (e == v || [e isKindOfClass:[VoiceElement class]]) [a addObject:e];
    return a;
}
/// The open menus' elements.
static NSArray *in_menus(void) {
    NSMutableArray *a = [NSMutableArray array];
    for (NSNumber *k in [[windows allKeys] sortedArrayUsingSelector:@selector(compare:)]) { VoiceWindow *w = [windows objectForKey:k]; if (w->menu && w->known && mast_ui_voice_view(w->id)) [a addObjectsFromArray:w->inside]; }
    return a;
}
int mast_voice_write(uint64_t which, const char *path) {
    __block double longest = 0;
    __block int ok = 0;
    // Asked once, then until what changed is there, as VoiceOver would hear of it. By the clock: each sleep may be far longer than asked for.
    for (double end = now() + 1.5; now() < end;) {
        __block BOOL settled = NO;
        on_main_now(^{
            NSView *v = mast_ui_voice_view(which);
            double from = now();
            if (v) in_window(v);
            longest = fmax(longest, now() - from);
            VoiceWindow *w = [windows objectForKey:@(which)];
            settled = !v || (w && w->known && !w->dirty && !in_flight(w));
            for (VoiceWindow *m in [windows allValues]) if (m->menu && mast_ui_voice_view(m->id) && (!m->known || m->dirty || in_flight(m))) settled = NO;
        });
        if (settled) break;
        usleep(50000);
    }
    on_main_now(^{
        NSView *v = mast_ui_voice_view(which);
        FILE *f = fopen(path, "w");
        if (!f) return;
        ok = 1;
        if (!v) fprintf(f, "no window\n");
        else {
            fprintf(f, "window \"%s\"\n", [[[v window] accessibilityTitle] UTF8String]);
            NSRect whole = [[v window] convertRectToScreen:[v convertRect:[v bounds] toView:nil]];
            for (id e in in_window(v)) write_element(f, e, 1, whole);
            for (id e in in_menus()) write_element(f, e, 0, whole);
            id focus = [[v window] accessibilityFocusedUIElement];
            if ([focus isKindOfClass:[VoiceElement class]]) fprintf(f, "focus %s \"%s\"\n", [[focus accessibilityRole] UTF8String], [text_of([focus accessibilityLabel] ?: [focus accessibilityValue]) UTF8String]);
            if (longest > 0.5) fprintf(f, "! AppKit waited %.0f ms\n", 1000 * longest);
        }
        fclose(f);
    });
    return ok;
}
/// ACTION|ROLE|NAME|WITH: press, focus, pick, more, less, open, close, menu, set (a text or a number), select (START LENGTH), insert,
/// or at, which says on stdout what is where the element's middle is.
int mast_voice_do(uint64_t which, char *what) {
    char *parts[4] = { what, "", "", "" }, **part = parts;
    for (int i = 1; i < 4; i++) { char *p = strchr(part[i - 1], '|'); if (!p) break; *p = 0; part[i] = p + 1; }
    char *with = part[3];
    __block int ok = 0;
    for (int tries = 0; tries < 60 && !ok; tries++) {
        on_main_now(^{
            NSView *v = mast_ui_voice_view(which);
            VoiceElement *e = v ? find([in_menus() arrayByAddingObjectsFromArray:in_window(v)], [NSString stringWithUTF8String:part[1]], [NSString stringWithUTF8String:part[2]]) : nil;
            if (!e) return;
            NSString *text = [[NSString stringWithUTF8String:with] stringByReplacingOccurrencesOfString:@"\\n" withString:@"\r\n"];
            unsigned long a = 0, n = 0;
            #define TO(word, how, work) if (!strcmp(part[0], word)) { if (![e isAccessibilitySelectorAllowed:@selector(how)]) { fprintf(stderr, "mast: %s isn't allowed\n", word); return; } work; ok = 1; }
            TO("press", accessibilityPerformPress, [e accessibilityPerformPress]);
            TO("more", accessibilityPerformIncrement, [e accessibilityPerformIncrement]);
            TO("less", accessibilityPerformDecrement, [e accessibilityPerformDecrement]);
            TO("menu", accessibilityPerformShowMenu, [e accessibilityPerformShowMenu]);
            TO("focus", setAccessibilityFocused:, [e setAccessibilityFocused:YES]);
            TO("pick", setAccessibilitySelected:, [e setAccessibilitySelected:YES]);
            TO("open", setAccessibilityDisclosed:, [e setAccessibilityDisclosed:YES]);
            TO("close", setAccessibilityDisclosed:, [e setAccessibilityDisclosed:NO]);
            TO("expand", setAccessibilityExpanded:, [e setAccessibilityExpanded:YES]);
            TO("set", setAccessibilityValue:, [e setAccessibilityValue:(e->r.actions & CAN(SET_NUMBER)) ? (id)@([text doubleValue]) : (id)text]);
            TO("insert", setAccessibilitySelectedText:, [e setAccessibilitySelectedText:text]);
            if (!strcmp(part[0], "select") && sscanf(with, "%lu %lu", &a, &n) == 2) { [e setAccessibilitySelectedTextRange:NSMakeRange(a, n)]; ok = 1; }
            if (!strcmp(part[0], "at")) {
                NSRect f = [e accessibilityFrame];
                id hit = [v accessibilityHitTest:NSMakePoint(NSMidX(f), NSMidY(f))];
                printf("at %s \"%s\"\n", [[hit accessibilityRole] UTF8String], [text_of([hit accessibilityLabel] ?: [hit accessibilityValue]) UTF8String]);
                fflush(stdout);
                ok = 1;
            }
            #undef TO
        });
        if (!ok) usleep(50000);
    }
    return ok;
}
