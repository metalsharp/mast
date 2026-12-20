// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Damages files and gives them to Mast: fuzz WHAT FILE COUNT SEED WORK
//
//   inspect   a program, for mast_inspect in this process
//   launch    a program, which is started: any end of the program's will do, but not one of mast-host itself
//   hive      a program that is started in a container whose registry is damaged
//
// The same seed does the same. A file that shows a fault stays in the folder WORK, and its name is written out.

#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <mast/mast.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static uint64_t seed;
// SplitMix64, with each file's own start.
static uint64_t next(uint64_t *s) { uint64_t z = *s += 0x9E3779B97F4A7C15; z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9; z = (z ^ z >> 27) * 0x94D049BB133111EB; return z ^ z >> 31; }

static uint8_t *take(const char *name, size_t *size) {
    FILE *f = fopen(name, "rb"); if (!f) { perror(name); exit(2); }
    fseek(f, 0, SEEK_END); *size = ftell(f); rewind(f); uint8_t *p = malloc(*size + 1); fread(p, 1, *size, f); fclose(f); return p;
}
static void put(const char *name, const uint8_t *p, size_t n) { int f = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (f < 0 || write(f, p, n) != (ssize_t)n) { perror(name); exit(2); } close(f); }

static uint32_t get32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
// The parts of a program that a loader reads: its headers, and what its directories name.
static size_t place(uint64_t *r, const uint8_t *p, size_t n) {
    if (n < 0x200) return next(r) % n;
    uint32_t pe = get32(p + 0x3C);
    if (pe > n - 0x200) return next(r) % n;
    const uint8_t *h = p + pe;
    int sections = h[6] | h[7] << 8;
    switch (next(r) % 8) {
        case 0: return next(r) % 0x40;
        case 1: case 2: case 3: return pe + next(r) % (0x108 + 40 * (sections > 20 ? 20 : sections));
        case 7: return next(r) % n;
    }
    // The first code that runs, for the decoder: half of the time.
    if (next(r) % 2) {
        uint32_t entry = get32(h + 0x28);
        for (int i = 0; i < sections && pe + 0x108 + 40 * (i + 1) <= n; i++) {
            const uint8_t *s = h + 0x108 + 40 * i;
            uint32_t start = get32(s + 12), length = get32(s + 16), file = get32(s + 20);
            if (entry >= start && entry - start < length) { size_t to = file + (entry - start) + next(r) % 64; if (to < n) return to; }
        }
    }
    // One of 16 directories, through the sections.
    uint32_t at = get32(h + 0x88 + 8 * (next(r) % 16)), size = 256;
    for (int i = 0; i < sections && pe + 0x108 + 40 * (i + 1) <= n; i++) {
        const uint8_t *s = h + 0x108 + 40 * i;
        uint32_t start = get32(s + 12), length = get32(s + 16), file = get32(s + 20);
        if (at >= start && at - start < length) { size_t to = file + (at - start) + next(r) % size; if (to < n) return to; }
    }
    return pe + next(r) % 0x108;
}
static size_t damage(uint64_t *r, uint8_t *p, size_t n, int program) {
    static const uint32_t odd[] = {0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF, 0xFFFFF000, 0x1000};
    for (int i = 1 + next(r) % 6; i > 0; i--) {
        size_t at = program ? place(r, p, n) : next(r) % n;
        uint32_t v = odd[next(r) % 14];
        switch (next(r) % 6) {
            case 0: p[at] ^= 1 << next(r) % 8; break;
            case 1: p[at] = next(r); break;
            case 2: at &= ~(size_t)1; if (at + 2 <= n) memcpy(p + at, &v, 2); break;
            case 3: at &= ~(size_t)3; if (at + 4 <= n) memcpy(p + at, &v, 4); break;
            case 4: at &= ~(size_t)3; if (at + 4 <= n) { v = get32(p + at) + (next(r) % 33 - 16); memcpy(p + at, &v, 4); } break;
            case 5: { size_t from = next(r) % n, k = next(r) % 64; if (at + k <= n && from + k <= n) memmove(p + at, p + from, k); }
        }
    }
    return next(r) % 16 == 0 ? next(r) % (n + 1) : n;
}
// A hive's checksum would stop nearly every change, so it is made right for most of them.
static uint32_t crc(const uint8_t *p, size_t n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320 : 0); } return ~c; }
static void mend(uint64_t *r, uint8_t *p, size_t n) {
    for (size_t at = 16; at + 40 <= n;) { uint32_t size = get32(p + at); if (size < 40 || size > n - at || size & 7) break; uint32_t c = crc(p + at + 8, size - 8); if (next(r) % 32) memcpy(p + at + 4, &c, 4); at += size; }
}

