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

#ifdef __aarch64__
#define WHERE Pc
#define STACK Sp
#define LANDING 0x100
#elif defined __x86_64__
#define WHERE Rip
#define STACK Rsp
#define LANDING 0x108 // As a call leaves it.
#endif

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
// It waits until both APCs have run: the first may wake it before the second is queued, and a thread that has ended
// can't be given an APC.
static DWORD WINAPI alertable(void *arg) {
    DWORD r = WAIT_IO_COMPLETION;
    while (apcs < 11 && r == WAIT_IO_COMPLETION) r = SleepEx(10000, TRUE);
    return r == WAIT_IO_COMPLETION ? 0 : 1;
}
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
#ifdef __aarch64__
    const unsigned int c[2] = { 0x52800000 | (unsigned)value << 5, 0xD65F03C0 };    // mov w0, value; ret
#else
    // mov eax, value; ret
    unsigned char c[6] = { 0xB8, value & 0xFF, (value >> 8) & 0xFF, (value >> 16) & 0xFF, (value >> 24) & 0xFF, 0xC3 };
#endif
    memcpy(code_page, c, sizeof c);
    FlushInstructionCache(GetCurrentProcess(), code_page, sizeof c);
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

// Waitable timers: one that a wait resets, one that stays set and comes again, and one with an APC.
static volatile LONG timer_apcs;
static void CALLBACK timer_apc(void *arg, DWORD low, DWORD high) { InterlockedIncrement((LONG *)arg); }
static HANDLE shared_timer;
static DWORD WINAPI waits_for_timer(void *arg) { return WaitForSingleObject(shared_timer, 5000) == WAIT_OBJECT_0 ? 0 : 1; }
static int waitable_timers(void) {
    HANDLE t = CreateWaitableTimerW(NULL, FALSE, NULL);
    CHECK(t != NULL, "no timer");
    LARGE_INTEGER due = { .QuadPart = -300000 };
    DWORD before = GetTickCount();
    CHECK(SetWaitableTimer(t, &due, 0, NULL, NULL, FALSE), "SetWaitableTimer failed");
    CHECK(WaitForSingleObject(t, 0) == WAIT_TIMEOUT, "signalled before it was due");
    CHECK(WaitForSingleObject(t, 2000) == WAIT_OBJECT_0, "never signalled");
    DWORD took = GetTickCount() - before;
    CHECK(took >= 20 && took < 1500, "due after %lu ms, not 30", took);
    CHECK(WaitForSingleObject(t, 0) == WAIT_TIMEOUT, "the wait didn't reset it");
    CloseHandle(t);
    // One that stays set, with a period.
    t = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_MANUAL_RESET, TIMER_ALL_ACCESS);
    due.QuadPart = -100000;
    SetWaitableTimer(t, &due, 10, NULL, NULL, FALSE);
    CHECK(WaitForSingleObject(t, 2000) == WAIT_OBJECT_0 && WaitForSingleObject(t, 0) == WAIT_OBJECT_0, "a manual timer reset");
    CHECK(CancelWaitableTimer(t) && WaitForSingleObject(t, 0) == WAIT_OBJECT_0, "cancelling changed its state");
    CloseHandle(t);
    // Its APC runs in the thread that set it, in an alertable wait.
    t = CreateWaitableTimerW(NULL, FALSE, NULL);
    timer_apcs = 0;
    due.QuadPart = -200000;
    SetWaitableTimer(t, &due, 0, timer_apc, (void *)&timer_apcs, FALSE);
    CHECK(SleepEx(3000, TRUE) == WAIT_IO_COMPLETION && timer_apcs == 1, "the timer's APC didn't run: %ld", timer_apcs);
    // Another thread that waits for it.
    shared_timer = t;
    HANDLE w = start(waits_for_timer, NULL);
    Sleep(10);
    due.QuadPart = -200000;
    SetWaitableTimer(t, &due, 0, NULL, NULL, FALSE);
    DWORD code = 9;
    WaitForSingleObject(w, 5000);
    GetExitCodeThread(w, &code);
    CHECK(code == 0, "the other thread didn't see the timer");
    CloseHandle(w); CloseHandle(t);
    return 1;
}

