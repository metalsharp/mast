// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Wheels and sticks that play forces themselves. wheel.cpp has those that follow the USB standard for it: Device Class Definition for
// Physical Interface Devices (PID) 1.0, of the USB Implementers' Forum, by which a device says in its report descriptor what it can do and
// how it is told. logitech.cpp has Logitech's.
#pragma once
#include <cmath>
#include "hid.hpp"

// An effect as DirectInput has it: levels are to 10000, times in microseconds and angles in hundredths of a degree.
struct Play {
    uint32_t kind = 0;                  // the last digits of its GUID: 0 constant, 1 ramp, 2 to 6 waves, 7 to 10 spring, damper, inertia, friction
    DWORD duration = 0xFFFFFFFF, sample = 0, gain = 10000, delay = 0;
    std::vector<uint32_t> axes;         // the device's, by `Wheel::axis`
    double angle = 0;                   // where it comes from, from the first axis' upper end towards the second's: at 0 it pushes a wheel to the left
    bool shaped = false;
    DWORD envelope[4] = {};
    LONG value[4] = {};
    std::vector<LONG> conditions;       // six numbers each, as DICONDITION has them: one for all axes, or one for each
};
// A wave of height 1 at a part of its period, by the last digits of its GUID.
inline double wave_at(uint32_t kind, double p) {
    p -= std::floor(p);
    return kind == 2 ? (p < 0.5 ? 1 : -1) : kind == 3 ? std::sin(2 * M_PI * p) : kind == 4 ? 1 - 4 * std::fabs(p - 0.5) : kind == 5 ? 2 * p - 1 : 1 - 2 * p;
}
// What an envelope makes of a strength at a time in microseconds.
inline double enveloped(double most, double t, DWORD duration, bool shaped, const DWORD envelope[4]) {
    if (shaped && envelope[1] && t < envelope[1]) return envelope[0] + (most - envelope[0]) * t / envelope[1];
    if (shaped && envelope[3] && duration != 0xFFFFFFFF && duration - t < envelope[3]) return envelope[2] + (most - envelope[2]) * (duration - t) / envelope[3];
    return most;
}
class Wheel {
public:
    enum Part { EFFECT = 1, LEVELS = 2, SHAPE = 4, ALL = 7 };
    enum Command : WORD { ON = 0x97, OFF, STOP_ALL, RESET, PAUSE, GO_ON };
    virtual ~Wheel() = default;
    // Whether it is one. It may have to be asked, so never on the thread that hears its reports.
    virtual bool ready() { return true; }
    virtual bool plays(uint32_t kind) const = 0;
    virtual DWORD features() const = 0; // DIDC_ and DIEFT_'s bits
    // The place of an axis among those that have a motor, or -1.
    virtual int axis(WORD page, WORD usage) const = 0;
    // A place for an effect on the device: 0 if it is full.
    virtual uint32_t create(const Play &p) = 0;
    virtual void set(uint32_t block, const Play &p, int parts) = 0;
    virtual void start(uint32_t block, DWORD times, bool alone) = 0;
    virtual void stop(uint32_t block) = 0;
    virtual void free(uint32_t block) = 0;
    virtual void gain(DWORD g) = 0;
    virtual void command(Command c) = 0;
    virtual void center(bool on) {}     // whether the device's own spring is wanted while the program has no effects
    virtual void finish() = 0;          // waits until the device has been told everything, but not for long
    std::atomic<bool> held{false};      // a program has it
};
// Nothing if the device doesn't follow the standard.
std::shared_ptr<Wheel> open_wheel(const std::shared_ptr<hid::Device> &d);

namespace logitech {
std::shared_ptr<Wheel> open(const std::shared_ptr<hid::Device> &d);
bool is_wheel(const hid::Device &d);
// The output report that makes a wheel show itself as what it is, if it is posing as an older one or waits for a console. It goes then, and
// comes back as another device.
std::vector<uint8_t> waking(const hid::Device &d);
}
