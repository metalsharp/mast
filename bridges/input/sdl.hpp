// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The controllers that the Mac's GameController framework leaves out, by SDL 3's drivers: Valve's Steam Controllers,
// Microsoft's Xbox 360 controllers with a cable, 8BitDo's in all of their modes, and what else SDL knows. See pads.mm, which
// gives them a place among the pads.
#pragma once
#include "pads.hpp"

namespace sdl {

// All are called on the thread of SDL's. `id` is the controller's own, and never used again.
struct Events {
    void (*arrived)(uint32_t id, const pads::Info &info);
    void (*changed)(uint32_t id, const pads::State &state);
    void (*left)(uint32_t id);
};
// Begins, and waits until those that are connected already were told of, but no longer than a moment. SDL is opened from the
// framework's Libraries/Bundled; without it there are none.
void start(const Events &events);
void rumble(uint32_t id, uint16_t low, uint16_t high);
// Whether one of these controllers is such a device, so that DirectInput doesn't have it twice.
bool serves(uint16_t vendor, uint16_t product);
// Stops the motors and gives the controllers back.
void leave();

} // namespace sdl
