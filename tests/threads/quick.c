// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What programs do all the time without Windows' kernel: that Mast's own code for it in the DLLs, signatures/guest.s, and the
// runtime agree with each other, with many threads at the same locks, and how long each takes.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <synchapi.h>
#include <realtimeapiset.h>
#include <setupapi.h>

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("quick.c:%d: %s (last error %lu)\n", __LINE__, #x, GetLastError()); } } while (0)
#define THREADS 8

// The locks lie where a program put them, and that may be across 16 bytes, in a packed structure.
static char places[2][256] __attribute__((aligned(16)));
static CRITICAL_SECTION *at_section = (void *)places[0]; static SRWLOCK *at_lock = (void *)places[1];
#define section (*at_section)
#define lock (*at_lock)
static CONDITION_VARIABLE filled = CONDITION_VARIABLE_INIT, emptied = CONDITION_VARIABLE_INIT;
static volatile LONG inside, readers, wrong; static LONG64 plain; static int turns;
static HANDLE go;
static void all(LPTHREAD_START_ROUTINE f) {
    HANDLE t[THREADS];
    go = CreateEventW(NULL, TRUE, FALSE, NULL);
    for (INT_PTR i = 0; i < THREADS; i++) t[i] = CreateThread(NULL, 0, f, (void *)i, 0, NULL);
    SetEvent(go);
    checks++;
    if (WaitForMultipleObjects(THREADS, t, TRUE, 60000) != WAIT_OBJECT_0) { failures++; printf("quick.c: threads are stuck\n"); fflush(stdout); ExitProcess(1); }
    for (int i = 0; i < THREADS; i++) CloseHandle(t[i]);
    CloseHandle(go);
}
static void hold(int n) { if (InterlockedIncrement(&inside) != 1) InterlockedIncrement(&wrong); plain++; for (volatile int i = 0; i < n; i++) ; InterlockedDecrement(&inside); }
static DWORD WINAPI sections(void *me) {
    WaitForSingleObject(go, INFINITE);
    for (int i = 0; i < turns; i++) {
        if (i % 7 == 0) { while (!TryEnterCriticalSection(&section)) SwitchToThread(); } else EnterCriticalSection(&section);
        EnterCriticalSection(&section);
        hold(i % 50 == 0 ? 3000 : 5);
        if (i % 400 == 0 && !me) Sleep(1);
        LeaveCriticalSection(&section);
        LeaveCriticalSection(&section);
    }
    return 0;
}
static DWORD WINAPI slim(void *me) {
    WaitForSingleObject(go, INFINITE);
    for (int i = 0; i < turns; i++) {
        if ((i + (INT_PTR)me) % 3) {
            if (i % 5 == 0) { while (!TryAcquireSRWLockShared(&lock)) SwitchToThread(); } else AcquireSRWLockShared(&lock);
            InterlockedIncrement(&readers);
            if (inside) InterlockedIncrement(&wrong);
            InterlockedDecrement(&readers);
            ReleaseSRWLockShared(&lock);
        } else {
            if (i % 5 == 0) { while (!TryAcquireSRWLockExclusive(&lock)) SwitchToThread(); } else AcquireSRWLockExclusive(&lock);
            if (readers) InterlockedIncrement(&wrong);
            hold(i % 50 == 0 ? 3000 : 5);
            ReleaseSRWLockExclusive(&lock);
        }
    }
    return 0;
}
static int queue, produced, consumed;
static DWORD WINAPI buffer(void *me) {
    WaitForSingleObject(go, INFINITE);
    for (int i = 0; i < turns / 4; i++) {
        if ((INT_PTR)me & 1) {
            EnterCriticalSection(&section);
            while (queue == 4) SleepConditionVariableCS(&emptied, &section, INFINITE);
            queue++; produced++;
            LeaveCriticalSection(&section);
            WakeConditionVariable(&filled);
        } else {
            EnterCriticalSection(&section);
            while (!queue) SleepConditionVariableCS(&filled, &section, INFINITE);
            queue--; consumed++;
            LeaveCriticalSection(&section);
            if (i & 1) WakeConditionVariable(&emptied); else WakeAllConditionVariable(&emptied);
        }
    }
    return 0;
}
static volatile LONG word; static LONG64 under;
static DWORD WINAPI address(void *me) {
    (void)me;
    WaitForSingleObject(go, INFINITE);
    for (int i = 0; i < turns; i++) {
        // The lock that Rust and C++ make of WaitOnAddress: 0 free, 1 taken, 2 with threads that wait.
        LONG c = InterlockedCompareExchange(&word, 1, 0), two = 2;
        if (c) { if (c != 2) c = InterlockedExchange(&word, 2); while (c) { WaitOnAddress(&word, &two, 4, INFINITE); c = InterlockedExchange(&word, 2); } }
        under++;
        if (InterlockedExchange(&word, 0) == 2) WakeByAddressSingle((void *)&word);
    }
    return 0;
}
static LONG once; static BOOL CALLBACK first(INIT_ONCE *o, void *p, void **context) { (void)o; InterlockedIncrement(&once); *context = p; return TRUE; }

static double each(LARGE_INTEGER a, LARGE_INTEGER b, int n) { return (double)(b.QuadPart - a.QuadPart) * 100 / n; }
#define TIME(name, ...) do { LARGE_INTEGER a, b; QueryPerformanceCounter(&a); for (int i = 0; i < 1000000; i++) { __VA_ARGS__; } QueryPerformanceCounter(&b); printf("  %-28s %6.1f ns\n", name, each(a, b, 1000000)); } while (0)

int main(int argc, char **argv) {
    turns = argc > 1 ? atoi(argv[1]) : 20000;
#ifdef _WIN64
    CHECK(GetCurrentThreadId() == ((DWORD *)NtCurrentTeb())[0x48 / 4] && GetCurrentProcessId() == ((DWORD *)NtCurrentTeb())[0x40 / 4]);
#else
    CHECK(GetCurrentThreadId() == __readfsdword(0x24) && GetCurrentProcessId() == __readfsdword(0x20));
#endif
    CHECK(GetCurrentProcess() == (HANDLE)-1 && GetCurrentThread() == (HANDLE)-2);
    CHECK(HeapValidate(GetProcessHeap(), 0, NULL));
    // The last error is the same one for the runtime and for the program.
    SetLastError(1234); CHECK(GetLastError() == 1234);
    CHECK(GetFileAttributesW(L"C:\\not\\there") == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_PATH_NOT_FOUND);
    // TLS: past the slots of the TEB too.
    DWORD slots[100];
    for (int i = 0; i < 100; i++) { slots[i] = TlsAlloc(); CHECK(slots[i] != TLS_OUT_OF_INDEXES); }
    for (INT_PTR i = 0; i < 100; i++) CHECK(!TlsGetValue(slots[i]) && TlsSetValue(slots[i], (void *)(i + 7)));
    SetLastError(5);
    for (INT_PTR i = 0; i < 100; i++) CHECK(TlsGetValue(slots[i]) == (void *)(i + 7));
    CHECK(GetLastError() == 0);
    CHECK(!TlsGetValue(5000) && GetLastError() == ERROR_INVALID_PARAMETER);
    /* An error that a library of the Mac's sets, not the runtime: SDL counts devices until it sees ERROR_NO_MORE_ITEMS. */
    SP_DEVINFO_DATA device = { sizeof device }; SetLastError(77); CHECK(!SetupDiEnumDeviceInfo(INVALID_HANDLE_VALUE, 0, &device) && GetLastError() == ERROR_INVALID_HANDLE);
    SetLastError(78); GetCurrentThreadId(); GetFileAttributesW(L"C:\\"); SetLastError(79); IsDebuggerPresent(); CHECK(GetLastError() == 79);
    for (int i = 0; i < 100; i++) CHECK(TlsFree(slots[i]));
    // The clocks are one clock, whoever reads it, and never go back.
    LARGE_INTEGER f, a, b; ULONGLONG t, ms;
    CHECK(QueryPerformanceFrequency(&f) && f.QuadPart == 10000000);
    int back = 0;
    for (int i = 0; i < 20000; i++) { QueryPerformanceCounter(&a); QueryInterruptTimePrecise(&t); QueryPerformanceCounter(&b); if ((LONGLONG)t < a.QuadPart || b.QuadPart < (LONGLONG)t) back++; }
    if (back) printf("%d of 20000 times are out of order: %lld %llu %lld\n", back, a.QuadPart, t, b.QuadPart);
    CHECK(!back);
    ms = GetTickCount64(); QueryPerformanceCounter(&a);
    CHECK((ULONGLONG)a.QuadPart / 10000 - ms <= 2 && (DWORD)(GetTickCount() - (DWORD)ms) <= 20);
    // Sections: their fields as Windows shows them.
    InitializeCriticalSection(&section);
    CHECK(section.LockCount == -1);
    EnterCriticalSection(&section); EnterCriticalSection(&section);
    CHECK(section.LockCount == -2 && section.RecursionCount == 2 && (DWORD)(ULONG_PTR)section.OwningThread == GetCurrentThreadId());
    LeaveCriticalSection(&section); CHECK(section.RecursionCount == 1);
    LeaveCriticalSection(&section); CHECK(section.LockCount == -1 && !section.OwningThread && !section.RecursionCount);
    all(sections); CHECK(!wrong && plain == (LONG64)THREADS * turns && section.LockCount == -1);
    CHECK(TryEnterCriticalSection(&section)); LeaveCriticalSection(&section);
    plain = 0; all(slim); CHECK(!wrong && !lock.Ptr && !inside && !readers);
    CHECK(TryAcquireSRWLockShared(&lock) && TryAcquireSRWLockShared(&lock) && !TryAcquireSRWLockExclusive(&lock));
    ReleaseSRWLockShared(&lock); ReleaseSRWLockShared(&lock);
    CHECK(TryAcquireSRWLockExclusive(&lock) && !TryAcquireSRWLockShared(&lock)); ReleaseSRWLockExclusive(&lock);
    all(buffer); CHECK(!queue && produced == consumed && produced == THREADS / 2 * (turns / 4));
    all(address); CHECK(under == (LONG64)THREADS * turns && !word);
    // The same with the words that count across 16 bytes: LockCount is 8 bytes into the section, or 4.
    static const int odds[] = { 1, 6, 10, 14 };
    for (int n = 0; n < 4; n++) {
        int odd = odds[n];
        DeleteCriticalSection(&section);
        at_section = (void *)(places[0] + 64 + odd); at_lock = (void *)(places[1] + 64 + (16 - sizeof(void *) / 2) - (odd == 1)); lock.Ptr = NULL;
        InitializeCriticalSection(&section);
        int most = turns; turns = most / 8;
        plain = 0; all(sections); CHECK(!wrong && !inside && plain == (LONG64)THREADS * turns);
        CHECK(TryEnterCriticalSection(&section)); LeaveCriticalSection(&section);
        plain = 0; all(slim); CHECK(!wrong && !lock.Ptr && !inside && !readers);
        produced = consumed = 0; all(buffer); CHECK(!queue && produced == consumed && produced == THREADS / 2 * (turns / 4));
        turns = most;
    }
    // A wait that ends by its time leaves nothing behind.
    EnterCriticalSection(&section); CHECK(!SleepConditionVariableCS(&filled, &section, 20) && GetLastError() == ERROR_TIMEOUT); LeaveCriticalSection(&section);
    LONG zero = 0; CHECK(!WaitOnAddress(&word, &zero, 4, 20) && GetLastError() == ERROR_TIMEOUT);
    INIT_ONCE o = INIT_ONCE_STATIC_INIT; void *context = NULL;
    CHECK(InitOnceExecuteOnce(&o, first, (void *)0x1000, &context) && context == (void *)0x1000 && once == 1);
    context = NULL; CHECK(InitOnceExecuteOnce(&o, first, (void *)0x2000, &context) && context == (void *)0x1000 && once == 1 && InitOnceExecuteOnce(&o, first, NULL, NULL));
    if (argc > 2) {
        TIME("GetCurrentThreadId", GetCurrentThreadId());
        TIME("GetLastError", GetLastError());
        DWORD slot = TlsAlloc(); TIME("TlsGetValue", TlsGetValue(slot));
        TIME("QueryPerformanceCounter", QueryPerformanceCounter(&f));
        TIME("GetTickCount64", GetTickCount64());
        TIME("Enter/LeaveCriticalSection", EnterCriticalSection(&section); LeaveCriticalSection(&section));
        TIME("SRW exclusive", AcquireSRWLockExclusive(&lock); ReleaseSRWLockExclusive(&lock));
        TIME("SRW shared", AcquireSRWLockShared(&lock); ReleaseSRWLockShared(&lock));
        TIME("WakeConditionVariable", WakeConditionVariable(&filled));
        TIME("WakeByAddressSingle", WakeByAddressSingle((void *)&word));
        void *p; TIME("HeapAlloc/HeapFree", p = HeapAlloc(GetProcessHeap(), 0, 64); HeapFree(GetProcessHeap(), 0, p));
        TIME("GetTickCount64 (runtime: FLS)", FlsGetValue(1));
    }
    printf("quick: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
