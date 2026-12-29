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
#define ROOM 64
enum { ACQUIRE, RELEASE, THREAD, ERROR, SET_ERROR, COUNTER, FUNCTIONS };
static const char *const names[] = { "RtlAcquireSRWLockExclusive, RtlReleaseSRWLockExclusive", "", "GetCurrentThreadId", "GetLastError", "SetLastError", "QueryPerformanceCounter" };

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
uint64_t thunk(uint64_t function, uint64_t a, uint64_t teb);
__asm__(".text\n.p2align 2\n_thunk:\n"
    "stp x29, x30, [sp, #-112]!\nmov x29, sp\nstp x19, x20, [sp, #16]\nstp x21, x22, [sp, #32]\nstp x25, x26, [sp, #48]\nstp x27, x28, [sp, #64]\n"
    "mov x28, x2\nmov x9, x0\nmov x0, x1\nmov x1, #0x22\nmov x2, #0x33\nmov x3, #0x44\nmov x8, #0x55\n"
    "adrp x16, _mast_ec_call@PAGE\nadd x16, x16, _mast_ec_call@PAGEOFF\nblr x16\nmov x0, x8\n"
    "ldp x27, x28, [sp, #64]\nldp x25, x26, [sp, #48]\nldp x21, x22, [sp, #32]\nldp x19, x20, [sp, #16]\nldp x29, x30, [sp], #112\nret\n");

static __thread uint64_t own, teb;
static void new_thread(void) {
    own = (uint64_t)calloc(1, 0x4000); teb = (uint64_t)calloc(1, 0x4000);
    F(teb, EC_TEB_THREAD) = own;
}
static __attribute__((noinline)) uint64_t call(uint64_t function, uint64_t a) {
    slow = 0;
    if (setjmp(left)) return 0;
    F(own, E_HOST) = ((uint64_t)__builtin_frame_address(0) - 4096) & ~15ull;
    return thunk(function, a, teb);
}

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
        code[k * ROOM + i] ^= 1 << bit;
        call(at(k), k == COUNTER ? (uint64_t)&q : (uint64_t)&lock);
        int other = 0;
        for (int j = 0; j < FUNCTIONS; j++) other |= j != k && !memcmp(code + k * ROOM, code + j * ROOM, sizes[j]);
        if (!other && (!slow || lock != (k == RELEASE) || q != 7)) { printf("%s, byte %d, bit %d: ", names[k], i, bit); CHECK("a changed function", 0); }
        code[k * ROOM + i] ^= 1 << bit;
    }
    pthread_t threads[8];
    for (int i = 0; i < 8; i++) pthread_create(&threads[i], NULL, locks, NULL);
    for (int i = 0; i < 8; i++) pthread_join(threads[i], NULL);
    CHECK("eight threads and a lock", count == 8 * 200000 && !shared[0]);

    lock = 0;
    for (int k = 0; k < FUNCTIONS; k++) {
        if (k == RELEASE) continue;
        uint64_t best = ~0ull;
        for (int round = 0; round < 5; round++) {
            uint64_t start = counter();
            for (int i = 0; i < 1000000; i++) {
                thunk(at(k), k == COUNTER ? (uint64_t)&q : (uint64_t)&lock, teb);
                if (k == ACQUIRE) thunk(at(RELEASE), (uint64_t)&lock, teb);
            }
            uint64_t took = counter() - start;
            if (took < best) best = took;
        }
        printf("%s: %.1f ns\n", names[k], (double)best * 1e3 / (double)rate);
    }
    printf("%d wrong\n", failed);
    return failed != 0;
}
