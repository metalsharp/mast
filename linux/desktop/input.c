// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The mouse and the keyboard as X11 has them: which window an event is for, grabs, focus, and the X Input Extension 2, whose raw
// motion games turn their cameras with.
#include <stdlib.h>
#include <string.h>
#include "x11.h"

struct window *focus, *pointed;
static int pointer_x, pointer_y;
static uint32_t state;                  // the modifiers and buttons that are down, as events have them
static uint8_t keys[32];
static uint32_t (*syms)[4];
static bool captured;                   // the Mac's own cursor stands still, and the pointer moves by what the mouse says
static double wheel_x, wheel_y;
static struct { struct client *client; int count; } hidden[32];

// A grab that is in force. `implicit`: a button is down, and all goes where that went until the last is up.
struct active { struct client *client; struct window *window; uint32_t events, cursor, confine; uint8_t bits[8]; bool on, owner, implicit, xi; };
static struct active mouse, keyboard;

enum { KeyPress = 2, KeyRelease, ButtonPress, ButtonRelease, MotionNotify, EnterNotify, LeaveNotify, FocusIn, FocusOut };
enum { XI_KeyPress = 2, XI_KeyRelease, XI_ButtonPress, XI_ButtonRelease, XI_Motion, XI_Enter, XI_Leave, XI_FocusIn, XI_FocusOut, XI_RawKeyPress = 13, XI_RawKeyRelease, XI_RawButtonPress, XI_RawButtonRelease, XI_RawMotion };

static uint32_t mask_of(int type) {
    switch (type) {
    case KeyPress: return 1;
    case KeyRelease: return 2;
    case ButtonPress: return 4;
    case ButtonRelease: return 8;
    case EnterNotify: return 16;
    case LeaveNotify: return 32;
    case MotionNotify: return 64 | (state & 0x1F00 ? 1 << 13 : 0) | (state >> 8 & 0x1F) << 8;
    default: return 1 << 21;
    }
}
static bool has(const struct window *in, const struct window *w) { for (; w; w = w->parent) if (w == in) return true; return false; }
static bool bit(const uint8_t *bits, int type) { return bits[type >> 3] >> (type & 7) & 1; }

// == Events for one client ==

static void core(struct client *c, struct window *w, struct window *source, int type, int detail, int mode, uint32_t time) {
    int x, y;
    place(w, &x, &y);
    uint8_t e[32] = {(uint8_t)type, (uint8_t)detail};
    set32(e + 4, time), set32(e + 8, root->d.thing.id), set32(e + 12, w->d.thing.id);
    // The child of w that the source is or is in.
    struct window *child = source;
    while (child && child->parent != w) child = child->parent;
    set32(e + 16, child ? child->d.thing.id : 0);
    set16(e + 20, (uint32_t)pointer_x), set16(e + 22, (uint32_t)pointer_y), set16(e + 24, (uint32_t)(pointer_x - x)), set16(e + 26, (uint32_t)(pointer_y - y));
    set16(e + 28, state);
    if (type == EnterNotify || type == LeaveNotify) e[30] = (uint8_t)mode, e[31] = (uint8_t)(2 | (focus && has(focus, w)));
    else e[30] = 1;
    event(c, e);
}
static void set_fp(uint8_t *at, int v) { set32(at, (uint32_t)v << 16); }
static void modern(struct client *c, struct window *w, struct window *source, int type, int detail, int mode, uint32_t time, uint32_t flags) {
    int x, y;
    place(w, &x, &y);
    bool key = type == XI_KeyPress || type == XI_KeyRelease || type == XI_FocusIn || type == XI_FocusOut, crossing = type >= XI_Enter && type <= XI_FocusOut;
    uint8_t e[104] = {35, EXT_XI};
    struct window *child = source;
    while (child && child->parent != w) child = child->parent;
    uint8_t *m = e + (crossing ? 52 : 60);
    set16(e + 8, (uint32_t)type), set16(e + 10, key ? KEYBOARD : POINTER), set32(e + 12, time);
    if (crossing) set16(e + 16, key ? 5 : 4), e[18] = (uint8_t)mode, e[19] = (uint8_t)detail, e[48] = 1, e[49] = focus && has(focus, w), set16(e + 50, 1);
    else set32(e + 16, (uint32_t)detail), set16(e + 48, 1), set16(e + 50, key ? 0 : 1), set16(e + 52, key ? 5 : 4), set32(e + 56, flags);
    set32(e + 20, root->d.thing.id), set32(e + 24, w->d.thing.id), set32(e + 28, child ? child->d.thing.id : 0);
    set_fp(e + 32, pointer_x), set_fp(e + 36, pointer_y), set_fp(e + 40, pointer_x - x), set_fp(e + 44, pointer_y - y);
    set32(m, state & 0xFD), set32(m + 8, state & 2), set32(m + 12, state & 0xFF);
    uint8_t *after = m + 20;
    set32(after, (state >> 8 & 0x1F) << 1), after += 4;
    if (!crossing && !key) {
        // Where it is on both axes.
        set32(after, 3), set32(after + 4, (uint32_t)pointer_x), set32(after + 12, (uint32_t)pointer_y), after += 20;
    }
    event_long(c, e, (size_t)(after - e));
}

