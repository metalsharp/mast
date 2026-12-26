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
static volatile int told_of;
static volatile DWORD told_code;
static void told(EXCEPTION_RECORD *r, CONTEXT *c) { told_of++; told_code = c->Rip == (DWORD64)r->ExceptionAddress ? r->ExceptionCode : 0; }
static void led(void) {
    unsigned char kept[32], *at = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "KiUserExceptionDispatcher");
    DWORD was;
    CHECK(at != 0);
    if (!at) return;
    // Its first instructions load a function of the program's from a place in ntdll, which sees each exception too.
    CHECK(at[0] == 0xFC && at[1] == 0x48 && at[2] == 0x8B && at[3] == 0x05);
    void **place = (void **)(at + 8 + *(int *)(at + 4));
    CHECK(*place == 0 && VirtualProtect(place, 8, PAGE_READWRITE, &was));
    *place = (void *)told;
    mode = 2;
    __asm__ volatile("int3");
    CHECK(told_of == 1 && told_code == EXCEPTION_BREAKPOINT);
    *place = 0;
    memcpy(kept, at, 32); old_way = 0;
    // What is behind that load goes on in any case.
    for (int i = 0; i < 64 && !old_way; i++) if (!memcmp(at + i, "\x4C\x8B\xD1", 3)) old_way = at + i;
    CHECK(old_way != 0);
    if (!old_way) return;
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

#ifdef _WIN64
// ProcessInstrumentationCallback: a program goes on there after each system service, with the address behind its `syscall` in R10.
// Such code calls RtlCaptureContext, which leaves every register as it was, and goes on by the CONTEXT that it made.
static volatile LONG seen_services;
static CONTEXT kept_context __attribute__((aligned(16)));
static unsigned long long after[4];
extern char every_service[];
__attribute__((used)) static void service_seen(void) { seen_services++; }
__asm__(".text\nevery_service:\n push %rax\n push %r10\n pushfq\n sub $0x28, %rsp\n call service_seen\n add $0x28, %rsp\n popfq\n pop %r10\n pop %rax\n jmp *%r10\n");
static void services(void) {
    memset(&kept_context, 0xCC, sizeof kept_context);
    unsigned long long a = 0x1122334455667788, b = 0x99AABBCCDDEEFF00, c = (unsigned long long)&kept_context, d = 0x0123456789ABCDEF;
    void (*capture)(CONTEXT *) = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlCaptureContext");
    __asm__ volatile("mov %5, %%rax\n mov %6, %%r10\n mov %7, %%rcx\n mov %8, %%r11\n sub $0x28, %%rsp\n call *%4\n add $0x28, %%rsp\n mov %%rax, %0\n mov %%r10, %1\n mov %%rcx, %2\n mov %%r11, %3\n"
        : "=m"(after[0]), "=m"(after[1]), "=m"(after[2]), "=m"(after[3]) : "S"(capture), "m"(a), "m"(b), "m"(c), "m"(d) : "rax", "rcx", "r10", "r11", "memory", "cc");
    CHECK(after[0] == a && after[1] == b && after[2] == c && after[3] == d);
    CHECK(kept_context.Rax == a && kept_context.R10 == b && kept_context.Rcx == c && kept_context.R11 == d);
    CHECK((kept_context.ContextFlags & CONTEXT_FULL) == CONTEXT_FULL && (kept_context.ContextFlags & 0x10) == 0 && kept_context.SegCs == 0x33 && kept_context.MxCsr == 0x1F80);
    // What was in the memory of a CONTEXT makes no breakpoints of the thread that goes on by it.
    static CONTEXT there __attribute__((aligned(16)));
    static volatile int again;
    void (*back)(CONTEXT *, void *) = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlRestoreContext");
    memset(&there, 0xFF, sizeof there);
    capture(&there);
    if (!again++) back(&there, 0);
    CONTEXT now = {0};
    now.ContextFlags = 0x100010;
    CHECK(again == 2 && GetThreadContext(GetCurrentThread(), &now) && now.Dr0 != ~0ull && (now.Dr7 & 0xFF) == 0);
    LONG (NTAPI *set)(HANDLE, int, void *, ULONG) = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtSetInformationProcess");
    struct { ULONG version, reserved; void *callback; } on = {0, 0, every_service}, off = {0, 0, 0};
    CHECK(set(GetCurrentProcess(), 40, &on, sizeof on) == 0);
    // A breakpoint and what goes on after it come by services too, and by functions of Mast's that have no name.
    mode = 4;
    int (*volatile none)(void) = 0;
    CHECK(none() == 77);
    HANDLE h = CreateEventA(0, 0, 1, 0);
    CHECK(h && WaitForSingleObject(h, 1000) == 0);
    LONG (NTAPI *yield)(void) = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtYieldExecution");
    LONG had = seen_services;
    yield();
    CHECK(seen_services == had + 1);
    CHECK(set(GetCurrentProcess(), 40, &off, sizeof off) == 0);
}
#endif

