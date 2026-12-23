// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Pictures in memory in DirectDraw's pixel formats, and copies from one to another.
#pragma once
#include <algorithm>
#include <vector>
#include "ddraw.hpp"

constexpr DWORD fourcc(const char *t) { return DWORD(uint8_t(t[0]) | uint8_t(t[1]) << 8 | uint8_t(t[2]) << 16) | DWORD(uint8_t(t[3])) << 24; }
DDPIXELFORMAT rgb_format(DWORD bits);           // 8 with a palette, 16 as 565, 24 and 32
bool same_format(const DDPIXELFORMAT &a, const DDPIXELFORMAT &b);
bool is_blocks(const DDPIXELFORMAT &f);         // DXT1 to DXT5
bool is_yuv(const DDPIXELFORMAT &f);            // YUY2 and UYVY
bool is_indexed(const DDPIXELFORMAT &f);        // of 8 bits
DWORD pixel_bits(const DDPIXELFORMAT &f);       // 0 for a format that isn't known
// The bytes from one row to the next, and those of a whole picture. For blocks the first is of a row of them.
size_t row_bytes(const DDPIXELFORMAT &f, DWORD width);
size_t picture_bytes(const DDPIXELFORMAT &f, size_t pitch, DWORD height);

struct Picture {
    uint8_t *at;
    size_t pitch;
    LONG width, height;
    const DDPIXELFORMAT *format;
    const PALETTEENTRY *palette;                // of one that is indexed
};
struct Ramp { uint8_t red[256], green[256], blue[256]; };
struct How {
    bool source_key = false, dest_key = false, mirror_x = false, mirror_y = false;
    DDCOLORKEY source{}, dest{};
    int rop = 0xCC;                             // a raster operation's number, of those without a pattern
    const Ramp *ramp = nullptr;
};
inline RECT meet(const RECT &a, const RECT &b) { return { std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right), std::min(a.bottom, b.bottom) }; }
inline bool empty(const RECT &r) { return r.right <= r.left || r.bottom <= r.top; }

// Copies `from` of a picture to `to` of another, as large as that is, where it is in `clip`. False if the formats don't go
// together. The rectangles are inside of their pictures, but for `to`.
bool copy_pixels(const Picture &dest, const RECT &to, const RECT &clip, const Picture &source, const RECT &from, const How &how);
void fill_pixels(const Picture &dest, const RECT &box, DWORD value);
