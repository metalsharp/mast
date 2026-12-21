// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The threaded stress corpus: ordering, waits, races and self-modifying code under threads. Each check prints its
// name and "ok" or what went wrong, and the exit code is the number that failed. `stress NAME` runs one check.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <process.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c, ...) do { if (!(c)) { printf("  failed: " __VA_ARGS__); printf("\n"); return 0; } } while (0)

static HANDLE start(LPTHREAD_START_ROUTINE f, void *arg) {
    HANDLE h = CreateThread(NULL, 0, f, arg, 0, NULL);
    if (!h) { printf("  CreateThread failed: %lu\n", GetLastError()); exit(100); }
    return h;
}
static void join(HANDLE *h, int n) {
    for (int i = 0; i < n; i += MAXIMUM_WAIT_OBJECTS) {
        int k = n - i < MAXIMUM_WAIT_OBJECTS ? n - i : MAXIMUM_WAIT_OBJECTS;
        if (WaitForMultipleObjects(k, h + i, TRUE, 60000) != WAIT_OBJECT_0) { printf("  threads didn't end\n"); exit(101); }
    }
    for (int i = 0; i < n; i++) CloseHandle(h[i]);
}

// Locked instructions from many threads at once.
#define WORKERS 8
static volatile LONG counter;
static volatile LONG64 wide_counter;
static DWORD WINAPI add(void *arg) {
    for (int i = 0; i < 100000; i++) { InterlockedIncrement(&counter); InterlockedAdd64(&wide_counter, 3); }
    return 0;
}
static int atomics(void) {
    HANDLE h[WORKERS];
    counter = 0; wide_counter = 0;
    for (int i = 0; i < WORKERS; i++) h[i] = start(add, NULL);
    join(h, WORKERS);
    CHECK(counter == WORKERS * 100000, "count %ld", counter);
    CHECK(wide_counter == 3LL * WORKERS * 100000, "wide count %lld", wide_counter);
    return 1;
}

// A compare-and-swap loop, and xchg as a spin lock around plain code.
static volatile LONG spin;
static long plain;
static DWORD WINAPI swap(void *arg) {
    for (int i = 0; i < 50000; i++) {
        LONG old, new;
        do { old = counter; new = old + 2; } while (InterlockedCompareExchange(&counter, new, old) != old);
        while (InterlockedExchange(&spin, 1)) YieldProcessor();
        plain++;
        InterlockedExchange(&spin, 0);
    }
    return 0;
}
static int compare_swap(void) {
    HANDLE h[WORKERS];
    counter = 0; plain = 0;
    for (int i = 0; i < WORKERS; i++) h[i] = start(swap, NULL);
    join(h, WORKERS);
    CHECK(counter == 2 * WORKERS * 50000, "count %ld", counter);
    CHECK(plain == WORKERS * 50000, "plain count %ld", plain);
    return 1;
}

// Critical sections, with recursion.
static CRITICAL_SECTION section;
static DWORD WINAPI sectioned(void *arg) {
    for (int i = 0; i < 20000; i++) {
        EnterCriticalSection(&section);
        EnterCriticalSection(&section);
        plain++;
        LeaveCriticalSection(&section);
        LeaveCriticalSection(&section);
    }
    return 0;
}
static int critical_sections(void) {
    HANDLE h[WORKERS];
    plain = 0;
    InitializeCriticalSection(&section);
    for (int i = 0; i < WORKERS; i++) h[i] = start(sectioned, NULL);
    join(h, WORKERS);
    DeleteCriticalSection(&section);
    CHECK(plain == WORKERS * 20000, "count %ld", plain);
    return 1;
}

