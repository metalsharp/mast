// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/layout.h: the keyboard's layout, from host/locale.m for the key events of host/ui.m.
#pragma once
#include <stdint.h>

// Reads the Mac's layouts, on the main thread. 1 if the one in use is another than before.
int mast_layout_load(void);
// Hears when the Mac's layout changes, on the main thread, and tells `changed`.
void mast_layout_watch(void (*changed)(void));
// For tests: the next of the layouts is in use, and `changed` is told.
void mast_layout_next(void);
// The number of the layout in use, an HKL, and whether it is the US one, for which nothing here is asked.
uint32_t mast_layout_now(void);
int mast_layout_us(void);
// The scan code and the virtual key of a Mac key code in the layout in use; 0 if they are as on the US keyboard.
int mast_layout_key(unsigned code, uint64_t *scan, uint64_t *vk);
// The virtual key of a scan code, or 0.
uint64_t mast_layout_vk(uint64_t scan);
// What a key types, as EV_KEY's c has it for such a layout: the unit, a second one at bit 16, bit 32 for a dead key and
// bit 33, for that the runtime takes it as it is. m has the modifiers of EV_KEY's d; Control and Alt are AltGr. A dead key
// waits here for the next one.
uint64_t mast_layout_typed(uint64_t scan, uint64_t m);
