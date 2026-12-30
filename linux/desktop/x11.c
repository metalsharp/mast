// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The X server: its clients, windows, properties and selections, and what a window manager does, since the Mac's windows are the
// frames of the program's. Every window has its own pixels, so nothing that a program drew is lost when another covers it.
#include <errno.h>
#include <fcntl.h>
#include <mach/mach_time.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>
#include "x11.h"

struct window *root;
struct client *clients;
struct ui_screen screens[8];
int screen_count;
uint32_t bad_value;
static struct window *manager;          // the window by which programs see that there is a window manager
static struct client *alone;            // who has grabbed the server
static const char *frames_service;
static struct mask *randr_masks;        // who hears of changes of the screens
static int told[2];                     // a pipe with the events of the Mac's windows

// == Numbers and names ==

#define BUCKETS 4096
static struct thing *things[BUCKETS];
static struct thing **bucket(uint32_t id) { return &things[(id ^ id >> 12) % BUCKETS]; }
static struct thing *any_thing(uint32_t id) {
    struct thing *t = *bucket(id);
    while (t && t->id != id) t = t->next;
    return t;
}
void *thing(uint32_t id, enum kind kind) {
    struct thing *t = any_thing(id);
    if (t && t->kind == kind) return t;
    bad_value = id;
    return NULL;
}
void add_thing(struct thing *t, uint32_t id, enum kind kind, struct client *owner) {
    *t = (struct thing){id, kind, owner, *bucket(id)};
    *bucket(id) = t;
}
void remove_thing(struct thing *t) {
    for (struct thing **p = bucket(t->id); *p; p = &(*p)->next) if (*p == t) { *p = t->next; return; }
}
struct drawable *drawable(uint32_t id) {
    struct thing *t = any_thing(id);
    if (t && (t->kind == WINDOW || t->kind == PIXMAP)) return (struct drawable *)t;
    bad_value = id;
    return NULL;
}
struct window *window_of(uint32_t id) { return thing(id, WINDOW); }

static const char first_atoms[] =
    "PRIMARY\0SECONDARY\0ARC\0ATOM\0BITMAP\0CARDINAL\0COLORMAP\0CURSOR\0CUT_BUFFER0\0CUT_BUFFER1\0CUT_BUFFER2\0CUT_BUFFER3\0CUT_BUFFER4\0"
    "CUT_BUFFER5\0CUT_BUFFER6\0CUT_BUFFER7\0DRAWABLE\0FONT\0INTEGER\0PIXMAP\0POINT\0RECTANGLE\0RESOURCE_MANAGER\0RGB_COLOR_MAP\0"
    "RGB_BEST_MAP\0RGB_BLUE_MAP\0RGB_DEFAULT_MAP\0RGB_GRAY_MAP\0RGB_GREEN_MAP\0RGB_RED_MAP\0STRING\0VISUALID\0WINDOW\0WM_COMMAND\0"
    "WM_HINTS\0WM_CLIENT_MACHINE\0WM_ICON_NAME\0WM_ICON_SIZE\0WM_NAME\0WM_NORMAL_HINTS\0WM_SIZE_HINTS\0WM_ZOOM_HINTS\0MIN_SPACE\0"
    "NORM_SPACE\0MAX_SPACE\0END_SPACE\0SUPERSCRIPT_X\0SUPERSCRIPT_Y\0SUBSCRIPT_X\0SUBSCRIPT_Y\0UNDERLINE_POSITION\0UNDERLINE_THICKNESS\0"
    "STRIKEOUT_ASCENT\0STRIKEOUT_DESCENT\0ITALIC_ANGLE\0X_HEIGHT\0QUAD_WIDTH\0WEIGHT\0POINT_SIZE\0RESOLUTION\0COPYRIGHT\0NOTICE\0"
    "FONT_NAME\0FAMILY_NAME\0FULL_NAME\0CAP_HEIGHT\0WM_CLASS\0WM_TRANSIENT_FOR\0";
enum { A_PRIMARY = 1, A_ATOM = 4, A_CARDINAL = 6, A_STRING = 31, A_WINDOW = 33, A_WM_HINTS = 35, A_WM_NAME = 39, A_NORMAL_HINTS = 40, A_WM_CLASS = 67, A_TRANSIENT = 68 };
static char **atoms;
static uint32_t atom_count;
static uint32_t atom_find(const char *name, size_t size, bool make) {
    for (uint32_t i = 1; i <= atom_count; i++) if (strlen(atoms[i]) == size && !memcmp(atoms[i], name, size)) return i;
    if (!make) return 0;
    atoms = realloc(atoms, (atom_count + 2) * sizeof *atoms);
    atoms[++atom_count] = strndup(name, size);
    return atom_count;
}
uint32_t atom(const char *name) { return atom_find(name, strlen(name), true); }
const char *atom_name(uint32_t a) { return a && a <= atom_count ? atoms[a] : NULL; }
// One that is looked for often.
#define ATOM(name) ({ static uint32_t a; if (!a) a = atom(name); a; })

// == Clients ==

uint32_t now_ms(void) { return (uint32_t)(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000) | 1; }

static void flush(struct client *c) {
    size_t at = 0;
    while (at < c->out_size) {
        ssize_t n = write(c->fd, c->out + at, c->out_size - at);
        if (n > 0) at += (size_t)n;
        else if (n < 0 && errno == EINTR) continue;
        else { if (n < 0 && errno != EAGAIN) c->gone = true; break; }
    }
    if (c->gone) at = c->out_size;
    memmove(c->out, c->out + at, c->out_size - at);
    c->out_size -= at;
}
void put(struct client *c, const void *data, size_t size) {
    if (c->gone) return;
    if (c->out_size + size > c->out_room) {
        // Who doesn't read what it asked for goes.
        if (c->out_size > 256 << 20) { c->gone = true; return; }
        c->out_room = (c->out_size + size) * 2;
        c->out = realloc(c->out, c->out_room);
    }
    memcpy(c->out + c->out_size, data, size);
    c->out_size += size;
}
void answer(struct client *c, uint8_t *head, const void *more, size_t size) {
    static const uint8_t zeros[4];
    head[0] = 1;
    set16(head + 2, c->sequence);
    set32(head + 4, (uint32_t)(size + 3) / 4);
    put(c, head, 32);
    if (size) put(c, more, size);
    if (size & 3) put(c, zeros, 4 - (size & 3));
}
void event(struct client *c, uint8_t *e) {
    // KeymapNotify alone has no sequence.
    if ((e[0] & 0x7F) != 11) set16(e + 2, c->sequence);
    put(c, e, 32);
}
void event_long(struct client *c, uint8_t *e, size_t size) {
    set16(e + 2, c->sequence);
    set32(e + 4, (uint32_t)(size - 32) / 4);
    put(c, e, size);
}
static void error(struct client *c, int code, int major, int minor) {
    uint8_t e[32] = {0, (uint8_t)code};
    set16(e + 2, c->sequence);
    set32(e + 4, bad_value);
    set16(e + 8, (uint32_t)minor);
    e[10] = (uint8_t)major;
    put(c, e, 32);
}

struct region { struct thing thing; size_t count; uint8_t *rectangles; };

// == Windows ==

bool viewable(const struct window *w) {
    for (; w; w = w->parent) {
        if (!w->mapped) return false;
        if (w == root) return true;
    }
    return false;
}
struct window *top_of(struct window *w) {
    while (w && w->parent && w->parent != root) w = w->parent;
    return w && w->parent ? w : NULL;
}
void place(const struct window *w, int *x, int *y) {
    *x = *y = 0;
    for (; w && w != root; w = w->parent) *x += w->x + w->border, *y += w->y + w->border;
}
void damaged(struct window *w) { if ((w = top_of(w))) w->dirty = true; }

void send_masked(struct window *w, uint32_t mask, uint8_t *e) {
    for (struct mask *m = w->masks; m; m = m->next) if (m->events & mask) event(m->client, e);
}
enum { StructureNotify = 1 << 17, SubstructureNotify = 1 << 19, SubstructureRedirect = 1 << 20, FocusChange = 1 << 21, PropertyChange = 1 << 22, ExposureMask = 1 << 15, VisibilityChange = 1 << 16, ResizeRedirect = 1 << 18 };
// To the window itself and its parent, each of which the event names first.
static void structure(struct window *w, uint8_t *e) {
    set32(e + 4, w->d.thing.id);
    send_masked(w, StructureNotify, e);
    if (!w->parent) return;
    set32(e + 4, w->parent->d.thing.id);
    send_masked(w->parent, SubstructureNotify, e);
}
static void tell_configured(struct window *w) {
    uint8_t e[32] = {22};
    set32(e + 8, w->d.thing.id);
    set32(e + 12, w->below ? w->below->d.thing.id : 0);
    set16(e + 16, (uint32_t)w->x), set16(e + 18, (uint32_t)w->y);
    set16(e + 20, (uint32_t)w->d.width), set16(e + 22, (uint32_t)w->d.height), set16(e + 24, (uint32_t)w->border);
    e[26] = w->override;
    structure(w, e);
}
// As a window manager says where a window with a frame is.
static void tell_place(struct window *w) {
    uint8_t e[32] = {22 | 0x80};
    set32(e + 4, w->d.thing.id), set32(e + 8, w->d.thing.id);
    set16(e + 16, (uint32_t)w->x), set16(e + 18, (uint32_t)w->y);
    set16(e + 20, (uint32_t)w->d.width), set16(e + 22, (uint32_t)w->d.height);
    send_masked(w, StructureNotify, e);
}
static void expose(struct window *w, int x, int y, int width, int height) {
    if (w->input_only || width <= 0 || height <= 0) return;
    uint8_t e[32] = {12};
    set32(e + 4, w->d.thing.id);
    set16(e + 8, (uint32_t)x), set16(e + 10, (uint32_t)y), set16(e + 12, (uint32_t)width), set16(e + 14, (uint32_t)height);
    send_masked(w, ExposureMask, e);
}
// It and what is in it can be seen from now on.
static void appears(struct window *w) {
    if (!w->mapped) return;
    if (!w->input_only) {
        clear(w, 0, 0, w->d.width, w->d.height);
        uint8_t e[32] = {15};
        set32(e + 4, w->d.thing.id);
        send_masked(w, VisibilityChange, e);
        expose(w, 0, 0, w->d.width, w->d.height);
    }
    for (struct window *c = w->bottom; c; c = c->above) appears(c);
}

