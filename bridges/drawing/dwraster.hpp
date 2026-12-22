// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Glyphs as pixels, and what dwrite.dll has for drawing with them.
#pragma once
#include "dwfont.hpp"

namespace dw {

enum class Edges { Hard, Gray, Third };                 // one bit, one value, or one for each third of a pixel
struct Mask {
    int32_t left = 0, top = 0;
    size_t width = 0, height = 0, step = 1;             // step: bytes of a pixel, 3 for thirds
    Bytes bytes;
};
// The glyphs of a run, which `to` takes from the run's units (y down, from its origin) to pixels.
Mask glyph_mask(const DWRITE_GLYPH_RUN &run, FontFace &face, const CGAffineTransform &to, Edges edges);

struct Params { float gamma = 1.8f, contrast = 0.5f, gray_contrast = 1, level = 1; UINT geometry = 1, mode = 0, fit = 0; };
IDWriteRenderingParams3 *new_params(const Params &p);
HRESULT new_analysis(const DWRITE_GLYPH_RUN *run, const CGAffineTransform &to, UINT mode, UINT measuring, UINT antialias, IDWriteGlyphRunAnalysis **out);
IDWriteGdiInterop1 *new_interop(IDWriteFactory *factory);
// The present run of one of ours, for the bridge itself.
const DWRITE_COLOR_GLYPH_RUN1 *color_run(IDWriteColorGlyphRunEnumerator1 *runs);
HRESULT new_color_runs(float x, float y, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *about, UINT formats, UINT measuring, UINT palette, IDWriteColorGlyphRunEnumerator1 **out);

} // namespace dw
