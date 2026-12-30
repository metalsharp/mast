// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The desktop of a Linux program's session: windows for programs that speak X11, and sound for those that speak PulseAudio's
// protocol. It is one process of the Mac's beside the program's own, see README.md in the folder above.
//
// x11.c, draw.c and input.c run on one thread and own all that X11 has. ui.m has the Mac's windows, on the main thread. What
// goes from one to the other is a value, never something that both change.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <IOSurface/IOSurfaceRef.h>

// == What X11's thread asks of the Mac's windows ==

struct ui_look {
    int x, y, width, height;        // of the content, on X11's screen
    bool shown, framed, resizable, closable, full_screen, above, passive, opaque, minimized;
    int least_width, least_height, most_width, most_height;    // 0: any
    uint32_t over;                  // the window that it belongs to, or 0
    char title[256];
};
void ui_window(uint32_t id, const struct ui_look *look);
void ui_window_gone(uint32_t id);
void ui_picture(uint32_t id, IOSurfaceRef surface);     // what programs drew with X11; it is released when another took its place
// The frames of `number`, which a program draws with the GPU, are at this place of the window. 0 wide: nowhere.
void ui_frames(uint64_t number, uint32_t id, int x, int y, int width, int height, bool clipped);
IOSurfaceRef ui_frame_of(uint64_t number);              // the last one, to release, or NULL
void ui_raise(uint32_t id);
void ui_activate(uint32_t id);
void ui_icon(const uint32_t *pixels, int width, int height);
// A cursor of the Mac's by its number in X11's cursor font, or a picture, whose pixels are premultiplied; or none.
struct ui_cursor { int kind; int width, height, hot_x, hot_y; uint32_t pixels[]; };
enum { CURSOR_NONE = -1, CURSOR_PICTURE = -2 };
void ui_cursor(const struct ui_cursor *cursor);
void ui_capture(bool on);           // the mouse only says how far it moved
void ui_warp(int x, int y);
void ui_bell(void);
void ui_copy(const char *text, size_t size);
char *ui_paste(size_t *size);       // to free, or NULL
uint64_t ui_copies(void);           // changes when something else is copied on the Mac

struct ui_screen { uint32_t id; int x, y, width, height, work_x, work_y, work_width, work_height, millimeters_x, millimeters_y; double scale, rate; char name[32]; };
int ui_screens(struct ui_screen *out, int most);    // on X11's screen, the one with the menu bar first

// == And what those tell ==

struct ui_event {
    enum { UI_MOVED, UI_CLOSE, UI_FOCUS, UI_BLUR, UI_KEY, UI_MOTION, UI_BUTTON, UI_WHEEL, UI_LEFT, UI_SCREENS, UI_MINIMIZED, UI_VISIBLE, UI_QUIT } kind;
    uint32_t id;
    int x, y, width, height;        // of the pointer on X11's screen, or of the window's content
    double dx, dy;
    int code;                       // a key's as X11 has it, or a button's
    bool down, on;
    uint32_t locks;                 // bit 0: Caps Lock is on
};
void desktop_tell(const struct ui_event *event);

// == The rest ==

void x11_main(int socket, const char *service);     // on a thread of its own; `service` is where programs send their frames
void sound_main(int socket);                // likewise
void ui_main(const char *service) __attribute__((noreturn));
void keyboard_syms(uint32_t syms[256][4]);  // of the Mac's layout, for the keycodes of X11: plain, with Shift, with Option and with both
extern bool desktop_hidden;                 // for tests: nothing is on the Mac's screens and nothing is heard

// pads.cpp: controllers, which the listening socket's clients open, see ../pads.h. `folder` is the session's.
void pads_main(int listener, const char *folder);
