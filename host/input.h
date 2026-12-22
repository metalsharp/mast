// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/input.h: what host/ui.m tells host/input.m of, on the main thread.
#pragma once
#include <stdint.h>

int mast_input_own(void);                                       // whether the program reads the keyboard itself
int mast_input_kept(int keyboard);                              // whether windows get no messages of the mouse or the keyboard
void mast_input_raw(int on);                                    // whether the runtime wants EV_RAW
void mast_input_key(uint32_t vk, uint32_t scan, int down, int repeat);  // scan: with 0x100 for the prefix E0
void mast_input_button(uint32_t number, int down);
void mast_input_wheel(int32_t right, int32_t away);
void mast_input_by(double x, double y);
#ifdef __OBJC__
@class NSEvent;
void mast_input_moved(NSEvent *e);
#endif
