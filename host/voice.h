// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// voice.h: VoiceOver and the program's windows, see voice.m. All but mast_voice_told are for AppKit's thread.
#import <AppKit/AppKit.h>

// What a window's view answers. `id` is the runtime's number of the window.
NSArray *mast_voice_children(uint64_t id);
id mast_voice_focused(uint64_t id);
id mast_voice_hit(uint64_t id, NSPoint at);
// UI_VOICE, on any thread.
uint64_t mast_voice_told(uint64_t kind, uint64_t id, uint64_t b, uint64_t c, uint64_t d, uint64_t e);
// The steps `voice` and `voice-do` of a script, which run on its thread.
int mast_voice_write(uint64_t id, const char *path);
int mast_voice_do(uint64_t id, char *what);

// From ui.m.
void mast_ui_on_main(void (^work)(void));
void mast_ui_voice_event(uint64_t id, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
// A window's view, or nil; where a rectangle of its surface is on the Mac's screen; whether it has the keyboard; its title.
NSView *mast_ui_voice_view(uint64_t id);
NSRect mast_ui_voice_place(uint64_t id, NSRect r);
int mast_ui_voice_active(uint64_t id);
