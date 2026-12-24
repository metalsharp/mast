// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/debug.c: one program that debugs another: its events in their order, breakpoints written into its code, single
// steps, exceptions that it handles and doesn't, coming to a program that runs and leaving it, threads made in it, and the
// registers of one that was started suspended. debug.c is both programs. With PROGRAM as argument that one is debugged.

#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <stdio.h>
#include <string.h>

#ifdef DLL
__declspec(dllexport) int three(void) { return 3; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void *p) { (void)h; (void)why; (void)p; return TRUE; }
#else
static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL line %d (error %lu): ", __LINE__, GetLastError()); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
#ifdef _WIN64
#define PC(c) ((c).Rip)
#define AX(c) ((c).Rax)
#define ENTRY(c) ((c).Rcx)
#else
#define PC(c) ((c).Eip)
#define AX(c) ((c).Eax)
#define ENTRY(c) ((c).Eax)
#endif

// The program that is debugged.

__declspec(noinline) int WINAPI answer(int x) { volatile int y = x; return y * 2; }
static LONG seen;
static LONG WINAPI handler(EXCEPTION_POINTERS *e) {
    DWORD code = e->ExceptionRecord->ExceptionCode;
    if (code == 0xE0001234) { InterlockedIncrement(&seen); return EXCEPTION_CONTINUE_EXECUTION; }
    if (code == EXCEPTION_BREAKPOINT) { InterlockedExchangeAdd(&seen, 100); PC(*e->ContextRecord)++; return EXCEPTION_CONTINUE_EXECUTION; }
    return EXCEPTION_CONTINUE_SEARCH;
}
static LONG WINAPI last(EXCEPTION_POINTERS *e) { (void)e; ExitProcess(99); }
static DWORD WINAPI worker(void *p) { return (DWORD)(ULONG_PTR)p + 1; }
static volatile LONG remote_ran;
DWORD WINAPI remote(void *p) { remote_ran = (LONG)(ULONG_PTR)p; return 77; }
static volatile LONG turns;
static DWORD WINAPI turner(void *p) { (void)p; for (;;) { turns++; Sleep(1); } return 0; }
void __cdecl elsewhere(void) { ExitProcess(55); }

static int child(const char *what) {
    if (!strcmp(what, "events")) {
        AddVectoredExceptionHandler(1, handler);
        BOOL there = FALSE;
        CheckRemoteDebuggerPresent(GetCurrentProcess(), &there);
        if (!IsDebuggerPresent() || !there) return 1;
        OutputDebugStringA("narrow text");
        OutputDebugStringW(L"wide text \x20AC");
        DWORD code = 0;
        HANDLE t = CreateThread(NULL, 0, worker, (void *)4, 0, NULL);
        WaitForSingleObject(t, INFINITE);
        GetExitCodeThread(t, &code);
        if (code != 5) return 2;
        HMODULE m = LoadLibraryA("debug-dll.dll");
        FreeLibrary(m);
        int a = answer(21);
        if (a != 42) return 3;
        a = answer(4);
        if (a != 1000) return 4;                      // The debugger changed the result.
        RaiseException(0xE0001234, 0, 0, NULL);       // The debugger passes it on.
        if (seen != 1) return 5;
        RaiseException(0xE0001234, 0, 0, NULL);       // The debugger takes it.
        if (seen != 1) return 6;
        __asm__ volatile("int3");                     // Passed on, too.
        if (seen != 101) return 7;
        DebugBreak();                                 // Taken.
        if (seen != 101) return 8;
        return 42;
    }
    if (!strcmp(what, "falls")) { SetUnhandledExceptionFilter(last); int *volatile nowhere = (int *)0x10; *nowhere = 1; return 3; }
    if (!strcmp(what, "runs")) {
        CreateThread(NULL, 0, turner, NULL, 0, NULL);
        char name[64]; wsprintfA(name, "Local\\debug-%lu", GetCurrentProcessId());
        HANDLE ready = OpenEventA(EVENT_MODIFY_STATE, FALSE, name);
        if (ready) SetEvent(ready);
        for (int i = 0; i < 2000 && !remote_ran; i++) Sleep(10);
        Sleep(100);                                      // The thread that set it returns first.
        return 10 + remote_ran;
    }
    if (!strcmp(what, "parent")) {
        char line[MAX_PATH + 32], own[MAX_PATH]; GetModuleFileNameA(NULL, own, sizeof own); wsprintfA(line, "\"%s\" short", own);
        STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi; DWORD code = 0;
        if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 1;
        WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code);
        return code == 7 ? 20 : 2;
    }
    if (!strcmp(what, "short")) return 7;
    return 9;
}

