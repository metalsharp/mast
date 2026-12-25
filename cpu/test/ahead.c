// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What x86_ahead translates of an image, and what x86_load takes back. A small program jumps forward and back, into
// the middle of a block, calls and comes back, and would go on to code that can't be read, that ends in the middle of
// an instruction at the end of its page, or that is in another image. Every block it reaches has to be in the file,
// and no other; then it runs from the file alone, at the base it was made at and at another; and once its code
// changes, what was loaded isn't used. Last a program whose code is several times the code cache, which so drops the
// blocks again and again, and takes them from the file again.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "../state.h"

#define CODE 0x800001000ull
#define SIZE 0x3000ull
#define DATA 0x800008000ull
#define BY 0x10000ull
// Where the guest code of a block of the file starts in the image.
#define START(k) (out[8 + 4 * (k)] & 0xFFFFFFFF)

uint64_t x86_host_clock_page(uint64_t state, uint64_t page) { return 0; }
uint64_t x86_cache(uint64_t what);
uint64_t x86_wants_collect(void);
uint64_t x86_collect(uint64_t *state);

static uint64_t pages[0x8000], out[1 << 16];
static uint8_t part[0x100000];
static _Alignas(16) uint64_t state[0x280];
static int wrong;

static void check(int good, const char *what) { if (!good) { wrong++; printf("ahead: wrong: %s\n", what); } }

// The program. Page 0 is what runs, page 1 can't be executed, and page 2 ends in the middle of an instruction.
static void code(uint8_t *c) {
    memset(c, 0xCC, SIZE);
    // 000: test eax, eax; jz 040; call 100; jmp 200
    static const uint8_t first[] = {0x85, 0xC0, 0x74, 0x3C, 0xE8, 0xF7, 0, 0, 0, 0xE9, 0xF2, 1, 0, 0};
    // 040: inc edx; inc edx; dec ecx; jnz 042, which is in the middle of this block; call 100; jmp 300
    static const uint8_t second[] = {0xFF, 0xC2, 0xFF, 0xC2, 0xFF, 0xC9, 0x75, 0xFA, 0xE8, 0xB3, 0, 0, 0, 0xE9, 0xAE, 2, 0, 0};
    // 100: add ebx, 5; push rax; pop rax; ret. With the stack in it, it is no function that a block has within it.
    static const uint8_t function[] = {0x83, 0xC3, 0x05, 0x50, 0x58, 0xC3};
    // 500: call 2100; add ebx, ebx; int3. 2100: add ebx, 5; ret, which a block has within it.
    static const uint8_t sixth[] = {0xE8, 0xFB, 0x1B, 0, 0, 0x01, 0xDB, 0xCC}, small[] = {0x83, 0xC3, 0x05, 0xC3};
    memcpy(c + 0x500, sixth, sizeof sixth);
    memcpy(c + 0x2100, small, sizeof small);
    // 200: mov eax, 0; mov ecx, 3; jmp 000, back
    static const uint8_t third[] = {0xB8, 0, 0, 0, 0, 0xB9, 3, 0, 0, 0, 0xE9, 0xF1, 0xFD, 0xFF, 0xFF};
    // 300: test ebx, ebx; jz 1000, which can't be executed; js 2FF0, whose end is in the middle of an instruction;
    // js 10000, past the image; jrcxz 380; int3. 380: loop 3A0; jmp 300, which was translated already. 3A0: int3
    static const uint8_t fourth[] = {0x85, 0xDB, 0x0F, 0x84, 0xF8, 0x0C, 0, 0, 0x0F, 0x88, 0xE2, 0x2C, 0, 0,
                                     0x0F, 0x88, 0xEC, 0xFC, 0, 0, 0xE3, 0x6A, 0xCC};
    static const uint8_t fifth[] = {0xE2, 0x1E, 0xE9, 0x79, 0xFF, 0xFF, 0xFF};
    memcpy(c, first, sizeof first);
    memcpy(c + 0x40, second, sizeof second);
    memcpy(c + 0x100, function, sizeof function);
    memcpy(c + 0x200, third, sizeof third);
    memcpy(c + 0x300, fourth, sizeof fourth);
    memcpy(c + 0x380, fifth, sizeof fifth);
    memset(c + 0x2FF0, 0x90, 14);
    c[0x2FFE] = 0x81;
    c[0x2FFF] = 0xC0;
}

