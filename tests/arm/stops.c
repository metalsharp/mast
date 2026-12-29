// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mast_ec_call's own functions again, stopped at each of their instructions. A thread that is stopped keeps only what take() in
// host/ec.c saves, and one that faults begins the function again from its start. So a breakpoint of the processor's stops it at one after
// the other, and the handler puts something else in each register that take() doesn't save, or sends it to mast_ec_slow as mast_ec_signal
// does. Then all has to be as if nothing had happened: the result, the memory, and each register that x86-64 code doesn't change.
// quick.sh builds it.
#include <mach/mach.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ucontext.h>
#include <unistd.h>

#include "host/ec.h"
#include "host/state.h"

#define F(t, at) (*(uint64_t *)((t) + (at)))
#define ROOM 160
enum { ACQUIRE, RELEASE, THREAD, ERROR, SET_ERROR, COUNTER, COPY, MOVE, RTL_MOVE, RTL_COPY, FILL, COMPARE, FUNCTIONS };
extern char mast_ec_quick[], mast_ec_quicked[], mast_ec_slow[], mast_ec_call[], mast_ec_locks[], mast_ec_locked[];
extern uint64_t mast_ec_ahead;
uint8_t *mast_ec_map;
uint64_t mast_ec_thunk, mast_ec_ahead;
void mast_guest_entry(void) {}
#undef mast_ec_side
int mast_ec_side(int side) { return side; }
void mast_ec_ready(uint64_t t) { (void)t; }
uint64_t mast_ec_next(uint64_t t) { (void)t; return 1; }
void os_set_custom_x18_abi_enabled(_Bool on) { (void)on; }
static jmp_buf left;
static volatile int slow;
void mast_ec_took(uint64_t t) { (void)t; slow = 1; longjmp(left, 1); }

// All registers from `in` and all to `out`, around `blr x16` with the function in x9: x0 to x30 but x16 and x18, and v0 to v15.
typedef struct { uint64_t x[32]; __uint128_t v[16]; } Registers;
void around(Registers *in, Registers *out);
__asm__(".text\n.p2align 2\n_around:\n"
    "stp x29, x30, [sp, #-192]!\nstp x19, x20, [sp, #16]\nstp x21, x22, [sp, #32]\nstp x23, x24, [sp, #48]\nstp x25, x26, [sp, #64]\nstp x27, x28, [sp, #80]\n"
    "stp d8, d9, [sp, #96]\nstp d10, d11, [sp, #112]\nstp d12, d13, [sp, #128]\nstp d14, d15, [sp, #144]\nstr x1, [sp, #160]\n"
    "mov x16, x0\nadd x17, x16, #256\n"
    "ldp q0, q1, [x17]\nldp q2, q3, [x17, #32]\nldp q4, q5, [x17, #64]\nldp q6, q7, [x17, #96]\nldp q8, q9, [x17, #128]\nldp q10, q11, [x17, #160]\nldp q12, q13, [x17, #192]\nldp q14, q15, [x17, #224]\n"
    "ldp x0, x1, [x16]\nldp x2, x3, [x16, #16]\nldp x4, x5, [x16, #32]\nldp x6, x7, [x16, #48]\nldp x8, x9, [x16, #64]\nldp x10, x11, [x16, #80]\nldp x12, x13, [x16, #96]\nldp x14, x15, [x16, #112]\n"
    "ldp x19, x20, [x16, #152]\nldp x21, x22, [x16, #168]\nldp x23, x24, [x16, #184]\nldp x25, x26, [x16, #200]\nldp x27, x28, [x16, #216]\nldr x29, [x16, #232]\n"
    "adrp x16, _mast_ec_call@PAGE\nadd x16, x16, _mast_ec_call@PAGEOFF\nblr x16\n"
    "ldr x16, [sp, #160]\nadd x17, x16, #256\n"
    "stp x0, x1, [x16]\nstp x2, x3, [x16, #16]\nstp x4, x5, [x16, #32]\nstp x6, x7, [x16, #48]\nstp x8, x9, [x16, #64]\nstp x10, x11, [x16, #80]\nstp x12, x13, [x16, #96]\nstp x14, x15, [x16, #112]\n"
    "stp x19, x20, [x16, #152]\nstp x21, x22, [x16, #168]\nstp x23, x24, [x16, #184]\nstp x25, x26, [x16, #200]\nstp x27, x28, [x16, #216]\nstr x29, [x16, #232]\n"
    "stp q0, q1, [x17]\nstp q2, q3, [x17, #32]\nstp q4, q5, [x17, #64]\nstp q6, q7, [x17, #96]\nstp q8, q9, [x17, #128]\nstp q10, q11, [x17, #160]\nstp q12, q13, [x17, #192]\nstp q14, q15, [x17, #224]\n"
    "ldp x19, x20, [sp, #16]\nldp x21, x22, [sp, #32]\nldp x23, x24, [sp, #48]\nldp x25, x26, [sp, #64]\nldp x27, x28, [sp, #80]\n"
    "ldp d8, d9, [sp, #96]\nldp d10, d11, [sp, #112]\nldp d12, d13, [sp, #128]\nldp d14, d15, [sp, #144]\nldp x29, x30, [sp], #192\nret\n");

