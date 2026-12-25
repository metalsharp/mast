// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Asynchronous calls that wait for a thread as it begins: it begins with them, before its own function, as QueueUserAPC's
// documentation has it. For the program's first thread that is before the entry point, which some programs' DLLs count on.
#include <windows.h>
#include <stdio.h>
#include <string.h>

static volatile LONG order, first, second, entered;
static volatile DWORD in;
static void CALLBACK called(ULONG_PTR p) { in = GetCurrentThreadId(); *(volatile LONG *)p = InterlockedIncrement(&order); }

// Before the entry point, where a DLL's DllMain would be too: without the C runtime.
static void NTAPI attach(void *base, DWORD why, void *reserved) { if (why == DLL_PROCESS_ATTACH) QueueUserAPC(called, GetCurrentThread(), (ULONG_PTR)&first); }
#ifdef _WIN64
__attribute__((section(".CRT$XLC"), used)) static PIMAGE_TLS_CALLBACK callback = attach;
#else
__attribute__((section(".CRT$XLC"), used)) static PIMAGE_TLS_CALLBACK callback = (PIMAGE_TLS_CALLBACK)attach;
#endif

static DWORD WINAPI thread(void *p) { entered = InterlockedIncrement(&order); return 0; }

#ifdef _WIN64
// Windows leads each thread through ntdll's LdrInitializeThunk and kernel32's BaseThreadInitThunk. A program that puts code of its
// own there sees every new thread before it runs, and may have it run something else.
#include <string.h>
static volatile LONG seen, based;
static volatile void *wanted;
static DWORD WINAPI other(void *p) { return 70 + (DWORD)(ULONG_PTR)p; }
static void (*thunk)(CONTEXT *, void *);
static void (*base)(ULONG, LPTHREAD_START_ROUTINE, void *);
static void my_thunk(CONTEXT *c, void *nt) {
    seen++;
    if ((void *)c->Rcx == wanted && nt == GetModuleHandleA("ntdll.dll") && (void *)c->Rip == (void *)GetProcAddress(nt, "RtlUserThreadStart")) c->Rcx = (DWORD64)other;
    thunk(c, nt);
}
static void my_base(ULONG kind, LPTHREAD_START_ROUTINE f, void *p) { if (!kind) based++; base(kind, f, p); }
static unsigned char kept[2][32], *places[2];
static void *put(int i, const char *dll, const char *name, void *to) {
    unsigned char *at = places[i] = (void *)GetProcAddress(GetModuleHandleA(dll), name), *room = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    DWORD was;
    if (!at || !room || !VirtualProtect(at, 32, PAGE_EXECUTE_READWRITE, &was)) return NULL;
    memcpy(kept[i], at, 32); memcpy(room, at, 32);
    memcpy(at, "\xFF\x25\0\0\0\0", 6); memcpy(at + 6, &to, 8);
    FlushInstructionCache(GetCurrentProcess(), at, 32);
    return room;
}
static int led(void) {
    DWORD code = 0;
    thunk = put(0, "ntdll.dll", "LdrInitializeThunk", my_thunk);
    base = put(1, "kernel32.dll", "BaseThreadInitThunk", my_base);
    if (!thunk || !base) { printf("LdrInitializeThunk or BaseThreadInitThunk isn't there\n"); return 1; }
    wanted = thread;
    HANDLE h = CreateThread(NULL, 0, thread, (void *)5, 0, NULL);
    WaitForSingleObject(h, 10000); GetExitCodeThread(h, &code);
    int bad = seen != 1 || based != 1 || code != 75;
    if (bad) printf("a thread led elsewhere: %ld and %ld calls, code %lu\n", seen, based, code);
    for (int i = 0; i < 2; i++) { memcpy(places[i], kept[i], 32); FlushInstructionCache(GetCurrentProcess(), places[i], 32); }
    h = CreateThread(NULL, 0, other, (void *)6, 0, NULL);
    WaitForSingleObject(h, 10000); GetExitCodeThread(h, &code);
    if (seen != 1 || based != 1 || code != 76) { printf("a thread after that: %ld and %ld calls, code %lu\n", seen, based, code); bad++; }
    return bad;
}
#else
static int led(void) { return 0; }
#endif

// A program that starts this one suspended may have its first thread begin in code of its own, as Steam does for its overlay, which
// then goes on where the thread would have begun. What the DLLs queued still comes first.
static int elsewhere(void) {
    char self[MAX_PATH], line[MAX_PATH + 16];
    STARTUPINFOA s = {sizeof s}; PROCESS_INFORMATION p;
    CONTEXT c; DWORD code = 0; SIZE_T done;
    GetModuleFileNameA(NULL, self, sizeof self);
    wsprintfA(line, "\"%s\" led", self);
    if (!CreateProcessA(self, line, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &s, &p)) { printf("CreateProcess: %lu\n", GetLastError()); return 1; }
    memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
    int fine = GetThreadContext(p.hThread, &c);
    unsigned char *there = VirtualAllocEx(p.hProcess, NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
#ifdef _WIN64
    unsigned char code_of[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0}; // mov rax, where; jmp rax
    memcpy(code_of + 2, &c.Rip, 8); c.Rip = (DWORD64)there;
#else
    unsigned char code_of[6] = {0x68, 0, 0, 0, 0, 0xC3}; // push where; ret
    memcpy(code_of + 1, &c.Eip, 4); c.Eip = (DWORD)there;
#endif
    fine = fine && there && WriteProcessMemory(p.hProcess, there, code_of, sizeof code_of, &done) && SetThreadContext(p.hThread, &c);
    if (!fine) { printf("a program led elsewhere: error %lu\n", GetLastError()); TerminateProcess(p.hProcess, 1); return 1; }
    ResumeThread(p.hThread);
    if (WaitForSingleObject(p.hProcess, 20000)) TerminateProcess(p.hProcess, 2);
    GetExitCodeProcess(p.hProcess, &code);
    if (code != 42) printf("a program whose first thread was led elsewhere: %lu, not 42\n", code);
    return code != 42;
}

int main(int count, char **arguments) {
    if (count > 1) return first == 1 && in == GetCurrentThreadId() ? 42 : 7;
    int bad = led() + elsewhere();
    LONG at = InterlockedIncrement(&order);
    if (first != 1 || at != 2 || in != GetCurrentThreadId()) { printf("the first thread's: call %ld, main %ld\n", first, at); bad++; }
    order = 0;
    DWORD id;
    HANDLE h = CreateThread(NULL, 0, thread, NULL, CREATE_SUSPENDED, &id);
    if (!QueueUserAPC(called, h, (ULONG_PTR)&first) || !QueueUserAPC(called, h, (ULONG_PTR)&second)) { printf("QueueUserAPC failed\n"); bad++; }
    ResumeThread(h);
    WaitForSingleObject(h, 10000);
    if (first != 1 || second != 2 || entered != 3 || in != id) { printf("another thread's: calls %ld and %ld, its function %ld\n", first, second, entered); bad++; }
    printf(bad ? "failed\n" : "calls before the start: ok\n");
    return bad;
}
