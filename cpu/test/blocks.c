// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Runs each line of `blocks.py` twice: in the interpreter alone, and with the translator, which leaves what it lacks
// to the interpreter. Both end at the int3. It says what differs, and how many lines were alike. With EACH=N, where
// `blocks.py` gave one instruction a line, each line runs N times with other numbers, and it says which instructions
// no template ever did; with COUNTS, for each how often its template did it and how often it left it. With NARROW the
// lines are 32-bit code, whose memory is where `low.h` has it: with APART the translator knows that and goes there by itself.
// EDGES is how many registers of a hundred have numbers from the ends of what the templates take, SEED other numbers.
// BITS is how many bits the host's addresses have, for a table of plain pages that isn't at their end.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "../state.h"

uint64_t x86_collect(uint64_t *state);
#include "low.h"

static uint64_t CODE = 0x800001000ull, up;
#define DATA (CODE + 0x2000)
#define VECTORS 0x100
// The data is two pages, up to a page past DATA, so that strings can go from one to the next.
#define LOW (DATA - 0x1000)
#define BYTES 0x2000
// With MOVED, the image of the code and its data is translated 64 KB higher and loaded here.
#define BY 0x10000ull

uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }
uint64_t x86_counts(void);

static uint64_t pages[0x8000];
static uint8_t part[0x100000];
// Of a hundred registers, how many `edges` fills.
static int edge = 6;

// A number for a lane of 64 bits: random bits, or a double or two floats that arithmetic meets, among them the
// edges of what the translator's templates take, NaNs, infinities and denormals.
static uint64_t lane(void) {
    static const uint64_t special[] = {0, 0x8000000000000000ull, 0x3FF0000000000000ull, 0xBFF0000000000000ull,
        0x7FF0000000000000ull, 0xFFF0000000000000ull, 0x7FF8000000000000ull, 0xFFF8000000000000ull,
        0x7FF4000000000001ull, 0x0000000000000001ull, 0x000FFFFFFFFFFFFFull, 0x0010000000000000ull,
        0x20B0000000000000ull, 0x20AFFFFFFFFFFFFFull, 0x5EF0000000000000ull, 0x5EEFFFFFFFFFFFFFull,
        0x41DFFFFFFFC00000ull, 0x41E0000000000000ull, 0xC1E0000000000000ull, 0x43E0000000000000ull,
        0x3F80000000000000ull | 0x3F800000ull, 0x7F8000007FC00000ull, 0x0000000100400000ull, 0x4F0000004E800000ull};
    int k = rand() % 10;
    if (k < 3) return ((uint64_t)rand() << 40) ^ ((uint64_t)rand() << 20) ^ (uint64_t)rand();
    if (k < 5) return special[rand() % (sizeof special / sizeof special[0])];
    if (k < 8) {
        double d = (double)(rand() % 2000 - 1000) / (double)(rand() % 64 + 1);
        if (rand() % 4 == 0) d *= 1e30;
        if (rand() % 4 == 0) d /= 1e30;
        uint64_t u;
        memcpy(&u, &d, 8);
        return u;
    }
    float f[2] = {(float)(rand() % 2000 - 1000) / (float)(rand() % 64 + 1), (float)(rand() % 200) * 0.37f};
    uint64_t u;
    memcpy(&u, f, 8);
    return u;
}

// 16 bytes of floats or doubles with exponents at the ends of what the templates take, and such that products and quotients of two of
// them are the least normal numbers and those around them, with fractions that round up or not at all.
static void edges(uint8_t *to) {
    static const int exponents[] = {0, 0, 1, 1, 2, 23, 24, 25, 26, 54, 62, 63, 63, 64, 64, 65, 66, 67, 68, 31, 32, 32, 33, 126, 127, 127, 128, 128, 187, 188, 191, 253, 254, 255};
    int count = sizeof exponents / sizeof exponents[0], both = rand() % 2, doubles = rand() % 3 == 0;
    for (int i = 0; i < (doubles ? 2 : 4); i++) {
        int e = exponents[both ? rand() % count : 10 + rand() % 9], k = rand() % 6;
        uint64_t some = ((uint64_t)rand() << 31 ^ (uint64_t)rand()) & 0xFFFFFFFFFFFFFull, sign = rand() % 2;
        if (doubles) {
            static const int far[] = {0, 1, 2, 53, 54, 55, 511, 511, 512, 512, 510, 1022, 1023, 1024, 2045, 2046, 2047, 523, 1523, 623};
            e = both ? far[rand() % 20] : 510 + rand() % 3;
        }
        uint64_t whole = doubles ? 0xFFFFFFFFFFFFFull : 0x7FFFFF;
        uint64_t f = k == 0 ? 0 : k == 1 ? whole : k == 2 ? whole - (uint64_t)(rand() % 4) : k == 3 ? (uint64_t)(rand() % 4) : some & whole;
        if (doubles) { uint64_t v = sign << 63 | (uint64_t)e << 52 | f; memcpy(to + 8 * i, &v, 8); }
        else { uint32_t v = (uint32_t)(sign << 31 | (uint64_t)e << 23 | f); memcpy(to + 4 * i, &v, 4); }
    }
}

