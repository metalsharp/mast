// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/intel/signals.c: what stops the guest's code in the build for Rosetta 2, see dispatch.s. host/arm.c is the same for ARM64
// programs, and the functions that the runtime calls have the names that they have there.
//
// The program's code runs as it is, at its own addresses, and its memory has the protection that the program gave it. So the Mac's
// signals say what an instruction ran into, and one more, SIGEMT, has a thread stop that another wants to stand still.
// tests/intel/facts.c has what Rosetta gives with each.

#include <architecture/i386/table.h>
#include <i386/user_ldt.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <time.h>
#include <unistd.h>

#include "host/intel/intel.h"

extern char mast_intel_enters[], mast_intel_entered[], mast_intel_native[], mast_intel_narrow[], mast_intel_service[], mast_intel_entry[], mast_intel_again[], mast_intel_left[],
    mast_intel_end[];
extern void mast_intel_on_signal(int number, siginfo_t *info, void *context);

#define F(t, at) (*(uint64_t *)((t) + (at)))
#define ALTERNATE 0x10000
#define FLAG_STEP 0x100
#define FLAG_DOWN 0x400

static pthread_key_t key;
// Where gs has the value of that key.
uint64_t mast_intel_place;

// The descriptors of a 32-bit program: Rosetta takes one of flat code, and such of data as have a base and 4 KB, which is what a TEB
// needs. Each thread has one.
static pthread_mutex_t table = PTHREAD_MUTEX_INITIALIZER;
static uint8_t used[8192];
static void describe(int index, uint64_t raw) {
    union ldt_entry entry;
    memcpy(&entry, &raw, 8);
    if (i386_set_ldt(index, &entry, 1) != index) { static const char text[] = "mast: this macOS gives 32-bit code no segment\n"; write(2, text, sizeof text - 1); _exit(126); }
}
static uint64_t segment(uint64_t base) {
    int i = LDT_THREADS;
    pthread_mutex_lock(&table);
    while (i < 8192 && used[i]) i++;
    if (i < 8192) used[i] = 1;
    pthread_mutex_unlock(&table);
    if (i == 8192) return 0;
    describe(i, 0x0040F30000000FFF | (base & 0xFFFFFF) << 16 | (base >> 24 & 0xFF) << 56);
    return (uint64_t)i << 3 | 7;
}

// A thread's block has the address of its records, then the image for FXRSTOR, and behind a page its stack for signals.
static void done_with(void *stack) {
    // Another key's function may still run the program on this thread, as host/bridge.c does when a native thread ends: this waits for the
    // last round of them.
    uint64_t selector = ((uint64_t *)stack)[1];
    if (++((uint64_t *)stack)[2] < PTHREAD_DESTRUCTOR_ITERATIONS) { pthread_setspecific(key, stack); return; }
    if (selector) {
        __asm__ volatile("movl %0, %%fs" : : "r"(0));
        pthread_mutex_lock(&table);
        used[selector >> 3] = 0;
        pthread_mutex_unlock(&table);
    }
    stack_t off = { .ss_flags = SS_DISABLE };
    sigaltstack(&off, NULL);
    munmap(stack, ALTERNATE + 4096);
}
static uint64_t mine(void) { uint64_t *p = pthread_getspecific(key); return p ? *p : 0; }

// Once in each thread that runs the guest.
void mast_intel_ready(uint64_t t) {
    uint64_t *p = mmap(NULL, ALTERNATE + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED) abort();
    *p = t;
    pthread_setspecific(key, p);
    stack_t s = { .ss_sp = (char *)p + 4096, .ss_size = ALTERNATE };
    sigaltstack(&s, NULL);
    F(t, I_IMAGE) = (uint64_t)p + 64;
    if (F(t, CPU_FS)) p[1] = F(t, I_FS) = segment(F(t, CPU_FS));
    // The base of gs is that of the thread's own variables of libpthread, whose first word is the pthread_t.
    uint64_t self = (uint64_t)pthread_self(), base = 0;
    for (uint64_t at = self; at < self + 4096; at += 8) if (*(uint64_t *)at == self) { base = at; break; }
    // More than one word may have that value: the right one is the one that gs reads the same words from.
    for (uint64_t at = base; at && at < self + 4096; at += 8) {
        int same = *(uint64_t *)at == self;
        for (int i = 0; same && i < 256; i++) {
            uint64_t word;
            __asm__ volatile("movq %%gs:(%1), %0" : "=r"(word) : "r"((uint64_t)i * 8));
            same = word == ((volatile uint64_t *)at)[i];
        }
        if (same) { F(t, I_BASE) = at; F(t, I_READY) = 1; return; }
    }
    static const char text[] = "mast: this macOS keeps a thread's variables where Mast doesn't find them\n";
    write(2, text, sizeof text - 1);
    _exit(126);
}

