// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The functions that ARM64EC code calls without leaving for x86-64 code, see mast_ec_call in host/ec.s: what they do, that a function
// which somebody changed runs as it is now, and that they are faster than those that leave. With the argument `speed` it says how long each
// takes, and some that do leave.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(what, ok) do { if (!(ok)) { printf("wrong: %s\n", what); failed++; } } while (0)
static SRWLOCK lock = SRWLOCK_INIT;
static long long shared;
static DWORD WINAPI adds(void *own) {
    *(DWORD *)own = GetCurrentThreadId();
    SetLastError(*(DWORD *)own);
    for (int i = 0; i < 200000; i++) { AcquireSRWLockExclusive(&lock); shared++; ReleaseSRWLockExclusive(&lock); }
    return GetLastError();
}
static volatile LONG inside;
static DWORD WINAPI waits(void *u) { (void)u; AcquireSRWLockExclusive(&lock); InterlockedIncrement(&inside); ReleaseSRWLockExclusive(&lock); return 0; }
static volatile LONG stop, runs;
static DWORD WINAPI reads(void *u) { (void)u; LARGE_INTEGER q; while (!stop) { QueryPerformanceCounter(&q); runs = 1; } return 0; }

// The functions for memory by their addresses, as a compiler has some of its own.
static void *(*volatile copy)(void *, const void *, size_t), *(*volatile move)(void *, const void *, size_t), *(*volatile fill)(void *, int, size_t);
static int (*volatile compare)(const void *, const void *, size_t);
static unsigned char from[70000], to[70000];
static DWORD WINAPI copies(void *u) {
    (void)u;
    // Each round has another value everywhere, so what a stop breaks shows.
    for (int i = 0; !stop; i++) {
        runs = 1;
        size_t n = i % 3 ? 65536 : (size_t)(i % 600);
        fill(from, i, n); copy(to + 7, from, n);
        CHECK("a copy in a thread that is stopped", !compare(to + 7, from, n) && (!n || (to[7] == (unsigned char)i && to[6 + n] == (unsigned char)i)));
    }
    return 0;
}
static volatile LONG refusals;
static LONG CALLBACK opens(EXCEPTION_POINTERS *e) {
    DWORD was;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    InterlockedIncrement(&refusals);
    return VirtualProtect((void *)e->ExceptionRecord->ExceptionInformation[1], 1, PAGE_READWRITE, &was) ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}
static void memory(void) {
    HMODULE library = LoadLibraryA("msvcrt.dll");
    copy = (void *)GetProcAddress(library, "memcpy"); move = (void *)GetProcAddress(library, "memmove");
    fill = (void *)GetProcAddress(library, "memset"); compare = (void *)GetProcAddress(library, "memcmp");
    for (int i = 0; i < 1000; i++) from[i] = (unsigned char)(i * 7 + i / 256);
    for (size_t n = 0; n < 300; n++) {
        fill(to, 0xA5, 1000); CHECK("memcpy's result", copy(to + 3, from + 5, n) == to + 3);
        int good = to[2] == 0xA5 && to[3 + n] == 0xA5;
        for (size_t i = 0; i < n; i++) good &= to[3 + i] == from[5 + i];
        CHECK("memcpy", good && !compare(to + 3, from + 5, n));
        if (n) { to[2 + n] ^= 1; CHECK("memcmp", (compare(to + 3, from + 5, n) < 0) == (to[2 + n] < from[4 + n]) && compare(to + 3, from + 5, n) == -compare(from + 5, to + 3, n)); }
        // Places that overlap, both ways.
        for (int by = -20; by <= 20; by += 5) {
            copy(to, from, 1000); move(to + 400 + by, to + 400, n);
            good = 1;
            for (int i = 0; i < 1000; i++) good &= to[i] == (i >= 400 + by && i < 400 + by + (int)n ? from[i - by] : from[i]);
            CHECK("memmove", good);
        }
    }
    // The program sees where memory refused, lets it have it, and the copy is whole.
    unsigned char *pages = VirtualAlloc(NULL, 0x3000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); DWORD was;
    PVOID handler = AddVectoredExceptionHandler(1, opens);
    VirtualProtect(pages + 0x1000, 0x1000, PAGE_READONLY, &was);
    copy(pages + 0xF00, from, 900); CHECK("a copy into memory that is only for reading", refusals == 1 && !compare(pages + 0xF00, from, 900));
    VirtualProtect(pages + 0x1000, 0x1000, PAGE_NOACCESS, &was);
    CHECK("comparing with memory that isn't for reading", !compare(pages + 0xF00, from, 900) && refusals == 2);
    VirtualProtect(pages + 0x1000, 0x1000, PAGE_READONLY, &was);
    fill(pages + 0xFF8, 9, 16); CHECK("filling such", refusals == 3 && pages[0x1007] == 9 && pages[0xFF8] == 9);
    RemoveVectoredExceptionHandler(handler); VirtualFree(pages, 0, MEM_RELEASE);
}

