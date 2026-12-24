// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

// Shows a picture of 32 bits for each pixel, blue first, in a CAMetalLayer that is configured for its size: `fill` puts the
// rows, `stride` bytes apart, where the GPU reads them. Waits until the layer has room, which it has once for each refresh.
bool show_picture(void *layer, uint32_t width, uint32_t height, const std::function<bool(uint8_t *to, size_t stride)> &fill);
// Whether a layer is as this picture needs it, which another user of it may have changed.
bool layer_fits(void *layer, uint32_t width, uint32_t height);
void layer_release(void *layer);
