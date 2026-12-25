// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// x87's registers in 64-bit code where translated code is left while they have numbers, some of them no doubles: an exception
// whose handler reads and changes one, a system call, and a thread that another suspends, reads and sets.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int bad;
static const long double third = 1.0L / 3, more = 1.0L + 0x1p-63L;
static volatile LONG go, stop;
static long double sum;

static void is(const char *what, long double a, long double b) {
    if (a == b) return;
    bad++;
    printf("%s: %.17g, not %.17g\n", what, (double)a, (double)b);
}

static long double number(const CONTEXT *c, int i) {
    long double v = 0;
    memcpy(&v, &c->FltSave.FloatRegisters[i], 10);
    return v;
}

static LONG CALLBACK handler(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    long double other = 7.25L;
    is("st0 in the handler", number(e->ContextRecord, 0), 2.5L);
    is("st1 in the handler", number(e->ContextRecord, 1), third);
    memcpy(&e->ContextRecord->FltSave.FloatRegisters[0], &other, 10);
    e->ContextRecord->Rip += 2;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static DWORD WINAPI spin(void *p) {
    unsigned short all = 0x37F;
    __asm__ volatile("fldcw %5\n fldt %1\n fldt %2\n movl $1, %3\n 1: fxch\n fxch\n cmpl $0, %4\n je 1b\n faddp\n fstpt %0"
                     : "=m"(sum) : "m"(third), "m"(more), "m"(go), "m"(stop), "m"(all) : "cc", "st");
    return 0;
}

int main(void) {
    unsigned short all = 0x37F;
    long double a, b;
    double d = 2.5;
    __asm__ volatile("fldcw %0" : : "m"(all));
    AddVectoredExceptionHandler(1, handler);
    // mov [rax], eax, of two bytes, with rax 0.
    __asm__ volatile("fldt %2\n fldl %3\n xorl %%eax, %%eax\n movl %%eax, (%%rax)\n fstpt %0\n fstpt %1" : "=m"(a), "=m"(b) : "m"(third), "m"(d) : "rax", "memory", "st");
    is("st0 after the handler", a, 7.25L);
    is("st1 after the handler", b, third);

    FARPROC yield = GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtYieldExecution");
    for (int i = 0; i < 3000 && bad == 0; i++) {
        d = i * 0.5;
        __asm__ volatile("fldt %2\n fldl %3\n movq %%rsp, %%rbx\n subq $40, %%rsp\n andq $-16, %%rsp\n call *%4\n movq %%rbx, %%rsp\n fstpt %0\n fstpt %1"
                         : "=m"(a), "=m"(b) : "m"(more), "m"(d), "S"(yield) : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "rbx", "memory", "st");
        is("st0 after a system call", a, d);
        is("st1 after a system call", b, more);
    }

    HANDLE t = CreateThread(0, 0, spin, 0, 0, 0);
    while (!go) Sleep(1);
    for (int i = 0; i < 200 && bad == 0; i++) {
        CONTEXT c;
        memset(&c, 0, sizeof c);
        c.ContextFlags = CONTEXT_ALL;
        SuspendThread(t);
        if (!GetThreadContext(t, &c)) bad++, puts("GetThreadContext failed");
        is("both of a suspended thread", number(&c, 0) + number(&c, 1), third + more);
        if (i % 2 && !SetThreadContext(t, &c)) bad++, puts("SetThreadContext failed");
        ResumeThread(t);
        if (i % 16 == 0) Sleep(1);
    }
    stop = 1;
    WaitForSingleObject(t, INFINITE);
    is("the thread's sum", sum, third + more);
    printf("x87 in 64-bit code: %d wrong\n", bad);
    return bad != 0;
}