// 16 bytes: two such lanes, or floats or doubles that every template takes, or such floats but for one, or numbers
// near where a conversion to 32 bits ends.
static void wide(uint8_t *to) {
    if (rand() % 100 < edge) { edges(to); return; }
    static const uint32_t special[] = {0, 0x80000000, 1, 0x80000001, 0x007FFFFF, 0x00800000, 0x80800000, 0x7F7FFFFF, 0xFF7FFFFF,
        0x7F800000, 0xFF800000, 0x7F800001, 0xFFA00000, 0x7FC00000, 0xFFC12345, 0x4F000000, 0xCF000000, 0x4EFFFFFF, 0xCF000001,
        0x5F000000, 0x3F000000, 0xBF000000, 0x3FC00000, 0x40200000, 0x4B000001, 0x3EFFFFFF, 0x7E800000, 0x7E000000, 0x0C800000, 0x0C000000};
    int k = rand() % 10;
    if (k < 3) { for (int i = 0; i < 2; i++) { uint64_t v = lane(); memcpy(to + 8 * i, &v, 8); } return; }
    if (k < 7) {
        float f[4];
        for (int i = 0; i < 4; i++) {
            f[i] = (float)(rand() % 20000 - 10000) / (float)(1 << rand() % 12);
            if (rand() % 3 == 0) f[i] /= (float)(rand() % 97 + 3);
            if (rand() % 8 == 0) f[i] *= 1e6f;
            if (rand() % 6 == 0) f[i] = f[rand() % (i + 1)];
        }
        if (k == 6) memcpy(&f[rand() % 4], &special[rand() % (sizeof special / sizeof special[0])], 4);
        memcpy(to, f, 16);
        return;
    }
    double d[2];
    static const double ends[] = {2147483647.0, 2147483647.5, 2147483648.0, -2147483648.0, -2147483648.5, -2147483649.0, 1073741823.5, 0.5, 1.5, 2.5, -0.5, -0.0};
    for (int i = 0; i < 2; i++) {
        d[i] = (double)(rand() % 2000000 - 1000000) / (double)(1 << rand() % 20);
        if (rand() % 3 == 0) d[i] /= (double)(rand() % 97 + 3);
        if (k == 9 && rand() % 2) d[i] = ends[rand() % (sizeof ends / sizeof ends[0])];
        // Near where a float has no normal number, and where it has none at all.
        if (k == 9 && rand() % 6 == 0) d[i] = (rand() % 2 ? 1.17549435e-38 : 3.40282347e38) * (1 + (rand() % 5 - 2) * 3e-8);
    }
    memcpy(to, d, 16);
}

// Bytes or halves of a few kinds, a 0 now and then: texts, for the instructions that compare those.
static void text(uint8_t *to, size_t size) {
    static const uint8_t kinds[] = {'a', 'b', 'c', 'd', 0x7F, 0x80, 0xFF, 0};
    int half = rand() % 2, most = rand() % 2 ? 7 : 8, few = rand() % 6 + 2;
    for (size_t i = 0; i < size; i++) to[i] = half && i % 2 ? rand() % 8 == 0 : kinds[(rand() % 3 ? rand() % few : rand()) % most];
}

// What EACH says of an instruction once its lines are done.
static void tell(const char *name, long fast, long slow) {
    if (getenv("COUNTS")) printf("%-14s %6ld by its template, %6ld left\n", name, fast, slow);
    else if (fast == 0) printf("%s: never by a template\n", name);
}