// SRW locks: writers alone, readers together, and no reader sees half a write.
static SRWLOCK srw = SRWLOCK_INIT;
static volatile long pair[2];
static volatile LONG torn;
static DWORD WINAPI srw_writer(void *arg) {
    for (int i = 0; i < 20000; i++) {
        AcquireSRWLockExclusive(&srw);
        pair[0]++; pair[1]++;
        ReleaseSRWLockExclusive(&srw);
    }
    return 0;
}
static DWORD WINAPI srw_reader(void *arg) {
    for (int i = 0; i < 20000; i++) {
        AcquireSRWLockShared(&srw);
        if (pair[0] != pair[1]) InterlockedIncrement(&torn);
        ReleaseSRWLockShared(&srw);
    }
    return 0;
}
static int srw_locks(void) {
    HANDLE h[WORKERS];
    pair[0] = pair[1] = 0; torn = 0;
    for (int i = 0; i < WORKERS; i++) h[i] = start(i & 1 ? srw_reader : srw_writer, NULL);
    join(h, WORKERS);
    CHECK(pair[0] == WORKERS / 2 * 20000 && pair[1] == pair[0], "pair %ld %ld", pair[0], pair[1]);
    CHECK(torn == 0, "%ld torn reads", torn);
    CHECK(TryAcquireSRWLockExclusive(&srw), "the free lock can't be taken");
    CHECK(!TryAcquireSRWLockShared(&srw), "a held lock is shared");
    ReleaseSRWLockExclusive(&srw);
    return 1;
}

// A queue between producers and consumers on condition variables.
#define ITEMS 20000
static CRITICAL_SECTION queue_lock;
static CONDITION_VARIABLE not_empty, not_full;
static int queue[16], head, tail, size;
static volatile LONG64 consumed_sum;
static DWORD WINAPI producer(void *arg) {
    for (int i = 1; i <= ITEMS; i++) {
        EnterCriticalSection(&queue_lock);
        while (size == 16) SleepConditionVariableCS(&not_full, &queue_lock, INFINITE);
        queue[tail] = i; tail = (tail + 1) % 16; size++;
        WakeConditionVariable(&not_empty);
        LeaveCriticalSection(&queue_lock);
    }
    return 0;
}
static DWORD WINAPI consumer(void *arg) {
    for (int i = 0; i < ITEMS; i++) {
        EnterCriticalSection(&queue_lock);
        while (size == 0) SleepConditionVariableCS(&not_empty, &queue_lock, INFINITE);
        int v = queue[head]; head = (head + 1) % 16; size--;
        WakeConditionVariable(&not_full);
        LeaveCriticalSection(&queue_lock);
        InterlockedAdd64(&consumed_sum, v);
    }
    return 0;
}
static int condition_variables(void) {
    HANDLE h[4];
    InitializeCriticalSection(&queue_lock);
    InitializeConditionVariable(&not_empty);
    InitializeConditionVariable(&not_full);
    consumed_sum = 0; head = tail = size = 0;
    h[0] = start(producer, NULL); h[1] = start(producer, NULL);
    h[2] = start(consumer, NULL); h[3] = start(consumer, NULL);
    join(h, 4);
    CHECK(consumed_sum == 2LL * ITEMS * (ITEMS + 1) / 2, "sum %lld", consumed_sum);
    // A wait that nothing wakes ends by its limit.
    EnterCriticalSection(&queue_lock);
    DWORD before = GetTickCount();
    BOOL woken = SleepConditionVariableCS(&not_empty, &queue_lock, 50);
    DWORD error = GetLastError(), took = GetTickCount() - before;
    LeaveCriticalSection(&queue_lock);
    CHECK(!woken && error == ERROR_TIMEOUT, "timed wait gave %d, error %lu", woken, error);
    CHECK(took >= 40 && took < 2000, "timed wait took %lu ms", took);
    return 1;
}