// == To those who asked for them ==

static bool xi_wants(const struct xi_mask *m, int type, bool key) {
    return bit(m->bits, type) && (m->device <= 1 || m->device == (key ? KEYBOARD : POINTER));
}
static bool own_mode(int type) { return type == KeyPress || type == KeyRelease; }
// From the window upwards until somebody wants it. For a press that starts what is dragged, `take` gets who that was.
static bool deliver(struct window *from, struct window *last, int type, int detail, uint32_t time, uint32_t flags, struct client *only, struct active *take) {
    uint32_t mask = mask_of(type);
    for (struct window *w = from; w; w = w->parent) {
        bool sent = false;
        for (struct xi_mask *m = w->xi; m; m = m->next) if (xi_wants(m, type, own_mode(type)) && (!only || m->client == only)) {
            modern(m->client, w, from, type, detail, 0, time, flags);
            if (take && !sent) { *take = (struct active){.client = m->client, .window = w, .on = true, .owner = true, .implicit = true, .xi = true}; memcpy(take->bits, m->bits, 8); }
            sent = true;
        }
        if (!sent) for (struct mask *m = w->masks; m; m = m->next) if (m->events & mask && (!only || m->client == only)) {
            core(m->client, w, from, type, detail, 0, time);
            if (take && !sent) *take = (struct active){.client = m->client, .window = w, .on = true, .owner = (m->events >> 24 & 1) != 0, .implicit = true, .events = m->events};
            sent = true;
        }
        if (sent) return true;
        if (w == last || w->do_not_propagate & mask) return false;
    }
    return false;
}
static struct window *key_window(void) {
    if (!focus) return NULL;
    return focus == root ? pointed : pointed && has(focus, pointed) ? pointed : focus;
}
static void send_input(int type, int detail, uint32_t time, uint32_t flags) {
    bool key = own_mode(type);
    struct active *g = key ? &keyboard : &mouse;
    struct window *w = key ? key_window() : pointed;
    if (g->on) {
        // Its own windows get events as always if it said so, and the grab's window all others.
        if (g->owner && w && deliver(w, key ? focus : NULL, type, detail, time, flags, g->client, NULL)) return;
        if (g->xi ? bit(g->bits, type) : (g->events & mask_of(type)) != 0) {
            if (g->xi) modern(g->client, g->window, w, type, detail, 0, time, flags);
            else core(g->client, g->window, w, type, detail, 0, time);
        }
        return;
    }
    if (w) deliver(w, key && focus != root ? focus : NULL, type, detail, time, flags, NULL, type == ButtonPress ? &mouse : NULL);
}
// Raw events go to who asked for them at the root, whatever window has the pointer.
static void raw(int type, int detail, double dx, double dy, uint32_t time) {
    bool key = type == XI_RawKeyPress || type == XI_RawKeyRelease;
    // Only while one of the programs' windows is in front: what is typed elsewhere on the Mac is nobody's here.
    if (!focus) return;
    for (struct xi_mask *m = root->xi; m; m = m->next) {
        if (!xi_wants(m, type, key)) continue;
        uint8_t e[72] = {35, EXT_XI};
        size_t n = 32;
        set16(e + 8, (uint32_t)type), set16(e + 10, key ? KEYBOARD : POINTER), set32(e + 12, time), set32(e + 16, (uint32_t)detail), set16(e + 20, key ? 5 : 4);
        if (type == XI_RawMotion) {
            set16(e + 22, 1), set32(e + 32, 3);
            double v[2] = {dx, dy};
            for (int i = 0; i < 4; i++) {
                int64_t fp = (int64_t)(v[i & 1] * 4294967296.0);
                set32(e + 36 + i * 8, (uint32_t)(fp >> 32)), set32(e + 40 + i * 8, (uint32_t)fp);
            }
            n = 68;
        }
        event_long(m->client, e, n);
    }
}

// == Entering and leaving, and the focus ==

