// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Pixels into a CAMetalLayer.
#pragma once
#include <cstddef>
#include <cstdint>

enum { D2_BGRA = 80, D2_RGBA = 70 };                    // of MTLPixelFormat
// Shows the picture, whose size and format the layer has already. False if the layer gives nothing to draw in.
bool d2_present(void *layer, const void *pixels, size_t stride, uint32_t width, uint32_t height);
