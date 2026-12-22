// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What calls the program back or keeps its layout in the program's memory: the thread pool, timer queues, fibers with their
// storage, APCs, thread contexts, lists of processes and modules, attribute lists, and arrays of pointers. What it prints is
// the same for 32-bit and 64-bit programs, see threads.txt.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <psapi.h>
#include <shellapi.h>
#include <tlhelp32.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
void *memcpy(void *to, const void *from, size_t n) { volatile char *p = to; const char *q = from; while (n--) *p++ = *q++; return to; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[600];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
#define GUARD 0x5AA55AA5
#define MARK ((void *)(ULONG_PTR)0x1234567)

static LONG works, timers, waits, simple, queued;
static BOOL right = TRUE;
static void CALLBACK work(PTP_CALLBACK_INSTANCE i, void *given, PTP_WORK w) { if (given != MARK || !w || !i) right = FALSE; InterlockedIncrement(&works); }
static void CALLBACK timer(PTP_CALLBACK_INSTANCE i, void *given, PTP_TIMER t) { if (given != MARK || !t || !i) right = FALSE; InterlockedIncrement(&timers); }
static void CALLBACK waited(PTP_CALLBACK_INSTANCE i, void *given, PTP_WAIT w, TP_WAIT_RESULT r) { if (given != MARK || !w || !i || r != WAIT_OBJECT_0) right = FALSE; InterlockedIncrement(&waits); }
static void CALLBACK once(PTP_CALLBACK_INSTANCE i, void *given) { if (given != MARK || !i) right = FALSE; InterlockedIncrement(&simple); }
static DWORD WINAPI item(void *given) { if (given != MARK) right = FALSE; InterlockedIncrement(&queued); return 0; }
static void CALLBACK tick(void *given, BOOLEAN fired) { if (given != MARK || !fired) right = FALSE; InterlockedIncrement(&queued); }

static void pool(void) {
    PTP_WORK w = CreateThreadpoolWork(work, MARK, NULL);
    for (int i = 0; i < 20; i++) SubmitThreadpoolWork(w);
    WaitForThreadpoolWorkCallbacks(w, FALSE);
    CloseThreadpoolWork(w);
    PTP_TIMER t = CreateThreadpoolTimer(timer, MARK, NULL);
    ULARGE_INTEGER due;
    due.QuadPart = (ULONGLONG)-100000;
    FILETIME f = { due.LowPart, due.HighPart };
    SetThreadpoolTimer(t, &f, 0, 0);
    Sleep(300);
    WaitForThreadpoolTimerCallbacks(t, FALSE);
    CloseThreadpoolTimer(t);
    HANDLE event = CreateEventW(NULL, FALSE, FALSE, NULL);
    PTP_WAIT a = CreateThreadpoolWait(waited, MARK, NULL);
    SetThreadpoolWait(a, event, NULL);
    SetEvent(event);
    for (int i = 0; i < 100 && !waits; i++) Sleep(20);
    CloseThreadpoolWait(a);
    TrySubmitThreadpoolCallback(once, MARK, NULL);
    for (int i = 0; i < 100 && !simple; i++) Sleep(20);
    say("pool %d %d %d %d, right %d\r\n", works, timers, waits, simple, right);

    QueueUserWorkItem(item, MARK, 0);
    HANDLE queue = CreateTimerQueue(), one = NULL;
    BOOL made = CreateTimerQueueTimer(&one, queue, tick, MARK, 20, 0, 0);
    for (int i = 0; i < 100 && queued < 2; i++) Sleep(20);
    BOOL gone = DeleteTimerQueueEx(queue, INVALID_HANDLE_VALUE);
    say("queues %d, made %d %d, gone %d, right %d\r\n", queued, made, one != NULL, gone, right);
}

static void *first, *second;
static DWORD slot, freed;
static ULONG_PTR sum;
static void WINAPI forget(void *value) { freed += (DWORD)(ULONG_PTR)value; }
static void WINAPI fiber(void *given) {
    int here[64];
    for (int i = 0; i < 64; i++) here[i] = i;
    if (GetCurrentFiber() != second || GetFiberData() != given || !IsThreadAFiber()) right = FALSE;
    if (FlsGetValue(slot)) right = FALSE;
    FlsSetValue(slot, (void *)(ULONG_PTR)5);
    for (;;) {
        // The stack that the thread's block names is the fiber's own.
        NT_TIB *tib = (NT_TIB *)NtCurrentTeb();
        if ((char *)here >= (char *)tib->StackBase || (char *)here < (char *)tib->StackLimit) right = FALSE;
        for (int i = 0; i < 64; i++) sum += here[i];
        if (FlsGetValue(slot) != (void *)(ULONG_PTR)5) right = FALSE;
        SwitchToFiber(first);
    }
}
static void fibers(void) {
    right = TRUE;
    slot = FlsAlloc(forget);
    FlsSetValue(slot, (void *)(ULONG_PTR)3);
    first = ConvertThreadToFiber(MARK);
    void *data = GetFiberData();
    second = CreateFiber(0, fiber, (void *)(ULONG_PTR)0x7654321);
    for (int i = 0; i < 3; i++) SwitchToFiber(second);
    BOOL same = FlsGetValue(slot) == (void *)(ULONG_PTR)3;
    DeleteFiber(second);
    DWORD after = freed;
    FlsFree(slot);
    say("fibers %u, data %d, own %d, freed %u %u, right %d, back %d\r\n", (DWORD)sum, data == MARK, same, after, freed, right, ConvertFiberToThread());
}

static ULONG_PTR told;
static void CALLBACK apc(ULONG_PTR given) { told += given; }
static HANDLE ready;
static DWORD WINAPI sleeps(void *given) { SetEvent(ready); DWORD r = SleepEx(5000, TRUE); return r == WAIT_IO_COMPLETION && told == 0x1234567 && given == MARK; }
static volatile LONG turning = 1;
static DWORD WINAPI turns(void *given) { (void)given; while (turning) YieldProcessor(); return 6; }
static void apcs(void) {
    DWORD code = 9;
    ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE t = CreateThread(NULL, 0, sleeps, MARK, 0, NULL);
    WaitForSingleObject(ready, 5000);
    DWORD put = QueueUserAPC(apc, t, 0x1234567);
    WaitForSingleObject(t, 6000);
    GetExitCodeThread(t, &code);
    t = CreateThread(NULL, 0, turns, NULL, 0, NULL);
    Sleep(50);
    struct { DWORD before[4]; CONTEXT c __attribute__((aligned(16))); DWORD after[4]; } x;
    memset(&x, 0xA5, sizeof x);
    x.before[3] = x.after[0] = GUARD;
    x.c.ContextFlags = CONTEXT_FULL;
    DWORD held = SuspendThread(t);
    BOOL got = GetThreadContext(t, &x.c);
#ifdef __i386__
    ULONG_PTR ip = x.c.Eip, sp = x.c.Esp;
#else
    ULONG_PTR ip = x.c.Rip, sp = x.c.Rsp;
#endif
    MEMORY_BASIC_INFORMATION m, n;
    VirtualQuery((void *)turns, &m, sizeof m);
    VirtualQuery((void *)ip, &n, sizeof n);
    // It turns in the program, unless it was seen in a call.
    BOOL inside = n.AllocationBase == m.AllocationBase, stack = VirtualQuery((void *)sp, &n, sizeof n) && n.State == MEM_COMMIT && n.Protect == PAGE_READWRITE;
    BOOL set = SetThreadContext(t, &x.c);
    turning = 0;
    DWORD left = ResumeThread(t), end = 0;
    WaitForSingleObject(t, 5000);
    GetExitCodeThread(t, &end);
    say("apc %d %u, context %d %u %u %d: %d %d, whole %d, end %u\r\n", put != 0, code, got, held, left, set, inside, stack, x.before[3] == GUARD && x.after[0] == GUARD, end);
}

static void lists(void) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS | TH32CS_SNAPMODULE | TH32CS_SNAPTHREAD, 0);
    struct { PROCESSENTRY32W it; DWORD after; } p = { { sizeof p.it }, GUARD };
    struct { MODULEENTRY32W it; DWORD after; } m = { { sizeof m.it }, GUARD };
    struct { THREADENTRY32 it; DWORD after; } t = { { sizeof t.it }, GUARD };
    int own = 0, kernel = 0, thread = 0;
    for (BOOL ok = Process32FirstW(s, &p.it); ok; ok = Process32NextW(s, &p.it)) own += p.it.th32ProcessID == GetCurrentProcessId();
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    for (BOOL ok = Module32FirstW(s, &m.it); ok; ok = Module32NextW(s, &m.it)) kernel += m.it.hModule == k && m.it.modBaseAddr == (BYTE *)k && !lstrcmpiW(m.it.szModule, L"kernel32.dll");
    for (BOOL ok = Thread32First(s, &t.it); ok; ok = Thread32Next(s, &t.it)) thread += t.it.th32ThreadID == GetCurrentThreadId();
    CloseHandle(s);
    HMODULE all[256];
    DWORD size = 0;
    int listed = 0;
    BOOL ok = K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &size);
    for (DWORD i = 0; i < size / sizeof *all && i < 256; i++) listed += all[i] == k;
    struct { MODULEINFO it; DWORD after; } i = { { 0 }, GUARD };
    BOOL info = K32GetModuleInformation(GetCurrentProcess(), k, &i.it, sizeof i.it);
    HMODULE by = NULL;
    BOOL from = GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (void *)GetProcAddress(k, "Sleep"), &by);
    say("lists %d %d %d, whole %d\r\n", own, kernel, thread, p.after == GUARD && m.after == GUARD && t.after == GUARD);
    say("modules %d %d, %d %d %d, from %d %d\r\n", ok, listed, info, i.it.lpBaseOfDll == k && i.it.SizeOfImage, i.after == GUARD, from, by != NULL);
}

