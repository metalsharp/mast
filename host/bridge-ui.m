// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/bridge-ui.m: windows, layers and displays for bridges, see include/mbi.h. A window that a bridge draws in has
// a CAMetalLayer above what the program draws with GDI, in the view of its top-level window, see host/ui.m.
//
// Built without ARC.

#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include "host/bridge.h"
#include "host/compose.h"
#include "host/remote.h"
#include "host/web.h"
#include "include/mbi.h"

// host/bridge.c: the runtime's lock is taken for it.
extern uint64_t mast_bridge_asks(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
// The runtime's own, for a caller that holds the lock.
extern uint64_t mast_bridge_ask(uint64_t thread, uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
// host/ui.m, on the main thread.
extern NSWindow *mast_ui_window_of(uint64_t slot);
extern NSView *mast_ui_view_of(uint64_t slot);
extern void mast_ui_fit(uint64_t slot, double *scale, double *x, double *y);
extern int mast_ui_is_full(uint64_t slot);
extern int mast_ui_stays(uint64_t slot);
extern void mast_ui_work(void (^work)(void));
extern void mast_ui_serve(void);
extern int mast_script_watches;             // host/frame.m: a script takes pictures, also of what nobody can see now

typedef struct Listener { mbi_window_callback callback; void *context; struct Listener *next; } Listener;
typedef struct Layer {
    uint64_t hwnd;
    CAMetalLayer *layer;            // NULL while only events are wanted
    NSView *view;                   // a page of host/web.m's above it, or NULL
    int64_t last[WINDOW_NUMBERS];
    uint64_t placed;                // the slot that it was put into
    BOOL gone;
    Listener *listeners;
    NSView *composed[2];            // what DirectComposition shows in it, below and above its children, see `compose`
    void *told[2];                  // and the list that this was made from
    size_t told_size[2];
    uint64_t shown_in;              // of a composition surface: the window that it is in, or 0
    struct Layer *next;
} Layer;
static Layer *layers;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static dispatch_queue_t events;     // where the bridges' callbacks run, one at a time
static char on_events;              // a key that this queue alone has

// A composition surface has a number that no window has: theirs are even.
#define SURFACE 0xDC000001u
static BOOL is_surface(uint64_t h) { return ((uint32_t)h & 0xFF000001u) == SURFACE; }
static Layer *layer_of(uint64_t hwnd) { for (Layer *l = layers; l; l = l->next) if (l->hwnd == (uint32_t)hwnd && !l->gone) return l; return NULL; }

// In the order of host/ui.m's own work, which makes the windows.
static void on_main(void (^work)(void)) {
    if ([NSThread isMainThread]) { work(); return; }
    mast_ui_work(work);
}
static void on_main_and_wait(void (^work)(void)) {
    if ([NSThread isMainThread]) { work(); return; }
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    on_main(^{ work(); dispatch_semaphore_signal(done); });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    dispatch_release(done);
}

// The view that a layer is in, above the window's own: AppKit shows a layer that a view has as its own, and not
// always one that was put into the layer of a view of its making. The mouse goes through it to the window's view.
@interface MastLayerView : NSView @end
// Which view shows a layer is kept with the layer. The layer's delegate doesn't say it: AppKit leaves that of a layer that a
// view was given empty.
static char shown_by;
// Above those, the layers of a tree of DirectComposition's visuals.
@interface MastComposedView : NSView @end
@implementation MastComposedView
- (NSView *)hitTest:(NSPoint)at { return nil; }
- (BOOL)acceptsFirstResponder { return NO; }
@end
static NSView *first_composed(NSView *in) { for (NSView *v in [in subviews]) if ([v isKindOfClass:[MastComposedView class]]) return v; return nil; }
static void add_below_composed(NSView *to, NSView *host) { NSView *above = first_composed(to); if (above) [to addSubview:host positioned:NSWindowBelow relativeTo:above]; else [to addSubview:host]; }
static MastLayerView *host_of(CAMetalLayer *layer) { return layer ? objc_getAssociatedObject(layer, &shown_by) : nil; }
static void set_host(CAMetalLayer *layer, MastLayerView *host) { objc_setAssociatedObject(layer, &shown_by, host, OBJC_ASSOCIATION_ASSIGN); }
@implementation MastLayerView
- (void)dealloc { CAMetalLayer *l = (CAMetalLayer *)[self layer]; if (host_of(l) == self) set_host(l, nil); [super dealloc]; }
- (NSView *)hitTest:(NSPoint)at { return nil; }
- (BOOL)acceptsFirstResponder { return NO; }
- (BOOL)isOpaque { return [[self layer] isOpaque]; }
@end

// Gives a view the place of a client area in its top-level window's view.
static void fit(NSView *host, NSView *view, uint64_t slot, int64_t x, int64_t y, int64_t w, int64_t h, BOOL visible) {
    NSSize all = [view bounds].size;
    double k, fx, fy;
    mast_ui_fit(slot, &k, &fx, &fy);
    [host setFrame:NSMakeRect(fx + x * k, [view isFlipped] ? fy + y * k : all.height - fy - (y + h) * k, w * k, h * k)];
    // One that fills the window follows it while the person sizes it, before the program hears of that.
    BOOL whole = !mast_ui_is_full(slot) && x == 0 && y == 0 && w == (int64_t)all.width && h == (int64_t)all.height;
    [host setAutoresizingMask:whole ? NSViewWidthSizable | NSViewHeightSizable : NSViewNotSizable];
    [host setHidden:!visible];
}
// Puts a layer where its window's client area is. On the main thread.
static void put(CAMetalLayer *layer, uint64_t slot, int64_t x, int64_t y, int64_t w, int64_t h, BOOL visible) {
    NSView *view = mast_ui_view_of(slot);
    if (!view) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    MastLayerView *host = host_of(layer);
    BOOL there = host && ![host isHidden];
    if (!host) {
        host = [[MastLayerView alloc] initWithFrame:NSZeroRect];
        // The layer first: the view is then the layer's host, and AppKit leaves what is in it alone.
        [host setLayer:layer];
        [host setWantsLayer:YES];
        set_host(layer, host);
        add_below_composed(view, host);
        [host release];
    } else if ([host superview] != view) { [host retain]; [host removeFromSuperview]; add_below_composed(view, host); [host release]; }
    // What is seen in one that stays is as it was, in size too: with the screen the program gave back a mode that may have been larger than its window.
    if (!there || !mast_ui_stays(slot)) {
        fit(host, view, slot, x, y, w, h, visible);
        [(MastLayer *)layer setCovers:[host convertRectToBacking:[host bounds]].size];
    }
    [CATransaction commit];
}
// The same for a page, which has the mouse and the keyboard while it is there. The keyboard goes back to the window's view after it.
static void take_view(NSView *page) {
    NSWindow *window = [page window];
    id first = [window firstResponder];
    NSView *above = [page superview];
    BOOL had = [first isKindOfClass:[NSView class]] && [first isDescendantOf:page];
    [page removeFromSuperview];
    if (had) [window makeFirstResponder:above];
}
static void place_view(NSView *page, const int64_t *n) {
    NSView *view = n[WINDOW_FOREIGN] ? nil : mast_ui_view_of(n[WINDOW_SLOT]);
    if (!view) { if ([page superview]) take_view(page); return; }
    if ([page superview] != view) { if ([page superview]) take_view(page); [view addSubview:page]; }
    if (!n[WINDOW_VISIBLE]) {
        id first = [[page window] firstResponder];
        if ([first isKindOfClass:[NSView class]] && [first isDescendantOf:page]) [[page window] makeFirstResponder:view];
    }
    // The view is what can be seen, and the page in it is where its own window is: what is outside of a window that it is in stays the program's.
    const int64_t *cut = n + WINDOW_CUT_X;
    BOOL some = cut[2] > 0 && cut[3] > 0;
    fit(page, view, n[WINDOW_SLOT], cut[0], cut[1], cut[2], cut[3], n[WINDOW_VISIBLE] && some);
    double k, fx, fy;
    mast_ui_fit(n[WINDOW_SLOT], &k, &fx, &fy);
    NSView *in = [[page subviews] firstObject];
    double w = n[WINDOW_WIDTH] * k, h = n[WINDOW_HEIGHT] * k, below = (n[WINDOW_Y] - cut[1]) * k;
    if (some) [in setFrame:NSMakeRect((n[WINDOW_X] - cut[0]) * k, [page frame].size.height - below - h, w, h)];
    const char *log = getenv("MAST_WEB_LOG");
    FILE *f = log ? fopen(log, "a") : NULL;
    if (!f) return;
    NSRect r = [page convertRect:[page bounds] toView:view], i = [in convertRect:[in bounds] toView:view];
    double all = [view bounds].size.height;
    if (some) fprintf(f, "page %g %g %g %g seen %g %g %g %g\n", i.origin.x, [view isFlipped] ? i.origin.y : all - NSMaxY(i), i.size.width, i.size.height,
        r.origin.x, [view isFlipped] ? r.origin.y : all - NSMaxY(r), r.size.width, r.size.height);
    else fprintf(f, "page not seen\n");
    fclose(f);
}

// Gives the layers of a tree the place of their window's client area, whose pixels they count in.
static void place_composed(NSView *host, const int64_t *n) {
    NSView *view = n[WINDOW_FOREIGN] ? nil : mast_ui_view_of(n[WINDOW_SLOT]);
    if (!view) { [host removeFromSuperview]; return; }
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    if ([host superview] != view) { [host retain]; [host removeFromSuperview]; [view addSubview:host]; [host release]; }
    fit(host, view, n[WINDOW_SLOT], n[WINDOW_X], n[WINDOW_Y], n[WINDOW_WIDTH], n[WINDOW_HEIGHT], n[WINDOW_VISIBLE] != 0);
    [host setAutoresizingMask:NSViewNotSizable];
    double k, x, y;
    mast_ui_fit(n[WINDOW_SLOT], &k, &x, &y);
    CALayer *all = [[[host layer] sublayers] firstObject];
    [all setAffineTransform:CGAffineTransformIdentity];
    [all setBounds:CGRectMake(0, 0, n[WINDOW_WIDTH], n[WINDOW_HEIGHT])];
    [all setPosition:CGPointZero];
    [all setAffineTransform:CGAffineTransformMakeScale(k, k)];
    [CATransaction commit];
}

// The same for a window that may be in one of another process, which shows the layer then.
static void place_layer(uint64_t hwnd, CAMetalLayer *layer, const int64_t *n, BOOL was_foreign) {
    if (n[WINDOW_FOREIGN]) {
        MastLayerView *host = host_of(layer);
        if (host) { [layer retain]; set_host(layer, nil); [host retain]; [host removeFromSuperview]; [host setLayer:nil]; [host release]; [layer autorelease]; }
        mast_remote_draw(hwnd, (MastLayer *)layer, 1);
        return;
    }
    if (was_foreign) mast_remote_draw(hwnd, (MastLayer *)layer, 0);
    put(layer, n[WINDOW_SLOT], n[WINDOW_X], n[WINDOW_Y], n[WINDOW_WIDTH], n[WINDOW_HEIGHT], n[WINDOW_VISIBLE] != 0);
}

// Whether an engine draws in this window, which makes it a game's.
int mast_bridge_draws_in(uint64_t slot) {
    int found = 0;
    pthread_mutex_lock(&lock);
    for (Layer *l = layers; l && !found; l = l->next) found = (l->layer || l->composed[0] || l->composed[1]) && !l->gone && !is_surface(l->hwnd) && (uint64_t)l->last[WINDOW_SLOT] == slot;
    pthread_mutex_unlock(&lock);
    return found;
}
// host/ui.m, on the main thread: how the pictures lie in a window has changed.
void mast_bridge_place_layers(uint64_t slot) {
    struct { CAMetalLayer *layer; NSView *page, *composed[2]; int64_t n[WINDOW_NUMBERS]; } found[16];
    int count = 0;
    pthread_mutex_lock(&lock);
    for (Layer *l = layers; l && count < 16; l = l->next) if ((l->layer || l->view || l->composed[0] || l->composed[1]) && !l->gone && !is_surface(l->hwnd) && (uint64_t)l->last[WINDOW_SLOT] == slot) {
        found[count].layer = [l->layer retain];
        for (int i = 0; i < 2; i++) found[count].composed[i] = [l->composed[i] retain];
        found[count].page = [l->view retain];
        memcpy(found[count++].n, l->last, sizeof l->last);
    }
    pthread_mutex_unlock(&lock);
    for (int i = 0; i < count; i++) {
        int64_t *n = found[i].n;
        if (found[i].page) { place_view(found[i].page, n); [found[i].page release]; }
        for (int j = 0; j < 2; j++) if (found[i].composed[j]) { place_composed(found[i].composed[j], n); [found[i].composed[j] release]; }
        if (host_of(found[i].layer)) put(found[i].layer, slot, n[WINDOW_X], n[WINDOW_Y], n[WINDOW_WIDTH], n[WINDOW_HEIGHT], n[WINDOW_VISIBLE] != 0);
        [found[i].layer release];
    }
}

static void tell(Layer *l, mbi_window_event event) {
    if (!events) return;
    for (Listener *k = l->listeners; k; k = k->next) {
        mbi_window_callback callback = k->callback;
        void *context = k->context;
        uint64_t hwnd = l->hwnd;
        dispatch_async(events, ^{ callback(context, hwnd, event); });
    }
}

// The runtime says that a window changed (0) or went (MBI_WINDOW_DESTROYED). It holds its lock.
uint64_t mast_bridge_window_event(uint64_t thread, uint64_t hwnd, uint64_t event) {
    int64_t now[WINDOW_NUMBERS] = {0};
    if (event == 0 && !mast_bridge_ask(thread, ASK_WINDOW, hwnd, (uint64_t)now, 0, 0)) return 0;
    pthread_mutex_lock(&lock);
    Layer *l = layer_of(hwnd);
    if (!l) { pthread_mutex_unlock(&lock); return 0; }
    CAMetalLayer *layer = l->layer;
    NSView *page = l->view;
    if (event == MBI_WINDOW_DESTROYED) {
        tell(l, MBI_WINDOW_DESTROYED);
        l->gone = YES;
        l->layer = nil;
        l->view = nil;
        if (page) on_main(^{ take_view(page); [page release]; });
        for (int i = 0; i < 2; i++) {
            NSView *c = l->composed[i];
            l->composed[i] = nil;
            free(l->told[i]);
            l->told[i] = NULL;
            if (c) on_main(^{ [c removeFromSuperview]; [c release]; });
        }
        for (Layer *k = layers; k; k = k->next) if (k->shown_in == l->hwnd) k->shown_in = 0;
        pthread_mutex_unlock(&lock);
        BOOL foreign = l->last[WINDOW_FOREIGN] != 0;
        if (layer) on_main(^{ if (foreign) mast_remote_draw(hwnd, (MastLayer *)layer, 0); [host_of(layer) removeFromSuperview]; [layer release]; });
        return 1;
    }
    int64_t *was = l->last;
    BOOL moved = memcmp(now, was, (WINDOW_HEIGHT + 1) * 8) != 0 || now[WINDOW_FOREIGN] != was[WINDOW_FOREIGN], shown = now[WINDOW_VISIBLE] != was[WINDOW_VISIBLE];
    BOOL cut = memcmp(now + WINDOW_CUT_X, was + WINDOW_CUT_X, 4 * 8) != 0;
    if (now[WINDOW_WIDTH] != was[WINDOW_WIDTH] || now[WINDOW_HEIGHT] != was[WINDOW_HEIGHT]) tell(l, MBI_WINDOW_RESIZED);
    if (shown) tell(l, now[WINDOW_VISIBLE] ? MBI_WINDOW_SHOWN : MBI_WINDOW_HIDDEN);
    if (now[WINDOW_ACTIVE] != was[WINDOW_ACTIVE]) tell(l, now[WINDOW_ACTIVE] ? MBI_WINDOW_ACTIVATED : MBI_WINDOW_DEACTIVATED);
    BOOL was_foreign = was[WINDOW_FOREIGN] != 0;
    memcpy(l->last, now, sizeof now);
    for (int i = 0; i < 2; i++) if (l->composed[i] && (moved || shown)) {
        struct { int64_t n[WINDOW_NUMBERS]; } to;
        memcpy(to.n, now, sizeof now);
        NSView *c = [l->composed[i] retain];
        on_main(^{ place_composed(c, to.n); [c release]; });
    }
    if (page && (moved || shown || cut)) {
        struct { int64_t n[WINDOW_NUMBERS]; } to;
        memcpy(to.n, now, sizeof now);
        [page retain];
        on_main(^{ place_view(page, to.n); [page release]; });
    }
    pthread_mutex_unlock(&lock);
    if (layer && (moved || shown)) {
        struct { int64_t n[WINDOW_NUMBERS]; } to;
        memcpy(to.n, now, sizeof now);
        [layer retain];
        on_main(^{ place_layer(hwnd, layer, to.n, was_foreign); [layer release]; });
    }
    return 1;
}

// The record of a window, made if there is none. `lock` is held after it.
static Layer *recorded(uint64_t hwnd, const int64_t *numbers) {
    pthread_mutex_lock(&lock);
    if (!events) {
        dispatch_queue_t made = dispatch_queue_create("mast.windows", DISPATCH_QUEUE_SERIAL);
        dispatch_queue_set_specific(made, &on_events, &on_events, NULL);
        events = made;
    }
    Layer *l = layer_of(hwnd);
    if (!l) {
        l = calloc(1, sizeof *l);
        l->hwnd = (uint32_t)hwnd;
        memcpy(l->last, numbers, sizeof l->last);
        l->next = layers;
        layers = l;
    }
    return l;
}

static Layer *known(uint64_t hwnd, int64_t *numbers) {
    if (is_surface(hwnd)) { pthread_mutex_lock(&lock); Layer *l = layer_of(hwnd); if (!l) pthread_mutex_unlock(&lock); return l; }
    if (!mast_bridge_asks(ASK_WINDOW, hwnd, (uint64_t)numbers, 0, 0) || !mast_bridge_asks(ASK_LAYER, hwnd, 0, 0, 0)) return NULL;
    return recorded(hwnd, numbers);
}

// The runtime's thread says where the window is, so that what happens to it from then on is known, and AppKit's puts the view there.
void mast_bridge_page_window(uint64_t hwnd, const int64_t *numbers) {
    recorded(hwnd, numbers);
    pthread_mutex_unlock(&lock);
}
void mast_bridge_put_view(uint64_t hwnd, NSView *view) {
    int64_t n[WINDOW_NUMBERS] = {0};
    pthread_mutex_lock(&lock);
    // Out of the window that it was in.
    for (Layer *l = layers; l; l = l->next) if (l->view == view) { l->view = nil; [view autorelease]; }
    // The window may have gone since.
    Layer *l = hwnd ? layer_of(hwnd) : NULL;
    if (l) {
        [l->view autorelease];
        l->view = [view retain];
        memcpy(n, l->last, sizeof n);
    }
    pthread_mutex_unlock(&lock);
    if (l) place_view(view, n); else if ([view superview]) take_view(view);
}

// A layer as the bridges draw in one. In a transaction of the caller's.
static MastLayer *new_layer(double w, double h) {
    MastLayer *layer = [[MastLayer alloc] init];
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    [layer setDevice:device];
    [device release];
    [layer setOpaque:YES];
    [layer setContentsGravity:kCAGravityResize];
    [layer setMagnificationFilter:kCAFilterLinear];
    [layer setDrawableSize:CGSizeMake(w > 0 ? w : 1, h > 0 ? h : 1)];
    return layer;
}

static void *window_layer(mbi_hwnd window) {
    int64_t n[WINDOW_NUMBERS] = {0};
    Layer *l = known(window, n);
    if (!l) return NULL;
    CAMetalLayer *layer = l->layer;
    BOOL new = !layer;
    if (new) {
        // On a program's thread, which has no run loop, a change outside a transaction would begin one that nothing
        // ever commits, and the window server would never hear of the layer's pictures.
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        layer = new_layer(n[WINDOW_WIDTH], n[WINDOW_HEIGHT]);
        l->layer = layer;
        [CATransaction commit];
        [CATransaction flush];
    }
    [layer retain];
    pthread_mutex_unlock(&lock);
    const int64_t *at = n;
    if (new) on_main_and_wait(^{ place_layer(window, layer, at, NO); });
    return layer;
}

static mbi_hwnd composition_surface(uint32_t width, uint32_t height) {
    static uint32_t count;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    MastLayer *layer = new_layer(width, height);
    [layer setAnchorPoint:CGPointZero];
    [layer setBounds:CGRectMake(0, 0, width, height)];
    [CATransaction commit];
    [CATransaction flush];
    const int64_t none[WINDOW_NUMBERS] = {0};
    pthread_mutex_lock(&lock);
    uint32_t h;
    do h = SURFACE | (++count & 0x7FFFFF) << 1; while (layer_of(h));
    pthread_mutex_unlock(&lock);
    Layer *l = recorded(h, none);
    l->layer = layer;
    pthread_mutex_unlock(&lock);
    return h;
}
static void composition_surface_end(mbi_hwnd surface) {
    pthread_mutex_lock(&lock);
    Layer *l = is_surface(surface) ? layer_of(surface) : NULL;
    CAMetalLayer *layer = nil;
    if (l) {
        for (Layer **at = &layers; *at; at = &(*at)->next) if (*at == l) { *at = l->next; break; }
        layer = l->layer;
        for (Listener *k = l->listeners; k;) { Listener *next = k->next; free(k); k = next; }
        free(l);
    }
    pthread_mutex_unlock(&lock);
    // The visual keeps the last picture for as long as it is shown.
    if (layer) on_main(^{ [layer release]; });
}

// What dcomp.dll's Commit gives for a window, on the program's thread: see host/compose.h. Nothing is done if it is as it was.
static CALayer *new_part(void) { CALayer *l = [CALayer layer]; [l setAnchorPoint:CGPointZero]; return l; }
typedef struct { MastPart *parts; uint32_t count; CAMetalLayer **layers; } Tree;
static void build(CALayer *all, const Tree *t) {
    CALayer **made = calloc(t->count + 1, sizeof *made);
    uint32_t visuals = 0;
    for (uint32_t i = 0; i < t->count; i++) {
        const MastPart *v = &t->parts[i];
        if (v->kind != PART_VISUAL) continue;
        // A point of the visual's is moved by its offset first, and then transformed.
        CGAffineTransform m = CGAffineTransformMakeTranslation(v->f[0], v->f[1]);
        CGRect clip = CGRectNull;
        CALayer *l = new_part();
        uint32_t j = i + 1;
        for (; j < t->count && t->parts[j].kind != PART_VISUAL; j++) {
            const float *f = t->parts[j].f;
            CGAffineTransform with = CGAffineTransformIdentity;
            switch (t->parts[j].kind) {
            case PART_MATRIX: with = CGAffineTransformMake(f[0], f[1], f[2], f[3], f[4], f[5]); break;
            case PART_MOVE: with = CGAffineTransformMakeTranslation(f[0], f[1]); break;
            case PART_SCALE: with = CGAffineTransformMake(f[0], 0, 0, f[1], f[2] - f[2] * f[0], f[3] - f[3] * f[1]); break;
            case PART_TURN: {
                double a = f[0] * M_PI / 180, c = cos(a), s = sin(a);
                with = CGAffineTransformMake(c, s, -s, c, f[1] - f[1] * c + f[2] * s, f[2] - f[1] * s - f[2] * c);
                break;
            }
            case PART_SKEW: {
                double x = tan(f[0] * M_PI / 180), y = tan(f[1] * M_PI / 180);
                with = CGAffineTransformMake(1, y, x, 1, -x * f[3], -y * f[2]);
                break;
            }
            case PART_CLIP: clip = CGRectMake(f[0], f[1], MAX(0, f[2] - f[0]), MAX(0, f[3] - f[1])); [l setCornerRadius:MAX(0, f[4])]; break;
            }
            m = CGAffineTransformConcat(m, with);
        }
        BOOL cut = !CGRectIsNull(clip);
        if (cut) { [l setBounds:clip]; [l setMasksToBounds:YES]; }
        [l setPosition:CGPointApplyAffineTransform(cut ? clip.origin : CGPointZero, m)];
        m.tx = m.ty = 0;
        [l setAffineTransform:m];
        [l setOpacity:v->f[2]];
        [l setHidden:(v->flags & VISUAL_HIDDEN) || (cut && CGRectIsEmpty(clip))];
        if (t->layers[i]) {
            [t->layers[i] setMagnificationFilter:v->flags & VISUAL_NEAREST ? kCAFilterNearest : kCAFilterLinear];
            [t->layers[i] setPosition:CGPointZero];
            [l addSublayer:t->layers[i]];
        }
        [(v->parent && v->parent <= visuals ? made[v->parent - 1] : all) addSublayer:l];
        made[visuals++] = l;
    }
    free(made);
}
uint64_t mast_bridge_compose(uint64_t hwnd, uint64_t above, uint64_t parts, uint64_t count, const int64_t *numbers) {
    size_t size = count * sizeof(MastPart);
    above = above != 0;
    if (count > 65536) return 0;
    Layer *l = recorded(hwnd, numbers);
    if (l->told_size[above] == size && (l->told[above] || !size) && !memcmp(l->told[above], (void *)parts, size)) { pthread_mutex_unlock(&lock); return 1; }
    Tree *t = calloc(1, sizeof *t);
    t->parts = malloc(size + 1);
    memcpy(t->parts, (void *)parts, size);
    t->count = (uint32_t)count;
    t->layers = calloc(count + 1, sizeof *t->layers);
    free(l->told[above]);
    l->told[above] = malloc(size + 1);
    memcpy(l->told[above], (void *)parts, size);
    l->told_size[above] = size;
    // Which surfaces are in this window now, in either of its trees.
    for (Layer *k = layers; k; k = k->next) if (k->shown_in == l->hwnd) k->shown_in = 0;
    for (int side = 0; side < 2; side++) for (size_t i = 0; l->told[side] && i < l->told_size[side] / sizeof(MastPart); i++) {
        const MastPart *p = (MastPart *)l->told[side] + i;
        Layer *k = p->kind == PART_VISUAL && p->surface ? layer_of(p->surface) : NULL;
        if (!k) continue;
        k->shown_in = l->hwnd;
        if ((uint64_t)side == above) t->layers[i] = [k->layer retain];
    }
    NSView *host = l->composed[above];
    BOOL new = !host && count;
    struct { int64_t n[WINDOW_NUMBERS]; } at;
    memcpy(at.n, l->last, sizeof at.n);
    if (new) {
        // Made here so that the next list finds it. AppKit's thread does all with it.
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        host = l->composed[above] = [MastComposedView alloc];
        [CATransaction commit];
    }
    [host retain];
    pthread_mutex_unlock(&lock);
    on_main(^{
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        if (new) {
            [host initWithFrame:NSZeroRect];
            CALayer *root = [CALayer layer], *all = new_part();
            [root setMasksToBounds:YES];
            [all setGeometryFlipped:YES];
            [root addSublayer:all];
            [host setLayer:root];
            [host setWantsLayer:YES];
            place_composed(host, at.n);
        }
        if (host) {
            CALayer *all = [[[host layer] sublayers] firstObject];
            for (CALayer *old in [[[all sublayers] copy] autorelease]) [old removeFromSuperlayer];
            build(all, t);
        }
        [CATransaction commit];
        for (uint32_t i = 0; i < t->count; i++) [t->layers[i] release];
        free(t->layers); free(t->parts); free(t);
        [host release];
    });
    return 1;
}

static mbi_status layer_configure(mbi_hwnd window, const mbi_layer_config *config) {
    pthread_mutex_lock(&lock);
    Layer *l = layer_of(window);
    CAMetalLayer *layer = l ? [l->layer retain] : nil;
    pthread_mutex_unlock(&lock);
    if (!layer) return MBI_NOT_FOUND;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    if (config->pixel_format) [layer setPixelFormat:(MTLPixelFormat)config->pixel_format];
    if (config->drawable_width && config->drawable_height) {
        [layer setDrawableSize:CGSizeMake(config->drawable_width, config->drawable_height)];
        if (is_surface(window)) [layer setBounds:CGRectMake(0, 0, config->drawable_width, config->drawable_height)];
    }
    [layer setDisplaySyncEnabled:!config->tearing];
    if (config->drawable_count == 2 || config->drawable_count == 3) [layer setMaximumDrawableCount:config->drawable_count];
    [layer setOpaque:config->opaque != 0];
    CFStringRef name = config->color_space == MBI_COLOR_SCRGB_LINEAR ? kCGColorSpaceExtendedLinearSRGB
        : config->color_space == MBI_COLOR_HDR10_PQ ? kCGColorSpaceITUR_2100_PQ
        : config->color_space == MBI_COLOR_BT2020 ? kCGColorSpaceITUR_2020 : config->color_space == MBI_COLOR_SRGB_LINEAR ? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(name);
    [layer setColorspace:space];
    CGColorSpaceRelease(space);
    BOOL bright = config->color_space == MBI_COLOR_SCRGB_LINEAR || config->color_space == MBI_COLOR_HDR10_PQ;
    [layer setWantsExtendedDynamicRangeContent:bright];
    if (config->color_space == MBI_COLOR_HDR10_PQ)
        [layer setEDRMetadata:[CAEDRMetadata HDR10MetadataWithMinLuminance:0.005 maxLuminance:config->max_nits > 0 ? config->max_nits : 1000 opticalOutputScale:10000]];
    else if (!bright) [layer setEDRMetadata:nil];
    [CATransaction commit];
    // And what the bridge itself may have changed on this thread.
    [CATransaction flush];
    [layer release];
    return MBI_OK;
}

static mbi_status window_events(mbi_hwnd window, mbi_window_callback callback, void *context) {
    int64_t n[WINDOW_NUMBERS] = {0};
    Layer *l = known(window, n);
    if (!l) return MBI_NOT_FOUND;
    Listener *k = malloc(sizeof *k);
    *k = (Listener){ callback, context, l->listeners };
    l->listeners = k;
    pthread_mutex_unlock(&lock);
    return MBI_OK;
}
static void window_events_end(mbi_hwnd window, mbi_window_callback callback, void *context) {
    pthread_mutex_lock(&lock);
    Layer *l = layer_of(window);
    for (Listener **at = l ? &l->listeners : NULL; at && *at; at = &(*at)->next)
        if ((*at)->callback == callback && (*at)->context == context) { Listener *k = *at; *at = k->next; free(k); break; }
    dispatch_queue_t queue = events;
    pthread_mutex_unlock(&lock);
    // One that is on its way still has the context, which the bridge frees next.
    if (queue && !dispatch_get_specific(&on_events)) dispatch_sync(queue, ^{});
}

static mbi_status window_info(mbi_hwnd window, mbi_window *out) {
    int64_t n[WINDOW_NUMBERS] = {0};
    if (is_surface(window)) {
        pthread_mutex_lock(&lock);
        Layer *l = layer_of(window);
        uint64_t in = l ? l->shown_in : 0;
        CGSize size = l ? [l->layer drawableSize] : CGSizeZero;
        pthread_mutex_unlock(&lock);
        if (!l) return MBI_NOT_FOUND;
        // One that is in no window yet may be at the next Commit, with the frame that it has then.
        mbi_window w = { .size = sizeof w, .visible = 1, .backing_scale = 2 };
        if (in) window_info(in, &w);
        w.width = (int32_t)size.width;
        w.height = (int32_t)size.height;
        w.size = out->size;
        memcpy(out, &w, out->size < sizeof w ? out->size : sizeof w);
        return MBI_OK;
    }
    if (!mast_bridge_asks(ASK_WINDOW, window, (uint64_t)n, 0, 0)) return MBI_NOT_FOUND;
    __block BOOL full = NO, hidden = NO;
    __block double scale = 2;
    uint64_t slot = n[WINDOW_SLOT];
    // AppKit's state is the main thread's. What a present asks for each frame doesn't wait for it: the last known goes.
    static _Atomic int known_state[4096];
    static _Atomic uint32_t known_display[4096];
    // When it was last asked for: engines ask several times a frame, and waking the main thread each time costs the frame more
    // than all the rest of this.
    static _Atomic uint64_t asked[4096];
    uint32_t on = 0;
    if (slot && slot <= 4096) {
        int s = known_state[slot - 1];
        void (^look)(void) = ^{
            NSWindow *w = mast_ui_window_of(slot);
            if (!w) return;
            double k, x, y;
            mast_ui_fit(slot, &k, &x, &y);
            int now = 1 | (mast_ui_is_full(slot) ? 2 : 0) | ([w occlusionState] & NSWindowOcclusionStateVisible || mast_script_watches ? 0 : 4) | (int)([w backingScaleFactor] * k * 256) << 8;
            known_display[slot - 1] = [[[[w screen] deviceDescription] objectForKey:@"NSScreenNumber"] unsignedIntValue];
            known_state[slot - 1] = now;
        };
        uint64_t time = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), last = asked[slot - 1];
        if (!(s & 1)) { on_main_and_wait(look); s = known_state[slot - 1]; }
        else if (time - last > 4000000 && __c11_atomic_compare_exchange_strong(&asked[slot - 1], &last, time, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) on_main(look);
        on = known_display[slot - 1];
        if (s & 1) { full = (s & 2) != 0; hidden = (s & 4) != 0; scale = (s >> 8) / 256.0; }
    }
    // A window with no client area has one pixel of it for the bridges. DXGI takes a swap chain's size from the window when the program gives
    // none, and the engines refuse a size of 0: the Epic Games Launcher makes its notification windows at 0 x 1 with swap chains of no size, and
    // restarted without end when they were refused.
    if (n[WINDOW_WIDTH] <= 0) n[WINDOW_WIDTH] = 1;
    if (n[WINDOW_HEIGHT] <= 0) n[WINDOW_HEIGHT] = 1;
    mbi_window w = { out->size, (int32_t)n[WINDOW_WIDTH], (int32_t)n[WINDOW_HEIGHT], (int32_t)n[WINDOW_SCREEN_X], (int32_t)n[WINDOW_SCREEN_Y],
        n[WINDOW_VISIBLE] != 0, n[WINDOW_ACTIVE] != 0, full, hidden, n[WINDOW_TOP] != 0, scale,
        (int32_t)n[WINDOW_OUTER_X], (int32_t)n[WINDOW_OUTER_Y], (int32_t)n[WINDOW_OUTER_WIDTH], (int32_t)n[WINDOW_OUTER_HEIGHT], on };
    memcpy(out, &w, out->size < sizeof w ? out->size : sizeof w);
    return MBI_OK;
}

static mbi_status window_full_screen(mbi_hwnd window, int on, const mbi_display_mode *mode) {
    // The runtime gives the window the whole of the program's screen, as Windows does, and host/ui.m hears of that.
    return mast_bridge_asks(ASK_FULL, window, on != 0, mode && mode->width ? mode->width | (uint64_t)mode->height << 32 : 0, 0) ? MBI_OK : MBI_NOT_FOUND;
}
static mbi_status window_resize(mbi_hwnd window, uint32_t width, uint32_t height) {
    return mast_bridge_asks(ASK_RESIZE, window, width, height, 0) ? MBI_OK : MBI_NOT_FOUND;
}

// Displays.

#define MOST_DISPLAYS 16
static CGDirectDisplayID display(uint32_t number) {
    CGDirectDisplayID ids[MOST_DISPLAYS];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(MOST_DISPLAYS, ids, &count) || number >= count) return 0;
    return ids[number];
}
static NSScreen *screen_of(CGDirectDisplayID id) {
    for (NSScreen *s in [NSScreen screens]) if ([[[s deviceDescription] objectForKey:@"NSScreenNumber"] unsignedIntValue] == id) return s;
    return nil;
}
// The modes that a display is said to have: the sizes that programs know, up to the display's pixels, and its own. What
// is drawn is scaled to the display, so each of them works.
static const uint16_t sizes[][2] = {
    {640,480},{800,600},{1024,768},{1152,864},{1280,720},{1280,768},{1280,800},{1280,960},{1280,1024},{1360,768},{1366,768},{1440,900},
    {1600,900},{1600,1200},{1680,1050},{1920,1080},{1920,1200},{2048,1536},{2560,1080},{2560,1440},{2560,1600},{2880,1800},{3024,1964},
    {3440,1440},{3456,2234},{3840,1600},{3840,2160},{5120,1440},{5120,2160},{5120,2880},{6016,3384} };
#define SIZES (sizeof sizes / sizeof *sizes)
// The size of the main display that a person has the game see, see runtime/src/options.rt: any size, or with "retina yes" the display's own
// pixels instead of points. A window that fills the screen shows it as large as fits. 0 if it is the display's own.
int mast_ui_screen_wanted(uint32_t *width, uint32_t *height) {
    static uint32_t w, h;
    static _Atomic int known;
    if (!known) {
        unsigned a = 0, b = 0;
        int end = 0;
        const char *size = getenv("MAST_GAME_SCREEN"), *retina = getenv("MAST_GAME_RETINA");
        if (size && sscanf(size, "%5ux%5u%n", &a, &b, &end) == 2 && !size[end] && a >= 320 && b >= 200 && a <= 16384 && b <= 16384) { w = a; h = b; }
        else if (retina && !strcmp(retina, "yes")) {
            CGDisplayModeRef now = CGDisplayCopyDisplayMode(CGMainDisplayID());
            if (now) { w = (uint32_t)CGDisplayModeGetPixelWidth(now); h = (uint32_t)CGDisplayModeGetPixelHeight(now); CGDisplayModeRelease(now); }
        }
        known = 1;
    }
    *width = w; *height = h;
    return w && h;
}
static uint32_t modes(CGDirectDisplayID id, uint32_t wanted, mbi_display_mode *out, mbi_display_mode *current) {
    CGDisplayModeRef now = CGDisplayCopyDisplayMode(id);
    size_t pw = 0, ph = 0, w = CGDisplayPixelsWide(id), h = CGDisplayPixelsHigh(id);
    double rate = 0;
    if (now) { pw = CGDisplayModeGetPixelWidth(now); ph = CGDisplayModeGetPixelHeight(now); rate = CGDisplayModeGetRefreshRate(now); CGDisplayModeRelease(now); }
    if (rate < 1) rate = 60;
    uint32_t ww, wh;
    if (id == CGMainDisplayID()) {
        const char *retina = getenv("MAST_GAME_RETINA");
        if (mast_ui_screen_wanted(&ww, &wh)) { w = ww; h = wh; if (pw < w) pw = w; if (ph < h) ph = h; }
        else if (retina && !strcmp(retina, "no")) { pw = w; ph = h; }
    }
    uint32_t top = (uint32_t)(rate + 0.5);
    if (current) *current = (mbi_display_mode){ (uint32_t)w, (uint32_t)h, top, 1 };
    uint32_t n = 0;
    BOOL own = NO;
    for (size_t i = 0; i <= SIZES; i++) {
        uint32_t sw, sh;
        if (i < SIZES) {
            sw = sizes[i][0]; sh = sizes[i][1];
            if (sw > pw || sh > ph) continue;
            if (sw == w && sh == h) own = YES;
        } else { if (own) break; sw = (uint32_t)w; sh = (uint32_t)h; }
        for (int k = 0; k < (top == 60 ? 1 : 2); k++, n++)
            if (n == wanted && out) *out = (mbi_display_mode){ sw, sh, k ? top : 60, 1 };
    }
    return n;
}
// For host/ui.m: a display's place and its place without the menu bar and the Dock, left, top, right and bottom each, for
// user32. Gives how many displays there are.
static uint64_t places_of(uint32_t number, uint64_t *out) {
    CGDirectDisplayID ids[MOST_DISPLAYS];
    uint32_t count = 0;
    if (CGGetActiveDisplayList(MOST_DISPLAYS, ids, &count)) return 0;
    if (number >= count || !out) return count;
    CGRect r = CGDisplayBounds(ids[number]);
    // What the menu bar and the Dock take, found as below: without waiting for the main thread.
    static struct { CGDirectDisplayID id; int32_t left, top, right, bottom; } margins[MOST_DISPLAYS];
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    CGDirectDisplayID id = ids[number];
    void (^look)(void) = ^{
        NSScreen *s = screen_of(id);
        if (!s) return;
        NSRect f = [s frame], v = [s visibleFrame];
        pthread_mutex_lock(&lock);
        margins[number].id = id;
        margins[number].left = (int32_t)(NSMinX(v) - NSMinX(f)); margins[number].right = (int32_t)(NSMaxX(f) - NSMaxX(v));
        margins[number].top = (int32_t)(NSMaxY(f) - NSMaxY(v)); margins[number].bottom = (int32_t)(NSMinY(v) - NSMinY(f));
        pthread_mutex_unlock(&lock);
    };
    pthread_mutex_lock(&lock);
    BOOL known = margins[number].id == id;
    pthread_mutex_unlock(&lock);
    if (!known) look();
    on_main(look);
    pthread_mutex_lock(&lock);
    int64_t l = (int64_t)r.origin.x, t = (int64_t)r.origin.y, e = l + (int64_t)r.size.width, b = t + (int64_t)r.size.height;
    BOOL has = margins[number].id == id;
    int64_t all[8] = { l, t, e, b, l + (has ? margins[number].left : 0), t + (has ? margins[number].top : 0),
        e - (has ? margins[number].right : 0), b - (has ? margins[number].bottom : 0) };
    pthread_mutex_unlock(&lock);
    memcpy(out, all, sizeof all);
    return count;
}
// For host/ui.m: a display's modes, for user32, or with UINT64_MAX - 2 its places.
uint64_t mast_bridge_mode(uint64_t which, uint64_t *out, uint64_t number) {
    if (which == UINT64_MAX - 2) return places_of((uint32_t)number, out);
    // Whether the display is the Mac's own.
    if (which == UINT64_MAX - 3) return CGDisplayIsBuiltin(number ? display((uint32_t)number) : CGMainDisplayID()) != 0;
    // The adapter's LUID, as it is in memory: Metal's number for the GPU with its highest byte first, which is what the
    // graphics bridges have too.
    if (which == UINT64_MAX - 1) {
        static uint64_t luid;
        if (!luid) { id<MTLDevice> gpu = MTLCreateSystemDefaultDevice(); luid = OSSwapInt64([gpu registryID]); [gpu release]; }
        *out = luid;
        return 1;
    }
    mbi_display_mode m = {0};
    CGDirectDisplayID id = number ? display((uint32_t)number) : CGMainDisplayID();
    if (!id) return 0;
    uint32_t n = which == UINT64_MAX ? modes(id, UINT32_MAX, NULL, &m) : modes(id, (uint32_t)which, &m, NULL);
    if (out) {
        out[0] = m.width; out[1] = m.height; out[2] = m.refresh_numerator;
        // The runtime asks with its lock held, so this can't wait for the main thread, which may be waiting for that: what
        // it found last goes, and it looks again.
        static _Atomic int shows = -1;
        void (^look)(void) = ^{ shows = [[[NSScreen screens] firstObject] maximumPotentialExtendedDynamicRangeColorComponentValue] > 1; };
        if (shows < 0) look();
        on_main(look);
        out[3] = shows > 0;
    }
    return n;
}
static mbi_status display_mode(uint32_t number, uint32_t mode, mbi_display_mode *out) {
    CGDirectDisplayID id = display(number);
    return id && mode < modes(id, mode, out, NULL) ? MBI_OK : MBI_NOT_FOUND;
}
static mbi_status display_info(uint32_t number, mbi_display *out) {
    CGDirectDisplayID id = display(number);
    if (!id) return MBI_NOT_FOUND;
    __block mbi_display d = { .size = out->size, .id = id };
    NSString *name = [NSString stringWithFormat:@"\\\\.\\DISPLAY%u", number + 1];
    for (NSUInteger i = 0; i < [name length] && i < 31; i++) d.name[i] = [name characterAtIndex:i];
    // user32's HMONITOR: see MONITOR in runtime/src/monitors.rt.
    d.monitor = 0x4D4F4E31 + number;
    CGRect r = CGDisplayBounds(id);
    d.x = (int32_t)r.origin.x; d.y = (int32_t)r.origin.y; d.width = (int32_t)r.size.width; d.height = (int32_t)r.size.height;
    d.mode_count = modes(id, UINT32_MAX, NULL, &d.mode);
    if (id == CGMainDisplayID()) { d.width = (int32_t)d.mode.width; d.height = (int32_t)d.mode.height; }
    // The mode that the program gave its screen, see ChangeDisplaySettings in runtime/src/display.rt.
    uint64_t asked = number == 0 ? mast_bridge_asks(ASK_SCREEN, 0, 0, 0, 0) : 0;
    if (asked) { d.width = (int32_t)asked; d.height = (int32_t)(asked >> 32); d.mode.width = (uint32_t)asked; d.mode.height = (uint32_t)(asked >> 32); }
    d.sdr_nits = 100;
    d.min_nits = 0.005f;
    static const float srgb[4][2] = { {0.640f,0.330f}, {0.300f,0.600f}, {0.150f,0.060f}, {0.3127f,0.3290f} };
    static const float p3[4][2] = { {0.680f,0.320f}, {0.265f,0.690f}, {0.150f,0.060f}, {0.3127f,0.3290f} };
    on_main_and_wait(^{
        NSScreen *s = screen_of(id);
        double most = s ? [s maximumPotentialExtendedDynamicRangeColorComponentValue] : 1;
        d.headroom = s ? (float)[s maximumExtendedDynamicRangeColorComponentValue] : 1;
        d.hdr = most > 1.5;
        d.max_nits = (float)(100 * (most > 1 ? most : 1));
        d.max_full_nits = d.hdr ? d.max_nits * 0.6f : d.max_nits;
        const float (*c)[2] = s && [s canRepresentDisplayGamut:NSDisplayGamutP3] ? p3 : srgb;
        memcpy(d.red, c[0], 8); memcpy(d.green, c[1], 8); memcpy(d.blue, c[2], 8); memcpy(d.white, c[3], 8);
        d.variable_refresh = s && [s maximumRefreshInterval] > [s minimumRefreshInterval] * 1.01;
    });
    memcpy(out, &d, out->size < sizeof d ? out->size : sizeof d);
    return MBI_OK;
}

// The display's refreshes, for all who wait.
static pthread_mutex_t refresh_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t refreshed = PTHREAD_COND_INITIALIZER;
static uint64_t refresh_count, refresh_time;
static CVReturn on_refresh(CVDisplayLinkRef link, const CVTimeStamp *now, const CVTimeStamp *next, CVOptionFlags in, CVOptionFlags *out, void *context) {
    (void)link; (void)now; (void)in; (void)out; (void)context;
    pthread_mutex_lock(&refresh_lock);
    refresh_count++;
    refresh_time = next->hostTime;
    pthread_cond_broadcast(&refreshed);
    pthread_mutex_unlock(&refresh_lock);
    return kCVReturnSuccess;
}
static mbi_status display_wait(uint32_t number, uint64_t *time) {
    if (!display(number)) return MBI_NOT_FOUND;
    static CVDisplayLinkRef link;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        if (CVDisplayLinkCreateWithActiveCGDisplays(&link) == kCVReturnSuccess) { CVDisplayLinkSetOutputCallback(link, on_refresh, NULL); CVDisplayLinkStart(link); }
    });
    if (!link) return MBI_FAILED;
    pthread_mutex_lock(&refresh_lock);
    uint64_t before = refresh_count;
    struct timespec limit = { 0, 100000000 };
    int r = 0;
    while (refresh_count == before && r == 0) r = pthread_cond_timedwait_relative_np(&refreshed, &refresh_lock, &limit);
    if (time) {
        static mach_timebase_info_data_t base;
        if (!base.denom) mach_timebase_info(&base);
        *time = (uint64_t)((__uint128_t)refresh_time * base.numer / base.denom);
    }
    pthread_mutex_unlock(&refresh_lock);
    return r ? MBI_TIMEOUT : MBI_OK;
}

