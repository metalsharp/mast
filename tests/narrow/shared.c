// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What stays in the program's memory and Mast uses too, in both kinds of processes: locks, lists, OVERLAPPED, packets of
// completion ports. What it prints is the same for both, see shared.txt. Each structure lies between guards, so that one
// written in the wrong layout is seen.
#define _WIN32_WINNT 0x0A00
#include <windows.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[512];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
#define GUARD 0x5AA55AA5
#define GUARDED(type, name) struct { DWORD before[2]; type it __attribute__((aligned(16))); DWORD after[4]; } name = {{GUARD, GUARD}, {0}, {GUARD, GUARD, GUARD, GUARD}}
#define WHOLE(name) ((name).before[1] == GUARD && *(DWORD *)(&(name).it + 1) == GUARD && (name).after[3] == GUARD)
#define KERNEL(name) ((void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), name))

static CRITICAL_SECTION section;
static SRWLOCK lock = SRWLOCK_INIT;
static CONDITION_VARIABLE full = CONDITION_VARIABLE_INIT;
static LONG total, alone, items;

static DWORD WINAPI tries(void *given) { BOOL got = TryEnterCriticalSection(given); if (got) LeaveCriticalSection(given); return got; }
static DWORD WINAPI adds(void *given) {
    for (int i = 0; i < 2000; i++) {
        EnterCriticalSection(&section);
        total++;
        LeaveCriticalSection(&section);
        AcquireSRWLockExclusive(&lock);
        alone++;
        ReleaseSRWLockExclusive(&lock);
        AcquireSRWLockShared(&lock);
        ReleaseSRWLockShared(&lock);
    }
    return 0;
}
static DWORD run(LPTHREAD_START_ROUTINE f, void *given) {
    DWORD code = 99;
    HANDLE t = CreateThread(NULL, 0, f, given, 0, NULL);
    WaitForSingleObject(t, 10000);
    GetExitCodeThread(t, &code);
    CloseHandle(t);
    return code;
}
static DWORD WINAPI gives(void *given) {
    for (int i = 0; i < 3; i++) {
        Sleep(5);
        EnterCriticalSection(&section);
        items++;
        LeaveCriticalSection(&section);
        WakeConditionVariable(&full);
    }
    Sleep(5);
    AcquireSRWLockExclusive(&lock);
    items = 50;
    ReleaseSRWLockExclusive(&lock);
    WakeAllConditionVariable(&full);
    return 0;
}

static void locks(void) {
    GUARDED(CRITICAL_SECTION, c);
    BOOL made = InitializeCriticalSectionAndSpinCount(&c.it, 400);
    say("section %d %d %d %d %d\r\n", made, c.it.LockCount, c.it.RecursionCount, c.it.OwningThread == NULL, (int)c.it.SpinCount);
    EnterCriticalSection(&c.it);
    EnterCriticalSection(&c.it);
    say("entered %d %d, another %d\r\n", c.it.RecursionCount, (DWORD)(ULONG_PTR)c.it.OwningThread == GetCurrentThreadId(), run(tries, &c.it));
    LeaveCriticalSection(&c.it);
    LeaveCriticalSection(&c.it);
    int spins = SetCriticalSectionSpinCount(&c.it, 100);
    say("left %d, another %d, spins %d %d, ", c.it.RecursionCount, run(tries, &c.it), spins, (int)c.it.SpinCount);
    DeleteCriticalSection(&c.it);
    say("whole %d\r\n", WHOLE(c));

    InitializeCriticalSection(&section);
    HANDLE threads[4];
    for (int i = 0; i < 4; i++) threads[i] = CreateThread(NULL, 0, adds, NULL, 0, NULL);
    DWORD ended = WaitForMultipleObjects(4, threads, TRUE, 30000);
    for (int i = 0; i < 4; i++) CloseHandle(threads[i]);
    say("four threads %d: %d %d\r\n", ended, total, alone);

    GUARDED(SRWLOCK, w);
    AcquireSRWLockShared(&w.it);
    AcquireSRWLockShared(&w.it);
    BOOL refused = !TryAcquireSRWLockExclusive(&w.it);
    ReleaseSRWLockShared(&w.it);
    ReleaseSRWLockShared(&w.it);
    BOOL got = TryAcquireSRWLockExclusive(&w.it), shared = TryAcquireSRWLockShared(&w.it);
    ReleaseSRWLockExclusive(&w.it);
    say("slim %d %d %d, free %d, whole %d\r\n", refused, got, shared, w.it.Ptr == NULL, WHOLE(w));

    GUARDED(CONDITION_VARIABLE, v);
    InitializeConditionVariable(&v.it);
    EnterCriticalSection(&section);
    BOOL slept = SleepConditionVariableCS(&v.it, &section, 10);
    say("condition %d %d, whole %d\r\n", slept, GetLastError(), WHOLE(v));
    HANDLE giver = CreateThread(NULL, 0, gives, NULL, 0, NULL);
    while (items < 3) SleepConditionVariableCS(&full, &section, 5000);
    LeaveCriticalSection(&section);
    AcquireSRWLockShared(&lock);
    while (items < 50) SleepConditionVariableSRW(&full, &lock, 5000, CONDITION_VARIABLE_LOCKMODE_SHARED);
    ReleaseSRWLockShared(&lock);
    WaitForSingleObject(giver, 5000);
    CloseHandle(giver);
    say("items %d\r\n", items);
}