static void memory(void) {
    HLOCAL l = LocalAlloc(LMEM_MOVEABLE | LMEM_ZEROINIT, 100);
    char *p = LocalLock(l);
    p[99] = 7;
    BOOL same = LocalHandle(p) == l;
    LocalUnlock(l);
    l = LocalReAlloc(l, 5000, LMEM_MOVEABLE);
    p = LocalLock(l);
    say("local %d %d %d", same, p[99], LocalSize(l) >= 5000);
    LocalUnlock(l);
    say(" %d\r\n", LocalFree(l) == NULL);
    HANDLE h = HeapCreate(0, 0, 0);
    void *block = HeapAlloc(h, 0, 777);
    struct { PROCESS_HEAP_ENTRY it; DWORD after; } e = { { 0 }, GUARD };
    int found = 0;
    HeapLock(h);
    for (int i = 0; i < 10000 && HeapWalk(h, &e.it); i++) found += e.it.wFlags & PROCESS_HEAP_ENTRY_BUSY && e.it.lpData == block && e.it.cbData >= 777;
    DWORD error = GetLastError();
    HeapUnlock(h);
    say("heap %d, end %u, whole %d\r\n", found, error, e.after == GUARD);
    HeapDestroy(h);
    void *secret = EncodePointer(MARK);
    say("pointer %d %d\r\n", secret != MARK, DecodePointer(secret) == MARK);
    struct { SYSTEM_INFO it; DWORD after; } s = { { { 0 } }, GUARD };
    GetSystemInfo(&s.it);
    MEMORY_BASIC_INFORMATION m;
    BOOL sound = TRUE;
    // Regions follow each other to the end of the program's addresses.
    for (ULONG_PTR at = 0; at < (ULONG_PTR)s.it.lpMaximumApplicationAddress;) {
        if (!VirtualQuery((void *)at, &m, sizeof m) || (ULONG_PTR)m.BaseAddress != at || !m.RegionSize) { sound = at + 0x10000 > (ULONG_PTR)s.it.lpMaximumApplicationAddress; break; }
        if (at + m.RegionSize < at) break;
        at += m.RegionSize;
    }
    say("system %u, whole %d, regions %d\r\n", s.it.dwPageSize, s.after == GUARD, sound);
}

