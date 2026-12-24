// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What .NET 5 and later do at a null reference: the vectored handler unwinds by itself, takes the registers of the frame that catches
// from where the unwinder says they are, and jumps there, without a word to Windows. Functions that call back must work after that, many times.
// And its memory: a section that is only reserved, whose pages are committed in a view of it.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static int checks, failed;
#define IS(what, it) do { checks++; if (!(it)) { failed++; printf("FAIL: %s\n", what); } } while (0)

// `caught` writes to address 8 and gives 0, or 1 when the handler jumped: `out` takes back its registers. Both are in assembly, as a
// compiler doesn't expect a function to go on from another.
extern int caught(void);
extern void out(void) __attribute__((noreturn));
#ifdef __x86_64__
__asm__(".globl caught\n.seh_proc caught\ncaught:\n pushq %rbp\n .seh_pushreg %rbp\n .seh_endprologue\n movq %rsp, there(%rip)\n movq %rbx, there+8(%rip)\n movq %rsi, there+16(%rip)\n movq %rdi, there+24(%rip)\n"
        " movq %r12, there+32(%rip)\n movq %r13, there+40(%rip)\n movq %r14, there+48(%rip)\n movq %r15, there+56(%rip)\n movl $1, armed(%rip)\n movl $1, 8\n xorl %eax, %eax\n popq %rbp\n ret\n.seh_endproc\n"
        ".globl out\nout:\n movq there(%rip), %rsp\n movq there+8(%rip), %rbx\n movq there+16(%rip), %rsi\n movq there+24(%rip), %rdi\n movq there+32(%rip), %r12\n movq there+40(%rip), %r13\n"
        " movq there+48(%rip), %r14\n movq there+56(%rip), %r15\n popq %rbp\n movl $1, %eax\n ret\n");
#else
__asm__(".globl _caught\n_caught:\n pushl %ebp\n movl %esp, _there\n movl %ebx, _there+4\n movl %esi, _there+8\n movl %edi, _there+12\n movl %fs:0, %eax\n movl %eax, _there+16\n movl $1, _armed\n movl $1, 8\n xorl %eax, %eax\n popl %ebp\n ret\n"
        ".globl _out\n_out:\n movl _there, %esp\n movl _there+4, %ebx\n movl _there+8, %esi\n movl _there+12, %edi\n movl _there+16, %eax\n movl %eax, %fs:0\n popl %ebp\n movl $1, %eax\n ret\n");
#endif
__attribute__((used)) void *there[8];
__attribute__((used)) volatile int armed;
static LONG CALLBACK handler(EXCEPTION_POINTERS *e) {
    if (!armed || e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    armed = 0;
    out(); // nothing but registers and a jump
}
static int calls;
static int by_size(const void *a, const void *b) { calls++; return *(const int *)a - *(const int *)b; }
static BOOL CALLBACK each(LPWSTR name, DWORD flags, LPARAM p) { (void)name; (void)flags; ++*(int *)p; return TRUE; }
static DWORD WINAPI jumps(void *p) {
    int rounds = (int)(INT_PTR)p, good = 0;
    for (int i = 0; i < rounds; i++) {
        int v[5] = { 5, 3, 9, 1, 7 };
        if (!caught()) return 1;
        qsort(v, 5, sizeof *v, by_size);
        good += v[0] == 1 && v[1] == 3 && v[2] == 5 && v[3] == 7 && v[4] == 9;
    }
    int n = 0;
    caught();
    EnumSystemLocalesEx(each, 0, (LPARAM)&n, NULL);
    return good == rounds && n > 10 ? 77 : 2;
}

#ifdef __x86_64__
// A frame that keeps rbx, rsi and xmm6 in the way compilers do, calling a function that looks at it.
void keeps(void (*f)(void));
__asm__(".globl keeps\n.seh_proc keeps\nkeeps:\n pushq %rbx\n .seh_pushreg %rbx\n subq $64, %rsp\n .seh_stackalloc 64\n movq %rsi, 32(%rsp)\n .seh_savereg %rsi, 32\n"
        " movaps %xmm6, 48(%rsp)\n .seh_savexmm %xmm6, 48\n .seh_endprologue\n movl $0x1234, %ebx\n movl $0x5678, %esi\n call *%rcx\n nop\n movaps 48(%rsp), %xmm6\n movq 32(%rsp), %rsi\n addq $64, %rsp\n popq %rbx\n ret\n.seh_endproc\n");
static void looks(void) {
    CONTEXT c;
    RtlCaptureContext(&c);
    for (int i = 0; i < 4; i++) {
        DWORD64 base, frame, before = c.Rsp;
        void *data;
        RUNTIME_FUNCTION *f = RtlLookupFunctionEntry(c.Rip, &base, NULL);
        if (!f) break;
        int it = c.Rip > (DWORD64)keeps && c.Rip < (DWORD64)keeps + 64;
        struct { M128A *xmm[16]; DWORD64 *whole[16]; } k; // KNONVOLATILE_CONTEXT_POINTERS
        memset(&k, 0, sizeof k);
        DWORD64 marker;
        k.whole[15] = &marker;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, (KNONVOLATILE_CONTEXT_POINTERS *)&k);
        if (!it) continue;
        IS("rbx was pushed", (DWORD64)k.whole[3] == before + 64 && *k.whole[3] == c.Rbx);
        IS("rsi was stored", (DWORD64)k.whole[6] == before + 32 && *k.whole[6] == c.Rsi);
        IS("xmm6 was stored", (DWORD64)k.xmm[6] == before + 48 && k.xmm[6]->Low == c.Xmm6.Low);
        IS("what it didn't keep stays", k.whole[15] == &marker && !k.whole[7] && !k.xmm[7]);
        return;
    }
    IS("the frame was found", 0);
}
#endif

int main(void) {
    AddVectoredExceptionHandler(1, handler);
    IS("jumps on this thread", jumps((void *)20) == 77);
    for (int i = 0; i < 2; i++) {
        // The host's stack must not grow with each.
        DWORD code = 0;
        HANDLE t = CreateThread(NULL, 0, jumps, (void *)(INT_PTR)(i ? 20000 : 1), 0, NULL);
        IS("the thread ends", !WaitForSingleObject(t, 60000) && GetExitCodeThread(t, &code));
        IS("jumps on a thread", code == 77);
        CloseHandle(t);
    }
#ifdef __x86_64__
    keeps(looks);
#endif
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_EXECUTE_READWRITE | SEC_RESERVE, 0, 0x200000, NULL);
    char *a = MapViewOfFile(m, FILE_MAP_WRITE | FILE_MAP_READ | FILE_MAP_EXECUTE, 0, 0, 0x100000), *b = MapViewOfFile(m, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, 0x100000);
    IS("the views", m && a && b);
    IS("pages in a view", VirtualAlloc(a + 0x4100, 0x1000, MEM_COMMIT, PAGE_READWRITE) == a + 0x4000);
    IS("in the other too", VirtualAlloc(b + 0x4000, 0x2000, MEM_COMMIT, PAGE_READWRITE) == b + 0x4000);
    a[0x4000] = 7;
    IS("are the same memory", b[0x4000] == 7);
    IS("not past the view's end", !VirtualAlloc(a + 0xFF000, 0x3000, MEM_COMMIT, PAGE_READWRITE));
    printf("jumped: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