// Each of the four beside its own x86-64 code: a copy of that behind a `nop` is no function that mast_ec_call knows, so it runs translated.
// Any lengths, places and bytes, also where they overlap, and all of the memory around has to be the same.
static unsigned next(void) { static unsigned long long x = 88172645463325252ull; x ^= x << 13; x ^= x >> 7; x ^= x << 17; return (unsigned)(x >> 16); }
static void originals(void) {
    unsigned char *code = VirtualAlloc(NULL, 0x4000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    void *all[4] = { (void *)copy, (void *)move, (void *)fill, (void *)compare };
    for (int i = 0; i < 4; i++) { code[i * 0x1000] = 0x90; memcpy(code + i * 0x1000 + 1, all[i], 512); }
    FlushInstructionCache(GetCurrentProcess(), code, 0x4000);
    void *(*volatile copy1)(void *, const void *, size_t) = (void *)code, *(*volatile move1)(void *, const void *, size_t) = (void *)(code + 0x1000), *(*volatile fill1)(void *, int, size_t) = (void *)(code + 0x2000);
    int (*volatile compare1)(const void *, const void *, size_t) = (void *)(code + 0x3000);
    static unsigned char one[3000], two[3000];
    for (int round = 0; round < 200000; round++) {
        size_t n = next() % (round % 8 ? 80 : 1100), a = 8 + next() % 1000, b = 8 + next() % 1000; int value = (int)next(), kind = next() % 4;
        if (!(round & 63)) for (int i = 0; i < 3000; i++) one[i] = two[i] = (unsigned char)(next() % 3);
        if (kind == 3) {
            if (round & 4) { move1(one + a, one + b, n); if (n) one[a + next() % n] ^= 1; move1(two, one, 3000); }
            CHECK("memcmp beside its x86-64 code", compare(one + a, one + b, n) == compare1(one + a, one + b, n));
            continue;
        }
        void *is = kind == 0 ? copy(one + a, one + b, n) : kind == 1 ? move(one + a, one + b, n) : fill(one + a, value, n), *was = kind == 0 ? copy1(two + a, two + b, n) : kind == 1 ? move1(two + a, two + b, n) : fill1(two + a, value, n);
        CHECK("a function for memory beside its x86-64 code", is == one + a && was == two + a && !compare1(one, two, 3000));
    }
    VirtualFree(code, 0, MEM_RELEASE);
}

// A program that writes x86-64 code and doesn't say so, as x86-64 needs no more than that.
static void written_code(void) {
    static const unsigned char first[6] = { 0xB8, 1, 0, 0, 0, 0xC3 }, second[6] = { 0xB8, 2, 0, 0, 0, 0xC3 };
    unsigned char *code = VirtualAlloc(NULL, 0x3000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); int (*volatile run)(void) = (void *)(code + 0x1800);
    copy(code + 0x1800, first, 6); CHECK("code that a program wrote", run() == 1);
    copy(code + 0x1800, second, 6); CHECK("other code in its place", run() == 2);
    // In the middle of many bytes.
    for (int i = 0; i < 0x3000; i += 6) copy(from + i, first, 6);
    copy(code, from, 0x3000); CHECK("a copy over code", run() == 1);
    fill(code + 0x1801, 0, 4); CHECK("filling over code", run() == 0);
    VirtualFree(code, 0, MEM_RELEASE);
}
// What a thread has a breakpoint of its debug registers on stops it.
static volatile LONG broke;
static LONG CALLBACK breaks(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    InterlockedIncrement(&broke); e->ContextRecord->Dr7 = 0; e->ContextRecord->ContextFlags |= CONTEXT_DEBUG_REGISTERS;
    return EXCEPTION_CONTINUE_EXECUTION;
}
static volatile LONG go;
static DWORD WINAPI breaker(void *u) { (void)u; while (!go) Sleep(1); copy(to, from, 16); return 0; }
static void breakpoints(void) {
    PVOID handler = AddVectoredExceptionHandler(1, breaks);
    HANDLE thread = CreateThread(NULL, 0, breaker, NULL, 0, NULL); Sleep(20); SuspendThread(thread);
    CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_DEBUG_REGISTERS; GetThreadContext(thread, &c);
    c.Dr0 = (DWORD64)(void *)copy; c.Dr7 = 1; c.ContextFlags = CONTEXT_DEBUG_REGISTERS; CHECK("debug registers", SetThreadContext(thread, &c));
    ResumeThread(thread); go = 1; CHECK("a thread with a breakpoint ends", WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);
    CHECK("a breakpoint of the debug registers", broke == 1);
    CloseHandle(thread); RemoveVectoredExceptionHandler(handler);
}

// The best of five rounds, in nanoseconds, so that what else the Mac does counts little.
static double now(void) { LARGE_INTEGER c, f; QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f); return (double)c.QuadPart * 1e9 / (double)f.QuadPart; }
#define TIME(what) ({ double best = 1e9; for (int round = 0; round < 5; round++) { double began = now(); for (int i = 0; i < 100000; i++) { what; } double each = (now() - began) / 100000; if (each < best) best = each; } best; })
static volatile DWORD sink;