// x87 as each line starts, in the order of the state from CPU_X87_CONTROL. Mostly a few doubles or
// floats, as its instructions leave them, with the precision that Windows, Direct3D or a C runtime sets.
static uint64_t x87[24];
static int all_wide;
static void numbers(void) {
    static const uint16_t controls[] = {0x27F, 0x27F, 0x27F, 0x7F, 0x7F, 0x37F, 0xE7F, 0xC7F, 0x67F, 0xA7F, 0x17F, 0x27E, 0x25F};
    int top = rand() % 8, used = rand() % 5 == 0 ? 0 : rand() % 6 + 2, tags = 0;
    for (int i = 0; i < used; i++) tags |= 1 << ((top + i) & 7);
    if (rand() % 20 == 0) tags = rand() & 0xFF;
    x87[0] = controls[rand() % (rand() % 3 ? 5 : sizeof controls / sizeof controls[0])];
    x87[1] = (uint64_t)(top << 11 | (rand() & 0x4700) | (rand() % 4 ? 0x20 : 0) | (rand() % 6 ? 0 : rand() & 0x3F & (int)x87[0]));
    x87[2] = (uint64_t)tags;
    for (int i = 0; i < 8; i++) {
        uint8_t from[16];
        wide(from);
        double d;
        float f;
        memcpy(&d, from, 8);
        memcpy(&f, from, 4);
        int k = rand() % 16;
        if (k < 6) d = f;
        if (k == 6) d = rand() % 200 - 100;
        if (k == 7) d = 0;
        uint64_t u, e;
        memcpy(&u, &d, 8);
        e = u >> 52 & 0x7FF;
        // A denormal is none with 80 bits, and is left out.
        x87[4 + 2 * i] = e == 0 ? 0 : 1ull << 63 | u << 11;
        x87[5 + 2 * i] = (u >> 63) << 15 | (e == 0 ? 0 : e == 0x7FF ? 0x7FFF : e + 15360);
        if (k == 15 || (all_wide && e != 0 && e != 0x7FF && rand() % 3)) x87[4 + 2 * i] |= (uint64_t)rand() & 0x7FF;
        // All bits of the significand, with exponents near each other, and now and then only a few bits.
        if (all_wide && e != 0 && e != 0x7FF && rand() % 2) {
            x87[4 + 2 * i] = 1ull << 63 | (uint64_t)rand() << 32 | (uint64_t)rand() << 1 | (rand() & 1);
            if (rand() % 4 == 0) x87[4 + 2 * i] &= ~0ull << rand() % 64;
            if (rand() % 8 == 0) x87[4 + 2 * i] |= ~0ull >> 1 >> rand() % 63;
            if (rand() % 4) x87[5 + 2 * i] = (x87[5 + 2 * i] & 0x8000) | (16383 + rand() % 70 - 35);
        }
    }
    if (rand() % 3) return;
    // As MMX leaves x87.
    x87[1] &= ~0x3800ull;
    x87[2] = 0xFF;
    for (int i = 0; i < 8; i++) {
        if (rand() % 8 == 0) continue;
        uint8_t from[16];
        wide(from);
        memcpy(&x87[4 + 2 * i], from, 8);
        x87[5 + 2 * i] = 0xFFFF;
    }
}

static void prepare(uint64_t *state, const uint8_t *code, size_t size, const uint64_t *regs, uint64_t flags,
                    const uint8_t *data, const uint8_t *vectors, uint64_t mxcsr) {
    memset((void *)(up + CODE), 0xCC, 0x1000);
    memcpy((void *)(up + CODE), code, size);
    memcpy((void *)(up + LOW), data, BYTES);
    memset(state, 0, 0x400);
    // The upper halves of AVX's registers, which only instructions with a VEX prefix may change.
    for (int i = 0; i < 0x100; i++) ((uint8_t *)state)[CPU_UPPERS + i] = i & 16 && i < 0x80 ? 0 : vectors[0xFF - i];
    if (up) state[CPU_NARROW / 8] = 1, state[CPU_FS / 8] = DATA;
    memcpy(state, regs, 16 * 8);
    state[CPU_RIP / 8] = CODE;
    state[CPU_FLAGS / 8] = flags;
    state[CPU_MXCSR / 8] = mxcsr;
    state[CPU_X87_CONTROL / 8] = 0x37F;
    memcpy(state + CPU_X87_CONTROL / 8, x87, sizeof x87);
    state[CPU_X87_FORMS / 8] = 0;
    memcpy((uint8_t *)state + VECTORS, vectors, 0x100);
    state[CPU_PAGES / 8] = (uint64_t)pages;
    state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    state[CPU_FORMS / 8] = (uint64_t)x86_forms;
}