static void cross(struct window *w, struct window *source, int type, int detail, int mode, uint32_t time) {
    if (mouse.on && !mouse.implicit && !mouse.owner && w != mouse.window) return;
    bool sent = false;
    for (struct xi_mask *m = w->xi; m; m = m->next) if (xi_wants(m, type, false)) modern(m->client, w, source, type, detail, mode, time, 0), sent = true;
    if (!sent) for (struct mask *m = w->masks; m; m = m->next) if (m->events & mask_of(type)) core(m->client, w, source, type, detail, mode, time);
}
static void focused(struct window *w, int type, int detail) {
    uint8_t e[32] = {(uint8_t)type, (uint8_t)detail};
    set32(e + 4, w->d.thing.id);
    send_masked(w, 1 << 21, e);
    for (struct xi_mask *m = w->xi; m; m = m->next) if (xi_wants(m, type, true)) modern(m->client, w, w, type, detail, 0, now_ms(), 0);
}
// From one window to another: those on the way hear of it too, from the inside out and in again.
static void walk(struct window *from, struct window *to, void (*tell)(struct window *, struct window *, int, int, int, uint32_t), int leave, uint32_t time) {
    struct window *common = from;
    while (common && !has(common, to)) common = common->parent;
    bool down = common == from, up = common == to;
    // Details: 0 to an ancestor, 1 virtual, 2 to an inferior, 3 nonlinear, 4 nonlinear virtual.
    if (from) tell(from, NULL, leave + 1, down ? 2 : up ? 0 : 3, 0, time);
    for (struct window *w = from && from != common ? from->parent : NULL; w && w != common; w = w->parent) tell(w, from, leave + 1, up ? 1 : 4, 0, time);
    struct window *path[64];
    int n = 0;
    for (struct window *w = to && to != common ? to->parent : NULL; w && w != common && n < 64; w = w->parent) path[n++] = w;
    while (n--) tell(path[n], to, leave, down ? 1 : 4, 0, time);
    if (to) tell(to, NULL, leave, up ? 2 : down ? 0 : 3, 0, time);
}
static void tell_cross(struct window *w, struct window *source, int type, int detail, int mode, uint32_t time) { cross(w, source, type, detail, mode, time); }
static void tell_focus(struct window *w, struct window *source, int type, int detail, int mode, uint32_t time) { if (w != root) focused(w, type, detail); }

static void set_focus(struct window *w) {
    if (w == focus) return;
    struct window *was = focus, *top_was = was ? top_of(was) : NULL, *top = w ? top_of(w) : NULL;
    focus = w;
    walk(was, w, tell_focus, FocusIn, now_ms());
    if (top_was != top) {
        change_property(root, atom("_NET_ACTIVE_WINDOW"), 33, 32, 0, &(uint32_t){top ? top->d.thing.id : 0}, 1);
        for (int i = 0; i < 2; i++) {
            struct window *of = i ? top : top_was;
            if (!of || !of->managed || !of->mapped) continue;
            struct property *p = property(of, atom("_NET_WM_STATE"));
            uint32_t all[8], focused_atom = atom("_NET_WM_STATE_FOCUSED");
            size_t n = 0;
            for (size_t k = 0; p && k + 4 <= p->size && n < 7; k += 4) if (get32(p->data + k) != focused_atom) all[n++] = get32(p->data + k);
            if (i) all[n++] = focused_atom;
            change_property(of, atom("_NET_WM_STATE"), 4, 32, 0, all, n);
        }
    }
}
// The Mac gave a window the keyboard. What the program gets is as a window manager does it.
void focus_top(struct window *w) {
    if (!w) {
        // Keys that are down go up elsewhere.
        for (int code = 8; code < 256; code++) if (keys[code >> 3] >> (code & 7) & 1) input_event(&(struct ui_event){.kind = UI_KEY, .code = code, .locks = (state & 2) != 0});
        set_focus(NULL);
        input_look();
        return;
    }
    if (w->parent != root || w->override) return;
    raise_window(w);
    const struct property *hints = property(w, 35), *protocols = property(w, atom("WM_PROTOCOLS"));
    bool takes = !hints || hints->size < 8 || !(get32(hints->data) & 1) || get32(hints->data + 4);
    if (takes && !(focus && top_of(focus) == w)) set_focus(w);
    for (size_t i = 0; protocols && i + 4 <= protocols->size; i += 4) if (get32(protocols->data + i) == atom("WM_TAKE_FOCUS") && w->d.thing.owner) {
        uint8_t e[32] = {33 | 0x80, 32};
        set32(e + 4, w->d.thing.id), set32(e + 8, atom("WM_PROTOCOLS")), set32(e + 12, atom("WM_TAKE_FOCUS")), set32(e + 16, now_ms());
        event(w->d.thing.owner, e);
    }
    input_look();
}

// == The pointer ==

