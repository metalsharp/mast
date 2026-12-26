// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What a process learns of another: how much of the processor's time it used, by GetProcessTimes and QueryProcessCycleTime, as Steam's
// browser measures its other processes, and ends if it can't; the path of its program, by NtQueryInformationProcess; and the list of all
// processes, by NtQuerySystemInformation. AION 2's protection asks for both.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <string.h>
static int checks, failed;
#define IS(what, it) do { checks++; if (!(it)) { failed++; printf("FAIL: %s, error %lu\n", what, GetLastError()); } } while (0)

static double used(HANDLE p) {
    FILETIME a, b, k, u;
    if (!GetProcessTimes(p, &a, &b, &k, &u)) return -1;
    return (((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime)) / 1e4;
}
static double cycles(HANDLE p) { ULONG64 c = 0; return QueryProcessCycleTime(p, &c) ? c / 1e6 : -1; }
static void busy(DWORD ms) { DWORD t = GetTickCount(); volatile int n = 0; while (GetTickCount() - t < ms) for (int i = 0; i < 100000; i++) n = n + i; }

typedef LONG (NTAPI *ProcessFn)(HANDLE, ULONG, void *, ULONG, ULONG *);
typedef LONG (NTAPI *SystemFn)(ULONG, void *, ULONG, ULONG *);
static char room[4 << 20];
static void names(HANDLE p, DWORD id, const char *path) {
    ProcessFn ask = (ProcessFn)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess");
    SystemFn list = (SystemFn)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
    union { UNICODE_STRING s; char b[2048]; } u;
    WCHAR want[MAX_PATH];
    ULONG got = 0;
    MultiByteToWideChar(CP_ACP, 0, path, -1, want, MAX_PATH);
    for (int own = 0; own < 2; own++) {
        HANDLE of = own ? GetCurrentProcess() : p;
        IS("its path", !ask(of, 43, &u, sizeof u, &got) && u.s.Length == 2 * wcslen(want) && !memcmp(u.s.Buffer, want, u.s.Length) && got == sizeof u.s + u.s.Length + 2);
        IS("its command line", !ask(of, 60, &u, sizeof u, &got) && (own ? !wcscmp(u.s.Buffer, GetCommandLineW()) : u.s.Length > 10 && !memcmp((char *)u.s.Buffer + u.s.Length - 10, L" busy", 10)));
        IS("a small room", ask(of, 43, &u, 20, &got) == (LONG)0xC0000004 && got > 20);
        IS("the device's path", !ask(of, 27, &u, sizeof u, &got) && u.s.Length > 16 && !memcmp(u.s.Buffer, L"\\Device\\", 16));
    }
    IS("no room", list(5, NULL, 0, &got) == (LONG)0xC0000004 && got > sizeof(SYSTEM_PROCESS_INFORMATION));
    IS("the list", !list(5, room, sizeof room, &got) && got < sizeof room);
    int me = 0, it = 0, idle = 0, threads = 0, all = 0, same = 0;
    const WCHAR *file = wcsrchr(want, '\\') + 1;
    for (SYSTEM_PROCESS_INFORMATION *i = (void *)room;; i = (void *)((char *)i + i->NextEntryOffset)) {
        DWORD number = (DWORD)(ULONG_PTR)i->UniqueProcessId;
        int named = i->ImageName.Buffer && i->ImageName.Length == 2 * wcslen(file) && !_wcsicmp(i->ImageName.Buffer, file);
        LONGLONG made; memcpy(&made, (char *)i + 32, 8);
        FILETIME now, a, b, k, us; GetSystemTimeAsFileTime(&now);
        LONGLONG old = ((LONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) - made;
        all++; same += named;
        if (number == GetCurrentProcessId() || number == id) {
            IS("the time it started", old > 0 && old < 600000000);
            GetProcessTimes(number == id ? p : GetCurrentProcess(), &a, &b, &k, &us);
            LONGLONG apart = ((LONGLONG)a.dwHighDateTime << 32 | a.dwLowDateTime) - made;
            IS("the same as GetProcessTimes says", apart > -5000000 && apart < 5000000);
            IS("its memory", *(SIZE_T *)((char *)i + 56 + (sizeof(void *) == 8 ? 88 : 48)) > 100000);
        }
        if (number == GetCurrentProcessId() && named) {
            me = 1;
            SYSTEM_THREAD_INFORMATION *t = (void *)(i + 1);
            for (ULONG n = 0; n < i->NumberOfThreads; n++) if ((DWORD)(ULONG_PTR)t[n].ClientId.UniqueThread == GetCurrentThreadId() && (DWORD)(ULONG_PTR)t[n].ClientId.UniqueProcess == number) threads = 1;
        }
        if (number == id && named) it = 1;
        if (number == 0 && !i->ImageName.Buffer) idle = 1;
        if (!i->NextEntryOffset) break;
    }
    printf("%d processes in the list\n", all);
    // AION 2 allows a few of itself and takes any more as other clients: what Mast runs for itself isn't there.
    IS("this program is there twice, and no more", same == 2);
    IS("this process in it", me);
    IS("this thread in it", threads);
    IS("the other", it);
    IS("the one that idles", idle);
}

int main(int count, char **given) {
    if (count > 1 && !strcmp(given[1], "busy")) { HANDLE go = OpenEventA(SYNCHRONIZE, FALSE, "MastSpentEnd"); busy(600); SetEvent(OpenEventA(EVENT_MODIFY_STATE, FALSE, "MastSpentDone")); WaitForSingleObject(go, 20000); return 0; }
    double mine = used(GetCurrentProcess()), own = cycles(GetCurrentProcess());
    busy(500);
    mine = used(GetCurrentProcess()) - mine; own = cycles(GetCurrentProcess()) - own;
    printf("itself in 500 ms: %.0f ms, %.0f million cycles\n", mine, own);
    IS("its own time", mine > 250 && mine < 750);
    IS("its own cycles", own > 250 && own < 5000);

    HANDLE done = CreateEventA(NULL, FALSE, FALSE, "MastSpentDone"), end = CreateEventA(NULL, TRUE, FALSE, "MastSpentEnd");
    char line[MAX_PATH + 16], path[MAX_PATH];
    GetModuleFileNameA(NULL, path, sizeof path);
    snprintf(line, sizeof line, "\"%s\" busy", path);
    STARTUPINFOA s = { .cb = sizeof s }; PROCESS_INFORMATION p;
    IS("another process", CreateProcessA(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &s, &p));
    IS("it is done", !WaitForSingleObject(done, 20000));
    double its = used(p.hProcess), theirs = cycles(p.hProcess);
    HANDLE again = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.dwProcessId);
    double opened = cycles(again);
    printf("another, busy for 600 ms: %.0f ms, %.0f million cycles, and by its number %.0f\n", its, theirs, opened);
    IS("another's time", its > 300 && its < 3000);
    IS("another's cycles", theirs > 300 && theirs < 10000);
    IS("the same by its number", opened >= theirs);
    names(p.hProcess, p.dwProcessId, path);
    SetEvent(end);
    WaitForSingleObject(p.hProcess, 20000);
    IS("one that ended", used(p.hProcess) >= 0 && cycles(p.hProcess) >= 0);
    printf("spent: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
