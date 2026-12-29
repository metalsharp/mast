// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/ec.c: how a program goes from x86-64 code to ARM64EC code and back, what stops the latter, and its pages, see ec.s.
//
// The host runs x86-64 programs without the right to run memory that nobody signed, and only memory that was mapped for a translator
// can be run. So a page of ARM64EC code becomes one of those once its bytes are what they will be, and an ordinary one again before it is
// changed.

#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <pthread/introspection.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>

#include "host/arm.h"
#include "host/ec.h"
#include "host/state.h"

#define F(t, at) (*(uint64_t *)((t) + (at)))
#define ALTERNATE 0x10000
// `blr x16`, by which a thunk calls x86-64 code. In front of a function is where its thunk is, whose lowest bit says so.
#define CALLED_FROM_THUNK 0xD63F0200

extern void mast_show_time(uint64_t page);   // host/tape.c
extern uint64_t mast_span_quick(uint64_t thread, uint64_t at, uint64_t size, uint64_t need);
extern int mast_arm_replace(uint64_t at, uint64_t size);
extern uint32_t *mast_arm_unfit(uint32_t *w, uint32_t *p, uint32_t *end, uint32_t *instead);
extern char mast_ec_enters[], mast_ec_filled[], mast_ec_entered[], mast_ec_helpers[], mast_ec_looks[], mast_ec_looked[], mast_ec_plain[],
    mast_ec_again[], mast_ec_left[], mast_ec_end[], mast_ec_quick[], mast_ec_quicked[], mast_ec_slow[],
    mast_ec_locks[], mast_ec_locked[];
extern char mast_ec_thunk_begins[], mast_ec_thunk_returns[], mast_ec_thunk_ends[];
extern char mast_ec_check[], mast_ec_return[], mast_ec_information[];

// A bit for each page of 4 KB that has ARM64EC code, 1 for those of the lowest addresses.
uint8_t *mast_ec_map;
// Where the program's memory has the thunk for functions that have none.
uint64_t mast_ec_thunk;
static pthread_key_t key;
// By how many bits `rdtsc` is ahead of the Mac's counter, see `integer::stamp_shift` in cpu/src.
uint64_t mast_ec_ahead;

static int is_ec(uint64_t at) { return at >> 47 == 0 && mast_ec_map[at >> 15] >> (at >> 12 & 7) & 1; }

// The Mac's code calls the program's functions by their own addresses. Those of x86-64 are no code to the processor, so each such call is
// a fault, and Mast makes a call of the program's of it, with the function's types and with objects that the program knows, see on_fault in
// bridge.c. ARM64EC code would just run. But the Mac says for each thread whether it runs memory of a translator's or writes to it, and all
// ARM64EC code is in such: while a thread runs the Mac's code it is the latter, and these calls are faults too.
int mast_ec_here;
static __thread int side_now;
static pthread_introspection_hook_t hook_before;
int mast_ec_side(int side) {
    int was = side_now;
    side_now = side;
    pthread_jit_write_protect_np(side != EC_OUTSIDE);
    return was;
}
int mast_ec_at(uint64_t at) { return mast_ec_here && is_ec(at); }
int mast_ec_bound(void) { return side_now == EC_OUTSIDE; }
// Threads that the Mac's code makes run nothing else. Those of the program come from host/threads.s, which says so.
static void thread_event(unsigned event, pthread_t thread, void *at, size_t size) {
    if (event == PTHREAD_INTROSPECTION_THREAD_START) mast_ec_side(EC_OUTSIDE);
    if (hook_before) hook_before(event, thread, at, size);
}
void mast_ec_begin(void) { mast_ec_back(EC_INSIDE); }

static void done_with(void *stack) {
    stack_t off = { .ss_flags = SS_DISABLE };
    sigaltstack(&off, NULL);
    void *page = ((void **)stack)[1];
    if (page) munmap(page, 4096);
    munmap(stack, ALTERNATE + 4096);
}
static uint64_t mine(void) { uint64_t *p = pthread_getspecific(key); return p ? *p : 0; }

