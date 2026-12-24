// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Unpacks cabinets with the readers in Blood alone, without Mast, and gives the sum of each file. `unpack CABINET...` prints
// them, `unpack -t N CABINET` does it N times and prints the speed, and `unpack -b N CABINET` spoils a few bytes each time:
// the readers have to come back, whatever they are given, and write nowhere but where they may.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "readers.h"

#define EDGE 64
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint64_t bad, good, trapped;
static int code;

// Memory with an edge on both sides that nobody may write to.
static void *with_edges(size_t n) { uint8_t *p = malloc(n + 2 * EDGE); memset(p, 0xA5, n + 2 * EDGE); memset(p + EDGE, 0, n); return p + EDGE; }
static void look_at_edges(uint8_t *p, size_t n) {
  for (int i = 0; i < EDGE; i++) if (p[i - EDGE] != 0xA5 || p[n + i] != 0xA5) { printf("written outside of its memory\n"); exit(2); }
  free(p - EDGE);
}

static uint64_t folder(const uint8_t *c, size_t size, uint32_t at, int blocks, int kind, int extra, uint8_t *out, uint64_t room, int broken, unsigned *seed) {
  size_t window = (kind & 15) == 3 ? (size_t)1 << (kind >> 8 & 31) : 0x10000;
  size_t words = (kind & 15) == 3 ? mast_lzx_words() : mast_mszip_words(), bytes = mast_lzx_bytes();
  if (window > 0x200000) return 0;
  uint8_t *w = with_edges(window), *lengths = with_edges(bytes), *frame = with_edges(0x8000), *in = malloc(0x10000);
  uint32_t *kept = with_edges(4 * words);
  uint64_t n = 0;
  for (; blocks && at + 8 + extra <= size; blocks--) {
    unsigned packed = u16(c + at + 4), plain = u16(c + at + 6);
    at += 8 + extra;
    if (at + packed > size || plain > 0x8000 || n + plain > room) break;
    memcpy(in, c + at, packed);
    if (broken && packed && rand_r(seed) % 3 == 0) for (int i = rand_r(seed) % 4; i >= 0; i--) in[rand_r(seed) % packed] = (uint8_t)rand_r(seed);
    if (broken && packed && rand_r(seed) % 16 == 0) packed = rand_r(seed) % packed;
    int ok = 1;
    const uint8_t *from = frame;
    if ((kind & 15) == 1) { ok = mast_mszip(in, packed, w, window, kept, words, plain); from = w + 0x8000 - plain; }
    else if ((kind & 15) == 3) ok = mast_lzx(in, packed, frame, plain, w, window, kept, words, lengths, bytes);
    else if (packed == plain) from = in;
    else ok = 0;
    if (ok) good++; else { bad++; if (blood_last_trap_code()) { trapped++; code = blood_last_trap_code(); } if (!broken) { printf("a bad block, %llu bytes into its folder\n", n); exit(1); } break; }
    memcpy(out + n, from, plain);
    n += plain;
    at += u16(c + at - 4 - extra);
  }
  look_at_edges(w, window);
  look_at_edges(lengths, bytes);
  look_at_edges(frame, 0x8000);
  look_at_edges((uint8_t *)kept, 4 * words);
  free(in);
  return n;
}

int main(int argc, char **argv) {
  int times = 1, broken = 0, first = 1;
  if (argc > 3 && argv[1][0] == '-') { broken = argv[1][1] == 'b'; times = atoi(argv[2]); first = 3; }
  unsigned seed = 1;
  for (int a = first; a < argc; a++) {
    FILE *f = fopen(argv[a], "rb");
    if (!f) { perror(argv[a]); return 1; }
    fseek(f, 0, SEEK_END);
    size_t size = ftell(f);
    rewind(f);
    uint8_t *c = malloc(size + 64);
    if (fread(c, 1, size, f) != size || memcmp(c, "MSCF", 4)) { printf("no cabinet: %s\n", argv[a]); return 1; }
    fclose(f);
    int folders = u16(c + 26), files = u16(c + 28), flags = u16(c + 30), data = 0, extra = 0, p = 36;
    if (flags & 4) { p += 4 + u16(c + 36); extra = c[38]; data = c[39]; }
    for (int i = (flags & 1 ? 2 : 0) + (flags & 2 ? 2 : 0); i; i--) p += strlen((char *)c + p) + 1;
    uint64_t room = 1ull << 31, all = 0;
    uint8_t *out = malloc(room);
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int t = 0; t < times; t++) for (int i = 0; i < folders; i++) {
      const uint8_t *e = c + p + i * (8 + extra);
      uint64_t n = folder(c, size, u32(e), u16(e + 4), u16(e + 6), data, out, room, broken, &seed);
      all += n;
      if (times > 1) continue;
      const uint8_t *q = c + u32(c + 16);
      for (int k = 0; k < files; k++) {
        const char *name = (const char *)q + 16;
        uint64_t length = u32(q), place = u32(q + 4);
        if (u16(q + 8) == i) {
          if (place + length > n) { printf("%s isn't all there\n", name); return 1; }
          uint32_t a1 = 1, a2 = 0;
          for (uint64_t j = 0; j < length; j++) { a1 = (a1 + out[place + j]) % 65521; a2 = (a2 + a1) % 65521; }
          printf("%08x %llu %s\n", a2 << 16 | a1, length, name);
        }
        q += 17 + strlen(name);
      }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double s = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
    if (broken) printf("%d times with spoiled bytes: %llu blocks good, %llu refused, %llu of them by a trap (%d), %.1f s\n", times, good, bad, trapped, code, s);
    else if (times > 1) printf("%.0f MB/s\n", all / s / 1e6);
    free(out);
    free(c);
  }
}
