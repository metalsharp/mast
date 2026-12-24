// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The memory for the readers in Blood, see readers/: they get slices of it, take nothing themselves and write nowhere else.
#include <stdint.h>
#include <stdlib.h>
#include "build/readers/readers.h"

#define BLOCK 0x8000
// What is kept of a cabinet's folder while it is unpacked. Its parts follow it.
struct folder {
    uint64_t lzx, window_size, words, bytes;
    uint8_t *window, *frame, *lengths;
    uint32_t *kept;
};

// `kind` is the folder's, as [MS-CAB] has it: 1 for MSZIP, 3 for LZX with the window's size above. 0 for any other.
uint64_t mast_folder_begin(uint64_t kind) {
    uint64_t lzx = (kind & 15) == 3, size = kind >> 8 & 31;
    if (!lzx && (kind & 15) != 1) return 0;
    if (lzx && (size < 15 || size > 21)) return 0;
    uint64_t window = lzx ? (uint64_t)1 << size : 2 * BLOCK;
    uint64_t words = lzx ? mast_lzx_words() : mast_mszip_words(), bytes = lzx ? mast_lzx_bytes() : 0;
    struct folder *f = calloc(1, sizeof *f + 4 * words + window + BLOCK + bytes);
    if (!f) return 0;
    f->lzx = lzx;
    f->window_size = window;
    f->words = words;
    f->bytes = bytes;
    f->kept = (uint32_t *)(f + 1);
    f->window = (uint8_t *)(f->kept + words);
    f->frame = f->window + window;
    f->lengths = f->frame + BLOCK;
    return (uint64_t)f;
}

// Unpacks the next block: where its `plain` bytes are until the next call, or 0 if the data is bad.
uint64_t mast_folder_block(uint64_t folder, uint64_t data, uint64_t packed, uint64_t plain) {
    struct folder *f = (struct folder *)folder;
    if (plain > BLOCK) return 0;
    if (f->lzx) return mast_lzx((const uint8_t *)data, packed, f->frame, plain, f->window, f->window_size, f->kept, f->words, f->lengths, f->bytes) ? (uint64_t)f->frame : 0;
    return mast_mszip((const uint8_t *)data, packed, f->window, f->window_size, f->kept, f->words, plain) ? (uint64_t)(f->window + BLOCK - plain) : 0;
}

void mast_folder_end(uint64_t folder) { free((void *)folder); }
