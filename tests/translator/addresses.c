// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Reads and writes at addresses that no program can have: null, above what a process may use, neither half's, a real one with a
// bit set in its upper bits, and the kernel's. Translated code finds most of them by a fault of the processor, see `x86_host_table`
// in cpu/host.s, and the exception has to be the one that Windows gives all the same.
#include <stdint.h>
#include <stdio.h>
#include <windows.h>

static volatile int hits;
static EXCEPTION_RECORD last;
static LONG CALLBACK seen(EXCEPTION_POINTERS *p) {
    last = *p->ExceptionRecord;
    hits++;
    p->ContextRecord->Rip = p->ContextRecord->Rbx;
    return EXCEPTION_CONTINUE_EXECUTION;
}
static int at_once(uint64_t a, int write) {
    int before = hits;
    uint64_t v = 5;
    if (write) __asm__ volatile("lea 1f(%%rip), %%rbx\n movq %0, (%1)\n1:" :: "r"(v), "r"(a) : "rbx", "memory");
    else __asm__ volatile("lea 1f(%%rip), %%rbx\n movq (%1), %0\n1:" : "+r"(v) : "r"(a) : "rbx");
    return hits - before;
}
static int wrong, count;
static DWORD WINAPI all(void *unused) {
    static uint64_t real[4];
    uint64_t r = (uint64_t)real;
    // For those that aren't canonical Windows says that it doesn't know the address: a read at -1.
    struct { uint64_t at; int known; } tries[] = {
        {0, 1}, {8, 1}, {0x7FF7FE000000, 1}, {0x7FF900000000, 1}, {0x7FFFFDFFFFF8, 1}, {0x7FFFFE000000, 1}, {0x7FFFFFFEFFFF, 1}, {0x7FFFFFFFFF00, 1},
        {0x800000000000, 0}, {0x900000000000, 0}, {0x123456789ABCDEF0, 0}, {r | 1ull << 63, 0}, {r | 1ull << 56, 0}, {r | 1ull << 48, 0}, {r | 1ull << 47, 0},
        {0xFFFF800000000000, 1}, {0xFFFFF80000000000, 1}, {0xFFFFFFFFFFFFFFF0, 1},
    };
    for (int again = 0; again < 50; again++) for (unsigned i = 0; i < sizeof tries / sizeof *tries; i++) for (int write = 0; write < 2; write++) {
        int n = at_once(tries[i].at, write);
        uint64_t kind = tries[i].known ? (uint64_t)write : 0, at = tries[i].known ? tries[i].at : ~0ull;
        count++;
        if (n != 1 || last.ExceptionCode != EXCEPTION_ACCESS_VIOLATION || last.ExceptionInformation[0] != kind || last.ExceptionInformation[1] != at) {
            if (wrong++ < 10) printf("%llx, %s: %d, %lx %llx %llx\n", tries[i].at, write ? "write" : "read", n, last.ExceptionCode, last.ExceptionInformation[0], last.ExceptionInformation[1]);
        }
    }
    if (at_once(r, 0) || at_once(r, 1) || real[0] != 5) wrong++;
    return 0;
}
int main(void) {
    AddVectoredExceptionHandler(1, seen);
    all(0);
    // On a small stack too, which the Mac's handler shares.
    HANDLE h = CreateThread(NULL, 0x10000, all, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    WaitForSingleObject(h, INFINITE);
    printf("addresses that aren't: %d tried, %d wrong\n", count, wrong);
    return wrong != 0;
}