// The registers of x87 stand in the records by their numbers in the processor, and in the image from the top of the stack on.
void mast_intel_image(uint64_t t) {
    struct { uint16_t control, status; uint8_t tags, unused; uint16_t opcode; uint64_t ip, data; uint32_t mxcsr, mask; uint8_t x87[8][16], xmm[16][16], rest[96]; } *i = (void *)F(t, I_IMAGE);
    _Static_assert(sizeof *i == 512, "the image of FXRSTOR");
    memset(i, 0, sizeof *i);
    i->control = (uint16_t)F(t, CPU_X87_CONTROL);
    i->status = (uint16_t)F(t, CPU_X87_STATUS);
    i->tags = (uint8_t)F(t, CPU_X87_TAGS);
    i->mxcsr = F(t, CPU_MXCSR) & 0xFFFF;
    i->mask = 0xFFFF;
    for (int k = 0; k < 8; k++) memcpy(i->x87[k], (char *)t + CPU_X87 + 16 * (((i->status >> 11) + k) & 7), 10);
    memcpy(i->xmm, (char *)t + CPU_VECTORS, 256);
}

// And from an image of FXSAVE to the records.
void mast_intel_x87(uint64_t t, const char *f) {
    uint16_t status = *(const uint16_t *)(f + 2);
    F(t, CPU_X87_CONTROL) = *(const uint16_t *)f;
    F(t, CPU_X87_STATUS) = status;
    F(t, CPU_X87_TAGS) = *(const uint8_t *)(f + 4);
    for (int k = 0; k < 8; k++) {
        uint64_t to = CPU_X87 + 16 * (((status >> 11) + k) & 7);
        F(t, to) = *(const uint64_t *)(f + 32 + 16 * k);
        F(t, to + 8) = *(const uint16_t *)(f + 40 + 16 * k);
    }
}

// A process with descriptors of its own, a 32-bit program's, gets a larger state of the thread from the Mac with each signal: four more
// words before the floating-point state.
static int larger(const ucontext_t *u) { return u->uc_mcsize == sizeof(struct __darwin_mcontext64_full) || u->uc_mcsize == sizeof(struct __darwin_mcontext_avx64_full); }
static char *floats(ucontext_t *u) { return (char *)&u->uc_mcontext->__fs.__fpu_fcw + (larger(u) ? sizeof(struct __darwin_x86_thread_full_state64) - sizeof(struct __darwin_x86_thread_state64) : 0); }

// All that the guest's thread had goes to its records.
static void take(uint64_t t, ucontext_t *u) {
    const __typeof__(u->uc_mcontext->__ss) *s = &u->uc_mcontext->__ss;
    const uint64_t general[16] = { s->__rax, s->__rcx, s->__rdx, s->__rbx, s->__rsp, s->__rbp, s->__rsi, s->__rdi, s->__r8, s->__r9, s->__r10, s->__r11,
                                   s->__r12, s->__r13, s->__r14, s->__r15 };
    if (!F(t, CPU_NARROW)) memcpy((void *)t, general, sizeof general);
    else for (int i = 0; i < 8; i++) F(t, 8 * i) = (uint32_t)general[i];
    // 32-bit code goes on at 0 behind its last byte, where Rosetta counts on.
    F(t, CPU_RIP) = F(t, CPU_NARROW) ? (uint32_t)s->__rip : s->__rip;
    F(t, CPU_FLAGS) = (s->__rflags & 0x244DD5) | 0x202;
    const char *f = floats(u);
    mast_intel_x87(t, f);
    // See dispatch.s for bits 7 to 12.
    F(t, CPU_MXCSR) = (*(const uint32_t *)(f + 24) & 0xE07F) | (F(t, CPU_MXCSR) & 0x1F80);
    memcpy((void *)(t + CPU_VECTORS), f + 160, 256);
    if (u->uc_mcsize >= sizeof(struct __darwin_mcontext_avx64)) {
        const struct __darwin_mcontext_avx64 *wide = (const void *)u->uc_mcontext;
        memcpy((void *)(t + CPU_UPPERS), f + ((const char *)&wide->__fs.__fpu_ymmh0 - (const char *)&wide->__fs.__fpu_fcw), 256);
    }
    F(t, THREAD_HOW) = HOW_WHOLE;
}

