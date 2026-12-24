// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// DLLs with thread-local storage that come while threads run, while one hasn't begun and after some ended: every thread
// that runs has each DLL's variable with its first value, and its own copy of it.
#include <windows.h>
#include <stdio.h>

#ifdef LATE_DLL
extern ULONG _tls_index;
extern char _tls_start[];
__attribute__((section(".tls$M"), used)) volatile int value = 42;
__declspec(dllexport) int add(int n) {
    char **blocks = *(char ***)((char *)NtCurrentTeb() + (sizeof(void *) == 8 ? 0x58 : 0x2C));
    int *mine = (int *)(blocks[_tls_index] + ((char *)&value - _tls_start));
    return *mine += n;
}
#else
enum { DLLS = 20 };
typedef int (*add_t)(int);
static add_t add[DLLS];
static HANDLE go, ready;
static int ask(int n) { int i, bad = 0; for (i = 0; i < DLLS; i++) { if (add[i](n) != 42 + n || add[i](-n) != 42) bad++; } return bad; }
static DWORD WINAPI early(void *p) { SetEvent(ready); WaitForSingleObject(go, INFINITE); return ask((int)(INT_PTR)p); }
static DWORD WINAPI fresh(void *p) { return ask((int)(INT_PTR)p); }
static DWORD WINAPI gone(void *p) { (void)p; return 0; }
int main(void) {
    HANDLE t[4], g; DWORD code; int i, failed = 0; char from[MAX_PATH], to[MAX_PATH];
    go = CreateEventA(NULL, TRUE, FALSE, NULL); ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    t[0] = CreateThread(NULL, 0, early, (void *)1, 0, NULL); WaitForSingleObject(ready, INFINITE);
    t[1] = CreateThread(NULL, 0, fresh, (void *)2, CREATE_SUSPENDED, NULL);
    g = CreateThread(NULL, 0, gone, NULL, 0, NULL); WaitForSingleObject(g, INFINITE);
    sprintf(from, "late-%d.dll", (int)sizeof(void *) * 8);
    for (i = 0; i < DLLS; i++) {
        sprintf(to, "late-%d-%d.dll", (int)sizeof(void *) * 8, i); CopyFileA(from, to, FALSE);
        HMODULE m = LoadLibraryA(to); add[i] = m ? (add_t)(void *)GetProcAddress(m, "add") : NULL;
        if (!add[i]) { printf("  no %s: %lu\n", to, GetLastError()); return 1; }
        if (i == 7) t[2] = CreateThread(NULL, 0, fresh, (void *)3, CREATE_SUSPENDED, NULL);
    }
    t[3] = CreateThread(NULL, 0, fresh, (void *)4, 0, NULL);
    ResumeThread(t[1]); ResumeThread(t[2]); SetEvent(go);
    if (WaitForMultipleObjects(4, t, TRUE, 20000) != 0) { printf("  the threads don't end\n"); return 1; }
    for (i = 0; i < 4; i++) { GetExitCodeThread(t[i], &code); if (code) { printf("  thread %d: %lu wrong\n", i, code); failed++; } }
    i = ask(9); if (i) { printf("  first thread: %d wrong\n", i); failed++; }
    printf("  %d DLLs, 5 threads, %d failed\n", DLLS, failed);
    return failed != 0;
}
#endif
