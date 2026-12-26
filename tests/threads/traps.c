// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Single steps by the trap flag, as Intel's SDM 3B, 19.3.1.4 describes them, and what a program gets for instructions that only an operating
// system may run or that there aren't: which exception, and where.
#include <windows.h>

#include <stdio.h>
#include <string.h>

static int checks, failed;
#ifdef _WIN64
#define PC Rip
#define SP Rsp
#define ACC Rax
#define CX Rcx
#define DIV "\x48\xF7\xF9"
#else
#define PC Eip
#define SP Esp
#define ACC Eax
#define CX Ecx
#define DIV "\xF7\xF9"
#endif

static unsigned char *code;
static volatile int steps;
static DWORD first, last;
static LONG_PTR first_at, last_at;
static ULONG_PTR info[2], count, flags_seen, home_sp, home_pc;

// Steps go on, with the flag set again if `all`; anything else ends the piece of code.
static int all;
static LONG CALLBACK handler(EXCEPTION_POINTERS *e) {
    CONTEXT *c = e->ContextRecord;
    EXCEPTION_RECORD *r = e->ExceptionRecord;
    LONG_PTR at = (LONG_PTR)c->PC - (LONG_PTR)code;
    // The step behind the return.
    if ((at < 0 || at > 4096) && r->ExceptionCode == EXCEPTION_SINGLE_STEP) { c->EFlags &= ~0x100u; return EXCEPTION_CONTINUE_EXECUTION; }
    if (at < 0 || at > 4096) return EXCEPTION_CONTINUE_SEARCH;
    if ((ULONG_PTR)r->ExceptionAddress != c->PC) last_at = -1; else last_at = at;
    last = r->ExceptionCode;
    if (!steps++) { first = last; first_at = last_at; flags_seen = c->EFlags; }
    count = r->NumberParameters; info[0] = r->ExceptionInformation[0]; info[1] = r->ExceptionInformation[1];
    if (last == EXCEPTION_SINGLE_STEP) { if (all) c->EFlags |= 0x100; else c->EFlags &= ~0x100u; if (steps < 100) return EXCEPTION_CONTINUE_EXECUTION; }
    c->PC = home_pc; c->SP = home_sp; c->EFlags &= ~0x500u;
    return EXCEPTION_CONTINUE_EXECUTION;
}