// Completion ports: packets between threads, a timeout, several at once, and a file's operations.
static HANDLE port;
static volatile LONG64 port_sum;
static DWORD WINAPI port_worker(void *arg) {
    for (;;) {
        DWORD bytes; ULONG_PTR key; OVERLAPPED *ov;
        if (!GetQueuedCompletionStatus(port, &bytes, &key, &ov, 10000)) return 1;
        if (key == 0) return 0;
        InterlockedAdd64(&port_sum, bytes);
    }
}
static int completion_ports(void) {
    port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    CHECK(port != NULL, "no port");
    port_sum = 0;
    HANDLE h[4];
    for (int i = 0; i < 4; i++) h[i] = start(port_worker, NULL);
    for (int i = 1; i <= 20000; i++) PostQueuedCompletionStatus(port, i, 1, NULL);
    for (int i = 0; i < 4; i++) PostQueuedCompletionStatus(port, 0, 0, NULL);
    join(h, 4);
    CHECK(port_sum == 20000LL * 20001 / 2, "sum %lld", port_sum);
    DWORD bytes; ULONG_PTR key; OVERLAPPED *ov = (OVERLAPPED *)1;
    CHECK(!GetQueuedCompletionStatus(port, &bytes, &key, &ov, 10) && ov == NULL && GetLastError() == WAIT_TIMEOUT, "an empty port gave something");
    for (int i = 0; i < 5; i++) PostQueuedCompletionStatus(port, 100 + i, 9, (OVERLAPPED *)(INT_PTR)(i + 1));
    OVERLAPPED_ENTRY e[8];
    ULONG got = 0;
    CHECK(GetQueuedCompletionStatusEx(port, e, 8, &got, 0, FALSE) && got == 5, "took %lu packets", got);
    CHECK(e[0].lpCompletionKey == 9 && e[4].dwNumberOfBytesTransferred == 104 && e[2].lpOverlapped == (OVERLAPPED *)3, "the packets aren't in order");
    // A file's operation posts its packet.
    char path[MAX_PATH];
    GetTempPathA(MAX_PATH, path);
    strcat(path, "mast-port.txt");
    HANDLE f = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    CHECK(f != INVALID_HANDLE_VALUE, "no file");
    CHECK(CreateIoCompletionPort(f, port, 7, 0) == port, "the file didn't join the port");
    OVERLAPPED o = { 0 };
    BOOL done = WriteFile(f, "hello, port", 11, NULL, &o);
    CHECK(done || GetLastError() == ERROR_IO_PENDING, "the write failed");
    CHECK(GetQueuedCompletionStatus(port, &bytes, &key, &ov, 1000) && key == 7 && bytes == 11 && ov == &o, "no packet for the write: key %llu, %lu bytes", (unsigned long long)key, bytes);
    CloseHandle(f);
    CloseHandle(port);
    return 1;
}

