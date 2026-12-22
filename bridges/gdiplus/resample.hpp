// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// An image's colours at places between its pixels, by GDI+'s interpolation modes.
#pragma once
#include "gdiplus.hpp"

struct Sampler {
    std::shared_ptr<const Pixels> image;
    INT wrap = WrapClamp, mode = 3;
    ARGB outside = 0;
    bool half = false;                  // whether a pixel's middle is half a pixel in, see PixelOffsetMode
    Xform to;                           // from the target's pixels, their middles at .5, to the image's
    // `to` leads to the image's coordinates; an image that gets smaller is made so first by the modes of high quality.
    void prepare();
    void row(int x, int y, int n, ARGB *out) const;
    bool exact() const { return plain_move; }           // whether pixels go to pixels unchanged
private:
    bool plain_move = false;
    int dx = 0, dy = 0;
    ARGB texel(int x, int y) const;
};
