// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Prints the arm64 words of the template of each register form that `cpu/proof` has a theorem for: add, or, and,
// sub, xor, cmp, mov, test and xchg on 32 or 64 bits between any two registers, and neg and not of any register. A
// line is the operation, whether it is 64 bits, the destination, the source (the destination again for neg and
// not) and then the words in hex. `cpu/proof`'s `templates` reads them, decodes each
// word with the arm64 model and checks that it is the instruction the theorem is about.

#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "../state.h"

#define CODE 0x800001000ull

uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }

int main(void) {
    static uint64_t pages[0x8000];
    static uint8_t part[0x100000];
    if (mmap((void *)(CODE & ~0x3FFFull), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return 1;
    pages[CODE >> 32] = (uint64_t)part;
    part[(CODE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    _Alignas(16) static uint64_t state[0x280];
    state[CPU_PAGES / 8] = (uint64_t)pages;
    state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    state[CPU_FORMS / 8] = (uint64_t)x86_forms;
    // The names `cpu/proof` gives them, and their opcodes of the form `op r/m, reg`.
    // neg and not are F7 /3 and /2, where the reg field is the operation.
    static const char *names[] = {"add", "or", "and", "sub", "xor", "cmp", "mov", "test", "xchg", "neg", "not"};
    static const uint8_t opcodes[] = {0x01, 0x09, 0x21, 0x29, 0x31, 0x39, 0x89, 0x85, 0x87, 0xF7, 0xF7};
    int lines = 0;
    for (int k = 0; k < 11; k++)
        for (int wide = 0; wide < 2; wide++)
            for (int d = 0; d < 16; d++)
                for (int s = 0; s < 16; s++) {
                    int unary = k >= 9;
                    if (unary && s != d) continue;
                    int field = unary ? (k == 9 ? 3 : 2) : s;
                    uint8_t *at = (uint8_t *)CODE;
                    at[0] = (uint8_t)(0x40 | wide << 3 | (field >> 3) << 2 | (d >> 3));
                    at[1] = opcodes[k];
                    at[2] = (uint8_t)(0xC0 | (field & 7) << 3 | (d & 7));
                    state[CPU_RIP / 8] = CODE;
                    uint32_t words[64];
                    uint64_t size = x86_template(state, words, sizeof words);
                    if (size == 0) { fprintf(stderr, "templates: no template for %s %d %d %d\n", names[k], wide, d, s); return 1; }
                    printf("%s %d %d %d", names[k], wide, d, s);
                    for (uint64_t i = 0; i < size / 4; i++) printf(" %08x", words[i]);
                    printf("\n");
                    lines++;
                }
    fprintf(stderr, "templates: %d forms\n", lines);
    return 0;
}