// The debugger.

static char own[MAX_PATH];
static BOOL start(const char *what, DWORD flags, PROCESS_INFORMATION *pi) {
    char line[MAX_PATH + 32]; wsprintfA(line, "\"%s\" %s", own, what);
    STARTUPINFOA si = {sizeof si};
    return CreateProcessA(NULL, line, NULL, NULL, FALSE, flags, NULL, NULL, &si, pi);
}
static BYTE *there(void *base, void *function) { return (BYTE *)base + ((BYTE *)function - (BYTE *)GetModuleHandleA(NULL)); }
static BYTE put(HANDLE p, void *at, BYTE b) {
    BYTE old = 0; SIZE_T n = 0;
    CHECK(ReadProcessMemory(p, at, &old, 1, &n) && n == 1, "read a byte at %p", at);
    CHECK(WriteProcessMemory(p, at, &b, 1, &n) && n == 1, "write a byte at %p", at);
    FlushInstructionCache(p, at, 1);
    return old;
}

static void events(void) {
    PROCESS_INFORMATION pi; DEBUG_EVENT e;
    CHECK(start("events", DEBUG_ONLY_THIS_PROCESS, &pi), "start to debug");
    HANDLE thread = NULL, process = NULL; void *base = NULL; BYTE *at = NULL, old = 0; BYTE *back = NULL, old_back = 0;
    int first = 0, processes = 0, threads = 0, thread_ends = 0, dlls = 0, gone = 0, texts = 0, wides = 0, stops = 0, steps = 0, raised = 0, own_stops = 0, named = 0, files = 0, ntdll = 0;
    void *loaded = NULL; DWORD worker_id = 0, code = 0; BOOL over = FALSE;
    while (!over) {
        memset(&e, 0xAA, sizeof e);
        if (!WaitForDebugEvent(&e, 20000)) { CHECK(0, "an event comes"); TerminateProcess(pi.hProcess, 1); break; }
        DWORD how = DBG_CONTINUE;
        CHECK(e.dwProcessId == pi.dwProcessId, "the event is the process's: %lu", e.dwProcessId);
        switch (e.dwDebugEventCode) {
        case CREATE_PROCESS_DEBUG_EVENT:
            CHECK(!first && !processes && !dlls, "the process comes first");
            processes++;
            process = e.u.CreateProcessInfo.hProcess; thread = e.u.CreateProcessInfo.hThread; base = e.u.CreateProcessInfo.lpBaseOfImage;
            CHECK(e.dwThreadId == pi.dwThreadId, "its first thread %lu, %lu", e.dwThreadId, pi.dwThreadId);
            CHECK(GetProcessId(process) == pi.dwProcessId && GetThreadId(thread) == pi.dwThreadId, "its handles");
            CHECK(e.u.CreateProcessInfo.lpThreadLocalBase != NULL && e.u.CreateProcessInfo.lpStartAddress != NULL, "its TEB and start");
            if (e.u.CreateProcessInfo.hFile) { WORD mz = 0; DWORD n; CHECK(ReadFile(e.u.CreateProcessInfo.hFile, &mz, 2, &n, NULL) && mz == 0x5A4D, "its file"); files++; CloseHandle(e.u.CreateProcessInfo.hFile); }
            break;
        case CREATE_THREAD_DEBUG_EVENT:
            CHECK(first, "no thread before the first stop");
            threads++; worker_id = e.dwThreadId;
            CHECK((void *)e.u.CreateThread.lpStartAddress == there(base, worker), "where the thread starts: %p, %p", (void *)e.u.CreateThread.lpStartAddress, there(base, worker));
            CHECK(GetThreadId(e.u.CreateThread.hThread) == worker_id && e.u.CreateThread.lpThreadLocalBase, "the thread's handle");
            break;
        case EXIT_THREAD_DEBUG_EVENT:
            thread_ends++;
            CHECK(e.dwThreadId == worker_id && e.u.ExitThread.dwExitCode == 5, "the thread's end: %lu", e.u.ExitThread.dwExitCode);
            break;
        case LOAD_DLL_DEBUG_EVENT: {
            dlls++;
            void *name = NULL; WCHAR path[MAX_PATH] = {0}; SIZE_T n;
            if (e.u.LoadDll.lpImageName && ReadProcessMemory(process, e.u.LoadDll.lpImageName, &name, sizeof name, &n) && name) { ReadProcessMemory(process, name, path, sizeof path - 2, &n); }
            size_t length = wcslen(path);
            if (length) named++;
            if (length > 9 && !lstrcmpiW(path + length - 9, L"ntdll.dll")) { ntdll = dlls; }
            if (length > 13 && !lstrcmpiW(path + length - 13, L"debug-dll.dll")) { loaded = e.u.LoadDll.lpBaseOfDll; }
            if (e.u.LoadDll.hFile) { files++; CloseHandle(e.u.LoadDll.hFile); }
            break; }
        case UNLOAD_DLL_DEBUG_EVENT: gone++; CHECK(e.u.UnloadDll.lpBaseOfDll == loaded, "the DLL that goes"); break;
        case OUTPUT_DEBUG_STRING_EVENT: {
            char text[64] = {0}; SIZE_T n = 0;
            CHECK(!e.u.DebugString.fUnicode && e.u.DebugString.nDebugStringLength <= 60, "text: %d, %u long", e.u.DebugString.fUnicode, e.u.DebugString.nDebugStringLength);
            ReadProcessMemory(process, e.u.DebugString.lpDebugStringData, text, e.u.DebugString.nDebugStringLength, &n);
            if (!strcmp(text, "narrow text")) texts++;
            if (!strcmp(text, "wide text \x80")) wides++;
            break; }
        case EXCEPTION_DEBUG_EVENT: {
            EXCEPTION_RECORD *r = &e.u.Exception.ExceptionRecord; CONTEXT c;
            memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
            CHECK(e.u.Exception.dwFirstChance == 1, "a first chance: %lx", r->ExceptionCode);
            CHECK(GetThreadContext(thread, &c), "the registers");
            if (!first) {
                first = 1;
                CHECK(r->ExceptionCode == EXCEPTION_BREAKPOINT && processes == 1 && dlls >= 3 && ntdll == 1, "the first stop: %lx, %d DLLs, ntdll %d", r->ExceptionCode, dlls, ntdll);
                BOOL debugged = FALSE; CHECK(CheckRemoteDebuggerPresent(process, &debugged) && debugged, "it has a debugger");
                at = there(base, answer); old = put(process, at, 0xCC);
            } else if (r->ExceptionCode == EXCEPTION_BREAKPOINT && r->ExceptionAddress == at) {
                stops++;
                CHECK((BYTE *)PC(c) == at + 1, "the thread is past the breakpoint");
                PC(c)--;
                put(process, at, old);
                if (stops == 1) { c.EFlags |= 0x100; }
                else {
                    // At the function's start its return address is on the stack: stop there.
                    SIZE_T n; void *to = NULL;
#ifdef _WIN64
                    ReadProcessMemory(process, (void *)c.Rsp, &to, sizeof to, &n);
#else
                    ReadProcessMemory(process, (void *)c.Esp, &to, sizeof to, &n);
#endif
                    back = to; old_back = put(process, back, 0xCC);
                }
                CHECK(SetThreadContext(thread, &c), "set the registers");
            } else if (r->ExceptionCode == EXCEPTION_BREAKPOINT && r->ExceptionAddress == back) {
                CHECK(AX(c) == 8, "the function's result: %lld", (long long)AX(c));
                AX(c) = 1000; PC(c)--; put(process, back, old_back);
                CHECK(SetThreadContext(thread, &c), "set the result");
            } else if (r->ExceptionCode == EXCEPTION_SINGLE_STEP) {
                steps++;
                CHECK((BYTE *)PC(c) > at && (BYTE *)PC(c) <= at + 15, "one step: %p from %p", (void *)PC(c), at);
                put(process, at, 0xCC);
            } else if (r->ExceptionCode == 0xE0001234) { raised++; if (raised == 1) how = DBG_EXCEPTION_NOT_HANDLED; }
            else if (r->ExceptionCode == EXCEPTION_BREAKPOINT) { own_stops++; if (own_stops == 1) how = DBG_EXCEPTION_NOT_HANDLED; }
            else CHECK(0, "exception %lx at %p", r->ExceptionCode, r->ExceptionAddress);
            break; }
        case EXIT_PROCESS_DEBUG_EVENT: code = e.u.ExitProcess.dwExitCode; over = TRUE; break;
        default: CHECK(0, "event %lu", e.dwDebugEventCode);
        }
        CHECK(!ContinueDebugEvent(e.dwProcessId, e.dwThreadId + 400, how), "no such thread");
        CHECK(ContinueDebugEvent(e.dwProcessId, e.dwThreadId, how), "go on");
    }
    CHECK(code == 42, "it ends well: %lu", code);
    CHECK(threads == 1 && thread_ends == 1 && gone == 1 && texts == 1 && wides == 1, "%d threads, %d ends, %d unloads, %d and %d texts", threads, thread_ends, gone, texts, wides);
    CHECK(stops == 2 && steps == 1 && raised == 2 && own_stops == 2, "%d breakpoints, %d steps, %d raised, %d of its own", stops, steps, raised, own_stops);
    CHECK(named == dlls && files > 0, "%d DLLs, %d names, %d files", dlls, named, files);
    CHECK(WaitForSingleObject(pi.hProcess, 5000) == 0 && GetExitCodeProcess(pi.hProcess, &code) && code == 42, "its code: %lu", code);
    CHECK(!WaitForDebugEvent(&e, 50) && GetLastError() == ERROR_SEM_TIMEOUT, "nothing more");
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}

