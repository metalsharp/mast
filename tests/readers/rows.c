// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// rows.c [ROUNDS]: the rows of pixels in readers/pixels.blood against the same sums done one pixel at a time, over rows of random
// lengths and pixels, whose memory ends where they do.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "readers.h"
static uint64_t seed = 1;
static uint32_t any(void) { seed = seed * 6364136223846793005ull + 1442695040888963407ull; return (uint32_t)(seed >> 32); }
static uint32_t rop3(uint32_t code, uint32_t p, uint32_t s, uint32_t d) {
    uint32_t r = 0;
    for (int i = 0; i < 8; i++) if (code >> i & 1) r |= (i & 4 ? p : ~p) & (i & 2 ? s : ~s) & (i & 1 ? d : ~d);
    return r & 0xFFFFFF;
}
static uint32_t blend(uint32_t sp, uint32_t dp, uint32_t sca, int own) {
    uint32_t sa = own ? (sp >> 24) * sca / 255 : sca, out = 0;
    for (int ch = 0; ch < 24; ch += 8) {
        uint32_t sc = sp >> ch & 255, dc = dp >> ch & 255, v = own ? sc * sca / 255 + dc * (255 - sa) / 255 : (sc * sa + dc * (255 - sa)) / 255;
        out |= (v > 255 ? 255 : v) << ch;
    }
    return out | (sa + (dp >> 24) * (255 - sa) / 255) << 24;
}
static uint32_t nearest(const uint32_t *t, uint32_t n, uint32_t p) {
    uint32_t best = 0; int64_t least = INT64_MAX;
    for (uint32_t i = 0; i < n; i++) {
        int64_t far = 0;
        for (int c = 0; c < 24; c += 8) { int64_t k = (int64_t)(t[i] >> c & 255) - (p >> c & 255); far += k * k; }
        if (far < least) { least = far; best = i; }
    }
    return best;
}
static uint32_t shared(uint32_t v, int bits) { uint32_t m = (1u << bits) - 1; return (v * 255 + m / 2) / m; }
static int wrong(const char *what, long round, uint32_t at, uint32_t got, uint32_t want) { printf("rows: %s, round %ld, pixel %u: %08x, not %08x\n", what, round, at, got, want); return 1; }
int main(int count, char **list) {
    long rounds = count > 1 ? atol(list[1]) : 200000;
    // Every pair of alphas and colors that a blend can have, for one channel in each place.
    for (uint32_t a = 0; a < 256; a++) for (uint32_t s = 0; s < 256; s++) {
        uint32_t from[256], to[256], was[256];
        for (uint32_t d = 0; d < 256; d++) { from[d] = s * 0x1010101; to[d] = was[d] = d * 0x1010101; }
        for (int own = 0; own < 2; own++) {
            memcpy(to, was, sizeof to);
            mast_row_blend(to, 256, from, 256, a, own);
            for (uint32_t d = 0; d < 256; d++) if (to[d] != blend(from[d], was[d], a, own)) return wrong("every blend", a, d, to[d], blend(from[d], was[d], a, own));
        }
    }
    for (long r = 0; r < rounds; r++) {
        uint32_t n = any() % 40, few = any() % 3 == 0;
        uint32_t *from = malloc(4 * n + 1), *to = malloc(4 * n + 1), *was = malloc(4 * n + 1);
        for (uint32_t i = 0; i < n; i++) { from[i] = few ? (any() % 4) * 0x404040 : any(); to[i] = was[i] = any(); }
        uint32_t code = any() % 4 ? any() % 256 : 0xCC, paint = any(), alpha = any() % 256, own = any() % 2, key = few ? 0x404040 : any();
        mast_row_rop(to, n, from, n, code, paint);
        for (uint32_t i = 0; i < n; i++) if (to[i] != rop3(code, paint, from[i], was[i])) return wrong("raster operation", r, i, to[i], rop3(code, paint, from[i], was[i]));
        memcpy(to, was, 4 * n); mast_row_blend(to, n, from, n, alpha, own);
        for (uint32_t i = 0; i < n; i++) if (to[i] != blend(from[i], was[i], alpha, own)) return wrong("blend", r, i, to[i], blend(from[i], was[i], alpha, own));
        memcpy(to, was, 4 * n); mast_row_key(to, n, from, n, key);
        for (uint32_t i = 0; i < n; i++) { uint32_t w = (from[i] ^ key) & 0xFFFFFF ? from[i] & 0xFFFFFF : was[i]; if (to[i] != w) return wrong("key", r, i, to[i], w); }
        uint32_t *places = malloc(4 * n + 1);
        for (uint32_t i = 0; i < n; i++) places[i] = any() % (n + 2);
        mast_row_pick(to, n, from, n, places, n);
        for (uint32_t i = 0; i < n; i++) { uint32_t w = places[i] < n ? from[places[i]] : 0; if (to[i] != w) return wrong("pick", r, i, to[i], w); }
        // Other depths, both ways.
        uint32_t colors = any() % 257, table[256], known[2 * 64] = { 0 };
        for (uint32_t i = 0; i < colors; i++) table[i] = any();
        static const uint32_t depths[] = { 8, 16, 17, 24 }, bytes[] = { 1, 2, 2, 3 };
        for (int k = 0; k < 4; k++) {
            uint32_t depth = depths[k], size = bytes[k] * n;
            uint8_t *packed = malloc(size + 1);
            for (uint32_t i = 0; i < size; i++) packed[i] = (uint8_t)any();
            if (mast_row_read((uint8_t *)to, 4 * n, packed, size, depth, table, colors) != n) return wrong("read's count", r, n, depth, n);
            for (uint32_t i = 0; i < n; i++) {
                uint32_t v = k == 1 || k == 2 ? packed[2 * i] | packed[2 * i + 1] << 8 : 0, w;
                if (depth == 8) w = packed[i] < colors ? table[packed[i]] & 0xFFFFFF : 0;
                else if (depth == 24) w = packed[3 * i] | packed[3 * i + 1] << 8 | packed[3 * i + 2] << 16;
                else if (depth == 17) w = shared(v >> 11, 5) << 16 | shared(v >> 5 & 63, 6) << 8 | shared(v & 31, 5);
                else { uint32_t a = v >> 10 & 31, b = v >> 5 & 31, c = v & 31; w = (a << 3 | a >> 2) << 16 | (b << 3 | b >> 2) << 8 | (c << 3 | c >> 2); }
                if (to[i] != w) return wrong("read", r, i, to[i], w);
            }
            if (depth == 8) {
                if (mast_row_match(packed, n, from, n, table, colors, known, 2 * 64) != n) return wrong("match's count", r, n, 0, n);
                for (uint32_t i = 0; i < n; i++) if (packed[i] != nearest(table, colors, from[i])) return wrong("match", r, i, packed[i], nearest(table, colors, from[i]));
            } else {
                if (mast_row_write(packed, size, (uint8_t *)from, 4 * n, depth) != n) return wrong("write's count", r, n, depth, n);
                for (uint32_t i = 0; i < n; i++) {
                    uint32_t p = from[i], R = p >> 16 & 255, G = p >> 8 & 255, B = p & 255, w, got;
                    if (depth == 24) { w = p & 0xFFFFFF; got = packed[3 * i] | packed[3 * i + 1] << 8 | packed[3 * i + 2] << 16; }
                    else { w = depth == 17 ? R >> 3 << 11 | G >> 2 << 5 | B >> 3 : R >> 3 << 10 | G >> 3 << 5 | B >> 3; got = packed[2 * i] | packed[2 * i + 1] << 8; }
                    if (got != w) return wrong("write", r, i, got, w);
                }
            }
            free(packed);
        }
        free(from); free(to); free(was); free(places);
    }
    printf("rows: every blend and %ld rounds of each, 0 wrong\n", rounds);
    return 0;
}