static mbi_status wait_for_refresh(mbi_hwnd window, uint64_t *time) { (void)window; return display_wait(0, time); }

// host/input.m
extern mbi_status mast_input_events(mbi_input_callback callback, void *context);
extern void mast_input_events_end(mbi_input_callback callback, void *context);
extern void mast_input_exclusive(uint32_t devices);

void mast_bridge_ui(mbi_host *host) {
    // A bridge's own work goes to the main queue, also in a process without a window.
    mast_ui_serve();
    host->display_wait = display_wait;
    host->input_events = mast_input_events;
    host->input_events_end = mast_input_events_end;
    host->input_exclusive = mast_input_exclusive;
    // A window that is covered or no longer is, on the main thread.
    on_main(^{
        [[NSNotificationCenter defaultCenter] addObserverForName:NSWindowDidChangeOcclusionStateNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
            pthread_mutex_lock(&lock);
            for (Layer *l = layers; l; l = l->next) if (!l->gone && mast_ui_window_of(l->last[WINDOW_SLOT]) == [n object]) tell(l, MBI_WINDOW_OCCLUSION);
            pthread_mutex_unlock(&lock);
        }];
        void (^moved)(NSNotification *) = ^(NSNotification *n) {
            NSWindow *w = [[n object] isKindOfClass:[NSWindow class]] ? [n object] : nil;
            pthread_mutex_lock(&lock);
            for (Layer *l = layers; l; l = l->next) if (!l->gone && (!w || mast_ui_window_of(l->last[WINDOW_SLOT]) == w)) tell(l, MBI_WINDOW_DISPLAY);
            pthread_mutex_unlock(&lock);
        };
        [[NSNotificationCenter defaultCenter] addObserverForName:NSWindowDidChangeScreenNotification object:nil queue:nil usingBlock:moved];
        // The displays' own changes: modes, one more or less, and how bright HDR can be.
        [[NSNotificationCenter defaultCenter] addObserverForName:NSApplicationDidChangeScreenParametersNotification object:nil queue:nil usingBlock:moved];
    });
    host->window_info = window_info;
    host->window_layer = window_layer;
    host->layer_configure = layer_configure;
    host->window_events = window_events;
    host->window_events_end = window_events_end;
    host->window_full_screen = window_full_screen;
    host->window_resize = window_resize;
    host->composition_surface = composition_surface;
    host->composition_surface_end = composition_surface_end;
    host->wait_for_refresh = wait_for_refresh;
    host->display_info = display_info;
    host->display_mode = display_mode;
}