// Once in each thread, as in arm.c: a stack for signals, since the program's may be at its end.
void mast_ec_ready(uint64_t t) {
    uint64_t *p = mmap(NULL, ALTERNATE + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED) abort();
    *p = t;
    pthread_setspecific(key, p);
    stack_t s = { .ss_sp = (char *)p + 4096, .ss_size = ALTERNATE };
    sigaltstack(&s, NULL);
    F(F(t, 0x308), EC_TEB_THREAD) = t;
    F(t, E_READY) = 1;
}

// How real numbers are rounded and what they ran into, which x86-64 has in MXCSR and ARM64 in two registers: the ways to round up and
// down have each other's numbers, and the denormal operand, between the first two marks there, is the last here. What stops the
// program at a mark stays off, as Windows has it.
static uint64_t control_of(uint64_t mxcsr) { return (mxcsr >> 13 & 1) << 23 | (mxcsr >> 14 & 1) << 22 | (mxcsr >> 15 & 1) << 24; }
static uint64_t marks_of(uint64_t mxcsr) { return (mxcsr & 1) | (mxcsr >> 1 & 1) << 7 | (mxcsr >> 2 & 15) << 1; }
void mast_ec_took(uint64_t t) {
    // It was sent out again before it ran an instruction apart.
    if (F(t, E_BACK)) { F(t, RIP) = F(t, E_ONE) = F(t, E_BACK) - 4; F(t, E_BACK) = 0; }
    uint64_t mxcsr = F(t, CPU_MXCSR), control = F(t, E_FPCR), marks = F(t, E_FPSR);
    if ((control & 0x1C00000) != control_of(mxcsr)) mxcsr = (mxcsr & ~0xE000ull) | (control >> 23 & 1) << 13 | (control >> 22 & 1) << 14 | (control >> 24 & 1) << 15;
    F(t, CPU_MXCSR) = (mxcsr & ~63ull) | (marks & 1) | (marks >> 7 & 1) << 1 | (marks >> 1 & 15) << 2;
}

static uint64_t refused(uint64_t t, uint64_t at, uint64_t kind) {
    F(t, CPU_FAULT_AT) = at;
    F(t, CPU_FAULT_KIND) = kind;
    return STOP_ACCESS;
}

// A call of one of Mast's functions needs no translation: this does what the stub's few instructions do, up to its system call.
// 0 if RIP is at none.
static int called(uint64_t t) {
    uint64_t rip = F(t, RIP), r10 = F(t, R10);
    if ((rip & 0xFFF) > 0xFE0 || !mast_span_quick(t, rip, 32, 1)) return 0;
    const uint8_t *p = (const uint8_t *)rip;
    if (!memcmp(p, "\x4C\x8B\xD1", 3)) { r10 = F(t, RCX); p += 3; }
    else if (!memcmp(p, "\x49\x89\xC2", 3)) { r10 = F(t, RAX); p += 3; }
    if (!memcmp(p, "\x66\x0F\x1F\x44\x00\x00", 6)) p += 6;
    if (*p != 0xB8) return 0;
    uint32_t number;
    memcpy(&number, p + 1, 4);
    p += 5;
    if (p[0] != 0x0F || p[1] != 0x05) return 0;
    F(t, RAX) = number;
    F(t, R10) = r10;
    F(t, RIP) = F(t, RCX) = (uint64_t)p + 2;
    F(t, 0x58) = F(t, CPU_FLAGS);
    return 1;
}
// And back: RIP is at the stub's `ret`, and that leads to ARM64EC code.
static void returned(uint64_t t) {
    uint64_t rip = F(t, RIP), rsp = F(t, RSP);
    if (!mast_span_quick(t, rip, 1, 1) || *(uint8_t *)rip != 0xC3 || (rsp & 0xFFF) > 0xFF8 || !mast_span_quick(t, rsp, 8, 1)) return;
    uint64_t to = *(uint64_t *)rsp;
    if (!is_ec(to)) return;
    F(t, RIP) = to;
    F(t, RSP) = rsp + 8;
}

