// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Functions that a program finds in a DLL's table of exports by itself, and calls without a look whether the entry is a text that names
// another DLL's function: ntdll.dll and msvcrt.dll have no such entries on Windows. AION 2 calls ntdll's _vsnprintf so.
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int checks, failed;
#define IS(what, it) do { checks++; if (!(it)) { failed++; printf("FAIL: %s\n", what); } } while (0)

static int forwards;
static void *find(const char *dll, const char *name) {
    BYTE *m = (BYTE *)LoadLibraryA(dll);
    IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
    IMAGE_DATA_DIRECTORY *d = &h->OptionalHeader.DataDirectory[0];
    IMAGE_EXPORT_DIRECTORY *e = (IMAGE_EXPORT_DIRECTORY *)(m + d->VirtualAddress);
    DWORD *names = (DWORD *)(m + e->AddressOfNames), *functions = (DWORD *)(m + e->AddressOfFunctions);
    WORD *ordinals = (WORD *)(m + e->AddressOfNameOrdinals);
    void *found = NULL;
    forwards = 0;
    for (DWORD i = 0; i < e->NumberOfNames; i++) {
        DWORD at = functions[ordinals[i]];
        if (at >= d->VirtualAddress && at < d->VirtualAddress + d->Size) { if (!forwards++) printf("%s: %s is %s\n", dll, m + names[i], m + at); }
        else if (!strcmp((char *)m + names[i], name)) found = m + at;
    }
    return found;
}
typedef int(__cdecl *Print)(char *, size_t, const char *, va_list);
static int print(Print f, char *to, size_t room, const char *format, ...) { va_list l; va_start(l, format); int n = f(to, room, format, l); va_end(l); return n; }

// The thread pools by ntdll's names, which kernel32's lead to on Windows.
static LONG ran, timed;
static HANDLE done;
static void CALLBACK work(PTP_CALLBACK_INSTANCE i, void *context, PTP_WORK w) { (void)i; (void)w; InterlockedAdd(&ran, (LONG)(INT_PTR)context); }
static void CALLBACK timer(PTP_CALLBACK_INSTANCE i, void *context, PTP_TIMER t) { (void)i; (void)context; (void)t; InterlockedIncrement(&timed); SetEvent(done); }
static void CALLBACK simple(PTP_CALLBACK_INSTANCE i, void *context) { (void)i; InterlockedAdd(&ran, (LONG)(INT_PTR)context); SetEvent(done); }
static void pools(void) {
#define GET(result, name, ...) result(NTAPI *name)(__VA_ARGS__) = (void *)find("ntdll.dll", #name); IS(#name, name != NULL); if (!name) return
    GET(LONG, TpAllocPool, PTP_POOL *, void *);
    GET(void, TpSetPoolMaxThreads, PTP_POOL, LONG);
    GET(LONG, TpSetPoolMinThreads, PTP_POOL, LONG);
    GET(LONG, TpAllocWork, PTP_WORK *, PTP_WORK_CALLBACK, void *, PTP_CALLBACK_ENVIRON);
    GET(void, TpPostWork, PTP_WORK);
    GET(void, TpWaitForWork, PTP_WORK, LONG);
    GET(void, TpReleaseWork, PTP_WORK);
    GET(LONG, TpAllocTimer, PTP_TIMER *, PTP_TIMER_CALLBACK, void *, PTP_CALLBACK_ENVIRON);
    GET(void, TpSetTimer, PTP_TIMER, LARGE_INTEGER *, LONG, LONG);
    GET(void, TpReleaseTimer, PTP_TIMER);
    GET(LONG, TpSimpleTryPost, PTP_SIMPLE_CALLBACK, void *, PTP_CALLBACK_ENVIRON);
    GET(void, TpReleasePool, PTP_POOL);
    PTP_POOL pool = NULL; PTP_WORK w = NULL; PTP_TIMER t = NULL;
    done = CreateEventA(NULL, FALSE, FALSE, NULL);
    IS("a pool", !TpAllocPool(&pool, NULL) && pool);
    TpSetPoolMaxThreads(pool, 2);
    IS("at least one thread", !TpSetPoolMinThreads(pool, 1));
    TP_CALLBACK_ENVIRON e; InitializeThreadpoolEnvironment(&e); SetThreadpoolCallbackPool(&e, pool);
    IS("work", !TpAllocWork(&w, work, (void *)3, &e) && w);
    for (int i = 0; i < 10; i++) TpPostWork(w);
    TpWaitForWork(w, FALSE);
    IS("it ran", ran == 30);
    TpReleaseWork(w);
    LARGE_INTEGER soon; soon.QuadPart = -100000;
    IS("a timer", !TpAllocTimer(&t, timer, NULL, &e) && t);
    TpSetTimer(t, &soon, 0, 0);
    IS("it fired", !WaitForSingleObject(done, 5000) && timed == 1);
    TpReleaseTimer(t);
    IS("a callback alone", !TpSimpleTryPost(simple, (void *)5, NULL) && !WaitForSingleObject(done, 5000) && ran == 35);
    TpReleasePool(pool);
}

int main(void) {
    pools();
    static const char *const dlls[] = { "ntdll.dll", "msvcrt.dll" };
    for (int i = 0; i < 2; i++) {
        char text[64] = "";
        Print f = (Print)find(dlls[i], "_vsnprintf");
        IS("no entry forwards", !forwards);
        IS("_vsnprintf is there", f != NULL);
        if (f) IS("it prints", print(f, text, sizeof text, "%s %d %x", "abc", 42, 255) == 9 && !strcmp(text, "abc 42 ff"));
        IS("GetProcAddress gives the same", (void *)GetProcAddress(GetModuleHandleA(dlls[i]), "_vsnprintf") == (void *)f);
        size_t(__cdecl *length)(const char *) = (void *)find(dlls[i], "strlen");
        IS("strlen", length && length("twelve bytes") == 12);
        void *(__cdecl *copy)(void *, const void *, size_t) = (void *)find(dlls[i], "memcpy");
        IS("memcpy", copy && copy(text, "xyz", 4) == text && !strcmp(text, "xyz"));
        double(__cdecl *root)(double) = (void *)find(dlls[i], "sqrt");
        IS("sqrt", root && root(144.0) == 12.0);
        int(__cdecl *number)(const char *) = (void *)find(dlls[i], "atoi");
        IS("atoi", number && number("-77") == -77);
    }
    printf("exports: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
