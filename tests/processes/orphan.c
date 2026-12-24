// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/processes/orphan.c: a process ends while another thread owns a critical section, which the callback for its end then enters.
// By Microsoft's page on EnterCriticalSection it ends at once instead of waiting. One that is free, or its own, is entered as ever.
#include <windows.h>
#include <stdio.h>
static CRITICAL_SECTION held, own;
static HANDLE has;
static DWORD WINAPI owner(void *p) { (void)p; EnterCriticalSection(&held); SetEvent(has); Sleep(INFINITE); return 0; }
static void say(const char *t) { DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, lstrlenA(t), &n, NULL); }
static void NTAPI callback(void *base, DWORD reason, void *more) {
    (void)base; (void)more;
    if (reason != DLL_PROCESS_DETACH || !has) return;
    EnterCriticalSection(&own); LeaveCriticalSection(&own);
    say(TryEnterCriticalSection(&held) ? "entered\n" : "held\n");
    EnterCriticalSection(&held);
    say("went on\n");
}
__attribute__((section(".CRT$XLD"), used)) PIMAGE_TLS_CALLBACK orphan_callback = (PIMAGE_TLS_CALLBACK)callback;
int main(void) {
    InitializeCriticalSection(&held); InitializeCriticalSection(&own);
    has = CreateEventA(NULL, TRUE, FALSE, NULL);
    CreateThread(NULL, 0, owner, NULL, 0, NULL);
    WaitForSingleObject(has, INFINITE);
    EnterCriticalSection(&own);
    say("ends\n");
    ExitProcess(23);
}
