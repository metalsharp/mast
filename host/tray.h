// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/tray.m's functions, for host/ui.m.

#include <stdint.h>

// What of an icon changes. runtime/src/tray.rt has the same numbers.
enum { MAST_TRAY_ICON = 1, MAST_TRAY_TIP = 2, MAST_TRAY_HIDDEN = 4, MAST_TRAY_GONE = 8 };
// An icon, by its number from 1 on: its pixels, 32 bits of premultiplied alpha, its width | height << 32, and its tip in UTF-16.
uint64_t mast_tray_set(uint64_t number, uint64_t what, uint64_t pixels, uint64_t size, uint64_t text, uint64_t count);
// Its left, top, right and bottom on the screen; 0 if they aren't known.
uint64_t mast_tray_place(uint64_t number, int64_t *to);
// A balloon of an icon, or none any more if it has no text.
uint64_t mast_tray_notice(uint64_t number, uint64_t silent, uint64_t title, uint64_t title_count, uint64_t text, uint64_t count);
// For scripts: a click, "left", "right" or "double", or "snap PATH" for its picture, and one on the balloon.
void mast_tray_click(int number, const char *how);
void mast_tray_notice_click(int number);
