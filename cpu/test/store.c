// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The store of translations with little room: functions that jump to one another run in any order while others are
// written anew, forgotten and given second addresses, and parts of the store are dropped all the time. What each run
// adds up to is known. `store [ROUNDS [MEGABYTES]]`.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>
#include "../state.h"

uint64_t x86_forget(uint64_t *state, uint64_t at, uint64_t size);
uint64_t x86_alias(uint64_t *state, uint64_t address, uint64_t stub);
uint64_t x86_wants_collect(void);
uint64_t x86_collect(uint64_t *state);
uint64_t x86_cache(uint64_t what);
uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }

#define CODE 0x800000000ull
#define SECOND 0x900000000ull
#define SPACE 64
#ifndef COUNT
#define COUNT (1 << 17)
#endif
static uint32_t add[COUNT], next[COUNT];
static uint64_t seed = 88172645463325252ull;
static uint64_t any(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; }

static void put(uint32_t i) {
    uint8_t *p = (uint8_t *)(CODE + (uint64_t)i * SPACE);
    add[i] = (uint32_t)any() & 0xFFFFFF;
    // The next one is further on, near or far, so each run ends.
    uint64_t by = any() % 5 == 0 ? any() % 20000 + 1 : any() % 40 + 1;
    next[i] = i + by < COUNT && any() % 12 ? i + (uint32_t)by : COUNT;
    p[0] = 0x48, p[1] = 0x05, memcpy(p + 2, &add[i], 4); // add rax, imm32
    if (next[i] == COUNT) { p[6] = 0xCC; return; }       // int3
    int32_t to = (int32_t)((next[i] - i) * SPACE) - 11;
    if (add[i] & 1) { p[6] = 0xE9, memcpy(p + 7, &to, 4); } // jmp
    else { // lea rcx, [rip + to]; jmp rcx
        to = (int32_t)((next[i] - i) * SPACE) - 13;
        p[6] = 0x48, p[7] = 0x8D, p[8] = 0x0D, memcpy(p + 9, &to, 4), p[13] = 0xFF, p[14] = 0xE1;
    }
}
int main(int argc, char **argv) {
    long rounds = argc > 1 ? atol(argv[1]) : 400000;
    setenv("MAST_CODE_CACHE", argc > 2 ? argv[2] : "4", 1);
    static uint64_t pages[0x8000];
    static uint8_t part[0x100000];
    if (mmap((void *)CODE, COUNT * SPACE, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return 1;
    pages[CODE >> 32] = (uint64_t)part;
    for (uint64_t at = 0; at < COUNT * SPACE; at += 0x1000) part[at >> 12] = PAGE_READ | PAGE_EXECUTE;
    for (uint32_t i = 0; i < COUNT; i++) put(i);
    _Alignas(16) static uint64_t state[0x280];
    long wrong = 0, second = 0, again = 0, longest = 0;
    double worst = 0;
    for (long round = 0; round < rounds; round++) {
        uint32_t i = (uint32_t)(any() % COUNT);
        memset(state, 0, 0x400);
        state[CPU_PAGES / 8] = (uint64_t)pages, state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes, state[CPU_FORMS / 8] = (uint64_t)x86_forms;
        if (any() % 8 == 0) {
            // A page of them is written, or only forgotten.
            uint32_t first = i & ~(uint32_t)(0x1000 / SPACE - 1);
            x86_forget(state, CODE + (uint64_t)first * SPACE, 0x1000);
            if (any() & 1) for (uint32_t k = 0; k < 0x1000 / SPACE; k++) if (any() & 1) put(first + k);
        }
        state[CPU_RIP / 8] = CODE + (uint64_t)i * SPACE;
        state[CPU_FLAGS / 8] = 0x202, state[CPU_MXCSR / 8] = 0x1F80;
        if (any() % 16 == 0 && x86_alias(state, SECOND + i, CODE + (uint64_t)i * SPACE)) state[CPU_RIP / 8] = SECOND + i, second++;
        uint64_t want = 0, stop;
        long steps = 0;
        for (uint32_t k = i; k < COUNT; k = next[k]) want += add[k], steps++;
        if (steps > longest) longest = steps;
        int dropped = 0;
    again:
        while ((stop = x86_run(state, 0)) == STOP_SAFEPOINT || x86_wants_collect()) {
            struct timespec a, b;
            clock_gettime(CLOCK_MONOTONIC, &a);
            x86_collect(state);
            clock_gettime(CLOCK_MONOTONIC, &b);
            double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
            if (ms > worst) worst = ms;
            state[0x320 / 8] = 0;
            if (stop != STOP_SAFEPOINT) break;
            dropped = 1;
        }
        // A second address goes with the part of the store that has its block, before the run began. It is given again then.
        if (stop == STOP_ACCESS && dropped && state[0] == 0 && state[CPU_RIP / 8] == SECOND + i) {
            again++, state[CPU_RIP / 8] = CODE + (uint64_t)i * SPACE;
            goto again;
        }
        if (stop != STOP_BREAKPOINT || state[0] != want) {
            if (wrong++ < 5) printf("store: round %ld from %u: %llx, %llx wanted, stop %llu\n", round, i, state[0], want, stop);
        }
    }
    printf("store: %ld runs of up to %ld functions, %ld by second addresses, %ld of them given again, %ld wrong; %llu collections dropped %llu blocks, at most %.2f ms\n",
           rounds, longest, second, again, wrong, x86_cache(0), x86_cache(1), worst);
    return wrong || !x86_cache(0);
}