// Whether an instruction that the processor refused is one that only a system may use.
static int privileged(const uint8_t *p) {
    int n = 0;
    while (n < 14 && (*p == 0x66 || *p == 0x67 || *p == 0xF2 || *p == 0xF3 || *p == 0x2E || *p == 0x36 || *p == 0x3E || *p == 0x26 || (*p & 0xFE) == 0x64 || (*p & 0xF0) == 0x40)) p++, n++;
    if (*p != 0x0F) return *p == 0xF4 || *p == 0xFA || *p == 0xFB || (*p & 0xF4) == 0xE4 || (*p & 0xFC) == 0x6C;
    switch (p[1]) {
    case 0x00: return (p[2] >> 3 & 7) == 2 || (p[2] >> 3 & 7) == 3;
    case 0x01: return p[2] < 0xC0 ? (p[2] >> 3 & 7) == 2 || (p[2] >> 3 & 7) == 3 || (p[2] >> 3 & 7) > 5 : (p[2] >> 3 & 7) == 6;
    case 0x06: case 0x08: case 0x09: case 0x20: case 0x21: case 0x22: case 0x23: case 0x30: case 0x32: case 0x33: case 0x35: return 1;
    }
    return 0;
}

// What the program is told of it.
static uint32_t meaning(uint64_t t, ucontext_t *u, int number) {
    uint32_t trap = u->uc_mcontext->__es.__trapno, error = u->uc_mcontext->__es.__err;
    uint64_t at = u->uc_mcontext->__es.__faultvaddr;
    if (number == SIGSYS) {
        // As the instruction leaves them.
        F(t, RCX) = F(t, CPU_RIP);
        F(t, R11) = F(t, CPU_FLAGS);
        return STOP_SYSCALL;
    }
    F(t, CPU_FAULT_AT) = at;
    F(t, CPU_FAULT_KIND) = 0;
    switch (trap) {
    case 0: return STOP_DIVIDE;
    case 1: return STOP_SINGLE_STEP;
    case 3: return STOP_BREAKPOINT;
    case 6:
        if (F(t, CPU_NARROW)) {
            // What Rosetta has none of: INTO, and INT with a number that it gives a meaning of the Mac's, which it is past then.
            const uint8_t *p = (const uint8_t *)F(t, CPU_RIP);
            if (*p == 0xCE) {
                F(t, CPU_RIP)++;
                if (!(F(t, CPU_FLAGS) & 0x800)) return STOP_SAFEPOINT;
                F(t, CPU_FAULT_AT) = 4;
                return STOP_INTERRUPT;
            }
            if (((uint64_t)p & 0xFFF) > 1 && p[-2] == 0xCD && p[-1] == 0x80) { F(t, CPU_RIP) -= 2; F(t, CPU_FAULT_AT) = 0x80; return STOP_INTERRUPT; }
        }
        return privileged((const uint8_t *)F(t, CPU_RIP)) ? STOP_PRIVILEGED : STOP_ILLEGAL;
    case 13:
        if (error & 2) { F(t, CPU_FAULT_AT) = error >> 3; return STOP_INTERRUPT; }
        return privileged((const uint8_t *)F(t, CPU_RIP)) ? STOP_PRIVILEGED : STOP_PROTECTION;
    case 14:
        if ((uint64_t)((int64_t)(at << 16) >> 16) != at) return STOP_PROTECTION;
        if (F(t, CPU_NARROW)) F(t, CPU_FAULT_AT) = at = (uint32_t)at;
        // Where there is no memory at all, only the address says that it was to run.
        F(t, CPU_FAULT_KIND) = error & 16 || at == F(t, CPU_RIP) ? 8 : error >> 1 & 1;
        return STOP_ACCESS;
    case 16: return STOP_X87;
    case 19: return STOP_FLOAT;
    }
    return number == SIGSEGV || number == SIGBUS ? STOP_PROTECTION : STOP_ILLEGAL;
}

// Whether SIGEMT found the thread right behind a SYSCALL that didn't run. Rosetta brings a thread that it is to interrupt in the middle of
// an instruction to the end of that one, and does nothing for this one. One that ran leaves in RCX where it goes on, see `meaning`.
static int skipped(uint64_t t) {
    uint64_t pc = F(t, CPU_RIP);
    if (F(t, CPU_NARROW) || F(t, RCX) == pc || (pc & 0xFFF) < 2) return 0;
    return ((const uint8_t *)pc)[-2] == 0x0F && ((const uint8_t *)pc)[-1] == 0x05;
}