// The programs that draw with the GPU hear how large a window is and whether anyone sees it.
static void tell_watcher(struct client *c, struct window *w, uint32_t id) {
    uint8_t e[32] = {EVENT_FRAMES};
    set32(e + 4, id);
    if (w) {
        struct window *top = top_of(w);
        set32(e + 8, (uint32_t)w->d.width), set32(e + 12, (uint32_t)w->d.height);
        e[1] = (uint8_t)(1 | (viewable(w) && top && top->visible && !top->minimized ? 2 : 0));
    }
    event(c, e);
}
static void tell_watchers(struct window *w) {
    for (struct mask *m = w->watchers; m; m = m->next) tell_watcher(m->client, w, w->d.thing.id);
    if (w->frames) {
        struct window *top = top_of(w);
        int x = 0, y = 0;
        for (struct window *p = w; p != top && p; p = p->parent) x += p->x + p->border, y += p->y + p->border;
        if (top) ui_frames(w->frames, top->d.thing.id, x, y, viewable(w) ? w->d.width : 0, w->d.height, w != top);
    }
    for (struct window *c = w->bottom; c; c = c->above) tell_watchers(c);
}

static void link_window(struct window *w, struct window *parent, struct window *above) {
    // Above that sibling, or below all with NULL.
    w->parent = parent;
    w->below = above;
    w->above = above ? above->above : parent->bottom;
    *(w->below ? &w->below->above : &parent->bottom) = w;
    *(w->above ? &w->above->below : &parent->top) = w;
}
static void unlink_window(struct window *w) {
    *(w->below ? &w->below->above : &w->parent->bottom) = w->above;
    *(w->above ? &w->above->below : &w->parent->top) = w->below;
    w->above = w->below = NULL;
}

static void client_list(void) {
    uint32_t all[256];
    size_t n = 0;
    for (struct window *w = root->bottom; w && n < 256; w = w->above) if (w->managed && w->mapped) all[n++] = w->d.thing.id;
    change_property(root, ATOM("_NET_CLIENT_LIST"), A_WINDOW, 32, 0, all, n);
    change_property(root, ATOM("_NET_CLIENT_LIST_STACKING"), A_WINDOW, 32, 0, all, n);
}
static const struct ui_screen *screen_at(int x, int y) {
    for (int i = 0; i < screen_count; i++)
        if (x >= screens[i].x && y >= screens[i].y && x < screens[i].x + screens[i].width && y < screens[i].y + screens[i].height) return &screens[i];
    return screens;
}
static void write_state(struct window *w) {
    uint32_t all[6];
    size_t n = 0;
    if (w->full_screen) all[n++] = ATOM("_NET_WM_STATE_FULLSCREEN");
    if (w->maximized) all[n++] = ATOM("_NET_WM_STATE_MAXIMIZED_VERT"), all[n++] = ATOM("_NET_WM_STATE_MAXIMIZED_HORZ");
    if (w->above_all) all[n++] = ATOM("_NET_WM_STATE_ABOVE");
    if (w->minimized) all[n++] = ATOM("_NET_WM_STATE_HIDDEN");
    if (focus && top_of(focus) == w) all[n++] = ATOM("_NET_WM_STATE_FOCUSED");
    change_property(w, ATOM("_NET_WM_STATE"), A_ATOM, 32, 0, all, n);
    uint32_t state[2] = {w->minimized ? 3 : w->mapped ? 1 : 0, 0};
    change_property(w, ATOM("WM_STATE"), ATOM("WM_STATE"), 32, 0, state, 2);
}
// Full screen, all of the space there is, or as it was before.
static void fill(struct window *w, bool full_screen, bool maximized) {
    if (w->full_screen == full_screen && w->maximized == maximized) return;
    if (!w->full_screen && !w->maximized) w->normal_x = w->x, w->normal_y = w->y, w->normal_width = w->d.width, w->normal_height = w->d.height;
    w->full_screen = full_screen, w->maximized = maximized;
    const struct ui_screen *s = screen_at(w->x + w->d.width / 2, w->y + w->d.height / 2);
    write_state(w);
    if (full_screen) configure(w, s->x, s->y, s->width, s->height, false);
    else if (maximized) configure(w, s->work_x, s->work_y, s->work_width, s->work_height, false);
    else if (w->normal_width) configure(w, w->normal_x, w->normal_y, w->normal_width, w->normal_height, false);
    look_again(w);
    if (w->mapped) tell_place(w);
}
static bool has_atom(const struct window *w, uint32_t name, uint32_t value) {
    const struct property *p = property(w, name);
    for (size_t i = 0; p && p->format == 32 && i + 4 <= p->size; i += 4) if (get32(p->data + i) == value) return true;
    return false;
}

// What the Mac's window is to look like, from what the program said of it.
void look_again(struct window *w) {
    if (!w || w->parent != root || w->input_only) return;
    struct ui_look l = {.x = w->x, .y = w->y, .width = w->d.width, .height = w->d.height, .shown = w->mapped, .framed = w->managed, .resizable = true,
                        .closable = true, .full_screen = w->full_screen, .above = w->above_all || w->override, .passive = w->override,
                        .opaque = w->d.depth != 32, .minimized = w->minimized};
    l.framed &= !has_atom(w, ATOM("_NET_WM_WINDOW_TYPE"), ATOM("_NET_WM_WINDOW_TYPE_SPLASH")) && !has_atom(w, ATOM("_NET_WM_WINDOW_TYPE"), ATOM("_NET_WM_WINDOW_TYPE_DOCK"))
        && !w->full_screen;
    const struct property *p = property(w, ATOM("_MOTIF_WM_HINTS"));
    if (p && p->format == 32 && p->size >= 12 && get32(p->data) & 2 && !get32(p->data + 8)) l.framed = false;
    if ((p = property(w, A_NORMAL_HINTS)) && p->format == 32 && p->size >= 36) {
        uint32_t flags = get32(p->data);
        if (flags & 16) l.least_width = (int)get32(p->data + 20), l.least_height = (int)get32(p->data + 24);
        if (flags & 32) l.most_width = (int)get32(p->data + 28), l.most_height = (int)get32(p->data + 32);
        if (flags & 48 && (flags & 48) == 48 && l.least_width == l.most_width && l.least_height == l.most_height) l.resizable = false;
    }
    if ((p = property(w, A_TRANSIENT)) && p->size >= 4) {
        struct window *over = window_of(get32(p->data));
        if (over && over != w && over->parent == root) l.over = over->d.thing.id;
    }
    if (!(p = property(w, ATOM("_NET_WM_NAME")))) p = property(w, A_WM_NAME);
    if (p && p->format == 8) {
        size_t n = p->size < sizeof l.title - 1 ? p->size : sizeof l.title - 1;
        // Not in the middle of a character.
        while (n && n < p->size && (p->data[n] & 0xC0) == 0x80) n--;
        memcpy(l.title, p->data, n);
    }
    uint32_t sum = 2166136261;
    for (size_t i = 0; i < sizeof l; i++) sum = (sum ^ ((uint8_t *)&l)[i]) * 16777619;
    if (sum == w->looks) return;
    w->looks = sum;
    ui_window(w->d.thing.id, &l);
}

static void map(struct window *w) {
    if (w->mapped) return;
    struct window *top = top_of(w);
    if (w == top) {
        w->managed = !w->override && !w->input_only;
        if (w->managed) {
            // The hint for the first time that it is shown.
            const struct property *p = property(w, A_WM_HINTS);
            w->minimized = p && p->size >= 12 && get32(p->data) & 2 && get32(p->data + 8) == 3;
            p = property(w, A_NORMAL_HINTS);
            bool said = p && p->size >= 4 && get32(p->data) & 5;
            const struct ui_screen *s = screens;
            if (!w->placed && !(said && (w->x || w->y)) && !w->x && !w->y) {
                int x = s->work_x + (s->work_width - w->d.width) / 2, y = s->work_y + (s->work_height - w->d.height) / 2;
                w->x = x > s->work_x ? x : s->work_x, w->y = y > s->work_y ? y : s->work_y;
            }
            bool full = has_atom(w, ATOM("_NET_WM_STATE"), ATOM("_NET_WM_STATE_FULLSCREEN"));
            bool most = has_atom(w, ATOM("_NET_WM_STATE"), ATOM("_NET_WM_STATE_MAXIMIZED_VERT"));
            w->above_all = has_atom(w, ATOM("_NET_WM_STATE"), ATOM("_NET_WM_STATE_ABOVE"));
            if (full || most) fill(w, full, most);
        }
    }
    w->mapped = true;
    uint8_t e[32] = {19};
    set32(e + 8, w->d.thing.id);
    e[12] = w->override;
    if (w->managed) write_state(w);
    structure(w, e);
    if (w->managed) tell_place(w);
    if (viewable(w)) appears(w);
    if (w == top) {
        if (w->managed) client_list();
        w->visible = !w->input_only;
        damaged(w);
        look_again(w);
    }
    damaged(w);
    tell_watchers(w);
    input_look();
}
static void unmap(struct window *w, bool from_configure) {
    if (!w->mapped) return;
    w->mapped = false;
    uint8_t e[32] = {18};
    set32(e + 8, w->d.thing.id);
    e[12] = from_configure;
    structure(w, e);
    input_window_gone(w);
    if (w->parent == root) {
        look_again(w);
        if (w->managed) { write_state(w); client_list(); }
    }
    damaged(w);
    tell_watchers(w);
    input_look();
}
static void restack(struct window *w, struct window *above) {
    if (w == above || w->below == above) return;
    struct window *parent = w->parent;
    unlink_window(w);
    link_window(w, parent, above);
    damaged(w);
}

void raise_window(struct window *w) { if (w->parent && w != w->parent->top) restack(w, w->parent->top); }

void configure(struct window *w, int x, int y, int width, int height, bool from_mac) {
    bool moved = x != w->x || y != w->y, sized = width != w->d.width || height != w->d.height;
    if (!moved && !sized) return;
    int old_width = w->d.width, old_height = w->d.height;
    w->x = x, w->y = y;
    if (sized) {
        drawable_make(&w->d, width, height, w->d.depth);
        if (viewable(w)) {
            if (!w->bit_gravity) clear(w, 0, 0, width, height);
            else {
                clear(w, old_width, 0, width - old_width, height);
                clear(w, 0, old_height, width, height - old_height);
            }
        }
    }
    tell_configured(w);
    if (sized && viewable(w)) expose(w, 0, 0, width, height);
    if (w->parent == root) {
        w->moved |= moved;
        // The Mac's window is as it is already, and X11's is the same now.
        look_again(w);
        if (w->managed && w->mapped) tell_place(w);
    }
    damaged(w);
    if (sized || w->parent != root) tell_watchers(w);
    if (!from_mac) input_look();
}

// == Properties and selections ==