static int inits;
static BOOL CALLBACK first(INIT_ONCE *once, void *given, void **context) {
    inits++;
    if (context) *context = given;
    return inits > 1;
}
static SYNCHRONIZATION_BARRIER barrier;
static LONG lasts;
static DWORD WINAPI meets(void *given) {
    BOOL (WINAPI *enter)(SYNCHRONIZATION_BARRIER *, DWORD) = KERNEL("EnterSynchronizationBarrier");
    for (int i = 0; i < 20; i++) if (enter(&barrier, 0)) InterlockedIncrement(&lasts);
    return 0;
}
static volatile LONG watched;
static DWORD WINAPI wakes(void *given) {
    void (WINAPI *wake)(void *) = KERNEL("WakeByAddressAll");
    if (!wake) wake = (void *)GetProcAddress(LoadLibraryW(L"api-ms-win-core-synch-l1-2-0.dll"), "WakeByAddressAll");
    Sleep(10);
    watched = 1;
    wake((void *)&watched);
    return 0;
}
static void once(void) {
    GUARDED(INIT_ONCE, o);
    static int thing;
    void *context = &context;
    BOOL a = InitOnceExecuteOnce(&o.it, first, &thing, &context);
    BOOL b = InitOnceExecuteOnce(&o.it, first, &thing, &context);
    BOOL same = context == &thing;
    context = NULL;
    BOOL c = InitOnceExecuteOnce(&o.it, first, NULL, &context);
    say("once %d %d %d, ran %d, context %d %d, whole %d\r\n", a, b, c, inits, same, context == &thing, WHOLE(o));
    GUARDED(INIT_ONCE, p);
    BOOL pending = 7;
    BOOL d = InitOnceBeginInitialize(&p.it, 0, &pending, &context), was = pending;
    BOOL e = InitOnceComplete(&p.it, 0, &thing);
    context = NULL;
    BOOL f = InitOnceBeginInitialize(&p.it, INIT_ONCE_CHECK_ONLY, &pending, &context);
    say("begun %d %d, complete %d, checked %d %d %d, whole %d\r\n", d, was, e, f, pending, context == &thing, WHOLE(p));

    BOOL (WINAPI *make)(SYNCHRONIZATION_BARRIER *, LONG, LONG) = KERNEL("InitializeSynchronizationBarrier");
    make(&barrier, 3, -1);
    HANDLE t[3];
    for (int i = 0; i < 3; i++) t[i] = CreateThread(NULL, 0, meets, NULL, 0, NULL);
    DWORD ended = WaitForMultipleObjects(3, t, TRUE, 10000);
    for (int i = 0; i < 3; i++) CloseHandle(t[i]);
    say("barrier %d, last %d\r\n", ended, lasts);

    BOOL (WINAPI *wait)(volatile void *, void *, SIZE_T, DWORD) = (void *)GetProcAddress(LoadLibraryW(L"api-ms-win-core-synch-l1-2-0.dll"), "WaitOnAddress");
    LONG old = 0;
    HANDLE w = CreateThread(NULL, 0, wakes, NULL, 0, NULL);
    while (watched == 0) wait(&watched, &old, 4, 5000);
    old = 1;
    BOOL late = wait(&watched, &old, 4, 10);
    say("address %d, late %d %d\r\n", watched, late, GetLastError());
    WaitForSingleObject(w, 5000);
    CloseHandle(w);
}

typedef struct { SLIST_ENTRY link; int number; } __attribute__((aligned(16))) item;
static void lists(void) {
    GUARDED(SLIST_HEADER, h);
    static item it[4] __attribute__((aligned(16)));
    InitializeSListHead(&h.it);
    BOOL empty = InterlockedPopEntrySList(&h.it) == NULL;
    for (int i = 0; i < 4; i++) { it[i].number = i + 1; InterlockedPushEntrySList(&h.it, &it[i].link); }
    int depth = QueryDepthSList(&h.it), popped = ((item *)InterlockedPopEntrySList(&h.it))->number, sum = 0, n = 0;
    for (SLIST_ENTRY *e = InterlockedFlushSList(&h.it); e; e = e->Next) { sum = 10 * sum + ((item *)e)->number; n++; }
    say("list %d, depth %d, first %d, then %d of %d, left %d, whole %d\r\n", empty, depth, popped, sum, n, QueryDepthSList(&h.it), WHOLE(h));
}

