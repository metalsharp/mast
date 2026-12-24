// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What an ARM64 program meets that no x86 one does: its own calling convention, exceptions, and code that runs as it is.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed, passed;
#define CHECK(what) do { if (what) passed++; else { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)
#define PART(name) do { if (getenv("ARM_PARTS")) printf("-- %s\n", name); fflush(stdout); } while (0)

// Callbacks.
static int order(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int nested(const void *a, const void *b) {
    int x[3] = { 3, 1, 2 };
    qsort(x, 3, sizeof *x, order);
    return x[0] == 1 && x[2] == 3 ? order(a, b) : 0;
}
static LRESULT CALLBACK window(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_USER) return w * 100 + l;
    return DefWindowProcW(h, m, w, l);
}
static void callbacks(void) {
    PART("callbacks");
    int a[200];
    for (int i = 0; i < 200; i++) a[i] = (i * 7919) % 1009;
    double keeps = a[3] * 0.5;
    qsort(a, 200, sizeof *a, nested);
    int good = 1;
    for (int i = 1; i < 200; i++) if (a[i - 1] > a[i]) good = 0;
    CHECK(good);
    CHECK(keeps == ((3 * 7919) % 1009) * 0.5);
    WNDCLASSW c = { .lpfnWndProc = window, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"arm" };
    CHECK(RegisterClassW(&c));
    HWND h = CreateWindowExW(0, L"arm", L"title", WS_OVERLAPPEDWINDOW, 1, 2, 300, 200, HWND_MESSAGE, NULL, c.hInstance, NULL);
    CHECK(h != NULL);
    CHECK(SendMessageW(h, WM_USER, 12, 34) == 1234);
    CHECK(DestroyWindow(h));
}

// Real numbers among the arguments, which go by a count of their own.
static void numbers(void) {
    PART("numbers");
    char text[200];
    snprintf(text, sizeof text, "%d %.2f %s %.1f %lld %.3f %d %.1f %d %.1f", 1, 2.25, "x", 3.5, 4LL, 5.125, 6, 7.5, 8, 9.5);
    CHECK(!strcmp(text, "1 2.25 x 3.5 4 5.125 6 7.5 8 9.5"));
    double (*volatile power)(double, double) = pow;
    double (*volatile scale)(double, int) = ldexp;
    float (*volatile rest)(float, float) = fmodf;
    double (*volatile apart)(double, int *) = frexp;
    int e;
    CHECK(power(2, 10) == 1024);
    CHECK(scale(1.5, 4) == 24);
    CHECK(rest(7.5f, 2) == 1.5f);
    CHECK(apart(24, &e) == 0.75 && e == 5);
    CHECK(strtod("12.5e1", NULL) == 125);
    CHECK(sscanf("3.5 7", "%lf %d", &(double){0}, &e) == 2 && e == 7);
}

// Threads.
static volatile LONG count, stop, spins;
static DWORD WINAPI adds(void *p) { for (int i = 0; i < 20000; i++) InterlockedIncrement(&count); return (DWORD)(ULONG_PTR)p; }
static DWORD WINAPI spin(void *p) { while (!stop) spins++; return 5; }
static __thread int own = 11;
static DWORD WINAPI local(void *p) { int before = own; own = 22; *(int *)p = before; return own; }
static void threads(void) {
    PART("threads");
    HANDLE h[8];
    DWORD code, sum = 0;
    for (int i = 0; i < 8; i++) h[i] = CreateThread(NULL, 0, adds, (void *)(ULONG_PTR)(i + 1), 0, NULL);
    CHECK(WaitForMultipleObjects(8, h, TRUE, 20000) == WAIT_OBJECT_0);
    for (int i = 0; i < 8; i++) { GetExitCodeThread(h[i], &code); sum += code; CloseHandle(h[i]); }
    CHECK(count == 160000 && sum == 36);
    int seen = 0;
    h[0] = CreateThread(NULL, 0, local, &seen, 0, &code);
    WaitForSingleObject(h[0], 5000);
    GetExitCodeThread(h[0], &code);
    CHECK(seen == 11 && code == 22 && own == 11);
    CloseHandle(h[0]);

    // One that never calls anything stops all the same, and goes on as if nothing had been.
    h[0] = CreateThread(NULL, 0, spin, NULL, 0, NULL);
    while (!spins) Sleep(1);
    for (int i = 0; i < 200; i++) {
        CHECK(SuspendThread(h[0]) == 0);
        CONTEXT c = { .ContextFlags = CONTEXT_FULL };
        CHECK(GetThreadContext(h[0], &c));
        LONG before = spins;
        for (volatile int k = 0; k < 2000; k++) { }
        CHECK(spins == before);
        CHECK(c.Sp != 0 && !(c.Sp & 15) && c.Pc >= (ULONG_PTR)GetModuleHandleW(NULL));
        if (i % 2) CHECK(SetThreadContext(h[0], &c));
        CHECK(ResumeThread(h[0]) == 1);
    }
    LONG before = spins;
    Sleep(5);
    CHECK(spins != before);
    stop = 1;
    CHECK(WaitForSingleObject(h[0], 5000) == WAIT_OBJECT_0);
    GetExitCodeThread(h[0], &code);
    CHECK(code == 5);
    CloseHandle(h[0]);
    stop = 0; spins = 0;
    h[0] = CreateThread(NULL, 0, spin, NULL, 0, NULL);
    while (!spins) Sleep(1);
    CHECK(TerminateThread(h[0], 9) && WaitForSingleObject(h[0], 5000) == WAIT_OBJECT_0);
    CloseHandle(h[0]);
    // One that waits in a call, whose result is still to come.
    HANDLE e = CreateEventW(NULL, FALSE, FALSE, NULL);
    h[0] = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)(void *)WaitForSingleObject, e, CREATE_SUSPENDED, NULL);
    CloseHandle(h[0]);
}

