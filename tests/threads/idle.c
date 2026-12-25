// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Threads that wait for something else than a timer sleep while a timer of a millisecond runs, and a timer ends the
// waits that it should: of who waits for it, set before or during the wait, and by its APC.
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("  failed: %s, line %d, error %lu\n", #c, __LINE__, GetLastError()); } } while (0)
static HANDLE never, timer;
static LONG sum;
static DWORD WINAPI event(void *a) { (void)a; WaitForSingleObject(never, INFINITE); return 0; }
static DWORD WINAPI alert(void *a) { (void)a; while (WaitForSingleObjectEx(never, INFINITE, TRUE) == WAIT_IO_COMPLETION) {} return 0; }
static DWORD WINAPI timed(void *a) { (void)a; HANDLE h[2] = { never, timer }; return WaitForMultipleObjects(2, h, FALSE, 5000); }
static void CALLBACK routine(void *a, DWORD low, DWORD high) { (void)low; (void)high; sum += (LONG)(INT_PTR)a; }
static ULONGLONG spent(void) {
    FILETIME a, b, k, u;
    GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u);
    return ((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime);
}
// What 20000 waits take that end at once, in units of 100 ns.
static LONGLONG waits(HANDLE e) {
    LARGE_INTEGER from, to, each;
    QueryPerformanceFrequency(&each);
    QueryPerformanceCounter(&from);
    for (int i = 0; i < 20000; i++) { WaitForSingleObject(e, 0); SetEvent(e); }
    QueryPerformanceCounter(&to);
    return (to.QuadPart - from.QuadPart) * 10000000 / each.QuadPart;
}
// Timers that aren't due cost a wait nothing, however many a program has: Overwatch's first thread got no turn beside one
// that waited all the time, as each wait looked at them all.
static void many(void) {
    enum { MANY = 10000 };
    static HANDLE t[MANY];
    HANDLE e = CreateEventW(NULL, FALSE, TRUE, NULL);
    LARGE_INTEGER hour = { .QuadPart = -36000000000LL }, soon = { .QuadPart = -200000 };
    waits(e);
    LONGLONG without = waits(e);
    for (int i = 0; i < MANY; i++) { t[i] = CreateWaitableTimerW(NULL, TRUE, NULL); SetWaitableTimer(t[i], &hour, 0, NULL, NULL, FALSE); }
    LONGLONG with = waits(e);
    printf("  20000 waits: %.1f ms, and %.1f ms with %d timers set\n", without / 1e4, with / 1e4, MANY);
    CHECK(with < 10 * without + 200000);
    // One of them that becomes the soonest fires, also after the soonest before it was stopped.
    CHECK(SetWaitableTimer(t[1], &soon, 0, NULL, NULL, FALSE) && CancelWaitableTimer(t[1]));
    CHECK(SetWaitableTimer(t[MANY / 2], &soon, 0, NULL, NULL, FALSE));
    CHECK(WaitForSingleObject(t[MANY / 2], 2000) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(t[1], 0) == WAIT_TIMEOUT && WaitForSingleObject(t[0], 0) == WAIT_TIMEOUT);
    // And one that is due again and again goes on after others have fired.
    CHECK(SetWaitableTimer(t[2], &soon, 20, NULL, NULL, FALSE) && WaitForSingleObject(t[2], 2000) == WAIT_OBJECT_0);
    for (int i = 0; i < MANY; i++) CloseHandle(t[i]);
    CHECK(WaitForSingleObject(e, 0) == WAIT_OBJECT_0);
    CloseHandle(e);
}
// A thread that asks sockets again and again without waiting, as a game's does, takes no turn from the others: it had the
// runtime's lock during the system call, and another thread's call took half a millisecond. So with the page of the clocks.
static volatile LONG enough;
static SOCKET asked;
static DWORD WINAPI asks(void *p) {
    (void)p;
    while (!enough) {
        fd_set r;
        struct timeval none = { 0, 0 };
        FD_ZERO(&r);
        FD_SET(asked, &r);
        if (select(0, &r, NULL, NULL, &none) < 0) return WSAGetLastError();
    }
    return 0;
}
static DWORD WINAPI looks(void *p) { DWORD x = 0; (void)p; while (!enough) x += *(volatile DWORD *)0x7FFE0008; return x & 0; }
static void beside(void) {
    WSADATA d;
    WSAStartup(0x202, &d);
    asked = socket(AF_INET, SOCK_DGRAM, 0);
    HANDLE e = CreateEventW(NULL, FALSE, TRUE, NULL);
    LONGLONG alone = waits(e);
    LPTHREAD_START_ROUTINE each[] = { asks, looks };
    for (int i = 0; i < 2; i++) {
        DWORD code = 1;
        enough = 0;
        HANDLE t = CreateThread(NULL, 0, each[i], NULL, 0, NULL);
        Sleep(50);
        LONGLONG with = waits(e);
        enough = 1;
        CHECK(WaitForSingleObject(t, 5000) == WAIT_OBJECT_0 && GetExitCodeThread(t, &code) && code == 0);
        printf("  20000 waits: %.1f ms alone, and %.1f ms beside a thread that %s\n", alone / 1e4, with / 1e4, i ? "reads the clocks" : "asks a socket");
        CHECK(with < 10 * alone + 1000000);
    }
    // The clocks of that page go on, and not backwards.
    ULONGLONG first = *(volatile ULONGLONG *)0x7FFE0008, last = first;
    int back = 0;
    for (ULONGLONG at = GetTickCount64(); GetTickCount64() - at < 50;) { ULONGLONG now = *(volatile ULONGLONG *)0x7FFE0008; if (now < last) back++; last = now; }
    CHECK(!back && last - first > 400000 && last - first < 5000000);
    // Also when somebody has looked all the time, and then nobody for a while.
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 100000; k++) last = *(volatile ULONGLONG *)0x7FFE0008;
        Sleep(120);
        first = last;
        last = *(volatile ULONGLONG *)0x7FFE0008;
        CHECK(last - first > 1100000);
    }
    // One that another thread closes meanwhile isn't a socket any more.
    enough = 0;
    HANDLE t = CreateThread(NULL, 0, asks, NULL, 0, NULL);
    DWORD code = 0;
    Sleep(20);
    closesocket(asked);
    CHECK(WaitForSingleObject(t, 5000) == WAIT_OBJECT_0 && GetExitCodeThread(t, &code) && code == WSAENOTSOCK);
    enough = 1;
}
int main(void) {
    enum { COUNT = 100 };
    HANDLE t[COUNT], fast = CreateWaitableTimerW(NULL, FALSE, NULL);
    LARGE_INTEGER due = { .QuadPart = -10000 };
    never = CreateEventW(NULL, TRUE, FALSE, NULL);
    timer = CreateWaitableTimerW(NULL, TRUE, NULL);
    // The timer runs already when they begin to wait.
    CHECK(SetWaitableTimer(fast, &due, 1, NULL, NULL, FALSE));
    for (int i = 0; i < COUNT; i++) t[i] = CreateThread(NULL, 0, i & 1 ? alert : event, NULL, 0, NULL);
    Sleep(300);
    ULONGLONG from = spent(), at = GetTickCount64();
    int fired = 0;
    while (GetTickCount64() - at < 1000) { CHECK(WaitForSingleObject(fast, 1000) == WAIT_OBJECT_0); fired++; }
    double cost = (double)(spent() - from) / 100000;
    printf("  100 threads wait beside a timer of 1 ms, that fired %d times: %.1f %% of a processor\n", fired, cost);
    CHECK(fired > 300 && cost < 25);
    // Set while another thread waits for it already.
    HANDLE w = CreateThread(NULL, 0, timed, NULL, 0, NULL);
    DWORD code = 0;
    Sleep(100);
    due.QuadPart = -500000;
    CHECK(SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE));
    CHECK(WaitForSingleObject(w, 1000) == WAIT_OBJECT_0 && GetExitCodeThread(w, &code) && code == WAIT_OBJECT_0 + 1);
    // Its APC, in a wait for something else and in a sleep.
    CHECK(SetWaitableTimer(timer, &due, 0, routine, (void *)3, FALSE));
    CHECK(WaitForSingleObjectEx(never, 2000, TRUE) == WAIT_IO_COMPLETION && sum == 3);
    CHECK(SetWaitableTimer(timer, &due, 0, routine, (void *)4, FALSE));
    CHECK(SleepEx(2000, TRUE) == WAIT_IO_COMPLETION && sum == 7);
    // Not in a wait that isn't alertable.
    CHECK(SetWaitableTimer(timer, &due, 0, routine, (void *)5, FALSE));
    CHECK(WaitForSingleObject(never, 200) == WAIT_TIMEOUT && sum == 7);
    CHECK(SleepEx(0, TRUE) == WAIT_IO_COMPLETION && sum == 12);
    SetEvent(never);
    for (int i = 0; i < COUNT; i++) CHECK(WaitForSingleObject(t[i], 5000) == WAIT_OBJECT_0);
    many();
    beside();
    printf("idle: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