// Two threads hand a turn back and forth through auto-reset events.
static HANDLE ping, pong;
static volatile long turns;
static DWORD WINAPI ponger(void *arg) {
    for (int i = 0; i < 5000; i++) {
        if (WaitForSingleObject(ping, 10000) != WAIT_OBJECT_0) return 1;
        turns++;
        SetEvent(pong);
    }
    return 0;
}
static int events(void) {
    ping = CreateEventW(NULL, FALSE, FALSE, NULL);
    pong = CreateEventW(NULL, FALSE, FALSE, NULL);
    turns = 0;
    HANDLE h = start(ponger, NULL);
    for (int i = 0; i < 5000; i++) {
        SetEvent(ping);
        CHECK(WaitForSingleObject(pong, 10000) == WAIT_OBJECT_0, "no pong at %d", i);
        CHECK(turns == i + 1, "turns %ld at %d", turns, i);
    }
    DWORD code = 99;
    CHECK(WaitForSingleObject(h, 10000) == WAIT_OBJECT_0, "the ponger didn't end");
    CHECK(GetExitCodeThread(h, &code) && code == 0, "exit code %lu", code);
    // A manual-reset event wakes every thread that waits for it.
    HANDLE gate = CreateEventW(NULL, TRUE, FALSE, NULL);
    CHECK(WaitForSingleObject(gate, 0) == WAIT_TIMEOUT, "an unset event ends a wait");
    SetEvent(gate);
    CHECK(WaitForSingleObject(gate, 0) == WAIT_OBJECT_0 && WaitForSingleObject(gate, 0) == WAIT_OBJECT_0, "a manual event reset itself");
    CloseHandle(gate); CloseHandle(h); CloseHandle(ping); CloseHandle(pong);
    return 1;
}

// A semaphore bounds how many threads are inside at once, and a wait for any of several objects.
static HANDLE semaphore;
static volatile LONG inside, most_inside;
static DWORD WINAPI bounded(void *arg) {
    for (int i = 0; i < 200; i++) {
        WaitForSingleObject(semaphore, INFINITE);
        LONG n = InterlockedIncrement(&inside);
        LONG m;
        while (n > (m = most_inside) && InterlockedCompareExchange(&most_inside, n, m) != m) {}
        SwitchToThread();
        InterlockedDecrement(&inside);
        ReleaseSemaphore(semaphore, 1, NULL);
    }
    return 0;
}
static int semaphores(void) {
    HANDLE h[WORKERS];
    semaphore = CreateSemaphoreW(NULL, 3, 3, NULL);
    inside = most_inside = 0;
    for (int i = 0; i < WORKERS; i++) h[i] = start(bounded, NULL);
    join(h, WORKERS);
    CHECK(most_inside >= 1 && most_inside <= 3, "%ld inside at once", most_inside);
    LONG old = -1;
    CHECK(!ReleaseSemaphore(semaphore, 1, &old) && GetLastError() == ERROR_TOO_MANY_POSTS, "released past the limit");
    HANDLE two[2] = { CreateEventW(NULL, FALSE, FALSE, NULL), semaphore };
    CHECK(WaitForMultipleObjects(2, two, FALSE, 0) == WAIT_OBJECT_0 + 1, "the wait for any didn't take the semaphore");
    CloseHandle(two[0]); CloseHandle(semaphore);
    return 1;
}

// A mutex that its owner leaves behind when it ends is abandoned.
static HANDLE mutex;
static DWORD WINAPI leaves_mutex(void *arg) { WaitForSingleObject(mutex, INFINITE); return 7; }
static DWORD WINAPI shares_mutex(void *arg) {
    for (int i = 0; i < 10000; i++) { WaitForSingleObject(mutex, INFINITE); plain++; ReleaseMutex(mutex); }
    return 0;
}
static int mutexes(void) {
    mutex = CreateMutexW(NULL, FALSE, NULL);
    HANDLE h[WORKERS];
    plain = 0;
    for (int i = 0; i < WORKERS; i++) h[i] = start(shares_mutex, NULL);
    join(h, WORKERS);
    CHECK(plain == WORKERS * 10000, "count %ld", plain);
    HANDLE t = start(leaves_mutex, NULL);
    WaitForSingleObject(t, INFINITE);
    CHECK(WaitForSingleObject(mutex, 1000) == WAIT_ABANDONED, "not abandoned");
    CHECK(ReleaseMutex(mutex), "can't release it after");
    CHECK(!ReleaseMutex(mutex), "released twice");
    CloseHandle(t); CloseHandle(mutex);
    return 1;
}

