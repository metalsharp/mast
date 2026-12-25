// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The memory below 4 GB for the tests of 32-bit code. macOS gives it only to a program signed with the entitlement that
// the framework has, and a test isn't. So a test's low memory is LOW_AT higher, and the processor knows nothing of
// that: its access faults, and the handler here runs the same arm64 instruction again with the higher address, from a
// slot with a `brk` after it. That costs some microseconds an access, so times of 32-bit code say nothing here.
#include <libkern/OSCacheControl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <unistd.h>

#define LOW_AT 0x900000000ull
#define LOW_SLOTS 65536

static uint32_t *low_write, *low_run;
static uint64_t low_from, low_was, low_accesses;
static int low_register;

// Where the test finds the guest's byte at `at`.
static inline void *low(uint64_t at) { return (void *)(LOW_AT + (uint32_t)at); }

static void low_fault(int number, siginfo_t *info, void *context) {
    __auto_type s = &((ucontext_t *)context)->uc_mcontext->__ss;
    uint64_t at = (uint64_t)info->si_addr, pc = s->__pc;
    if (number == SIGTRAP && pc - (uint64_t)low_run < LOW_SLOTS * 8) {
        // Over. The register goes back, moved if the instruction moves it, unless it was loaded.
        uint64_t *r = &s->__x[low_register];
        if (low_register >= 29) r = low_register == 29 ? &s->__fp : &s->__lr;
        if (*r - (low_was + LOW_AT) + 4096 < 8192) *r -= LOW_AT;
        s->__pc = low_from + 4;
        return;
    }
    if (number == SIGTRAP || at >> 32 != 0 || pc - (uint64_t)low_run < LOW_SLOTS * 8) {
        static char text[128];
        int n = snprintf(text, sizeof text, "low.h: signal %d at %llx, address %llx, from %llx\n", number, pc, at, low_from);
        write(2, text, (size_t)n);
        _exit(3);
    }
    uint32_t word = *(uint32_t *)pc, i = (word * 0x9E3779B1u) >> 16;
    while (low_write[2 * i] != 0 && low_write[2 * i] != word) i = (i + 1) % LOW_SLOTS;
    if (low_write[2 * i] == 0) {
        low_write[2 * i] = word;
        low_write[2 * i + 1] = 0xD4200020; // brk #1
        sys_icache_invalidate(&low_run[2 * i], 8);
    }
    low_register = word >> 5 & 31;
    uint64_t *r = &s->__x[low_register];
    if (low_register >= 29) r = low_register == 29 ? &s->__fp : &s->__lr;
    low_was = *r;
    low_from = pc;
    low_accesses++;
    *r += LOW_AT;
    s->__pc = (uint64_t)&low_run[2 * i];
}

static void open_low_memory(void) {
    low_write = mmap(0, 0x80000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
    mach_vm_address_t run = 0;
    vm_prot_t now, most;
    kern_return_t bad = mach_vm_remap(mach_task_self(), &run, 0x80000, 0, VM_FLAGS_ANYWHERE, mach_task_self(), (uint64_t)low_write,
                                      0, &now, &most, VM_INHERIT_NONE);
    if (bad != KERN_SUCCESS || mprotect((void *)run, 0x80000, PROT_READ | PROT_EXEC) != 0) {
        fprintf(stderr, "low.h: no memory for its slots\n");
        exit(3);
    }
    low_run = (uint32_t *)run;
    struct sigaction act = {.sa_sigaction = low_fault, .sa_flags = SA_SIGINFO};
    sigaction(SIGSEGV, &act, 0);
    sigaction(SIGBUS, &act, 0);
    sigaction(SIGTRAP, &act, 0);
}

static inline void low_map(uint64_t at, uint64_t size) {
    if (mmap(low(at), size, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) != MAP_FAILED) return;
    perror("low.h: mmap");
    exit(3);
}