/// Goes on until an event of this kind, or the end.
static BOOL until(DWORD kind, DEBUG_EVENT *e) {
    for (;;) {
        if (!WaitForDebugEvent(e, 20000)) return FALSE;
        if (e->dwDebugEventCode == kind) return TRUE;
        if (e->dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) return FALSE;
        ContinueDebugEvent(e->dwProcessId, e->dwThreadId, DBG_CONTINUE);
    }
}
#define ON(e) ContinueDebugEvent((e).dwProcessId, (e).dwThreadId, DBG_CONTINUE)

static void falls(void) {
    PROCESS_INFORMATION pi; DEBUG_EVENT e;
    CHECK(start("falls", DEBUG_PROCESS, &pi), "start");
    CHECK(until(EXCEPTION_DEBUG_EVENT, &e), "the first stop"); ON(e);
    CHECK(until(EXCEPTION_DEBUG_EVENT, &e) && e.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e.u.Exception.dwFirstChance == 1, "the first chance");
    CHECK(e.u.Exception.ExceptionRecord.NumberParameters == 2 && e.u.Exception.ExceptionRecord.ExceptionInformation[0] == 1 && e.u.Exception.ExceptionRecord.ExceptionInformation[1] == 0x10, "what it did");
    ContinueDebugEvent(e.dwProcessId, e.dwThreadId, DBG_EXCEPTION_NOT_HANDLED);
    CHECK(until(EXCEPTION_DEBUG_EVENT, &e) && e.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e.u.Exception.dwFirstChance == 0, "the second chance, and no filter");
    ContinueDebugEvent(e.dwProcessId, e.dwThreadId, DBG_EXCEPTION_NOT_HANDLED);
    CHECK(until(EXIT_PROCESS_DEBUG_EVENT, &e) || e.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT, "its end");
    CHECK(e.u.ExitProcess.dwExitCode == 0xC0000005, "its code: %lx", e.u.ExitProcess.dwExitCode); ON(e);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}

