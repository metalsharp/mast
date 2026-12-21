// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Runs each line of `blocks.py` twice: in the interpreter alone, and with the translator, which leaves what it lacks
// to the interpreter. Both end at the int3. It says what differs, and how many lines were alike.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "../state.h"

#define CODE 0x800001000ull
#define DATA 0x800003000ull
#define VECTORS 0x100
// With MOVED, the image of the code and its data is translated 64 KB higher and loaded here.
#define BY 0x10000ull

uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }

static uint64_t pages[0x8000];
static uint8_t part[0x100000];

static void prepare(uint64_t *state, const uint8_t *code, size_t size, const uint64_t *regs, uint64_t flags,
                    const uint8_t *data, const uint8_t *vectors) {
    memset((void *)CODE, 0xCC, 0x1000);
    memcpy((void *)CODE, code, size);
    memcpy((void *)DATA, data, 0x1000);
    memset(state, 0, 0x400);
    memcpy(state, regs, 16 * 8);
    state[CPU_RIP / 8] = CODE;
    state[CPU_FLAGS / 8] = flags;
    state[CPU_MXCSR / 8] = 0x1F80;
    state[CPU_X87_CONTROL / 8] = 0x37F;
    memcpy((uint8_t *)state + VECTORS, vectors, 0x100);
    state[CPU_PAGES / 8] = (uint64_t)pages;
    state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    state[CPU_FORMS / 8] = (uint64_t)x86_forms;
}

int main(void) {
    static char line[1 << 16];
    static uint8_t saved[1 << 20];
    int ahead = getenv("AHEAD") != NULL, moved = getenv("MOVED") != NULL;
    long loaded = 0;
    uint8_t *memory = mmap((void *)(CODE & ~0x3FFFull), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
    if (memory == MAP_FAILED) return perror("mmap"), 1;
    pages[CODE >> 32] = (uint64_t)part;
    part[(CODE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    part[(DATA >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    if (moved) {
        if (mmap((void *)((CODE + BY) & ~0x3FFFull), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return perror("mmap"), 1;
        part[((CODE + BY) >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
        part[((DATA + BY) >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    }
    _Alignas(16) static uint64_t one[0x80], two[0x80];
    static uint8_t data[0x1000], after[0x1000], vectors[0x100];
    long alike = 0, differ = 0, n = 0;
    srand(7);
    while (fgets(line, sizeof line, stdin)) {
        uint8_t code[4096];
        size_t size = 0;
        char *at = line;
        while (*at != ' ') { char t[3] = {at[0], at[1], 0}; code[size++] = (uint8_t)strtoul(t, 0, 16); at += 2; }
        uint64_t regs[16];
        for (int i = 0; i < 16; i++) regs[i] = strtoull(at, &at, 16);
        uint64_t flags = strtoull(at, &at, 16);
        uint64_t sites[64];
        int site_count = 0;
        while (*at == ' ') at++;
        if (*at == 'r') {
            at++;
            while (site_count < 64) { sites[site_count++] = strtoull(at, &at, 16); if (*at != ',') break; at++; }
        }
        for (int i = 0; i < 0x1000; i++) data[i] = (uint8_t)rand();
        for (int i = 0; i < 0x100; i++) vectors[i] = (uint8_t)rand();
        n++;
        prepare(one, code, size, regs, flags, data, vectors);
        uint64_t stop1 = x86_run(one, 100000);
        memcpy(after, (void *)DATA, 0x1000);
        prepare(two, code, size, regs, flags, data, vectors);
        // The code is new, so what was translated of the last line goes.
        x86_forget(two, CODE, 0x1000);
        if (ahead) {
            // Translated ahead, forgotten, and taken back from what was written, as a cached translation is.
            uint64_t low = CODE, high = CODE + 0x1000;
            if (moved) {
                // The same image higher, as a loader would put it there: its addresses of 64 bits move with it.
                memcpy((void *)(CODE + BY), (void *)CODE, 0x1000);
                for (int i = 0; i < site_count; i++) *(uint64_t *)(CODE + BY + sites[i]) += BY;
                // Its data differs, so that code reading there and not here is seen.
                for (int i = 0; i < 0x1000; i++) ((uint8_t *)(DATA + BY))[i] = (uint8_t)~data[i];
                low = CODE + BY;
                high = DATA + BY + 0x1000;
            }
            uint64_t start = low;
            uint64_t size = x86_ahead(two, &start, 1, low, high, saved, sizeof saved);
            x86_forget(two, CODE, 0x1000);
            if (size != 0) loaded += x86_load(two, saved, size, CODE);
        }
        uint64_t stop2 = x86_run(two, 0);
        int bad = stop1 != stop2 || memcmp(after, (void *)DATA, 0x1000) != 0;
        for (int i = 0; i < 16; i++) bad |= one[i] != two[i];
        bad |= one[CPU_RIP / 8] != two[CPU_RIP / 8];
        bad |= memcmp((uint8_t *)one + VECTORS, (uint8_t *)two + VECTORS, 0x100) != 0;
        bad |= (one[CPU_FLAGS / 8] & 0xFFF) != (two[CPU_FLAGS / 8] & 0xFFF);
        if (!bad) { alike++; continue; }
        if (++differ <= 5) {
            printf("differ: line %ld, stops %llu and %llu, rip %llx and %llx\n  %s", n, stop1, stop2, one[CPU_RIP / 8], two[CPU_RIP / 8], line);
            for (int i = 0; i < 16; i++)
                if (one[i] != two[i]) printf("  register %d: %016llx interpreted, %016llx translated\n", i, one[i], two[i]);
            for (int i = 0; i < 16; i++)
                if (memcmp((uint8_t *)one + VECTORS + 16 * i, (uint8_t *)two + VECTORS + 16 * i, 16) != 0) printf("  xmm%d differs\n", i);
            if ((one[CPU_FLAGS / 8] ^ two[CPU_FLAGS / 8]) & 0xFFF) printf("  flags %03llx and %03llx\n", one[CPU_FLAGS / 8] & 0xFFF, two[CPU_FLAGS / 8] & 0xFFF);
            for (int i = 0; i < 0x1000; i++)
                if (after[i] != ((uint8_t *)DATA)[i]) { printf("  memory at +%x: %02x and %02x\n", i, after[i], ((uint8_t *)DATA)[i]); break; }
        }
    }
    if (ahead) printf("blocks: %ld blocks translated ahead%s and loaded\n", loaded, moved ? " at another base" : "");
    printf("blocks: %ld runs alike, %ld differ\n", alike, differ);
    return differ != 0;
}
