// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What differs from one run to the next, for a tape: clocks, chance, the order of threads, what files and other processes say.
// `tape.exe crash` ends with a fault, `on` never ends, `engine` calls an engine's function, `child` is the other process.
#include <winsock2.h>
#include <windows.h>
#include <ntsecapi.h>
#include <emmintrin.h>
#include <intrin.h>
#include <stdio.h>
#include <string.h>

static unsigned sum(const void *at, size_t n) { const unsigned char *p = at; unsigned h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }

// The order in which eight threads get a lock, and what each finds then.
static CRITICAL_SECTION gate;
static unsigned char order[8 * 500];
static int placed;
static DWORD WINAPI racer(void *x) {
    for (int i = 0; i < 500; i++) { EnterCriticalSection(&gate); order[placed++] = (unsigned char)(size_t)x; LeaveCriticalSection(&gate); if (i % 50 == 0) Sleep(0); }
    return (DWORD)(size_t)x;
}
static void threads(void) {
    HANDLE t[8]; DWORD first, codes = 0;
    InitializeCriticalSection(&gate);
    for (int i = 0; i < 8; i++) t[i] = CreateThread(0, 0, racer, (void *)(size_t)i, 0, 0);
    first = WaitForMultipleObjects(8, t, FALSE, INFINITE);
    WaitForMultipleObjects(8, t, TRUE, INFINITE);
    for (int i = 0; i < 8; i++) { DWORD c; GetExitCodeThread(t[i], &c); codes += c; CloseHandle(t[i]); }
    printf("threads: order %08x of %d, first %lu, codes %lu\n", sum(order, sizeof order), placed, first, codes);
}
// Threads that wait for each other by looking again and again.
static volatile LONG flag, turns;
static DWORD WINAPI spinner(void *x) { (void)x; for (int i = 0; i < 200; i++) { while (!flag) _mm_pause(); flag = 0; turns++; } return 0; }
static void spins(void) {
    HANDLE t = CreateThread(0, 0, spinner, 0, 0, 0);
    for (int i = 0; i < 200; i++) { flag = 1; while (flag) _mm_pause(); }
    WaitForSingleObject(t, INFINITE);
    unsigned long long a = __rdtsc(); Sleep(5);
    printf("spins: %ld turns, %llu of the counter\n", turns, __rdtsc() - a);
}
static void clocks(void) {
    LARGE_INTEGER q; SYSTEMTIME s; FILETIME f; unsigned char r[64];
    QueryPerformanceCounter(&q); GetLocalTime(&s); GetSystemTimeAsFileTime(&f); RtlGenRandom(r, sizeof r);
    printf("clocks: %lld, %02d:%02d:%02d.%03d, %08lx, %lu ticks; chance %08x; process %lu, thread %lu\n", q.QuadPart, s.wHour, s.wMinute, s.wSecond, s.wMilliseconds,
        f.dwLowDateTime, GetTickCount(), sum(r, sizeof r), GetCurrentProcessId(), GetCurrentThreadId());
}
static void files(void) {
    char name[MAX_PATH], folder[MAX_PATH]; static char big[300000]; DWORD n; WIN32_FIND_DATAA d; int seen = 0;
    GetTempPathA(sizeof folder, folder); GetTempFileNameA(folder, "tap", 0, name);
    for (int i = 0; i < (int)sizeof big; i++) big[i] = (char)(i * i >> 3);
    HANDLE f = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    WriteFile(f, big, sizeof big, &n, 0); SetFilePointer(f, 1000, 0, FILE_BEGIN); memset(big, 0, sizeof big); ReadFile(f, big, sizeof big, &n, 0);
    FILETIME t; GetFileTime(f, 0, 0, &t);
    HANDLE m = CreateFileMappingA(f, 0, PAGE_READONLY, 0, 0, 0); const char *v = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0);
    printf("files: %s, %lu read, %08x, map %08x, written %08lx", name, n, sum(big, n), sum(v, 4096), t.dwLowDateTime);
    UnmapViewOfFile(v); CloseHandle(m); CloseHandle(f);
    f = FindFirstFileA("C:\\Windows\\System32\\*", &d); if (f != INVALID_HANDLE_VALUE) { do seen++; while (FindNextFileA(f, &d)); FindClose(f); }
    f = CreateFileA("given.txt", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); n = 0; if (f != INVALID_HANDLE_VALUE) { ReadFile(f, big, 100, &n, 0); CloseHandle(f); }
    printf(", %d in the system's folder, given \"%.*s\", %s\n", seen, (int)n, big, DeleteFileA(name) ? "gone" : "still there");
}
// Another process: what it writes into a pipe, and a named event and memory of both.
static void processes(const char *own) {
    HANDLE r, w, map = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 4096, "tape map"), e = CreateEventA(0, 0, 0, "tape event");
    volatile DWORD *shared = MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    SECURITY_ATTRIBUTES a = { sizeof a, 0, TRUE }; STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION p; char line[400], text[200]; DWORD n, code, got = 0;
    CreatePipe(&r, &w, &a, 0); SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    s.dwFlags = STARTF_USESTDHANDLES; s.hStdOutput = w; s.hStdError = w;
    snprintf(line, sizeof line, "\"%s\" child", own);
    if (!CreateProcessA(own, line, 0, 0, TRUE, 0, 0, 0, &s, &p)) { printf("processes: %lu\n", GetLastError()); return; }
    CloseHandle(w);
    DWORD waited = WaitForSingleObject(e, 20000), said = shared[0];
    while (got < sizeof text - 1 && ReadFile(r, text + got, sizeof text - 1 - got, &n, 0) && n) got += n;
    text[got] = 0;
    WaitForSingleObject(p.hProcess, INFINITE); GetExitCodeProcess(p.hProcess, &code);
    printf("processes: %lu, waited %lu, its number %lu in memory of both, code %lu, %s", p.dwProcessId, waited, said, code, text);
}
static int child(void) {
    HANDLE map = OpenFileMappingA(FILE_MAP_ALL_ACCESS, 0, "tape map"), e = OpenEventA(EVENT_MODIFY_STATE, 0, "tape event");
    DWORD *shared = MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    shared[0] = GetCurrentProcessId(); SetEvent(e);
    printf("the child at %lu\n", GetTickCount());
    return 9;
}
static DWORD WINAPI speaker(void *x) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0); char b[32];
    connect(s, x, sizeof(struct sockaddr_in)); snprintf(b, sizeof b, "tick %lu", GetTickCount()); send(s, b, (int)strlen(b), 0); closesocket(s); return 0;
}
static void sockets(void) {
    WSADATA d; WSAStartup(0x202, &d); struct sockaddr_in a = { .sin_family = AF_INET }, b; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); int n = sizeof a, m = sizeof b;
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0); bind(l, (struct sockaddr *)&a, sizeof a); listen(l, 5); getsockname(l, (struct sockaddr *)&a, &n);
    HANDLE t = CreateThread(0, 0, speaker, &a, 0, 0); SOCKET s = accept(l, (struct sockaddr *)&b, &m); char text[64]; int got = 0, k;
    while ((k = recv(s, text + got, (int)sizeof text - 1 - got, 0)) > 0) got += k;
    text[got] = 0; WaitForSingleObject(t, INFINITE); closesocket(s); closesocket(l);
    printf("sockets: port %d from %d, \"%s\"\n", ntohs(a.sin_port), ntohs(b.sin_port), text);
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : ""; char own[MAX_PATH];
    if (!strcmp(what, "child")) return child();
    clocks();
    if (!strcmp(what, "on")) for (;;) { Sleep(20); printf("on %lu\n", GetTickCount()); fflush(stdout); }
    if (!strcmp(what, "engine")) {
        fflush(stdout);
        int (WINAPI *start)(ULONG_PTR *, const void *, void *) = (void *)GetProcAddress(LoadLibraryA("gdiplus.dll"), "GdiplusStartup");
        struct { UINT32 version; void *a; BOOL b, c; } in = { 1, 0, 0, 0 }; ULONG_PTR token = 0; int r = start(&token, &in, 0);
        printf("engine: %d\n", r); return 3;
    }
    GetModuleFileNameA(0, own, sizeof own);
    threads(); spins(); files(); processes(own); sockets(); clocks();
    fflush(stdout);
    if (!strcmp(what, "crash")) *(volatile int *)(size_t)(GetTickCount() & 0xFFF0) = 1;
    return 42;
}
