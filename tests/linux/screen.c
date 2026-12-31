// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// screen WORD…: does with the X server what a person would, for tests. It speaks the protocol itself and needs no library.
//   wait N        until N windows are to be seen, 10 seconds at most
//   gone          until none is
//   sleep MS
//   move X Y, press N, release N, click N, key CODE, down CODE, up CODE
//   shot FILE     all of the screen, as a BMP file
//   color X Y     the color there, as rrggbb
//   colors N      until the screen has at least N different colors, 10 seconds at most
//   list          each window at the top: its place, size and name
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static int s;
static uint32_t root;
static int width, height, test;
static uint16_t get16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t get32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void fail(const char *why) { fprintf(stderr, "screen: %s\n", why); exit(1); }
static void all(void *to, size_t n) { for (size_t at = 0; at < n;) { ssize_t r = read(s, (char *)to + at, n - at); if (r <= 0) fail("the server is gone"); at += (size_t)r; } }
static void ask(const void *r, size_t n) { if (write(s, r, n) != (ssize_t)n) fail("can't write"); }
// The next answer, whose rest is given, to free.
static uint8_t *answer(uint8_t head[32], const char *to) {
    do { all(head, 32); if (!head[0]) { fprintf(stderr, "screen: %s: error %d\n", to, head[1]); exit(1); } } while (head[0] != 1);
    size_t n = (size_t)get32(head + 4) * 4;
    uint8_t *more = malloc(n + 1);
    all(more, n);
    more[n] = 0;
    return more;
}
static void begin(void) {
    struct sockaddr_un a = {.sun_family = AF_UNIX, .sun_path = "/tmp/.X11-unix/X0"};
    s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (connect(s, (struct sockaddr *)&a, sizeof a)) fail("no X server");
    uint8_t hello[12] = {'l', 0, 11}, head[8];
    ask(hello, 12);
    all(head, 8);
    if (head[0] != 1) fail("refused");
    size_t n = (size_t)get16(head + 6) * 4;
    uint8_t *more = malloc(n), *at;
    all(more, n);
    at = more + 32 + (get16(more + 16) + 3) / 4 * 4 + more[21] * 8;
    root = get32(at), width = get16(at + 20), height = get16(at + 22);
    free(more);
    uint8_t name[16] = {98, 0, 4, 0, 5, 0, 0, 0, 'X', 'T', 'E', 'S', 'T'}, h[32];
    ask(name, 16);
    free(answer(h, "XTEST"));
    test = h[9];
}
static void fake(int kind, int detail, int x, int y) {
    uint8_t r[36] = {(uint8_t)test, 2, 9, 0, (uint8_t)kind, (uint8_t)detail};
    memcpy(r + 24, &(int16_t[]){(int16_t)x, (int16_t)y}, 4);
    ask(r, 36);
}
static int seen(int list) {
    uint8_t r[8] = {15, 0, 2}, h[32];
    memcpy(r + 4, &root, 4);
    ask(r, 8);
    uint8_t *more = answer(h, "QueryTree");
    int n = get16(h + 16), count = 0;
    for (int i = 0; i < n; i++) {
        uint8_t g[8] = {3, 0, 2}, a[32], b[32];
        memcpy(g + 4, more + i * 4, 4);
        ask(g, 8);
        // It may be gone meanwhile.
        do all(a, 32); while (a[0] > 1);
        if (!a[0]) continue;
        uint8_t rest[12];
        all(rest, 12);
        if (a[26] != 2 || get16(a + 12) == 2) continue;
        count++;
        if (!list) continue;
        g[0] = 14;
        ask(g, 8);
        free(answer(b, "GetGeometry"));
        uint8_t p[24] = {20, 0, 6};
        memcpy(p + 4, more + i * 4, 4);
        memcpy(p + 8, &(uint32_t[]){39, 0, 0, 64}, 16);
        ask(p, 24);
        uint8_t c[32], *name = answer(c, "GetProperty");
        printf("%d,%d %dx%d %.*s\n", (int16_t)get16(b + 12), (int16_t)get16(b + 14), get16(b + 16), get16(b + 18), (int)get32(c + 16), (char *)name);
        free(name);
    }
    free(more);
    fflush(stdout);
    return count;
}
static uint8_t *image(int x, int y, int w, int h) {
    uint8_t r[20] = {73, 2, 5}, head[32];
    memcpy(r + 4, &root, 4);
    memcpy(r + 8, &(uint16_t[]){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, 8);
    memset(r + 16, 0xFF, 4);
    ask(r, 20);
    return answer(head, "GetImage");
}
static int different(void) {
    uint8_t *p = image(0, 0, width, height);
    static uint8_t known[1 << 21];
    memset(known, 0, sizeof known);
    int n = 0;
    for (int i = 0; i < width * height; i++) {
        uint32_t v = get32(p + i * 4) & 0xFFFFFF;
        if (!(known[v >> 3] >> (v & 7) & 1)) known[v >> 3] |= (uint8_t)(1 << (v & 7)), n++;
    }
    free(p);
    return n;
}

int main(int argc, char **argv) {
    begin();
    for (int i = 1; i < argc; i++) {
        const char *w = argv[i];
        int a = i + 1 < argc ? atoi(argv[i + 1]) : 0, b = i + 2 < argc ? atoi(argv[i + 2]) : 0;
        if (!strcmp(w, "wait")) { int n = 0; while (seen(0) < a) { if (n++ > 200) fail("the window didn't come"); usleep(50000); } i++; }
        else if (!strcmp(w, "gone")) { int n = 0; while (seen(0)) { if (n++ > 200) fail("the window stayed"); usleep(50000); } }
        else if (!strcmp(w, "sleep")) usleep((useconds_t)a * 1000), i++;
        else if (!strcmp(w, "move")) fake(6, 0, a, b), i += 2;
        else if (!strcmp(w, "press")) fake(4, a, 0, 0), i++;
        else if (!strcmp(w, "release")) fake(5, a, 0, 0), i++;
        else if (!strcmp(w, "click")) fake(4, a, 0, 0), fake(5, a, 0, 0), i++;
        else if (!strcmp(w, "down")) fake(2, a, 0, 0), i++;
        else if (!strcmp(w, "up")) fake(3, a, 0, 0), i++;
        else if (!strcmp(w, "key")) fake(2, a, 0, 0), fake(3, a, 0, 0), i++;
        else if (!strcmp(w, "list")) seen(1);
        else if (!strcmp(w, "color")) { uint8_t *p = image(a, b, 1, 1); printf("%06x\n", get32(p) & 0xFFFFFF); free(p); i += 2; }
        else if (!strcmp(w, "colors")) { int n = 0, c; while ((c = different()) < a) { if (n++ > 60) { fprintf(stderr, "screen: only %d colors\n", c); return 1; } usleep(100000); } i++; }
        else if (!strcmp(w, "shot")) {
            FILE *f = fopen(argv[++i], "wb");
            if (!f) fail("can't write the file");
            uint8_t *p = image(0, 0, width, height), h[54] = {'B', 'M'};
            memcpy(h + 2, &(uint32_t[]){54 + (uint32_t)(width * height * 4), 0, 54, 40, (uint32_t)width, (uint32_t)-height}, 24);
            h[26] = 1, h[28] = 32;
            fwrite(h, 1, 54, f), fwrite(p, 4, (size_t)(width * height), f), fclose(f), free(p);
        } else fail(w);
    }
    // Until the server has done all of it.
    uint8_t r[4] = {43, 0, 1}, h[32];
    ask(r, 4);
    free(answer(h, "GetInputFocus"));
    return 0;
}
