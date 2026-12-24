// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Functions that Windows calls back in may be left without a return, by longjmp or an exception: what called the API goes on, and
// all that ran before it is as it was, also after the thread's own function returns. Mono's programs do so all the time.
#include <windows.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

static __thread jmp_buf out;
static __thread int calls;

static void leave(void) { calls++; longjmp(out, 7); }
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_APP) { if (a) return SendMessageW(w, WM_APP, a - 1, b); leave(); }
    if (m == WM_APP + 1) return CallWindowProcW(proc, w, WM_APP, a, b);
    return DefWindowProcW(w, m, a, b);
}
static BOOL CALLBACK each_window(HWND w, LPARAM p) { (void)w; (void)p; leave(); return FALSE; }
static BOOL CALLBACK each_locale(LPWSTR name, DWORD flags, LPARAM p) { (void)name; (void)flags; (void)p; leave(); return FALSE; }
static int compare(const void *a, const void *b) { (void)a; (void)b; leave(); return 0; }
static BOOL CALLBACK once(PINIT_ONCE o, PVOID p, PVOID *c) { (void)o; (void)p; (void)c; leave(); return TRUE; }

static int numbers[9] = { 5, 3, 9, 1, 7, 2, 8, 4, 6 };
// One way into a function that is left. The compiler must not keep anything of it in registers over the setjmp.
static int way(HWND w, int which) {
    INIT_ONCE o = INIT_ONCE_STATIC_INIT;
    int r = setjmp(out);
    if (r) return r == 7;
    switch (which) {
    case 0: SendMessageW(w, WM_APP, 0, 0); break;
    case 1: SendMessageW(w, WM_APP, 5, 0); break;
    case 2: SendMessageW(w, WM_APP + 1, 2, 0); break;
    case 3: EnumWindows(each_window, 0); break;
    case 4: EnumSystemLocalesEx(each_locale, 0, 0, NULL); break;
    case 5: qsort(numbers, 9, sizeof *numbers, compare); break;
    case 6: InitOnceExecuteOnce(&o, once, NULL, NULL); break;
    }
    return 0;
}
static DWORD WINAPI thread(void *p) {
    int which = (int)(INT_PTR)p, good = 0;
    HWND w = CreateWindowExW(0, L"left", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!w) return 99;
    // The last way is the one that was asked for, right before the thread's end, where nothing hides what it left.
    if (which >= 7) for (int i = 0; i < 7; i++) good += way(w, i);
    good += way(w, which % 7);
    return good == (which >= 7 ? 8 : 1) && calls == good ? 1000 + which : (DWORD)good;
}
int main(void) {
    WNDCLASSW c = { .lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"left" };
    RegisterClassW(&c);
    int failed = 0, checks = 0;
    for (int which = 0; which < 14; which++) {
        printf("way %d\n", which); fflush(stdout);
        HANDLE t = CreateThread(NULL, 0, thread, (void *)(INT_PTR)which, 0, NULL);
        DWORD code = 0;
        checks++;
        if (WaitForSingleObject(t, 20000) || !GetExitCodeThread(t, &code) || code != 1000u + which) { failed++; printf("  not ok: %lu\n", code); }
        CloseHandle(t);
    }
    printf("left: %d checks, %d failed\n", checks, failed); fflush(stdout);
    return failed != 0;
}
