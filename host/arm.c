// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/arm.c: what stops the code of an ARM64 program, see arm.s, and its pages of code.
//
// The program's code runs as it is, at its own addresses. So the Mac's signals say what an instruction ran into, and one
// more, SIGEMT, has a thread stop that another wants to stand still.
//
// Memory has the protection that the program gave it, but nothing can be run before it was looked through: the first
// jump to a page is a fault, and mast_arm_code makes it one of code. An `svc` there would be a system call of the Mac's, and
// becomes an `hvc`, which no program may use and the handler takes for a system service of Windows'. The counter of cycles,
// PMCCNTR_EL0, which Windows lets a program read, stands still on a Mac: reading it becomes reading the counter of time.

#include <libkern/OSCacheControl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <time.h>
#include <unistd.h>

#include "host/arm.h"
#include "host/state.h"

extern const uint64_t mast_arm_shapes[];
extern char mast_arm_enters[], mast_arm_filled[], mast_arm_entered[], mast_arm_again[], mast_arm_left[], mast_arm_entry[], mast_arm_end[];
extern uint64_t mast_span_quick(uint64_t thread, uint64_t at, uint64_t size, uint64_t need);

#define F(t, at) (*(uint64_t *)((t) + (at)))
#define ALTERNATE 0x10000

static pthread_key_t key;

static void done_with(void *stack) {
    stack_t off = { .ss_flags = SS_DISABLE };
    sigaltstack(&off, NULL);
    munmap(stack, ALTERNATE + 4096);
}
// The thread's records, which stand before its stack for signals. No function of the Mac's may be called from the handler
// but this one, which reads one word.
static uint64_t mine(void) { uint64_t *p = pthread_getspecific(key); return p ? *p : 0; }

// Once in each thread that runs the guest: a stack for signals, since the guest's may be at its end.
void mast_arm_ready(uint64_t t) {
    uint64_t *p = mmap(NULL, ALTERNATE + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED) abort();
    *p = t;
    pthread_setspecific(key, p);
    stack_t s = { .ss_sp = (char *)p + 4096, .ss_size = ALTERNATE };
    sigaltstack(&s, NULL);
    F(t, A_READY) = 1;
}

// Whether the frame of a call lies in memory that the guest may write. If not, the call is made again once it does, or the
// program hears of it.
static int there(uint64_t t, uint64_t at, uint64_t size) {
    for (uint64_t page = at, end = at + size; page < end;) {
        uint64_t next = (page | 0xFFF) + 1;
        if (next > end) next = end;
        if (!mast_span_quick(t, page, next - page, 2)) {
            F(t, CPU_FAULT_AT) = page;
            F(t, CPU_FAULT_KIND) = 1;
            F(t, RSP) = F(t, A_SP) - FRAME_BELOW;
            F(t, THREAD_ARM_HOW) = ARM_WHOLE;
            return 0;
        }
        page = next;
    }
    return 1;
}

static uint64_t arrange(uint64_t t, uint64_t shape);

// The call of a stub on a stack that isn't the thread's own, or that has to grow: what is left to do for it.
uint64_t mast_arm_other_stack(uint64_t t, uint64_t rsp) {
    if (!there(t, rsp, FRAME_BELOW)) return STOP_ACCESS;
    uint64_t *f = (uint64_t *)rsp, *x = &F(t, A_X);
    f[0] = x[30];
    f[1] = F(t, A_SP);
    memcpy(f + 5, x + 4, 32);
    F(t, RSP) = rsp;
    F(t, THREAD_ARM_HOW) = ARM_CALLED;
    uint32_t number = (uint32_t)F(t, RAX);
    uint64_t shape = number >> 31 ? mast_arm_shapes[number & 0x7FFFFFFF] : 0;
    return shape ? arrange(t, shape) : STOP_SYSCALL;
}
uint64_t mast_arm_arrange(uint64_t t, uint64_t shape) { return arrange(t, shape); }

