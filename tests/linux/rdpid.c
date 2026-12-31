// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// RDPID as Intel's manual says it: all of the register gets IA32_TSC_AUX, no flag changes, CPUID announces it, and what is close to its
// encoding but no instruction is refused. On Linux the number is what getcpu says, a processor that the thread may run on.
#define _GNU_SOURCE
#include <cpuid.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

static int bad;
static void check(const char *what, int good) { if (!good) bad++; printf("%s %s\n", good ? "ok  " : "FAIL", what); }
static sigjmp_buf back;
static void refused(int number) { siglongjmp(back, number); }
static uint8_t *page;
// The signal that the bytes raise as an instruction, or 0.
static int raises(const uint8_t *code, int size) {
    memcpy(page, code, size);
    page[size] = 0xC3;
    int number = sigsetjmp(back, 1);
    if (!number) __asm__ volatile("movq %0, %%rax\n\tcallq *%%rax" : : "r"(page) : "rax", "rcx", "rdx", "rdi", "memory", "cc");
    return number;
}
static uint32_t aux(void) { uint32_t c; __asm__ volatile("rdtscp" : "=c"(c) : : "eax", "edx"); return c; }

int main(void) {
    uint32_t a, b, c, d;
    __cpuid_count(7, 0, a, b, c, d);
    check("cpuid announces it", c >> 22 & 1);

    uint64_t low = ~0ull, high = ~0ull;
    __asm__ volatile("rdpid %0" : "+a"(low));
    register uint64_t r13 __asm__("r13") = ~0ull;
    __asm__ volatile("rdpid %0" : "+r"(r13));
    high = r13;
    check("rax gets all 64 bits", low < 64);
    check("r13 gets all 64 bits", high < 64);

    uint64_t before, after;
    __asm__ volatile("xorl %%eax, %%eax\n\tsubl $1, %%eax\n\tstc\n\tpushfq\n\tpopq %0\n\trdpid %%rdx\n\tpushfq\n\tpopq %1" : "=r"(before), "=r"(after) : : "rax", "rdx", "cc");
    check("the flags stay", before == after);

    // The thread may move between two questions, so one agreement of many is enough.
    int same = 0, close = 0;
    for (int i = 0; i < 1000; i++) {
        unsigned cpu = 999, node = 999;
        uint64_t p;
        __asm__ volatile("rdpid %0" : "=r"(p));
        same += p == aux();
        syscall(SYS_getcpu, &cpu, &node, NULL);
        close += p == (node << 12 | cpu);
    }
    check("the same as rdtscp", same > 500);
    check("the same as getcpu", close > 500);

    int right = 1;
    for (int cpu = 0; cpu < sysconf(_SC_NPROCESSORS_ONLN); cpu++) {
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(cpu, &set);
        if (sched_setaffinity(0, sizeof set, &set)) { right = 0; continue; }
        uint64_t p;
        unsigned said = 999;
        __asm__ volatile("rdpid %0" : "=r"(p));
        syscall(SYS_getcpu, &said, NULL, NULL);
        right &= p == (uint64_t)cpu && aux() == (uint32_t)cpu && said == (unsigned)cpu;
    }
    check("a thread bound to one processor is on it", right);

    page = mmap(NULL, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    signal(SIGILL, refused);
    signal(SIGSEGV, refused);
    check("rdpid ecx as bytes", raises((uint8_t[]){0xF3, 0x0F, 0xC7, 0xF9}, 4) == 0);
    check("rdpid with REX.W", raises((uint8_t[]){0xF3, 0x48, 0x0F, 0xC7, 0xF9}, 5) == 0);
    check("rdpid with 66 too", raises((uint8_t[]){0x66, 0xF3, 0x0F, 0xC7, 0xF9}, 5) == 0);
    check("lock is refused", raises((uint8_t[]){0xF0, 0xF3, 0x0F, 0xC7, 0xF9}, 5) == SIGILL);
    check("memory is refused", raises((uint8_t[]){0xF3, 0x0F, 0xC7, 0x3F}, 4) == SIGILL);
    // RDSEED and RDRAND, which cpuid doesn't announce.
    __cpuid(1, a, b, c, d);
    check("rdrand is what cpuid says", (raises((uint8_t[]){0x0F, 0xC7, 0xF1}, 3) == 0) == (c >> 30 & 1));
    printf("%s\n", bad ? "FAILED" : "PASS");
    return bad != 0;
}