// The thread pools of Vista.
static volatile LONG pool_count, pool_inside, pool_most_inside;
static void CALLBACK counts_work(PTP_CALLBACK_INSTANCE n, void *c, PTP_WORK w) {
    LONG in = InterlockedIncrement(&pool_inside);
    LONG m;
    while (in > (m = pool_most_inside) && InterlockedCompareExchange(&pool_most_inside, in, m) != m) {}
    InterlockedIncrement(&pool_count);
    InterlockedDecrement(&pool_inside);
}
static void CALLBACK counts_simple(PTP_CALLBACK_INSTANCE n, void *c) { InterlockedIncrement(&pool_count); }
static void CALLBACK counts_timer(PTP_CALLBACK_INSTANCE n, void *c, PTP_TIMER t) { InterlockedIncrement(&pool_count); }
static volatile LONG wait_result;
static void CALLBACK saw_wait(PTP_CALLBACK_INSTANCE n, void *c, PTP_WAIT w, TP_WAIT_RESULT r) { wait_result = r; SetEventWhenCallbackReturns(n, (HANDLE)c); }
static int until(volatile LONG *v, LONG at_least) { for (int i = 0; i < 500 && *v < at_least; i++) Sleep(10); return *v >= at_least; }
static int vista_pool(void) {
    pool_count = 0;
    PTP_WORK work = CreateThreadpoolWork(counts_work, NULL, NULL);
    CHECK(work != NULL, "no work");
    for (int i = 0; i < 1000; i++) SubmitThreadpoolWork(work);
    WaitForThreadpoolWorkCallbacks(work, FALSE);
    CHECK(pool_count == 1000, "%ld callbacks of 1000", pool_count);
    CloseThreadpoolWork(work);
    pool_count = 0;
    for (int i = 0; i < 100; i++) CHECK(TrySubmitThreadpoolCallback(counts_simple, NULL, NULL), "TrySubmitThreadpoolCallback failed");
    CHECK(until(&pool_count, 100), "%ld simple callbacks of 100", pool_count);
    // A timer with a period.
    pool_count = 0;
    PTP_TIMER timer = CreateThreadpoolTimer(counts_timer, NULL, NULL);
    FILETIME due; ULARGE_INTEGER u = { .QuadPart = (ULONGLONG)-200000 };
    due.dwLowDateTime = u.LowPart; due.dwHighDateTime = u.HighPart;
    SetThreadpoolTimer(timer, &due, 10, 0);
    CHECK(IsThreadpoolTimerSet(timer), "the timer isn't set");
    CHECK(until(&pool_count, 5), "the timer fired %ld times", pool_count);
    SetThreadpoolTimer(timer, NULL, 0, 0);
    WaitForThreadpoolTimerCallbacks(timer, TRUE);
    LONG then = pool_count;
    Sleep(50);
    CHECK(pool_count == then && !IsThreadpoolTimerSet(timer), "the timer went on after it stopped");
    CloseThreadpoolTimer(timer);
    // A wait, ended by its object and then by its timeout.
    HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL), ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    PTP_WAIT wait = CreateThreadpoolWait(saw_wait, done, NULL);
    wait_result = 99;
    SetThreadpoolWait(wait, ev, NULL);
    SetEvent(ev);
    CHECK(WaitForSingleObject(done, 3000) == WAIT_OBJECT_0 && wait_result == WAIT_OBJECT_0, "the wait's callback: %ld", wait_result);
    u.QuadPart = (ULONGLONG)-200000;
    due.dwLowDateTime = u.LowPart; due.dwHighDateTime = u.HighPart;
    SetThreadpoolWait(wait, ev, &due);
    CHECK(WaitForSingleObject(done, 3000) == WAIT_OBJECT_0 && wait_result == WAIT_TIMEOUT, "the wait's timeout: %ld", wait_result);
    WaitForThreadpoolWaitCallbacks(wait, FALSE);
    CloseThreadpoolWait(wait);
    CloseHandle(done); CloseHandle(ev);
    // A pool of one thread, with a cleanup group.
    PTP_POOL pool = CreateThreadpool(NULL);
    SetThreadpoolThreadMaximum(pool, 1);
    CHECK(SetThreadpoolThreadMinimum(pool, 1), "SetThreadpoolThreadMinimum failed");
    PTP_CLEANUP_GROUP group = CreateThreadpoolCleanupGroup();
    TP_CALLBACK_ENVIRON environment;
    InitializeThreadpoolEnvironment(&environment);
    SetThreadpoolCallbackPool(&environment, pool);
    SetThreadpoolCallbackCleanupGroup(&environment, group, NULL);
    pool_count = 0; pool_most_inside = 0;
    for (int i = 0; i < 3; i++) {
        PTP_WORK w = CreateThreadpoolWork(counts_work, NULL, &environment);
        for (int j = 0; j < 50; j++) SubmitThreadpoolWork(w);
    }
    CloseThreadpoolCleanupGroupMembers(group, FALSE, NULL);
    CHECK(pool_count == 150, "%ld callbacks of the group's 150", pool_count);
    CHECK(pool_most_inside == 1, "%ld callbacks at once in a pool of one", pool_most_inside);
    CloseThreadpoolCleanupGroup(group);
    DestroyThreadpoolEnvironment(&environment);
    CloseThreadpool(pool);
    return 1;
}