// The interlocked functions, which only a 32-bit kernel32 exports.
static void interlocked(void) {
    LONG v = 5, a, b, c, d, e;
    LONGLONG big = 0x100000002LL, old;
#ifdef _WIN64
    a = InterlockedIncrement(&v), b = InterlockedDecrement(&v), c = InterlockedExchange(&v, 9), d = InterlockedExchangeAdd(&v, -3);
    e = InterlockedCompareExchange(&v, 70, 6);
    old = InterlockedCompareExchange64(&big, 0x300000004LL, 0x100000002LL);
#else
    LONG (WINAPI *up)(LONG *) = KERNEL("InterlockedIncrement"), (WINAPI *down)(LONG *) = KERNEL("InterlockedDecrement");
    LONG (WINAPI *swap)(LONG *, LONG) = KERNEL("InterlockedExchange"), (WINAPI *add)(LONG *, LONG) = KERNEL("InterlockedExchangeAdd");
    LONG (WINAPI *compare)(LONG *, LONG, LONG) = KERNEL("InterlockedCompareExchange");
    LONGLONG (WINAPI *compare64)(LONGLONG *, LONGLONG, LONGLONG) = KERNEL("InterlockedCompareExchange64");
    if (!up || !down || !swap || !add || !compare || !compare64) { say("interlocked: not all exported\r\n"); return; }
    a = up(&v), b = down(&v), c = swap(&v, 9), d = add(&v, -3), e = compare(&v, 70, 6);
    old = compare64(&big, 0x300000004LL, 0x100000002LL);
#endif
    say("interlocked %d %d %d %d %d %d, 64 bits %d %d\r\n", a, b, c, d, e, v, old == 0x100000002LL, big == 0x300000004LL);
}

static int completions;
static DWORD completed_error, completed_count;
static OVERLAPPED *completed_with;
static void CALLBACK completed(DWORD error, DWORD count, OVERLAPPED *o) { completions++; completed_error = error; completed_count = count; completed_with = o; }