static void children(DWORD flags, int want) {
    PROCESS_INFORMATION pi; DEBUG_EVENT e; int processes = 0, ends = 0; DWORD code = 0;
    CHECK(start("parent", flags, &pi), "start");
    do {
        if (!WaitForDebugEvent(&e, 20000)) { CHECK(0, "an event"); break; }
        if (e.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) processes++;
        if (e.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) { ends++; if (e.dwProcessId == pi.dwProcessId) code = e.u.ExitProcess.dwExitCode; else CHECK(e.u.ExitProcess.dwExitCode == 7, "the child's child: %lu", e.u.ExitProcess.dwExitCode); }
        ON(e);
    } while (ends == 0 || e.dwProcessId != pi.dwProcessId || e.dwDebugEventCode != EXIT_PROCESS_DEBUG_EVENT);
    CHECK(processes == want && ends == want && code == 20, "%d processes, %d ends, code %lu", processes, ends, code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}

static HANDLE running(PROCESS_INFORMATION *pi) {
    CHECK(start("runs", CREATE_SUSPENDED, pi), "start");
    char name[64]; wsprintfA(name, "Local\\debug-%lu", pi->dwProcessId);
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, name);
    CHECK(ResumeThread(pi->hThread) == 1, "let it go");
    CHECK(WaitForSingleObject(ready, 10000) == 0, "it runs");
    return ready;
}
static void *image_of(DWORD id) {
    MODULEENTRY32 m = {sizeof m}; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, id);
    void *r = Module32First(s, &m) ? m.modBaseAddr : NULL;
    CloseHandle(s); return r;
}
static LONG turned(HANDLE p, void *base) { LONG v = 0; SIZE_T n; ReadProcessMemory(p, there(base, (void *)&turns), &v, 4, &n); return v; }

