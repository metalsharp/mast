// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Breakpoints of the debug registers, set by SetThreadContext and by an exception handler, as Intel's SDM 3B, 19.2 and Microsoft's pages
// on CONTEXT describe them; what handlers get at the end of code that may run; and that the processor's speed is one everywhere.
#include <windows.h>
#undef __cpuid
#include <cpuid.h>

#include <stdio.h>
#include <string.h>

static int checks, failed;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("  line %d: %s, error %lu\n", __LINE__, #x, GetLastError()); } } while (0)
#ifdef _WIN64
#define PC Rip
#define ACC Rax
typedef DWORD64 WORDS;
#else
#define PC Eip
#define ACC Eax
typedef DWORD WORDS;
#endif

static volatile int stops, mode;
static WORDS status;
static void *where;
static ULONG_PTR fault_kind, fault_at;
__attribute__((noinline)) static int plus(int x) { __asm__ volatile("" : "+r"(x)); return x + 1; }
__attribute__((noinline)) static int minus(int x) { __asm__ volatile("" : "+r"(x)); return x - 1; }


static LONG CALLBACK handler(EXCEPTION_POINTERS *e) {
    CONTEXT *c = e->ContextRecord;
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_SINGLE_STEP) {
        stops++;
        where = e->ExceptionRecord->ExceptionAddress;
        status = c->Dr6;
        c->Dr6 = 0;
        if (mode == 0) c->EFlags |= 0x10000;            // RF: it runs once, and the breakpoint stays
        else c->Dr7 = 0;                                // or it goes
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_BREAKPOINT && mode == 2) {
        // A handler sets one too.
        c->Dr0 = (WORDS)(ULONG_PTR)minus; c->Dr7 = 1; c->ContextFlags |= CONTEXT_DEBUG_REGISTERS; c->PC++;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && mode == 3) {
        DWORD old;
        fault_kind = e->ExceptionRecord->ExceptionInformation[0];
        fault_at = e->ExceptionRecord->ExceptionInformation[1];
        stops++;
        // Compares of its own leave other flags than the program's.
        volatile int a = stops, b = 3; if (a == b) stops += 0;
        return VirtualProtect((void *)fault_at, 1, PAGE_EXECUTE_READWRITE, &old) ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
    }
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && mode == 4) {
        fault_kind = e->ExceptionRecord->ExceptionInformation[0];
        fault_at = e->ExceptionRecord->ExceptionInformation[1];
        where = (void *)(ULONG_PTR)c->PC;
        // As if what was called had returned 77.
#ifdef _WIN64
        c->Rip = *(DWORD64 *)c->Rsp; c->Rsp += 8;
#else
        c->Eip = *(DWORD *)c->Esp; c->Esp += 4;
#endif
        c->ACC = 77;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void set(HANDLE t, void *a, void *b, WORDS control) {
    CONTEXT c;
    memset(&c, 0, sizeof c);
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    c.Dr0 = (WORDS)(ULONG_PTR)a; c.Dr1 = (WORDS)(ULONG_PTR)b; c.Dr7 = control;
    CHECK(SetThreadContext(t, &c));
}
static volatile LONG go;
static volatile int sum;
static DWORD WINAPI other(void *p) { (void)p; while (!go) Sleep(1); sum = plus(10) + plus(20); return 0; }

#ifdef _WIN64
// Windows enters an exception at ntdll's KiUserExceptionDispatcher, with the CONTEXT at the stack pointer and the record behind it. A
// program with code of its own there sees it first.
static volatile int came;
static volatile DWORD code_seen;
__attribute__((used)) static void *old_way;
__attribute__((used)) static void came_by(CONTEXT *c, EXCEPTION_RECORD *r) { came++; code_seen = r->ExceptionCode; if (c->Rip != (DWORD64)r->ExceptionAddress) code_seen = 0; }
__asm__(".text\nmy_way:\n cld\n mov %rsp, %rcx\n lea 0x4F0(%rsp), %rdx\n mov %rsp, %rbx\n sub $0x20, %rsp\n and $-16, %rsp\n call came_by\n mov %rbx, %rsp\n jmp *old_way(%rip)\n");
extern char my_way[];
static void led(void) {
    unsigned char kept[32], *at = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "KiUserExceptionDispatcher"), *room = VirtualAlloc(0, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    DWORD was;
    CHECK(at && room);
    if (!at || !room) return;
    memcpy(kept, at, 32); memcpy(room, at, 32); old_way = room;
    CHECK(VirtualProtect(at, 32, PAGE_EXECUTE_READWRITE, &was));
    void *to = my_way;
    memcpy(at, "\xFF\x25\0\0\0\0", 6); memcpy(at + 6, &to, 8);
    mode = 2;
    __asm__ volatile("int3");
    CHECK(came == 1 && code_seen == EXCEPTION_BREAKPOINT);
    int before = stops;
    CHECK(minus(7) == 6 && stops == before + 1 && came == 2 && code_seen == EXCEPTION_SINGLE_STEP);
    memcpy(at, kept, 32);
    mode = 4;
    int (*volatile none)(void) = 0;
    CHECK(none() == 77 && came == 2);
}
#endif

int main(void) {
    setvbuf(stdout, 0, _IONBF, 0);
    AddVectoredExceptionHandler(1, handler);
    HANDLE me = GetCurrentThread();
    // Translated before there is any breakpoint.
    int x = 0;
    for (int i = 0; i < 1000; i++) x = minus(plus(plus(x)));
    CHECK(x == 1000);

    set(me, plus, minus, 1 | 4);
    CONTEXT c;
    memset(&c, 0, sizeof c);
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    CHECK(GetThreadContext(me, &c) && c.Dr0 == (WORDS)(ULONG_PTR)plus && c.Dr1 == (WORDS)(ULONG_PTR)minus && (c.Dr7 & 0xFF) == 5);
    CHECK(plus(1) == 2 && stops == 1 && where == (void *)plus && (status & 15) == 1);
    CHECK(minus(1) == 0 && stops == 2 && where == (void *)minus && (status & 15) == 2);
    for (int i = 0; i < 10; i++) x = plus(x);
    CHECK(x == 1010 && stops == 12);

    // Another thread runs the same code without them, and has its own.
    HANDLE t = CreateThread(0, 0, other, 0, 0, 0);
    go = 1;
    WaitForSingleObject(t, INFINITE);
    CHECK(sum == 32 && stops == 12);
    CloseHandle(t);
    go = 0;
    set(me, 0, 0, 0);
    CHECK(plus(1) == 2 && stops == 12);
    t = CreateThread(0, 0, other, 0, CREATE_SUSPENDED, 0);
    set(t, plus, 0, 1);
    ResumeThread(t);
    go = 1;
    WaitForSingleObject(t, INFINITE);
    CHECK(sum == 32 && stops == 14 && plus(1) == 2 && stops == 14);
    CloseHandle(t);

    // Set by a handler, and taken away by one.
    mode = 2;
    __asm__ volatile("int3");
    CHECK(minus(5) == 4 && stops == 15 && where == (void *)minus);
    CHECK(minus(5) == 4 && stops == 15);

    // An instruction that begins in code and goes on in a page that can't run: the fault names that page.
    BYTE *p = VirtualAlloc(0, 0x3000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    DWORD old;
    static const BYTE five[] = { 0xB8, 0x78, 0x56, 0x34, 0x12, 0xC3 };
    memcpy(p + 0xFFE, five, sizeof five);
    CHECK(VirtualProtect(p + 0x1000, 0x1000, PAGE_READWRITE, &old));
    mode = 3; stops = 0;
    CHECK(((int (*)(void))(p + 0xFFE))() == 0x12345678 && stops == 1 && fault_kind == 8 && fault_at == (ULONG_PTR)p + 0x1000);
    // The parity flag goes over the handler: xor eax, eax; mov al, 1; add al, 2 sets it; jp to the next page, where a jp must be taken.
    static const BYTE parity[] = { 0x31, 0xC0, 0xB0, 0x01, 0x04, 0x02, 0x7A, 0x00 }, after[] = { 0x7A, 0x03, 0x31, 0xC0, 0xC3, 0xB0, 0x2A, 0xC3 };
    memcpy(p + 0x2000 - sizeof parity, parity, sizeof parity);
    memcpy(p + 0x2000, after, sizeof after);
    CHECK(VirtualProtect(p + 0x2000, 0x1000, PAGE_READWRITE, &old));
    stops = 0;
    CHECK(((int (*)(void))(p + 0x2000 - sizeof parity))() == 42 && stops == 1 && fault_at == (ULONG_PTR)p + 0x2000);
    // A call of nothing.
    mode = 4;
    int (*volatile nothing)(void) = 0;
    CHECK(nothing() == 77 && where == 0 && fault_kind == 8 && fault_at == 0);

#ifdef _WIN64
    led();
#endif

    // The speed, by the clock, CPUID and the registry.
    unsigned a, b, cc, d, text[9] = { 0 };
    LARGE_INTEGER f, one, two;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&one);
    unsigned long long from = __builtin_ia32_rdtsc();
    Sleep(200);
    QueryPerformanceCounter(&two);
    double measured = (double)(__builtin_ia32_rdtsc() - from) / ((double)(two.QuadPart - one.QuadPart) / f.QuadPart) / 1e6;
    DWORD mhz = 0, size = 4;
    CHECK(!RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz", RRF_RT_REG_DWORD, 0, &mhz, &size));
    CHECK(mhz > measured * 0.98 && mhz < measured * 1.02);
    for (unsigned i = 0; i < 2; i++) __cpuid(0x80000002 + i, text[4 * i], text[4 * i + 1], text[4 * i + 2], text[4 * i + 3]);
    __cpuid(0, a, b, cc, d);
    printf("  %.0f MHz measured, %lu in the registry, \"%s\"\n", measured, mhz, (char *)text);
    // A processor that doesn't tell it has zeros there.
    if (a >= 0x16) {
        __cpuid(0x16, a, b, cc, d);
        CHECK((a & 0xFFFF) == mhz);
        __cpuid(0x15, a, b, cc, d);
        CHECK(a && (double)cc * b / a / 1e6 > mhz * 0.98 && (double)cc * b / a / 1e6 < mhz * 1.02);
    }
    printf("done, %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
