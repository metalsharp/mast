// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// compose.h: what a window shows of DirectComposition's visuals. runtime/src/dcomp.rt writes the list at each Commit, and bridge-ui.m makes
// Core Animation's layers of it.

#pragma once
#include <stdint.h>

enum { PART_VISUAL = 1, PART_MATRIX, PART_MOVE, PART_SCALE, PART_TURN, PART_SKEW, PART_CLIP };
enum { VISUAL_HIDDEN = 1, VISUAL_NEAREST = 2 };

// A visual, then its transforms in their order and its clip, then the next one. A visual comes after its parent, and after the siblings that
// are behind it. 48 bytes.
typedef struct {
    uint32_t kind;
    uint32_t parent;                // the number of the visual that it is in, from 1, or 0
    uint64_t surface;               // a composition surface's number, or 0
    uint32_t flags, zero;
    // VISUAL: its offset, and its opacity. MATRIX: 11, 12, 21, 22, 31, 32. MOVE: x, y. SCALE: x, y, and its middle. TURN: degrees, and its
    // middle. SKEW: two angles in degrees, and its middle. CLIP: left, top, right, bottom, and the radius of its corners.
    float f[6];
} MastPart;

// The list for one of a window's two trees, the one below its children or the one above them, `numbers` as ASK_WINDOW gives them. None: the tree
// is gone.
uint64_t mast_bridge_compose(uint64_t hwnd, uint64_t above, uint64_t parts, uint64_t count, const int64_t *numbers);
