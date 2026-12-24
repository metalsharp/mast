// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The text conversions in Blood. It reads cases from text.py, each: kind (0 widens, 1 narrows), the page's bytes, the text's
// bytes, and them; and writes the answer's flag and size, and its bytes. With -s it says how fast they are.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "readers.h"

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e9 + t.tv_nsec; }
static void speed(const char *what, int kind, const uint8_t *text, size_t size, const uint8_t *page, size_t bytes) {
    static uint8_t to[1 << 19];
    long n = 1 + 40000000 / (long)(size + 16);
    double a = now();
    uint64_t sum = 0;
    for (long i = 0; i < n; i++) sum += kind ? mast_narrow(text, size, to, size / 2 * 3, page, bytes, 63) : mast_widen(text, size, to, size * 2, page, bytes);
    double t = (now() - a) / n;
    printf("  %-22s %6zu bytes: %9.1f ns, %7.0f MB/s%s\n", what, size, t, size / t * 1e3, sum ? "" : " ");
}
int main(int argc, char **argv) {
    if (argc > 1) {
        static uint8_t ascii[1 << 16], wide[1 << 17], mixed[1 << 16];
        for (int i = 0; i < 1 << 16; i++) ascii[i] = (uint8_t)(32 + i % 90), wide[2 * i] = ascii[i], mixed[i] = i % 8 == 6 ? 0xC3 : i % 8 == 7 ? 0xA9 : 'a';
        size_t sizes[] = {8, 64, 4096, 65536};
        for (int k = 0; k < 4; k++) speed("UTF-8, ASCII", 0, ascii, sizes[k], 0, 0), speed("UTF-8, an e' in 7", 0, mixed, sizes[k], 0, 0), speed("a page, 2 of 8 high", 0, mixed, sizes[k], wide, 256),
            speed("UTF-16, ASCII", 1, wide, sizes[k], 0, 0);
        return 0;
    }
    uint32_t head[3];
    while (fread(head, 4, 3, stdin) == 3) {
        size_t room = head[0] ? head[2] / 2 * 3 : head[2] * 2;
        // Each at the very end of its memory, and an odd address for some, with bytes around what is written.
        uint8_t *page = malloc(head[1] + 1), *text = malloc(head[2] + 1), *to = malloc(room + 64);
        if (fread(page, 1, head[1], stdin) != head[1] || fread(text, 1, head[2], stdin) != head[2]) return 1;
        memset(to, 0xA5, room + 64);
        uint8_t *at = to + 32 + head[2] % 2;
        uint64_t n = head[0] ? mast_narrow(text, head[2], at, room, page, head[1], 63) : mast_widen(text, head[2], at, room, page, head[1]);
        for (size_t i = 0; i < 32; i++) if (to[i] != 0xA5 || (at + room + i < to + room + 64 && at[room + i] != 0xA5)) return fprintf(stderr, "text: written outside\n"), 1;
        uint32_t answer[2] = {(uint32_t)(n >> 63), (uint32_t)(n & 0x7FFFFFFF) * (head[0] ? 1 : 2)};
        fwrite(answer, 4, 2, stdout);
        fwrite(at, 1, answer[1], stdout);
        free(page), free(text), free(to);
    }
    return 0;
}
