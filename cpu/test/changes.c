// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Code that writes code: a loop changes the constant of a function in another page and calls it, many times, with
// the translator. Each call has to see the constant just written. Then functions so small that a block has them within it.

#include <pthread.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>
#include "../state.h"

#define CODE 0x800001000ull
#define MADE 0x800002000ull
#define DATA 0x800003000ull

uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }

uint64_t x86_cache(uint64_t what);
uint64_t x86_collect(uint64_t *state);

// Runs until something else than a collection stops it.
static uint64_t run(uint64_t *state) {
    uint64_t stop;
    while ((stop = x86_run(state, 0)) == STOP_SAFEPOINT) { x86_collect(state); state[0x320 / 8] = 0; }
    return stop;
}

// Small functions, which a block has within it instead of a call: CALLERS programs that each call one of FUNCTIONS, on their own
// page, on others and across the end of one. Functions and callers change all the time, as the runtime would tell the translator,
// in a code cache that has no room for all of it, and what runs has to be what is there.
#define CALLERS 600
#define FUNCTIONS 400
#define PLACE 0x800100000ull
#define PAGES 256ull
static int functions(uint64_t *state, uint8_t *part, long rounds) {
    if (mmap((void *)PLACE, PAGES << 12, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return perror("mmap"), 1;
    for (uint64_t i = 0; i < PAGES; i++) part[(PLACE >> 12) + i & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    memset((void *)PLACE, 0xCC, PAGES << 12);
    static uint32_t constant[FUNCTIONS];
    static int calls[CALLERS];
    // Callers have 64 bytes near the start of a quarter of a page, functions 8 at the end of one, some of them across it.
    #define CALLER(i) (PLACE + ((uint64_t)(i) * 7 % (PAGES * 4 - 4) << 10) + 0x10)
    #define FUNCTION(i) (PLACE + ((uint64_t)(i) * 13 % (PAGES * 4 - 4) << 10) + 0x400 - ((i) % 3 == 0 ? 4 : 16))
    uint64_t collected = x86_cache(0), marks = 0;
    srand(3);
    long wrong = 0;
    for (long n = 0; n < rounds; n++) {
        int f = n < FUNCTIONS ? (int)n : rand() % FUNCTIONS, c = n < CALLERS ? (int)n : rand() % CALLERS;
        if (n < FUNCTIONS || rand() % 4 == 0) {
            // lea eax, [rcx + imm32]; ret
            uint8_t code[7] = {0x8D, 0x81, 0, 0, 0, 0, 0xC3};
            constant[f] = (uint32_t)rand();
            memcpy(code + 2, &constant[f], 4);
            memcpy((void *)FUNCTION(f), code, 7);
            x86_forget(state, FUNCTION(f), 7);
        }
        if (n < CALLERS || rand() % 8 == 0) {
            // mov ecx, 5; call; mov r8, rax; mov ecx, r8d; call; int3
            uint8_t code[] = {0xB9, 5, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0x49, 0x89, 0xC0, 0x44, 0x89, 0xC1, 0xE8, 0, 0, 0, 0, 0xCC};
            calls[c] = n < FUNCTIONS ? (int)(rand() % (n + 1)) : rand() % FUNCTIONS;
            int32_t one = (int32_t)(FUNCTION(calls[c]) - CALLER(c) - 10), two = one - 11;
            memcpy(code + 6, &one, 4);
            memcpy(code + 17, &two, 4);
            memcpy((void *)CALLER(c), code, sizeof code);
            x86_forget(state, CALLER(c), sizeof code);
        }
        // Now and then a breakpoint in a function, which no thread here has on.
        if (rand() % 512 == 0) { uint64_t list[] = {FUNCTION(rand() % FUNCTIONS) + (rand() & 1 ? 6 : 0)}; x86_breaks(state, list, (uint64_t)(rand() & 1)); marks++; }
        for (int k = 0; k < 4; k++) {
            int i = n < CALLERS ? rand() % (int)(n + 1) : rand() % CALLERS;
            state[4] = DATA + 0xF00;
            state[CPU_RIP / 8] = CALLER(i);
            uint64_t stop = run(state);
            uint32_t want = 5 + 2 * constant[calls[i]];
            if (stop != STOP_BREAKPOINT || (uint32_t)state[0] != want || state[4] != DATA + 0xF00) {
                if (wrong++ < 5) printf("changes: round %ld, caller %d of function %d: stop %llu, %08x, and %08x wanted\n", n, i, calls[i], stop, (uint32_t)state[0], want);
            }
        }
    }
    x86_breaks(state, NULL, 0);
    printf("changes: small functions, %ld rounds, %ld wrong, %llu collections, %llu breakpoints, %llu addresses\n", rounds, wrong, x86_cache(0) - collected, marks, x86_cache(3));
    // Once all of it is forgotten, no list has any of it.
    x86_forget(state, PLACE, PAGES << 12);
    x86_forget(state, CODE & ~0xFFFull, 0x3000);
    uint64_t left = x86_cache(3);
    if (left != 0) printf("changes: %llu addresses are left\n", left);
    return wrong != 0 || left > 64;
}

// Programs that go round without a jump back, each until the thread is asked to stop: by a push and a return alone, by a jump through a
// register between two such, and by calls through a register of a function that only returns. One that never looks hangs the runtime.
static void *ask(void *state) {
    usleep(30000);
    __atomic_store_n((uint64_t *)state + 0x320 / 8, 1, __ATOMIC_SEQ_CST);
    return NULL;
}
static int rounds_end(uint64_t *state) {
    static const struct { const char *name; uint8_t code[32]; } all[] = {
        // push rax; ret
        {"push and ret", {0x50, 0xC3}},
        // jmp rcx; at 10: push rax; ret
        {"jmp, push and ret", {0xFF, 0xE1, [0x10] = 0x50, 0xC3}},
        // call rcx; push rax; ret; at 10: lea edx, [rdx + 1]; ret
        {"call, push and ret", {0xFF, 0xD1, 0x50, 0xC3, [0x10] = 0x8D, 0x52, 0x01, 0xC3}},
        // at 0: push rcx; ret; at 10: push rax; ret
        {"two of push and ret", {0x51, 0xC3, [0x10] = 0x50, 0xC3}}};
    int wrong = 0;
    for (int k = 0; k < 4; k++) {
        uint64_t at = PLACE + 0x800;
        memset((void *)at, 0xCC, 64);
        memcpy((void *)at, all[k].code, 32);
        x86_forget(state, at, 64);
        state[0] = at;
        state[1] = at + 0x10;
        state[4] = DATA + 0xF00;
        state[CPU_RIP / 8] = at;
        state[0x320 / 8] = 0;
        pthread_t other;
        pthread_create(&other, NULL, ask, state);
        alarm(10);
        uint64_t stop = x86_run(state, 0);
        alarm(0);
        pthread_join(other, NULL);
        state[0x320 / 8] = 0;
        if (stop != STOP_SAFEPOINT) { printf("changes: %s: stop %llu\n", all[k].name, stop); wrong = 1; }
    }
    printf("changes: programs that go round by returns stop when asked\n");
    return wrong;
}

int main(int argc, char **argv) {
    static uint64_t pages[0x8000];
    static uint8_t part[0x100000];
    long rounds = argc > 1 ? atol(argv[1]) : 10000;
    if (mmap((void *)(CODE & ~0x3FFFull), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return 1;
    pages[CODE >> 32] = (uint64_t)part;
    part[(CODE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    part[(MADE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE | PAGE_EXECUTE;
    part[(DATA >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    // MADE: lea eax, [rcx + imm32]; ret
    static const uint8_t made[] = {0x8D, 0x81, 0, 0, 0, 0, 0xC3};
    memcpy((void *)MADE, made, sizeof made);
    // CODE: rbx = MADE, rsi = 0, rdi = rounds
    // again: mov [rbx + 2], esi; mov ecx, 1000; call rbx; add r8, rax; inc esi; cmp esi, edi; jne again; int3
    static const uint8_t code[] = {0x89, 0x73, 0x02, 0xB9, 0xE8, 0x03, 0x00, 0x00, 0xFF, 0xD3, 0x49, 0x01, 0xC0,
                                   0xFF, 0xC6, 0x39, 0xFE, 0x75, 0xED, 0xCC};
    memcpy((void *)CODE, code, sizeof code);
    _Alignas(16) static uint64_t state[0x280];
    state[3] = MADE;
    state[4] = DATA + 0xF00;
    state[7] = (uint64_t)rounds;
    state[CPU_RIP / 8] = CODE;
    state[CPU_FLAGS / 8] = 0x202;
    state[CPU_MXCSR / 8] = 0x1F80;
    state[CPU_PAGES / 8] = (uint64_t)pages;
    state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    state[CPU_FORMS / 8] = (uint64_t)x86_forms;
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    uint64_t stop = run(state);
    clock_gettime(CLOCK_MONOTONIC, &b);
    uint64_t want = 0;
    for (long i = 0; i < rounds; i++) want += 1000 + (uint64_t)i;
    double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    printf("changes: %ld rounds, sum %llu (%llu wanted), stop %llu, %.1f ms\n", rounds, state[8], want, stop, ms);
    int wrong = !(state[8] == want && stop == STOP_BREAKPOINT);

    // A function that writes the instruction after its call, as programs that unpack themselves have: the return has to find
    // the new one, though what follows a call is in the block of the call. Called by its address and through a register.
    // MADE: mov [rbx + 1], esi; ret. What rbx points to is in the caller.
    static const uint8_t writes[] = {0x89, 0x73, 0x01, 0xC3};
    for (int through = 0; through < 2; through++) {
        // again: call MADE, or call rdx and three bytes of nop; mov eax, imm32; add r8, rax; inc esi; cmp esi, edi; jne again; int3
        uint8_t caller[] = {0xE8, 0xFB, 0x0F, 0, 0, 0xB8, 0, 0, 0, 0, 0x49, 0x01, 0xC0, 0xFF, 0xC6, 0x39, 0xFE, 0x75, 0xED, 0xCC};
        if (through) memcpy(caller, (uint8_t[]){0x0F, 0x1F, 0x00, 0xFF, 0xD2}, 5);
        part[(CODE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE | PAGE_EXECUTE;
        x86_forget(state, CODE, 0x2000);
        memcpy((void *)MADE, writes, sizeof writes);
        memcpy((void *)CODE, caller, sizeof caller);
        state[2] = MADE;
        state[3] = CODE + 5;
        state[4] = DATA + 0xF00;
        state[6] = state[8] = 0;
        state[7] = (uint64_t)rounds;
        state[CPU_RIP / 8] = CODE;
        stop = run(state);
        want = (uint64_t)rounds * (uint64_t)(rounds - 1) / 2;
        printf("changes: after a call%s, sum %llu (%llu wanted), stop %llu\n", through ? " through a register" : "", state[8], want, stop);
        wrong |= !(state[8] == want && stop == STOP_BREAKPOINT);
    }
    return wrong | functions(state, part, rounds * 40) | rounds_end(state);
}