static struct window *deepest(struct window *w, int x, int y) {
    // x and y are in w.
    for (struct window *c = w->top; c; c = c->below) {
        int in_x = x - c->x - c->border, in_y = y - c->y - c->border;
        if (c->mapped && in_x >= 0 && in_y >= 0 && in_x < c->d.width && in_y < c->d.height) return deepest(c, in_x, in_y);
    }
    return w;
}
static bool is_hidden(void) { for (int i = 0; i < 32; i++) if (hidden[i].count > 0) return true; return false; }
static void show_cursor(void) {
    static struct ui_cursor *last;
    static size_t last_size;
    static const struct ui_cursor none = {CURSOR_NONE}, arrow = {68};
    const struct ui_cursor *look = &arrow;
    uint32_t id = mouse.on && mouse.cursor ? mouse.cursor : 0;
    for (struct window *w = pointed; w && !id; w = w->parent) id = w->cursor;
    struct cursor *k = id ? thing(id, CURSOR) : NULL;
    if (k) look = k->look;
    if (is_hidden()) look = &none;
    // A game that took the mouse and shows no cursor wants to know how far it moves, also at the edge of the screen.
    bool capture = look->kind == CURSOR_NONE && mouse.on && !mouse.implicit && focus;
    if (capture != captured) ui_capture(captured = capture);
    size_t size = sizeof *look + (look->kind == CURSOR_PICTURE ? (size_t)look->width * (size_t)look->height * 4 : 0);
    if (last && size == last_size && !memcmp(last, look, size)) return;
    last = realloc(last, size), last_size = size;
    memcpy(last, look, size);
    ui_cursor(look);
}
static void point(struct window *w, uint32_t time) {
    if (w == pointed) return;
    struct window *was = pointed;
    pointed = w;
    walk(was, w, tell_cross, EnterNotify, time);
}
static struct window *under(uint32_t id) {
    struct window *top = id && id != ~0u ? window_of(id) : NULL;
    if (top && top->mapped && top->parent == root) return deepest(top, pointer_x - top->x - top->border, pointer_y - top->y - top->border);
    return id == ~0u ? deepest(root, pointer_x, pointer_y) : root;
}
void input_look(void) {
    if (!root || !pointed) return;
    struct window *top = top_of(pointed);
    if (top && top->mapped) point(under(top->d.thing.id), now_ms());
    show_cursor();
}
static void confine(void) {
    struct window *w = mouse.on && mouse.confine ? window_of(mouse.confine) : captured && mouse.window ? mouse.window : root;
    int x = 0, y = 0;
    if (!w) w = root;
    place(w, &x, &y);
    if (pointer_x < x) pointer_x = x;
    if (pointer_y < y) pointer_y = y;
    if (pointer_x >= x + w->d.width) pointer_x = x + w->d.width - 1;
    if (pointer_y >= y + w->d.height) pointer_y = y + w->d.height - 1;
}
static bool grabbed_by_press(struct window *of, bool key, int detail, uint32_t time) {
    // The outermost window's grab comes first.
    struct window *path[64];
    int n = 0;
    for (struct window *w = of; w && n < 64; w = w->parent) path[n++] = w;
    while (n--) for (struct grab *g = path[n]->grabs; g; g = g->next) {
        if (g->key != key || (g->detail && g->detail != detail) || (g->modifiers != 0x8000 && g->modifiers != (state & 0xFF))) continue;
        *(key ? &keyboard : &mouse) = (struct active){.client = g->client, .window = path[n], .events = key ? 3 : g->events, .cursor = g->cursor, .confine = g->confine, .on = true, .owner = g->owner_events, .implicit = true};
        core(g->client, path[n], of, key ? KeyPress : ButtonPress, detail, 0, time);
        return true;
    }
    return false;
}
static void press(int button, bool down, uint32_t time) {
    raw(down ? XI_RawButtonPress : XI_RawButtonRelease, button, 0, 0, time);
    uint32_t bit = button <= 5 ? 0x80u << button : 0;
    if (down) {
        if (mouse.on || !grabbed_by_press(pointed, false, button, time)) send_input(ButtonPress, button, time, 0);
        state |= bit;
    } else {
        send_input(ButtonRelease, button, time, 0);
        state &= ~bit;
        if (mouse.on && mouse.implicit && !(state & 0x1F00)) { mouse.on = false; input_look(); }
    }
}

static uint32_t modifier_of(int code) {
    switch (code) {
    case 50: case 62: return 1;
    case 37: case 105: return 4;
    case 64: return 8;
    case 133: case 134: return 64;
    case 108: return 128;
    default: return 0;
    }
}
static void key(int code, bool down, bool again, uint32_t time) {
    if (code < 8 || code > 255) return;
    bool was = keys[code >> 3] >> (code & 7) & 1;
    if (!down && !was) return;
    if (!again) raw(down ? XI_RawKeyPress : XI_RawKeyRelease, code, 0, 0, time);
    // One that is held goes up and down again for programs, with the same time.
    if (again && was) send_input(KeyRelease, code, time, 0);
    if (down) keys[code >> 3] |= (uint8_t)(1 << (code & 7)); else keys[code >> 3] &= (uint8_t)~(1 << (code & 7));
    if (!down || keyboard.on || !key_window() || !grabbed_by_press(key_window(), true, code, time)) send_input(down ? KeyPress : KeyRelease, code, time, again ? 1 << 16 : 0);
    if (down) state |= modifier_of(code); else state &= ~modifier_of(code);
    if (!down && keyboard.on && keyboard.implicit) keyboard.on = false;
}