struct property *property(const struct window *w, uint32_t name) {
    struct property *p = w->properties;
    while (p && p->name != name) p = p->next;
    return p;
}
static void tell_property(struct window *w, uint32_t name, bool gone) {
    uint8_t e[32] = {28};
    set32(e + 4, w->d.thing.id), set32(e + 8, name), set32(e + 12, now_ms());
    e[16] = gone;
    send_masked(w, PropertyChange, e);
}
static void drop_property(struct window *w, uint32_t name) {
    for (struct property **p = &w->properties; *p; p = &(*p)->next) if ((*p)->name == name) {
        struct property *old = *p;
        *p = old->next;
        free(old->data);
        free(old);
        tell_property(w, name, true);
        return;
    }
}
static void pasted_part(void);
void change_property(struct window *w, uint32_t name, uint32_t type, int format, int mode, const void *data, size_t count) {
    size_t size = count * (size_t)(format / 8);
    struct property *p = property(w, name);
    if (!p) {
        p = calloc(1, sizeof *p);
        p->name = name;
        p->next = w->properties;
        w->properties = p;
        mode = 0;
    }
    if (!mode) p->type = type, p->format = format, p->size = 0;
    p->data = realloc(p->data, p->size + size + 1);
    if (mode == 1) memmove(p->data + size, p->data, p->size);
    memcpy(p->data + (mode == 1 ? 0 : p->size), data, size);
    p->size += size;
    tell_property(w, name, false);
    if (w == manager) pasted_part();
    if (w->parent != root) return;
    if (name == ATOM("_NET_WM_ICON") && w->managed && format == 32) {
        // The largest of its pictures.
        size_t best = 0, most = 0, words = p->size / 4;
        for (size_t i = 0; i + 2 < words;) {
            size_t width = get32(p->data + i * 4), height = get32(p->data + i * 4 + 4);
            if (!width || !height || width > 1024 || height > 1024 || i + 2 + width * height > words) break;
            if (width * height > most) most = width * height, best = i;
            i += 2 + width * height;
        }
        if (most) ui_icon((uint32_t *)(void *)(p->data + best * 4 + 8), (int)get32(p->data + best * 4), (int)get32(p->data + best * 4 + 4));
    }
    look_again(w);
}

static struct selection { uint32_t name, time; struct window *owner; struct client *client; struct selection *next; } *selections;
static uint64_t copies;             // of the Mac's clipboard, when it was looked at last
static uint32_t copying_type;       // INCR: the program's copy comes in parts
static uint8_t *copying;
static size_t copying_size;

static struct selection *selection(uint32_t name) {
    struct selection *s = selections;
    while (s && s->name != name) s = s->next;
    if (s) return s;
    s = calloc(1, sizeof *s);
    s->name = name;
    s->next = selections;
    return selections = s;
}
// Who copied last, a program or the Mac, has the clipboard. The Mac's text is asked for only when a program pastes it.
static void look_at_copies(void) {
    uint64_t n = ui_copies();
    if (n == copies) return;
    copies = n;
    struct selection *s = selection(ATOM("CLIPBOARD"));
    if (s->client) {
        uint8_t e[32] = {29};
        set32(e + 4, now_ms()), set32(e + 8, s->owner->d.thing.id), set32(e + 12, s->name);
        event(s->client, e);
    }
    s->client = NULL;
    s->owner = manager;
}
static void own(uint32_t name, struct window *w, struct client *c, uint32_t time);
static void ask_selection(struct selection *s, struct window *requestor, struct client *of, uint32_t target, uint32_t into, uint32_t time) {
    uint8_t e[32] = {30};
    set32(e + 4, time), set32(e + 8, s->owner->d.thing.id), set32(e + 12, requestor->d.thing.id);
    set32(e + 16, s->name), set32(e + 20, target), set32(e + 24, into);
    event(s->client, e);
}
static void tell_converted(struct client *c, uint32_t requestor, uint32_t name, uint32_t target, uint32_t into, uint32_t time) {
    uint8_t e[32] = {31};
    set32(e + 4, time), set32(e + 8, requestor), set32(e + 12, name), set32(e + 16, target), set32(e + 20, into);
    event(c, e);
}
static void convert(struct client *c, struct window *w, uint32_t name, uint32_t target, uint32_t into, uint32_t time) {
    if (name == ATOM("CLIPBOARD")) look_at_copies();
    struct selection *s = selection(name);
    if (s->client) { ask_selection(s, w, c, target, into ? into : target, time); return; }
    if (!into) into = target;
    if (s->owner == manager && s->name == ATOM("CLIPBOARD")) {
        const uint32_t text[] = {ATOM("UTF8_STRING"), ATOM("text/plain;charset=utf-8"), A_STRING, ATOM("TEXT"), ATOM("text/plain"), ATOM("TARGETS"), ATOM("TIMESTAMP")};
        if (target == text[5]) {
            change_property(w, into, A_ATOM, 32, 0, text, 7);
            tell_converted(c, w->d.thing.id, name, target, into, time);
            return;
        }
        if (target == text[6]) {
            change_property(w, into, 19, 32, 0, &(uint32_t){s->time}, 1);
            tell_converted(c, w->d.thing.id, name, target, into, time);
            return;
        }
        size_t size = 0;
        char *all = NULL;
        for (int i = 0; i < 5 && !all; i++) if (target == text[i]) all = ui_paste(&size);
        if (all) {
            change_property(w, into, target == text[3] ? text[0] : target, 8, 0, all, size);
            free(all);
            tell_converted(c, w->d.thing.id, name, target, into, time);
            return;
        }
    }
    tell_converted(c, w->d.thing.id, name, target, 0, time);
}
static void own(uint32_t name, struct window *w, struct client *c, uint32_t time) {
    struct selection *s = selection(name);
    if (s->client && s->client != c) {
        uint8_t e[32] = {29};
        set32(e + 4, time), set32(e + 8, s->owner->d.thing.id), set32(e + 12, name);
        event(s->client, e);
    }
    s->owner = w, s->client = w ? c : NULL, s->time = time;
    // XFIXES: who wants to know that something was copied.
    for (struct mask *m = root->watchers; m; m = m->next) if (m->events == name) {
        uint8_t e[32] = {EVENT_FIXES};
        set32(e + 4, root->d.thing.id), set32(e + 8, w ? w->d.thing.id : 0), set32(e + 12, name), set32(e + 16, time), set32(e + 20, time);
        event(m->client, e);
    }
    // The Mac's programs can paste it.
    if (w && c && name == ATOM("CLIPBOARD")) {
        copying_type = 0;
        ask_selection(s, manager, c, ATOM("UTF8_STRING"), ATOM("MAST_COPIED"), time);
    }
}
static void copied(void) {
    ui_copy((char *)copying, copying_size);
    copies = ui_copies();
    free(copying);
    copying = NULL, copying_size = 0, copying_type = 0;
}
static void pasted_part(void) {
    struct property *p = property(manager, ATOM("MAST_COPIED"));
    if (!p || !copying_type) return;
    size_t size = p->size;
    if (size && copying_size + size < 64 << 20) {
        copying = realloc(copying, copying_size + size);
        memcpy(copying + copying_size, p->data, size);
        copying_size += size;
    }
    copying_type = 0;
    drop_property(manager, p->name);
    copying_type = 1;
    if (!size) copied();
}
static void copy_came(uint32_t into) {
    struct property *p = into ? property(manager, into) : NULL;
    if (!p) return;
    if (p->type == ATOM("INCR")) {
        copying_size = 0;
        drop_property(manager, p->name);
        copying_type = 1;
        return;
    }
    copying = malloc(p->size + 1), copying_size = p->size;
    memcpy(copying, p->data, p->size);
    drop_property(manager, p->name);
    copied();
}

// == The end of things ==

static void destroy(struct window *w) {
    while (w->bottom) destroy(w->bottom);
    unmap(w, false);
    uint8_t e[32] = {17};
    set32(e + 8, w->d.thing.id);
    structure(w, e);
    for (struct mask *m = w->watchers; m; m = m->next) tell_watcher(m->client, NULL, w->d.thing.id);
    for (struct selection *s = selections; s; s = s->next) if (s->owner == w) s->owner = NULL, s->client = NULL;
    input_window_gone(w);
    unlink_window(w);
    if (w->parent == root && !w->input_only) ui_window_gone(w->d.thing.id);
    w->parent = NULL;
    remove_thing(&w->d.thing);
    for (struct mask *m = w->masks, *n; m; m = n) n = m->next, free(m);
    for (struct mask *m = w->watchers, *n; m; m = n) n = m->next, free(m);
    for (struct xi_mask *m = w->xi, *n; m; m = n) n = m->next, free(m);
    for (struct grab *g = w->grabs, *n; g; g = n) n = g->next, free(g);
    for (struct property *p = w->properties, *n; p; p = n) n = p->next, free(p->data), free(p);
    for (int i = 0; i < 3; i++) if (w->pictures[i]) CFRelease(w->pictures[i]);
    if (w->background_pixmap) { drawable_free(w->background_pixmap); free(w->background_pixmap); }
    drawable_free(&w->d);
    free(w);
}
static void free_thing(struct thing *t) {
    if (t->kind == WINDOW) { destroy((struct window *)t); return; }
    remove_thing(t);
    if (t->kind == REGION) free(((struct region *)t)->rectangles);
    free_drawing(t);
}
static void drop_masks(struct mask **list, struct client *c) {
    for (struct mask **p = list; *p;) if ((*p)->client == c) { struct mask *m = *p; *p = m->next; free(m); } else p = &(*p)->next;
}
static void client_end(struct client *c) {
    for (size_t i = 0; i < BUCKETS; i++) for (struct thing *t = things[i]; t;) {
        if (t->owner == c) { free_thing(t); t = things[i]; } else t = t->next;
    }
    for (size_t i = 0; i < BUCKETS; i++) for (struct thing *t = things[i]; t; t = t->next) if (t->kind == WINDOW) {
        struct window *w = (struct window *)t;
        drop_masks(&w->masks, c);
        drop_masks(&w->watchers, c);
        for (struct xi_mask **p = &w->xi; *p;) if ((*p)->client == c) { struct xi_mask *m = *p; *p = m->next; free(m); } else p = &(*p)->next;
        for (struct grab **p = &w->grabs; *p;) if ((*p)->client == c) { struct grab *g = *p; *p = g->next; free(g); } else p = &(*p)->next;
    }
    for (struct selection *s = selections; s; s = s->next) if (s->client == c) s->owner = NULL, s->client = NULL;
    drop_masks(&randr_masks, c);
    input_client_gone(c);
    if (alone == c) alone = NULL;
    for (struct client **p = &clients; *p; p = &(*p)->next) if (*p == c) { *p = c->next; break; }
    close(c->fd);
    free(c->in), free(c->out), free(c);
}

// == Requests ==

