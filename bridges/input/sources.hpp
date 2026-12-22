// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <algorithm>
#include "input.hpp"

// The mouse, the keyboard, then every controller that is there.
std::vector<std::shared_ptr<Source>> sources();
// As if every key and button of the keyboard and the mouse was let go: the program lost the keyboard.
void release_keys();
// DirectInput's product GUID of a USB vendor and product.
GUID source_product(WORD vendor, WORD model);
