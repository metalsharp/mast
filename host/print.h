// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What runtime/src/printing.rt asks host/print.m, through mast_gdi. Lengths of paper are tenths of a millimetre, others are dots.
#pragma once
#include <stdint.h>

enum {
    PRINT_COUNT = 40, PRINT_ABOUT, PRINT_LETTER, PRINT_BEGIN, PRINT_PAGE, PRINT_END, PRINT_ABORT, PRINT_CHOSEN,
    PRINT_RAW, PRINT_RAW_NEW, PRINT_RAW_WRITE, PRINT_RAW_CLOSE, PRINT_ASK, PRINT_LAST = PRINT_ASK
};
typedef struct { uint64_t pixels, width, height, stride, paper_width, paper_height, x, y, dots; } PrintPage;
typedef struct { uint64_t paper, width, height, copies, duplex, color, collate; } PrintOptions;
typedef struct {
    uint64_t setup, printer, paper, width, height, landscape, copies, collate, ranged, from, to, pages, answer, to_file;
    int64_t margins[4];
} PrintAsk;
uint64_t mast_print(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