// Storage by thread: TlsAlloc and the compiler's own.
static DWORD slot;
static __thread int mine = 5;
static DWORD WINAPI keeps(void *arg) {
    TlsSetValue(slot, arg);
    mine = (int)(INT_PTR)arg;
    for (int i = 0; i < 1000; i++) {
        if (TlsGetValue(slot) != arg) return 1;
        if (mine != (int)(INT_PTR)arg) return 2;
        SwitchToThread();
    }
    errno = (int)(INT_PTR)arg;
    Sleep(1);
    return errno == (int)(INT_PTR)arg ? 0 : 3;
}
static int storage(void) {
    slot = TlsAlloc();
    TlsSetValue(slot, (void *)99);
    HANDLE h[WORKERS];
    for (int i = 0; i < WORKERS; i++) h[i] = start(keeps, (void *)(INT_PTR)(i + 10));
    WaitForMultipleObjects(WORKERS, h, TRUE, INFINITE);
    for (int i = 0; i < WORKERS; i++) {
        DWORD code = 99;
        GetExitCodeThread(h[i], &code);
        CHECK(code == 0, "thread %d: %lu", i, code);
        CloseHandle(h[i]);
    }
    CHECK(TlsGetValue(slot) == (void *)99, "this thread's value changed");
    CHECK(mine == 5, "this thread's variable changed");
    TlsFree(slot);
    return 1;
}

// WaitOnAddress, and a value that changes before the wait.
static volatile LONG word;
static DWORD WINAPI waits_on_word(void *arg) {
    LONG zero = 0;
    while (word == 0) WaitOnAddress(&word, &zero, sizeof word, INFINITE);
    return word;
}
static int addresses(void) {
    word = 0;
    HANDLE h[4];
    for (int i = 0; i < 4; i++) h[i] = start(waits_on_word, NULL);
    Sleep(20);
    word = 42;
    WakeByAddressAll((void *)&word);
    join(h, 4);
    LONG other = 1;
    CHECK(WaitOnAddress(&word, &other, sizeof word, INFINITE), "a changed value waits");
    CHECK(!WaitOnAddress(&word, (void *)&word, sizeof word, 20) && GetLastError() == ERROR_TIMEOUT, "an unchanged value didn't time out");
    return 1;
}

// One-time initialisation that many threads race for.
static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
static volatile LONG ran;
static BOOL CALLBACK initialise(PINIT_ONCE o, void *p, void **context) { InterlockedIncrement(&ran); Sleep(10); *context = (void *)0x1230; return TRUE; }
static DWORD WINAPI wants_once(void *arg) {
    void *context = NULL;
    InitOnceExecuteOnce(&once, initialise, NULL, &context);
    return context == (void *)0x1230 ? 0 : 1;
}
static int init_once(void) {
    HANDLE h[WORKERS];
    for (int i = 0; i < WORKERS; i++) h[i] = start(wants_once, NULL);
    WaitForMultipleObjects(WORKERS, h, TRUE, INFINITE);
    for (int i = 0; i < WORKERS; i++) { DWORD code = 9; GetExitCodeThread(h[i], &code); CHECK(code == 0, "thread %d saw no context", i); CloseHandle(h[i]); }
    CHECK(ran == 1, "ran %ld times", ran);
    return 1;
}

// x86 keeps stores in order: a reader that sees the flag sees the data written before it.
static volatile long data, flag;
static volatile LONG mistakes;
static DWORD WINAPI writer(void *arg) {
    for (long i = 1; i <= 2000000; i++) { data = i; flag = i; }
    return 0;
}
static DWORD WINAPI reader(void *arg) {
    long seen = 0;
    while (seen < 2000000) {
        long f = flag;
        long d = data;
        if (d < f) InterlockedIncrement(&mistakes);
        seen = f;
    }
    return 0;
}
static int ordering(void) {
    data = flag = 0; mistakes = 0;
    HANDLE h[2] = { start(reader, NULL), start(writer, NULL) };
    join(h, 2);
    CHECK(mistakes == 0, "%ld reads saw the flag before the data", mistakes);
    return 1;
}