static void attach(void) {
    PROCESS_INFORMATION pi; DEBUG_EVENT e; HANDLE ready = running(&pi);
    int processes = 0, threads = 0, dlls = 0, stop = 0; void *base = NULL;
    CHECK(DebugActiveProcess(pi.dwProcessId), "come to it");
    CHECK(!DebugActiveProcess(pi.dwProcessId), "only once");
    while (!stop) {
        if (!WaitForDebugEvent(&e, 20000)) { CHECK(0, "an event"); break; }
        if (e.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) { processes++; base = e.u.CreateProcessInfo.lpBaseOfImage; CHECK(e.dwThreadId == pi.dwThreadId, "its first thread"); }
        else if (e.dwDebugEventCode == CREATE_THREAD_DEBUG_EVENT) threads++;
        else if (e.dwDebugEventCode == LOAD_DLL_DEBUG_EVENT) dlls++;
        else if (e.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) { stop = 1; CHECK(e.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_BREAKPOINT, "its stop"); break; }
        else CHECK(0, "event %lu", e.dwDebugEventCode);
        ON(e);
    }
    CHECK(processes == 1 && threads >= 2 && dlls >= 3 && base, "%d processes, %d threads, %d DLLs", processes, threads, dlls);
    LONG a = turned(pi.hProcess, base); Sleep(100);
    CHECK(a > 0 && turned(pi.hProcess, base) == a, "the threads stand still");
    ON(e);
    // The thread that stopped ends, which is an event too.
    CHECK(until(EXIT_THREAD_DEBUG_EVENT, &e), "its thread ends"); ON(e);
    Sleep(100);
    CHECK(turned(pi.hProcess, base) > a, "and go on");
    CHECK(DebugBreakProcess(pi.hProcess), "stop it");
    CHECK(until(EXCEPTION_DEBUG_EVENT, &e) && e.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_BREAKPOINT, "it stops");
    a = turned(pi.hProcess, base);
    CHECK(DebugActiveProcessStop(pi.dwProcessId), "leave it");
    Sleep(100);
    CHECK(turned(pi.hProcess, base) > a, "it goes on alone");
    BOOL debugged = TRUE; CHECK(CheckRemoteDebuggerPresent(pi.hProcess, &debugged) && !debugged, "without a debugger");
    CHECK(!DebugActiveProcessStop(pi.dwProcessId), "not twice");
    // A thread of ours in it.
    DWORD id = 0, code = 0; HANDLE t = CreateRemoteThread(pi.hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)there(base, remote), (void *)3, CREATE_SUSPENDED, &id);
    CHECK(t && id && GetThreadId(t) == id && GetProcessIdOfThread(t) == pi.dwProcessId, "a thread there");
    CHECK(WaitForSingleObject(t, 50) == WAIT_TIMEOUT && GetExitCodeThread(t, &code) && code == STILL_ACTIVE, "it waits");
    CHECK(ResumeThread(t) == 1, "let it go");
    CHECK(WaitForSingleObject(t, 5000) == 0 && GetExitCodeThread(t, &code) && code == 77, "it ran: %lu", code);
    CloseHandle(t);
    CHECK(WaitForSingleObject(pi.hProcess, 5000) == 0 && GetExitCodeProcess(pi.hProcess, &code) && code == 13, "it ends: %lu", code);
    CloseHandle(ready); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}