#define NEED(n) do { if (size < (size_t)(n)) return BadLength; } while (0)
#define WINDOW_AT(o) ({ struct window *w = window_of(get32(r + (o))); if (!w) return BadWindow; w; })

// The values of a window, for CreateWindow and ChangeWindowAttributes.
static int attributes(struct client *c, struct window *w, uint32_t mask, const uint8_t *v, const uint8_t *end) {
    for (int bit = 0; bit < 15; bit++) {
        if (!(mask & 1u << bit)) continue;
        if (v + 4 > end) return BadLength;
        uint32_t value = get32(v);
        v += 4;
        bad_value = value;
        switch (bit) {
        case 0: {
            if (w->background_pixmap) { drawable_free(w->background_pixmap); free(w->background_pixmap); w->background_pixmap = NULL; }
            w->has_background = false;
            w->parent_background = value == 1;
            if (value < 2) break;
            struct drawable *p = thing(value, PIXMAP);
            if (!p) return BadPixmap;
            if (p->depth != w->d.depth) return BadMatch;
            // A copy: the program may free its own at once.
            struct drawable *mine = calloc(1, sizeof *mine);
            drawable_make(mine, p->width, p->height, p->depth);
            memcpy(mine->bits, p->bits, (size_t)p->width * (size_t)p->height * 4);
            w->background_pixmap = mine;
            break;
        }
        case 1: w->background = value, w->has_background = true, w->parent_background = false;
            if (w->background_pixmap) { drawable_free(w->background_pixmap); free(w->background_pixmap); w->background_pixmap = NULL; }
            break;
        case 3: w->border_pixel = value; break;
        case 4: w->bit_gravity = (int)value; break;
        case 9: w->override = value != 0; break;
        case 11: {
            // One client alone is told what others want to do with windows, and for the root that is this server.
            if (w == root && value & SubstructureRedirect) return BadAccess;
            struct mask **p = &w->masks;
            while (*p && (*p)->client != c) p = &(*p)->next;
            if (!*p) *p = calloc(1, sizeof **p), (*p)->client = c;
            (*p)->events = value;
            break;
        }
        case 12: w->do_not_propagate = value; break;
        case 13: w->colormap = value; break;
        case 14:
            if (value && !thing(value, CURSOR)) return BadCursor;
            w->cursor = value;
            input_look();
            break;
        default: break;
        }
    }
    return 0;
}

static int create_window(struct client *c, uint8_t *r, size_t size) {
    NEED(32);
    struct window *parent = WINDOW_AT(8);
    uint32_t id = get32(r + 4), visual = get32(r + 24);
    if (any_thing(id)) { bad_value = id; return BadIDChoice; }
    int kind = get16(r + 22), depth = r[1], width = get16(r + 16), height = get16(r + 18);
    if (!width || !height) return BadValue;
    if (!kind) kind = parent->input_only ? 2 : 1;
    if (!depth && kind == 1) depth = parent->d.depth;
    if (!visual) visual = parent->visual;
    if (kind == 1 && !((visual == VISUAL && depth == VISUALS) || (visual == VISUAL_ALPHA && depth == 32))) return BadMatch;
    struct window *w = calloc(1, sizeof *w);
    add_thing(&w->d.thing, id, WINDOW, c);
    w->x = get16s(r + 12), w->y = get16s(r + 14), w->border = get16(r + 20);
    w->input_only = kind == 2;
    w->visual = visual;
    w->colormap = COLORMAP;
    if (w->input_only) w->d.width = width, w->d.height = height; else drawable_make(&w->d, width, height, depth);
    link_window(w, parent, parent->top);
    int e = attributes(c, w, get32(r + 28), r + 32, r + size);
    if (e) { uint32_t bad = bad_value; destroy(w); bad_value = bad; return e; }
    uint8_t n[32] = {16};
    set32(n + 4, parent->d.thing.id), set32(n + 8, id);
    memcpy(n + 12, r + 12, 10);
    n[22] = w->override;
    send_masked(parent, SubstructureNotify, n);
    return 0;
}

static int configure_window(struct client *c, uint8_t *r, size_t size) {
    NEED(12);
    struct window *w = WINDOW_AT(4), *sibling = NULL;
    if (w == root) return 0;
    int mask = get16(r + 8), x = w->x, y = w->y, width = w->d.width, height = w->d.height, mode = -1;
    uint8_t *v = r + 12;
    for (int bit = 0; bit < 7; bit++) {
        if (!(mask & 1 << bit)) continue;
        if (v + 4 > r + size) return BadLength;
        int32_t value = (int32_t)get32(v);
        v += 4;
        switch (bit) {
        case 0: x = (int16_t)value; w->placed = true; break;
        case 1: y = (int16_t)value; w->placed = true; break;
        case 2: width = (uint16_t)value; break;
        case 3: height = (uint16_t)value; break;
        case 4: w->border = (uint16_t)value; break;
        case 5: if (!(sibling = window_of((uint32_t)value))) return BadWindow; if (sibling->parent != w->parent) return BadMatch; break;
        case 6: mode = value; break;
        }
    }
    if (!width || !height) return BadValue;
    // Who redirects its children's places (a widget that embeds others) decides itself.
    for (struct mask *m = w->parent->masks; m; m = m->next) if (m->events & SubstructureRedirect && m->client != c && !w->override) {
        uint8_t e[32] = {23, (uint8_t)(mode < 0 ? 0 : mode)};
        set32(e + 4, w->parent->d.thing.id), set32(e + 8, w->d.thing.id), set32(e + 12, sibling ? sibling->d.thing.id : 0);
        set16(e + 16, (uint32_t)x), set16(e + 18, (uint32_t)y), set16(e + 20, (uint32_t)width), set16(e + 22, (uint32_t)height), set16(e + 24, (uint32_t)w->border);
        set16(e + 26, (uint32_t)mask);
        event(m->client, e);
        return 0;
    }
    if (mode >= 0) {
        struct window *was = w->below;
        if (mode == 0 || mode == 2 || mode == 4) restack(w, sibling ? sibling : w->parent->top == w ? w->below : w->parent->top);
        else restack(w, sibling ? (sibling->below == w ? w->below : sibling->below) : NULL);
        if (was != w->below) tell_configured(w);
        if (mode == 0 && w->parent == root && w->mapped && !w->input_only) ui_raise(w->d.thing.id);
    }
    if (w->full_screen && w->managed) {
        // It has its size until it leaves that, and hears so.
        w->normal_x = x, w->normal_y = y, w->normal_width = width, w->normal_height = height;
        tell_place(w);
        return 0;
    }
    if (mask & 15) {
        if (x == w->x && y == w->y && width == w->d.width && height == w->d.height) { if (w->managed) tell_place(w); }
        else configure(w, x, y, width, height, false);
    }
    return 0;
}

static int reparent(struct client *c, uint8_t *r, size_t size) {
    NEED(16);
    struct window *w = WINDOW_AT(4), *parent = WINDOW_AT(8);
    for (struct window *p = parent; p; p = p->parent) if (p == w) return BadMatch;
    if (w == root) return BadMatch;
    bool was = w->mapped;
    struct window *before = w->parent;
    if (was) unmap(w, false);
    if (before == root && !w->input_only) ui_window_gone(w->d.thing.id), w->looks = 0, w->managed = w->full_screen = w->maximized = false;
    unlink_window(w);
    link_window(w, parent, parent->top);
    w->x = get16s(r + 12), w->y = get16s(r + 14);
    uint8_t e[32] = {21};
    set32(e + 8, w->d.thing.id), set32(e + 12, parent->d.thing.id), set16(e + 16, (uint32_t)w->x), set16(e + 18, (uint32_t)w->y);
    e[20] = w->override;
    structure(w, e);
    set32(e + 4, before->d.thing.id);
    if (before != parent) send_masked(before, SubstructureNotify, e);
    if (was) map(w);
    return 0;
}

// What programs ask of the window manager.
static void manager_message(struct window *w, uint8_t *e) {
    uint32_t kind = get32(e + 8), first = get32(e + 12), second = get32(e + 16), third = get32(e + 20);
    if (!w || w->parent != root) return;
    if (kind == ATOM("_NET_WM_STATE")) {
        bool full = w->full_screen, most = w->maximized;
        for (int i = 0; i < 2; i++) {
            uint32_t a = i ? third : second;
            bool *of = a == ATOM("_NET_WM_STATE_FULLSCREEN") ? &full : a == ATOM("_NET_WM_STATE_MAXIMIZED_VERT") || a == ATOM("_NET_WM_STATE_MAXIMIZED_HORZ") ? &most
                : a == ATOM("_NET_WM_STATE_ABOVE") ? &w->above_all : NULL;
            // Both of maximized's halves toggle it once.
            if (!of || (i && of == &most && (second == ATOM("_NET_WM_STATE_MAXIMIZED_VERT") || second == ATOM("_NET_WM_STATE_MAXIMIZED_HORZ")))) continue;
            *of = first == 2 ? !*of : first == 1;
        }
        fill(w, full, most);
        write_state(w);
        look_again(w);
    } else if (kind == ATOM("_NET_ACTIVE_WINDOW")) {
        if (w->minimized) { w->minimized = false; write_state(w); look_again(w); }
        ui_activate(w->d.thing.id);
    } else if (kind == ATOM("_NET_CLOSE_WINDOW")) close_window(w);
    else if (kind == ATOM("WM_CHANGE_STATE") && first == 3) { w->minimized = true; write_state(w); look_again(w); }
    else if (kind == ATOM("_NET_REQUEST_FRAME_EXTENTS")) change_property(w, ATOM("_NET_FRAME_EXTENTS"), A_CARDINAL, 32, 0, (uint32_t[]){0, 0, 28, 0}, 4);
    else if (kind == ATOM("_NET_MOVERESIZE_WINDOW")) {
        int x = first & 0x100 ? (int)second : w->x, y = first & 0x200 ? (int)third : w->y;
        int width = first & 0x400 ? (int)get32(e + 24) : w->d.width, height = first & 0x800 ? (int)get32(e + 28) : w->d.height;
        if (width > 0 && height > 0) configure(w, x, y, width, height, false);
    }
}
void close_window(struct window *w) {
    if (has_atom(w, ATOM("WM_PROTOCOLS"), ATOM("WM_DELETE_WINDOW"))) {
        uint8_t e[32] = {33 | 0x80, 32};
        set32(e + 4, w->d.thing.id), set32(e + 8, ATOM("WM_PROTOCOLS")), set32(e + 12, ATOM("WM_DELETE_WINDOW")), set32(e + 16, now_ms());
        if (w->d.thing.owner) event(w->d.thing.owner, e);
    } else if (w->d.thing.owner) w->d.thing.owner->gone = true;
}