// Native code used memory that isn't there, or ran into something else that it shouldn't: the process ends as it would without
// a handler, once this has said where.
static void of_native_code(int number, ucontext_t *u) {
    char line[384];
    Dl_info at = {0};
    uint64_t pc = u->uc_mcontext->__ss.__rip;
    dladdr((void *)pc, &at);
    int n = snprintf(line, sizeof line, "mast: native code ended with signal %d: address 0x%llx, at %s+0x%llx of %s\n", number, u->uc_mcontext->__es.__faultvaddr,
                     at.dli_sname ? at.dli_sname : "?", at.dli_saddr ? pc - (uint64_t)at.dli_saddr : pc, at.dli_fname ? at.dli_fname : "no image");
    write(2, line, n < (int)sizeof line ? n : (int)sizeof line);
    // It may be a function of the program's that native code called as if it were its own: then whose call it was helps.
    if (pc < 0x200000000 || pc >> 40 == 1)
        for (uint64_t i = 0, k = 0, from; i < 64 && k < 4; i++)
            if (mach_vm_read_overwrite(mach_task_self(), (u->uc_mcontext->__ss.__rsp & ~7ull) + 8 * i, 8, (uint64_t)&from, &(mach_vm_size_t){0}) == KERN_SUCCESS
                && from > 0x200000000 && dladdr((void *)from, &at) && at.dli_sname) {
                n = snprintf(line, sizeof line, "mast:   from %s+0x%llx\n", at.dli_sname, from - (uint64_t)at.dli_saddr);
                write(2, line, n < (int)sizeof line ? n : (int)sizeof line);
                k++;
            }
    signal(number, SIG_DFL);
}

// From mast_intel_on_signal, with the Mac's gs. `had` is the thread if gs was the guest's. Not 0 if it is to be that again.
int mast_intel_signal(int number, siginfo_t *info, void *context, uint64_t had) {
    (void)info;
    ucontext_t *u = context;
    __typeof__(u->uc_mcontext->__ss) *s = &u->uc_mcontext->__ss;
    uint64_t t = had ? had : mine(), pc = s->__rip;
    if (!t || !F(t, I_RUNS)) {
        if (number != SIGEMT) of_native_code(number, u);
        return had != 0;
    }
    // What the program did in the moment that SIGEMT came waited until that one had sent the thread out, which hasn't done anything yet. A
    // fault's instruction hasn't run: it runs again and has the same fault. SYSCALL and INT3 have, and are what the thread stops for.
    if (pc == (uint64_t)mast_intel_left && s->__rax == STOP_SAFEPOINT && number != SIGEMT) {
        if (number == SIGSYS) { if (F(t, I_AGAIN)) F(t, CPU_RIP) += 2; F(t, I_AGAIN) = 0; s->__rax = meaning(t, u, number); }
        else if (number == SIGTRAP && !(F(t, CPU_FLAGS) & FLAG_STEP)) { F(t, CPU_FAULT_AT) = F(t, CPU_FAULT_KIND) = 0; s->__rax = STOP_BREAKPOINT; }
        if (number != SIGTRAP || s->__rax == STOP_BREAKPOINT) return had != 0;
    }
    uint32_t stop;
    if (pc >= (uint64_t)mast_intel_enters && pc < (uint64_t)mast_intel_entered) {
        // A step of the program's begins with the instruction behind IRETQ. What IRETQ itself refuses is an address that is none.
        if (number == SIGTRAP) return had != 0;
        stop = number == SIGEMT ? STOP_SAFEPOINT : STOP_PROTECTION;
    } else if ((pc >= (uint64_t)mast_intel_native && pc < (uint64_t)mast_intel_end) || (pc >= NARROW_ENTRY && pc < NARROW_ENTRY + 16)) {
        // On the way out: it stops anyhow.
        if (number == SIGEMT) return had != 0;
        if (number != SIGTRAP) { of_native_code(number, u); return had != 0; }
        F(t, I_STEP) = 1;
        s->__rflags &= ~(uint64_t)FLAG_STEP;
        return had != 0;
    } else {
        take(t, u);
        stop = number == SIGEMT ? STOP_SAFEPOINT : meaning(t, u, number);
        if (number == SIGEMT) F(t, I_AGAIN) = skipped(t);
        if (number == SIGEMT && F(t, I_AGAIN)) F(t, CPU_RIP) -= 2;
    }
    s->__rax = stop;
    s->__rbx = t;
    s->__rsp = F(t, I_HOST);
    s->__rip = (uint64_t)mast_intel_left;
    s->__rflags &= ~(uint64_t)(FLAG_STEP | FLAG_DOWN);
    s->__cs = 0x2B;
    char *f = floats(u);
    *(uint16_t *)f = 0x37F;
    *(uint16_t *)(f + 2) = 0;
    f[4] = 0;
    *(uint32_t *)(f + 24) = 0x1F80;
    return 0;
}

