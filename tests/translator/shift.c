// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// shift.dll: work whose code has the image's own addresses in it, built with the large code model so that globals
// are reached through addresses of 64 bits as well as through RIP. run.sh loads it at its preferred base and at
// another, from the same cached translation.

#include <stdint.h>

static uint64_t table[256];
static const char *names[] = { "alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", "theta" };
static uint64_t (*steps[4])(uint64_t);

static uint64_t rotate(uint64_t x) { return (x << 13) | (x >> 51); }
#ifndef SALT
#define SALT 0
#endif
static uint64_t mix(uint64_t x) { return x * 0x9E3779B97F4A7C15ull + SALT; }
static uint64_t fold(uint64_t x) { return x ^ (x >> 29); }
static uint64_t twist(uint64_t x) { return x + table[x & 255]; }

static uint64_t pick(uint64_t x) {
    // A jump table.
    switch (x % 7) {
    case 0: return x + 11;
    case 1: return x ^ 0x5555;
    case 2: return x * 3;
    case 3: return x - 17;
    case 4: return rotate(x);
    case 5: return fold(x);
    default: return mix(x);
    }
}

__declspec(dllexport) uint64_t shift_work(uint64_t seed, int rounds) {
    steps[0] = rotate;
    steps[1] = mix;
    steps[2] = fold;
    steps[3] = twist;
    for (int i = 0; i < 256; i++) table[i] = mix(seed + (uint64_t)i);
    uint64_t x = seed;
    for (int r = 0; r < rounds; r++) {
        x = steps[r & 3](x);
        x = pick(x);
        const char *n = names[x & 7];
        while (*n) x = x * 31 + (uint8_t)*n++;
        // An address of the image itself, which differs with the base, kept out of the result.
        x += (uint64_t)(uintptr_t)&table[r & 255] - (uint64_t)(uintptr_t)table;
    }
    return x;
}

__declspec(dllexport) const void *shift_place(void) { return (const void *)shift_work; }