void input_event(const struct ui_event *e) {
    uint32_t time = now_ms();
    if (e->kind == UI_KEY || e->kind == UI_BUTTON) state = (state & ~2u) | (e->locks & 1 ? 2 : 0);
    switch (e->kind) {
    case UI_KEY: key(e->code, e->down, e->on, time); break;
    case UI_MOTION:
        if (captured) pointer_x += (int)e->dx, pointer_y += (int)e->dy; else pointer_x = e->x, pointer_y = e->y;
        confine();
        if (e->dx || e->dy) raw(XI_RawMotion, 0, e->dx, e->dy, time);
        point(captured && mouse.window ? under(top_of(mouse.window) ? top_of(mouse.window)->d.thing.id : 0) : under(e->id), time);
        send_input(MotionNotify, 0, time, 0);
        show_cursor();
        break;
    case UI_LEFT: if (!mouse.on) { point(root, time); show_cursor(); } break;
    case UI_BUTTON:
        if (!captured && e->id != ~0u) { pointer_x = e->x, pointer_y = e->y; if (!mouse.on) point(under(e->id), time); }
        press(e->code, e->down, time);
        break;
    case UI_WHEEL:
        // Whole steps, as the buttons that a wheel is. What the fingers do on a trackpad adds up.
        wheel_x += e->dx, wheel_y += e->dy;
        for (; wheel_y >= 1; wheel_y--) press(4, true, time), press(4, false, time);
        for (; wheel_y <= -1; wheel_y++) press(5, true, time), press(5, false, time);
        for (; wheel_x >= 1; wheel_x--) press(6, true, time), press(6, false, time);
        for (; wheel_x <= -1; wheel_x++) press(7, true, time), press(7, false, time);
        break;
    default: break;
    }
}
void input_fake(int kind, int detail, int x, int y, bool relative) {
    if (kind == KeyPress || kind == KeyRelease) key(detail, kind == KeyPress, false, now_ms());
    else if (kind == ButtonPress || kind == ButtonRelease) press(detail, kind == ButtonPress, now_ms());
    else if (kind == MotionNotify) {
        struct ui_event e = {.kind = UI_MOTION, .id = ~0u, .x = relative ? pointer_x + x : x, .y = relative ? pointer_y + y : y};
        e.dx = e.x - pointer_x, e.dy = e.y - pointer_y;
        input_event(&e);
    }
}
void input_window_gone(struct window *w) {
    if (mouse.on && mouse.window && !viewable(mouse.window)) mouse.on = false;
    if (keyboard.on && keyboard.window && !viewable(keyboard.window)) keyboard.on = false;
    if (mouse.window == w) mouse = (struct active){0};
    if (keyboard.window == w) keyboard = (struct active){0};
    if (focus && has(w, focus)) {
        // The window that it was in has it, if that is there.
        struct window *next = w->parent && w->parent != root && viewable(w->parent) ? w->parent : NULL;
        set_focus(next);
    }
    if (pointed && has(w, pointed)) { pointed = root; if (w->parent && w->parent != root) point(w->parent, now_ms()); show_cursor(); }
}
void input_client_gone(struct client *c) {
    if (mouse.client == c) mouse = (struct active){0};
    if (keyboard.client == c) keyboard = (struct active){0};
    for (int i = 0; i < 32; i++) if (hidden[i].client == c) hidden[i].client = NULL, hidden[i].count = 0;
    show_cursor();
}
void input_hide(struct client *c, bool on) {
    int at = -1;
    for (int i = 0; i < 32; i++) if (hidden[i].client == c) at = i;
    for (int i = 0; i < 32 && at < 0; i++) if (!hidden[i].client) at = i, hidden[i].client = c;
    if (at >= 0) hidden[at].count += on ? 1 : hidden[at].count > 0 ? -1 : 0;
    show_cursor();
}

// == Requests ==

#define NEED(n) do { if (size < (size_t)(n)) return BadLength; } while (0)
#define WINDOW_AT(o) ({ struct window *w_ = window_of(get32(r + (o))); if (!w_) return BadWindow; w_; })

