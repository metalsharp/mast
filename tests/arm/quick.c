// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast_ec_call of host/ec.s by itself: which functions of signatures/guest.s it does without leaving ARM64EC code, and that it leaves
// for all else with the arguments as they came. quick.sh builds it. Without Mast's entitlement the Mac doesn't keep x18 for a program,
// so x28 has the TEB here.
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <unistd.h>

#include "host/ec.h"
#include "host/state.h"

#define F(t, at) (*(uint64_t *)((t) + (at)))
#define ROOM 160
enum { ACQUIRE, RELEASE, THREAD, ERROR, SET_ERROR, COUNTER, COPY, MOVE, RTL_MOVE, RTL_COPY, FILL, COMPARE, FUNCTIONS };
static const char *const names[] = { "RtlAcquireSRWLockExclusive, RtlReleaseSRWLockExclusive", "", "GetCurrentThreadId", "GetLastError", "SetLastError", "QueryPerformanceCounter",
    "memcpy", "memmove", "RtlMoveMemory", "RtlCopyMemory", "memset", "memcmp" };

extern char mast_ec_quick[], mast_ec_quicked[], mast_ec_slow[];
extern uint64_t mast_ec_ahead;

// What else of the host's ec.s names.
uint8_t *mast_ec_map;
uint64_t mast_ec_thunk, mast_ec_ahead;
void mast_guest_entry(void) {}
#undef mast_ec_side
int mast_ec_side(int side) { return side; }
void mast_ec_ready(uint64_t t) { (void)t; }
uint64_t mast_ec_next(uint64_t t) { (void)t; return 1; }
void os_set_custom_x18_abi_enabled(_Bool on) { (void)on; }

// Whoever leaves ends here, with its registers in the thread's records.
static __thread jmp_buf left;
static __thread int slow;
void mast_ec_took(uint64_t t) { (void)t; slow = 1; longjmp(left, 1); }

// As a thunk calls: the function in x9, the arguments in their places, and `blr x16`. The result is in x8.
uint64_t thunk(uint64_t function, uint64_t a, uint64_t teb, uint64_t b, uint64_t c);
__asm__(".text\n.p2align 2\n_thunk:\n"
    "stp x29, x30, [sp, #-112]!\nmov x29, sp\nstp x19, x20, [sp, #16]\nstp x21, x22, [sp, #32]\nstp x25, x26, [sp, #48]\nstp x27, x28, [sp, #64]\n"
    "mov x28, x2\nmov x9, x0\nmov x0, x1\nmov x1, x3\nmov x2, x4\nmov x3, #0x44\nmov x8, #0x55\n"
    "adrp x16, _mast_ec_call@PAGE\nadd x16, x16, _mast_ec_call@PAGEOFF\nblr x16\nmov x0, x8\n"
    "ldp x27, x28, [sp, #64]\nldp x25, x26, [sp, #48]\nldp x21, x22, [sp, #32]\nldp x19, x20, [sp, #16]\nldp x29, x30, [sp], #112\nret\n");

// All pages are plain memory, but for those that a test says have translated code.
static uint64_t pages[1 << 15];
static uint8_t plain[1 << 20], coded[1 << 20];
static __thread uint64_t own, teb;
static void new_thread(void) {
    own = (uint64_t)calloc(1, 0x4000); teb = (uint64_t)calloc(1, 0x4000);
    F(teb, EC_TEB_THREAD) = own;
    F(own, CPU_PAGES) = (uint64_t)pages;
}
static __attribute__((noinline)) uint64_t call3(uint64_t function, uint64_t a, uint64_t b, uint64_t c) {
    slow = 0;
    if (setjmp(left)) return 0;
    F(own, E_HOST) = ((uint64_t)__builtin_frame_address(0) - 4096) & ~15ull;
    return thunk(function, a, teb, b, c);
}
static uint64_t call(uint64_t function, uint64_t a) { return call3(function, a, 0x22, 0x33); }

static int failed, faults;
#define CHECK(what, ok) do { if (!(ok)) { printf("wrong: %s\n", what); failed++; } } while (0)
// As mast_ec_signal does.
static void on_fault(int number, siginfo_t *info, void *context) {
    (void)info;
    ucontext_t *u = context;
    uint64_t pc = u->uc_mcontext->__ss.__pc;
    if (pc < (uint64_t)mast_ec_quick || pc >= (uint64_t)mast_ec_quicked) { signal(number, SIG_DFL); return; }
    faults++;
    u->uc_mcontext->__ss.__pc = (uint64_t)mast_ec_slow;
}
static int arguments_stay(uint64_t a) { return slow && F(own, RCX) == a && F(own, RDX) == 0x22 && F(own, 0x40) == 0x33 && F(own, 0x48) == 0x44; }

