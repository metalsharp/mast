// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Windows hooks: WH_CBT gives a window its procedure as it is made, changes its place, and refuses; the hooks of sent
// messages, of taken ones, of the thread's idle time and of a dialog; the chain and its order; entries that come back.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static HHOOK cbt;
static WNDPROC before;
static int created, destroyed, activated, focused, minimized, commands, refuse, seen_create, size_x;
static HWND watched;
static char class_seen[64], name_seen[64];

static LRESULT CALLBACK given(HWND h, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_NCCREATE) seen_create = ((CREATESTRUCTA *)b)->cx;
    if (m == WM_USER) return 4321;
    return CallWindowProcA(before, h, m, a, b);
}
static LRESULT CALLBACK plain(HWND h, UINT m, WPARAM a, LPARAM b) { return DefWindowProcA(h, m, a, b); }

static LRESULT CALLBACK on_cbt(int code, WPARAM a, LPARAM b) {
    if (code == HCBT_CREATEWND) {
        CBT_CREATEWNDA *c = (CBT_CREATEWNDA *)b;
        GetClassNameA((HWND)a, class_seen, sizeof class_seen);
        if (strcmp(class_seen, "hooked")) return CallNextHookEx(cbt, code, a, b);
        created++;
        lstrcpynA(name_seen, c->lpcs->lpszName, sizeof name_seen);
        size_x = c->lpcs->cx;
        if (refuse == code) return 1;
        c->lpcs->cx = 333;
        // As a class library takes a window for its own.
        before = (WNDPROC)SetWindowLongPtrA((HWND)a, GWLP_WNDPROC, (LONG_PTR)given);
        watched = (HWND)a;
    } else if (code == HCBT_DESTROYWND && (HWND)a == watched) { destroyed++; if (refuse == code) return 1; }
    else if (code == HCBT_ACTIVATE && (HWND)a == watched) { activated++; CHECK(((CBTACTIVATESTRUCT *)b)->hWndActive != watched, "the one before"); if (refuse == code) return 1; }
    else if (code == HCBT_SETFOCUS && (HWND)a == watched) { focused++; if (refuse == code) return 1; }
    else if (code == HCBT_MINMAX && (HWND)a == watched) { minimized = (int)LOWORD(b); if (refuse == code) return 1; }
    else if (code == HCBT_SYSCOMMAND) { commands = (int)a; if (refuse == code) return 1; }
    return CallNextHookEx(cbt, code, a, b);
}

static int sent_before, sent_after;
static LRESULT answer;
static WINDOWPOS where;
static LRESULT CALLBACK on_sent(int code, WPARAM own, LPARAM b) {
    CWPSTRUCT *c = (CWPSTRUCT *)b;
    if (code == HC_ACTION && c->hwnd == watched) {
        if (c->message == WM_USER && c->wParam == 5 && c->lParam == 6) { sent_before++; CHECK(own, "the thread's own"); }
        if (c->message == WM_WINDOWPOSCHANGED) where = *(WINDOWPOS *)c->lParam;
    }
    return CallNextHookEx(NULL, code, own, b);
}
static LRESULT CALLBACK on_answer(int code, WPARAM own, LPARAM b) {
    CWPRETSTRUCT *c = (CWPRETSTRUCT *)b;
    if (code == HC_ACTION && c->hwnd == watched && c->message == WM_USER) { sent_after++; answer = c->lResult; }
    return CallNextHookEx(NULL, code, own, b);
}

static int keep_input, mouse_calls, key_calls, idle_calls, filter_calls, skipped;
static MOUSEHOOKSTRUCT mouse;
static LRESULT CALLBACK on_mouse(int code, WPARAM a, LPARAM b) { (void)a; mouse_calls++; mouse = *(MOUSEHOOKSTRUCT *)b; return code >= 0 && keep_input ? 1 : CallNextHookEx(NULL, code, a, b); }
static LRESULT CALLBACK on_key(int code, WPARAM a, LPARAM b) { key_calls++; return code >= 0 && keep_input ? 1 : CallNextHookEx(NULL, code, a, b); }
static LRESULT CALLBACK on_idle(int code, WPARAM a, LPARAM b) { if (++idle_calls == 1) PostMessageA(watched, WM_APP, 0, 0); return CallNextHookEx(NULL, code, a, b); }
static LRESULT CALLBACK on_filter(int code, WPARAM a, LPARAM b) { (void)a; if (code == MSGF_DIALOGBOX) { filter_calls++; if (((MSG *)b)->message == WM_APP + 1) { skipped++; return 1; } } return CallNextHookEx(NULL, code, a, b); }