static int send_event(struct client *c, uint8_t *r, size_t size) {
    NEED(44);
    uint32_t to = get32(r + 4), mask = get32(r + 8);
    struct window *w = to == 0 ? pointed : to == 1 ? focus : window_of(to);
    uint8_t *e = r + 12;
    if (!w) return to > 1 ? BadWindow : 0;
    e[0] |= 0x80;
    if (w == manager) { if ((e[0] & 0x7F) == 31) copy_came(get32(e + 20)); return 0; }
    if (w == root && (e[0] & 0x7F) == 33) manager_message(window_of(get32(e + 4)), e);
    bad_value = 0;
    if (!mask) { if (w->d.thing.owner) event(w->d.thing.owner, e); return 0; }
    for (;;) {
        bool sent = false;
        for (struct mask *m = w->masks; m; m = m->next) if (m->events & mask) { event(m->client, e); sent = true; }
        if (sent || !r[1] || !w->parent) return 0;
        mask &= ~w->do_not_propagate;
        w = w->parent;
    }
}

static int get_property(struct client *c, uint8_t *r, size_t size) {
    NEED(24);
    struct window *w = WINDOW_AT(4);
    uint32_t name = get32(r + 8), type = get32(r + 12);
    uint8_t a[32] = {0};
    if (!atom_name(name)) { bad_value = name; return BadAtom; }
    struct property *p = property(w, name);
    if (!p) { answer(c, a, NULL, 0); return 0; }
    a[1] = (uint8_t)p->format;
    set32(a + 8, p->type);
    if (type && type != p->type) { set32(a + 12, (uint32_t)p->size); answer(c, a, NULL, 0); return 0; }
    size_t from = (size_t)get32(r + 16) * 4, most = (size_t)get32(r + 20) * 4;
    if (from > p->size) return BadValue;
    size_t n = p->size - from < most ? p->size - from : most;
    set32(a + 12, (uint32_t)(p->size - from - n));
    set32(a + 16, (uint32_t)(n / (size_t)(p->format / 8)));
    answer(c, a, p->data + from, n);
    if (r[1] && from + n == p->size) drop_property(w, name);
    return 0;
}

static const struct { const char *name; uint8_t major, event, error; } extensions[] = {
    {"BIG-REQUESTS", EXT_BIG, 0, 0}, {"XC-MISC", EXT_MISC, 0, 0}, {"XFIXES", EXT_FIXES, EVENT_FIXES, ERROR_FIXES}, {"RANDR", EXT_RANDR, EVENT_RANDR, ERROR_RANDR},
    {"XInputExtension", EXT_XI, 0, ERROR_XI}, {"RENDER", EXT_RENDER, 0, ERROR_RENDER}, {"XTEST", EXT_TEST, 0, 0}, {"Generic Event Extension", EXT_GENERIC, 0, 0},
    {"MAST-FRAMES", EXT_FRAMES, EVENT_FRAMES, 0},
};

// A name of a color, or #rgb, #rrggbb and #rrrrggggbbbb.
static bool color_of(const char *name, size_t size, uint16_t out[3]) {
    if (size && *name == '#') {
        size_t each = (size - 1) / 3;
        if (!each || each > 4 || each * 3 + 1 != size) return false;
        for (int i = 0; i < 3; i++) {
            char part[5] = {0};
            memcpy(part, name + 1 + (size_t)i * each, each);
            out[i] = (uint16_t)(strtoul(part, NULL, 16) << (16 - 4 * each));
        }
        return true;
    }
    uint32_t rgb;
    if (!color_named(name, size, &rgb)) return false;
    for (int i = 0; i < 3; i++) out[i] = (uint16_t)((rgb >> (16 - 8 * i) & 0xFF) * 0x101);
    return true;
}

static int randr(struct client *c, uint8_t *r, size_t size);
static int fixes(struct client *c, uint8_t *r, size_t size);

static int misc_request(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0};
    switch (r[0]) {
    case EXT_BIG:
        c->big = true;
        set32(a + 8, 0x3FFFFFF);
        answer(c, a, NULL, 0);
        return 0;
    case EXT_MISC:
        if (r[1] == 0) set16(a + 8, 1), set16(a + 10, 1);
        else if (r[1] == 1) {
            // The longest row of numbers that the client has free.
            uint32_t at = c->base | 1, best = at, most = 0, end = c->base + 0x1FFFFF, begin = at;
            static uint8_t *used;
            used = realloc(used, 0x200000);
            memset(used, 0, 0x200000);
            for (size_t i = 0; i < BUCKETS; i++) for (struct thing *t = things[i]; t; t = t->next) if (t->id >= c->base && t->id <= end) used[t->id - c->base] = 1;
            for (; at <= end; at++) {
                if (used[at - c->base]) begin = at + 1;
                else if (at + 1 - begin > most) most = at + 1 - begin, best = begin;
            }
            set32(a + 8, best), set32(a + 12, most);
        } else return BadRequest;
        answer(c, a, NULL, 0);
        return 0;
    case EXT_GENERIC: set16(a + 8, 1); answer(c, a, NULL, 0); return 0;
    case EXT_TEST:
        if (r[1] == 0) { a[1] = 2; set16(a + 8, 2); answer(c, a, NULL, 0); return 0; }
        if (r[1] == 2) { NEED(36); input_fake(r[4] & 0x7F, r[5], get16s(r + 24), get16s(r + 26), r[4] == 6 && r[5]); return 0; }
        if (r[1] == 3) return 0;
        return BadRequest;
    case EXT_FRAMES:
        switch (r[1]) {
        case 0: a[1] = 1; answer(c, a, frames_service, strlen(frames_service)); return 0;
        case 1: {
            NEED(12);
            uint32_t id = get32(r + 4);
            struct window *w = window_of(id);
            if (w) {
                drop_masks(&w->watchers, c);
                if (get32(r + 8)) { struct mask *m = calloc(1, sizeof *m); *m = (struct mask){c, 1, w->watchers}; w->watchers = m; }
            }
            if (get32(r + 8)) tell_watcher(c, w, id);
            return 0;
        }
        case 2: {
            NEED(16);
            struct window *w = window_of(get32(r + 4));
            if (!w) return 0;
            uint64_t number = get32(r + 8) | (uint64_t)get32(r + 12) << 32;
            if (w->frames && w->frames != number) ui_frames(w->frames, 0, 0, 0, 0, 0, false);
            w->frames = number;
            tell_watchers(w);
            return 0;
        }
        }
        return BadRequest;
    }
    return BadRequest;
}