static int grab_now(struct active *g, struct client *c, struct window *w, struct active how) {
    // 1 taken by another, 3 the window isn't to be seen.
    if (g->on && g->client != c) return 1;
    if (!viewable(w)) return 3;
    *g = how;
    g->client = c, g->window = w, g->on = true;
    if (g == &mouse) show_cursor();
    return 0;
}
static void add_grab(struct window *w, struct client *c, struct grab how) {
    struct grab **p = &w->grabs;
    while (*p && !((*p)->client == c && (*p)->key == how.key && (*p)->detail == how.detail && (*p)->modifiers == how.modifiers)) p = &(*p)->next;
    struct grab *g = *p ? *p : calloc(1, sizeof *g), *next = *p ? g->next : NULL;
    *g = how;
    g->client = c, g->next = next;
    *p = g;
}
static void remove_grabs(struct window *w, struct client *c, bool key, int detail, int modifiers) {
    for (struct grab **p = &w->grabs; *p;) {
        struct grab *g = *p;
        if (g->client == c && g->key == key && (!detail || g->detail == detail) && (modifiers == 0x8000 || g->modifiers == modifiers)) { *p = g->next; free(g); }
        else p = &g->next;
    }
}
static void warp(int x, int y) {
    int dx = x - pointer_x, dy = y - pointer_y;
    if (!dx && !dy) return;
    // The programs' own move is an event as any other, but the mouse didn't move.
    pointer_x = x, pointer_y = y;
    confine();
    if (!captured) ui_warp(pointer_x, pointer_y);
    point(under(~0u), now_ms());
    send_input(MotionNotify, 0, now_ms(), 0);
}
static void warp_request(struct window *from, struct window *to, int sx, int sy, int sw, int sh, int dx, int dy) {
    int x, y;
    if (from) {
        place(from, &x, &y);
        int px = pointer_x - x - sx, py = pointer_y - y - sy;
        if (px < 0 || py < 0 || (sw && px >= sw) || (sh && py >= sh)) return;
    }
    if (!to) { warp(pointer_x + dx, pointer_y + dy); return; }
    place(to, &x, &y);
    warp(x + dx, y + dy);
}
static void focus_request(uint32_t id, struct window *w) {
    if (id > 1) {
        struct window *top = top_of(w);
        if (top && (!focus || top_of(focus) != top)) ui_activate(top->d.thing.id);
    }
    // Without a window in front the Mac says when one of them has the keyboard.
    if (id == 1) { if (focus) set_focus(root); }
    else if (id == 0) set_focus(NULL);
    else if (focus || desktop_hidden) set_focus(w);
}

int input_request(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0};
    switch (r[0]) {
    case 26:
        NEED(24);
        a[1] = (uint8_t)grab_now(&mouse, c, WINDOW_AT(4), (struct active){.events = get16(r + 8), .owner = r[1], .confine = get32(r + 12), .cursor = get32(r + 16)});
        answer(c, a, NULL, 0);
        return 0;
    case 27: if (mouse.client == c) { mouse = (struct active){0}; input_look(); } return 0;
    case 28:
        NEED(24);
        add_grab(WINDOW_AT(4), c, (struct grab){.events = get16(r + 8), .owner_events = r[1], .confine = get32(r + 12), .cursor = get32(r + 16), .detail = r[20], .modifiers = get16(r + 22)});
        return 0;
    case 29: NEED(12); remove_grabs(WINDOW_AT(4), c, false, r[1], get16(r + 8)); return 0;
    case 30: NEED(16); if (mouse.on && mouse.client == c) mouse.cursor = get32(r + 4), mouse.events = get16(r + 12), show_cursor(); return 0;
    case 31: NEED(16); a[1] = (uint8_t)grab_now(&keyboard, c, WINDOW_AT(4), (struct active){.events = 3, .owner = r[1]}); answer(c, a, NULL, 0); return 0;
    case 32: if (keyboard.client == c) keyboard = (struct active){0}; return 0;
    case 33: NEED(16); add_grab(WINDOW_AT(4), c, (struct grab){.key = true, .owner_events = r[1], .modifiers = get16(r + 8), .detail = r[10]}); return 0;
    case 34: NEED(12); remove_grabs(WINDOW_AT(4), c, true, r[1], get16(r + 8)); return 0;
    case 35: return 0;          // nothing waits for it here
    case 38: {
        NEED(8);
        struct window *w = WINDOW_AT(4);
        int x, y;
        place(w, &x, &y);
        a[1] = 1;
        struct window *child = pointed;
        while (child && child->parent != w) child = child->parent;
        set32(a + 8, root->d.thing.id), set32(a + 12, child ? child->d.thing.id : 0), set16(a + 16, (uint32_t)pointer_x), set16(a + 18, (uint32_t)pointer_y);
        set16(a + 20, (uint32_t)(pointer_x - x)), set16(a + 22, (uint32_t)(pointer_y - y)), set16(a + 24, state);
        answer(c, a, NULL, 0);
        return 0;
    }
    case 39: answer(c, a, NULL, 0); return 0;
    case 41: {
        NEED(24);
        uint32_t from = get32(r + 4), to = get32(r + 8);
        warp_request(from ? WINDOW_AT(4) : NULL, to ? WINDOW_AT(8) : NULL, get16s(r + 12), get16s(r + 14), get16(r + 16), get16(r + 18), get16s(r + 20), get16s(r + 22));
        return 0;
    }
    case 42: { NEED(12); uint32_t id = get32(r + 4); struct window *w = id > 1 ? WINDOW_AT(4) : NULL; if (w && !viewable(w)) return BadMatch; focus_request(id, w); return 0; }
    case 43: a[1] = 1; set32(a + 8, !focus ? 0 : focus == root ? 1 : focus->d.thing.id); answer(c, a, NULL, 0); return 0;
    case 44: { uint8_t all[8]; memcpy(a + 8, keys, 24), memcpy(all, keys + 24, 8); answer(c, a, all, 8); return 0; }
    case 100: {
        NEED(8);
        int n = r[1], first = r[4], per = r[5];
        NEED(8 + (size_t)n * (size_t)per * 4);
        if (!syms) syms = calloc(256, sizeof *syms), keyboard_syms(syms);
        for (int i = 0; i < n && first + i < 256; i++) for (int k = 0; k < per && k < 4; k++) syms[first + i][k] = get32(r + 8 + (i * per + k) * 4);
        uint8_t e[32] = {34};
        e[4] = 1, e[5] = (uint8_t)first, e[6] = (uint8_t)n;
        for (struct client *o = clients; o; o = o->next) if (o->ready) event(o, e);
        return 0;
    }
    case 101: {
        NEED(8);
        int first = r[4], n = r[5];
        if (first < 8 || first + n > 256) { bad_value = (uint32_t)n; return BadValue; }
        if (!syms) syms = calloc(256, sizeof *syms), keyboard_syms(syms);
        a[1] = 4;
        answer(c, a, syms[first], (size_t)n * 16);
        return 0;
    }
    case 102: case 105: return 0;
    case 103: { uint8_t more[20]; a[1] = 1; a[12] = 50, a[13] = 50, set16(a + 14, 400), set16(a + 16, 100); memset(a + 20, 0xFF, 12), memset(more, 0xFF, 20); answer(c, a, more, 20); return 0; }
    case 106: set16(a + 8, 1), set16(a + 10, 1), set16(a + 12, 1); answer(c, a, NULL, 0); return 0;
    case 116: case 118: answer(c, a, NULL, 0); return 0;
    case 117: { uint8_t all[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9}; a[1] = 9; answer(c, a, all, 9); return 0; }
    case 119: {
        static const uint8_t all[16] = {50, 62, 66, 0, 37, 105, 64, 0, 77, 0, 0, 0, 133, 134, 108, 0};
        a[1] = 2;
        answer(c, a, all, 16);
        return 0;
    }
    }
    return -1;
}

