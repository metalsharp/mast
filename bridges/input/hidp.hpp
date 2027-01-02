// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Report descriptors (Device Class Definition for Human Interface Devices 1.11, chapter 6.2.2), in the form that
// HidP_ functions work with: one block without pointers, as programs copy it.
#pragma once
#include "input.hpp"

namespace hid {

enum : uint8_t { INPUT, OUTPUT, FEATURE };
struct Item {
    uint8_t report, id, button, absolute, null, alias;
    WORD bits;                          // the main item's flags
    WORD page, usage_min, usage_max, string_min, string_max, designator_min, designator_max;
    WORD index_min, index_max;          // data indices
    WORD collection, size, count;       // the size of one in bits, and how many
    uint32_t at;                        // in bits from the start of the report, whose first byte is its number
    int32_t low, high, physical_low, physical_high;
    uint32_t exponent, units;
    uint8_t array;                      // each field has the number of a button that is pressed
};
struct Node { WORD usage, page, parent, children, next, first; uint32_t kind; };
struct Preparsed {
    char magic[8];
    uint32_t size;
    WORD usage, page, length[3], items, nodes, indices[3];
    const Item *item() const { return reinterpret_cast<const Item *>(this + 1); }
    const Node *node() const { return reinterpret_cast<const Node *>(item() + items); }
};
// The block of a descriptor's first top-level collection with the usage (any if 0), or nothing if it has none.
// `sizes` gets the bits of each report, by its kind and number.
using Sizes = std::map<std::pair<int, int>, uint32_t>;
std::vector<uint8_t> parse(const uint8_t *descriptor, size_t size, WORD page = 0, WORD usage = 0, Sizes *sizes = nullptr);
const Preparsed *check(const void *data);
uint32_t bits(const uint8_t *report, size_t size, uint32_t at, uint32_t count);

} // namespace hid
std::vector<mbi_export> hidp_exports();
std::vector<mbi_structure> hidp_structures();