// Arguments of which some are real numbers go to the places that they have in x64's convention: one count for all.
static uint64_t arrange(uint64_t t, uint64_t shape) {
    uint64_t count = shape >> 56, values[32], *x = &F(t, A_X), sp = F(t, A_SP), general = 0, real = 0;
    const uint64_t *stack = (const uint64_t *)sp;
    for (uint64_t i = 0; i < count && i < 32; i++)
        if (shape >> i & 1) values[i] = real < 8 ? F(t, A_V + 16 * real++) : *stack++;
        else values[i] = general < 8 ? x[general++] : *stack++;
    static const uint16_t to[4] = { R10, RDX, 0x40, 0x48 };
    for (uint64_t i = 0; i < 4 && i < count; i++) { F(t, to[i]) = values[i]; F(t, XMM0 + 16 * i) = values[i]; }
    if (count <= 4) return STOP_SYSCALL;
    // The caller has no room for arguments that went in registers there, so all of them are below its stack pointer.
    uint64_t rsp = ((sp - 48 - 8 * count) & ~(uint64_t)15) - 8;
    if (!there(t, rsp, sp - rsp)) return STOP_ACCESS;
    uint64_t *f = (uint64_t *)rsp;
    f[0] = x[30];
    f[1] = sp;
    for (uint64_t i = 4; i < count; i++) f[1 + i] = values[i];
    F(t, RSP) = rsp;
    return STOP_SYSCALL;
}

// A system service that the program calls by itself: the same frame, below what a function without one of its own may
// keep under the stack pointer, with a copy of the arguments on the stack.
static uint64_t service(uint64_t t, uint32_t number) {
    enum { ARGUMENTS = 18 };
    uint64_t sp = F(t, A_SP), rsp = sp - 16 - 8 * (ARGUMENTS + 1), *x = &F(t, A_X);
    if (sp & 15 || !there(t, rsp - 8, sp - rsp + 8)) return STOP_ACCESS;
    rsp -= 8;
    uint64_t *f = (uint64_t *)rsp;
    f[0] = F(t, A_PC) = F(t, A_PC) + 4;
    f[1] = sp;
    memcpy(f + 5, x + 4, 32);
    uint64_t have = (0x1000 - (sp & 0xFFF)) / 8;
    memset(f + 9, 0, 8 * (ARGUMENTS - 8));
    // One by one, and seen to: no function of the Mac's runs in the handler.
    for (uint64_t i = 0; i < ARGUMENTS - 8 && i < have; i++) f[9 + i] = ((volatile uint64_t *)sp)[i];
    F(t, RCX) = F(t, R10) = x[0];
    F(t, RDX) = x[1];
    F(t, 0x40) = x[2];
    F(t, 0x48) = x[3];
    F(t, RAX) = number;
    F(t, RSP) = rsp;
    F(t, THREAD_ARM_HOW) = ARM_SERVED;
    return STOP_SYSCALL;
}

// What the program is told of an instruction that the processor refused. With 0 it goes on.
static uint64_t meaning(uint64_t t, ucontext_t *u, int number) {
    uint32_t esr = u->uc_mcontext->__es.__esr, kind = esr >> 26;
    uint64_t pc = F(t, A_PC);
    F(t, CPU_FAULT_AT) = u->uc_mcontext->__es.__far;
    F(t, A_WHAT) = esr;
    switch (kind) {
    case 0x20: F(t, CPU_FAULT_AT) = pc; F(t, CPU_FAULT_KIND) = 8; return STOP_ACCESS;
    case 0x24: F(t, CPU_FAULT_KIND) = esr >> 6 & 1; return STOP_ACCESS;
    case 0x22: case 0x26: return STOP_MISALIGNED;
    case 0x2C: return STOP_FLOAT;
    case 0x32: return STOP_SINGLE_STEP;
    case 0x3C: return STOP_ARM_BREAK;
    }
    if (number == SIGSEGV || number == SIGBUS) { F(t, CPU_FAULT_KIND) = 0; return STOP_ACCESS; }
    uint32_t word = *(uint32_t *)pc;
    if ((word & 0xFFE0001F) == 0xD4000002) return service(t, word >> 5 & 0xFFFF);
    return STOP_ILLEGAL;
}