static char order[16];
static LRESULT CALLBACK first(int code, WPARAM a, LPARAM b) { strcat(order, "a"); return CallNextHookEx(NULL, code, a, b) + 1; }
static LRESULT CALLBACK second(int code, WPARAM a, LPARAM b) { strcat(order, "b"); return CallNextHookEx(NULL, code, a, b) + 10; }
static LRESULT CALLBACK third(int code, WPARAM a, LPARAM b) { (void)code; (void)a; (void)b; strcat(order, "c"); return 100; }

static INT_PTR CALLBACK dialog(HWND h, UINT m, WPARAM a, LPARAM b) {
    (void)b; (void)a;
    if (m == WM_INITDIALOG) { PostMessageA(h, WM_APP + 1, 0, 0); PostMessageA(h, WM_APP + 2, 0, 0); return TRUE; }
    if (m == WM_APP + 1) CHECK(0, "the filter took this one");
    if (m == WM_APP + 2) { EndDialog(h, 9); return TRUE; }
    return FALSE;
}
static DWORD WINAPI hooks_and_ends(void *p) { *(HHOOK *)p = SetWindowsHookExA(WH_MOUSE, on_mouse, NULL, GetCurrentThreadId()); return 0; }

static DWORD seen[64];
static int events, in_turn;
static HWND event_window;
static void CALLBACK on_event(HWINEVENTHOOK hook, DWORD event, HWND h, LONG object, LONG child, DWORD thread, DWORD time) {
    (void)hook; (void)child; (void)time;
    if (h != event_window && event != EVENT_OBJECT_CREATE) return;
    if (event == 0x4321) { CHECK(object == 5 && child == 6 && thread == GetCurrentThreadId(), "what the program tells"); }
    if (events < 64) seen[events++] = event;
}
static void CALLBACK at_once(HWINEVENTHOOK hook, DWORD event, HWND h, LONG object, LONG child, DWORD thread, DWORD time) { (void)hook; (void)event; (void)h; (void)object; (void)child; (void)thread; (void)time; in_turn++; }
static int saw(DWORD event) { for (int i = 0; i < events; i++) if (seen[i] == event) return 1; return 0; }
static DWORD WINAPI sets_later(void *e) { Sleep(60); SetEvent((HANDLE)e); return 0; }
static void window_events(void) {
    MSG m;
    HWINEVENTHOOK a = SetWinEventHook(EVENT_MIN, EVENT_MAX, NULL, on_event, GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT), b = SetWinEventHook(0x4321, 0x4321, GetModuleHandleA(NULL), at_once, 0, 0, WINEVENT_INCONTEXT);
    CHECK(a && b, "SetWinEventHook");
    CHECK(!SetWinEventHook(2, 1, NULL, on_event, 0, 0, 0) && GetLastError() == ERROR_INVALID_HOOK_FILTER, "events the wrong way round");
    event_window = CreateWindowA("hooked", "events", WS_OVERLAPPEDWINDOW, 10, 10, 200, 100, NULL, NULL, NULL, NULL);
    CHECK(events == 0, "nothing before the thread looks for messages");
    CHECK(HIWORD(GetQueueStatus(QS_ALLINPUT)) & QS_SENDMESSAGE, "but the queue has them");
    ShowWindow(event_window, SW_SHOW);
    SetWindowPos(event_window, NULL, 20, 20, 210, 110, SWP_NOZORDER);
    SetWindowTextA(event_window, "another");
    NotifyWinEvent(0x4321, event_window, 5, 6);
    CHECK(in_turn == 1, "one that is called at once");
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    CHECK(saw(EVENT_OBJECT_CREATE) && saw(EVENT_OBJECT_SHOW) && saw(EVENT_OBJECT_LOCATIONCHANGE) && saw(EVENT_OBJECT_NAMECHANGE) && saw(EVENT_SYSTEM_FOREGROUND) && saw(EVENT_OBJECT_FOCUS) == (GetFocus() == event_window) && saw(0x4321), "the events, %d", events);
    ShowWindow(event_window, SW_MINIMIZE);
    PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE);
    CHECK(saw(EVENT_SYSTEM_MINIMIZESTART) && !saw(EVENT_SYSTEM_MINIMIZEEND), "minimized");
    ShowWindow(event_window, SW_RESTORE);
    PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE);
    CHECK(saw(EVENT_SYSTEM_MINIMIZEEND), "and back");
    DestroyWindow(event_window);
    PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE);
    CHECK(saw(EVENT_OBJECT_HIDE) && saw(EVENT_OBJECT_DESTROY), "its end");
    CHECK(UnhookWinEvent(a) && UnhookWinEvent(b) && !UnhookWinEvent(a), "UnhookWinEvent");

    // Waiting for some kinds of messages.
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    HWND h = CreateWindowA("hooked", "waits", WS_OVERLAPPEDWINDOW, 10, 10, 200, 100, NULL, NULL, NULL, NULL);
    PostMessageA(h, WM_KEYDOWN, 'A', 1);
    CHECK(HIWORD(GetQueueStatus(QS_KEY)) == QS_KEY && GetInputState(), "a key waits");
    CHECK(!(HIWORD(GetQueueStatus(QS_MOUSE)) & QS_MOUSE), "the mouse doesn't");
    DWORD start = GetTickCount();
    CHECK(MsgWaitForMultipleObjects(0, NULL, FALSE, 100, QS_MOUSE) == WAIT_TIMEOUT && GetTickCount() - start >= 80, "waiting for the mouse");
    CHECK(MsgWaitForMultipleObjects(0, NULL, FALSE, 100, QS_KEY) == WAIT_OBJECT_0, "for keys");
    HANDLE e = CreateEventA(NULL, FALSE, TRUE, NULL);
    CHECK(MsgWaitForMultipleObjects(1, &e, FALSE, 100, QS_ALLINPUT) == WAIT_OBJECT_0, "an object comes first");
    CHECK(MsgWaitForMultipleObjects(1, &e, FALSE, 100, QS_ALLINPUT) == WAIT_OBJECT_0 + 1, "then the message");
    HANDLE t = CreateThread(NULL, 0, sets_later, e, 0, NULL);
    PostMessageA(h, WM_KEYDOWN, 'B', 1);
    CHECK(MsgWaitForMultipleObjects(1, &e, FALSE, 5000, 0) == WAIT_OBJECT_0, "no message at all");
    WaitForSingleObject(t, INFINITE);
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    CHECK(!GetInputState(), "nothing waits");
    DestroyWindow(h);
}