static void others(void) {
    PROCESS_INFORMATION pi; HANDLE ready = running(&pi); void *base = image_of(pi.dwProcessId);
    CHECK(base != NULL, "its image");
    HMODULE list[256]; DWORD size = 0; char name[MAX_PATH] = "";
    CHECK(K32EnumProcessModules(pi.hProcess, list, sizeof list, &size) && size / sizeof *list >= 4 && (void *)list[0] == base, "its %lu modules", size);
    CHECK(K32GetModuleBaseNameA(pi.hProcess, list[1], name, sizeof name) && !lstrcmpiA(name, "ntdll.dll"), "the second is ntdll: %s", name);
    // Its other thread, by the list of threads.
    THREADENTRY32 e = {sizeof e}; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0), t = NULL; int n = 0;
    for (BOOL b = Thread32First(s, &e); b; b = Thread32Next(s, &e)) if (e.th32OwnerProcessID == pi.dwProcessId) { n++; if (e.th32ThreadID != pi.dwThreadId) { if (t) CloseHandle(t); t = OpenThread(THREAD_ALL_ACCESS, FALSE, e.th32ThreadID); } }
    CloseHandle(s);
    CHECK(n == 2 && t != NULL, "open the other of its %d threads", n);
    CHECK(SuspendThread(t) == 0 && SuspendThread(t) == 1, "stop it");
    { LONG a = turned(pi.hProcess, base); Sleep(60); CHECK(turned(pi.hProcess, base) == a, "it stands still"); }
    CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
    CHECK(GetThreadContext(t, &c) && PC(c), "its registers");
    CHECK(SetThreadContext(t, &c), "set them");
    CHECK(ResumeThread(t) == 2 && ResumeThread(t) == 1, "let it go");
    LONG a = turned(pi.hProcess, base); Sleep(60); CHECK(turned(pi.hProcess, base) > a, "it runs");
    { DWORD code = 0; CHECK(TerminateThread(t, 6) && WaitForSingleObject(t, 5000) == 0 && GetExitCodeThread(t, &code) && code == 6, "end it: %lu", code); }
    CHECK(OpenThread(THREAD_ALL_ACCESS, FALSE, pi.dwProcessId + 2000) == NULL, "no such thread");
    CloseHandle(t); TerminateProcess(pi.hProcess, 0); WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(ready); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}