static uint64_t own, teb;
static uint32_t hits[4096], sent[4096];
static int away;
static void stop_at(uint64_t pc) {
    static mach_port_t self; if (!self) self = mach_thread_self();
    arm_debug_state64_t d; memset(&d, 0, sizeof d);
    d.__bvr[0] = pc; d.__bcr[0] = pc ? 0x1E5 : 0;
    if (thread_set_state(self, ARM_DEBUG_STATE64, (thread_state_t)&d, ARM_DEBUG_STATE64_COUNT)) abort();
}
// x13, x14, x23, x24 and v16 to v31 no ARM64EC code has, as Microsoft's page says; what a stop leaves in them is anybody's guess.
static void on_stop(int number, siginfo_t *info, void *context) {
    (void)number; (void)info;
    ucontext_t *u = context;
    uint64_t pc = u->uc_mcontext->__ss.__pc, i = (pc - (uint64_t)mast_ec_call) / 4;
    if (pc < (uint64_t)mast_ec_call || pc >= (uint64_t)mast_ec_quicked) abort();
    stop_at(0);
    hits[i]++;
    static const int lost[] = { 13, 14, 23, 24 };
    for (int k = 0; k < 4; k++) u->uc_mcontext->__ss.__x[lost[k]] = 0xDEAD00000000DEAD;
    for (int k = 16; k < 32; k++) u->uc_mcontext->__ns.__v[k] = ~(__uint128_t)0;
    // As mast_ec_signal sends it: from anywhere if it is stopped, but for the locks. There a load or a store may fault, bits 25 and 27.
    uint32_t w = *(uint32_t *)pc;
    if (away && pc >= (uint64_t)mast_ec_quick && (pc < (uint64_t)mast_ec_locks || pc >= (uint64_t)mast_ec_locked || (w >> 25 & 5) == 4)) { sent[i]++; u->uc_mcontext->__ss.__pc = (uint64_t)mast_ec_slow; }
}