static void fill(uint64_t t, ucontext_t *u) {
    const uint64_t *x = &F(t, A_X);
    for (int i = 0; i < 29; i++) if (i != 18) u->uc_mcontext->__ss.__x[i] = x[i];
    u->uc_mcontext->__ss.__fp = x[29];
    u->uc_mcontext->__ss.__lr = x[30];
    u->uc_mcontext->__ss.__sp = F(t, A_SP);
    u->uc_mcontext->__ss.__pc = F(t, A_PC);
    u->uc_mcontext->__ss.__cpsr = (u->uc_mcontext->__ss.__cpsr & 0x0FFFFFFF) | (F(t, A_FLAGS) & 0xF0000000);
    for (int i = 0; i < 32; i++) u->uc_mcontext->__ns.__v[i] = ((__uint128_t *)&F(t, A_V))[i];
    u->uc_mcontext->__ns.__fpcr = (uint32_t)F(t, A_FPCR);
    u->uc_mcontext->__ns.__fpsr = (uint32_t)F(t, A_FPSR);
}
static void take(uint64_t t, ucontext_t *u) {
    uint64_t *x = &F(t, A_X);
    for (int i = 0; i < 29; i++) x[i] = u->uc_mcontext->__ss.__x[i];
    x[29] = u->uc_mcontext->__ss.__fp;
    x[30] = u->uc_mcontext->__ss.__lr;
    F(t, A_SP) = u->uc_mcontext->__ss.__sp;
    // Where a call from here would have its frame, which is what tells whether a run was left.
    F(t, RSP) = F(t, A_SP) - FRAME_BELOW;
    F(t, A_PC) = F(t, CPU_RIP) = u->uc_mcontext->__ss.__pc;
    F(t, A_FLAGS) = u->uc_mcontext->__ss.__cpsr & 0xF0000000;
    for (int i = 0; i < 32; i++) ((__uint128_t *)&F(t, A_V))[i] = u->uc_mcontext->__ns.__v[i];
    F(t, A_FPCR) = u->uc_mcontext->__ns.__fpcr;
    F(t, A_FPSR) = u->uc_mcontext->__ns.__fpsr;
    F(t, THREAD_ARM_HOW) = ARM_WHOLE;
}

// Whether a signal was about the guest, and what follows from it is done.
int mast_arm_signal(int number, siginfo_t *info, void *context) {
    if (!key) return 0;
    ucontext_t *u = context;
    uint64_t t = mine(), pc = u->uc_mcontext->__ss.__pc;
    if (!t || !F(t, A_RUNS)) return number == SIGEMT;
    if (pc >= (uint64_t)mast_arm_enters && pc < (uint64_t)mast_arm_entered) {
        if (number == SIGEMT) u->uc_mcontext->__ss.__pc = (uint64_t)mast_arm_again;
        else if (number == SIGILL && pc == (uint64_t)mast_arm_filled) fill(t, u);
        else return 0;
        return 1;
    }
    // In arm.s, on the way out: it stops anyhow.
    if (pc >= (uint64_t)mast_arm_again && pc < (uint64_t)mast_arm_end) return number == SIGEMT;
    take(t, u);
    uint64_t stop = number == SIGEMT ? STOP_SAFEPOINT : meaning(t, u, number);
    if (!stop) return 1;
    u->uc_mcontext->__ss.__x[0] = stop;
    u->uc_mcontext->__ss.__x[19] = t;
    u->uc_mcontext->__ss.__sp = F(t, A_HOST);
    u->uc_mcontext->__ss.__pc = (uint64_t)mast_arm_left;
    u->uc_mcontext->__ns.__fpcr = 0;
    return 1;
}
static void on_signal(int number, siginfo_t *info, void *context) {
    if (!x86_fault(context) && !mast_arm_signal(number, info, context)) signal(number, SIG_DFL);
}

// Before the first thread runs the guest.
uint64_t mast_arm_start(void) {
    pthread_key_create(&key, done_with);
    struct sigaction act = { .sa_sigaction = on_signal, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART };
    sigfillset(&act.sa_mask);
    int wanted[] = { SIGILL, SIGTRAP, SIGFPE, SIGSEGV, SIGBUS, SIGEMT };
    for (unsigned i = 0; i < sizeof wanted / sizeof *wanted; i++) sigaction(wanted[i], &act, NULL);
    return (uint64_t)mast_arm_entry;
}
// Has a thread that runs the guest stop at once: its SAFEPOINT was set before.
uint64_t mast_arm_stop(uint64_t thread) { return (uint64_t)pthread_kill((pthread_t)thread, SIGEMT); }

