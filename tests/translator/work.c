// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Work for the translator: a table CRC, sorting with a function to compare, a compressor and its decompressor, and a
// sieve. It prints a digest of all that, which must be the same however the code runs.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static uint32_t table[256];

static void make_table(void) {
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        table[i] = c;
    }
}

static uint32_t crc(const uint8_t *p, size_t n, uint32_t c) {
    c = ~c;
    while (n--) c = table[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return ~c;
}

static int compare(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

// A small compressor of the LZ77 kind: literals, and copies of up to 18 bytes from up to 4095 back.
static size_t squeeze(const uint8_t *in, size_t n, uint8_t *out) {
    size_t o = 0, i = 0;
    int head[4096];
    memset(head, -1, sizeof head);
    while (i < n) {
        size_t flag = o++;
        uint8_t bits = 0;
        for (int k = 0; k < 8 && i < n; k++) {
            int best = 0, from = 0;
            if (i + 3 <= n) {
                unsigned h = (in[i] * 2654435761u ^ in[i + 1] * 40503u ^ in[i + 2]) & 4095;
                int c = head[h];
                head[h] = (int)i;
                if (c >= 0 && i - (size_t)c < 4096) {
                    int len = 0;
                    while (len < 18 && i + len < n && in[c + len] == in[i + len]) len++;
                    if (len >= 3) { best = len; from = (int)(i - (size_t)c); }
                }
            }
            if (best) {
                bits |= (uint8_t)(1 << k);
                out[o++] = (uint8_t)(from & 0xFF);
                out[o++] = (uint8_t)(((from >> 8) << 4) | (best - 3));
                i += (size_t)best;
            } else {
                out[o++] = in[i++];
            }
        }
        out[flag] = bits;
    }
    return o;
}

static size_t unsqueeze(const uint8_t *in, size_t n, uint8_t *out) {
    size_t i = 0, o = 0;
    while (i < n) {
        uint8_t bits = in[i++];
        for (int k = 0; k < 8 && i < n; k++) {
            if (bits & (1 << k)) {
                int from = in[i] | ((in[i + 1] >> 4) << 8), len = (in[i + 1] & 15) + 3;
                i += 2;
                for (int j = 0; j < len; j++, o++) out[o] = out[o - (size_t)from];
            } else {
                out[o++] = in[i++];
            }
        }
    }
    return o;
}

int main(int argc, char **argv) {
    // work.exe [ROUNDS [SIZE]]: SIZE is the log2 of the text's bytes, 20 if not given.
    int rounds = argc > 1 ? atoi(argv[1]) : 1;
    int size = argc > 2 ? atoi(argv[2]) : 20;
    make_table();
    size_t n = (size_t)1 << size;
    int count = (int)(n / 5), most = (int)(n * 2);
    uint8_t *text = malloc(n), *packed = malloc(n * 2), *back = malloc(n);
    uint32_t *numbers = malloc(sizeof(uint32_t) * count);
    char *sieve = malloc(most);
    uint32_t seed = 12345, digest = 0;
    // Text that repeats in places, as text does.
    const char *words[] = {"translate ", "block ", "register ", "the ", "of ", "x86 ", "arm64 ", "chain ", "page ", "flags "};
    for (size_t i = 0; i < n;) {
        seed = seed * 1103515245 + 12345;
        const char *w = words[(seed >> 16) % 10];
        for (size_t k = 0; w[k] && i < n; k++) text[i++] = (uint8_t)w[k];
        if ((seed >> 8) % 7 == 0 && i < n) text[i++] = (uint8_t)(seed >> 24);
    }
    for (int round = 0; round < rounds; round++) {
        digest = crc(text, n, digest);
        size_t p = squeeze(text, n, packed);
        size_t q = unsqueeze(packed, p, back);
        if (q != n || memcmp(back, text, n) != 0) { printf("the round trip failed\n"); return 1; }
        digest = crc(packed, p, digest);
        for (int i = 0; i < count; i++) { seed = seed * 1664525 + 1013904223; numbers[i] = seed; }
        qsort(numbers, count, sizeof numbers[0], compare);
        for (int i = 1; i < count; i++) if (numbers[i - 1] > numbers[i]) { printf("not sorted\n"); return 1; }
        digest = crc((uint8_t *)numbers, sizeof(uint32_t) * count, digest);
        memset(sieve, 1, most);
        int primes = 0;
        for (int i = 2; i < most; i++) if (sieve[i]) { primes++; for (int j = i * 2; j < most; j += i) sieve[j] = 0; }
        digest ^= (uint32_t)primes;
        if (round == 0) printf("packed %zu bytes to %zu; %d primes\n", n, p, primes);
    }
    printf("digest %08x\n", digest);
    return 0;
}