// Those that don't leave have to be much faster than one that does, or mast_ec_call doesn't know them any more.
static void quick(int show) {
    LARGE_INTEGER q; SRWLOCK own = SRWLOCK_INIT;
    double leaves = TIME(sink += GetCurrentProcessId());
    struct { const char *name; double took; int calls; } all[] = {
        { "GetCurrentThreadId", TIME(sink += GetCurrentThreadId()), 1 },
        { "GetLastError", TIME(sink += GetLastError()), 1 },
        { "SetLastError", TIME(SetLastError(i)), 1 },
        { "QueryPerformanceCounter", TIME(QueryPerformanceCounter(&q)), 1 },
        { "memcpy, 16 bytes", TIME(copy(to, from, 16)), 1 },
        { "memcpy, 256 bytes", TIME(copy(to, from, 256)), 1 },
        { "memset, 64 bytes", TIME(fill(to, 0, 64)), 1 },
        { "memcmp, 16 bytes", TIME(sink += compare(to, to + 16, 16)), 1 },
        { "an SRW lock, taken and given back", TIME(AcquireSRWLockExclusive(&own); ReleaseSRWLockExclusive(&own)), 2 },
    };
    if (show) printf("GetCurrentProcessId, which leaves: %.1f ns\n", leaves);
    for (unsigned i = 0; i < sizeof all / sizeof *all; i++) {
        if (show) printf("%s: %.1f ns\n", all[i].name, all[i].took);
        if (all[i].took > leaves * all[i].calls / 2) { printf("wrong: %s takes %.1f ns, and a call that leaves %.1f\n", all[i].name, all[i].took, leaves); failed++; }
    }
}
// Others that programs call all the time, which do leave.
static void others(void) {
    HANDLE heap = GetProcessHeap(), event = CreateEventW(NULL, FALSE, FALSE, NULL); DWORD slot = TlsAlloc(); CRITICAL_SECTION section; MEMORY_BASIC_INFORMATION about; SRWLOCK own = SRWLOCK_INIT;
    InitializeCriticalSection(&section); TlsSetValue(slot, &slot);
    printf("HeapAlloc and HeapFree, 256 bytes: %.1f ns\n", TIME(HeapFree(heap, 0, HeapAlloc(heap, 0, 256))));
    printf("TlsGetValue: %.1f ns\n", TIME(sink += TlsGetValue(slot) != NULL));
    printf("a critical section, entered and left: %.1f ns\n", TIME(EnterCriticalSection(&section); LeaveCriticalSection(&section)));
    printf("an SRW lock, shared: %.1f ns\n", TIME(AcquireSRWLockShared(&own); ReleaseSRWLockShared(&own)));
    printf("SetEvent and WaitForSingleObject: %.1f ns\n", TIME(SetEvent(event); WaitForSingleObject(event, 0)));
    printf("GetTickCount64: %.1f ns\n", TIME(sink += (DWORD)GetTickCount64()));
    printf("VirtualQuery: %.1f ns\n", TIME(VirtualQuery(&own, &about, sizeof about)));
    DeleteCriticalSection(&section); TlsFree(slot); CloseHandle(event);
}