// QueueUserWorkItem, RegisterWaitForSingleObject and timer queues.
static volatile LONG old_count, old_timeouts;
static DWORD WINAPI old_work(void *c) { InterlockedIncrement(&old_count); return 0; }
static void CALLBACK old_wait(void *c, BOOLEAN timed_out) { if (timed_out) InterlockedIncrement(&old_timeouts); else InterlockedIncrement(&old_count); }
static int legacy_pool(void) {
    old_count = 0;
    for (int i = 0; i < 100; i++) CHECK(QueueUserWorkItem(old_work, NULL, WT_EXECUTEDEFAULT), "QueueUserWorkItem failed");
    CHECK(until(&old_count, 100), "%ld work items of 100", old_count);
    // A wait that comes again for each signal.
    HANDLE ev = CreateEventW(NULL, FALSE, FALSE, NULL), registered;
    old_count = 0; old_timeouts = 0;
    CHECK(RegisterWaitForSingleObject(&registered, ev, old_wait, NULL, INFINITE, WT_EXECUTEDEFAULT), "RegisterWaitForSingleObject failed");
    for (int i = 1; i <= 5; i++) { SetEvent(ev); CHECK(until(&old_count, i), "signal %d had no callback", i); }
    CHECK(UnregisterWaitEx(registered, INVALID_HANDLE_VALUE), "UnregisterWaitEx failed");
    SetEvent(ev);
    Sleep(30);
    CHECK(old_count == 5, "a callback after the wait was unregistered");
    // One that times out, once.
    ResetEvent(ev);
    CHECK(RegisterWaitForSingleObject(&registered, ev, old_wait, NULL, 20, WT_EXECUTEONLYONCE), "RegisterWaitForSingleObject failed");
    CHECK(until(&old_timeouts, 1), "no timeout");
    Sleep(60);
    CHECK(old_timeouts == 1, "it timed out %ld times, not once", old_timeouts);
    UnregisterWaitEx(registered, INVALID_HANDLE_VALUE);
    CloseHandle(ev);
    // A timer queue.
    HANDLE queue = CreateTimerQueue(), timer;
    old_timeouts = 0;
    CHECK(CreateTimerQueueTimer(&timer, queue, old_wait, NULL, 10, 10, WT_EXECUTEDEFAULT), "CreateTimerQueueTimer failed");
    CHECK(until(&old_timeouts, 3), "the queue's timer fired %ld times", old_timeouts);
    CHECK(DeleteTimerQueueEx(queue, INVALID_HANDLE_VALUE), "DeleteTimerQueueEx failed");
    LONG then = old_timeouts;
    Sleep(40);
    CHECK(old_timeouts == then, "the timer fired after its queue went");
    return 1;
}

// Fibers: switches back and forth keep each one's registers, stack and fiber-local storage.
static void *main_fiber, *fibers[2];
static DWORD fls_slot;
static volatile long trail[4000];
static volatile int trail_at;
static void WINAPI fiber_body(void *data) {
    int me = (int)(INT_PTR)data;
    double sum = 0.5 * me;
    FlsSetValue(fls_slot, (void *)(INT_PTR)(100 + me));
    for (int i = 0; i < 1000; i++) {
        trail[trail_at++] = me;
        sum += 1.0;
        if (FlsGetValue(fls_slot) != (void *)(INT_PTR)(100 + me)) trail[trail_at++] = -1;
        SwitchToFiber(main_fiber);
    }
    trail[trail_at++] = sum == 0.5 * me + 1000.0 ? 10 + me : -2;
    SwitchToFiber(main_fiber);
}
static int fiber_switches(void) {
    int x = 5;
    main_fiber = ConvertThreadToFiber(&x);
    CHECK(main_fiber != NULL && IsThreadAFiber(), "the thread didn't become a fiber");
    CHECK(GetCurrentFiber() == main_fiber && GetFiberData() == &x, "GetCurrentFiber or GetFiberData is wrong");
    fls_slot = FlsAlloc(NULL);
    FlsSetValue(fls_slot, (void *)42);
    fibers[0] = CreateFiber(0, fiber_body, (void *)1);
    fibers[1] = CreateFiber(0, fiber_body, (void *)2);
    CHECK(fibers[0] && fibers[1], "no fibers");
    trail_at = 0;
    double mine = 3.0;
    for (int i = 0; i < 1001; i++) {
        SwitchToFiber(fibers[0]);
        SwitchToFiber(fibers[1]);
        mine += 2.0;
    }
    CHECK(trail_at == 2002, "%d steps of 2002", trail_at);
    for (int i = 0; i < 2000; i++) CHECK(trail[i] == 1 + (i & 1), "step %d was fiber %ld", i, trail[i]);
    CHECK(trail[2000] == 11 && trail[2001] == 12, "a fiber lost its registers: %ld %ld", trail[2000], trail[2001]);
    CHECK(mine == 3.0 + 2002.0, "the main fiber lost its registers");
    CHECK(FlsGetValue(fls_slot) == (void *)42, "the main fiber's storage changed");
    DeleteFiber(fibers[0]);
    DeleteFiber(fibers[1]);
    CHECK(ConvertFiberToThread() && !IsThreadAFiber(), "ConvertFiberToThread failed");
    FlsFree(fls_slot);
    return 1;
}