static int request(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0};
    int e;
    if (r[0] == EXT_RANDR) return randr(c, r, size);
    if (r[0] == EXT_FIXES) return fixes(c, r, size);
    if (r[0] == EXT_XI) return xi_request(c, r, size);
    if (r[0] == EXT_RENDER) return render_request(c, r, size);
    if (r[0] >= EXT_BIG) return misc_request(c, r, size);
    if ((e = draw_request(c, r, size)) >= 0) return e;
    if ((e = input_request(c, r, size)) >= 0) return e;
    switch (r[0]) {
    case 1: return create_window(c, r, size);
    case 2: NEED(12); return attributes(c, WINDOW_AT(4), get32(r + 8), r + 12, r + size);
    case 3: {
        NEED(8);
        struct window *w = WINDOW_AT(4);
        uint8_t more[12] = {0};
        a[1] = 2;
        set32(a + 8, w->visual), set16(a + 12, w->input_only ? 2 : 1);
        a[14] = (uint8_t)w->bit_gravity, a[15] = 1;
        set32(a + 16, ~0u), a[25] = w->colormap != 0, a[26] = !w->mapped ? 0 : viewable(w) ? 2 : 1, a[27] = w->override;
        set32(a + 28, w->colormap);
        uint32_t all = 0, mine = 0;
        for (struct mask *m = w->masks; m; m = m->next) { all |= m->events; if (m->client == c) mine = m->events; }
        set32(more, all), set32(more + 4, mine), set16(more + 8, w->do_not_propagate);
        answer(c, a, more, 12);
        return 0;
    }
    case 4: NEED(8); { struct window *w = WINDOW_AT(4); if (w != root) destroy(w); } return 0;
    case 5: NEED(8); { struct window *w = WINDOW_AT(4); while (w->bottom) destroy(w->bottom); } return 0;
    case 6: return 0;       // its windows go with it here
    case 7: return reparent(c, r, size);
    case 8: case 9: {
        NEED(8);
        struct window *w = WINDOW_AT(4);
        if (r[0] == 9) { for (struct window *k = w->top; k; k = k->below) map(k); return 0; }
        for (struct mask *m = w->parent ? w->parent->masks : NULL; m; m = m->next) if (m->events & SubstructureRedirect && m->client != c && !w->override && !w->mapped) {
            uint8_t n[32] = {20};
            set32(n + 4, w->parent->d.thing.id), set32(n + 8, w->d.thing.id);
            event(m->client, n);
            return 0;
        }
        map(w);
        return 0;
    }
    case 10: NEED(8); { struct window *w = WINDOW_AT(4); if (w != root) unmap(w, false); } return 0;
    case 11: NEED(8); for (struct window *k = WINDOW_AT(4)->bottom; k; k = k->above) unmap(k, false); return 0;
    case 12: return configure_window(c, r, size);
    case 13: {
        NEED(8);
        struct window *w = WINDOW_AT(4);
        if (r[1] ? w->bottom != NULL : w->top != NULL) restack(r[1] ? w->top : w->bottom, r[1] ? NULL : w->top);
        return 0;
    }
    case 14: {
        NEED(8);
        struct drawable *d = drawable(get32(r + 4));
        if (!d) return BadDrawable;
        a[1] = (uint8_t)d->depth;
        set32(a + 8, root->d.thing.id);
        if (d->thing.kind == WINDOW) { struct window *w = (struct window *)d; set16(a + 12, (uint32_t)w->x), set16(a + 14, (uint32_t)w->y), set16(a + 20, (uint32_t)w->border); }
        set16(a + 16, (uint32_t)d->width), set16(a + 18, (uint32_t)d->height);
        answer(c, a, NULL, 0);
        return 0;
    }
    case 15: {
        NEED(8);
        struct window *w = WINDOW_AT(4);
        uint32_t *all = NULL;
        size_t n = 0;
        for (struct window *k = w->bottom; k; k = k->above) { all = realloc(all, (n + 1) * 4); all[n++] = k->d.thing.id; }
        set32(a + 8, root->d.thing.id), set32(a + 12, w->parent ? w->parent->d.thing.id : 0), set16(a + 16, (uint32_t)n);
        answer(c, a, all, n * 4);
        free(all);
        return 0;
    }
    case 16: {
        NEED(8);
        size_t n = get16(r + 4);
        NEED(8 + n);
        set32(a + 8, atom_find((char *)r + 8, n, !r[1]));
        answer(c, a, NULL, 0);
        return 0;
    }
    case 17: {
        NEED(8);
        const char *name = atom_name(get32(r + 4));
        if (!name) { bad_value = get32(r + 4); return BadAtom; }
        set16(a + 8, (uint32_t)strlen(name));
        answer(c, a, name, strlen(name));
        return 0;
    }
    case 18: {
        NEED(24);
        struct window *w = WINDOW_AT(4);
        uint32_t name = get32(r + 8), type = get32(r + 12);
        int format = r[16];
        size_t count = get32(r + 20);
        if (!atom_name(name) || !atom_name(type)) { bad_value = atom_name(name) ? type : name; return BadAtom; }
        if ((format != 8 && format != 16 && format != 32) || r[1] > 2) { bad_value = (uint32_t)format; return BadValue; }
        if (count > size || 24 + count * (size_t)(format / 8) > size) return BadLength;
        struct property *p = property(w, name);
        if (p && r[1] && (p->type != type || p->format != format)) return BadMatch;
        change_property(w, name, type, format, r[1], r + 24, count);
        return 0;
    }
    case 19: NEED(12); { struct window *w = WINDOW_AT(4); drop_property(w, get32(r + 8)); if (w->parent == root) look_again(w); } return 0;
    case 20: return get_property(c, r, size);
    case 21: {
        NEED(8);
        uint32_t *all = NULL;
        size_t n = 0;
        for (struct property *p = WINDOW_AT(4)->properties; p; p = p->next) { all = realloc(all, (n + 1) * 4); all[n++] = p->name; }
        set16(a + 8, (uint32_t)n);
        answer(c, a, all, n * 4);
        free(all);
        return 0;
    }
    case 22: {
        NEED(16);
        uint32_t id = get32(r + 4), time = get32(r + 12);
        struct window *w = id ? window_of(id) : NULL;
        if (id && !w) return BadWindow;
        if (!atom_name(get32(r + 8))) { bad_value = get32(r + 8); return BadAtom; }
        own(get32(r + 8), w, c, time ? time : now_ms());
        return 0;
    }
    case 23: {
        NEED(8);
        if (get32(r + 4) == ATOM("CLIPBOARD")) look_at_copies();
        struct selection *s = selection(get32(r + 4));
        set32(a + 8, s->owner ? s->owner->d.thing.id : 0);
        answer(c, a, NULL, 0);
        return 0;
    }
    case 24: NEED(24); convert(c, WINDOW_AT(4), get32(r + 8), get32(r + 12), get32(r + 16), get32(r + 20)); return 0;
    case 25: return send_event(c, r, size);
    case 36: alone = c; return 0;
    case 37: alone = NULL; return 0;
    case 40: {
        NEED(16);
        struct window *from = WINDOW_AT(4), *to = WINDOW_AT(8);
        int x, y, x2, y2;
        place(from, &x, &y), place(to, &x2, &y2);
        x += get16s(r + 12) - x2, y += get16s(r + 14) - y2;
        a[1] = 1;
        for (struct window *k = to->top; k; k = k->below)
            if (k->mapped && x >= k->x && y >= k->y && x < k->x + k->d.width + 2 * k->border && y < k->y + k->d.height + 2 * k->border) { set32(a + 8, k->d.thing.id); break; }
        set16(a + 12, (uint32_t)x), set16(a + 14, (uint32_t)y);
        answer(c, a, NULL, 0);
        return 0;
    }
    // Colors are what they say here, and there are no maps of them to keep.
    case 78: case 79: case 80: case 81: case 82: case 88: case 89: case 90: return 0;
    case 83: NEED(8); set16(a + 8, 1); answer(c, a, &(uint32_t){COLORMAP}, 4); return 0;
    case 84: {
        NEED(16);
        uint16_t v[3] = {get16(r + 8), get16(r + 10), get16(r + 12)};
        set16(a + 8, (v[0] >> 8) * 0x101u), set16(a + 10, (v[1] >> 8) * 0x101u), set16(a + 12, (v[2] >> 8) * 0x101u);
        set32(a + 16, (uint32_t)(v[0] >> 8) << 16 | (uint32_t)(v[1] >> 8) << 8 | v[2] >> 8);
        answer(c, a, NULL, 0);
        return 0;
    }
    case 85: case 92: {
        NEED(12);
        size_t n = get16(r + 8);
        NEED(12 + n);
        uint16_t v[3];
        if (!color_of((char *)r + 12, n, v)) return BadName;
        uint8_t *at = a + 8;
        if (r[0] == 85) set32(at, (uint32_t)(v[0] >> 8) << 16 | (uint32_t)(v[1] >> 8) << 8 | v[2] >> 8), at += 4;
        for (int i = 0; i < 6; i++) set16(at + 2 * i, v[i % 3]);
        answer(c, a, NULL, 0);
        return 0;
    }
    case 86: case 87: return BadAlloc;      // no cells that can be written
    case 91: {
        NEED(8);
        size_t n = (size - 8) / 4;
        uint8_t *all = calloc(n + 1, 8);
        for (size_t i = 0; i < n; i++) for (int j = 0; j < 3; j++) set16(all + i * 8 + j * 2, (get32(r + 8 + i * 4) >> (16 - 8 * j) & 0xFF) * 0x101);
        set16(a + 8, (uint32_t)n);
        answer(c, a, all, n * 8);
        free(all);
        return 0;
    }
    case 97: NEED(12); set16(a + 8, get16(r + 8)), set16(a + 10, get16(r + 10)); answer(c, a, NULL, 0); return 0;
    case 98: {
        NEED(8);
        size_t n = get16(r + 4);
        NEED(8 + n);
        for (size_t i = 0; i < sizeof extensions / sizeof *extensions; i++)
            if (strlen(extensions[i].name) == n && !memcmp(extensions[i].name, r + 8, n)) a[8] = 1, a[9] = extensions[i].major, a[10] = extensions[i].event, a[11] = extensions[i].error;
        answer(c, a, NULL, 0);
        return 0;
    }
    case 99: {
        char all[512];
        size_t n = 0;
        for (size_t i = 0; i < sizeof extensions / sizeof *extensions; i++) {
            size_t l = strlen(extensions[i].name);
            all[n++] = (char)l;
            memcpy(all + n, extensions[i].name, l), n += l;
            a[1]++;
        }
        answer(c, a, all, n);
        return 0;
    }
    case 104: ui_bell(); return 0;
    case 107: case 109: case 111: case 112: case 115: return 0;
    case 108: set16(a + 8, 0); answer(c, a, NULL, 0); return 0;
    case 110: answer(c, a, NULL, 0); return 0;
    case 113: { NEED(8); struct thing *t = any_thing(get32(r + 4)); if (t && t->owner && t->owner != c) t->owner->gone = true; return 0; }
    case 114: {
        NEED(12);
        struct window *w = WINDOW_AT(4);
        size_t n = get16(r + 8);
        NEED(12 + n * 4);
        if (n < 2) return 0;
        struct property *p[64], old[64];
        if (n > 64) return BadAlloc;
        for (size_t i = 0; i < n; i++) if (!(p[i] = property(w, get32(r + 12 + i * 4)))) return BadMatch; else old[i] = *p[i];
        int by = get16s(r + 10);
        for (size_t i = 0; i < n; i++) {
            struct property *to = p[(size_t)(((int)i + by) % (int)n + (int)n) % n];
            to->type = old[i].type, to->format = old[i].format, to->size = old[i].size, to->data = old[i].data;
            tell_property(w, to->name, false);
        }
        return 0;
    }
    case 127: return 0;
    }
    return BadRequest;
}

// == RANDR ==