static void arrays(void) {
    int n = 0;
    WCHAR **list = CommandLineToArgvW(L"one \"two words\" \\\"three", &n);
    say("arguments %d: %ls, %ls, %ls, %d\r\n", n, list[0], list[1], list[2], list[3] == NULL);
    LocalFree(list);
    DWORD_PTR given[] = { (DWORD_PTR)"text", 42, (DWORD_PTR)L"wide" };
    char text[100];
    FormatMessageA(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, "%1 %2!u! %3!ls! %1", 0, 0, text, sizeof text, (va_list *)given);
    say("message %s\r\n", text);
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = HeapAlloc(GetProcessHeap(), 0, size + 4);
    *(DWORD *)((char *)attributes + size) = GUARD;
    BOOL made = InitializeProcThreadAttributeList(attributes, 1, 0, &size);
    // A child that gets one file and not the other.
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    WCHAR temp[2][MAX_PATH];
    HANDLE file[2];
    for (int i = 0; i < 2; i++) {
        GetTempPathW(MAX_PATH - 20, temp[i]);
        lstrcatW(temp[i], i ? L"mast-no" : L"mast-yes");
        file[i] = CreateFileW(temp[i], GENERIC_READ | GENERIC_WRITE, 0, &sa, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    }
    HANDLE yes = file[0], no = file[1];
    BOOL updated = UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &yes, sizeof yes, NULL, NULL);
    STARTUPINFOEXW x = { { sizeof x } };
    x.lpAttributeList = attributes;
    PROCESS_INFORMATION pi;
    WCHAR program[MAX_PATH], line[MAX_PATH + 60];
    char numbers[60];
    GetModuleFileNameW(NULL, program, MAX_PATH);
    wsprintfA(numbers, " child %u %u", (DWORD)(ULONG_PTR)yes, (DWORD)(ULONG_PTR)no);
    lstrcpyW(line, L"\"");
    lstrcatW(line, program);
    lstrcatW(line, L"\"");
    int at = lstrlenW(line);
    for (int i = 0; (line[at + i] = numbers[i]); i++) {}
    DWORD code = 99;
    static WCHAR environment[] = L"MASTTEST=here\0\0";
    BOOL started = CreateProcessW(program, line, NULL, NULL, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, environment, NULL, &x.StartupInfo, &pi);
    if (started) { WaitForSingleObject(pi.hProcess, 30000); GetExitCodeProcess(pi.hProcess, &code); }
    say("child %d %d %d, code %u, %u %u, whole %d\r\n", made, updated, started, code, GetFileSize(yes, NULL), GetFileSize(no, NULL), *(DWORD *)((char *)attributes + size) == GUARD);
    DeleteProcThreadAttributeList(attributes);
}
static DWORD number(const WCHAR *t) { DWORD n = 0; while (*t) n = 10 * n + *t++ - '0'; return n; }

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    int n = 0;
    WCHAR **list = CommandLineToArgvW(GetCommandLineW(), &n);
    if (n == 4 && !lstrcmpW(list[1], L"child")) {
        WCHAR value[20] = { 0 };
        GetEnvironmentVariableW(L"MASTTEST", value, 20);
        DWORD did;
        BOOL yes = WriteFile((HANDLE)(ULONG_PTR)number(list[2]), "12345", 5, &did, NULL), no = WriteFile((HANDLE)(ULONG_PTR)number(list[3]), "12345", 5, &did, NULL);
        ExitProcess((yes ? 1 : 0) + (no ? 2 : 0) + (lstrcmpW(value, L"here") ? 4 : 0));
    }
    pool();
    fibers();
    apcs();
    lists();
    memory();
    arrays();
    ExitProcess(0);
}
