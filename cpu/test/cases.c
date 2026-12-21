// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Runs the interpreter on the cases that `cases.py` makes, and prints what `model/Oracle.lean` prints. With TRANSLATE
// set, each case is translated and runs as arm64 code instead, and only what the translator leaves goes to the
// interpreter; standard error says how many were translated.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "../state.h"

#define CODE 0x800001000ull
#define DATA 0x800003000ull
#define GIVEN (DATA + 0x800)

uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }

static uint64_t hex(char **at) {
    uint64_t value = strtoull(*at, at, 16);
    return value;
}

// Up to 32 digits.
static void wide(char **at, uint64_t *out) {
    while (**at == ' ') ++*at;
    char *end = *at;
    while (*end && *end != ' ') end++;
    size_t n = (size_t)(end - *at);
    char low[17] = {0}, high[17] = {0};
    size_t split = n > 16 ? n - 16 : 0;
    memcpy(high, *at, split);
    memcpy(low, *at + split, n - split);
    out[0] = strtoull(low, 0, 16);
    out[1] = split ? strtoull(high, 0, 16) : 0;
    *at = end;
}

int main(void) {
    static uint64_t pages[0x8000];
    static uint8_t part[0x100000];
    static char line[65536];
    uint8_t *memory = mmap((void *)(CODE & ~0x3FFFull), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
    if (memory == MAP_FAILED) return perror("mmap"), 1;
    pages[CODE >> 32] = (uint64_t)part;
    part[(CODE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    part[(DATA >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    // The state, and the thread's record after it, whose SAFEPOINT translated code reads.
    _Alignas(16) uint64_t state[0x400 / 8];
    int translate = getenv("TRANSLATE") != 0;
    long translated = 0, cases = 0;
    while (fgets(line, sizeof line, stdin)) {
        char *at = line;
        memset((void *)CODE, 0xCC, 64);
        memset((void *)DATA, 0, 0x1000);
        memset(state, 0, sizeof state);
        for (int i = 0; *at != ' '; i++, at += 2) {
            char two[3] = {at[0], at[1], 0};
            *(uint8_t *)(CODE + i) = (uint8_t)strtoul(two, 0, 16);
        }
        for (int i = 0; i < 16; i++) state[i] = hex(&at);
        state[CPU_RIP / 8] = CODE;
        state[CPU_FLAGS / 8] = hex(&at);
        state[CPU_MXCSR / 8] = hex(&at);
        for (int i = 0; i < 16; i++) wide(&at, &state[CPU_VECTORS / 8 + 2 * i]);
        at++;
        for (int i = 0; i < 64; i++, at += 2) {
            char two[3] = {at[0], at[1], 0};
            *(uint8_t *)(GIVEN + i) = (uint8_t)strtoul(two, 0, 16);
        }
        for (int i = 0; i < 3; i++) state[CPU_X87_CONTROL / 8 + i] = hex(&at);
        for (int i = 0; i < 8; i++) wide(&at, &state[CPU_X87 / 8 + 2 * i]);
        state[CPU_FS / 8] = 0x40;
        state[CPU_GS / 8] = 0x20;
        state[CPU_PAGES / 8] = (uint64_t)pages;
        state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
        state[CPU_FORMS / 8] = (uint64_t)x86_forms;
        uint64_t stop = 2;
        cases++;
        if (translate && (stop = x86_translated(state, 1)) != 0) translated++;
        else stop = x86_run(state, 1);
        static const char *names[] = {"?", "syscall", "done", "fault14", "fault6", "fault13", "fault0", "fault3", "fault1", "fault19",
                                      "fault13", "int", "lacking", "fault16"};
        printf("%s %016llx", names[stop], state[CPU_RIP / 8]);
        for (int i = 0; i < 16; i++) printf(" %016llx", state[i]);
        printf(" %016llx %08llx", state[CPU_FLAGS / 8], state[CPU_MXCSR / 8]);
        for (int i = 0; i < 16; i++) printf(" %016llx%016llx", state[CPU_VECTORS / 8 + 2 * i + 1], state[CPU_VECTORS / 8 + 2 * i]);
        putchar(' ');
        for (int i = 0; i < 192; i++) printf("%02x", *(uint8_t *)(GIVEN - 64 + i));
        uint64_t x87 = state[CPU_X87_STATUS / 8];
        if (x87 & ~state[CPU_X87_CONTROL / 8] & 0x3F) x87 |= 0x8080;
        printf(" %04llx %04llx %02llx", state[CPU_X87_CONTROL / 8], x87, state[CPU_X87_TAGS / 8]);
        for (int i = 0; i < 8; i++) printf(" %04llx%016llx", state[CPU_X87 / 8 + 2 * i + 1], state[CPU_X87 / 8 + 2 * i]);
        putchar('\n');
    }
    if (translate) fprintf(stderr, "%ld of %ld translated\n", translated, cases);
}