// A device as XIQueryDevice tells of it.
static size_t put_device(uint8_t *at, int id, const char *name, int use, int with, bool is_keyboard) {
    uint8_t *start = at, *classes;
    size_t n = strlen(name);
    memset(at, 0, 1500);
    set16(at, (uint32_t)id), set16(at + 2, (uint32_t)use), set16(at + 4, (uint32_t)with), set16(at + 6, is_keyboard ? 1 : 3), set16(at + 8, (uint32_t)n), at[10] = 1;
    memcpy(at + 12, name, n);
    classes = at += 12 + (n + 3) / 4 * 4;
    if (is_keyboard) {
        set16(at, 0), set16(at + 2, 2 + 248), set16(at + 4, (uint32_t)(use == 2 ? 5 : id)), set16(at + 6, 248);
        for (int i = 0; i < 248; i++) set32(at + 8 + i * 4, (uint32_t)i + 8);
        at += 8 + 248 * 4;
        return (size_t)(at - start);
    }
    static const char *const labels[] = {"Button Left", "Button Middle", "Button Right", "Button Wheel Up", "Button Wheel Down", "Button Horiz Wheel Left", "Button Horiz Wheel Right", "Button Side", "Button Extra"};
    set16(at, 1), set16(at + 2, 2 + 1 + 9), set16(at + 4, 4), set16(at + 6, 9), set32(at + 8, (state >> 8 & 0x1F) << 1);
    for (int i = 0; i < 9; i++) set32(at + 12 + i * 4, atom(labels[i]));
    at += 12 + 36;
    for (int i = 0; i < 2; i++, at += 44) {
        set16(at, 2), set16(at + 2, 11), set16(at + 4, 4), set16(at + 6, (uint32_t)i), set32(at + 8, atom(i ? "Rel Y" : "Rel X"));
        set32(at + 12, ~0u), set32(at + 20, ~0u);       // from -1 to -1: any
        set32(at + 28, (uint32_t)(i ? pointer_y : pointer_x)), at[40] = 0;
    }
    (void)classes;
    return (size_t)(at - start);
}

