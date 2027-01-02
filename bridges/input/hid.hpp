// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The HID devices as Windows shows them: those that the Mac's IOKit has, but no keyboards and no mice, and the pads as
// Microsoft's controller.
#pragma once
#include "hidp.hpp"

namespace hid {

class Device {
public:
    std::string path;                   // of its interface, in lower case, "\\?\hid#..."
    std::string maker, name, serial;
    WORD vendor = 0, model = 0, version = 0;
    std::vector<uint8_t> preparsed;
    Sizes sizes;
    std::atomic<bool> there{true};
    std::shared_ptr<Source> source;     // for DirectInput, or none
    uint64_t raw = 0;                   // its handle for raw input
    std::function<void(const uint8_t *report, size_t size)> hears;      // each input report as it came, for the wheel's driver. Set before it is added
    const Preparsed *info() const { return check(preparsed.data()); }
    virtual ~Device() = default;
    // Reports as Windows has them, with the number first, 0 without one.
    virtual bool send(int type, const uint8_t *report, size_t size) { return false; }
    virtual bool get(int type, uint8_t *report, size_t size) { return false; }
};
// Those that are there, in the order in which they came.
std::vector<std::shared_ptr<Device>> devices();
std::shared_ptr<Device> by_path(const std::string &path);
// The one that the program has opened as this handle, or none.
std::shared_ptr<Device> by_handle(HANDLE h);
// A path as Windows gives it in most places: the device's part in capitals, and the class' GUID as it is.
std::string spelled(const std::string &path);
// Something that hears each input report of a device, on a thread that must not wait.
uint64_t listen(std::function<void(Device &, const uint8_t *report, size_t size)> l);
void unlisten(uint64_t n);
void leave();

} // namespace hid