int main(int count, char **arguments) {
    setvbuf(stdout, NULL, _IONBF, 0);
    HANDLE threads[8]; DWORD own[8], ids[8], codes[8];
    for (int i = 0; i < 8; i++) threads[i] = CreateThread(NULL, 0, adds, &own[i], 0, &ids[i]);
    WaitForMultipleObjects(8, threads, TRUE, INFINITE);
    for (int i = 0; i < 8; i++) { GetExitCodeThread(threads[i], &codes[i]); CHECK("a thread's number and its last error", own[i] == ids[i] && codes[i] == ids[i]); CloseHandle(threads[i]); }
    CHECK("eight threads and a lock", shared == 8 * 200000);

    // A thread that sleeps for the lock is woken by who gives it back.
    AcquireSRWLockExclusive(&lock);
    HANDLE thread = CreateThread(NULL, 0, waits, NULL, 0, NULL);
    Sleep(100);
    CHECK("a lock that is taken", !inside && !TryAcquireSRWLockExclusive(&lock));
    ReleaseSRWLockExclusive(&lock);
    CHECK("a thread that waited", WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0 && inside == 1);

    LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    ULONGLONG ticks = GetTickCount64(); int back = 0;
    for (b = a; GetTickCount64() - ticks < 200;) { LARGE_INTEGER c; CHECK("the counter's result", QueryPerformanceCounter(&c)); back += c.QuadPart < b.QuadPart; b = c; }
    double seconds = (double)(b.QuadPart - a.QuadPart) / (double)f.QuadPart;
    CHECK("the counter goes on", !back);
    CHECK("as fast as the other clock", seconds > 0.15 && seconds < 0.3);

    // A thread that does nothing but call one of them can be stopped, seen, and go on.
    thread = CreateThread(NULL, 0, reads, NULL, 0, NULL);
    while (!runs) Sleep(1);
    for (int i = 0; i < 200; i++) {
        CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
        DWORD before = SuspendThread(thread); BOOL seen = GetThreadContext(thread, &c);
        CHECK("a thread that reads the counter is stopped", before == 0 && seen && c.Rip);
        if (before || !seen || !c.Rip) printf("  %d: before %lx, seen %d, error %lu, rip %llx\n", i, before, seen, GetLastError(), c.Rip);
        CHECK("and goes on", ResumeThread(thread) == 1);
    }
    stop = 1;
    CHECK("and ends", WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);
    memory();
    originals();
    written_code();
    breakpoints();
    int nowhere = 0;
    stop = runs = 0;
    thread = CreateThread(NULL, 0, copies, NULL, 0, NULL);
    while (!runs) Sleep(1);
    for (int i = 0; i < 300; i++) {
        CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL | CONTEXT_FLOATING_POINT;
        CHECK("a thread that copies is stopped", SuspendThread(thread) != (DWORD)-1 && GetThreadContext(thread, &c) && c.Rip);
        // Whoever looks at it finds it in one of the program's DLLs or in the program, from where its callers can be found.
        HMODULE where; if (!GetModuleHandleExA(6, (const char *)c.Rip, &where)) nowhere++;
        CHECK("and goes on", ResumeThread(thread) == 1);
    }
    if (nowhere > 30) { printf("wrong: a stopped copy is nowhere, %d of 300 times\n", nowhere); failed++; }
    stop = 1;
    CHECK("and ends", WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);

    // Somebody puts `mov eax, 4711; ret` in place of a function, as overlays do with a jump.
    typedef DWORD (WINAPI *Id)(void);
    unsigned char *code = (unsigned char *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetCurrentThreadId"), before[6];
    static const unsigned char instead[6] = { 0xB8, 0x67, 0x12, 0, 0, 0xC3 };
    DWORD was, now = GetCurrentThreadId();
    CHECK("its memory", VirtualProtect(code, 6, PAGE_EXECUTE_READWRITE, &was));
    memcpy(before, code, 6); memcpy(code, instead, 6); FlushInstructionCache(GetCurrentProcess(), code, 6);
    CHECK("a function that somebody changed", ((Id)(void *)code)() == 4711);
    memcpy(code, before, 6); FlushInstructionCache(GetCurrentProcess(), code, 6); VirtualProtect(code, 6, was, &was);
    CHECK("and as it was", ((Id)(void *)code)() == now);

    int show = count > 1 && !strcmp(arguments[1], "speed");
    quick(show);
    if (show) others();
    printf("%d wrong\n", failed);
    return failed;
}
