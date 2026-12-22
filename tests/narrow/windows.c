// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Windows of two processes: each sees the other's, sends to them, draws in them and puts them into its own. The first
// starts this program again, and then the one for the other width if it is there (tests/narrow/both.sh makes both first),
// and what is printed is the same each time.
#define _WIN32_WINNT 0x0A00
#include <windows.h>

static HANDLE out;
static void say(const char *format, ...) {
    char text[1000];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
static HWND owner, other, inner, grand;
static UINT named;
static int posts, inside;
static LRESULT paints, clicks, keys, painted;
static char given[64];

// What the second process asks the first to do or to tell while it waits.
enum { ASK_CHILD = WM_APP, ASK_PIXEL, ASK_PARENT, ASK_BACK, ASK_POSTS, ASK_OUT, ASK_GIVEN, ASK_FIND, ASK_FAULT, ASK_CLICK, ASK_CHILDREN, ASK_FAR, ASK_SETTLE, ASK_TEXT };

static BOOL CALLBACK count(HWND h, LPARAM p) { (void)h; ++*(int *)p; return TRUE; }
static COLORREF pixel(HWND h, int x, int y) { HDC dc = GetDC(h); COLORREF c = GetPixel(dc, x, y); ReleaseDC(h, dc); return c; }
static LRESULT CALLBACK first(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == named && named) { posts += 100; return 77; }
    switch (m) {
    case WM_COPYDATA: {
        COPYDATASTRUCT *c = (COPYDATASTRUCT *)l;
        lstrcpynA(given, c->lpData, sizeof given);
        say("  copied: %d, %d bytes, %s, from the other %d\r\n", (int)c->dwData, c->cbData, given, (HWND)w == other);
        return 5;
    }
    case WM_USER: posts++; return l == -3 && w == 0x80000001u ? 1 : 2;
    case ASK_CHILD: other = (HWND)w; return 1;
    // This one sends to the one that waits for it.
    case ASK_BACK: return SendMessageW(other, WM_USER, 4, 5) + 1;
    case ASK_PIXEL: return pixel(h, (short)LOWORD(l), (short)HIWORD(l));
    case ASK_POSTS: { int n = posts; posts = 0; return n; }
    case ASK_PARENT: {
        HWND was = SetParent(other, h);
        SetWindowPos(other, NULL, 20, 30, 100, 80, SWP_NOZORDER | SWP_SHOWWINDOW);
        RECT r;
        GetWindowRect(other, &r);
        MapWindowPoints(NULL, h, (POINT *)&r, 2);
        say("  put in: was %d, parent %d, child %d, at %d %d %d %d, visible %d\r\n", was == GetDesktopWindow() || !was, GetParent(other) == h || GetAncestor(other, GA_PARENT) == h,
            GetWindow(h, GW_CHILD) == other, r.left, r.top, r.right, r.bottom, IsWindowVisible(other));
        int n = 0;
        EnumChildWindows(h, count, (LPARAM)&n);
        POINT p = { 40, 50 };
        say("  children %d, at a point %d\r\n", n, ChildWindowFromPoint(h, p) == other);
        return 1;
    }
    case ASK_CHILDREN: { int n = 0; EnumChildWindows(h, count, (LPARAM)&n); return n; }
    case ASK_OUT: SetParent(other, NULL); return GetWindow(h, GW_CHILD) == NULL;
    case ASK_FIND: return (LRESULT)(ULONG_PTR)FindWindowW(L"The second's class", L"Second") == (LRESULT)w;
    case ASK_FAR: return MoveWindow(h, (short)LOWORD(l), (short)HIWORD(l), 400, 300, TRUE);
    case ASK_TEXT: { WCHAR t[40]; GetWindowTextW(h, t, 40); return !lstrcmpW(t, L"N\u00e4me \u4e16"); }
    // What has to be painted is painted now, not over what the other draws next. The size that the window has here.
    case ASK_SETTLE: { RECT r; UpdateWindow(h); GetClientRect(h, &r); return MAKELONG(r.right, r.bottom); }
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, GetStockObject(WHITE_BRUSH)); return 1; }
    case WM_PAINT: paints++; break;
    case WM_CLOSE: return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK second(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_USER: inside++; return w * l;
    case WM_LBUTTONDOWN: clicks = l; SetFocus(h); return 0;
    case WM_KEYDOWN: keys = w; return 0;
    case WM_PAINT: {
        PAINTSTRUCT p;
        HDC dc = BeginPaint(h, &p);
        RECT r;
        GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(RGB(0, 128, 0));
        FillRect(dc, &r, b);
        DeleteObject(b);
        EndPaint(h, &p);
        painted++;
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
static void pump(int ms) {
    DWORD end = GetTickCount() + ms;
    MSG m;
    for (;;) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if ((int)(end - GetTickCount()) <= 0) return;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
}
static HWND make(const WCHAR *class, const WCHAR *title, WNDPROC proc, DWORD style, HWND parent, int x, int y, int w, int h) {
    WNDCLASSW c = { 0 };
    c.lpfnWndProc = proc;
    c.hInstance = GetModuleHandleW(NULL);
    c.lpszClassName = class;
    c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&c);
    return CreateWindowExW(0, class, title, style, x, y, w, h, parent, NULL, c.hInstance, NULL);
}
struct seen { HWND wanted; int found, order, at; };
static BOOL CALLBACK look(HWND h, LPARAM p) { struct seen *s = (struct seen *)p; s->order++; if (h == s->wanted) { s->found++; s->at = s->order; } return TRUE; }

static int ran(const WCHAR *program, HWND h) {
    WCHAR line[600];
    wsprintfW(line, L"\"%s\" %u", program, (UINT)(ULONG_PTR)h);
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(program, line, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { say("not started, error %d\r\n", GetLastError()); return 0; }
    CloseHandle(pi.hThread);
    MSG m;
    while (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    // Its windows went with it.
    say("ended with %d, its window %d, children %d\r\n", code, IsWindow(other), (int)SendMessageW(h, ASK_CHILDREN, 0, 0));
    return 1;
}

static void visit(void) {
    DWORD process = 0, own = GetCurrentProcessId();
    DWORD thread = GetWindowThreadProcessId(owner, &process);
    say("there %d, visible %d, enabled %d, unicode %d\r\n", IsWindow(owner), IsWindowVisible(owner), IsWindowEnabled(owner), IsWindowUnicode(owner));
    say("another process %d, thread %d\r\n", process && process != own, thread && thread != GetCurrentThreadId());
    WCHAR text[64], class[64];
    char narrow[64];
    int n = GetWindowTextW(owner, text, 64), c = GetClassNameW(owner, class, 64);
    GetWindowTextA(owner, narrow, 64);
    say("\"%S\" %d %d \"%s\", class \"%S\" %d\r\n", text, n, GetWindowTextLengthW(owner), narrow, class, c);
    RECT r, cl;
    GetWindowRect(owner, &r);
    GetClientRect(owner, &cl);
    say("at %d %d %d %d, client %d %d\r\n", r.left, r.top, r.right, r.bottom, cl.right, cl.bottom);
    POINT p = { 3, 4 };
    ClientToScreen(owner, &p);
    POINT q = p;
    ScreenToClient(owner, &q);
    say("point %d %d, back %d %d\r\n", p.x - r.left, p.y - r.top, q.x, q.y);
    say("style %x, extended %x, parent %d, root %d, owner %d\r\n", (int)GetWindowLongW(owner, GWL_STYLE), (int)GetWindowLongW(owner, GWL_EXSTYLE), GetParent(owner) != NULL,
        GetAncestor(owner, GA_ROOT) == owner, GetWindow(owner, GW_OWNER) != NULL);
    SetLastError(0);
    LONG_PTR old = SetWindowLongPtrW(owner, GWLP_WNDPROC, (LONG_PTR)second);
    say("its procedure %d, error %d\r\n", old != 0, GetLastError());
    SetLastError(0);
    BOOL ok = DestroyWindow(owner);
    say("destroy %d, error %d\r\n", ok, GetLastError());
    say("user data %d\r\n", (int)GetWindowLongPtrW(owner, GWLP_USERDATA));

    struct seen s = { owner, 0, 0, 0 };
    EnumWindows(look, (LPARAM)&s);
    say("found %d, by class %d, by title %d, by both %d\r\n", s.found, FindWindowW(L"The first's class", NULL) == owner, FindWindowA(NULL, "First") == owner,
        FindWindowExW(NULL, NULL, L"The first's class", L"First") == owner);
    s = (struct seen){ owner, 0, 0, 0 };
    EnumThreadWindows(thread, look, (LPARAM)&s);
    HWND only = FindWindowExW(HWND_MESSAGE, NULL, L"The first's class", L"Only messages");
    say("by thread %d, message-only %d\r\n", s.found, only != NULL && only != owner);

    // Messages.
    named = RegisterWindowMessageW(L"Mast's test of windows");
    say("named %d, sent %d\r\n", named >= 0xC000, (int)SendMessageW(owner, named, 0, 0));
    say("numbers %d\r\n", (int)SendMessageW(owner, WM_USER, 0x80000001u, -3));
    char data[] = "some data";
    COPYDATASTRUCT cd = { 42, sizeof data, data };
    say("copy %d\r\n", (int)SendMessageW(owner, WM_COPYDATA, (WPARAM)other, (LPARAM)&cd));
    SendMessageW(owner, WM_SETTEXT, 0, (LPARAM)L"N\u00e4me \u4e16");
    n = (int)SendMessageW(owner, WM_GETTEXT, 64, (LPARAM)text);
    say("text %d, %d, %d, %d\r\n", (int)SendMessageW(owner, ASK_TEXT, 0, 0), n, (int)SendMessageW(owner, WM_GETTEXTLENGTH, 0, 0), !lstrcmpW(text, L"N\u00e4me \u4e16"));
    SetWindowTextA(owner, "First");
    GetWindowTextW(owner, text, 64);
    n = (int)SendMessageA(owner, WM_GETTEXT, 4, (LPARAM)narrow);
    say("text \"%S\", cut %d \"%s\"\r\n", text, n, narrow);
    DWORD_PTR result = 0;
    ok = SendMessageTimeoutW(owner, WM_USER, 0x80000001u, -3, SMTO_ABORTIFHUNG, 5000, &result) != 0;
    say("in time %d, %d\r\n", ok, (int)result);
    n = (int)SendMessageW(owner, ASK_BACK, 0, 0);
    say("back and forth %d, inside %d\r\n", n, inside);
    SendMessageW(owner, ASK_POSTS, 0, 0);
    for (int i = 0; i < 50; i++) PostMessageW(owner, WM_USER, i, 0);
    SendNotifyMessageW(owner, WM_USER, 0, 0);
    PostThreadMessageW(thread, WM_NULL, 0, 0);
    for (int i = 0, all = 0; i < 100; i++) { all += (int)SendMessageW(owner, ASK_POSTS, 0, 0); if (all == 51 || i == 99) { say("posted %d\r\n", all); break; } Sleep(20); }
    SetLastError(0);
    ok = PostMessageW(owner, WM_SETTEXT, 0, (LPARAM)L"x");
    say("post a text %d, error %d\r\n", ok, GetLastError());
    n = (int)SendMessageW((HWND)(ULONG_PTR)0x7FFE1234, WM_USER, 0, 0);
    say("no window %d, error %d\r\n", n, GetLastError());

    // Properties.
    say("properties %d %d", (int)(ULONG_PTR)GetPropW(owner, L"first's"), SetPropW(owner, L"second's", (HANDLE)9));
    say(" %d", (int)(ULONG_PTR)GetPropA(owner, "second's"));
    say(" %d", (int)(ULONG_PTR)RemovePropW(owner, L"second's"));
    say(" %d\r\n", (int)(ULONG_PTR)GetPropW(owner, L"second's"));

    // Changes.
    say("found by the first %d\r\n", (int)SendMessageW(owner, ASK_FIND, (WPARAM)other, 0));
    ok = SetWindowPos(owner, NULL, 150, 120, 500, 380, SWP_NOZORDER | SWP_NOACTIVATE);
    GetWindowRect(owner, &r);
    say("moved %d: %d %d %d %d\r\n", ok, r.left, r.top, r.right, r.bottom);
    ok = EnableWindow(owner, FALSE);
    say("disabled %d %d", ok, IsWindowEnabled(owner));
    ok = EnableWindow(owner, TRUE);
    say(", enabled %d %d\r\n", ok, IsWindowEnabled(owner));
    ok = ShowWindow(owner, SW_HIDE) != 0;
    say("hidden %d %d", ok, IsWindowVisible(owner));
    ok = ShowWindow(owner, SW_SHOWNA) != 0;
    say(", shown %d %d\r\n", ok, IsWindowVisible(owner));
    say("attached %d %d\r\n", AttachThreadInput(GetCurrentThreadId(), thread, TRUE), AttachThreadInput(GetCurrentThreadId(), thread, FALSE));

    // Drawing in it: from a memory DC, as a browser's drawing process does.
    HDC dc = GetDC(owner), mem = CreateCompatibleDC(dc);
    BITMAPINFO bi = { { sizeof bi.bmiHeader, 64, -64, 1, 32, BI_RGB } };
    DWORD *bits;
    HBITMAP bm = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    for (int i = 0; i < 64 * 64; i++) bits[i] = 0x3366CC;
    SelectObject(mem, bm);
    ok = BitBlt(dc, 200, 100, 64, 64, mem, 0, 0, SRCCOPY);
    say("drawn %d, of the window %d", ok, WindowFromDC(dc) == owner);
    say(", released %d\r\n", ReleaseDC(owner, dc));
    say("there %x, beside %x\r\n", (int)SendMessageW(owner, ASK_PIXEL, 0, MAKELPARAM(210, 110)), (int)SendMessageW(owner, ASK_PIXEL, 0, MAKELPARAM(199, 100)));
    dc = GetDCEx(owner, NULL, DCX_CACHE);
    SetStretchBltMode(dc, COLORONCOLOR);
    n = StretchDIBits(dc, 0, 200, 128, 32, 0, 0, 64, 64, bits, &bi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(owner, dc);
    say("stretched %d, there %x\r\n", n, (int)SendMessageW(owner, ASK_PIXEL, 0, MAKELPARAM(100, 220)));
    // While its size changes.
    int bad = 0;
    for (int i = 0; i < 60; i++) {
        SetWindowPos(owner, NULL, 0, 0, 300 + 7 * (i % 20), 250 + 5 * (i % 20), SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE | (i & 1 ? SWP_ASYNCWINDOWPOS : 0));
        dc = GetDC(owner);
        for (int k = 0; k < 5; k++) bad += !BitBlt(dc, 10 + 40 * k, 150, 40, 64, mem, 0, 0, SRCCOPY);
        ReleaseDC(owner, dc);
    }
    SetWindowPos(owner, NULL, 100, 100, 400, 300, SWP_NOZORDER | SWP_NOACTIVATE);
    n = (int)SendMessageW(owner, ASK_SETTLE, 0, 0);
    say("settled at %d %d\r\n", LOWORD(n), HIWORD(n));
    dc = GetDC(owner);
    bad += !BitBlt(dc, 300, 200, 64, 64, mem, 0, 0, SRCCOPY);
    ReleaseDC(owner, dc);
    say("bad %d, after them %x\r\n", bad, (int)SendMessageW(owner, ASK_PIXEL, 0, MAKELPARAM(310, 210)));

    // Its own window in the other's.
    SendMessageW(owner, ASK_PARENT, 0, 0);
    say("in it %d, root %d\r\n", GetAncestor(other, GA_PARENT) == owner, GetAncestor(other, GA_ROOT) == owner);
    pump(200);
    say("painted %d: %x\r\n", painted > 0, pixel(other, 5, 5));
    dc = GetDC(other);
    BitBlt(dc, 10, 10, 200, 200, mem, 0, 0, SRCCOPY);
    ReleaseDC(other, dc);
    // The first's DC of all of its window shows what is there, clipped to the child.
    HDC whole = GetWindowDC(owner);
    RECT wr;
    GetWindowRect(owner, &wr);
    p = (POINT){ 0, 0 };
    ClientToScreen(owner, &p);
    say("in the first's window %x %x %x\r\n", (int)GetPixel(whole, p.x - wr.left + 25, p.y - wr.top + 35), (int)GetPixel(whole, p.x - wr.left + 60, p.y - wr.top + 60),
        (int)GetPixel(whole, p.x - wr.left + 121, p.y - wr.top + 60));
    ReleaseDC(owner, whole);
    GetWindowRect(other, &r);
    SendMessageW(owner, ASK_FAR, 0, MAKELPARAM(160, 140));
    GetWindowRect(other, &cl);
    say("moves with it %d %d\r\n", cl.left - r.left, cl.top - r.top);
    // Hidden with it.
    ShowWindow(owner, SW_HIDE);
    say("hidden with it %d", IsWindowVisible(other));
    ShowWindow(owner, SW_SHOWNA);
    say(" %d\r\n", IsWindowVisible(other));
    say("taken out %d", (int)SendMessageW(owner, ASK_OUT, 0, 0));
    say(" %d\r\n", GetAncestor(other, GA_ROOT) == other);

    // Made in the other's window from the start; and one of its own in that.
    inner = make(L"The inner class", L"Inner", second, WS_CHILD | WS_VISIBLE, owner, 200, 50, 90, 90);
    grand = make(L"The inner class", L"Grand", second, WS_CHILD | WS_VISIBLE, inner, 10, 10, 30, 30);
    say("made in it %d, child %d, children %d\r\n", inner && GetParent(inner) == owner && GetParent(grand) == inner, IsChild(owner, grand), (int)SendMessageW(owner, ASK_CHILDREN, 0, 0));
    pump(100);
    DestroyWindow(grand);
    say("one less %d\r\n", (int)SendMessageW(owner, ASK_CHILDREN, 0, 0));
    DeleteObject(bm);
    DeleteDC(mem);
}

void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    const WCHAR *line = GetCommandLineW();
    UINT number = 0;
    while (*line) line++;
    while (line[-1] >= '0' && line[-1] <= '9') line--;
    if (line[-1] == ' ') while (*line) number = 10 * number + (*line++ - '0');
    if (number) {
        owner = (HWND)(ULONG_PTR)number;
        other = make(L"The second's class", L"Second", second, WS_POPUP, NULL, 0, 0, 50, 50);
        SendMessageW(owner, ASK_CHILD, (WPARAM)other, 0);
        visit();
        // The inner window goes without a word.
        ExitProcess(3);
    }
    named = RegisterWindowMessageW(L"Mast's test of windows");
    HWND h = make(L"The first's class", L"First", first, WS_OVERLAPPEDWINDOW, NULL, 100, 100, 400, 300);
    HWND only = make(L"The first's class", L"Only messages", first, 0, HWND_MESSAGE, 0, 0, 0, 0);
    SetWindowLongPtrW(h, GWLP_USERDATA, 1234);
    SetPropW(h, L"first's", (HANDLE)7);
    ShowWindow(h, SW_SHOWNA);
    UpdateWindow(h);
    WCHAR program[400];
    GetModuleFileNameW(NULL, program, 400);
    ran(program, h);
    // The other width's.
    WCHAR *at = program + lstrlenW(program) - 1;
    while (*at != '-') at--;
    lstrcpyW(at, at[1] == 'x' ? L"-i686.exe" : L"-x86_64.exe");
    say("\r\n");
    SetWindowPos(h, NULL, 100, 100, 400, 300, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(h, NULL, TRUE);
    UpdateWindow(h);
    ran(program, h);
    DestroyWindow(only);
    DestroyWindow(h);
    ExitProcess(0);
}
