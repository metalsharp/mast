// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// narrow PROGRAM...: runs `flat.c`, as compiled for i686, in 32-bit mode, in the interpreter alone and with the
// translator (with TRANSLATE set only that, for `bignum.c`, which takes long), and compares what it gives with what the same C gives here. Then a few things by hand: Mast's stub and
// its `syscall`, addresses that wrap at 4 GB, code that writes over itself, and jumps to 64-bit code.

#include <string.h>
#include "low.h"
#include "../state.h"

uint32_t entry(uint32_t *out);
uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }

#define IMAGE 0x40000000ull
#define IMAGE_SIZE 0x100000ull
#define STACK 0x50000000ull
#define STACK_SIZE 0x40000ull
#define TOP (STACK + STACK_SIZE - 0x100)
static uint64_t pages[0x8000];
static uint8_t part[0x100000];
_Alignas(16) static uint64_t state[0x280];
static int bad;

static void allow(uint64_t at, uint64_t size, uint8_t what) {
    for (uint64_t p = at >> 12; p < (at + size + 0xFFF) >> 12; p++) part[p] = what;
}

// Puts a 32-bit image where it wants to be, and gives where it starts.
static uint32_t load(const char *path) {
    static uint8_t file[1 << 20];
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fread(file, 1, sizeof file, f);
    fclose(f);
    uint8_t *pe = file + *(uint32_t *)(file + 0x3C);
    uint32_t base = *(uint32_t *)(pe + 24 + 28);
    if (*(uint16_t *)(pe + 4) != 0x14C || base != IMAGE) { printf("%s is no such image\n", path); exit(1); }
    memset(low(IMAGE), 0, IMAGE_SIZE);
    uint8_t *section = pe + 24 + *(uint16_t *)(pe + 20);
    for (int i = 0; i < *(uint16_t *)(pe + 6); i++, section += 40) {
        uint32_t size = *(uint32_t *)(section + 16), want = *(uint32_t *)(section + 8);
        memcpy(low(IMAGE + *(uint32_t *)(section + 12)), file + *(uint32_t *)(section + 20), size < want ? size : want);
    }
    return base + *(uint32_t *)(pe + 24 + 16);
}

static void prepare(uint64_t rip) {
    memset(state, 0, sizeof state);
    state[CPU_NARROW / 8] = 1;
    state[CPU_RIP / 8] = rip;
    state[4] = TOP;
    state[CPU_FLAGS / 8] = 0x202;
    state[CPU_MXCSR / 8] = 0x1F80;
    state[CPU_X87_CONTROL / 8] = 0x27F;
    state[CPU_PAGES / 8] = (uint64_t)pages;
    state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    state[CPU_FORMS / 8] = (uint64_t)x86_forms;
}

static void say(int good, const char *what) {
    if (!good) bad = 1;
    printf("narrow: %s%s\n", good ? "" : "WRONG: ", what);
}

static void program(const char *path) {
    static uint32_t want[256];
    uint32_t n = entry(want);
    uint32_t *stack = low(TOP), *out = low(STACK + 0x1000);
    for (int translate = getenv("TRANSLATE") != NULL; translate < 2; translate++) {
        uint32_t start = load(path);
        prepare(start);
        x86_forget(state, IMAGE, IMAGE_SIZE);
        memset(out, 0, 4096);
        // It returns to an int3.
        *(uint8_t *)low(IMAGE + IMAGE_SIZE - 16) = 0xCC;
        stack[0] = IMAGE + IMAGE_SIZE - 16;
        stack[1] = STACK + 0x1000;
        uint64_t stop = x86_run(state, translate ? 0 : 1000000000);
        int same = stop == STOP_BREAKPOINT && state[0] == n && memcmp(want, out, n * 4) == 0 && state[4] == TOP + 4;
        printf("narrow: %s%s, %s: %u numbers\n", same ? "" : "WRONG: ", path, translate ? "translated" : "interpreted", n);
        if (same) continue;
        bad = 1;
        printf("  stop %llu at %llx, fault %llx, eax %llu\n", stop, state[CPU_RIP / 8], state[CPU_FAULT_AT / 8], state[0]);
        for (uint32_t i = 0; i < n; i++) if (want[i] != out[i]) printf("  %u: %08x, not %08x\n", i, out[i], want[i]);
    }
}

// Runs `code` from the start of the image, in the interpreter or with the translator.
static uint64_t run(const void *code, size_t size, int translate) {
    x86_forget(state, IMAGE, 0x1000);
    memset(low(IMAGE), 0xCC, 0x1000);
    memcpy(low(IMAGE), code, size);
    return x86_run(state, translate ? 0 : 1000);
}