// x86-64 code came to ARM64EC code. If it returned to a thunk, all is as that expects it. Else it called a function, and the thunk
// that belongs to it sees to the arguments and the registers: it gets the return address in x30, the stack pointer as it is
// without that in x4 and rounded down in sp, and the function in x9. 0, or what stops the thread.
static uint64_t enter(uint64_t t) {
    uint64_t rip = F(t, RIP), rsp = F(t, RSP);
    if (F(t, THREAD_ARM_HOW) == EC_PART) {
        // The runtime made its frame. It returns as ARM64 code does, see `meaning`.
        F(t, X87_AT(0)) = *(uint64_t *)rsp;
        F(t, RSP) = rsp + 8;
        F(t, THREAD_ARM_HOW) = EC_READY;
        return 0;
    }
    if (rip & 3 || !mast_span_quick(t, rip - 4, 4, 1)) return STOP_ILLEGAL;
    uint32_t before = ((uint32_t *)rip)[-1];
    if (before != CALLED_FROM_THUNK) {
        uint64_t thunk = rip + (int64_t)(int32_t)(before & ~3u);
        if (thunk == rip || !is_ec(thunk)) return STOP_ILLEGAL;
        if ((rsp & 0xFFF) > 0xFF8 || !mast_span_quick(t, rsp, 8, 1)) return refused(t, rsp, 0);
        F(t, X87_AT(0)) = *(uint64_t *)rsp;
        F(t, X87_AT(3)) = rip;
        F(t, R10) = rsp + 8;
        F(t, RSP) = (rsp + 8) & ~15ull;
        F(t, RIP) = thunk;
    }
    F(t, THREAD_ARM_HOW) = EC_READY;
    return 0;
}

