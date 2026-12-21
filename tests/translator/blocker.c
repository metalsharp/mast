// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// blocker.dll: has shift.dll's preferred base and imports it, so that shift.dll is loaded after it, elsewhere.

#include <stdint.h>

__declspec(dllimport) uint64_t shift_work(uint64_t seed, int rounds);

__declspec(dllexport) uint64_t blocker_work(uint64_t seed, int rounds) { return shift_work(seed, rounds) ^ 1; }
