// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Fibers and the calls of the system that a thread is in: a thread that becomes a fiber returns from its function, a
// callback of the system's switches away and comes back, a fiber goes on in another thread, and one whose function returns
// ends its thread.
#include <windows.h>

static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, n, &did, NULL);
}
static void *first, *other;
static int turns;
static DWORD code_of(LPTHREAD_START_ROUTINE f) {
    DWORD code = 0;
    HANDLE t = CreateThread(NULL, 0x10000, f, NULL, 0, NULL);
    WaitForSingleObject(t, INFINITE);
    GetExitCodeThread(t, &code);
    CloseHandle(t);
    return code;
}
static void CALLBACK back(void *p) { for (;;) { turns++; SwitchToFiber(p); } }
static DWORD WINAPI returns(void *p) {
    first = ConvertThreadToFiber(p);
    for (int i = 0; i < 3; i++) {
        void *f = i & 1 ? CreateFiberEx(0, 0x10000, 0, back, first) : CreateFiber(0x10000, back, first);
        SwitchToFiber(f);
        SwitchToFiber(f);
        DeleteFiber(f);
    }
    return 7;
}
static int *counted;
static BOOL CALLBACK language(LPSTR name) { (void)name; SwitchToFiber(other); ++*counted; return FALSE; }
static BOOL CALLBACK kind(HMODULE m, LPSTR name, LONG_PTR p) { (void)m; (void)name; SwitchToFiber(other); ++*(int *)p; return TRUE; }
static DWORD WINAPI calls(void *p) {
    int seen = 0;
    first = ConvertThreadToFiber(p);
    other = CreateFiber(0, back, first);
    for (int i = 0; i < 100; i++) {
        counted = &seen;
        EnumSystemLocalesA(language, LCID_INSTALLED);
        EnumResourceTypesA(GetModuleHandleA("shell32.dll"), kind, (LONG_PTR)&seen);
    }
    DeleteFiber(other);
    return seen >= 100 ? 8 : seen;
}
// A fiber that begins in one thread and goes on in the next.
static void *home, *traveller;
static int steps[4];
static void CALLBACK travels(void *p) {
    (void)p;
    for (int i = 0; i < 4; i++) { steps[i] = GetCurrentThreadId() == *(DWORD *)GetFiberData() ? 1 : 2; SwitchToFiber(home); }
}
static DWORD ids[1];
static DWORD WINAPI carries(void *p) {
    home = ConvertThreadToFiber(p);
    if (!traveller) { ids[0] = GetCurrentThreadId(); traveller = CreateFiber(0, travels, ids); }
    SwitchToFiber(traveller);
    SwitchToFiber(traveller);
    return 9;
}
static void CALLBACK over(void *p) { (void)p; }
static DWORD WINAPI ends(void *p) {
    ConvertThreadToFiber(p);
    SwitchToFiber(CreateFiber(0, over, NULL));
    return 10;
}
void start(void) {
    DWORD code = code_of(returns);
    say("returns %d after %d turns\n", code, turns);
    say("in callbacks %d\n", code_of(calls));
    say("carries %d and %d:", code_of(carries), code_of(carries));
    say(" %d %d %d %d\n", steps[0], steps[1], steps[2], steps[3]);
    say("ends %d\n", code_of(ends));
    ExitProcess(0);
}
