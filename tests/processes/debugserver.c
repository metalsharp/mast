// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// debugserver.c: what debugserver.py debugs. Its argument says how it goes.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#define SEEN __declspec(dllexport)
SEEN volatile int factor = 2;
SEEN volatile LONG taken, turns;
SEEN __attribute__((noinline)) int times(int x) { return factor * x; }
static LONG WINAPI handler(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && !taken) { taken = 1; e->ContextRecord->
#ifdef _WIN64
        Rcx
#else
        Ecx
#endif
        = (ULONG_PTR)&turns; return EXCEPTION_CONTINUE_EXECUTION; }
    return e->ExceptionRecord->ExceptionCode == 0xE0001234 ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}
static DWORD WINAPI turner(void *p) { (void)p; for (;;) { InterlockedIncrement(&turns); Sleep(1); } return 0; }
int main(int n, char **a) {
    const char *how = n > 1 ? a[1] : "";
    AddVectoredExceptionHandler(1, handler);
    if (!strcmp(how, "runs")) { CreateThread(NULL, 0, turner, NULL, 0, NULL); for (int i = 0; i < 400 && factor == 2; i++) Sleep(50); return factor; }
    OutputDebugStringA("a text for the debugger");
    RaiseException(0xE0001234, 0, 0, NULL);                 // The program's own, which no client hears of.
    int s = times(5) + times(6);
    void *nowhere = (void *)16;
    __asm__ volatile("movl $77, (%0)" : "+c"(nowhere) : : "memory");      // Taken by the handler, if the client passes it on.
    printf("%d %d\n", s, (int)taken);
    return 30 + taken;
}