static void suspended_at(int own_code) {
    PROCESS_INFORMATION pi; DWORD code = 0; CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
    CHECK(start("short", CREATE_SUSPENDED, &pi), "start");
    CHECK(GetThreadContext(pi.hThread, &c), "its registers");
    void *base = NULL; SIZE_T n;
#ifdef _WIN64
    ReadProcessMemory(pi.hProcess, (BYTE *)c.Rdx + 0x10, &base, 8, &n);
#else
    ReadProcessMemory(pi.hProcess, (BYTE *)c.Ebx + 8, &base, 4, &n);
#endif
    CHECK((BYTE *)PC(c) == (BYTE *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlUserThreadStart"), "it is at RtlUserThreadStart: %p", (void *)PC(c));
    IMAGE_DOS_HEADER *d = (void *)GetModuleHandleA(NULL); IMAGE_NT_HEADERS *h = (void *)((BYTE *)d + d->e_lfanew);
    CHECK((BYTE *)ENTRY(c) == (BYTE *)base + h->OptionalHeader.AddressOfEntryPoint, "its entry point %p, image %p", (void *)ENTRY(c), base);
    ENTRY(c) = (ULONG_PTR)there(base, elsewhere);
    if (own_code) {
        // As Steam does with a game: the thread begins in code that was put there, which goes on to where it stood.
        BYTE code[16] = { 0x48, 0xB8 }; int n = sizeof(void *) == 8 ? 2 : 1; void *to = (void *)PC(c); SIZE_T wrote;
        if (n == 1) code[0] = 0xB9;                             // mov ecx, to; jmp ecx: eax has the entry point
        memcpy(code + n, &to, sizeof to); n += sizeof to; code[n++] = 0xFF; code[n++] = sizeof to == 8 ? 0xE0 : 0xE1;
        void *at = VirtualAllocEx(pi.hProcess, NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        CHECK(at && WriteProcessMemory(pi.hProcess, at, code, n, &wrote) && wrote == (SIZE_T)n, "code of its own");
        PC(c) = (ULONG_PTR)at;
    }
    CHECK(SetThreadContext(pi.hThread, &c), "another one");
    CHECK(ResumeThread(pi.hThread) == 1, "let it go");
    CHECK(WaitForSingleObject(pi.hProcess, 10000) == 0 && GetExitCodeProcess(pi.hProcess, &code) && code == 55, "it began there: %lu", code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}

static void suspended(void) { suspended_at(0); suspended_at(1); }

/// A debugger that goes takes its program with it, or leaves it.
static int leaves(const char *what) {
    PROCESS_INFORMATION pi; DEBUG_EVENT e;
    if (!start("runs", DEBUG_PROCESS, &pi)) return 1;
    if (!until(EXCEPTION_DEBUG_EVENT, &e)) return 1;
    if (!strcmp(what, "leaves")) DebugSetProcessKillOnExit(FALSE);
    ON(e);
    ExitProcess(pi.dwProcessId);
}
static void left(const char *what, BOOL stays) {
    PROCESS_INFORMATION pi; DWORD id = 0;
    CHECK(start(what, 0, &pi), "start");
    CHECK(WaitForSingleObject(pi.hProcess, 20000) == 0 && GetExitCodeProcess(pi.hProcess, &id) && id > 1, "the debugger ends: %lu", id);
    HANDLE p = OpenProcess(PROCESS_ALL_ACCESS, FALSE, id);
    if (stays) { CHECK(p && WaitForSingleObject(p, 300) == WAIT_TIMEOUT, "its program stays"); TerminateProcess(p, 0); }
    else CHECK(!p || WaitForSingleObject(p, 3000) == 0, "its program goes");
    if (p) CloseHandle(p);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}

#ifdef _WIN64
/// A 32-bit program under a 64-bit debugger: both kinds of breakpoints, and its registers.
static void small(const char *program) {
    PROCESS_INFORMATION pi; DEBUG_EVENT e; DWORD code = 0; int stops = 0, dlls = 0, right = 0;
    lstrcpynA(own, program, sizeof own);
    CHECK(start("short", DEBUG_ONLY_THIS_PROCESS, &pi), "start");
    for (;;) {
        if (!WaitForDebugEvent(&e, 20000)) { CHECK(0, "an event"); break; }
        if (e.dwDebugEventCode == LOAD_DLL_DEBUG_EVENT) dlls++;
        if (e.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            stops++;
            CHECK(e.u.Exception.ExceptionRecord.ExceptionCode == (stops == 1 ? 0x80000003u : 0x4000001Fu), "stop %d: %lx", stops, e.u.Exception.ExceptionRecord.ExceptionCode);
            WOW64_CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = WOW64_CONTEXT_FULL;
            if (Wow64GetThreadContext(pi.hThread, &c) && c.Eip && c.Esp && c.SegCs == 0x23) right++;
            CHECK(Wow64SetThreadContext(pi.hThread, &c), "set its registers");
        }
        ON(e);
        if (e.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) { code = e.u.ExitProcess.dwExitCode; break; }
    }
    CHECK(stops == 2 && right == 2 && dlls >= 3 && code == 7, "%d stops, %d with registers, %d DLLs, code %lu", stops, right, dlls, code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
}
#endif

int main(int argc, char **argv) {
    GetModuleFileNameA(NULL, own, sizeof own);
    if (argc > 1 && !strcmp(argv[1], "takes")) return leaves("takes");
    if (argc > 1 && !strcmp(argv[1], "leaves")) return leaves("leaves");
    if (argc > 1 && argv[1][0] != '-') return child(argv[1]);
    const char *only = argc > 1 ? argv[1] + 1 : NULL;
    DEBUG_EVENT e;
    CHECK(!WaitForDebugEvent(&e, 0) && GetLastError() == ERROR_INVALID_HANDLE, "who debugs nothing gets no events");
    CHECK(!DebugActiveProcess(3) && !IsDebuggerPresent(), "no such process");
#define DO(name, call) if (!only || !strcmp(only, name)) { int f = failed; DWORD t = GetTickCount(); call; printf("  %s: %s, %lu ms\n", name, failed == f ? "passed" : "FAILED", GetTickCount() - t); fflush(stdout); }
    DO("events", events());
    DO("falls", falls());
    DO("children", (children(DEBUG_PROCESS, 2), children(DEBUG_ONLY_THIS_PROCESS, 1)));
    DO("attach", attach());
    DO("others", others());
    DO("suspended", suspended());
    DO("takes", left("takes", FALSE));
    DO("leaves", left("leaves", TRUE));
#ifdef _WIN64
    if (argc > 2) DO("small", small(argv[2]));
#endif
    printf("debug: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
#endif