// Another process's windows: this program again, which makes one, moves it, minimizes it and takes it away.
static DWORD theirs[64], their_thread, their_process, only_mine;
static int they;
static RECT their_place;
static void CALLBACK on_theirs(HWINEVENTHOOK hook, DWORD event, HWND h, LONG object, LONG child, DWORD thread, DWORD time) {
    char name[32] = "";
    (void)hook; (void)time;
    GetClassNameA(h, name, sizeof name);
    if (event == 0x4322) { CHECK(object == -7 && child == 8 && thread == their_thread && time, "what the other program tells"); GetWindowRect(h, &their_place); }
    else if (event != EVENT_OBJECT_DESTROY && strcmp(name, "theirs")) return;
    if (they < 64) theirs[they++] = event;
}
static void CALLBACK on_mine(HWINEVENTHOOK hook, DWORD event, HWND h, LONG object, LONG child, DWORD thread, DWORD time) { (void)hook; (void)event; (void)h; (void)object; (void)child; (void)thread; (void)time; only_mine++; }
static int heard(DWORD event) { int n = 0; for (int i = 0; i < they; i++) n += theirs[i] == event; return n; }
static int other_process(void) {
    WNDCLASSA c = {0};
    c.lpfnWndProc = DefWindowProcA;
    c.lpszClassName = "theirs";
    RegisterClassA(&c);
    HWND h = CreateWindowA("theirs", "theirs", WS_OVERLAPPEDWINDOW, 30, 30, 200, 100, NULL, NULL, NULL, NULL);
    ShowWindow(h, SW_SHOWNOACTIVATE);
    SetWindowPos(h, NULL, 44, 55, 222, 111, SWP_NOZORDER | SWP_NOACTIVATE);
    NotifyWinEvent(0x4322, h, -7, 8);
    // The one that watches looks at the place of the window.
    Sleep(300);
    ShowWindow(h, SW_SHOWMINNOACTIVE);
    ShowWindow(h, SW_RESTORE);
    // It asks for the window's class as well.
    Sleep(300);
    DestroyWindow(h);
    return 0;
}
static void events_of_others(void) {
    char line[MAX_PATH + 16], path[MAX_PATH];
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    MSG m;
    GetModuleFileNameA(NULL, path, sizeof path);
    sprintf(line, "\"%s\" other", path);
    HWINEVENTHOOK all = SetWinEventHook(EVENT_MIN, EVENT_MAX, NULL, on_theirs, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    HWINEVENTHOOK mine = SetWinEventHook(EVENT_MIN, EVENT_MAX, NULL, on_mine, GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
    CHECK(all && mine, "hooks");
    for (int round = 0; round < 2; round++) {
        they = 0;
        CHECK(CreateProcessA(NULL, line, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &si, &pi), "the other process");
        their_thread = pi.dwThreadId;
        their_process = pi.dwProcessId;
        ResumeThread(pi.hThread);
        while (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, 10000, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        for (int i = 0; i < 20; i++) { PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE); Sleep(5); }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (round) break;
        CHECK(heard(EVENT_OBJECT_CREATE) == 1 && heard(EVENT_OBJECT_SHOW) == 1 && heard(EVENT_OBJECT_LOCATIONCHANGE) && heard(0x4322) == 1 && heard(EVENT_SYSTEM_MINIMIZESTART) == 1
            && heard(EVENT_SYSTEM_MINIMIZEEND) == 1 && heard(EVENT_OBJECT_DESTROY), "another process's events, %d: %lx %lx %lx %lx %lx %lx %lx %lx", they, theirs[0], theirs[1], theirs[2], theirs[3], theirs[4], theirs[5], theirs[6], theirs[7]);
        CHECK(their_place.left == 44 && their_place.top == 55 && their_place.right == 44 + 222, "its window is there to be asked");
        // Without the hook nothing comes.
        CHECK(UnhookWinEvent(all), "UnhookWinEvent");
    }
    CHECK(they == 0, "nothing without a hook, %d", they);
    CHECK(only_mine == 0, "nothing for a hook that is for this process, %lu", only_mine);
    UnhookWinEvent(mine);
}

int main(int count, char **words) {
    if (count == 2 && !strcmp(words[1], "other")) return other_process();
    WNDCLASSA c = {0};
    c.lpfnWndProc = plain;
    c.lpszClassName = "hooked";
    RegisterClassA(&c);
    DWORD me = GetCurrentThreadId();

    cbt = SetWindowsHookExA(WH_CBT, on_cbt, NULL, me);
    CHECK(cbt != NULL, "WH_CBT");
    HWND h = CreateWindowExA(0, "hooked", "its name", WS_OVERLAPPEDWINDOW, 10, 20, 300, 200, NULL, NULL, NULL, NULL);
    RECT r;
    GetWindowRect(h, &r);
    CHECK(h && h == watched && created == 1, "a window, %d", created);
    CHECK(!strcmp(name_seen, "its name") && size_x == 300, "what the hook saw: %s %d", name_seen, size_x);
    CHECK(seen_create == 333 && r.right - r.left == 333, "the size that the hook gave it: %d %ld", seen_create, r.right - r.left);
    CHECK(SendMessageA(h, WM_USER, 0, 0) == 4321, "the procedure that the hook gave it");
    refuse = HCBT_CREATEWND;
    CHECK(!CreateWindowExA(0, "hooked", "no", WS_OVERLAPPEDWINDOW, 0, 0, 10, 10, NULL, NULL, NULL, NULL) && created == 2, "one that the hook refuses");
    refuse = HCBT_ACTIVATE;
    ShowWindow(h, SW_SHOW);
    CHECK(activated && GetActiveWindow() != h, "activation refused");
    refuse = 0;
    SetActiveWindow(h);
    CHECK(GetActiveWindow() == h, "activation");
    SetFocus(NULL);
    refuse = HCBT_SETFOCUS;
    focused = 0;
    SetFocus(h);
    CHECK(focused == 1 && GetFocus() != h, "focus refused");
    refuse = 0;
    SetFocus(h);
    CHECK(GetFocus() == h, "focus");
    refuse = HCBT_MINMAX;
    ShowWindow(h, SW_MAXIMIZE);
    CHECK(minimized == SW_MAXIMIZE && !IsZoomed(h), "maximizing refused: %d", minimized);
    refuse = HCBT_SYSCOMMAND;
    SendMessageA(h, WM_SYSCOMMAND, SC_CLOSE, 0);
    CHECK(commands == SC_CLOSE && IsWindow(h), "a command refused");
    refuse = HCBT_DESTROYWND;
    CHECK(!DestroyWindow(h) && IsWindow(h) && destroyed == 1, "destruction refused");
    refuse = 0;

    HHOOK a = SetWindowsHookExA(WH_CALLWNDPROC, on_sent, NULL, me), b = SetWindowsHookExA(WH_CALLWNDPROCRET, on_answer, NULL, me);
    CHECK(SendMessageA(h, WM_USER, 5, 6) == 4321 && sent_before == 1 && sent_after == 1 && answer == 4321, "sent messages: %d %d", sent_before, sent_after);
    SetWindowPos(h, NULL, 40, 50, 210, 220, SWP_NOZORDER | SWP_NOACTIVATE);
    CHECK(where.hwnd == h && where.x == 40 && where.cx == 210 && where.cy == 220, "a structure of a message: %d %d %d", where.x, where.cx, where.cy);
    CHECK(UnhookWindowsHookEx(a) && UnhookWindowsHookEx(b) && !UnhookWindowsHookEx(a) && GetLastError() == ERROR_INVALID_HOOK_HANDLE, "unhooked");
    SendMessageA(h, WM_USER, 5, 6);
    CHECK(sent_before == 1 && sent_after == 1, "not called any more");

    MSG m;
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    a = SetWindowsHookExA(WH_MOUSE, on_mouse, NULL, me);
    b = SetWindowsHookExA(WH_KEYBOARD, on_key, NULL, me);
    PostMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 4));
    CHECK(PeekMessageA(&m, h, WM_LBUTTONDOWN, WM_LBUTTONDOWN, PM_REMOVE) && mouse_calls == 1 && mouse.hwnd == h && mouse.wHitTestCode == HTCLIENT, "WH_MOUSE: %d", mouse_calls);
    keep_input = 1;
    PostMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(3, 4));
    PostMessageA(h, WM_KEYDOWN, 'A', 1);
    CHECK(!PeekMessageA(&m, h, WM_LBUTTONDOWN, WM_LBUTTONDOWN, PM_REMOVE) && mouse_calls == 2, "a click kept: %d", mouse_calls);
    CHECK(!PeekMessageA(&m, h, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE) && key_calls == 1, "a key kept: %d", key_calls);
    UnhookWindowsHookEx(a);
    UnhookWindowsHookEx(b);

    a = SetWindowsHookExA(WH_FOREGROUNDIDLE, on_idle, NULL, me);
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    do GetMessageA(&m, NULL, 0, 0); while (m.message != WM_APP);
    CHECK(idle_calls >= 1, "WH_FOREGROUNDIDLE");
    UnhookWindowsHookEx(a);

    a = SetWindowsHookExA(WH_MSGFILTER, on_filter, NULL, me);
    struct { DLGTEMPLATE t; WORD more[4]; } t = { { WS_POPUP | WS_CAPTION | WS_VISIBLE, 0, 0, 0, 0, 90, 40 }, { 0 } };
    CHECK(DialogBoxIndirectParamA(NULL, &t.t, h, dialog, 0) == 9 && filter_calls >= 2 && skipped == 1, "WH_MSGFILTER: %d %d", filter_calls, skipped);
    UnhookWindowsHookEx(a);

    // The thread's own come first, the newest first; what isn't called on isn't called.
    HHOOK h1 = SetWindowsHookExA(WH_MSGFILTER, first, GetModuleHandleA(NULL), 0), h2 = SetWindowsHookExA(WH_MSGFILTER, second, NULL, me);
    CHECK(CallMsgFilterA(&m, 77) && !strcmp(order, "ba"), "the order: %s", order);
    order[0] = 0;
    HHOOK h3 = SetWindowsHookExA(WH_MSGFILTER, third, NULL, me);
    CHECK(CallMsgFilterA(&m, 77) && !strcmp(order, "c"), "the newest: %s", order);
    UnhookWindowsHookEx(h3);
    UnhookWindowsHookEx(h2);
    UnhookWindowsHookEx(h1);

    // As class libraries do for each window.
    int fine = 1;
    for (int i = 0; i < 5000; i++) { HHOOK x = SetWindowsHookExA(WH_CBT, on_cbt, NULL, me); fine &= x && UnhookWindowsHookEx(x) && !UnhookWindowsHookEx(x); }
    HHOOK many[200];
    for (int i = 0; i < 200; i++) fine &= (many[i] = SetWindowsHookExA(WH_SHELL, first, NULL, me)) != NULL;
    for (int i = 0; i < 200; i++) fine &= UnhookWindowsHookEx(many[i]);
    CHECK(fine, "hooks that come and go");
    HHOOK left = NULL;
    HANDLE thread = CreateThread(NULL, 0, hooks_and_ends, &left, 0, NULL);
    WaitForSingleObject(thread, INFINITE);
    CHECK(left && !UnhookWindowsHookEx(left), "an ended thread's is gone");
    CHECK(!SetWindowsHookExA(99, first, NULL, me) && GetLastError() == ERROR_INVALID_HOOK_FILTER, "no such kind");

    CHECK(DestroyWindow(h) && !IsWindow(h) && destroyed == 2, "destroyed: %d", destroyed);
    UnhookWindowsHookEx(cbt);
    window_events();
    events_of_others();
    printf("hooks: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
