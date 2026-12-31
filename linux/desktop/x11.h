// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// X11's own things: clients, windows, pixmaps and what is drawn with. Written from the X Window System Protocol, version 11 release
// 7.7, and the documents of its extensions.
#pragma once
#include "desktop.h"
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

enum { ROOT = 0x80, VISUAL = 0x21, VISUALS = 24, VISUAL_ALPHA = 0x40, COLORMAP = 0x60, KEYBOARD = 3, POINTER = 2 };

struct client {
    int fd;
    uint32_t base;
    uint16_t sequence;
    bool big, ready, gone;
    uint8_t *in, *out;
    size_t in_size, in_room, out_size, out_room;
    struct client *next;
};

enum kind { WINDOW = 1, PIXMAP, GC, FONT, CURSOR, PICTURE, GLYPHS, REGION, OTHER };
// Whatever has a number of X11's.
struct thing { uint32_t id; enum kind kind; struct client *owner; struct thing *next; };

struct drawable {
    struct thing thing;
    int width, height, depth, refs;
    uint32_t *bits;                 // a word for each pixel, whatever the depth
};
struct mask { struct client *client; uint32_t events; struct mask *next; };
struct xi_mask { struct client *client; uint16_t device; uint8_t bits[8]; struct xi_mask *next; };
struct property { uint32_t name, type; int format; size_t size; uint8_t *data; struct property *next; };
struct grab { struct client *client; uint32_t cursor, confine; uint16_t events, modifiers; uint8_t detail; bool owner_events, key; struct grab *next; };

struct window {
    struct drawable d;
    struct window *parent, *below, *above, *bottom, *top;   // siblings, and children
    int x, y, border, bit_gravity;
    uint32_t visual, background, colormap, cursor, border_pixel;
    struct drawable *background_pixmap;
    bool has_background, input_only, override, mapped, parent_background;
    uint32_t do_not_propagate;
    struct mask *masks;
    struct xi_mask *xi;
    struct property *properties;
    struct grab *grabs;
    // Of one in the root:
    bool managed, dirty, full_screen, above_all, maximized, minimized, placed, visible, moved;
    int normal_x, normal_y, normal_width, normal_height;
    IOSurfaceRef pictures[3];
    uint32_t looks;                 // a sum of its last ui_look, so that the same isn't told twice
    // Whose frames are shown in it, and who wants to hear of it:
    uint64_t frames;
    struct mask *watchers;
};
struct gc {
    struct thing thing;
    int function, line_width, line_style, cap, join, fill_style, fill_rule, tile_x, tile_y, subwindows, clip_x, clip_y, arc_mode;
    uint32_t planes, foreground, background, font;
    struct drawable *tile, *stipple, *mask;
    bool exposures, clipped;
    int clips;
    CGRect *clip;                   // of these whole numbers, with the clip's origin not yet added
    int dash_offset, dash_count;
    uint8_t dashes[32];
};
// Where one may draw: the drawable, and the clip of a GC or a picture.
struct within { int x1, y1, x2, y2, count, dx, dy; const CGRect *clip; const struct drawable *mask; };
bool inside(const struct within *w, int x, int y);
struct cursor { struct thing thing; struct ui_cursor *look; };

extern struct window *root;
extern struct client *clients;
extern struct ui_screen screens[8];
extern int screen_count;

// x11.c
void *thing(uint32_t id, enum kind kind);
struct drawable *drawable(uint32_t id);
struct window *window_of(uint32_t id);
void add_thing(struct thing *t, uint32_t id, enum kind kind, struct client *owner);
void remove_thing(struct thing *t);
void put(struct client *c, const void *data, size_t size);
void event(struct client *c, uint8_t *e32);         // sets its sequence
void event_long(struct client *c, uint8_t *e, size_t size);
uint32_t now_ms(void);
struct window *top_of(struct window *w);            // the one in the root, or NULL
bool viewable(const struct window *w);
void place(const struct window *w, int *x, int *y); // its corner on the screen
void damaged(struct window *w);
uint32_t atom(const char *name);
const char *atom_name(uint32_t atom);
struct property *property(const struct window *w, uint32_t name);
void send_masked(struct window *w, uint32_t mask, uint8_t *e);  // to all who asked for these events of w
void close_window(struct window *w);
void configure(struct window *w, int x, int y, int width, int height, bool from_mac);
void look_again(struct window *top);
void raise_window(struct window *top);              // in X11's order, as the Mac did
void change_property(struct window *w, uint32_t name, uint32_t type, int format, int mode, const void *data, size_t count);

// draw.c
void drawable_make(struct drawable *d, int width, int height, int depth);
void drawable_free(struct drawable *d);
void clear(struct window *w, int x, int y, int width, int height);
int draw_request(struct client *c, uint8_t *r, size_t size);    // -1: not one of these, else X11's error or 0
int render_request(struct client *c, uint8_t *r, size_t size);
// All that is to be seen of a window, or of the root with the windows in it: words of width * height, to free.
uint32_t *seen(struct window *w, bool frames);
void show(struct window *top);
void free_font(struct thing *t);
void free_drawing(struct thing *t);               // all but windows and regions
struct drawable *hold(struct drawable *d);         // a pixmap stays for those that hold it, also without its number
void drop(struct drawable **d);
void cursor_shape(struct ui_cursor **out, int kind, int width, int height, int hot_x, int hot_y);
bool color_named(const char *name, size_t size, uint32_t *rgb);

// input.c
int input_request(struct client *c, uint8_t *r, size_t size);
int xi_request(struct client *c, uint8_t *r, size_t size);
void input_event(const struct ui_event *e);
void input_fake(int kind, int detail, int x, int y, bool relative);
void input_window_gone(struct window *w);
void input_client_gone(struct client *c);
void input_hide(struct client *c, bool on);         // the cursor
void input_look(void);                              // windows moved below the pointer
void focus_top(struct window *w);
extern struct window *focus, *pointed;

// What answers are made with.
struct reply { uint8_t b[32]; };
static inline void set16(uint8_t *at, uint32_t v) { __builtin_memcpy(at, &(uint16_t){(uint16_t)v}, 2); }
static inline void set32(uint8_t *at, uint32_t v) { __builtin_memcpy(at, &v, 4); }
static inline uint16_t get16(const uint8_t *at) { uint16_t v; __builtin_memcpy(&v, at, 2); return v; }
static inline uint32_t get32(const uint8_t *at) { uint32_t v; __builtin_memcpy(&v, at, 4); return v; }
static inline int get16s(const uint8_t *at) { return (int16_t)get16(at); }
void answer(struct client *c, uint8_t *head, const void *more, size_t size);    // `head` is 32 bytes; pads and says the length
enum { BadRequest = 1, BadValue, BadWindow, BadPixmap, BadAtom, BadCursor, BadFont, BadMatch, BadDrawable, BadAccess, BadAlloc, BadColor, BadGC, BadIDChoice, BadName, BadLength, BadImplementation };
enum { EXT_BIG = 130, EXT_MISC, EXT_FIXES, EXT_RANDR, EXT_XI, EXT_RENDER, EXT_TEST, EXT_GENERIC, EXT_FRAMES, EXT_LAST = EXT_FRAMES };
enum { EVENT_FIXES = 90, EVENT_RANDR = 92, EVENT_FRAMES = 94, ERROR_FIXES = 140, ERROR_RANDR = 145, ERROR_XI = 150, ERROR_RENDER = 160 };
extern uint32_t bad_value;                          // what an error is about