// SuspendThread stops a thread, and ResumeThread lets it go on.
static volatile LONG64 spins;
static volatile LONG stop_spinning;
static DWORD WINAPI spinner(void *arg) { while (!stop_spinning) spins++; return 0; }
static int suspension(void) {
    spins = 0; stop_spinning = 0;
    HANDLE h = start(spinner, NULL);
    Sleep(20);
    CHECK(SuspendThread(h) == 0, "suspend count wasn't 0");
    Sleep(20);
    LONG64 a = spins;
    Sleep(50);
    LONG64 b = spins;
    CHECK(a == b && a > 0, "spins went on from %lld to %lld while suspended", a, b);
    CHECK(SuspendThread(h) == 1 && ResumeThread(h) == 2, "nested suspension counts");
    CHECK(ResumeThread(h) == 1, "resume count");
    Sleep(20);
    CHECK(spins > b, "spins didn't go on after resume");
    stop_spinning = 1;
    CHECK(WaitForSingleObject(h, 10000) == WAIT_OBJECT_0, "the spinner didn't end");
    CloseHandle(h);
    // A thread made suspended runs only once it is resumed.
    HANDLE late = CreateThread(NULL, 0, spinner, NULL, CREATE_SUSPENDED, NULL);
    stop_spinning = 0; spins = 0;
    Sleep(30);
    CHECK(spins == 0, "a suspended thread ran");
    ResumeThread(late);
    Sleep(20);
    stop_spinning = 1;
    WaitForSingleObject(late, INFINITE);
    CHECK(spins > 0, "the resumed thread didn't run");
    CloseHandle(late);
    return 1;
}

// APCs run in the thread they were queued for, when it waits alertably.
static volatile DWORD apc_thread;
static volatile LONG apcs;
static void CALLBACK apc(ULONG_PTR p) { apc_thread = GetCurrentThreadId(); InterlockedAdd(&apcs, (LONG)p); }
static DWORD WINAPI alertable(void *arg) { DWORD r = SleepEx(10000, TRUE); return r == WAIT_IO_COMPLETION ? 0 : 1; }
static int apc_delivery(void) {
    apcs = 0;
    DWORD id;
    HANDLE h = CreateThread(NULL, 0, alertable, NULL, 0, &id);
    Sleep(20);
    CHECK(QueueUserAPC(apc, h, 5) && QueueUserAPC(apc, h, 6), "QueueUserAPC failed");
    CHECK(WaitForSingleObject(h, 5000) == WAIT_OBJECT_0, "the alertable sleep didn't end");
    DWORD code = 9;
    GetExitCodeThread(h, &code);
    CHECK(code == 0 && apcs == 11 && apc_thread == id, "code %lu, apcs %ld, thread %lu of %lu", code, apcs, apc_thread, id);
    CloseHandle(h);
    return 1;
}

// The C runtime's threads, its errno for each, and TerminateThread.
static unsigned __stdcall crt_thread(void *arg) { errno = 0; strtol("99999999999999999999", NULL, 10); return errno == ERANGE ? 21 : 1; }
static DWORD WINAPI forever(void *arg) { for (;;) Sleep(1000); return 0; }
static int crt_threads(void) {
    errno = 0;
    unsigned id = 0;
    HANDLE h = (HANDLE)_beginthreadex(NULL, 0, crt_thread, NULL, 0, &id);
    CHECK(h && id, "_beginthreadex failed");
    WaitForSingleObject(h, INFINITE);
    DWORD code = 0;
    GetExitCodeThread(h, &code);
    CHECK(code == 21, "code %lu", code);
    CHECK(errno == 0, "the other thread's errno came here");
    CloseHandle(h);
    HANDLE f = start(forever, NULL);
    Sleep(10);
    CHECK(TerminateThread(f, 77), "TerminateThread failed");
    CHECK(WaitForSingleObject(f, 5000) == WAIT_OBJECT_0, "the terminated thread didn't end");
    GetExitCodeThread(f, &code);
    CHECK(code == 77, "terminated with %lu", code);
    CloseHandle(f);
    return 1;
}