// The numbers of a screen's parts: its controller, its output and its one mode.
enum { CRTC = 0x100, OUTPUT = 0x110, MODE = 0x120 };
static uint32_t screens_since;
static size_t put_mode(uint8_t *at, int i) {
    const struct ui_screen *s = &screens[i];
    memset(at, 0, 32);
    set32(at, MODE + (uint32_t)i), set16(at + 4, (uint32_t)s->width), set16(at + 6, (uint32_t)s->height);
    // A mode says its rate by a clock and the totals of its lines and columns.
    set32(at + 8, (uint32_t)(s->rate * s->width * s->height));
    set16(at + 12, (uint32_t)s->width), set16(at + 14, (uint32_t)s->width), set16(at + 16, (uint32_t)s->width);
    set16(at + 20, (uint32_t)s->height), set16(at + 22, (uint32_t)s->height), set16(at + 24, (uint32_t)s->height);
    char name[32];
    set16(at + 26, (uint32_t)snprintf(name, sizeof name, "%dx%d", s->width, s->height));
    return 32;
}
static void root_millimeters(int *x, int *y) {
    *x = (int)(root->d.width * 25.4 / 96 + .5), *y = (int)(root->d.height * 25.4 / 96 + .5);
}
static int randr(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0}, more[4096] = {0}, *at = more;
    int i;
    switch (r[1]) {
    case 0: set32(a + 8, 1), set32(a + 12, 5); break;
    case 2: a[1] = 0; set32(a + 8, now_ms()), set32(a + 12, screens_since), set32(a + 16, root->d.thing.id); break;    // SetScreenConfig: it is as it is
    case 4: {
        NEED(12);
        drop_masks(&randr_masks, c);
        if (get16(r + 8)) { struct mask *m = calloc(1, sizeof *m); *m = (struct mask){c, get16(r + 8), randr_masks}; randr_masks = m; }
        return 0;
    }
    case 5: {
        int x, y;
        root_millimeters(&x, &y);
        a[1] = 1;
        set32(a + 8, root->d.thing.id), set32(a + 12, screens_since), set32(a + 16, screens_since), set16(a + 20, 1), set16(a + 24, 1), set16(a + 26, (uint32_t)(screens->rate + .5)), set16(a + 28, 2);
        set16(at, (uint32_t)root->d.width), set16(at + 2, (uint32_t)root->d.height), set16(at + 4, (uint32_t)x), set16(at + 6, (uint32_t)y), at += 8;
        set16(at, 1), set16(at + 2, (uint32_t)(screens->rate + .5)), at += 4;
        break;
    }
    case 6: set16(a + 8, 1), set16(a + 10, 1), set16(a + 12, 32767), set16(a + 14, 32767); break;
    case 8: case 25: {
        set32(a + 8, screens_since), set32(a + 12, screens_since);
        set16(a + 16, (uint32_t)screen_count), set16(a + 18, (uint32_t)screen_count), set16(a + 20, (uint32_t)screen_count);
        for (i = 0; i < screen_count; i++) set32(at, CRTC + (uint32_t)i), at += 4;
        for (i = 0; i < screen_count; i++) set32(at, OUTPUT + (uint32_t)i), at += 4;
        for (i = 0; i < screen_count; i++) at += put_mode(at, i);
        uint8_t *names = at;
        for (i = 0; i < screen_count; i++) at += sprintf((char *)at, "%dx%d", screens[i].width, screens[i].height);
        set16(a + 22, (uint32_t)(at - names));
        break;
    }
    case 9: {
        NEED(12);
        i = (int)get32(r + 4) - OUTPUT;
        if (i < 0 || i >= screen_count) { bad_value = get32(r + 4); return ERROR_RANDR; }
        const struct ui_screen *s = &screens[i];
        // This answer's head is 36 bytes, so the first of the rest is here.
        uint8_t *m = more;
        set32(a + 8, screens_since), set32(a + 12, CRTC + (uint32_t)i), set32(a + 16, (uint32_t)s->millimeters_x), set32(a + 20, (uint32_t)s->millimeters_y);
        a[24] = 0, a[25] = 0, set16(a + 26, 1), set16(a + 28, 1), set16(a + 30, 1);
        set16(m, 0), set16(m + 2, (uint32_t)strlen(s->name)), m += 4;
        set32(m, CRTC + (uint32_t)i), set32(m + 4, MODE + (uint32_t)i), m += 8;
        at = m + strlen(strcpy((char *)m, s->name));
        break;
    }
    case 10: at += 0; set32(a + 8, 0); break;       // ListOutputProperties
    case 15: answer(c, a, NULL, 0); return 0;       // GetOutputProperty: none
    case 12: case 13: case 14: case 16: case 17: case 18: case 19: return 0;
    case 20: {
        NEED(12);
        i = (int)get32(r + 4) - CRTC;
        if (i < 0 || i >= screen_count) { bad_value = get32(r + 4); return ERROR_RANDR + 1; }
        const struct ui_screen *s = &screens[i];
        set32(a + 8, screens_since), set16(a + 12, (uint32_t)s->x), set16(a + 14, (uint32_t)s->y), set16(a + 16, (uint32_t)s->width), set16(a + 18, (uint32_t)s->height);
        set32(a + 20, MODE + (uint32_t)i), set16(a + 24, 1), set16(a + 26, 1), set16(a + 28, 1), set16(a + 30, 1);
        set32(at, OUTPUT + (uint32_t)i), set32(at + 4, OUTPUT + (uint32_t)i), at += 8;
        break;
    }
    case 21: NEED(28); a[1] = get32(r + 20) == MODE + get32(r + 4) - CRTC ? 0 : 3; set32(a + 8, screens_since); break;
    case 22: set16(a + 8, 256); break;
    case 23: set16(a + 8, 256); for (int k = 0; k < 768; k++) set16(at, (uint32_t)(k & 255) * 0x101), at += 2; break;
    case 24: case 26: case 30: return 0;
    case 7: return 0;           // SetScreenSize
    case 27:                    // GetCrtcTransform: none. The first 24 bytes of the matrix are in the head.
        set32(a + 8, 0x10000), set32(a + 24, 0x10000);
        set32(at + 8, 0x10000), set32(at + 16, 0x10000), set32(at + 32, 0x10000), set32(at + 48, 0x10000), at += 64;
        break;
    case 28: set32(a + 8, screens_since), at += 4; break;
    case 29: set32(a + 8, screens_since); break;
    case 31: set32(a + 8, OUTPUT); break;
    case 32: break;             // GetProviders: none
    case 42: {
        set32(a + 8, screens_since), set32(a + 12, (uint32_t)screen_count), set32(a + 16, (uint32_t)screen_count);
        for (i = 0; i < screen_count; i++) {
            const struct ui_screen *s = &screens[i];
            set32(at, atom(s->name)), at[4] = i == 0, at[5] = 1, set16(at + 6, 1);
            set16(at + 8, (uint32_t)s->x), set16(at + 10, (uint32_t)s->y), set16(at + 12, (uint32_t)s->width), set16(at + 14, (uint32_t)s->height);
            set32(at + 16, (uint32_t)s->millimeters_x), set32(at + 20, (uint32_t)s->millimeters_y), set32(at + 24, OUTPUT + (uint32_t)i), at += 28;
        }
        break;
    }
    default: return BadRequest;
    }
    answer(c, a, more, (size_t)(at - more));
    return 0;
}
static void screens_changed(bool tell) {
    screen_count = ui_screens(screens, 8);
    screens_since = now_ms();
    int width = 1, height = 1;
    for (int i = 0; i < screen_count; i++) {
        if (screens[i].x + screens[i].width > width) width = screens[i].x + screens[i].width;
        if (screens[i].y + screens[i].height > height) height = screens[i].y + screens[i].height;
    }
    drawable_make(&root->d, width, height, VISUALS);
    clear(root, 0, 0, width, height);
    change_property(root, ATOM("_NET_WORKAREA"), A_CARDINAL, 32, 0, (int[]){screens->work_x, screens->work_y, screens->work_width, screens->work_height}, 4);
    change_property(root, ATOM("_NET_DESKTOP_GEOMETRY"), A_CARDINAL, 32, 0, (int[]){width, height}, 2);
    if (!tell) return;
    tell_configured(root);
    int x, y;
    root_millimeters(&x, &y);
    for (struct mask *m = randr_masks; m; m = m->next) {
        uint8_t e[32] = {EVENT_RANDR, 1};
        set32(e + 4, screens_since), set32(e + 8, screens_since), set32(e + 12, root->d.thing.id), set32(e + 16, root->d.thing.id);
        set16(e + 24, (uint32_t)width), set16(e + 26, (uint32_t)height), set16(e + 28, (uint32_t)x), set16(e + 30, (uint32_t)y);
        if (m->events & 1) event(m->client, e);
        for (int i = 0; m->events & 2 && i < screen_count; i++) {
            uint8_t n[32] = {EVENT_RANDR + 1, 0};
            set32(n + 4, screens_since), set32(n + 8, root->d.thing.id), set32(n + 12, CRTC + (uint32_t)i), set32(n + 16, MODE + (uint32_t)i), set16(n + 20, 1);
            set16(n + 24, (uint32_t)screens[i].x), set16(n + 26, (uint32_t)screens[i].y), set16(n + 28, (uint32_t)screens[i].width), set16(n + 30, (uint32_t)screens[i].height);
            event(m->client, n);
        }
    }
    for (struct window *w = root->bottom; w; w = w->above) if (w->full_screen) { w->full_screen = false; fill(w, true, false); }
}

// == XFIXES ==

static int fixes(struct client *c, uint8_t *r, size_t size) {
    uint8_t a[32] = {0};
    switch (r[1]) {
    case 0: set32(a + 8, 4); answer(c, a, NULL, 0); return 0;
    case 1: return 0;
    case 2: {
        NEED(16);
        uint32_t name = get32(r + 8);
        for (struct mask **p = &root->watchers; *p;) if ((*p)->client == c && (*p)->events == name) { struct mask *m = *p; *p = m->next; free(m); } else p = &(*p)->next;
        if (get32(r + 12)) { struct mask *m = calloc(1, sizeof *m); *m = (struct mask){c, name, root->watchers}; root->watchers = m; }
        return 0;
    }
    case 3: return 0;           // SelectCursorInput: the picture doesn't change without the program
    case 4: case 25: {
        // The cursor is the Mac's: one point that can't be seen.
        uint32_t none = 0;
        set16(a + 8, 0), set16(a + 12, 1), set16(a + 14, 1), set32(a + 20, 1);
        answer(c, a, &none, 4);
        return 0;
    }
    case 5: {
        NEED(8);
        uint32_t id = get32(r + 4);
        if (any_thing(id)) { bad_value = id; return BadIDChoice; }
        struct region *g = calloc(1, sizeof *g);
        g->count = (size - 8) / 8;
        g->rectangles = malloc(size);
        memcpy(g->rectangles, r + 8, size - 8);
        add_thing(&g->thing, id, REGION, c);
        return 0;
    }
    case 6: case 7: case 8: case 9: {
        NEED(12);
        uint32_t id = get32(r + 4);
        if (any_thing(id)) { bad_value = id; return BadIDChoice; }
        struct region *g = calloc(1, sizeof *g);
        g->count = 1, g->rectangles = malloc(8);
        memcpy(g->rectangles, (uint8_t[]){0, 0, 0, 0, 0xFF, 0x7F, 0xFF, 0x7F}, 8);
        add_thing(&g->thing, id, REGION, c);
        return 0;
    }
    case 10: { NEED(8); struct region *g = thing(get32(r + 4), REGION); if (!g) return ERROR_FIXES; remove_thing(&g->thing); free(g->rectangles); free(g); return 0; }
    case 11: {
        NEED(8);
        struct region *g = thing(get32(r + 4), REGION);
        if (!g) return ERROR_FIXES;
        g->rectangles = realloc(g->rectangles, size), g->count = (size - 8) / 8;
        memcpy(g->rectangles, r + 8, size - 8);
        return 0;
    }
    case 19: {
        NEED(8);
        struct region *g = thing(get32(r + 4), REGION);
        if (!g) return ERROR_FIXES;
        if (g->count) memcpy(a + 8, g->rectangles, 8);
        answer(c, a, g->rectangles, g->count * 8);
        return 0;
    }
    case 23: return 0;          // SetCursorName
    case 24: answer(c, a, NULL, 0); return 0;
    case 29: input_hide(c, true); return 0;
    case 30: input_hide(c, false); return 0;
    }
    return BadRequest;
}

// == The loop ==