// What a program finds that looks through the exports of a DLL by itself and knows no forwarders.
static void *found(const char *dll, const char *name) {
    char *base = (char *)GetModuleHandleA(dll);
    IMAGE_NT_HEADERS *head = (void *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY *at = &head->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    IMAGE_EXPORT_DIRECTORY *e = (void *)(base + at->VirtualAddress);
    DWORD *names = (void *)(base + e->AddressOfNames), *places = (void *)(base + e->AddressOfFunctions);
    WORD *numbers = (void *)(base + e->AddressOfNameOrdinals);
    for (DWORD i = 0; i < e->NumberOfNames; i++) {
        if (strcmp(base + names[i], name)) continue;
        DWORD place = places[numbers[i]];
        return place >= at->VirtualAddress && place < at->VirtualAddress + at->Size ? 0 : base + place;
    }
    return 0;
}
static void own_loader(void) {
    static const char *const names[] = { "RtlCaptureContext", "RtlLookupFunctionEntry", "RtlVirtualUnwind", "RtlUnwindEx", "RtlUnwind", "RtlPcToFileHeader",
        "RtlRaiseException", "RtlRestoreContext", "RtlCaptureStackBackTrace", "RtlAddFunctionTable", "RtlDeleteFunctionTable", "RtlCompareMemory" };
    for (int i = 0; i < 12; i++) {
        if (sizeof(void *) == 4 && !GetProcAddress(GetModuleHandleA("ntdll.dll"), names[i])) continue;
        CHECK(found("kernel32.dll", names[i]) && found("kernel32.dll", names[i]) == (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), names[i]));
        CHECK(found("kernelbase.dll", names[i]) != 0);
    }
    void *base = 0;
    void *(WINAPI *file)(void *, void **) = (void *)found("kernel32.dll", "RtlPcToFileHeader");
    CHECK(file && file((void *)own_loader, &base) == (void *)GetModuleHandleA(0) && base == (void *)GetModuleHandleA(0));
#ifdef __x86_64__
    // The unwinder by that way: from the depths of a function back to its middle.
    void (WINAPI *unwind)(void *, void *, EXCEPTION_RECORD *, void *, CONTEXT *, void *) = (void *)found("kernel32.dll", "RtlUnwindEx");
    RUNTIME_FUNCTION *(WINAPI *entry)(DWORD64, DWORD64 *, void *) = (void *)found("kernel32.dll", "RtlLookupFunctionEntry");
    DWORD64 image = 0;
    CHECK(entry && entry((DWORD64)own_loader, &image, 0) && image == (DWORD64)GetModuleHandleA(0));
    static CONTEXT here, scratch;
    static volatile int back;
    RtlCaptureContext(&here);
    if (!back++) unwind((void *)here.Rsp, (void *)here.Rip, 0, (void *)7, &scratch, 0);
    CHECK(back == 2);
#endif
}
int main(void) {
    own_loader();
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
    services();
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
    // Above the highest one of an Intel processor there is what the highest basic one has. SDM 2, CPUID.
    __cpuid(0, a, b, cc, d);
    if (b == 0x756E6547) {
        unsigned high[4], beyond[] = { a + 1, 0x40000000, 0x80001000 };
        __cpuid_count(a, 0, high[0], high[1], high[2], high[3]);
        for (int i = 0; i < 3; i++) { __cpuid_count(beyond[i], 0, a, b, cc, d); CHECK(a == high[0] && b == high[1] && cc == high[2] && d == high[3]); }
    }
    printf("done, %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