static int three_stay(void *a, const void *b, uint64_t c) { return slow && F(own, RCX) == (uint64_t)a && F(own, RDX) == (uint64_t)b && F(own, 0x40) == c && F(own, 0x48) == 0x44; }

static uint8_t *code;
static uint64_t at(int which) { return (uint64_t)code + (uint64_t)which * ROOM; }
static uint64_t shared[2], count;
static void *locks(void *u) {
    (void)u;
    new_thread();
    for (int i = 0; i < 200000; i++) {
        while (call(at(ACQUIRE), (uint64_t)shared), slow) sched_yield();
        count++;
        call(at(RELEASE), (uint64_t)shared);
        if (slow) abort();
    }
    return NULL;
}
// The functions for memory against the Mac's: every length up to 300 and some longer ones, at places of every kind, right up to memory
// that isn't there on both sides, and nothing else written.
static void memory(void) {
    enum { SPAN = 0x8000 };
    uint8_t *from = mmap(NULL, 3 * SPAN, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0), *to = mmap(NULL, 3 * SPAN, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0), *want = malloc(SPAN);
    from += SPAN; to += SPAN;
    mprotect(from, SPAN, PROT_READ | PROT_WRITE); mprotect(to, SPAN, PROT_READ | PROT_WRITE);
    for (int i = 0; i < SPAN; i++) from[i] = (uint8_t)(rand() >> 7);
    static const int longer[] = { 511, 512, 513, 1000, 4095, 4096, 4097, 16383, 16384, 20001 };
    int which = 0;
    for (int k = 0; k < 301 + 10; k++) for (int place = 0; place < 36; place++) {
        uint64_t n = k <= 300 ? (uint64_t)k : (uint64_t)longer[k - 301], a = place < 17 ? (uint64_t)place : SPAN - n - (uint64_t)(place - 17) % 17, b = place % 2 ? SPAN - n - (uint64_t)place % 5 : (uint64_t)place * 3 % 19;
        uint8_t *source = from + b, *target = to + a;
        memset(to, 0xA5, SPAN); memset(want, 0xA5, SPAN); memcpy(want + a, source, n);
        if (call3(at(COPY + which++ % 4), (uint64_t)target, (uint64_t)source, n) != (uint64_t)target || slow || memcmp(to, want, SPAN)) { printf("%llu bytes, place %d: ", n, place); CHECK("a copy", 0); }
        // It gives -1, 0 or 1, for the first byte that differs, wherever that is.
        if (call3(at(COMPARE), (uint64_t)target, (uint64_t)source, n) != 0 || slow) { printf("%llu bytes, place %d: ", n, place); CHECK("two that are the same", 0); }
        for (int t = 0; n && t < 3; t++) {
            uint64_t i = t == 0 ? 0 : t == 1 ? n - 1 : (uint64_t)rand() % n, late = i + (uint64_t)rand() % (n - i); uint8_t was = target[i], later = target[late];
            target[late] ^= 0xFF; target[i] = (uint8_t)(was + 1 + rand() % 255);
            uint64_t is = call3(at(COMPARE), (uint64_t)target, (uint64_t)source, n), should = target[i] < source[i] ? 0xFFFFFFFF : 1;
            if (is != should || slow) { printf("%llu bytes, byte %llu: ", n, i); CHECK("two that differ", 0); }
            target[late] = later; target[i] = was;
        }
        memset(to, 0xA5, SPAN); memset(want, 0xA5, SPAN); memset(want + a, k & 0xFF, n);
        if (call3(at(FILL), (uint64_t)target, 0xABCDEF00 | (k & 0xFF), n) != (uint64_t)target || slow || memcmp(to, want, SPAN)) { printf("%llu bytes, place %d: ", n, place); CHECK("filling", 0); }
    }
    // Places that overlap are the function's, with nothing done yet; next to each other they don't.
    memcpy(to, from, SPAN); memcpy(want, from, SPAN);
    for (uint64_t n = 1; n < 200; n++) for (int64_t by = -(int64_t)n; by <= (int64_t)n; by++) {
        call3(at(MOVE), (uint64_t)(to + 400 + by), (uint64_t)(to + 400), n);
        int apart = by == (int64_t)n || by == -(int64_t)n;
        if (apart ? slow : !three_stay(to + 400 + by, to + 400, n) || memcmp(to, want, SPAN)) CHECK("places that overlap", 0);
        if (apart) memcpy(to, from, 1000);
    }
    // Memory that ends in the middle: the function gets it as it came, and the program its fault at the right place.
    for (uint64_t n = 1; n < 400; n += 7) for (int t = 0; t < 5; t++) {
        uint8_t *end = t == 0 ? to + SPAN - n / 2 : to, *source = t == 1 ? from + SPAN - n / 2 : from; int was = faults;
        if (t == 2) end = to + SPAN - n / 2;
        call3(at(t < 2 ? COPY : t == 2 ? FILL : COMPARE), (uint64_t)(t == 3 ? from + SPAN - n / 2 : end), t == 2 ? 7 : (uint64_t)(t == 4 ? from + SPAN - n / 2 : source), n);
        // One that compares may be done before it gets there.
        if (t < 3 && !(three_stay(end, t == 2 ? (void *)7 : source, n) && faults == was + 1)) CHECK("memory that ends", 0);
        if (t >= 3 && slow && faults != was + 1) CHECK("memory that ends", 0);
    }
}
static uint64_t counter(void) { uint64_t x; __asm__ volatile("isb\nmrs %0, cntvct_el0" : "=r"(x)); return x; }

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    struct sigaction act = { .sa_sigaction = on_fault, .sa_flags = SA_SIGINFO };
    sigaction(SIGSEGV, &act, NULL); sigaction(SIGBUS, &act, NULL);
    code = mmap(NULL, 1 << 16, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    FILE *file = argc > 1 ? fopen(argv[1], "rb") : NULL;
    uint8_t sizes[FUNCTIONS];
    if (code == MAP_FAILED || !file || fread(sizes, 1, FUNCTIONS, file) != FUNCTIONS || fread(code, 1, FUNCTIONS * ROOM, file) != FUNCTIONS * ROOM) return 2;
    fclose(file);
    for (int i = 0; i < 1 << 15; i++) pages[i] = (uint64_t)plain;
    new_thread();
    uint64_t peb = (uint64_t)calloc(1, 0x4000), lock = 0, q = 7, rate;
    F(teb, 0x60) = peb; F(teb, 0x48) = 4711; F(teb, 0x68) = 5;

    call(at(ACQUIRE), (uint64_t)&lock); CHECK("a free lock", !slow && lock == 1);
    call(at(ACQUIRE), (uint64_t)&lock); CHECK("a lock that is taken", arguments_stay((uint64_t)&lock) && lock == 1);
    call(at(RELEASE), (uint64_t)&lock); CHECK("giving it back", !slow && lock == 0);
    lock = 0x12;
    call(at(RELEASE), (uint64_t)&lock); CHECK("a lock that others wait for", arguments_stay((uint64_t)&lock) && lock == 0x12);
    CHECK("the thread's number", call(at(THREAD), 0) == 4711 && !slow);
    CHECK("the last error", call(at(ERROR), 0) == 5 && !slow);
    call(at(SET_ERROR), 0xFFFFFFFF00000009); CHECK("another", !slow && F(teb, 0x68) == 9);

    call(at(COUNTER), (uint64_t)&q); CHECK("a processor whose counter isn't the clock", arguments_stay((uint64_t)&q) && q == 7);
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(rate));
    while (mast_ec_ahead < 8 && rate << mast_ec_ahead <= 2000000000) mast_ec_ahead++;
    F(peb, 0xF00) = (uint64_t)(((__uint128_t)10000000 << 64) / (rate << mast_ec_ahead));
    uint64_t first = 0, last = 0, from = counter(), back = 0;
    for (int i = 0; i < 1000000; i++) {
        if (call(at(COUNTER), (uint64_t)&q) != 1 || slow) { CHECK("the counter", 0); break; }
        back += q < last; last = q;
        if (!i) first = q;
    }
    double is = (double)(last - first), want = (double)(counter() - from) / (double)rate * 1e7;
    CHECK("the counter goes on", !back);
    CHECK("as fast as the Mac's", is > want * 0.95 && is < want * 1.05);

    call(at(COUNTER), 8); CHECK("no memory for the counter", arguments_stay(8) && faults == 1);
    call(at(ACQUIRE), 8); CHECK("no memory for a lock", arguments_stay(8) && faults == 2);
    call(0x7000000000, 1); CHECK("no memory at the function", arguments_stay(1) && faults == 3);
    for (int k = 0; k < FUNCTIONS; k++) for (int i = 0; i < sizes[k]; i++) for (int bit = 0; bit < 8; bit++) {
        // Two of them are one bit apart, or have it in what they read: that is the other one, and right.
        lock = k == RELEASE; q = 7;
        uint64_t two[2] = { 1, 2 };
        code[k * ROOM + i] ^= 1 << bit;
        call3(at(k), k == COUNTER ? (uint64_t)&q : k >= COPY ? (uint64_t)two : (uint64_t)&lock, (uint64_t)(two + 1), 8);
        int other = 0;
        for (int j = 0; j < FUNCTIONS; j++) other |= j != k && !memcmp(code + k * ROOM, code + j * ROOM, sizes[j]);
        if (!other && (!slow || lock != (k == RELEASE) || q != 7 || two[0] != 1)) { printf("%s, byte %d, bit %d: ", names[k], i, bit); CHECK("a changed function", 0); }
        code[k * ROOM + i] ^= 1 << bit;
    }
    memory();
    {
        // Pages with translated code, at the beginning, in the middle and at the end, and sizes that no memory has.
        static uint8_t source[0x8000], target[0x8000]; uint64_t page = ((uint64_t)target + 0x3FFF) & ~0x3FFFull, high = page >> 32;
        memcpy(coded, plain, sizeof coded); coded[(page >> 12) + 1 & 0xFFFFF] = 0x87;
        pages[high] = (uint64_t)coded;
        static const struct { int from, n, leaves; } spans[] = { { 0, 0x1000, 0 }, { 0, 0x1001, 1 }, { 0xFFF, 1, 0 }, { 0x1000, 1, 1 }, { 0x1FFF, 1, 1 }, { 0x2000, 16, 0 }, { 0x1FF8, 16, 1 }, { 0, 0x3000, 1 }, { 0x1800, 0, 0 } };
        for (unsigned i = 0; i < sizeof spans / sizeof *spans; i++) for (int k = COPY; k <= FILL; k += FILL - COPY) {
            uint64_t at_ = page + (uint64_t)spans[i].from; memset(target, 0xA5, sizeof target);
            call3(at(k), at_, k == FILL ? 0 : (uint64_t)source, (uint64_t)spans[i].n);
            int touched = 0; for (unsigned j = 0; j < sizeof target; j++) touched |= target[j] != 0xA5;
            CHECK("pages with translated code", slow == spans[i].leaves && touched == (!slow && spans[i].n));
        }
        pages[high] = (uint64_t)plain;
        static const uint64_t sizes_[] = { (uint64_t)-1, (uint64_t)-8, (uint64_t)-4096, 1ull << 63, 1ull << 47, (1ull << 47) - 8 };
        for (unsigned i = 0; i < 6; i++) {
            memset(target, 0xA5, sizeof target); call3(at(FILL), page, 0, sizes_[i]);
            int touched = 0; for (unsigned j = 0; j < sizeof target; j++) touched |= target[j] != 0xA5;
            CHECK("a size that no memory has", three_stay((void *)page, 0, sizes_[i]) && !touched);
        }
        F(own, THREAD_DR7) = 1; call(at(THREAD), 1); CHECK("a thread with breakpoints", arguments_stay(1)); F(own, THREAD_DR7) = 0x400; call(at(THREAD), 1); CHECK("and without", !slow); F(own, THREAD_DR7) = 0;
    }
    pthread_t threads[8];
    for (int i = 0; i < 8; i++) pthread_create(&threads[i], NULL, locks, NULL);
    for (int i = 0; i < 8; i++) pthread_join(threads[i], NULL);
    CHECK("eight threads and a lock", count == 8 * 200000 && !shared[0]);

    lock = 0;
    for (int k = 0; k < COPY; k++) {
        if (k == RELEASE) continue;
        uint64_t best = ~0ull;
        for (int round = 0; round < 5; round++) {
            uint64_t start = counter();
            for (int i = 0; i < 1000000; i++) {
                thunk(at(k), k == COUNTER ? (uint64_t)&q : (uint64_t)&lock, teb, 0x22, 0x33);
                if (k == ACQUIRE) thunk(at(RELEASE), (uint64_t)&lock, teb, 0x22, 0x33);
            }
            uint64_t took = counter() - start;
            if (took < best) best = took;
        }
        printf("%s: %.1f ns\n", names[k], (double)best * 1e3 / (double)rate);
    }
    static uint8_t a[4096], b[4096];
    for (int k = COPY; k < FUNCTIONS; k += k == COPY ? FILL - COPY : 1) for (uint64_t n = 16; n <= 4096; n *= 4) {
        uint64_t start = counter();
        for (int i = 0; i < 1000000; i++) thunk(at(k), (uint64_t)a, teb, k == FILL ? 0 : (uint64_t)b, n);
        printf("%s, %llu bytes: %.1f ns\n", names[k], n, (double)(counter() - start) * 1e3 / (double)rate);
    }
    printf("%d wrong\n", failed);
    return failed != 0;
}