// The descriptor of 32-bit code: from the beginning for a 32-bit program, and for a 64-bit one when it first goes there.
void mast_intel_flat(void) {
    static int there;
    if (__atomic_load_n(&there, __ATOMIC_ACQUIRE)) return;
    describe(LDT_CODE, 0x00CFFB000000FFFF);
    __atomic_store_n(&there, 1, __ATOMIC_RELEASE);
}
// The process is a 32-bit program's.
uint64_t x86_mode(uint64_t narrow) {
    if (narrow) mast_intel_flat();
    return narrow;
}

// Whether a 64-bit program runs with the Mac's gs, whose first words are the TEB's while it does. That saves two calls of the kernel for
// each call of the API, but a program that reads other places of the TEB by gs itself finds the Mac's there.
int mast_intel_shares;

// A thread's array of blocks of thread variables. The thread may be running the program, or be on its way: the runtime's lock is held.
uint64_t mast_intel_array(uint64_t t, uint64_t array) {
    __atomic_store_n((uint64_t *)(F(t, THREAD_TEB) + 0x58), array, __ATOMIC_SEQ_CST);
    if (!mast_intel_shares || !F(t, I_READY)) return 0;
    uint64_t *state = (uint64_t *)(F(t, I_IMAGE) + W_STATE), now;
    while ((now = __atomic_load_n(state, __ATOMIC_SEQ_CST)) == WORDS_ON_THE_WAY || now == WORDS_LEAVING) sched_yield();
    if (now == WORDS_IN) __atomic_store_n((uint64_t *)(F(t, I_BASE) + 0x58), array, __ATOMIC_SEQ_CST);
    return 0;
}

// Before the first thread runs the guest: the handlers, and the page that the stubs find the runtime's entries in.
uint64_t mast_arm_start(void) {
    pthread_key_create(&key, done_with);
    const char *shares = getenv("MAST_INTEL_GS");
    mast_intel_shares = shares && !strcmp(shares, "shared");
    // The slots of the keys are words of what gs has the base of, which only a look at one tells.
    pthread_setspecific(key, &key);
    for (uint64_t at = 0; at < 8192 && !mast_intel_place; at += 8) { uint64_t word; __asm__ volatile("movq %%gs:(%1), %0" : "=r"(word) : "r"(at)); if (word == (uint64_t)&key) mast_intel_place = at; }
    pthread_setspecific(key, NULL);
    if (!mast_intel_place) abort();
    struct sigaction act = { .sa_sigaction = mast_intel_on_signal, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART };
    sigfillset(&act.sa_mask);
    int wanted[] = { SIGILL, SIGTRAP, SIGFPE, SIGSEGV, SIGBUS, SIGEMT, SIGSYS };
    for (unsigned i = 0; i < sizeof wanted / sizeof *wanted; i++) sigaction(wanted[i], &act, NULL);
    // Two pages: the second has a service's instruction for a call that is made again, see `once_more` in runtime/src/dispatch.rt.
    uint64_t *page = mmap((void *)ENTRIES, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
    if (page == MAP_FAILED) abort();
    page[0] = (uint64_t)mast_intel_entry;
    page[1] = (uint64_t)mast_intel_service;
    page[2] = (uint64_t)mast_intel_native;
    page[3] = (uint64_t)mast_intel_narrow;
    memcpy(page + 512, "\x0f\x05\xc3", 3);
    memcpy((char *)NARROW_ENTRY, "\xff\x24\x25\x18\x10\xfe\x7f", 7);    // jmp [7FFE1018h]
    mprotect(page, 4096, PROT_READ);
    mprotect(page + 512, 4096, PROT_READ | PROT_EXEC);
    return 0;
}
// Has a thread that runs the guest stop at once: its SAFEPOINT was set before.
uint64_t mast_arm_stop(uint64_t thread) { return (uint64_t)pthread_kill((pthread_t)thread, SIGEMT); }
uint64_t mast_arm_code(uint64_t at, uint64_t size) { (void)at; (void)size; return 0; }
uint64_t mast_arm_apart(uint64_t own, uint64_t at) { (void)own; (void)at; return 0; }

// Another view of a page, which can be written to whatever the program may do with its own.
uint64_t mast_arm_view(uint64_t at) {
    mach_vm_address_t view = 0;
    vm_prot_t now, most;
    if (mach_vm_remap(mach_task_self(), &view, 4096, 0, VM_FLAGS_ANYWHERE, mach_task_self(), at, FALSE, &now, &most, VM_INHERIT_NONE)) abort();
    return view;
}
// KUSER_SHARED_DATA, see host/arm.c.
static void triple(uint64_t at, uint64_t value) {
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
