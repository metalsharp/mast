// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Windows of a thread that ends without destroying them go, silently, and who waits for an answer from one goes on; and
// SendMessageTimeout keeps its time.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>

static int checks, failed;
#define CHECK(c, what) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static HWND left, left_child, stuck;
static DWORD left_thread;
static volatile LONG told;
static HANDLE made, let_go;

static LRESULT CALLBACK procedure(HWND h, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_DESTROY || m == WM_NCDESTROY) InterlockedIncrement(&told);
    if (m == WM_USER) return 77;
    return DefWindowProcA(h, m, a, b);
}
static HWND window(const char *text, DWORD style, int size, HWND parent) { return CreateWindowA("ending", text, style, 0, 0, size, size, parent, NULL, NULL, NULL); }

// The child is in its own window, or in one of another thread.
static DWORD WINAPI leaves(void *parent) {
    left_thread = GetCurrentThreadId();
    left = window("left", WS_OVERLAPPEDWINDOW, 100, NULL);
    left_child = window("child", WS_CHILD | WS_VISIBLE, 10, parent ? (HWND)parent : left);
    SetTimer(left, 1, 10, NULL);
    return 0;
}
static DWORD WINAPI sticks(void *p) {
    (void)p;
    stuck = window("stuck", WS_OVERLAPPEDWINDOW, 100, NULL);
    SetEvent(made);
    WaitForSingleObject(let_go, INFINITE);
    MSG m;
    PeekMessageA(&m, NULL, 0, 0, PM_REMOVE);
    SetEvent(made);
    WaitForSingleObject(let_go, INFINITE);
    return 0;
}
static DWORD WINAPI asks(void *h) { return (DWORD)SendMessageA((HWND)h, WM_USER, 0, 0); }

int main(void) {
    WNDCLASSA c = {0};
    c.lpfnWndProc = procedure;
    c.lpszClassName = "ending";
    RegisterClassA(&c);
    HWND own = window("own", WS_OVERLAPPEDWINDOW, 200, NULL);
    DWORD before = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    for (int i = 0; i < 50; i++) {
        HANDLE t = CreateThread(NULL, 0, leaves, i & 1 ? own : NULL, 0, NULL);
        MSG m;
        while (MsgWaitForMultipleObjects(1, &t, FALSE, INFINITE, QS_ALLINPUT) == 1) while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        CloseHandle(t);
        if (IsWindow(left) || IsWindow(left_child)) { CHECK(0, "a window outlived its thread"); break; }
    }
    CHECK(left && left_child, "there were windows");
    CHECK(told == 0, "their procedure isn't told");
    CHECK(GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS) <= before + 2, "nothing of them is left");
    CHECK(!PostThreadMessageA(left_thread, WM_USER, 0, 0) && GetLastError() == ERROR_INVALID_THREAD_ID, "nor a queue");
    CHECK(IsWindow(own) && !GetWindow(own, GW_CHILD), "the other thread's window stays");

    made = CreateEventA(NULL, FALSE, FALSE, NULL);
    let_go = CreateEventA(NULL, FALSE, FALSE, NULL);
    HANDLE t = CreateThread(NULL, 0, sticks, NULL, 0, NULL);
    WaitForSingleObject(made, INFINITE);
    DWORD_PTR result = 5;
    DWORD start = GetTickCount();
    SetLastError(0);
    CHECK(!SendMessageTimeoutA(stuck, WM_USER, 0, 0, SMTO_NORMAL, 200, &result) && GetLastError() == ERROR_TIMEOUT, "a thread that doesn't look");
    CHECK(GetTickCount() - start >= 180 && GetTickCount() - start < 3000, "200 ms");
    SetEvent(let_go);
    WaitForSingleObject(made, INFINITE);
    HANDLE a = CreateThread(NULL, 0, asks, stuck, 0, NULL);
    Sleep(100);
    SetEvent(let_go);
    CHECK(WaitForSingleObject(a, 3000) == WAIT_OBJECT_0, "who asked goes on when the thread ends");
    DWORD code = 1;
    GetExitCodeThread(a, &code);
    CHECK(code == 0, "with 0");
    WaitForSingleObject(t, INFINITE);
    CHECK(SendMessageTimeoutA(own, WM_USER, 0, 0, SMTO_NORMAL, 200, &result) && result == 77, "a window of its own");
    DestroyWindow(own);
    printf("threads: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
