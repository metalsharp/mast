// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Code that writes code: a loop changes the constant of a function in another page and calls it, many times, with
// the translator. Each call has to see the constant just written.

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
    uint64_t stop = x86_run(state, 0);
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
        stop = x86_run(state, 0);
        want = (uint64_t)rounds * (uint64_t)(rounds - 1) / 2;
        printf("changes: after a call%s, sum %llu (%llu wanted), stop %llu\n", through ? " through a register" : "", state[8], want, stop);
        wrong |= !(state[8] == want && stop == STOP_BREAKPOINT);
    }
    return wrong;
}