int main(void) {
    static char line[1 << 16];
    static uint8_t saved[1 << 20];
    int ahead = getenv("AHEAD") != NULL, moved = getenv("MOVED") != NULL;
    long each = getenv("EACH") ? atol(getenv("EACH")) : 0, left = 0, fast = 0, slow = 0;
    char name[32] = "", before[32] = "";
    long loaded = 0;
    // WIDE has every instruction of x87 translated in the form for numbers that aren't doubles.
    extern uint64_t x86_wide_from(uint64_t all);
    if (getenv("EDGES")) edge = atoi(getenv("EDGES"));
    if (getenv("WIDE")) x86_wide_from(1), all_wide = 1;
    if (getenv("NARROW")) {
        open_low_memory();
        x86_mode(1);
        CODE = 0x40001000;
        up = LOW_AT;
    }
    extern uint64_t x86_low_memory, x86_address_bits;
    if (getenv("APART")) x86_low_memory = up;
    if (getenv("BITS")) x86_address_bits = strtoull(getenv("BITS"), 0, 0);
    uint8_t *memory = mmap((void *)(up + (CODE & ~0x3FFFull)), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
    if (memory == MAP_FAILED) return perror("mmap"), 1;
    pages[CODE >> 32] = (uint64_t)part;
    part[(CODE >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    part[(DATA >> 12) & 0xFFFFF] = part[(LOW >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    if (moved) {
        if (mmap((void *)((CODE + BY) & ~0x3FFFull), 0x4000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return perror("mmap"), 1;
        part[((CODE + BY) >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
        part[((DATA + BY) >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    }
    _Alignas(16) static uint64_t one[0x280], two[0x280];
    static uint8_t data[BYTES], after[BYTES], vectors[0x100];
    long alike = 0, differ = 0, n = 0, loose = 0, endless = 0;
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 7);
    // EACH's lines run again, with other numbers.
    while (left-- > 0 || (left = each - 1, fgets(line, sizeof line, stdin))) {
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
        if (*at == '=') {
            sscanf(at + 1, "%31s", name);
            if (strcmp(name, before) != 0 && before[0]) { tell(before, fast, slow); fast = slow = 0; }
            strcpy(before, name);
        }
        for (int i = 0; i < BYTES; i++) data[i] = (uint8_t)rand();
        for (int i = 0; i < 0x100; i += 16) wide(data + 0x1000 + i);
        for (int i = 0; i < 0x100; i += 16) wide(vectors + i);
        // Now and then the same element all over, that of rax, as scas and cmps go on over, but for a few bytes.
        if (rand() % 3 == 0) {
            int size = 1 << rand() % 4;
            for (int i = 0; i < BYTES; i++) data[i] = (uint8_t)(regs[0] >> 8 * ((i + LOW - regs[7]) & (uint64_t)(size - 1)));
            for (int i = rand() % 5; i > 0; i--) data[rand() % BYTES] ^= (uint8_t)(1 << rand() % 8);
        }
        if (rand() % 4 == 0) { text(vectors, sizeof vectors); text(data + 0x1000, 0x100); }
        // Mostly as Windows starts a thread, some with flags raised already or denormals made 0, and some that the
        // templates refuse.
        static const uint64_t controls[] = {0x1F80, 0x1F80, 0x1F80, 0x1FA0, 0x1FBF, 0x9F80, 0x1FC0, 0x9FC0, 0x9FC0, 0x3F80, 0x5F80, 0x7F80, 0x1F00, 0x1D80};
        uint64_t mxcsr = controls[rand() % (sizeof controls / sizeof controls[0])];
        // For ldmxcsr, and one with a bit that has to be 0.
        for (int i = 0; i < 16; i++) { uint32_t v = i == 15 ? 0x11F80 : (uint32_t)controls[i % (sizeof controls / sizeof controls[0])]; memcpy(data + 0x1100 + 4 * i, &v, 4); }
        {
            // For fldcw.
            static const uint16_t words[16] = {0x27F, 0x27F, 0x27F, 0x7F, 0x7F, 0x7F, 0x37F, 0x37F, 0xE7F, 0xE7F, 0xC7F, 0x67F, 0xA7F, 0x17F, 0x27E, 0x27F};
            memcpy(data + 0x1140, words, sizeof words);
            numbers();
        }
        n++;
        // ONLY=N runs line N alone, with what it would have had among the others.
        if (getenv("ONLY") && n != atol(getenv("ONLY"))) continue;
        // Each page now and then allows less. Translated code goes to the first of the two by the table of plain pages when both
        // allow it, and asks the table of pages for the second, as nothing follows that.
        part[(LOW >> 12) & 0xFFFFF] = PAGE_READ | (n % 8 == 5 ? 0 : PAGE_WRITE);
        part[(DATA >> 12) & 0xFFFFF] = n % 8 == 7 ? 0 : PAGE_READ | (n % 8 == 6 ? 0 : PAGE_WRITE);
        two[CPU_PAGES / 8] = (uint64_t)pages;
        x86_plain(two, LOW, BYTES);
        prepare(one, code, size, regs, flags, data, vectors, mxcsr);
        if (getenv("TRACE")) {
            // Where the interpreter is after each of the first instructions.
            for (int k = 1; k < 80; k++) {
                prepare(one, code, size, regs, flags, data, vectors, mxcsr);
                uint64_t s = x86_run(one, k);
                printf("  %d: rip +%llx stop %llu rcx %llx\n", k, one[CPU_RIP / 8] - CODE, s, one[1]);
                if (s != 2) break;
            }
            prepare(one, code, size, regs, flags, data, vectors, mxcsr);
        }
        uint64_t stop1 = x86_run(one, 100000);
        // One that never ends says nothing.
        if (stop1 == STOP_ENOUGH) { endless++; continue; }
        memcpy(after, (void *)(up + LOW), BYTES);
        prepare(two, code, size, regs, flags, data, vectors, mxcsr);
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
                for (int i = 0; i < 0x1000; i++) ((uint8_t *)(DATA + BY))[i] = (uint8_t)~data[0x1000 + i];
                low = CODE + BY;
                high = DATA + BY + 0x1000;
            }
            uint64_t start = low;
            static uint32_t places[0x20000 / 32];
            memset(places, 0, sizeof places);
            if (moved) for (int i = 0; i < site_count; i++) places[sites[i] / 32] |= 1u << sites[i] % 32;
            uint64_t size = translate_moving(two, &start, 1, low, high, saved, sizeof saved, 0, places);
            x86_forget(two, CODE, 0x1000);
            if (size != 0) loaded += load_all(two, (const uint64_t *)saved, CODE);
        }
        uint64_t ended = STOP_ENOUGH;
        if (each) { if (x86_translated(two, 1) == 0) slow++; else fast++; }
        // SHORT: the first block ends after so many instructions, wherever that is.
        else if (getenv("SHORT")) ended = x86_translated(two, (uint64_t)(n % 13 + 1));
        uint64_t stop2;
        // The code cache is full now and then, and the runtime collects.
        if (ended != 0 && ended != STOP_ENOUGH) stop2 = ended;
        else while ((stop2 = x86_run(two, 0)) == STOP_SAFEPOINT) { x86_collect(two); two[0x320 / 8] = 0; }
        int bad = stop1 != stop2 || memcmp(after, (void *)(up + LOW), BYTES) != 0;
        if (stop1 == STOP_ACCESS) bad |= one[CPU_FAULT_AT / 8] != two[CPU_FAULT_AT / 8] || one[CPU_FAULT_KIND / 8] != two[CPU_FAULT_KIND / 8];
        // Translated 32-bit code uses the places of r8 to r15.
        for (int i = 0; i < (up ? 8 : 16); i++) bad |= one[i] != two[i];
        bad |= one[CPU_RIP / 8] != two[CPU_RIP / 8];
        bad |= memcmp((uint8_t *)one + VECTORS, (uint8_t *)two + VECTORS, 0x100) != 0;
        bad |= memcmp((uint8_t *)one + CPU_UPPERS, (uint8_t *)two + CPU_UPPERS, 0x100) != 0;
        // Flags that nothing reads before they are made again may be others if something faults meanwhile.
        uint64_t other_flags = one[CPU_FLAGS / 8] ^ two[CPU_FLAGS / 8];
        int faulted = stop1 == STOP_ACCESS || stop1 == STOP_DIVIDE || stop1 == STOP_FLOAT || stop1 == STOP_PROTECTION || stop1 == STOP_X87;
        if (faulted && other_flags != 0 && (other_flags & ~0x8D5ull) == 0) { other_flags = 0; loose++; }
        bad |= other_flags != 0;
        bad |= one[CPU_MXCSR / 8] != two[CPU_MXCSR / 8];
        // All of x87 but C1, and but what empty registers had.
        for (int i = 0; i < 24; i++) {
            int at = CPU_X87_CONTROL / 8 + i;
            uint64_t other = one[at] ^ two[at];
            if (i == 1) other &= ~0x200ull;
            if (i == 3 || (i >= 4 && i < 20 && !(one[CPU_X87_TAGS / 8] >> (i - 4) / 2 & 1))) other = 0;
            if (i == 23) other = 0;
            if (other == 0) continue;
            if (differ < 5) printf("  x87 %d: %llx and %llx\n", i, one[at], two[at]);
            bad = 1;
        }
        if (!bad) { alike++; continue; }
        if (++differ <= 5) {
            printf("differ: line %ld, stops %llu and %llu, rip %llx and %llx\n  %s", n, stop1, stop2, one[CPU_RIP / 8], two[CPU_RIP / 8], line);
            for (int i = 0; i < 16; i++)
                if (one[i] != two[i]) printf("  register %d: %016llx interpreted, %016llx translated\n", i, one[i], two[i]);
            for (int i = 0; i < 16; i++)
                if (memcmp((uint8_t *)one + VECTORS + 16 * i, (uint8_t *)two + VECTORS + 16 * i, 16) != 0) printf("  xmm%d differs\n", i);
            for (int i = 0; i < 16; i++)
                if (memcmp((uint8_t *)one + CPU_UPPERS + 16 * i, (uint8_t *)two + CPU_UPPERS + 16 * i, 16) != 0) printf("  ymm%d's upper half differs\n", i);
            if (one[CPU_MXCSR / 8] != two[CPU_MXCSR / 8]) printf("  mxcsr %llx and %llx\n", one[CPU_MXCSR / 8], two[CPU_MXCSR / 8]);
            if (one[CPU_FLAGS / 8] != two[CPU_FLAGS / 8]) printf("  flags %03llx and %03llx\n", one[CPU_FLAGS / 8], two[CPU_FLAGS / 8]);
            if (stop1 == STOP_ACCESS) printf("  faults at %llx, %llu and %llx, %llu\n", one[CPU_FAULT_AT / 8], one[CPU_FAULT_KIND / 8], two[CPU_FAULT_AT / 8], two[CPU_FAULT_KIND / 8]);
            for (int i = 0; i < BYTES; i++)
                if (after[i] != ((uint8_t *)(up + LOW))[i]) { printf("  memory at %+d: %02x and %02x\n", i - 0x1000, after[i], ((uint8_t *)(up + LOW))[i]); break; }
        }
    }
    if (before[0]) tell(before, fast, slow);
    if (ahead) printf("blocks: %ld blocks translated ahead%s and loaded\n", loaded, moved ? " at another base" : "");
    printf("blocks: %ld runs alike, %ld differ\n", alike, differ);
    if (endless) printf("blocks: %ld never ended\n", endless);
    if (loose) printf("blocks: %ld of them faulted before flags that nothing had read were made again\n", loose);
    // With MAST_JIT_STATS: what the translator left to the interpreter, as "count op sub", for the test to name.
    const uint64_t *counts = (const uint64_t *)x86_counts();
    if (counts && getenv("MAST_JIT_STATS"))
        for (int i = 0; i < 256 * 256; i++) if (counts[i]) fprintf(stderr, "%llu %d %d\n", counts[i], i >> 8, i & 255);
    return differ != 0;
}
