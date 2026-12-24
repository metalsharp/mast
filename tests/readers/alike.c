// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// alike.c [ROUNDS]: mast_alike against the same said one unit at a time, over texts at odd addresses that end where memory
// does, with letters, their other case, what lies beside the letters, and characters whose low byte looks like a letter's.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "readers.h"
static uint32_t seed = 1;
static uint32_t any(uint32_t below) { seed = seed * 1664525 + 1013904223; return (seed >> 8) % below; }
static int same(uint16_t a, uint16_t b, int fold) {
    if (a == b) return 1;
    return fold && (a ^ b) == 0x20 && (a | 0x20) >= 'a' && (a | 0x20) <= 'z';
}
int main(int count, char **list) {
    long rounds = count > 1 ? atol(list[1]) : 2000000, stopped = 0, whole = 0;
    static const uint16_t odd[] = { 0x40, 0x5B, 0x60, 0x7B, 0x141, 0x161, 0x6100, 0x4100, 0xE0, 0xC0, 0, 0x2061, 0x2041 };
    for (long r = 0; r < rounds; r++) {
        uint32_t n = any(70), m = any(4) ? n : any(70), off = any(2), off2 = any(2);
        int fold = any(2), rare = any(3) ? 200 : 4;
        uint8_t *a = malloc(2 * n + off + 1), *b = malloc(2 * m + off2 + 1), *at = a + off, *bt = b + off2;
        for (uint32_t i = 0; i < n || i < m; i++) {
            uint16_t c = any(8) ? 'A' + any(26) + (any(2) ? 0x20 : 0) : odd[any(13)], d = c;
            if (any(3) == 0 && (c | 0x20) >= 'a' && (c | 0x20) <= 'z') d ^= 0x20;
            if (any(rare) == 0) d = any(2) ? d ^ 0x20 : odd[any(13)];
            if (i < n) memcpy(at + 2 * i, &c, 2);
            if (i < m) memcpy(bt + 2 * i, &d, 2);
        }
        uint32_t least = n < m ? n : m, wanted = 0;
        while (wanted < least / 8 * 8) { uint16_t c, d; memcpy(&c, at + 2 * wanted, 2); memcpy(&d, bt + 2 * wanted, 2); if (!same(c, d, fold)) break; wanted++; }
        uint64_t got = mast_alike(at, 2 * n, bt, 2 * m, fold);
        if (got != wanted) { printf("alike: round %ld, %u and %u units, fold %d: %llu, not %u\n", r, n, m, fold, (unsigned long long)got, wanted); return 1; }
        if (wanted < least / 8 * 8) stopped++; else whole++;
        free(a); free(b);
    }
    printf("alike: %ld texts, %ld alike to their end and %ld not, 0 wrong\n", rounds, whole, stopped);
    return 0;
}
