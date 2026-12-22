// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// atomics [ROUNDS [THREADS]]: locked instructions between threads. First several threads change the same bytes with each form,
// at an address that is a multiple of the size, at one that isn't but is within 16 aligned bytes, and across two such
// blocks: what they add has to be exact, a bit has to stay what its thread made it, and a lock made of one has to keep
// the others out. Some threads run translated code and some the interpreter's.
//
// Then what a locked instruction orders: each of two threads writes its own word, runs the instruction on memory of
// its own, and reads the other's word. Both reading 0 must never happen. `nothing` runs the same with no instruction
// between, where it may; that it does shows that the test can see it. The threads ask for x86's ordering of plain
// accesses as guest threads do. Without the entitlement they don't get it, and then the processor may reorder more, so
// what holds here holds there.

#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../state.h"

#define CODE 0x800001000ull
#define SHARED 0x800008000ull
#define SLOTS 0x800100000ull
#define SLOT_BYTES 0x400000ull
#define MOST 6
#define PAIRS 8192

uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }

static uint64_t pages[0x8000];
static uint8_t part[0x100000];
static int threads = MOST;
static _Alignas(16) uint64_t states[MOST][0x400];
static uint64_t stops[MOST];
static atomic_int ready;
static int together, interpreted[MOST], ordered;
static int (*order)(int);

static uint8_t *code;
static int at;
static void put(const char *hex) {
    for (; *hex; hex++) {
        if (*hex == ' ') continue;
        char two[3] = {hex[0], hex[1], 0};
        code[at++] = (uint8_t)strtoul(two, 0, 16);
        hex++;
    }
}
static void byte(int b) { code[at++] = (uint8_t)b; }
// An instruction on `1 << size` bytes: its prefixes, the opcode with its low bit for more than a byte, and ModRM.
static void sized(int lock, int size, int two, int opcode, int modrm) {
    if (lock) byte(0xF0);
    if (size == 1) byte(0x66);
    // With REX sil and dil are the low bytes.
    if (size == 3) byte(0x48); else if (size == 0) byte(0x40);
    if (two) byte(0x0F);
    byte(opcode | (size != 0));
    byte(modrm);
}
static void jump(int opcode, int to) { byte(opcode); byte(to - (at + 1)); }

