// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Wheels and sticks that play forces themselves, by the USB standard for them: Device Class Definition for Physical Interface
// Devices (PID) 1.0, of the USB Implementers' Forum. The device says in its report descriptor what it can do and how it is told.
#pragma once
#include "hid.hpp"

// An effect as DirectInput has it: levels are to 10000, times in microseconds and angles in hundredths of a degree.
struct Play {
    uint32_t kind = 0;                  // the last digits of its GUID: 0 constant, 1 ramp, 2 to 6 waves, 7 to 10 spring, damper, inertia, friction
    DWORD duration = 0xFFFFFFFF, sample = 0, gain = 10000, delay = 0;
    std::vector<uint32_t> axes;         // the device's, by `Wheel::axis`
    double angle = 0;                   // where it pushes to, from the first axis towards the second
    bool shaped = false;
    DWORD envelope[4] = {};
    LONG value[4] = {};
    std::vector<LONG> conditions;       // six numbers each, as DICONDITION has them: one for all axes, or one for each
};
class Wheel {
public:
    enum Part { EFFECT = 1, LEVELS = 2, SHAPE = 4, ALL = 7 };
    enum Command : WORD { ON = 0x97, OFF, STOP_ALL, RESET, PAUSE, GO_ON };
    virtual ~Wheel() = default;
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
};
// Nothing if the device doesn't follow the standard.
std::shared_ptr<Wheel> open_wheel(const std::shared_ptr<hid::Device> &d);
