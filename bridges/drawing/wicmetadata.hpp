// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the codecs have of wicmetadata.cpp.
#pragma once
#include "wic.hpp"

namespace wic {

size_t size_of(uint16_t type);
std::u16string tag_name(uint32_t tag);

struct Tiff {
    const uint8_t *at = nullptr;
    size_t size = 0;
    bool little = true;
    uint32_t two(size_t i) const;
    uint32_t four(size_t i) const;
    bool open(const uint8_t *data, size_t n);
    // The directory at `where` with those below it, and where the next one is.
    uint32_t read(uint32_t where, Values &out, int depth = 0) const;
};
Bytes write_tiff_block(const Values &values);

} // namespace wic
