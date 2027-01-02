// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the parts of the input bridge have for each other.
#pragma once
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include "../common/windows.hpp"
#include "pads.hpp"

// What a pad says it is where a program asks for numbers: Microsoft's Xbox 360 controller, which programs of every age
// know, whatever the pad is.
constexpr WORD PAD_VENDOR = 0x045E, PAD_PRODUCT = 0x028E, PAD_VERSION = 0x0114;

// Something with controls, for DirectInput: the keyboard, the mouse, a pad, or a HID device.
struct Control {
    enum Kind : uint8_t { axis, button, pov } kind = button;
    bool relative = false;
    WORD page = 0, usage = 0;           // HID's
    WORD instance = 0;                  // its number among the controls of its kind, or a key's code
    LONG min = 0, max = 0;              // what it gives
    std::string name;
};
class Wheel;
class Source {
public:
    enum Kind { mouse, keyboard, pad, stick, wheel, other } kind = other;
    std::string name;
    GUID instance{}, product{};
    WORD vendor = 0, model = 0, page = 1, usage = 5;
    int number = -1;                    // a pad's place, for DIPROP_JOYSTICKID
    std::string path;                   // of its HID interface, if it has one
    std::vector<Control> controls;
    bool rumbles = false;               // it has motors, which take 0 to 0xFFFF: the heavy one and the light one
    virtual void rumble(uint16_t, uint16_t) {}
    // A wheel or a stick that plays forces itself has this. It is another one once the device was away and is back.
    std::shared_ptr<Wheel> driver();
    std::shared_ptr<Wheel> unasked_driver() { std::lock_guard g(lock); return motors; }     // which may turn out to be none
    void driver(std::shared_ptr<Wheel> w) { std::lock_guard g(lock); motors = std::move(w); }
    bool has_forces() { return rumbles || driver(); }
    // For DirectInput, the forces of a pad with motors are on its first two axes, as a joystick's are.
    bool takes_force(uint32_t control) { return motor_of(control) >= 0; }
    int motor_of(uint32_t control);     // its place among the axes with a motor, or -1
    virtual ~Source() = default;

    // A change of a control: for a relative one, by how much. Changes of one `turn` came together.
    struct Change { uint32_t control; LONG value; };
    using Listener = std::function<void(const std::vector<Change> &changes, DWORD milliseconds)>;
    uint64_t listen(Listener l) { std::lock_guard g(lock); listeners[++last] = std::move(l); return last; }
    void unlisten(uint64_t n) { std::lock_guard g(telling); std::lock_guard h(lock); listeners.erase(n); }
    // The values now; of relative ones 0.
    std::vector<LONG> values() { std::lock_guard g(lock); return state; }
    bool there() const { return present; }
    void gone() { present = false; }
    void back() { present = true; }
    void set(const std::vector<Change> &changes, uint64_t ticks);
protected:
    std::mutex lock, telling;
    std::map<uint64_t, Listener> listeners;
    uint64_t last = 0;
    std::vector<LONG> state;
    std::shared_ptr<Wheel> motors;
    std::atomic<bool> present{true};
};
// For a controller that has just come: the source of the same one from before it went, if a program still has that open, and
// otherwise the one that was made for it. So a program's device can be acquired again as its controller is back.
std::shared_ptr<Source> returned(std::shared_ptr<Source> made);
// The HID devices that aren't the framework's pads, as sources, see hid.cpp.
std::vector<std::shared_ptr<Source>> hid_sources();
// The number of milliseconds that GetTickCount gives.
DWORD tick_count();

std::vector<mbi_module> xinput_modules();
std::vector<mbi_module> dinput_modules();
std::vector<mbi_interface> dinput_interfaces();
std::vector<mbi_structure> dinput_structures();
std::vector<mbi_module> hid_modules();
std::vector<mbi_module> setup_modules();
std::vector<mbi_structure> setup_structures();
// A HID device came or went, for those who asked with CM_Register_Notification. It only notes it, so it never waits.
void device_told(const std::string &path, bool came);
