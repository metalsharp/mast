// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DirectInput's action maps: the program's DIACTIONFORMAT, and which control an action's semantic number is for.
#pragma once
#include "input.hpp"

constexpr DWORD ACTION_FORCE = 1, ACTION_APP_MAPPED = 2, ACTION_APP_NO_MAP = 4, ACTION_NO_RANGE = 8;            // DIA_
constexpr DWORD HOW_UNMAPPED = 0, HOW_APP_REQUESTED = 2, HOW_DEFAULT = 0x20;                                    // DIAH_

// One DIACTION, where the program has it: uAppData and the name are as wide as its pointers.
struct Action {
    uint8_t *at;
    static size_t p() { return host->narrow ? 4 : 8; }
    static DWORD size() { return host->narrow ? 40 : 48; }
    template <class T> T &field(size_t o) const { return *reinterpret_cast<T *>(at + o); }
    uint64_t data() const { uint64_t v = 0; memcpy(&v, at, p()); return v; }
    DWORD semantic() const { return field<DWORD>(p()); }
    DWORD flags() const { return field<DWORD>(p() + 4); }
    GUID &device() const { return field<GUID>(2 * p() + 8); }
    DWORD &object() const { return field<DWORD>(2 * p() + 24); }
    DWORD &how() const { return field<DWORD>(2 * p() + 28); }
};
struct ActionFormat {
    uint8_t *at;
    bool wide;                          // the W form
    static size_t p() { return host->narrow ? 4 : 8; }
    DWORD number(size_t o) const { return *reinterpret_cast<const DWORD *>(at + o); }
    DWORD size() const { return host->narrow ? (wide ? 588 : 328) : wide ? 600 : 336; }
    bool good() const { return at && number(0) == size() && number(4) == Action::size() && number(8) == number(12) * 4 && number(12) && actions(); }
    DWORD count() const { return number(12); }
    uint8_t *actions() const { uint64_t v = 0; memcpy(&v, at + 16, p()); return reinterpret_cast<uint8_t *>(v); }
    Action action(DWORD i) const { return { actions() + size_t{i} * Action::size() }; }
    DWORD buffer() const { return number(p() + 36); }
    LONG least() const { return static_cast<LONG>(number(p() + 40)); }
    LONG most() const { return static_cast<LONG>(number(p() + 44)); }
};

// For each action the control of the device that it is for, or ~0. A control is for one action only.
std::vector<uint32_t> map_actions(const Source &source, const ActionFormat &format);
