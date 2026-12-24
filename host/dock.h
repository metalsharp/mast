// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/dock.m's functions, for host/ui.m.

#include <stdint.h>

// ITaskbarList3's progress on the Dock icon: its state, a TBPF_ (0 none, 1 without an end, 2 usual, 4 an error, 8 paused), or -1 to
// leave it, and how far it is, of 1000, or -1.
void mast_dock_progress(int64_t state, int64_t value);
// The small icon over the program's: 32 bits of premultiplied alpha, and its width | height << 32; none if `pixels` is 0.
void mast_dock_mark(uint64_t pixels, uint64_t size);
// What a call of FlashWindowEx asked for, for the tests' log.
void mast_dock_log(const char *line);
// The display's ramp: 256 values each of 16 bits for red, green and blue, or 0 for the Mac's own. It holds while the program is
// in front in full screen, which mast_dock_front tells.
void mast_dock_gamma(const uint16_t *ramp);
void mast_dock_front(int front);