int xi_request(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0}, more[7000];
    a[1] = r[1];
    switch (r[1]) {
    case 1: set16(a + 8, 2), set16(a + 10, 2), a[12] = 1; answer(c, a, NULL, 0); return 0;
    case 2: answer(c, a, NULL, 0); return 0;
    case 40: {
        NEED(12);
        struct window *w = WINDOW_AT(4), *child = pointed;
        int x, y;
        place(w, &x, &y);
        while (child && child->parent != w) child = child->parent;
        memset(more, 0, 28);
        set32(a + 8, root->d.thing.id), set32(a + 12, child ? child->d.thing.id : 0), set_fp(a + 16, pointer_x), set_fp(a + 20, pointer_y), set_fp(a + 24, pointer_x - x), set_fp(a + 28, pointer_y - y);
        more[0] = 1, set16(more + 2, 1), set32(more + 4, state & 0xFD), set32(more + 12, state & 2), set32(more + 16, state & 0xFF), set32(more + 24, (state >> 8 & 0x1F) << 1);
        answer(c, a, more, 28);
        return 0;
    }
    case 41: {
        NEED(36);
        uint32_t from = get32(r + 4), to = get32(r + 8);
        warp_request(from ? WINDOW_AT(4) : NULL, to ? WINDOW_AT(8) : NULL, (int32_t)get32(r + 12) >> 16, (int32_t)get32(r + 16) >> 16, get16(r + 20), get16(r + 22), (int32_t)get32(r + 24) >> 16, (int32_t)get32(r + 28) >> 16);
        return 0;
    }
    case 42: { NEED(16); struct window *w = WINDOW_AT(4); w->cursor = get32(r + 8); input_look(); return 0; }
    case 43: case 44: case 53: case 57: case 58: case 61: return 0;
    case 45: a[8] = 1, set16(a + 10, POINTER); answer(c, a, NULL, 0); return 0;
    case 46: {
        NEED(12);
        struct window *w = WINDOW_AT(4);
        const uint8_t *at = r + 12, *end = r + size;
        for (int n = get16(r + 8); n--;) {
            if (at + 4 > end) return BadLength;
            uint32_t device = get16(at), words = get16(at + 2);
            if (at + 4 + words * 4 > end) return BadLength;
            struct xi_mask **p = &w->xi;
            while (*p && ((*p)->client != c || (*p)->device != device)) p = &(*p)->next;
            uint8_t bits[8] = {0}, any = 0;
            memcpy(bits, at + 4, words > 2 ? 8 : words * 4);
            for (int i = 0; i < 8; i++) any |= bits[i];
            if (!any) { if (*p) { struct xi_mask *m = *p; *p = m->next; free(m); } }
            else {
                if (!*p) *p = calloc(1, sizeof **p), (*p)->client = c, (*p)->device = (uint16_t)device;
                memcpy((*p)->bits, bits, 8);
            }
            at += 4 + words * 4;
        }
        return 0;
    }
    case 47: NEED(8); set16(a + 8, 2), set16(a + 10, get16(r + 4) == 2 && get16(r + 6) < 2 ? get16(r + 6) : 2); answer(c, a, NULL, 0); return 0;
    case 48: {
        NEED(8);
        int which = get16(r + 4), n = 0;
        uint8_t *at = more;
        if (which <= 2) at += put_device(at, 2, "Virtual core pointer", 1, 3, false), n++;
        if (which <= 1 || which == 3) at += put_device(at, 3, "Virtual core keyboard", 2, 2, true), n++;
        if (!which || which == 4) at += put_device(at, 4, "Mac mouse", 3, 2, false), n++;
        if (!which || which == 5) at += put_device(at, 5, "Mac keyboard", 4, 3, true), n++;
        if (!n) return ERROR_XI;
        set16(a + 8, (uint32_t)n);
        answer(c, a, more, (size_t)(at - more));
        return 0;
    }
    case 49: { NEED(16); uint32_t id = get32(r + 4); focus_request(id, id > 1 ? WINDOW_AT(4) : NULL); return 0; }
    case 50: set32(a + 8, !focus ? 0 : focus == root ? 1 : focus->d.thing.id); answer(c, a, NULL, 0); return 0;
    case 51: {
        NEED(24);
        bool key = get16(r + 16) == KEYBOARD || get16(r + 16) == 5;
        struct active how = {.owner = r[20], .cursor = get32(r + 12), .xi = true};
        size_t words = get16(r + 22);
        NEED(24 + words * 4);
        memcpy(how.bits, r + 24, words > 2 ? 8 : words * 4);
        a[8] = (uint8_t)grab_now(key ? &keyboard : &mouse, c, WINDOW_AT(4), how);
        answer(c, a, NULL, 0);
        return 0;
    }
    case 52: {
        NEED(12);
        struct active *g = get16(r + 8) == KEYBOARD || get16(r + 8) == 5 ? &keyboard : &mouse;
        if (g->client == c) { *g = (struct active){0}; input_look(); }
        return 0;
    }
    case 54: answer(c, a, NULL, 0); return 0;           // passive grabs are for window managers: all succeed and none is in force
    case 55: return 0;
    case 56: case 59: answer(c, a, NULL, 0); return 0;
    case 60: {
        NEED(8);
        size_t n = 0;
        int count = 0;
        for (struct xi_mask *m = WINDOW_AT(4)->xi; m && n < 6000; m = m->next) if (m->client == c) set16(more + n, m->device), set16(more + n + 2, 2), memcpy(more + n + 4, m->bits, 8), n += 12, count++;
        set16(a + 8, (uint32_t)count);
        answer(c, a, more, n);
        return 0;
    }
    }
    return BadRequest;
}