// Whether a word could be an instruction, as far as its class says.
static int instruction(uint32_t word) { uint32_t class = word >> 25 & 15; return class > 3 || class == 2; }

// Makes whole pages ones of code, which can be run and read. What they were before the program runs them is data to the Mac.
uint64_t mast_arm_code(uint64_t at, uint64_t size) {
    uint32_t *w = (uint32_t *)at, *end = (uint32_t *)(at + size);
    int open = 0;
    for (uint32_t *p = w; p < end; p++) {
        int service = (*p & 0xFFE0001F) == 0xD4000001, cycles = (*p & 0xFFFFFFE0) == 0xD53B9D00;
        if (!service && !cycles) continue;
        // Data among the code looks like one once in 65,536 words. It keeps its bytes, unless a return follows as in every
        // stub, or all around it are instructions too.
        int sure = p + 1 < end && p[1] == 0xD65F03C0;
        if (!sure) { sure = 1; for (int i = -4; i <= 4; i++) if (p + i >= w && p + i < end && !instruction(p[i])) sure = 0; }
        if (!sure) continue;
        if (!open && mprotect((void *)at, size, PROT_READ | PROT_WRITE)) return 0;
        open = 1;
        *p = service ? *p ^ 3 : 0xD53BE040 | (*p & 31);
    }
    sys_icache_invalidate((void *)at, size);
    return mprotect((void *)at, size, PROT_READ | PROT_EXEC) == 0;
}

// Another view of a page, which can be written to whatever the program may do with its own.
uint64_t mast_arm_view(uint64_t at) {
    mach_vm_address_t view = 0;
    vm_prot_t now, most;
    if (mach_vm_remap(mach_task_self(), &view, 4096, 0, VM_FLAGS_ANYWHERE, mach_task_self(), at, FALSE, &now, &most, VM_INHERIT_NONE)) abort();
    return view;
}
// KUSER_SHARED_DATA. A program reads the time there as often as it likes, and Windows changes it with each tick of its clock.
static void triple(uint64_t at, uint64_t value) {
    // The high half again first, the low one, and the high one: a reader sees that both are the same.
    __atomic_store_n((uint32_t *)(at + 8), (uint32_t)(value >> 32), __ATOMIC_RELEASE);
    __atomic_store_n((uint32_t *)at, (uint32_t)value, __ATOMIC_RELEASE);
    __atomic_store_n((uint32_t *)(at + 4), (uint32_t)(value >> 32), __ATOMIC_RELEASE);
}
static void tick(uint64_t k) {
    uint64_t ticks = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 100;
    triple(k + 0x08, ticks);
    triple(k + 0x14, clock_gettime_nsec_np(CLOCK_REALTIME) / 100 + 116444736000000000);
    triple(k + 0x320, ticks / 156250);
}
static void *keep_time(void *view) {
    pthread_setname_np("clock of the shared page");
    for (;;) { tick((uint64_t)view); usleep(1000); }
    return NULL;
}
uint64_t mast_arm_clocks(uint64_t at, uint64_t view) {
    static int runs;
    tick(view);
    mprotect((void *)at, 4096, PROT_READ);
    pthread_t t;
    if (!runs && !pthread_create(&t, NULL, keep_time, (void *)view)) { runs = 1; pthread_detach(t); }
    return 0;
}

// The instruction at an address, in a page of the thread's own that `own` has the address of, and a stop after it.
uint64_t mast_arm_apart(uint64_t own, uint64_t at) {
    uint32_t *page = *(uint32_t **)own;
    if (!page) {
        page = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (page == MAP_FAILED) return 0;
        *(uint32_t **)own = page;
    }
    mprotect(page, 4096, PROT_READ | PROT_WRITE);
    page[0] = *(uint32_t *)at;
    page[1] = 0xD43E0000;
    sys_icache_invalidate(page, 8);
    return mprotect(page, 4096, PROT_READ | PROT_EXEC) ? 0 : (uint64_t)page;
}