// What CPU_DIRECT has: the call of `mast_direct` made none, so that the code leaves for the run loop.
__asm__(".globl _no_direct\n_no_direct:\n mov x16, #1\n ret\n");
void no_direct(void);

static void by_hand(int translate) {
    // Mast's stub: push 1; push 2; call stub; int3 ... stub: mov edi, edi; push ebp; mov ebp, esp; pop ebp;
    // mov eax, 80000123; syscall; ret 8
    static const uint8_t stub[] = {0x6A, 1, 0x6A, 2, 0xE8, 1, 0, 0, 0, 0xCC,
                                   0x8B, 0xFF, 0x55, 0x8B, 0xEC, 0x5D, 0xB8, 0x23, 0x01, 0, 0x80, 0x0F, 0x05, 0xC2, 8, 0};
    for (int direct = 0; direct < 2; direct++) {
        prepare(IMAGE);
        state[1] = 0x11111111;
        state[5] = 0x55555555;
        state[CPU_FLAGS / 8] = 0xAD7;
        state[CPU_DIRECT / 8] = direct ? (uint64_t)no_direct : 0;
        uint64_t stop = run(stub, sizeof stub, translate);
        int good = stop == STOP_SYSCALL && state[0] == 0x80000123 && state[1] == 0x11111111 && state[5] == 0x55555555
            && state[11] == 0 && state[4] == TOP - 12 && state[CPU_RIP / 8] == IMAGE + 23 && state[CPU_FLAGS / 8] == 0xAD7
            && ((uint32_t *)low(state[4]))[0] == IMAGE + 9 && ((uint32_t *)low(state[4]))[1] == 2;
        stop = x86_run(state, translate ? 0 : 1000);
        good &= stop == STOP_BREAKPOINT && state[4] == TOP && state[CPU_RIP / 8] == IMAGE + 10;
        say(good, direct ? "the stub's syscall, with a direct call refused" : "the stub's syscall");
    }
    // Addresses wrap: base and displacement, base and index, and FS's base. mov eax, [esi + 0x10010]; add eax,
    // [esi + edi * 8]; add eax, fs:[ecx]; int3
    static const uint8_t wrap[] = {0x8B, 0x86, 0x10, 0x00, 0x01, 0x00, 0x03, 0x04, 0xFE, 0x64, 0x03, 0x01, 0xCC};
    prepare(IMAGE);
    for (int i = 0; i < 64; i++) ((uint32_t *)low(STACK + 0x2000))[i] = (uint32_t)(i * i + 1);
    allow(0x10000, 0x1000, PAGE_READ);
    low_map(0x10000, 0x4000);
    *(uint32_t *)low(0x10008) = 1000;
    state[6] = 0xFFFFFFF8;
    state[7] = (STACK + 0x2000 + 8) >> 3;
    state[1] = 0xFFFF0000;
    state[CPU_FS / 8] = STACK + 0x2000 + 0x10000 + 12;
    uint64_t stop = run(wrap, sizeof wrap, translate);
    say(stop == STOP_BREAKPOINT && state[0] == 1000 + 1 + 10, "addresses that wrap at 4 GB");
    allow(0x10000, 0x1000, 0);
    // By less than 4 KB they wrap to where no process has memory, the first 64 KB and the last, and fault there: mov eax, [esi + 0x10] and
    // add [ebx - 8], eax.
    static const uint8_t up[] = {0x8B, 0x46, 0x10, 0xCC}, down[] = {0x01, 0x43, 0xF8, 0xCC};
    prepare(IMAGE);
    state[6] = 0xFFFFFFF8;
    stop = run(up, sizeof up, translate);
    say(stop == STOP_ACCESS && state[CPU_FAULT_AT / 8] == 8 && state[CPU_RIP / 8] == IMAGE, "a load that wraps to the first page faults there");
    prepare(IMAGE);
    state[3] = 4;
    stop = run(down, sizeof down, translate);
    say(stop == STOP_ACCESS && state[CPU_FAULT_AT / 8] == 0xFFFFFFFC && state[CPU_RIP / 8] == IMAGE, "a store that wraps to the last page faults there");
    // Far jumps and SYSENTER: to 23 is one, to 33 is none for now.
    static const struct { const char *what; uint8_t code[12]; uint64_t stop, rip; } ends[] = {
        {"a far jump to 23", {0xEA, 8, 0, 0, 0x40, 0x23, 0, 0xF4, 0xCC}, STOP_BREAKPOINT, 9},
        {"a far jump to 33", {0xEA, 8, 0, 0, 0x40, 0x33, 0, 0xF4, 0xCC}, STOP_ILLEGAL, 0},
        {"sysenter", {0x0F, 0x34}, STOP_ILLEGAL, 0},
        {"int 2E", {0xCD, 0x2E}, STOP_ILLEGAL, 0},
        {"int 2D", {0xCD, 0x2D}, STOP_INTERRUPT, 0},
        {"int 29", {0xCD, 0x29}, STOP_INTERRUPT, 0},
        {"vzeroupper", {0xC5, 0xF8, 0x77, 0xCC}, STOP_BREAKPOINT, 4},
        {"a VEX prefix of no instruction", {0xC5, 0xF8, 0x04, 0xC0}, STOP_ILLEGAL, 0},
        {"pushfd; push cs; push 40000009; iretd", {0x9C, 0x0E, 0x68, 9, 0, 0, 0x40, 0xCF, 0xF4, 0xCC}, STOP_BREAKPOINT, 10},
        {"xor eax, eax; dec eax; into", {0x31, 0xC0, 0x48, 0xCE, 0xCC}, STOP_BREAKPOINT, 5},
        {"mov eax, 7FFFFFFF; inc eax; into", {0xB8, 0xFF, 0xFF, 0xFF, 0x7F, 0x40, 0xCE, 0xCC}, STOP_INTERRUPT, 7},
    };
    for (size_t i = 0; i < sizeof ends / sizeof ends[0]; i++) {
        prepare(IMAGE);
        uint64_t stop = run(ends[i].code, sizeof ends[i].code, translate);
        say(stop == ends[i].stop && state[CPU_RIP / 8] == IMAGE + ends[i].rip, ends[i].what);
    }
    // FXSAVE has eight vector registers in 32-bit code, and leaves the rest of the area alone. fxsave [esi]; int3
    static const uint8_t save[] = {0x0F, 0xAE, 0x06, 0xCC};
    prepare(IMAGE);
    state[6] = STACK + 0x3000;
    memset(low(state[6]), 0xEE, 512);
    for (int i = 0; i < 32; i++) state[CPU_VECTORS / 8 + i] = (uint64_t)i;
    stop = run(save, sizeof save, translate);
    uint64_t *area = low(STACK + 0x3000);
    say(stop == STOP_BREAKPOINT && area[20 + 15] == 15 && area[20 + 16] == 0xEEEEEEEEEEEEEEEEull && *(uint16_t *)area == 0x27F, "fxsave");
    // Code that writes over the instruction after it: mov byte [rip'd address], 0x42 over an inc eax, 1000 times.
    // mov ecx, 1000; again: mov eax, [counter]; xor byte [patch], 1; patch: inc eax (40) or inc ecx (41); mov
    // [counter], eax; dec ecx; jnz again; int3
    static const uint8_t change[] = {0xB9, 0xE8, 3, 0, 0, 0xA1, 0, 0x20, 0, 0x50, 0x80, 0x35, 17, 0, 0, 0x40, 0x07, 0x47,
                                     0xA3, 0, 0x20, 0, 0x50, 0x49, 0x75, 0xEB, 0xCC};
    prepare(IMAGE);
    allow(IMAGE, 0x1000, PAGE_READ | PAGE_WRITE | PAGE_EXECUTE);
    *(uint32_t *)low(STACK + 0x2000) = 0;
    stop = run(change, sizeof change, translate);
    for (int i = 0; !translate && i < 10 && stop == STOP_ENOUGH; i++) stop = x86_run(state, 1000);
    // 47 is inc edi and 40 inc eax, in turn, from 40 on.
    say(stop == STOP_BREAKPOINT && *(uint32_t *)low(STACK + 0x2000) == 500 && state[7] == 500, "code that writes over itself");
    allow(IMAGE, IMAGE_SIZE, PAGE_READ | PAGE_WRITE | PAGE_EXECUTE);
}

int main(int argc, char **argv) {
    open_low_memory();
    x86_mode(1);
    low_map(IMAGE, IMAGE_SIZE);
    low_map(STACK, STACK_SIZE);
    pages[0] = (uint64_t)part;
    allow(IMAGE, IMAGE_SIZE, PAGE_READ | PAGE_WRITE | PAGE_EXECUTE);
    allow(STACK, STACK_SIZE, PAGE_READ | PAGE_WRITE);
    for (int i = 1; i < argc; i++) program(argv[i]);
    by_hand(0);
    by_hand(1);
    return bad;
}