// Exceptions that a vectored handler puts right.
static volatile DWORD told;
static LONG CALLBACK mends(EXCEPTION_POINTERS *p) {
    told = p->ExceptionRecord->ExceptionCode;
    if (told == EXCEPTION_ACCESS_VIOLATION && p->ExceptionRecord->ExceptionInformation[1] == 0x18) {
        p->ContextRecord->Pc += 4;
        p->ContextRecord->X[0] = 77;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (told == EXCEPTION_BREAKPOINT || told == EXCEPTION_ILLEGAL_INSTRUCTION) { p->ContextRecord->Pc += 4; return EXCEPTION_CONTINUE_EXECUTION; }
    if (told == 0x02345678) return EXCEPTION_CONTINUE_EXECUTION;
    return EXCEPTION_CONTINUE_SEARCH;
}
static void vectored(void) {
    PART("vectored");
    void *h = AddVectoredExceptionHandler(1, mends);
    register long long x0 __asm__("x0") = 0x10;
    register double d3 __asm__("d3") = 2.5;
    __asm__ volatile("ldr x0, [x0, #8]" : "+r"(x0), "+w"(d3));
    long long got = x0;
    double kept = d3;
    CHECK(got == 77 && kept == 2.5 && told == EXCEPTION_ACCESS_VIOLATION);
    __asm__ volatile("brk #0xF000");
    CHECK(told == EXCEPTION_BREAKPOINT);
    __asm__ volatile(".word 0");
    CHECK(told == EXCEPTION_ILLEGAL_INSTRUCTION);
    RaiseException(0x02345678, 0, 0, NULL);
    CHECK(told == 0x02345678);
    unsigned long long cycles, later;
    __asm__ volatile("mrs %0, pmccntr_el0" : "=r"(cycles));
    for (volatile int i = 0; i < 100000; i++) { }
    __asm__ volatile("mrs %0, pmccntr_el0" : "=r"(later));
    CHECK(later > cycles);
    RemoveVectoredExceptionHandler(h);
}

// setjmp, and a jump out of a callback.
static jmp_buf back;
static int leaves(const void *a, const void *b) { longjmp(back, 6); }
static void jumps(void) {
    PART("jumps");
    volatile int times = 0;
    int r = setjmp(back);
    if (!r) { times = 1; int a[4] = { 4, 3, 2, 1 }; qsort(a, 4, sizeof *a, leaves); }
    CHECK(r == 6 && times == 1);
}

// Fibers.
static void *first, *second;
static double fiber_sum;
static void CALLBACK fiber(void *p) {
    double x = 0.25;
    for (int i = 0; i < 100; i++) { fiber_sum += x; x += 1; SwitchToFiber(first); }
}
static void fibers(void) {
    PART("fibers");
    first = ConvertThreadToFiber(NULL);
    second = CreateFiber(0, fiber, NULL);
    double mine = 1.5;
    for (int i = 0; i < 50; i++) { SwitchToFiber(second); mine *= 1.01; }
    CHECK(fiber_sum == 50 * 0.25 + 49 * 50 / 2);
    CHECK(fabs(mine - 1.5 * pow(1.01, 50)) < 1e-9);
    DeleteFiber(second);
    CHECK(ConvertFiberToThread());
}

// Code that a program makes: in pages it writes first, in pages with both rights, and changed again.
typedef int (*Two)(int, int);
static void codes(void) {
    PART("codes");
    unsigned add[] = { 0x0B010000, 0xD65F03C0 }, sub[] = { 0x4B010000, 0xD65F03C0 };
    void *p = VirtualAlloc(NULL, 8192, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    DWORD old;
    memcpy(p, add, sizeof add);
    CHECK(VirtualProtect(p, 8192, PAGE_EXECUTE_READ, &old) && old == PAGE_READWRITE);
    FlushInstructionCache(GetCurrentProcess(), p, 8);
    CHECK(((Two)p)(40, 2) == 42);
    CHECK(VirtualProtect(p, 8192, PAGE_READWRITE, &old) && old == PAGE_EXECUTE_READ);
    memcpy(p, sub, sizeof sub);
    CHECK(VirtualProtect(p, 8192, PAGE_EXECUTE_READ, &old));
    FlushInstructionCache(GetCurrentProcess(), p, 8);
    CHECK(((Two)p)(40, 2) == 38);
    VirtualFree(p, 0, MEM_RELEASE);
    p = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    int good = 1;
    for (int i = 0; i < 500; i++) {
        memcpy(p, i % 2 ? add : sub, sizeof add);
        FlushInstructionCache(GetCurrentProcess(), p, 8);
        if (((Two)p)(40, 2) != (i % 2 ? 42 : 38)) good = 0;
    }
    CHECK(good);
    // It writes to its own page: str w1, [x0]; ldr w0, [x0]; ret
    unsigned self[] = { 0xB9000001, 0xB9400000, 0xD65F03C0 };
    memcpy(p, self, sizeof self);
    FlushInstructionCache(GetCurrentProcess(), p, 12);
    good = 1;
    for (int i = 0; i < 100; i++) if (((int (*)(void *, int))p)((char *)p + 256, i) != i) good = 0;
    CHECK(good);
    VirtualFree(p, 0, MEM_RELEASE);
}

// Memory and the stack.
static __attribute__((noinline)) int deep(int n) { volatile char room[5000]; room[0] = n; return n ? deep(n - 1) + room[0] : 0; }
static __attribute__((noinline)) int wide_frame(int n) { volatile char room[300000]; room[n] = 7; room[299999] = 1; return room[n] + room[299999]; }
static void memory(void) {
    PART("memory");
    CHECK(deep(100) != 0);
    CHECK(wide_frame(5) == 8);
    MEMORY_BASIC_INFORMATION m;
    CHECK(VirtualQuery((void *)memory, &m, sizeof m) && m.Type == MEM_IMAGE && m.Protect == PAGE_EXECUTE_READ);
    const volatile unsigned long long *shared = (void *)0x7FFE0008;
    unsigned long long a = *shared;
    Sleep(20);
    unsigned long long b = *shared;
    CHECK(b - a > 100000 && b - a < 20000000);
    CHECK(IsProcessorFeaturePresent(29) && IsProcessorFeaturePresent(PF_FASTFAIL_AVAILABLE) && !IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE));
    SYSTEM_INFO i;
    GetSystemInfo(&i);
    CHECK(i.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64);
    USHORT own_machine = 1, machine = 0;
    CHECK(IsWow64Process2(GetCurrentProcess(), &own_machine, &machine) && !own_machine && machine == IMAGE_FILE_MACHINE_ARM64);
    CHECK(GetEnvironmentVariableA("PROCESSOR_ARCHITECTURE", (char[20]){0}, 20) == 5);
}

// The way back up the stack.
static __attribute__((noinline)) int trace(void **to) { return CaptureStackBackTrace(0, 20, to, NULL); }
static int walks(const void *a, const void *b) { void *f[20]; *(int *)a = trace(f); return 0; }
static void stacks(void) {
    PART("stacks");
    void *f[20];
    int n = trace(f);
    CHECK(n >= 3);
    int depth[2] = { 0, 0 };
    qsort(depth, 2, sizeof *depth, walks);
    CHECK(depth[0] > n || depth[1] > n);
}

int main(void) {
    callbacks(); numbers(); threads(); vectored(); jumps(); fibers(); codes(); memory(); stacks();
    printf("%d checks passed, %d failed\n", passed, failed);
    return failed != 0;
}