static void setup(struct client *c, bool other_order) {
    if (other_order) {
        static const char why[] = "programs with the other order of bytes aren't served";
        uint8_t no[8] = {0, sizeof why - 1};
        set16(no + 2, 11), set16(no + 6, (sizeof why + 2) / 4);
        put(c, no, 8), put(c, why, sizeof why - 1), put(c, "\0\0\0", (4 - (sizeof why - 1) % 4) % 4);
        flush(c);
        c->gone = true;
        return;
    }
    static const char vendor[] = "MetalSharp Mast ";
    static const uint8_t depths[] = {1, 4, 8, 24, 32};
    uint8_t b[512] = {1}, *at = b + 40;
    set16(b + 2, 11);
    set32(b + 8, 1000), set32(b + 12, c->base), set32(b + 16, 0x1FFFFF), set32(b + 20, 256);
    set16(b + 24, sizeof vendor - 1), set16(b + 26, 0xFFFF);
    b[28] = 1, b[29] = 5, b[30] = 0, b[31] = 0, b[32] = 32, b[33] = 32, b[34] = 8, b[35] = 255;
    memcpy(at, vendor, sizeof vendor - 1), at += sizeof vendor - 1;
    for (int i = 0; i < 5; i++) { at[0] = depths[i], at[1] = depths[i] == 1 ? 1 : depths[i] <= 8 ? 8 : 32, at[2] = 32; at += 8; }
    int x, y;
    root_millimeters(&x, &y);
    set32(at, root->d.thing.id), set32(at + 4, COLORMAP), set32(at + 8, 0xFFFFFF), set32(at + 12, 0), set32(at + 16, 0);
    for (struct mask *m = root->masks; m; m = m->next) set32(at + 16, get32(at + 16) | m->events);
    set16(at + 20, (uint32_t)root->d.width), set16(at + 22, (uint32_t)root->d.height), set16(at + 24, (uint32_t)x), set16(at + 26, (uint32_t)y);
    set16(at + 28, 1), set16(at + 30, 1), set32(at + 32, VISUAL), at[36] = 2, at[37] = 0, at[38] = VISUALS, at[39] = 5, at += 40;
    for (int i = 0; i < 5; i++) {
        bool has = depths[i] >= 24;
        at[0] = depths[i], set16(at + 2, has), at += 8;
        if (!has) continue;
        set32(at, depths[i] == 32 ? VISUAL_ALPHA : VISUAL), at[4] = 4, at[5] = 8, set16(at + 6, 256);
        set32(at + 8, 0xFF0000), set32(at + 12, 0xFF00), set32(at + 16, 0xFF), at += 24;
    }
    set16(b + 6, (uint32_t)(at - b - 8) / 4);
    put(c, b, (size_t)(at - b));
    c->ready = true;
}

// What has come of a client's requests, as far as it is complete.
static void serve(struct client *c) {
    size_t at = 0;
    while (!c->gone && c->in_size - at >= 4) {
        uint8_t *r = c->in + at;
        size_t left = c->in_size - at;
        if (!c->ready) {
            if (left < 12) break;
            bool other = r[0] != 'l';
            size_t name = other ? 0 : get16(r + 6), data = other ? 0 : get16(r + 8), size = 12 + (name + 3) / 4 * 4 + (data + 3) / 4 * 4;
            if (left < size) break;
            at += size;
            setup(c, other);
            continue;
        }
        if (alone && alone != c) break;
        size_t size = (size_t)get16(r + 2) * 4, used = size;
        if (!size) {
            if (left < 8) break;
            used = (size_t)get32(r + 4) * 4;
            if (!c->big || used < 8) { c->gone = true; break; }
            size = used - 4;
        }
        if (left < used) {
            if (used > c->in_room) c->in_room = used + 65536, c->in = realloc(c->in, c->in_room);
            break;
        }
        // The long form's length is between the head and the rest.
        if (size != used) memmove(r + 4, r, 4), r += 4;
        c->sequence++;
        bad_value = 0;
        int major = r[0], minor = r[0] >= 128 ? r[1] : 0, e = request(c, r, size);
        if (e > 0) error(c, e, major, minor);
        at += used;
    }
    memmove(c->in, c->in + at, c->in_size - at);
    c->in_size -= at;
}

void desktop_tell(const struct ui_event *e) { while (write(told[1], e, sizeof *e) < 0 && errno == EINTR) {} }
static void hear(void) {
    struct ui_event e;
    while (read(told[0], &e, sizeof e) == sizeof e) {
        struct window *w = e.id ? window_of(e.id) : NULL;
        switch (e.kind) {
        case UI_MOVED: if (w && w->parent == root) { w->placed = true; configure(w, e.x, e.y, e.width, e.height, true); } break;
        case UI_CLOSE: if (w) close_window(w); break;
        case UI_MINIMIZED: if (w && w->minimized != e.on) { w->minimized = e.on; write_state(w); look_again(w); tell_watchers(w); } break;
        case UI_VISIBLE: if (w && w->visible != e.on) { w->visible = e.on; tell_watchers(w); damaged(w); } break;
        case UI_SCREENS: screens_changed(true); break;
        case UI_QUIT: for (struct window *k = root->bottom, *n; k; k = n) { n = k->above; if (k->managed && k->mapped) close_window(k); } break;
        case UI_FOCUS: focus_top(w); look_at_copies(); break;
        case UI_BLUR: if (focus && w && top_of(focus) == w) focus_top(NULL); break;
        default: input_event(&e);
        }
    }
}

void x11_main(int listener, const char *service) {
    pthread_setname_np("mast-x11");
    frames_service = service;
    for (const char *p = first_atoms; *p; p += strlen(p) + 1) atom(p);
    if (pipe(told)) abort();
    fcntl(told[0], F_SETFL, O_NONBLOCK);
    root = calloc(1, sizeof *root);
    add_thing(&root->d.thing, ROOT, WINDOW, NULL);
    root->visual = VISUAL, root->colormap = COLORMAP, root->mapped = true, root->has_background = true;
    manager = calloc(1, sizeof *manager);
    add_thing(&manager->d.thing, ROOT + 1, WINDOW, NULL);
    manager->input_only = true, manager->d.width = manager->d.height = 1, manager->override = true;
    link_window(manager, root, NULL);
    focus = pointed = root;
    screens_changed(false);
    uint32_t id = ROOT + 1;
    change_property(root, atom("_NET_SUPPORTING_WM_CHECK"), A_WINDOW, 32, 0, &id, 1);
    change_property(manager, atom("_NET_SUPPORTING_WM_CHECK"), A_WINDOW, 32, 0, &id, 1);
    change_property(manager, atom("_NET_WM_NAME"), atom("UTF8_STRING"), 8, 0, "Mast", 4);
    const uint32_t supported[] = {atom("_NET_SUPPORTING_WM_CHECK"), atom("_NET_WM_NAME"), atom("_NET_WM_STATE"), atom("_NET_WM_STATE_FULLSCREEN"), atom("_NET_WM_STATE_MAXIMIZED_VERT"),
        atom("_NET_WM_STATE_MAXIMIZED_HORZ"), atom("_NET_WM_STATE_ABOVE"), atom("_NET_WM_STATE_HIDDEN"), atom("_NET_WM_STATE_FOCUSED"), atom("_NET_ACTIVE_WINDOW"), atom("_NET_CLOSE_WINDOW"),
        atom("_NET_CLIENT_LIST"), atom("_NET_CLIENT_LIST_STACKING"), atom("_NET_WM_WINDOW_TYPE"), atom("_NET_WM_WINDOW_TYPE_NORMAL"), atom("_NET_WM_WINDOW_TYPE_DIALOG"),
        atom("_NET_WM_WINDOW_TYPE_SPLASH"), atom("_NET_FRAME_EXTENTS"), atom("_NET_REQUEST_FRAME_EXTENTS"), atom("_NET_WORKAREA"), atom("_NET_NUMBER_OF_DESKTOPS"), atom("_NET_CURRENT_DESKTOP"),
        atom("_NET_DESKTOP_GEOMETRY"), atom("_NET_WM_ICON"), atom("_NET_MOVERESIZE_WINDOW")};
    change_property(root, atom("_NET_SUPPORTED"), A_ATOM, 32, 0, supported, sizeof supported / 4);
    change_property(root, atom("_NET_NUMBER_OF_DESKTOPS"), A_CARDINAL, 32, 0, &(uint32_t){1}, 1);
    change_property(root, atom("_NET_CURRENT_DESKTOP"), A_CARDINAL, 32, 0, &(uint32_t){0}, 1);
    change_property(root, atom("_NET_ACTIVE_WINDOW"), A_WINDOW, 32, 0, &(uint32_t){0}, 1);

    uint32_t next_base = 0x200000;
    uint64_t shown = 0;
    struct pollfd *all = NULL;
    for (;;) {
        size_t n = 2, room = 2;
        for (struct client *c = clients; c; c = c->next) room++;
        all = realloc(all, room * sizeof *all);
        all[0] = (struct pollfd){listener, POLLIN, 0};
        all[1] = (struct pollfd){told[0], POLLIN, 0};
        bool again = false, dirty = false;
        for (struct client *c = clients; c; c = c->next) all[n++] = (struct pollfd){c->fd, (short)(alone && alone != c ? 0 : POLLIN) | (short)(c->out_size ? POLLOUT : 0), 0};
        for (struct window *w = root->bottom; w; w = w->above) dirty |= w->dirty && w->mapped;
        // Pictures go to the Mac's windows when the programs have nothing more to say for now, and at most 120 times a second.
        uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        int wait = !dirty ? -1 : now - shown >= 8000000 ? 0 : 1 + (int)((8000000 - (now - shown)) / 1000000);
        int ready = poll(all, (nfds_t)n, wait);
        if (dirty && (!ready || clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - shown > 32000000)) {
            for (struct window *w = root->bottom; w; w = w->above) if (w->dirty && w->mapped) show(w);
            shown = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        }
        if (ready <= 0) continue;
        if (all[1].revents) hear();
        n = 2;
        for (struct client *c = clients, *next; c && n < room; c = next, n++) {
            next = c->next;
            if (all[n].revents & (POLLIN | POLLHUP)) {
                if (c->in_room - c->in_size < 65536) c->in_room = c->in_room * 2 + 65536, c->in = realloc(c->in, c->in_room);
                ssize_t got = read(c->fd, c->in + c->in_size, c->in_room - c->in_size);
                if (got > 0) { c->in_size += (size_t)got; serve(c); }
                else if (!got || (errno != EAGAIN && errno != EINTR)) c->gone = true;
            }
        }
        // Those that waited for one that had the server alone.
        do {
            again = false;
            for (struct client *c = clients; c; c = c->next) if (!alone && c->in_size >= 4 && !c->gone) { size_t was = c->in_size; serve(c); again |= c->in_size != was; }
        } while (again);
        for (struct client *c = clients, *next; c; c = next) {
            next = c->next;
            if (c->out_size) flush(c);
        }
        for (bool gone = true; gone;) {
            gone = false;
            for (struct client *c = clients; c; c = c->next) if (c->gone) { client_end(c); gone = true; break; }
        }
        if (all[0].revents & POLLIN) {
            int fd = accept(listener, NULL, NULL);
            if (fd < 0) continue;
            fcntl(fd, F_SETFL, O_NONBLOCK);
            fcntl(fd, F_SETFD, FD_CLOEXEC);
            setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &(int){1}, sizeof(int));
            setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &(int){1 << 20}, sizeof(int));
            setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &(int){1 << 20}, sizeof(int));
            struct client *c = calloc(1, sizeof *c);
            c->fd = fd, c->base = next_base, c->next = clients;
            next_base += 0x200000;
            if (next_base >= 0x1FE00000) next_base = 0x200000;
            clients = c;
        }
    }
}