static void files(void) {
    char path[MAX_PATH], temp[MAX_PATH], text[32];
    DWORD did = 0;
    GetTempPathA(MAX_PATH, temp);
    wsprintfA(path, "%smast-shared.bin", temp);
    HANDLE f = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    GUARDED(OVERLAPPED, o);
    HANDLE event = CreateEventW(NULL, TRUE, FALSE, NULL);
    o.it.hEvent = event;
    BOOL ok = WriteFile(f, "0123456789abcdef", 16, NULL, &o.it) || GetLastError() == ERROR_IO_PENDING;
    BOOL end = GetOverlappedResult(f, &o.it, &did, TRUE);
    say("written %d %d %d, status %d %d, event %d %d, whole %d\r\n", ok, end, did, (int)o.it.Internal, (int)o.it.InternalHigh,
        o.it.hEvent == event, WaitForSingleObject(event, 0), WHOLE(o));
    memset(text, 0, sizeof text);
    o.it.Offset = 10;
    ok = ReadFile(f, text, 4, NULL, &o.it) || GetLastError() == ERROR_IO_PENDING;
    end = GetOverlappedResult(f, &o.it, &did, TRUE);
    say("read %d %d %d %s, whole %d\r\n", ok, end, did, text, WHOLE(o));
    o.it.Offset = 100;
    ok = ReadFile(f, text, 4, NULL, &o.it) || GetLastError() == ERROR_IO_PENDING;
    end = GetOverlappedResult(f, &o.it, &did, TRUE);
    say("past the end %d %d, %X\r\n", end, GetLastError(), (DWORD)o.it.Internal);
    memset(text, 0, sizeof text);
    o.it.Offset = 2;
    o.it.hEvent = (HANDLE)(ULONG_PTR)0x1234;
    ok = ReadFileEx(f, text, 3, &o.it, completed);
    DWORD slept = SleepEx(1000, TRUE);
    say("routine %d %X, %d %d %d %d, %s, event %X, whole %d\r\n", ok, slept, completions, completed_error, completed_count, completed_with == &o.it, text,
        (int)(ULONG_PTR)o.it.hEvent, WHOLE(o));

    // A completion port.
    HANDLE port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);
    HANDLE joined = CreateIoCompletionPort(f, port, 0x7654321, 0);
    o.it.Offset = 6;
    o.it.hEvent = NULL;
    ok = ReadFile(f, text, 5, NULL, &o.it) || GetLastError() == ERROR_IO_PENDING;
    struct { DWORD before; ULONG_PTR it; DWORD after; } key = {GUARD, 0, GUARD};
    struct { DWORD before; OVERLAPPED *it; DWORD after; } with = {GUARD, 0, GUARD};
    BOOL packet = GetQueuedCompletionStatus(port, &did, &key.it, &with.it, 1000);
    say("port %d, packet %d %d, key %X %X, overlapped %d %X\r\n", joined == port, packet, did, (int)key.it, key.after, with.it == &o.it, with.after);
    for (int i = 1; i < 4; i++) PostQueuedCompletionStatus(port, 100 * i, i, (OVERLAPPED *)(ULONG_PTR)(16 * i));
    OVERLAPPED_ENTRY entries[4];
    ULONG n = 0;
    memset(entries, 0xCC, sizeof entries);
    packet = GetQueuedCompletionStatusEx(port, entries, 3, &n, 1000, FALSE);
    say("entries %d %d:", packet, n);
    for (int i = 0; i < 3; i++) say(" %d %X %d", (int)entries[i].lpCompletionKey, (int)(ULONG_PTR)entries[i].lpOverlapped, entries[i].dwNumberOfBytesTransferred);
    say(", the fourth %X\r\n", (int)entries[3].lpCompletionKey);
    packet = GetQueuedCompletionStatus(port, &did, &key.it, &with.it, 5);
    say("none %d %d %d\r\n", packet, GetLastError(), with.it == NULL);
    CloseHandle(f);

    // A pipe, whose requests end later.
    HANDLE server = CreateNamedPipeA("\\\\.\\pipe\\mast-shared", PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, NULL);
    GUARDED(OVERLAPPED, c);
    c.it.hEvent = event;
    ResetEvent(event);
    ok = ConnectNamedPipe(server, &c.it);
    DWORD error = GetLastError();
    HANDLE client = CreateFileA("\\\\.\\pipe\\mast-shared", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    end = GetOverlappedResult(server, &c.it, &did, TRUE);
    say("connect %d %d, then %d\r\n", ok, error, end);
    ResetEvent(event);
    memset(text, 0, sizeof text);
    ok = ReadFile(server, text, 20, NULL, &c.it);
    error = GetLastError();
    BOOL there = GetOverlappedResult(server, &c.it, &did, FALSE);
    say("pipe %d %d, pending %X, incomplete %d %d\r\n", ok, error, (int)c.it.Internal, there, GetLastError());
    WriteFile(client, "through", 7, &did, NULL);
    end = GetOverlappedResult(server, &c.it, &did, TRUE);
    say("came %d %d %s, whole %d\r\n", end, did, text, WHOLE(c));
    ReadFile(server, text, 20, NULL, &c.it);
    BOOL cancelled = CancelIoEx(server, &c.it);
    end = GetOverlappedResult(server, &c.it, &did, TRUE);
    say("cancelled %d, %d %d\r\n", cancelled, end, GetLastError());
    CloseHandle(client);
    CloseHandle(server);
    CloseHandle(event);

    // A job: its port, its limits and its processes.
    HANDLE job = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_ASSOCIATE_COMPLETION_PORT to = {(void *)0x777, port};
    ok = SetInformationJobObject(job, JobObjectAssociateCompletionPortInformation, &to, sizeof to);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits, back;
    memset(&limits, 0, sizeof limits);
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_ACTIVE_PROCESS | JOB_OBJECT_LIMIT_JOB_MEMORY | JOB_OBJECT_LIMIT_PRIORITY_CLASS;
    limits.BasicLimitInformation.ActiveProcessLimit = 5;
    limits.BasicLimitInformation.PriorityClass = NORMAL_PRIORITY_CLASS;
    limits.JobMemoryLimit = 0x10000000;
    BOOL set = SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);
    BOOL asked = QueryInformationJobObject(job, JobObjectExtendedLimitInformation, &back, sizeof back, &did);
    say("job %d %d %d %d, limits %d %d %X\r\n", ok, set, asked, did == sizeof back, back.BasicLimitInformation.ActiveProcessLimit,
        back.BasicLimitInformation.PriorityClass, (int)back.JobMemoryLimit);
    ok = AssignProcessToJobObject(job, GetCurrentProcess());
    struct { DWORD all, given; ULONG_PTR ids[4]; } list;
    asked = QueryInformationJobObject(job, JobObjectBasicProcessIdList, &list, sizeof list, &did);
    say("processes %d %d %d %d %d\r\n", ok, asked, list.all, list.given, list.ids[0] == GetCurrentProcessId());
    CloseHandle(port);
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    locks();
    once();
    lists();
    interlocked();
    files();
    say("done\r\n");
    ExitProcess(0);
}