// The instruction at RIP runs in a page of the thread's own, with a stop behind it, see E_ONE.
static void one_apart(uint64_t t) {
    uint32_t **p = pthread_getspecific(key), *page = p[1];
    uint64_t rip = F(t, RIP);
    if (!mast_span_quick(t, rip, 4, 1)) return;
    if (!page) {
        page = mmap(NULL, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
        if (page == MAP_FAILED) return;
        p[1] = page;
    }
    uint32_t one = *(uint32_t *)rip;
    pthread_jit_write_protect_np(0);
    page[0] = one;
    page[1] = 0xD43E0000;
    pthread_jit_write_protect_np(1);
    sys_icache_invalidate(page, 8);
    F(t, E_BACK) = rip + 4;
    F(t, RIP) = (uint64_t)page;
}
// The thread stopped there. 1 if that is because the instruction is done.
static int back_from_apart(uint64_t t) {
    uint64_t back = F(t, E_BACK), page = ((uint64_t *)pthread_getspecific(key))[1];
    if (!back) return 0;
    F(t, E_BACK) = 0;
    int over = F(t, RIP) == page + 4;
    F(t, RIP) = over ? back : back - 4;
    return over;
}

// Runs translated code until the program stops, and gives what stopped it, or 0 when ARM64EC code is to go on at RIP.
uint64_t mast_ec_next(uint64_t t) {
    for (;;) {
        if (F(t, THREAD_ARM_HOW) == EC_CALLS) {
            uint64_t rsp = F(t, RSP) - 8;
            if (!mast_span_quick(t, rsp, 8, 2)) return refused(t, rsp, 1);
            *(uint64_t *)rsp = F(t, E_RETURN);
            F(t, RSP) = rsp;
            F(t, THREAD_ARM_HOW) = EC_BOUNDARY;
            if (called(t)) return STOP_SYSCALL;
        }
        uint64_t rip = F(t, RIP);
        // A helper that was stopped goes on where it was.
        int helper = F(t, THREAD_ARM_HOW) == EC_WHOLE && rip >= (uint64_t)mast_ec_helpers && rip < (uint64_t)mast_ec_again;
        if (!is_ec(rip) && !helper) {
            F(t, THREAD_ARM_HOW) = EC_BOUNDARY;
            returned(t);
            if (is_ec(F(t, RIP))) continue;
            if (called(t)) return STOP_SYSCALL;
            uint64_t stop = x86_run((uint64_t *)t, F(t, THREAD_GATE));
            if (stop != STOP_ACCESS || F(t, CPU_FAULT_KIND) != 8 || F(t, CPU_FAULT_AT) != F(t, RIP) || !is_ec(F(t, RIP))) return stop;
            continue;
        }
        if (F(t, THREAD_ARM_HOW) == EC_BOUNDARY || F(t, THREAD_ARM_HOW) == EC_PART) {
            uint64_t stop = enter(t);
            if (stop) return stop;
        }
        if (F(t, THREAD_SAFEPOINT)) return STOP_SAFEPOINT;
        F(t, E_FPCR) = control_of(F(t, CPU_MXCSR));
        F(t, E_FPSR) = marks_of(F(t, CPU_MXCSR));
        if (F(t, E_ONE)) { if (F(t, E_ONE) == rip) one_apart(t); F(t, E_ONE) = 0; }
        return 0;
    }
}

// The registers of ARM64 in the order of `mm0` to `mm7`, see ec.s.
static const uint8_t apart[8] = { 30, 6, 7, 9, 10, 11, 12, 15 };
// And where the others are.
static const uint16_t place[31] = { RCX, RDX, 0x40, 0x48, R10, 0x58, 0, 0, RAX, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x60, 0x68, 0x70, 0x78, 0, 0, 0x30, 0x38, 0x18, 0, 0, 0 };
// x0 is at 8 and x8 at 0, and so 0 is no place for any other.
static int has_place(int i) { return i == 8 || place[i]; }

static void fill(uint64_t t, ucontext_t *u) {
    for (int i = 0; i < 29; i++) if (has_place(i)) u->uc_mcontext->__ss.__x[i] = F(t, place[i]);
    uint64_t high[2] = { 0, 0 };
    for (int i = 0; i < 8; i++) {
        if (i) u->uc_mcontext->__ss.__x[apart[i]] = F(t, X87_AT(i));
        high[i / 4] |= (F(t, X87_AT(i) + 8) & 0xFFFF) << 16 * (i & 3);
    }
    u->uc_mcontext->__ss.__x[16] = high[0];
    u->uc_mcontext->__ss.__x[17] = high[1];
    u->uc_mcontext->__ss.__fp = F(t, 0x28);
    u->uc_mcontext->__ss.__lr = F(t, X87_AT(0));
    u->uc_mcontext->__ss.__sp = F(t, RSP);
    u->uc_mcontext->__ss.__pc = F(t, RIP);
    uint64_t f = F(t, CPU_FLAGS);
    u->uc_mcontext->__ss.__cpsr = (u->uc_mcontext->__ss.__cpsr & 0x0FFFFFFF) | (uint32_t)((f >> 7 & 1) << 31 | (f >> 6 & 1) << 30 | (f & 1) << 29 | (f >> 11 & 1) << 28);
    for (int i = 0; i < 16; i++) u->uc_mcontext->__ns.__v[i] = ((__uint128_t *)&F(t, XMM0))[i];
    u->uc_mcontext->__ns.__fpcr = (uint32_t)F(t, E_FPCR);
    u->uc_mcontext->__ns.__fpsr = (uint32_t)F(t, E_FPSR);
}
static void take(uint64_t t, ucontext_t *u) {
    for (int i = 0; i < 29; i++) if (has_place(i)) F(t, place[i]) = u->uc_mcontext->__ss.__x[i];
    // The first of them is mm0 wherever x87's stack was.
    F(t, 0x208) &= ~0x3800ull;
    for (int i = 0; i < 8; i++) {
        F(t, X87_AT(i)) = i ? u->uc_mcontext->__ss.__x[apart[i]] : u->uc_mcontext->__ss.__lr;
        F(t, X87_AT(i) + 8) = u->uc_mcontext->__ss.__x[16 + i / 4] >> 16 * (i & 3) & 0xFFFF;
    }
    F(t, 0x28) = u->uc_mcontext->__ss.__fp;
    F(t, RSP) = u->uc_mcontext->__ss.__sp;
    F(t, RIP) = u->uc_mcontext->__ss.__pc;
    uint64_t f = u->uc_mcontext->__ss.__cpsr;
    F(t, CPU_FLAGS) = (F(t, CPU_FLAGS) & ~0x8C1ull) | (f >> 31 & 1) << 7 | (f >> 30 & 1) << 6 | (f >> 29 & 1) | (f >> 28 & 1) << 11;
    for (int i = 0; i < 16; i++) ((__uint128_t *)&F(t, XMM0))[i] = u->uc_mcontext->__ns.__v[i];
    F(t, E_FPCR) = u->uc_mcontext->__ns.__fpcr;
    F(t, E_FPSR) = u->uc_mcontext->__ns.__fpsr;
    F(t, THREAD_ARM_HOW) = EC_WHOLE;
}

// What the program is told of an instruction that the processor refused. With 0 it goes on.
static uint64_t meaning(uint64_t t, ucontext_t *u, int number) {
    uint32_t esr = u->uc_mcontext->__es.__esr;
    F(t, E_WHAT) = esr;
    switch (esr >> 26) {
    case 0x20:
        if (is_ec(F(t, RIP))) return refused(t, F(t, RIP), 8);
        // It went to x86-64 code without a thunk, as a part that Mast called does when it returns. What it gives is in x0.
        F(t, RAX) = F(t, RCX);
        F(t, THREAD_ARM_HOW) = EC_BOUNDARY;
        return 0;
    case 0x24: return refused(t, u->uc_mcontext->__es.__far, esr >> 6 & 1);
    case 0x22: case 0x26: return STOP_MISALIGNED;
    case 0x2C: return STOP_FLOAT;
    case 0x32: return STOP_SINGLE_STEP;
    case 0x3C: return STOP_ARM_BREAK;
    }
    if (number == SIGSEGV || number == SIGBUS) return refused(t, u->uc_mcontext->__es.__far, 0);
    return STOP_ILLEGAL;
}

int mast_ec_signal(int number, siginfo_t *info, void *context) {
    if (!key) return 0;
    ucontext_t *u = context;
    uint64_t t = mine(), pc = u->uc_mcontext->__ss.__pc;
    if (!t || !F(t, E_RUNS)) return number == SIGEMT;
    if (pc >= (uint64_t)mast_ec_enters && pc < (uint64_t)mast_ec_entered) {
        if (number == SIGEMT) u->uc_mcontext->__ss.__pc = (uint64_t)mast_ec_again;
        else if (number == SIGILL && pc == (uint64_t)mast_ec_filled) fill(t, u);
        else return 0;
        return 1;
    }
    // A fault that came together with SIGEMT, which sent the thread out first: the instruction runs again.
    if (pc == (uint64_t)mast_ec_left) return 1;
    // On the way out it stops anyhow.
    if (pc >= (uint64_t)mast_ec_again && pc < (uint64_t)mast_ec_end) return number == SIGEMT;
    // No memory where a function was to be: that is for whoever calls it.
    if (number != SIGEMT && pc >= (uint64_t)mast_ec_looks && pc < (uint64_t)mast_ec_looked) { u->uc_mcontext->__ss.__pc = (uint64_t)mast_ec_plain; return 1; }
    // Nor what one of Windows' smallest functions needs, or its code: the function itself finds that out, and the program is told of that.
    // One that is stopped there begins again in the function as well: whoever looks at the thread then finds it at a call as it knows them,
    // with where it returns on the stack. Only a lock may be taken by now.
    if (pc >= (uint64_t)mast_ec_quick && pc < (uint64_t)mast_ec_quicked && (number != SIGEMT || pc < (uint64_t)mast_ec_locks || pc >= (uint64_t)mast_ec_locked)) { u->uc_mcontext->__ss.__pc = (uint64_t)mast_ec_slow; return 1; }
    take(t, u);
    int over = back_from_apart(t);
    u->uc_mcontext->__ss.__x[0] = number == SIGEMT ? STOP_SAFEPOINT : over ? 0 : meaning(t, u, number);
    u->uc_mcontext->__ss.__x[19] = t;
    u->uc_mcontext->__ss.__sp = F(t, E_HOST);
    u->uc_mcontext->__ss.__pc = (uint64_t)mast_ec_left;
    u->uc_mcontext->__ns.__fpcr = 0;
    return 1;
}

static struct sigaction before[NSIG];
static void on_signal(int number, siginfo_t *info, void *context) {
    if (x86_fault(context) || mast_ec_signal(number, info, context)) return;
    struct sigaction *b = &before[number];
    if (b->sa_flags & SA_SIGINFO && b->sa_sigaction) b->sa_sigaction(number, info, context);
    else signal(number, SIG_DFL);
}

// Before the process has any ARM64EC code, and after the runtime filled KUSER_SHARED_DATA: the map of its pages, and room behind it for three more of the runtime's. 0 if there is no memory.
uint64_t mast_ec_start(uint64_t maps) {
    void *map = mmap(NULL, maps << 32, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (map == MAP_FAILED) return 0;
    mast_ec_map = map;
    uint64_t rate;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(rate));
    while (mast_ec_ahead < 8 && rate << mast_ec_ahead <= 2000000000) mast_ec_ahead++;
    pthread_key_create(&key, done_with);
    struct sigaction act = { .sa_sigaction = on_signal, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART };
    sigfillset(&act.sa_mask);
    int wanted[] = { SIGILL, SIGTRAP, SIGFPE, SIGSEGV, SIGBUS, SIGEMT };
    for (unsigned i = 0; i < sizeof wanted / sizeof *wanted; i++) sigaction(wanted[i], &act, &before[wanted[i]]);
    mast_show_time(0x7FFE0000);
    // In this order: a thread of the program's that starts now looks at the first after the second had its say.
    __atomic_store_n(&mast_ec_here, 1, __ATOMIC_SEQ_CST);
    hook_before = pthread_introspection_hook_install(thread_event);
    return (uint64_t)map;
}
// The helper for one of the pointers in the metadata, in their order there: call, return, check of a call, check of a pointer, reading
// and writing what only x86-64 has, and a jump.
uint64_t mast_ec_helper(uint64_t which) {
    char *const helpers[] = { mast_ec_call, mast_ec_return, mast_ec_check, mast_ec_check, mast_ec_information, mast_ec_information, mast_ec_call };
    return which < sizeof helpers / sizeof *helpers ? (uint64_t)helpers[which] : 0;
}

// Puts that thunk into the program's memory, and gives where a call returns to in it.
uint64_t mast_ec_put_thunk(uint64_t at) {
    size_t size = (size_t)(mast_ec_thunk_ends - mast_ec_thunk_begins);
    memcpy((void *)at, mast_ec_thunk_begins, size);
    *(uint64_t *)(at + size - 8) = (uint64_t)mast_ec_call;
    mast_ec_thunk = at;
    return at + (uint64_t)(mast_ec_thunk_returns - mast_ec_thunk_begins);
}

// Makes whole pages ones that the processor runs, with the bytes that they have, once they were looked through.
uint64_t mast_ec_code(uint64_t at, uint64_t size) {
    uint32_t *copy = malloc(size), instead;
    if (!copy) return 0;
    memcpy(copy, (void *)at, size);
    uint32_t *end = (uint32_t *)((char *)copy + size);
    for (uint32_t *p = copy; (p = mast_arm_unfit(copy, p, end, &instead)); p++) *p = instead;
    // Such memory doesn't go over other memory, and the Mac takes the place that it is asked for if that is free.
    munmap((void *)at, size);
    void *got = mmap((void *)at, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
    int good = got == (void *)at;
    if (!good) {
        if (got != MAP_FAILED) munmap(got, size);
        if (mmap((void *)at, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != (void *)at) abort();
        memcpy((void *)at, copy, size);
    } else {
        pthread_jit_write_protect_np(0);
        memcpy((void *)at, copy, size);
        pthread_jit_write_protect_np(1);
        sys_icache_invalidate((void *)at, size);
    }
    free(copy);
    return (uint64_t)good;
}
// And back: memory that can be written and not run. Another thread may be in the middle of it, and stops at its next instruction there.
uint64_t mast_ec_data(uint64_t at, uint64_t size) { return (uint64_t)mast_arm_replace(at, size); }
