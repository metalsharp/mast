// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Effects: what changes a bitmap's pixels, by its parameters.
#pragma once
#include "gdiplus.hpp"

struct Effect {
    uint32_t tag = 0x45666665;
    int kind = 0;
    std::vector<uint8_t> parameters;
    Status apply(Pixels &p, const Box &area) const;
};
inline bool good(const Effect *e) { return good(e, 0x45666665); }