static int failed;
static void wrong(const char *what, int k, uint64_t n) { if (failed++ < 30) printf("wrong: %s, function %d, %llu\n", what, k, n); }
int main(int argc, char **argv) {
    double seconds = argc > 2 ? atof(argv[2]) : 8;
    static _Alignas(32) uint8_t code[FUNCTIONS * ROOM];
    uint8_t sizes[FUNCTIONS];
    FILE *file = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!file || fread(sizes, 1, FUNCTIONS, file) != FUNCTIONS || fread(code, 1, sizeof code, file) != sizeof code) return 2;
    fclose(file);
    own = (uint64_t)calloc(1, 0x4000); teb = (uint64_t)calloc(1, 0x4000);
    uint64_t peb = (uint64_t)calloc(1, 0x4000), rate, end;
    static uint64_t pages[1 << 15]; static uint8_t plain[1 << 20];
    for (int i = 0; i < 1 << 15; i++) pages[i] = (uint64_t)plain;
    F(own, CPU_PAGES) = (uint64_t)pages;
    F(teb, EC_TEB_THREAD) = own; F(teb, 0x60) = peb; F(teb, 0x48) = 4711;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(rate));
    while (mast_ec_ahead < 8 && rate << mast_ec_ahead <= 2000000000) mast_ec_ahead++;
    F(peb, 0xF00) = (uint64_t)(((__uint128_t)10000000 << 64) / (rate << mast_ec_ahead));
    static char stack[65536];
    stack_t s = { .ss_sp = stack, .ss_size = sizeof stack }; sigaltstack(&s, NULL);
    struct sigaction act = { .sa_sigaction = on_stop, .sa_flags = SA_SIGINFO | SA_ONSTACK }; sigaction(SIGTRAP, &act, NULL);
    uint64_t length = (uint64_t)(mast_ec_quicked - mast_ec_call) / 4;
    static uint8_t from[1200], to[1200], want[1200];
    static uint64_t lock, q, last;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(end));
    end += (uint64_t)(seconds * (double)rate);
    uint64_t calls = 0, slows = 0;
    for (;; calls++) {
        uint64_t t; __asm__ volatile("mrs %0, cntvct_el0" : "=r"(t));
        if (t > end) break;
        static Registers in, out;
        arc4random_buf(&in, sizeof in);
        int k = (int)(in.x[17] % FUNCTIONS), good = 1;
        uint64_t r = in.x[18], n = r & 7 ? (r >> 8) % 70 : (r >> 8) % 1000, a = (r >> 20) % 33, b = (r >> 28) % 33, result = 0;
        away = (int)(r >> 40 & 1);
        in.x[9] = (uint64_t)code + (uint64_t)k * ROOM; in.x[28] = teb;
        static uint64_t error; error = (uint32_t)(r >> 32); F(teb, 0x68) = error; lock = k == RELEASE; q = 7;
        if (k <= RELEASE) in.x[0] = (uint64_t)&lock;
        if (k == COUNTER) in.x[0] = (uint64_t)&q;
        if (k >= COPY) {
            in.x[0] = (uint64_t)(to + 8 + a); in.x[2] = n; if (k != FILL) in.x[1] = (uint64_t)(from + 8 + b);
            for (int i = 0; i < 1200; i += 8) memcpy(from + i, &in.x[(i / 8) % 13 + 19], 8);
            memcpy(to, in.v, 256); memcpy(to + 256, to, 256); memcpy(to + 512, to, 512); memcpy(to + 1024, to, 176);
            if (k == COMPARE) { memcpy(to + 8 + a, from + 8 + b, n); if (n && r >> 41 & 1) to[8 + a + (r >> 44) % n] ^= 1 << (r >> 60 & 7); int d = memcmp(to + 8 + a, from + 8 + b, n); result = d < 0 ? 0xFFFFFFFF : d > 0; }
            memcpy(want, to, 1200);
            if (k == FILL) memset(want + 8 + a, (uint8_t)in.x[1], n); else if (k != COMPARE) memcpy(want + 8 + a, from + 8 + b, n);
            if (k != COMPARE) result = in.x[0];
        }
        slow = 0;
        stop_at((uint64_t)mast_ec_call + 4 * (calls % length));
        F(own, E_HOST) = ((uint64_t)__builtin_frame_address(0) - 8192) & ~15ull;
        if (!setjmp(left)) around(&in, &out);
        stop_at(0);
        if (slow) {
            // The function begins again with what is in the thread's records, so that has to be what it was called with.
            slows++;
            if (!away) wrong("left without a reason", k, n);
            if (F(own, RCX) != in.x[0] || F(own, RDX) != in.x[1] || F(own, 0x40) != in.x[2] || F(own, 0x48) != in.x[3] || F(own, RIP) != in.x[9] || F(own, R10) != in.x[4] || F(own, 0x58) != in.x[5]) wrong("the arguments", k, n);
            if (F(own, 0x60) != in.x[19] || F(own, 0x68) != in.x[20] || F(own, 0x70) != in.x[21] || F(own, 0x78) != in.x[22] || F(own, 0x30) != in.x[25] || F(own, 0x38) != in.x[26] || F(own, 0x18) != in.x[27]) wrong("the kept registers", k, n);
            for (int i = 6; i < 16; i++) if (memcmp((void *)(own + XMM0 + 16 * i), &in.v[i], 16)) wrong("the kept vectors", k, (uint64_t)i);
            if (k < COPY) for (int i = 0; i < 6; i++) if (memcmp((void *)(own + XMM0 + 16 * i), &in.v[i], 16)) wrong("the vectors", k, (uint64_t)i);
            // And from the start it comes to the same.
            if (k >= COPY && k < FILL) memcpy(to + 8 + a, from + 8 + b, n);
            if (k == FILL) memset(to + 8 + a, (uint8_t)F(own, RDX), n);
            if (k >= COPY && memcmp(to, want, 1200)) wrong("the memory after it began again", k, n);
            if ((k == ACQUIRE && lock != 0) || (k == RELEASE && lock != 1)) wrong("a lock", k, lock);
            continue;
        }
        if (k == THREAD) good = out.x[8] == 4711;
        if (k == ERROR) good = out.x[8] == (uint32_t)error;
        if (k == SET_ERROR) good = (uint32_t)F(teb, 0x68) == (uint32_t)in.x[0];
        if (k == ACQUIRE) good = lock == 1;
        if (k == RELEASE) good = lock == 0;
        if (k == COUNTER) { good = out.x[8] == 1 && q >= last; last = q; }
        if (k >= COPY) good = out.x[8] == result && !memcmp(to, want, 1200);
        if (!good) wrong("the result", k, n);
        // What x86-64 code keeps: rbx, rbp, rsi, rdi, r12 to r15, and xmm6 to xmm15. The arguments stay as well.
        for (int i = 19; i < 30; i++) if (i != 23 && i != 24 && out.x[i] != in.x[i]) wrong("a register", k, (uint64_t)i);
        for (int i = 0; i < 8; i++) if (out.x[i] != in.x[i]) wrong("an argument", k, (uint64_t)i);
        for (int i = k >= COPY ? 6 : 0; i < 16; i++) if (out.v[i] != in.v[i]) wrong("a vector", k, (uint64_t)i);
    }
    uint64_t seen = 0, stops = 0, ends = 0, memory = 0, from_memory = 0;
    for (uint64_t i = 0; i < length; i++) {
        uint32_t w = ((uint32_t *)mast_ec_call)[i];
        seen += hits[i] != 0; stops += hits[i]; ends += sent[i];
        char *at = (char *)&((uint32_t *)mast_ec_call)[i];
        if (at >= mast_ec_quick && (at < mast_ec_locks || at >= mast_ec_locked || (w >> 25 & 5) == 4)) { memory++; from_memory += sent[i] != 0; if (!sent[i] && argc > 3) printf("never sent away at +%llx: %08x\n", i * 4, w); }
        if (!hits[i] && argc > 3) printf("never stopped at +%llx: %08x\n", i * 4, w);
    }
    printf("%llu calls, %llu left; stopped %llu times at %llu of %llu instructions, %llu of them for good at %llu of %llu where that may be\n", calls, slows, stops, seen, length, ends, from_memory, memory);
    printf("%d wrong\n", failed);
    return failed != 0;
}