// Runs the code, with the trap flag set right before it if `step`. It ends with a return, or with an exception.
#define ENTRY 16
static void run(const char *bytes, int n, int step, int each) {
    static const unsigned char set[] = { 0x9C, 0x81, 0x0C, 0x24, 0x00, 0x01, 0x00, 0x00, 0x9D };       // pushf; or dword [sp], 0x100; popf
    memset(code, 0x90, 256);
    if (step) memcpy(code + ENTRY - sizeof set, set, sizeof set);
    memcpy(code + ENTRY, bytes, n);
    code[ENTRY + n] = 0xC3;
    FlushInstructionCache(GetCurrentProcess(), code, 256);
    steps = 0; first = last = 0; first_at = last_at = -2; all = each;
    void *f = code + (step ? ENTRY - sizeof set : ENTRY);
#ifdef _WIN64
    __asm__ volatile("sub $0x100, %%rsp\n lea 1f(%%rip), %%rax\n mov %%rax, %0\n lea -8(%%rsp), %%rax\n add $8, %%rax\n mov %%rax, %1\n xor %%eax, %%eax\n mov $3, %%ecx\n xor %%edx, %%edx\n lea 0x40(%%rsp), %%rsi\n lea 0x60(%%rsp), %%rdi\n call *%2\n 1: add $0x100, %%rsp\n cld\n"
        : "=m"(home_pc), "=m"(home_sp) : "b"(f) : "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "memory", "cc");
#else
    __asm__ volatile("push %%ebx\n mov %%eax, %%ebx\n sub $0x100, %%esp\n movl $1f, %0\n mov %%esp, %1\n xor %%eax, %%eax\n mov $3, %%ecx\n xor %%edx, %%edx\n lea 0x40(%%esp), %%esi\n lea 0x60(%%esp), %%edi\n call *%%ebx\n 1: add $0x100, %%esp\n pop %%ebx\n cld\n"
        : "=m"(home_pc), "=m"(home_sp), "+a"(f) :: "ecx", "edx", "esi", "edi", "memory", "cc");
#endif
}
static void is(const char *what, int good) {
    checks++;
    if (!good) { failed++; printf("  %s: %d exceptions, first %08lx at %d, last %08lx at %d, %d infos %llx %llx\n", what, steps, first, (int)first_at - ENTRY, last, (int)last_at - ENTRY, (int)count, (unsigned long long)info[0], (unsigned long long)info[1]); }
}
#define STEP(what, bytes, to) do { run(bytes, sizeof bytes - 1, 1, 0); is(what, steps == 1 && first == EXCEPTION_SINGLE_STEP && first_at - ENTRY == (to)); } while (0)
#define RAISES(what, bytes, code_, at) do { run(bytes, sizeof bytes - 1, 0, 0); is(what, steps == 1 && first == (DWORD)(code_) && first_at - ENTRY == (at)); } while (0)

// With an argument, what Rosetta does otherwise isn't looked at, see docs/rosetta.md.
int main(int given, char **words) {
    int rosetta = given > 1;
    (void)words;
    code = VirtualAlloc(0, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    void *h = AddVectoredExceptionHandler(1, handler);

    STEP("a nop", "\x90\x90", 1);
    STEP("cpuid", "\x31\xC0\x0F\xA2\x90", 2);
    STEP("rdtsc", "\x0F\x31\x90", 2);
    STEP("a jump", "\xEB\x02\x90\x90\x90", 4);
    STEP("a jump that isn't taken", "\x75\x02\x90\x90\x90", 2);
    STEP("pushf", "\x9C\x81\x24\x24\xFF\xFE\xFF\xFF\x9D\x90", 1);
    STEP("a load of SS holds the step back by one", "\x8C\xD0\x8E\xD0\x90\x90", 2);
    // pushf; and dword [sp], ~0x100; popf; nop: the last step is the one behind the popf that clears the flag.
    all = 0;
    run("\x8C\xD0\x8E\xD0\x90\x90", 6, 1, 1);
    is("each instruction, but the one behind a load of SS", steps >= 4 && first_at - ENTRY == 2);
    run("\xF3\xA4\x90", 3, 1, 0);
    if (!rosetta) is("a step for each round of rep movsb", steps == 1 && first_at == ENTRY);
    run("\xF3\xA4\x90", 3, 1, 1);
    if (!rosetta) is("three rounds, and the nop", steps == 4 || steps == 5);
    run("\x90\x90\x90\x90", 4, 1, 1);
    is("steps one by one", steps >= 4 && first_at - ENTRY == 1);
    run("\x0F\xA2\x90\x90", 4, 1, 1);
    is("steps from cpuid on", steps >= 3 && first_at - ENTRY == 2);

    RAISES("ud2", "\x0F\x0B", EXCEPTION_ILLEGAL_INSTRUCTION, 0);
    RAISES("ud1", "\x0F\xB9\xC0", EXCEPTION_ILLEGAL_INSTRUCTION, 0);
    RAISES("int3", "\xCC", EXCEPTION_BREAKPOINT, 0);
    if (!rosetta) RAISES("icebp", "\xF1", EXCEPTION_SINGLE_STEP, 1);
    RAISES("hlt", "\xF4", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("cli", "\xFA", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("sti", "\xFB", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("in", "\xEC", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("out", "\xEE", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("rdmsr", "\x0F\x32", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("wrmsr", "\x0F\x30", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("mov from CR0", "\x0F\x20\xC0", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("mov from DR7", "\x0F\x21\xF8", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("mov to DR0", "\x0F\x23\xC0", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("mov from CR3", "\x0F\x20\xD8", EXCEPTION_PRIV_INSTRUCTION, 0);
    if (!rosetta) RAISES("there is no CR1", "\x0F\x20\xC8", EXCEPTION_ILLEGAL_INSTRUCTION, 0);
    RAISES("wbinvd", "\x0F\x09", EXCEPTION_PRIV_INSTRUCTION, 0);
    RAISES("a division by 0", "\x31\xC9" DIV, EXCEPTION_INT_DIVIDE_BY_ZERO, 2);
    RAISES("vmcall", "\x0F\x01\xC1", EXCEPTION_ILLEGAL_INSTRUCTION, 0);
    RAISES("vmxoff", "\x0F\x01\xC4", EXCEPTION_ILLEGAL_INSTRUCTION, 0);
    RemoveVectoredExceptionHandler(h);
    printf("traps: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