// Code that one thread writes while others run it: each sees the new code once the writer flushed it.
typedef int (*made)(void);
static unsigned char *code_page;
static volatile LONG version, bad_results;
static DWORD WINAPI runs_code(void *arg) {
    for (int i = 0; i < 200000; i++) {
        LONG before = version;
        int r = ((made)code_page)();
        if (r < before) InterlockedIncrement(&bad_results);
    }
    return 0;
}
static void write_code(int value) {
    // mov eax, value; ret
    unsigned char c[6] = { 0xB8, value & 0xFF, (value >> 8) & 0xFF, (value >> 16) & 0xFF, (value >> 24) & 0xFF, 0xC3 };
    memcpy(code_page, c, 6);
    FlushInstructionCache(GetCurrentProcess(), code_page, 6);
}
static int code_under_threads(void) {
    code_page = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    CHECK(code_page != NULL, "no executable page");
    version = 0; bad_results = 0;
    write_code(0);
    HANDLE h[4];
    for (int i = 0; i < 4; i++) h[i] = start(runs_code, NULL);
    for (int v = 1; v <= 200; v++) {
        // The code is written and flushed before its number is: a call that begins after it read the number
        // runs that code or newer.
        write_code(v);
        InterlockedExchange(&version, v);
        Sleep(0);
    }
    join(h, 4);
    CHECK(((made)code_page)() == 200, "the last code isn't what runs");
    CHECK(bad_results == 0, "%ld results came from code older than they could", bad_results);
    VirtualFree(code_page, 0, MEM_RELEASE);
    return 1;
}

// Many threads that begin and end, more than one wait can take.
static DWORD WINAPI returns_its_number(void *arg) { return (DWORD)(INT_PTR)arg; }
static int many_threads(void) {
    enum { N = 200 };
    static HANDLE h[N];
    for (int i = 0; i < N; i++) h[i] = start(returns_its_number, (void *)(INT_PTR)i);
    for (int i = 0; i < N; i++) {
        CHECK(WaitForSingleObject(h[i], 10000) == WAIT_OBJECT_0, "thread %d didn't end", i);
        DWORD code = 0;
        GetExitCodeThread(h[i], &code);
        CHECK(code == (DWORD)i, "thread %d gave %lu", i, code);
        CHECK(GetThreadId(h[i]) != 0 && GetThreadId(h[i]) != GetCurrentThreadId(), "thread %d has the wrong number", i);
        CloseHandle(h[i]);
    }
    return 1;
}

static const struct { const char *name; int (*run)(void); } checks[] = {
    { "atomics", atomics }, { "compare_swap", compare_swap }, { "critical_sections", critical_sections },
    { "srw_locks", srw_locks }, { "condition_variables", condition_variables }, { "events", events },
    { "semaphores", semaphores }, { "mutexes", mutexes }, { "storage", storage }, { "addresses", addresses },
    { "init_once", init_once }, { "ordering", ordering }, { "suspension", suspension }, { "apc_delivery", apc_delivery },
    { "crt_threads", crt_threads }, { "code_under_threads", code_under_threads }, { "many_threads", many_threads },
};

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    for (unsigned i = 0; i < sizeof checks / sizeof checks[0]; i++) {
        if (argc > 1 && strcmp(argv[1], checks[i].name) != 0) continue;
        DWORD before = GetTickCount();
        printf("%s:\n", checks[i].name);
        int ok = checks[i].run();
        if (ok) printf("  ok, %lu ms\n", GetTickCount() - before); else failures++;
    }
    printf("%d failed\n", failures);
    return failures;
}