static char current[1200];
static void crashed(int n) { char b[1300]; int k = snprintf(b, sizeof b, "signal %d with %s\n", n, current); write(1, b, k); _exit(1); }

static uint8_t *whole; static size_t length; static const char *work, *program; static _Atomic int bad, ends[4];
// Runs a program for at most two seconds. The codes that Mast itself ends with are in runtime/src/start.rt.
static int run(const char *name, mast_container *c) {
    mast_options o = {sizeof o, .container = c, .stdio = MAST_STDIO_NULL};
    mast_process *p;
    mast_status s = mast_launch(name, NULL, &o, &p);
    if (s != MAST_OK) { ends[0]++; return s == MAST_SYSTEM_ERROR || s == MAST_BROKEN_INSTALLATION ? -1 : 0; }
    __block int code; dispatch_semaphore_t done = dispatch_semaphore_create(0);
    mast_wait_async(p, dispatch_get_global_queue(0, 0), ^(int it) { code = it; dispatch_semaphore_signal(done); });
    if (dispatch_semaphore_wait(done, dispatch_time(0, 2 * NSEC_PER_SEC))) { mast_terminate(p); dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER); ends[3]++; code = 0; }
    else if (code == 0) ends[1]++; else ends[2]++;
    mast_release(p); dispatch_release(done);
    return code;
}


static void one(int i, int hive) {
    uint64_t r = seed + i * 0x100000001B3ull; char folder[1100], name[1200], own[1200];
    uint8_t *p = malloc(length + 1); memcpy(p, whole, length);
    size_t n = damage(&r, p, length, !hive);
    snprintf(folder, sizeof folder, "%s/%d", work, i); mkdir(folder, 0755);
    mast_container *c = NULL;
    if (hive) {
        mend(&r, p, n);
        // The program is the same one in a folder of its own, and so has a container of its own.
        snprintf(name, sizeof name, "%s/program.exe", folder); link(program, name);
        if (mast_container_for(name, &c) != MAST_OK) { atomic_fetch_add(&bad, 1); return; }
        snprintf(own, sizeof own, "%s/.mast.registry", mast_container_path(c));
        put(own, p, n);
    } else { snprintf(name, sizeof name, "%s/fuzz.exe", folder); put(name, p, n); if (mast_container_for(name, &c) != MAST_OK) c = NULL; }
    int code = run(name, c);
    int kept = code == -1 || (uint32_t)code == 0xE0000002;
    if (kept) { atomic_fetch_add(&bad, 1); printf("mast-host failed (%#x) with %s\n", code, hive ? own : name); }
    if (c) { if (!kept) mast_container_delete(c); mast_container_free(c); }
    if (!kept) { unlink(name); rmdir(folder); }
    free(p);
}

int main(int argc, char **argv) {
    if (argc != 7 && argc != 6) { fputs("fuzz inspect|launch|hive FILE COUNT SEED WORK [PROGRAM]\n", stderr); return 2; }
    whole = take(argv[2], &length); int count = atoi(argv[3]); seed = strtoull(argv[4], 0, 0); work = argv[5]; program = argv[6];
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!strcmp(argv[1], "inspect")) {
        for (int i = 1; i < 32; i++) if (i == SIGSEGV || i == SIGBUS || i == SIGILL || i == SIGTRAP || i == SIGABRT || i == SIGFPE || i == SIGALRM) signal(i, crashed);
        snprintf(current, sizeof current, "%s/inspect.exe", work);
        uint8_t *p = malloc(length + 1); int kinds[10] = {0};
        for (int i = 0; i < count; i++) {
            uint64_t r = seed + i * 0x100000001B3ull; memcpy(p, whole, length); size_t n = damage(&r, p, length, 1); put(current, p, n);
            mast_image_info info = {sizeof info}; alarm(5); mast_status s = mast_inspect(current, &info); alarm(0); kinds[s]++;
            if (!memchr(info.company, 0, 256) || !memchr(info.product, 0, 256) || !memchr(info.container_id, 0, 64)) { printf("a text without an end from %s\n", current); return 1; }
        }
        printf("inspect: %d files, %d read, %d refused\n", count, kinds[0], count - kinds[0]);
        return 0;
    }
    int hive = !strcmp(argv[1], "hive");
    dispatch_apply(count, dispatch_get_global_queue(0, 0), ^(size_t i) { one((int)i, hive); });
    printf("%s: %d files, %d refused, %d ended with 0, %d with another code, %d stopped after 2 s, %d faults of mast-host\n", argv[1], count, ends[0], ends[1], ends[2], ends[3], bad);
    return bad != 0;
}