// GetThreadContext and SetThreadContext on a suspended thread.
static volatile LONG landed;
static void landing(void) { landed = 1; ExitThread(55); }
static int contexts(void) {
    spins = 0; stop_spinning = 0; landed = 0;
    HANDLE h = start(spinner, NULL);
    Sleep(20);
    SuspendThread(h);
    CONTEXT c = { .ContextFlags = CONTEXT_FULL };
    CHECK(GetThreadContext(h, &c), "GetThreadContext failed: %lu", GetLastError());
    CHECK(c.WHERE != 0 && c.STACK != 0 && c.ContextFlags == CONTEXT_FULL, "rip %llx rsp %llx", c.WHERE, c.STACK);
    LONG64 at = spins;
    Sleep(20);
    CHECK(spins == at, "the thread ran while suspended");
    c.WHERE = (DWORD64)landing;
    c.STACK = (c.STACK & ~15ULL) - LANDING;
    CHECK(SetThreadContext(h, &c), "SetThreadContext failed");
    ResumeThread(h);
    CHECK(WaitForSingleObject(h, 5000) == WAIT_OBJECT_0, "the thread didn't end");
    DWORD code = 0;
    GetExitCodeThread(h, &code);
    CHECK(landed && code == 55, "the thread went on elsewhere: code %lu", code);
    CloseHandle(h);
    // The calling thread's own registers.
    CONTEXT mine = { .ContextFlags = CONTEXT_CONTROL };
    CHECK(GetThreadContext(GetCurrentThread(), &mine) && mine.STACK > (DWORD64)&mine - 0x10000 && mine.STACK < (DWORD64)&mine + 0x10000, "own context's stack is elsewhere");
    return 1;
}

// Priorities, names, times, stack limits, and SignalObjectAndWait.
static HANDLE ping2, pong2;
static DWORD WINAPI signals_back(void *arg) {
    for (int i = 0; i < 1000; i++) if (WaitForSingleObject(ping2, 5000) != WAIT_OBJECT_0 || !SetEvent(pong2)) return 1;
    return 0;
}
static int thread_details(void) {
    CHECK(SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL) && GetThreadPriority(GetCurrentThread()) == THREAD_PRIORITY_ABOVE_NORMAL, "priority");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
    CHECK(SUCCEEDED(SetThreadDescription(GetCurrentThread(), L"stress main")), "SetThreadDescription failed");
    WCHAR *name = NULL;
    CHECK(SUCCEEDED(GetThreadDescription(GetCurrentThread(), &name)) && name && wcscmp(name, L"stress main") == 0, "the description came back otherwise");
    LocalFree(name);
    FILETIME made, ended, kernel, user;
    CHECK(GetThreadTimes(GetCurrentThread(), &made, &ended, &kernel, &user) && (made.dwHighDateTime | made.dwLowDateTime) != 0, "GetThreadTimes");
    ULONG_PTR low = 0, high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    CHECK(low < (ULONG_PTR)&low && (ULONG_PTR)&low < high, "the stack limits %llx-%llx miss %p", (unsigned long long)low, (unsigned long long)high, (void *)&low);
    ULONG guarantee = 0x10000;
    CHECK(SetThreadStackGuarantee(&guarantee), "SetThreadStackGuarantee failed");
    ping2 = CreateEventW(NULL, FALSE, FALSE, NULL);
    pong2 = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE h = start(signals_back, NULL);
    for (int i = 0; i < 1000; i++) CHECK(SignalObjectAndWait(ping2, pong2, 5000, FALSE) == WAIT_OBJECT_0, "SignalObjectAndWait at %d", i);
    DWORD code = 9;
    WaitForSingleObject(h, 5000);
    GetExitCodeThread(h, &code);
    CHECK(code == 0, "the other side failed");
    CHECK(GetThreadTimes(h, &made, &ended, &kernel, &user) && (ended.dwHighDateTime | ended.dwLowDateTime) != 0, "an ended thread has no end time");
    CloseHandle(h); CloseHandle(ping2); CloseHandle(pong2);
    return 1;
}

static const struct { const char *name; int (*run)(void); } checks[] = {
    { "atomics", atomics }, { "compare_swap", compare_swap }, { "critical_sections", critical_sections },
    { "srw_locks", srw_locks }, { "condition_variables", condition_variables }, { "events", events },
    { "semaphores", semaphores }, { "mutexes", mutexes }, { "storage", storage }, { "addresses", addresses },
    { "init_once", init_once }, { "ordering", ordering }, { "suspension", suspension }, { "apc_delivery", apc_delivery },
    { "crt_threads", crt_threads }, { "code_under_threads", code_under_threads }, { "many_threads", many_threads },
    { "waitable_timers", waitable_timers }, { "completion_ports", completion_ports }, { "vista_pool", vista_pool },
    { "legacy_pool", legacy_pool }, { "fiber_switches", fiber_switches }, { "contexts", contexts },
    { "thread_details", thread_details },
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
