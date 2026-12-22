// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The game controllers that the Mac's GameController framework knows, as four pads with an Xbox controller's controls.
// XInput and DirectInput are both on it, so they agree on which pad is which.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace pads {

constexpr uint32_t MOST = 4;
enum : uint16_t { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, START = 0x10, BACK = 0x20, LEFT_STICK = 0x40, RIGHT_STICK = 0x80, LEFT_SHOULDER = 0x100,
    RIGHT_SHOULDER = 0x200, GUIDE = 0x400, A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000 };

struct State {
    uint16_t buttons = 0;
    uint8_t left = 0, right = 0;                    // the triggers
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;         // up and right are positive
    bool operator==(const State &) const = default;
};
enum class Kind { xbox, playstation, other };
struct Info {
    std::string name;                   // what the Mac calls it
    Kind kind = Kind::xbox;
    uint64_t identity = 0;              // the same each time that this controller is there, as far as the Mac tells
    bool wireless = false, rumbles = false;
    int battery = -1;                   // in percent, or -1 if it has none or doesn't say
};

// Begins looking for controllers. The first call waits a moment for those that are connected already.
void start();
// Whether there is a pad in the place, its state, and a number that is another one after each change.
bool state(uint32_t pad, State &out, uint32_t *packet = nullptr);
bool info(uint32_t pad, Info &out);
// The two motors, 0 to 0xFFFF: the left with the low frequency, and the right with the high one.
void rumble(uint32_t pad, uint16_t low, uint16_t high);
// Called at each change, on a thread that must not wait: with a pad's new state, or `there` false when it has gone.
using Listener = std::function<void(uint32_t pad, bool there, const State &state)>;
uint64_t listen(Listener listener);
void unlisten(uint64_t number);
void leave();
// Whether the framework takes care of a device, an IOHIDDeviceRef.
bool handles(void *device);
// What Metal calls the GPU.
std::string gpu();

} // namespace pads