static void start(uint64_t base) {
    memset(state, 0, sizeof state);
    state[0] = 1;
    state[4] = DATA + 0xF00;
    state[CPU_RIP / 8] = base;
    state[CPU_FLAGS / 8] = 0x202;
    state[CPU_MXCSR / 8] = 0x1F80;
    state[CPU_PAGES / 8] = (uint64_t)pages;
    state[CPU_OPCODES / 8] = (uint64_t)x86_opcodes;
    state[CPU_FORMS / 8] = (uint64_t)x86_forms;
}

// Runs the program with the translator, and says whether it ended as the interpreter ends it.
static int same(uint64_t base) {
    start(base);
    uint64_t stop = x86_run(state, 100000);
    uint64_t want[CPU_FS / 8];
    memcpy(want, state, sizeof want);
    start(base);
    return x86_run(state, 0) == stop && stop == STOP_BREAKPOINT && memcmp(want, state, sizeof want) == 0;
}

// FUNCTIONS functions, each of which adds 40 numbers from memory and one of its own, and a loop that calls them all.
#define LARGE 0x800200000ull
#define FUNCTIONS 5500
#define ROUNDS 3
uint64_t mast_translations_pack(uint8_t *at, uint64_t size);
static void large(void) {
    uint64_t room = 0x180000, space = 64 << 20;
    uint8_t *c = mmap((void *)LARGE, room, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
    uint64_t *file = mmap(NULL, space, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (c == MAP_FAILED || file == MAP_FAILED) { check(0, "mmap"); return; }
    for (uint64_t at = 0; at < room; at += 0x1000) part[((LARGE + at) >> 12) & 0xFFFFF] = PAGE_READ | PAGE_EXECUTE;
    memset(c, 0xCC, room);
    // call each; dec ecx; jnz to the start; int3
    for (int i = 0; i < FUNCTIONS; i++) {
        int32_t by = 0x8000 + i * 0x100 - (i * 5 + 5);
        c[i * 5] = 0xE8;
        memcpy(c + i * 5 + 1, &by, 4);
        uint8_t *f = c + 0x8000 + i * 0x100;
        for (int k = 0; k < 40; k++) { static const uint8_t add[] = {0x48, 0x03, 0x43}; memcpy(f, add, 3); f[3] = (uint8_t)(k % 8 * 8); f += 4; }
        f[0] = 0x48; f[1] = 0x05;
        memcpy(f + 2, &i, 4);
        f[6] = 0xC3;
    }
    int end = FUNCTIONS * 5, back = -(end + 8);
    c[end] = 0xFF; c[end + 1] = 0xC9; c[end + 2] = 0x0F; c[end + 3] = 0x85;
    memcpy(c + end + 4, &back, 4);
    uint64_t starts[] = {LARGE}, sum = 0;
    for (int i = 0; i < 8; i++) sum += ((uint64_t *)DATA)[i] = 0x1234567 * (i + 1);
    start(LARGE);
    uint64_t size = translate_ahead(state, starts, 1, LARGE, LARGE + room, file, space, 0), count = file[3];
    check(size != 0 && load_all(state, file, LARGE) == count, "the large program wasn't translated and kept");
    uint64_t taken = x86_cache(5), stop;
    start(LARGE);
    state[0] = 0; state[1] = ROUNDS; state[3] = DATA;
    // The runtime collects when a thread stops for it.
    while ((stop = x86_run(state, 0)) == STOP_SAFEPOINT) { x86_collect(state); state[0x320 / 8] = 0; }
    taken = x86_cache(5) - taken;
    check(stop == STOP_BREAKPOINT && state[0] == ROUNDS * (FUNCTIONS * 5 * sum + FUNCTIONS * (FUNCTIONS - 1ull) / 2), "the large program's sum");
    check(x86_cache(0) != 0 && taken > count, "no block was taken from the file again after a collection");
    // The same from starts that are known to run, with neighbours taken together and their jumps made straight.
    uint64_t *many = malloc(8 * (FUNCTIONS + 1));
    many[0] = LARGE;
    for (int i = 0; i < FUNCTIONS; i++) many[i + 1] = LARGE + 0x8000 + i * 0x100;
    x86_forget(state, LARGE, room);
    size = translate_ahead(state, many, FUNCTIONS + 1, LARGE, LARGE + room, file, space, FUNCTIONS + 1);
    uint64_t runs = 0;
    for (uint64_t k = 0; k < file[3]; k++) runs += file[8 + 4 * k] >> 47 & 1;
    check(size != 0 && runs == FUNCTIONS + 1, "not every start is known to run");
    check(load_all(state, file, LARGE) == file[3], "the large program wasn't kept again");
    uint64_t made = x86_cache(5);
    start(LARGE);
    state[0] = 0; state[1] = ROUNDS; state[3] = DATA;
    while ((stop = x86_run(state, 0)) == STOP_SAFEPOINT) { x86_collect(state); state[0x320 / 8] = 0; }
    check(stop == STOP_BREAKPOINT && state[0] == ROUNDS * (FUNCTIONS * 5 * sum + FUNCTIONS * (FUNCTIONS - 1ull) / 2), "the large program's sum with neighbours");
    check(x86_cache(5) - made >= FUNCTIONS, "the neighbours weren't taken");
    // The same from a packed file. Blocks of a piece that was changed are translated instead, and the program does what it did.
    uint64_t before = size;
    size = mast_translations_pack((uint8_t *)file, size);
    check(size < before / 2 && file[6] > 8 && file[4] + file[5] == size, "the large program wasn't packed");
    uint64_t unchanged = 0;
    for (int changed = 0; changed < 2; changed++) {
        if (changed) for (uint64_t i = 0; i < file[5]; i += file[5] / 7) ((uint8_t *)file)[file[4] + i] ^= 0x55;
        x86_forget(state, LARGE, room);
        check(load_all(state, file, LARGE) == file[3], "the packed program wasn't kept");
        made = x86_cache(5);
        uint64_t own = x86_cache(6);
        start(LARGE);
        state[0] = 0; state[1] = ROUNDS; state[3] = DATA;
        while ((stop = x86_run(state, 0)) == STOP_SAFEPOINT) { x86_collect(state); state[0x320 / 8] = 0; }
        check(stop == STOP_BREAKPOINT && state[0] == ROUNDS * (FUNCTIONS * 5 * sum + FUNCTIONS * (FUNCTIONS - 1ull) / 2), "the packed program's sum");
        made = x86_cache(5) - made, own = x86_cache(6) - own;
        // A few are made here in any case: after a collection a return begins a block where the file has none, in the middle of
        // the block with the call, and those that follow it end elsewhere too.
        check(made >= (changed ? 1 : FUNCTIONS) && (changed ? own > unchanged : own < FUNCTIONS), "the packed program's blocks came from elsewhere");
        unchanged = own;
        printf("ahead: packed%s, %llu to %llu bytes in %llu pieces: %llu taken, %llu translated\n", changed ? " and changed" : "", before, size, file[6], made, own);
    }
    printf("ahead: the large program has %llu blocks, %llu taken, %llu collections\n", count, taken, x86_cache(0));
}

// A block of a file with a small function within it, from another page: it is taken only while the function is what it was.
static void inner(void) {
    code((uint8_t *)CODE);
    code((uint8_t *)(CODE + BY));
    x86_forget(state, CODE, SIZE);
    x86_forget(state, CODE + BY, SIZE);
    uint64_t starts[] = {CODE + 0x500};
    start(CODE);
    check(translate_ahead(state, starts, 1, CODE, CODE + SIZE, out, sizeof out, 0) != 0 && out[3] == 1 && START(0) == 0x500 && out[8] >> 46 & 1,
          "the block with a function within it isn't there alone");
    for (uint64_t at = 0; at <= BY; at += BY) {
        uint8_t *constant = (uint8_t *)(CODE + at + 0x2102);
        check(load_all(state, out, CODE + at) == 1, "the block with a function within it wasn't kept");
        for (int turn = 0; turn < 3; turn++) {
            // 5, which the file has, then 7, and 5 again.
            *constant = turn == 1 ? 7 : 5;
            x86_forget(state, CODE + at + 0x2000, 0x1000);
            uint64_t taken = x86_cache(5);
            check(same(CODE + at + 0x500) && state[3] == 2ull * *constant, "a block has a function within it as it was before");
            check(x86_cache(5) - taken == (turn != 1), turn == 1 ? "a block was taken though the function within it isn't the file's" : "the block with a function within it wasn't taken");
        }
        // Nor while the function is no code.
        part[((CODE + at + 0x2000) >> 12) & 0xFFFFF] = PAGE_READ;
        x86_forget(state, CODE + at + 0x2000, 0x1000);
        start(CODE + at + 0x500);
        check(x86_run(state, 0) == STOP_ACCESS && state[CPU_FAULT_AT / 8] == CODE + at + 0x2100, "a function ran in a page without code");
        part[((CODE + at + 0x2000) >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE | PAGE_EXECUTE;
        x86_forget(state, CODE + at + 0x2000, 0x1000);
    }
}

int main(void) {
    setenv("MAST_CODE_CACHE", "4", 1);
    if (mmap((void *)(CODE & ~0x3FFFull), 0x1C000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == MAP_FAILED) return perror("mmap"), 1;
    pages[CODE >> 32] = (uint64_t)part;
    for (uint64_t at = 0; at <= BY; at += BY) {
        part[((CODE + at) >> 12) & 0xFFFFF] = part[((CODE + at + 0x2000) >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE | PAGE_EXECUTE;
        part[((CODE + at + 0x1000) >> 12) & 0xFFFFF] = PAGE_READ;
    }
    part[(DATA >> 12) & 0xFFFFF] = PAGE_READ | PAGE_WRITE;
    code((uint8_t *)CODE);
    code((uint8_t *)(CODE + BY));

    // The blocks: every target of a jump and a call. What follows a branch forward that may not be taken, at 004, 308, 30E and
    // 314, is in the block with the branch, and what follows a call, at 009 and 04D, in that with the call. After `js 10000` at 30E comes `jrcxz`, and int3 at 316.
    static const uint64_t want[] = {0x000, 0x040, 0x042, 0x048, 0x100, 0x200, 0x300, 0x316,
                                    0x380, 0x382, 0x3A0, 0x2FF0};
    int wanted = sizeof want / sizeof want[0];
    uint64_t starts[] = {CODE};
    start(CODE);
    uint64_t size = translate_ahead(state, starts, 1, CODE, CODE + SIZE, out, sizeof out, 0);
    check(size != 0, "nothing was translated");
    uint64_t count = out[3];
    for (int i = 0; i < wanted; i++) {
        int found = 0;
        for (uint64_t k = 0; k < count; k++) found += START(k) == want[i];
        if (found != 1) { wrong++; printf("ahead: the block at %03llx is there %d times\n", want[i], found); }
    }
    for (uint64_t k = 0; k < count; k++) {
        int found = 0;
        for (int i = 0; i < wanted; i++) found += START(k) == want[i];
        if (!found) { wrong++; printf("ahead: a block at %03llx, which nothing goes to\n", START(k)); }
        if (START(k) == 0x2FF0) check((out[8 + 4 * k] >> 32 & 0xFFFF) == 14, "the block before half an instruction ends elsewhere");
    }

    // Every block that runs comes from the file: no other is made.
    for (uint64_t at = 0; at <= BY; at += BY) {
        check(load_all(state, out, CODE + at) == count, "not every block was kept");
        uint64_t before = x86_cache(3), taken = x86_cache(5);
        check(same(CODE + at), "it ends in another way than interpreted");
        check(x86_cache(3) > before && x86_cache(3) - before == x86_cache(5) - taken, "a block that runs wasn't in the file");
        printf("ahead: %llu of the %llu blocks ran\n", x86_cache(5) - taken, count);
    }

    // A block that isn't what was written is translated instead, and noted for the next time.
    uint64_t *lesson = calloc(1, 4096), was = x86_cache(5);
    x86_forget(state, CODE, 0x1000);
    for (uint64_t k = 0; k < count; k++) if (START(k) == 0x100) ((uint8_t *)out)[out[4] + ((out[9 + 4 * k] & 0xFFFFFFFF) << 4)] ^= 1;
    load_all(state, out, CODE);
    check(x86_learn(state, CODE, SIZE, lesson, 4096) == 1, "it learns nothing");
    check(same(CODE), "with a changed block in the file it ends in another way than interpreted");
    check(x86_cache(5) > was, "nothing was taken beside a changed block");
    // After the header is a bit for each two bytes, and then the list.
    const uint32_t *list = (const uint32_t *)(lesson + 8 + (SIZE + 127) / 128);
    check(lesson[1] == 64 && lesson[3] == 1 && *list == 0x100, "the changed block wasn't translated and noted, alone");
    check(lesson[8 + 0x100 / 128] == 1, "that it was noted isn't marked");
    // Translated again, as in another process that has this file too, it isn't noted twice; what is new is.
    x86_forget(state, CODE, 0x1000);
    check(same(CODE), "translated again it ends in another way than interpreted");
    check(lesson[3] > 1, "the other blocks weren't noted");
    for (uint64_t k = 1; k < lesson[1]; k++) check(list[k] != 0x100, "a block was noted twice");
    // Without room for guesses there is only what is known to run.
    uint64_t what[] = {(uint64_t)starts, 1, 1, CODE, CODE + SIZE, (uint64_t)out, sizeof out, 0, 0};
    check(x86_ahead(state, what) != 0 && out[3] == 1 && START(0) == 0, "blocks were made that nobody ran or asked for");
    size = translate_ahead(state, starts, 1, CODE, CODE + SIZE, out, sizeof out, 1);
    // What the program is known to run is said in the table, and nothing else.
    for (uint64_t k = 0; k < out[3]; k++) check((out[8 + 4 * k] >> 47 & 1) == (START(k) == 0), "the file says wrongly what is known to run");

    // Once the program is dropped it is translated anew, and nothing comes from the file.
    x86_forget(state, CODE, 0x1000);
    uint64_t taken = x86_cache(5);
    check(same(CODE), "translated anew it ends in another way than interpreted");
    check(x86_cache(5) == taken, "a block was taken from the file after its code was forgotten");
    load_all(state, out, CODE);

    // Its code changes, as the runtime does it and as the program does it: `add ebx, 5` adds 7, and then 9.
    ((uint8_t *)CODE)[0x102] = 7;
    x86_forget(state, CODE + 0x100, 4);
    taken = x86_cache(5);
    check(same(CODE), "after its code changed it ends in another way than interpreted");
    check(x86_cache(5) == taken, "a block was taken from the file after its code changed");
    static const uint8_t writer[] = {0xC6, 0x05, 0xFB, 0xFC, 0xFF, 0xFF, 9, 0xE9, 0xF4, 0xFB, 0xFF, 0xFF}; // 400: mov byte [102], 9; jmp 000
    memcpy((void *)(CODE + BY + 0x400), writer, sizeof writer);
    x86_forget(state, CODE + BY + 0x400, sizeof writer);
    start(CODE + BY + 0x400);
    state[CPU_RIP / 8] = CODE + BY + 0x400;
    check(x86_run(state, 0) == STOP_BREAKPOINT && ((uint8_t *)(CODE + BY))[0x102] == 9, "the program didn't change its code");
    check((uint32_t)state[3] == 18, "the program ran the code from before its change");
    inner();
    large();
    printf("ahead: %llu blocks translated and kept, %d wrong\n", count, wrong);
    return wrong != 0;
}
