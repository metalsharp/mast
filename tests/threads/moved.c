// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A DLL that unpacks itself, as AION 2's protection, puts its real entry point into the list of modules when it is loaded: that one is
// called from then on, for threads and at the end. Built twice: with DLL defined as the DLL.
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#ifdef DLL
static int first, calls[4];
__declspec(dllexport) int seen(int reason) { return reason < 0 ? first : calls[reason]; }
__declspec(dllexport) void (*told)(int);
static BOOL WINAPI real(HINSTANCE own, DWORD reason, void *more) { (void)own; (void)more; calls[reason]++; if (told) told(reason); return TRUE; }
BOOL WINAPI DllMain(HINSTANCE own, DWORD reason, void *more) {
    (void)more;
    first++;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
#ifdef _WIN64
    PEB *peb = (PEB *)__readgsqword(0x60);
#else
    PEB *peb = (PEB *)__readfsdword(0x30);
#endif
    for (LIST_ENTRY *head = &peb->Ldr->InMemoryOrderModuleList, *e = head->Flink; e != head; e = e->Flink) {
        LDR_DATA_TABLE_ENTRY *m = CONTAINING_RECORD(e, LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
        // The entry point is the word behind DllBase.
        if (m->DllBase == own) (&m->DllBase)[1] = (void *)real;
    }
    return TRUE;
}
#else
static int last;
static void told(int reason) { last = reason; }
static DWORD WINAPI nothing(void *p) { (void)p; return 0; }
int main(int count, char **given) {
    int failed = 0;
#define IS(what, it) do { if (!(it)) { failed++; printf("FAIL: %s\n", what); } } while (0)
    if (count < 2) return 2;
    HMODULE m = LoadLibraryA(given[1]);
    if (!m) { printf("no DLL, error %lu\n", GetLastError()); return 1; }
    int (*seen)(int) = (int (*)(int))(void *)GetProcAddress(m, "seen");
    *(void (**)(int))(void *)GetProcAddress(m, "told") = told;
    HANDLE t = CreateThread(NULL, 0, nothing, NULL, 0, NULL);
    WaitForSingleObject(t, INFINITE);
    IS("the first one is called once", seen(-1) == 1);
    IS("the real one for a thread that begins", seen(DLL_THREAD_ATTACH) == 1);
    IS("and one that ends", seen(DLL_THREAD_DETACH) == 1);
    last = -1;
    FreeLibrary(m);
    IS("and when it is unloaded", last == DLL_PROCESS_DETACH);
    printf("an entry point that moved: %d failed\n", failed);
    return failed;
}
#endif