static void *run(void *p) {
    int i = (int)(intptr_t)p;
    if (order && order(1) == 0) ordered = 1;
    atomic_fetch_add(&ready, 1);
    while (atomic_load(&ready) < together) {}
    stops[i] = x86_run(states[i], interpreted[i] ? 1ull << 40 : 0);
    return NULL;
}
static void start(int i, uint64_t rip) {
    memset(states[i], 0, sizeof states[i]);
    states[i][4] = SLOTS - 0x1000 - 0x1000 * (uint64_t)i;
    states[i][CPU_RIP / 8] = rip;
    states[i][CPU_FLAGS / 8] = 0x202;
    states[i][CPU_MXCSR / 8] = 0x1F80;
    states[i][CPU_PAGES / 8] = (uint64_t)pages;
    states[i][CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    states[i][CPU_FORMS / 8] = (uint64_t)x86_forms;
}
static void all(int n) {
    pthread_t ids[MOST];
    ready = 0;
    together = n;
    for (int i = 0; i < n; i++) pthread_create(&ids[i], NULL, run, (void *)(intptr_t)i);
    for (int i = 0; i < n; i++) pthread_join(ids[i], NULL);
}

enum { ADD, SUB, ADC, SBB, INC, DEC, XADD, CMPXCHG, CMPXCHG8B, CMPXCHG16B, XOR, BTC, NEG, NOT, OR_AND, BTS_BTR, XCHG, FORMS };
static const char *names[] = {"add", "sub", "adc", "sbb", "inc", "dec", "xadd", "cmpxchg", "cmpxchg8b", "cmpxchg16b", "xor", "btc", "neg", "not",
                              "or and and", "bts and btr", "xchg"};

// The loop of a form: rbx has the address, rdx what the thread adds, or its bit, rsi its other bits, r9 the count that
// a lock guards, and r8 how often.
static void make(int form, int size) {
    at = 0;
    int again = at;
    switch (form) {
    case ADD: sized(1, size, 0, 0x00, 0x13); break;
    case SUB: sized(1, size, 0, 0x28, 0x13); break;
    case ADC: put("F9"); sized(1, size, 0, 0x10, 0x13); break;
    case SBB: put("F9"); sized(1, size, 0, 0x18, 0x13); break;
    case INC: sized(1, size, 0, 0xFE, 0x03); break;
    case DEC: sized(1, size, 0, 0xFE, 0x0B); break;
    case XADD: put("48 89 D0"); sized(1, size, 1, 0xC0, 0x03); break;
    case XOR: sized(1, size, 0, 0x30, 0x13); break;
    // btc [rbx], edi: the number of the thread's bit
    case BTC: put(size == 3 ? "F0 48 0F BB 3B" : "F0 0F BB 3B"); break;
    case NEG: sized(1, size, 0, 0xF6, 0x1B); break;
    case NOT: sized(1, size, 0, 0xF6, 0x13); break;
    case CMPXCHG: {
        // mov eax, [rbx]; retry: lea rcx, [rax + rdx]; lock cmpxchg [rbx], rcx; jne retry
        sized(0, size, 0, 0x8A, 0x03);
        int retry = at;
        put("48 8D 0C 10");
        sized(1, size, 1, 0xB0, 0x0B);
        jump(0x75, retry);
        break;
    }
    case CMPXCHG8B: case CMPXCHG16B: {
        // r10 has the address, and r11 what is added to both halves. The first try mostly finds something else.
        int wide = form == CMPXCHG16B, retry = at;
        put(wide ? "48 89 C3 4C 01 DB 48 89 D1 4C 01 D9 F0 49 0F C7 0A" : "89 C3 44 01 DB 89 D1 44 01 D9 F0 41 0F C7 0A");
        jump(0x75, retry);
        break;
    }
    case OR_AND: {
        // The thread's bit is set, and then it isn't, whatever the others do to theirs.
        sized(1, size, 0, 0x08, 0x13); sized(0, size, 0, 0x8A, 0x03); sized(0, size, 0, 0x84, 0xD0);
        put("75 02 0F 0B");
        sized(1, size, 0, 0x20, 0x33); sized(0, size, 0, 0x8A, 0x03); sized(0, size, 0, 0x84, 0xD0);
        put("74 02 0F 0B");
        break;
    }
    case BTS_BTR: {
        // A lock: taken by bts, which says whether it was free, and let go by btr. inc qword [r9] is a plain one.
        int retry = at;
        put(size == 3 ? "F0 48 0F BA 2B 01" : "F0 0F BA 2B 01");
        jump(0x72, retry);
        put("49 FF 01");
        put(size == 3 ? "F0 48 0F BA 33 01" : "F0 0F BA 33 01");
        break;
    }
    default: {
        // A lock: taken by xchg, and let go by a plain write, after mfence for the ordering that these threads may lack.
        int retry = at;
        put("B8 01 00 00 00");
        sized(0, size, 0, 0x86, 0x03);
        sized(0, size, 0, 0x84, 0xC0);
        jump(0x75, retry);
        put("49 FF 01");
        put("31 C0 0F AE F0");
        sized(0, size, 0, 0x88, 0x03);
    }
    }
    // dec r8; jnz again; int3
    put("49 FF C8 0F 85");
    int32_t back = again - (at + 4);
    memcpy(code + at, &back, 4);
    at += 4;
    put("CC");
}

static int hammer(int form, int size, int offset, int mixed, uint64_t rounds) {
    make(form, size);
    static _Alignas(16) uint64_t none[0x400];
    none[CPU_PAGES / 8] = (uint64_t)pages;
    x86_forget(none, CODE, 0x1000);
    uint8_t *shared = (uint8_t *)SHARED;
    memset(shared, 0, 0x1000);
    uint64_t mask = size == 3 ? ~0ull : (1ull << (8 << size)) - 1, first = 0x1122334455667788ull & mask, want = first, done = 0;
    if (form == BTS_BTR || form == XCHG || form == OR_AND) first = want = 0;
    int bytes = form == CMPXCHG16B ? 16 : form == CMPXCHG8B ? 8 : 1 << size;
    // Bytes around it, which nothing may change.
    memset(shared + offset, 0xA5, 64);
    memcpy(shared + 16 + offset, &first, bytes < 8 ? (size_t)bytes : 8);
    if (bytes == 16) memcpy(shared + 24 + offset, &first, 8);
    uint64_t added = 0;
    for (int i = 0; i < threads; i++) {
        start(i, CODE);
        interpreted[i] = mixed && i % 2;
        uint64_t n = interpreted[i] ? rounds / 8 : rounds, delta = (uint64_t)i * 0x10001 + 1;
        uint64_t *s = states[i];
        if (form >= XOR && form <= OR_AND) delta = 1ull << i;
        s[3] = SHARED + 16 + (uint64_t)offset;
        s[2] = delta;
        s[6] = ~delta;
        s[7] = (uint64_t)i;
        s[8] = n;
        s[9] = SHARED + 0x800;
        if (form == CMPXCHG8B || form == CMPXCHG16B) { s[10] = s[3]; s[11] = delta; s[2] = 0; }
        done += n;
        added += n * delta;
        if (form == ADC || form == SBB) added += n;
        if (form == XOR || form == BTC) want ^= n & 1 ? delta : 0;
    }
    if (form == SUB || form == SBB) want -= added;
    else if (form == INC) want += done;
    else if (form == DEC) want -= done;
    else if (form <= CMPXCHG) want += added;
    else if (form == NEG) want = done & 1 ? 0 - want : want;
    else if (form == NOT) want = done & 1 ? ~want : want;
    all(threads);
    uint64_t low = 0, high = 0, count;
    memcpy(&low, shared + 16 + offset, bytes < 8 ? (size_t)bytes : 8);
    if (bytes == 16) memcpy(&high, shared + 24 + offset, 8);
    memcpy(&count, shared + 0x800, 8);
    int bad = 0;
    if (form == CMPXCHG16B) bad = low != first + added || high != first + added;
    else if (form == CMPXCHG8B) bad = (uint32_t)low != (uint32_t)(0x55667788 + added) || (uint32_t)(low >> 32) != (uint32_t)(0x11223344 + added);
    else bad = low != (want & mask);
    if (form == BTS_BTR || form == XCHG) bad |= count != done;
    for (int i = 0; i < threads; i++) bad |= stops[i] != STOP_BREAKPOINT;
    for (int i = 0; i < 64; i++) if ((i < 16 || i >= 16 + bytes) && shared[offset + i] != 0xA5) bad |= 2;
    if (bad) printf("atomics: %s of %d bytes at %d%s: %llx and not %llx, count %llu of %llu, stops %llu %llu, neighbours %s\n", names[form], bytes, offset,
                    mixed ? ", half interpreted" : "", low, want & mask, count, done, stops[0], stops[1], bad & 2 ? "changed" : "alike");
    return bad != 0;
}

// What stands between the write and the read. rsi is the thread's own memory, with zeros or what a line says.
static const struct { const char *name, *code; int may; } between[] = {
    {"nothing", "90", 1},
    {"mfence", "0F AE F0", 0},
    {"lock add", "F0 48 01 06", 0}, {"lock sub", "F0 29 06", 0}, {"lock and", "F0 20 06", 0}, {"lock or", "F0 83 0E 00", 0},
    {"lock xor", "F0 48 31 06", 0}, {"lock adc", "F0 11 06", 0}, {"lock sbb", "F0 48 19 06", 0},
    {"lock inc", "F0 FF 06", 0}, {"lock dec", "F0 48 FF 0E", 0}, {"lock neg", "F0 48 F7 1E", 0}, {"lock not", "F0 F7 16", 0},
    {"lock bts", "F0 0F BA 2E 03", 0}, {"lock btr", "F0 48 0F BA 36 03", 0}, {"lock btc", "F0 0F BA 3E 03", 0},
    {"lock xadd", "F0 48 0F C1 06", 0}, {"xchg", "48 87 06", 0}, {"xchg of a byte", "86 06", 0},
    // rax is read first, so that it is what is there, or one more.
    {"lock cmpxchg, alike", "48 8B 06 F0 48 0F B1 06", 0},
    {"lock cmpxchg, not", "48 8B 06 48 FF C0 F0 48 0F B1 06", 0},
    {"lock cmpxchg8b, not", "8B 06 FF C0 F0 0F C7 0E", 0},
    {"lock cmpxchg16b, alike", "48 8B 06 48 8B 56 08 F0 48 0F C7 0E", 0},
    {"lock cmpxchg16b, not", "48 8B 06 48 FF C0 F0 48 0F C7 0E", 0},
    {"lock add across 16", "F0 48 01 46 0B", 0},
};

static int litmus(int which, int mixed, int turns) {
    at = 0;
    // r12 is the thread's words, 128 bytes apart, r13 the other's, r14 and r15 how far each is, r10 what it reads.
    // again: inc r8; mov [r14], r8; wait: cmp [r15], r8; jb wait
    int again = at;
    put("49 FF C0 4D 89 06");
    int wait = at;
    put("4D 39 07");
    jump(0x72, wait);
    // mov dword [r12], 1; ...; mov eax, [r13]; mov [r10], eax
    put("41 C7 04 24 01 00 00 00");
    put(between[which].code);
    put("41 8B 45 00 41 89 02");
    // add r12, 128 and r13 (as -(-128)); add r10, 4; cmp r8, r9; jb again; int3
    put("49 83 EC 80 49 83 ED 80 49 83 C2 04 4D 39 C8");
    jump(0x72, again);
    put("CC");
    static _Alignas(16) uint64_t none[0x400];
    none[CPU_PAGES / 8] = (uint64_t)pages;
    x86_forget(none, CODE, 0x1000);
    long both = 0, one = 0;
    for (int turn = 0; turn < turns; turn++) {
        memset((void *)SLOTS, 0, 2 * PAIRS * 128);
        memset((void *)SHARED, 0, 0x4000);
        uint32_t *read = (uint32_t *)(SLOTS + 0x300000);
        for (int i = 0; i < 2; i++) {
            start(i, CODE);
            interpreted[i] = mixed == 1 ? i : mixed == 2;
            uint64_t *s = states[i];
            s[12] = SLOTS + (uint64_t)i * PAIRS * 128;
            s[13] = SLOTS + (uint64_t)(1 - i) * PAIRS * 128;
            s[14] = SHARED + 0x1000 + 0x100 * (uint64_t)i;
            s[15] = SHARED + 0x1000 + 0x100 * (uint64_t)(1 - i);
            s[6] = SHARED + 0x2000 + 0x100 * (uint64_t)i;
            s[9] = PAIRS;
            s[10] = (uint64_t)(read + i * PAIRS);
        }
        all(2);
        for (int i = 0; i < 2; i++) if (stops[i] != STOP_BREAKPOINT) { printf("atomics: %s stopped with %llu\n", between[which].name, stops[i]); return 1; }
        for (int i = 0; i < PAIRS; i++) { both += !read[i] && !read[i + PAIRS]; one += !read[i] != !read[i + PAIRS]; }
    }
    long n = (long)PAIRS * turns;
    static const char *how[] = {"translated", "one interpreted", "interpreted"};
    if (between[which].may) printf("atomics: with nothing between, both read 0 in %ld of %ld, and one in %ld (%s)\n", both, n, one, how[mixed]);
    else if (both) printf("atomics: %s: both read 0 in %ld of %ld (%s)\n", between[which].name, both, n, how[mixed]);
    return !between[which].may && both != 0;
}

int main(int argc, char **argv) {
    uint64_t rounds = argc > 1 ? strtoull(argv[1], 0, 10) : 20000;
    if (argc > 2) threads = atoi(argv[2]) < 2 ? 2 : atoi(argv[2]) > MOST ? MOST : atoi(argv[2]);
    code = (uint8_t *)CODE;
    order = (int (*)(int))dlsym(RTLD_DEFAULT, "thread_set_x86_64_compat");
    if (mmap((void *)(CODE & ~0x3FFFull), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED
        || mmap((void *)SHARED, SLOTS + SLOT_BYTES - SHARED, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return perror("mmap"), 1;
    pages[CODE >> 32] = (uint64_t)part;
    part[(CODE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    for (uint64_t p = SHARED; p < SLOTS + SLOT_BYTES; p += 0x1000) part[(p >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    setvbuf(stdout, NULL, _IOLBF, 0);
    int bad = 0, runs = 0;
    for (int form = 0; form < FORMS; form++)
        for (int size = 0; size < 4; size++) {
            if ((form == CMPXCHG8B || form == CMPXCHG16B) && size != 3) continue;
            if ((form == BTC || form == BTS_BTR) && size < 2) continue;
            static const int across[] = {0, 15, 14, 12};
            int offsets[3] = {0, 3, across[size]};
            for (int k = 0; k < (size == 0 || form == CMPXCHG16B ? 1 : 3); k++)
                for (int mixed = 0; mixed < 2; mixed++) {
                    // Across blocks each waits for a lock of the process, so fewer do. What a lost change would undo when another is lost too gets more than one try.
                    int tries = form == NEG || form == NOT || form == XOR || form == BTC ? 4 : 1;
                    for (int i = 0; i < tries; i++) { bad += hammer(form, size, offsets[k], mixed, (k == 2 ? rounds / 40 : rounds) + (uint64_t)i); runs++; }
                }
        }
    printf("atomics: %d runs of %d threads, %d wrong; the threads %s x86's ordering of plain accesses\n", runs, threads, bad, ordered ? "have" : "don't have");
    int wrong = 0;
    for (int mixed = 0; mixed < 3; mixed++)
        for (int i = 0; i < (int)(sizeof between / sizeof between[0]); i++) wrong += litmus(i, mixed, mixed ? 2 : 24);
    printf("atomics: %d kinds of instruction between a write and a read, %d let the read go first\n", (int)(sizeof between / sizeof between[0]) - 1, wrong);
    return bad || wrong;
}
